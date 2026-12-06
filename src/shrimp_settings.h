#pragma once
#include "robrun_scene.h"
#include <charconv>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <type_traits>

namespace shrimp {
    class SettingsStore {
        struct Archive {
            bool reading{}, strict{}, valid = true;
            size_t recognized{};
            std::map<std::string, std::string> values;
            std::ostringstream output;

            void Field(const std::string& key, bool& value) {
                if (!reading) {
                    output << key << '=' << (value ? 1 : 0) << '\n';
                    return;
                }
                const auto it = values.find(key);
                if (it == values.end())
                    return;
                ++recognized;
                if (it->second == "0" || it->second == "1")
                    value = it->second == "1";
                else if (strict)
                    valid = false;
            }

            void Field(const std::string& key, int& value, int low, int high) {
                if (!reading) {
                    output << key << '=' << value << '\n';
                    return;
                }
                const auto it = values.find(key);
                if (it == values.end())
                    return;
                ++recognized;
                int next{};
                const auto& text = it->second;
                const auto parsed = std::from_chars(text.data(), text.data() + text.size(), next);
                if (parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size() &&
                    (!strict || (next >= low && next <= high)))
                    value = std::clamp(next, low, high);
                else if (strict)
                    valid = false;
            }

            void Field(const std::string& key, float& value, float low, float high) {
                if (!reading) {
                    output.precision(9);
                    output << key << '=' << value << '\n';
                    return;
                }
                const auto it = values.find(key);
                if (it == values.end())
                    return;
                ++recognized;
                float next{};
                const auto& text = it->second;
                const auto parsed = std::from_chars(text.data(), text.data() + text.size(), next);
                if (parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size() && std::isfinite(next) &&
                    (!strict || (next >= low && next <= high)))
                    value = std::clamp(next, low, high);
                else if (strict)
                    valid = false;
            }

            void Color(const std::string& key, float* value) {
                for (int i = 0; i < 4; ++i)
                    Field(key + "." + std::to_string(i), value[i], 0.f, 1.f);
            }

            void Player(const std::string& key, robrun::PlayerStyle& value) {
                Field(key + ".enabled", value.active);
                Field(key + ".chams", value.chams);
                Field(key + ".through_walls", value.throughWalls);
                Field(key + ".box", value.boxes);
                Field(key + ".box_style", value.boxStyle, 1, 2);
                Field(key + ".distance", value.distances);
                Field(key + ".name", value.names);
                Field(key + ".weapon", value.weapons);
                Field(key + ".health", value.health);
                Field(key + ".health_bar", value.healthBars);
                Field(key + ".health_fill", value.healthFill);
                Field(key + ".range", value.distance, 5.f, 600.f);
                Field(key + ".skeleton", value.skeleton);
                Color(key + ".skeleton_color", value.skeletonColor);
                Field(key + ".cargo_armor", value.cargoArmor);
                Field(key + ".locker_names", value.lockerNames);
                Field(key + ".visibility_colors", value.visibilityColors);
                Color(key + ".visible_color", value.visibleColor);
                Color(key + ".hidden_color", value.hiddenColor);
                Field(key + ".carried_value", value.playerValue);
                Color(key + ".carried_value_color", value.playerValueColor);
                Field(key + ".carried_value_size", value.playerValueSize, 10.f, 28.f);
                Color(key + ".chams_color", value.color);
                Color(key + ".box_color", value.boxColor);
                Color(key + ".text_color", value.textColor);
                Color(key + ".health_color", value.healthColor);
                Field(key + ".text_size", value.textSize, 10.f, 28.f);
            }

            void Loot(const std::string& key, robrun::LootSettings& value) {
                Field(key + ".enabled", value.enabled);
                Field(key + ".name", value.names);
                Field(key + ".type", value.types);
                Field(key + ".rarity", value.rarity);
                Field(key + ".value", value.values);
                Field(key + ".state", value.states);
                Field(key + ".distance", value.distances);
                int minimum = value.minimumRarity == 3 ? 4 : value.minimumRarity;
                Field(key + ".minimum_rarity", minimum, 0, 6);
                value.minimumRarity = minimum == 3 ? 4 : minimum;
                Field(key + ".range", value.distance, 5.f, 600.f);
                for (int i = 0; i < 6; ++i)
                    Field(key + ".kind." + std::to_string(i), value.kinds[i]);
            }

            void Bases(const std::string& key, robrun::BaseSettings& value) {
                Field(key + ".range", value.distance, 5.f, 600.f);
                for (int i = 0; i < 4; ++i)
                    Field(key + ".kind." + std::to_string(i), value.kinds[i]);
            }

