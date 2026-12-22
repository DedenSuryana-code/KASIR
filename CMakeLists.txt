cmake_minimum_required(VERSION 3.20)

# Menjaga kompatibilitas library pihak ketiga dengan CMake 4.x
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)

project(KasirCore VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(KASIRCORE_BUILD_TESTS "Build KasirCore unit tests" ON)

include(FetchContent)

# 1. Unduh GLFW otomatis ke dalam folder build/ (via Git)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG 3.4
    GIT_SHALLOW TRUE
)

# 2. Unduh Dear ImGui otomatis ke dalam folder build/ (via Git)
FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.91.5
    GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(glfw imgui)

# 3. Gabungkan file sumber Dear ImGui menjadi library statis
add_library(imgui_lib STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
)

target_include_directories(imgui_lib PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
)

find_package(OpenGL REQUIRED)

target_link_libraries(imgui_lib PUBLIC
    glfw
    OpenGL::GL
)

# 4. Kompilasi SQLite3 dari folder third_party/sqlite menjadi library statis
add_library(sqlite3_lib STATIC
    third_party/sqlite/sqlite3.c
)

target_include_directories(sqlite3_lib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/sqlite
)

# BARU: 5. Library inti KasirCore (tanpa GUI, dipakai bersama aplikasi & unit test)
add_library(kasircore_lib STATIC
    src/core/Cart.cpp
    src/core/CheckoutService.cpp
    src/core/ReceiptFormatter.cpp
    src/database/Database.cpp
    src/database/ProductRepository.cpp
    src/database/TransactionRepository.cpp
    src/hardware/BarcodeScanner.cpp
)

target_include_directories(kasircore_lib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(kasircore_lib PUBLIC
    sqlite3_lib
)

if(MSVC)
    target_compile_options(kasircore_lib PRIVATE /W4 /permissive-)
else()
    target_compile_options(kasircore_lib PRIVATE -Wall -Wextra -Wpedantic)
endif()

# 6. Target utama aplikasi KasirCore
add_executable(${PROJECT_NAME}
    src/main.cpp
    src/ui/AppStyle.cpp
    src/ui/App.cpp
)

target_link_libraries(${PROJECT_NAME} PRIVATE
    kasircore_lib
    imgui_lib
)

if(MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE /W4 /permissive-)
else()
    target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Wpedantic)
endif()

# BARU: 7. Unit test headless menggunakan Catch2
if(KASIRCORE_BUILD_TESTS)
    FetchContent_Declare(
        catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG v3.7.1
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(catch2)

    enable_testing()

    add_executable(kasircore_tests
        tests/test_cart.cpp
        tests/test_checkout.cpp
        tests/test_barcode_scanner.cpp
        tests/test_receipt.cpp
    )

    target_link_libraries(kasircore_tests PRIVATE
        kasircore_lib
        Catch2::Catch2WithMain
    )

    if(MSVC)
        target_compile_options(kasircore_tests PRIVATE /W4 /permissive-)
    else()
        target_compile_options(kasircore_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
    include(Catch)
    catch_discover_tests(kasircore_tests)
endif()