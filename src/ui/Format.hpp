#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace kasircore::ui {

// Memformat integer Rupiah menjadi teks mudah dibaca, misal 15000 -> "Rp15.000"
inline std::string formatRupiah(std::int64_t amount) {
    const bool negative = amount < 0;
    const std::uint64_t absValue = negative
        ? static_cast<std::uint64_t>(-(amount + 1)) + 1u
        : static_cast<std::uint64_t>(amount);

    const std::string digits = std::to_string(absValue);
    std::string formatted;
    formatted.reserve(digits.size() + digits.size() / 3 + 4);

    const std::size_t len = digits.size();
    for (std::size_t i = 0; i < len; ++i) {
        if (i > 0 && (len - i) % 3 == 0) {
            formatted.push_back('.');
        }
        formatted.push_back(digits[i]);
    }

    return (negative ? "-Rp" : "Rp") + formatted;
}

inline std::string trim(const std::string& text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return {};
    }
    const auto last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

template <std::size_t N>
void copyToBuffer(std::array<char, N>& dst, const std::string& src) {
    dst.fill('\0');
    const std::size_t len = std::min(src.size(), N - 1);
    std::copy_n(src.data(), len, dst.data());
}

template <std::size_t N>
std::string bufferToTrimmedString(const std::array<char, N>& buf) {
    return trim(std::string(buf.data()));
}

} // namespace kasircore::ui