#include "vnc/offsets.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <charconv>
#include <chrono>
#include <fstream>
#include <limits>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace vnc {
namespace {

constexpr std::array<OffsetMeta, kOffsetCount> kFields{{
    {OffsetId::FakeDataModel, "FakeDataModel", true, true},
    {OffsetId::RealDataModel, "RealDataModel", true, true},
    {OffsetId::VisualEngine, "VisualEngine", true, true},
    {OffsetId::Children, "Children", false, true},
    {OffsetId::Name, "Name", false, true},
    {OffsetId::Parent, "Parent", false, false},
    {OffsetId::ClassDescriptor, "ClassDescriptor", false, false},
    {OffsetId::LocalPlayer, "LocalPlayer", false, false},
    {OffsetId::Character, "Character", false, false},
    {OffsetId::Primitive, "Primitive", false, false},
    {OffsetId::Position, "Position", false, false},
    {OffsetId::Humanoid, "Humanoid", false, false},
    {OffsetId::Health, "Health", false, false},
}};

std::atomic<std::uint64_t> g_temp_counter{0};

void SetError(std::string* error, std::string message) {
    if (error != nullptr) *error = std::move(message);
}

std::string ToLower(std::string value) {
    for (char& ch : value) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return value;
}

bool IsSha256(std::string_view value) {
    if (value.empty()) return true;
    if (value.size() != 64) return false;
    return std::all_of(value.begin(), value.end(), [](char ch) {
        return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F');
    });
}

struct JsonValue {
    using Array = std::vector<JsonValue>;
    using Object = std::map<std::string, JsonValue>;
    using Storage = std::variant<std::nullptr_t, bool, std::uint64_t, std::string, Array, Object>;
    Storage value = nullptr;

    JsonValue() = default;
    JsonValue(std::nullptr_t) : value(nullptr) {}
    JsonValue(bool v) : value(v) {}
    JsonValue(std::uint64_t v) : value(v) {}
    JsonValue(std::string v) : value(std::move(v)) {}
    JsonValue(const char* v) : value(std::string(v)) {}
    JsonValue(Array v) : value(std::move(v)) {}
    JsonValue(Object v) : value(std::move(v)) {}

    [[nodiscard]] bool IsObject() const { return std::holds_alternative<Object>(value); }
    [[nodiscard]] bool IsArray() const { return std::holds_alternative<Array>(value); }
    [[nodiscard]] bool IsString() const { return std::holds_alternative<std::string>(value); }
    [[nodiscard]] bool IsUnsigned() const { return std::holds_alternative<std::uint64_t>(value); }
    [[nodiscard]] const Object& AsObject() const { return std::get<Object>(value); }
    [[nodiscard]] const Array& AsArray() const { return std::get<Array>(value); }
    [[nodiscard]] const std::string& AsString() const { return std::get<std::string>(value); }
    [[nodiscard]] std::uint64_t AsUnsigned() const { return std::get<std::uint64_t>(value); }
};

class JsonParser {
public:
    explicit JsonParser(std::string input) : input_(std::move(input)) {}

    JsonValue Parse() {
        SkipWhitespace();
        JsonValue result = ParseValue();
        SkipWhitespace();
        if (position_ != input_.size()) Fail("trailing content after JSON");
        return result;
    }

private:
    std::string input_;
    std::size_t position_ = 0;

    [[noreturn]] void Fail(const char* message) const {
        throw std::runtime_error(std::string(message) + " at byte " + std::to_string(position_));
    }

    void SkipWhitespace() {
        while (position_ < input_.size()) {
            const char ch = input_[position_];
            if (ch != ' ' && ch != '\t' && ch != '\r' && ch != '\n') break;
            ++position_;
        }
    }

    bool Consume(char expected) {
        SkipWhitespace();
        if (position_ < input_.size() && input_[position_] == expected) {
            ++position_;
            return true;
        }
        return false;
    }

