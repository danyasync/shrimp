#pragma once
#include <windows.h>
#include <memory>
#include <string>
#include "game_compatibility.h"
#include "launcher_update.h"

namespace launcher {
    inline constexpr float windowWidth = 900.f, windowHeight = 540.f;
    inline constexpr float licenseWidth = 900.f, licenseHeight = 540.f;
    enum class Action {
        None,
        Start,
        Cancel,
        Unload,
        Download,
        ToggleVisuals,
        Reports,
        Close,
        Minimize,
        ResetHwid,
        CheckLicense,
        RetryUpdate
    };
    enum class LicenseState {
        NotActivated,
        Checking,
        Valid,
        Invalid,
        Unavailable
    };

    struct LicenseReply {
        std::uint64_t revision{};
        LicenseState state = LicenseState::NotActivated;
        std::string message;
    };

    struct HwidResetReply {
        std::uint64_t revision{};
        bool success{};
        std::string error;
    };

    struct View {
        bool busy{}, connected{}, enabled{}, cancelling{}, autoClose{};
        std::wstring status;
        std::wstring subscriptionRemaining;
        HwidResetReply hwidReset;
        LicenseReply license;
        updates::Status update;
        game_compat::Report compatibility;
    };

    class Interface {
        struct Impl;
        std::unique_ptr<Impl> impl;

    public:
        Interface();
        ~Interface();
        bool Initialize(HWND window, HINSTANCE instance, std::string& error);
        LRESULT Message(HWND window, UINT message, WPARAM wp, LPARAM lp);
        bool Key(WPARAM key, bool repeat);
        Action Render(const View& view);
        HANDLE FrameEvent() const;
        DWORD FrameWaitTimeout() const;
        bool IsModalOpen() const;
        LRESULT HitTest(POINT clientPoint) const;
        SIZE LogicalSize() const;
        void Log(const std::wstring& text, bool error = false);
        std::string TakeLicenseKey();
    };
}
