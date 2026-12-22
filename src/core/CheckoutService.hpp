#pragma once

#include <cstdint>
#include <string>

#include "core/Transaction.hpp"

namespace kasircore::database {
class TransactionRepository;
}

namespace kasircore::core {

class Cart;

class CheckoutService {
public:
    explicit CheckoutService(database::TransactionRepository& txRepo);

    // Menyelesaikan transaksi, memotong stok, lalu mengosongkan keranjang jika sukses.
    // Jika invoiceNumber kosong, nomor nota dibuat otomatis (INV-YYYYMMDD-XXXX).
    Transaction checkout(
        Cart& cart,
        std::int64_t paidAmount,
        const std::string& customInvoiceNumber = ""
    );

    [[nodiscard]] std::string generateInvoiceNumber() const;

private:
    database::TransactionRepository& txRepo_;
};

} // namespace kasircore::core