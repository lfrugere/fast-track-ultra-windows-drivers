// Includes the production checks without the MSI entry points. No registry writes.
#define PREFLIGHT_TEST
#include "../../installer/checks.cpp"
#include <cassert>
#include <cstdio>


static void verify_discovery() {
    using namespace ftu::usb;
    assert(is_desktop_function(L"USB\\VID_0763&PID_2080&MI_00\\abc"));
    assert(is_desktop_function(L"usb\\vid_0763&pid_2080&mi_00\\def"));
    for (auto id : {L"USB\\VID_0763&PID_2080\\parent", L"USB\\VID_0763&PID_2080&MI_01\\x",
                    L"USB\\VID_0763&PID_2080&MI_000\\x", L"USB\\VID_0763&PID_2081&MI_00\\x",
                    L"USB\\VID_0764&PID_2080&MI_00\\x", L"USB\\VID_0763&PID_2080&MI_00\\"})
        assert(!is_desktop_function(id));
    assert(binding_status(L"LIBUSBK", DN_STARTED, 0) == Status::ready);
    assert(binding_status(L"WinUSB", DN_STARTED, 0) == Status::wrong_driver);
    assert(binding_status(L"libusbK", DN_STARTED, 10) == Status::stopped);
    assert(binding_status(L"libusbK", 0, 0) == Status::stopped);
    assert(binding_status(L"libusbK", DN_STARTED | DN_HAS_PROBLEM, 0) == Status::stopped);

    // Simulate two successive Zadig bindings with different interface GUIDs.
    constexpr wchar_t entries[] = L"bad\0{1089C8C7-36FA-4980-9B9A-EFD1D9DDD5D0}\0"
                                  L"{D336109C-3891-46CB-9D90-BC14738B95FC}\0";
    const std::vector<wchar_t> guids(std::begin(entries), std::end(entries));
    using Paths = std::vector<std::wstring>;
    for (DWORD active : {0x1089c8c7u, 0xd336109cu}) {
        auto result = resolve(guids, [active](GUID id) {
            return id.Data1 == active ? Paths{L"active"} : Paths{};
        });
        assert(result.status == Status::ready && result.path == L"active");
    }
    auto same = [](GUID) { return Paths{L"one", L"ONE"}; };
    assert(resolve(guids, same).status == Status::ready);
    assert(resolve({}, same).status == Status::unavailable);
    assert(resolve({L'{'}, same).status == Status::unavailable);
    assert(resolve(guids, [](GUID) { return Paths{}; }).status == Status::unavailable);
    auto ambiguous = resolve(guids, [](GUID id) { return Paths{std::to_wstring(id.Data1)}; });
    assert(ambiguous.status == Status::unavailable && ambiguous.path.empty());
    puts("PASS: MI_00 identity, service, status, changing GUIDs, stale and ambiguous paths");
}

static void verify_package(const wchar_t* file) {
    MSIHANDLE db{};
    assert(MsiOpenDatabaseW(file, MSIDBOPEN_READONLY, &db) == ERROR_SUCCESS);
    auto rows = [db](const wchar_t* sql) {
        MSIHANDLE view{};
        assert(MsiDatabaseOpenViewW(db,sql,&view)==ERROR_SUCCESS);
        assert(MsiViewExecute(view,0)==ERROR_SUCCESS);
        int count=0;
        MSIHANDLE rec{};
        UINT status;
        while ((status=MsiViewFetch(view,&rec)) == ERROR_SUCCESS) {
            ++count;
            MsiCloseHandle(rec);
        }
        assert(status==ERROR_NO_MORE_ITEMS);
        MsiCloseHandle(view);
        return count;
    };
    assert(rows(L"SELECT * FROM `File`")==2);
    assert(rows(L"SELECT * FROM `Registry`")==5);
    assert(rows(L"SELECT * FROM `Registry` WHERE `Root`=2 AND `Key`='SOFTWARE\\ASIO\\Fast Track Ultra ASIO 0.1.0'")==2);
    assert(rows(L"SELECT * FROM `Registry` WHERE `Root`=2 AND `Key`='SOFTWARE\\Classes\\CLSID\\{8E516861-53A7-40F9-9330-3E1068DC423F}'")==1);
    assert(rows(L"SELECT * FROM `Registry` WHERE `Root`=2 AND `Key`='SOFTWARE\\Classes\\CLSID\\{8E516861-53A7-40F9-9330-3E1068DC423F}\\InprocServer32'")==2);
    assert(rows(L"SELECT * FROM `MoveFile`")==1);
    assert(rows(L"SELECT * FROM `MoveFile` WHERE `Options`=0 AND `DestFolder`='InstallDir' AND `DestName`='libusbK.dll'")==1);
    assert(rows(L"SELECT * FROM `RemoveFile` WHERE `FileName`='libusbK.dll' AND `DirProperty`='InstallDir' AND `InstallMode`=2")==1);
    assert(rows(L"SELECT * FROM `CustomAction`")==2);
    assert(rows(L"SELECT * FROM `InstallExecuteSequence` WHERE `Action`='CheckSetup' AND `Sequence`<1500")==1);
    assert(rows(L"SELECT * FROM `InstallExecuteSequence` WHERE `Action`='VerifyCopy' AND `Sequence`>4000 AND `Sequence`<5000")==1);
    assert(rows(L"SELECT * FROM `Property` WHERE `Property`='ProductCode' AND `Value`='{4D3F4896-06F0-4602-9A23-91DEB925772B}'")==1);
    MsiCloseHandle(db);
    puts("PASS: MSI identity, ASIO and COM scope, private copy, removal and action order");
}

int wmain(int argc, wchar_t** argv) {
    verify_discovery();
    auto rejected = [](State state, bool installed, bool remove) {
        try { check(state,installed,remove); }
        catch (const Failure&) { return true; }
        return false;
    };
    State clean{false,false,false,false,false,false,Status::ready};
    check(clean,false,false);
    for (auto member : {&State::folder,&State::asio_key,&State::com_key}) {
        auto conflict=clean;
        conflict.*member=true;
        assert(rejected(conflict,false,false));
    }
    for (auto status : {Status::missing, Status::multiple, Status::wrong_driver, Status::stopped, Status::unavailable}) {
        clean.device = status;
        assert(rejected(clean,false,false));
    }
    State ours{true,true,true,true,true,true,Status::missing};
    check(ours,true,true); // Removal never requires the physical device.
    assert(rejected(ours,true,false));
    for(auto member : {&State::asio_key,&State::com_key,&State::owner,&State::linked,&State::private_runtime}) {
        auto changed=ours;
        changed.*member=false;
        assert(rejected(changed,true,true));
    }
    assert(!valid_runtime(argv[0]));
    assert(!valid_runtime(L"missing-runtime-test.dll"));
    puts("PASS: missing/duplicate units, foreign files, ASIO and COM conflicts, ownership and offline removal");
    if (argc==3 && !wcscmp(argv[1],L"--package")) verify_package(argv[2]);
    if (argc==2 && !wcscmp(argv[1],L"--inspect")) {
        try {
            auto path=inspect(install_dir(), fs::current_path(), false, false);
            printf("PASS: preflight only. Verified x64 runtime: %ls\n",path.c_str());
        } catch(const Failure& e) {printf("BLOCKED: %ls\n",e.message);return 1;}
    }
    return 0;
}
