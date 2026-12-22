#pragma once

#include <string>

// Forward declaration: header lain yang memuat Database.hpp
// tidak wajib ikut memuat seluruh isi sqlite3.h
struct sqlite3;

namespace kasircore::database {

class Database {
public:
    explicit Database(const std::string& dbPath);
    ~Database();

    // Non-copyable: satu objek Database = satu pemilik tunggal koneksi sqlite3*
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    // Movable: kepemilikan koneksi boleh dipindahkan dengan aman
    Database(Database&& other) noexcept;
    Database& operator=(Database&& other) noexcept;

    void execute(const std::string& sql);
    void initializeSchema();

    [[nodiscard]] sqlite3* handle() const noexcept { return db_; }
    [[nodiscard]] const std::string& path() const noexcept { return path_; }

private:
    sqlite3* db_ = nullptr;
    std::string path_;
};

} // namespace kasircore::database