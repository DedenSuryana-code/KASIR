#include <cstdio>
#include <exception>
#include <optional>
#include <string>
#include <vector>

#include <GLFW/glfw3.h>
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include "sqlite3.h"

#include "core/Product.hpp"
#include "core/Transaction.hpp"
#include "database/Database.hpp"
#include "database/ProductRepository.hpp"
#include "database/TransactionRepository.hpp"

static void glfw_error_callback(int error, const char* description) {
    std::fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}

int main() {
    std::optional<kasircore::database::Database> db;
    std::string dbStatus;
    std::string rollbackStatus;
    std::vector<kasircore::core::Product> products;
    std::optional<kasircore::core::Transaction> sampleTx;
    std::size_t totalTransactions = 0;

    try {
        db.emplace("kasircore.db");
        db->initializeSchema();

        kasircore::database::ProductRepository productRepo(*db);
        kasircore::database::TransactionRepository txRepo(*db);

        // Pastikan produk contoh tersedia
        if (productRepo.findAll().empty()) {
            productRepo.create({0, "8991002101015", "Indomie Goreng Original", 3500, 50, ""});
            productRepo.create({0, "8992761136017", "Aqua Air Mineral 600ml", 4000, 30, ""});
            productRepo.create({0, "8999999001234", "Pulpen Gel Hitam 0.5mm", 5000, 20, ""});
        }

        const auto indomie = productRepo.findByBarcode("8991002101015");
        const auto aqua = productRepo.findByBarcode("8992761136017");

        // 1. Uji transaksi normal (dijalankan sekali saja)
        if (indomie && aqua && !txRepo.findByInvoiceNumber("INV-TEST-001").has_value()) {
            kasircore::core::Transaction tx;
            tx.invoiceNumber = "INV-TEST-001";
            tx.items.push_back({0, 0, indomie->id, indomie->barcode, indomie->name, indomie->price, 2, indomie->price * 2});
            tx.items.push_back({0, 0, aqua->id, aqua->barcode, aqua->name, aqua->price, 1, aqua->price * 1});
            tx.totalAmount = indomie->price * 2 + aqua->price * 1;
            tx.paidAmount = 20000;
            tx.changeAmount = tx.paidAmount - tx.totalAmount;
            txRepo.create(tx);
        }

        // 2. Uji rollback atomik: item ke-1 cukup, item ke-2 sengaja melebihi stok
        if (indomie && aqua) {
            const auto stockBefore = productRepo.findByBarcode("8991002101015")->stock;

            kasircore::core::Transaction failTx;
            failTx.invoiceNumber = "INV-FAIL-TEST";
            failTx.items.push_back({0, 0, indomie->id, indomie->barcode, indomie->name, indomie->price, 1, indomie->price});
            failTx.items.push_back({0, 0, aqua->id, aqua->barcode, aqua->name, aqua->price, 999, aqua->price * 999});
            failTx.totalAmount = indomie->price + aqua->price * 999;
            failTx.paidAmount = failTx.totalAmount;
            failTx.changeAmount = 0;

            std::string errorMsg;
            try {
                txRepo.create(failTx);
            } catch (const std::exception& e) {
                errorMsg = e.what();
            }

            const auto stockAfter = productRepo.findByBarcode("8991002101015")->stock;
            const bool failSaved = txRepo.findByInvoiceNumber("INV-FAIL-TEST").has_value();

            if (!errorMsg.empty() && stockBefore == stockAfter && !failSaved) {
                rollbackStatus = "BERHASIL (stok Indomie tetap " + std::to_string(stockAfter) +
                                 ", invoice gagal tidak tersimpan)";
            } else {
                rollbackStatus = "GAGAL! Periksa TransactionGuard.";
            }
        }

        sampleTx = txRepo.findByInvoiceNumber("INV-TEST-001");
        totalTransactions = txRepo.findAll().size();
        products = productRepo.findAll();
        dbStatus = "Terhubung & TransactionRepository siap";
    } catch (const std::exception& e) {
        dbStatus = std::string("Error: ") + e.what();
    }

    glfwSetErrorCallback(glfw_error_callback);
    if (!glfwInit()) {
        return 1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(960, 640, "KasirCore - Uji TransactionRepository", nullptr, nullptr);
    if (window == nullptr) {
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    while (!glfwWindowShouldClose(window)) {
        glfwWaitEventsTimeout(0.05);

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        ImGui::Begin("Uji Layer Database - Transaksi & Stok");
        ImGui::Text("Versi SQLite3   : %s", sqlite3_libversion());
        ImGui::Text("Status Database : %s", dbStatus.c_str());
        ImGui::Text("Uji Rollback    : %s", rollbackStatus.c_str());
        ImGui::Text("Total Nota      : %zu", totalTransactions);
        ImGui::Separator();

        ImGui::Text("Stok Produk Saat Ini:");
        if (ImGui::BeginTable("TabelProduk", 4, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) {
            ImGui::TableSetupColumn("Barcode");
            ImGui::TableSetupColumn("Nama Produk");
            ImGui::TableSetupColumn("Harga (Rp)");
            ImGui::TableSetupColumn("Stok");
            ImGui::TableHeadersRow();

            for (const auto& p : products) {
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::TextUnformatted(p.barcode.c_str());
                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(p.name.c_str());
                ImGui::TableSetColumnIndex(2);
                ImGui::Text("%lld", static_cast<long long>(p.price));
                ImGui::TableSetColumnIndex(3);
                ImGui::Text("%lld", static_cast<long long>(p.stock));
            }
            ImGui::EndTable();
        }

        if (sampleTx.has_value()) {
            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Text("Detail Invoice: %s | Waktu: %s",
                        sampleTx->invoiceNumber.c_str(),
                        sampleTx->createdAt.c_str());
            ImGui::Text("Total: Rp%lld | Bayar: Rp%lld | Kembali: Rp%lld",
                        static_cast<long long>(sampleTx->totalAmount),
                        static_cast<long long>(sampleTx->paidAmount),
                        static_cast<long long>(sampleTx->changeAmount));

            if (ImGui::BeginTable("TabelItemNota", 4, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) {
                ImGui::TableSetupColumn("Produk (Snapshot)");
                ImGui::TableSetupColumn("Harga Satuan");
                ImGui::TableSetupColumn("Qty");
                ImGui::TableSetupColumn("Subtotal");
                ImGui::TableHeadersRow();

                for (const auto& item : sampleTx->items) {
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    ImGui::TextUnformatted(item.nameSnap.c_str());
                    ImGui::TableSetColumnIndex(1);
                    ImGui::Text("%lld", static_cast<long long>(item.unitPriceSnap));
                    ImGui::TableSetColumnIndex(2);
                    ImGui::Text("%lld", static_cast<long long>(item.quantity));
                    ImGui::TableSetColumnIndex(3);
                    ImGui::Text("%lld", static_cast<long long>(item.subtotal));
                }
                ImGui::EndTable();
            }
        }
        ImGui::End();

        ImGui::Render();
        int display_w = 0;
        int display_h = 0;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        glClearColor(0.10f, 0.12f, 0.15f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}