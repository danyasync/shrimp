#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <utility>

namespace robrun::hidden_names {
    struct Position {
        float x{}, y{}, z{};
    };

    struct Entry {
        std::int64_t publicId = -1, entityId = -1, locker = -1;
        std::string name;
        bool ally{};
        Position position;
        std::uint64_t observed{};
    };

    class Tracker {
        std::map<std::int64_t, Entry> entering, hidden;

    public:
        void Reset() {
            entering.clear();
            hidden.clear();
        }

        void Observe(Entry entry) {
            if (entry.publicId < 0 || entry.entityId < 0 || entry.locker < 0 || entry.name.empty())
                return;
            if (entering.size() < 1024 || entering.contains(entry.publicId))
                entering.insert_or_assign(entry.publicId, std::move(entry));
        }

        void Prune(std::uint64_t now) {
            for (auto at = entering.begin(); at != entering.end();)
                if (now < at->second.observed || now - at->second.observed > 1000)
                    at = entering.erase(at);
                else
                    ++at;
        }

        bool Start(std::int64_t locker, Position point, std::uint64_t now) {
            for (auto at = hidden.begin(); at != hidden.end();)
                if (at->second.locker == locker)
                    at = hidden.erase(at);
                else
                    ++at;
            Prune(now);
            const Entry* match{};
            for (const auto& [id, item] : entering) {
                static_cast<void>(id);
                if (item.locker != locker)
                    continue;
                if (match)
                    return false;
                match = &item;
            }
            if (!match)
                return false;
            Entry entry = *match;
            entry.position = point;
            entry.observed = now;
            hidden.insert_or_assign(entry.publicId, std::move(entry));
            return true;
        }

        void Stop(std::int64_t locker) {
            for (auto* collection : {&entering, &hidden})
                for (auto at = collection->begin(); at != collection->end();)
                    if (at->second.locker == locker)
                        at = collection->erase(at);
                    else
                        ++at;
        }

        void Forget(std::int64_t id) {
            entering.erase(id);
            hidden.erase(id);
        }

        bool Retains(std::int64_t id) const {
            return entering.contains(id) || hidden.contains(id);
        }

        bool Hidden(std::int64_t id) const {
            return hidden.contains(id);
        }

        const auto& Entries() const {
            return hidden;
        }
    };
}
