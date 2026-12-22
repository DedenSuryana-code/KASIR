#include "core/CheckoutService.hpp"

#include "core/Cart.hpp"
#include "database/TransactionRepository.hpp"

#include <charconv>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <system_error>

namespace kasircore::core {
namespace {

struct DateParts {
    std::string iso;     // "YYYY-MM-DD" untuk filter database
    std::string compact; // "YYYYMMDD" untuk nomor invoice
};

DateParts getTodayDates() {
    const std::time_t now = std::time(nullptr);
    const std::tm* localPtr = std::localtime(&now);
    if (localPtr == nullptr) {
        throw std::runtime_error("Gagal membaca tanggal sistem.");
    }

    const std::tm localCopy = *localPtr;
    char isoBuf[16]{};
    char compactBuf[16]{};

    std::strftime(isoBuf, sizeof(isoBuf), "%Y-%m-%d", &localCopy);
    std::strftime(compactBuf, sizeof(compactBuf), "%Y%m%d", &localCopy);

    return {isoBuf, compactBuf};
}

} // namespace

CheckoutService::CheckoutService(database::TransactionRepository& txRepo)
    : txRepo_(txRepo) {}

std::string CheckoutService::generateInvoiceNumber() const {
    const DateParts today = getTodayDates();
    const std::string prefix = "INV-" + today.compact + "-";

    std::int64_t maxSeq = 0;
    for (const auto& tx : txRepo_.findByDate(today.iso)) {
        if (tx.invoiceNumber.starts_with(prefix) && tx.invoiceNumber.size() > prefix.size()) {
            const std::string suffix = tx.invoiceNumber.substr(prefix.size());
            std::int64_t seq = 0;
            const auto [ptr, ec] = std::from_chars(
                suffix.data(),
                suffix.data() + suffix.size(),
                seq
            );
            if (ec == std::errc{} && ptr == suffix.data() + suffix.size() && seq > maxSeq) {
                maxSeq = seq;
            }
        }
    }

    std::ostringstream oss;
    oss << prefix << std::setw(4) << std::setfill('0') << (maxSeq + 1);
    return oss.str();
}

Transaction CheckoutService::checkout(
    Cart& cart,
    std::int64_t paidAmount,
    const std::string& customInvoiceNumber
) {
    if (cart.empty()) {
        throw std::runtime_error("Keranjang belanja masih kosong.");
    }

    const std::int64_t total = cart.totalAmount();
    if (paidAmount < total) {
        throw std::runtime_error("Nominal bayar kurang dari total belanja.");
    }

    Transaction tx;
    tx.invoiceNumber = customInvoiceNumber.empty()
        ? generateInvoiceNumber()
        : customInvoiceNumber;
    tx.totalAmount = total;
    tx.paidAmount = paidAmount;
    tx.changeAmount = paidAmount - total;

    tx.items.reserve(cart.items().size());
    for (const auto& cartItem : cart.items()) {
        TransactionItem item;
        item.productId = cartItem.productId;
        item.barcodeSnap = cartItem.barcode;
        item.nameSnap = cartItem.name;
        item.unitPriceSnap = cartItem.unitPrice;
        item.quantity = cartItem.quantity;
        item.subtotal = cartItem.subtotal();
        tx.items.push_back(std::move(item));
    }

    // Jika gagal (misal stok habis di DB), exception dilempar dan cart TIDAK dikosongkan
    const std::int64_t txId = txRepo_.create(tx);
    cart.clear();

    if (auto saved = txRepo_.findById(txId)) {
        return *saved;
    }

    tx.id = txId;
    return tx;
}

} // namespace kasircore::core