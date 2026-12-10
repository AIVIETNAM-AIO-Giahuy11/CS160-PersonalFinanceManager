/*
Little-Endian binary read/write helpers.
All multi-byte integers are encoded explicitly byte-by-byte in Little-Endian order
so the save file is portable across compilers and CPU architectures.
*/

#pragma once
#include <climits>
#include <cstdint>
#include <iostream>
#include <string>

static_assert(CHAR_BIT == 8, "Binary format requires 8-bit bytes.");

namespace BinaryIO {

inline constexpr int MAX_STRING_LEN = 65536;

inline bool writeUIntLE(std::ostream& out, std::uint64_t value, int numBytes) {
    unsigned char bytes[8] = {};
    for (int i = 0; i < numBytes; ++i) {
        bytes[i] = static_cast<unsigned char>((value >> (8 * i)) & 0xFFu);
    }
    out.write(reinterpret_cast<const char*>(bytes), numBytes);
    return static_cast<bool>(out);
}

inline bool readUIntLE(std::istream& in, int numBytes, std::uint64_t& value) {
    unsigned char bytes[8] = {};
    if (!in.read(reinterpret_cast<char*>(bytes), numBytes)) return false;
    std::uint64_t x = 0;
    for (int i = 0; i < numBytes; ++i) {
        x |= static_cast<std::uint64_t>(bytes[i]) << (8 * i);
    }
    value = x; // Commit only after full read succeeds
    return true;
}

inline bool writeInt32LE(std::ostream& out, std::int32_t v) {
    return writeUIntLE(out, static_cast<std::uint32_t>(v), 4);
}

inline bool readInt32LE(std::istream& in, std::int32_t& out) {
    std::uint64_t raw = 0;
    if (!readUIntLE(in, 4, raw)) return false;
    out = static_cast<std::int32_t>(static_cast<std::uint32_t>(raw));
    return true;
}

inline bool readBoundedInt(std::istream& in, int maxVal, int& out) {
    std::uint64_t raw = 0;
    if (!readUIntLE(in, 4, raw) || raw > static_cast<std::uint64_t>(maxVal)) return false;
    out = static_cast<int>(raw);
    return true;
}

// Length-prefixed string: [length: uint32 LE][characters: length bytes]
inline bool writeString(std::ostream& out, const std::string& text) {
    if (text.size() > static_cast<std::size_t>(MAX_STRING_LEN)) return false;
    if (!writeUIntLE(out, static_cast<std::uint64_t>(text.size()), 4)) return false;
    if (!text.empty()) {
        out.write(text.data(), static_cast<std::streamsize>(text.size()));
    }
    return static_cast<bool>(out);
}

inline bool readString(std::istream& in, int maxLen, std::string& out) {
    int limit = (maxLen < MAX_STRING_LEN) ? maxLen : MAX_STRING_LEN;
    int len = 0;
    if (!readBoundedInt(in, limit, len)) return false; // Validate length before allocating
    std::string buf(static_cast<std::size_t>(len), '\0');
    if (len > 0 && !in.read(&buf[0], len)) return false;
    out = buf;
    return true;
}

} // namespace BinaryIO