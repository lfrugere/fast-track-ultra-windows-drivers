// Read-only Windows Installer checks. All system changes belong to MSI tables.
#define _WIN32_WINNT 0x0A00
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <msiquery.h>
#include "../src/libs/usb/ftu-discovery.h"
#include <shlobj.h>
#include <bcrypt.h>
#include <array>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
namespace fs = std::filesystem;
using std::wstring;
constexpr wchar_t name[] = L"Fast Track Ultra ASIO 0.1.0";
constexpr wchar_t clsid[] = L"{8E516861-53A7-40F9-9330-3E1068DC423F}";
constexpr wchar_t runtime[] = L"libusbK.dll";
constexpr wchar_t hash[] = L"0690cd87d0069edac3a867e0b51f379afa77159eda3b45cd02740fc6afb546d8";
const wstring asio = wstring(L"SOFTWARE\\ASIO\\") + name;
const wstring com = wstring(L"SOFTWARE\\Classes\\CLSID\\") + clsid;
const wstring server = com + L"\\InprocServer32";

using ftu::usb::Status;

struct Failure { const wchar_t* message; };
void require(bool ok, const wchar_t* message) {
    if (!ok) throw Failure{message};
}

wstring value(const wstring& key, const wchar_t* entry = nullptr) {
    std::array<wchar_t, 32768> text{};
    DWORD size = sizeof text;
    auto rc = RegGetValueW(HKEY_LOCAL_MACHINE, key.c_str(), entry,
        RRF_RT_REG_SZ, nullptr, text.data(), &size);
    return rc == ERROR_SUCCESS ? text.data() : L"";
}

bool exists(const wstring& key) {
    HKEY handle{};
    auto rc = RegOpenKeyExW(HKEY_LOCAL_MACHINE, key.c_str(), 0, KEY_READ | KEY_WOW64_64KEY, &handle);
    if (rc == ERROR_SUCCESS) RegCloseKey(handle);
    require(rc == ERROR_SUCCESS || rc == ERROR_FILE_NOT_FOUND || rc == ERROR_PATH_NOT_FOUND,
        L"Cannot check the Windows registry.");
    return rc == ERROR_SUCCESS;
}

fs::path install_dir() {
    PWSTR path{};
    if (FAILED(SHGetKnownFolderPath(FOLDERID_ProgramFilesX64, 0, nullptr, &path)))
        throw Failure{L"Program Files (x64) unavailable."};
    fs::path result(path);
    CoTaskMemFree(path);
    return result / name;
}

bool valid_runtime(const fs::path& path) {
    // Match the exact x64 user-mode DLL used in hardware tests. Never load a
    // candidate into the installer process, even for version discovery.
    std::error_code ec;
    if (fs::file_size(path, ec) != 100352 || ec) return false;
    std::vector<UCHAR> bytes(100352);
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
        OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD got{};
    BOOL read = ReadFile(file, bytes.data(), DWORD(bytes.size()), &got, nullptr);
    CloseHandle(file);
    if (!read || got != bytes.size()) return false;
    BCRYPT_ALG_HANDLE alg{};
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0)) return false;
    std::array<UCHAR, 32> digest{};
    auto status = BCryptHash(alg, nullptr, 0, bytes.data(), got, digest.data(), DWORD(digest.size()));
    BCryptCloseAlgorithmProvider(alg, 0);
    if (status) return false;
    wstring hex;
    for (auto byte : digest) {
        constexpr wchar_t digits[] = L"0123456789abcdef";
        hex += digits[byte >> 4];
        hex += digits[byte & 15];
    }
    return hex == hash;
}

fs::path find_runtime(const fs::path& media) {
    std::array<wchar_t, MAX_PATH> system{};
    auto length = GetSystemDirectoryW(system.data(), DWORD(system.size()));
    std::vector<fs::path> candidates;
    if (media.is_absolute()) candidates.push_back(media / runtime);
    if (length && length < system.size()) candidates.push_back(fs::path(system.data()) / runtime);
    // Existing installation is only a potential read-only source. Its files
    // are never used as the new COM target or as an uninstall destination.
    const fs::path previous(value(L"SOFTWARE\\Classes\\CLSID\\{6594CE5A-9749-4E79-8AAD-289791062D0C}\\InprocServer32"));
    if (previous.is_absolute() && previous.root_name().wstring().size() == 2)
        candidates.push_back(previous.parent_path() / runtime);
    for (const auto& file : candidates) if (valid_runtime(file)) return file;
    throw Failure{L"Missing or incompatible libusbK.dll. Place the original libusbK 3.1.0.0 amd64 DLL next to the MSI and try again."};
}

