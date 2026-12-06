#pragma once
#include <Windows.h>
#include <winternl.h>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

namespace remote_modules {
    struct Entry {
        std::uint64_t base{};
        std::uint32_t size{};
        std::wstring name;
        std::wstring path;
    };

    struct LdrEntry {
        LIST_ENTRY InLoadOrderLinks;
        LIST_ENTRY InMemoryOrderLinks;
        LIST_ENTRY InInitializationOrderLinks;
        void* DllBase;
        void* EntryPoint;
        ULONG SizeOfImage;
        UNICODE_STRING FullDllName;
        UNICODE_STRING BaseDllName;
    };

    struct PebLdrData {
        ULONG Length;
        UCHAR Initialized;
        UCHAR padding[3];
        void* SsHandle;
        LIST_ENTRY InLoadOrderModuleList;
        LIST_ENTRY InMemoryOrderModuleList;
        LIST_ENTRY InInitializationOrderModuleList;
    };

    static_assert(sizeof(LdrEntry) == 0x68 && offsetof(LdrEntry, DllBase) == 0x30 &&
                  offsetof(LdrEntry, FullDllName) == 0x48 && offsetof(LdrEntry, BaseDllName) == 0x58);
    static_assert(offsetof(PEB, Ldr) == 0x18 && offsetof(PebLdrData, InMemoryOrderModuleList) == 0x20);

    inline bool Read(HANDLE process, std::uint64_t address, void* destination, std::size_t bytes) {
        SIZE_T actual{};
        return ReadProcessMemory(process, reinterpret_cast<const void*>(address), destination, bytes, &actual) &&
               actual == bytes;
    }

    inline std::wstring ReadName(HANDLE process, const UNICODE_STRING& value) {
        if (!value.Buffer || !value.Length || (value.Length & 1u) || value.Length > value.MaximumLength ||
            value.Length > 32766)
            return {};
        std::wstring text(value.Length / 2, L'\0');
        if (!Read(process, reinterpret_cast<std::uint64_t>(value.Buffer), text.data(), value.Length))
            return {};
        return text;
    }

    inline std::vector<Entry> Enumerate(HANDLE process) {
        using QueryFn = LONG(NTAPI*)(HANDLE, ULONG, PVOID, ULONG, PULONG);
        const auto address = GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQueryInformationProcess");
        QueryFn query = nullptr;
        std::memcpy(&query, &address, sizeof(query));
        if (!query)
            throw std::runtime_error("NtQueryInformationProcess is unavailable");
        PROCESS_BASIC_INFORMATION info{};
        if (query(process, 0, &info, sizeof(info), nullptr) < 0 || !info.PebBaseAddress)
            throw std::runtime_error("cannot query the target PEB");
        std::uint64_t ldr{};
        if (!Read(process,
                  reinterpret_cast<std::uint64_t>(info.PebBaseAddress) + offsetof(PEB, Ldr),
                  &ldr,
                  sizeof(ldr)) ||
            !ldr)
            throw std::runtime_error("cannot read the target loader");
        PebLdrData list{};
        if (!Read(process, ldr, &list, sizeof(list)) || !list.Length || !list.Initialized)
            throw std::runtime_error("the target loader is not initialized");
        const std::uint64_t head = ldr + offsetof(PebLdrData, InMemoryOrderModuleList);
        std::uint64_t link{};
        if (!Read(process, head, &link, sizeof(link)))
            throw std::runtime_error("cannot read the target module list");
        std::vector<Entry> result;
        result.reserve(256);
        while (link && link != head) {
            if (result.size() >= 4096)
                break;
            LdrEntry entry{};
            if (!Read(process, link - offsetof(LdrEntry, InMemoryOrderLinks), &entry, sizeof(entry)))
                break;
            if (entry.DllBase && entry.SizeOfImage) {
                Entry module;
                module.base = reinterpret_cast<std::uint64_t>(entry.DllBase);
                module.size = entry.SizeOfImage;
                module.name = ReadName(process, entry.BaseDllName);
                module.path = ReadName(process, entry.FullDllName);
                if (!module.name.empty())
                    result.push_back(std::move(module));
            }
            link = reinterpret_cast<std::uint64_t>(entry.InMemoryOrderLinks.Flink);
        }
        if (result.empty())
            throw std::runtime_error("the target PEB has no readable modules");
        return result;
    }
}
