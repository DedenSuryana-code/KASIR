#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/Product.hpp"

namespace kasircore::database {

class Database;

class ProductRepository {
public:
    explicit ProductRepository(Database& db);

    // Tambah produk baru, mengembalikan id yang dibuat SQLite
    std::int64_t create(const core::Product& product);

    // Pencarian cepat via index UNIQUE barcode
    [[nodiscard]] std::optional<core::Product> findByBarcode(const std::string& barcode) const;
    [[nodiscard]] std::optional<core::Product> findById(std::int64_t id) const;

    // Daftar & pencarian nama/barcode untuk tabel manajemen produk
    [[nodiscard]] std::vector<core::Product> findAll() const;
    [[nodiscard]] std::vector<core::Product> search(const std::string& keyword) const;

    // Mengembalikan true jika ada baris yang benar-benar berubah/terhapus
    bool update(const core::Product& product);
    bool remove(std::int64_t id);

private:
    Database& db_;
};

} // namespace kasircore::database