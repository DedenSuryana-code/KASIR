#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace kasircore::hardware {

struct ScannerConfig {
    // Jeda maksimum antar karakter (ms) agar dianggap ketikan scanner HID
    std::int64_t maxInterKeyGapMs = 50;
    // Panjang minimum & maksimum karakter barcode yang valid
    std::size_t minLength = 4;
    std::size_t maxLength = 64;
};

struct ScanAttemptResult {
    bool accepted = false;
    std::string value;
    std::string reason;
    std::int64_t maxObservedGapMs = 0;
};

class BarcodeScanner {
public:
    explicit BarcodeScanner(ScannerConfig config = {});

    // Menerima satu karakter ASCII tercetak beserta timestamp kedatangan (ms)
    void feedChar(char ch, std::int64_t timestampMs);

    // Menerima tombol Enter; mengembalikan teks barcode jika burst memenuhi syarat
    [[nodiscard]] std::optional<std::string> feedEnter(std::int64_t timestampMs);

    // Membersihkan buffer jika jeda sudah melewati batas (aman dipanggil tiap frame)
    void tick(std::int64_t timestampMs) noexcept;

    // Mengosongkan state buffer aktif tanpa menghapus catatan lastAttempt_
    void reset() noexcept;

    [[nodiscard]] const std::string& buffer() const noexcept { return buffer_; }
    [[nodiscard]] const ScannerConfig& config() const noexcept { return config_; }
    [[nodiscard]] std::int64_t maxObservedGapMs() const noexcept { return maxObservedGapMs_; }
    [[nodiscard]] const ScanAttemptResult& lastAttempt() const noexcept { return lastAttempt_; }

    // Mensimulasikan rentetan input barcode + Enter dengan jeda tetap tanpa mengganggu state live
    [[nodiscard]] ScanAttemptResult simulateBurst(std::string_view text, std::int64_t intervalMs);

private:
    static bool isPrintableBarcodeChar(char ch) noexcept;

    ScannerConfig config_;
    std::string buffer_;
    std::int64_t lastEventTimeMs_ = 0;
    std::int64_t maxObservedGapMs_ = 0;
    bool hasLastEvent_ = false;
    bool overflowed_ = false;
    ScanAttemptResult lastAttempt_;
};

} // namespace kasircore::hardware