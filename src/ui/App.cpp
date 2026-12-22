#include "ui/App.hpp"

#include "core/CheckoutService.hpp"
#include "core/ReceiptFormatter.hpp"
#include "database/ProductRepository.hpp"
#include "database/TransactionRepository.hpp"
#include "ui/Format.hpp"

#include "imgui.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <ctime>
#include <exception>
#include <filesystem>
#include <string>

namespace kasircore::ui {
namespace {

std::int64_t steadyNowMs() noexcept {
    const auto now = std::chrono::steady_clock::now().time_since_epoch();
    return std::chrono::duration_cast<std::chrono::milliseconds>(now).count();
}

std::string todayDateString() {
    const std::time_t now = std::time(nullptr);
    const std::tm* localPtr = std::localtime(&now);
    if (localPtr == nullptr) {
        return {};
    }
    const std::tm localCopy = *localPtr;
    char buf[16]{};
    std::strftime(buf, sizeof(buf), "%Y-%m-%d", &localCopy);
    return std::string(buf);
}

// Mencegah karakter wildcard LIKE ('%', '_') atau huruf acak pada filter tanggal
bool isValidDateFilter(const std::string& text) {
    for (const char ch : text) {
        const auto uc = static_cast<unsigned char>(ch);
        if (!std::isdigit(uc) && ch != '-') {
            return false;
        }
    }
    return true;
}

} // namespace

App::App(
    database::ProductRepository& productRepo,
    database::TransactionRepository& txRepo,
    core::CheckoutService& checkoutService
)
    : productRepo_(productRepo),
      txRepo_(txRepo),
      checkoutService_(checkoutService) {
    refreshProducts();
    savedTransactionCount_ = txRepo_.findAll().size();
}

void App::render() {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);

    constexpr ImGuiWindowFlags rootFlags =
        ImGuiWindowFlags_NoDecoration |
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoBringToFrontOnFocus;

    ImGui::Begin("KasirCoreRoot", nullptr, rootFlags);

    // Header ringkas aplikasi
    ImGui::SetWindowFontScale(1.25f);
    ImGui::TextUnformatted("KasirCore");
    ImGui::SetWindowFontScale(1.0f);
    ImGui::SameLine();
    ImGui::TextDisabled("| Offline Desktop POS (v0.1)");

    ImGui::SameLine(ImGui::GetWindowWidth() - 250.0f);
    ImGui::TextDisabled("Produk: %zu  |  Nota: %zu", products_.size(), savedTransactionCount_);
    ImGui::Separator();