            void Aim(robrun::AimSettings& a) {
                const auto discrete = [&](const std::string& key, auto& member, int high) {
                    int number = static_cast<int>(member);
                    Field(key, number, 0, high);
                    if (reading)
                        member = static_cast<std::remove_reference_t<decltype(member)>>(number);
                };
                Field("aim.enabled", a.enabled);
                if (!reading) {
                    int type = static_cast<int>(a.type);
                    Field("aim.type", type, 1, 1);
                }
                discrete("aim.smooth", a.smooth, 2);
                discrete("aim.selection", a.selection, 3);
                discrete("aim.mode", a.mode, 1);
                Field("aim.bind", a.bind, 0, 255);
                Field("aim.onlyYaw", a.onlyYaw);
                Field("aim.lockTarget", a.lockTarget);
                Field("aim.ignoreInvulnerable", a.ignoreInvulnerable);
                Field("aim.ignoreKnock", a.ignoreKnock);
                Field("aim.ignoreClanMembers", a.ignoreClanMembers);
                Field("aim.ignoreCars", a.ignoreCars);
                Field("aim.renderFov", a.renderFov);
                Field("aim.fov", a.fov, .1f, 30.f);
                Field("aim.pitch", a.pitch, 0.f, 100.f);
                Field("aim.yaw", a.yaw, 0.f, 100.f);
                Field("aim.hitchance", a.hitchance, 0.f, 100.f);
                if (reading && !strict)
                    a.vehicleHitchance = a.hitchance;
                Field("aim.vehicleHitchance", a.vehicleHitchance, 0.f, 100.f);
                discrete("aim.targets", a.targets, 7);
                discrete("aim.autoFire", a.autoFire, 7);
                int targetSchema = reading ? 0 : 1;
                Field("aim.targetSchema", targetSchema, 0, 1);
                if (reading && !targetSchema) {
                    const auto migrate = [](unsigned mask) {
                        return (mask & robrun::AimPolice) |
                               ((mask & 3u) ? static_cast<unsigned>(robrun::AimCivilian | robrun::AimRobs) : 0u);
                    };
                    if (!strict || values.contains("aim.targets"))
                        a.targets = migrate(a.targets);
                    if (!strict || values.contains("aim.autoFire"))
                        a.autoFire = migrate(a.autoFire);
                }
                discrete("aim.bones", a.bones, 15);
                for (size_t i = 0; i < a.boneWeights.size(); ++i)
                    discrete("aim.boneWeight" + std::to_string(i), a.boneWeights[i], 100);
                for (size_t i = 0; i < a.fovColor.size(); ++i)
                    Field("aim.fovColor" + std::to_string(i), a.fovColor[i], 0.f, 1.f);
                if (reading)
                    robrun::NormalizeAimBones(a);
            }

            void Appearance(robrun::OverlayAppearance& value) {
                for (size_t i = 0; i < std::size(value.iconColors); ++i)
                    Color("appearance.icon." + std::to_string(i), value.iconColors[i]);
                Field("appearance.icon_size", value.iconSize, 16.f, 36.f);
                Field("appearance.map_vehicle_icon.size", value.mapVehicleIconSize, 24.f, 64.f);
                Color("appearance.map_vehicle_icon.color", value.mapVehicleIconColor);
                for (size_t i = 0; i < std::size(value.rarityColors); ++i)
                    if (i != 3)
                        Color("appearance.rarity." + std::to_string(i), value.rarityColors[i]);
                const auto label = [&](const std::string& key, robrun::LabelStyle& item) {
                    Color(key + ".color", item.color);
                    Field(key + ".size", item.size, 10.f, 28.f);
                    Field(key + ".rarity_colors", item.rarityColors);
                };
                label("appearance.vehicle", value.vehicles);
                for (size_t i = 0; i < value.loot.size(); ++i)
                    label("appearance.loot." + std::to_string(i), value.loot[i]);
                for (size_t i = 0; i < value.bases.size(); ++i)
                    label("appearance.base." + std::to_string(i), value.bases[i]);
            }

