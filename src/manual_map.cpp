#include <Windows.h>
#include <winternl.h>
#include <tlhelp32.h>
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <filesystem>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>
#include <algorithm>
#include "manual_map.h"
#include "remote_modules.h"

namespace {
    constexpr uint64_t kMaxImage = 256ull * 1024 * 1024;

    [[noreturn]] void die(const char* what) {
        throw std::runtime_error(what);
    }

    struct LdrEntry {
        LIST_ENTRY InLoadOrderLinks;
        LIST_ENTRY InMemoryOrderLinks;
        LIST_ENTRY InInitializationOrderLinks;
        void* DllBase;
        void* EntryPoint;
        ULONG SizeOfImage;
        UNICODE_STRING FullDllName;
        UNICODE_STRING BaseDllName;
        ULONG Flags;
        USHORT LoadCount;
        USHORT TlsIndex;
        LIST_ENTRY HashLinks;
        ULONG TimeDateStamp;
        uint8_t rest[0x110 - 0x84];
    };

    struct StubData {
        void* base;
        uint64_t entry;
        uint64_t ldrAdd;
        uint64_t imageSize;
        uint64_t ldrRemove;
        uint64_t pdata;
        uint32_t pdataCount;
        uint32_t pad;
        uint64_t rtlAdd;
        uint64_t rtlDelete;
        uint64_t virtualFree;
        uint64_t exitThread;
        uint64_t entryBlock;
        uint64_t unmapStub;
        uint64_t workerHandle;
        uint64_t tlsAlloc;
        uint64_t tlsSet;
        uint64_t tlsSlot;
        uint64_t tlsIndexPtr;
        uint64_t tlsStart;
        uint64_t tlsSize;
        uint64_t virtualAlloc;
        uint64_t memcpyFn;
        uint64_t ready;
        uint64_t go;
        uint64_t status;
        wchar_t fullName[512];
        uint64_t getLastError;
        uint64_t tlsGet;
        uint64_t tlsCallbacks;
        uint64_t callbackCount;
        uint64_t origCallbacks[8];
        uint64_t debug[8];
        uint64_t procAttached;
        uint64_t flsAlloc;
        uint64_t flsSet;
        uint64_t flsFree;
        uint64_t flsGet;
        uint64_t firstCallback;
        uint64_t cbStub;
        uint64_t fileHandle;
        uint64_t closeHandle;
        uint64_t rtlHash;
        uint64_t ensureTls;
        uint64_t releaseTls;
        uint64_t getHeap;
        uint64_t rtlAlloc;
        uint64_t rtlFree;
        uint64_t procStarted;
        uint64_t nativeTls;
        uint64_t nativeTlsRelease;
        uint64_t loaderLock;
        uint64_t loaderUnlock;
        uint64_t loaderCookie;
    };

    static_assert(sizeof(LdrEntry) == 0x110 && offsetof(LdrEntry, DllBase) == 0x30 &&
                  offsetof(LdrEntry, BaseDllName) == 0x58 && offsetof(LdrEntry, HashLinks) == 0x70);
    static_assert(offsetof(PEB, Ldr) == 0x18 && offsetof(PEB_LDR_DATA, InMemoryOrderModuleList) == 0x20);
    static_assert(offsetof(StubData, tlsSlot) == 0x80 && offsetof(StubData, ready) == 0xB0 &&
                  offsetof(StubData, fullName) == 0xC8 && offsetof(StubData, debug) == 0x528 &&
                  offsetof(StubData, procStarted) == 0x5E0 && offsetof(StubData, nativeTls) == 0x5E8 &&
                  offsetof(StubData, loaderCookie) == 0x608);

    extern "C" const unsigned char g_mapAttach[];
    extern "C" const unsigned char g_mapAttachEnd[];
    extern "C" const unsigned char g_mapUnmap[];
    extern "C" const unsigned char g_mapUnmapEnd[];
    extern "C" const unsigned char g_mapThread[];
    extern "C" const unsigned char g_mapThreadEnd[];
    extern "C" const unsigned char g_mapThreadImm[];
    extern "C" const unsigned char g_mapCallback[];
    extern "C" const unsigned char g_mapCallbackEnd[];
    extern "C" const unsigned char g_mapCallbackImm[];
    extern "C" const unsigned char g_mapHelper[];
    extern "C" const unsigned char g_mapHelperEnd[];
    extern "C" const unsigned char g_mapHelperRelease[];

    struct Handle {
        HANDLE h{};

        ~Handle() {
            if (h)
                CloseHandle(h);
        }

        operator HANDLE() const {
            return h;
        }

        explicit operator bool() const {
            return h != nullptr;
        }
    };

    struct Remote {
        HANDLE process{};
        void* p{};
        size_t size{};

        ~Remote() {
            if (p)
                VirtualFreeEx(process, p, 0, MEM_RELEASE);
        }
    };

    struct MappingCleanup {
        HANDLE process;
        StubData& data;
        Remote& block;
        bool published{};

        ~MappingCleanup() {
            if (published)
                block.p = nullptr;
            else if (data.base)
                VirtualFreeEx(process, data.base, 0, MEM_RELEASE);
        }
    };

    DWORD completed_thread(HANDLE thread, DWORD timeout, Remote* argument, const char* operation) {
        const DWORD waited = WaitForSingleObject(thread, timeout);
        if (waited != WAIT_OBJECT_0) {
            if (argument)
                argument->p = nullptr;
            throw std::runtime_error(std::string(operation) +
                                     (waited == WAIT_TIMEOUT ? ": timed out" : ": wait failed") +
                                     "; remote memory retained. Restart the game before retrying.");
        }
        DWORD result{};
        if (!GetExitCodeThread(thread, &result))
            die("cannot read completed thread result");
        return result;
    }

    template <class T> T at(const std::vector<uint8_t>& f, uint64_t off) {
        if (off + sizeof(T) > f.size())
            die("truncated");
        T v{};
        std::memcpy(&v, f.data() + off, sizeof(T));
        return v;
    }

    struct ResolvedExport {
        HMODULE module;
        std::string library, name;
        DWORD ordinal;
    };

    ResolvedExport resolve(const char* dll, const char* name) {
        wchar_t w[260]{};
        MultiByteToWideChar(CP_UTF8, 0, dll, -1, w, 260);
        HMODULE m = GetModuleHandleW(w);
        if (!m)
            m = LoadLibraryW(w);
        if (!m)
            throw std::runtime_error(std::string("Cannot load dependency ") + dll);
        ResolvedExport result{m, dll, {}, 0};
        if (IS_INTRESOURCE(name))
            result.ordinal = static_cast<DWORD>(reinterpret_cast<uintptr_t>(name));
        else
            result.name = name;
        if (!GetProcAddress(m, name))
            throw std::runtime_error(std::string("Missing dependency export ") + dll + "!" +
                                     (result.name.empty() ? "#" + std::to_string(result.ordinal) : result.name));
        return result;
    }