    static void AppendUtf8(std::string& output, std::uint32_t codepoint) {
        if (codepoint <= 0x7F) output.push_back(static_cast<char>(codepoint));
        else if (codepoint <= 0x7FF) {
            output.push_back(static_cast<char>(0xC0 | (codepoint >> 6)));
            output.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
        } else if (codepoint <= 0xFFFF) {
            output.push_back(static_cast<char>(0xE0 | (codepoint >> 12)));
            output.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F)));
            output.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
        } else {
            output.push_back(static_cast<char>(0xF0 | (codepoint >> 18)));
            output.push_back(static_cast<char>(0x80 | ((codepoint >> 12) & 0x3F)));
            output.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F)));
            output.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
        }
    }

    std::uint32_t ParseHex4() {
        if (position_ + 4 > input_.size()) Fail("incomplete unicode escape");
        std::uint32_t result = 0;
        for (int i = 0; i < 4; ++i) {
            const char ch = input_[position_++];
            result <<= 4;
            if (ch >= '0' && ch <= '9') result |= static_cast<std::uint32_t>(ch - '0');
            else if (ch >= 'a' && ch <= 'f') result |= static_cast<std::uint32_t>(ch - 'a' + 10);
            else if (ch >= 'A' && ch <= 'F') result |= static_cast<std::uint32_t>(ch - 'A' + 10);
            else Fail("invalid unicode digit");
        }
        return result;
    }

    std::string ParseString() {
        if (!Consume('"')) Fail("expected string");
        std::string result;
        while (position_ < input_.size()) {
            const unsigned char ch = static_cast<unsigned char>(input_[position_++]);
            if (ch == '"') return result;
            if (ch < 0x20) Fail("control character in string");
            if (ch != '\\') {
                result.push_back(static_cast<char>(ch));
                continue;
            }
            if (position_ >= input_.size()) Fail("incomplete escape");
            const char escape = input_[position_++];
            switch (escape) {
            case '"': result.push_back('"'); break;
            case '\\': result.push_back('\\'); break;
            case '/': result.push_back('/'); break;
            case 'b': result.push_back('\b'); break;
            case 'f': result.push_back('\f'); break;
            case 'n': result.push_back('\n'); break;
            case 'r': result.push_back('\r'); break;
            case 't': result.push_back('\t'); break;
            case 'u': {
                std::uint32_t cp = ParseHex4();
                if (cp >= 0xD800 && cp <= 0xDBFF) {
                    if (position_ + 2 > input_.size() || input_[position_] != '\\' ||
                        input_[position_ + 1] != 'u')
                        Fail("invalid surrogate pair");
                    position_ += 2;
                    const std::uint32_t low = ParseHex4();
                    if (low < 0xDC00 || low > 0xDFFF) Fail("invalid surrogate pair");
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                }
                AppendUtf8(result, cp);
                break;
            }
            default: Fail("invalid JSON escape");
            }
        }
        Fail("unterminated string");
    }

    JsonValue ParseNumber() {
        SkipWhitespace();
        const std::size_t start = position_;
        if (position_ < input_.size() && input_[position_] == '-')
            Fail("expected unsigned integer");
        while (position_ < input_.size() && input_[position_] >= '0' && input_[position_] <= '9')
            ++position_;
        if (start == position_) Fail("invalid number");
        std::uint64_t value = 0;
        const auto parsed =
            std::from_chars(input_.data() + start, input_.data() + position_, value);
        if (parsed.ec != std::errc{} || parsed.ptr != input_.data() + position_)
            Fail("integer out of range");
        return JsonValue(value);
    }

    JsonValue ParseValue() {
        SkipWhitespace();
        if (position_ >= input_.size()) Fail("missing JSON value");
        const char ch = input_[position_];
        if (ch == '"') return JsonValue(ParseString());
        if (ch == '{') {
            ++position_;
            JsonValue::Object object;
            SkipWhitespace();
            if (Consume('}')) return JsonValue(std::move(object));
            for (;;) {
                const std::string key = ParseString();
                if (!Consume(':')) Fail("missing ':' in object");
                auto [it, inserted] = object.emplace(key, ParseValue());
                (void)it;
                if (!inserted) Fail("duplicate JSON key");
                if (Consume('}')) break;
                if (!Consume(',')) Fail("missing ',' in object");
            }
            return JsonValue(std::move(object));
        }
        if (ch == '[') {
            ++position_;
            JsonValue::Array array;
            SkipWhitespace();
            if (Consume(']')) return JsonValue(std::move(array));
            for (;;) {
                array.push_back(ParseValue());
                if (Consume(']')) break;
                if (!Consume(',')) Fail("missing ',' in array");
            }
            return JsonValue(std::move(array));
        }
        if (ch >= '0' && ch <= '9') return ParseNumber();
        if (input_.compare(position_, 4, "true") == 0) {
            position_ += 4;
            return JsonValue(true);
        }
        if (input_.compare(position_, 5, "false") == 0) {
            position_ += 5;
            return JsonValue(false);
        }
        if (input_.compare(position_, 4, "null") == 0) {
            position_ += 4;
            return JsonValue(nullptr);
        }
        Fail("unsupported JSON value");
    }
};

