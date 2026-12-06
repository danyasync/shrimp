#pragma once
#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <functional>

namespace licensing {
    struct Session {
        std::string token;
        std::uint64_t expires{}, validUntilTicks{}, subscriptionUntilTicks{};
    };

    class Deadline {
        struct Impl;
        std::unique_ptr<Impl> impl;

    public:
        explicit Deadline(std::function<void()> onExpire);
        ~Deadline();
        void Set(std::uint64_t until);
    };

    std::string Device();
    Session Verify(const std::string& key);
    Session Restore();
    Session Refresh(Session session);
    void SaveKey(const std::string& key);
    void ForgetKey();
    void Reset(const Session& session);
    std::string Message(const std::string& code);
    bool Rejected(const std::string& code);

    class Guard {
        struct Impl;
        std::unique_ptr<Impl> impl;

    public:
        explicit Guard(const std::string& token, bool closeHostOnExpiry = false);
        ~Guard();
        bool Valid() const;
        std::uint32_t RefreshThreadId() const;
        void StopRefresh();
    };
}
