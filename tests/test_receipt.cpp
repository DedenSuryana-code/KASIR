#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <system_error>

#include "core/ReceiptFormatter.hpp"
#include "core/Transaction.hpp"

using kasircore::core::formatReceiptText;
using kasircore::core::ReceiptConfig;
using kasircore::core::sanitizeFileStem;
using kasircore::core::saveReceiptToFile;
using kasircore::core::Transaction;
using kasircore::core::TransactionItem;

namespace {

Transaction makeSampleTransaction() {
    Transaction tx;
    tx.id = 7;
    tx.invoiceNumber = "INV-20261222-0001";
    tx.totalAmount = 11000;
    tx.paidAmount = 20000;
    tx.changeAmount = 9000;
    tx.createdAt = "2026-12-22 21:30:00";

    tx.items.push_back({1, 7, 1, "8991002101015", "Indomie Goreng Original", 3500, 2, 7000});
    // Simulasi produk yang sudah dihapus dari katalog (productId = nullopt)
    tx.items.push_back({2, 7, std::nullopt, "8992761136017", "Aqua Air Mineral 600ml", 4000, 1, 4000});
    return tx;
}

} // namespace

TEST_CASE("formatReceiptText menyusun header, item snapshot, dan ringkasan pembayaran", "[receipt]") {
    const Transaction tx = makeSampleTransaction();
    ReceiptConfig cfg;
    cfg.storeName = "TOKO MAJU";
    cfg.storeAddress = "Jakarta Pusat";
    cfg.footerMessage = "Sampai jumpa!";
    cfg.width = 38;

    const std::string text = formatReceiptText(tx, cfg);

    REQUIRE(text.find("TOKO MAJU") != std::string::npos);
    REQUIRE(text.find("Jakarta Pusat") != std::string::npos);
    REQUIRE(text.find("INV-20261222-0001") != std::string::npos);
    REQUIRE(text.find("2026-12-22 21:30:00") != std::string::npos);
    REQUIRE(text.find("Indomie Goreng Original") != std::string::npos);
    REQUIRE(text.find("2 x Rp3.500") != std::string::npos);
    REQUIRE(text.find("Aqua Air Mineral 600ml") != std::string::npos);
    REQUIRE(text.find("3 pcs") != std::string::npos);
    REQUIRE(text.find("Rp11.000") != std::string::npos);
    REQUIRE(text.find("Rp20.000") != std::string::npos);
    REQUIRE(text.find("Rp9.000") != std::string::npos);
    REQUIRE(text.find("Sampai jumpa!") != std::string::npos);
}

TEST_CASE("formatReceiptText meratakan garis pembatas sesuai lebar minimum aman", "[receipt]") {
    Transaction tx = makeSampleTransaction();
    tx.createdAt.clear();

    ReceiptConfig cfg;
    cfg.width = 10; // Sengaja terlalu sempit; wajib dinaikkan ke minimum 28

    const std::string text = formatReceiptText(tx, cfg);
    const auto firstNewline = text.find('\n');
    REQUIRE(firstNewline == 28u);
    REQUIRE(text.find("Waktu") != std::string::npos);
}

TEST_CASE("sanitizeFileStem membersihkan karakter path berbahaya dan menangani string kosong", "[receipt]") {
    REQUIRE(sanitizeFileStem("INV-20261222-0001") == "INV-20261222-0001");
    REQUIRE(sanitizeFileStem("../INV:01/test\\a*") == "___INV_01_test_a_");
    REQUIRE(sanitizeFileStem("") == "struk");
}

TEST_CASE("saveReceiptToFile membuat folder tujuan dan menyimpan teks struk utuh", "[receipt]") {
    const Transaction tx = makeSampleTransaction();
    const std::filesystem::path tempDir =
        std::filesystem::temp_directory_path() / "kasircore_receipt_test";

    std::error_code ec;
    std::filesystem::remove_all(tempDir, ec);

    const std::filesystem::path savedPath = saveReceiptToFile(tx, tempDir);
    REQUIRE(std::filesystem::exists(savedPath));
    REQUIRE(savedPath.filename() == "INV-20261222-0001.txt");

    std::ifstream in(savedPath);
    REQUIRE(in.is_open());
    std::ostringstream buffer;
    buffer << in.rdbuf();
    in.close();

    REQUIRE(buffer.str() == formatReceiptText(tx));

    std::filesystem::remove_all(tempDir, ec);
}