struct State {
    bool folder, asio_key, com_key, owner, linked, private_runtime;
    Status device;
};

void check(const State& s, bool installed, bool remove) {
    if (installed) {
        require(remove,L"This release is already installed. Use Windows Settings to uninstall it first.");
        require(s.asio_key && s.com_key && s.owner && s.linked && s.private_runtime,
            L"Registration or files have changed. Nothing will be replaced or removed.");
    } else {
        require(!remove && !s.folder && !s.asio_key && !s.com_key,
            L"An existing folder or ASIO/COM registration conflicts with this installation.");
    }
    if (remove) return;
    switch (s.device) {
    case Status::ready: return;
    case Status::missing: throw Failure{L"Connect and power on one desktop Fast Track Ultra. If Interface 0 is missing, see Installation.html before using Zadig."};
    case Status::multiple: throw Failure{L"More than one desktop Fast Track Ultra is connected. Leave only one connected and retry."};
    case Status::wrong_driver: throw Failure{L"Fast Track Ultra Interface 0 (MI_00) needs libusbK. Follow the Zadig instructions in Installation.html. Leave the USB parent unchanged."};
    case Status::stopped: throw Failure{L"Windows has not started libusbK on Interface 0. Check Device Manager for an error. Leave Windows security settings enabled."};
    case Status::unavailable: throw Failure{L"Cannot identify a unique active USB path. Reconnect one Fast Track Ultra and check Interface 0 in Device Manager. See Installation.html."};
    }
}

fs::path inspect(const fs::path& dir, const fs::path& media, bool installed, bool remove) {
    const auto expected = install_dir();
    require(!_wcsicmp(dir.c_str(), expected.c_str()), L"Unexpected installation directory.");
    const auto attrs = GetFileAttributesW(dir.c_str());
    const bool present = attrs != INVALID_FILE_ATTRIBUTES;
    const auto error = GetLastError();
    require(present ? !(attrs & FILE_ATTRIBUTE_REPARSE_POINT) :
        (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND),
        L"Cannot verify the installation folder.");
    bool own = installed && value(asio,L"CLSID") == clsid && value(asio,L"Description") == name
        && value(com) == name && value(server,L"ThreadingModel") == L"Apartment";
    bool linked = installed && !_wcsicmp(value(server).c_str(), (expected / L"ftu-asio.dll").c_str());
    auto local = expected / runtime;
    bool valid = installed && ((!fs::exists(local) && remove) || valid_runtime(local));
    check({present, exists(asio), exists(com), own, linked, valid, remove ? Status::missing : ftu::usb::discover().status}, installed, remove);
    return installed ? local : find_runtime(media);
}

#ifndef PREFLIGHT_TEST
wstring property(MSIHANDLE h, const wchar_t* key) {
    std::array<wchar_t,32768> text{};
    DWORD size = DWORD(text.size());
    require(MsiGetPropertyW(h,key,text.data(),&size)==ERROR_SUCCESS,L"Cannot read setup properties.");
    return text.data();
}

UINT fail(MSIHANDLE h, const wchar_t* text) {
    auto record = MsiCreateRecord(0);
    MsiRecordSetStringW(record,0,text);
    MsiProcessMessage(h,INSTALLMESSAGE_ERROR,record);
    MsiCloseHandle(record);
    return ERROR_INSTALL_FAILURE;
}
#endif
} // namespace

#ifndef PREFLIGHT_TEST
extern "C" __declspec(dllexport) UINT __stdcall CheckSetup(MSIHANDLE h) {
    try {
        bool installed = !property(h,L"Installed").empty();
        bool remove = property(h,L"REMOVE") == L"ALL";
        fs::path dir(property(h,L"InstallDir"));
        if (!dir.has_filename()) dir=dir.parent_path();
        auto runtime_path = inspect(dir, fs::path(property(h,L"OriginalDatabase")).parent_path(), installed, remove);
        if (!installed) require(MsiSetPropertyW(h,L"FtuRuntimeSource",runtime_path.c_str()) == ERROR_SUCCESS,
            L"Cannot select libusbK.dll.");
        return ERROR_SUCCESS;
    } catch (const Failure& error) { return fail(h,error.message); }
    catch (...) { return fail(h,L"Unable to check installation prerequisites."); }
}

extern "C" __declspec(dllexport) UINT __stdcall VerifyCopy(MSIHANDLE h) {
    try {
        if (valid_runtime(install_dir() / runtime)) return ERROR_SUCCESS;
    } catch (...) {}
    return fail(h,L"Runtime verification failed. Rolling back.");
}
#endif
