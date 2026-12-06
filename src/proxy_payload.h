#pragma once
#include <cstdint>
#include <filesystem>
#include <vector>

class Operation;

namespace proxy_payload {
    std::filesystem::path PayloadDirectory();
    void Prepare(const std::vector<std::uint8_t>& overlay);
    void Install(std::uint32_t pid, ::Operation* operation);
}
