#pragma once
#include <cstddef>
#include <cstdint>

// x64 C ABI v1. The adapter owns the table and context until run returns.
// Callbacks run synchronously. PCM pointers are valid only during render.
struct Hooks {
    std::uint32_t version;
    std::uint32_t size;
    void* context;
    void (*ready)(void*);
    int (*should_stop)(void*);
    void (*render)(void*, const std::uint8_t*, std::uint8_t*, size_t, std::uint32_t, std::uint32_t);
};
using EngineRun = int (*)(const wchar_t*, size_t, const Hooks*, char*, size_t);

static_assert(sizeof(Hooks) == 40);
static_assert(offsetof(Hooks, context) == 8);
static_assert(offsetof(Hooks, render) == 32);
