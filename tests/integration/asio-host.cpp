// Windows x64 smoke test. Only the DLL test accepts --inspect for hardware discovery.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <objbase.h>
#include <iasiodrv.h>
#include <cassert>
#include <cstdio>
#include <cstring>
#include "buffers.h"

static void check_buffers() {
    ftu::Buffers buffers;
    std::atomic<bool> stop{};
    buffers.inputs[0] = buffers.inputs[7] = true;
    buffers.outputs[0] = buffers.outputs[7] = true;
    std::array<std::uint8_t, 192 * ftu::frame_bytes> input{}, output{};
    for (size_t i = 0; i < input.size(); i += ftu::frame_bytes) {
        input[i + 2] = 0x80; // most negative 24-bit sample
        input[i + 3] = 42;   // disabled channel
        input[i + 21] = input[i + 22] = 0xff;
        input[i + 23] = 0x7f;
    }
    long callbacks = 0;
    auto host = [&](long bank) {
        assert(bank == callbacks++);
        for (size_t n = 0; n < 96; ++n) {
            assert(buffers.capture[0][bank][n] == INT32_MIN);
            assert(buffers.capture[1][bank][n] == 0);
            assert(buffers.capture[7][bank][n] == 0x7fffff00);
            buffers.playback[0][bank][n] = INT32_MIN;
            buffers.playback[1][bank][n] = INT32_MAX;
            buffers.playback[7][bank][n] = INT32_MAX;
        }
    };
    constexpr size_t split = 95 * ftu::frame_bytes;
    buffers.render(input.data(), output.data(), split, stop, host);
    assert(callbacks == 0);
    buffers.render(input.data() + split, output.data() + split, input.size() - split, stop, host);
    assert(callbacks == 2);
    for (size_t i = 0; i < output.size() / 2; ++i) assert(output[i] == 0);
    for (size_t i = output.size() / 2; i < output.size(); i += ftu::frame_bytes) {
        assert(output[i] == 0 && output[i+1] == 0 && output[i+2] == 0xe0);
        for (size_t j = 3; j < 21; ++j) assert(output[i+j] == 0);
        assert(output[i+21] == 0xff && output[i+22] == 0xff && output[i+23] == 0x1f);
    }
    stop = true;
    buffers.render(input.data(), output.data(), input.size(), stop, host);
    assert(callbacks == 2 && buffers.cursor == 0);
    std::puts("PASS: PCM, attenuation, channel subsets, 95+97 frames and stop");
}

int main(int argc, char** argv) {
    check_buffers();
    constexpr GUID id{0x8e516861, 0x53a7, 0x40f9, {0x93, 0x30, 0x3e, 0x10, 0x68, 0xdc, 0x42, 0x3f}};
#ifdef FTU_INLINE_TEST
    if (argc != 1) return 1;
    (void)argv;
    auto module = GetModuleHandleW(nullptr);
#else
    auto module = LoadLibraryExW(L"ftu-asio.dll", nullptr,
        LOAD_LIBRARY_SEARCH_APPLICATION_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
#endif
    assert(module);
    auto factory_for = reinterpret_cast<decltype(&DllGetClassObject)>(GetProcAddress(module, "DllGetClassObject"));
    auto can_unload = reinterpret_cast<decltype(&DllCanUnloadNow)>(GetProcAddress(module, "DllCanUnloadNow"));
    assert(factory_for && can_unload && can_unload() == S_OK);
    IClassFactory* factory{};
    assert(factory_for(id, IID_IClassFactory, reinterpret_cast<void**>(&factory)) == S_OK);
    IASIO* driver{};
    assert(factory->CreateInstance(nullptr, id, reinterpret_cast<void**>(&driver)) == S_OK);
    factory->Release();
    assert(can_unload() == S_FALSE);
    char driver_name[32]{};
    driver->getDriverName(driver_name);
    assert(std::strcmp(driver_name,"Fast Track Ultra ASIO 0.1.0")==0);
#ifndef FTU_INLINE_TEST
    if (argc == 2 && !std::strcmp(argv[1], "--inspect")) {
        if (!driver->init(nullptr)) {
            char error[124]{};
            driver->getErrorMessage(error);
            std::fprintf(stderr, "ASIO init failed: %s\n", error);
            driver->Release();
            FreeLibrary(module);
            return 1;
        }
        std::puts("PASS: ASIO init resolved one FTU and loaded the engine without streaming");
    }
#endif
    long inputs{}, outputs{}, lo{}, hi{}, preferred{}, granularity{};
    assert(driver->getChannels(&inputs, &outputs) == ASE_OK && inputs == 8 && outputs == 8);
    assert(driver->getBufferSize(&lo, &hi, &preferred, &granularity) == ASE_OK);
    assert(lo == 96 && hi == 96 && preferred == 96 && granularity == 0);
    assert(driver->canSampleRate(48000) == ASE_OK && driver->setSampleRate(44100) == ASE_NoClock);
    ASIOCallbacks callbacks{};
    callbacks.bufferSwitch = [](long, ASIOBool) {};
    ASIOBufferInfo channels[16]{};
    for (int i = 0; i < 16; ++i) {
        channels[i].isInput = i < 8;
        channels[i].channelNum = i % 8;
    }
    assert(driver->createBuffers(channels, 16, 128, &callbacks) == ASE_InvalidParameter);
    channels[1].channelNum = 0;
    assert(driver->createBuffers(channels, 16, 96, &callbacks) == ASE_InvalidParameter);
    channels[1].channelNum = 1;
    assert(driver->createBuffers(channels, 16, 96, &callbacks) == ASE_OK);
    for (const auto& ch : channels) {
        assert(ch.buffers[0] && ch.buffers[1] && ch.buffers[0] != ch.buffers[1]);
        ASIOChannelInfo info{};
        info.isInput = ch.isInput;
        info.channel = ch.channelNum;
        assert(driver->getChannelInfo(&info) == ASE_OK && info.isActive && info.name[0]);
        assert(info.type == ASIOSTInt32LSB);
    }
    assert(driver->disposeBuffers() == ASE_OK);
    driver->Release();
    assert(can_unload() == S_OK);
#ifndef FTU_INLINE_TEST
    FreeLibrary(module);
#endif
    std::puts("PASS: COM lifetime, ASIO 8x8, 48 kHz, 96 frames and invalid requests");
}
