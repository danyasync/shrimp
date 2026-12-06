#pragma once
#include <Windows.h>
#include <cstdint>
#include <string>
#include <vector>

namespace manual_map {
    struct Mapping {
        void* base{};
        void* unmapStub{};
        void* data{};
    };

    Mapping Inject(HANDLE process, DWORD pid, const std::vector<std::uint8_t>& file, const std::wstring& fullPath);
}
