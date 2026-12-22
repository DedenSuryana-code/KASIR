#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "core/Product.hpp"

namespace kasircore::core {

struct CartItem {
    std::int64_t productId = 0;
    std::string barcode;
    std::string name;
    std::int64_t unitPrice = 0;
    std::int64_t quantity = 0;
    std::int64_t availableStock = 0;

    [[nodiscard]] std::int64_t subtotal() const noexcept {
        return unitPrice * quantity;
    }
};

class Cart {
public:
    // Menambah produk; jika sudah ada di keranjang, kuantitas otomatis bertambah
    void addProduct(const Product& product, std::int64_t quantity = 1);

    // Jika newQuantity == 0, item dihapus dari keranjang
    bool updateQuantity(std::int64_t productId, std::int64_t newQuantity);

    bool removeItem(std::int64_t productId);
    void clear() noexcept;

    [[nodiscard]] const std::vector<CartItem>& items() const noexcept { return items_; }
    [[nodiscard]] bool empty() const noexcept { return items_.empty(); }
    [[nodiscard]] std::size_t uniqueItemCount() const noexcept { return items_.size(); }
    [[nodiscard]] std::int64_t totalQuantity() const noexcept;
    [[nodiscard]] std::int64_t totalAmount() const noexcept;

private:
    std::vector<CartItem> items_;
};

} // namespace kasircore::core