void AppendEscaped(std::ostringstream& output, std::string_view value) {
    output << '"';
    constexpr char hex[] = "0123456789abcdef";
    for (const char raw : value) {
        const auto ch = static_cast<unsigned char>(raw);
        switch (ch) {
        case '"': output << "\\\""; break;
        case '\\': output << "\\\\"; break;
        case '\b': output << "\\b"; break;
        case '\f': output << "\\f"; break;
        case '\n': output << "\\n"; break;
        case '\r': output << "\\r"; break;
        case '\t': output << "\\t"; break;
        default:
            if (ch < 0x20) output << "\\u00" << hex[ch >> 4] << hex[ch & 0x0F];
            else output << static_cast<char>(ch);
        }
    }
    output << '"';
}

void Serialize(std::ostringstream& output, const JsonValue& value, unsigned depth) {
    const std::string indent(depth * 2, ' ');
    const std::string child_indent((depth + 1) * 2, ' ');
    if (std::holds_alternative<std::nullptr_t>(value.value))
        output << "null";
    else if (const auto* boolean = std::get_if<bool>(&value.value))
        output << (*boolean ? "true" : "false");
    else if (const auto* number = std::get_if<std::uint64_t>(&value.value))
        output << *number;
    else if (const auto* string = std::get_if<std::string>(&value.value))
        AppendEscaped(output, *string);
    else if (const auto* array = std::get_if<JsonValue::Array>(&value.value)) {
        output << '[';
        if (!array->empty()) {
            output << '\n';
            for (std::size_t i = 0; i < array->size(); ++i) {
                output << child_indent;
                Serialize(output, (*array)[i], depth + 1);
                if (i + 1 != array->size()) output << ',';
                output << '\n';
            }
            output << indent;
        }
        output << ']';
    } else {
        const auto& object = std::get<JsonValue::Object>(value.value);
        output << '{';
        if (!object.empty()) {
            output << '\n';
            std::size_t index = 0;
            for (const auto& [key, item] : object) {
                output << child_indent;
                AppendEscaped(output, key);
                output << ": ";
                Serialize(output, item, depth + 1);
                if (++index != object.size()) output << ',';
                output << '\n';
            }
            output << indent;
        }
        output << '}';
    }
}

std::filesystem::path MakeTemporaryPath(const std::filesystem::path& target) {
    const auto tick =
        static_cast<std::uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
    const auto counter = g_temp_counter.fetch_add(1, std::memory_order_relaxed);
    auto temporary = target;
    temporary += ".tmp." + std::to_string(tick) + "." + std::to_string(counter);
    return temporary;
}

bool WriteAndFlush(const std::filesystem::path& path, std::string_view content) {
#ifdef _WIN32
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    std::size_t total = 0;
    bool success = true;
    while (total < content.size()) {
        const DWORD amount = static_cast<DWORD>(
            std::min<std::size_t>(content.size() - total, std::numeric_limits<DWORD>::max()));
        DWORD written = 0;
        if (!WriteFile(file, content.data() + total, amount, &written, nullptr) || written == 0) {
            success = false;
            break;
        }
        total += written;
    }
    if (success) success = FlushFileBuffers(file) != FALSE;
    CloseHandle(file);
    return success;
#else
    std::ofstream output(path, std::ios::binary | std::ios::out);
    if (!output) return false;
    output.write(content.data(), static_cast<std::streamsize>(content.size()));
    output.flush();
    return output.good();
#endif
}

