#include "vnc/pe.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <limits>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <bcrypt.h>
#else
#include <openssl/evp.h>
#endif

namespace vnc {
namespace {

constexpr std::uint64_t kMaxImageSize = 1ull << 31;
constexpr std::size_t kSectionHeaderSize = 40;
constexpr std::uint16_t kMachineAmd64 = 0x8664;
constexpr std::uint16_t kMachineI386 = 0x014c;
constexpr std::uint16_t kOptionalPe32Plus = 0x20b;
constexpr std::uint16_t kOptionalPe32 = 0x10b;

void SetError(std::string* error, const char* message) {
    if (error != nullptr) *error = message;
}

bool ResolveLayout(const IReader& reader, std::uint32_t image_size, Layout& layout,
                   std::string* error) {
    switch (layout) {
    case Layout::Auto:
        layout = reader.Size() >= image_size ? Layout::Mapped : Layout::Raw;
        return true;
    case Layout::Raw:
        return true;
    case Layout::Mapped:
        if (reader.Size() < image_size) {
            SetError(error, "reader smaller than SizeOfImage for Mapped layout");
            return false;
        }
        return true;
    }
    SetError(error, "layout desconocido");
    return false;
}

class Sha256 {
public:
    Sha256() {
#ifdef _WIN32
        ULONG object_length = 0;
        ULONG returned = 0;
        if (BCryptOpenAlgorithmProvider(&algorithm_, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0)
            return;
        if (BCryptGetProperty(algorithm_, BCRYPT_OBJECT_LENGTH,
                              reinterpret_cast<PUCHAR>(&object_length),
                              sizeof(object_length), &returned, 0) < 0 ||
            returned != sizeof(object_length))
            return;
        try {
            object_.resize(object_length);
        } catch (...) {
            return;
        }
        if (BCryptCreateHash(algorithm_, &hash_, object_.data(), object_length, nullptr, 0, 0) < 0)
            return;
        valid_ = true;
#else
        context_ = EVP_MD_CTX_new();
        valid_ = context_ != nullptr && EVP_DigestInit_ex(context_, EVP_sha256(), nullptr) == 1;
#endif
    }

    ~Sha256() {
#ifdef _WIN32
        if (hash_ != nullptr) BCryptDestroyHash(hash_);
        if (algorithm_ != nullptr) BCryptCloseAlgorithmProvider(algorithm_, 0);
#else
        if (context_ != nullptr) EVP_MD_CTX_free(context_);
#endif
    }

    Sha256(const Sha256&) = delete;
    Sha256& operator=(const Sha256&) = delete;

    [[nodiscard]] bool Valid() const noexcept { return valid_; }

    [[nodiscard]] bool Update(const void* data, std::size_t size) {
        if (!valid_ || (data == nullptr && size != 0)) return false;
#ifdef _WIN32
        auto* bytes = static_cast<PUCHAR>(const_cast<void*>(data));
        while (size != 0) {
            const ULONG amount = static_cast<ULONG>(
                std::min<std::size_t>(size, std::numeric_limits<ULONG>::max()));
            if (BCryptHashData(hash_, bytes, amount, 0) < 0) return false;
            bytes += amount;
            size -= amount;
        }
        return true;
#else
        return EVP_DigestUpdate(context_, data, size) == 1;
#endif
    }

    [[nodiscard]] bool Finish(std::array<std::uint8_t, 32>& digest) {
        if (!valid_) return false;
#ifdef _WIN32
        return BCryptFinishHash(hash_, digest.data(), static_cast<ULONG>(digest.size()), 0) >= 0;
#else
        unsigned int length = 0;
        return EVP_DigestFinal_ex(context_, digest.data(), &length) == 1 &&
               length == digest.size();
#endif
    }

private:
    bool valid_ = false;
#ifdef _WIN32
    BCRYPT_ALG_HANDLE algorithm_ = nullptr;
    BCRYPT_HASH_HANDLE hash_ = nullptr;
    std::vector<UCHAR> object_;
#else
    EVP_MD_CTX* context_ = nullptr;
#endif
};

std::string ToHex(const std::array<std::uint8_t, 32>& digest) {
    constexpr char digits[] = "0123456789abcdef";
    std::string result(digest.size() * 2, '0');
    for (std::size_t i = 0; i < digest.size(); ++i) {
        result[i * 2] = digits[digest[i] >> 4];
        result[i * 2 + 1] = digits[digest[i] & 0x0f];
    }
    return result;
}

}

bool ReadPeInfo(const IReader& reader, PeInfo& out, Layout layout, std::string* error) {
    out = {};
    if (!reader.IsOpen() || reader.Size() < 0x40) {
        SetError(error, "reader closed or smaller than a DOS header");
        return false;
    }

    std::uint16_t dos_magic = 0;
    std::uint32_t nt_offset = 0;
    if (!reader.Read(0, dos_magic) || dos_magic != 0x5A4D || !reader.Read(0x3C, nt_offset)) {
        SetError(error, "invalid DOS header");
        return false;
    }
    if (nt_offset < 0x40 || !RangeFits(nt_offset, 24, reader.Size())) {
        SetError(error, "e_lfanew out of range");
        return false;
    }

    std::uint32_t signature = 0;
    std::uint16_t machine = 0;
    std::uint16_t section_count = 0;
    std::uint32_t timestamp = 0;
    std::uint16_t optional_size = 0;
    if (!reader.Read(nt_offset, signature) || signature != 0x00004550 ||
        !reader.Read(nt_offset + 4, machine) || !reader.Read(nt_offset + 6, section_count) ||
        !reader.Read(nt_offset + 8, timestamp) || !reader.Read(nt_offset + 20, optional_size)) {
        SetError(error, "invalid NT header");
        return false;
    }

    if ((machine != kMachineAmd64 && machine != kMachineI386) || section_count == 0 ||
        section_count > 96) {
        SetError(error, "unsupported machine or section count");
        return false;
    }

    const std::uint64_t optional_offset = static_cast<std::uint64_t>(nt_offset) + 24;
    if (optional_size < 64 || !RangeFits(optional_offset, optional_size, reader.Size())) {
        SetError(error, "truncated optional header");
        return false;
    }

    std::uint16_t optional_magic = 0;
    std::uint32_t image_size = 0;
    std::uint32_t headers_size = 0;
    if (!reader.Read(optional_offset, optional_magic) ||
        !reader.Read(optional_offset + 56, image_size) ||
        !reader.Read(optional_offset + 60, headers_size)) {
        SetError(error, "cannot read optional header");
        return false;
    }
    if ((machine == kMachineAmd64 && (optional_magic != kOptionalPe32Plus || optional_size < 112)) ||
        (machine == kMachineI386 && (optional_magic != kOptionalPe32 || optional_size < 96)) ||
        image_size == 0 || image_size > kMaxImageSize || headers_size == 0 ||
        headers_size > image_size || headers_size > reader.Size()) {
        SetError(error, "inconsistent optional header size or format");
        return false;
    }

    if (!ResolveLayout(reader, image_size, layout, error)) return false;

    const std::uint64_t section_table = optional_offset + optional_size;
    const std::uint64_t table_bytes =
        static_cast<std::uint64_t>(section_count) * kSectionHeaderSize;
    if (!RangeFits(section_table, table_bytes, reader.Size()) || section_table > headers_size ||
        table_bytes > headers_size - section_table) {
        SetError(error, "section table truncated or beyond SizeOfHeaders");
        return false;
    }

    PeInfo parsed;
    parsed.machine = machine;
    parsed.section_count = section_count;
    parsed.timestamp = timestamp;
    parsed.size_of_image = image_size;
    parsed.size_of_headers = headers_size;
    parsed.nt_offset = nt_offset;
    parsed.layout = layout;
    parsed.sections.reserve(section_count);

    const bool mapped = layout == Layout::Mapped;
    for (std::uint16_t index = 0; index < section_count; ++index) {
        std::array<std::uint8_t, kSectionHeaderSize> raw{};
        const std::uint64_t entry = section_table +
            static_cast<std::uint64_t>(index) * kSectionHeaderSize;
        if (!reader.Read(entry, raw.data(), raw.size())) {
            SetError(error, "cannot read a section entry");
            return false;
        }

        std::size_t name_length = 0;
        while (name_length < 8 && raw[name_length] != 0) ++name_length;

        Section section;
        section.name.assign(reinterpret_cast<const char*>(raw.data()), name_length);
        std::uint32_t raw_pointer = 0;
        std::memcpy(&section.virtual_size, raw.data() + 8, sizeof(std::uint32_t));
        std::memcpy(&section.rva, raw.data() + 12, sizeof(std::uint32_t));
        std::memcpy(&section.raw_size, raw.data() + 16, sizeof(std::uint32_t));
        std::memcpy(&raw_pointer, raw.data() + 20, sizeof(std::uint32_t));
        std::memcpy(&section.characteristics, raw.data() + 36, sizeof(std::uint32_t));

        const std::uint64_t virtual_span = section.Size();
        if (section.rva > image_size || virtual_span > image_size - section.rva) {
            SetError(error, "section beyond SizeOfImage");
            return false;
        }

        section.addr = mapped ? section.rva : raw_pointer;
        const std::uint64_t available_span = mapped ? virtual_span : section.raw_size;
        if (!RangeFits(section.addr, available_span, reader.Size())) {
            SetError(error, "section content outside file or dump");
            return false;
        }
        if (!mapped) section.virtual_size = section.raw_size;
        parsed.sections.push_back(std::move(section));
    }

    out = std::move(parsed);
    if (error != nullptr) error->clear();
    return true;
}

std::vector<Section> Sections(const IReader& reader, Layout layout) {
    PeInfo info;
    if (!ReadPeInfo(reader, info, layout)) return {};
    return std::move(info.sections);
}

bool ComputeFingerprint(const IReader& reader, std::string& hex, Layout layout) {
    PeInfo info;
    if (!ReadPeInfo(reader, info, layout)) return false;

    Sha256 hash;
    if (!hash.Valid()) return false;

    std::vector<std::uint8_t> buffer(64 * 1024);
    std::uint64_t header_offset = 0;
    while (header_offset < info.size_of_headers) {
        const auto amount = static_cast<std::size_t>(
            std::min<std::uint64_t>(buffer.size(), info.size_of_headers - header_offset));
        if (!reader.Read(header_offset, buffer.data(), amount) ||
            !hash.Update(buffer.data(), amount))
            return false;
        header_offset += amount;
    }

    for (const auto& section : info.sections) {
        std::array<std::uint8_t, 8> name{};
        NormalizeSectionName(section.name, name);
        if (!hash.Update(name.data(), name.size())) return false;

        std::uint64_t consumed = 0;
        const std::uint64_t span = section.Size();
        if (!RangeFits(section.addr, span, reader.Size())) return false;
        while (consumed < span) {
            const auto amount = static_cast<std::size_t>(
                std::min<std::uint64_t>(buffer.size(), span - consumed));
            if (!reader.Read(section.addr + consumed, buffer.data(), amount) ||
                !hash.Update(buffer.data(), amount))
                return false;
            consumed += amount;
        }
    }

    std::array<std::uint8_t, 32> digest{};
    if (!hash.Finish(digest)) return false;
    hex = ToHex(digest);
    return true;
}

}
