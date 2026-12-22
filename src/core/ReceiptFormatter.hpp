#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>

#include "core/Transaction.hpp"

namespace kasircore::core {

struct ReceiptConfig {
    std::string storeName = "KASIRCORE STORE";
    std::string storeAddress = "Jl. Contoh No. 1, Jakarta";
    std::string footerMessage = "Terima kasih telah berbelanja!";
    std::size_t width = 38;
};

// Menyusun teks struk belanja bergaya printer termal (ASCII rapi, 2 baris per item)
[[nodiscard]] std::string formatReceiptText(
    const Transaction& tx,
    const ReceiptConfig& config = {}
);

// Membersihkan string invoice agar aman dipakai sebagai nama file di Windows/Linux
[[nodiscard]] std::string sanitizeFileStem(std::string_view text);

// Menyimpan struk teks ke <outputDir>/<invoice>.txt dan mengembalikan path lengkap file
std::filesystem::path saveReceiptToFile(
    const Transaction& tx,
    const std::filesystem::path& outputDir,
    const ReceiptConfig& config = {}
);

} // namespace kasircore::core