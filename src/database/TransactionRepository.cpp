#include "database/TransactionRepository.hpp"

#include "database/Database.hpp"

#include <sqlite3.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace kasircore::database {
namespace {

struct StmtDeleter {
    void operator()(sqlite3_stmt* stmt) const noexcept {
        if (stmt != nullptr) {
            sqlite3_finalize(stmt);
        }
    }
};

using StmtPtr = std::unique_ptr<sqlite3_stmt, StmtDeleter>;

// RAII guard untuk transaksi SQLite: otomatis ROLLBACK jika belum di-commit
class TransactionGuard {
public:
    explicit TransactionGuard(Database& db) : db_(db) {
        db_.execute("BEGIN IMMEDIATE;");
    }

    ~TransactionGuard() noexcept {
        if (!committed_ && sqlite3_get_autocommit(db_.handle()) == 0) {
            try {
                db_.execute("ROLLBACK;");
            } catch (...) {
                // Destructor tidak boleh melempar exception
            }
        }
    }

    TransactionGuard(const TransactionGuard&) = delete;
    TransactionGuard& operator=(const TransactionGuard&) = delete;

    void commit() {
        db_.execute("COMMIT;");
        committed_ = true;
    }

private:
    Database& db_;
    bool committed_ = false;
};

StmtPtr prepareStatement(sqlite3* db, const char* sql) {
    sqlite3_stmt* rawStmt = nullptr;
    if (sqlite3_prepare_v2(db, sql, -1, &rawStmt, nullptr) != SQLITE_OK) {
        throw std::runtime_error(std::string("Gagal menyiapkan query SQLite: ") + sqlite3_errmsg(db));
    }
    return StmtPtr(rawStmt);
}

void bindText(sqlite3* db, sqlite3_stmt* stmt, int index, const std::string& value) {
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

std::string readText(sqlite3_stmt* stmt, int column) {
    const unsigned char* raw = sqlite3_column_text(stmt, column);
    if (raw == nullptr) {
        return {};
    }
    const int bytes = sqlite3_column_bytes(stmt, column);
    return std::string(reinterpret_cast<const char*>(raw), static_cast<std::size_t>(bytes));
}

core::Transaction mapRowToTransaction(sqlite3_stmt* stmt) {
    core::Transaction tx;
    tx.id = sqlite3_column_int64(stmt, 0);
    tx.invoiceNumber = readText(stmt, 1);
    tx.totalAmount = sqlite3_column_int64(stmt, 2);
    tx.paidAmount = sqlite3_column_int64(stmt, 3);
    tx.changeAmount = sqlite3_column_int64(stmt, 4);
    tx.createdAt = readText(stmt, 5);
    return tx;
}

core::TransactionItem mapRowToItem(sqlite3_stmt* stmt) {
    core::TransactionItem item;
    item.id = sqlite3_column_int64(stmt, 0);
    item.transactionId = sqlite3_column_int64(stmt, 1);
    if (sqlite3_column_type(stmt, 2) == SQLITE_NULL) {
        item.productId = std::nullopt;
    } else {
        item.productId = sqlite3_column_int64(stmt, 2);
    }
    item.barcodeSnap = readText(stmt, 3);
    item.nameSnap = readText(stmt, 4);
    item.unitPriceSnap = sqlite3_column_int64(stmt, 5);
    item.quantity = sqlite3_column_int64(stmt, 6);
    item.subtotal = sqlite3_column_int64(stmt, 7);
    return item;
}

} // namespace

TransactionRepository::TransactionRepository(Database& db) : db_(db) {}

std::int64_t TransactionRepository::create(const core::Transaction& transaction) {
    if (transaction.invoiceNumber.empty()) {
        throw std::runtime_error("Nomor invoice tidak boleh kosong.");
    }
    if (transaction.items.empty()) {
        throw std::runtime_error("Transaksi harus memiliki minimal satu item.");
    }
    if (transaction.paidAmount < transaction.totalAmount) {
        throw std::runtime_error("Nominal bayar kurang dari total belanja.");
    }

    sqlite3* rawDb = db_.handle();

    // Mulai transaksi atomik; otomatis ROLLBACK jika ada throw sebelum guard.commit()
    TransactionGuard guard(db_);

    // 1. Simpan header transaksi
    constexpr const char* insertTxSql =
        "INSERT INTO transactions (invoice_number, total_amount, paid_amount, change_amount) "
        "VALUES (?, ?, ?, ?);";

    std::int64_t txId = 0;
    {
        StmtPtr txStmt = prepareStatement(rawDb, insertTxSql);
        bindText(rawDb, txStmt.get(), 1, transaction.invoiceNumber);
        sqlite3_bind_int64(txStmt.get(), 2, transaction.totalAmount);
        sqlite3_bind_int64(txStmt.get(), 3, transaction.paidAmount);
        sqlite3_bind_int64(txStmt.get(), 4, transaction.changeAmount);

        if (sqlite3_step(txStmt.get()) != SQLITE_DONE) {
            if (sqlite3_extended_errcode(rawDb) == SQLITE_CONSTRAINT_UNIQUE) {
                throw std::runtime_error("Nomor invoice '" + transaction.invoiceNumber + "' sudah terdaftar.");
            }
            throw std::runtime_error(std::string("Gagal menyimpan header transaksi: ") + sqlite3_errmsg(rawDb));
        }
        txId = sqlite3_last_insert_rowid(rawDb);
    }

    // 2. Siapkan statement untuk rincian item dan pemotongan stok (dipakai berulang di loop)
    constexpr const char* insertItemSql =
        "INSERT INTO transaction_items "
        "(transaction_id, product_id, barcode_snap, name_snap, unit_price_snap, quantity, subtotal) "
        "VALUES (?, ?, ?, ?, ?, ?, ?);";

    constexpr const char* decrementStockSql =
        "UPDATE products "
        "SET stock = stock - ?, updated_at = datetime('now', 'localtime') "
        "WHERE id = ? AND stock >= ?;";

    StmtPtr itemStmt = prepareStatement(rawDb, insertItemSql);
    StmtPtr stockStmt = prepareStatement(rawDb, decrementStockSql);

    for (const auto& item : transaction.items) {
        if (item.quantity <= 0) {
            throw std::runtime_error("Kuantitas barang '" + item.nameSnap + "' harus lebih dari 0.");
        }

        // Reset sebelum dipakai ulang pada iterasi berikutnya
        sqlite3_reset(itemStmt.get());
        sqlite3_clear_bindings(itemStmt.get());

        sqlite3_bind_int64(itemStmt.get(), 1, txId);
        if (item.productId.has_value()) {
            sqlite3_bind_int64(itemStmt.get(), 2, *item.productId);
        } else {
            sqlite3_bind_null(itemStmt.get(), 2);
        }
        bindText(rawDb, itemStmt.get(), 3, item.barcodeSnap);
        bindText(rawDb, itemStmt.get(), 4, item.nameSnap);
        sqlite3_bind_int64(itemStmt.get(), 5, item.unitPriceSnap);
        sqlite3_bind_int64(itemStmt.get(), 6, item.quantity);
        sqlite3_bind_int64(itemStmt.get(), 7, item.subtotal);

        if (sqlite3_step(itemStmt.get()) != SQLITE_DONE) {
            throw std::runtime_error(std::string("Gagal menyimpan item transaksi: ") + sqlite3_errmsg(rawDb));
        }

        // 3. Potong stok hanya jika item terhubung ke produk di katalog
        if (item.productId.has_value()) {
            sqlite3_reset(stockStmt.get());
            sqlite3_clear_bindings(stockStmt.get());

            sqlite3_bind_int64(stockStmt.get(), 1, item.quantity);
            sqlite3_bind_int64(stockStmt.get(), 2, *item.productId);
            sqlite3_bind_int64(stockStmt.get(), 3, item.quantity);

            if (sqlite3_step(stockStmt.get()) != SQLITE_DONE) {
                throw std::runtime_error(std::string("Gagal memperbarui stok: ") + sqlite3_errmsg(rawDb));
            }
            if (sqlite3_changes(rawDb) == 0) {
                throw std::runtime_error(
                    "Stok tidak mencukupi atau produk tidak ditemukan untuk '" + item.nameSnap + "'."
                );
            }
        }
    }

    // Semua berhasil: simpan permanen seluruh perubahan
    guard.commit();
    return txId;
}

std::optional<core::Transaction> TransactionRepository::findById(std::int64_t id) const {
    constexpr const char* sql =
        "SELECT id, invoice_number, total_amount, paid_amount, change_amount, created_at "
        "FROM transactions "
        "WHERE id = ? "
        "LIMIT 1;";

    sqlite3* rawDb = db_.handle();
    std::optional<core::Transaction> tx;

    {
        StmtPtr stmt = prepareStatement(rawDb, sql);
        sqlite3_bind_int64(stmt.get(), 1, id);

        const int rc = sqlite3_step(stmt.get());
        if (rc == SQLITE_ROW) {
            tx = mapRowToTransaction(stmt.get());
        } else if (rc != SQLITE_DONE) {
            throw std::runtime_error(std::string("Gagal mencari transaksi by id: ") + sqlite3_errmsg(rawDb));
        }
    }

    if (tx.has_value()) {
        tx->items = fetchItems(tx->id);
    }

    return tx;
}

std::optional<core::Transaction> TransactionRepository::findByInvoiceNumber(const std::string& invoiceNumber) const {
    constexpr const char* sql =
        "SELECT id, invoice_number, total_amount, paid_amount, change_amount, created_at "
        "FROM transactions "
        "WHERE invoice_number = ? "
        "LIMIT 1;";

    sqlite3* rawDb = db_.handle();
    std::optional<core::Transaction> tx;

    {
        StmtPtr stmt = prepareStatement(rawDb, sql);
        bindText(rawDb, stmt.get(), 1, invoiceNumber);

        const int rc = sqlite3_step(stmt.get());
        if (rc == SQLITE_ROW) {
            tx = mapRowToTransaction(stmt.get());
        } else if (rc != SQLITE_DONE) {
            throw std::runtime_error(std::string("Gagal mencari invoice: ") + sqlite3_errmsg(rawDb));
        }
    }

    if (tx.has_value()) {
        tx->items = fetchItems(tx->id);
    }

    return tx;
}

std::vector<core::Transaction> TransactionRepository::findAll() const {
    constexpr const char* sql =
        "SELECT id, invoice_number, total_amount, paid_amount, change_amount, created_at "
        "FROM transactions "
        "ORDER BY created_at DESC, id DESC;";

    sqlite3* rawDb = db_.handle();
    StmtPtr stmt = prepareStatement(rawDb, sql);

    std::vector<core::Transaction> results;
    int rc = SQLITE_OK;
    while ((rc = sqlite3_step(stmt.get())) == SQLITE_ROW) {
        results.push_back(mapRowToTransaction(stmt.get()));
    }

    if (rc != SQLITE_DONE) {
        throw std::runtime_error(std::string("Gagal mengambil riwayat transaksi: ") + sqlite3_errmsg(rawDb));
    }

    return results;
}

std::vector<core::Transaction> TransactionRepository::findByDate(const std::string& yyyyMmDd) const {
    constexpr const char* sql =
        "SELECT id, invoice_number, total_amount, paid_amount, change_amount, created_at "
        "FROM transactions "
        "WHERE created_at LIKE ? "
        "ORDER BY created_at DESC, id DESC;";

    // Dideklarasikan sebelum stmt agar umur 'pattern' lebih panjang dari 'stmt'
    const std::string pattern = yyyyMmDd + "%";

    sqlite3* rawDb = db_.handle();
    StmtPtr stmt = prepareStatement(rawDb, sql);
    bindText(rawDb, stmt.get(), 1, pattern);

    std::vector<core::Transaction> results;
    int rc = SQLITE_OK;
    while ((rc = sqlite3_step(stmt.get())) == SQLITE_ROW) {
        results.push_back(mapRowToTransaction(stmt.get()));
    }

    if (rc != SQLITE_DONE) {
        throw std::runtime_error(std::string("Gagal memfilter transaksi berdasarkan tanggal: ") + sqlite3_errmsg(rawDb));
    }

    return results;
}

std::vector<core::TransactionItem> TransactionRepository::fetchItems(std::int64_t transactionId) const {
    constexpr const char* sql =
        "SELECT id, transaction_id, product_id, barcode_snap, name_snap, unit_price_snap, quantity, subtotal "
        "FROM transaction_items "
        "WHERE transaction_id = ? "
        "ORDER BY id ASC;";

    sqlite3* rawDb = db_.handle();
    StmtPtr stmt = prepareStatement(rawDb, sql);
    sqlite3_bind_int64(stmt.get(), 1, transactionId);

    std::vector<core::TransactionItem> items;
    int rc = SQLITE_OK;
    while ((rc = sqlite3_step(stmt.get())) == SQLITE_ROW) {
        items.push_back(mapRowToItem(stmt.get()));
    }

    if (rc != SQLITE_DONE) {
        throw std::runtime_error(std::string("Gagal mengambil rincian item transaksi: ") + sqlite3_errmsg(rawDb));
    }

    return items;
}

} // namespace kasircore::database