    bool posTabActiveNow = false;
    bool historyTabActiveNow = false;
    if (ImGui::BeginTabBar("MainTabs")) {
        if (ImGui::BeginTabItem("Kasir")) {
            posTabActiveNow = true;
            if (!posTabWasActive_) {
                focusPosInput_ = true;
                focusPaidInput_ = false;
            }
            renderPosTab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Produk")) {
            renderProductsTab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Riwayat")) {
            historyTabActiveNow = true;
            if (!historyTabWasActive_) {
                refreshHistory();
            }
            renderHistoryTab();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    posTabWasActive_ = posTabActiveNow;
    historyTabWasActive_ = historyTabActiveNow;

    renderDeleteConfirmationModal();
    renderClearCartModal();
    renderReceiptSummaryModal();

    if (!statusMessage_.empty() && ImGui::GetTime() < statusExpireTime_) {
        const ImVec4 color = statusIsError_
            ? ImVec4(0.96f, 0.42f, 0.42f, 1.00f)
            : ImVec4(0.40f, 0.88f, 0.56f, 1.00f);
        ImGui::SetCursorPosY(ImGui::GetWindowHeight() - 32.0f);
        ImGui::TextColored(color, "%s", statusMessage_.c_str());
    }

    ImGui::End();

    renderScannerSimulatorWindow();
}

void App::renderPosTab() {
    const float availWidth = ImGui::GetContentRegionAvail().x;
    const float payPanelWidth = 390.0f;
    const float leftWidth = (availWidth > payPanelWidth + 320.0f)
        ? (availWidth - payPanelWidth - 10.0f)
        : availWidth;
    const float panelHeight = -34.0f;

    // ===== PANEL KIRI: Pencarian Barcode/Produk & Keranjang Belanja =====
    ImGui::BeginChild("PosLeftPanel", ImVec2(leftWidth, panelHeight), ImGuiChildFlags_Borders);

    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Scan Barcode / Cari Produk");
    ImGui::SameLine();
    const float simBtnWidth = 152.0f;
    const float simAvail = ImGui::GetContentRegionAvail().x;
    if (simAvail > simBtnWidth) {
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + simAvail - simBtnWidth);
    }
    if (ImGui::Button(showSimulator_ ? "Tutup Simulator" : "Simulator Scanner", ImVec2(simBtnWidth, 0.0f))) {
        showSimulator_ = !showSimulator_;
        if (showSimulator_) {
            simCatalog_ = productRepo_.findAll();
            if (simBarcodeBuf_[0] == '\0' && !simCatalog_.empty()) {
                copyToBuffer(simBarcodeBuf_, simCatalog_.front().barcode);
            }
        }
    }
    ImGui::Separator();

    if (focusPosInput_) {
        ImGui::SetKeyboardFocusHere();
        focusPosInput_ = false;
    }

    ImGui::SetNextItemWidth(-120.0f);
    const bool submitted = ImGui::InputTextWithHint(
        "##PosBarcodeInput",
        "Scan atau ketik barcode / nama barang lalu Enter... (F2)",
        posSearchBuf_.data(),
        posSearchBuf_.size(),
        ImGuiInputTextFlags_EnterReturnsTrue
    );
    const bool posInputBusy = ImGui::IsItemActive() || submitted;

    const std::string currentQuery = bufferToTrimmedString(posSearchBuf_);
    if (currentQuery != lastPosSearchQuery_) {
        lastPosSearchQuery_ = currentQuery;
        refreshPosSearch();
    }

    if (submitted) {
        handlePosSearchSubmit();
    }

    ImGui::SameLine();
    if (ImGui::Button("Tambah", ImVec2(-1.0f, 0.0f))) {
        handlePosSearchSubmit();
    }

    if (!lastPosSearchQuery_.empty()) {
        if (posSearchResults_.empty()) {
            ImGui::TextColored(
                ImVec4(0.96f, 0.56f, 0.36f, 1.00f),
                "Tidak ada produk yang cocok dengan '%s'.",
                lastPosSearchQuery_.c_str()
            );
        } else {
            ImGui::TextDisabled("Hasil pencarian (%zu) — klik 'Pilih' atau tekan Enter jika sisa 1:",
                                posSearchResults_.size());
            constexpr ImGuiTableFlags searchTableFlags =
                ImGuiTableFlags_Borders |
                ImGuiTableFlags_RowBg |
                ImGuiTableFlags_ScrollY;

            const float searchHeight = (posSearchResults_.size() <= 3) ? 112.0f : 152.0f;
            if (ImGui::BeginTable("PosSearchTable", 4, searchTableFlags, ImVec2(0.0f, searchHeight))) {
                ImGui::TableSetupColumn("Barcode", ImGuiTableColumnFlags_WidthFixed, 135.0f);
                ImGui::TableSetupColumn("Nama Produk", ImGuiTableColumnFlags_WidthStretch, 1.0f);
                ImGui::TableSetupColumn("Harga / Stok", ImGuiTableColumnFlags_WidthFixed, 145.0f);
                ImGui::TableSetupColumn("Aksi", ImGuiTableColumnFlags_WidthFixed, 70.0f);

                std::optional<core::Product> pickedProduct;
                for (const auto& product : posSearchResults_) {
                    ImGui::TableNextRow();
                    ImGui::PushID(static_cast<int>(product.id));

                    ImGui::TableSetColumnIndex(0);
                    ImGui::TextUnformatted(product.barcode.c_str());

                    ImGui::TableSetColumnIndex(1);
                    ImGui::TextUnformatted(product.name.c_str());

                    ImGui::TableSetColumnIndex(2);
                    const std::string info = formatRupiah(product.price) +
                        " (" + std::to_string(product.stock) + ")";
                    if (product.stock == 0) {
                        ImGui::TextColored(ImVec4(0.96f, 0.42f, 0.42f, 1.00f), "%s", info.c_str());
                    } else {
                        ImGui::TextUnformatted(info.c_str());
                    }

                    ImGui::TableSetColumnIndex(3);
                    ImGui::BeginDisabled(product.stock <= 0);
                    if (ImGui::Button("Pilih", ImVec2(-1.0f, 0.0f))) {
                        pickedProduct = product;
                    }
                    ImGui::EndDisabled();

                    ImGui::PopID();
                }

                ImGui::EndTable();

                if (pickedProduct.has_value()) {
                    addProductToCart(*pickedProduct);
                }
            }
        }
        ImGui::Spacing();
    }

    ImGui::Text("Keranjang Belanja (%lld pcs)", static_cast<long long>(cart_.totalQuantity()));
    ImGui::Separator();

    enum class CartActionKind { None, Increment, Decrement, Remove };
    struct PendingCartAction {
        CartActionKind kind = CartActionKind::None;
        std::int64_t productId = 0;
        std::int64_t currentQty = 0;
        std::string productName;
    };
    PendingCartAction pendingAction;

    const float cartTableHeight = -34.0f;
    if (cart_.empty()) {
        ImGui::BeginChild("EmptyCartHint", ImVec2(0.0f, cartTableHeight), ImGuiChildFlags_None);
        ImGui::Spacing();
        ImGui::TextDisabled("Keranjang masih kosong.");
        ImGui::TextDisabled("Scan barcode (dengan atau tanpa fokus kotak input) atau ketik nama produk.");
        ImGui::EndChild();
    } else {
        constexpr ImGuiTableFlags cartFlags =
            ImGuiTableFlags_Borders |
            ImGuiTableFlags_RowBg |
            ImGuiTableFlags_ScrollY |
            ImGuiTableFlags_Resizable;

        if (ImGui::BeginTable("CartTable", 5, cartFlags, ImVec2(0.0f, cartTableHeight))) {
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::TableSetupColumn("Produk", ImGuiTableColumnFlags_WidthStretch, 1.0f);
            ImGui::TableSetupColumn("Harga", ImGuiTableColumnFlags_WidthFixed, 112.0f);
            ImGui::TableSetupColumn("Qty", ImGuiTableColumnFlags_WidthFixed, 116.0f);
            ImGui::TableSetupColumn("Subtotal", ImGuiTableColumnFlags_WidthFixed, 118.0f);
            ImGui::TableSetupColumn("Aksi", ImGuiTableColumnFlags_WidthFixed, 56.0f);
            ImGui::TableHeadersRow();

            for (const auto& item : cart_.items()) {
                ImGui::TableNextRow();
                ImGui::PushID(static_cast<int>(item.productId));

                ImGui::TableSetColumnIndex(0);
                ImGui::TextUnformatted(item.name.c_str());
                ImGui::TextDisabled("%s", item.barcode.c_str());

                ImGui::TableSetColumnIndex(1);
                const std::string unitPriceStr = formatRupiah(item.unitPrice);
                ImGui::TextUnformatted(unitPriceStr.c_str());

                ImGui::TableSetColumnIndex(2);
                if (ImGui::Button("-", ImVec2(28.0f, 0.0f))) {
                    pendingAction = {CartActionKind::Decrement, item.productId, item.quantity, item.name};
                }
                ImGui::SameLine();
                ImGui::Text("%lld", static_cast<long long>(item.quantity));
                ImGui::SameLine();
                ImGui::BeginDisabled(item.quantity >= item.availableStock);
                if (ImGui::Button("+", ImVec2(28.0f, 0.0f))) {
                    pendingAction = {CartActionKind::Increment, item.productId, item.quantity, item.name};
                }
                ImGui::EndDisabled();

                ImGui::TableSetColumnIndex(3);
                const std::string subStr = formatRupiah(item.subtotal());
                ImGui::TextUnformatted(subStr.c_str());

                ImGui::TableSetColumnIndex(4);
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.68f, 0.22f, 0.22f, 1.00f));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.82f, 0.28f, 0.28f, 1.00f));
                ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.55f, 0.17f, 0.17f, 1.00f));
                if (ImGui::Button("X", ImVec2(-1.0f, 0.0f))) {
                    pendingAction = {CartActionKind::Remove, item.productId, item.quantity, item.name};
                }
                ImGui::PopStyleColor(3);

                ImGui::PopID();
            }

            ImGui::EndTable();
        }
    }

    if (pendingAction.kind != CartActionKind::None) {
        try {
            if (pendingAction.kind == CartActionKind::Increment) {
                cart_.updateQuantity(pendingAction.productId, pendingAction.currentQty + 1);
            } else if (pendingAction.kind == CartActionKind::Decrement) {
                cart_.updateQuantity(pendingAction.productId, pendingAction.currentQty - 1);
            } else if (pendingAction.kind == CartActionKind::Remove) {
                cart_.removeItem(pendingAction.productId);
                showStatus("Item '" + pendingAction.productName + "' dihapus dari keranjang.", false);
            }
        } catch (const std::exception& e) {
            showStatus(e.what(), true);
        }
    }

    ImGui::Separator();
    ImGui::TextDisabled("Shortcut:  F2 Cari/Barcode  |  F4 Nominal Bayar  |  F9 Proses Bayar  |  Esc Reset Cari");

    ImGui::EndChild();

    ImGui::SameLine();

    // ===== PANEL KANAN: Ringkasan Total & Pembayaran =====
    ImGui::BeginChild("PosPayPanel", ImVec2(0.0f, panelHeight), ImGuiChildFlags_Borders);

    const std::int64_t total = cart_.totalAmount();
    const std::string totalStr = formatRupiah(total);

    ImGui::TextUnformatted("Total Belanja");
    ImGui::Separator();

    ImGui::Spacing();
    ImGui::SetWindowFontScale(2.05f);
    ImGui::TextColored(ImVec4(0.45f, 0.90f, 0.62f, 1.00f), "%s", totalStr.c_str());
    ImGui::SetWindowFontScale(1.0f);
    ImGui::TextDisabled("%zu produk unik  |  %lld total item",
                        cart_.uniqueItemCount(),
                        static_cast<long long>(cart_.totalQuantity()));

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::TextUnformatted("Uang Diterima (Rp) [F4]");
    if (focusPaidInput_) {
        ImGui::SetKeyboardFocusHere();
        focusPaidInput_ = false;
    }

    ImGui::SetNextItemWidth(-1.0f);
    const std::int64_t paidStep = 1000;
    const std::int64_t paidFastStep = 10000;
    ImGui::InputScalar(
        "##PosPaidAmount",
        ImGuiDataType_S64,
        &paidAmount_,
        &paidStep,
        &paidFastStep,
        "%lld"
    );
    const bool paidSubmittedByEnter = ImGui::IsItemDeactivatedAfterEdit() &&
        (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false));
    const bool paidInputBusy = ImGui::IsItemActive() || paidSubmittedByEnter;

    if (paidAmount_ < 0) {
        paidAmount_ = 0;
    }
    const std::string paidPreview = formatRupiah(paidAmount_);
    ImGui::TextDisabled("Terbaca: %s", paidPreview.c_str());

    ImGui::Spacing();
    ImGui::BeginDisabled(cart_.empty());
    if (ImGui::Button("Uang Pas", ImVec2(172.0f, 34.0f))) {
        paidAmount_ = total;
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Reset Nominal", ImVec2(-1.0f, 34.0f))) {
        paidAmount_ = 0;
    }

    const float quickBtnWidth = (ImGui::GetContentRegionAvail().x - 10.0f) * 0.5f;
    if (ImGui::Button("Rp10.000", ImVec2(quickBtnWidth, 32.0f))) {
        paidAmount_ = 10000;
    }
    ImGui::SameLine();
    if (ImGui::Button("Rp20.000", ImVec2(-1.0f, 32.0f))) {
        paidAmount_ = 20000;
    }
    if (ImGui::Button("Rp50.000", ImVec2(quickBtnWidth, 32.0f))) {
        paidAmount_ = 50000;
    }
    ImGui::SameLine();
    if (ImGui::Button("Rp100.000", ImVec2(-1.0f, 32.0f))) {
        paidAmount_ = 100000;
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    const std::int64_t change = paidAmount_ - total;
    ImGui::TextUnformatted("Kembalian");
    ImGui::SetWindowFontScale(1.45f);
    if (cart_.empty()) {
        ImGui::TextDisabled("Rp0");
    } else if (change >= 0) {
        const std::string changeStr = formatRupiah(change);
        ImGui::TextColored(ImVec4(0.40f, 0.88f, 0.56f, 1.00f), "%s", changeStr.c_str());
    } else {
        const std::string shortStr = "Kurang " + formatRupiah(-change);
        ImGui::TextColored(ImVec4(0.96f, 0.42f, 0.42f, 1.00f), "%s", shortStr.c_str());
    }
    ImGui::SetWindowFontScale(1.0f);

    ImGui::Spacing();
    ImGui::Spacing();

    const bool canPay = !cart_.empty() && paidAmount_ >= total;
    ImGui::BeginDisabled(!canPay);
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.56f, 0.34f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.22f, 0.68f, 0.42f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.14f, 0.45f, 0.27f, 1.00f));
    const bool payClicked = ImGui::Button("PROSES BAYAR (F9)", ImVec2(-1.0f, 48.0f));
    ImGui::PopStyleColor(3);
    ImGui::EndDisabled();

    ImGui::Spacing();
    ImGui::BeginDisabled(cart_.empty());
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.55f, 0.22f, 0.22f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.72f, 0.28f, 0.28f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.45f, 0.17f, 0.17f, 1.00f));
    if (ImGui::Button("Kosongkan Keranjang", ImVec2(-1.0f, 36.0f))) {
        openClearCartModal_ = true;
    }
    ImGui::PopStyleColor(3);
    ImGui::EndDisabled();

    ImGui::EndChild();

    if (payClicked || (paidSubmittedByEnter && canPay)) {
        handleCheckout();
    }

    handlePosShortcuts();
    processGlobalBarcodeInput(posInputBusy || paidInputBusy);
}

