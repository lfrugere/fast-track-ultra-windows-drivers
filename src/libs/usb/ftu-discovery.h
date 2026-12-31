#pragma once

// Read-only PnP discovery shared by the ASIO adapter and the MSI preflight.
// Keep this independent of libusbK.dll: setup has not verified the DLL yet.
#include <windows.h>
#include <cfgmgr32.h>
#include <setupapi.h>
#include <objbase.h>
#include <cwchar>
#include <string>
#include <vector>

namespace ftu::usb {

enum class Status { missing, multiple, wrong_driver, stopped, unavailable, ready };

struct Discovery {
    Status status = Status::missing;
    std::wstring path;
};

inline bool is_desktop_function(const wchar_t* id) {
    constexpr wchar_t prefix[] = L"USB\\VID_0763&PID_2080&MI_00\\";
    constexpr auto length = sizeof(prefix) / sizeof(wchar_t) - 1;
    return !_wcsnicmp(id, prefix, length) && id[length] != L'\0';
}

inline Status binding_status(const wchar_t* service, ULONG state, ULONG problem) {
    if (_wcsicmp(service, L"libusbK")) return Status::wrong_driver;
    return (state & DN_STARTED) && !problem && !(state & DN_HAS_PROBLEM)
        ? Status::ready : Status::stopped;
}

// Zadig writes REG_MULTI_SZ on the device hardware key. Only use registered
// GUIDs for this particular device instance. Ignore stale, inactive entries.
template<class Lookup>
inline Discovery resolve(const std::vector<wchar_t>& guids, Lookup lookup) {
    Discovery result{Status::unavailable, {}};
    for (size_t pos = 0; pos < guids.size() && guids[pos];) {
        const auto text = guids.data() + pos;
        const auto length = wcsnlen(text, guids.size() - pos);
        if (length == guids.size() - pos) return {Status::unavailable, {}};
        pos += length + 1;
        GUID guid{};
        if (length != 38 || text[0] != L'{' || text[37] != L'}' ||
            FAILED(CLSIDFromString(text, &guid)) || guid == GUID_NULL) continue;
        for (const auto& path : lookup(guid)) {
            if (path.empty()) continue;
            if (!result.path.empty() && _wcsicmp(result.path.c_str(), path.c_str()))
                return {Status::unavailable, {}};
            result = {Status::ready, path};
        }
    }
    return result;
}

inline std::vector<std::wstring> active_paths(GUID guid, wchar_t* instance) {
    constexpr auto flags = CM_GET_DEVICE_INTERFACE_LIST_PRESENT;
    for (int attempt = 0; attempt < 3; ++attempt) {
        ULONG size{};
        if (CM_Get_Device_Interface_List_SizeW(&size, &guid, instance, flags) != CR_SUCCESS || size <= 1)
            break;
        std::vector<wchar_t> list(size, L'\0');
        auto rc = CM_Get_Device_Interface_ListW(&guid, instance, list.data(), size, flags);
        if (rc == CR_BUFFER_SMALL) continue;
        if (rc != CR_SUCCESS) break;
        std::vector<std::wstring> paths;
        for (auto p = list.data(); *p; p += std::wcslen(p) + 1) paths.emplace_back(p);
        return paths;
    }
    return {};
}

inline Discovery inspect_device(HDEVINFO devices, SP_DEVINFO_DATA& info, wchar_t* instance) {
    wchar_t service[128]{};
    if (!SetupDiGetDeviceRegistryPropertyW(devices, &info, SPDRP_SERVICE, nullptr,
            reinterpret_cast<PBYTE>(service), sizeof(service), nullptr))
        return {Status::wrong_driver, {}};
    ULONG state{}, problem{};
    if (CM_Get_DevNode_Status(&state, &problem, info.DevInst, 0) != CR_SUCCESS)
        return {Status::unavailable, {}};
    auto status = binding_status(service, state, problem);
    if (status != Status::ready) return {status, {}};

    struct Key {
        HKEY handle;
        ~Key() { if (handle != INVALID_HANDLE_VALUE) RegCloseKey(handle); }
    } key{SetupDiOpenDevRegKey(devices, &info, DICS_FLAG_GLOBAL, 0, DIREG_DEV, KEY_QUERY_VALUE)};
    if (key.handle == INVALID_HANDLE_VALUE) return {Status::unavailable, {}};
    constexpr wchar_t property[] = L"DeviceInterfaceGUIDs";
    DWORD bytes{};
    if (RegGetValueW(key.handle, nullptr, property, RRF_RT_REG_MULTI_SZ, nullptr, nullptr, &bytes)
            != ERROR_SUCCESS || !bytes || bytes > 65536 || bytes % sizeof(wchar_t))
        return {Status::unavailable, {}};
    std::vector<wchar_t> guids(bytes / sizeof(wchar_t) + 2, L'\0');
    bytes = DWORD(guids.size() * sizeof(wchar_t));
    if (RegGetValueW(key.handle, nullptr, property, RRF_RT_REG_MULTI_SZ, nullptr, guids.data(), &bytes)
            != ERROR_SUCCESS) return {Status::unavailable, {}};
    return resolve(guids, [instance](GUID guid) { return active_paths(guid, instance); });
}

inline Discovery discover() {
    struct Devices {
        HDEVINFO list = SetupDiGetClassDevsW(nullptr, L"USB", nullptr, DIGCF_PRESENT | DIGCF_ALLCLASSES);
        ~Devices() { if (list != INVALID_HANDLE_VALUE) SetupDiDestroyDeviceInfoList(list); }
    } devices;
    if (devices.list == INVALID_HANDLE_VALUE) return {Status::unavailable, {}};

    Discovery result;
    SP_DEVINFO_DATA info{};
    info.cbSize = sizeof(info);
    for (DWORD i = 0; ; ++i) {
        if (!SetupDiEnumDeviceInfo(devices.list, i, &info)) {
            if (GetLastError() == ERROR_NO_MORE_ITEMS) return result;
            return {Status::unavailable, {}};
        }
        wchar_t instance[MAX_DEVICE_ID_LEN]{};
        if (!SetupDiGetDeviceInstanceIdW(devices.list, &info, instance, MAX_DEVICE_ID_LEN, nullptr))
            return {Status::unavailable, {}};
        if (!is_desktop_function(instance)) continue;
        // Count physical functions even when only one has a working driver.
        if (result.status != Status::missing) return {Status::multiple, {}};
        result = inspect_device(devices.list, info, instance);
    }
}

} // namespace ftu::usb
