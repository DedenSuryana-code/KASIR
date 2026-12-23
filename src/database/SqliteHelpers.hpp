#pragma once

#include <sqlite3.h>

#include <cstddef>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>

namespace kasircore::database {

// RAII wrapper untuk sqlite3_stmt agar otomatis di-finalize
struct StmtDeleter {
    void operator()(sqlite3_stmt* stmt) const noexcept {
        if (stmt != nullptr) {
            sqlite3_finalize(stmt);
        }
    }
};

using StmtPtr = std::unique_ptr<sqlite3_stmt, StmtDeleter>;

inline StmtPtr prepareStatement(sqlite3* db, const char* sql) {
    sqlite3_stmt* rawStmt = nullptr;
    if (sqlite3_prepare_v2(db, sql, -1, &rawStmt, nullptr) != SQLITE_OK) {
        throw std::runtime_error(std::string("Gagal menyiapkan query SQLite: ") + sqlite3_errmsg(db));
    }
    return StmtPtr(rawStmt);
}

inline void bindText(sqlite3* db, sqlite3_stmt* stmt, int index, const std::string& value) {
    if (value.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        throw std::runtime_error("Parameter teks terlalu panjang untuk diikat ke SQLite.");
    }
    // SQLITE_STATIC aman selama 'value' tetap hidup sampai statement selesai dieksekusi
    const int rc = sqlite3_bind_text(
        stmt,
        index,
        value.c_str(),
        static_cast<int>(value.size()),
        SQLITE_STATIC
    );
    if (rc != SQLITE_OK) {
        throw std::runtime_error(std::string("Gagal mengikat parameter teks: ") + sqlite3_errmsg(db));
    }
}

inline std::string readText(sqlite3_stmt* stmt, int column) {
    const unsigned char* raw = sqlite3_column_text(stmt, column);
    if (raw == nullptr) {
        return {};
    }
    const int bytes = sqlite3_column_bytes(stmt, column);
    return std::string(reinterpret_cast<const char*>(raw), static_cast<std::size_t>(bytes));
}

} // namespace kasircore::database