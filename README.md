# KasirCore

[![CI](https://github.com/DedenSuryana-code/KASIR/actions/workflows/ci.yml/badge.svg)](https://github.com/DedenSuryana-code/KASIR/actions/workflows/ci.yml)
![C++20](https://img.shields.io/badge/C%2B%2B-20-blue.svg)
![SQLite3](https://img.shields.io/badge/SQLite-Embedded-003B57.svg)
![Dear%20ImGui](https://img.shields.io/badge/GUI-Dear%20ImGui%20%2B%20GLFW-orange.svg)
![Tests](https://img.shields.io/badge/Unit%20Tests-17%20Catch2%20Passed-brightgreen.svg)

**KasirCore** is a lightweight, 100% offline desktop Point of Sale (POS) application built with modern **C++20**, **Dear ImGui + GLFW**, and embedded **SQLite3**. Designed around clean layered architecture, ACID-safe checkout transactions, integer-based currency arithmetic, and HID barcode scanner detection.

---

## Features

- **Main POS Screen (`Kasir`)**
  - Fast barcode/name search with keyboard-first workflow (`F2` focus search, `F4` payment input, `F9` checkout, `Esc` reset search).
  - Live shopping cart with quantity controls (`-` / `+` / `X`), stock limits, and real-time change calculation.
  - Quick cash preset buttons (`Uang Pas`, `Rp10.000`, `Rp20.000`, `Rp50.000`, `Rp100.000`).
  - Post-checkout summary modal with instant **Copy Receipt** and **Export (`.txt`)** actions.
- **Barcode Scanner Support (HID Keyboard Wedge)**
  - Distinguishes rapid scanner bursts (`<= 50 ms` inter-keystroke gap ending with `Enter`) from slower human typing.
  - Global listener active even when the search box is not focused.
  - Built-in **Simulator Scanner** window to test burst timing thresholds (`15 ms` scanner vs `120 ms` human typing) without physical hardware.
- **Product Management (`Produk`)**
  - Full CRUD (create, search, edit, delete with confirmation modal).
  - Unique barcode enforcement and low-stock visual highlight (`<= 5`).
- **Transaction History & Receipts (`Riwayat`)**
  - Date prefix filtering (`YYYY-MM-DD` or `YYYY-MM`) with transaction count and revenue summary.
  - Immutable historical snapshots (`barcode_snap`, `name_snap`, `unit_price_snap`) so past receipts remain accurate even after price edits or product deletions.
  - Monospace thermal-style receipt preview (38 chars wide), clipboard copy, and safe `.txt` export to `receipts/`.

---

## Screenshots

| POS & Scanner Simulator | Product Management | History & Receipt Preview |
| :---: | :---: | :---: |
| ![POS Tab](docs/screenshots/pos-tab.png) | ![Products Tab](docs/screenshots/products-tab.png) | ![History Tab](docs/screenshots/history-tab.png) |

---

## Architecture

KasirCore separates business logic, persistence, and hardware input from the GUI so the core library (`kasircore_lib`) builds and runs headless in CI:

| Layer | Responsibility | Key Components |
| :--- | :--- | :--- |
| **UI Layer** (`src/ui/`) | Dear ImGui screens, theme, Rupiah formatting, keyboard shortcuts | `App`, `AppStyle`, `Format` |
| **Core Layer** (`src/core/`) | Pure C++20 business rules & receipt generation | `Cart`, `CheckoutService`, `ReceiptFormatter`, `Product`, `Transaction` |
| **Hardware Layer** (`src/hardware/`) | HID keyboard-wedge burst detector & simulator | `BarcodeScanner` |
| **Database Layer** (`src/database/`) | RAII SQLite3 wrapper, prepared statements, atomic checkout | `Database`, `SqliteHelpers`, `ProductRepository`, `TransactionRepository` |

### Key Engineering Decisions

- **Integer currency (`std::int64_t`):** All prices, subtotals, and payments use whole-number Rupiah integers to avoid floating-point rounding drift.
- **RAII resource management:** `Database` (`sqlite3*`), `StmtPtr` (`sqlite3_stmt*`), and `TransactionGuard` (`BEGIN IMMEDIATE` / automatic `ROLLBACK`) prevent leaks and partial writes.
- **ACID stock decrement:** Stock updates enforce `WHERE id = ? AND stock >= ?` inside the checkout transaction; if any item lacks stock, the entire invoice rolls back and the cart stays intact.
- **Self-contained persistence:** SQLite3 is compiled from the bundled amalgamation (`third_party/sqlite/`) with WAL mode, foreign keys enabled, and embedded schema initialization (no external SQL file needed at runtime).

---

## Project Structure

```text
KasirCore/
├── .github/workflows/ci.yml   # Ubuntu headless & Windows MSVC CI
├── docs/
│   ├── schema.sql             # Database schema documentation
│   └── screenshots/           # Application screenshots
├── src/
│   ├── core/                  # Cart, CheckoutService, ReceiptFormatter, models
│   ├── database/              # Database, SqliteHelpers, Repositories
│   ├── hardware/              # HID BarcodeScanner
│   ├── ui/                    # Dear ImGui App, theme, formatting helpers
│   └── main.cpp               # Application entry point
├── tests/                     # 17 Catch2 headless unit tests (:memory: SQLite)
├── third_party/sqlite/        # Embedded SQLite3 amalgamation
└── CMakeLists.txt
```

---

## Tech Stack

| Component | Technology |
| :--- | :--- |
| Language | C++20 (`CMAKE_CXX_EXTENSIONS OFF`) |
| Build System | CMake 3.20+ & Ninja / MSVC |
| GUI Framework | Dear ImGui `v1.91.5` + GLFW `3.4` + OpenGL 3.3 |
| Database | SQLite3 (Embedded Amalgamation, WAL mode) |
| Testing | Catch2 `v3.7.1` (17 unit test cases via CTest) |

---

## Build & Run

### Prerequisites

- **C++20 compiler** (WinLibs GCC, MSVC, or GCC/Clang on Linux)
- **CMake 3.20+**
- **Git** (used by `FetchContent` for GLFW, Dear ImGui, and Catch2)
- *(Optional)* **Ninja** generator for fast incremental builds

### Windows (Full Desktop App + Tests)

```powershell
cmake -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-release
ctest --test-dir build-release --output-on-failure
.\build-release\KasirCore.exe
```

On first launch, KasirCore creates `kasircore.db` in the working directory and seeds 3 sample products if the catalog is empty.

### Headless Core Build (No OpenGL / GUI Required)

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release -DKASIRCORE_BUILD_GUI=OFF -DKASIRCORE_BUILD_TESTS=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

---

## Testing

All **17 Catch2 unit tests** run in-memory (`:memory:` SQLite) without launching a window:

- **`tests/test_cart.cpp`** (3 cases): item aggregation, stock bounds, quantity updates/removal.
- **`tests/test_checkout.cpp`** (5 cases): atomic checkout, sequential daily invoices (`INV-YYYYMMDD-XXXX`), rollback on insufficient stock, immutable snapshot retention after product deletion.
- **`tests/test_barcode_scanner.cpp`** (5 cases): burst acceptance, human-typing rejection, stale prefix discard, exact `50 ms` / `51 ms` threshold boundary, isolated simulation.
- **`tests/test_receipt.cpp`** (4 cases): thermal layout formatting, safe minimum width, filename sanitization, `.txt` export.

---

## Future Roadmap

- CSV export for filtered transaction reports.
- Editable store profile (name, address, footer message) persisted in SQLite.
- Direct ESC/POS thermal printer integration.