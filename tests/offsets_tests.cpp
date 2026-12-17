#include "check.hpp"
#include "fixtures.hpp"
#include "vnc/offsets.hpp"
#include "vnc/pe.hpp"
#include "vnc/reader.hpp"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

std::filesystem::path TempPath(const char* name) {
    return std::filesystem::temp_directory_path() / name;
}

std::size_t CountTemporary(const std::filesystem::path& target) {
    const auto prefix = target.filename().string() + ".tmp.";
    std::size_t count = 0;
    for (const auto& entry : std::filesystem::directory_iterator(target.parent_path())) {
        if (entry.path().filename().string().rfind(prefix, 0) == 0) ++count;
    }
    return count;
}

std::string FixtureFingerprint() {
    std::string fingerprint;
    const auto reader = fixture::MakeMappedPe();
    if (!vnc::ComputeFingerprint(reader, fingerprint)) return {};
    return fingerprint;
}

vnc::OffsetDocument FullDocument() {
    vnc::OffsetDocument document;
    document.module = "fixture.exe";
    document.size_of_image = 0x3000;
    document.timestamp = 0x12345678;
    document.fingerprint = FixtureFingerprint();
    document.verified = {
        {vnc::OffsetId::FakeDataModel, 0x100},
        {vnc::OffsetId::RealDataModel, 0x108},
        {vnc::OffsetId::VisualEngine, 0x110},
        {vnc::OffsetId::Children, 0x18},
        {vnc::OffsetId::Name, 0x20},
    };
    return document;
}

}