void App::renderHistoryTab() {
    const float availWidth = ImGui::GetContentRegionAvail().x;
    const float detailPanelWidth = 460.0f;
    const float listWidth = (availWidth > detailPanelWidth + 320.0f)
        ? (availWidth - detailPanelWidth - 10.0f)
        : availWidth;
    const float panelHeight = -34.0f;

    // ===== PANEL KIRI: Filter Tanggal, Ringkasan Omzet, & Daftar Nota =====
    ImGui::BeginChild("HistoryListPanel", ImVec2(listWidth, panelHeight), ImGuiChildFlags_Borders);

    ImGui::TextUnformatted("Riwayat Transaksi");
    ImGui::Separator();

    const float filterInputWidth = std::max(140.0f, ImGui::GetContentRegionAvail().x - 262.0f);
    ImGui::SetNextItemWidth(filterInputWidth);
    const bool filterSubmitted = ImGui::InputTextWithHint(
        "##HistoryDateFilter",
        "Filter tanggal: YYYY-MM-DD atau YYYY-MM",
        historyDateFilterBuf_.data(),
        historyDateFilterBuf_.size(),
        ImGuiInputTextFlags_EnterReturnsTrue
    );

    bool triggerFilterRefresh = filterSubmitted;
    ImGui::SameLine();
    if (ImGui::Button("Terapkan", ImVec2(84.0f, 0.0f))) {
        triggerFilterRefresh = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("Hari Ini", ImVec2(76.0f, 0.0f))) {
        copyToBuffer(historyDateFilterBuf_, todayDateString());
        triggerFilterRefresh = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("Semua", ImVec2(-1.0f, 0.0f))) {
        historyDateFilterBuf_.fill('\0');
        triggerFilterRefresh = true;
    }

    if (triggerFilterRefresh) {
        refreshHistory();
    }

    // Ringkasan KPI filter saat ini
    const std::string revenueStr = formatRupiah(historyTotalRevenue_);
    const std::string filterLabel = activeHistoryDateFilter_.empty()
        ? "Semua tanggal"
        : ("Filter: " + activeHistoryDateFilter_);
    ImGui::AlignTextToFramePadding();
    ImGui::Text("%s  |  %zu nota  |  Omzet: ", filterLabel.c_str(), historyTransactions_.size());
    ImGui::SameLine(0.0f, 0.0f);
    ImGui::TextColored(ImVec4(0.45f, 0.90f, 0.62f, 1.00f), "%s", revenueStr.c_str());

    ImGui::SameLine();
    const float refreshAvail = ImGui::GetContentRegionAvail().x;
    if (refreshAvail > 88.0f) {
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + refreshAvail - 88.0f);
    }
    if (ImGui::Button("Segarkan", ImVec2(88.0f, 0.0f))) {
        refreshHistory();
    }

    ImGui::Separator();

    if (historyTransactions_.empty()) {
        ImGui::Spacing();
        ImGui::TextDisabled("Belum ada transaksi untuk filter ini.");
    } else {
        constexpr ImGuiTableFlags tableFlags =
            ImGuiTableFlags_Borders |
            ImGuiTableFlags_RowBg |
            ImGuiTableFlags_ScrollY |
            ImGuiTableFlags_Resizable;

        std::optional<std::int64_t> pendingSelectTxId;
        if (ImGui::BeginTable("HistoryTable", 4, tableFlags, ImVec2(0.0f, 0.0f))) {
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::TableSetupColumn("Invoice", ImGuiTableColumnFlags_WidthFixed, 170.0f);
            ImGui::TableSetupColumn("Waktu", ImGuiTableColumnFlags_WidthStretch, 1.0f);
            ImGui::TableSetupColumn("Total", ImGuiTableColumnFlags_WidthFixed, 122.0f);
            ImGui::TableSetupColumn("Bayar", ImGuiTableColumnFlags_WidthFixed, 122.0f);
            ImGui::TableHeadersRow();

            for (const auto& tx : historyTransactions_) {
                ImGui::TableNextRow();
                ImGui::PushID(static_cast<int>(tx.id));

                const bool isSelected = selectedHistoryTx_.has_value() && selectedHistoryTx_->id == tx.id;
                ImGui::TableSetColumnIndex(0);
                if (ImGui::Selectable(
                        tx.invoiceNumber.c_str(),
                        isSelected,
                        ImGuiSelectableFlags_SpanAllColumns)) {
                    pendingSelectTxId = tx.id;
                }

                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(tx.createdAt.c_str());

                ImGui::TableSetColumnIndex(2);
                const std::string totalStr = formatRupiah(tx.totalAmount);
                ImGui::TextUnformatted(totalStr.c_str());

                ImGui::TableSetColumnIndex(3);
                const std::string paidStr = formatRupiah(tx.paidAmount);
                ImGui::TextUnformatted(paidStr.c_str());

                ImGui::PopID();
            }

            ImGui::EndTable();
        }

        if (pendingSelectTxId.has_value()) {
            selectHistoryTransaction(*pendingSelectTxId);
        }
    }

    ImGui::EndChild();

    ImGui::SameLine();

    // ===== PANEL KANAN: Detail Nota & Pratinjau Struk =====
    ImGui::BeginChild("HistoryDetailPanel", ImVec2(0.0f, panelHeight), ImGuiChildFlags_Borders);

    ImGui::TextUnformatted("Detail Nota & Struk Belanja");
    ImGui::Separator();

    if (!selectedHistoryTx_.has_value()) {
        ImGui::Spacing();
        ImGui::TextDisabled("Pilih salah satu baris transaksi di sebelah kiri");
        ImGui::TextDisabled("untuk melihat rincian snapshot barang dan pratinjau struk.");
        ImGui::EndChild();
        return;
    }

    const auto& tx = *selectedHistoryTx_;
    ImGui::Text("Invoice   : %s", tx.invoiceNumber.c_str());
    ImGui::Text("Waktu     : %s", tx.createdAt.c_str());
    const std::string totalStr = formatRupiah(tx.totalAmount);
    const std::string paidStr = formatRupiah(tx.paidAmount);
    const std::string changeStr = formatRupiah(tx.changeAmount);
    ImGui::Text("Total     : %s  |  Bayar: %s", totalStr.c_str(), paidStr.c_str());
    ImGui::TextColored(ImVec4(0.45f, 0.90f, 0.62f, 1.00f), "Kembalian : %s", changeStr.c_str());
    ImGui::Spacing();

    if (ImGui::BeginTabBar("HistoryDetailTabs")) {
        if (ImGui::BeginTabItem("Rincian Item")) {
            constexpr ImGuiTableFlags itemTableFlags =
                ImGuiTableFlags_Borders |
                ImGuiTableFlags_RowBg |
                ImGuiTableFlags_ScrollY;

            if (ImGui::BeginTable("HistoryItemsTable", 4, itemTableFlags, ImVec2(0.0f, -52.0f))) {
                ImGui::TableSetupScrollFreeze(0, 1);
                ImGui::TableSetupColumn("Barang (Snapshot)", ImGuiTableColumnFlags_WidthStretch, 1.0f);
                ImGui::TableSetupColumn("Harga", ImGuiTableColumnFlags_WidthFixed, 92.0f);
                ImGui::TableSetupColumn("Qty", ImGuiTableColumnFlags_WidthFixed, 44.0f);
                ImGui::TableSetupColumn("Subtotal", ImGuiTableColumnFlags_WidthFixed, 100.0f);
                ImGui::TableHeadersRow();

                for (const auto& item : tx.items) {
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    ImGui::TextUnformatted(item.nameSnap.c_str());
                    if (item.productId.has_value()) {
                        ImGui::TextDisabled("%s", item.barcodeSnap.c_str());
                    } else {
                        ImGui::TextDisabled("%s (produk dihapus)", item.barcodeSnap.c_str());
                    }

                    ImGui::TableSetColumnIndex(1);
                    const std::string unitStr = formatRupiah(item.unitPriceSnap);
                    ImGui::TextUnformatted(unitStr.c_str());

                    ImGui::TableSetColumnIndex(2);
                    ImGui::Text("%lld", static_cast<long long>(item.quantity));

                    ImGui::TableSetColumnIndex(3);
                    const std::string subStr = formatRupiah(item.subtotal);
                    ImGui::TextUnformatted(subStr.c_str());
                }

                ImGui::EndTable();
            }
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Pratinjau Struk")) {
            ImGuiIO& io = ImGui::GetIO();
            const bool hasMonoFont = io.Fonts->Fonts.Size > 1 && io.Fonts->Fonts[1] != nullptr;
            if (hasMonoFont) {
                ImGui::PushFont(io.Fonts->Fonts[1]);
            }

            if (!receiptPreviewBuf_.empty()) {
                ImGui::InputTextMultiline(
                    "##ReceiptPreview",
                    receiptPreviewBuf_.data(),
                    receiptPreviewBuf_.size(),
                    ImVec2(-1.0f, -52.0f),
                    ImGuiInputTextFlags_ReadOnly
                );
            }

            if (hasMonoFont) {
                ImGui::PopFont();
            }
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }

    ImGui::Spacing();
    const float actionWidth = (ImGui::GetContentRegionAvail().x - 10.0f) * 0.5f;
    if (ImGui::Button("Salin Struk", ImVec2(actionWidth, 36.0f))) {
        copyReceiptToClipboard(tx);
    }
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.56f, 0.34f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.22f, 0.68f, 0.42f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.14f, 0.45f, 0.27f, 1.00f));
    if (ImGui::Button("Ekspor Struk (.txt)", ImVec2(-1.0f, 36.0f))) {
        std::string feedback;
        exportReceiptToFile(tx, feedback);
    }
    ImGui::PopStyleColor(3);

    ImGui::EndChild();
}

