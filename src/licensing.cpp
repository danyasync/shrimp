#include "licensing.h"
#include "service_http.h"
#include "license_key.h"
#include <wincred.h>
#include <condition_variable>
#include <mutex>
#include <thread>

namespace licensing {
    namespace {
        constexpr wchar_t credential[] = L"ROBRUN_XT/license/robrun-xt.trinketshop.net";

        Session Decode(const service::Response& response, std::uint64_t requestStarted, std::string token = {}) {
            const auto f = service::Fields(response);
            if (f.at("code") != "valid")
                throw service::Error("invalid_response");
            if (f.contains("token"))
                token = f.at("token");
            if (!service::IsHex(token))
                throw service::Error("invalid_response");
            const auto server = service::Number(f, "server_time"), expires = service::Number(f, "expires"),
                       until = service::Number(f, "session_expires");
            const auto serverMs = service::Number(f, "server_time_ms");
            if (until <= server || until > expires || until - server > 900 || expires > 9999999999ULL ||
                serverMs < server * 1000 || serverMs >= until * 1000)
                throw service::Error("invalid_response");
            return {std::move(token),
                    expires,
                    requestStarted + until * 1000 - serverMs,
                    requestStarted + expires * 1000 - serverMs};
        }
    }

    std::string Device() {
        wchar_t value[256]{};
        DWORD bytes = sizeof(value);
        if (RegGetValueW(HKEY_LOCAL_MACHINE,
                         L"SOFTWARE\\Microsoft\\Cryptography",
                         L"MachineGuid",
                         RRF_RT_REG_SZ | RRF_SUBKEY_WOW6464KEY,
                         nullptr,
                         value,
                         &bytes) != ERROR_SUCCESS ||
            bytes < 4)
            throw service::Error("device_unavailable");
        std::string text = "STELLAR/device/v1:";
        for (const wchar_t c : std::wstring(value)) {
            if (c > 127)
                throw service::Error("device_unavailable");
            text += char(c);
        }
        return service::Hash(text);
    }

    Session Verify(const std::string& key) {
        const auto canonical = NormalizeKey(key);
        const auto started = GetTickCount64();
        return Decode(service::Request(L"POST", L"/v1/activate", {}, Device(), "key=" + canonical), started);
    }

    Session Refresh(Session s) {
        const auto started = GetTickCount64();
        return Decode(service::Request(L"POST", L"/v1/session", s.token, Device()), started, s.token);
    }

    Session Restore() {
        PCREDENTIALW saved{};
        if (!CredReadW(credential, CRED_TYPE_GENERIC, 0, &saved)) {
            if (GetLastError() == ERROR_NOT_FOUND)
                return {};
            throw service::Error("credential_unavailable");
        }

        struct Free {
            PCREDENTIALW p;

            ~Free() {
                SecureZeroMemory(p->CredentialBlob, p->CredentialBlobSize);
                CredFree(p);
            }
        } free{saved};

        if (saved->CredentialBlobSize != 72 && saved->CredentialBlobSize != 19)
            throw service::Error("invalid_key");
        std::string key(reinterpret_cast<char*>(saved->CredentialBlob), saved->CredentialBlobSize);

        struct Wipe {
            std::string& s;

            ~Wipe() {
                SecureZeroMemory(s.data(), s.size());
            }
        } wipe{key};

        return Verify(key);
    }

    void SaveKey(const std::string& key) {
        auto canonical = NormalizeKey(key);

        struct Wipe {
            std::string& s;

            ~Wipe() {
                SecureZeroMemory(s.data(), s.size());
            }
        } wipe{canonical};

        CREDENTIALW c{};
        c.Type = CRED_TYPE_GENERIC;
        c.TargetName = const_cast<wchar_t*>(credential);
        c.CredentialBlobSize = DWORD(canonical.size());
        c.CredentialBlob = reinterpret_cast<LPBYTE>(canonical.data());
        c.Persist = CRED_PERSIST_LOCAL_MACHINE;
        if (!CredWriteW(&c, 0))
            throw service::Error("credential_unavailable");
    }

    void ForgetKey() {
        if (!CredDeleteW(credential, CRED_TYPE_GENERIC, 0) && GetLastError() != ERROR_NOT_FOUND)
            throw service::Error("credential_unavailable");
    }

    void Reset(const Session& s) {
        const auto f = service::Fields(service::Request(L"POST", L"/v1/reset", s.token, Device()));
        if (f.at("code") != "reset")
            throw service::Error("invalid_response");
        ForgetKey();
    }

    bool Rejected(const std::string& code) {
        return code == "invalid_key" || code == "expired" || code == "revoked" || code == "device_mismatch" ||
               code == "license_required";
    }

    std::string Message(const std::string& code) {
        if (code == "invalid_key")
            return "This license key is invalid. Check it and try again.";
        if (code == "expired")
            return "Your subscription has expired. Enter a new key to continue.";
        if (code == "revoked")
            return "This license has been revoked. Contact support.";
        if (code == "device_mismatch")
            return "This key is linked to another PC. Contact support to reset it.";
        if (code == "license_required")
            return "Your session is no longer valid. Verify your key again.";
        if (code == "reset_cooldown")
            return "A device reset is available once every 30 days. Please try later.";
        if (code == "device_unavailable")
            return "Unable to verify this device. Please contact support.";
        if (code == "credential_unavailable")
            return "Windows could not save or read your activation. Please try again.";
        if (code == "rate_limited")
            return "Too many requests. Please wait a minute and retry.";
        if (code == "release_unavailable")
            return "This release is not available yet. Please try again later.";
        return "License service is unavailable. Check your connection and try again.";
    }

