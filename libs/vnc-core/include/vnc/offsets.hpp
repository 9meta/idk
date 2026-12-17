#pragma once

#include "vnc/pe.hpp"
#include "vnc/reader.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace vnc {

enum class OffsetId : std::uint32_t {
    FakeDataModel,
    RealDataModel,
    VisualEngine,
    Children,
    Name,
    Parent,
    ClassDescriptor,
    LocalPlayer,
    Character,
    Primitive,
    Position,
    Humanoid,
    Health,
    Count,
};

inline constexpr std::size_t kOffsetCount = static_cast<std::size_t>(OffsetId::Count);

struct OffsetMeta {
    OffsetId id;
    std::string_view name;

    bool is_global;

    bool required;
};

[[nodiscard]] const std::array<OffsetMeta, kOffsetCount>& OffsetFields() noexcept;
[[nodiscard]] std::string_view OffsetName(OffsetId id) noexcept;
[[nodiscard]] std::optional<OffsetId> ParseOffsetName(std::string_view name) noexcept;

struct OffsetEntry {
    OffsetId id{};
    std::uint64_t value = 0;

    [[nodiscard]] bool operator==(const OffsetEntry&) const = default;
};

struct AmbiguousEntry {
    OffsetId id{};
    std::vector<std::uint64_t> candidates;

    [[nodiscard]] bool operator==(const AmbiguousEntry&) const = default;
};

struct OffsetDocument {
    std::string module;
    std::uint64_t size_of_image = 0;
    std::uint32_t timestamp = 0;

    std::string fingerprint;
    std::vector<OffsetEntry> verified;
    std::vector<OffsetEntry> candidate;
    std::vector<AmbiguousEntry> ambiguous;
};

inline constexpr std::uint32_t kOffsetSchema = 1;

enum class LoadStatus {
    Ok,
    IoError,
    ParseError,
    UnsupportedSchema,
    InvalidFingerprint,
    InvalidField,
    DuplicateField,
};

[[nodiscard]] LoadStatus LoadOffsets(const std::filesystem::path& path,
                                     OffsetDocument& document, std::string* error = nullptr);
[[nodiscard]] LoadStatus ParseOffsets(std::string_view json, OffsetDocument& document,
                                      std::string* error = nullptr);

[[nodiscard]] bool SaveOffsetsAtomic(const std::filesystem::path& path,
                                     const OffsetDocument& document,
                                     std::string* error = nullptr);

class OffsetTable {
public:
    enum class BuildStatus { Ok, MissingRequired, AmbiguousFields };

    [[nodiscard]] static BuildStatus Build(const OffsetDocument& document,
                                           OffsetTable& table,
                                           bool allow_degraded = false,
                                           std::string* error = nullptr);

    [[nodiscard]] std::optional<std::uint64_t> Get(OffsetId id) const noexcept;
    [[nodiscard]] std::uint64_t Require(OffsetId id) const;

    [[nodiscard]] bool IsDegraded() const noexcept { return degraded_; }
    [[nodiscard]] const std::vector<std::string>& Missing() const noexcept { return missing_; }
    [[nodiscard]] const std::vector<AmbiguousEntry>& Ambiguous() const noexcept {
        return ambiguous_;
    }

private:
    std::array<std::uint64_t, kOffsetCount> values_{};
    std::array<bool, kOffsetCount> present_{};
    bool degraded_ = false;
    std::vector<std::string> missing_;
    std::vector<AmbiguousEntry> ambiguous_;
};

enum class BindStatus {
    Ok,
    ReaderError,
    TimestampMismatch,
    SizeMismatch,
    FingerprintError,
    FingerprintMismatch,
    MissingRequired,
    AmbiguousField,
};

struct BindOptions {

    bool require_fingerprint = true;

    bool allow_degraded = false;
};

struct BindReport {
    BindStatus status = BindStatus::Ok;
    bool degraded = false;
    std::string message;
};

[[nodiscard]] BindReport BindOffsets(const OffsetDocument& document,
                                     const IReader& reader,
                                     std::uint64_t module_base,
                                     const BindOptions& options,
                                     OffsetTable& table);

}
