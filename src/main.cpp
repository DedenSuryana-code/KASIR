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

#include "database/Database.hpp"

static void glfw_error_callback(int error, const char* description) {
    std::fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}

static std::vector<std::string> fetchTableNames(sqlite3* db) {
    std::vector<std::string> tables;
    constexpr const char* sql =
        "SELECT name FROM sqlite_master "
        "WHERE type = 'table' AND name NOT LIKE 'sqlite_%' "
        "ORDER BY name;";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return tables;
    }

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        const unsigned char* text = sqlite3_column_text(stmt, 0);
        if (text != nullptr) {
            tables.emplace_back(reinterpret_cast<const char*>(text));
        }
    }

    sqlite3_finalize(stmt);
    return tables;
}

int main() {
    // 1. Uji koneksi SQLite3 via kelas RAII Database
    std::optional<kasircore::database::Database> db;
    std::string dbStatus;
    std::string dbPath;
    std::vector<std::string> tables;

    try {
        db.emplace("kasircore.db");
        db->initializeSchema();
        dbPath = db->path();
        tables = fetchTableNames(db->handle());
        dbStatus = "Terhubung & skema siap";
    } catch (const std::exception& e) {
        dbStatus = std::string("Error: ") + e.what();
    }

    // 2. Setup jendela GLFW
    glfwSetErrorCallback(glfw_error_callback);
    if (!glfwInit()) {
        return 1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(900, 600, "KasirCore - Setup Verification", nullptr, nullptr);
    if (window == nullptr) {
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    // 3. Inisialisasi Dear ImGui
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    // Loop utama aplikasi
    while (!glfwWindowShouldClose(window)) {
        glfwWaitEventsTimeout(0.05);

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        ImGui::Begin("Status Setup KasirCore");
        ImGui::Text("Versi Dear ImGui : %s", IMGUI_VERSION);
        ImGui::Text("Standar C++      : %ld", __cplusplus);
        ImGui::Text("Versi SQLite3    : %s", sqlite3_libversion());
        ImGui::Separator();

        ImGui::Text("Status Database  : %s", dbStatus.c_str());
        if (!dbPath.empty()) {
            ImGui::Text("File Database    : %s", dbPath.c_str());
        }

        if (!tables.empty()) {
            ImGui::Spacing();
            ImGui::Text("Tabel terdeteksi (%zu):", tables.size());
            for (const auto& table : tables) {
                ImGui::BulletText("%s", table.c_str());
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

    // Bersihkan resource GUI sebelum keluar
    // (Koneksi database otomatis ditutup saat variabel 'db' keluar dari scope main)
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}