    struct Deadline::Impl {
        std::mutex mutex;
        std::condition_variable_any wake;
        std::uint64_t until{};
        std::jthread worker;

        explicit Impl(std::function<void()> callback)
            : worker([this, callback = std::move(callback)](std::stop_token stop) {
                  std::unique_lock lock(mutex);
                  while (!stop.stop_requested()) {
                      const auto ticks = GetTickCount64();
                      if (until && ticks >= until) {
                          lock.unlock();
                          callback();
                          return;
                      }
                      const auto delay = until ? std::min<std::uint64_t>(100, until - ticks) : 100;
                      wake.wait_for(lock, stop, std::chrono::milliseconds(delay), [] {
                          return false;
                      });
                  }
              }) {}

        ~Impl() {
            worker.request_stop();
            wake.notify_all();
        }
    };

    Deadline::Deadline(std::function<void()> callback) : impl(std::make_unique<Impl>(std::move(callback))) {}

    Deadline::~Deadline() = default;

    void Deadline::Set(std::uint64_t until) {
        std::lock_guard lock(impl->mutex);
        impl->until = until;
        impl->wake.notify_all();
    }

    struct Guard::Impl {
        std::atomic<bool> valid{false};
        std::atomic<std::uint64_t> until{}, subscriptionUntil{};
        bool closeHost{};
        std::unique_ptr<Deadline> expiry;
        std::mutex mutex;
        std::atomic<bool> stopped{};
        std::atomic<std::uint32_t> refreshThread{};
        Session current;
        PTP_TIMER timer{};

        void Schedule(DWORD seconds) {
            const LONGLONG relative = -static_cast<LONGLONG>(seconds) * 10000000LL;
            ULARGE_INTEGER due{};
            due.QuadPart = static_cast<ULONGLONG>(relative);
            FILETIME time{due.LowPart, due.HighPart};
            std::lock_guard lock(mutex);
            if (!stopped.load())
                SetThreadpoolTimer(timer, &time, 0, 0);
        }

        void Stop() {
            std::lock_guard lock(mutex);
            stopped = true;
            if (timer)
                SetThreadpoolTimer(timer, nullptr, 0, 0);
        }

        void Renew() {
            if (stopped.load())
                return;
            refreshThread = GetCurrentThreadId();
            DWORD delay = 60;
            try {
                current = Refresh(current);
                until = current.validUntilTicks;
                subscriptionUntil = current.subscriptionUntilTicks;
                if (expiry)
                    expiry->Set(current.subscriptionUntilTicks);
            } catch (const service::Error& e) {
                if (closeHost && e.code == "expired")
                    TerminateProcess(GetCurrentProcess(), ERROR_ACCOUNT_EXPIRED);
                if (Rejected(e.code))
                    valid = false;
                delay = 15;
            } catch (...) {
                valid = false;
            }
            if (GetTickCount64() >= current.validUntilTicks)
                valid = false;
            if (valid.load())
                Schedule(delay);
            refreshThread = 0;
        }

        explicit Impl(const std::string& token, bool closeOnExpiry) : closeHost(closeOnExpiry) {
            current = Refresh({token});
            valid = true;
            until = current.validUntilTicks;
            subscriptionUntil = current.subscriptionUntilTicks;
            if (closeHost) {
                expiry = std::make_unique<Deadline>([] {
                    TerminateProcess(GetCurrentProcess(), ERROR_ACCOUNT_EXPIRED);
                });
                expiry->Set(current.subscriptionUntilTicks);
            }
            timer = CreateThreadpoolTimer(
                [](PTP_CALLBACK_INSTANCE, void* context, PTP_TIMER) {
                    static_cast<Impl*>(context)->Renew();
                },
                this,
                nullptr);
            if (!timer)
                throw std::runtime_error("Cannot schedule license refresh");
            Schedule(60);
        }

        ~Impl() {
            Stop();
            if (timer) {
                WaitForThreadpoolTimerCallbacks(timer, TRUE);
                CloseThreadpoolTimer(timer);
            }
        }
    };

    Guard::Guard(const std::string& token, bool closeHostOnExpiry)
        : impl(std::make_unique<Impl>(token, closeHostOnExpiry)) {}

    Guard::~Guard() = default;

    std::uint32_t Guard::RefreshThreadId() const {
        return impl->refreshThread.load();
    }

    void Guard::StopRefresh() {
        impl->Stop();
    }

    bool Guard::Valid() const {
        const auto now = GetTickCount64();
        if (impl->closeHost && now >= impl->subscriptionUntil.load())
            TerminateProcess(GetCurrentProcess(), ERROR_ACCOUNT_EXPIRED);
        return impl->valid.load() && now < impl->until.load();
    }
}
