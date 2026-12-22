#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/Cart.hpp"
#include "core/Product.hpp"

namespace kasircore::core {
class CheckoutService;
}

namespace kasircore::database {
class ProductRepository;
class TransactionRepository;
}

namespace kasircore::ui {

class App {
public:
    App(
        database::ProductRepository& productRepo,
        database::TransactionRepository& txRepo,
        core::CheckoutService& checkoutService
    );

    void render();

private:
    void renderPosPlaceholder();
    void renderProductsTab();
    void renderHistoryPlaceholder();
    void renderDeleteConfirmationModal();

    void refreshProducts();
    void resetProductForm();
    void startEditProduct(const core::Product& product);
    void submitProductForm();
    void showStatus(const std::string& message, bool isError);

    database::ProductRepository& productRepo_;
    database::TransactionRepository& txRepo_;
    core::CheckoutService& checkoutService_;

    core::Cart cart_;
    std::vector<core::Product> products_;
    std::size_t savedTransactionCount_ = 0;

    // State halaman Manajemen Produk
    std::array<char, 128> productSearchBuf_{};
    std::optional<std::int64_t> editingProductId_;
    std::array<char, 64> formBarcodeBuf_{};
    std::array<char, 128> formNameBuf_{};
    std::int64_t formPrice_ = 0;
    std::int64_t formStock_ = 0;

    // State modal konfirmasi hapus
    std::optional<std::int64_t> pendingDeleteId_;
    std::string pendingDeleteName_;
    bool openDeleteModal_ = false;

    // Notifikasi singkat di bagian bawah layar
    std::string statusMessage_;
    bool statusIsError_ = false;
    double statusExpireTime_ = 0.0;
};

} // namespace kasircore::ui