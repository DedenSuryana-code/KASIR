#include "core/ReceiptFormatter.hpp"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <stdexcept>
#include <string>
#include <system_error>

namespace kasircore::core {
namespace {

// Helper lokal agar lapisan core tidak bergantung pada lapisan ui (src/ui/Format.hpp)
std::string formatRupiahPlain(std::int64_t amount) {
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

std::string centerLine(const std::string& text, std::size_t width) {
    if (text.size() >= width) {
        return text;
    }
    const std::size_t leftPad = (width - text.size()) / 2;
    return std::string(leftPad, ' ') + text;
}

std::string keyValueLine(const std::string& left, const std::string& right, std::size_t width) {
    if (left.size() + 1 + right.size() >= width) {
        return left + " " + right;
    }
    return left + std::string(width - left.size() - right.size(), ' ') + right;
}

} // namespace

std::string formatReceiptText(const Transaction& tx, const ReceiptConfig& config) {
    const std::size_t width = std::max<std::size_t>(config.width, 28);
    const std::string divider(width, '-');
    const std::string doubleDivider(width, '=');

    std::string out;
    out.reserve(512);

    out += doubleDivider + '\n';
    out += centerLine(config.storeName, width) + '\n';
    if (!config.storeAddress.empty()) {
        out += centerLine(config.storeAddress, width) + '\n';
    }
    out += doubleDivider + '\n';

    out += keyValueLine("Invoice", tx.invoiceNumber, width) + '\n';
    out += keyValueLine("Waktu", tx.createdAt.empty() ? "-" : tx.createdAt, width) + '\n';
    out += divider + '\n';

    // Format 2 baris per item seperti struk minimarket agar nama panjang & UTF-8 aman
    std::int64_t totalQty = 0;
    for (const auto& item : tx.items) {
        totalQty += item.quantity;
        out += item.nameSnap + '\n';
        const std::string qtyLine =
            "  " + std::to_string(item.quantity) + " x " + formatRupiahPlain(item.unitPriceSnap);
        out += keyValueLine(qtyLine, formatRupiahPlain(item.subtotal), width) + '\n';
    }

    out += divider + '\n';
    out += keyValueLine("Total Item", std::to_string(totalQty) + " pcs", width) + '\n';
    out += keyValueLine("TOTAL", formatRupiahPlain(tx.totalAmount), width) + '\n';
    out += keyValueLine("Bayar", formatRupiahPlain(tx.paidAmount), width) + '\n';
    out += keyValueLine("Kembalian", formatRupiahPlain(tx.changeAmount), width) + '\n';
    out += doubleDivider + '\n';

    if (!config.footerMessage.empty()) {
        out += centerLine(config.footerMessage, width) + '\n';
    }

    return out;
}

std::string sanitizeFileStem(std::string_view text) {
    std::string clean;
    clean.reserve(text.size());

    for (const char ch : text) {
        const bool isAsciiAlphaNum =
            (ch >= 'A' && ch <= 'Z') ||
            (ch >= 'a' && ch <= 'z') ||
            (ch >= '0' && ch <= '9');

        if (isAsciiAlphaNum || ch == '-' || ch == '_') {
            clean.push_back(ch);
        } else {
            clean.push_back('_');
        }
    }

    return clean.empty() ? "struk" : clean;
}

std::filesystem::path saveReceiptToFile(
    const Transaction& tx,
    const std::filesystem::path& outputDir,
    const ReceiptConfig& config
) {
    if (!outputDir.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(outputDir, ec);
        if (ec) {
            throw std::runtime_error(
                "Gagal membuat folder ekspor '" + outputDir.string() + "': " + ec.message()
            );
        }
    }

    const std::string fileName = sanitizeFileStem(tx.invoiceNumber) + ".txt";
    const std::filesystem::path filePath = outputDir / fileName;

    // Mode teks standar agar line ending Windows (\r\n) tampil rapi di Notepad maupun VS Code
    std::ofstream file(filePath, std::ios::out | std::ios::trunc);
    if (!file) {
        throw std::runtime_error("Gagal membuka file struk untuk ditulis: " + filePath.string());
    }

    const std::string content = formatReceiptText(tx, config);
    file << content;
    file.flush();

    if (!file) {
        throw std::runtime_error("Gagal menyimpan isi struk ke: " + filePath.string());
    }

    return filePath;
}

} // namespace kasircore::core