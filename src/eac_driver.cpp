#include "eac_driver.h"
#include "platform.h"
#include "remote_modules.h"

#include <winternl.h>
#include <winevt.h>
#include <winsvc.h>

#include <algorithm>
#include <chrono>
#include <cstring>
#include <fstream>
#include <functional>
#include <thread>

namespace eac_driver {
    namespace {
        HANDLE device = INVALID_HANDLE_VALUE;
        constexpr wchar_t kDevice[] = L"\\\\.\\KKYUM";
        constexpr wchar_t kService[] = L"RobrunXTDriver";
        constexpr wchar_t kStlPath[] = L"C:\\Windows\\System32\\CodeIntegrity\\driver.stl";

        struct Op {
            std::uint64_t remote, local, size;
        };

        struct Request {
            unsigned long pid, count;
            Op ops[1];
        };

        struct ServiceHandle {
            SC_HANDLE value{};

            ~ServiceHandle() {
                if (value)
                    CloseServiceHandle(value);
            }

            operator SC_HANDLE() const {
                return value;
            }
        };

        std::wstring DriverPath() {
            wchar_t base[32768]{};
            const DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", base, 32767);
            if (!length || length >= 32767)
                throw std::runtime_error("Cannot resolve LOCALAPPDATA");

            return std::wstring(base) + L"\\ROBRUN_XT\\KKYUM.sys";
        }

        void Trace(const std::string& text) {
            wchar_t base[32768]{};
            if (!GetEnvironmentVariableW(L"LOCALAPPDATA", base, 32767))
                return;

            std::ofstream file(std::wstring(base) + L"\\ROBRUN_XT\\eac.log", std::ios::app);
            if (file)
                file << text << '\n';
        }

        std::string Ascii(const std::wstring& text) {
            std::string result;
            result.reserve(text.size());
            for (const wchar_t character : text)
                result += static_cast<char>(character);

            return result;
        }

        std::vector<std::uint8_t> ReadAllBytes(const std::wstring& path) {
            std::ifstream input(path, std::ios::binary);
            if (!input)
                return {};

            return {std::istreambuf_iterator<char>(input), {}};
        }

        bool WriteAllBytes(const std::wstring& path, const std::vector<std::uint8_t>& bytes) {
            std::ofstream output(path, std::ios::binary | std::ios::trunc);
            if (!output)
                return false;

            output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
            return output.good();
        }

        bool SameBytes(const std::wstring& path, const std::vector<std::uint8_t>& expected) {
            return ReadAllBytes(path) == expected;
        }

        std::wstring PolicyValue(const wchar_t* section, const wchar_t* name) {
            DWORD value{}, size = sizeof(value), type{};
            const auto status = RegGetValueW(HKEY_LOCAL_MACHINE, section, name, RRF_RT_REG_DWORD, &type, &value, &size);
            return status == ERROR_SUCCESS ? std::to_wstring(value) : L"absent";
        }

        void TracePolicy(const char* stage) {
            constexpr wchar_t kCi[] = L"SYSTEM\\CurrentControlSet\\Control\\CI\\Policy";
            constexpr wchar_t kGuard[] =
                L"SYSTEM\\CurrentControlSet\\Control\\DeviceGuard\\Scenarios\\HypervisorEnforcedCodeIntegrity";
            Trace(std::string("policy ") + stage +
                  " blocklist=" + Ascii(PolicyValue(kCi, L"VulnerableDriverBlocklistEnable")) +
                  " sku=" + Ascii(PolicyValue(kCi, L"SkuPolicyRequired")) +
                  " sac=" + Ascii(PolicyValue(kCi, L"VerifiedAndReputablePolicyState")) +
                  " hvci=" + Ascii(PolicyValue(kGuard, L"Enabled")));
        }

        bool TraceCodeIntegrityEvents() {
            bool revoked = false;
            EVT_HANDLE query = EvtQuery(
                nullptr,
                L"Microsoft-Windows-CodeIntegrity/Operational",
                L"*[System[(EventID=3023 or EventID=3076 or EventID=3077 or EventID=3033 or EventID=3036 or EventID=3082)]]",
                EvtQueryChannelPath | EvtQueryReverseDirection);
            if (!query)
                return false;

            EVT_HANDLE events[8]{};
            DWORD returned{};
            if (EvtNext(query, 8, events, 0, 0, &returned)) {
                for (DWORD i = 0; i < returned; ++i) {
                    DWORD size{}, used{}, properties{};
                    EvtRender(nullptr, events[i], EvtRenderEventXml, 0, nullptr, &size, &properties);
                    std::vector<wchar_t> xml(static_cast<std::size_t>(size) / sizeof(wchar_t) + 1);
                    if (EvtRender(nullptr, events[i], EvtRenderEventXml, size, xml.data(), &used, &properties)) {
                        std::string text;
                        for (const wchar_t character : xml) {
                            if (!character)
                                break;

                            text += static_cast<char>(character);
                        }

                        Trace("ci " + text);
                        if (text.find(">3023</EventID>") != std::string::npos &&
                            text.find("KKYUM") != std::string::npos)
                            revoked = true;
                    }

                    EvtClose(events[i]);
                }
            }

            EvtClose(query);

            return revoked;
        }

        std::vector<std::uint8_t> ResourceBytes(int id) {
            const auto resource = FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA);
            const auto loaded = resource ? LoadResource(nullptr, resource) : nullptr;
            const auto size = resource ? SizeofResource(nullptr, resource) : 0;
            const auto* data = loaded ? static_cast<const unsigned char*>(LockResource(loaded)) : nullptr;
            if (!data || !size)
                return {};

            return {data, data + size};
        }

        bool RunTool(const wchar_t* name, const std::wstring& arguments) {
            wchar_t directory[32768]{};
            if (!GetSystemDirectoryW(directory, 32767))
                return false;

            const std::wstring application = std::wstring(directory) + L"\\" + name;
            std::wstring command = L"\"" + application + L"\" " + arguments;
            STARTUPINFOW startup{sizeof(startup)};

            startup.dwFlags = STARTF_USESHOWWINDOW;
            startup.wShowWindow = SW_HIDE;

            PROCESS_INFORMATION process{};
            if (!CreateProcessW(application.c_str(),
                                command.data(),
                                nullptr,
                                nullptr,
                                FALSE,
                                CREATE_NO_WINDOW,
                                nullptr,
                                nullptr,
                                &startup,
                                &process))
                return false;

            const DWORD wait = WaitForSingleObject(process.hProcess, 15000);
            DWORD code{};

            GetExitCodeProcess(process.hProcess, &code);
            CloseHandle(process.hProcess);
            CloseHandle(process.hThread);

            return wait == WAIT_OBJECT_0 && code == 0;
        }

