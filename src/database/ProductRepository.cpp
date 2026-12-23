#include "database/ProductRepository.hpp"

#include "database/Database.hpp"
#include "database/SqliteHelpers.hpp"

#include <sqlite3.h>

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace kasircore::database {
namespace {

core::Product mapRowToProduct(sqlite3_stmt* stmt) {
    core::Product product;
    product.id = sqlite3_column_int64(stmt, 0);
    product.barcode = readText(stmt, 1);
    product.name = readText(stmt, 2);
    product.price = sqlite3_column_int64(stmt, 3);
    product.stock = sqlite3_column_int64(stmt, 4);
    product.updatedAt = readText(stmt, 5);
    return product;
}

} // namespace

ProductRepository::ProductRepository(Database& db) : db_(db) {}

std::int64_t ProductRepository::create(const core::Product& product) {
    constexpr const char* sql =
        "INSERT INTO products (barcode, name, price, stock) "
        "VALUES (?, ?, ?, ?);";

    sqlite3* rawDb = db_.handle();
    StmtPtr stmt = prepareStatement(rawDb, sql);

    bindText(rawDb, stmt.get(), 1, product.barcode);
    bindText(rawDb, stmt.get(), 2, product.name);
    sqlite3_bind_int64(stmt.get(), 3, product.price);
    sqlite3_bind_int64(stmt.get(), 4, product.stock);

    const int rc = sqlite3_step(stmt.get());
    if (rc != SQLITE_DONE) {
        if (sqlite3_extended_errcode(rawDb) == SQLITE_CONSTRAINT_UNIQUE) {
            throw std::runtime_error("Barcode '" + product.barcode + "' sudah terdaftar.");
        }
        throw std::runtime_error(std::string("Gagal menambah produk: ") + sqlite3_errmsg(rawDb));
    }

    return sqlite3_last_insert_rowid(rawDb);
}

std::optional<core::Product> ProductRepository::findByBarcode(const std::string& barcode) const {
    constexpr const char* sql =
        "SELECT id, barcode, name, price, stock, updated_at "
        "FROM products "
        "WHERE barcode = ? "
        "LIMIT 1;";

    sqlite3* rawDb = db_.handle();
    StmtPtr stmt = prepareStatement(rawDb, sql);
    bindText(rawDb, stmt.get(), 1, barcode);

    const int rc = sqlite3_step(stmt.get());
    if (rc == SQLITE_ROW) {
        return mapRowToProduct(stmt.get());
    }
    if (rc == SQLITE_DONE) {
        return std::nullopt;
    }

    throw std::runtime_error(std::string("Gagal mencari barcode: ") + sqlite3_errmsg(rawDb));
}

std::optional<core::Product> ProductRepository::findById(std::int64_t id) const {
    constexpr const char* sql =
        "SELECT id, barcode, name, price, stock, updated_at "
        "FROM products "
        "WHERE id = ? "
        "LIMIT 1;";

    sqlite3* rawDb = db_.handle();
    StmtPtr stmt = prepareStatement(rawDb, sql);
    sqlite3_bind_int64(stmt.get(), 1, id);

    const int rc = sqlite3_step(stmt.get());
    if (rc == SQLITE_ROW) {
        return mapRowToProduct(stmt.get());
    }
    if (rc == SQLITE_DONE) {
        return std::nullopt;
    }

    throw std::runtime_error(std::string("Gagal mencari produk by id: ") + sqlite3_errmsg(rawDb));
}

std::vector<core::Product> ProductRepository::findAll() const {
    constexpr const char* sql =
        "SELECT id, barcode, name, price, stock, updated_at "
        "FROM products "
        "ORDER BY name ASC;";

    sqlite3* rawDb = db_.handle();
    StmtPtr stmt = prepareStatement(rawDb, sql);

    std::vector<core::Product> results;
    int rc = SQLITE_OK;
    while ((rc = sqlite3_step(stmt.get())) == SQLITE_ROW) {
        results.push_back(mapRowToProduct(stmt.get()));
    }

    if (rc != SQLITE_DONE) {
        throw std::runtime_error(std::string("Gagal mengambil daftar produk: ") + sqlite3_errmsg(rawDb));
    }

    return results;
}

std::vector<core::Product> ProductRepository::search(const std::string& keyword) const {
    if (keyword.empty()) {
        return findAll();
    }

    constexpr const char* sql =
        "SELECT id, barcode, name, price, stock, updated_at "
        "FROM products "
        "WHERE name LIKE ? OR barcode LIKE ? "
        "ORDER BY name ASC;";

    // Dideklarasikan sebelum stmt agar umur 'pattern' lebih panjang dari 'stmt'
    const std::string pattern = "%" + keyword + "%";

    sqlite3* rawDb = db_.handle();
    StmtPtr stmt = prepareStatement(rawDb, sql);
    bindText(rawDb, stmt.get(), 1, pattern);
    bindText(rawDb, stmt.get(), 2, pattern);

    std::vector<core::Product> results;
    int rc = SQLITE_OK;
    while ((rc = sqlite3_step(stmt.get())) == SQLITE_ROW) {
        results.push_back(mapRowToProduct(stmt.get()));
    }

    if (rc != SQLITE_DONE) {
        throw std::runtime_error(std::string("Gagal mencari produk: ") + sqlite3_errmsg(rawDb));
    }

    return results;
}

bool ProductRepository::update(const core::Product& product) {
    constexpr const char* sql =
        "UPDATE products "
        "SET barcode = ?, name = ?, price = ?, stock = ?, updated_at = datetime('now', 'localtime') "
        "WHERE id = ?;";

    sqlite3* rawDb = db_.handle();
    StmtPtr stmt = prepareStatement(rawDb, sql);

    bindText(rawDb, stmt.get(), 1, product.barcode);
    bindText(rawDb, stmt.get(), 2, product.name);
    sqlite3_bind_int64(stmt.get(), 3, product.price);
    sqlite3_bind_int64(stmt.get(), 4, product.stock);
    sqlite3_bind_int64(stmt.get(), 5, product.id);

    const int rc = sqlite3_step(stmt.get());
    if (rc != SQLITE_DONE) {
        if (sqlite3_extended_errcode(rawDb) == SQLITE_CONSTRAINT_UNIQUE) {
            throw std::runtime_error("Barcode '" + product.barcode + "' sudah digunakan produk lain.");
        }
        throw std::runtime_error(std::string("Gagal memperbarui produk: ") + sqlite3_errmsg(rawDb));
    }

    return sqlite3_changes(rawDb) > 0;
}

bool ProductRepository::remove(std::int64_t id) {
    constexpr const char* sql = "DELETE FROM products WHERE id = ?;";

    sqlite3* rawDb = db_.handle();
    StmtPtr stmt = prepareStatement(rawDb, sql);
    sqlite3_bind_int64(stmt.get(), 1, id);

    const int rc = sqlite3_step(stmt.get());
    if (rc != SQLITE_DONE) {
        throw std::runtime_error(std::string("Gagal menghapus produk: ") + sqlite3_errmsg(rawDb));
    }

    return sqlite3_changes(rawDb) > 0;
}

} // namespace kasircore::database