int main() {

    const auto& fields = vnc::OffsetFields();
    CHECK(fields.size() == vnc::kOffsetCount);
    for (std::size_t index = 0; index < fields.size(); ++index) {
        CHECK(static_cast<std::size_t>(fields[index].id) == index);
        CHECK(!fields[index].name.empty());
        CHECK(vnc::ParseOffsetName(fields[index].name) == fields[index].id);
        CHECK(vnc::OffsetName(fields[index].id) == fields[index].name);
    }
    CHECK(!vnc::ParseOffsetName("Nope").has_value());
    CHECK(vnc::OffsetName(vnc::OffsetId::Count).empty());

    const auto path = TempPath("vnc-offsets-roundtrip.json");
    auto document = FullDocument();
    CHECK(!document.fingerprint.empty());
    document.candidate = {{vnc::OffsetId::Position, 0x40}};
    document.ambiguous = {{vnc::OffsetId::Character, {0xAA, 0xBB}}};

    std::string error;
    CHECK(vnc::SaveOffsetsAtomic(path, document, &error));
    CHECK(error.empty());
    CHECK(CountTemporary(path) == 0);

    vnc::OffsetDocument loaded;
    CHECK(vnc::LoadOffsets(path, loaded, &error) == vnc::LoadStatus::Ok);
    auto loaded_verified = loaded.verified;
    auto expected_verified = document.verified;
    const auto by_id = [](const vnc::OffsetEntry& left, const vnc::OffsetEntry& right) {
        return left.id < right.id;
    };
    std::sort(loaded_verified.begin(), loaded_verified.end(), by_id);
    std::sort(expected_verified.begin(), expected_verified.end(), by_id);
    CHECK(loaded_verified == expected_verified);
    CHECK(loaded.candidate == document.candidate);
    CHECK(loaded.ambiguous.size() == 1);
    CHECK(loaded.ambiguous.front().candidates == std::vector<std::uint64_t>({0xAA, 0xBB}));
    CHECK(loaded.fingerprint == document.fingerprint);
    std::filesystem::remove(path);

    CHECK(vnc::SaveOffsetsAtomic(path, document, &error));
    document.module = "second.exe";
    CHECK(vnc::SaveOffsetsAtomic(path, document, &error));
    CHECK(vnc::LoadOffsets(path, loaded, &error) == vnc::LoadStatus::Ok);
    CHECK(loaded.module == "second.exe");
    CHECK(CountTemporary(path) == 0);
    std::filesystem::remove(path);

    CHECK(vnc::ParseOffsets(R"({
      "schema": 1,
      "build": {"module": "old.exe", "size_of_image": 4096, "timestamp": 7, "fingerprint": ""},
      "globals": {"FakeDataModel": {"value": 16}, "RealDataModel": {"value": 24}},
      "offsets": {"Children": {"value": 32}}
    })", loaded, &error) == vnc::LoadStatus::Ok);
    CHECK(loaded.verified.size() == 3);
    CHECK(loaded.verified[0].value == 16);

    CHECK(vnc::ParseOffsets("no json", loaded, &error) == vnc::LoadStatus::ParseError);
    CHECK(vnc::ParseOffsets(R"({"schema": 2, "build": {}, "verified": {}})", loaded, &error) ==
          vnc::LoadStatus::UnsupportedSchema);
    CHECK(vnc::ParseOffsets(R"({"schema": 1})", loaded, &error) == vnc::LoadStatus::ParseError);
    CHECK(vnc::ParseOffsets(R"({"schema": 1, "build": {}})", loaded, &error) ==
          vnc::LoadStatus::ParseError);
    CHECK(vnc::ParseOffsets(R"({"schema": 1, "build": {}, "verified": {},
                                 "candidate": {}, "ambiguous": []})", loaded, &error) ==
          vnc::LoadStatus::Ok);
    CHECK(vnc::ParseOffsets(R"({"schema": 1, "build": {}, "verified": {"Nope": 1}})",
                            loaded, &error) == vnc::LoadStatus::InvalidField);
    CHECK(vnc::ParseOffsets(R"({"schema": 1, "build": {}, "verified": {"Name": "x"}})",
                            loaded, &error) == vnc::LoadStatus::InvalidField);
    CHECK(vnc::ParseOffsets(R"({"schema": 1, "build": {}, "verified": {"Name": 1, "Name": 2}})",
                            loaded, &error) == vnc::LoadStatus::ParseError);
    CHECK(vnc::ParseOffsets(
              R"({"schema": 1, "build": {"fingerprint": "zz"}, "verified": {}})", loaded, &error) ==
          vnc::LoadStatus::InvalidFingerprint);
    CHECK(vnc::ParseOffsets(
              R"({"schema": 1, "build": {"timestamp": 4294967296}, "verified": {}})", loaded,
              &error) == vnc::LoadStatus::ParseError);

    {
        auto bad = FullDocument();
        bad.fingerprint = "abc";
        CHECK(!vnc::SaveOffsetsAtomic(TempPath("vnc-offsets-bad.json"), bad, &error));
    }

    {
        vnc::OffsetTable table;
        CHECK(vnc::OffsetTable::Build(FullDocument(), table, false, &error) ==
              vnc::OffsetTable::BuildStatus::Ok);
        CHECK(table.Require(vnc::OffsetId::Children) == 0x18);
        CHECK(!table.IsDegraded());
        CHECK(!table.Get(vnc::OffsetId::Position).has_value());
        CHECK(table.Missing().size() == vnc::kOffsetCount - 5);

        auto missing = FullDocument();
        missing.verified.erase(missing.verified.begin());
        CHECK(vnc::OffsetTable::Build(missing, table, false, &error) ==
              vnc::OffsetTable::BuildStatus::MissingRequired);
        CHECK(!table.Missing().empty());

        missing.candidate = {{vnc::OffsetId::FakeDataModel, 0xCC}};
        CHECK(vnc::OffsetTable::Build(missing, table, true, &error) ==
              vnc::OffsetTable::BuildStatus::Ok);
        CHECK(table.IsDegraded());
        CHECK(table.Require(vnc::OffsetId::FakeDataModel) == 0xCC);

        auto ambiguous = FullDocument();
        ambiguous.ambiguous = {{vnc::OffsetId::Children, {1, 2}}};
        ambiguous.verified.erase(ambiguous.verified.begin() + 3);
        CHECK(vnc::OffsetTable::Build(ambiguous, table, true, &error) ==
              vnc::OffsetTable::BuildStatus::AmbiguousFields);

        ambiguous.ambiguous.front().candidates.pop_back();
        CHECK(vnc::OffsetTable::Build(ambiguous, table, true, &error) ==
              vnc::OffsetTable::BuildStatus::Ok);
        CHECK(table.Require(vnc::OffsetId::Children) == 1);
    }

    {
        const auto reader = fixture::MakeMappedPe();
        vnc::OffsetTable table;
        auto report = vnc::BindOffsets(FullDocument(), reader, 0, {}, table);
        CHECK(report.status == vnc::BindStatus::Ok);
        CHECK(report.message.empty());
        CHECK(!report.degraded);
        CHECK(table.Require(vnc::OffsetId::VisualEngine) == 0x110);

        auto wrong_time = FullDocument();
        wrong_time.timestamp = 1;
        report = vnc::BindOffsets(wrong_time, reader, 0, {}, table);
        CHECK(report.status == vnc::BindStatus::TimestampMismatch);

        auto wrong_size = FullDocument();
        wrong_size.size_of_image = 0x4000;
        report = vnc::BindOffsets(wrong_size, reader, 0, {}, table);
        CHECK(report.status == vnc::BindStatus::SizeMismatch);

        auto wrong_fp = FullDocument();
        wrong_fp.fingerprint = std::string(64, 'a');
        report = vnc::BindOffsets(wrong_fp, reader, 0, {}, table);
        CHECK(report.status == vnc::BindStatus::FingerprintMismatch);

        auto without_fp = FullDocument();
        without_fp.fingerprint.clear();
        report = vnc::BindOffsets(without_fp, reader, 0, {}, table);
        CHECK(report.status == vnc::BindStatus::FingerprintError);
        vnc::BindOptions relaxed;
        relaxed.require_fingerprint = false;
        report = vnc::BindOffsets(without_fp, reader, 0, relaxed, table);
        CHECK(report.status == vnc::BindStatus::Ok);

        const vnc::FileReader closed;
        report = vnc::BindOffsets(FullDocument(), closed, 0, {}, table);
        CHECK(report.status == vnc::BindStatus::ReaderError);
        report = vnc::BindOffsets(FullDocument(), reader, 0, {}, table);
        CHECK(report.status == vnc::BindStatus::Ok);

        auto missing = FullDocument();
        missing.verified.erase(missing.verified.begin());
        report = vnc::BindOffsets(missing, reader, 0, relaxed, table);
        CHECK(report.status == vnc::BindStatus::MissingRequired);

        auto ambiguous = FullDocument();
        ambiguous.ambiguous = {{vnc::OffsetId::Name, {1, 2}}};
        ambiguous.verified.pop_back();
        report = vnc::BindOffsets(ambiguous, reader, 0, relaxed, table);
        CHECK(report.status == vnc::BindStatus::AmbiguousField);
    }

    {
        const vnc::FileReader garbage(std::vector<std::uint8_t>(0x100, 0x41));
        vnc::OffsetTable table;
        const auto report = vnc::BindOffsets(FullDocument(), garbage, 0, {}, table);
        CHECK(report.status == vnc::BindStatus::ReaderError);
        CHECK(!report.message.empty());
    }

    return 0;
}
