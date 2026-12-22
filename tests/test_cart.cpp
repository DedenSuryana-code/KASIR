#include <catch2/catch_test_macros.hpp>

#include <stdexcept>

#include "core/Cart.hpp"
#include "core/Product.hpp"

using kasircore::core::Cart;
using kasircore::core::Product;

TEST_CASE("Cart menambah produk dan otomatis menggabungkan item duplikat", "[cart]") {
    Cart cart;
    const Product indomie{1, "8991002101015", "Indomie Goreng", 3500, 10, ""};
    const Product aqua{2, "8992761136017", "Aqua 600ml", 4000, 5, ""};

    REQUIRE(cart.empty());
    REQUIRE(cart.totalAmount() == 0);

    cart.addProduct(indomie);
    cart.addProduct(indomie, 2);
    cart.addProduct(aqua);

    REQUIRE_FALSE(cart.empty());
    REQUIRE(cart.uniqueItemCount() == 2u);
    REQUIRE(cart.totalQuantity() == 4);
    REQUIRE(cart.totalAmount() == 3500 * 3 + 4000);
}

TEST_CASE("Cart menolak input tidak valid dan kuantitas melebihi stok", "[cart]") {
    Cart cart;
    const Product pulpen{3, "8999999001234", "Pulpen Gel", 5000, 3, ""};

    REQUIRE_THROWS_AS(cart.addProduct(pulpen, 0), std::invalid_argument);
    REQUIRE_THROWS_AS(cart.addProduct(pulpen, -2), std::invalid_argument);

    cart.addProduct(pulpen, 2);

    // Tambah 2 lagi akan menjadi 4 (> stok 3): harus throw & qty tetap 2
    REQUIRE_THROWS_AS(cart.addProduct(pulpen, 2), std::runtime_error);
    REQUIRE(cart.items()[0].quantity == 2);
    REQUIRE(cart.totalAmount() == 10000);
}

TEST_CASE("Cart mendukung ubah kuantitas, hapus otomatis saat 0, dan clear", "[cart]") {
    Cart cart;
    const Product buku{4, "8990000000011", "Buku Tulis", 6000, 5, ""};
    cart.addProduct(buku, 2);

    SECTION("Ubah ke nilai valid") {
        REQUIRE(cart.updateQuantity(4, 4));
        REQUIRE(cart.totalAmount() == 24000);
    }

    SECTION("Ubah ke 0 menghapus item dari keranjang") {
        REQUIRE(cart.updateQuantity(4, 0));
        REQUIRE(cart.empty());
    }

    SECTION("Ubah ke negatif atau melebihi stok ditolak") {
        REQUIRE_THROWS_AS(cart.updateQuantity(4, -1), std::invalid_argument);
        REQUIRE_THROWS_AS(cart.updateQuantity(4, 6), std::runtime_error);
        REQUIRE(cart.items()[0].quantity == 2);
    }

    SECTION("Hapus item dan clear") {
        REQUIRE_FALSE(cart.removeItem(999));
        REQUIRE(cart.removeItem(4));
        REQUIRE(cart.empty());

        cart.addProduct(buku, 1);
        cart.clear();
        REQUIRE(cart.empty());
        REQUIRE(cart.totalAmount() == 0);
    }
}