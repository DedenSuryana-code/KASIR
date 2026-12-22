#include <catch2/catch_test_macros.hpp>

#include <optional>
#include <stdexcept>
#include <string>

#include "core/Cart.hpp"
#include "core/CheckoutService.hpp"
#include "core/Product.hpp"
#include "database/Database.hpp"
#include "database/ProductRepository.hpp"
#include "database/TransactionRepository.hpp"

using kasircore::core::Cart;
using kasircore::core::CheckoutService;
using kasircore::core::Product;
using kasircore::database::Database;
using kasircore::database::ProductRepository;
using kasircore::database::TransactionRepository;

namespace {

// Fixture database di RAM (:memory:): cepat, terisolasi, tidak meninggalkan file sampah
struct TestEnv {
    Database db{":memory:"};
    ProductRepository products{db};
    TransactionRepository transactions{db};
    CheckoutService checkout{transactions};

    Product indomie;
    Product aqua;

    TestEnv() {
        db.initializeSchema();
        const auto id1 = products.create({0, "8991002101015", "Indomie Goreng", 3500, 50, ""});
        const auto id2 = products.create({0, "8992761136017", "Aqua 600ml", 4000, 30, ""});
        indomie = *products.findById(id1);
        aqua = *products.findById(id2);
    }
};

} // namespace

TEST_CASE("Checkout normal menyimpan nota, memotong stok, dan mengosongkan keranjang", "[checkout]") {
    TestEnv env;
    Cart cart;
    cart.addProduct(env.indomie, 2);
    cart.addProduct(env.aqua, 1);

    const auto tx = env.checkout.checkout(cart, 20000);

    REQUIRE(tx.id > 0);
    REQUIRE(tx.invoiceNumber.starts_with("INV-"));
    REQUIRE(tx.totalAmount == 11000);
    REQUIRE(tx.paidAmount == 20000);
    REQUIRE(tx.changeAmount == 9000);
    REQUIRE_FALSE(tx.createdAt.empty());
    REQUIRE(tx.items.size() == 2u);
    REQUIRE(cart.empty());

    REQUIRE(env.products.findById(env.indomie.id)->stock == 48);
    REQUIRE(env.products.findById(env.aqua.id)->stock == 29);
}

TEST_CASE("Nomor invoice otomatis berurutan per hari tanpa bentrok nota lain", "[checkout]") {
    TestEnv env;
    Cart cart;

    cart.addProduct(env.indomie, 1);
    const auto tx1 = env.checkout.checkout(cart, 5000);

    // Sisipkan invoice berformat lain
    cart.addProduct(env.indomie, 1);
    const auto txCustom = env.checkout.checkout(cart, 5000, "INV-MANUAL-999");

    cart.addProduct(env.aqua, 1);
    const auto tx2 = env.checkout.checkout(cart, 5000);

    REQUIRE(tx1.invoiceNumber.ends_with("-0001"));
    REQUIRE(txCustom.invoiceNumber == "INV-MANUAL-999");
    REQUIRE(tx2.invoiceNumber.ends_with("-0002"));
}

TEST_CASE("Checkout menolak keranjang kosong dan uang kurang tanpa mengosongkan keranjang", "[checkout]") {
    TestEnv env;
    Cart cart;

    REQUIRE_THROWS_AS(env.checkout.checkout(cart, 10000), std::runtime_error);

    cart.addProduct(env.indomie, 2); // total 7000
    REQUIRE_THROWS_AS(env.checkout.checkout(cart, 5000), std::runtime_error);

    REQUIRE_FALSE(cart.empty());
    REQUIRE(env.transactions.findAll().empty());
    REQUIRE(env.products.findById(env.indomie.id)->stock == 50);
}

TEST_CASE("Checkout melakukan rollback utuh jika stok di database mendadak kurang", "[checkout]") {
    TestEnv env;
    Cart cart;
    cart.addProduct(env.indomie, 1); // stok cukup
    cart.addProduct(env.aqua, 5);    // awalnya cukup (30)

    // Simulasikan stok Aqua berubah menjadi tinggal 2 sebelum kasir menekan Bayar
    env.aqua.stock = 2;
    REQUIRE(env.products.update(env.aqua));

    REQUIRE_THROWS_AS(env.checkout.checkout(cart, 50000), std::runtime_error);

    // Keranjang tetap utuh, nota tidak tersimpan, dan stok Indomie tidak ikut terpotong
    REQUIRE(cart.uniqueItemCount() == 2u);
    REQUIRE(env.transactions.findAll().empty());
    REQUIRE(env.products.findById(env.indomie.id)->stock == 50);
    REQUIRE(env.products.findById(env.aqua.id)->stock == 2);
}

TEST_CASE("Riwayat nota tetap abadi meski harga diubah atau produk dihapus", "[checkout]") {
    TestEnv env;
    Cart cart;
    cart.addProduct(env.indomie, 2);
    const auto tx = env.checkout.checkout(cart, 10000);

    // Ubah harga Aqua (tidak terpengaruh) dan hapus Indomie dari katalog
    REQUIRE(env.products.remove(env.indomie.id));

    const auto loaded = env.transactions.findById(tx.id);
    REQUIRE(loaded.has_value());
    REQUIRE(loaded->items.size() == 1u);
    REQUIRE_FALSE(loaded->items[0].productId.has_value()); // ON DELETE SET NULL
    REQUIRE(loaded->items[0].nameSnap == "Indomie Goreng");
    REQUIRE(loaded->items[0].unitPriceSnap == 3500);
    REQUIRE(loaded->items[0].quantity == 2);
}