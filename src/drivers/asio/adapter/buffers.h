#pragma once
#include <array>
#include <atomic>
#include <bit>
#include <cstddef>
#include <cstdint>

namespace ftu {
constexpr long channel_count = 8;
constexpr long frames_per_buffer = 96;
constexpr std::size_t frame_bytes = 3 * channel_count;

// The host owns the completed bank during its callback. The next 96 frames
// read back that bank, even when a USB transfer crosses the bank boundary.
struct Buffers {
    using Buffer = std::array<std::int32_t, frames_per_buffer>;
    std::array<std::array<Buffer, 2>, channel_count> playback{};
    std::array<std::array<Buffer, 2>, channel_count> capture{};
    std::array<bool, channel_count> outputs{};
    std::array<bool, channel_count> inputs{};
    long bank{}, cursor{};

    void reset() {
        playback = {};
        capture = {};
        bank = cursor = 0;
    }

    template<class Callback>
    void render(const std::uint8_t* input, std::uint8_t* output, size_t length,
        const std::atomic<bool>& stop, Callback advance) {
        for (size_t offset = 0; offset < length; offset += frame_bytes) {
            if (stop.load(std::memory_order_relaxed)) return;
            for (size_t ch = 0; ch < inputs.size(); ++ch) {
                if (!inputs[ch]) continue;
                const auto* sample = input + offset + 3 * ch;
                const auto packed = (std::uint32_t(sample[0]) << 8)
                    | (std::uint32_t(sample[1]) << 16)
                    | (std::uint32_t(sample[2]) << 24);
                capture[ch][bank][cursor] = std::bit_cast<std::int32_t>(packed);
            }
            for (size_t ch = 0; ch < outputs.size(); ++ch) {
                if (!outputs[ch]) continue;
                // Convert full-scale signed 32-bit ASIO to 24-bit USB PCM,
                // with a fixed 12 dB margin for the first headphone tests.
                const auto packed = static_cast<std::uint32_t>(playback[ch][bank ^ 1][cursor] >> 10);
                output[offset + 3 * ch] = static_cast<std::uint8_t>(packed);
                output[offset + 3 * ch + 1] = static_cast<std::uint8_t>(packed >> 8);
                output[offset + 3 * ch + 2] = static_cast<std::uint8_t>(packed >> 16);
            }
            if (++cursor == frames_per_buffer) {
                advance(bank);
                bank ^= 1;
                cursor = 0;
            }
        }
    }
};
} // namespace ftu