        bool InstallKnownGoodRevocationList(std::string& detail) {
            const auto known = ResourceBytes(119);
            if (known.size() < 0x100) {
                detail = "the bundled revocation list is missing";
                return false;
            }

            const auto current = ReadAllBytes(kStlPath);
            if (current == known) {
                detail = "already installed";
                return true;
            }

            wchar_t base[32768]{};
            if (!GetEnvironmentVariableW(L"LOCALAPPDATA", base, 32767)) {
                detail = "LOCALAPPDATA is unavailable";
                return false;
            }

            const std::wstring folder = std::wstring(base) + L"\\ROBRUN_XT";

            fs::create_directories(folder);

            const std::wstring backup = folder + L"\\driver.stl.saved";
            if (!current.empty() && !fs::is_regular_file(backup))
                WriteAllBytes(backup, current);

            RunTool(L"takeown.exe", L"/f \"" + std::wstring(kStlPath) + L"\" /a");
            RunTool(L"icacls.exe", L"\"" + std::wstring(kStlPath) + L"\" /grant *S-1-5-32-544:(F)");

            const std::wstring staged = folder + L"\\driver.stl.new";
            if (!WriteAllBytes(staged, known)) {
                detail = "cannot stage the revocation list";
                return false;
            }

            if (!CopyFileW(staged.c_str(), kStlPath, FALSE)) {
                const DWORD error = GetLastError();
                DeleteFileW(staged.c_str());
                detail = "cannot replace driver.stl: Win32 " + std::to_string(error);
                return false;
            }

            DeleteFileW(staged.c_str());
            Trace("installed the known-good Driver.STL");
            detail = "installed";

            return true;
        }

        bool StartDriver(SC_HANDLE manager, const wchar_t* name, const std::wstring& path, DWORD& startError) {
            ServiceHandle service(CreateServiceW(manager,
                                                 name,
                                                 L"ROBRUN XT memory access",
                                                 SERVICE_START | SERVICE_QUERY_STATUS,
                                                 SERVICE_KERNEL_DRIVER,
                                                 SERVICE_DEMAND_START,
                                                 SERVICE_ERROR_NORMAL,
                                                 path.c_str(),
                                                 nullptr,
                                                 nullptr,
                                                 nullptr,
                                                 nullptr,
                                                 nullptr));
            if (!service) {
                startError = GetLastError();
                if (startError != ERROR_SERVICE_EXISTS)
                    return false;

                service.value = OpenServiceW(manager, name, SERVICE_START | SERVICE_QUERY_STATUS);
                if (!service) {
                    startError = GetLastError();
                    return false;
                }

                ChangeServiceConfigW(service,
                                     SERVICE_NO_CHANGE,
                                     SERVICE_NO_CHANGE,
                                     SERVICE_NO_CHANGE,
                                     path.c_str(),
                                     nullptr,
                                     nullptr,
                                     nullptr,
                                     nullptr,
                                     nullptr,
                                     nullptr);
            }

            if (!StartServiceW(service, 0, nullptr)) {
                startError = GetLastError();
                return startError == ERROR_SERVICE_ALREADY_RUNNING;
            }

            return true;
        }