            void Visit(robrun::Settings& value) {
                Player("enemy", value);
                Player("ally", value.ally);
                Field("enabled", value.enabled);
                Field("menu.opacity", value.menuOpacity, .75f, 1.f);
                Field("menu.language", value.language, 0, 1);
                if (reading && !strict && !values.contains("appearance.vehicle.color.0"))
                    std::copy(std::begin(value.textColor), std::end(value.textColor), value.appearance.vehicles.color);
                Appearance(value.appearance);
                Field("misc.instant_loot", value.instantLoot);
                Field("misc.auto_loot", value.autoLoot);
                for (size_t i = 0; i < std::size(value.autoLootRarities); ++i)
                    if (i != 3)
                        Field("misc.auto_loot.rarity." + std::to_string(i), value.autoLootRarities[i]);
                Field("misc.auto_loot.cash", value.autoLootCash);
                Field("misc.omni_sprint", value.omniSprint);
                Field("misc.no_flash", value.noFlash);
                Field("misc.no_smoke", value.noSmoke);
                Field("misc.inventory_values", value.inventoryValues);
                Field("misc.omni_sprint.auto_sprint", value.omniAutoSprint);
                Aim(value.aim);
                Field("vehicles.enabled", value.vehicles);
                Field("vehicles.chams", value.vehicleChams);
                Field("vehicles.through_walls", value.vehicleThroughWalls);
                Field("vehicles.name", value.vehicleNames);
                Field("vehicles.distance", value.vehicleDistances);
                Field("vehicles.range", value.vehicleDistance, 5.f, 600.f);
                Color("vehicles.color", value.vehicleColor);
                Loot("world", value.world);
                Bases("world.bases", value.bases);
                for (int index = 0; index < 2; ++index) {
                    auto& map = index ? value.minimap : value.map;
                    const std::string key = index ? "minimap" : "map";
                    Field(key + ".enabled", map.enabled);
                    Field(key + ".players", map.players);
                    Field(key + ".names", map.names);
                    Field(key + ".weapons", map.weapons);
                    Field(key + ".cargo_armor", map.cargoArmor);
                    Field(key + ".vehicles", map.vehicles);
                    Field(key + ".vehicle_names", map.vehicleNames);
                    Field(key + ".vehicle_speed", map.vehicleSpeed);
                    Loot(key + ".loot", map.loot);
                    Bases(key + ".bases", map.bases);
                }
            }
        };

        std::filesystem::path path;
        std::string committed, pending;
        ULONGLONG nextPoll{}, changed{};
        robrun::Settings observed;
        bool observedReady{};

        static std::string Encode(const robrun::Settings& settings) {
            auto value = settings;
            Archive archive;
            archive.output << "version=1\n";
            archive.Visit(value);
            return archive.output.str();
        }

        bool Write(const std::string& text) {
            if (path.empty())
                return false;
            std::error_code error;
            std::filesystem::create_directories(path.parent_path(), error);
            if (error)
                return false;
            auto temporary = path;
            temporary += L".tmp";
            {
                std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
                if (!file)
                    return false;
                file.write(text.data(), static_cast<std::streamsize>(text.size()));
                file.flush();
                if (!file)
                    return false;
            }
            if (!MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                return false;
            committed = text;
            return true;
        }

    public:
        static constexpr size_t configLimit = 65536;

        static std::string ExportConfig(const robrun::Settings& settings) {
            return "SHRIMP-CONFIG-1\n" + Encode(settings) + "END-SHRIMP-CONFIG\n";
        }

        static bool ImportConfig(std::string_view text, robrun::Settings& settings, const char*& message) {
            message = "Invalid config. Settings were not changed.";
            if (text.empty() || text.size() > configLimit)
                return false;
            for (const unsigned char c : text)
                if ((c < 32 && c != '\n' && c != '\r') || c > 126)
                    return false;
            std::istringstream input{std::string(text)};
            std::string line;
            if (!std::getline(input, line))
                return false;
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            if (line != "SHRIMP-CONFIG-1") {
                message = "Unsupported config format.";
                return false;
            }
            Archive archive;
            archive.reading = archive.strict = true;
            bool complete = false;
            while (std::getline(input, line)) {
                if (!line.empty() && line.back() == '\r')
                    line.pop_back();
                if (line.empty())
                    continue;
                if (complete)
                    return false;
                if (line == "END-SHRIMP-CONFIG") {
                    complete = true;
                    continue;
                }
                const auto at = line.find('=');
                if (at == std::string::npos || at == 0 || at > 128 || line.size() - at - 1 > 128)
                    return false;
                const auto key = line.substr(0, at);
                for (const unsigned char c : key)
                    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' ||
                          c == '_'))
                        return false;
                if (!archive.values.emplace(key, line.substr(at + 1)).second)
                    return false;
            }
            if (!complete) {
                message = "Config is incomplete. Copy the entire text.";
                return false;
            }
            if (!archive.values.contains("version") || archive.values.at("version") != "1") {
                message = "Unsupported config format.";
                return false;
            }
            auto candidate = settings;
            archive.Visit(candidate);
            if (!archive.valid || !archive.recognized)
                return false;
            settings = std::move(candidate);
            message = "Config applied. Your settings will be saved.";
            return true;
        }

