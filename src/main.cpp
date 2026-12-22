#include <cstdio>

#include <GLFW/glfw3.h>
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include "sqlite3.h"

static void glfw_error_callback(int error, const char* description) {
    std::fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}

int main() {
    glfwSetErrorCallback(glfw_error_callback);
    if (!glfwInit()) {
        return 1;
    }

    // Minta konteks OpenGL 3.3 Core
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(900, 600, "KasirCore - Setup Verification", nullptr, nullptr);
    if (window == nullptr) {
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1); // VSync aktif agar tidak membebani GPU

    // Inisialisasi Dear ImGui
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    int click_count = 0;

    // Loop utama aplikasi
    while (!glfwWindowShouldClose(window)) {
        // Hemat CPU: tidur singkat jika tidak ada klik/ketikan
        glfwWaitEventsTimeout(0.05);

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        // Contoh jendela UI pertama
        ImGui::Begin("Status Setup KasirCore");
        ImGui::Text("Halo! Lingkungan C++20 + GLFW + Dear ImGui berhasil jalan.");
        ImGui::Separator();
        ImGui::Text("Versi Dear ImGui : %s", IMGUI_VERSION);
        ImGui::Text("Standar C++      : %ld", __cplusplus);
        ImGui::Text("Versi SQLite3    : %s", sqlite3_libversion());
        ImGui::Spacing();

        if (ImGui::Button("Klik Uji Coba")) {
            click_count++;
        }
        ImGui::SameLine();
        ImGui::Text("Jumlah klik: %d", click_count);
        ImGui::End();

        // Render ke layar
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

    // Bersihkan resource sebelum keluar
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}