bool ReplaceAtomically(const std::filesystem::path& temporary,
                       const std::filesystem::path& destination, std::string* error) {
#ifdef _WIN32
    if (!MoveFileExW(temporary.c_str(), destination.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        SetError(error, "MoveFileExW could not replace the JSON");
        return false;
    }
#else
    std::error_code ec;
    std::filesystem::rename(temporary, destination, ec);
    if (ec) {
        SetError(error, "rename: " + ec.message());
        return false;
    }
#endif
    return true;
}

const JsonValue* Find(const JsonValue::Object& object, std::string_view key) {
    const auto it = object.find(std::string(key));
    return it == object.end() ? nullptr : &it->second;
}

LoadStatus ReadEntryMap(const JsonValue& source, std::vector<OffsetEntry>& destination,
                        std::string* error) {
    if (!source.IsObject()) {
        SetError(error, "offset section must be an object");
        return LoadStatus::ParseError;
    }
    std::array<bool, kOffsetCount> seen{};
    for (const auto& [key, value] : source.AsObject()) {
        const auto field = ParseOffsetName(key);
        if (!field) {
            SetError(error, "unknown offset field: " + key);
            return LoadStatus::InvalidField;
        }
        const std::size_t index = static_cast<std::size_t>(*field);
        if (seen[index]) {
            SetError(error, "duplicate offset field: " + key);
            return LoadStatus::DuplicateField;
        }
        seen[index] = true;

        const JsonValue* number = &value;
        if (value.IsObject()) number = Find(value.AsObject(), "value");
        if (number == nullptr || !number->IsUnsigned()) {
            SetError(error, "offset value must be an unsigned integer: " + key);
            return LoadStatus::InvalidField;
        }
        destination.push_back({*field, number->AsUnsigned()});
    }
    return LoadStatus::Ok;
}

void AppendEntry(JsonValue::Object& object, OffsetId id, std::uint64_t value) {
    const auto name = OffsetName(id);
    if (!name.empty()) object.emplace(std::string(name), JsonValue(value));
}

}

const std::array<OffsetMeta, kOffsetCount>& OffsetFields() noexcept { return kFields; }

std::string_view OffsetName(OffsetId id) noexcept {
    for (const auto& meta : kFields)
        if (meta.id == id) return meta.name;
    return {};
}

std::optional<OffsetId> ParseOffsetName(std::string_view name) noexcept {
    for (const auto& meta : kFields)
        if (meta.name == name) return meta.id;
    return std::nullopt;
}