        static bool CopyConfig(const robrun::Settings& settings, HWND owner) {
            const auto text = ExportConfig(settings);
            if (!owner || text.size() > configLimit)
                return false;
            const int length = MultiByteToWideChar(
                CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0);
            if (length <= 0)
                return false;
            const HGLOBAL memory =
                GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, (static_cast<size_t>(length) + 1) * sizeof(wchar_t));
            if (!memory)
                return false;
            auto* wide = static_cast<wchar_t*>(GlobalLock(memory));
            if (!wide) {
                GlobalFree(memory);
                return false;
            }
            const bool converted =
                MultiByteToWideChar(
                    CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), wide, length) == length;
            GlobalUnlock(memory);
            if (!converted || !OpenClipboard(owner)) {
                GlobalFree(memory);
                return false;
            }
            const bool copied = EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, memory) != nullptr;
            CloseClipboard();
            if (!copied)
                GlobalFree(memory);
            return copied;
        }

        static bool PasteConfig(std::string& text, const char*& message) {
            message = "Clipboard is busy. Please try again.";
            if (!OpenClipboard(nullptr))
                return false;

            struct Close {
                ~Close() {
                    CloseClipboard();
                }
            } close;

            message = "Clipboard has no config text.";
            const HANDLE memory = GetClipboardData(CF_UNICODETEXT);
            if (!memory)
                return false;
            const SIZE_T bytes = GlobalSize(memory);
            if (bytes < sizeof(wchar_t))
                return false;
            const auto* wide = static_cast<const wchar_t*>(GlobalLock(memory));
            if (!wide)
                return false;

            struct Unlock {
                HANDLE memory;

                ~Unlock() {
                    GlobalUnlock(memory);
                }
            } unlock{memory};

            const size_t capacity = std::min(static_cast<size_t>(bytes / sizeof(wchar_t)), configLimit + 1),
                         length = wcsnlen_s(wide, capacity);
            if (!length)
                return false;
            if (length == capacity || length > configLimit) {
                message = "Config is too large.";
                return false;
            }
            const int count = WideCharToMultiByte(
                CP_UTF8, WC_ERR_INVALID_CHARS, wide, static_cast<int>(length), nullptr, 0, nullptr, nullptr);
            if (count <= 0)
                return false;
            if (static_cast<size_t>(count) > configLimit) {
                message = "Config is too large.";
                return false;
            }
            std::string result(static_cast<size_t>(count), '\0');
            if (WideCharToMultiByte(CP_UTF8,
                                    WC_ERR_INVALID_CHARS,
                                    wide,
                                    static_cast<int>(length),
                                    result.data(),
                                    count,
                                    nullptr,
                                    nullptr) != count)
                return false;
            text = std::move(result);
            message = "Config pasted. Click Import to apply.";
            return true;
        }

        void Load(robrun::Settings& settings) {
            wchar_t root[32768]{};
            const DWORD count = GetEnvironmentVariableW(L"LOCALAPPDATA", root, 32768);
            if (!count || count >= 32768)
                return;
            path = std::filesystem::path(root) / L"SHRIMP" / L"visuals.ini";
            std::error_code error;
            const auto size = std::filesystem::file_size(path, error);
            if (!error && size <= 65536) {
                std::ifstream file(path, std::ios::binary);
                Archive archive;
                archive.reading = true;
                std::string line;
                while (std::getline(file, line)) {
                    if (!line.empty() && line.back() == '\r')
                        line.pop_back();
                    const auto at = line.find('=');
                    if (at != std::string::npos)
                        archive.values[line.substr(0, at)] = line.substr(at + 1);
                }
                if (archive.values["version"] == "1")
                    archive.Visit(settings);
            }
            committed = pending = Encode(settings);
            observed = settings;
            observedReady = true;
        }

        bool Save(const robrun::Settings& settings) {
            pending = Encode(settings);
            observed = settings;
            observedReady = true;
            return pending == committed || Write(pending);
        }

        void Update(const robrun::Settings& settings, bool editing) {
            const auto now = GetTickCount64();
            if (now < nextPoll)
                return;
            nextPoll = now + 250;
            if (!observedReady || settings != observed) {
                const auto text = Encode(settings);
                observed = settings;
                observedReady = true;
                if (text != pending) {
                    pending = text;
                    changed = now;
                }
            }
            if (!editing && pending != committed && now - changed >= 500 && !Write(pending))
                nextPoll = now + 5000;
        }
    };
}
