#include "vnc/cache.hpp"
#include "vnc/offsets.hpp"
#include "vnc/pe.hpp"
#include "vnc/reader.hpp"
#include "vnc/version.hpp"

#ifdef VNC_HAVE_LIVE
#include "vnc/win32/driver.hpp"
#endif

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace {

constexpr int kExitOk = 0;
constexpr int kExitUsage = 2;
constexpr int kExitOpen = 3;
constexpr int kExitInvalidPe = 4;
constexpr int kExitFingerprint = 5;
constexpr int kExitContract = 6;
constexpr int kExitMismatch = 7;
constexpr int kExitWrite = 8;
constexpr int kExitAttach = 9;

struct Arguments {
    std::optional<std::filesystem::path> file;
    std::optional<std::filesystem::path> revalidate;
    std::optional<std::filesystem::path> output;
    std::optional<std::uint32_t> pid;
    std::optional<std::string> module;
    vnc::Layout layout = vnc::Layout::Auto;
    bool layout_given = false;
    bool json = false;
};

void Usage(std::ostream& out) {
    out << "vnc_dump " << vnc::kVersion << " - PE inspection and offset contracts\n\n"
           "Usage:\n"
           "  vnc_dump --file <pe> [--layout auto|raw|mapped] [--json]\n"
           "  vnc_dump --file <pe> --out <offsets.json>\n"
           "  vnc_dump --file <pe> --revalidate <offsets.json>\n"
           "  vnc_dump --pid <pid> --module <name> [--out <offsets.json>]\n\n"
           "Options:\n"
           "  --file, --check <pe>   file to analyze\n"
           "  --pid <pid>            live process (requires driver)\n"
           "  --module <name>        module inside the process\n"
           "  --layout L             auto (default), raw or mapped; pid implies mapped\n"
           "  --json                 machine readable summary on stdout\n"
           "  --out <json>           write schema:1 contract atomically\n"
           "  --revalidate <json>    compare fingerprint/SizeOfImage/timestamp\n"
           "  --offline              accepted for compatibility\n"
           "  -h, --help             this help\n\n"
           "Exit codes: 0 ok, 2 usage, 3 open, 4 invalid PE, 5 SHA-256,\n"
           "            6 bad contract, 7 mismatch, 8 write, 9 attach\n";
}

std::optional<vnc::Layout> ParseLayout(std::string_view value) {
    if (value == "auto") return vnc::Layout::Auto;
    if (value == "raw") return vnc::Layout::Raw;
    if (value == "mapped") return vnc::Layout::Mapped;
    return std::nullopt;
}

bool ParsePid(std::string_view value, std::uint32_t& out) {
    if (value.empty()) return false;
    unsigned long parsed = 0;
    for (const char ch : value) {
        if (ch < '0' || ch > '9') return false;
        parsed = parsed * 10 + static_cast<unsigned long>(ch - '0');
        if (parsed > 0xFFFFFFFFul) return false;
    }
    out = static_cast<std::uint32_t>(parsed);
    return true;
}

bool ParseArguments(int argc, char** argv, Arguments& args) {
    for (int index = 1; index < argc; ++index) {
        const std::string_view option(argv[index]);
        auto take_value = [&](std::string& out) {
            if (index + 1 >= argc) return false;
            out = argv[++index];
            return true;
        };

        std::string value;
        if (option == "--file" || option == "--check") {
            if (!take_value(value)) return false;
            args.file = value;
        } else if (option == "--revalidate") {
            if (!take_value(value)) return false;
            args.revalidate = value;
        } else if (option == "--out") {
            if (!take_value(value)) return false;
            args.output = value;
        } else if (option == "--layout") {
            if (!take_value(value)) return false;
            const auto layout = ParseLayout(value);
            if (!layout) return false;
            args.layout = *layout;
            args.layout_given = true;
        } else if (option == "--pid") {
            if (!take_value(value)) return false;
            std::uint32_t pid = 0;
            if (!ParsePid(value, pid) || pid == 0) return false;
            args.pid = pid;
        } else if (option == "--module") {
            if (!take_value(value)) return false;
            args.module = value;
        } else if (option == "--json") {
            args.json = true;
        } else if (option == "--offline") {
            continue;
        } else {
            std::cerr << "Unknown option: " << option << '\n';
            return false;
        }
    }

    if (args.pid.has_value()) {
        if (!args.module.has_value() || args.file.has_value()) return false;
        if (!args.layout_given) args.layout = vnc::Layout::Mapped;
        return true;
    }
    return args.file.has_value();
}

void PrintSummary(const vnc::PeInfo& info, const std::string& fingerprint, bool json) {
    if (json) {
        std::cout << "{\n"
                  << "  \"machine\": " << info.machine << ",\n"
                  << "  \"layout\": \"" << (info.IsMapped() ? "mapped" : "raw") << "\",\n"
                  << "  \"size_of_image\": " << info.size_of_image << ",\n"
                  << "  \"timestamp\": " << info.timestamp << ",\n"
                  << "  \"sections\": " << info.sections.size() << ",\n"
                  << "  \"fingerprint\": \"" << fingerprint << "\"\n"
                  << "}\n";
        return;
    }

    std::cout << "PE valid\n"
              << "  machine:     0x" << std::hex << info.machine << std::dec << '\n'
              << "  layout:      " << (info.IsMapped() ? "mapped dump" : "raw PE") << '\n'
              << "  sections:    " << info.sections.size() << '\n'
              << "  SizeOfImage: 0x" << std::hex << info.size_of_image << std::dec << '\n'
              << "  timestamp:   0x" << std::hex << info.timestamp << std::dec << '\n'
              << "  SHA-256:     " << fingerprint << '\n';
}

struct Source {
    vnc::IReader* reader = nullptr;
    std::string label;
    std::unique_ptr<vnc::FileReader> file;
#ifdef VNC_HAVE_LIVE
    std::unique_ptr<vnc::Driver> driver;
    std::unique_ptr<vnc::ProcessReader> process;
    std::unique_ptr<vnc::ShiftedReader> module;
    std::unique_ptr<vnc::BlockCache> cache;
#endif
};

std::optional<Source> OpenSource(const Arguments& args) {
    Source source;

    if (args.file) {
        source.file = std::make_unique<vnc::FileReader>(vnc::FileReader::FromFile(*args.file));
        if (!source.file->IsOpen()) {
            std::cerr << "Cannot open file: " << args.file->string() << '\n';
            return std::nullopt;
        }
        source.label = args.file->filename().string();
        source.reader = source.file.get();
        return source;
    }

#ifdef VNC_HAVE_LIVE
    std::string error;
    auto driver = vnc::Driver::Open(L"\\\\.\\VncDrv", &error);
    if (!driver) {
        std::cerr << "Cannot open driver: " << error << '\n';
        return std::nullopt;
    }

    const auto base = driver->ModuleBase(*args.pid, std::wstring(args.module->begin(),
                                                                args.module->end()), &error);
    if (!base) {
        std::cerr << "Cannot resolve module: " << error << '\n';
        return std::nullopt;
    }

    source.driver = std::make_unique<vnc::Driver>(std::move(*driver));
    source.process = std::make_unique<vnc::ProcessReader>(*source.driver, *args.pid);
    source.module = std::make_unique<vnc::ShiftedReader>(*source.process, *base);
    source.cache = std::make_unique<vnc::BlockCache>(*source.module);
    source.reader = source.cache.get();
    source.label = args.module->substr(0, 64);
    return source;
#else
    std::cerr << "Built without live support\n";
    return std::nullopt;
#endif
}

}

