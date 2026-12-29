// edge-telemetry-ringdb
// Zero-allocation lock-free SPSC ring buffer with delta encoding and CRC32 integrity verification.

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <optional>
#include <thread>

struct SensorFrame {
    uint32_t seq;
    uint32_t timestamp_ms;
    int16_t delta_temp_c100;
    int16_t delta_accel_mg;
    uint32_t crc32;
};

constexpr uint32_t compute_crc32(const uint8_t* data, size_t len) noexcept {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b) {
            crc = (crc >> 1) ^ (0xEDB88320u & (-(crc & 1u)));
        }
    }
    return ~crc;
}

template <typename T, size_t Capacity>
class LockFreeRingBuffer {
    static_assert((Capacity & (Capacity - 1)) == 0, "Capacity must be a power of 2");

public:
    bool push(const T& item) noexcept {
        const size_t head = head_.load(std::memory_order_relaxed);
        const size_t next = (head + 1) & (Capacity - 1);
        if (next == tail_.load(std::memory_order_acquire)) {
            dropped_.fetch_add(1, std::memory_order_relaxed);
            return false;
        }
        buffer_[head] = item;
        head_.store(next, std::memory_order_release);
        return true;
    }

    std::optional<T> pop() noexcept {
        const size_t tail = tail_.load(std::memory_order_relaxed);
        if (tail == head_.load(std::memory_order_acquire)) {
            return std::nullopt;
        }
        T item = buffer_[tail];
        tail_.store((tail + 1) & (Capacity - 1), std::memory_order_release);
        return item;
    }

    size_t dropped() const noexcept {
        return dropped_.load(std::memory_order_relaxed);
    }

private:
    alignas(64) std::atomic<size_t> head_{0};
    alignas(64) std::atomic<size_t> tail_{0};
    alignas(64) std::atomic<size_t> dropped_{0};
    std::array<T, Capacity> buffer_{};
};

int main() {
    constexpr size_t kTotalFrames = 100000;
    LockFreeRingBuffer<SensorFrame, 1024> ring;

    std::thread producer([&] {
        int32_t prev_temp = 2500;
        int32_t prev_accel = 1000;
        for (uint32_t i = 1; i <= kTotalFrames; ++i) {
            int32_t cur_temp = 2500 + static_cast<int32_t>(i % 40);
            int32_t cur_accel = 1000 + static_cast<int32_t>((i * 7) % 120);

            SensorFrame f{
                i,
                i * 10,
                static_cast<int16_t>(cur_temp - prev_temp),
                static_cast<int16_t>(cur_accel - prev_accel),
                0
            };
            f.crc32 = compute_crc32(reinterpret_cast<const uint8_t*>(&f),
                                    offsetof(SensorFrame, crc32));
            prev_temp = cur_temp;
            prev_accel = cur_accel;

            while (!ring.push(f)) {
                std::this_thread::yield();
            }
        }
    });

    size_t verified = 0;
    size_t corrupted = 0;
    std::thread consumer([&] {
        while (verified + corrupted < kTotalFrames) {
            if (auto frame = ring.pop()) {
                uint32_t expected = compute_crc32(
                    reinterpret_cast<const uint8_t*>(&(*frame)),
                    offsetof(SensorFrame, crc32));
                if (expected == frame->crc32) {
                    ++verified;
                } else {
                    ++corrupted;
                }
            }
        }
    });

    producer.join();
    consumer.join();

    std::cout << "Verified frames : " << verified << "\n"
              << "Corrupted frames: " << corrupted << "\n"
              << "Dropped frames  : " << ring.dropped() << "\n"
              << "Frame size      : " << sizeof(SensorFrame) << " bytes (zero heap allocs)\n";
    return 0;
}
