#include "hardware/BarcodeScanner.hpp"

#include <utility>

namespace kasircore::hardware {

BarcodeScanner::BarcodeScanner(ScannerConfig config) : config_(config) {}

bool BarcodeScanner::isPrintableBarcodeChar(char ch) noexcept {
    // ASCII tercetak tanpa spasi & karakter kontrol (mendukung EAN/UPC & SKU Code39/Code128)
    const auto code = static_cast<unsigned char>(ch);
    return code >= 33 && code <= 126;
}

void BarcodeScanner::feedChar(char ch, std::int64_t timestampMs) {
    if (!isPrintableBarcodeChar(ch)) {
        reset();
        return;
    }

    if (hasLastEvent_) {
        const std::int64_t gap = timestampMs - lastEventTimeMs_;
        if (gap < 0 || gap > config_.maxInterKeyGapMs) {
            // Jeda terlalu lama: buang sisa ketikan sebelumnya dan mulai burst baru
            reset();
        } else if (gap > maxObservedGapMs_) {
            maxObservedGapMs_ = gap;
        }
    }

    if (overflowed_) {
        lastEventTimeMs_ = timestampMs;
        return;
    }

    if (buffer_.size() >= config_.maxLength) {
        overflowed_ = true;
        buffer_.clear();
        lastEventTimeMs_ = timestampMs;
        hasLastEvent_ = true;
        return;
    }

    buffer_.push_back(ch);
    lastEventTimeMs_ = timestampMs;
    hasLastEvent_ = true;
}

std::optional<std::string> BarcodeScanner::feedEnter(std::int64_t timestampMs) {
    if (!hasLastEvent_ && !overflowed_) {
        // Jangan menimpa lastAttempt_ bila user menekan Enter biasa saat buffer kosong
        return std::nullopt;
    }

    const std::int64_t enterGap = timestampMs - lastEventTimeMs_;
    const std::int64_t observedGap = (enterGap > maxObservedGapMs_) ? enterGap : maxObservedGapMs_;

    if (overflowed_) {
        lastAttempt_ = {
            false,
            {},
            "Ditolak: panjang input melebihi batas maksimum (" +
                std::to_string(config_.maxLength) + " karakter).",
            observedGap
        };
        reset();
        return std::nullopt;
    }

    if (enterGap < 0 || enterGap > config_.maxInterKeyGapMs) {
        lastAttempt_ = {
            false,
            buffer_,
            "Ditolak: jeda sebelum Enter terlalu lambat (" +
                std::to_string(enterGap) + " ms > " +
                std::to_string(config_.maxInterKeyGapMs) + " ms).",
            observedGap
        };
        reset();
        return std::nullopt;
    }

    if (buffer_.size() < config_.minLength) {
        lastAttempt_ = {
            false,
            buffer_,
            "Ditolak: panjang barcode terlalu pendek (" +
                std::to_string(buffer_.size()) + " < " +
                std::to_string(config_.minLength) + " karakter).",
            observedGap
        };
        reset();
        return std::nullopt;
    }

    std::string scanned = std::move(buffer_);
    lastAttempt_ = {
        true,
        scanned,
        "Diterima sebagai scan barcode HID.",
        observedGap
    };
    reset();
    return scanned;
}

void BarcodeScanner::tick(std::int64_t timestampMs) noexcept {
    if (!hasLastEvent_) {
        return;
    }
    const std::int64_t gap = timestampMs - lastEventTimeMs_;
    if (gap < 0 || gap > config_.maxInterKeyGapMs) {
        reset();
    }
}

void BarcodeScanner::reset() noexcept {
    buffer_.clear();
    lastEventTimeMs_ = 0;
    maxObservedGapMs_ = 0;
    hasLastEvent_ = false;
    overflowed_ = false;
}

ScanAttemptResult BarcodeScanner::simulateBurst(std::string_view text, std::int64_t intervalMs) {
    if (text.empty()) {
        lastAttempt_ = {false, {}, "Ditolak: teks barcode simulasi masih kosong.", 0};
        return lastAttempt_;
    }

    // Gunakan objek lokal agar timestamp virtual tidak bertabrakan dengan steady_clock live
    BarcodeScanner temp(config_);
    std::int64_t t = 0;
    for (const char ch : text) {
        temp.feedChar(ch, t);
        t += intervalMs;
    }
    (void)temp.feedEnter(t);

    lastAttempt_ = temp.lastAttempt();
    return lastAttempt_;
}

} // namespace kasircore::hardware