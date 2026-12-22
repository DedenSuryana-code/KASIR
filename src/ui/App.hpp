#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/Cart.hpp"
#include "core/Product.hpp"
#include "core/Transaction.hpp"
#include "hardware/BarcodeScanner.hpp"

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
    void renderPosTab();
    void renderProductsTab();
    void renderHistoryPlaceholder();
    void renderScannerSimulatorWindow();
    void renderDeleteConfirmationModal();
    void renderClearCartModal();
    void renderReceiptSummaryModal();

    void handlePosShortcuts();
    void processGlobalBarcodeInput(bool textInputBusy);
    void handlePosSearchSubmit();
    void handleScannedBarcode(const std::string& barcode, const std::string& source);
    void handleCheckout();
    void addProductToCart(const core::Product& product, const std::string& sourceLabel = "");

    void refreshProducts();
    void refreshPosSearch();
    void clearPosSearch();
    void resetProductForm();
    void startEditProduct(const core::Product& product);
    void submitProductForm();
    void showStatus(const std::string& message, bool isError);

    database::ProductRepository& productRepo_;
    database::TransactionRepository& txRepo_;
    core::CheckoutService& checkoutService_;

    core::Cart cart_;
    hardware::BarcodeScanner scanner_;
    std::vector<core::Product> products_;
    std::size_t savedTransactionCount_ = 0;

    // State halaman Kasir Utama
    std::array<char, 128> posSearchBuf_{};
    std::string lastPosSearchQuery_;
    std::vector<core::Product> posSearchResults_;
    std::int64_t paidAmount_ = 0;
    bool posTabWasActive_ = false;
    bool focusPosInput_ = false;
    bool focusPaidInput_ = false;

    // State jendela Simulator Scanner Barcode HID
    bool showSimulator_ = false;
    std::array<char, 64> simBarcodeBuf_{};
    int simIntervalMs_ = 15;
    std::vector<core::Product> simCatalog_;

    // State modal konfirmasi kosongkan keranjang & ringkasan transaksi
    bool openClearCartModal_ = false;
    bool openReceiptModal_ = false;
    std::optional<core::Transaction> lastCompletedTx_;

    // State halaman Manajemen Produk
    std::array<char, 128> productSearchBuf_{};
    std::optional<std::int64_t> editingProductId_;
    std::array<char, 64> formBarcodeBuf_{};
    std::array<char, 128> formNameBuf_{};
    std::int64_t formPrice_ = 0;
    std::int64_t formStock_ = 0;

    // State modal konfirmasi hapus produk
    std::optional<std::int64_t> pendingDeleteId_;
    std::string pendingDeleteName_;
    bool openDeleteModal_ = false;

    // Notifikasi singkat di bagian bawah layar
    std::string statusMessage_;
    bool statusIsError_ = false;
    double statusExpireTime_ = 0.0;
};

} // namespace kasircore::ui