        bool
        Transfer(unsigned long code, std::uint32_t pid, std::uint64_t remote, const void* local, std::size_t size) {
            Request request{};

            request.pid = pid;
            request.count = 1;
            request.ops[0].remote = remote;
            request.ops[0].local = reinterpret_cast<std::uint64_t>(local);
            request.ops[0].size = size;

            DWORD returned{};

            return DeviceIoControl(
                       device, code, &request, sizeof(request), &request, sizeof(request), &returned, nullptr) != FALSE;
        }
    }

    bool Ensure(std::string& error) {
        if (device != INVALID_HANDLE_VALUE)
            return true;

        try {
            const auto driver = DriverPath();
            std::error_code code_ec;

            fs::create_directories(fs::path(driver).parent_path(), code_ec);

            const auto source = ExecutableDir() / L"KKYUM.sys";
            if (!fs::is_regular_file(source))
                throw std::runtime_error("KKYUM.sys is missing next to the launcher");

            auto image = ReadAllBytes(source.wstring());
            if (image.size() < 0x40)
                throw std::runtime_error("The bundled driver image is invalid");

            if (!SameBytes(driver, image) && !WriteAllBytes(driver, image))
                throw std::runtime_error("Cannot install the local driver");

            ServiceHandle manager(OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CREATE_SERVICE));
            if (!manager)
                throw std::runtime_error("OpenSCManager failed: Win32 " + std::to_string(GetLastError()));

            DWORD startError{};
            bool started = StartDriver(manager, kService, driver, startError);
            if (!started) {
                const DWORD firstError = startError;
                const bool signatureFailure = startError == static_cast<DWORD>(CERT_E_REVOKED) ||
                                              startError == static_cast<DWORD>(CERT_E_EXPIRED) ||
                                              startError == static_cast<DWORD>(CERT_E_UNTRUSTEDROOT) ||
                                              startError == static_cast<DWORD>(CERT_E_CHAINING) ||
                                              startError == static_cast<DWORD>(TRUST_E_EXPLICIT_DISTRUST) ||
                                              startError == static_cast<DWORD>(ERROR_INVALID_IMAGE_HASH);
                if (!signatureFailure)
                    throw std::runtime_error("StartService failed: Win32 " + std::to_string(firstError));

                Trace("driver rejected: Win32 " + std::to_string(firstError));
                TracePolicy("rejected");

                const bool revokedByStl = TraceCodeIntegrityEvents();
                std::string stl;
                const bool stlInstalled = firstError == static_cast<DWORD>(CERT_E_REVOKED) && revokedByStl &&
                                          InstallKnownGoodRevocationList(stl);
                if (revokedByStl)
                    Trace("stl " + stl);

                if (stlInstalled)
                    started = StartDriver(manager, kService, driver, startError);

                if (started)
                    Trace("driver recovered after Driver.STL replacement");

                if (!started && revokedByStl)
                    throw std::runtime_error(
                        "StartService failed: Win32 " + std::to_string(startError ? startError : firstError) +
                        (stlInstalled
                             ? ". Windows revoked the driver certificate through Driver.STL. A known-good revocation list was installed; restart Windows and launch again. Details were written to eac.log."
                             : ". Windows revoked the driver certificate through Driver.STL, but the revocation list could not be replaced (" +
                                   stl + "). Run SHRIMP as administrator. Details were written to eac.log."));

                if (!started)
                    throw std::runtime_error(
                        "StartService failed: Win32 " + std::to_string(firstError) +
                        (firstError == static_cast<DWORD>(CERT_E_REVOKED)
                             ? ". The driver signing certificate has been revoked. Contact support for an updated driver with a valid signature."
                             : ". Windows rejected the driver signing chain on this PC.") +
                        " Windows security settings were not changed by this attempt. Details were written to eac.log.");
            }
        } catch (const std::exception& exception) {
            error = exception.what();
            return false;
        }

        device = CreateFileW(kDevice,
                             GENERIC_READ | GENERIC_WRITE,
                             FILE_SHARE_READ | FILE_SHARE_WRITE,
                             nullptr,
                             OPEN_EXISTING,
                             0,
                             nullptr);
        if (device == INVALID_HANDLE_VALUE) {
            error = "Cannot open \\\\.\\KKYUM: Win32 " + std::to_string(GetLastError());
            return false;
        }

        return true;
    }

    void Close() {
        if (device != INVALID_HANDLE_VALUE) {
            CloseHandle(device);
            device = INVALID_HANDLE_VALUE;
        }
    }

    bool Read(std::uint32_t pid, std::uint64_t address, void* destination, std::size_t bytes) {
        auto* out = static_cast<std::uint8_t*>(destination);
        while (bytes) {
            const std::size_t chunk = bytes > 0x10000 ? 0x10000 : bytes;
            if (!Transfer(0x22265C, pid, address, out, chunk))
                return false;

            out += chunk;
            address += chunk;
            bytes -= chunk;
        }

        return true;
    }

    bool Write(std::uint32_t pid, std::uint64_t address, const void* source, std::size_t bytes) {
        auto* in = static_cast<const std::uint8_t*>(source);
        while (bytes) {
            const std::size_t chunk = bytes > 0x10000 ? 0x10000 : bytes;
            if (!Transfer(0x222658, pid, address, in, chunk))
                return false;

            in += chunk;
            address += chunk;
            bytes -= chunk;
        }

        return true;
    }

    enum class PointerUpdate {
        Unavailable,
        Changed,
        Replaced
    };

    PointerUpdate ReplacePointerIfCurrent(std::uint32_t pid,
                                          std::uint64_t address,
                                          std::uint64_t expected,
                                          std::uint64_t replacement) {
        std::uint64_t current{};
        if (!Read(pid, address, &current, sizeof(current)))
            return PointerUpdate::Unavailable;

        if (current != expected)
            return PointerUpdate::Changed;

        return Write(pid, address, &replacement, sizeof(replacement)) ? PointerUpdate::Replaced
                                                                      : PointerUpdate::Unavailable;
    }

    std::vector<Module> Modules(std::uint32_t pid) {
        Handle process(OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid));
        if (!process)
            throw std::runtime_error("Cannot open the target for module lookup");

        using QueryFn = LONG(NTAPI*)(HANDLE, ULONG, PVOID, ULONG, PULONG);
        const auto address = GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQueryInformationProcess");
        QueryFn query = nullptr;

        std::memcpy(&query, &address, sizeof(query));

        PROCESS_BASIC_INFORMATION basic{};
        if (!query || query(process, 0, &basic, sizeof(basic), nullptr) < 0 || !basic.PebBaseAddress)
            throw std::runtime_error("Cannot read the target PEB");

        std::uint64_t ldr{};
        if (!Read(pid, reinterpret_cast<std::uint64_t>(basic.PebBaseAddress) + 0x18, &ldr, 8) || !ldr)
            throw std::runtime_error("Cannot read the target loader");

        remote_modules::PebLdrData list{};
        if (!Read(pid, ldr, &list, sizeof(list)) || !list.Length || !list.Initialized)
            throw std::runtime_error("The target loader is not ready");

        const auto head = ldr + offsetof(remote_modules::PebLdrData, InMemoryOrderModuleList);
        std::uint64_t link{};
        if (!Read(pid, head, &link, 8))
            throw std::runtime_error("Cannot read the target module list");

        std::vector<Module> result;

        while (link && link != head && result.size() < 4096) {
            remote_modules::LdrEntry entry{};
            if (!Read(pid, link - offsetof(remote_modules::LdrEntry, InMemoryOrderLinks), &entry, sizeof(entry)))
                break;

            if (entry.DllBase && entry.SizeOfImage) {
                auto name = remote_modules::ReadName(process, entry.BaseDllName);
                if (name.empty() && entry.BaseDllName.Buffer) {
                    std::wstring text(entry.BaseDllName.Length / 2, L'\0');
                    if (Read(pid,
                             reinterpret_cast<std::uint64_t>(entry.BaseDllName.Buffer),
                             text.data(),
                             entry.BaseDllName.Length))
                        name = text;
                }

                if (!name.empty())
                    result.push_back({reinterpret_cast<std::uint64_t>(entry.DllBase), std::move(name)});
            }

            link = reinterpret_cast<std::uint64_t>(entry.InMemoryOrderLinks.Flink);
        }

        if (result.empty())
            throw std::runtime_error("The target loader has no readable modules");

        return result;
    }

    namespace {
        struct Section {
            char name[9];
            unsigned long rva, size, raw, chars;
        };

        bool Sections(const std::wstring& path, std::vector<Section>& sections) {
            std::ifstream input(path, std::ios::binary);
            if (!input)
                return false;

            std::vector<unsigned char> file{std::istreambuf_iterator<char>(input), {}};
            if (file.size() < 0x40)
                return false;

            const auto nt = *reinterpret_cast<const unsigned long*>(file.data() + 0x3C);
            if (nt + 0x100 > file.size())
                return false;

            const auto count = *reinterpret_cast<const unsigned short*>(file.data() + nt + 6);
            const auto table = nt + 24 + *reinterpret_cast<const unsigned short*>(file.data() + nt + 20);
            if (table + count * 40 > file.size())
                return false;

            for (unsigned i = 0; i < count; ++i) {
                const auto* h = file.data() + table + i * 40;
                Section section{};

                strncpy_s(section.name, reinterpret_cast<const char*>(h), 8);
                section.rva = *reinterpret_cast<const unsigned long*>(h + 12);
                section.size = *reinterpret_cast<const unsigned long*>(h + 8);
                section.raw = *reinterpret_cast<const unsigned long*>(h + 20);
                section.chars = *reinterpret_cast<const unsigned long*>(h + 36);
                sections.push_back(section);
            }

            return true;
        }

        const Section* ByName(const std::vector<Section>& sections, const char* name) {
            for (const auto& s : sections)
                if (!strcmp(s.name, name))
                    return &s;

            return nullptr;
        }

        std::vector<std::uint8_t> ReadAll(const std::wstring& path) {
            std::ifstream input(path, std::ios::binary);
            if (!input)
                return {};

            return {std::istreambuf_iterator<char>(input), {}};
        }

        std::uint32_t ExportRva(const std::vector<std::uint8_t>& file,
                                const std::vector<Section>& sections,
                                const char* name,
                                DWORD ordinal) {
            if (file.size() < 0x40)
                throw std::runtime_error("Invalid dependency image");

            const auto nt = *reinterpret_cast<const unsigned long*>(file.data() + 0x3C);
            if (nt + 0x100 > file.size())
                throw std::runtime_error("Invalid dependency header");

            const auto directoryRva = *reinterpret_cast<const unsigned long*>(file.data() + nt + 24 + 112);
            if (!directoryRva)
                throw std::runtime_error("Dependency has no exports");

            const auto offset = [&](unsigned long rva) {
                for (const auto& s : sections)
                    if (rva >= s.rva && rva - s.rva < s.size)
                        return s.raw + (rva - s.rva);

                return rva;
            };

            const auto* directory = reinterpret_cast<const IMAGE_EXPORT_DIRECTORY*>(file.data() + offset(directoryRva));
            const auto* names = reinterpret_cast<const unsigned long*>(file.data() + offset(directory->AddressOfNames));
            const auto* ordinals =
                reinterpret_cast<const WORD*>(file.data() + offset(directory->AddressOfNameOrdinals));
            const auto* functions =
                reinterpret_cast<const unsigned long*>(file.data() + offset(directory->AddressOfFunctions));
            unsigned long index = directory->NumberOfFunctions;
            if (name) {
                for (unsigned long i = 0; i < directory->NumberOfNames; ++i) {
                    const auto* candidate = reinterpret_cast<const char*>(file.data() + offset(names[i]));
                    if (!strcmp(candidate, name)) {
                        index = ordinals[i];
                        break;
                    }
                }
            } else if (ordinal >= directory->Base)
                index = ordinal - directory->Base;

            if (index >= directory->NumberOfFunctions)
                throw std::runtime_error(std::string("Missing dependency export ") + name);

            return functions[index];
        }

        void Focus(std::uint32_t pid) {
            struct Find {
                DWORD pid;
                HWND window{};
            } find{pid};

            EnumWindows(
                [](HWND window, LPARAM value) -> BOOL {
                    auto& find = *reinterpret_cast<Find*>(value);
                    DWORD owner{};
                    GetWindowThreadProcessId(window, &owner);
                    if (owner == find.pid && IsWindowVisible(window)) {
                        find.window = window;
                        return FALSE;
                    }

                    return TRUE;
                },
                reinterpret_cast<LPARAM>(&find));
            if (find.window) {
                ShowWindow(find.window, SW_RESTORE);
                SetForegroundWindow(find.window);
            }
        }
    }

    bool InjectOverlay(std::uint32_t pid, const std::wstring& overlayPath, std::string& error) {
        try {
            const auto modules = Modules(pid);
            std::uint64_t dxgiBase = 0, unityBase = 0;

            for (const auto& module : modules) {
                if (!_wcsicmp(module.name.c_str(), L"dxgi.dll"))
                    dxgiBase = module.base;

                if (!_wcsicmp(module.name.c_str(), L"UnityPlayer.dll"))
                    unityBase = module.base;
            }

            if (!dxgiBase || !unityBase)
                throw std::runtime_error("DXGI or UnityPlayer is unavailable");

            Focus(pid);

            wchar_t imagePath[32768]{};
            DWORD imageLength = 32767;

            {
                Handle query(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid));
                if (!query || !QueryFullProcessImageNameW(query, 0, imagePath, &imageLength))
                    throw std::runtime_error("Cannot resolve the game directory");
            }

            const fs::path gameDir = fs::path(imagePath).parent_path();
            std::vector<Section> dxgiSections, unitySections;
            if (!Sections(L"C:\\Windows\\System32\\dxgi.dll", dxgiSections))
                throw std::runtime_error("Cannot read DXGI sections");

            if (!Sections((gameDir / L"UnityPlayer.dll").wstring(), unitySections))
                throw std::runtime_error("Cannot read UnityPlayer sections");

            const Section* rdata = ByName(dxgiSections, ".rdata");
            const Section* text = ByName(dxgiSections, ".text");
            Section* unityData = nullptr;

            for (auto& section : unitySections)
                if (!strcmp(section.name, ".data"))
                    unityData = &section;

            if (!rdata || !text)
                throw std::runtime_error("DXGI section table is invalid");

            if (!unityData)
                throw std::runtime_error("UnityPlayer .data is missing");

            const auto low = dxgiBase + rdata->rva, high = low + rdata->size;
            std::vector<unsigned char> buffer(0x10000);
            std::vector<std::uint64_t> objects, vtables;

            for (std::uint64_t at = 0; at < unityData->size; at += buffer.size()) {
                const std::size_t chunk = static_cast<std::size_t>(
                    (std::min)(static_cast<std::uint64_t>(buffer.size()), unityData->size - at));
                if (!Read(pid, unityBase + unityData->rva + at, buffer.data(), chunk))
                    break;

                for (std::size_t p = 0; p + 8 <= chunk; p += 8) {
                    const auto pointer = *reinterpret_cast<const std::uint64_t*>(buffer.data() + p);
                    if (pointer < 0x10000 || pointer >= 0x7FFFFFFF0000ull)
                        continue;

                    std::uint64_t object{};
                    if (!Read(pid, pointer, &object, 8) || object < low || object >= high)
                        continue;

                    std::uint64_t present{};
                    if (!Read(pid, object + 8 * 8, &present, 8) || present < dxgiBase + text->rva ||
                        present >= dxgiBase + text->rva + text->size)
                        continue;

                    if (std::find(objects.begin(), objects.end(), pointer) == objects.end()) {
                        objects.push_back(pointer);
                        vtables.push_back(object);
                    }
                }
            }

            {
                Handle scanProcess(OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, pid));
                unsigned long long scan = 0x10000ull, scannedBytes = 0, skippedPages = 0;
                MEMORY_BASIC_INFORMATION scanRegion{};
                while (scanProcess && scan < 0x7FFFFFFF0000ull) {
                    if (!VirtualQueryEx(scanProcess, reinterpret_cast<void*>(scan), &scanRegion, sizeof(scanRegion))) {
                        Trace("DXGI memory query failed: " + std::to_string(GetLastError()));
                        break;
                    }

                    if (scanRegion.State == MEM_COMMIT && scanRegion.Type == MEM_PRIVATE &&
                        scanRegion.Protect == PAGE_READWRITE && scanRegion.RegionSize >= 0x1000) {
                        const auto bytes = static_cast<unsigned long long>(scanRegion.RegionSize);
                        for (unsigned long long at = 0; at < bytes;) {
                            std::size_t count = static_cast<std::size_t>(
                                (std::min)(static_cast<unsigned long long>(buffer.size()), bytes - at));
                            const auto start = reinterpret_cast<unsigned long long>(scanRegion.BaseAddress) + at;
                            bool readable = Read(pid, start, buffer.data(), count);
                            if (!readable && count > 0x1000) {
                                count = static_cast<std::size_t>((std::min)(0x1000ull, bytes - at));
                                readable = Read(pid, start, buffer.data(), count);
                            }

                            if (!readable) {
                                ++skippedPages;
                                at += count;
                                continue;
                            }

                            scannedBytes += count;

                            for (std::size_t p = 0; p + 8 <= count; p += 8) {
                                const auto object = *reinterpret_cast<const std::uint64_t*>(buffer.data() + p);
                                if (object < low || object >= high)
                                    continue;

                                std::uint64_t present{};
                                if (!Read(pid, object + 8 * 8, &present, 8) || present < dxgiBase + text->rva ||
                                    present >= dxgiBase + text->rva + text->size)
                                    continue;

                                const auto pointer = reinterpret_cast<std::uint64_t>(scanRegion.BaseAddress) + at + p;
                                if (std::find(objects.begin(), objects.end(), pointer) == objects.end()) {
                                    objects.push_back(pointer);
                                    vtables.push_back(object);
                                }
                            }

                            at += count;
                        }
                    }

                    const auto next =
                        reinterpret_cast<unsigned long long>(scanRegion.BaseAddress) + scanRegion.RegionSize;
                    if (next <= scan)
                        break;

                    scan = next;
                }

                Trace("DXGI heap bytes=" + std::to_string(scannedBytes) +
                      " unreadable pages=" + std::to_string(skippedPages));
            }

            if (objects.empty())
                throw std::runtime_error("No DXGI swap chain object was found");

            Handle process(OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, pid));
            std::uint64_t address = 0, cave = 0;
            MEMORY_BASIC_INFORMATION region{};

            while (address < 0x7FFFFFFF0000ull) {
                if (!VirtualQueryEx(process, reinterpret_cast<void*>(address), &region, sizeof(region)))
                    break;

                if (region.State == MEM_COMMIT && region.Protect == PAGE_EXECUTE_READWRITE &&
                    region.RegionSize >= 0x1000) {
                    const auto candidate =
                        reinterpret_cast<std::uint64_t>(region.BaseAddress) + region.RegionSize - 0x1000;
                    std::vector<unsigned char> tail(0x1000);
                    if (Read(pid, candidate, tail.data(), tail.size())) {
                        for (std::size_t p = 0; p + 0xf00 <= tail.size(); ++p) {
                            std::size_t zero = 0;
                            while (zero < 0xf00 && !tail[p + zero])
                                ++zero;

                            if (zero == 0xf00) {
                                cave = candidate + p;
                                break;
                            }
                        }

                        if (cave)
                            break;
                    }
                }

                const auto next = reinterpret_cast<std::uint64_t>(region.BaseAddress) + region.RegionSize;
                if (next <= address)
                    break;

                address = next;
            }

            if (!cave)
                throw std::runtime_error("No executable RWX cave was found");

            Trace("DXGI candidates=" + std::to_string(objects.size()));

            auto modulesNow = Modules(pid);

            const auto moduleBase = [&](const wchar_t* name) -> std::uint64_t {
                for (const auto& m : modulesNow)
                    if (!_wcsicmp(m.name.c_str(), name))
                        return m.base;

                return 0;
            };

            const auto kernelBase = moduleBase(L"kernel32.dll");
            if (!kernelBase)
                throw std::runtime_error("kernel32.dll is unavailable");

            const auto localKernel = reinterpret_cast<std::uint64_t>(GetModuleHandleW(L"kernel32.dll"));

            const auto kernelExport = [&](const char* name) {
                return kernelBase +
                       reinterpret_cast<std::uint64_t>(GetProcAddress(reinterpret_cast<HMODULE>(localKernel), name)) -
                       localKernel;
            };

            const auto loadLibrary = kernelExport("LoadLibraryW"), getLastError = kernelExport("GetLastError"),
                       virtualProtect = kernelExport("VirtualProtect"), virtualAlloc = kernelExport("VirtualAlloc");
            const auto ntdllBase = moduleBase(L"ntdll.dll"),
                       localNtdll = reinterpret_cast<std::uint64_t>(GetModuleHandleW(L"ntdll.dll"));
            const auto rtlAddTable =
                ntdllBase ? ntdllBase +
                                reinterpret_cast<std::uint64_t>(
                                    GetProcAddress(reinterpret_cast<HMODULE>(localNtdll), "RtlAddFunctionTable")) -
                                localNtdll
                          : 0;
            const auto path = cave, stub = cave + 0x100, counter = cave + 0x500, resultSlot = cave + 0x508,
                       hook = cave + 0x480, presentSlot = cave + 0x4E0, pendingSlot = cave + 0x4E8,
                       copies = cave + 0x600, enteredSlot = cave + 0x5D8, tickSlot = cave + 0x4F0;
            std::uint64_t chosenVtable = 0, chosenObject = 0, present = 0;
            unsigned chosenSlot = 8;

            {
                unsigned char hookCode[96]{};
                std::size_t at = 0;

                hookCode[at++] = 0x48;
                hookCode[at++] = 0xA1;

                {
                    const std::uint64_t a = pendingSlot;
                    std::memcpy(hookCode + at, &a, 8);
                    at += 8;
                }

                hookCode[at++] = 0x48;
                hookCode[at++] = 0x85;
                hookCode[at++] = 0xC0;
                hookCode[at++] = 0x75;
                hookCode[at++] = 0x41;
                hookCode[at++] = 0x48;
                hookCode[at++] = 0xA1;

                {
                    const std::uint64_t a = tickSlot;
                    std::memcpy(hookCode + at, &a, 8);
                    at += 8;
                }

                hookCode[at++] = 0x48;
                hookCode[at++] = 0x85;
                hookCode[at++] = 0xC0;
                hookCode[at++] = 0x74;
                hookCode[at++] = 0x2C;

                for (const int c : {0x9C, 0x50, 0x51, 0x52, 0x41, 0x50, 0x41, 0x51, 0x41, 0x52, 0x41, 0x53})
                    hookCode[at++] = static_cast<unsigned char>(c);

                hookCode[at++] = 0x48;
                hookCode[at++] = 0x83;
                hookCode[at++] = 0xEC;
                hookCode[at++] = 0x28;
                hookCode[at++] = 0x48;
                hookCode[at++] = 0xA1;

                {
                    const std::uint64_t a = tickSlot;
                    std::memcpy(hookCode + at, &a, 8);
                    at += 8;
                }

                hookCode[at++] = 0xFF;
                hookCode[at++] = 0xD0;
                hookCode[at++] = 0x48;
                hookCode[at++] = 0x83;
                hookCode[at++] = 0xC4;
                hookCode[at++] = 0x28;

                for (const int c : {0x41, 0x5B, 0x41, 0x5A, 0x41, 0x59, 0x41, 0x58, 0x5A, 0x59, 0x58, 0x9D})
                    hookCode[at++] = static_cast<unsigned char>(c);

                hookCode[at++] = 0xFF;
                hookCode[at++] = 0x25;

                {
                    const auto d = static_cast<long long>(presentSlot) - static_cast<long long>(hook + at + 4);
                    std::memcpy(hookCode + at, &d, 4);
                    at += 4;
                }

                hookCode[at++] = 0x48;
                hookCode[at++] = 0xC7;
                hookCode[at++] = 0x05;

                {
                    const auto d = static_cast<long long>(pendingSlot) - static_cast<long long>(hook + at + 8);
                    std::memcpy(hookCode + at, &d, 4);
                    at += 4;
                }

                const std::uint32_t none = 0;

                std::memcpy(hookCode + at, &none, 4);
                at += 4;
                hookCode[at++] = 0xFF;
                hookCode[at++] = 0xE0;
                Write(pid, hook, hookCode, at);
                Write(pid, presentSlot, &present, 8);
                Write(pid, tickSlot, &none, 4);

                {
                    std::string hex;
                    char b[4]{};
                    for (std::size_t i = 0; i < at; ++i) {
                        sprintf_s(b, "%02X", hookCode[i]);
                        hex += b;
                    }

                    Trace("hook=" + hex);
                }
            }

            std::vector<unsigned char> code;

            const auto put = [&](std::initializer_list<unsigned char> bytes) {
                code.insert(code.end(), bytes);
            };

            const auto imm = [&](std::uint64_t value) {
                const auto* p = reinterpret_cast<const unsigned char*>(&value);
                code.insert(code.end(), p, p + 8);
            };

            const auto runStub = [&](const std::function<void()>& body) -> std::uint64_t {
                code.clear();
                put({0x9C, 0x50, 0x51, 0x52, 0x41, 0x50, 0x41, 0x51, 0x41, 0x52, 0x41, 0x53, 0x48, 0x83, 0xEC, 0x28});
                put({0xC6, 0x05});

                {
                    const auto e = static_cast<long long>(enteredSlot) - static_cast<long long>(stub + code.size() + 5);
                    code.resize(code.size() + 4);
                    std::memcpy(code.data() + code.size() - 4, &e, 4);
                    put({1});
                }

                body();
                put({0x48, 0xA3});
                imm(resultSlot);
                put({0xFE, 0x05});

                const auto countDisp = code.size();

                code.resize(code.size() + 4);

                const auto distance = static_cast<long long>(counter) - static_cast<long long>(stub + countDisp + 4);

                std::memcpy(code.data() + countDisp, &distance, 4);
                put({0x48,
                     0x83,
                     0xC4,
                     0x28,
                     0x41,
                     0x5B,
                     0x41,
                     0x5A,
                     0x41,
                     0x59,
                     0x41,
                     0x58,
                     0x5A,
                     0x59,
                     0x58,
                     0x9D,
                     0x48,
                     0xB8});
                imm(present);
                put({0xFF, 0xE0});

                unsigned char zero[8]{};

                Write(pid, counter, zero, 8);
                Write(pid, resultSlot, zero, 8);
                Write(pid, enteredSlot, zero, 8);

                {
                    std::string hex;
                    char b[4]{};
                    for (const unsigned char c : code) {
                        sprintf_s(b, "%02X", c);
                        hex += b;
                    }

                    Trace("stub " + hex);
                }

                if (!Write(pid, stub, code.data(), code.size()))
                    return 0;

                if (chosenObject && !Write(pid, pendingSlot, &stub, 8)) {
                    Trace("write pending failed");
                    return 0;
                }

                {
                    std::this_thread::sleep_for(std::chrono::milliseconds(50));
                    {
                        Handle probeProcess(OpenProcess(SYNCHRONIZE, FALSE, pid));
                        Trace(std::string("during=") +
                              (probeProcess && WaitForSingleObject(probeProcess, 0) == WAIT_TIMEOUT ? "yes" : "no"));
                    }
                }

                unsigned char sawEnter{};

                for (unsigned i = 0; i < 500; ++i) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(10));

                    unsigned char calls{}, entered{};

                    Read(pid, enteredSlot, &entered, 1);

                    if (entered)
                        sawEnter = entered;

                    Read(pid, counter, &calls, 1);

                    if (calls)
                        break;
                }

                {
                    unsigned char calls{};
                    Read(pid, counter, &calls, 1);
                    std::uint64_t now{};
                    if (chosenObject)
                        Read(pid, pendingSlot, &now, 8);

                    Trace("calls=" + std::to_string(calls) + " pending=" + std::to_string(now) +
                          " entered=" + std::to_string(sawEnter));
                }

                if (chosenObject)
                    Write(pid, pendingSlot, &zero, 8);

                std::uint64_t value{};

                Read(pid, resultSlot, &value, 8);

                return value;
            };

            const auto probe = cave + 0xa00, probeCounter = cave + 0xe40, probeOriginal = cave + 0xe48,
                       probeCopy = cave + 0xa20;

            const auto cpuWrite = [&](const std::vector<std::pair<std::uint64_t, std::uint64_t>>& items) {
                for (std::size_t start = 0; start < items.size(); start += 32) {
                    const auto end = (std::min)(start + 32, items.size());
                    runStub([&] {
                        for (std::size_t i = start; i < end; ++i) {
                            put({0x48, 0xB8});
                            imm(items[i].second);
                            put({0x48, 0xA3});
                            imm(items[i].first);
                        }
                    });
                }
            };

            for (std::size_t i = 0; i < objects.size() && !chosenObject; ++i)
                for (const unsigned slot : {8u, 22u}) {
                    if (chosenObject)
                        break;

                    std::uint64_t original{};
                    if (!Read(pid, vtables[i] + slot * 8, &original, 8))
                        continue;

                    if (original < dxgiBase + text->rva || original >= dxgiBase + text->rva + text->size)
                        continue;

                    unsigned char table[0x400]{};
                    if (!Read(pid, vtables[i], table, sizeof(table)))
                        continue;

                    unsigned char zero[8]{};

                    Write(pid, probeCounter, zero, 8);
                    Write(pid, probeOriginal, &original, 8);

                    unsigned char probeCode[16]{};

                    probeCode[0] = 0x48;
                    probeCode[1] = 0xFF;
                    probeCode[2] = 0x05;

                    const auto d1 = static_cast<long long>(probeCounter) - static_cast<long long>(probe + 7);

                    std::memcpy(probeCode + 3, &d1, 4);
                    probeCode[7] = 0x48;
                    probeCode[8] = 0x8B;
                    probeCode[9] = 0x05;

                    const auto d2 = static_cast<long long>(probeOriginal) - static_cast<long long>(probe + 14);

                    std::memcpy(probeCode + 10, &d2, 4);
                    probeCode[14] = 0xFF;
                    probeCode[15] = 0xE0;
                    std::memcpy(table + slot * 8, &probe, 8);
                    Trace("probe vt=" + std::to_string(vtables[i]) + " slot=" + std::to_string(slot));

                    if (!Write(pid, probe, probeCode, sizeof(probeCode)) ||
                        !Write(pid, probeCopy, table, sizeof(table)) ||
                        ReplacePointerIfCurrent(pid, objects[i], vtables[i], probeCopy) != PointerUpdate::Replaced)
                        continue;

                    Focus(pid);

                    unsigned long long calls{};

                    for (unsigned wait = 0; wait < 15 && !calls; ++wait) {
                        std::this_thread::sleep_for(std::chrono::milliseconds(100));
                        Read(pid, probeCounter, &calls, 8);
                    }

                    Trace("done calls=" + std::to_string(calls));

                    if (calls) {
                        chosenVtable = vtables[i];
                        chosenObject = objects[i];
                        chosenSlot = slot;
                        present = original;
                    } else if (ReplacePointerIfCurrent(pid, objects[i], probeCopy, vtables[i]) ==
                               PointerUpdate::Unavailable)
                        throw std::runtime_error("Cannot restore the render probe; restart the game");
                }

            Focus(pid);

            if (!chosenObject)
                throw std::runtime_error("No called DXGI method was found");

            Write(pid, presentSlot, &present, 8);

            {
                unsigned char table[0x400]{};
                if (!Read(pid, chosenVtable, table, sizeof(table)))
                    throw std::runtime_error("Cannot copy the swap chain vtable");

                {
                    std::string slots;
                    for (unsigned i = 0; i < 24; ++i)
                        slots += std::to_string(*reinterpret_cast<std::uint64_t*>(table + i * 8)) + " ";

                    Trace("copy slots=" + slots);
                }

                std::memcpy(table + chosenSlot * 8, &hook, 8);
                if (!Write(pid, copies, table, sizeof(table)) ||
                    ReplacePointerIfCurrent(pid, chosenObject, probeCopy, copies) != PointerUpdate::Replaced)
                    throw std::runtime_error("The render object changed during initialization; restart the game");
            }

            const auto bytes = ReadAll(overlayPath);
            if (bytes.size() < 0x100)
                throw std::runtime_error("Cannot read the overlay module");

            const auto nt = *reinterpret_cast<const unsigned long*>(bytes.data() + 0x3C);
            if (nt + 0x100 > bytes.size() || *reinterpret_cast<const unsigned long*>(bytes.data() + nt) != 0x4550)
                throw std::runtime_error("Invalid overlay image");

            const auto* ntHeaders = reinterpret_cast<const IMAGE_NT_HEADERS64*>(bytes.data() + nt);
            const auto imageSize = ntHeaders->OptionalHeader.SizeOfImage;
            if (!imageSize || imageSize > 128u * 1024 * 1024)
                throw std::runtime_error("Invalid overlay size");

            const auto sectionTable = nt + 4 + sizeof(IMAGE_FILE_HEADER) + ntHeaders->FileHeader.SizeOfOptionalHeader;
            if (sectionTable + uint64_t{ntHeaders->FileHeader.NumberOfSections} * sizeof(IMAGE_SECTION_HEADER) >
                bytes.size())
                throw std::runtime_error("Invalid overlay sections");

            std::vector<IMAGE_SECTION_HEADER> imageSections(ntHeaders->FileHeader.NumberOfSections);

            std::memcpy(
                imageSections.data(), bytes.data() + sectionTable, imageSections.size() * sizeof(IMAGE_SECTION_HEADER));

            const auto dbgSlot = resultSlot + 0x60;

            const auto base = runStub([&] {
                put({0x48, 0xB9});
                imm(ntHeaders->OptionalHeader.ImageBase);
                put({0xBA});

                const auto psz = static_cast<std::uint32_t>(imageSize);
                const auto* pz = reinterpret_cast<const unsigned char*>(&psz);

                code.insert(code.end(), pz, pz + 4);
                put({0x41, 0xB8, 0, 0x30, 0, 0});
                put({0x41, 0xB9, 0x40, 0, 0, 0});
                put({0x48, 0xB8});
                imm(virtualAlloc);
                put({0xFF, 0xD0});
            });

            Trace("map=" + std::to_string(base));

            if (!base)
                throw std::runtime_error("Cannot map the overlay image into the target");

            {
                unsigned char mz[8]{};

                Read(pid, base, mz, 8);

                std::string mh;
                char b[4]{};

                for (const unsigned char c : mz) {
                    sprintf_s(b, "%02X", c);
                    mh += b;
                }

                Trace("baseBytes=" + mh);
            }

            runStub([&] {
                put({0x48, 0xB9});
                imm(base);
                put({0xBA});

                const auto sz = static_cast<std::uint32_t>(imageSize);
                const auto* p = reinterpret_cast<const unsigned char*>(&sz);

                code.insert(code.end(), p, p + 4);
                put({0x41, 0xB8});

                const DWORD rwx = 0x40;
                const auto* q = reinterpret_cast<const unsigned char*>(&rwx);

                code.insert(code.end(), q, q + 4);
                put({0x49, 0xB9});
                imm(cave + 0x5F0);
                put({0x48, 0xB8});
                imm(virtualProtect);
                put({0xFF, 0xD0});
                put({0x48, 0xA3});
                imm(dbgSlot + 0x68);
                put({0x48, 0xB8});
                imm(getLastError);
                put({0xFF, 0xD0});
                put({0x48, 0xA3});
                imm(dbgSlot + 0x70);
            });

            {
                std::uint64_t pv{};
                unsigned long pe{};
                Read(pid, dbgSlot + 0x68, &pv, 8);
                Read(pid, dbgSlot + 0x70, &pe, 4);
                Trace("protectImage=" + std::to_string(pv) + "/" + std::to_string(pe));
            }

            std::vector<unsigned char> image(imageSize, 0);

            std::memcpy(image.data(),
                        bytes.data(),
                        (std::min)(static_cast<std::size_t>(ntHeaders->OptionalHeader.SizeOfHeaders), bytes.size()));

            for (const auto& s : imageSections)
                if (s.SizeOfRawData) {
                    if (uint64_t{s.VirtualAddress} + s.SizeOfRawData > image.size() ||
                        uint64_t{s.PointerToRawData} + s.SizeOfRawData > bytes.size())
                        throw std::runtime_error("Invalid overlay section range");

                    std::memcpy(image.data() + s.VirtualAddress, bytes.data() + s.PointerToRawData, s.SizeOfRawData);
                }

            if (!Write(pid, base, image.data(), image.size()))
                throw std::runtime_error("Cannot write the overlay image");

            if (rtlAddTable) {
                const auto exceptions = ntHeaders->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
                if (exceptions.Size) {
                    const auto table = base + exceptions.VirtualAddress;
                    const auto count = static_cast<DWORD>(exceptions.Size / sizeof(IMAGE_RUNTIME_FUNCTION_ENTRY));

                    const auto added = runStub([&] {
                        put({0x48, 0xB9});
                        imm(table);
                        put({0xBA});

                        const auto* p = reinterpret_cast<const unsigned char*>(&count);

                        code.insert(code.end(), p, p + 4);
                        put({0x49, 0xB8});
                        imm(base);
                        put({0x48, 0xB8});
                        imm(rtlAddTable);
                        put({0xFF, 0xD0});
                    });

                    Trace("unwind=" + std::to_string(added));
                    if (!added)
                        throw std::runtime_error("Cannot register overlay exception handlers");
                }
            }

            const auto import = ntHeaders->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
            std::vector<std::pair<std::uint64_t, std::uint64_t>> iatWrites;
            std::vector<std::wstring> dependencyNames;

            for (std::uint64_t at = import.VirtualAddress; at < uint64_t{import.VirtualAddress} + import.Size;
                 at += sizeof(IMAGE_IMPORT_DESCRIPTOR)) {
                auto* descriptor = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(image.data() + at);
                if (!descriptor->Name)
                    break;

                const std::string dllName(reinterpret_cast<const char*>(image.data() + descriptor->Name));
                const std::wstring wide(dllName.begin(), dllName.end());

                dependencyNames.push_back(wide);
                Trace("dep " + dllName);

                const HMODULE local = LoadLibraryW(wide.c_str());
                if (!local)
                    throw std::runtime_error("Local dependency is unavailable: " + dllName);

                wchar_t localPath[32768]{};
                if (!GetModuleFileNameW(local, localPath, 32767))
                    throw std::runtime_error("Local dependency path is unavailable");

                auto remote = moduleBase(wide.c_str());
                if (!remote) {
                    Write(pid, path, localPath, (wcslen(localPath) + 1) * 2);

                    const auto loaded = runStub([&] {
                        put({0x48, 0xB9});
                        imm(path);
                        put({0x48, 0xB8});
                        imm(loadLibrary);
                        put({0xFF, 0xD0});
                        put({0x48, 0xA3});
                        imm(dbgSlot + 0x20);
                        put({0x48, 0xB8});
                        imm(getLastError);
                        put({0xFF, 0xD0});
                        put({0x48, 0xA3});
                        imm(dbgSlot + 0x28);
                        put({0x48, 0xA1});
                        imm(dbgSlot + 0x20);
                    });

                    modulesNow = Modules(pid);
                    remote = moduleBase(wide.c_str());

                    {
                        unsigned long llError{};
                        Read(pid, dbgSlot + 0x28, &llError, 4);
                        Trace("load " + dllName + " handle=" + std::to_string(loaded) +
                              " error=" + std::to_string(llError) + " remote=" + std::to_string(remote));
                    }

                    if (!remote)
                        throw std::runtime_error("Dependency did not load: " + dllName);
                }

                Trace("dep remote=" + std::to_string(remote));

                const auto localBytes = ReadAll(localPath);

                Trace("dep bytes=" + std::to_string(localBytes.size()));

                std::vector<Section> localSections;
                if (!Sections(localPath, localSections))
                    throw std::runtime_error("Local dependency sections are unavailable");

                Trace("dep sections");

                const auto localNt = *reinterpret_cast<const unsigned long*>(localBytes.data() + 0x3C);
                const auto localExportRva =
                    *reinterpret_cast<const unsigned long*>(localBytes.data() + localNt + 24 + 112);

                const auto resolve = [&](const std::string& symbol, DWORD ordinal, auto&& self) -> std::uint64_t {
                    (void)self;
                    Trace("resolve " + symbol);

                    auto rva = ExportRva(localBytes, localSections, ordinal ? nullptr : symbol.c_str(), ordinal);

                    Trace("rva=" + std::to_string(rva));

                    if (rva >= localExportRva &&
                        rva < localExportRva +
                                  *reinterpret_cast<const unsigned long*>(localBytes.data() + localNt + 24 + 112 + 4)) {
                        std::string forward(reinterpret_cast<const char*>(localBytes.data() + rva));

                        Trace("fwd " + forward);

                        const auto dot = forward.find_last_of('.');
                        if (dot == std::string::npos)
                            return 0;

                        const auto targetDll = forward.substr(0, dot) + ".dll";
                        const auto targetName = forward.substr(dot + 1);
                        const std::wstring targetWide(targetDll.begin(), targetDll.end());
                        const HMODULE targetLocal = LoadLibraryW(targetWide.c_str());
                        if (!targetLocal)
                            return 0;

                        wchar_t targetPath[32768]{};
                        if (!GetModuleFileNameW(targetLocal, targetPath, 32767))
                            return 0;

                        const std::wstring targetHostPath(targetPath);
                        const auto slash = targetHostPath.find_last_of(L'\\');
                        const std::wstring targetHost =
                            slash == std::wstring::npos ? targetHostPath : targetHostPath.substr(slash + 1);
                        auto targetBase = moduleBase(targetHost.c_str());
                        if (!targetBase) {
                            std::string hostAscii;

                            for (const wchar_t c : targetHost)
                                hostAscii += static_cast<char>(c);

                            Trace("load fwd " + hostAscii);
                            Write(pid, path, targetPath, (targetHostPath.size() + 1) * 2);
                            runStub([&] {
                                put({0x48, 0xB9});
                                imm(path);
                                put({0x48, 0xB8});
                                imm(loadLibrary);
                                put({0xFF, 0xD0});
                            });
                            modulesNow = Modules(pid);
                            targetBase = moduleBase(targetHost.c_str());
                        }

                        Trace("tb " + std::to_string(targetBase));

                        if (!targetBase)
                            return 0;

                        auto targetBytes = ReadAll(targetPath);
                        std::vector<Section> targetSections;

                        Sections(targetPath, targetSections);

                        const auto targetRva = ExportRva(targetBytes, targetSections, targetName.c_str(), 0);

                        return targetBase + targetRva;
                    }

                    Trace("sym " + symbol);

                    return remote + rva;
                };

                const auto* thunk = reinterpret_cast<const std::uint64_t*>(
                    image.data() +
                    (descriptor->OriginalFirstThunk ? descriptor->OriginalFirstThunk : descriptor->FirstThunk));
                auto* iat = reinterpret_cast<std::uint64_t*>(image.data() + descriptor->FirstThunk);

                Trace("thunk start");

                for (unsigned i = 0; thunk[i]; ++i) {
                    if ((i & 7u) == 0)
                        Trace("i=" + std::to_string(i));

                    std::string imported = "ordinal";
                    if (thunk[i] & (1ull << 63))
                        iat[i] = resolve({}, static_cast<DWORD>(thunk[i] & 0xFFFF), resolve);
                    else {
                        imported.assign(reinterpret_cast<const char*>(image.data() + thunk[i] + 2));
                        iat[i] = resolve(imported, 0, resolve);
                    }

                    if (!iat[i])
                        throw std::runtime_error("Unresolved import " + dllName + ":" + imported);

                    iatWrites.emplace_back(base + descriptor->FirstThunk + i * 8, iat[i]);
                }
            }

            cpuWrite(iatWrites);
            Trace("iat written=" + std::to_string(iatWrites.size()));

            const auto entry = base + ntHeaders->OptionalHeader.AddressOfEntryPoint;

            Trace("imports done entry=" + std::to_string(entry));

            const auto init = runStub([&] {
                put({0x48, 0xB9});
                imm(base);
                put({0xBA});

                const DWORD reason = 1;
                const auto* r = reinterpret_cast<const unsigned char*>(&reason);

                code.insert(code.end(), r, r + 4);
                put({0x45, 0x31, 0xC0});
                put({0x48, 0xB8});
                imm(entry);
                put({0xFF, 0xD0});
                put({0x48, 0xA3});
                imm(dbgSlot + 0x10);
                put({0x48, 0xB8});
                imm(getLastError);
                put({0xFF, 0xD0});
                put({0x48, 0xA3});
                imm(dbgSlot + 0x18);
                put({0x48, 0xA1});
                imm(dbgSlot + 0x10);
            });

            {
                unsigned long initValue{}, initError{};

                Read(pid, dbgSlot + 0x10, &initValue, 4);
                Read(pid, dbgSlot + 0x18, &initError, 4);

                unsigned char ec[16]{};

                Read(pid, entry, ec, 16);

                std::string eh;
                char b[4]{};

                for (const unsigned char c : ec) {
                    sprintf_s(b, "%02X", c);
                    eh += b;
                }

                Trace("entryResult=" + std::to_string(initValue) + " entryError=" + std::to_string(initError) +
                      " entryBytes=" + eh);
            }

            if (!init)
                throw std::runtime_error("Overlay entry point returned failure");

            std::vector<Section> overlaySections;

            Sections(overlayPath, overlaySections);

            {
                const auto tickRva = ExportRva(bytes, overlaySections, "OverlayTick", 0);
                const auto tickAddress = base + tickRva;

                const auto activated = runStub([&] {
                    put({0x48, 0xB8});
                    imm(tickAddress);
                    put({0x48, 0xA3});
                    imm(tickSlot);
                });

                if (activated != tickAddress)
                    throw std::runtime_error("The render callback did not activate");

                Trace("tick=" + std::to_string(tickAddress));
            }

            return true;
        } catch (const std::exception& exception) {
            error = exception.what();
            return false;
        }
    }
}
