#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "hardware/BarcodeScanner.hpp"

using kasircore::hardware::BarcodeScanner;
using kasircore::hardware::ScannerConfig;

namespace {

std::optional<std::string> sendSequence(
    BarcodeScanner& scanner,
    std::string_view text,
    std::int64_t startMs,
    std::int64_t intervalMs,
    std::int64_t enterDelayMs
) {
    std::int64_t t = startMs;
    for (std::size_t i = 0; i < text.size(); ++i) {
        scanner.feedChar(text[i], t);
        if (i + 1 < text.size()) {
            t += intervalMs;
        }
    }
    return scanner.feedEnter(t + enterDelayMs);
}

} // namespace

TEST_CASE("BarcodeScanner menerima burst cepat EAN-13 dan SKU alfanumerik", "[scanner]") {
    BarcodeScanner scanner;

    const auto ean = sendSequence(scanner, "8991002101015", 1000, 15, 15);
    REQUIRE(ean.has_value());
    REQUIRE(*ean == "8991002101015");
    REQUIRE(scanner.lastAttempt().accepted);
    REQUIRE(scanner.lastAttempt().maxObservedGapMs == 15);
    REQUIRE(scanner.buffer().empty());

    const auto sku = sendSequence(scanner, "SKU-AB_09", 2000, 20, 10);
    REQUIRE(sku.has_value());
    REQUIRE(*sku == "SKU-AB_09");
}

TEST_CASE("BarcodeScanner menolak ketikan lambat manusia", "[scanner]") {
    BarcodeScanner scanner;

    const auto result = sendSequence(scanner, "8991002101015", 0, 120, 120);
    REQUIRE_FALSE(result.has_value());
    REQUIRE_FALSE(scanner.lastAttempt().accepted);
    REQUIRE(scanner.buffer().empty());
}

TEST_CASE("BarcodeScanner membuang sisa ketikan lambat sebelum burst scanner", "[scanner]") {
    BarcodeScanner scanner;

    // Manusia mengetik lambat lebih dulu
    scanner.feedChar('a', 0);
    scanner.feedChar('b', 180);
    scanner.feedChar('c', 360);

    // 250 ms kemudian, scanner menembakkan barcode cepat
    const auto result = sendSequence(scanner, "8992761136017", 610, 12, 12);
    REQUIRE(result.has_value());
    REQUIRE(*result == "8992761136017");
}

TEST_CASE("BarcodeScanner menegakkan batas jeda Enter, panjang min/maks, dan spasi", "[scanner]") {
    BarcodeScanner scanner(ScannerConfig{50, 4, 16});

    SECTION("Jeda Enter terlalu lama ditolak") {
        const auto res = sendSequence(scanner, "899100", 0, 15, 150);
        REQUIRE_FALSE(res.has_value());
        REQUIRE_FALSE(scanner.lastAttempt().accepted);
    }

    SECTION("Terlalu pendek ditolak") {
        const auto res = sendSequence(scanner, "123", 0, 10, 10);
        REQUIRE_FALSE(res.has_value());
    }

    SECTION("Melebihi panjang maksimum ditolak utuh") {
        const auto res = sendSequence(scanner, "12345678901234567", 0, 10, 10);
        REQUIRE_FALSE(res.has_value());
        REQUIRE(scanner.buffer().empty());
    }

    SECTION("Spasi memutus buffer sehingga hanya sisa setelah spasi yang dibaca") {
        const auto res = sendSequence(scanner, "AB 12345", 0, 10, 10);
        REQUIRE(res.has_value());
        REQUIRE(*res == "12345");
    }
}

TEST_CASE("Batas tepat 50 ms diterima, 51 ms ditolak, dan simulateBurst aman untuk state live", "[scanner]") {
    BarcodeScanner scanner;

    REQUIRE(sendSequence(scanner, "899100", 0, 50, 50).has_value());
    REQUIRE_FALSE(sendSequence(scanner, "899100", 1000, 51, 51).has_value());

    // Mulai ketikan live sebagian pada timestamp besar
    scanner.feedChar('8', 50000);
    scanner.feedChar('9', 50010);

    // Jalankan simulasi virtual — tidak boleh mengganggu buffer live
    const auto simEmpty = scanner.simulateBurst("", 15);
    REQUIRE_FALSE(simEmpty.accepted);
    const auto simOk = scanner.simulateBurst("8999999001234", 15);
    REQUIRE(simOk.accepted);
    REQUIRE(simOk.value == "8999999001234");
    REQUIRE(scanner.buffer() == "89");

    // Tick melewati timeout akan membersihkan buffer live
    scanner.tick(50100);
    REQUIRE(scanner.buffer().empty());
}