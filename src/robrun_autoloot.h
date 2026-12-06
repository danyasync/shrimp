#pragma once
#include <cstdint>
#include <set>
#include <span>
#include <string_view>

namespace robrun::autoloot {
    inline bool Supported(std::string_view type) {
        return type == "Loot" || type == "VehicleLoot" || type == "StorageBox" || type == "PlotContainer" ||
               type == "Trunk" || type == "PlotLoot";
    }

    struct Snapshot {
        std::uintptr_t dialog{}, inventory{};
        std::uint64_t source{}, destination{};
        bool operator==(const Snapshot&) const = default;
    };

    class PickupSession {
        std::uintptr_t dialog{}, inventory{};
        std::int64_t entity = -1;
        std::set<int> submittedSlots;
        bool finished{};

    public:
        void Reset() {
            *this = {};
        }

        bool Open(std::uintptr_t current, std::uintptr_t source, std::int64_t id) {
            if (dialog == current && inventory == source && entity == id)
                return false;
            Reset();
            dialog = current;
            inventory = source;
            entity = id;
            return true;
        }

        bool Handled(int slot) const {
            return submittedSlots.contains(slot);
        }

        bool Submitted() const {
            return !submittedSlots.empty();
        }

        void Submit(std::span<const int> slots) {
            submittedSlots.insert(slots.begin(), slots.end());
        }

        void Finish() {
            finished = true;
        }

        void ManualInput() {
            if (Submitted())
                Finish();
        }

        bool Finished() const {
            return finished;
        }
    };

    class TransferGate {
        Snapshot previous{};
        unsigned attempts{};
        std::uint64_t retryAt{};
        bool observed{};

    public:
        void Reset() {
            *this = {};
        }

        bool Ready(const Snapshot& snapshot, std::uint64_t now) {
            if (!observed || snapshot != previous) {
                previous = snapshot;
                observed = true;
                attempts = 0;
                retryAt = 0;
            }
            return attempts < 3 && now >= retryAt;
        }

        void Submitted(std::uint64_t now) {
            ++attempts;
            retryAt = now + 1500;
        }

        void Rejected(std::uint64_t now) {
            Submitted(now);
        }
    };

    inline void Mix(std::uint64_t& hash, std::uint64_t value) {
        hash ^= value + 0x9e3779b97f4a7c15ULL + (hash << 6) + (hash >> 2);
    }
}
