#pragma once
#include <cstdint>
#include <functional>
#include <stdexcept>

namespace launch {
    enum class Stage {
        Validate,
        StopGame,
        StopSteam,
        WaitGame,
        WaitClient,
        WaitReady,
        Attach
    };

    struct Cancelled : std::runtime_error {
        Cancelled() : std::runtime_error("Operation cancelled") {}
    };

    struct Limits {
        std::uint64_t shutdownMs = 60000;
        std::uint64_t gameMs = 600000;
        std::uint64_t clientMs = 120000;
        std::uint64_t readyMs = 180000;
        std::uint64_t minimumStartupMs = 15000;
        std::uint64_t settleMs = 5000;
        unsigned pollMs = 250;
    };

    struct Readiness {
        std::uintptr_t window{};
        std::uint64_t modules{};
        bool responsive{};
        bool operator==(const Readiness&) const = default;

        explicit operator bool() const {
            return window && modules && responsive;
        }
    };

    struct Actions {
        std::function<void()> validate, prepareGame;
        std::function<bool()> gameRunning, steamRunning, cancelled;
        std::function<void()> shutdownGame, shutdownSteam, startSteamAndGame;
        std::function<std::uint32_t()> findGame;
        std::function<void(std::uint32_t)> clientDetected;
        std::function<bool(std::uint32_t)> clientReady;
        std::function<Readiness(std::uint32_t)> runtimeReady;
        std::function<void(std::uint32_t)> attach;
        std::function<void(Stage)> progress;
        std::function<std::uint64_t()> now;
        std::function<void(unsigned)> pause;
    };

    inline void CheckCancel(const Actions& actions) {
        if (actions.cancelled())
            throw Cancelled();
    }

    template <class Predicate>
    void Wait(const Actions& actions, const Limits& limits, std::uint64_t timeout, Predicate ready, const char* error) {
        const auto start = actions.now();
        for (;;) {
            CheckCancel(actions);
            if (ready())
                return;
            if (actions.now() - start >= timeout)
                throw std::runtime_error(error);
            actions.pause(limits.pollMs);
        }
    }

    inline void Run(const Actions& actions, const Limits& limits = {}) {
        CheckCancel(actions);
        actions.progress(Stage::Validate);
        actions.validate();
        CheckCancel(actions);
        if (actions.gameRunning()) {
            actions.progress(Stage::StopGame);
            CheckCancel(actions);
            actions.shutdownGame();
            Wait(
                actions,
                limits,
                limits.shutdownMs,
                [&] {
                    return !actions.gameRunning();
                },
                "ROB RUN did not exit within 60 seconds. Close it and retry. Module not loaded.");
        }
        if (actions.steamRunning()) {
            CheckCancel(actions);
            actions.progress(Stage::StopSteam);
            actions.shutdownSteam();
            Wait(
                actions,
                limits,
                limits.shutdownMs,
                [&] {
                    return !actions.steamRunning();
                },
                "Steam did not exit within 60 seconds. Close its dialogs or running game, then retry.");
        }
        CheckCancel(actions);
        if (actions.gameRunning() || actions.steamRunning())
            throw std::runtime_error("Steam / ROB RUN reappeared before restart. Retry. Module not loaded.");
        if (actions.prepareGame) {
            CheckCancel(actions);
            actions.prepareGame();
        }
        actions.progress(Stage::WaitGame);
        CheckCancel(actions);
        actions.startSteamAndGame();
        std::uint32_t pid{};
        Wait(
            actions,
            limits,
            limits.gameMs,
            [&] {
                pid = actions.findGame();
                return pid != 0;
            },
            "ROB RUN did not start within 10 minutes. Check Steam sign-in, updates and messages, then retry.");
        const auto gameFoundAt = actions.now();
        if (actions.clientDetected)
            actions.clientDetected(pid);
        CheckCancel(actions);
        actions.progress(Stage::WaitClient);
        Wait(
            actions,
            limits,
            limits.clientMs,
            [&] {
                return actions.clientReady(pid);
            },
            "GameAssembly.dll was not available within 2 minutes. Check game startup and retry.");
        actions.progress(Stage::WaitReady);
        bool settling = false;
        std::uint64_t readySince{};
        Readiness previous{};
        Wait(
            actions,
            limits,
            limits.readyMs,
            [&] {
                const auto sample = actions.runtimeReady(pid);
                if (!sample || !actions.clientReady(pid)) {
                    settling = false;
                    return false;
                }
                if (!settling || sample != previous) {
                    readySince = actions.now();
                    settling = true;
                    previous = sample;
                }
                return actions.now() - gameFoundAt >= limits.minimumStartupMs &&
                       actions.now() - readySince >= limits.settleMs;
            },
            "ROB RUN window and modules did not stabilize within 3 minutes. Wait for loading to finish and retry. Module not loaded.");
        CheckCancel(actions);
        actions.progress(Stage::Attach);
        CheckCancel(actions);
        actions.attach(pid);
    }
}
