#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/Transaction.hpp"

namespace kasircore::database {

class Database;

class TransactionRepository {
public:
    explicit TransactionRepository(Database& db);

    // Menyimpan nota, rincian item, dan memotong stok secara atomik (ACID)
    std::int64_t create(const core::Transaction& transaction);

    // Memuat header transaksi beserta seluruh daftar itemnya
    [[nodiscard]] std::optional<core::Transaction> findById(std::int64_t id) const;
    [[nodiscard]] std::optional<core::Transaction> findByInvoiceNumber(const std::string& invoiceNumber) const;

    // Memuat daftar header transaksi (tanpa item) agar halaman riwayat tetap ringan
    [[nodiscard]] std::vector<core::Transaction> findAll() const;
    // Filter tanggal dengan format "YYYY-MM-DD", misal "2026-12-22"
    [[nodiscard]] std::vector<core::Transaction> findByDate(const std::string& yyyyMmDd) const;

private:
    [[nodiscard]] std::vector<core::TransactionItem> fetchItems(std::int64_t transactionId) const;

    Database& db_;
};

} // namespace kasircore::database