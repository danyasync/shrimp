#pragma once
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>

namespace game_compat {
    enum class State {
        Checking,
        Active,
        Updating,
        Unavailable
    };

    struct Report {
        State state = State::Checking;
        std::uint64_t installedBuild{}, targetBuild{};
        std::string detail = "Reading local Steam installation metadata...";
    };

    struct Profile {
        std::uint64_t build{};
        std::wstring clientSha256;
    };

    Profile SupportedProfile();
    std::filesystem::path SteamRoot();
    std::filesystem::path ClientDirectory();

    class Inspector {
        std::filesystem::path cachedClient;
        std::filesystem::file_time_type cachedTime{};
        std::uintmax_t cachedSize{};
        std::wstring cachedHash;

    public:
        Report Inspect(const std::filesystem::path& steamRoot, const Profile& profile);
    };

    class Monitor {
        struct Impl;
        std::unique_ptr<Impl> impl;

    public:
        Monitor();
        ~Monitor();
        Report Read() const;
    };
}
