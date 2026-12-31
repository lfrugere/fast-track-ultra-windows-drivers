#pragma once
#include <cstdint>

constexpr long ftu_read_timing = 0x46545501;

// Read only after ASIOStop. Values are from the USB frame clock.
struct FtuTiming {
    std::uint64_t observations;
    std::uint64_t sum_samples;
    std::uint32_t minimum_samples;
    std::uint32_t maximum_samples;
    std::uint32_t capture_discontinuities;
};