void App::renderScannerSimulatorWindow() {
    if (!showSimulator_) {
        return;
    }

    ImGui::SetNextWindowSize(ImVec2(450.0f, 440.0f), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Simulator Barcode Scanner (HID)", &showSimulator_)) {
        ImGui::TextDisabled("Uji logika BarcodeScanner (batas jeda <= %lld ms + Enter).",
                            static_cast<long long>(scanner_.config().maxInterKeyGapMs));
        ImGui::Separator();

        ImGui::TextUnformatted("Barcode yang disimulasikan");
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::InputTextWithHint(
            "##SimBarcode",
            "Contoh: 8991002101015",
            simBarcodeBuf_.data(),
            simBarcodeBuf_.size()
        );

        ImGui::Spacing();
        ImGui::SliderInt("Jeda Antar Karakter (ms)", &simIntervalMs_, 5, 200);
        const float presetWidth = (ImGui::GetContentRegionAvail().x - 10.0f) * 0.5f;
        if (ImGui::Button("Preset: 15 ms (Scanner)", ImVec2(presetWidth, 0.0f))) {
            simIntervalMs_ = 15;
        }
        ImGui::SameLine();
        if (ImGui::Button("Preset: 120 ms (Manusia)", ImVec2(-1.0f, 0.0f))) {
            simIntervalMs_ = 120;
        }

        ImGui::Spacing();
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.56f, 0.34f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.22f, 0.68f, 0.42f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.14f, 0.45f, 0.27f, 1.00f));
        if (ImGui::Button("Kirim Simulasi Burst + Enter", ImVec2(-1.0f, 36.0f))) {
            const std::string simCode = bufferToTrimmedString(simBarcodeBuf_);
            const auto res = scanner_.simulateBurst(simCode, static_cast<std::int64_t>(simIntervalMs_));
            if (res.accepted) {
                handleScannedBarcode(res.value, "Simulator HID");
            } else {
                showStatus(res.reason, true);
            }
        }
        ImGui::PopStyleColor(3);

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::TextUnformatted("Diagnostik Deteksi Terakhir");
        const auto& last = scanner_.lastAttempt();
        if (last.reason.empty()) {
            ImGui::TextDisabled("Belum ada percobaan scan.");
        } else {
            const ImVec4 badgeColor = last.accepted
                ? ImVec4(0.40f, 0.88f, 0.56f, 1.00f)
                : ImVec4(0.96f, 0.42f, 0.42f, 1.00f);
            ImGui::TextColored(badgeColor, "%s", last.accepted ? "STATUS: DITERIMA" : "STATUS: DITOLAK");
            ImGui::TextWrapped("Pesan : %s", last.reason.c_str());
            if (!last.value.empty()) {
                ImGui::Text("Nilai : %s", last.value.c_str());
            }
            ImGui::Text("Jeda maks terukur : %lld ms", static_cast<long long>(last.maxObservedGapMs));
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("Pilih Cepat Produk Katalog");
        ImGui::SameLine();
        if (ImGui::SmallButton("Segarkan")) {
            simCatalog_ = productRepo_.findAll();
        }

        if (ImGui::BeginTable("SimCatalogTable", 3,
                              ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY,
                              ImVec2(0.0f, 130.0f))) {
            ImGui::TableSetupColumn("Produk", ImGuiTableColumnFlags_WidthStretch, 1.0f);
            ImGui::TableSetupColumn("Stok", ImGuiTableColumnFlags_WidthFixed, 50.0f);
            ImGui::TableSetupColumn("Aksi", ImGuiTableColumnFlags_WidthFixed, 72.0f);

            for (const auto& product : simCatalog_) {
                ImGui::TableNextRow();
                ImGui::PushID(static_cast<int>(product.id));

                ImGui::TableSetColumnIndex(0);
                ImGui::TextUnformatted(product.name.c_str());
                ImGui::TextDisabled("%s", product.barcode.c_str());

                ImGui::TableSetColumnIndex(1);
                ImGui::Text("%lld", static_cast<long long>(product.stock));

                ImGui::TableSetColumnIndex(2);
                if (ImGui::Button("Scan", ImVec2(-1.0f, 0.0f))) {
                    copyToBuffer(simBarcodeBuf_, product.barcode);
                    const auto res = scanner_.simulateBurst(
                        product.barcode,
                        static_cast<std::int64_t>(simIntervalMs_)
                    );
                    if (res.accepted) {
                        handleScannedBarcode(res.value, "Simulator HID");
                    } else {
                        showStatus(res.reason, true);
                    }
                }

                ImGui::PopID();
            }

            ImGui::EndTable();
        }
    }
    ImGui::End();
}

