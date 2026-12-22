#include <cstdio>
#include <exception>
#include <filesystem>
#include <system_error>

#include <GLFW/glfw3.h>
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

#include "core/CheckoutService.hpp"
#include "database/Database.hpp"
#include "database/ProductRepository.hpp"
#include "database/TransactionRepository.hpp"
#include "ui/App.hpp"
#include "ui/AppStyle.hpp"

static void glfw_error_callback(int error, const char* description) {
    std::fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}

int main() {
    try {
        // 1. Inisialisasi database & service inti
        kasircore::database::Database db("kasircore.db");
        db.initializeSchema();

        kasircore::database::ProductRepository productRepo(db);
        kasircore::database::TransactionRepository txRepo(db);
        kasircore::core::CheckoutService checkoutService(txRepo);

        // Isi data contoh awal sekali saja jika katalog masih kosong
        if (productRepo.findAll().empty()) {
            productRepo.create({0, "8991002101015", "Indomie Goreng Original", 3500, 50, ""});
            productRepo.create({0, "8992761136017", "Aqua Air Mineral 600ml", 4000, 30, ""});
            productRepo.create({0, "8999999001234", "Pulpen Gel Hitam 0.5mm", 5000, 20, ""});
        }

        // 2. Setup jendela GLFW
        glfwSetErrorCallback(glfw_error_callback);
        if (!glfwInit()) {
            return 1;
        }

        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

        GLFWwindow* window = glfwCreateWindow(1200, 720, "KasirCore - Aplikasi Kasir Desktop", nullptr, nullptr);
        if (window == nullptr) {
            glfwTerminate();
            return 1;
        }

        glfwMakeContextCurrent(window);
        glfwSwapInterval(1);

        // 3. Inisialisasi Dear ImGui & tema
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();

        // Font utama: Segoe UI jika tersedia, atau font default Dear ImGui
        std::error_code ec;
        const std::filesystem::path winFont = "C:/Windows/Fonts/segoeui.ttf";
        if (std::filesystem::exists(winFont, ec) && !ec) {
            io.Fonts->AddFontFromFileTTF(winFont.string().c_str(), 18.0f);
        } else {
            io.Fonts->AddFontDefault();
        }

        // Font kedua (index 1): Consolas monospace agar kolom pratinjau struk lurus rapi
        ec.clear();
        const std::filesystem::path monoFont = "C:/Windows/Fonts/consola.ttf";
        if (std::filesystem::exists(monoFont, ec) && !ec) {
            io.Fonts->AddFontFromFileTTF(monoFont.string().c_str(), 15.0f);
        }

        kasircore::ui::applyTheme();

        ImGui_ImplGlfw_InitForOpenGL(window, true);
        ImGui_ImplOpenGL3_Init("#version 330");

        kasircore::ui::App app(productRepo, txRepo, checkoutService);

        // 4. Loop utama
        while (!glfwWindowShouldClose(window)) {
            glfwWaitEventsTimeout(0.05);

            ImGui_ImplOpenGL3_NewFrame();
            ImGui_ImplGlfw_NewFrame();
            ImGui::NewFrame();

            app.render();

            ImGui::Render();
            int display_w = 0;
            int display_h = 0;
            glfwGetFramebufferSize(window, &display_w, &display_h);
            glViewport(0, 0, display_w, display_h);
            glClearColor(0.09f, 0.11f, 0.14f, 1.00f);
            glClear(GL_COLOR_BUFFER_BIT);
            ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

            glfwSwapBuffers(window);
        }

        // 5. Bersihkan resource GUI (koneksi DB tertutup otomatis via RAII)
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();

        glfwDestroyWindow(window);
        glfwTerminate();
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Fatal error: %s\n", e.what());
        return 1;
    }
}