LoadStatus ParseOffsets(std::string_view json, OffsetDocument& document, std::string* error) {
    try {
        const JsonValue root_value = JsonParser(std::string(json)).Parse();
        if (!root_value.IsObject()) {
            SetError(error, "JSON root must be an object");
            return LoadStatus::ParseError;
        }
        const auto& root = root_value.AsObject();

        const auto* schema = Find(root, "schema");
        if (schema == nullptr) {
            SetError(error, "missing schema");
            return LoadStatus::ParseError;
        }
        if (!schema->IsUnsigned() || schema->AsUnsigned() != kOffsetSchema) {
            SetError(error, "unsupported schema (expected 1)");
            return LoadStatus::UnsupportedSchema;
        }

        const auto* build = Find(root, "build");
        if (build == nullptr || !build->IsObject()) {
            SetError(error, "missing build object");
            return LoadStatus::ParseError;
        }

        OffsetDocument parsed;
        const auto& build_object = build->AsObject();
        if (const auto* value = Find(build_object, "module")) {
            if (!value->IsString()) {
                SetError(error, "build.module must be a string");
                return LoadStatus::ParseError;
            }
            parsed.module = value->AsString();
        }
        if (const auto* value = Find(build_object, "size_of_image")) {
            if (!value->IsUnsigned()) {
                SetError(error, "size_of_image must be an unsigned integer");
                return LoadStatus::ParseError;
            }
            parsed.size_of_image = value->AsUnsigned();
        }
        if (const auto* value = Find(build_object, "timestamp")) {
            if (!value->IsUnsigned() ||
                value->AsUnsigned() > std::numeric_limits<std::uint32_t>::max()) {
                SetError(error, "timestamp out of range");
                return LoadStatus::ParseError;
            }
            parsed.timestamp = static_cast<std::uint32_t>(value->AsUnsigned());
        }
        if (const auto* value = Find(build_object, "fingerprint")) {
            if (!value->IsString()) {
                SetError(error, "fingerprint must be a string");
                return LoadStatus::ParseError;
            }
            parsed.fingerprint = ToLower(value->AsString());
        }
        if (!IsSha256(parsed.fingerprint)) {
            SetError(error, "fingerprint must be 64 hex characters");
            return LoadStatus::InvalidFingerprint;
        }

        bool has_section = false;
        if (const auto* verified = Find(root, "verified")) {
            const auto status = ReadEntryMap(*verified, parsed.verified, error);
            if (status != LoadStatus::Ok) return status;
            has_section = true;
        }
        for (const char* legacy : {"globals", "offsets"}) {
            const auto* section = Find(root, legacy);
            if (section == nullptr) continue;
            const auto status = ReadEntryMap(*section, parsed.verified, error);
            if (status != LoadStatus::Ok) return status;
            has_section = true;
        }
        if (!has_section) {
            SetError(error, "missing verified/globals/offsets section");
            return LoadStatus::ParseError;
        }

        {
            std::array<bool, kOffsetCount> seen{};
            for (const auto& entry : parsed.verified) {
                const std::size_t index = static_cast<std::size_t>(entry.id);
                if (seen[index]) {
                    SetError(error, "duplicate offset field: " +
                                        std::string(OffsetName(entry.id)));
                    return LoadStatus::DuplicateField;
                }
                seen[index] = true;
            }
        }

        if (const auto* candidate = Find(root, "candidate")) {
            const auto status = ReadEntryMap(*candidate, parsed.candidate, error);
            if (status != LoadStatus::Ok) return status;
        }

        if (const auto* ambiguous = Find(root, "ambiguous")) {
            if (!ambiguous->IsArray()) {
                SetError(error, "ambiguous must be an array");
                return LoadStatus::ParseError;
            }
            for (const auto& item : ambiguous->AsArray()) {
                if (!item.IsObject()) {
                    SetError(error, "ambiguous entry must be an object");
                    return LoadStatus::ParseError;
                }
                const auto* name = Find(item.AsObject(), "name");
                const auto* values = Find(item.AsObject(), "candidates");
                if (name == nullptr || !name->IsString() || values == nullptr ||
                    !values->IsArray()) {
                    SetError(error, "invalid ambiguous entry");
                    return LoadStatus::ParseError;
                }
                const auto field = ParseOffsetName(name->AsString());
                if (!field) continue;
                AmbiguousEntry entry;
                entry.id = *field;
                for (const auto& value : values->AsArray()) {
                    if (!value.IsUnsigned()) {
                        SetError(error, "ambiguous candidate must be unsigned");
                        return LoadStatus::ParseError;
                    }
                    entry.candidates.push_back(value.AsUnsigned());
                }
                parsed.ambiguous.push_back(std::move(entry));
            }
        }

        document = std::move(parsed);
        if (error != nullptr) error->clear();
        return LoadStatus::Ok;
    } catch (const std::exception& exception) {
        SetError(error, exception.what());
        return LoadStatus::ParseError;
    }
}

