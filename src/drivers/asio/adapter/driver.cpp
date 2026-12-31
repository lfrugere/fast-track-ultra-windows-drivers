#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <objbase.h>
#include <mmsystem.h>
#include "../../../libs/usb/ftu-discovery.h"
#include <iasiodrv.h>
#include "engine.h"
#include "buffers.h"
#include "ftu-timing.h"
#include <algorithm>
#include <array>
#include <bit>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <mutex>
#include <new>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace {
// A distinct COM class keeps the prototype registration independent.
constexpr GUID driver_id{0x8e516861, 0x53a7, 0x40f9, {0x93, 0x30, 0x3e, 0x10, 0x68, 0xdc, 0x42, 0x3f}};
constexpr char driver_name[] = "Fast Track Ultra ASIO 0.1.0";
static_assert(sizeof(driver_name) <= 32);
constexpr std::uint32_t block_ms = 2;
constexpr std::uint32_t output_lead_ms = 4;
using ftu::channel_count;
using ftu::frames_per_buffer;
using ftu::frame_bytes;
constexpr double sample_rate = 48000;
static_assert(frames_per_buffer == block_ms * 48);
constexpr std::array input_names{
    "Instrument 1", "Instrument 2", "Mic/Line 3", "Mic/Line 4",
    "Line In 5", "Line In 6", "S/PDIF In Left", "S/PDIF In Right"
};
constexpr std::array output_names{
    "Headphone 1 Left", "Headphone 1 Right", "Line 3 / Headphone 2 Left", "Line 4 / Headphone 2 Right",
    "Line Out 5", "Line Out 6", "S/PDIF Out Left", "S/PDIF Out Right"
};
HMODULE module_handle{};
std::atomic<long> active_objects{}, server_locks{};