int main(int argc, char** argv) {
    Arguments args;
    if (!ParseArguments(argc, argv, args)) {
        Usage(std::cerr);
        return kExitUsage;
    }

#ifndef VNC_HAVE_LIVE
    if (args.pid.has_value()) {
        std::cerr << "Live mode requires a Windows build\n";
        return kExitUsage;
    }
#endif

    auto source = OpenSource(args);
    if (!source) return args.file ? kExitOpen : kExitAttach;
    vnc::IReader& reader = *source->reader;

    vnc::PeInfo info;
    std::string error;
    if (!vnc::ReadPeInfo(reader, info, args.layout, &error)) {
        std::cerr << "Invalid PE: " << error << '\n';
        return kExitInvalidPe;
    }

    std::string fingerprint;
    if (!vnc::ComputeFingerprint(reader, fingerprint, args.layout)) {
        std::cerr << "Cannot compute SHA-256\n";
        return kExitFingerprint;
    }

    PrintSummary(info, fingerprint, args.json);

    if (args.revalidate) {
        vnc::OffsetDocument previous;
        if (const auto status = vnc::LoadOffsets(*args.revalidate, previous, &error);
            status != vnc::LoadStatus::Ok) {
            std::cerr << "Cannot load previous contract: " << error << '\n';
            return kExitContract;
        }
        const bool same = previous.fingerprint == fingerprint &&
                          previous.size_of_image == info.size_of_image &&
                          previous.timestamp == info.timestamp;
        std::cout << "Revalidation: " << (same ? "MATCH" : "MISMATCH") << '\n';
        if (!same) return kExitMismatch;
    }

    if (args.output) {
        vnc::OffsetDocument document;
        document.module = source->label;
        document.size_of_image = info.size_of_image;
        document.timestamp = info.timestamp;
        document.fingerprint = fingerprint;
        if (!vnc::SaveOffsetsAtomic(*args.output, document, &error)) {
            std::cerr << "Cannot write contract: " << error << '\n';
            return kExitWrite;
        }
        std::cout << "Contract schema:" << vnc::kOffsetSchema << " written to "
                  << args.output->string() << '\n';
    }

    return kExitOk;
}
