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
#include "database/Database.hpp"
#include "database/ProductRepository.hpp"

static void glfw_error_callback(int error, const char* description) {
    std::fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}

int main() {
    std::optional<kasircore::database::Database> db;
    std::string dbStatus;
    std::string lookupStatus;
    std::vector<kasircore::core::Product> products;

    try {
        db.emplace("kasircore.db");
        db->initializeSchema();

        kasircore::database::ProductRepository productRepo(*db);

        // Isi data contoh sekali saja jika tabel produk masih kosong
        if (productRepo.findAll().empty()) {
            productRepo.create({0, "8991002101015", "Indomie Goreng Original", 3500, 50, ""});
            productRepo.create({0, "8992761136017", "Aqua Air Mineral 600ml", 4000, 30, ""});
            productRepo.create({0, "8999999001234", "Pulpen Gel Hitam 0.5mm", 5000, 20, ""});
        }

        // Uji pencarian cepat via barcode
        if (const auto found = productRepo.findByBarcode("8991002101015")) {
            lookupStatus = "Ditemukan: " + found->name + " (Rp" + std::to_string(found->price) + ")";
        } else {
            lookupStatus = "Barcode tidak ditemukan";
        }

        products = productRepo.findAll();
        dbStatus = "Terhubung & ProductRepository siap";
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

    GLFWwindow* window = glfwCreateWindow(900, 600, "KasirCore - Uji ProductRepository", nullptr, nullptr);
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

        ImGui::Begin("Uji Layer Database - Produk");
        ImGui::Text("Versi SQLite3   : %s", sqlite3_libversion());
        ImGui::Text("Status Database : %s", dbStatus.c_str());
        if (!lookupStatus.empty()) {
            ImGui::Text("Uji Scan Manual : %s", lookupStatus.c_str());
        }
        ImGui::Separator();

        ImGui::Text("Daftar Produk (%zu item):", products.size());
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