LoadStatus LoadOffsets(const std::filesystem::path& path, OffsetDocument& document,
                       std::string* error) {
    std::error_code ec;
    const auto length = std::filesystem::file_size(path, ec);
    if (ec) {
        SetError(error, "cannot stat JSON: " + path.string());
        return LoadStatus::IoError;
    }
    if (length > 16ull * 1024 * 1024) {
        SetError(error, "JSON larger than 16 MiB");
        return LoadStatus::IoError;
    }

    std::ifstream input(path, std::ios::binary);
    if (!input) {
        SetError(error, "cannot open JSON: " + path.string());
        return LoadStatus::IoError;
    }
    const std::string content((std::istreambuf_iterator<char>(input)),
                              std::istreambuf_iterator<char>());
    return ParseOffsets(content, document, error);
}

bool SaveOffsetsAtomic(const std::filesystem::path& path, const OffsetDocument& document,
                       std::string* error) {
    std::filesystem::path temporary;
    try {
        if (path.empty()) {
            SetError(error, "empty output path");
            return false;
        }
        const std::string fingerprint = ToLower(document.fingerprint);
        if (!IsSha256(fingerprint)) {
            SetError(error, "fingerprint must be 64 hex characters");
            return false;
        }

        JsonValue::Object build{
            {"module", JsonValue(document.module)},
            {"size_of_image", JsonValue(document.size_of_image)},
            {"timestamp", JsonValue(static_cast<std::uint64_t>(document.timestamp))},
            {"fingerprint", JsonValue(fingerprint)},
        };
        JsonValue::Array ambiguous;
        for (const auto& entry : document.ambiguous) {
            const auto name = OffsetName(entry.id);
            if (name.empty()) throw std::runtime_error("invalid ambiguous id");
            JsonValue::Array candidates;
            for (const auto candidate : entry.candidates) candidates.emplace_back(candidate);
            ambiguous.emplace_back(JsonValue::Object{
                {"name", JsonValue(std::string(name))},
                {"candidates", JsonValue(std::move(candidates))},
            });
        }
        JsonValue::Object verified;
        for (const auto& entry : document.verified) AppendEntry(verified, entry.id, entry.value);
        JsonValue::Object candidate;
        for (const auto& entry : document.candidate) AppendEntry(candidate, entry.id, entry.value);

        JsonValue::Object root{
            {"ambiguous", JsonValue(std::move(ambiguous))},
            {"build", JsonValue(std::move(build))},
            {"candidate", JsonValue(std::move(candidate))},
            {"schema", JsonValue(static_cast<std::uint64_t>(kOffsetSchema))},
            {"verified", JsonValue(std::move(verified))},
        };
        std::ostringstream output;
        Serialize(output, JsonValue(std::move(root)), 0);
        output << '\n';
        const std::string content = output.str();

        temporary = MakeTemporaryPath(path);
        if (!WriteAndFlush(temporary, content)) {
            SetError(error, "cannot write and flush the temporary file");
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            return false;
        }
        if (!ReplaceAtomically(temporary, path, error)) {
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            return false;
        }
        if (error != nullptr) error->clear();
        return true;
    } catch (const std::exception& exception) {
        if (!temporary.empty()) {
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
        }
        SetError(error, exception.what());
        return false;
    }
}

