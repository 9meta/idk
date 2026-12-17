#pragma once

#include "vnc/pe.hpp"
#include "vnc/reader.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <vector>

namespace fixture {

template <class T>
void Put(std::vector<std::uint8_t>& bytes, std::size_t offset, T value) {
    std::memcpy(bytes.data() + offset, &value, sizeof(value));
}

inline void PutBytes(std::vector<std::uint8_t>& bytes, std::size_t offset,
                     const void* source, std::size_t length) {
    std::memcpy(bytes.data() + offset, source, length);
}

inline vnc::FileReader MakeMappedPe() {
    std::vector<std::uint8_t> bytes(0x3000, 0);
    Put<std::uint16_t>(bytes, 0, 0x5A4D);
    Put<std::uint32_t>(bytes, 0x3C, 0x80);
    Put<std::uint32_t>(bytes, 0x80, 0x00004550);
    Put<std::uint16_t>(bytes, 0x84, 0x8664);
    Put<std::uint16_t>(bytes, 0x86, 2);
    Put<std::uint32_t>(bytes, 0x88, 0x12345678);
    Put<std::uint16_t>(bytes, 0x94, 0xF0);
    Put<std::uint16_t>(bytes, 0x98, 0x20B);
    Put<std::uint32_t>(bytes, 0x98 + 56, 0x3000);
    Put<std::uint32_t>(bytes, 0x98 + 60, 0x400);

    constexpr std::size_t table = 0x80 + 24 + 0xF0;
    PutBytes(bytes, table, ".text", 5);
    Put<std::uint32_t>(bytes, table + 8, 0x200);
    Put<std::uint32_t>(bytes, table + 12, 0x1000);
    Put<std::uint32_t>(bytes, table + 16, 0x200);
    Put<std::uint32_t>(bytes, table + 20, 0x400);
    Put<std::uint32_t>(bytes, table + 36, 0x60000020);

    const std::size_t data = table + 40;
    PutBytes(bytes, data, ".data", 5);
    Put<std::uint32_t>(bytes, data + 8, 0x300);
    Put<std::uint32_t>(bytes, data + 12, 0x2000);
    Put<std::uint32_t>(bytes, data + 16, 0x300);
    Put<std::uint32_t>(bytes, data + 20, 0x600);
    Put<std::uint32_t>(bytes, data + 36, 0xC0000040);

    constexpr std::array<std::uint8_t, 6> signature{0xDE, 0xAD, 0xBE, 0xEF, 0x11, 0x22};
    PutBytes(bytes, 0x2050, signature.data(), signature.size());
    return vnc::FileReader(std::move(bytes));
}

inline vnc::FileReader MakeRawPe() {
    const auto mapped = MakeMappedPe();
    std::vector<std::uint8_t> raw(0x900, 0);
    std::copy_n(mapped.Bytes().data(), 0x400, raw.data());
    std::copy_n(mapped.Bytes().data() + 0x1000, 0x200, raw.data() + 0x400);
    std::copy_n(mapped.Bytes().data() + 0x2000, 0x300, raw.data() + 0x600);
    constexpr std::size_t table = 0x80 + 24 + 0xF0;
    Put<std::uint32_t>(raw, table + 20, 0x400);
    Put<std::uint32_t>(raw, table + 40 + 20, 0x600);
    return vnc::FileReader(std::move(raw));
}

inline vnc::FileReader MakeSsoObject() {
    std::vector<std::uint8_t> bytes(160, 0);
    PutBytes(bytes, 0, "inline", 6);
    Put<std::uint64_t>(bytes, 16, 6);
    Put<std::uint64_t>(bytes, 24, 15);
    Put<std::uint64_t>(bytes, 64, 120);
    Put<std::uint64_t>(bytes, 80, 5);
    Put<std::uint64_t>(bytes, 88, 32);
    PutBytes(bytes, 120, "heap!", 5);
    return vnc::FileReader(std::move(bytes));
}

}