    uint64_t remote_module(DWORD pid, const wchar_t* name) {
        Handle process(OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid));
        if (!process)
            die("open process for module lookup");
        for (const auto& module : remote_modules::Enumerate(process))
            if (!_wcsicmp(module.name.c_str(), name))
                return module.base;
        return 0;
    }

    uint64_t translate(DWORD pid, const ResolvedExport& symbol, unsigned depth = 0);

    uint64_t target_export(HANDLE process, DWORD pid, uint64_t base, const char* name, DWORD ordinal, unsigned depth) {
        if (depth >= 16)
            die("dependency export forwarding cycle");
        const auto read = [&](uint64_t address, void* destination, size_t bytes) {
            SIZE_T actual{};
            if (!ReadProcessMemory(process, reinterpret_cast<const void*>(address), destination, bytes, &actual) ||
                actual != bytes)
                die("cannot read target dependency exports");
        };
        IMAGE_DOS_HEADER dos{};
        read(base, &dos, sizeof(dos));
        if (dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew < 0 || dos.e_lfanew > 0x100000)
            die("invalid target dependency header");
        IMAGE_NT_HEADERS64 nt{};
        read(base + static_cast<uint64_t>(dos.e_lfanew), &nt, sizeof(nt));
        if (nt.Signature != IMAGE_NT_SIGNATURE || nt.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
            nt.FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
            nt.OptionalHeader.NumberOfRvaAndSizes <= IMAGE_DIRECTORY_ENTRY_EXPORT)
            die("invalid target dependency image");
        const auto directory = nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
        if (!directory.VirtualAddress || directory.Size < sizeof(IMAGE_EXPORT_DIRECTORY) ||
            directory.Size > kMaxImage ||
            uint64_t{directory.VirtualAddress} + directory.Size > nt.OptionalHeader.SizeOfImage)
            die("invalid target export directory");
        std::vector<uint8_t> bytes(directory.Size);
        read(base + directory.VirtualAddress, bytes.data(), bytes.size());
        const auto offset = [&](uint64_t rva, size_t size) {
            if (rva < directory.VirtualAddress || rva - directory.VirtualAddress > bytes.size() ||
                size > bytes.size() - (rva - directory.VirtualAddress))
                die("target export outside directory");
            return static_cast<size_t>(rva - directory.VirtualAddress);
        };
        const auto value = [&]<class T>(uint64_t rva) {
            T result{};
            std::memcpy(&result, bytes.data() + offset(rva, sizeof(T)), sizeof(T));
            return result;
        };
        const auto text = [&](uint64_t rva) {
            const size_t start = offset(rva, 1);
            const auto* begin = reinterpret_cast<const char*>(bytes.data() + start);
            const auto* end = static_cast<const char*>(std::memchr(begin, 0, bytes.size() - start));
            if (!end || end - begin > 4096)
                die("invalid target export name");
            return std::string(begin, end);
        };
        const auto exports = value.operator()<IMAGE_EXPORT_DIRECTORY>(directory.VirtualAddress);
        uint64_t index = exports.NumberOfFunctions;
        if (name) {
            uint64_t first = 0, last = exports.NumberOfNames;
            while (first < last) {
                const auto middle = first + (last - first) / 2;
                const auto candidate =
                    text(value.operator()<DWORD>(uint64_t{exports.AddressOfNames} + middle * sizeof(DWORD)));
                const int compared = candidate.compare(name);
                if (!compared) {
                    index = value.operator()<WORD>(uint64_t{exports.AddressOfNameOrdinals} + middle * sizeof(WORD));
                    break;
                }
                if (compared < 0)
                    first = middle + 1;
                else
                    last = middle;
            }
        } else if (ordinal >= exports.Base)
            index = uint64_t{ordinal} - exports.Base;
        if (index >= exports.NumberOfFunctions)
            die("required export missing from target dependency");
        const auto rva = value.operator()<DWORD>(uint64_t{exports.AddressOfFunctions} + index * sizeof(DWORD));
        if (!rva || rva >= nt.OptionalHeader.SizeOfImage)
            die("invalid target export address");
        if (rva >= directory.VirtualAddress && uint64_t{rva} - directory.VirtualAddress < directory.Size) {
            const auto forward = text(rva);
            const auto separator = forward.find_last_of('.');
            if (separator == std::string::npos || !separator || separator + 1 == forward.size())
                die("invalid forwarded export");
            const auto library = forward.substr(0, separator) + ".dll";
            const auto symbol = forward.substr(separator + 1);
            const char* forwardedName = symbol.c_str();
            DWORD forwardedOrdinal{};
            if (symbol[0] == '#') {
                if (symbol.size() == 1)
                    die("invalid forwarded ordinal");
                for (size_t i = 1; i < symbol.size(); ++i) {
                    if (symbol[i] < '0' || symbol[i] > '9' || forwardedOrdinal > 6553)
                        die("invalid forwarded ordinal");
                    forwardedOrdinal = forwardedOrdinal * 10 + static_cast<DWORD>(symbol[i] - '0');
                    if (forwardedOrdinal > 65535)
                        die("invalid forwarded ordinal");
                }
                forwardedName = nullptr;
            }
            const std::wstring wideLibrary(library.begin(), library.end());
            if (const auto forwardedBase = remote_module(pid, wideLibrary.c_str()))
                return target_export(process, pid, forwardedBase, forwardedName, forwardedOrdinal, depth + 1);
            return translate(
                pid,
                resolve(library.c_str(),
                        forwardedName ? forwardedName : MAKEINTRESOURCEA(static_cast<WORD>(forwardedOrdinal))),
                depth + 1);
        }
        return base + rva;
    }

    uint64_t translate(DWORD pid, const ResolvedExport& symbol, unsigned depth) {
        if (depth >= 16)
            die("dependency export forwarding cycle");
        const HMODULE owner = symbol.module;
        wchar_t path[MAX_PATH]{};
        if (!GetModuleFileNameW(owner, path, MAX_PATH))
            die("owner path");
        const wchar_t* name = wcsrchr(path, L'\\');
        name = name ? name + 1 : path;
        uint64_t remote = remote_module(pid, name);
        if (!remote) {
            wchar_t dependencyPath[MAX_PATH]{};
            GetModuleFileNameW(owner, dependencyPath, MAX_PATH);
            const auto bytes = (wcslen(dependencyPath) + 1) * sizeof(wchar_t);
            Handle process(OpenProcess(PROCESS_CREATE_THREAD | PROCESS_VM_OPERATION | PROCESS_VM_WRITE, FALSE, pid));
            if (!process)
                die("open dependency process");
            Remote buffer{process};
            buffer.p = VirtualAllocEx(process, nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
            SIZE_T written{};
            if (!buffer.p || !WriteProcessMemory(process, buffer.p, dependencyPath, bytes, &written) ||
                written != bytes)
                die("load dependency");
            const auto load = translate(pid, resolve("kernel32.dll", "LoadLibraryW"), depth + 1);
            Handle thread(CreateRemoteThread(
                process, nullptr, 0, reinterpret_cast<LPTHREAD_START_ROUTINE>(load), buffer.p, 0, nullptr));
            if (!thread)
                die("load dependency thread");
            const DWORD code = completed_thread(thread, 15000, &buffer, "load dependency");
            VirtualFreeEx(process, buffer.p, 0, MEM_RELEASE);
            buffer.p = nullptr;
            if (!code)
                die("load dependency failed");
            remote = remote_module(pid, name);
            if (!remote)
                die("remote module");
        }
        Handle reader(OpenProcess(PROCESS_VM_READ, FALSE, pid));
        if (!reader)
            die("open dependency for export lookup");
        try {
            return target_export(
                reader, pid, remote, symbol.name.empty() ? nullptr : symbol.name.c_str(), symbol.ordinal, depth);
        } catch (const std::exception& error) {
            throw std::runtime_error("Dependency " + symbol.library + "!" +
                                     (symbol.name.empty() ? "#" + std::to_string(symbol.ordinal) : symbol.name) + ": " +
                                     error.what());
        }
    }

    using HashFn = LONG(NTAPI*)(PUNICODE_STRING, BOOLEAN, ULONG, PULONG);

    bool remote_read(HANDLE process, uint64_t address, void* out, size_t size) {
        SIZE_T read{};
        return ReadProcessMemory(process, reinterpret_cast<void*>(address), out, size, &read) && read == size;
    }

    bool remote_write(HANDLE process, uint64_t address, const void* in, size_t size) {
        SIZE_T written{};
        return WriteProcessMemory(process, reinterpret_cast<void*>(address), in, size, &written) && written == size;
    }

    struct NativeTls {
        uint64_t initialize{}, release{};
    };

    NativeTls native_tls_functions(HANDLE process, DWORD pid) {
        const auto* local = reinterpret_cast<const uint8_t*>(GetModuleHandleW(L"ntdll.dll"));
        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(local);
        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(local + dos->e_lfanew);
        const uint64_t remote = remote_module(pid, L"ntdll.dll");
        IMAGE_DOS_HEADER remoteDos{};
        IMAGE_NT_HEADERS64 remoteNt{};
        if (!remote || !remote_read(process, remote, &remoteDos, sizeof(remoteDos)) ||
            remoteDos.e_lfanew != dos->e_lfanew ||
            !remote_read(process, remote + static_cast<uint32_t>(remoteDos.e_lfanew), &remoteNt, sizeof(remoteNt)) ||
            remoteNt.FileHeader.TimeDateStamp != nt->FileHeader.TimeDateStamp ||
            remoteNt.OptionalHeader.SizeOfImage != nt->OptionalHeader.SizeOfImage)
            die("Unsupported Windows TLS loader; target memory was not changed");
        const auto directory = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
        if (!directory.VirtualAddress ||
            uint64_t{directory.VirtualAddress} + directory.Size > nt->OptionalHeader.SizeOfImage)
            die("Invalid Windows TLS loader unwind table");
        const auto* entries = reinterpret_cast<const RUNTIME_FUNCTION*>(local + directory.VirtualAddress);
        const uint8_t initPrefix[] = {0x4c,
                                      0x8b,
                                      0xdc,
                                      0x49,
                                      0x89,
                                      0x5b,
                                      0x10,
                                      0x49,
                                      0x89,
                                      0x73,
                                      0x18,
                                      0x57,
                                      0x41,
                                      0x54,
                                      0x41,
                                      0x55,
                                      0x41,
                                      0x56,
                                      0x41,
                                      0x57,
                                      0x48,
                                      0x81,
                                      0xec};
        const uint8_t initPrefix22000[] = {0x48,
                                           0x89,
                                           0x5c,
                                           0x24,
                                           0x10,
                                           0x48,
                                           0x89,
                                           0x74,
                                           0x24,
                                           0x18,
                                           0x48,
                                           0x89,
                                           0x7c,
                                           0x24,
                                           0x20,
                                           0x41,
                                           0x55,
                                           0x41,
                                           0x56,
                                           0x41,
                                           0x57,
                                           0x48,
                                           0x81,
                                           0xec,
                                           0xf0,
                                           0,
                                           0,
                                           0};
        const uint8_t releasePrefix[] = {0x48,
                                         0x89,
                                         0x5c,
                                         0x24,
                                         0x08,
                                         0x57,
                                         0x48,
                                         0x83,
                                         0xec,
                                         0x20,
                                         0x48,
                                         0x8b,
                                         0xfa,
                                         0x48,
                                         0x8b,
                                         0xd9,
                                         0x48,
                                         0x85,
                                         0xd2};
        const uint8_t tlsFlag[] = {0x66, 0xc7, 0x47, 0x6e, 0xff, 0xff};
        const uint8_t tlsOperation[] = {0xba, 0x23, 0, 0, 0, 0x48, 0xc7, 0xc1, 0xff, 0xff, 0xff, 0xff, 0xe8};
        const uint8_t clearSlot[] = {0x0f, 0xb3, 0xc8};
        const uint8_t tlsFlag22000[] = {0xb8, 0xff, 0xff, 0, 0, 0x66, 0x41, 0x89, 0x46, 0x6e};
        const uint8_t tlsOperation22000[] = {0xba, 0x23, 0, 0, 0, 0x48, 0x83, 0xc9, 0xff, 0xe8};
        const uint8_t clearSlot22000[] = {0x8b, 0x43, 0x40, 0x0f, 0xb3, 0x01};
        const auto setProcess = reinterpret_cast<uint64_t>(
            GetProcAddress(reinterpret_cast<HMODULE>(const_cast<uint8_t*>(local)), "NtSetInformationProcess"));
        const auto freeHeap = reinterpret_cast<uint64_t>(
            GetProcAddress(reinterpret_cast<HMODULE>(const_cast<uint8_t*>(local)), "RtlFreeHeap"));
        NativeTls found;
        const auto contains = [](std::span<const uint8_t> code, std::span<const uint8_t> pattern) {
            return std::search(code.begin(), code.end(), pattern.begin(), pattern.end()) != code.end();
        };
        for (size_t i = 0; i < directory.Size / sizeof(*entries); ++i) {
            const auto& entry = entries[i];
            if (entry.EndAddress <= entry.BeginAddress || entry.EndAddress > nt->OptionalHeader.SizeOfImage)
                continue;
            const std::span<const uint8_t> code(local + entry.BeginAddress, entry.EndAddress - entry.BeginAddress);
            const bool initializes =
                (code.size() >= sizeof(initPrefix) && !std::memcmp(code.data(), initPrefix, sizeof(initPrefix)) &&
                 contains(code, tlsFlag) && contains(code, tlsOperation)) ||
                (code.size() >= sizeof(initPrefix22000) &&
                 !std::memcmp(code.data(), initPrefix22000, sizeof(initPrefix22000)) && contains(code, tlsFlag22000) &&
                 contains(code, tlsOperation22000));
            const bool releases = code.size() >= sizeof(releasePrefix) &&
                                  !std::memcmp(code.data(), releasePrefix, sizeof(releasePrefix)) &&
                                  (contains(code, clearSlot) || contains(code, clearSlot22000));
            if (!initializes && !releases)
                continue;
            bool callsExpected = false;
            for (size_t off = 0; off + 5 <= code.size(); ++off)
                if (code[off] == 0xe8) {
                    int32_t displacement{};
                    std::memcpy(&displacement, code.data() + off + 1, sizeof(displacement));
                    const auto destination =
                        static_cast<int64_t>(reinterpret_cast<uint64_t>(code.data() + off + 5)) + displacement;
                    if (destination == static_cast<int64_t>(initializes ? setProcess : freeHeap))
                        callsExpected = true;
                }
            if (!callsExpected)
                continue;
            auto& address = initializes ? found.initialize : found.release;
            if (address)
                die("Ambiguous Windows TLS loader; attachment cancelled");
            std::vector<uint8_t> actual(code.size());
            if (!remote_read(process, remote + entry.BeginAddress, actual.data(), actual.size()) ||
                !std::equal(actual.begin(), actual.end(), code.begin()))
                die("Windows TLS loader code differs in target; attachment cancelled");
            address = remote + entry.BeginAddress;
        }
        if (!found.initialize || !found.release)
            die("Unsupported Windows TLS loader; update STELLAR before retrying");
        return found;
    }

    struct Registration {
        struct Change {
            uint64_t address, before, after;
        };

        HANDLE process;
        bool& published;
        std::vector<Change> changes;
        bool started{};

        Registration(HANDLE target, bool& visible) : process(target), published(visible) {
            changes.reserve(8);
        }

        bool Restore() noexcept {
            bool restored = true;
            for (auto change = changes.rbegin(); change != changes.rend(); ++change) {
                uint64_t current{};
                if (!remote_read(process, change->address, &current, sizeof(current))) {
                    restored = false;
                    continue;
                }
                if (current == change->before)
                    continue;
                if (current != change->after ||
                    !remote_write(process, change->address, &change->before, sizeof(change->before)))
                    restored = false;
            }
            changes.clear();
            return restored;
        }

        ~Registration() {
            if (!started)
                Restore();
        }

        void Write(uint64_t address, uint64_t before, uint64_t after) {
            uint64_t current{};
            if (!remote_read(process, address, &current, sizeof(current)) || current != before)
                die("loader lists changed during registration; restart the game before retrying");
            changes.push_back({address, before, after});
            published = true;
            if (!remote_write(process, address, &after, sizeof(after)))
                die("loader registration write failed; restart the game before retrying");
        }
    };

    uint64_t remote_process_heap(HANDLE process) {
        struct PBI {
            void* reserved;
            void* peb;
            void* r2[2];
            ULONG_PTR unique;
            void* r3;
        };

        PBI pbi{};
        using QueryFn = LONG(NTAPI*)(HANDLE, ULONG, PVOID, ULONG, PULONG);
        QueryFn query = nullptr;
        const auto address = GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQueryInformationProcess");
        std::memcpy(&query, &address, sizeof(query));
        if (!query || query(process, 0, &pbi, sizeof(pbi), nullptr) < 0 || !pbi.peb)
            die("query peb");
        uint64_t heap{};
        if (!remote_read(process, reinterpret_cast<uint64_t>(pbi.peb) + 0x30, &heap, sizeof(heap)))
            die("read heap");
        return heap;
    }

    struct LoaderLayout {
        uint64_t ldr, table;
    };

    LoaderLayout checked_loader_layout(HANDLE process, DWORD pid) {
        const auto unsupported = [] {
            die("Unsupported or changing Windows loader layout; attachment cancelled");
        };
        USHORT machine{}, native{};
        if (!IsWow64Process2(process, &machine, &native) || machine != IMAGE_FILE_MACHINE_UNKNOWN ||
            native != IMAGE_FILE_MACHINE_AMD64)
            unsupported();

        struct PBI {
            void* reserved;
            void* peb;
            void* r2[2];
            ULONG_PTR unique;
            void* r3;
        };

        PBI pbi{};
        const auto ntdll = GetModuleHandleW(L"ntdll.dll");
        using QueryFn = LONG(NTAPI*)(HANDLE, ULONG, PVOID, ULONG, PULONG);
        QueryFn query = nullptr;
        const auto queryAddress = GetProcAddress(ntdll, "NtQueryInformationProcess");
        std::memcpy(&query, &queryAddress, sizeof(query));
        if (!query || query(process, 0, &pbi, sizeof(pbi), nullptr) < 0 || !pbi.peb)
            die("query peb");
        if (pbi.unique != pid)
            unsupported();
        const uint64_t remoteNtdll = remote_module(pid, L"ntdll.dll");
        if (!remoteNtdll)
            unsupported();
        IMAGE_DOS_HEADER remoteDos{};
        if (!remote_read(process, remoteNtdll, &remoteDos, sizeof(remoteDos)) ||
            remoteDos.e_magic != IMAGE_DOS_SIGNATURE || remoteDos.e_lfanew < 0 || remoteDos.e_lfanew > 0x1000)
            unsupported();
        IMAGE_NT_HEADERS64 remoteNt{};
        const auto* localDos = reinterpret_cast<const IMAGE_DOS_HEADER*>(ntdll);
        const auto* localNt =
            reinterpret_cast<const IMAGE_NT_HEADERS64*>(reinterpret_cast<const uint8_t*>(ntdll) + localDos->e_lfanew);
        if (!remote_read(
                process, remoteNtdll + static_cast<uint64_t>(remoteDos.e_lfanew), &remoteNt, sizeof(remoteNt)) ||
            remoteNt.Signature != IMAGE_NT_SIGNATURE || remoteNt.FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
            remoteNt.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
            remoteNt.FileHeader.TimeDateStamp != localNt->FileHeader.TimeDateStamp ||
            remoteNt.OptionalHeader.SizeOfImage != localNt->OptionalHeader.SizeOfImage)
            unsupported();
        const auto ntdllData = [&](uint64_t address, size_t bytes) {
            MEMORY_BASIC_INFORMATION region{};
            if (address < remoteNtdll || address - remoteNtdll > remoteNt.OptionalHeader.SizeOfImage ||
                bytes > remoteNt.OptionalHeader.SizeOfImage - (address - remoteNtdll) ||
                VirtualQueryEx(process, reinterpret_cast<const void*>(address), &region, sizeof(region)) !=
                    sizeof(region) ||
                region.State != MEM_COMMIT || region.Type != MEM_IMAGE ||
                reinterpret_cast<uint64_t>(region.AllocationBase) != remoteNtdll ||
                (region.Protect != PAGE_READWRITE && region.Protect != PAGE_WRITECOPY) ||
                address - reinterpret_cast<uint64_t>(region.BaseAddress) > region.RegionSize ||
                bytes > region.RegionSize - (address - reinterpret_cast<uint64_t>(region.BaseAddress)))
                unsupported();
            const auto* sections = IMAGE_FIRST_SECTION(localNt);
            bool dataSection = false;
            for (WORD i = 0; i < localNt->FileHeader.NumberOfSections; ++i) {
                const auto& section = sections[i];
                const uint64_t rva = address - remoteNtdll;
                if ((section.Characteristics & (IMAGE_SCN_MEM_WRITE | IMAGE_SCN_MEM_EXECUTE)) == IMAGE_SCN_MEM_WRITE &&
                    rva >= section.VirtualAddress && rva - section.VirtualAddress <= section.Misc.VirtualSize &&
                    bytes <= section.Misc.VirtualSize - (rva - section.VirtualAddress))
                    dataSection = true;
            }
            if (!dataSection)
                unsupported();
        };
        const auto checkList = [&](uint64_t head) {
            uint64_t links[2]{}, back{}, forward{};
            if (!remote_read(process, head, links, sizeof(links)) || !links[0] || !links[1] || (links[0] & 7u) ||
                (links[1] & 7u) || !remote_read(process, links[0] + 8, &back, sizeof(back)) ||
                !remote_read(process, links[1], &forward, sizeof(forward)) || back != head || forward != head)
                unsupported();
        };
        uint64_t ldr{};
        if (!remote_read(process, reinterpret_cast<uint64_t>(pbi.peb) + 0x18, &ldr, 8))
            die("read ldr");
        ntdllData(ldr, 0x58);
        uint32_t length{};
        uint8_t initialized{};
        if (!remote_read(process, ldr, &length, sizeof(length)) || length != 0x58 ||
            !remote_read(process, ldr + 4, &initialized, sizeof(initialized)) || !initialized)
            unsupported();
        for (const uint64_t offset : {0x10ull, 0x20ull, 0x30ull})
            checkList(ldr + offset);

        uint64_t first{};
        if (!remote_read(process, ldr + 0x10, &first, 8) || first == ldr + 0x10)
            die("no modules");
        LdrEntry firstEntry{};
        uint64_t imageBase{}, ddag{};
        uint32_t ddagState{};
        if (!remote_read(process, first, &firstEntry, sizeof(firstEntry)) ||
            !remote_read(process, reinterpret_cast<uint64_t>(pbi.peb) + 0x10, &imageBase, sizeof(imageBase)) ||
            reinterpret_cast<uint64_t>(firstEntry.DllBase) != imageBase || !firstEntry.SizeOfImage ||
            !remote_read(process, first + 0x98, &ddag, sizeof(ddag)) || !ddag ||
            !remote_read(process, ddag + 0x38, &ddagState, sizeof(ddagState)) || ddagState != 9)
            unsupported();
        checkList(first + 0x70);
        uint64_t bucket{};
        if (!remote_read(process, first + 0x70, &bucket, 8))
            die("read hash");
        bool found = false;
        for (int i = 0; i < 64; ++i) {
            checkList(bucket);
            if (bucket >= remoteNtdll && bucket - remoteNtdll < remoteNt.OptionalHeader.SizeOfImage &&
                !(bucket & 0xFu)) {
                ntdllData(bucket, sizeof(LIST_ENTRY));
                found = true;
                break;
            }
            if (bucket == first + 0x70)
                break;
            if (!remote_read(process, bucket, &bucket, 8))
                die("walk hash");
        }
        if (!found)
            unsupported();

        const auto hashName = [&](uint64_t unicodeString) {
            UNICODE_STRING name{};
            if (!remote_read(process, unicodeString, &name, sizeof(name)) || !name.Buffer)
                die("name");
            if (!name.Length || (name.Length & 1u) || name.Length > name.MaximumLength || name.Length > 32766)
                unsupported();
            std::wstring text(name.Length / 2, L'\0');
            if (!remote_read(process, reinterpret_cast<uint64_t>(name.Buffer), text.data(), name.Length))
                die("name text");
            UNICODE_STRING local{
                static_cast<USHORT>(text.size() * 2), static_cast<USHORT>(text.size() * 2), text.data()};
            ULONG hash = 0;
            HashFn hashFn = nullptr;
            const auto hashAddress = GetProcAddress(ntdll, "RtlHashUnicodeString");
            std::memcpy(&hashFn, &hashAddress, sizeof(hashFn));
            if (!hashFn || hashFn(&local, TRUE, 0, &hash) < 0)
                die("hash");
            return hash;
        };

        const ULONG firstHash = hashName(first + 0x58);
        ULONG storedHash{};
        if (!remote_read(process, first + 0x108, &storedHash, sizeof(storedHash)) || storedHash != firstHash)
            unsupported();
        const auto firstIndex = firstHash & 31u;
        const uint64_t table = bucket - static_cast<uint64_t>(firstIndex) * 16;
        ntdllData(table, 32 * sizeof(LIST_ENTRY));
        for (uint64_t index = 0; index < 32; ++index)
            checkList(table + index * sizeof(LIST_ENTRY));
        return {ldr, table};
    }

    void
    register_entry(HANDLE process, DWORD pid, uint64_t entry, const std::wstring& path, Registration& registration) {
        const auto layout = checked_loader_layout(process, pid);
        const auto ldr = layout.ldr, table = layout.table;
        const auto ntdll = GetModuleHandleW(L"ntdll.dll");
        const auto baseOffset = path.find_last_of(L'\\') + 1;
        std::wstring baseName = path.substr(baseOffset);
        UNICODE_STRING local{
            static_cast<USHORT>(baseName.size() * 2), static_cast<USHORT>(baseName.size() * 2), baseName.data()};
        ULONG hash = 0;
        HashFn hashFn = nullptr;
        const auto hashAddress = GetProcAddress(ntdll, "RtlHashUnicodeString");
        std::memcpy(&hashFn, &hashAddress, sizeof(hashFn));
        if (!hashFn || hashFn(&local, TRUE, 0, &hash) < 0)
            die("own hash");

        const uint32_t flags = 0x840CC;
        const uint16_t loadCount = 1;
        const uint32_t referenceCount = 1;
        if (!remote_write(process, entry + 0x68, &flags, sizeof(flags)) ||
            !remote_write(process, entry + 0x6C, &loadCount, sizeof(loadCount)) ||
            !remote_write(process, entry + 0x108, &hash, sizeof(hash)) ||
            !remote_write(process, entry + 0x10C, &referenceCount, sizeof(referenceCount)))
            die("loader entry metadata");

        const auto insert = [&](uint64_t head, uint64_t links) {
            uint64_t tail{};
            if (!remote_read(process, head + 8, &tail, 8))
                die("list tail");
            uint64_t next{};
            if (!remote_read(process, tail, &next, sizeof(next)) || next != head)
                die("inconsistent loader list");
            const uint64_t headValue = head;
            if (!remote_write(process, links, &headValue, 8) || !remote_write(process, links + 8, &tail, 8))
                die("list insert");
            registration.Write(tail, head, links);
            registration.Write(head + 8, tail, links);
        };
        insert(ldr + 0x10, entry);
        insert(ldr + 0x20, entry + 0x10);
        insert(ldr + 0x30, entry + 0x20);
        insert(table + static_cast<uint64_t>(hash & 31u) * 16, entry + 0x70);
    }

    void* map(HANDLE process,
              DWORD pid,
              const std::vector<uint8_t>& file,
              const std::wstring& path,
              StubData& data,
              Remote& block,
              std::vector<uint8_t>& relocated) {
        HANDLE localFile = CreateFileW(path.c_str(),
                                       GENERIC_READ,
                                       FILE_SHARE_READ | FILE_SHARE_DELETE,
                                       nullptr,
                                       OPEN_EXISTING,
                                       FILE_ATTRIBUTE_NORMAL,
                                       nullptr);
        HANDLE remoteFile{};
        if (localFile != INVALID_HANDLE_VALUE &&
            DuplicateHandle(GetCurrentProcess(), localFile, process, &remoteFile, 0, FALSE, DUPLICATE_SAME_ACCESS))
            data.fileHandle = reinterpret_cast<uint64_t>(remoteFile);
        if (localFile != INVALID_HANDLE_VALUE)
            CloseHandle(localFile);

        const auto dos = at<IMAGE_DOS_HEADER>(file, 0);
        if (dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew < 0)
            die("dos");
        const auto ntOff = static_cast<uint64_t>(dos.e_lfanew);
        const auto nt = at<IMAGE_NT_HEADERS64>(file, ntOff);
        if (nt.Signature != IMAGE_NT_SIGNATURE || nt.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
            (nt.FileHeader.Characteristics & IMAGE_FILE_DLL) == 0)
            die("headers");
        const auto& opt = nt.OptionalHeader;
        if (opt.SizeOfImage == 0 || opt.SizeOfImage > kMaxImage)
            die("size");
        const uint64_t sectionTable =
            ntOff + sizeof(DWORD) + sizeof(IMAGE_FILE_HEADER) + nt.FileHeader.SizeOfOptionalHeader;
        if (sectionTable + uint64_t{nt.FileHeader.NumberOfSections} * sizeof(IMAGE_SECTION_HEADER) > file.size())
            die("sections");
        if (opt.SizeOfHeaders > file.size())
            die("headers2");

        std::vector<uint8_t> image(opt.SizeOfImage, 0);
        std::memcpy(image.data(), file.data(), opt.SizeOfHeaders);
        std::vector<IMAGE_SECTION_HEADER> sections(nt.FileHeader.NumberOfSections);
        for (unsigned i = 0; i < nt.FileHeader.NumberOfSections; ++i) {
            sections[i] = at<IMAGE_SECTION_HEADER>(file, sectionTable + uint64_t{i} * sizeof(IMAGE_SECTION_HEADER));
        }
        for (const auto& s : sections) {
            if (uint64_t{s.VirtualAddress} + s.SizeOfRawData > opt.SizeOfImage)
                die("section range");
            if (s.SizeOfRawData) {
                if (uint64_t{s.PointerToRawData} + s.SizeOfRawData > file.size())
                    die("section file");
                std::memcpy(image.data() + s.VirtualAddress, file.data() + s.PointerToRawData, s.SizeOfRawData);
            }
        }

        void* base = VirtualAllocEx(process,
                                    reinterpret_cast<void*>(static_cast<uintptr_t>(opt.ImageBase)),
                                    opt.SizeOfImage,
                                    MEM_RESERVE | MEM_COMMIT,
                                    PAGE_READWRITE);
        if (!base)
            base = VirtualAllocEx(process, nullptr, opt.SizeOfImage, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        if (!base) {
            std::printf(
                "VirtualAllocEx size=%llX err=%lu\n", static_cast<unsigned long long>(opt.SizeOfImage), GetLastError());
            die("VirtualAllocEx");
        }
        data.base = base;
        data.entry = reinterpret_cast<uint64_t>(base) + opt.AddressOfEntryPoint;
        {
            for (const auto& s : sections) {
                if (!(s.Characteristics & IMAGE_SCN_MEM_EXECUTE))
                    continue;
                const size_t end = size_t{s.VirtualAddress} + s.Misc.VirtualSize;
                for (size_t i = s.VirtualAddress; i + 14 < end; ++i) {
                    const auto* p = image.data() + i;
                    if (!(p[0] == 0x85 && p[1] == 0xD2 && p[2] == 0x75 && p[4] == 0x39 && p[5] == 0x15 &&
                          p[10] == 0x7F))
                        continue;
                    int32_t disp{};
                    std::memcpy(&disp, p + 6, 4);
                    const int64_t target = static_cast<int64_t>(i) + 10 + disp;
                    if (target <= 0 || static_cast<uint64_t>(target) + 4 > image.size())
                        continue;
                    bool writable = false;
                    for (const auto& q : sections) {
                        if ((q.Characteristics & IMAGE_SCN_MEM_WRITE) &&
                            static_cast<uint64_t>(target) >= q.VirtualAddress &&
                            static_cast<uint64_t>(target) <
                                uint64_t{q.VirtualAddress} + (std::max)(q.Misc.VirtualSize, q.SizeOfRawData))
                            writable = true;
                    }
                    if (!writable)
                        continue;
                    if (*reinterpret_cast<const int32_t*>(image.data() + target) != 0)
                        continue;
                    data.procAttached = reinterpret_cast<uint64_t>(base) + static_cast<uint64_t>(target);
                    std::printf("proc_attached=%llX\n", data.procAttached);
                    break;
                }
            }
        }
        data.imageSize = opt.SizeOfImage;

        const auto dir = [&](unsigned i) {
            return i < opt.NumberOfRvaAndSizes ? opt.DataDirectory[i] : IMAGE_DATA_DIRECTORY{};
        };
        const uint64_t delta = reinterpret_cast<uint64_t>(base) - opt.ImageBase;

        const auto reloc = dir(IMAGE_DIRECTORY_ENTRY_BASERELOC);
        if (reloc.Size) {
            uint64_t cur = reloc.VirtualAddress, end = uint64_t{reloc.VirtualAddress} + reloc.Size;
            if (end > opt.SizeOfImage)
                die("reloc range");
            while (cur < end) {
                auto* b = reinterpret_cast<IMAGE_BASE_RELOCATION*>(image.data() + cur);
                if (b->SizeOfBlock < sizeof(*b) || b->SizeOfBlock > end - cur)
                    die("reloc block");
                const auto count = (b->SizeOfBlock - sizeof(*b)) / 2;
                auto* e = reinterpret_cast<uint16_t*>(reinterpret_cast<uint8_t*>(b) + sizeof(*b));
                for (uint32_t i = 0; i < count; ++i) {
                    if ((e[i] >> 12) == IMAGE_REL_BASED_DIR64) {
                        const uint64_t t = uint64_t{b->VirtualAddress} + (e[i] & 0xFFF);
                        if (t + 8 > opt.SizeOfImage)
                            die("reloc target");
                        *reinterpret_cast<uint64_t*>(image.data() + t) += delta;
                    }
                }
                cur += b->SizeOfBlock;
            }
        }

        const auto imp = dir(IMAGE_DIRECTORY_ENTRY_IMPORT);
        if (imp.Size) {
            uint64_t cur = imp.VirtualAddress, end = uint64_t{imp.VirtualAddress} + imp.Size;
            if (end > opt.SizeOfImage)
                die("imp range");
            while (cur + sizeof(IMAGE_IMPORT_DESCRIPTOR) <= end) {
                auto* d = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(image.data() + cur);
                if (!d->Name && !d->FirstThunk)
                    break;
                const char* dll = reinterpret_cast<const char*>(image.data() + d->Name);
                const HMODULE hMod = LoadLibraryA(dll);
                if (!hMod)
                    die("dependency load");
                const uint64_t lookupRva = d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk;
                auto* l = reinterpret_cast<uint64_t*>(image.data() + lookupRva);
                auto* a = reinterpret_cast<uint64_t*>(image.data() + d->FirstThunk);
                for (size_t i = 0;; ++i) {
                    const uint64_t thunk = l[i];
                    if (!thunk)
                        break;
                    uint64_t resolved{};
                    if (thunk & IMAGE_ORDINAL_FLAG64) {
                        resolved = translate(pid, resolve(dll, MAKEINTRESOURCEA(static_cast<WORD>(thunk & 0xFFFF))));
                    } else {
                        const char* name = reinterpret_cast<const char*>(image.data() + thunk + 2);
                        resolved = translate(pid, resolve(dll, name));
                    }
                    a[i] = resolved;
                }
                cur += sizeof(IMAGE_IMPORT_DESCRIPTOR);
            }
        }

        const auto tlsDir = dir(IMAGE_DIRECTORY_ENTRY_TLS);
        uint64_t aocField = 0;
        if (tlsDir.Size) {
            if (tlsDir.Size < sizeof(IMAGE_TLS_DIRECTORY64) ||
                uint64_t{tlsDir.VirtualAddress} + tlsDir.Size > opt.SizeOfImage)
                die("tls dir");
            auto* tls = reinterpret_cast<IMAGE_TLS_DIRECTORY64*>(image.data() + tlsDir.VirtualAddress);
            data.tlsCallbacks = tls->AddressOfCallBacks;
            const uint64_t rawSize = tls->EndAddressOfRawData - tls->StartAddressOfRawData;
            if (rawSize > opt.SizeOfImage)
                die("tls raw");
            data.tlsStart = tls->StartAddressOfRawData;
            data.tlsSize = rawSize + tls->SizeOfZeroFill;
            data.tlsIndexPtr = tls->AddressOfIndex;
            aocField = reinterpret_cast<uint64_t>(base) + tlsDir.VirtualAddress +
                       offsetof(IMAGE_TLS_DIRECTORY64, AddressOfCallBacks);
            if (data.tlsCallbacks) {
                const uint64_t offset = data.tlsCallbacks - reinterpret_cast<uint64_t>(base);
                if (offset >= opt.SizeOfImage)
                    die("tls callbacks");
                const auto* callbacks = reinterpret_cast<const uint64_t*>(image.data() + offset);
                for (uint64_t i = 0; i < 8; ++i) {
                    if (offset + (i + 1) * 8 > opt.SizeOfImage)
                        die("tls callback range");
                    data.origCallbacks[i] = callbacks[i];
                    if (!callbacks[i])
                        break;
                    if (callbacks[i] < reinterpret_cast<uint64_t>(base) ||
                        callbacks[i] >= reinterpret_cast<uint64_t>(base) + opt.SizeOfImage)
                        die("tls callback");
                    ++data.callbackCount;
                }
                if (data.callbackCount == 8)
                    die("TLS callback list exceeds the supported limit");
            }
        }

        SIZE_T written{};
        if (!WriteProcessMemory(process, base, image.data(), image.size(), &written) || written != image.size())
            die("write");

        for (const auto& s : sections) {
            DWORD prot = PAGE_NOACCESS;
            const bool x = (s.Characteristics & IMAGE_SCN_MEM_EXECUTE) != 0;
            const bool w = (s.Characteristics & IMAGE_SCN_MEM_WRITE) != 0;
            const bool r = (s.Characteristics & IMAGE_SCN_MEM_READ) != 0;
            if (x && w)
                prot = PAGE_EXECUTE_READWRITE;
            else if (x)
                prot = PAGE_EXECUTE_READ;
            else if (w)
                prot = PAGE_READWRITE;
            else if (r)
                prot = PAGE_READONLY;
            DWORD old{};
            VirtualProtectEx(process,
                             reinterpret_cast<uint8_t*>(base) + s.VirtualAddress,
                             s.Misc.VirtualSize ? s.Misc.VirtualSize : 1,
                             prot,
                             &old);
        }
        DWORD oldHeaders{};
        VirtualProtectEx(process, base, opt.SizeOfHeaders, PAGE_READONLY, &oldHeaders);

        const size_t stubSize = static_cast<size_t>(g_mapAttachEnd - g_mapAttach);
        const size_t unmapSize = static_cast<size_t>(g_mapUnmapEnd - g_mapUnmap);
        const size_t dataOff = stubSize;
        const size_t entryOff = (dataOff + sizeof(StubData) + 15) & ~size_t{15};
        const size_t ddagOff = entryOff + sizeof(LdrEntry) + 0x200;
        const size_t unmapStubOff = ddagOff + 0x50;
        const size_t helperSize = static_cast<size_t>(g_mapHelperEnd - g_mapHelper);
        const size_t helperOff = unmapStubOff + unmapSize + 0x20;
        const size_t threadStubOff = helperOff + helperSize + 0x40;
        const size_t threadSize = static_cast<size_t>(g_mapThreadEnd - g_mapThread);
        const size_t cbStubOff = threadStubOff + threadSize + 0x40;
        const size_t cbSize = static_cast<size_t>(g_mapCallbackEnd - g_mapCallback);
        const size_t blockSize = cbStubOff + cbSize + 0x20;
        std::printf("LAYOUT data=%zX entry=%zX ddag=%zX unmap=%zX thread=%zX cb=%zX size=%zX\n",
                    dataOff,
                    entryOff,
                    ddagOff,
                    unmapStubOff,
                    threadStubOff,
                    cbStubOff,
                    blockSize);
        block.p = VirtualAllocEx(process, nullptr, blockSize, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
        if (!block.p)
            die("stub alloc");
        block.size = blockSize;
        data.ensureTls = reinterpret_cast<uint64_t>(block.p) + helperOff;
        data.releaseTls =
            reinterpret_cast<uint64_t>(block.p) + helperOff + static_cast<uint64_t>(g_mapHelperRelease - g_mapHelper);
        std::vector<uint8_t> blob(blockSize, 0xCC);
        std::memcpy(blob.data(), g_mapAttach, stubSize);
        std::memcpy(blob.data() + dataOff, &data, sizeof(data));
        auto* entry = reinterpret_cast<LdrEntry*>(blob.data() + entryOff);
        std::memset(entry, 0, sizeof(*entry));
        entry->DllBase = base;
        entry->SizeOfImage = opt.SizeOfImage;
        entry->Flags = 0x00000006;
        entry->LoadCount = 1;
        const auto threadStubAddress = reinterpret_cast<uint64_t>(block.p) + threadStubOff;
        entry->EntryPoint = reinterpret_cast<void*>(threadStubAddress);
        const auto nameBytes = (path.size() + 1) * sizeof(wchar_t);
        wchar_t* nameDst = reinterpret_cast<wchar_t*>(blob.data() + entryOff + sizeof(LdrEntry));
        std::memcpy(nameDst, path.c_str(), nameBytes);
        entry->FullDllName.Buffer =
            reinterpret_cast<PWSTR>(reinterpret_cast<uintptr_t>(block.p) + entryOff + sizeof(LdrEntry));
        entry->FullDllName.Length = static_cast<USHORT>(path.size() * sizeof(wchar_t));
        entry->FullDllName.MaximumLength = static_cast<USHORT>(nameBytes);
        entry->BaseDllName = entry->FullDllName;
        const auto baseOffset = path.find_last_of(L'\\') + 1;
        entry->BaseDllName.Buffer = nameDst + baseOffset;
        entry->BaseDllName.Length = static_cast<USHORT>((path.size() - baseOffset) * sizeof(wchar_t));

        const auto ddagRemote = reinterpret_cast<uint64_t>(block.p) + ddagOff;
        auto* ddag = reinterpret_cast<uint8_t*>(blob.data() + ddagOff);
        auto* ddagModules = reinterpret_cast<LIST_ENTRY*>(ddag);
        ddagModules->Flink = reinterpret_cast<LIST_ENTRY*>(ddagRemote);
        ddagModules->Blink = ddagModules->Flink;
        *reinterpret_cast<uint32_t*>(ddag + 0x18) = 1;
        *reinterpret_cast<uint32_t*>(ddag + 0x38) = 9;
        auto* nodeLink = reinterpret_cast<LIST_ENTRY*>(reinterpret_cast<uint8_t*>(entry) + 0xA0);
        nodeLink->Flink = reinterpret_cast<LIST_ENTRY*>(ddagRemote);
        nodeLink->Blink = nodeLink->Flink;
        ddagModules->Flink = nodeLink;
        ddagModules->Blink = nodeLink;
        const auto ddagPointer = reinterpret_cast<void*>(ddagRemote);
        std::memcpy(reinterpret_cast<uint8_t*>(entry) + 0x98, &ddagPointer, sizeof(ddagPointer));
        const auto originalBase = reinterpret_cast<void*>(base);
        std::memcpy(reinterpret_cast<uint8_t*>(entry) + 0xF8, &originalBase, sizeof(originalBase));

        data.cbStub = reinterpret_cast<uint64_t>(block.p) + cbStubOff;

        if (!WriteProcessMemory(process, block.p, blob.data(), blob.size(), &written) || written != blob.size())
            die("stub write");
        auto* remoteData = reinterpret_cast<StubData*>(reinterpret_cast<uintptr_t>(block.p) + dataOff);
        (void)remoteData;
        data.entryBlock = reinterpret_cast<uint64_t>(block.p) + entryOff;
        data.unmapStub = reinterpret_cast<uint64_t>(block.p) + unmapStubOff;
        std::memcpy(blob.data() + dataOff, &data, sizeof(data));
        if (!WriteProcessMemory(process,
                                reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(block.p) + dataOff),
                                &data,
                                sizeof(data),
                                &written) ||
            written != sizeof(data))
            die("data patch");
        if (!WriteProcessMemory(process, reinterpret_cast<void*>(data.unmapStub), g_mapUnmap, unmapSize, &written) ||
            written != unmapSize)
            die("unmap stub");
        std::memcpy(blob.data() + helperOff, g_mapHelper, helperSize);
        if (!WriteProcessMemory(process,
                                reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(block.p) + helperOff),
                                blob.data() + helperOff,
                                helperSize,
                                &written) ||
            written != helperSize)
            die("tls helper");
        std::memcpy(blob.data() + threadStubOff, g_mapThread, threadSize);
        const auto immOffset = threadStubOff + static_cast<size_t>(g_mapThreadImm - g_mapThread);
        const uint64_t dataPointer = reinterpret_cast<uint64_t>(block.p) + dataOff;
        std::memcpy(blob.data() + immOffset, &dataPointer, sizeof(dataPointer));
        if (!WriteProcessMemory(process,
                                reinterpret_cast<void*>(threadStubAddress),
                                blob.data() + threadStubOff,
                                threadSize,
                                &written) ||
            written != threadSize)
            die("thread stub");
        const auto cbStubAddress = reinterpret_cast<uint64_t>(block.p) + cbStubOff;
        std::memcpy(blob.data() + cbStubOff, g_mapCallback, cbSize);
        const auto cbImm = cbStubOff + static_cast<size_t>(g_mapCallbackImm - g_mapCallback);
        std::memcpy(blob.data() + cbImm, &dataPointer, sizeof(dataPointer));
        if (!WriteProcessMemory(
                process, reinterpret_cast<void*>(cbStubAddress), blob.data() + cbStubOff, cbSize, &written) ||
            written != cbSize)
            die("callback stub");
        std::vector<uint64_t> cbPairs;
        if (data.callbackCount == 2) {
            for (const auto& s : sections) {
                if (s.Characteristics & IMAGE_SCN_MEM_EXECUTE)
                    continue;
                const size_t start = (s.VirtualAddress + 15) & ~size_t{15};
                const size_t end =
                    std::min<size_t>(size_t{s.VirtualAddress} + s.Misc.VirtualSize, size_t{opt.SizeOfImage}) - 16;
                for (size_t off = start; off <= end; off += 8) {
                    const auto* pair = reinterpret_cast<const uint64_t*>(image.data() + off);
                    if (pair[0] == data.origCallbacks[0] && pair[1] == data.origCallbacks[1]) {
                        cbPairs.push_back(off);
                    }
                }
            }
        }
        const uint64_t replacement[2] = {cbStubAddress, cbStubAddress};
        for (const auto off : cbPairs) {
            const uint64_t address = reinterpret_cast<uint64_t>(base) + off;
            DWORD oldPair{};
            if (VirtualProtectEx(
                    process, reinterpret_cast<void*>(address), sizeof(replacement), PAGE_READWRITE, &oldPair)) {
                WriteProcessMemory(
                    process, reinterpret_cast<void*>(address), replacement, sizeof(replacement), &written);
                DWORD ignored{};
                VirtualProtectEx(process, reinterpret_cast<void*>(address), sizeof(replacement), oldPair, &ignored);
            }
        }
        (void)aocField;
        if (data.tlsCallbacks && data.callbackCount) {
            const uint64_t array[9] = {cbStubAddress};
            const SIZE_T arrayBytes = static_cast<SIZE_T>((data.callbackCount + 1) * sizeof(uint64_t));
            DWORD oldCb{};
            if (VirtualProtectEx(
                    process, reinterpret_cast<void*>(data.tlsCallbacks), arrayBytes, PAGE_READWRITE, &oldCb)) {
                const bool copied =
                    WriteProcessMemory(
                        process, reinterpret_cast<void*>(data.tlsCallbacks), array, arrayBytes, &written) &&
                    written == arrayBytes;
                DWORD ignored{};
                const bool restored =
                    VirtualProtectEx(
                        process, reinterpret_cast<void*>(data.tlsCallbacks), arrayBytes, oldCb, &ignored) != FALSE;
                if (!copied || !restored)
                    die("cannot publish the TLS callback array");
            } else
                die("cannot make the TLS callback array writable");
        }
        {
            MEMORY_BASIC_INFORMATION mi{};
            VirtualQueryEx(
                process, reinterpret_cast<void*>(reinterpret_cast<uint64_t>(base) + 0x28B60), &mi, sizeof(mi));
            std::printf("prot@data=%lX\n", mi.Protect);
            for (const auto& s : sections) {
                VirtualQueryEx(process,
                               reinterpret_cast<void*>(reinterpret_cast<uint64_t>(base) + s.VirtualAddress),
                               &mi,
                               sizeof(mi));
                std::printf("sec %.8s prot=%lX size=%zX vs=%X\n",
                            s.Name,
                            mi.Protect,
                            static_cast<size_t>(mi.RegionSize),
                            s.Misc.VirtualSize);
            }
        }
        FlushInstructionCache(process, block.p, blockSize);
        relocated = std::move(image);
        return base;
    }

    struct ThreadBasic {
        LONG exitStatus;
        ULONG pad;
        void* teb;
        CLIENT_ID clientId;
        ULONG_PTR affinity;
        LONG priority;
    };

    struct RemoteAlloc {
        HANDLE process{};
        uint64_t code{};
        uint64_t request{};
        uint64_t heap{};
        uint64_t function{};
        uint64_t createThread{};
        bool pending{};
        static constexpr uint8_t kThunk[] = {0x48,
                                             0x8B,
                                             0x41,
                                             0x18,
                                             0x4C,
                                             0x8B,
                                             0x41,
                                             0x10,
                                             0x48,
                                             0x8B,
                                             0x51,
                                             0x08,
                                             0x48,
                                             0x83,
                                             0xEC,
                                             0x28,
                                             0x48,
                                             0x89,
                                             0x4C,
                                             0x24,
                                             0x20,
                                             0x48,
                                             0x8B,
                                             0x09,
                                             0xFF,
                                             0xD0,
                                             0x48,
                                             0x8B,
                                             0x4C,
                                             0x24,
                                             0x20,
                                             0x48,
                                             0x89,
                                             0x41,
                                             0x20,
                                             0x48,
                                             0x83,
                                             0xC4,
                                             0x28,
                                             0x33,
                                             0xC0,
                                             0xC3};
        static_assert(sizeof(kThunk) <= 0x40);

        RemoteAlloc(HANDLE target, uint64_t processHeap, uint64_t allocate, uint64_t create)
            : process(target), heap(processHeap), function(allocate), createThread(create) {
            std::printf("allocator heap=%llX fn=%llX\n",
                        static_cast<unsigned long long>(heap),
                        static_cast<unsigned long long>(function));
            code = reinterpret_cast<uint64_t>(
                VirtualAllocEx(process, nullptr, 0x100, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
            if (!code)
                die("allocator");
            request = code + 0x40;
            SIZE_T written{};
            if (!WriteProcessMemory(process, reinterpret_cast<void*>(code), kThunk, sizeof(kThunk), &written) ||
                written != sizeof(kThunk) ||
                !FlushInstructionCache(process, reinterpret_cast<void*>(code), sizeof(kThunk))) {
                VirtualFreeEx(process, reinterpret_cast<void*>(code), 0, MEM_RELEASE);
                code = 0;
                die("allocator write");
            }
        }

        ~RemoteAlloc() {
            if (code && !pending)
                VirtualFreeEx(process, reinterpret_cast<void*>(code), 0, MEM_RELEASE);
        }

        uint64_t alloc(size_t size) {
            if (pending)
                die("TLS allocation is still pending; restart the game before retrying");
            const uint64_t fields[5] = {heap, 0, static_cast<uint64_t>(size), function, 0};
            SIZE_T written{};
            if (!WriteProcessMemory(process, reinterpret_cast<void*>(request), fields, sizeof(fields), &written) ||
                written != sizeof(fields))
                die("allocator request");
            using CreateFn =
                LONG(NTAPI*)(HANDLE*, ACCESS_MASK, PVOID, HANDLE, PVOID, PVOID, ULONG, SIZE_T, SIZE_T, SIZE_T, PVOID);
            const auto create = reinterpret_cast<CreateFn>(createThread);
            HANDLE created{};
            if (!create || create(&created,
                                  THREAD_ALL_ACCESS,
                                  nullptr,
                                  process,
                                  reinterpret_cast<void*>(code),
                                  reinterpret_cast<void*>(request),
                                  0,
                                  0,
                                  0,
                                  0,
                                  nullptr) < 0)
                die("allocator thread");
            Handle thread(created);
            pending = true;
            const DWORD exitCode = completed_thread(thread, 10000, nullptr, "allocate TLS");
            pending = false;
            if (exitCode != 0) {
                std::printf("allocator fail exit=%lu\n", exitCode);
                char detail[160]{};
                sprintf_s(
                    detail, "TLS allocator thread failed (exit=0x%08lX); restart the game before retrying", exitCode);
                die(detail);
            }
            uint64_t result{};
            SIZE_T read{};
            if (!ReadProcessMemory(process, reinterpret_cast<void*>(request + 0x20), &result, sizeof(result), &read) ||
                read != sizeof(result))
                die("cannot read TLS allocation address; restart the game before retrying");
            if (!result)
                die("TLS allocation returned no memory; restart the game before retrying");
            return result;
        }
    };

    void fill_threads(HANDLE process,
                      DWORD pid,
                      uint64_t base,
                      uint64_t tlsStart,
                      uint64_t tlsSize,
                      DWORD slot,
                      const std::vector<uint8_t>& image,
                      DWORD skip,
                      RemoteAlloc& allocator) {
        if (tlsStart < base || tlsStart - base > image.size() || tlsSize > image.size() - (tlsStart - base))
            die("invalid TLS image range; restart the game before retrying");
        using QueryFn = LONG(NTAPI*)(HANDLE, ULONG, PVOID, ULONG, PULONG);
        static const auto query =
            reinterpret_cast<QueryFn>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQueryInformationThread"));
        if (!query)
            die("NtQueryInformationThread");
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        if (snap == INVALID_HANDLE_VALUE)
            die("thread snapshot");
        Handle snapshot{snap};
        THREADENTRY32 te{sizeof(te)};
        unsigned filled = 0;
        if (Thread32First(snap, &te))
            do {
                if (te.th32OwnerProcessID != pid || te.th32ThreadID == skip)
                    continue;
                Handle thread(OpenThread(THREAD_SUSPEND_RESUME | THREAD_QUERY_INFORMATION, FALSE, te.th32ThreadID));
                if (!thread)
                    continue;
                ThreadBasic info{};
                if (query(thread, 0, &info, sizeof(info), nullptr) < 0 || !info.teb)
                    continue;
                uint64_t previousArray{};
                const auto tlsPointer = reinterpret_cast<uint64_t>(info.teb) + 0x58;
                if (!remote_read(process, tlsPointer, &previousArray, sizeof(previousArray)))
                    continue;
                uint32_t capacity{};
                if (previousArray && !remote_read(process, previousArray - 0x10, &capacity, sizeof(capacity)))
                    continue;
                const auto required = static_cast<uint32_t>(slot + 1);
                auto* allocation = reinterpret_cast<uint8_t*>(allocator.alloc(static_cast<size_t>(tlsSize + 8)));
                void* newBase = nullptr;
                uint32_t newCapacity{};
                if (!previousArray || slot >= capacity) {
                    newCapacity = required > capacity ? required : capacity;
                    if (newCapacity < 64)
                        newCapacity = 64;
                    newBase = reinterpret_cast<void*>(allocator.alloc(0x10 + static_cast<size_t>(newCapacity) * 8));
                }
                if (SuspendThread(thread) == 0xFFFFFFFF)
                    continue;

                struct Resume {
                    HANDLE thread;

                    ~Resume() {
                        ResumeThread(thread);
                    }
                } resume{thread};

                bool ok = allocation != nullptr;
                SIZE_T n{};
                if (ok) {
                    ok = WriteProcessMemory(process, allocation, &allocation, sizeof(allocation), &n) &&
                         n == sizeof(allocation);
                }
                auto* dataBlock = allocation + 8;
                if (ok && tlsSize) {
                    const auto* source = image.data() + (tlsStart - base);
                    ok = WriteProcessMemory(process, dataBlock, source, static_cast<SIZE_T>(tlsSize), &n) &&
                         n == tlsSize;
                }
                uint64_t array{};
                if (!remote_read(process, tlsPointer, &array, sizeof(array)))
                    die("cannot recheck thread TLS array; restart the game before retrying");
                capacity = 0;
                if (array && !remote_read(process, array - 0x10, &capacity, sizeof(capacity)))
                    die("cannot recheck thread TLS array size; restart the game before retrying");
                if (!array || slot >= capacity) {
                    if (!newBase)
                        die("thread TLS array changed; restart the game before retrying");
                    const uint64_t maxCapacity = newCapacity;
                    if (!remote_write(
                            process, reinterpret_cast<uint64_t>(newBase), &maxCapacity, sizeof(maxCapacity)) ||
                        !remote_write(
                            process, reinterpret_cast<uint64_t>(newBase) + 8, &maxCapacity, sizeof(maxCapacity)))
                        die("cannot initialize thread TLS array; restart the game before retrying");
                    std::vector<uint64_t> old(newCapacity);
                    if (capacity != 0 && !remote_read(process, array, old.data(), static_cast<size_t>(capacity) * 8))
                        die("cannot copy thread TLS array; restart the game before retrying");
                    const uint64_t slots = reinterpret_cast<uint64_t>(newBase) + 0x10;
                    if (!old.empty() && !remote_write(process, slots, old.data(), old.size() * 8))
                        die("cannot copy thread TLS array; restart the game before retrying");
                    if (!remote_write(process, tlsPointer, &slots, sizeof(slots)))
                        die("cannot publish thread TLS array; restart the game before retrying");
                    array = slots;
                }
                uint64_t address{};
                if (array)
                    address = array + slot * 8;
                SIZE_T written{};
                if (address)
                    ok = ok &&
                         WriteProcessMemory(
                             process, reinterpret_cast<void*>(address), &dataBlock, sizeof(dataBlock), &written) &&
                         written == sizeof(dataBlock);
                if (!ok)
                    die("cannot initialize thread TLS data; restart the game before retrying");
                if (ok)
                    ++filled;
            } while (Thread32Next(snap, &te));
        std::printf("threads filled=%u slot=%lu\n", filled, slot);
    }
}

namespace manual_map {
    static void MapLog(const char* text) {
        wchar_t path[MAX_PATH]{};
        GetTempPathW(MAX_PATH, path);
        wcscat_s(path, L"stellar_mapper.log");
        HANDLE file = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, 0, nullptr);
        if (file == INVALID_HANDLE_VALUE)
            return;
        DWORD written{};
        WriteFile(file, text, static_cast<DWORD>(strlen(text)), &written, nullptr);
        CloseHandle(file);
    }

    Mapping Inject(HANDLE process, DWORD pid, const std::vector<std::uint8_t>& file, const std::wstring& fullPath) {
        checked_loader_layout(process, pid);
        const auto nativeTls = native_tls_functions(process, pid);
        const auto full = std::filesystem::path(fullPath).lexically_normal().wstring();
        StubData data{};
        data.nativeTls = nativeTls.initialize;
        data.nativeTlsRelease = nativeTls.release;
        data.loaderLock = translate(pid, resolve("ntdll.dll", "LdrLockLoaderLock"));
        data.loaderUnlock = translate(pid, resolve("ntdll.dll", "LdrUnlockLoaderLock"));
        if ((full.size() + 1) * sizeof(wchar_t) > sizeof(data.fullName))
            die("path too long");
        std::memcpy(data.fullName, full.c_str(), (full.size() + 1) * sizeof(wchar_t));
        data.ldrAdd = translate(pid, resolve("ntdll.dll", "LdrAddLoadAsDataTable"));
        data.ldrRemove = translate(pid, resolve("ntdll.dll", "LdrRemoveLoadAsDataTable"));
        data.rtlAdd = translate(pid, resolve("ntdll.dll", "RtlAddFunctionTable"));
        data.rtlDelete = translate(pid, resolve("ntdll.dll", "RtlDeleteFunctionTable"));
        data.virtualFree = translate(pid, resolve("kernel32.dll", "VirtualFree"));
        data.exitThread = translate(pid, resolve("kernel32.dll", "ExitThread"));
        data.tlsAlloc = translate(pid, resolve("kernel32.dll", "TlsAlloc"));
        data.tlsSet = translate(pid, resolve("kernel32.dll", "TlsSetValue"));
        data.virtualAlloc = translate(pid, resolve("kernel32.dll", "VirtualAlloc"));
        data.getLastError = translate(pid, resolve("kernel32.dll", "GetLastError"));
        data.tlsGet = translate(pid, resolve("kernel32.dll", "TlsGetValue"));
        data.flsAlloc = translate(pid, resolve("kernel32.dll", "FlsAlloc"));
        data.flsSet = translate(pid, resolve("kernel32.dll", "FlsSetValue"));
        data.flsFree = translate(pid, resolve("kernel32.dll", "FlsFree"));
        data.flsGet = translate(pid, resolve("kernel32.dll", "FlsGetValue"));
        data.rtlHash = translate(pid, resolve("ntdll.dll", "RtlHashUnicodeString"));
        data.getHeap = translate(pid, resolve("kernel32.dll", "GetProcessHeap"));
        data.rtlAlloc = translate(pid, resolve("ntdll.dll", "RtlAllocateHeap"));
        data.rtlFree = translate(pid, resolve("ntdll.dll", "RtlFreeHeap"));

        Remote block{process};
        MappingCleanup cleanup{process, data, block};
        Registration registration(process, cleanup.published);
        std::vector<std::uint8_t> relocated;
        void* base = map(process, pid, file, full, data, block, relocated);

        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(file.data());
        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(file.data() + dos->e_lfanew);
        const auto exception = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
        if (exception.Size != 0) {
            data.pdata = reinterpret_cast<std::uint64_t>(base) + exception.VirtualAddress;
            data.pdataCount = exception.Size / sizeof(RUNTIME_FUNCTION);
        }

        const auto dataOff = static_cast<std::size_t>(g_mapAttachEnd - g_mapAttach);
        auto* remoteData = reinterpret_cast<std::uint8_t*>(block.p) + dataOff;
        SIZE_T written{};
        if (!WriteProcessMemory(process, remoteData, &data, sizeof(data), &written) || written != sizeof(data)) {
            die("write stub data");
        }

        register_entry(process, pid, data.entryBlock, full, registration);

        Handle thread(CreateRemoteThread(
            process, nullptr, 0, reinterpret_cast<LPTHREAD_START_ROUTINE>(block.p), remoteData, 0, nullptr));
        if (!thread) {
            const bool restored = registration.Restore();
            die(restored
                    ? "create mapping thread failed; loader registration rolled back; restart the game before retrying"
                    : "create mapping thread failed; rollback could not be verified; restart the game before retrying");
        }
        registration.started = true;

        const auto waitValue = [&](std::size_t offset, DWORD milliseconds) {
            const auto deadline = GetTickCount64() + milliseconds;
            while (GetTickCount64() < deadline) {
                std::uint64_t value{};
                SIZE_T read{};
                if (!ReadProcessMemory(process, remoteData + offset, &value, sizeof(value), &read) ||
                    read != sizeof(value))
                    die("cannot read mapper progress; restart the game before retrying");
                if (value)
                    return true;
                const DWORD waited = WaitForSingleObject(thread, 10);
                if (waited == WAIT_OBJECT_0) {
                    value = 0;
                    if (!ReadProcessMemory(process, remoteData + offset, &value, sizeof(value), &read) ||
                        read != sizeof(value))
                        die("cannot read mapper progress; restart the game before retrying");
                    return value != 0;
                }
                if (waited != WAIT_TIMEOUT)
                    die("mapper wait failed; restart the game before retrying");
            }
            return false;
        };
        if (!waitValue(offsetof(StubData, ready), 10000))
            die("mapper never became ready; restart the game before retrying");

        std::uint64_t slot{};
        SIZE_T read{};
        if (!ReadProcessMemory(process, remoteData + offsetof(StubData, tlsSlot), &slot, sizeof(slot), &read) ||
            read != sizeof(slot))
            die("cannot read mapper TLS slot; restart the game before retrying");
        if (!data.nativeTls) {
            RemoteAlloc allocator(process,
                                  remote_process_heap(process),
                                  data.rtlAlloc,
                                  translate(pid, resolve("ntdll.dll", "NtCreateThreadEx")));
            fill_threads(process,
                         pid,
                         reinterpret_cast<std::uint64_t>(base),
                         data.tlsStart,
                         data.tlsSize,
                         static_cast<DWORD>(slot),
                         relocated,
                         GetThreadId(thread),
                         allocator);
        }
        const std::uint64_t go = 1;
        if (!WriteProcessMemory(process, remoteData + offsetof(StubData, go), &go, sizeof(go), &read) ||
            read != sizeof(go))
            die("cannot start module initialization; restart the game before retrying");
        if (!waitValue(offsetof(StubData, procStarted), 20000)) {
            DWORD early{};
            GetExitCodeThread(thread, &early);
            if (early != 0) {
                std::uint64_t stage{};
                ReadProcessMemory(process, remoteData + offsetof(StubData, status), &stage, sizeof(stage), &read);
                char detail[160]{};
                sprintf_s(
                    detail,
                    "module initialization did not start (thread=%lu, status=0x%llX); restart the game before retrying",
                    early,
                    static_cast<unsigned long long>(stage));
                die(detail);
            }
        }

        {
            std::uint64_t rtlResult{};
            std::uint64_t status{};
            ReadProcessMemory(
                process, remoteData + offsetof(StubData, debug) + 0x38, &rtlResult, sizeof(rtlResult), &read);
            ReadProcessMemory(process, remoteData + offsetof(StubData, status), &status, sizeof(status), &read);
            char line[160]{};
            sprintf_s(line,
                      "rtlAdd=%s status=%llX pdata=%llX count=%llX\n",
                      rtlResult ? "ok" : "FAIL",
                      static_cast<unsigned long long>(status),
                      static_cast<unsigned long long>(data.pdata),
                      static_cast<unsigned long long>(data.pdataCount));
            MapLog(line);
        }
        const DWORD threadExit = completed_thread(thread, 20000, nullptr, "initialize module");
        std::uint64_t dllResult{};
        if (!ReadProcessMemory(
                process, remoteData + offsetof(StubData, debug) + 0x30, &dllResult, sizeof(dllResult), &read) ||
            read != sizeof(dllResult))
            die("cannot read module initialization result; restart the game before retrying");
        if (threadExit != 0 || dllResult == 0) {
            die("module DllMain rejected the process; restart the game before retrying");
        }

        Mapping result;
        result.base = base;
        result.unmapStub = reinterpret_cast<void*>(data.unmapStub);
        result.data = remoteData;
        block.p = nullptr;
        return result;
    }
}