HMODULE load_engine() {
    std::wstring path(32768, L'\0');
    const DWORD size = GetModuleFileNameW(module_handle, path.data(), static_cast<DWORD>(path.size()));
    if (size == 0 || size >= path.size()) return nullptr;
    path.resize(size);
    const auto slash = path.find_last_of(L'\\');
    if (slash == std::wstring::npos) return nullptr;
    path.resize(slash + 1);
    path += L"ftu-asio-engine.dll";
    return LoadLibraryExW(path.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
}

template<class T>
void split_clock(T& output, std::uint64_t clock) {
    output.hi = static_cast<unsigned long>(clock >> 32);
    output.lo = static_cast<unsigned long>(clock);
}

class Driver final : public IASIO {
public:
    Driver() { ++active_objects; }
    ~Driver() {
        stop();
        if (engine_) FreeLibrary(engine_);
        --active_objects;
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** result) override {
        if (!result) return E_POINTER;
        *result = nullptr;
        if (id != IID_IUnknown && id != driver_id) return E_NOINTERFACE;
        *result = static_cast<IASIO*>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs_; }
    ULONG STDMETHODCALLTYPE Release() override {
        const auto count = --refs_;
        if (count == 0) delete this;
        return count;
    }

    ASIOBool init(void*) override {
        if (worker_.joinable()) return fail_init("Cannot initialize while streaming");
        run_ = nullptr;
        try {
            auto device = ftu::usb::discover();
            using ftu::usb::Status;
            switch (device.status) {
            case Status::missing: return fail_init("Connect and power on one desktop Fast Track Ultra");
            case Status::multiple: return fail_init("Connect only one desktop Fast Track Ultra");
            case Status::wrong_driver: return fail_init("Check libusbK on MI_00. See the Zadig setup guide");
            case Status::stopped: return fail_init("libusbK is not running. Check Device Manager");
            case Status::unavailable: return fail_init("Cannot resolve the Fast Track Ultra USB interface");
            case Status::ready: break;
            }
            path_ = std::move(device.path);
            if (!engine_) engine_ = load_engine();
            if (!engine_) return fail_init("Cannot load ftu-asio-engine.dll or libusbK.dll");
            run_ = reinterpret_cast<EngineRun>(GetProcAddress(engine_, "ftu_asio_run_v1"));
            if (!run_) return fail_init("Missing or incompatible audio engine ABI");
            return ASIOTrue;
        } catch (...) {
            return fail_init("Cannot initialize ASIO driver");
        }
    }

    void getDriverName(char* name) override { std::strcpy(name, driver_name); }
    long getDriverVersion() override { return 1; }
    void getErrorMessage(char* text) override {
        std::lock_guard lock(state_mutex_);
        std::strcpy(text, error_.data());
    }

    ASIOError getChannels(long* inputs, long* outputs) override {
        if (!inputs || !outputs) return ASE_InvalidParameter;
        *inputs = channel_count;
        *outputs = channel_count;
        return ASE_OK;
    }

    ASIOError getLatencies(long* input, long* output) override {
        if (!input || !output) return ASE_InvalidParameter;
        *input = frames_per_buffer;
        // Prototype estimate: USB scheduling lead plus one host buffer.
        *output = output_lead_ms * 48 + frames_per_buffer;
        return ASE_OK;
    }

    ASIOError getBufferSize(long* minimum, long* maximum, long* preferred, long* step) override {
        if (!minimum || !maximum || !preferred || !step) return ASE_InvalidParameter;
        *minimum = *maximum = *preferred = frames_per_buffer;
        *step = 0;
        return ASE_OK;
    }

    ASIOError canSampleRate(ASIOSampleRate rate) override {
        return rate == sample_rate ? ASE_OK : ASE_NoClock;
    }
    ASIOError getSampleRate(ASIOSampleRate* rate) override {
        if (!rate) return ASE_InvalidParameter;
        *rate = sample_rate;
        return ASE_OK;
    }
    ASIOError setSampleRate(ASIOSampleRate rate) override { return canSampleRate(rate); }

    ASIOError getClockSources(ASIOClockSource* clock, long* count) override {
        if (!clock || !count || *count < 1) return ASE_InvalidParameter;
        *count = 1;
        *clock = {0, -1, -1, ASIOTrue, "Fast Track Ultra USB"};
        return ASE_OK;
    }
    ASIOError setClockSource(long source) override { return source == 0 ? ASE_OK : ASE_InvalidParameter; }

    ASIOError getSamplePosition(ASIOSamples* position, ASIOTimeStamp* timestamp) override {
        if (!position || !timestamp) return ASE_InvalidParameter;
        split_clock(*position, sample_position_.load());
        split_clock(*timestamp, timestamp_.load());
        return ASE_OK;
    }

    ASIOError getChannelInfo(ASIOChannelInfo* channel) override {
        if (!channel || channel->channel < 0 || channel->channel >= channel_count)
            return ASE_InvalidParameter;
        channel->type = ASIOSTInt32LSB;
        channel->channelGroup = 0;
        channel->isActive = (channel->isInput ? buffers_.inputs : buffers_.outputs)[channel->channel]
            ? ASIOTrue : ASIOFalse;
        const char* name = (channel->isInput ? input_names : output_names)[channel->channel];
        std::strcpy(channel->name, name);
        return ASE_OK;
    }

    ASIOError createBuffers(ASIOBufferInfo* infos, long channels, long size, ASIOCallbacks* callbacks) override {
        if (prepared_ || worker_.joinable()) return ASE_InvalidMode;
        if (!infos || !callbacks || !callbacks->bufferSwitch ||
            channels < 1 || channels > 2 * channel_count || size != frames_per_buffer) return ASE_InvalidParameter;
        std::array<bool, channel_count> selected{};
        std::array<bool, channel_count> input_selected{};
        for (long index = 0; index < channels; ++index) {
            const auto& info = infos[index];
            if (info.channelNum < 0 || info.channelNum >= channel_count) return ASE_InvalidParameter;
            auto& flag = (info.isInput ? input_selected : selected)[info.channelNum];
            if (flag) return ASE_InvalidParameter;
            flag = true;
        }
        buffers_.inputs = input_selected;
        buffers_.outputs = selected;
        callbacks_ = *callbacks;
        time_info_ = callbacks_.bufferSwitchTimeInfo && callbacks_.asioMessage &&
            callbacks_.asioMessage(kAsioSupportsTimeInfo, 0, nullptr, nullptr) == 1;
        for (long index = 0; index < channels; ++index) {
            auto& info = infos[index];
            auto& banks = (info.isInput ? buffers_.capture : buffers_.playback)[info.channelNum];
            info.buffers[0] = banks[0].data();
            info.buffers[1] = banks[1].data();
        }
        prepared_ = true;
        return ASE_OK;
    }
    ASIOError start() override {
        if (!prepared_ || !run_ || worker_.joinable()) return ASE_InvalidMode;
        std::unique_lock lock(state_mutex_);
        stop_requested_ = false;
        ready_ = finished_ = false;
        error_.fill(0);
        sample_position_ = timestamp_ = 0;
        next_position_ = 0;
        buffers_.reset();
        timing_ = {};
        capture_history_ = {};
        client_frames_ = 0;
        transfer_count_ = 0;
        try {
            worker_ = std::thread([this] {
                const Hooks hooks{1, sizeof(Hooks), this, ready_hook, stop_hook, render_hook};
                std::array<char, 256> detail{};
                // Hold the device lease on the worker for the entire USB session.
                HANDLE lease = CreateMutexW(nullptr, FALSE, L"Global\\FTU-ASIO-0763-2080-MI00");
                DWORD acquired = lease ? WaitForSingleObject(lease, 0) : WAIT_FAILED;
                if (acquired != WAIT_OBJECT_0 && acquired != WAIT_ABANDONED) {
                    if (lease) CloseHandle(lease);
                    std::lock_guard worker_lock(state_mutex_);
                    store_error(acquired == WAIT_TIMEOUT ? "Fast Track Ultra is busy" : "Cannot acquire device lock");
                    finished_ = true;
                    ready_cv_.notify_one();
                    return;
                }
                const int code = run_(path_.data(), path_.size(), &hooks, detail.data(), detail.size());
                ReleaseMutex(lease);
                CloseHandle(lease);
                bool notify_reset = false;
                {
                    std::lock_guard worker_lock(state_mutex_);
                    if (code != 0) {
                        store_error(detail.data());
                        notify_reset = ready_ && !stop_requested_ && callbacks_.asioMessage;
                    }
                    finished_ = true;
                }
                ready_cv_.notify_one();
                if (notify_reset) {
                    try { callbacks_.asioMessage(kAsioResetRequest, 0, nullptr, nullptr); }
                    catch (...) { /* A host exception must not escape the worker. */ }
                }
            });
        } catch (...) {
            store_error("Cannot create USB streaming thread");
            return ASE_NoMemory;
        }
        ready_cv_.wait(lock, [this] { return ready_ || finished_; });
        const bool ok = ready_ && !finished_;
        lock.unlock();
        if (!ok) {
            worker_.join();
            return ASE_HWMalfunction;
        }
        return ASE_OK;
    }

    ASIOError stop() override {
        stop_requested_ = true;
        if (worker_.joinable()) {
            if (worker_.get_id() == std::this_thread::get_id()) return ASE_InvalidMode;
            worker_.join();
        }
        return ASE_OK;
    }

    ASIOError disposeBuffers() override {
        if (stop() != ASE_OK) return ASE_InvalidMode;
        prepared_ = false;
        buffers_.outputs = {};
        buffers_.inputs = {};
        callbacks_ = {};
        return ASE_OK;
    }

    ASIOError controlPanel() override { return ASE_NotPresent; }
    ASIOError future(long selector, void* value) override {
        if (selector == ftu_read_timing && value && !worker_.joinable()) {
            *static_cast<FtuTiming*>(value) = timing_;
            return ASE_SUCCESS;
        }
        if (selector == kAsioCanTimeInfo) return ASE_SUCCESS;
        if (selector == kAsioGetIoFormat && value) {
            static_cast<ASIOIoFormat*>(value)->FormatType = kASIOPCMFormat;
            return ASE_SUCCESS;
        }
        if ((selector == kAsioSetIoFormat || selector == kAsioCanDoIoFormat) && value)
            return static_cast<ASIOIoFormat*>(value)->FormatType == kASIOPCMFormat ? ASE_SUCCESS : ASE_NotPresent;
        return ASE_NotPresent;
    }
    ASIOError outputReady() override { return ASE_NotPresent; }

private:
    void store_error(const char* detail) {
        const auto length = std::min(std::strlen(detail), error_.size() - 1);
        std::memcpy(error_.data(), detail, length);
        error_[length] = 0;
    }

    ASIOBool fail_init(const char* detail) {
        std::lock_guard lock(state_mutex_);
        store_error(detail);
        return ASIOFalse;
    }

    static void ready_hook(void* context) {
        auto& self = *static_cast<Driver*>(context);
        {
            std::lock_guard lock(self.state_mutex_);
            self.ready_ = true;
        }
        self.ready_cv_.notify_one();
    }
    static int stop_hook(void* context) {
        return static_cast<Driver*>(context)->stop_requested_ ? 1 : 0;
    }
    static void render_hook(void* context, const std::uint8_t* input,
        std::uint8_t* output, size_t length, std::uint32_t capture_frame, std::uint32_t playback_frame) {
        auto& self = *static_cast<Driver*>(context);
        self.observe_usb_timing(length / frame_bytes, capture_frame, playback_frame);
        try {
            self.buffers_.render(input, output, length, self.stop_requested_,
                [&self](long bank) { self.advance_host(bank); });
        } catch (...) {
            self.stop_requested_ = true;
            std::lock_guard lock(self.state_mutex_);
            self.store_error("Host callback failed");
        }
    }

    void observe_usb_timing(size_t length, std::uint32_t capture_frame, std::uint32_t playback_frame) {
        const auto slot = transfer_count_ % capture_history_.size();
        if (transfer_count_ != 0) {
            const auto prior = (transfer_count_ - 1) % capture_history_.size();
            if (capture_history_[prior].frame + block_ms != capture_frame) ++timing_.capture_discontinuities;
        }
        capture_history_[slot] = {client_frames_, length, capture_frame};
        if (client_frames_ >= frames_per_buffer) {
            const auto source_sample = client_frames_ - frames_per_buffer;
            for (const auto& source : capture_history_) {
                if (source_sample < source.sample || source_sample - source.sample >= source.length) continue;
                const auto delay = std::int64_t(std::bit_cast<std::int32_t>(playback_frame - source.frame)) * 48
                    - std::int64_t(source_sample - source.sample);
                if (delay < 0 || delay > 48000) break;
                const auto samples = static_cast<std::uint32_t>(delay);
                if (timing_.observations == 0) timing_.minimum_samples = samples;
                timing_.minimum_samples = std::min(timing_.minimum_samples, samples);
                timing_.maximum_samples = std::max(timing_.maximum_samples, samples);
                timing_.sum_samples += samples;
                ++timing_.observations;
                break;
            }
        }
        client_frames_ += length;
        ++transfer_count_;
    }
    void advance_host(long bank) {
        sample_position_ = next_position_;
        timestamp_ = std::uint64_t(timeGetTime()) * 1'000'000;
        next_position_ += frames_per_buffer;
        if (time_info_) {
            ASIOTime time{};
            getSamplePosition(&time.timeInfo.samplePosition, &time.timeInfo.systemTime);
            time.timeInfo.speed = 1.0;
            time.timeInfo.sampleRate = sample_rate;
            time.timeInfo.flags = kSystemTimeValid | kSamplePositionValid | kSampleRateValid | kSpeedValid;
            callbacks_.bufferSwitchTimeInfo(&time, bank, ASIOTrue);
        } else {
            callbacks_.bufferSwitch(bank, ASIOTrue);
        }
    }

    std::atomic<ULONG> refs_{1};
    HMODULE engine_{};
    EngineRun run_{};
    std::wstring path_;
    std::thread worker_;
    std::mutex state_mutex_;
    std::condition_variable ready_cv_;
    std::atomic<bool> stop_requested_{false};
    bool ready_{}, finished_{}, prepared_{}, time_info_{};
    std::array<char, 124> error_{};
    ASIOCallbacks callbacks_{};
    ftu::Buffers buffers_;
    std::atomic<std::uint64_t> sample_position_{0}, timestamp_{0};
    struct CaptureBlock {
        std::uint64_t sample{};
        size_t length{};
        std::uint32_t frame{};
    };
    std::array<CaptureBlock, 4> capture_history_{};
    std::uint64_t client_frames_{}, transfer_count_{};
    FtuTiming timing_{};
    std::uint64_t next_position_{};
};

class Factory final : public IClassFactory {
public:
    Factory() { ++active_objects; }
    ~Factory() { --active_objects; }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** result) override {
        if (!result) return E_POINTER;
        *result = nullptr;
        if (id != IID_IUnknown && id != IID_IClassFactory) return E_NOINTERFACE;
        *result = static_cast<IClassFactory*>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs_; }
    ULONG STDMETHODCALLTYPE Release() override {
        const auto count = --refs_;
        if (count == 0) delete this;
        return count;
    }
    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown* outer, REFIID id, void** result) override {
        if (!result) return E_POINTER;
        *result = nullptr;
        if (outer) return CLASS_E_NOAGGREGATION;
        auto driver = new (std::nothrow) Driver;
        if (!driver) return E_OUTOFMEMORY;
        const auto status = driver->QueryInterface(id, result);
        driver->Release();
        return status;
    }
    HRESULT STDMETHODCALLTYPE LockServer(BOOL lock) override {
        if (lock) ++server_locks;
        else --server_locks;
        return S_OK;
    }
private:
    std::atomic<ULONG> refs_{1};
};
}

extern "C" BOOL WINAPI DllMain(HINSTANCE dll, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) module_handle = dll;
    return TRUE;
}

extern "C" __declspec(dllexport) HRESULT WINAPI DllGetClassObject(REFCLSID id, REFIID iid, void** result) {
    if (!result) return E_POINTER;
    *result = nullptr;
    if (id != driver_id) return CLASS_E_CLASSNOTAVAILABLE;
    auto factory = new (std::nothrow) Factory;
    if (!factory) return E_OUTOFMEMORY;
    const auto status = factory->QueryInterface(iid, result);
    factory->Release();
    return status;
}

extern "C" __declspec(dllexport) HRESULT WINAPI DllCanUnloadNow() {
    return active_objects == 0 && server_locks == 0 ? S_OK : S_FALSE;
}
