#pragma once

#include <stdint.h>
#include <vector>
#include <string>
#include <fstream>
#include <optional>
#include <print>

using u8  = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;
using u64 = uint64_t;

using i8  = int8_t;
using i16 = int16_t;
using i32 = int32_t;
using i64 = int64_t;

inline std::optional<std::vector<u8>> readFile(std::string path) {
    std::ifstream file = std::ifstream(path, std::ios::binary);
    if (!file.is_open())
        return std::nullopt;

    file.seekg(0, std::ios::end);
    size_t size = file.tellg();
    std::vector<u8> outputData;
    outputData.resize(size);
    file.seekg(0);
    file.read((char*)outputData.data(), size); 
    file.close();
    return outputData;
}

inline void writeFile(std::string path, const std::vector<u8>& data) {
    std::ofstream file = std::ofstream(path, std::ios::binary);
    if (!file.is_open())
        return;

    file.write((const char*)data.data(), data.size());
    file.close();
}

static const char* hexChars = "0123456789abcdef";

inline std::string hex8(u8 value, bool isSigned = false) {
    bool isNeg = isSigned && ((i8)value < 0);
    if (isNeg) value = -value;
    std::string ret = "  ";
    ret[0] = hexChars[value >> 4];
    ret[1] = hexChars[value & 0xf];
    return (isNeg ? "-" : "") + ret;
}

inline std::string hex16(u16 value) {
    return hex8(value >> 8) + (hex8(value & 0xff));
}

inline std::string hex32(u32 value) {
    return hex16(value >> 16) + (hex16(value & 0xffff));
}