void App::handlePosShortcuts() {
    if (ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId)) {
        return;
    }

    if (ImGui::IsKeyPressed(ImGuiKey_F2, false)) {
        focusPosInput_ = true;
        focusPaidInput_ = false;
    } else if (ImGui::IsKeyPressed(ImGuiKey_F4, false)) {
        focusPaidInput_ = true;
        focusPosInput_ = false;
    } else if (ImGui::IsKeyPressed(ImGuiKey_F9, false)) {
        if (cart_.empty()) {
            showStatus("Keranjang masih kosong.", true);
        } else if (paidAmount_ < cart_.totalAmount()) {
            showStatus("Nominal uang diterima kurang dari total belanja.", true);
            focusPaidInput_ = true;
        } else {
            handleCheckout();
        }
    } else if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        if (!lastPosSearchQuery_.empty()) {
            clearPosSearch();
            focusPosInput_ = true;
        }
    }
}

void App::processGlobalBarcodeInput(bool textInputBusy) {
    const std::int64_t nowMs = steadyNowMs();

    if (textInputBusy || ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId) || ImGui::GetIO().WantTextInput) {
        scanner_.reset();
        return;
    }

    ImGuiIO& io = ImGui::GetIO();
    for (int i = 0; i < io.InputQueueCharacters.Size; ++i) {
        const ImWchar ch = io.InputQueueCharacters[i];
        if (static_cast<unsigned int>(ch) >= 1u && static_cast<unsigned int>(ch) <= 127u) {
            scanner_.feedChar(static_cast<char>(ch), nowMs);
        }
    }

    if (ImGui::IsKeyPressed(ImGuiKey_Enter, false) ||
        ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false)) {
        if (const auto code = scanner_.feedEnter(nowMs)) {
            handleScannedBarcode(*code, "HID Global");
        }
    } else {
        scanner_.tick(nowMs);
    }
}

