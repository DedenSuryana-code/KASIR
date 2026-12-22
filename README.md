# KasirCore — Lightweight Offline Desktop POS in C++

![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?logo=cplusplus&logoColor=white)
![Dear ImGui](https://img.shields.io/badge/GUI-Dear%20ImGui-2C5BB4)
![SQLite3](https://img.shields.io/badge/Database-SQLite3-003B57?logo=sqlite&logoColor=white)
![CMake](https://img.shields.io/badge/Build-CMake-064F8C?logo=cmake&logoColor=white)
![License](https://img.shields.io/badge/License-MIT-blue.svg)

**KasirCore** adalah aplikasi kasir (*Point of Sale*) desktop ringan yang dibangun menggunakan **Modern C++ (C++20)**, **Dear ImGui + GLFW**, dan **SQLite3**. Dirancang untuk berjalan 100% offline dengan ukuran biner kecil, konsumsi RAM rendah, serta pemrosesan transaksi dan pemindaian barcode yang cepat.

---

## Fitur Utama

* **Manajemen Produk (CRUD):** Tambah, edit, hapus, dan pantau stok barang secara lokal.
* **Transaksi Kasir Cepat:** Keranjang belanja *real-time*, perhitungan total dan kembalian otomatis, serta navigasi *keyboard-first* (`F2`, `F9`, `Esc`).
* **Pemindaian Barcode (HID Scanner):** Mendukung *USB/Bluetooth barcode scanner* melalui deteksi input cepat (jeda karakter singkat + `Enter`) lengkap dengan *auto-increment* keranjang.
* **Keamanan Data ACID:** Proses *checkout* dan pengurangan stok dibungkus transaksi atomik SQLite (*Write-Ahead Logging* aktif).
* **Riwayat & Struk Transaksi:** Rekap penjualan harian serta ekspor struk belanja rapi (teks 58mm/80mm dan HTML siap cetak).

---

## Arsitektur Proyek

Proyek menerapkan pemisahan tanggung jawab (*Separation of Concerns*) agar logika inti kasir independen dari antarmuka GUI dan mudah diuji:

```text
KASIR/
├── CMakeLists.txt
├── src/
│   ├── main.cpp
│   ├── core/          # Entitas (Product, Cart, Transaction) & Logika Bisnis
│   ├── database/      # Koneksi SQLite RAII & Repository Pattern
│   ├── hardware/      # Detektor Input Barcode Scanner (HID)
│   └── ui/            # Tampilan Antarmuka Dear ImGui + GLFW
├── tests/             # Unit tests (Catch2)
├── docs/              # PRD & Dokumentasi Rancangan
└── assets/            # Font & aset aplikasi
```

---

## Tech Stack

* **Bahasa:** C++20
* **Window & Input:** GLFW (OpenGL 3)
* **GUI:** Dear ImGui
* **Database:** SQLite 3 (Embedded / Amalgamation)
* **Build & Dependency:** CMake (`FetchContent`) + Ninja
* **Testing:** Catch2

---

## Cara Build & Menjalankan

### Prasyarat
* Compiler C++20 (GCC / MinGW-w64 UCRT, Clang, atau MSVC)
* CMake 3.20+ & Ninja
* Koneksi internet hanya pada saat konfigurasi pertama (untuk mengunduh dependensi otomatis lewat CMake `FetchContent`)

### Langkah Build
```bash
# 1. Konfigurasi proyek
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release

# 2. Kompilasi
cmake --build build

# 3. Jalankan aplikasi
./build/KasirCore
```

---

## Roadmap Pengembangan

- [x] Perancangan Arsitektur, PRD, & Struktur Repositori
- [ ] Setup CMake `FetchContent` (GLFW, Dear ImGui, SQLite3)
- [ ] Layer Database SQLite (RAII & Repository)
- [ ] Core Business Logic & Unit Testing (Catch2)
- [ ] Antarmuka Kasir Utama & Manajemen Produk (Dear ImGui)
- [ ] Modul Deteksi Scan Barcode (HID) + Mode Simulator
- [ ] Riwayat Transaksi & Generator Struk Belanja
- [ ] Optimasi, Packaging Rilis, & GitHub Actions CI

---

## Lisensi

Proyek ini dilisensikan di bawah lisensi [MIT](LICENSE).