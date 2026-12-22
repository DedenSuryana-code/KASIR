#include "ui/App.hpp"

#include "core/CheckoutService.hpp"
#include "database/ProductRepository.hpp"
#include "database/TransactionRepository.hpp"
#include "ui/Format.hpp"

#include "imgui.h"

#include <cstdint>
#include <exception>
#include <string>

namespace kasircore::ui {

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
    // Jendela utama mengisi penuh area layar aplikasi (edge-to-edge)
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

    // Area tab utama (menyisakan ruang bawah untuk status bar jika aktif)
    if (ImGui::BeginTabBar("MainTabs")) {
        if (ImGui::BeginTabItem("Kasir")) {
            renderPosPlaceholder();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Produk")) {
            renderProductsTab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Riwayat")) {
            renderHistoryPlaceholder();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    renderDeleteConfirmationModal();

    // Tampilkan notifikasi singkat selama beberapa detik
    if (!statusMessage_.empty() && ImGui::GetTime() < statusExpireTime_) {
        const ImVec4 color = statusIsError_
            ? ImVec4(0.96f, 0.42f, 0.42f, 1.00f)
            : ImVec4(0.40f, 0.88f, 0.56f, 1.00f);
        ImGui::SetCursorPosY(ImGui::GetWindowHeight() - 32.0f);
        ImGui::TextColored(color, "%s", statusMessage_.c_str());
    }

    ImGui::End();
}

void App::renderPosPlaceholder() {
    ImGui::Spacing();
    ImGui::BeginChild("PosPlaceholder", ImVec2(0.0f, -36.0f), ImGuiChildFlags_Borders);
    ImGui::TextUnformatted("Layar Kasir Utama akan dibangun di Tahap 4.2.");
    ImGui::Separator();
    ImGui::TextDisabled("Status saat ini: %zu item unik di keranjang belanja.", cart_.uniqueItemCount());
    ImGui::TextDisabled("Buka tab 'Produk' terlebih dahulu untuk menambah atau mengedit katalog barang.");
    ImGui::EndChild();
}

void App::renderHistoryPlaceholder() {
    ImGui::Spacing();
    ImGui::BeginChild("HistoryPlaceholder", ImVec2(0.0f, -36.0f), ImGuiChildFlags_Borders);
    ImGui::TextUnformatted("Halaman Riwayat Transaksi & Struk Belanja akan dibangun di Tahap 6.");
    ImGui::Separator();
    ImGui::TextDisabled("Jumlah transaksi tersimpan di database: %zu nota.", savedTransactionCount_);
    if (ImGui::Button("Segarkan Jumlah Nota")) {
        savedTransactionCount_ = txRepo_.findAll().size();
    }
    ImGui::EndChild();
}

void App::renderProductsTab() {
    const float availWidth = ImGui::GetContentRegionAvail().x;
    const float formWidth = 360.0f;
    const float listWidth = (availWidth > formWidth + 260.0f)
        ? (availWidth - formWidth - 10.0f)
        : availWidth;
    const float panelHeight = -34.0f;

    // ===== PANEL KIRI: Pencarian & Tabel Produk =====
    ImGui::BeginChild("ProductListPanel", ImVec2(listWidth, panelHeight), ImGuiChildFlags_Borders);

    ImGui::TextUnformatted("Katalog Produk");
    ImGui::Separator();

    // Baris pencarian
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

    // ===== PANEL KANAN: Form Tambah / Edit Produk =====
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

    // Tombol simpan utama (hijau)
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
                        // Pastikan keranjang & form edit tidak menyimpan data usang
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

void App::refreshProducts() {
    const std::string keyword = bufferToTrimmedString(productSearchBuf_);
    products_ = productRepo_.search(keyword);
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
        // Contoh: barcode duplikat akan tertangkap rapi di sini
        showStatus(e.what(), true);
    }
}

void App::showStatus(const std::string& message, bool isError) {
    statusMessage_ = message;
    statusIsError_ = isError;
    statusExpireTime_ = ImGui::GetTime() + 4.5;
}

} // namespace kasircore::ui