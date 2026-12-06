#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace eac_driver {
    struct Module {
        std::uint64_t base;
        std::wstring name;
    };

    bool Ensure(std::string& error);

    void Close();

    bool Read(std::uint32_t pid, std::uint64_t address, void* destination, std::size_t bytes);

    bool Write(std::uint32_t pid, std::uint64_t address, const void* source, std::size_t bytes);

    std::vector<Module> Modules(std::uint32_t pid);

    bool InjectOverlay(std::uint32_t pid, const std::wstring& overlayPath, std::string& error);
}