void App::handlePosSearchSubmit() {
    const std::string query = bufferToTrimmedString(posSearchBuf_);
    if (query.empty()) {
        return;
    }

    if (const auto exactMatch = productRepo_.findByBarcode(query)) {
        addProductToCart(*exactMatch);
        return;
    }

    refreshPosSearch();
    if (posSearchResults_.size() == 1) {
        addProductToCart(posSearchResults_.front());
    } else if (posSearchResults_.empty()) {
        showStatus("Produk atau barcode '" + query + "' tidak ditemukan.", true);
        focusPosInput_ = true;
    } else {
        showStatus("Ditemukan " + std::to_string(posSearchResults_.size()) +
                   " produk. Klik tombol 'Pilih' pada daftar hasil.", false);
        focusPosInput_ = true;
    }
}

void App::handleScannedBarcode(const std::string& barcode, const std::string& source) {
    if (const auto found = productRepo_.findByBarcode(barcode)) {
        addProductToCart(*found, source);
    } else {
        showStatus("[" + source + "] Barcode '" + barcode + "' tidak terdaftar di katalog.", true);
    }
}

void App::addProductToCart(const core::Product& product, const std::string& sourceLabel) {
    try {
        cart_.addProduct(product, 1);
        clearPosSearch();
        const std::string prefix = sourceLabel.empty() ? "" : ("[" + sourceLabel + "] ");
        showStatus(prefix + "Ditambahkan: " + product.name + " (" + formatRupiah(product.price) + ")", false);
    } catch (const std::exception& e) {
        showStatus(e.what(), true);
    }
    focusPosInput_ = true;
}

void App::handleCheckout() {
    try {
        const core::Transaction savedTx = checkoutService_.checkout(cart_, paidAmount_);
        lastCompletedTx_ = savedTx;
        openReceiptModal_ = true;

        paidAmount_ = 0;
        clearPosSearch();
        refreshProducts();
        savedTransactionCount_ = txRepo_.findAll().size();

        showStatus("Transaksi " + savedTx.invoiceNumber + " berhasil disimpan!", false);
    } catch (const std::exception& e) {
        showStatus(e.what(), true);
    }
}

void App::renderProductsTab() {
    const float availWidth = ImGui::GetContentRegionAvail().x;
    const float formWidth = 360.0f;
    const float listWidth = (availWidth > formWidth + 260.0f)
        ? (availWidth - formWidth - 10.0f)
        : availWidth;
    const float panelHeight = -34.0f;

    ImGui::BeginChild("ProductListPanel", ImVec2(listWidth, panelHeight), ImGuiChildFlags_Borders);

    ImGui::TextUnformatted("Katalog Produk");
    ImGui::Separator();

    ImGui::SetNextItemWidth(-95.0f);
    if (ImGui::InputTextWithHint(
            "##SearchProduct",
            "Cari nama barang atau barcode...",
            productSearchBuf_.data(),
            productSearchBuf_.size())) {
        refreshProducts();
    }

    ImGui::SameLine();
    if (ImGui::Button("Reset", ImVec2(-1.0f, 0.0f))) {
        productSearchBuf_.fill('\0');
        refreshProducts();
    }

    ImGui::TextDisabled("Menampilkan %zu produk", products_.size());

    constexpr ImGuiTableFlags tableFlags =
        ImGuiTableFlags_Borders |
        ImGuiTableFlags_RowBg |
        ImGuiTableFlags_ScrollY |
        ImGuiTableFlags_Resizable;

    if (ImGui::BeginTable("CatalogTable", 5, tableFlags, ImVec2(0.0f, 0.0f))) {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn("Barcode", ImGuiTableColumnFlags_WidthFixed, 145.0f);
        ImGui::TableSetupColumn("Nama Produk", ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn("Harga", ImGuiTableColumnFlags_WidthFixed, 115.0f);
        ImGui::TableSetupColumn("Stok", ImGuiTableColumnFlags_WidthFixed, 65.0f);
        ImGui::TableSetupColumn("Aksi", ImGuiTableColumnFlags_WidthFixed, 130.0f);
        ImGui::TableHeadersRow();

        for (const auto& product : products_) {
            ImGui::TableNextRow();
            ImGui::PushID(static_cast<int>(product.id));

            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(product.barcode.c_str());

            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(product.name.c_str());

            ImGui::TableSetColumnIndex(2);
            const std::string priceText = formatRupiah(product.price);
            ImGui::TextUnformatted(priceText.c_str());

            ImGui::TableSetColumnIndex(3);
            if (product.stock <= 5) {
                ImGui::TextColored(ImVec4(0.98f, 0.68f, 0.28f, 1.00f), "%lld",
                                   static_cast<long long>(product.stock));
            } else {
                ImGui::Text("%lld", static_cast<long long>(product.stock));
            }

            ImGui::TableSetColumnIndex(4);
            if (ImGui::Button("Edit")) {
                startEditProduct(product);
            }
            ImGui::SameLine();

            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.68f, 0.22f, 0.22f, 1.00f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.82f, 0.28f, 0.28f, 1.00f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.55f, 0.17f, 0.17f, 1.00f));
            if (ImGui::Button("Hapus")) {
                pendingDeleteId_ = product.id;
                pendingDeleteName_ = product.name;
                openDeleteModal_ = true;
            }
            ImGui::PopStyleColor(3);

            ImGui::PopID();
        }

        ImGui::EndTable();
    }

    ImGui::EndChild();

    ImGui::SameLine();

    ImGui::BeginChild("ProductFormPanel", ImVec2(0.0f, panelHeight), ImGuiChildFlags_Borders);

    if (editingProductId_.has_value()) {
        ImGui::Text("Edit Produk (#%lld)", static_cast<long long>(*editingProductId_));
    } else {
        ImGui::TextUnformatted("Tambah Produk Baru");
    }
    ImGui::Separator();

    ImGui::TextUnformatted("Barcode");
    ImGui::SetNextItemWidth(-1.0f);
    ImGui::InputTextWithHint(
        "##FormBarcode",
        "Contoh: 8991002101015",
        formBarcodeBuf_.data(),
        formBarcodeBuf_.size()
    );

    ImGui::TextUnformatted("Nama Produk");
    ImGui::SetNextItemWidth(-1.0f);
    ImGui::InputTextWithHint(
        "##FormName",
        "Contoh: Teh Botol Sosro 450ml",
        formNameBuf_.data(),
        formNameBuf_.size()
    );

    ImGui::TextUnformatted("Harga (Rp)");
    ImGui::SetNextItemWidth(-1.0f);
    const std::int64_t priceStep = 500;
    const std::int64_t priceFastStep = 5000;
    ImGui::InputScalar("##FormPrice", ImGuiDataType_S64, &formPrice_, &priceStep, &priceFastStep, "%lld");
    if (formPrice_ < 0) {
        formPrice_ = 0;
    }
    const std::string pricePreview = formatRupiah(formPrice_);
    ImGui::TextDisabled("Pratinjau: %s", pricePreview.c_str());

    ImGui::TextUnformatted("Stok");
    ImGui::SetNextItemWidth(-1.0f);
    const std::int64_t stockStep = 1;
    const std::int64_t stockFastStep = 10;
    ImGui::InputScalar("##FormStock", ImGuiDataType_S64, &formStock_, &stockStep, &stockFastStep, "%lld");
    if (formStock_ < 0) {
        formStock_ = 0;
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.56f, 0.34f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.22f, 0.68f, 0.42f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.14f, 0.45f, 0.27f, 1.00f));
    const char* submitLabel = editingProductId_.has_value() ? "Simpan Perubahan" : "Simpan Produk";
    if (ImGui::Button(submitLabel, ImVec2(-1.0f, 38.0f))) {
        submitProductForm();
    }
    ImGui::PopStyleColor(3);

    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.24f, 0.28f, 0.34f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.32f, 0.36f, 0.44f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.19f, 0.22f, 0.28f, 1.00f));
    const char* clearLabel = editingProductId_.has_value() ? "Batal Edit" : "Bersihkan Form";
    if (ImGui::Button(clearLabel, ImVec2(-1.0f, 34.0f))) {
        resetProductForm();
    }
    ImGui::PopStyleColor(3);

    ImGui::EndChild();
}

