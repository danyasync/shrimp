#pragma once
#include <windows.h>
#include <memory>
#include <string>

namespace updates {
    enum class State {
        Checking,
        Downloading,
        Starting,
        Current,
        Failed
    };

    struct Status {
        State state = State::Checking;
        float progress{};
        std::string message = "Checking for updates...";
    };

    class Manager {
        struct Impl;
        std::unique_ptr<Impl> impl;

    public:
        explicit Manager(std::string version);
        ~Manager();
        void Start();
        bool Poll();
        Status Read() const;
    };

    class Handoff {
        HANDLE parent{}, ready{};

    public:
        Handoff();
        ~Handoff();

        bool Child() const {
            return parent != nullptr;
        }

        void WindowReady();
    };

    bool RequireAdministrator(HWND owner);
    void
    StartupDiagnostic(const char* version, const char* phase, const char* detail = "", DWORD windowsError = 0) noexcept;
}
