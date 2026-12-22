#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace kasircore::core {

struct TransactionItem {
    std::int64_t id = 0;
    std::int64_t transactionId = 0;
    // Nullable agar riwayat nota tetap aman meski produk nanti dihapus (ON DELETE SET NULL)
    std::optional<std::int64_t> productId;
    std::string barcodeSnap;
    std::string nameSnap;
    std::int64_t unitPriceSnap = 0;
    std::int64_t quantity = 0;
    std::int64_t subtotal = 0;
};

struct Transaction {
    std::int64_t id = 0;
    std::string invoiceNumber;
    std::int64_t totalAmount = 0;
    std::int64_t paidAmount = 0;
    std::int64_t changeAmount = 0;
    std::string createdAt;
    std::vector<TransactionItem> items;
};

} // namespace kasircore::core