void App::renderDeleteConfirmationModal() {
    if (openDeleteModal_) {
        ImGui::OpenPopup("Konfirmasi Hapus Produk");
        openDeleteModal_ = false;
    }

    if (ImGui::BeginPopupModal("Konfirmasi Hapus Produk", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("Hapus produk '%s' dari katalog?", pendingDeleteName_.c_str());
        ImGui::TextDisabled("Riwayat transaksi lama tetap aman (snapshot tersimpan).");
        ImGui::Spacing();

        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.68f, 0.22f, 0.22f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.82f, 0.28f, 0.28f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.55f, 0.17f, 0.17f, 1.00f));
        if (ImGui::Button("Ya, Hapus", ImVec2(120.0f, 0.0f))) {
            if (pendingDeleteId_.has_value()) {
                try {
                    const std::int64_t targetId = *pendingDeleteId_;
                    if (productRepo_.remove(targetId)) {
                        cart_.removeItem(targetId);
                        if (editingProductId_ == targetId) {
                            resetProductForm();
                        }
                        refreshProducts();
                        showStatus("Produk '" + pendingDeleteName_ + "' berhasil dihapus.", false);
                    } else {
                        showStatus("Produk tidak ditemukan di database.", true);
                    }
                } catch (const std::exception& e) {
                    showStatus(e.what(), true);
                }
            }
            pendingDeleteId_.reset();
            ImGui::CloseCurrentPopup();
        }
        ImGui::PopStyleColor(3);

        ImGui::SameLine();
        if (ImGui::Button("Batal", ImVec2(120.0f, 0.0f))) {
            pendingDeleteId_.reset();
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}

void App::renderClearCartModal() {
    if (openClearCartModal_) {
        ImGui::OpenPopup("Konfirmasi Kosongkan Keranjang");
        openClearCartModal_ = false;
    }

    if (ImGui::BeginPopupModal("Konfirmasi Kosongkan Keranjang", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("Kosongkan semua barang (%lld pcs) dari keranjang?",
                    static_cast<long long>(cart_.totalQuantity()));
        ImGui::Spacing();

        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.68f, 0.22f, 0.22f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.82f, 0.28f, 0.28f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.55f, 0.17f, 0.17f, 1.00f));
        if (ImGui::Button("Ya, Kosongkan", ImVec2(140.0f, 0.0f))) {
            cart_.clear();
            paidAmount_ = 0;
            focusPosInput_ = true;
            showStatus("Keranjang belanja dikosongkan.", false);
            ImGui::CloseCurrentPopup();
        }
        ImGui::PopStyleColor(3);

        ImGui::SameLine();
        if (ImGui::Button("Batal", ImVec2(120.0f, 0.0f))) {
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}

void App::renderReceiptSummaryModal() {
    if (openReceiptModal_) {
        receiptModalFeedback_.clear();
        receiptModalFeedbackError_ = false;
        ImGui::OpenPopup("Transaksi Berhasil");
        openReceiptModal_ = false;
    }

    if (ImGui::BeginPopupModal("Transaksi Berhasil", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        if (lastCompletedTx_.has_value()) {
            const auto& tx = *lastCompletedTx_;
            ImGui::TextColored(ImVec4(0.40f, 0.88f, 0.56f, 1.00f),
                               "Pembayaran berhasil disimpan!");
            ImGui::Separator();

            ImGui::Text("Invoice : %s", tx.invoiceNumber.c_str());
            ImGui::Text("Waktu   : %s", tx.createdAt.c_str());
            ImGui::Spacing();

            if (ImGui::BeginTable("ReceiptPreviewTable", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg, ImVec2(440.0f, 0.0f))) {
                ImGui::TableSetupColumn("Barang", ImGuiTableColumnFlags_WidthStretch, 1.0f);
                ImGui::TableSetupColumn("Qty", ImGuiTableColumnFlags_WidthFixed, 55.0f);
                ImGui::TableSetupColumn("Subtotal", ImGuiTableColumnFlags_WidthFixed, 120.0f);
                ImGui::TableHeadersRow();

                for (const auto& item : tx.items) {
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    ImGui::TextUnformatted(item.nameSnap.c_str());
                    ImGui::TableSetColumnIndex(1);
                    ImGui::Text("%lld", static_cast<long long>(item.quantity));
                    ImGui::TableSetColumnIndex(2);
                    const std::string subStr = formatRupiah(item.subtotal);
                    ImGui::TextUnformatted(subStr.c_str());
                }
                ImGui::EndTable();
            }

            ImGui::Spacing();
            const std::string totalStr = formatRupiah(tx.totalAmount);
            const std::string paidStr = formatRupiah(tx.paidAmount);
            const std::string changeStr = formatRupiah(tx.changeAmount);
            ImGui::Text("Total     : %s", totalStr.c_str());
            ImGui::Text("Bayar     : %s", paidStr.c_str());
            ImGui::TextColored(ImVec4(0.45f, 0.90f, 0.62f, 1.00f),
                               "Kembalian : %s", changeStr.c_str());

            if (!receiptModalFeedback_.empty()) {
                ImGui::Spacing();
                const ImVec4 feedbackColor = receiptModalFeedbackError_
                    ? ImVec4(0.96f, 0.42f, 0.42f, 1.00f)
                    : ImVec4(0.40f, 0.88f, 0.56f, 1.00f);
                ImGui::TextColored(feedbackColor, "%s", receiptModalFeedback_.c_str());
            }

            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();

            if (ImGui::Button("Salin Struk", ImVec2(120.0f, 36.0f))) {
                copyReceiptToClipboard(tx);
                receiptModalFeedback_ = "Struk disalin ke clipboard.";
                receiptModalFeedbackError_ = false;
            }
            ImGui::SameLine();
            if (ImGui::Button("Ekspor (.txt)", ImVec2(125.0f, 36.0f))) {
                std::string feedback;
                const bool ok = exportReceiptToFile(tx, feedback);
                receiptModalFeedback_ = feedback;
                receiptModalFeedbackError_ = !ok;
            }
            ImGui::SameLine();
        }

        const bool closeByKey = !ImGui::IsWindowAppearing() &&
            (ImGui::IsKeyPressed(ImGuiKey_Escape, false) ||
             ImGui::IsKeyPressed(ImGuiKey_Enter, false) ||
             ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false));

        if (ImGui::Button("Transaksi Baru", ImVec2(175.0f, 36.0f)) || closeByKey) {
            focusPosInput_ = true;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SetItemDefaultFocus();

        ImGui::EndPopup();
    }
}

void App::refreshProducts() {
    const std::string keyword = bufferToTrimmedString(productSearchBuf_);
    products_ = productRepo_.search(keyword);
    if (showSimulator_) {
        simCatalog_ = productRepo_.findAll();
    }
    refreshPosSearch();
}

void App::refreshPosSearch() {
    if (lastPosSearchQuery_.empty()) {
        posSearchResults_.clear();
        return;
    }
    posSearchResults_ = productRepo_.search(lastPosSearchQuery_);
}

void App::refreshHistory() {
    const std::string filter = bufferToTrimmedString(historyDateFilterBuf_);
    if (!isValidDateFilter(filter)) {
        showStatus("Format tanggal hanya boleh berisi angka dan tanda '-' (contoh: 2026-12-22).", true);
        return;
    }

    activeHistoryDateFilter_ = filter;
    if (activeHistoryDateFilter_.empty()) {
        historyTransactions_ = txRepo_.findAll();
        savedTransactionCount_ = historyTransactions_.size();
    } else {
        historyTransactions_ = txRepo_.findByDate(activeHistoryDateFilter_);
        savedTransactionCount_ = txRepo_.findAll().size();
    }

    historyTotalRevenue_ = 0;
    for (const auto& tx : historyTransactions_) {
        historyTotalRevenue_ += tx.totalAmount;
    }

    if (selectedHistoryTx_.has_value()) {
        const std::int64_t selectedId = selectedHistoryTx_->id;
        const bool stillPresent = std::any_of(
            historyTransactions_.begin(),
            historyTransactions_.end(),
            [selectedId](const core::Transaction& tx) { return tx.id == selectedId; }
        );
        if (!stillPresent) {
            clearHistorySelection();
        }
    }
}

void App::selectHistoryTransaction(std::int64_t txId) {
    try {
        auto loaded = txRepo_.findById(txId);
        if (!loaded.has_value()) {
            clearHistorySelection();
            showStatus("Data transaksi tidak ditemukan di database.", true);
            return;
        }
        selectedHistoryTx_ = std::move(loaded);
        selectedReceiptText_ = core::formatReceiptText(*selectedHistoryTx_);
        receiptPreviewBuf_.assign(selectedReceiptText_.begin(), selectedReceiptText_.end());
        receiptPreviewBuf_.push_back('\0');
    } catch (const std::exception& e) {
        showStatus(e.what(), true);
    }
}

void App::clearHistorySelection() {
    selectedHistoryTx_.reset();
    selectedReceiptText_.clear();
    receiptPreviewBuf_.clear();
}

void App::copyReceiptToClipboard(const core::Transaction& tx) {
    const std::string text = core::formatReceiptText(tx);
    ImGui::SetClipboardText(text.c_str());
    showStatus("Struk " + tx.invoiceNumber + " disalin ke clipboard.", false);
}

bool App::exportReceiptToFile(const core::Transaction& tx, std::string& feedbackOut) {
    try {
        const std::filesystem::path savedPath = core::saveReceiptToFile(tx, "receipts");
        feedbackOut = "Tersimpan: " + savedPath.string();
        showStatus("Struk diekspor ke '" + savedPath.string() + "'.", false);
        return true;
    } catch (const std::exception& e) {
        feedbackOut = std::string("Gagal ekspor: ") + e.what();
        showStatus(feedbackOut, true);
        return false;
    }
}

void App::clearPosSearch() {
    posSearchBuf_.fill('\0');
    lastPosSearchQuery_.clear();
    posSearchResults_.clear();
}

void App::resetProductForm() {
    editingProductId_.reset();
    formBarcodeBuf_.fill('\0');
    formNameBuf_.fill('\0');
    formPrice_ = 0;
    formStock_ = 0;
}

void App::startEditProduct(const core::Product& product) {
    editingProductId_ = product.id;
    copyToBuffer(formBarcodeBuf_, product.barcode);
    copyToBuffer(formNameBuf_, product.name);
    formPrice_ = product.price;
    formStock_ = product.stock;
}

void App::submitProductForm() {
    const std::string barcode = bufferToTrimmedString(formBarcodeBuf_);
    const std::string name = bufferToTrimmedString(formNameBuf_);

    if (barcode.empty()) {
        showStatus("Barcode tidak boleh kosong.", true);
        return;
    }
    if (name.empty()) {
        showStatus("Nama produk tidak boleh kosong.", true);
        return;
    }
    if (formPrice_ < 0 || formStock_ < 0) {
        showStatus("Harga dan stok tidak boleh bernilai negatif.", true);
        return;
    }

    try {
        if (editingProductId_.has_value()) {
            core::Product updated;
            updated.id = *editingProductId_;
            updated.barcode = barcode;
            updated.name = name;
            updated.price = formPrice_;
            updated.stock = formStock_;

            if (productRepo_.update(updated)) {
                refreshProducts();
                showStatus("Produk '" + name + "' berhasil diperbarui.", false);
                resetProductForm();
            } else {
                showStatus("Produk tidak ditemukan untuk diperbarui.", true);
            }
        } else {
            core::Product created;
            created.barcode = barcode;
            created.name = name;
            created.price = formPrice_;
            created.stock = formStock_;

            productRepo_.create(created);
            refreshProducts();
            showStatus("Produk '" + name + "' berhasil ditambahkan.", false);
            resetProductForm();
        }
    } catch (const std::exception& e) {
        showStatus(e.what(), true);
    }
}

void App::showStatus(const std::string& message, bool isError) {
    statusMessage_ = message;
    statusIsError_ = isError;
    statusExpireTime_ = ImGui::GetTime() + 4.5;
}

} // namespace kasircore::ui