OffsetTable::BuildStatus OffsetTable::Build(const OffsetDocument& document, OffsetTable& table,
                                            bool allow_degraded, std::string* error) {
    table = OffsetTable{};

    std::array<std::uint64_t, kOffsetCount> ambiguous_values{};
    std::array<bool, kOffsetCount> has_ambiguous{};
    for (const auto& entry : document.ambiguous) {
        const std::size_t index = static_cast<std::size_t>(entry.id);
        has_ambiguous[index] = true;
        table.ambiguous_.push_back(entry);
        if (entry.candidates.size() == 1) ambiguous_values[index] = entry.candidates.front();
    }

    for (const auto& entry : document.verified) {
        const std::size_t index = static_cast<std::size_t>(entry.id);
        table.values_[index] = entry.value;
        table.present_[index] = true;
    }

    std::size_t missing_required = 0;
    for (const auto& meta : kFields) {
        const std::size_t index = static_cast<std::size_t>(meta.id);
        if (table.present_[index]) continue;

        if (allow_degraded) {
            const auto candidate = std::find_if(document.candidate.begin(),
                                                document.candidate.end(), [&](const OffsetEntry& entry) {
                                                    return entry.id == meta.id;
                                                });
            if (candidate != document.candidate.end()) {
                table.values_[index] = candidate->value;
                table.present_[index] = true;
                table.degraded_ = true;
                continue;
            }
            if (has_ambiguous[index] && ambiguous_values[index] != 0) {
                table.values_[index] = ambiguous_values[index];
                table.present_[index] = true;
                table.degraded_ = true;
                continue;
            }
        }

        table.missing_.push_back(std::string(meta.name));
        if (meta.required) {
            ++missing_required;
            table.degraded_ = true;
        }
    }


    for (const auto& entry : document.ambiguous) {
        if (entry.candidates.size() > 1) {
            SetError(error, "ambiguous offset: " + std::string(OffsetName(entry.id)));
            return BuildStatus::AmbiguousFields;
        }
    }
    if (missing_required != 0) {
        SetError(error, "missing required offsets: " + table.missing_.front());
        return BuildStatus::MissingRequired;
    }
    for (const auto& entry : document.ambiguous) {
        if (entry.candidates.size() > 1) {
            SetError(error, "ambiguous offset: " + std::string(OffsetName(entry.id)));
            return BuildStatus::AmbiguousFields;
        }
    }
    if (error != nullptr) error->clear();
    return BuildStatus::Ok;
}

std::optional<std::uint64_t> OffsetTable::Get(OffsetId id) const noexcept {
    const std::size_t index = static_cast<std::size_t>(id);
    if (index >= kOffsetCount || !present_[index]) return std::nullopt;
    return values_[index];
}

std::uint64_t OffsetTable::Require(OffsetId id) const {
    const auto value = Get(id);
    if (!value) {
        const auto name = OffsetName(id);
        throw std::runtime_error("missing offset: " + std::string(name.empty() ? "?" : name));
    }
    return *value;
}

BindReport BindOffsets(const OffsetDocument& document, const IReader& reader,
                       std::uint64_t module_base, const BindOptions& options,
                       OffsetTable& table) {
    BindReport report;
    if (!reader.IsOpen()) {
        report.status = BindStatus::ReaderError;
        report.message = "reader is closed";
        return report;
    }
    if (options.require_fingerprint && document.fingerprint.empty()) {
        report.status = BindStatus::FingerprintError;
        report.message = "document has no fingerprint to verify against";
        return report;
    }

    const ShiftedReader module(reader, module_base);
    PeInfo info;
    std::string error;
    if (!ReadPeInfo(module, info, Layout::Mapped, &error)) {
        report.status = BindStatus::ReaderError;
        report.message = "cannot read module headers: " + error;
        return report;
    }

    if (document.timestamp != 0 && info.timestamp != document.timestamp) {
        report.status = BindStatus::TimestampMismatch;
        report.message = "timestamp mismatch";
        return report;
    }
    if (info.size_of_image != document.size_of_image) {
        report.status = BindStatus::SizeMismatch;
        report.message = "SizeOfImage mismatch";
        return report;
    }

    if (options.require_fingerprint) {
        std::string live;
        if (!ComputeFingerprint(module, live, Layout::Mapped)) {
            report.status = BindStatus::FingerprintError;
            report.message = "cannot compute live fingerprint";
            return report;
        }
        if (ToLower(document.fingerprint) != live) {
            report.status = BindStatus::FingerprintMismatch;
            report.message = "fingerprint mismatch";
            return report;
        }
    }

    switch (OffsetTable::Build(document, table, options.allow_degraded, &error)) {
    case OffsetTable::BuildStatus::Ok: break;
    case OffsetTable::BuildStatus::MissingRequired:
        report.status = BindStatus::MissingRequired;
        report.message = error;
        return report;
    case OffsetTable::BuildStatus::AmbiguousFields:
        report.status = BindStatus::AmbiguousField;
        report.message = error;
        return report;
    }

    report.status = BindStatus::Ok;
    report.degraded = table.IsDegraded();
    return report;
}

}
