#pragma once

#include <cstdint>
#include <string>

namespace kasircore::core {

struct Product {
    std::int64_t id = 0;
    std::string barcode;
    std::string name;
    std::int64_t price = 0; // Nominal Rupiah bulat (menghindari galat float/double)
    std::int64_t stock = 0;
    std::string updatedAt;
};

} // namespace kasircore::core