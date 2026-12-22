#include "core/Cart.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <utility>

namespace kasircore::core {

void Cart::addProduct(const Product& product, std::int64_t quantity) {
    if (quantity <= 0) {
        throw std::invalid_argument("Kuantitas harus lebih dari 0.");
    }
    if (product.price < 0) {
        throw std::invalid_argument("Harga produk tidak boleh negatif.");
    }
    if (product.stock < 0) {
        throw std::invalid_argument("Stok produk tidak boleh negatif.");
    }

    const auto it = std::find_if(items_.begin(), items_.end(), [&](const CartItem& item) {
        return item.productId == product.id;
    });

    if (it != items_.end()) {
        const std::int64_t newQty = it->quantity + quantity;
        if (newQty > product.stock) {
            throw std::runtime_error(
                "Stok tidak mencukupi untuk '" + product.name +
                "' (tersedia: " + std::to_string(product.stock) + ")."
            );
        }
        it->quantity = newQty;
        it->availableStock = product.stock;
        it->barcode = product.barcode;
        it->name = product.name;
        it->unitPrice = product.price;
        return;
    }

    if (quantity > product.stock) {
        throw std::runtime_error(
            "Stok tidak mencukupi untuk '" + product.name +
            "' (tersedia: " + std::to_string(product.stock) + ")."
        );
    }

    CartItem item;
    item.productId = product.id;
    item.barcode = product.barcode;
    item.name = product.name;
    item.unitPrice = product.price;
    item.quantity = quantity;
    item.availableStock = product.stock;
    items_.push_back(std::move(item));
}

bool Cart::updateQuantity(std::int64_t productId, std::int64_t newQuantity) {
    const auto it = std::find_if(items_.begin(), items_.end(), [&](const CartItem& item) {
        return item.productId == productId;
    });
    if (it == items_.end()) {
        return false;
    }

    if (newQuantity < 0) {
        throw std::invalid_argument("Kuantitas tidak boleh negatif.");
    }
    if (newQuantity == 0) {
        items_.erase(it);
        return true;
    }
    if (newQuantity > it->availableStock) {
        throw std::runtime_error(
            "Stok tidak mencukupi untuk '" + it->name +
            "' (tersedia: " + std::to_string(it->availableStock) + ")."
        );
    }

    it->quantity = newQuantity;
    return true;
}

bool Cart::removeItem(std::int64_t productId) {
    const auto it = std::find_if(items_.begin(), items_.end(), [&](const CartItem& item) {
        return item.productId == productId;
    });
    if (it == items_.end()) {
        return false;
    }
    items_.erase(it);
    return true;
}

void Cart::clear() noexcept {
    items_.clear();
}

std::int64_t Cart::totalQuantity() const noexcept {
    std::int64_t total = 0;
    for (const auto& item : items_) {
        total += item.quantity;
    }
    return total;
}

std::int64_t Cart::totalAmount() const noexcept {
    std::int64_t total = 0;
    for (const auto& item : items_) {
        total += item.subtotal();
    }
    return total;
}

} // namespace kasircore::core