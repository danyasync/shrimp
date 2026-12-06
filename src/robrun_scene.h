#pragma once
#include <windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <coroutine>
#include <cstdint>
#include <cstring>
#include <exception>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>
#include "robrun_mesh.h"
#include "robrun_aim_math.h"
#include "robrun_aim.h"
#include "robrun_sprint.h"
#include "robrun_autoloot.h"
#include "robrun_hidden_names.h"
#include <MinHook.h>

namespace robrun {
    inline const char* scenePhase = "initialization";
    inline char sceneCall[128] = "initialization";

    struct PlayerStyle {
        bool active = true, chams = true, throughWalls = true, boxes = true, distances = true;
        bool names = true, health = true, healthBars = true, weapons = true, healthFill = true, skeleton = false,
             cargoArmor = true;
        bool lockerNames = false;
        int boxStyle = 1;
        float color[4]{1.f, .357f, .122f, .85f};
        float boxColor[4]{1.f, .70f, .48f, 1.f}, textColor[4]{.965f, .942f, .922f, 1.f},
            healthColor[4]{.40f, .78f, .58f, 1.f};
        float skeletonColor[4]{.965f, .942f, .922f, 1.f};
        bool visibilityColors = true;
        float visibleColor[4]{.20f, .90f, .35f, .85f}, hiddenColor[4]{.95f, .18f, .18f, .85f};
        bool playerValue = false;
        float playerValueColor[4]{.40f, .88f, .58f, 1.f}, playerValueSize = 14.f;
        float distance = 250.f;
        float textSize = 13.f;
        bool operator==(const PlayerStyle&) const = default;
    };

    struct LootSettings {
        bool enabled = true, names = true, types = false, rarity = true, values = true, states = false,
             distances = true;
        bool kinds[6]{true, true, true, true, true, true};
        int minimumRarity{};
        float distance = 150.f;
        bool operator==(const LootSettings&) const = default;
    };

    struct BaseSettings {
        bool kinds[4]{true, true, true, true};
        float distance = 150.f;
        bool operator==(const BaseSettings&) const = default;
    };

    struct MapSettings {
        bool enabled = true, players = true, names = true, weapons = true, cargoArmor = true, vehicles = true,
             vehicleNames = true, vehicleSpeed = true;
        LootSettings loot;
        BaseSettings bases;
        bool operator==(const MapSettings&) const = default;
    };

    struct LabelStyle {
        float color[4]{233.f / 255.f, 228.f / 255.f, 220.f / 255.f, 1.f}, size = 12.f;
        bool rarityColors = false;
        bool operator==(const LabelStyle&) const = default;
    };

    struct OverlayAppearance {
        float iconColors[5][4]{{1.f, 1.f, 1.f, 1.f},
                               {246.f / 255.f, 76.f / 255.f, 83.f / 255.f, 1.f},
                               {78.f / 255.f, 153.f / 255.f, 1.f, 1.f},
                               {83.f / 255.f, 218.f / 255.f, 135.f / 255.f, 1.f},
                               {.72f, .43f, 1.f, 1.f}};
        float iconSize = 22.f;
        float mapVehicleIconSize = 36.f, mapVehicleIconColor[4]{.36f, .78f, .68f, 1.f};
        float rarityColors[7][4]{{190.f / 255.f, 186.f / 255.f, 180.f / 255.f, 1.f},
                                 {221.f / 255.f, 218.f / 255.f, 211.f / 255.f, 1.f},
                                 {103.f / 255.f, 201.f / 255.f, 145.f / 255.f, 1.f},
                                 {100.f / 255.f, 164.f / 255.f, 246.f / 255.f, 1.f},
                                 {183.f / 255.f, 125.f / 255.f, 241.f / 255.f, 1.f},
                                 {1.f, 180.f / 255.f, 81.f / 255.f, 1.f},
                                 {246.f / 255.f, 109.f / 255.f, 127.f / 255.f, 1.f}};
        LabelStyle vehicles{{.965f, .942f, .922f, 1.f}, 13.f};
        std::array<LabelStyle, 6> loot = []() {
            std::array<LabelStyle, 6> value{};
            for (auto& item : value)
                item.rarityColors = true;
            return value;
        }();
        std::array<LabelStyle, 4> bases{{{{1.f, 183.f / 255.f, 112.f / 255.f, 1.f}, 12.f},
                                         {{246.f / 255.f, 130.f / 255.f, 116.f / 255.f, 1.f}, 12.f},
                                         {{120.f / 255.f, 205.f / 255.f, 155.f / 255.f, 1.f}, 12.f},
                                         {{192.f / 255.f, 164.f / 255.f, 232.f / 255.f, 1.f}, 12.f}}};
        bool operator==(const OverlayAppearance&) const = default;
    };

    struct Settings : PlayerStyle {
        bool enabled = true, menuOpen = false, vehicles = true, vehicleChams = true, vehicleNames = true,
             vehicleDistances = true, vehicleThroughWalls = true;
        float vehicleColor[4]{.36f, .78f, .68f, .85f}, vehicleDistance = 250.f, menuOpacity = 1.f;
        PlayerStyle ally = []() {
            PlayerStyle value;
            value.color[0] = .35f;
            value.color[1] = .72f;
            value.color[2] = .95f;
            value.boxColor[0] = .58f;
            value.boxColor[1] = .79f;
            value.boxColor[2] = 1.f;
            return value;
        }();
        LootSettings world;
        BaseSettings bases;
        MapSettings map, minimap;
        bool previewOpen{};
        int previewSubject{}, language{};
        bool instantLoot = false;
        bool autoLoot = false;
        bool autoLootRarities[7]{true, true, true, true, true, true, true}, autoLootCash = true;
        bool omniSprint = false, omniAutoSprint = false;
        bool noFlash = false, noSmoke = false, inventoryValues = false;
        AimSettings aim;
        OverlayAppearance appearance;
        bool operator==(const Settings&) const = default;

        const PlayerStyle& Options(bool friendly) const {
            return friendly ? ally : static_cast<const PlayerStyle&>(*this);
        }

        PlayerStyle& Options(bool friendly) {
            return friendly ? ally : static_cast<PlayerStyle&>(*this);
        }
    };

    struct Point {
        float x{}, y{}, z{};
    };

    struct Bounds {
        Point center, extents;
    };

    struct CameraProjection {
        std::array<float, 16> view{}, matrix{};

        CameraProjection(const std::array<float, 16>& camera, const std::array<float, 16>& projection) : view(camera) {
            for (size_t column = 0; column < 4; ++column)
                for (size_t row = 0; row < 4; ++row)
                    for (size_t k = 0; k < 4; ++k)
                        matrix[column * 4 + row] += projection[k * 4 + row] * view[column * 4 + k];
        }

        Point Project(Point point) const {
            const float w = matrix[3] * point.x + matrix[7] * point.y + matrix[11] * point.z + matrix[15];
            if (!std::isfinite(w) || std::abs(w) < 1e-6f)
                return {0.f, 0.f, -1.f};
            return {.5f + .5f * (matrix[0] * point.x + matrix[4] * point.y + matrix[8] * point.z + matrix[12]) / w,
                    .5f + .5f * (matrix[1] * point.x + matrix[5] * point.y + matrix[9] * point.z + matrix[13]) / w,
                    -(view[2] * point.x + view[6] * point.y + view[10] * point.z + view[14])};
        }
    };

    inline Point MapHeading(const CameraProjection& projection,
                            const std::array<float, 16>& mapMatrix,
                            Point world,
                            Point direction,
                            Point viewport) {
        const float length = std::hypot(direction.x, direction.z);
        if (!std::isfinite(length) || length < .001f)
            return {};
        const auto mapPoint = [&](Point p) {
            return Point{mapMatrix[0] * p.x + mapMatrix[8] * p.z + mapMatrix[12],
                         mapMatrix[1] * p.x + mapMatrix[9] * p.z + mapMatrix[13],
                         mapMatrix[2] * p.x + mapMatrix[10] * p.z + mapMatrix[14]};
        };
        const Point a = projection.Project(mapPoint(world)),
                    b = projection.Project(
                        mapPoint({world.x + direction.x / length, world.y, world.z + direction.z / length}));
        const float x = (b.x - a.x) * viewport.x, y = -(b.y - a.y) * viewport.y, size = std::hypot(x, y);
        if (a.z <= 0.f || b.z <= 0.f || !std::isfinite(size) || size < .00001f)
            return {};
        return {x / size, y / size, 0.f};
    }

    class SceneWork {
    public:
        struct promise_type {
            std::exception_ptr error;

            SceneWork get_return_object() {
                return SceneWork(std::coroutine_handle<promise_type>::from_promise(*this));
            }

            std::suspend_always initial_suspend() const noexcept {
                return {};
            }

            std::suspend_always final_suspend() const noexcept {
                return {};
            }

            std::suspend_always yield_value(int) const noexcept {
                return {};
            }

            void return_void() const noexcept {}

            void unhandled_exception() noexcept {
                error = std::current_exception();
            }
        };

    private:
        std::coroutine_handle<promise_type> handle;

        explicit SceneWork(std::coroutine_handle<promise_type> value) : handle(value) {}

    public:
        SceneWork() = default;
        SceneWork(const SceneWork&) = delete;
        SceneWork& operator=(const SceneWork&) = delete;

        SceneWork(SceneWork&& other) noexcept : handle(other.handle) {
            other.handle = nullptr;
        }

        SceneWork& operator=(SceneWork&& other) noexcept {
            if (this != &other) {
                Reset();
                handle = other.handle;
                other.handle = nullptr;
            }
            return *this;
        }

        ~SceneWork() {
            Reset();
        }

        void Reset() noexcept {
            if (handle) {
                handle.destroy();
                handle = nullptr;
            }
        }

        bool Pending() const noexcept {
            return handle != nullptr;
        }

        bool Step() {
            if (!handle)
                return false;
            handle.resume();
            if (handle.promise().error) {
                auto error = handle.promise().error;
                Reset();
                std::rethrow_exception(error);
            }
            if (handle.done()) {
                Reset();
                return false;
            }
            return true;
        }
    };
    enum class PlayerRole {
        Civilian,
        Robber,
        Police,
        Group,
        Clan,
        Unknown
    };

    inline PlayerRole ClassifyRole(std::string id) {
        for (char& c : id)
            if (c >= 'A' && c <= 'Z')
                c = static_cast<char>(c - 'A' + 'a');
        if (id.empty())
            return PlayerRole::Unknown;
        if (id == "robber")
            return PlayerRole::Robber;
        if (id == "cop")
            return PlayerRole::Police;
        return PlayerRole::Civilian;
    }

    inline PlayerRole DisplayRole(PlayerRole role, bool inParty, bool clanMember = false) {
        return clanMember ? PlayerRole::Clan : inParty ? PlayerRole::Group : role;
    }

    inline const char* DroppedBagName(PlayerRole role) {
        switch (role) {
            case PlayerRole::Police:
                return "Drop Cop Bag";
            case PlayerRole::Robber:
                return "Drop Rob Bag";
            case PlayerRole::Civilian:
                return "Drop Civilian Bag";
            default:
                return "Dropped bag";
        }
    }

    struct ItemIconVertex {
        float x{}, y{}, u{}, v{};
    };

    struct ItemIcon {
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> texture;
        std::vector<ItemIconVertex> vertices;
        std::vector<unsigned short> indices;
        float aspect = 1.f;
    };

    struct PlayerItem {
        std::string id;
        int rarity = -1;
        std::shared_ptr<const ItemIcon> icon;
    };

    struct Player {
        Point feet, head;
        float distance{}, health = -1.f, maxHealth{}, healthRatio = 1.f;
        std::string name, weapon;
        bool ally{};
        std::string equipment;
        std::vector<std::pair<Point, Point>> bones;
        Point minimum{}, maximum{};
        bool boundsValid{};
        PlayerRole role = PlayerRole::Unknown;
        bool inParty{}, clanMember{};
        PlayerItem weaponItem;
        std::int64_t carriedValue = -1;
        Point mapDirection{};
    };

    struct Vehicle {
        Point minimum, maximum;
        float distance{};
        std::string name;
        float speed = -1.f;
        int occupants = -1;
        Point mapDirection{};
    };

    struct HiddenName {
        Point point;
        float distance{};
        std::string name;
        bool ally{};
    };
    enum class LootKind : int {
        Item,
        Cargo,
        Spot,
        Container,
        Cash,
        Bag
    };

    struct WorldItem {
        Point point;
        float distance{}, value = -1.f;
        int rarity = -1;
        LootKind kind{};
        std::string name, type, state;
    };
    enum class BaseKind : int {
        Owner,
        Defense,
        Laundering,
        Container
    };

    struct BaseItem {
        Point point;
        float distance{}, dirty = -1.f, clean = -1.f;
        BaseKind kind{};
        std::string name, owner, state;
        std::int64_t ownerId = -1;
    };

    struct MapFrame {
        bool open{}, mini{};
        Point minimum, maximum, clipMinimum, clipMaximum;
        std::vector<Player> players;
        std::vector<Vehicle> vehicles;
        std::vector<WorldItem> loot;
        std::vector<BaseItem> bases;
    };

    struct PreviewVertex {
        Point position, normal;
        float u{}, v{};
        unsigned color = 0xffffffffu;
    };

    struct PreviewMesh {
        std::vector<PreviewVertex> vertices;
        std::vector<unsigned> indices;
        Microsoft::WRL::ComPtr<ID3D11Resource> texture;
        float color[4]{1.f, 1.f, 1.f, 1.f};
    };

    struct PreviewModel {
        std::vector<PreviewMesh> meshes;
        Point minimum, maximum;
        std::string name, weapon, materials;
        std::vector<std::pair<Point, Point>> bones;
    };

    struct InventoryValue {
        Point minimum, maximum, clipMinimum, clipMaximum;
        std::int64_t value{};
    };

    struct Frame {
        std::vector<Player> players;
        std::vector<Vehicle> vehicles;
        unsigned characters{}, meshes{}, healthAvailable{};
        double scanMilliseconds{}, scanStepMilliseconds{}, visibilityMilliseconds{}, glassMilliseconds{};
        const char* scanStepPhase = "none";
        std::string message = "Waiting for the game scene";
        std::vector<InventoryValue> inventoryValues;
        std::vector<HiddenName> hiddenNames;
        float verticalFocalScale{};
        std::vector<WorldItem> loot;
        std::vector<BaseItem> bases;
        MapFrame map;
        std::shared_ptr<const PreviewModel> playerPreview, vehiclePreview;
        std::string previewStatus, diagnostics;
        bool aimTargetFound{};
        unsigned aimCandidates{};
        unsigned aimTarget{};
        unsigned aimSamples{};
        std::string aimState{};
    };

    struct Api {
        HMODULE module = GetModuleHandleW(L"GameAssembly.dll");

        template <class T> T Symbol(const char* name) {
            const auto address = module ? GetProcAddress(module, name) : nullptr;
            if (!address)
                throw std::runtime_error(std::string("Missing IL2CPP API: ") + name);
            T result{};
            static_assert(sizeof(result) == sizeof(address));
            std::memcpy(&result, &address, sizeof(result));
            return result;
        }

#define XT_API(result, name, args) result(*name) args = Symbol<result(*) args>("il2cpp_" #name)
        XT_API(void*, domain_get, ());
        XT_API(void*, resolve_icall, (const char*));
        XT_API(const void**, domain_get_assemblies, (void*, size_t*));
        XT_API(const void*, assembly_get_image, (const void*));
        XT_API(void*, class_from_name, (const void*, const char*, const char*));
        XT_API(void*, class_from_type, (const void*));
        XT_API(void*, class_get_element_class, (void*));
        XT_API(void*, class_get_parent, (void*));
        XT_API(const void*, class_get_type, (void*));
        XT_API(const void*, class_get_methods, (void*, void**));
        XT_API(const char*, method_get_name, (const void*));
        XT_API(void*, method_get_class, (const void*));
        XT_API(unsigned, method_get_param_count, (const void*));
        XT_API(const void*, method_get_param, (const void*, unsigned));
        XT_API(char*, type_get_name, (const void*));
        XT_API(void, free, (void*));
        XT_API(void*, type_get_object, (const void*));
        XT_API(void*, runtime_invoke, (const void*, void*, void**, void**));
        XT_API(void, runtime_class_init, (void*));
        XT_API(void*, object_unbox, (void*));
        XT_API(void*, object_new, (const void*));
        XT_API(void*, object_get_class, (void*));
        XT_API(const char*, class_get_name, (void*));
        XT_API(bool, class_is_valuetype, (void*));
        XT_API(void*, class_get_field_from_name, (void*, const char*));
        XT_API(void*, field_get_value_object, (void*, void*));
        XT_API(void*, string_new, (const char*));
        XT_API(int, string_length, (void*));
        XT_API(const wchar_t*, string_chars, (void*));
        XT_API(unsigned, array_length, (void*));
        XT_API(unsigned, array_object_header_size, ());
        XT_API(void*, array_new, (void*, size_t));
        XT_API(void*, gchandle_new, (void*, bool));
        XT_API(void*, gchandle_get_target, (void*));
        XT_API(void, gchandle_free, (void*));
        XT_API(void, gc_wbarrier_set_field, (void*, void**, void*));
        XT_API(void*, thread_current, ());
        XT_API(void, format_exception, (void*, char*, int));
#undef XT_API

        struct MemberLess {
            using is_transparent = void;

            template <class Left, class Right> bool operator()(const Left& left, const Right& right) const {
                if (left.first != right.first)
                    return std::less<void*>{}(left.first, right.first);
                return std::string_view(left.second) < std::string_view(right.second);
            }
        };

        struct MemberAccess {
            const void* getter{};
            void* backing{};
            void* field{};
            bool unbox{};
        };

        std::map<std::pair<void*, std::string>, const void*, MemberLess> getters;
        std::map<std::pair<void*, std::string>, void*, MemberLess> fields;
        std::map<std::pair<void*, std::string>, MemberAccess, MemberLess> members;
        std::map<std::pair<std::string, std::string>, void*> classes;
        std::map<std::tuple<void*, std::string, unsigned, std::string>, const void*> methods;

        void* Get(void* object, const char* name) {
            strncpy_s(sceneCall, name, _TRUNCATE);
            if (!object)
                return nullptr;
            void* type = object_get_class(object);
            auto at = getters.find(std::make_pair(type, std::string_view(name)));
            if (at == getters.end())
                at = getters.emplace(std::make_pair(type, std::string(name)), Method(type, name, 0, nullptr, false))
                         .first;
            if (!at->second)
                return nullptr;
            void* exception{};
            void* instance = class_is_valuetype(method_get_class(at->second)) ? object_unbox(object) : object;
            void* result = runtime_invoke(at->second, instance, nullptr, &exception);
            return exception ? nullptr : result;
        }

        void* Field(void* object, const char* name) {
            strncpy_s(sceneCall, name, _TRUNCATE);
            if (!object)
                return nullptr;
            void* objectType = object_get_class(object);
            auto at = fields.find(std::make_pair(objectType, std::string_view(name)));
            if (at == fields.end()) {
                void* field{};
                for (auto* type = objectType; type && !field; type = class_get_parent(type))
                    field = class_get_field_from_name(type, name);
                at = fields.emplace(std::make_pair(objectType, std::string(name)), field).first;
            }
            return at->second ? field_get_value_object(at->second, object) : nullptr;
        }

        void* Member(void* object, const char* name) {
            if (!object)
                return nullptr;
            strncpy_s(sceneCall, name, _TRUNCATE);
            void* objectType = object_get_class(object);
            auto at = members.find(std::make_pair(objectType, std::string_view(name)));
            if (at == members.end()) {
                const std::string property(name);
                MemberAccess access;
                access.getter = Method(objectType, ("get_" + property).c_str(), 0, nullptr, false);
                access.unbox = access.getter && class_is_valuetype(method_get_class(access.getter));
                const std::string backing = "<" + property + ">k__BackingField";
                for (auto* type = objectType; type && (!access.backing || !access.field);
                     type = class_get_parent(type)) {
                    if (!access.backing)
                        access.backing = class_get_field_from_name(type, backing.c_str());
                    if (!access.field)
                        access.field = class_get_field_from_name(type, name);
                }
                at = members.emplace(std::make_pair(objectType, property), access).first;
            }
            const auto& access = at->second;
            if (access.getter) {
                void* exception{};
                void* value =
                    runtime_invoke(access.getter, access.unbox ? object_unbox(object) : object, nullptr, &exception);
                if (!exception && value)
                    return value;
            }
            if (access.backing)
                if (void* value = field_get_value_object(access.backing, object))
                    return value;
            return access.field ? field_get_value_object(access.field, object) : nullptr;
        }

        std::string Text(void* object) {
            if (!object || std::strcmp(class_get_name(object_get_class(object)), "String"))
                return {};
            const int length = string_length(object);
            if (length <= 0 || length > 512)
                return {};
            const int count =
                WideCharToMultiByte(CP_UTF8, 0, string_chars(object), length, nullptr, 0, nullptr, nullptr);
            if (count <= 0)
                return {};
            std::string text(static_cast<size_t>(count), '\0');
            WideCharToMultiByte(CP_UTF8, 0, string_chars(object), length, text.data(), count, nullptr, nullptr);
            for (char& c : text)
                if (static_cast<unsigned char>(c) < 32)
                    c = ' ';
            return text;
        }

        float Number(void* object, float missing = -1.f) {
            if (!object)
                return missing;
            const char* name = class_get_name(object_get_class(object));
            if (!std::strcmp(name, "Int32"))
                return static_cast<float>(Value<int>(object));
            if (!std::strcmp(name, "UInt32"))
                return static_cast<float>(Value<unsigned>(object));
            if (!std::strcmp(name, "Single"))
                return Value<float>(object);
            if (!std::strcmp(name, "Double"))
                return static_cast<float>(Value<double>(object));
            return missing;
        }

        std::int64_t Identifier(void* object) {
            if (!object)
                return -1;
            const char* name = class_get_name(object_get_class(object));
            if (!std::strcmp(name, "Int32"))
                return static_cast<std::int64_t>(Value<int>(object));
            if (!std::strcmp(name, "UInt32"))
                return static_cast<std::int64_t>(Value<unsigned>(object));
            if (!std::strcmp(name, "Int64"))
                return Value<std::int64_t>(object);
            return -1;
        }

        void* Class(const char* space, const char* name) {
            auto key = std::make_pair(std::string(space), std::string(name));
            if (const auto cached = classes.find(key); cached != classes.end())
                return cached->second;
            size_t count{};
            const auto assemblies = domain_get_assemblies(domain_get(), &count);
            if (!assemblies || count > 2048)
                throw std::runtime_error("IL2CPP domain is not ready");
            for (size_t i = 0; i < count; ++i)
                if (auto* type = class_from_name(assembly_get_image(assemblies[i]), space, name)) {
                    classes.emplace(std::move(key), type);
                    return type;
                }
            throw std::runtime_error(std::string("Game component unavailable: ") + space + "." + name);
        }

        const void*
        Method(void* type, const char* name, unsigned count, const char* first = nullptr, bool required = true) {
            auto key = std::make_tuple(type, std::string(name), count, std::string(first ? first : ""));
            if (const auto cached = methods.find(key); cached != methods.end()) {
                if (!cached->second && required)
                    throw std::runtime_error(std::string("Game method unavailable: ") + name);
                return cached->second;
            }
            for (; type; type = class_get_parent(type)) {
                void* iterator{};
                while (const auto method = class_get_methods(type, &iterator)) {
                    if (std::strcmp(method_get_name(method), name) || method_get_param_count(method) != count)
                        continue;
                    if (first) {
                        char* parameter = type_get_name(method_get_param(method, 0));
                        const bool matches = parameter && std::strcmp(parameter, first) == 0;
                        free(parameter);
                        if (!matches)
                            continue;
                    }
                    methods.emplace(std::move(key), method);
                    return method;
                }
            }
            methods.emplace(std::move(key), nullptr);
            if (required)
                throw std::runtime_error(std::string("Game method unavailable: ") + name);
            return nullptr;
        }

        void* Call(const void* method, void* object = nullptr, std::initializer_list<void*> arguments = {}) {
            strncpy_s(sceneCall, method ? method_get_name(method) : "null method", _TRUNCATE);
            std::array<void*, 8> local{};
            std::vector<void*> extra;
            void** args = nullptr;
            if (arguments.size() > local.size()) {
                extra.assign(arguments);
                args = extra.data();
            } else if (arguments.size()) {
                std::copy(arguments.begin(), arguments.end(), local.begin());
                args = local.data();
            }
            void* exception{};
            void* result = runtime_invoke(method, object, args, &exception);
            if (exception) {
                char detail[512]{};
                format_exception(exception, detail, static_cast<int>(sizeof(detail)));
                throw std::runtime_error(std::string(method_get_name(method)) + ": " +
                                         (detail[0] ? detail : "Unity invocation failed"));
            }
            return result;
        }

        void* TryCall(const void* method, void* object = nullptr, std::initializer_list<void*> arguments = {}) {
            if (!method)
                return nullptr;
            strncpy_s(sceneCall, method_get_name(method), _TRUNCATE);
            std::array<void*, 8> local{};
            std::vector<void*> extra;
            void** args = nullptr;
            if (arguments.size() > local.size()) {
                extra.assign(arguments);
                args = extra.data();
            } else if (arguments.size()) {
                std::copy(arguments.begin(), arguments.end(), local.begin());
                args = local.data();
            }
            void* exception{};
            void* result = runtime_invoke(method, object, args, &exception);
            return exception ? nullptr : result;
        }

        template <class T> T Value(void* object) {
            T value{};
            if (!object)
                return value;
            std::memcpy(&value, object_unbox(object), sizeof(value));
            return value;
        }

        std::vector<void*> Elements(void* array) {
            if (!array)
                return {};
            const unsigned count = array_length(array);
            if (count > 16384)
                throw std::runtime_error("Unexpected Unity array length");
            const auto* elements =
                reinterpret_cast<void* const*>(static_cast<const char*>(array) + array_object_header_size());
            return {elements, elements + count};
        }

        template <class T> std::vector<T> Packed(void* array, unsigned limit = 2000000) {
            if (!array)
                return {};
            const unsigned count = array_length(array);
            if (count > limit)
                throw std::runtime_error("Preview mesh array exceeds limit");
            std::vector<T> values(count);
            if (count)
                std::memcpy(values.data(),
                            static_cast<const char*>(array) + array_object_header_size(),
                            static_cast<size_t>(count) * sizeof(T));
            return values;
        }
    };

    class Root {
        Api* api{};
        void* handle{};

    public:
        Root() = default;

        Root(Api& runtime, void* object)
            : api(&runtime), handle(object ? runtime.gchandle_new(object, false) : nullptr) {
            if (object && !handle)
                throw std::runtime_error("Cannot retain Unity object");
        }

        ~Root() {
            Reset();
        }

        Root(const Root&) = delete;
        Root& operator=(const Root&) = delete;

        Root(Root&& other) noexcept : api(other.api), handle(other.handle) {
            other.handle = nullptr;
        }

        Root& operator=(Root&& other) noexcept {
            if (this != &other) {
                Reset();
                api = other.api;
                handle = other.handle;
                other.handle = nullptr;
            }
            return *this;
        }

        void Reset() {
            if (handle) {
                api->gchandle_free(handle);
                handle = nullptr;
            }
        }

        void* Get() const {
            return handle ? api->gchandle_get_target(handle) : nullptr;
        }
    };

    class Scene {
        Api api;
        void *characterClass{}, *rendererClass{}, *materialClass{}, *vehicleClass{}, *vehicleRendererClass{},
            *entryClass{};
        const void *find{}, *alive{}, *transform{}, *position{}, *mainCamera{}, *viewport{}, *head{}, *children{},
            *getGameObject{}, *getMaterials{}, *setMaterials{};
        const void *findShader{}, *materialCtor{}, *setInt{}, *setColor{}, *hasProperty{}, *queue{}, *destroy{},
            *getOcclusion{}, *setOcclusion{}, *hideFlags{};

        struct FillState {
            std::array<float, 4> clip{}, color{};
            int depth{}, order{};
            bool ready{};
        };

        std::array<FillState, 5> materialStates;

        struct Mesh {
            Root renderer, original, replacement, fillMaterial;
            bool occlusion{}, vehicle{};
            void* owner{};
            Root visibleObject, visibleRenderer, visibleFill, visibleMaterials, visibleMesh;
            std::vector<float> blendWeights;
            int visibleEnabled = -1;
            FillState fillState, visibleFillState;
            Root sourceGeometry, cleanGeometry, geometryOwner;
            bool split{};
            ULONGLONG nextVisibility{}, visibilityUnused{};
        };

        std::map<void*, Mesh> meshes;

        struct GeometryFailure {
            Root source;
            unsigned attempts{};
            ULONGLONG retry{}, seen{};
        };

        std::map<void*, GeometryFailure> geometryFailures;
        mesh_io::ReadbackCache geometryReadback;
        std::vector<std::pair<void*, Point>> vehicleBindingPositions;
        std::map<void*, bool> visibilityRenderers;
        unsigned activeVisibilityRenderers{}, skinColorFallbacks{};
        std::string skinColorError;

        struct GlassMaterial {
            Root material;
            int order{};
            std::array<bool, 3> depthPasses{};
        };

        struct CheckedGlassMaterial {
            Root material;
            std::uint64_t seen{};
        };

        std::map<void*, GlassMaterial> glassMaterials;
        std::map<void*, CheckedGlassMaterial> checkedGlassMaterials;
        Root glassSnapshot;
        size_t glassIndex{};
        ULONGLONG nextGlassScan{};
        std::map<void*, CheckedGlassMaterial>::iterator glassCleanup;
        bool glassCleaning{}, glassSnapshotComplete{};
        std::uint64_t glassGeneration{};
        std::string glassShaders;

        struct Foreground {
            Root renderer, original, replacement;
            std::vector<Root> materials;
        };

        std::map<void*, Foreground> foregroundMeshes;

        std::vector<Root> characters, vehicles;
        std::array<Root, 2> viewSnapshots;
        std::array<ULONGLONG, 2> nextViewDiscovery{};

        struct ValueSources {
            ULONGLONG next{};
            bool cache{}, cacheRead{}, cacheNonzero{}, account{}, inventoryComplete{};
        };

        struct Details {
            Root model, simulated, rig;
            std::array<Root, 15> bones;
            std::string name, weapon, equipment;
            float health = -1.f, maximum{}, ratio = 1.f;
            std::int64_t entityId = -1, publicId = -1;
            bool local{}, ally{}, privateModel{}, privateData{}, healthField{}, partyHealth{};
            Bounds vehicleBounds;
            bool vehicleBoundsValid{};
            ULONGLONG nextBounds{};
            std::vector<Point> vehiclePoints;
            PlayerRole role = PlayerRole::Unknown;
            bool inParty{}, clanMember{};
            PlayerItem weaponItem;
            std::int64_t carriedValue = -1;
            ULONGLONG nextValue{}, valueUpdated{}, nextHealth{};
            ValueSources valueSources;
            Root drawRenderers;
            ULONGLONG nextRenderers{};
            Point mapPosition{}, mapVehicleForward{0.f, 0.f, 1.f};
            ULONGLONG mapPositionAt{}, nextMapOccupants{}, nextMapForward{};
            int mapOccupants = -1;
            bool mapVehicleForwardReady{};
        };

        std::map<void*, Details> details;

        struct CachedItemIcon {
            Root sprite;
            std::shared_ptr<ItemIcon> icon;
            ULONGLONG retry{};
        };

        struct IconAtlas {
            Root texture;
            Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> view;
        };

        Root itemViews;
        std::map<std::string, Root> itemViewDescriptions;
        std::map<std::string, CachedItemIcon> itemIcons;
        std::map<void*, IconAtlas> iconAtlases;
        ULONGLONG nextItemViews{};
        unsigned iconBuilds{};
        const void* weaponItemMethod{};
        std::string iconStatus;

        struct VehicleGeometry {
            Root mesh;
            std::vector<Point> points;
        };

        std::map<void*, VehicleGeometry> vehicleGeometry;
        std::map<void*, Root> modelsByCustomization;
        std::vector<Root> entityModels, worldModels, vehicleModels, baseModels;
        std::vector<WorldItem> worldItems;
        std::vector<BaseItem> baseItems;
        Root mapConfig, mapView, minimapView;
        std::map<std::int64_t, Root> partyMembers;
        Root material, allyMaterial, vehicleMaterial, visibleMaterial, allyVisibleMaterial, entry, entities, localModel,
            party, teams;
        Root aimClan;
        std::int64_t aimTargetPublicId = -1;
        Root inventoryDialog, instantLootInventory;
        ULONGLONG nextInstantLoot{};
        std::string instantLootStatus = "off";
        Root inventoryModels, autoLootContexts;
        autoloot::TransferGate autoLootGate;
        autoloot::PickupSession autoLootSession;
        ULONGLONG nextAutoLoot{};
        unsigned autoLootRequests{};
        std::string autoLootStatus = "off";
        using LootUpdate = void(__fastcall*)(void*, const void*);
        inline static LootUpdate lootUpdateOriginal{}, lootCloseOriginal{};
        inline static std::atomic<Scene*> lootOwner{};
        inline static std::atomic<DWORD> lootOwnerThread{};
        bool lootUpdateReady{}, lootCloseReady{};
        ULONGLONG nextLootMethods{}, nextLootCloseMethods{};
        unsigned autoLootUpdates{}, autoLootKeeps{};
        Root hidingNotifications;
        std::map<std::int64_t, Root> hiddenNameSlots;
        hidden_names::Tracker hiddenNames;
        using HidingEvent = void(__fastcall*)(void*, void*, const void*);
        inline static HidingEvent hidingStartOriginal{}, hidingStopOriginal{};
        inline static std::atomic<Scene*> hidingOwner{};
        inline static std::atomic<DWORD> hidingOwnerThread{};
        bool hidingReady{}, hidingEnabled{};
        DWORD hidingThread{};
        ULONGLONG nextHidingPoll{}, nextHidingMethods{};
        unsigned hidingStarts{}, hidingMatches{}, hidingStops{};
        std::string hidingStatus = "off";
        const void* lootRevealed{};
        const void *rendererEnabled{}, *blendWeight{}, *setBlendWeight{};
        const void *copyMaterial{}, *setVector{}, *keyword{}, *inversePoint{};
        ULONGLONG lastTick{};
        Settings previousSettings;
        const void *cursorState{}, *cursorLock{}, *cursorVisible{}, *mouseCurrent{}, *keyboardCurrent{},
            *deviceEnabled{}, *disableDevice{}, *enableDevice{};
        Root capturedMouse, capturedKeyboard;
        bool inputCaptured{}, cursorWasVisible{};
        int savedCursorLock{};
        ULONGLONG nextScan{};
        SceneWork scanWork;
        bool wasEnabled{};
        std::string chamsError, dataStatus, renderPipeline = "unknown";
        std::shared_ptr<PreviewModel> playerPreview, vehiclePreview;
        std::string previewStatus, rigDescription;
        ULONGLONG nextPreview{};
        bool previewWasOpen{};
        aim::Runtime aimRuntime;
        bool aimWasFiring{};
        unsigned aimShot{};
        bool aimReady{};
        std::int64_t aimShotEnd{};
        unsigned aimFaults_{};
        ULONGLONG aimFaultUntil_{};
        int aimWriteMode_{};
        bool aimProbed{};
        std::string aimProbeText_;

        struct AimBodyId {
            std::int32_t value{};
            std::uint8_t type{};
            bool operator==(const AimBodyId&) const = default;
        };

        static_assert(sizeof(AimBodyId) == 8);
        using AimDirection = aim::Vec3(__fastcall*)(
            void*, void*, void*, void*, void*, void*, AimBodyId, float, float, float, void*, const void*);
        inline static AimDirection aimOriginal{};
        inline static Scene* aimHookOwner{};
        using AimParams = bool(__fastcall*)(void*, std::int64_t, void*, const void*);
        inline static AimParams aimParamsOriginal{};
        const void* aimParamsSet{};
        bool aimParamsReady{};

        struct AimLookAngles {
            float yaw{}, pitch{};
        };

        struct AimSavedInput {
            AimLookAngles look{};
            int offset{};
            bool changed{}, active{}, corrected{}, restoring{};
        };

        const void *aimInputLookSet{}, *aimInputOffsetSet{}, *aimInputChangedSet{};
        Root aimRestoreModel;
        bool aimNeedsRestore{};
        std::string aimInputError;
        const void* aimShotDirection{};
        aim::Vec3 aimShotValue{};
        AimBodyId aimLocalBody{};
        ULONGLONG aimShotAt{};
        bool aimShotValid{}, aimHookReady{};
        Root aimTargetRoot, aimTargetBone, aimTargetModel, aimTargetSimulation, aimCameraTransform;
        aim::Vec3 aimBoneOffset{};
        AimSettings aimShotSettings;
        float aimShotRange{};
        double aimShotChance{100.0};
        int aimTargetVehiclePart{-1};
        unsigned aimVehicleSeen{}, aimVehicleNative{}, aimVehicleSamples{};
        std::string aimVehicleError;
        Root aimBattleTime;
        unsigned aimVehicleExact{}, aimVehiclePredicted{};
        float aimVehicleLead{}, aimVehicleStep{};
        int aimVehicleOffset{}, aimVehiclePeriod{};
        std::string aimVehicleShotError;

        struct AimRequestedShot {
            aim::Vec3 point, camera, direction, offset;
            ULONGLONG at{};
            std::int64_t tick{-1};
            bool vehicle{};
            int part{-1};
        } aimRequestedShot;

        unsigned aimObservedMatches{}, aimObservedDifferent{};
        float aimObservedLook{}, aimObservedCamera{}, aimObservedMiss{}, aimObservedNativeMiss{},
            aimObservedTargetGap{};
        std::int64_t aimObservedTickDelta{};
        bool aimObservedMuzzle{}, aimObservedVehicle{}, aimObservedInterpolated{};
        std::string aimObservedError;
        using AimTrace = void(__fastcall*)(
            void*, void*, void*, const aim::Vec3*, const aim::Vec3*, float, float, AimBodyId, void*, const void*);
        inline static AimTrace aimTraceOriginal{};
        const void* aimTraceMethod{};
        bool aimTraceReady{}, aimTraceArmed{}, aimTraceInterpolated{};
        aim::Vec3 aimTraceBaseDirection{};
        unsigned aimTraceCalls{}, aimTraceTargets{}, aimTraceMovingCalls{}, aimTraceMovingTargets{};
        float aimTraceAngle{}, aimTraceMiss{}, aimTraceGap{};
        std::int64_t aimTraceTicks{};
        AimBodyId aimTraceClosest{};
        int aimTraceHitType{}, aimTraceSurface{};
        std::string aimTraceError;
        std::atomic<DWORD> aimThread{};
        std::atomic<unsigned> aimHookCalls{}, aimLocalCalls{}, aimParamsCalls{}, aimInputShots{}, aimAppliedCalls{},
            aimBlockedCalls{};
        std::string aimLastBlocker;
        const void *aimRaycast{}, *aimHitCollider{}, *aimTransformRoot{}, *aimLookSet{}, *aimReplicatedSet{},
            *aimTrigger{};
        const void *aimHitAt{}, *aimIsChild{};
        Root aimRayHits;
        int aimBushLayer = -1;
        using AimWorldUpdate = void(__fastcall*)(void*, const void*);
        inline static AimWorldUpdate aimWorldOriginal{};
        const void *aimWorldUpdate{}, *aimWorldHitBoxes{}, *aimGameRaycast{};
        bool aimWorldReady{};
        Root aimWorldUpdater, aimGameRayModel, aimPhysicsData, aimHitBoxesData, aimGameRayResult;
        std::map<void*, AimBodyId> aimBodies;
        unsigned aimWorldCalls{}, aimGameRayCalls{}, aimSurfaceCalls{}, aimSurfaceHits{};
        std::string aimWorldError;
        int aimTransparentMask{}, aimTransparentViewMask{}, aimGlassSurface = -1, aimArmoredGlassSurface = -1;
        unsigned aimTransparentHits{};
        void *aimHitClass{}, *aimLocalRoot{};
        Root aimLook, aimReplicated, aimInput;
        ULONGLONG aimNextMethods{}, aimClickAt{}, aimMouseUp{};
        using SprintDirection = bool(__fastcall*)(void*, bool, bool, const void*);
        inline static SprintDirection sprintDirectionOriginal{};
        Root sprintUpdater, sprintInput, sprintIntention, sprintEnable, sprintDisable, sprintShotInput, sprintShotLock,
            sprintShotIntention;

        struct SprintTiming {
            Root model;
            void* field{};
            std::int64_t duration{};
            bool changed{};
        };

        std::array<SprintTiming, 2> sprintTiming;
        void (*sprintFieldSet)(void*, void*, void*){};
        const void *sprintIntentionSet{}, *sprintInputSet{}, *sprintStopTransition{};
        bool sprintReady{}, sprintEnabled{}, sprintAuto{}, sprintRestoreLook{};
        DWORD sprintThread{};
        ULONGLONG sprintHeartbeat{}, sprintCaptureAt{}, sprintRetryAt{};
        unsigned sprintRequests{}, sprintInputs{};
        std::string sprintStatus = "off";

        struct SprintSavedInput {
            AimLookAngles look{};
            bool changed{}, active{}, aligned{};
        };

        bool SprintActive() const {
            DWORD process{};
            GetWindowThreadProcessId(GetForegroundWindow(), &process);
            return sprintEnabled && GetCurrentThreadId() == sprintThread && GetTickCount64() - sprintHeartbeat < 250 &&
                   process == GetCurrentProcessId();
        }

        void SprintRestoreTiming(SprintTiming& timing) {
            if (timing.changed && timing.model.Get() && sprintFieldSet) {
                void* value = api.field_get_value_object(timing.field, timing.model.Get());
                if (value && api.Value<std::int64_t>(value) == 0)
                    sprintFieldSet(timing.model.Get(), timing.field, &timing.duration);
            }
            timing.model.Reset();
            timing.field = nullptr;
            timing.changed = false;
        }

        void SprintTimingFor(SprintTiming& timing, void* model) {
            if (model == timing.model.Get())
                return;
            SprintRestoreTiming(timing);
            if (!model)
                return;
            void* field = api.class_get_field_from_name(api.object_get_class(model), "_transitionTime");
            void* value = field ? api.field_get_value_object(field, model) : nullptr;
            if (!value || std::strcmp(api.class_get_name(api.object_get_class(value)), "Int64"))
                throw std::runtime_error("Sprint transition layout unavailable");
            const auto duration = api.Value<std::int64_t>(value);
            if (duration < 0 || duration > 60000)
                throw std::runtime_error("Unexpected sprint transition duration");
            timing.model = Root(api, model);
            timing.field = field;
            timing.duration = duration;
            if (duration) {
                std::int64_t immediate = 0;
                sprintFieldSet(model, field, &immediate);
                timing.changed = true;
            }
        }

        bool SprintCombatInput(void* input) {
            void *held = api.Get(sprintShotInput.Get(), "get_IsTriggered"),
                 *locked = api.Get(sprintShotLock.Get(), "get_IsShotInputTriggered");
            if ((!held && !locked) || api.Value<bool>(held) || api.Value<bool>(locked))
                return true;
            return api.Value<bool>(api.Get(sprintShotIntention.Get(), "get_IsSet")) ||
                   api.Value<bool>(api.Get(input, "get_IsShot")) ||
                   api.Value<bool>(api.Get(input, "get_TargetAiming")) ||
                   api.Value<bool>(api.Get(api.Member(localModel.Get(), "FireModel"), "get_IsInProcess"));
        }

        void SprintYieldInput(void* input) {
            for (auto& timing : sprintTiming)
                SprintRestoreTiming(timing);
            if (sprintIntention.Get() && api.Value<bool>(api.Get(sprintIntention.Get(), "get_Value"))) {
                bool value = false;
                api.Call(sprintIntentionSet, sprintIntention.Get(), {&value});
            }
            if (input && sprintEnable.Get() && api.Get(input, "get_SprintInput") == sprintEnable.Get())
                api.Call(sprintInputSet, input, {sprintDisable.Get()});
        }

        void SprintReset() {
            sprintEnabled = false;
            sprintAuto = false;
            for (auto& timing : sprintTiming)
                SprintRestoreTiming(timing);
            if (sprintIntention.Get() && sprintIntentionSet) {
                bool value = false;
                api.Call(sprintIntentionSet, sprintIntention.Get(), {&value});
            }
            if (sprintInput.Get() && sprintInputSet && sprintDisable.Get())
                api.Call(sprintInputSet, sprintInput.Get(), {sprintDisable.Get()});
            sprintUpdater.Reset();
            sprintIntention.Reset();
            sprintCaptureAt = 0;
        }

        template <class Function> void SprintHook(const void* method, Function callback, Function& original) {
            if (!method)
                throw std::runtime_error("Sprint method unavailable");
            void* code = *reinterpret_cast<void* const*>(method);
            if (!code)
                throw std::runtime_error("Sprint code unavailable");
            const auto created =
                MH_CreateHook(code, reinterpret_cast<void*>(callback), reinterpret_cast<void**>(&original));
            if (created != MH_OK && !(created == MH_ERROR_ALREADY_CREATED && original))
                throw std::runtime_error("Cannot install sprint input hook");
            const auto enabled = MH_EnableHook(code);
            if (enabled != MH_OK && enabled != MH_ERROR_ENABLED)
                throw std::runtime_error("Cannot enable sprint input hook");
        }

        bool SprintMethods() {
            if (sprintReady)
                return true;
            const auto initialized = MH_Initialize();
            if (initialized != MH_OK && initialized != MH_ERROR_ALREADY_INITIALIZED)
                throw std::runtime_error("Sprint hook initialization failed");
            auto* input = api.Class("Models.Prediction.BattleInput", "BattleInputModel");
            aimParamsSet = api.Method(input, "TryGetInputData", 2, "System.Int64");
            aimInputLookSet = api.Method(input, "set_LookDirection", 1, "System.Numerics.Vector2");
            aimInputChangedSet = api.Method(input, "set_IsLookDirectionChanged", 1, "System.Boolean");
            sprintInputSet = api.Method(input, "set_SprintInput", 1);
            sprintIntentionSet =
                api.Method(api.Class("Game.Battle.Inputs", "InputIntentionModel"), "set_Value", 1, "System.Boolean");
            sprintStopTransition = api.Method(api.Class("Models.Models.Sprint", "SprintModel"), "StopTransition", 0);
            sprintFieldSet = api.Symbol<decltype(sprintFieldSet)>("il2cpp_field_set_value");
            auto* description = api.Class("Models.References.Input", "SprintInputDescription");
            api.runtime_class_init(description);
            const void *enable = api.Method(description, "get_Enable", 0, nullptr, false),
                       *disable = api.Method(description, "get_Disable", 0, nullptr, false);
            sprintEnable = Root(api, api.TryCall(enable));
            sprintDisable = Root(api, api.TryCall(disable));
            if (!sprintEnable.Get() || !sprintDisable.Get())
                return false;
            SprintHook(aimParamsSet, &AimParamsHook, aimParamsOriginal);
            aimParamsReady = true;
            aimHookOwner = this;
            SprintHook(api.Method(api.Class("Game.Battle.Inputs", "SprintInputUpdater"),
                                  "IsSprintTargetStateCheckDirection",
                                  2),
                       &SprintDirectionHook,
                       sprintDirectionOriginal);
            sprintReady = true;
            return true;
        }

        bool SprintDirectionFor(void* updater, bool triggered, bool interrupted, bool& handled) {
            if (api.Field(updater, "_battleEntitiesModel") != entities.Get() || !localModel.Get())
                return false;
            void *input = api.Field(updater, "_battleInputModel"),
                 *intention = api.Field(updater, "_sprintIntentionModel");
            if (!input || !intention)
                return false;
            if (sprintInput.Get() != input) {
                sprintInput = Root(api, input);
                sprintRestoreLook = false;
            }
            if (sprintUpdater.Get() != updater)
                sprintUpdater = Root(api, updater);
            if (sprintIntention.Get() != intention)
                sprintIntention = Root(api, intention);
            void* shotLock = api.Field(updater, "_shotInputLockModel");
            if (shotLock && sprintShotLock.Get() != shotLock)
                sprintShotLock = Root(api, shotLock);
            sprintCaptureAt = GetTickCount64();
            ++sprintRequests;
            handled = true;
            if (SprintCombatInput(input)) {
                SprintYieldInput(input);
                return false;
            }
            void* move = api.Get(api.Field(updater, "_moveModel"), "get_Move");
            return (sprintAuto || triggered) && !interrupted && move && sprint::Moving(api.Value<sprint::Vector>(move));
        }

        bool SprintDirectionGuarded(void* updater, bool triggered, bool interrupted, bool& handled) {
            __try {
                return SprintDirectionFor(updater, triggered, interrupted, handled);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                sprintEnabled = false;
                return false;
            }
        }

        static bool __fastcall SprintDirectionHook(void* self, bool triggered, bool interrupted, const void* method) {
            Scene* owner = aimHookOwner;
            if (owner && owner->SprintActive())
                try {
                    bool handled = false;
                    const bool result = owner->SprintDirectionGuarded(self, triggered, interrupted, handled);
                    if (handled)
                        return result;
                } catch (const std::exception& error) {
                    owner->sprintStatus = error.what();
                    owner->sprintEnabled = false;
                }
            return sprintDirectionOriginal(self, triggered, interrupted, method);
        }

        void SprintRestoreInput(void* input, SprintSavedInput& saved, bool sent) {
            if (!saved.active)
                return;
            try {
                api.Call(aimInputLookSet, input, {&saved.look});
                api.Call(aimInputChangedSet, input, {&saved.changed});
                if (sent)
                    sprintRestoreLook = saved.aligned;
                saved.active = false;
            } catch (const std::exception& error) {
                sprintStatus = error.what();
                sprintEnabled = false;
            }
        }

        void SprintPrepareInput(void* input, SprintSavedInput& saved) {
            if (input != sprintInput.Get() || GetCurrentThreadId() != sprintThread)
                return;
            const bool active = SprintActive(), combat = active && SprintCombatInput(input);
            if (combat)
                SprintYieldInput(input);
            bool align = active && !combat && GetTickCount64() - sprintCaptureAt < 250 && sprintIntention.Get() &&
                         api.Value<bool>(api.Get(sprintIntention.Get(), "get_Value"));
            float yaw{};
            void* move = api.Get(input, "get_MoveDirection");
            align = align && move && sprint::Heading(api.Value<sprint::Vector>(move), yaw);
            if (!align && !sprintRestoreLook)
                return;
            void *look = api.Get(input, "get_LookDirection"), *changed = api.Get(input, "get_IsLookDirectionChanged");
            if (!look || !changed)
                return;
            saved.look = api.Value<AimLookAngles>(look);
            saved.changed = api.Value<bool>(changed);
            saved.active = true;
            saved.aligned = align;
            if (align) {
                AimLookAngles next{yaw, saved.look.pitch};
                api.Call(aimInputLookSet, input, {&next});
                ++sprintInputs;
            }
            bool force = true;
            api.Call(aimInputChangedSet, input, {&force});
        }

        void SprintPrepareSafe(void* input, SprintSavedInput& saved) {
            try {
                SprintPrepareInput(input, saved);
            } catch (const std::exception& error) {
                sprintStatus = error.what();
                sprintEnabled = false;
                SprintRestoreInput(input, saved, false);
            }
        }

        bool SprintPrepareGuarded(void* input, SprintSavedInput& saved) {
            __try {
                SprintPrepareSafe(input, saved);
                return saved.active;
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                sprintEnabled = false;
                return saved.active;
            }
        }

        void SprintTick(const Settings& settings) {
            sprintThread = GetCurrentThreadId();
            sprintHeartbeat = GetTickCount64();
            DWORD process{};
            GetWindowThreadProcessId(GetForegroundWindow(), &process);
            if (!settings.omniSprint || settings.menuOpen || !localModel.Get() || process != GetCurrentProcessId()) {
                if (sprintEnabled || sprintUpdater.Get())
                    SprintReset();
                sprintStatus = settings.omniSprint ? "paused" : "off";
                return;
            }
            if (sprintHeartbeat < sprintRetryAt)
                return;
            try {
                if (!SprintMethods()) {
                    sprintStatus = "waiting for sprint input descriptions";
                    sprintRetryAt = sprintHeartbeat + 2000;
                    return;
                }
                sprintAuto = settings.omniAutoSprint;
                sprintEnabled = true;
                if (SprintCombatInput(sprintInput.Get())) {
                    SprintYieldInput(sprintInput.Get());
                    sprintStatus = "yielding to combat input";
                    return;
                }
                void* localSprint = api.Member(api.Member(localModel.Get(), "PrivateModel"), "SprintModel");
                if (!localSprint)
                    throw std::runtime_error("Waiting for local sprint model");
                SprintTimingFor(sprintTiming[0], localSprint);
                void* predictedSprint{};
                for (const auto& [key, info] : details) {
                    static_cast<void>(key);
                    if (info.local && info.simulated.Get()) {
                        predictedSprint = api.Member(api.Member(info.simulated.Get(), "PrivateModel"), "SprintModel");
                        break;
                    }
                }
                SprintTimingFor(sprintTiming[1], predictedSprint == localSprint ? nullptr : predictedSprint);
                for (auto& timing : sprintTiming)
                    if (timing.model.Get() && api.Value<bool>(api.Get(timing.model.Get(), "get_IsInTransition")))
                        api.Call(sprintStopTransition, timing.model.Get());
                sprintStatus = sprintCaptureAt && sprintHeartbeat - sprintCaptureAt < 250
                                   ? "active"
                                   : "waiting for movement input";
            } catch (const std::exception& error) {
                SprintReset();
                sprintStatus = error.what();
                sprintRetryAt = sprintHeartbeat + 2000;
            }
        }

        std::vector<std::pair<Point, Point>> Skeleton(void* owner) {
            if (!owner || !Alive(owner))
                return {};
            auto& info = details[owner];
            void *animation = api.Member(owner, "AnimationView"), *animator = api.Member(animation, "Animator");
            if (!Alive(animator)) {
                if (rigDescription.empty())
                    rigDescription =
                        std::string("rig unavailable: animation=") +
                        (animation ? api.class_get_name(api.object_get_class(animation)) : "null") +
                        " animator=" + (animator ? api.class_get_name(api.object_get_class(animator)) : "null");
                return {};
            }
            if (info.rig.Get() != animator) {
                for (auto& bone : info.bones)
                    bone.Reset();
                info.rig = Root(api, animator);
                void* human = api.Get(animator, "get_isHuman");
                if (human && api.Value<bool>(human)) {
                    const auto getBone = api.Method(api.object_get_class(animator), "GetBoneTransform", 1);
                    constexpr int ids[]{0, 8, 10, 13, 15, 17, 14, 16, 18, 1, 3, 5, 2, 4, 6};
                    for (size_t i = 0; i < info.bones.size(); ++i) {
                        int id = ids[i];
                        info.bones[i] = Root(api, api.Call(getBone, animator, {&id}));
                    }
                    if (!info.bones[1].Get()) {
                        int spine = 7;
                        info.bones[1] = Root(api, api.Call(getBone, animator, {&spine}));
                    }
                }
                if (!info.bones[0].Get()) {
                    bool inactive = false, typed = false, recursive = true, reverse = false;
                    Root transforms(
                        api,
                        api.Call(children,
                                 api.Call(getGameObject, owner),
                                 {api.type_get_object(api.class_get_type(api.Class("UnityEngine", "Transform"))),
                                  &typed,
                                  &recursive,
                                  &inactive,
                                  &reverse,
                                  nullptr}));
                    std::map<std::string, void*> names;
                    for (void* bone : api.Elements(transforms.Get())) {
                        std::string raw = api.Text(api.Get(bone, "get_name")), name;
                        const auto colon = raw.find_last_of(':');
                        if (colon != std::string::npos)
                            raw.erase(0, colon + 1);
                        for (char c : raw) {
                            if (c >= 'A' && c <= 'Z')
                                c = static_cast<char>(c - 'A' + 'a');
                            if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))
                                name += c;
                        }
                        for (const char* prefix : {"bip001", "bip01", "bip02", "mixamorig"})
                            if (name.starts_with(prefix))
                                name.erase(0, std::strlen(prefix));
                        names.try_emplace(name, bone);
                    }
                    const std::initializer_list<const char*> aliases[]{
                        {"mspine1jnt", "hips", "pelvis", "hip"},
                        {"mspine3jnt", "chest", "upperchest", "spine2", "spine3", "spine1", "spine"},
                        {"mhead1jnt", "head"},
                        {"larm1jnt", "leftupperarm", "leftarm", "upperarml", "armupperl", "lupperarm"},
                        {"larm2jnt", "leftlowerarm", "leftforearm", "lowerarml", "forearml", "armlowerl", "lforearm"},
                        {"larm3jnt", "lefthand", "handl", "lhand"},
                        {"rarm1jnt", "rightupperarm", "rightarm", "upperarmr", "armupperr", "rupperarm"},
                        {"rarm2jnt", "rightlowerarm", "rightforearm", "lowerarmr", "forearmr", "armlowerr", "rforearm"},
                        {"rarm3jnt", "righthand", "handr", "rhand"},
                        {"lleg1jnt", "leftupperleg", "leftupleg", "thighl", "legupperl", "lthigh"},
                        {"lleg2jnt", "leftlowerleg", "leftleg", "calfl", "leglowerl", "lcalf"},
                        {"lleg3jnt", "leftfoot", "footl", "anklel", "lfoot"},
                        {"rleg1jnt", "rightupperleg", "rightupleg", "thighr", "legupperr", "rthigh"},
                        {"rleg2jnt", "rightlowerleg", "rightleg", "calfr", "leglowerr", "rcalf"},
                        {"rleg3jnt", "rightfoot", "footr", "ankler", "rfoot"}};
                    for (size_t i = 0; i < info.bones.size(); ++i)
                        for (const char* alias : aliases[i])
                            if (auto found = names.find(alias); found != names.end()) {
                                info.bones[i] = Root(api, found->second);
                                break;
                            }
                    if (rigDescription.empty())
                        rigDescription = "rig " +
                                         std::to_string(std::count_if(info.bones.begin(),
                                                                      info.bones.end(),
                                                                      [](const auto& value) {
                                                                          return value.Get() != nullptr;
                                                                      })) +
                                         "/15";
                }
            }
            std::array<Point, 15> points{};
            std::array<bool, 15> valid{};
            for (size_t i = 0; i < points.size(); ++i)
                if (Alive(info.bones[i].Get())) {
                    points[i] = api.Value<Point>(api.Call(position, info.bones[i].Get()));
                    valid[i] = std::isfinite(points[i].x) && std::isfinite(points[i].y) && std::isfinite(points[i].z);
                }
            constexpr std::pair<size_t, size_t> links[]{{0, 1},
                                                        {1, 2},
                                                        {1, 3},
                                                        {3, 4},
                                                        {4, 5},
                                                        {1, 6},
                                                        {6, 7},
                                                        {7, 8},
                                                        {0, 9},
                                                        {9, 10},
                                                        {10, 11},
                                                        {0, 12},
                                                        {12, 13},
                                                        {13, 14}};
            std::vector<std::pair<Point, Point>> result;
            for (const auto& [a, b] : links)
                if (valid[a] && valid[b])
                    result.emplace_back(points[a], points[b]);
            return result;
        }

        std::shared_ptr<PreviewModel> CapturePreview(void* owner, bool vehicle) {
            auto result = std::make_shared<PreviewModel>();
            result->minimum = {1e20f, 1e20f, 1e20f};
            result->maximum = {-1e20f, -1e20f, -1e20f};
            result->name = vehicle ? details[owner].name : "Player";
            result->weapon = vehicle ? "" : details[owner].weapon;
            void* ownerTransform = api.Call(transform, owner);
            const auto inverse = api.Value<std::array<float, 16>>(api.Get(ownerTransform, "get_worldToLocalMatrix"));
            const auto point = [](const std::array<float, 16>& m, Point p, float w) {
                return Point{m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12] * w,
                             m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13] * w,
                             m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14] * w};
            };
            if (!vehicle)
                try {
                    for (const auto& [a, b] : Skeleton(owner))
                        result->bones.emplace_back(point(inverse, a, 1), point(inverse, b, 1));
                } catch (const std::exception&) {}
            bool inactive = false, typed = false, recursive = true, reverse = false;
            Root renderers(api,
                           api.Call(children,
                                    api.Call(getGameObject, owner),
                                    {api.type_get_object(api.class_get_type(api.Class("UnityEngine", "Renderer"))),
                                     &typed,
                                     &recursive,
                                     &inactive,
                                     &reverse,
                                     nullptr}));
            std::map<void*, bool> previewLods;
            Root lodGroups(api,
                           api.Call(children,
                                    api.Call(getGameObject, owner),
                                    {api.type_get_object(api.class_get_type(api.Class("UnityEngine", "LODGroup"))),
                                     &typed,
                                     &recursive,
                                     &inactive,
                                     &reverse,
                                     nullptr}));
            const auto arrayElement = api.Method(api.Class("System", "Array"), "GetValue", 1, "System.Int32");
            for (void* group : api.Elements(lodGroups.Get())) {
                Root levels(api, api.Get(group, "GetLODs"));
                if (!levels.Get())
                    continue;
                const auto count = std::min(api.array_length(levels.Get()), 32u);
                for (unsigned index = 0; index < count; ++index) {
                    int level = static_cast<int>(index);
                    Root lod(api, api.Call(arrayElement, levels.Get(), {&level}));
                    for (void* renderer : api.Elements(api.Member(lod.Get(), "renderers")))
                        previewLods[renderer] = previewLods[renderer] || index == 0;
                }
            }
            size_t total{};
            for (void* renderer : api.Elements(renderers.Get())) {
                if (!Alive(renderer) || visibilityRenderers.contains(renderer))
                    continue;
                void* enabled = api.Get(renderer, "get_enabled");
                if (enabled && !api.Value<bool>(enabled))
                    continue;
                if (const auto lod = previewLods.find(renderer); lod != previewLods.end() && !lod->second)
                    continue;
                void* source = api.Get(renderer, "get_sharedMesh");
                Root baked;
                const bool skinned = source != nullptr;
                if (!source) {
                    void* object = api.Call(getGameObject, renderer);
                    const auto component =
                        api.Method(api.object_get_class(object), "GetComponent", 1, "System.Type", false);
                    if (component)
                        source = api.Get(
                            api.Call(component,
                                     object,
                                     {api.type_get_object(api.class_get_type(api.Class("UnityEngine", "MeshFilter")))}),
                            "get_sharedMesh");
                }
                if (!Alive(source))
                    continue;
                Root originals(api, api.Call(getMaterials, renderer));
                if (auto found = meshes.find(renderer); found != meshes.end())
                    originals = Root(api, found->second.original.Get());
                if (auto found = foregroundMeshes.find(renderer); found != foregroundMeshes.end())
                    originals = Root(api, found->second.original.Get());
                const auto materials = api.Elements(originals.Get());
                std::vector<bool> visibleParts(materials.size(), true);
                bool anyPart = false;
                for (size_t i = 0; i < materials.size(); ++i) {
                    void* original = materials[i];
                    std::string label = api.Text(api.Get(renderer, "get_name")) + " " +
                                        api.Text(api.Get(source, "get_name")) + " " +
                                        api.Text(api.Get(original, "get_name")) + " " +
                                        api.Text(api.Get(api.Get(original, "get_shader"), "get_name"));
                    for (char& c : label)
                        if (c >= 'A' && c <= 'Z')
                            c = static_cast<char>(c - 'A' + 'a');
                    for (const char* token :
                         {"hidden/", "shadow", "occlud", "collider", "collision", "invisible", "volume"})
                        if (label.find(token) != std::string::npos)
                            visibleParts[i] = false;
                    anyPart = anyPart || visibleParts[i];
                }
                if (!anyPart)
                    continue;
                if (skinned) {
                    void* meshClass = api.Class("UnityEngine", "Mesh");
                    baked = Root(api, api.object_new(meshClass));
                    api.Call(api.Method(meshClass, ".ctor", 0), baked.Get());
                    bool useScale = false;
                    api.Call(api.Method(rendererClass, "BakeMesh", 2), renderer, {baked.Get(), &useScale});
                    source = baked.Get();
                }
                try {
                    const auto sourceClass = api.object_get_class(source);
                    const int count = api.Value<int>(api.Get(source, "get_vertexCount"));
                    if (count <= 0 || count > 500000 || total + static_cast<size_t>(count) > 750000)
                        throw std::runtime_error("Preview geometry exceeds limit");
                    std::vector<PreviewVertex> vertices(static_cast<size_t>(count));
                    const bool readable = api.Value<bool>(api.Get(source, "get_isReadable"));
                    if (readable) {
                        const auto positions = api.Packed<Point>(api.Get(source, "get_vertices")),
                                   normals = api.Packed<Point>(api.Get(source, "get_normals"));

                        struct Uv {
                            float x, y;
                        };

                        const auto uv = api.Packed<Uv>(api.Get(source, "get_uv"));
                        const auto colors = api.Packed<unsigned>(api.Get(source, "get_colors32"));
                        if (positions.size() != vertices.size())
                            throw std::runtime_error("Preview positions are unavailable");
                        for (size_t i = 0; i < vertices.size(); ++i) {
                            vertices[i].position = positions[i];
                            vertices[i].normal = i < normals.size() ? normals[i] : Point{0.f, 1.f, 0.f};
                            if (i < uv.size()) {
                                vertices[i].u = uv[i].x;
                                vertices[i].v = uv[i].y;
                            }
                            if (i < colors.size())
                                vertices[i].color = colors[i];
                        }
                    } else {
                        std::map<int, std::vector<unsigned char>> streams;
                        bool geometryReady = true;
                        const int bufferCount = api.Value<int>(api.Get(source, "get_vertexBufferCount"));
                        for (int attribute : {0, 1, 3, 4}) {
                            const auto has = api.Method(sourceClass, "HasVertexAttribute", 1);
                            if (!api.Value<bool>(api.Call(has, source, {&attribute})))
                                continue;
                            const auto integer = [&](const char* method) {
                                return api.Value<int>(
                                    api.Call(api.Method(sourceClass, method, 1), source, {&attribute}));
                            };
                            int stream = integer("GetVertexAttributeStream");
                            const int offset = integer("GetVertexAttributeOffset"),
                                      format = integer("GetVertexAttributeFormat"),
                                      dimension = integer("GetVertexAttributeDimension");
                            if (stream < 0 || stream >= bufferCount) {
                                geometryReady = false;
                                break;
                            }
                            const int stride = api.Value<int>(
                                api.TryCall(api.Method(sourceClass, "GetVertexBufferStride", 1), source, {&stream}));
                            if (stride <= 0 || offset < 0 || dimension < 2 || format < 0 || format > 3) {
                                geometryReady = false;
                                break;
                            }
                            if (!streams.contains(stream)) {
                                void* native = api.Value<void*>(api.TryCall(
                                    api.Method(sourceClass, "GetNativeVertexBufferPtr", 1), source, {&stream}));
                                if (!native) {
                                    geometryReady = false;
                                    break;
                                }
                                streams.emplace(stream, mesh_io::Read(static_cast<ID3D11Buffer*>(native)));
                            }
                            const auto& bytes = streams.at(stream);
                            const size_t componentSize = format == 0 ? 4u : format == 1 ? 2u : 1u;
                            for (size_t i = 0; i < vertices.size(); ++i) {
                                const size_t base = i * static_cast<size_t>(stride) + static_cast<size_t>(offset);
                                float value[4]{0, 0, 0, 1};
                                for (int c = 0; c < std::min(dimension, 4); ++c)
                                    value[c] = mesh_io::Component(
                                        bytes, base + static_cast<size_t>(c) * componentSize, format);
                                if (attribute == 0)
                                    vertices[i].position = {value[0], value[1], value[2]};
                                else if (attribute == 1)
                                    vertices[i].normal = {value[0], value[1], value[2]};
                                else if (attribute == 3) {
                                    vertices[i].color = 0;
                                    for (unsigned c = 0; c < 4; ++c)
                                        vertices[i].color |=
                                            static_cast<unsigned>(std::lround(std::clamp(value[c], 0.f, 1.f) * 255.f))
                                            << (c * 8);
                                } else {
                                    vertices[i].u = value[0];
                                    vertices[i].v = value[1];
                                }
                            }
                        }
                        if (!geometryReady) {
                            if (Alive(baked.Get()))
                                api.Call(destroy, nullptr, {baked.Get()});
                            continue;
                        }
                    }
                    const auto matrix = api.Value<std::array<float, 16>>(
                        api.Get(api.Call(transform, renderer), "get_localToWorldMatrix"));
                    for (auto& vertex : vertices) {
                        vertex.position = point(inverse, point(matrix, vertex.position, 1.f), 1.f);
                        vertex.normal = point(inverse, point(matrix, vertex.normal, 0.f), 0.f);
                    }
                    const int subCount = api.Value<int>(api.Get(source, "get_subMeshCount"));
                    std::vector<unsigned char> indices;
                    if (!readable)
                        indices = mesh_io::Read(
                            static_cast<ID3D11Buffer*>(api.Value<void*>(api.Get(source, "GetNativeIndexBufferPtr"))));
                    for (int sub = 0; sub < std::min(subCount, 64); ++sub) {
                        if (!visibleParts[std::min(static_cast<size_t>(sub), visibleParts.size() - 1)])
                            continue;
                        PreviewMesh mesh;
                        mesh.vertices = vertices;
                        if (readable) {
                            bool baseVertex = true;
                            mesh.indices = api.Packed<unsigned>(api.Call(
                                api.Method(sourceClass, "GetIndices", 2, "System.Int32"), source, {&sub, &baseVertex}));
                        } else {
                            Root descriptor(api, api.Call(api.Method(sourceClass, "GetSubMesh", 1), source, {&sub}));
                            const int first = static_cast<int>(api.Number(api.Member(descriptor.Get(), "indexStart"))),
                                      length = static_cast<int>(api.Number(api.Member(descriptor.Get(), "indexCount"))),
                                      base = static_cast<int>(api.Number(api.Member(descriptor.Get(), "baseVertex")));
                            const size_t size = api.Value<int>(api.Get(source, "get_indexFormat")) == 0 ? 2u : 4u;
                            if (first < 0 || length <= 0 || length > 2000000 ||
                                static_cast<size_t>(first + length) * size > indices.size())
                                continue;
                            for (int i = 0; i < length; ++i) {
                                unsigned value{};
                                std::memcpy(&value, indices.data() + static_cast<size_t>(first + i) * size, size);
                                mesh.indices.push_back(value + static_cast<unsigned>(std::max(base, 0)));
                            }
                        }
                        if (mesh.indices.empty() || mesh.indices.size() % 3 != 0 ||
                            std::any_of(mesh.indices.begin(), mesh.indices.end(), [&](unsigned i) {
                                return i >= vertices.size();
                            }))
                            continue;
                        for (unsigned index : mesh.indices) {
                            const auto& p = mesh.vertices[index].position;
                            result->minimum = {std::min(result->minimum.x, p.x),
                                               std::min(result->minimum.y, p.y),
                                               std::min(result->minimum.z, p.z)};
                            result->maximum = {std::max(result->maximum.x, p.x),
                                               std::max(result->maximum.y, p.y),
                                               std::max(result->maximum.z, p.z)};
                        }
                        void* original = materials.empty()
                                             ? nullptr
                                             : materials[std::min(static_cast<size_t>(sub), materials.size() - 1)];
                        for (const char* property :
                             {"_BaseColor", "_Color", "_MainColor", "_FrontGlassColor", "_LightColor"})
                            if (Alive(original) &&
                                api.Value<bool>(api.Call(hasProperty, original, {api.string_new(property)}))) {
                                void* tint = api.Call(api.Method(materialClass, "GetColor", 1, "System.String"),
                                                      original,
                                                      {api.string_new(property)});
                                if (tint) {
                                    const auto color = api.Value<std::array<float, 4>>(tint);
                                    std::copy(color.begin(), color.end(), mesh.color);
                                }
                                break;
                            }
                        void* texture = api.Get(original, "get_mainTexture");
                        std::string textureProperty;
                        Root properties(api, api.Get(original, "GetTexturePropertyNames"));
                        Root block, indexedBlock;
                        void* blockType = api.Class("UnityEngine", "MaterialPropertyBlock");
                        const auto blockGetter = api.Method(
                                       api.object_get_class(renderer), "GetPropertyBlock", 1, nullptr, false),
                                   indexedGetter = api.Method(
                                       api.object_get_class(renderer), "GetPropertyBlock", 2, nullptr, false);
                        if (blockGetter) {
                            block = Root(api, api.object_new(blockType));
                            api.Call(api.Method(blockType, ".ctor", 0), block.Get());
                            api.Call(blockGetter, renderer, {block.Get()});
                        }
                        if (indexedGetter) {
                            indexedBlock = Root(api, api.object_new(blockType));
                            api.Call(api.Method(blockType, ".ctor", 0), indexedBlock.Get());
                            api.Call(indexedGetter, renderer, {indexedBlock.Get(), &sub});
                        }
                        const auto propertyId = api.Method(api.Class("UnityEngine", "Shader"), "PropertyToID", 1);
                        float area = texture ? api.Number(api.Get(texture, "get_width")) *
                                                   api.Number(api.Get(texture, "get_height"))
                                             : 0;
                        int textureRank = texture ? 1 : 0;
                        for (void* property : api.Elements(properties.Get())) {
                            const auto name = api.Text(property);
                            std::string lower = name;
                            for (char& c : lower)
                                if (c >= 'A' && c <= 'Z')
                                    c = static_cast<char>(c - 'A' + 'a');
                            void* candidate = api.Call(
                                api.Method(materialClass, "GetTexture", 1, "System.String"), original, {property});
                            int id = api.Value<int>(api.Call(propertyId, nullptr, {property}));
                            for (void* overrides : {block.Get(), indexedBlock.Get()})
                                if (overrides &&
                                    api.Value<bool>(api.Call(api.Method(blockType, "HasTexture", 1), overrides, {&id})))
                                    candidate = api.Call(api.Method(blockType, "GetTexture", 1), overrides, {&id});
                            const float candidateArea = candidate ? api.Number(api.Get(candidate, "get_width")) *
                                                                        api.Number(api.Get(candidate, "get_height"))
                                                                  : 0;
                            const int rank =
                                lower == "_basemap"                                                          ? 6
                                : lower == "_maintex"                                                        ? 5
                                : lower == "_basecolormap"                                                   ? 4
                                : (lower == "_albedomap" || lower == "_albedo")                              ? 3
                                : (lower == "_diffusemap" || lower == "_diffusetex" || lower == "_colormap") ? 2
                                                                                                             : 0;
                            if (candidate && rank > 0 &&
                                (rank > textureRank || (rank == textureRank && candidateArea > area))) {
                                texture = candidate;
                                textureProperty = name;
                                area = candidateArea;
                                textureRank = rank;
                            }
                        }
                        if (!textureProperty.empty()) {
                            void* property = api.string_new(textureProperty.c_str());
                            const auto uvScale = api.Value<std::array<float, 2>>(
                                           api.Call(api.Method(materialClass, "GetTextureScale", 1, "System.String"),
                                                    original,
                                                    {property})),
                                       uvOffset = api.Value<std::array<float, 2>>(
                                           api.Call(api.Method(materialClass, "GetTextureOffset", 1, "System.String"),
                                                    original,
                                                    {property}));
                            for (auto& vertex : mesh.vertices) {
                                vertex.u = vertex.u * uvScale[0] + uvOffset[0];
                                vertex.v = vertex.v * uvScale[1] + uvOffset[1];
                            }
                        }
                        if (texture) {
                            void* pointer = api.Get(texture, "GetNativeTexturePtr");
                            if (pointer)
                                mesh.texture = static_cast<ID3D11Resource*>(api.Value<void*>(pointer));
                            else {
                                using NativeTexture = void* (*)(void*);
                                static const auto native = reinterpret_cast<NativeTexture>(
                                    api.resolve_icall("UnityEngine.Texture::GetNativeTexturePtr_Injected"));
                                void* cached = api.Get(texture, "GetCachedPtr");
                                if (native && cached) {
                                    void* object = api.Value<void*>(cached);
                                    if (object)
                                        mesh.texture = static_cast<ID3D11Resource*>(native(object));
                                }
                            }
                        }
                        const auto shaderName = api.Text(api.Get(api.Get(original, "get_shader"), "get_name"));
                        if (shaderName.find("Kefir") != std::string::npos)
                            for (auto& vertex : mesh.vertices)
                                vertex.color = 0xffffffffu;
                        if (shaderName.find("Kefir_Vehicle_Glass") != std::string::npos)
                            mesh.texture.Reset();
                        if (block.Get())
                            api.Get(block.Get(), "Dispose");
                        if (indexedBlock.Get())
                            api.Get(indexedBlock.Get(), "Dispose");
                        result->meshes.push_back(std::move(mesh));
                    }
                    total += vertices.size();
                } catch (...) {
                    if (baked.Get())
                        api.Call(destroy, nullptr, {baked.Get()});
                    throw;
                }
                if (baked.Get())
                    api.Call(destroy, nullptr, {baked.Get()});
            }
            if (result->meshes.empty())
                throw std::runtime_error("Waiting for visible model geometry");
            result->materials = "textures " +
                                std::to_string(std::count_if(result->meshes.begin(),
                                                             result->meshes.end(),
                                                             [](const PreviewMesh& mesh) {
                                                                 return mesh.texture != nullptr;
                                                             })) +
                                "/" + std::to_string(result->meshes.size());
            return result;
        }

        void UpdatePreview(const Settings& settings, Frame& frame, ULONGLONG now) {
            if (settings.previewOpen && !previewWasOpen)
                nextPreview = now + 400;
            previewWasOpen = settings.previewOpen;
            if (settings.previewOpen && now >= nextPreview) {
                nextPreview = now + 2000;
                const bool vehicle = settings.previewSubject == 2;
                auto& snapshot = vehicle ? vehiclePreview : playerPreview;
                if (!snapshot || (!vehicle && (snapshot->weapon.empty() || snapshot->weapon == "Unarmed"))) {
                    std::vector<std::pair<float, void*>> sources;
                    Point eye{};
                    void* camera = api.Call(mainCamera);
                    if (Alive(camera))
                        eye = api.Value<Point>(api.Call(position, api.Call(transform, camera)));
                    if (vehicle) {
                        for (auto& item : vehicles)
                            if (Alive(item.Get())) {
                                const auto p = api.Value<Point>(api.Call(position, api.Call(transform, item.Get())));
                                const float dx = p.x - eye.x, dy = p.y - eye.y, dz = p.z - eye.z;
                                sources.emplace_back(dx * dx + dy * dy + dz * dz, item.Get());
                            }
                        std::sort(sources.begin(), sources.end(), [](const auto& a, const auto& b) {
                            return a.first < b.first;
                        });
                    } else
                        for (auto& item : characters)
                            try {
                                void* owner = item.Get();
                                if (!Alive(owner))
                                    continue;
                                const auto rig = Skeleton(owner);
                                if (rig.size() != 14)
                                    continue;
                                const auto hip = rig[0].first, headPoint = rig[1].second, leftFoot = rig[10].second,
                                           rightFoot = rig[13].second;
                                if (hip.y - std::max(leftFoot.y, rightFoot.y) < .65f ||
                                    headPoint.y - std::min(leftFoot.y, rightFoot.y) < 1.35f ||
                                    std::abs(leftFoot.y - rightFoot.y) > .16f)
                                    continue;
                                void* velocity = api.Get(details[owner].rig.Get(), "get_velocity");
                                if (velocity) {
                                    const auto v = api.Value<Point>(velocity);
                                    if (v.x * v.x + v.y * v.y + v.z * v.z > .04f)
                                        continue;
                                }
                                const bool armed = !details[owner].weapon.empty() && details[owner].weapon != "Unarmed";
                                if (snapshot && !armed)
                                    continue;
                                const float dx = hip.x - eye.x, dy = hip.y - eye.y, dz = hip.z - eye.z;
                                sources.emplace_back((armed ? 0.f : 1000000.f) + dx * dx + dy * dy + dz * dz, owner);
                            } catch (const std::exception&) {}
                    std::sort(sources.begin(), sources.end(), [](const auto& a, const auto& b) {
                        return a.first < b.first;
                    });
                    previewStatus = snapshot ? "" : vehicle ? "Waiting for a vehicle" : "Waiting for a standing player";
                    for (size_t i = 0; i < std::min(sources.size(), size_t{4}); ++i)
                        try {
                            snapshot = CapturePreview(sources[i].second, vehicle);
                            previewStatus.clear();
                            break;
                        } catch (const std::exception& error) {
                            previewStatus = error.what();
                        }
                }
            }
            frame.playerPreview = playerPreview;
            frame.vehiclePreview = vehiclePreview;
            frame.previewStatus = previewStatus;
        }

        void* PartyCharacter(void* member) {
            if (!member)
                return nullptr;
            const auto method = api.Method(api.object_get_class(member), "TryGetCharacterInfo", 1, nullptr, false);
            void* info{};
            return method && api.Value<bool>(api.Call(method, member, {&info})) ? info : nullptr;
        }

        void RefreshParty() {
            partyMembers.clear();
            if (!entities.Get() || !party.Get())
                return;
            const auto remember = [&](void* member) {
                void* info = PartyCharacter(member);
                const auto id = api.Identifier(api.Member(info, "EntityId"));
                if (id >= 0)
                    partyMembers.insert_or_assign(id, Root(api, member));
            };
            remember(api.Member(party.Get(), "PlayerPartyModel"));
            void* members = api.Member(party.Get(), "ActualPartyMemberModels");
            void* values = api.Member(members, "Values");
            Root iterator(api, api.Get(values ? values : members, "GetEnumerator"));
            if (!iterator.Get())
                iterator =
                    Root(api, api.Get(values ? values : members, "System.Collections.IEnumerable.GetEnumerator"));
            if (iterator.Get())
                for (unsigned count = 0; count < 64; ++count) {
                    void* moved = api.Get(iterator.Get(), "MoveNext");
                    if (!moved || !api.Value<bool>(moved))
                        break;
                    Root member(api, api.Get(iterator.Get(), "get_Current"));
                    remember(member.Get());
                }
        }

        Root CollectionSnapshot(void* collection, unsigned limit) {
            if (!collection)
                return {};
            try {
                const auto copy = api.Method(api.object_get_class(collection), "CopyTo", 2, nullptr, false);
                if (!copy)
                    return {};
                void* element = api.class_get_element_class(api.class_from_type(api.method_get_param(copy, 0)));
                if (!element || api.class_is_valuetype(element))
                    return {};
                const float size = api.Number(api.Get(collection, "get_Count"));
                if (!std::isfinite(size) || size < 0.f || size > static_cast<float>(limit))
                    return {};
                Root result(api, api.array_new(element, static_cast<size_t>(size)));
                int offset = 0;
                api.Call(copy, collection, {result.Get(), &offset});
                return result;
            } catch (const std::exception&) {
                return {};
            }
        }

        SceneWork RefreshEntities() {
            if (!Alive(entry.Get())) {
                int inactive = 0, sorting = 0;
                Root found(api,
                           api.Call(find,
                                    nullptr,
                                    {api.type_get_object(api.class_get_type(entryClass)), &inactive, &sorting}));
                const auto values = api.Elements(found.Get());
                entry = Root(api, values.empty() ? nullptr : values.front());
            }
            void* game = api.Get(entry.Get(), "get_Game");
            void* model = api.Get(game, "get_GameModel");
            void* battle = api.Field(model, "_battleModel");
            Root retainedGame(api, game), retainedModel(api, model), retainedBattle(api, battle);
            void* currentEntities = api.Get(battle, "get_BattleEntitiesModel");
            if (currentEntities != entities.Get()) {
                autoLootGate.Reset();
                autoLootSession.Reset();
                autoLootContexts.Reset();
                nextAutoLoot = 0;
                hiddenNames.Reset();
                hiddenNameSlots.clear();
                nextHidingPoll = 0;
                aimWorldUpdater.Reset();
                aimGameRayModel.Reset();
                aimPhysicsData.Reset();
                aimHitBoxesData.Reset();
                aimBodies.clear();
                RestoreAll();
                geometryFailures.clear();
                geometryReadback.Clear();
                vehicleBindingPositions.clear();
                characters.clear();
                vehicles.clear();
                details.clear();
                worldItems.clear();
                baseItems.clear();
                for (auto& snapshot : viewSnapshots)
                    snapshot.Reset();
                nextViewDiscovery = {};
                AimReset();
                SprintReset();
                playerPreview.reset();
                vehiclePreview.reset();
                mapView.Reset();
                minimapView.Reset();
                vehicleGeometry.clear();
                nextPreview = 0;
                rigDescription.clear();
                itemIcons.clear();
                iconAtlases.clear();
                itemViewDescriptions.clear();
                itemViews.Reset();
                nextItemViews = 0;
            }
            entities = Root(api, currentEntities);
            aimBattleTime = Root(api, api.Get(battle, "get_Time"));
            sprintShotInput = Root(api, api.Get(battle, "get_ShotInputModel"));
            sprintShotLock = Root(api, api.Get(battle, "get_ShotInputLockModel"));
            sprintShotIntention = Root(api, api.Get(battle, "get_ShotIntentionModel"));
            inventoryDialog = Root(api, api.Get(battle, "get_InventoryDialogModel"));
            inventoryModels = Root(api, api.Get(battle, "get_InventoryModels"));
            hidingNotifications = Root(api, api.Get(battle, "get_HideAndSeekNotificationModel"));
            mapConfig = Root(api, api.Member(battle, "MapConfigModel"));
            teams = Root(api, api.Member(battle, "ClanBattleTeamsCacheModel"));
            party = Root(api, api.Member(api.Member(model, "GlobalModel"), "PartyModel"));
            aimClan = Root(api, api.Member(api.Member(model, "GlobalModel"), "ClanModel"));
            try {
                RefreshParty();
            } catch (const std::exception&) {
                partyMembers.clear();
            }
            dataStatus = !entry.Get()      ? "Waiting for UnityEntry"
                         : !game           ? "Waiting for Game"
                         : !model          ? "Waiting for GameModel"
                         : !battle         ? "Waiting for BattleModel"
                         : !entities.Get() ? "Waiting for BattleEntitiesModel"
                                           : "Waiting for entity identifiers";
            localModel = Root(api, api.Get(api.Get(entities.Get(), "get_Player"), "get_ServerModel"));
            modelsByCustomization.clear();
            entityModels.clear();
            const auto remember = [&](void* entity) {
                void* customization =
                    api.Get(api.Get(entity, "get_ClientModel"), "get_CharacterCustomizationViewModel");
                if (customization)
                    modelsByCustomization.insert_or_assign(customization, Root(api, entity));
            };
            remember(api.Get(entities.Get(), "get_Player"));
            Root values(api, api.Get(entities.Get(), "get_EntityModelsValues"));
            Root snapshot = CollectionSnapshot(values.Get(), 4096);
            if (snapshot.Get())
                for (void* value : api.Elements(snapshot.Get())) {
                    co_yield 0;
                    scenePhase = "character bindings";
                    Root entity(api, value);
                    remember(entity.Get());
                    if (entity.Get())
                        entityModels.push_back(std::move(entity));
                }
            else {
                Root iterator(api, api.Get(values.Get(), "GetEnumerator"));
                if (!iterator.Get())
                    iterator = Root(api, api.Get(values.Get(), "System.Collections.IEnumerable.GetEnumerator"));
                if (iterator.Get())
                    for (unsigned count = 0; count < 4096; ++count) {
                        void* moved = api.Get(iterator.Get(), "MoveNext");
                        if (!moved || !api.Value<bool>(moved))
                            break;
                        Root entity(api, api.Get(iterator.Get(), "get_Current"));
                        remember(entity.Get());
                        if (entity.Get())
                            entityModels.push_back(std::move(entity));
                    }
            }
            if (entities.Get())
                dataStatus =
                    "Waiting for character bindings (" + std::to_string(modelsByCustomization.size()) + " models)";
            co_yield 0;
            scenePhase = "world entities";
            worldModels.clear();
            vehicleModels.clear();
            Root worldRoot(api, api.Member(battle, "WorldEntitiesModel"));
            void* world = worldRoot.Get();
            for (const char* collection : {"Containers",
                                           "Loots",
                                           "StaticLootObjects",
                                           "RandomLootObjects",
                                           "LootNodes",
                                           "Cargos",
                                           "FurnitureLoots",
                                           "CashLootNodes",
                                           "PlotLoots",
                                           "Cars",
                                           "Vehicles"}) {
                co_yield 0;
                scenePhase = "world entities";
                void *list = api.Member(world, collection), *items = api.Member(list, "Values");
                Root captured = CollectionSnapshot(items ? items : list, 16384);
                if (captured.Get()) {
                    for (void* value : api.Elements(captured.Get())) {
                        co_yield 0;
                        scenePhase = "world entities";
                        if (!value)
                            continue;
                        if (!std::strcmp(collection, "Cars") || !std::strcmp(collection, "Vehicles"))
                            vehicleModels.emplace_back(api, value);
                        else
                            worldModels.emplace_back(api, value);
                    }
                    continue;
                }
                Root enumerator(api, api.Get(items ? items : list, "GetEnumerator"));
                if (!enumerator.Get())
                    enumerator =
                        Root(api, api.Get(items ? items : list, "System.Collections.IEnumerable.GetEnumerator"));
                for (unsigned n = 0; enumerator.Get() && n < 16384; ++n) {
                    void* moved = api.Get(enumerator.Get(), "MoveNext");
                    if (!moved || !api.Value<bool>(moved))
                        break;
                    Root value(api, api.Get(enumerator.Get(), "get_Current"));
                    if (!value.Get())
                        continue;
                    if (std::strstr(api.class_get_name(api.object_get_class(value.Get())), "KeyValuePair"))
                        value = Root(api, api.Member(value.Get(), "Value"));
                    if (!std::strcmp(collection, "Cars") || !std::strcmp(collection, "Vehicles"))
                        vehicleModels.push_back(std::move(value));
                    else
                        worldModels.push_back(std::move(value));
                }
            }
            baseModels.clear();
            for (const char* collection : {"Plots",
                                           "Buildings",
                                           "Doors",
                                           "SecurityPanels",
                                           "SecurityAlarms",
                                           "MoneyWorkbenches",
                                           "PlotContainers",
                                           "DefenseBlockPublicModels"}) {
                co_yield 0;
                scenePhase = "base entities";
                void *list = api.Member(world, collection), *items = api.Member(list, "Values");
                Root captured = CollectionSnapshot(items ? items : list, 16384);
                if (captured.Get()) {
                    for (void* value : api.Elements(captured.Get())) {
                        co_yield 0;
                        scenePhase = "base entities";
                        if (value)
                            baseModels.emplace_back(api, value);
                    }
                    continue;
                }
                Root enumerator(api, api.Get(items ? items : list, "GetEnumerator"));
                if (!enumerator.Get())
                    enumerator =
                        Root(api, api.Get(items ? items : list, "System.Collections.IEnumerable.GetEnumerator"));
                for (unsigned n = 0; enumerator.Get() && n < 16384; ++n) {
                    void* moved = api.Get(enumerator.Get(), "MoveNext");
                    if (!moved || !api.Value<bool>(moved))
                        break;
                    Root value(api, api.Get(enumerator.Get(), "get_Current"));
                    if (!value.Get())
                        continue;
                    if (std::strstr(api.class_get_name(api.object_get_class(value.Get())), "KeyValuePair"))
                        value = Root(api, api.Member(value.Get(), "Value"));
                    if (value.Get())
                        baseModels.push_back(std::move(value));
                }
            }
        }

        bool Flag(void* object, const char* member) {
            void* value = api.Member(object, member);
            if (value && std::strcmp(api.class_get_name(api.object_get_class(value)), "Boolean"))
                value = api.Member(value, "Value");
            return value && !std::strcmp(api.class_get_name(api.object_get_class(value)), "Boolean") &&
                   api.Value<bool>(value);
        }

        bool Coordinates(void* object, Point& point) {
            if (!object)
                return false;
            const char* type = api.class_get_name(api.object_get_class(object));
            if (!std::strcmp(type, "Vector3"))
                point = api.Value<Point>(object);
            else {
                void *x = api.Member(object, "X"), *y = api.Member(object, "Y"), *z = api.Member(object, "Z");
                if (!x || !y || !z)
                    return false;
                point = {api.Number(x), api.Number(y), api.Number(z)};
            }
            return std::isfinite(point.x) && std::isfinite(point.y) && std::isfinite(point.z);
        }

        bool ModelPosition(void* model, Point& point) {
            if (Coordinates(api.Member(model, "InteractPositionModel"), point) ||
                Coordinates(api.Member(model, "PositionModel"), point))
                return true;
            if (Coordinates(api.Member(model, "Position"), point))
                return true;
            void* value = api.Member(model, "Transform");
            if (Coordinates(api.Member(value, "PivotWorldPosition"), point) ||
                Coordinates(api.Member(value, "Position"), point) ||
                Coordinates(api.Member(value, "PositionModel"), point) || Coordinates(value, point))
                return true;
            void* description = api.Member(model, "Description");
            if (!description)
                description = api.Member(api.Member(model, "DescriptionModel"), "Value");
            if (!description)
                description = api.Member(model, "PlotDescription");
            return Coordinates(api.Member(description, "Position"), point) ||
                   Coordinates(api.Member(description, "InteractPoint"), point) ||
                   Coordinates(api.Member(description, "SlotsInteractPosition"), point);
        }

        std::string DescriptionName(void* description) {
            std::string name = api.Text(api.Member(description, "Id"));
            for (char& c : name)
                if (c == '_')
                    c = ' ';
            return name;
        }

        int Rarity(void* value) {
            if (!value)
                return -1;
            const char* names[]{"NoRare", "Common", "Uncommon", nullptr, "Epic", "Legendary", "Exotic"};
            if (void* underlying = api.Field(value, "value__")) {
                const auto number = api.Identifier(underlying);
                for (int i = 0; i < 7; ++i)
                    if (names[i])
                        if (void* named = api.Field(value, names[i]))
                            if (api.Identifier(api.Field(named, "value__")) == number)
                                return i;
            }
            const std::string name = api.Text(api.Get(value, "ToString"));
            for (int i = 0; i < 7; ++i)
                if (names[i] && name == names[i])
                    return i;
            return -1;
        }

        void* ItemView(const std::string& id) {
            if (id.empty())
                return nullptr;
            if (!Alive(itemViews.Get())) {
                const auto now = GetTickCount64();
                if (now < nextItemViews)
                    return nullptr;
                nextItemViews = now + 3000;
                itemViews.Reset();
                itemViewDescriptions.clear();
                itemIcons.clear();
                iconAtlases.clear();
                const auto method =
                    api.Method(api.Class("UnityEngine", "Resources"), "FindObjectsOfTypeAll", 1, "System.Type");
                Root found(api,
                           api.Call(method,
                                    nullptr,
                                    {api.type_get_object(api.class_get_type(
                                        api.Class("Game.Global.Inventory", "InventoryItemViewDescriptions")))}));
                for (void* value : api.Elements(found.Get()))
                    if (Alive(value)) {
                        itemViews = Root(api, value);
                        break;
                    }
            }
            if (!itemViews.Get())
                return nullptr;
            if (const auto it = itemViewDescriptions.find(id); it != itemViewDescriptions.end())
                return it->second.Get();
            if (itemViewDescriptions.size() >= 512)
                return nullptr;
            const auto type = api.object_get_class(itemViews.Get());
            const auto lookup = api.Method(type, "get_Item", 1, "System.String", false);
            Root key(api, api.string_new(id.c_str()));
            void* value = api.TryCall(lookup, itemViews.Get(), {key.Get()});
            if (value)
                itemViewDescriptions.emplace(id, Root(api, value));
            return value;
        }

        std::shared_ptr<const ItemIcon> EquipmentIcon(const std::string& id) {
            void* description = ItemView(id);
            if (!description) {
                iconStatus = "item view: " + id;
                return {};
            }
            auto& cached = itemIcons[id];
            if (cached.icon && Alive(cached.sprite.Get()))
                return cached.icon;
            const auto now = GetTickCount64();
            if (now < cached.retry || iconBuilds >= 2)
                return {};
            cached.retry = now + 2000;
            ++iconBuilds;
            int count = 1;
            Root sprite(api,
                        api.TryCall(api.Method(api.object_get_class(description), "GetSprite", 1, nullptr, false),
                                    description,
                                    {&count}));
            if (!Alive(sprite.Get())) {
                iconStatus = "sprite: " + id;
                return {};
            }
            void* texture = api.Get(sprite.Get(), "get_texture");
            if (!Alive(texture)) {
                iconStatus = "atlas: " + id;
                return {};
            }

            struct Vector2 {
                float x, y;
            };

            Root points(api, api.Get(sprite.Get(), "get_vertices")), coordinates(api, api.Get(sprite.Get(), "get_uv")),
                triangles(api, api.Get(sprite.Get(), "get_triangles"));
            if (!points.Get() || !coordinates.Get() || !triangles.Get() || api.array_length(points.Get()) > 512 ||
                api.array_length(coordinates.Get()) > 512 || api.array_length(triangles.Get()) > 3072) {
                iconStatus = "sprite geometry: " + id;
                return {};
            }
            const auto vertices = api.Packed<Vector2>(points.Get(), 512);
            const auto uv = api.Packed<Vector2>(coordinates.Get(), 512);
            const auto indices = api.Packed<unsigned short>(triangles.Get(), 3072);
            if (vertices.size() < 3 || vertices.size() != uv.size() || indices.empty() || indices.size() % 3)
                return {};
            float left = 1e10f, top = -1e10f, right = -1e10f, bottom = 1e10f;
            for (size_t i = 0; i < vertices.size(); ++i) {
                const auto p = vertices[i], t = uv[i];
                if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(t.x) || !std::isfinite(t.y) ||
                    t.x < 0.f || t.x > 1.f || t.y < 0.f || t.y > 1.f)
                    return {};
                left = std::min(left, p.x);
                right = std::max(right, p.x);
                bottom = std::min(bottom, p.y);
                top = std::max(top, p.y);
            }
            if (right - left < .0001f || top - bottom < .0001f)
                return {};
            for (const auto index : indices)
                if (index >= vertices.size())
                    return {};
            auto atlas = iconAtlases.find(texture);
            if (atlas == iconAtlases.end()) {
                void* pointer = api.Get(texture, "GetNativeTexturePtr");
                ID3D11Resource* resource = pointer ? api.Value<ID3D11Resource*>(pointer) : nullptr;
                if (!resource) {
                    using NativeTexture = void* (*)(void*);
                    static const auto native = reinterpret_cast<NativeTexture>(
                        api.resolve_icall("UnityEngine.Texture::GetNativeTexturePtr_Injected"));
                    void* cachedPointer = api.Get(texture, "GetCachedPtr");
                    if (native && cachedPointer) {
                        void* object = api.Value<void*>(cachedPointer);
                        if (object)
                            resource = static_cast<ID3D11Resource*>(native(object));
                    }
                }
                if (!resource) {
                    iconStatus = "native texture: " + id;
                    return {};
                }
                Microsoft::WRL::ComPtr<ID3D11Texture2D> image;
                if (FAILED(resource->QueryInterface(IID_PPV_ARGS(&image)))) {
                    iconStatus = "D3D texture: " + id;
                    return {};
                }
                D3D11_TEXTURE2D_DESC desc{};
                image->GetDesc(&desc);
                if (desc.Width < 2 || desc.Height < 2 || desc.ArraySize != 1 || desc.SampleDesc.Count != 1)
                    return {};
                D3D11_SHADER_RESOURCE_VIEW_DESC view{};
                view.Format = desc.Format;
                bool encodedColor{};
                switch (desc.Format) {
                    case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:
                        view.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
                        encodedColor = true;
                        break;
                    case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
                        view.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
                        encodedColor = true;
                        break;
                    case DXGI_FORMAT_B8G8R8X8_UNORM_SRGB:
                        view.Format = DXGI_FORMAT_B8G8R8X8_UNORM;
                        encodedColor = true;
                        break;
                    case DXGI_FORMAT_BC1_UNORM_SRGB:
                        view.Format = DXGI_FORMAT_BC1_UNORM;
                        encodedColor = true;
                        break;
                    case DXGI_FORMAT_BC2_UNORM_SRGB:
                        view.Format = DXGI_FORMAT_BC2_UNORM;
                        encodedColor = true;
                        break;
                    case DXGI_FORMAT_BC3_UNORM_SRGB:
                        view.Format = DXGI_FORMAT_BC3_UNORM;
                        encodedColor = true;
                        break;
                    case DXGI_FORMAT_BC7_UNORM_SRGB:
                        view.Format = DXGI_FORMAT_BC7_UNORM;
                        encodedColor = true;
                        break;
                    case DXGI_FORMAT_R8G8B8A8_TYPELESS:
                        view.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
                        break;
                    case DXGI_FORMAT_B8G8R8A8_TYPELESS:
                        view.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
                        break;
                    case DXGI_FORMAT_B8G8R8X8_TYPELESS:
                        view.Format = DXGI_FORMAT_B8G8R8X8_UNORM;
                        break;
                    case DXGI_FORMAT_BC1_TYPELESS:
                        view.Format = DXGI_FORMAT_BC1_UNORM;
                        break;
                    case DXGI_FORMAT_BC2_TYPELESS:
                        view.Format = DXGI_FORMAT_BC2_UNORM;
                        break;
                    case DXGI_FORMAT_BC3_TYPELESS:
                        view.Format = DXGI_FORMAT_BC3_UNORM;
                        break;
                    case DXGI_FORMAT_BC7_TYPELESS:
                        view.Format = DXGI_FORMAT_BC7_UNORM;
                        break;
                    default:
                        break;
                }
                view.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
                view.Texture2D.MipLevels = desc.MipLevels;
                Microsoft::WRL::ComPtr<ID3D11Device> device;
                image->GetDevice(&device);
                if (encodedColor) {
                    D3D11_TEXTURE2D_DESC copy = desc;
                    copy.Format = view.Format;
                    copy.Usage = D3D11_USAGE_DEFAULT;
                    copy.BindFlags = D3D11_BIND_SHADER_RESOURCE;
                    copy.CPUAccessFlags = copy.MiscFlags = 0;
                    Microsoft::WRL::ComPtr<ID3D11Texture2D> encoded;
                    Microsoft::WRL::ComPtr<ID3D11DeviceContext> commands;
                    if (FAILED(device->CreateTexture2D(&copy, nullptr, &encoded))) {
                        iconStatus = "atlas color view: " + id;
                        return {};
                    }
                    device->GetImmediateContext(&commands);
                    commands->CopyResource(encoded.Get(), image.Get());
                    image = std::move(encoded);
                }
                IconAtlas value;
                value.texture = Root(api, texture);
                if (FAILED(device->CreateShaderResourceView(image.Get(), &view, &value.view))) {
                    iconStatus = "D3D view: " + id;
                    return {};
                }
                atlas = iconAtlases.emplace(texture, std::move(value)).first;
            }
            auto icon = std::make_shared<ItemIcon>();
            icon->texture = atlas->second.view;
            icon->indices = indices;
            icon->aspect = (right - left) / (top - bottom);
            for (size_t i = 0; i < vertices.size(); ++i)
                icon->vertices.push_back({(vertices[i].x - left) / (right - left),
                                          (top - vertices[i].y) / (top - bottom),
                                          uv[i].x,
                                          uv[i].y});
            cached.sprite = std::move(sprite);
            cached.icon = icon;
            iconStatus.clear();
            return icon;
        }

        PlayerItem EquipmentItem(void* description, bool known = true) {
            PlayerItem result;
            result.id = api.Text(api.Member(description, "Id"));
            if (known)
                result.rarity = Rarity(api.Member(description, "Rarity"));
            if (!result.id.empty())
                try {
                    result.icon = EquipmentIcon(result.id);
                } catch (const std::exception&) {}
            return result;
        }

        void ReadEquipment(Details& info, void* weapon) {
            info.weaponItem = {};
            if (weapon)
                try {
                    if (!weaponItemMethod)
                        weaponItemMethod =
                            api.Method(api.Class("Models.Utils.Extensions", "WeaponDescriptionExtensions"),
                                       "GetItem",
                                       1,
                                       nullptr,
                                       false);
                    info.weaponItem = EquipmentItem(api.TryCall(weaponItemMethod, nullptr, {weapon}));
                } catch (const std::exception&) {}
        }

        void ReadPlayerValue(Details& info, bool enabled) {
            if (!enabled || info.local) {
                info.carriedValue = -1;
                info.nextValue = info.valueUpdated = 0;
                info.valueSources = {};
                return;
            }
            const auto now = GetTickCount64();
            if (now < info.nextValue)
                return;
            info.nextValue = now + 1000;
            info.carriedValue = -1;
            info.valueUpdated = 0;
            if (now >= info.valueSources.next) {
                info.valueSources = {};
                info.valueSources.next = now + 5000;
                for (void* model : {info.model.Get(), info.simulated.Get()})
                    try {
                        Root cache(api, api.Member(model, "RobberInventoryCostModel"));
                        if (cache.Get()) {
                            info.valueSources.cache = true;
                            const auto inventory = api.Identifier(api.Member(cache.Get(), "CharacterInventory")),
                                       equip = api.Identifier(api.Member(cache.Get(), "CharacterEquip"));
                            info.valueSources.cacheRead |= inventory >= 0 && equip >= 0;
                            info.valueSources.cacheNonzero |= inventory > 0 || equip > 0;
                        }
                        info.valueSources.account |= api.Member(model, "PlayerBattleModel") != nullptr;
                    } catch (const std::exception&) {}
            }
            info.valueSources.inventoryComplete = false;
            for (void* model : {info.model.Get(), info.simulated.Get()})
                try {
                    Root privateModel(api, api.Member(model, "PrivateModel"));
                    if (!privateModel.Get())
                        continue;
                    Root inventory(api, api.Member(privateModel.Get(), "Inventory")),
                        equip(api, api.Member(privateModel.Get(), "EquipSlots"));
                    Root ammo(api, api.Member(privateModel.Get(), "EquipAmmo")),
                        pockets(api, api.Member(privateModel.Get(), "Pockets"));
                    if (!inventory.Get() || !equip.Get() || !ammo.Get() || !pockets.Get())
                        continue;
                    info.valueSources.inventoryComplete = true;
                    const auto cost = api.Method(api.Class("Models.References", "InventoryCostDescription"),
                                                 "CharacterInventoryCost",
                                                 4,
                                                 nullptr,
                                                 false);
                    const auto amount = api.Identifier(
                        api.TryCall(cost, nullptr, {inventory.Get(), equip.Get(), ammo.Get(), pockets.Get()}));
                    if (amount >= 0) {
                        info.carriedValue = amount;
                        info.valueUpdated = now;
                        return;
                    }
                } catch (const std::exception&) {}
        }

        static void CopyPlayerDetails(Player& player, const Details& info) {
            player.role = info.role;
            player.inParty = info.inParty;
            player.weaponItem = info.weaponItem;
            player.clanMember = info.clanMember;
            player.carriedValue =
                info.valueUpdated && GetTickCount64() - info.valueUpdated <= 3000 ? info.carriedValue : -1;
        }

        void ItemDescription(WorldItem& item, void* description, float count = 1.f) {
            item.name = DescriptionName(description);
            item.rarity = Rarity(api.Member(description, "Rarity"));
            if (item.rarity < 0)
                item.rarity = Rarity(api.Member(description, "Rare"));
            const float price = api.Number(api.Member(description, "BasePrice"));
            if (price >= 0.f)
                item.value = price * std::max(count, 1.f);
            void* type = api.Member(description, "Type");
            item.type = DescriptionName(type);
            if (item.type.empty())
                item.type = api.Text(api.Get(type, "ToString"));
            if (count > 1.f)
                item.name += " ×" + std::to_string(static_cast<int>(count));
        }

        SceneWork ReadWorld() {
            std::vector<WorldItem> next;
            std::map<void*, Root> sources;
            for (const auto& value : worldModels)
                if (value.Get())
                    sources.try_emplace(value.Get(), api, value.Get());
            for (const auto& entity : entityModels)
                if (void* model = api.Member(entity.Get(), "ServerModel"))
                    sources.try_emplace(model, api, model);
            for (const auto& [model, retained] : sources) {
                static_cast<void>(retained);
                co_yield 0;
                scenePhase = "world items";
                const std::string type = api.class_get_name(api.object_get_class(model));
                WorldItem item;
                bool supported = true;
                if (type == "StaticLootObjectModel" || type == "RandomLootObjectModel") {
                    if (Flag(model, "IsTaken") || Flag(model, "IsEmpty"))
                        continue;
                    void* itemModel = api.Member(model, "Item");
                    if (!itemModel)
                        continue;
                    ItemDescription(item,
                                    api.Member(itemModel, "ItemDescription"),
                                    api.Number(api.Member(itemModel, "Count"), 1.f));
                    const float durability = api.Number(api.Member(itemModel, "Durability"));
                    if (durability >= 0.f)
                        item.state = std::to_string(static_cast<int>(durability));
                    item.kind = LootKind::Item;
                } else if (type == "CargoModel") {
                    item.kind = LootKind::Cargo;
                    void* description = api.Member(model, "Description");
                    ItemDescription(item, description);
                    item.type = "Cargo";
                    item.value = api.Number(api.Member(description, "ExchangeCoinsReward"));
                } else if (type == "ContainerModel") {
                    item.kind = LootKind::Container;
                    void* description = api.Member(model, "Description");
                    item.name = DescriptionName(api.Member(description, "ContainerDescription"));
                    if (item.name.empty())
                        item.name = "Container";
                    item.state = Flag(model, "IsEmpty") ? "Empty" : "Available";
                    item.type = "Container";
                } else if (type == "LootNodeModel") {
                    item.kind = LootKind::Spot;
                    item.name = DescriptionName(api.Member(api.Member(model, "Description"), "LootNodeDescription"));
                    if (item.name.empty())
                        item.name = "Loot spot";
                    item.state = Flag(model, "IsEmptyModel") ? "Empty" : "Available";
                    item.type = "Loot spot";
                } else if (type == "CashLootNodeModel") {
                    item.kind = LootKind::Cash;
                    item.name = "Cash";
                    item.type = "Cash";
                    item.value = api.Number(api.Member(model, "CashAmount"));
                    if (item.value <= 0.f)
                        continue;
                } else if (type == "LootModel" || type == "FurnitureLootModel" || type == "PlotLootModel") {
                    item.kind = LootKind::Bag;
                    item.name = "Dropped bag";
                    item.type = "Bag";
                    if (Flag(model, "HasCargo"))
                        item.state = "Cargo";
                    if (type == "LootModel") {
                        void *role = api.Member(model, "Role"), *value = api.Member(role, "Value");
                        item.name = DroppedBagName(ClassifyRole(api.Text(api.Member(value ? value : role, "Id"))));
                    }
                } else
                    supported = false;
                if (supported && ModelPosition(model, item.point) && !item.name.empty())
                    next.push_back(std::move(item));
            }
            worldItems = std::move(next);
        }

        SceneWork ReadBases() {
            std::vector<BaseItem> next;
            std::map<std::int64_t, std::string> names;
            for (const auto& root : entityModels) {
                void* entity = root.Get();
                const auto id = api.Identifier(api.Member(entity, "PublicId"));
                const auto name = api.Text(api.Member(api.Member(entity, "BattleCharacterSlotModel"), "Nickname"));
                if (id > 0 && !name.empty())
                    names[id] = name;
            }
            for (const auto& root : baseModels) {
                co_yield 0;
                scenePhase = "bases";
                void* model = root.Get();
                const std::string type = api.class_get_name(api.object_get_class(model));
                BaseItem item;
                if (!ModelPosition(model, item.point))
                    continue;
                void* description = api.Member(model, "Description");
                if (!description)
                    description = api.Member(api.Member(model, "DescriptionModel"), "Value");
                if (type == "PlotModel") {
                    item.kind = BaseKind::Owner;
                    item.name = "Plot #" + std::to_string(api.Identifier(api.Member(model, "Id")));
                    item.ownerId = api.Identifier(api.Member(model, "OwnerPublicId"));
                    const auto owner = names.find(item.ownerId);
                    if (owner != names.end())
                        item.owner = owner->second;
                    void* slot = api.Member(api.Member(model, "MainBuildingSlot"), "Value");
                    const auto building = DescriptionName(slot);
                    if (!building.empty())
                        item.name += " · " + building;
                } else if (type == "BuildingModel") {
                    item.kind = BaseKind::Owner;
                    item.name = DescriptionName(api.Member(description, "Type"));
                    if (item.name.empty())
                        item.name = "Building";
                } else if (type == "DoorModel") {
                    item.kind = BaseKind::Defense;
                    item.name = "Door";
                    const auto state = DescriptionName(api.Member(api.Member(model, "State"), "Value"));
                    if (state.find("Closed") != std::string::npos || state.find("closed") != std::string::npos)
                        item.state = "Closed";
                    else if (state.find("Opened") != std::string::npos || state.find("opened") != std::string::npos)
                        item.state = "Open";
                } else if (type == "DefenseBlockPublicModel") {
                    item.kind = BaseKind::Defense;
                    item.name = "Defense";
                    item.state = Flag(model, "IsRaided")            ? "Raided"
                                 : Flag(model, "IsPartiallyRaided") ? "Partly raided"
                                                                    : "Intact";
                } else if (type == "SecurityPanelModel" || type == "SecurityAlarmModel") {
                    item.kind = BaseKind::Defense;
                    item.name = type == "SecurityPanelModel" ? "Security panel" : "Alarm";
                    item.state = Flag(model, "IsHacked") ? "Hacked" : Flag(model, "IsAlarm") ? "Triggered" : "Active";
                } else if (type == "MoneyWorkbenchModel") {
                    item.kind = BaseKind::Laundering;
                    item.name = "Money laundering";
                    item.dirty = api.Number(api.Member(model, "DirtyAmount"));
                    item.clean = api.Number(api.Member(model, "CleanAmount"));
                    item.state = Flag(model, "IsLaunderingActive") ? "Active" : "Inactive";
                    if (Flag(model, "IsLaunderingCableBroken"))
                        item.state = "Cable broken";
                } else if (type == "PlotContainerModel") {
                    item.kind = BaseKind::Container;
                    item.name = DescriptionName(api.Member(description, "Description"));
                    if (item.name.empty())
                        item.name = "Container";
                    item.state = Flag(model, "IsEmpty") ? "Empty" : "Available";
                } else
                    continue;
                next.push_back(std::move(item));
            }
            baseItems = std::move(next);
        }

        int MapOccupants(Details& info) {
            const auto now = GetTickCount64();
            if (now < info.nextMapOccupants)
                return info.mapOccupants;
            info.nextMapOccupants = now + 200;
            info.mapOccupants = -1;
            void* seats = api.Member(info.model.Get(), "Seats");
            Root values = CollectionSnapshot(api.Field(api.Field(seats, "_data"), "_items"), 32);
            if (!values.Get())
                return -1;
            int count = 0;
            for (void* seat : api.Elements(values.Get())) {
                if (!seat)
                    continue;
                void* occupied = api.Member(api.Member(seat, "Occupied"), "Value");
                if (!occupied || std::strcmp(api.class_get_name(api.object_get_class(occupied)), "Boolean"))
                    return -1;
                if (api.Value<bool>(occupied))
                    ++count;
            }
            info.mapOccupants = count;
            return count;
        }

        Point MapVehicleForward(void* object, void* body, Details& info) {
            const auto now = GetTickCount64();
            if (!info.mapVehicleForwardReady && now >= info.nextMapForward) {
                info.nextMapForward = now + 1000;
                void *hood = api.Get(api.Member(object, "HoodCollider"), "get_bounds"),
                     *trunk = api.Get(api.Member(object, "TrunkCollider"), "get_bounds");
                Point front{}, rear{};
                if (hood && trunk) {
                    const auto hoodBounds = api.Value<Bounds>(hood), trunkBounds = api.Value<Bounds>(trunk);
                    if (hoodBounds.extents.x + hoodBounds.extents.z > .01f &&
                        trunkBounds.extents.x + trunkBounds.extents.z > .01f) {
                        front = hoodBounds.center;
                        rear = trunkBounds.center;
                    }
                }
                if (std::hypot(front.x - rear.x, front.z - rear.z) < .1f) {
                    Point modelFront{}, modelRear{};
                    if (Coordinates(api.Member(info.model.Get(), "HoodPosition"), modelFront) &&
                        Coordinates(api.Member(info.model.Get(), "TrunkPosition"), modelRear)) {
                        front = modelFront;
                        rear = modelRear;
                    }
                }
                if (std::hypot(front.x - rear.x, front.z - rear.z) >= .1f) {
                    const Point delta{front.x - rear.x, front.y - rear.y, front.z - rear.z};
                    const auto inverse = api.Value<std::array<float, 16>>(api.Member(body, "worldToLocalMatrix"));
                    const Point direction{inverse[0] * delta.x + inverse[4] * delta.y + inverse[8] * delta.z,
                                          0.f,
                                          inverse[2] * delta.x + inverse[6] * delta.y + inverse[10] * delta.z};
                    const float length = std::hypot(direction.x, direction.z);
                    if (std::isfinite(length) && length > .1f) {
                        info.mapVehicleForward = {direction.x / length, 0.f, direction.z / length};
                        info.mapVehicleForwardReady = true;
                    }
                }
            }
            const auto matrix = api.Value<std::array<float, 16>>(api.Member(body, "localToWorldMatrix"));
            const auto forward = info.mapVehicleForward;
            return {matrix[0] * forward.x + matrix[8] * forward.z, 0.f, matrix[2] * forward.x + matrix[10] * forward.z};
        }

        Point MapPlayerDirection(void* body, Point world, Details& info) {
            Point direction{};
            const auto now = GetTickCount64();
            const float elapsed = static_cast<float>(now - info.mapPositionAt) * .001f;
            if (info.mapPositionAt && elapsed > .001f && elapsed < .5f) {
                direction = {world.x - info.mapPosition.x, 0.f, world.z - info.mapPosition.z};
                const float speed = std::hypot(direction.x, direction.z) / elapsed;
                if (!std::isfinite(speed) || speed < .15f || speed > 100.f)
                    direction = {};
            }
            info.mapPosition = world;
            info.mapPositionAt = now;
            if (std::hypot(direction.x, direction.z) < .001f) {
                Point velocity{};
                void* model = info.simulated.Get() ? info.simulated.Get() : info.model.Get();
                if (Coordinates(api.Member(api.Member(model, "Velocity"), "Value"), velocity) &&
                    std::hypot(velocity.x, velocity.z) > .15f)
                    direction = {velocity.x, 0.f, velocity.z};
                else
                    direction = api.Value<Point>(api.Get(body, "get_forward"));
            }
            return direction;
        }

        void ReadMap(Frame& frame, const Settings& settings) {
            void* minimap = api.Member(mapConfig.Get(), "IsMinimap");
            frame.diagnostics = !mapConfig.Get()           ? "map config unavailable"
                                : !minimap                 ? "map mode unavailable"
                                : api.Value<bool>(minimap) ? "minimap"
                                                           : "big map";
            if (!minimap)
                return;
            frame.map.mini = api.Value<bool>(minimap);
            const auto& options = frame.map.mini ? settings.minimap : settings.map;
            if (!Alive(mapView.Get())) {
                int inactive = 0, sorting = 0;
                Root found(
                    api,
                    api.Call(find,
                             nullptr,
                             {api.type_get_object(api.class_get_type(api.Class("Game.Locations", "MapMeshView"))),
                              &inactive,
                              &sorting}));
                for (void* candidate : api.Elements(found.Get()))
                    if (Alive(api.Member(candidate, "Camera"))) {
                        mapView = Root(api, candidate);
                        break;
                    }
            }
            void* camera = api.Member(mapView.Get(), "Camera");
            void* rect =
                api.Member(api.Member(mapConfig.Get(), frame.map.mini ? "Minimap" : "FullScreen"), "ResizeContainer");
            if (!Alive(camera) || !Alive(rect)) {
                frame.diagnostics += !Alive(camera) ? "; camera unavailable" : "; viewport unavailable";
                return;
            }
            Root corners(api, api.array_new(api.Class("UnityEngine", "Vector3"), 4));
            api.Call(api.Method(api.object_get_class(rect), "GetWorldCorners", 1), rect, {corners.Get()});
            bool includeInactive = false;
            void* canvas = api.Call(
                api.Method(api.object_get_class(rect), "GetComponentInParent", 2, "System.Type"),
                rect,
                {api.type_get_object(api.class_get_type(api.Class("UnityEngine", "Canvas"))), &includeInactive});
            void* canvasCamera{};
            void* mode = api.Member(canvas, "renderMode");
            if (mode && api.Value<int>(mode) != 0)
                canvasCamera = api.Member(canvas, "worldCamera");
            auto* screen = api.Class("UnityEngine", "Screen");
            const float width = api.Number(api.Call(api.Method(screen, "get_width", 0))),
                        height = api.Number(api.Call(api.Method(screen, "get_height", 0)));
            if (width <= 0 || height <= 0)
                return;
            Point minimum{1.f, 1.f, 0}, maximum{};
            const auto toScreen = api.Method(api.Class("UnityEngine", "RectTransformUtility"), "WorldToScreenPoint", 2);
            for (Point point : api.Packed<Point>(corners.Get(), 4)) {
                const auto xy = api.Value<std::array<float, 2>>(api.Call(toScreen, nullptr, {canvasCamera, &point}));
                minimum.x = std::min(minimum.x, xy[0] / width);
                minimum.y = std::min(minimum.y, xy[1] / height);
                maximum.x = std::max(maximum.x, xy[0] / width);
                maximum.y = std::max(maximum.y, xy[1] / height);
            }
            if (frame.map.mini && !Alive(api.Member(camera, "targetTexture")))
                if (void* value = api.Member(camera, "pixelRect")) {
                    const auto pixels = api.Value<std::array<float, 4>>(value);
                    if (pixels[2] > 1.f && pixels[3] > 1.f && pixels[2] < width * .5f && pixels[3] < height * .5f) {
                        minimum = {pixels[0] / width, pixels[1] / height, 0};
                        maximum = {(pixels[0] + pixels[2]) / width, (pixels[1] + pixels[3]) / height, 0};
                    }
                }
            if (!std::isfinite(minimum.x) || !std::isfinite(minimum.y) || !std::isfinite(maximum.x) ||
                !std::isfinite(maximum.y) || maximum.x - minimum.x < .01f || maximum.y - minimum.y < .01f) {
                frame.diagnostics += "; viewport unavailable";
                return;
            }
            frame.map.open = true;
            frame.map.minimum = minimum;
            frame.map.maximum = maximum;
            frame.map.clipMinimum = minimum;
            frame.map.clipMaximum = maximum;
            if (frame.map.mini) {
                if (!Alive(minimapView.Get())) {
                    int inactive = 0, sorting = 0;
                    Root found(
                        api,
                        api.Call(find,
                                 nullptr,
                                 {api.type_get_object(api.class_get_type(api.Class("Game.Battle.Map", "MinimapView"))),
                                  &inactive,
                                  &sorting}));
                    const auto views = api.Elements(found.Get());
                    if (!views.empty())
                        minimapView = Root(api, views.front());
                }
                if (void* visible = api.Member(minimapView.Get(), "transform"); Alive(visible)) {
                    api.Call(api.Method(api.object_get_class(visible), "GetWorldCorners", 1), visible, {corners.Get()});
                    Point low{1, 1, 0}, high{};
                    for (Point point : api.Packed<Point>(corners.Get(), 4)) {
                        const auto xy =
                            api.Value<std::array<float, 2>>(api.Call(toScreen, nullptr, {canvasCamera, &point}));
                        low.x = std::min(low.x, xy[0] / width);
                        low.y = std::min(low.y, xy[1] / height);
                        high.x = std::max(high.x, xy[0] / width);
                        high.y = std::max(high.y, xy[1] / height);
                    }
                    if (high.x - low.x > .01f && high.y - low.y > .01f) {
                        frame.map.clipMinimum = {std::max(low.x, minimum.x), std::max(low.y, minimum.y), 0};
                        frame.map.clipMaximum = {std::min(high.x, maximum.x), std::min(high.y, maximum.y), 0};
                    }
                }
            }
            frame.diagnostics += "; rect " + std::to_string(static_cast<int>(minimum.x * width)) + "," +
                                 std::to_string(static_cast<int>((1 - maximum.y) * height)) + "," +
                                 std::to_string(static_cast<int>((maximum.x - minimum.x) * width)) + "," +
                                 std::to_string(static_cast<int>((maximum.y - minimum.y) * height));
            if (!options.enabled)
                return;
            frame.diagnostics +=
                "; clip " + std::to_string(static_cast<int>(frame.map.clipMinimum.x * width)) + "," +
                std::to_string(static_cast<int>((1 - frame.map.clipMaximum.y) * height)) + "," +
                std::to_string(static_cast<int>((frame.map.clipMaximum.x - frame.map.clipMinimum.x) * width)) + "," +
                std::to_string(static_cast<int>((frame.map.clipMaximum.y - frame.map.clipMinimum.y) * height));
            const auto cameraPosition = api.Value<Point>(api.Call(position, api.Call(transform, camera)));
            frame.diagnostics += "; camera " + std::to_string(static_cast<int>(cameraPosition.x)) + "," +
                                 std::to_string(static_cast<int>(cameraPosition.y)) + "," +
                                 std::to_string(static_cast<int>(cameraPosition.z));
            const auto mapMatrix =
                api.Value<std::array<float, 16>>(api.Member(api.Call(transform, mapView.Get()), "localToWorldMatrix"));
            const CameraProjection projection(
                api.Value<std::array<float, 16>>(api.Member(camera, "worldToCameraMatrix")),
                api.Value<std::array<float, 16>>(api.Member(camera, "projectionMatrix")));
            const Point mapPixels{(maximum.x - minimum.x) * width, (maximum.y - minimum.y) * height, 0.f};
            const auto project = [&](Point world, Point& point) {
                world = {mapMatrix[0] * world.x + mapMatrix[8] * world.z + mapMatrix[12],
                         mapMatrix[1] * world.x + mapMatrix[9] * world.z + mapMatrix[13],
                         mapMatrix[2] * world.x + mapMatrix[10] * world.z + mapMatrix[14]};
                point = projection.Project(world);
                if (!std::isfinite(point.x) || !std::isfinite(point.y) || point.z <= 0.f || point.x < 0.f ||
                    point.x > 1.f || point.y < 0.f || point.y > 1.f)
                    return false;
                point.x = minimum.x + (maximum.x - minimum.x) * point.x;
                point.y = minimum.y + (maximum.y - minimum.y) * point.y;
                return true;
            };
            if (options.players)
                for (const auto& root : characters) {
                    void* object = root.Get();
                    const auto found = details.find(object);
                    if (!Alive(object) || found == details.end() || found->second.local)
                        continue;
                    void* body = api.Call(transform, object);
                    const Point world = api.Value<Point>(api.Call(position, body));
                    Point point;
                    if (!project(world, point))
                        continue;
                    auto& info = found->second;
                    frame.map.players.push_back({point,
                                                 point,
                                                 0,
                                                 info.health,
                                                 info.maximum,
                                                 info.ratio,
                                                 info.name,
                                                 info.weapon,
                                                 info.ally,
                                                 info.equipment,
                                                 {}});
                    CopyPlayerDetails(frame.map.players.back(), info);
                    frame.map.players.back().mapDirection =
                        MapHeading(projection, mapMatrix, world, MapPlayerDirection(body, world, info), mapPixels);
                }
            if (options.vehicles)
                for (const auto& root : vehicles) {
                    void* object = root.Get();
                    if (!Alive(object))
                        continue;
                    void* body = api.Call(transform, object);
                    const Point world = api.Value<Point>(api.Call(position, body));
                    Point point;
                    if (!project(world, point))
                        continue;
                    auto& info = details[object];
                    Point velocity;
                    float speed = -1.f;
                    if (Coordinates(api.Member(api.Member(info.model.Get(), "LinearVelocity"), "Value"), velocity))
                        speed = std::sqrt(velocity.x * velocity.x + velocity.y * velocity.y + velocity.z * velocity.z) *
                                3.6f;
                    frame.map.vehicles.push_back(
                        {point,
                         point,
                         0,
                         info.name,
                         speed,
                         MapOccupants(info),
                         MapHeading(projection, mapMatrix, world, MapVehicleForward(object, body, info), mapPixels)});
                }
            if (options.loot.enabled)
                for (const auto& source : worldItems) {
                    WorldItem item = source;
                    if (project(source.point, item.point))
                        frame.map.loot.push_back(std::move(item));
                }
            for (const auto& source : baseItems) {
                if (!options.bases.kinds[static_cast<int>(source.kind)])
                    continue;
                BaseItem item = source;
                if (project(source.point, item.point))
                    frame.map.bases.push_back(std::move(item));
            }
        }

        void* Entity(void* view) {
            if (!entities.Get())
                return nullptr;
            void* target = api.Get(view, "get_TargetObjectView");
            void* customization = api.Field(api.Get(view, "get_CustomizationView"), "_model");
            const auto character = modelsByCustomization.find(customization);
            if (character != modelsByCustomization.end())
                return character->second.Get();
            void* options = api.Field(target, "_unityRaycastTargetObjectOptions");
            void* number = api.Get(api.Get(api.Field(view, "_trunkTarget"), "get_Options"), "get_EntityId");
            if (!number)
                number = api.Field(options, "EntityId");
            if (number && std::strcmp(api.class_get_name(api.object_get_class(number)), "Int32")) {
                void* has = api.Field(number, "hasValue");
                if (has && api.Value<bool>(has))
                    number = api.Field(number, "value");
            }
            if (!number || std::strcmp(api.class_get_name(api.object_get_class(number)), "Int32"))
                return nullptr;
            const int id = api.Value<int>(number);
            if (id < 0)
                return nullptr;
            void* model{};
            const auto method = api.Method(api.object_get_class(entities.Get()), "TryGetValue", 2, nullptr, false);
            if (!method) {
                dataStatus =
                    std::string("Entity collection type: ") + api.class_get_name(api.object_get_class(entities.Get()));
                return nullptr;
            }
            int argument = id;
            const bool found = api.Value<bool>(api.Call(method, entities.Get(), {&argument, &model}));
            return found ? model : nullptr;
        }

        void Health(Details& info, float dt) {
            const auto now = GetTickCount64();
            if (now < info.nextHealth) {
                const float wanted = info.health >= 0.f && info.maximum > 0.f ? info.health / info.maximum : 1.f;
                info.ratio += (wanted - info.ratio) * (1.f - std::exp(-dt * 16.f));
                return;
            }
            info.nextHealth = now + 50;
            info.health = -1.f;
            info.maximum = 0.f;
            info.privateModel = info.privateData = info.healthField = info.partyHealth = false;
            for (void* model : {info.model.Get(), info.simulated.Get()}) {
                if (!model)
                    continue;
                void* privateModel = api.Member(model, "PrivateModel");
                void* privateData = api.Member(api.Member(model, "Data"), "PrivateData");
                info.privateModel = info.privateModel || privateModel;
                info.privateData = info.privateData || privateData;
                void* healthModel = api.Member(privateModel, "Health");
                void* healthData = api.Member(privateData, "Health");
                info.healthField = info.healthField || healthModel || healthData;
                float value = api.Number(api.Member(healthModel, "Amount")),
                      maximum = api.Number(api.Member(healthModel, "MaxAmount"));
                if (value < 0.f)
                    value = api.Number(api.Member(api.Field(healthModel, "_health"), "Value"));
                if (value < 0.f)
                    value = api.Number(api.Member(healthData, "Value"));
                if (maximum <= 0.f)
                    maximum = api.Number(api.Field(healthModel, "_maxAmount"));
                if (maximum <= 0.f && healthData)
                    maximum = api.Number(api.Member(api.Member(model, "Config"), "MaxHealth"));
                if (std::isfinite(value) && std::isfinite(maximum) && value >= 0.f && maximum > 0.f &&
                    value <= maximum) {
                    info.health = value;
                    info.maximum = maximum;
                    break;
                }
            }
            if (info.health < 0.f && info.entityId >= 0 && info.publicId >= 0) {
                const auto found = partyMembers.find(info.entityId);
                if (found != partyMembers.end()) {
                    void* member = found->second.Get();
                    void* character = PartyCharacter(member);
                    if (api.Identifier(api.Member(character, "EntityId")) == info.entityId &&
                        api.Identifier(api.Member(member, "PublicId")) == info.publicId) {
                        const float value = api.Number(api.Member(character, "Health")),
                                    maximum =
                                        api.Number(api.Member(api.Member(info.model.Get(), "Config"), "MaxHealth"));
                        if (std::isfinite(value) && std::isfinite(maximum) && value >= 0.f && maximum > 0.f &&
                            value <= maximum) {
                            info.health = value;
                            info.maximum = maximum;
                            info.partyHealth = true;
                        }
                    }
                }
            }
            if (info.health < 0.f)
                info.nextHealth = now + 500;
            const float wanted = info.health >= 0.f ? info.health / info.maximum : 1.f;
            info.ratio += (wanted - info.ratio) * (1.f - std::exp(-dt * 16.f));
        }

        SceneWork VehicleBounds(void* view, Details& info) {
            const auto now = GetTickCount64();
            if (now < info.nextBounds)
                co_return;
            std::vector<Point> points;
            bool inactive = false, typed = false, recursive = true, reverse = false;
            Root renderers(api,
                           api.Call(children,
                                    api.Call(getGameObject, view),
                                    {api.type_get_object(api.class_get_type(api.Class("UnityEngine", "Renderer"))),
                                     &typed,
                                     &recursive,
                                     &inactive,
                                     &reverse,
                                     nullptr}));
            const auto convert = [](const std::array<float, 16>& m, Point p) {
                return Point{m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12],
                             m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13],
                             m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14]};
            };
            Point minimum{1e9f, 1e9f, 1e9f}, maximum{-1e9f, -1e9f, -1e9f};
            bool found = false;
            for (void* renderer : api.Elements(renderers.Get())) {
                co_yield 0;
                scenePhase = "vehicle bounds";
                if (!Alive(view))
                    co_return;
                if (!Alive(renderer) || !Flag(renderer, "enabled"))
                    continue;
                const std::string type = api.class_get_name(api.object_get_class(renderer));
                if (type != "MeshRenderer" && type != "SkinnedMeshRenderer")
                    continue;
                Root originals(api, api.Call(getMaterials, renderer));
                if (const auto previous = meshes.find(renderer); previous != meshes.end())
                    originals = Root(api, previous->second.original.Get());
                bool physical = false;
                for (void* materialValue : api.Elements(originals.Get())) {
                    if (!Alive(materialValue) || api.Number(api.Member(materialValue, "renderQueue"), 3000.f) > 2500.f)
                        continue;
                    std::string label = api.Text(api.Member(materialValue, "name")) + " " +
                                        api.Text(api.Member(api.Member(materialValue, "shader"), "name"));
                    for (char& c : label)
                        if (c >= 'A' && c <= 'Z')
                            c = static_cast<char>(c - 'A' + 'a');
                    bool auxiliary = false;
                    for (const char* token :
                         {"hidden/", "shadow", "volume", "occlud", "collider", "collision", "invisible"})
                        if (label.find(token) != std::string::npos) {
                            auxiliary = true;
                            break;
                        }
                    if (!auxiliary) {
                        physical = true;
                        break;
                    }
                }
                void* value = api.Member(renderer, "localBounds");
                if (!physical || !value)
                    continue;
                const Bounds bounds = api.Value<Bounds>(value);
                const auto matrix =
                    api.Value<std::array<float, 16>>(api.Member(api.Call(transform, renderer), "localToWorldMatrix"));
                const auto inverse =
                    api.Value<std::array<float, 16>>(api.Member(api.Call(transform, view), "worldToLocalMatrix"));
                std::vector<Point> shape;
                if (type == "MeshRenderer")
                    try {
                        void* object = api.Call(getGameObject, renderer);
                        const auto component =
                            api.Method(api.object_get_class(object), "GetComponent", 1, "System.Type");
                        void* source = api.Member(
                            api.Call(component,
                                     object,
                                     {api.type_get_object(api.class_get_type(api.Class("UnityEngine", "MeshFilter")))}),
                            "sharedMesh");
                        if (Alive(source)) {
                            auto cached = vehicleGeometry.find(source);
                            if (cached == vehicleGeometry.end()) {
                                VehicleGeometry geometry;
                                geometry.mesh = Root(api, source);
                                std::vector<Point> vertices;
                                const float count = api.Number(api.Member(source, "vertexCount"));
                                if (count > 0.f && count <= 4096.f && Flag(source, "isReadable"))
                                    vertices = api.Packed<Point>(api.Member(source, "vertices"), 4096);
                                if (!vertices.empty())
                                    for (int x = -2; x <= 2; ++x)
                                        for (int y = -2; y <= 2; ++y)
                                            for (int z = -2; z <= 2; ++z) {
                                                if (std::abs(x) != 2 && std::abs(y) != 2 && std::abs(z) != 2)
                                                    continue;
                                                co_yield 0;
                                                scenePhase = "vehicle geometry";
                                                float best = -1e30f;
                                                Point support{};
                                                for (const auto p : vertices) {
                                                    const float projection = p.x * static_cast<float>(x) +
                                                                             p.y * static_cast<float>(y) +
                                                                             p.z * static_cast<float>(z);
                                                    if (std::isfinite(projection) && projection > best) {
                                                        best = projection;
                                                        support = p;
                                                    }
                                                }
                                                if (best > -1e30f &&
                                                    std::none_of(
                                                        geometry.points.begin(), geometry.points.end(), [&](Point p) {
                                                            return p.x == support.x && p.y == support.y &&
                                                                   p.z == support.z;
                                                        }))
                                                    geometry.points.push_back(support);
                                            }
                                cached = vehicleGeometry.emplace(source, std::move(geometry)).first;
                            }
                            shape = cached->second.points;
                        }
                    } catch (const std::exception&) {}
                if (shape.empty())
                    for (int corner = 0; corner < 8; ++corner)
                        shape.push_back({bounds.center.x + ((corner & 1) ? bounds.extents.x : -bounds.extents.x),
                                         bounds.center.y + ((corner & 2) ? bounds.extents.y : -bounds.extents.y),
                                         bounds.center.z + ((corner & 4) ? bounds.extents.z : -bounds.extents.z)});
                for (const auto local : shape) {
                    const Point point = convert(inverse, convert(matrix, local));
                    if (!std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z))
                        continue;
                    found = true;
                    points.push_back(point);
                    minimum.x = std::min(minimum.x, point.x);
                    minimum.y = std::min(minimum.y, point.y);
                    minimum.z = std::min(minimum.z, point.z);
                    maximum.x = std::max(maximum.x, point.x);
                    maximum.y = std::max(maximum.y, point.y);
                    maximum.z = std::max(maximum.z, point.z);
                }
            }
            info.nextBounds = now + 2000;
            info.vehicleBoundsValid = found;
            info.vehiclePoints = std::move(points);
            if (found) {
                info.vehicleBounds = {
                    {(minimum.x + maximum.x) * .5f, (minimum.y + maximum.y) * .5f, (minimum.z + maximum.z) * .5f},
                    {(maximum.x - minimum.x) * .5f, (maximum.y - minimum.y) * .5f, (maximum.z - minimum.z) * .5f}};
                info.vehicleBoundsValid = true;
            }
        }

        void ReadDetails(void* view, bool vehicle) {
            auto& info = details[view];
            void *entity = Entity(view), *server = api.Member(entity, "ServerModel");
            if (vehicle && !server) {
                const Point viewPosition = api.Value<Point>(api.Call(position, api.Call(transform, view)));
                float closest = 4.f;
                for (const auto& [model, point] : vehicleBindingPositions) {
                    const float dx = point.x - viewPosition.x, dy = point.y - viewPosition.y,
                                dz = point.z - viewPosition.z, distance = dx * dx + dy * dy + dz * dz;
                    if (distance < closest) {
                        closest = distance;
                        server = model;
                    }
                }
            }
            if (server != info.model.Get()) {
                info.nextHealth = 0;
                info.carriedValue = -1;
                info.nextValue = info.valueUpdated = 0;
                info.valueSources = {};
                info.mapPositionAt = info.nextMapOccupants = info.nextMapForward = 0;
                info.mapOccupants = -1;
                info.mapVehicleForwardReady = false;
                info.mapVehicleForward = {0.f, 0.f, 1.f};
            }
            info.model = Root(api, server);
            info.simulated = Root(api, api.Get(entity, "get_SimulatedModel"));
            info.local = info.model.Get() && info.model.Get() == localModel.Get();
            info.entityId = api.Identifier(api.Member(info.model.Get(), "Id"));
            info.publicId = api.Identifier(api.Member(entity, "PublicId"));
            info.clanMember = false;
            if (!vehicle)
                try {
                    info.clanMember = AimClanMember(info.publicId);
                } catch (const std::exception&) {}
            if (vehicle) {
                info.name = DescriptionName(api.Member(info.model.Get(), "VehicleType"));
                if (info.name.empty())
                    info.name = DescriptionName(api.Member(info.model.Get(), "Description"));
                if (info.name.empty())
                    info.name = "Vehicle";
                return;
            }
            void* slot = api.Member(entity, "BattleCharacterSlotModel");
            info.name = api.Text(api.Member(slot, "Nickname"));
            info.ally = false;
            if (party.Get() && info.entityId >= 0 && info.entityId <= INT_MAX) {
                const auto method = api.Method(api.object_get_class(party.Get()), "IsTeammate", 1, nullptr, false);
                int id = static_cast<int>(info.entityId);
                if (method)
                    info.ally = api.Value<bool>(api.Call(method, party.Get(), {&id}));
            }
            info.inParty = info.ally;
            if (!info.inParty && party.Get() && info.publicId >= 0) {
                const auto method = api.Method(api.object_get_class(party.Get()), "IsPartyMember", 1, nullptr, false);
                if (method)
                    info.inParty = api.Value<bool>(api.Call(method, party.Get(), {&info.publicId}));
                info.ally = info.inParty;
            }
            void* description = api.Member(slot, "Description");
            if (teams.Get() && description) {
                const auto method = api.Method(api.object_get_class(teams.Get()), "IsAlly", 1, nullptr, false);
                if (method)
                    info.ally = info.ally || api.Value<bool>(api.Call(method, teams.Get(), {description}));
            }
            void *role = api.Member(info.model.Get(), "Role"), *roleValue = api.Member(role, "Value");
            info.role = ClassifyRole(api.Text(api.Member(roleValue ? roleValue : role, "Id")));
            void* cargo = api.Member(info.model.Get(), "CargoModel");
            info.equipment = Flag(cargo, "HasCargo") ? DescriptionName(api.Member(cargo, "Cargo")) : std::string{};
            void* weaponModel = api.Get(info.model.Get(), "get_Weapon");
            void* hasWeapon = api.Get(weaponModel, "get_HasValue");
            info.weapon.clear();
            if (hasWeapon) {
                if (api.Value<bool>(hasWeapon))
                    info.weapon = api.Text(api.Get(api.Get(weaponModel, "get_Value"), "get_Id"));
                else
                    info.weapon = "Unarmed";
            }
            ReadEquipment(info, hasWeapon && api.Value<bool>(hasWeapon) ? api.Get(weaponModel, "get_Value") : nullptr);
            if (info.weapon != "Unarmed")
                for (char& c : info.weapon) {
                    if (c == '_')
                        c = ' ';
                    else if (c >= 'a' && c <= 'z')
                        c = static_cast<char>(c - 'a' + 'A');
                }
            Health(info, .1f);
        }

        void ReleaseInput() {
            if (capturedMouse.Get()) {
                api.Call(enableDevice, nullptr, {capturedMouse.Get()});
                capturedMouse.Reset();
            }
            if (capturedKeyboard.Get()) {
                api.Call(enableDevice, nullptr, {capturedKeyboard.Get()});
                capturedKeyboard.Reset();
            }
            if (inputCaptured) {
                api.Call(cursorLock, nullptr, {&savedCursorLock});
                api.Call(cursorVisible, nullptr, {&cursorWasVisible});
                inputCaptured = false;
            }
        }

        void MenuInput(bool requested) {
            DWORD foreground{};
            GetWindowThreadProcessId(GetForegroundWindow(), &foreground);
            if (!requested || foreground != GetCurrentProcessId()) {
                ReleaseInput();
                return;
            }
            if (!inputCaptured) {
                savedCursorLock = api.Value<int>(api.Call(cursorState));
                CURSORINFO info{sizeof(info)};
                cursorWasVisible = GetCursorInfo(&info) && (info.flags & CURSOR_SHOWING) != 0;
                inputCaptured = true;
            }
            const auto capture = [&](const void* current, Root& held) {
                void* device = api.Call(current);
                if (held.Get() && held.Get() != device) {
                    api.Call(enableDevice, nullptr, {held.Get()});
                    held.Reset();
                }
                if (device && !held.Get() && api.Value<bool>(api.Call(deviceEnabled, device))) {
                    bool keepSending = false;
                    Root retained(api, device);
                    api.Call(disableDevice, nullptr, {device, &keepSending});
                    held = std::move(retained);
                }
            };
            capture(mouseCurrent, capturedMouse);
            capture(keyboardCurrent, capturedKeyboard);
            int unlocked = 0;
            bool visible = true;
            api.Call(cursorLock, nullptr, {&unlocked});
            api.Call(cursorVisible, nullptr, {&visible});
            ClipCursor(nullptr);
        }

        bool Alive(void* object) {
            return object && api.Value<bool>(api.Call(alive, nullptr, {object}));
        }

        void AimMethods() {
            if (aimRaycast && aimLookSet && aimHookReady && aimParamsReady && aimWorldReady && aimTraceReady &&
                aimGameRaycast && aimGameRayResult.Get() && aimHitAt && aimIsChild && aimRayHits.Get() &&
                aimTransparentMask && aimTransparentViewMask && aimGlassSurface >= 0 && aimArmoredGlassSurface >= 0)
                return;
            const auto now = GetTickCount64();
            if (now < aimNextMethods)
                return;
            aimNextMethods = now + 5000;
            try {
                auto* physics = api.Class("UnityEngine", "Physics");
                aimRaycast = api.Method(physics, "RaycastNonAlloc", 6, "UnityEngine.Vector3", false);
                aimHitClass = api.Class("UnityEngine", "RaycastHit");
                aimHitAt = api.Method(api.Class("System", "Array"), "GetValue", 1, "System.Int32", false);
                aimIsChild = api.Method(api.Class("UnityEngine", "Transform"), "IsChildOf", 1, nullptr, false);
                if (!aimRayHits.Get())
                    aimRayHits = Root(api, api.array_new(aimHitClass, 32));
                if (aimBushLayer < 0)
                    try {
                        void* layers = api.Class("Core", "LayerId");
                        api.runtime_class_init(layers);
                        void* field = api.class_get_field_from_name(layers, "Bush");
                        void* value = field ? api.field_get_value_object(field, nullptr) : nullptr;
                        if (value && !std::strcmp(api.class_get_name(api.object_get_class(value)), "Int32")) {
                            const int layer = api.Value<int>(value);
                            if (layer >= 8 && layer <= 31)
                                aimBushLayer = layer;
                        }
                    } catch (const std::exception&) {}
                aimHitCollider = api.Method(aimHitClass, "get_collider", 0, nullptr, false);
                aimTransformRoot = api.Method(api.Class("UnityEngine", "Transform"), "get_root", 0, nullptr, false);
                aimLookSet = api.Method(
                    api.Class("Models.Models.LookDirection", "LookDirectionModel"), "Set", 3, nullptr, false);
                aimReplicatedSet =
                    api.Method(api.Class("Models.Models.ReplicatedLookDirection", "ReplicatedLookDirectionModel"),
                               "set_Value",
                               1,
                               nullptr,
                               false);
                aimTrigger =
                    api.Method(api.Class("Game.Battle.Inputs", "InputModel"), "set_IsTriggered", 1, nullptr, false);
                if (!aimShotDirection)
                    aimShotDirection = api.Method(
                        api.Class("Models.Systems", "ShotArgsSystem"), "GetShotDirection", 10, nullptr, false);
                void* inputType = api.Class("Models.Prediction.BattleInput", "BattleInputModel");
                if (!aimParamsSet)
                    aimParamsSet = api.Method(inputType, "TryGetInputData", 2, "System.Int64", false);
                aimInputLookSet = api.Method(inputType, "set_LookDirection", 1, "System.Numerics.Vector2", false);
                aimInputOffsetSet = api.Method(inputType, "set_ShotLookOffset", 1, "System.Int32", false);
                aimInputChangedSet = api.Method(inputType, "set_IsLookDirectionChanged", 1, "System.Boolean", false);
                const auto constant = [&](const char* space, const char* type, const char* name, bool byte) -> int {
                    void* klass = api.Class(space, type);
                    api.runtime_class_init(klass);
                    void* field = api.class_get_field_from_name(klass, name);
                    void* value = field ? api.field_get_value_object(field, nullptr) : nullptr;
                    if (!value || std::strcmp(api.class_get_name(api.object_get_class(value)), byte ? "Byte" : "Int32"))
                        return -1;
                    return byte ? static_cast<int>(api.Value<std::uint8_t>(value)) : api.Value<int>(value);
                };
                const int transparent = constant("Models.HitBox.Types", "HitType", "Transparent", false),
                          view = constant("Models.HitBox.Types", "HitType", "TransparentView", false);
                if (transparent > 0)
                    aimTransparentMask = transparent;
                if (view > 0)
                    aimTransparentViewMask = view;
                aimGlassSurface = constant("Models.Physics.Types", "SurfaceType", "Glass", true);
                aimArmoredGlassSurface = constant("Models.Physics.Types", "SurfaceType", "ArmoredGlass", true);
                void* worldType = api.Class("Game.Battle.Entities.Player.Updaters", "ShotBlockedUpdater");
                if (!aimWorldUpdate)
                    aimWorldUpdate = api.Method(worldType, "Update", 0, nullptr, false);
                aimWorldHitBoxes = api.Method(worldType, "GetHitBoxesData", 0, nullptr, false);
                aimGameRaycast = api.Method(api.Class("Models.Models.Raycast", "RaycastModel"),
                                            "ShotRaycast",
                                            8,
                                            "Models.Physics.Scene.PhysicsData",
                                            false);
                aimTraceMethod = api.Method(api.Class("Models.Models.Raycast", "RaycastModel"),
                                            "PredictShotRaycast",
                                            8,
                                            "Models.Physics.Scene.PhysicsData",
                                            false);
                if (!aimGameRayResult.Get()) {
                    void* resultType = api.Class("Models.Physics.Utils", "RaycastResult");
                    Root result(api, api.object_new(resultType));
                    int capacity = 64;
                    api.Call(api.Method(resultType, ".ctor", 1), result.Get(), {&capacity});
                    aimGameRayResult = std::move(result);
                }
                if (!aimProbed) {
                    const auto lookup =
                        [&](const char* space, const char* type, const char* name, unsigned count) -> const void* {
                        try {
                            return api.Method(api.Class(space, type), name, count, nullptr, false);
                        } catch (const std::exception&) {
                            return nullptr;
                        }
                    };
                    const auto code = [](const void* method) -> const void* {
                        return method ? *reinterpret_cast<const void* const*>(method) : nullptr;
                    };
                    const void* lookTick = lookup("Models.Systems", "LookDirectionSystem", "Tick", 1);
                    const void* manualUpdate = lookup("Game.Battle.Inputs", "ManualShotInputUpdater", "Update", 0);
                    const void* manualParams =
                        lookup("Game.Battle.Inputs", "ManualShotInputUpdater", "SetShotParams", 0);
                    const void* shotTick = lookup("Models.Systems", "ShotArgsSystem", "Tick", 1);
                    const void* fireTick = lookup("Models.Systems", "FireSystem", "Tick", 1);
                    char probe[400]{};
                    sprintf_s(probe,
                              "aim probe base=%p look=%p manual=%p params=%p shotargs=%p fire=%p",
                              api.module,
                              code(lookTick),
                              code(manualUpdate),
                              code(manualParams),
                              code(shotTick),
                              code(fireTick));
                    aimProbeText_ = probe;
                    aimProbed = true;
                }
            } catch (const std::exception&) {}
            if (aimShotDirection && !aimHookReady) {
                const void* code = *reinterpret_cast<const void* const*>(aimShotDirection);
                if (code) {
                    const auto state = MH_Initialize();
                    if (state == MH_OK || state == MH_ERROR_ALREADY_INITIALIZED) {
                        void* target = const_cast<void*>(code);
                        const auto created =
                            MH_CreateHook(target, &AimDirectionHook, reinterpret_cast<void**>(&aimOriginal));
                        if (created == MH_OK || (created == MH_ERROR_ALREADY_CREATED && aimOriginal)) {
                            const auto enabled = MH_EnableHook(target);
                            if (enabled == MH_OK || enabled == MH_ERROR_ENABLED) {
                                aimHookReady = true;
                                aimHookOwner = this;
                            }
                        }
                    }
                }
            }
            if (aimParamsSet && aimInputLookSet && aimInputOffsetSet && aimInputChangedSet && !aimParamsReady) {
                const void* code = *reinterpret_cast<const void* const*>(aimParamsSet);
                if (code) {
                    const auto state = MH_Initialize();
                    if (state == MH_OK || state == MH_ERROR_ALREADY_INITIALIZED) {
                        void* target = const_cast<void*>(code);
                        const auto created =
                            MH_CreateHook(target, &AimParamsHook, reinterpret_cast<void**>(&aimParamsOriginal));
                        if (created == MH_OK || (created == MH_ERROR_ALREADY_CREATED && aimParamsOriginal)) {
                            const auto enabled = MH_EnableHook(target);
                            if (enabled == MH_OK || enabled == MH_ERROR_ENABLED) {
                                aimParamsReady = true;
                                aimHookOwner = this;
                            }
                        }
                    }
                }
            }
            if (aimWorldUpdate && aimWorldHitBoxes && aimGameRaycast && aimGameRayResult.Get() && !aimWorldReady) {
                const void* code = *reinterpret_cast<const void* const*>(aimWorldUpdate);
                if (code) {
                    const auto state = MH_Initialize();
                    if (state == MH_OK || state == MH_ERROR_ALREADY_INITIALIZED) {
                        void* target = const_cast<void*>(code);
                        const auto created =
                            MH_CreateHook(target, &AimWorldHook, reinterpret_cast<void**>(&aimWorldOriginal));
                        if (created == MH_OK || (created == MH_ERROR_ALREADY_CREATED && aimWorldOriginal)) {
                            const auto enabled = MH_EnableHook(target);
                            if (enabled == MH_OK || enabled == MH_ERROR_ENABLED) {
                                aimWorldReady = true;
                                aimHookOwner = this;
                            }
                        }
                    }
                }
            }
            if (aimTraceMethod && !aimTraceReady) {
                const void* code = *reinterpret_cast<const void* const*>(aimTraceMethod);
                if (code) {
                    const auto state = MH_Initialize();
                    if (state == MH_OK || state == MH_ERROR_ALREADY_INITIALIZED) {
                        void* target = const_cast<void*>(code);
                        const auto created =
                            MH_CreateHook(target, &AimTraceHook, reinterpret_cast<void**>(&aimTraceOriginal));
                        if (created == MH_OK || (created == MH_ERROR_ALREADY_CREATED && aimTraceOriginal)) {
                            const auto enabled = MH_EnableHook(target);
                            if (enabled == MH_OK || enabled == MH_ERROR_ENABLED) {
                                aimTraceReady = true;
                                aimHookOwner = this;
                            }
                        }
                    }
                }
            }
        }

        void AimCaptureWorld(void* updater) {
            try {
                if (!entities.Get() || api.Field(updater, "_battleEntitiesModel") != entities.Get())
                    return;
                if (aimWorldUpdater.Get() != updater)
                    aimWorldUpdater = Root(api, updater);
                ++aimWorldCalls;
            } catch (const std::exception& error) {
                aimWorldError = std::string(error.what()).substr(0, 64);
            }
        }

        static void __fastcall AimWorldHook(void* self, const void* method) {
            aimWorldOriginal(self, method);
            Scene* owner = aimHookOwner;
            if (owner && GetCurrentThreadId() == owner->aimThread.load()) {
                __try {
                    owner->AimCaptureWorld(self);
                } __except (EXCEPTION_EXECUTE_HANDLER) {}
            }
        }

        void AimPhysicsSnapshot() {
            aimPhysicsData.Reset();
            aimHitBoxesData.Reset();
            aimGameRayModel.Reset();
            if (!aimWorldUpdater.Get() || !aimWorldHitBoxes)
                return;
            try {
                if (api.Field(aimWorldUpdater.Get(), "_battleEntitiesModel") != entities.Get())
                    return;
                aimPhysicsData = Root(api, api.Get(api.Field(aimWorldUpdater.Get(), "_physicsSceneModel"), "get_Data"));
                aimHitBoxesData = Root(api, api.Call(aimWorldHitBoxes, aimWorldUpdater.Get()));
                aimGameRayModel = Root(api, api.Field(aimWorldUpdater.Get(), "_raycastModel"));
                aimWorldError.clear();
            } catch (const std::exception& error) {
                aimPhysicsData.Reset();
                aimHitBoxesData.Reset();
                aimGameRayModel.Reset();
                aimWorldError = std::string(error.what()).substr(0, 64);
            }
        }

        bool AimVehicleHitBoxes(void* model,
                                std::array<Point, 64>& points,
                                std::array<unsigned, 64>& groups,
                                unsigned& count,
                                int selected = -1,
                                void* snapshot = nullptr,
                                int previousId = -1) {
            count = 0;
            groups.fill(0);
            if (!snapshot)
                snapshot = aimHitBoxesData.Get();
            aimVehicleError = "snapshot unavailable";
            if (!model || !snapshot || !aimHitAt)
                return false;
            try {
                aimVehicleError = "hitbox index unavailable";
                void* value = api.Member(api.Member(model, "HitBoxId"), "Id");
                if (!value)
                    return false;
                int id = api.Value<int>(value);
                if (previousId >= 0)
                    id = previousId;
                Root nodes(api, api.Member(api.Member(snapshot, "HitBoxes"), "Nodes"));
                if (!nodes.Get())
                    return false;
                Root box;
                void* target = api.Get(model, "get_BodyId");
                if (!target)
                    return false;
                const auto body = api.Value<AimBodyId>(target);
                value = api.Member(snapshot, "TickIndex");
                const bool indexed = value && api.Value<std::int64_t>(value) > 0;
                if (indexed && id >= 0 && static_cast<unsigned>(id) < api.array_length(nodes.Get())) {
                    box = Root(api, api.Call(aimHitAt, nodes.Get(), {&id}));
                    value = api.Member(box.Get(), "BodyId");
                    if (!value || !(api.Value<AimBodyId>(value) == body))
                        box.Reset();
                }
                aimVehicleError = "hitbox body unavailable";
                if (!box.Get()) {
                    Root links(api, api.Member(api.Member(snapshot, "HitBoxes"), "Links"));
                    Root next(api, api.Member(links.Get(), "Next"));
                    value = api.Member(links.Get(), "Count");
                    if (!value || !next.Get())
                        return false;
                    const int active = api.Value<int>(value);
                    if (active < 0 || static_cast<unsigned>(active) > api.array_length(nodes.Get()))
                        return false;
                    value = api.Member(links.Get(), "Root");
                    if (!value)
                        return false;
                    id = api.Value<int>(value);
                    for (int visited = 0; id >= 0 && visited < active; ++visited) {
                        if (static_cast<unsigned>(id) >= api.array_length(nodes.Get()) ||
                            static_cast<unsigned>(id) >= api.array_length(next.Get()))
                            return false;
                        Root candidate(api, api.Call(aimHitAt, nodes.Get(), {&id}));
                        value = api.Member(candidate.Get(), "BodyId");
                        if (value && api.Value<AimBodyId>(value) == body) {
                            box = std::move(candidate);
                            break;
                        }
                        value = api.Call(aimHitAt, next.Get(), {&id});
                        if (!value)
                            return false;
                        id = api.Value<int>(value);
                    }
                    if (!box.Get())
                        return false;
                }
                aimVehicleError = "hitbox parts unavailable";
                value = api.Member(box.Get(), "PartsStartPointer");
                if (!value)
                    return false;
                const int first = api.Value<int>(value);
                value = api.Member(box.Get(), "PartsCount");
                if (!value)
                    return false;
                const int size = api.Value<int>(value);
                value = api.Member(snapshot, "HitBoxesPartsSize");
                if (!value)
                    return false;
                const int used = api.Value<int>(value);
                Root parts(api, api.Member(snapshot, "HitBoxesParts"));
                if (!parts.Get() || first < 0 || size <= 0 || size > 64 || used < 0 ||
                    static_cast<unsigned>(used) > api.array_length(parts.Get()) || first > used ||
                    size > used - first || selected < -1 || selected >= size)
                    return false;
                const auto constant = [&](const char* space, const char* type, const char* name) -> int {
                    void* klass = api.Class(space, type);
                    api.runtime_class_init(klass);
                    void* field = api.class_get_field_from_name(klass, name);
                    void* boxed = field ? api.field_get_value_object(field, nullptr) : nullptr;
                    return boxed ? api.Value<int>(boxed) : -1;
                };
                const int headMask = constant("Models.HitBox.Types", "HitType", "Head"),
                          legsMask = constant("Models.HitBox.Types", "HitType", "Legs");
                const int sphere = constant("Models.HitBox.Data.Shapes", "HitBoxShapeType", "Sphere"),
                          capsule = constant("Models.HitBox.Data.Shapes", "HitBoxShapeType", "Capsule");
                aimVehicleError = "hitbox shape types unavailable";
                if (headMask <= 0 || legsMask <= 0 || sphere < 0 || capsule < 0 || sphere == capsule)
                    return false;
                aimVehicleError = "hitbox shapes unavailable";
                Root shapes(api, api.Member(snapshot, "Shapes"));
                if (!shapes.Get())
                    return false;
                for (int relative = selected < 0 ? 0 : selected; relative < (selected < 0 ? size : selected + 1);
                     ++relative) {
                    int index = first + relative;
                    Root part(api, api.Call(aimHitAt, parts.Get(), {&index}));
                    value = api.Member(part.Get(), "HitType");
                    if (!value)
                        return false;
                    const int hitType = api.Value<int>(value);
                    value = api.Member(part.Get(), "ShapeType");
                    if (!value)
                        return false;
                    const int shapeType = api.Value<int>(value);
                    if (shapeType != sphere && shapeType != capsule)
                        continue;
                    value = api.Member(part.Get(), "ShapeId");
                    if (!value)
                        return false;
                    int shapeId = api.Value<int>(value);
                    Root list(api, api.Member(shapes.Get(), shapeType == sphere ? "Spheres" : "Capsules"));
                    value = api.Member(list.Get(), "Count");
                    if (!value)
                        return false;
                    const int shapeCount = api.Value<int>(value);
                    Root shapeNodes(api, api.Member(list.Get(), "Nodes"));
                    if (!shapeNodes.Get() || shapeId < 0 || shapeId >= shapeCount || shapeCount < 0 ||
                        static_cast<unsigned>(shapeCount) > api.array_length(shapeNodes.Get()))
                        return false;
                    Root shape(api, api.Call(aimHitAt, shapeNodes.Get(), {&shapeId}));
                    std::array<float, 6> bounds{};
                    unsigned axis = 0;
                    for (const char* name : {"MinX", "MinY", "MinZ", "MaxX", "MaxY", "MaxZ"}) {
                        value = api.Member(shape.Get(), name);
                        if (!value)
                            return false;
                        bounds[axis++] = api.Value<float>(value);
                    }
                    for (unsigned component = 0; component < 3; ++component)
                        if (!std::isfinite(bounds[component]) || !std::isfinite(bounds[component + 3]) ||
                            bounds[component] > bounds[component + 3])
                            return false;
                    const auto slot = static_cast<size_t>(relative);
                    points[slot] = {bounds[0] * .5f + bounds[3] * .5f,
                                    bounds[1] * .5f + bounds[4] * .5f,
                                    bounds[2] * .5f + bounds[5] * .5f};
                    groups[slot] = (hitType & headMask)   ? AimHead
                                   : (hitType & legsMask) ? AimLegs
                                                          : (AimBody | AimArms);
                }
                count = static_cast<unsigned>(size);
                const bool found = std::any_of(groups.begin(), groups.begin() + count, [](unsigned group) {
                    return group != 0;
                });
                aimVehicleError = found ? "" : "no supported hitbox parts";
                return found;
            } catch (const std::exception& error) {
                aimVehicleError = std::string(error.what()).substr(0, 64);
                return false;
            }
        }

        bool AimTransparentHit(void* hit) {
            if (!aimTransparentMask || !aimTransparentViewMask || aimGlassSurface < 0 || aimArmoredGlassSurface < 0)
                return false;
            void* value = api.Member(hit, "HitType");
            if (!value)
                return false;
            const int type = api.Value<int>(value);
            if (!(type & aimTransparentMask))
                return false;
            value = api.Member(hit, "SurfaceType");
            if (!value)
                return false;
            const int surface = static_cast<int>(api.Value<std::uint8_t>(value));
            return surface != aimArmoredGlassSurface &&
                   (surface == aimGlassSurface || (type & aimTransparentViewMask) != 0);
        }

        bool AimGameRaycast(Point origin, Point point, void* owner, Point* contactPoint = nullptr) {
            const auto target = aimBodies.find(owner);
            if (target == aimBodies.end() || !aimGameRaycast || !aimHitAt || !aimGameRayResult.Get() ||
                !aimGameRayModel.Get() || !aimPhysicsData.Get() || !aimHitBoxesData.Get())
                return false;
            Point direction{point.x - origin.x, point.y - origin.y, point.z - origin.z};
            const float squared = direction.x * direction.x + direction.y * direction.y + direction.z * direction.z;
            if (!std::isfinite(origin.x) || !std::isfinite(origin.y) || !std::isfinite(origin.z) ||
                !std::isfinite(squared) || squared < .0001f)
                return false;
            float distance = std::sqrt(squared), offset = 0.f;
            direction = {direction.x / distance, direction.y / distance, direction.z / distance};
            try {
                ++aimGameRayCalls;
                api.Call(aimGameRaycast,
                         aimGameRayModel.Get(),
                         {aimPhysicsData.Get(),
                          aimHitBoxesData.Get(),
                          &origin,
                          &direction,
                          &distance,
                          &offset,
                          &aimLocalBody,
                          aimGameRayResult.Get()});
                void* value = api.Member(aimGameRayResult.Get(), "HitCount");
                if (!value)
                    return false;
                const int count = api.Value<int>(value);
                Root hits(api, api.Member(aimGameRayResult.Get(), "Hits"));
                if (!hits.Get() || count < 0 || static_cast<unsigned>(count) > api.array_length(hits.Get()) ||
                    count > 4096)
                    return false;
                float firstTarget = std::numeric_limits<float>::infinity(),
                      firstObstacle = std::numeric_limits<float>::infinity();
                AimBodyId obstacle{};
                for (int index = 0; index < count; ++index) {
                    Root hit(api, api.Call(aimHitAt, hits.Get(), {&index}));
                    if (!hit.Get())
                        return false;
                    value = api.Member(hit.Get(), "ContactBodyId");
                    if (!value)
                        return false;
                    const auto body = api.Value<AimBodyId>(value);
                    value = api.Member(hit.Get(), "ContactSqrDistance");
                    if (!value)
                        return false;
                    const float contact = api.Value<float>(value);
                    if (!std::isfinite(contact) || contact < 0.f || contact > squared + .01f)
                        return false;
                    if (body == aimLocalBody)
                        continue;
                    if (body == target->second)
                        firstTarget = std::min(firstTarget, contact);
                    else if (AimTransparentHit(hit.Get()))
                        ++aimTransparentHits;
                    else if (contact < firstObstacle) {
                        firstObstacle = contact;
                        obstacle = body;
                    }
                }
                if (std::isfinite(firstTarget) && firstTarget < firstObstacle) {
                    if (contactPoint) {
                        const float hitDistance = std::min(distance, std::sqrt(firstTarget) + .01f);
                        *contactPoint = {origin.x + direction.x * hitDistance,
                                         origin.y + direction.y * hitDistance,
                                         origin.z + direction.z * hitDistance};
                    }
                    return true;
                }
                if (!std::isfinite(firstObstacle)) {
                    aimLastBlocker = "no target contact";
                    return false;
                }
                aimLastBlocker = "body " + std::to_string(obstacle.value) + ":" + std::to_string(obstacle.type);
                return false;
            } catch (const std::exception& error) {
                aimWorldError = std::string(error.what()).substr(0, 64);
                return false;
            }
        }

        bool AimPath(Point origin, Point point, void* owner) {
            if (aimWorldUpdater.Get())
                return AimGameRaycast(origin, point, owner);
            return AimRaycast(origin, point, owner);
        }

        bool AimRaycast(Point origin, Point point, void* owner) {
            if (!aimRaycast || !aimHitAt || !aimIsChild || !aimRayHits.Get() || !owner)
                return false;
            Point delta{point.x - origin.x, point.y - origin.y, point.z - origin.z};
            const float length = std::sqrt(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z);
            if (!std::isfinite(origin.x) || !std::isfinite(origin.y) || !std::isfinite(origin.z) ||
                !std::isfinite(length) || length < .01f)
                return false;
            const float inverse = 1.f / length;
            delta = {delta.x * inverse, delta.y * inverse, delta.z * inverse};
            unsigned layers = ~(1u << 2);
            if (aimBushLayer >= 8 && aimBushLayer <= 31)
                layers &= ~(1u << static_cast<unsigned>(aimBushLayer));
            float distance = length;
            int mask = static_cast<int>(layers), trigger = 1;
            try {
                Root result(
                    api,
                    api.Call(aimRaycast, nullptr, {&origin, &delta, aimRayHits.Get(), &distance, &mask, &trigger}));
                if (!result.Get())
                    return false;
                const int count = api.Value<int>(result.Get());
                if (count < 0 || count >= 32)
                    return false;
                bool targetHit = false;
                for (int index = 0; index < count; ++index) {
                    Root hit(api, api.Call(aimHitAt, aimRayHits.Get(), {&index}));
                    if (!hit.Get())
                        return false;
                    void* value = api.Get(hit.Get(), "get_distance");
                    if (!value)
                        return false;
                    const float hitDistance = api.Value<float>(value);
                    if (!std::isfinite(hitDistance) || hitDistance < 0.f || hitDistance > length + .001f)
                        return false;
                    void* collider = api.Get(hit.Get(), "get_collider");
                    if (!Alive(collider))
                        return false;
                    void* hitTransform = api.Get(collider, "get_transform");
                    if (!Alive(hitTransform))
                        return false;
                    if (aimLocalRoot) {
                        void* local = api.Call(aimIsChild, hitTransform, {aimLocalRoot});
                        if (!local)
                            return false;
                        if (api.Value<bool>(local))
                            continue;
                    }
                    void* target = api.Call(aimIsChild, hitTransform, {owner});
                    if (!target || !api.Value<bool>(target)) {
                        aimLastBlocker = api.Text(api.Get(collider, "get_name")).substr(0, 64);
                        return false;
                    }
                    targetHit = true;
                }
                return targetHit;
            } catch (const std::exception&) {
                return false;
            }
        }

        static bool AimVisible(void* context, const aim::Vec3& from, const aim::Vec3& to, void* owner) {
            return static_cast<Scene*>(context)->AimPath({from.x, from.y, from.z}, {to.x, to.y, to.z}, owner);
        }

        static bool AimSurface(void* context,
                               const aim::Vec3& from,
                               const aim::Vec3& direction,
                               float range,
                               void* owner,
                               aim::Vec3& contact) {
            auto* scene = static_cast<Scene*>(context);
            if (!scene->aimWorldUpdater.Get())
                return false;
            ++scene->aimSurfaceCalls;
            Point point{};
            const bool hit = scene->AimGameRaycast(
                {from.x, from.y, from.z},
                {from.x + direction.x * range, from.y + direction.y * range, from.z + direction.z * range},
                owner,
                &point);
            if (hit) {
                ++scene->aimSurfaceHits;
                contact = {point.x, point.y, point.z};
            }
            return hit;
        }

        bool AimClanMember(std::int64_t publicId) {
            if (publicId < 0 || !aimClan.Get())
                return false;
            const auto method = api.Method(api.object_get_class(aimClan.Get()), "HasMember", 1, "System.Int64", false);
            return method && api.Value<bool>(api.Call(method, aimClan.Get(), {&publicId}));
        }

        bool AimRefreshShot(aim::Vec3& direction, const Point* camera, const Point* shot) {
            if (!aimShotValid || GetTickCount64() - aimShotAt > 150 || !camera || !shot)
                return false;
            DWORD foreground{};
            GetWindowThreadProcessId(GetForegroundWindow(), &foreground);
            if (foreground != GetCurrentProcessId())
                return false;
            try {
                void* owner = aimTargetRoot.Get();
                void* bone = aimTargetBone.Get();
                void* model = aimTargetModel.Get();
                if (!Alive(owner) || !Alive(bone) || !Alive(aimCameraTransform.Get()) || !model ||
                    Flag(model, "IsDead"))
                    return false;
                if (aimShotSettings.ignoreClanMembers && AimClanMember(aimTargetPublicId))
                    return false;
                const bool inVehicle = Flag(api.Member(model, "InVehicleModel"), "IsInsideVehicle");
                if (aimShotSettings.ignoreCars && inVehicle)
                    return false;
                if (inVehicle != (aimTargetVehiclePart >= 0))
                    return false;
                if (!(aimShotChance <
                      static_cast<double>(inVehicle ? aimShotSettings.vehicleHitchance : aimShotSettings.hitchance)))
                    return false;
                if (aimShotSettings.ignoreKnock && (Flag(api.Member(model, "KnockoutModel"), "IsKnockedOut") ||
                                                    Flag(api.Member(model, "KnockdownModel"), "IsActive")))
                    return false;
                if (aimShotSettings.ignoreInvulnerable && Flag(api.Member(model, "ImmuneStateModel"), "IsActive"))
                    return false;
                void* value{};
                Point current{};
                if (inVehicle) {
                    std::array<Point, 64> points{};
                    std::array<unsigned, 64> groups{};
                    unsigned count{};
                    if (!AimVehicleHitBoxes(aimTargetSimulation.Get(), points, groups, count, aimTargetVehiclePart) ||
                        !groups[static_cast<size_t>(aimTargetVehiclePart)])
                        return false;
                    current = points[static_cast<size_t>(aimTargetVehiclePart)];
                } else {
                    value = api.Call(position, bone);
                    if (!value)
                        return false;
                    current = api.Value<Point>(value);
                }
                const aim::Vec3 point = aim::Vec3{current.x, current.y, current.z} + aimBoneOffset;
                const aim::Vec3 offset = point - aim::Vec3{camera->x, camera->y, camera->z};
                const float distance = aim::Length(offset);
                if (!aim::Finite(offset) || !std::isfinite(distance) || distance < .01f || distance > aimShotRange)
                    return false;
                value = api.Get(aimCameraTransform.Get(), "get_forward");
                if (!value)
                    return false;
                const Point forward = api.Value<Point>(value);
                const aim::Vec3 look{forward.x, forward.y, forward.z};
                if (!aim::Finite(look) || aim::Length(look) < .5f ||
                    aim::AngleBetween(look, offset) > aimShotSettings.fov)
                    return false;
                direction = offset * (1.f / distance);
                if (aimShotSettings.onlyYaw && std::abs(direction.y - look.y) > .001f)
                    return false;
                const Point target{point.x, point.y, point.z};
                if (!AimPath(*camera, target, owner) || !AimPath(*shot, target, owner))
                    return false;
                value = api.Member(aimHitBoxesData.Get(), "TickIndex");
                aimRequestedShot = {point,
                                    {camera->x, camera->y, camera->z},
                                    direction,
                                    aimBoneOffset,
                                    GetTickCount64(),
                                    value ? api.Value<std::int64_t>(value) : -1,
                                    inVehicle,
                                    aimTargetVehiclePart};
                return true;
            } catch (const std::exception&) {
                return false;
            }
        }

        bool AimRefreshGuarded(aim::Vec3& direction, const Point* camera, const Point* shot) {
            __try {
                return AimRefreshShot(direction, camera, shot);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                aimShotValid = false;
                return false;
            }
        }

        bool AimVehicleInput(aim::Vec3& direction, std::int64_t playerTime, void* input) {
            aimVehicleShotError = "vehicle shot timing unavailable";
            try {
                void* value = api.Member(aimBattleTime.Get(), "ServerTickPeriod");
                if (!value || aimRequestedShot.tick < 1)
                    return false;
                const int period = api.Value<int>(value);
                if (period <= 0)
                    return false;
                value = api.Member(input, "ShotSimulatedTimeOffset");
                if (!value)
                    return false;
                const int offset = api.Value<int>(value);
                if (offset < 0 || offset >= period)
                    return false;
                Root local(api, api.Get(api.Get(entities.Get(), "get_Player"), "get_ServerModel"));
                Root privateModel(api, api.Member(local.Get(), "PrivateModel"));
                value = api.Member(input, "IsRollbackValueChanged");
                if (!value)
                    return false;
                const bool changed = api.Value<bool>(value);
                value = changed ? api.Member(input, "RollbackValue")
                                : api.Member(api.Member(privateModel.Get(), "IndexRollback"), "Value");
                if (!value)
                    return false;
                const auto rollback = api.Value<std::int64_t>(value);
                if (rollback < 0)
                    return false;
                const auto indexByTime =
                    api.Method(api.object_get_class(aimBattleTime.Get()), "GetTickIndexByTs", 1, "System.Int64", false);
                if (!indexByTime)
                    return false;
                value = api.Call(indexByTime, aimBattleTime.Get(), {&playerTime});
                if (!value)
                    return false;
                const auto playerTick = api.Value<std::int64_t>(value);
                if (playerTick <= rollback)
                    return false;
                const std::int64_t wanted = playerTick - rollback - 1;
                Root collection(
                    api, api.Member(api.Field(aimWorldUpdater.Get(), "_hitBoxesModel"), "HitBoxesDataCollection"));
                if (!collection.Get())
                    return false;
                const auto get = api.Method(api.object_get_class(collection.Get()), "Get", 1, "System.Int64", false);
                if (!get)
                    return false;
                const auto snapshot = [&](std::int64_t index) {
                    Root data(api, api.Call(get, collection.Get(), {&index}));
                    void* stamp = api.Member(data.Get(), "TickIndex");
                    if (!stamp || api.Value<std::int64_t>(stamp) != index)
                        return Root{};
                    return data;
                };
                const auto original = aimRequestedShot.point;
                auto target = original;
                std::array<Point, 64> points{};
                std::array<unsigned, 64> groups{};
                unsigned count{};
                Root previous = snapshot(wanted);
                const auto savedError = aimVehicleError;
                aimVehicleShotError = "vehicle shot snapshot unavailable";
                if (!previous.Get() ||
                    !AimVehicleHitBoxes(
                        aimTargetSimulation.Get(), points, groups, count, aimTargetVehiclePart, previous.Get())) {
                    aimVehicleShotError += " " + aimVehicleError;
                    aimVehicleError = savedError;
                    return false;
                }
                const auto slot = static_cast<size_t>(aimTargetVehiclePart);
                const auto p0 = points[slot];
                const unsigned group = groups[slot], parts = count;
                if (!group)
                    return false;
                target = aim::Vec3{p0.x, p0.y, p0.z} + aimBoneOffset;
                aimVehicleStep = 0.f;
                if (offset) {
                    Root current = snapshot(wanted + 1);
                    if (!current.Get() ||
                        !AimVehicleHitBoxes(
                            aimTargetSimulation.Get(), points, groups, count, aimTargetVehiclePart, current.Get()) ||
                        count != parts || groups[slot] != group) {
                        aimVehicleShotError = "vehicle interpolation unavailable " + aimVehicleError;
                        aimVehicleError = savedError;
                        return false;
                    }
                    const auto p1 = points[slot];
                    const auto step = aim::Vec3{p1.x - p0.x, p1.y - p0.y, p1.z - p0.z};
                    if (!aim::Finite(step) || aim::Length(step) > 3.f) {
                        aimVehicleShotError = "vehicle motion discontinuity";
                        aimVehicleError = savedError;
                        return false;
                    }
                    aimVehicleStep = aim::Length(step);
                    target = target + step * (static_cast<float>(offset) / static_cast<float>(period));
                }
                aimVehicleError = savedError;
                aimVehicleLead = aim::Length(target - original);
                aimVehicleOffset = offset;
                aimVehiclePeriod = period;
                aimVehicleShotError = "vehicle shot camera unavailable";
                Root cameraModel(api, api.Member(privateModel.Get(), "CameraModel"));
                Root coordinates(api, api.Member(local.Get(), "Transform"));
                if (!coordinates.Get() || !cameraModel.Get())
                    return false;
                std::array<float, 3> xyz{};
                unsigned axis = 0;
                for (const char* name : {"X", "Y", "Z"}) {
                    value = api.Member(coordinates.Get(), name);
                    if (!value)
                        return false;
                    xyz[axis++] = api.Value<float>(value);
                }
                Point shotPosition{xyz[0], xyz[1], xyz[2]};
                if (!aim::Finite({shotPosition.x, shotPosition.y, shotPosition.z}))
                    return false;
                const auto calculate = api.Method(
                    api.object_get_class(cameraModel.Get()), "CalculateCameraPositionForShot", 5, nullptr, false);
                void* sphere = api.Field(aimWorldUpdater.Get(), "_sphereCastModel");
                if (!calculate || !sphere || !aimPhysicsData.Get())
                    return false;
                auto origin = aimRequestedShot.camera;
                for (unsigned iteration = 0; iteration < 4; ++iteration) {
                    const auto delta = target - origin;
                    const float distance = aim::Length(delta);
                    if (!std::isfinite(distance) || distance < .01f || distance > aimShotRange)
                        return false;
                    direction = delta * (1.f / distance);
                    const float yaw = std::atan2(direction.x, direction.z) * .5f,
                                pitch = -std::asin(std::clamp(direction.y, -1.f, 1.f)) * .5f;
                    std::array<float, 4> rotation{std::sin(pitch) * std::cos(yaw),
                                                  std::cos(pitch) * std::sin(yaw),
                                                  -std::sin(pitch) * std::sin(yaw),
                                                  std::cos(pitch) * std::cos(yaw)};
                    value = api.Call(calculate,
                                     cameraModel.Get(),
                                     {&shotPosition, &rotation, &playerTime, sphere, aimPhysicsData.Get()});
                    if (!value)
                        return false;
                    const auto p = api.Value<Point>(value);
                    origin = {p.x, p.y, p.z};
                    if (!aim::Finite(origin) || aim::Length(origin - aimRequestedShot.camera) > 5.f)
                        return false;
                }
                const auto delta = target - origin;
                const float distance = aim::Length(delta);
                if (!std::isfinite(distance) || distance < .01f || distance > aimShotRange)
                    return false;
                direction = delta * (1.f / distance);
                value = api.Get(aimCameraTransform.Get(), "get_forward");
                if (!value)
                    return false;
                const auto p = api.Value<Point>(value);
                const aim::Vec3 look{p.x, p.y, p.z};
                if (!aim::Finite(look) || aim::AngleBetween(look, direction) > aimShotSettings.fov ||
                    (aimShotSettings.onlyYaw && std::abs(direction.y - look.y) > .001f))
                    return false;
                aimRequestedShot.point = target;
                aimRequestedShot.camera = origin;
                aimRequestedShot.direction = direction;
                aimRequestedShot.tick = wanted;
                if (!offset)
                    ++aimVehicleExact;
                else
                    ++aimVehiclePredicted;
                aimVehicleShotError.clear();
                return true;
            } catch (const std::exception& error) {
                aimVehicleShotError = std::string(error.what()).substr(0, 64);
                return false;
            }
        }

        bool AimInputDirection(aim::Vec3& direction, std::int64_t playerTime, void* input) {
            try {
                if (!aimShotValid || !Alive(aimCameraTransform.Get()))
                    return false;
                if (aimShotSettings.bind != VK_LBUTTON &&
                    (!aimShotSettings.bind || (GetAsyncKeyState(aimShotSettings.bind) & 0x8000) == 0))
                    return false;
                void* value = api.Call(position, aimCameraTransform.Get());
                if (!value)
                    return false;
                const Point camera = api.Value<Point>(value);
                AimPhysicsSnapshot();
                if (!AimRefreshShot(direction, &camera, &camera))
                    return false;
                return aimTargetVehiclePart < 0 || AimVehicleInput(direction, playerTime, input);
            } catch (const std::exception&) {
                return false;
            }
        }

        bool AimInputGuarded(aim::Vec3& direction, std::int64_t playerTime, void* input) {
            __try {
                return AimInputDirection(direction, playerTime, input);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                aimShotValid = false;
                return false;
            }
        }

        void AimRestoreInput(void* input, AimSavedInput& saved, bool sent) {
            if (!saved.active)
                return;
            try {
                api.Call(aimInputLookSet, input, {&saved.look});
                api.Call(aimInputOffsetSet, input, {&saved.offset});
                api.Call(aimInputChangedSet, input, {&saved.changed});
                if (sent && saved.corrected) {
                    aimNeedsRestore = true;
                    if (aimRestoreModel.Get() != input)
                        aimRestoreModel = Root(api, input);
                    ++aimAppliedCalls;
                } else if (sent && saved.restoring) {
                    aimNeedsRestore = false;
                    aimRestoreModel.Reset();
                }
                saved.active = false;
            } catch (const std::exception& error) {
                aimInputError = std::string(error.what()).substr(0, 64);
            }
        }

        void AimRestoreInputGuarded(void* input, AimSavedInput& saved, bool sent) {
            __try {
                AimRestoreInput(input, saved, sent);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                aimShotValid = false;
            }
        }

        bool AimPrepareInput(void* input, AimSavedInput& saved, std::int64_t playerTime) {
            if (!input || !aimInputLookSet || !aimInputOffsetSet || !aimInputChangedSet)
                return false;
            const bool serialize = playerTime > 0;
            try {
                void* value = api.Get(input, "get_IsShot");
                if (!value)
                    return false;
                const bool shot = api.Value<bool>(value);
                const bool restoring = aimNeedsRestore && aimRestoreModel.Get() == input;
                if ((!shot || !serialize) && !restoring)
                    return false;
                if (shot && serialize)
                    ++aimInputShots;
                aim::Vec3 direction{};
                const bool corrected = serialize && shot && AimInputGuarded(direction, playerTime, input);
                if (serialize && shot && !corrected)
                    ++aimBlockedCalls;
                if (!corrected && !restoring)
                    return false;
                value = api.Get(input, "get_LookDirection");
                if (!value)
                    return false;
                saved.look = api.Value<AimLookAngles>(value);
                value = api.Get(input, "get_ShotLookOffset");
                if (!value)
                    return false;
                saved.offset = api.Value<int>(value);
                value = api.Get(input, "get_IsLookDirectionChanged");
                if (!value)
                    return false;
                saved.changed = api.Value<bool>(value);
                saved.active = true;
                saved.corrected = corrected;
                saved.restoring = restoring;
                if (corrected) {
                    const AimLookAngles angles{std::atan2(direction.x, direction.z),
                                               -std::asin(std::clamp(direction.y, -1.f, 1.f))};
                    if (!std::isfinite(angles.yaw) || !std::isfinite(angles.pitch))
                        throw std::runtime_error("Invalid shot look angles");
                    AimLookAngles next = angles;
                    api.Call(aimInputLookSet, input, {&next});
                }
                if (shot) {
                    int offset = 0;
                    api.Call(aimInputOffsetSet, input, {&offset});
                }
                bool changed = true;
                api.Call(aimInputChangedSet, input, {&changed});
                return true;
            } catch (const std::exception& error) {
                aimInputError = std::string(error.what()).substr(0, 64);
                AimRestoreInputGuarded(input, saved, false);
                return false;
            }
        }

        bool AimPrepareInputGuarded(void* input, AimSavedInput& saved, std::int64_t playerTime) {
            __try {
                return AimPrepareInput(input, saved, playerTime);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                AimRestoreInputGuarded(input, saved, false);
                aimShotValid = false;
                return false;
            }
        }

        static bool __fastcall AimParamsHook(void* self, std::int64_t playerTime, void* data, const void* method) {
            Scene* owner = aimHookOwner;
            AimSavedInput saved{};
            SprintSavedInput sprintSaved{};
            bool prepared{}, sprintPrepared{}, sent{};
            if (owner) {
                ++owner->aimParamsCalls;
                if (GetCurrentThreadId() == owner->aimThread.load() && data)
                    prepared = owner->AimPrepareInputGuarded(self, saved, playerTime);
            }
            if (owner && data)
                sprintPrepared = owner->SprintPrepareGuarded(self, sprintSaved);
            __try {
                sent = aimParamsOriginal(self, playerTime, data, method);
            } __finally {
                if (sprintPrepared)
                    owner->SprintRestoreInput(self, sprintSaved, sent && playerTime > 0);
                if (prepared)
                    owner->AimRestoreInputGuarded(self, saved, sent && playerTime > 0);
            }
            return sent;
        }

        void AimObserveShot(void* boxes,
                            const aim::Vec3* look,
                            const aim::Vec3* camera,
                            const aim::Vec3* shot,
                            const aim::Vec3& direction,
                            const bool* miss) {
            aimTraceArmed = false;
            if (!aimRequestedShot.at || GetTickCount64() - aimRequestedShot.at > 150 || !look || !camera || !shot ||
                !miss)
                return;
            try {
                if (!aim::Finite(*look) || !aim::Finite(*camera) || !aim::Finite(*shot) || !aim::Finite(direction) ||
                    aim::Length(direction) < .5f)
                    return;
                const float angle = aim::AngleBetween(*look, aimRequestedShot.direction);
                if (angle > .1f) {
                    ++aimObservedDifferent;
                    return;
                }
                aimTraceArmed = aimRequestedShot.vehicle;
                aimTraceBaseDirection = direction;
                ++aimObservedMatches;
                aimObservedLook = angle;
                aimObservedVehicle = aimRequestedShot.vehicle;
                aimObservedMuzzle = *miss;
                aimObservedCamera = aim::Length(*camera - aimRequestedShot.camera);
                aimObservedError.clear();
                const aim::Vec3 from = *miss ? *shot : *camera, unit = direction * (1.f / aim::Length(direction));
                const auto distance = [&](const aim::Vec3& point) {
                    const auto delta = point - from;
                    return aim::Length(delta - unit * aim::Dot(delta, unit));
                };
                aimObservedMiss = distance(aimRequestedShot.point);
                aimObservedNativeMiss = aimObservedTargetGap = -1.f;
                void* value = api.Member(boxes, "TickIndex");
                const auto stamp = value ? api.Value<std::int64_t>(value) : 0;
                aimObservedInterpolated = stamp == 0;
                aimObservedTickDelta = stamp > 0 ? stamp - aimRequestedShot.tick : 0;
                if (aimRequestedShot.vehicle && aimRequestedShot.part >= 0) {
                    std::array<Point, 64> points{};
                    std::array<unsigned, 64> groups{};
                    unsigned count{};
                    const auto savedError = aimVehicleError;
                    const bool found = AimVehicleHitBoxes(
                        aimTargetSimulation.Get(), points, groups, count, aimRequestedShot.part, boxes);
                    if (!found)
                        aimObservedError = aimVehicleError;
                    aimVehicleError = savedError;
                    if (found) {
                        const auto point = points[static_cast<size_t>(aimRequestedShot.part)];
                        const aim::Vec3 native = aim::Vec3{point.x, point.y, point.z} + aimRequestedShot.offset;
                        aimObservedTargetGap = aim::Length(native - aimRequestedShot.point);
                        aimObservedNativeMiss = distance(native);
                    }
                }
            } catch (const std::exception& error) {
                aimObservedError = std::string(error.what()).substr(0, 64);
            }
        }

        void AimObserveTrace(void* boxes, const aim::Vec3* from, const aim::Vec3* direction, void* result) {
            if (!aimTraceArmed || !aimRequestedShot.at || GetTickCount64() - aimRequestedShot.at > 150 || !from ||
                !direction || !result)
                return;
            try {
                if (!aim::Finite(*from) || !aim::Finite(*direction) || aim::Length(*direction) < .5f)
                    return;
                ++aimTraceCalls;
                const bool moving = aimVehicleStep > .1f;
                if (moving)
                    ++aimTraceMovingCalls;
                aimTraceAngle = aim::AngleBetween(*direction, aimTraceBaseDirection);
                aimTraceMiss = aimTraceGap = -1.f;
                aimTraceError.clear();
                void* value = api.Member(boxes, "TickIndex");
                const auto stamp = value ? api.Value<std::int64_t>(value) : 0;
                aimTraceInterpolated = stamp == 0;
                aimTraceTicks = stamp > 0 ? stamp - aimRequestedShot.tick : 0;
                std::array<Point, 64> points{};
                std::array<unsigned, 64> groups{};
                unsigned count{};
                const auto savedError = aimVehicleError;
                const bool found =
                    AimVehicleHitBoxes(aimTargetSimulation.Get(), points, groups, count, aimRequestedShot.part, boxes);
                if (!found)
                    aimTraceError = aimVehicleError;
                aimVehicleError = savedError;
                if (found) {
                    const auto p = points[static_cast<size_t>(aimRequestedShot.part)];
                    const auto point = aim::Vec3{p.x, p.y, p.z} + aimRequestedShot.offset;
                    const auto delta = point - *from, unit = *direction * (1.f / aim::Length(*direction));
                    aimTraceMiss = aim::Length(delta - unit * aim::Dot(delta, unit));
                    aimTraceGap = aim::Length(point - aimRequestedShot.point);
                }
                value = api.Get(aimTargetModel.Get(), "get_BodyId");
                if (!value)
                    return;
                const auto target = api.Value<AimBodyId>(value);
                value = api.Member(result, "HitCount");
                if (!value)
                    return;
                const int size = api.Value<int>(value);
                Root hits(api, api.Member(result, "Hits"));
                if (!hits.Get() || size < 0 || size > 4096 ||
                    static_cast<unsigned>(size) > api.array_length(hits.Get()))
                    return;
                bool contacted = false;
                float closest = std::numeric_limits<float>::infinity();
                aimTraceClosest = {};
                aimTraceHitType = aimTraceSurface = -1;
                for (int index = 0; index < size; ++index) {
                    Root hit(api, api.Call(aimHitAt, hits.Get(), {&index}));
                    value = api.Member(hit.Get(), "ContactBodyId");
                    if (!value)
                        continue;
                    const auto body = api.Value<AimBodyId>(value);
                    if (body == target)
                        contacted = true;
                    value = api.Member(hit.Get(), "ContactSqrDistance");
                    if (!value)
                        continue;
                    const float distance = api.Value<float>(value);
                    if (std::isfinite(distance) && distance >= 0.f && distance < closest) {
                        closest = distance;
                        aimTraceClosest = body;
                        value = api.Member(hit.Get(), "HitType");
                        aimTraceHitType = value ? api.Value<int>(value) : -1;
                        value = api.Member(hit.Get(), "SurfaceType");
                        aimTraceSurface = value ? static_cast<int>(api.Value<std::uint8_t>(value)) : -1;
                    }
                }
                if (contacted) {
                    ++aimTraceTargets;
                    if (moving)
                        ++aimTraceMovingTargets;
                }
            } catch (const std::exception& error) {
                aimTraceError = std::string(error.what()).substr(0, 64);
            }
        }

        static void __fastcall AimTraceHook(void* self,
                                            void* physics,
                                            void* boxes,
                                            const aim::Vec3* from,
                                            const aim::Vec3* direction,
                                            float range,
                                            float offset,
                                            AimBodyId body,
                                            void* result,
                                            const void* method) {
            aimTraceOriginal(self, physics, boxes, from, direction, range, offset, body, result, method);
            Scene* owner = aimHookOwner;
            if (owner && GetCurrentThreadId() == owner->aimThread.load() && body == owner->aimLocalBody) {
                __try {
                    owner->AimObserveTrace(boxes, from, direction, result);
                } __except (EXCEPTION_EXECUTE_HANDLER) {}
            }
        }

        static aim::Vec3 __fastcall AimDirectionHook(void* self,
                                                     void* physics,
                                                     void* boxes,
                                                     void* look,
                                                     void* camera,
                                                     void* shot,
                                                     AimBodyId body,
                                                     float range,
                                                     float blockable,
                                                     float offset,
                                                     void* miss,
                                                     const void* method) {
            Scene* owner = aimHookOwner;
            if (owner) {
                ++owner->aimHookCalls;
                if (GetCurrentThreadId() == owner->aimThread.load() && body == owner->aimLocalBody && look)
                    ++owner->aimLocalCalls;
            }
            const auto direction =
                aimOriginal(self, physics, boxes, look, camera, shot, body, range, blockable, offset, miss, method);
            if (owner && GetCurrentThreadId() == owner->aimThread.load() && body == owner->aimLocalBody) {
                __try {
                    owner->AimObserveShot(boxes,
                                          static_cast<const aim::Vec3*>(look),
                                          static_cast<const aim::Vec3*>(camera),
                                          static_cast<const aim::Vec3*>(shot),
                                          direction,
                                          static_cast<const bool*>(miss));
                } __except (EXCEPTION_EXECUTE_HANDLER) {}
            }
            return direction;
        }

        static void AimWrite(void* context, const aim::Vec3& value, float yaw, float pitch) {
            auto& self = *static_cast<Scene*>(context);
            if (!self.aimLookSet || !self.aimLook.Get())
                return;
            Point direction{value.x, value.y, value.z};
            const auto matches = [&]() {
                void* current = self.api.Get(self.aimLook.Get(), "get_Value");
                if (!current)
                    return false;
                const Point read = self.api.Value<Point>(current);
                const float dx = read.x - direction.x, dy = read.y - direction.y, dz = read.z - direction.z;
                return std::isfinite(dx) && dx * dx + dy * dy + dz * dz < 1e-4f;
            };
            for (int attempt = 0; attempt < 2; ++attempt) {
                try {
                    if (self.aimWriteMode_ == 2 || (self.aimWriteMode_ == 0 && attempt == 1)) {
                        self.api.Call(self.aimLookSet, self.aimLook.Get(), {&direction, &yaw, &pitch});
                        if (matches()) {
                            self.aimWriteMode_ = 2;
                            break;
                        }
                    } else {
                        Point* lookPointer = &direction;
                        self.api.Call(self.aimLookSet, self.aimLook.Get(), {&lookPointer, &yaw, &pitch});
                        if (matches()) {
                            self.aimWriteMode_ = 1;
                            break;
                        }
                    }
                } catch (const std::exception&) {
                    return;
                }
                if (self.aimWriteMode_ != 0)
                    break;
            }
            if (self.aimWriteMode_ == 0) {
                try {
                    Point* lookPointer = &direction;
                    self.api.Call(self.aimLookSet, self.aimLook.Get(), {&lookPointer, &yaw, &pitch});
                } catch (const std::exception&) {
                    return;
                }
            }
            if (self.aimReplicatedSet && self.aimReplicated.Get())
                try {
                    self.api.Call(self.aimReplicatedSet, self.aimReplicated.Get(), {&direction});
                } catch (const std::exception&) {}
        }

        static void AimTrigger(void* context) {
            auto& self = *static_cast<Scene*>(context);
            const auto now = GetTickCount64();
            if (now < self.aimClickAt)
                return;
            INPUT input{};
            input.type = INPUT_MOUSE;
            input.mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
            if (SendInput(1, &input, sizeof(input))) {
                self.aimClickAt = now + 60;
                self.aimMouseUp = now + 28;
            }
        }

        void AimReset() {
            aimRuntime.Reset();
            aimLook.Reset();
            aimReplicated.Reset();
            aimInput.Reset();
            aimTargetRoot.Reset();
            aimTargetBone.Reset();
            aimTargetModel.Reset();
            aimTargetSimulation.Reset();
            aimCameraTransform.Reset();
            aimLocalRoot = nullptr;
            aimWasFiring = false;
            aimShotEnd = 0;
            aimShotValid = false;
            aimRequestedShot = {};
            aimTraceArmed = false;
        }

        void AimGuarded(const Settings& settings, Frame& frame, Point eye, float dt) {
            __try {
                AimTick(settings, frame, eye, dt);
                if (frame.aimState != "aim fault")
                    aimFaults_ = 0;
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                if (++aimFaults_ >= 3) {
                    aimFaultUntil_ = GetTickCount64() + 3000;
                    aimFaults_ = 0;
                }
                aimRuntime.Reset();
                aimWasFiring = false;
                aimShotValid = false;
                frame.aimTargetFound = false;
                frame.aimState = "aim fault";
            }
        }

        void AimTick(const Settings& settings, Frame& frame, Point eye, float dt) {
            const auto tick = GetTickCount64();
            aimThread = GetCurrentThreadId();
            aimShotValid = false;
            aimVehicleSeen = aimVehicleNative = aimVehicleSamples = 0;
            if (tick < aimFaultUntil_) {
                aimRuntime.Reset();
                frame.aimState = "aim cooldown";
                return;
            }
            if (aimMouseUp && tick >= aimMouseUp) {
                INPUT input{};
                input.type = INPUT_MOUSE;
                input.mi.dwFlags = MOUSEEVENTF_LEFTUP;
                SendInput(1, &input, sizeof(input));
                aimMouseUp = 0;
            }
            frame.aimTargetFound = false;
            frame.aimCandidates = 0;
            frame.aimTarget = 0;
            frame.aimSamples = 0;
            if (!aimProbeText_.empty()) {
                frame.message += " | " + aimProbeText_;
                aimProbeText_.clear();
            }
            const auto& a = settings.aim;
            if (!a.enabled || !localModel.Get()) {
                AimReset();
                frame.aimState = a.enabled ? "player unavailable" : "off";
                return;
            }
            if (settings.menuOpen) {
                AimReset();
                frame.aimState = "menu";
                return;
            }
            DWORD foreground{};
            GetWindowThreadProcessId(GetForegroundWindow(), &foreground);
            const bool focused = foreground == GetCurrentProcessId();
            if (!focused) {
                AimReset();
                frame.aimState = "unfocused";
                return;
            }
            AimMethods();
            if (!aimRaycast || !aimLookSet) {
                AimReset();
                frame.aimState = "game api unavailable";
                return;
            }
            if (!aimHookReady) {
                AimReset();
                frame.aimState = "shot hook unavailable";
                return;
            }
            if (!aimParamsReady) {
                AimReset();
                frame.aimState = "shot input hook unavailable";
                return;
            }
            if (!aimProbeText_.empty()) {
                frame.aimState = aimProbeText_;
                aimProbeText_.clear();
                return;
            }
            void* localView{};
            for (const auto& root : characters) {
                const auto found = details.find(root.Get());
                if (found != details.end() && found->second.local && Alive(root.Get())) {
                    localView = root.Get();
                    break;
                }
            }
            if (!localView) {
                AimReset();
                frame.aimState = "local view unavailable";
                return;
            }
            try {
                aimLocalRoot = api.Call(transform, localView);
            } catch (const std::exception&) {
                AimReset();
                frame.aimState = "local view unavailable";
                return;
            }
            if (!aimLocalRoot) {
                AimReset();
                frame.aimState = "local view unavailable";
                return;
            }
            try {
                aimLook = Root(api, api.Member(localModel.Get(), "LookDirection"));
                aimReplicated = Root(api, api.Member(localModel.Get(), "ReplicatedLookDirection"));
                aimInput = Root(api, api.Member(localModel.Get(), "Input"));
            } catch (const std::exception&) {
                AimReset();
                frame.aimState = "look unavailable";
                return;
            }
            if (!aimLook.Get()) {
                AimReset();
                frame.aimState = "look unavailable";
                return;
            }
            void* body = api.Get(localModel.Get(), "get_BodyId");
            if (!body) {
                AimReset();
                frame.aimState = "local body unavailable";
                return;
            }
            aimLocalBody = api.Value<AimBodyId>(body);
            AimPhysicsSnapshot();
            aimBodies.clear();
            void* camera = api.Call(mainCamera);
            if (!Alive(camera)) {
                frame.aimState = "camera unavailable";
                return;
            }
            void* cameraTransform = api.Call(transform, camera);
            if (aimCameraTransform.Get() != cameraTransform)
                aimCameraTransform = Root(api, cameraTransform);
            void* value = api.Get(cameraTransform, "get_forward");
            if (!value) {
                frame.aimState = "camera direction unavailable";
                return;
            }
            Point look = api.Value<Point>(value);
            const float lookLength = std::sqrt(look.x * look.x + look.y * look.y + look.z * look.z);
            if (!std::isfinite(lookLength) || lookLength < .5f) {
                frame.aimState = "camera direction unavailable";
                return;
            }
            look = {look.x / lookLength, look.y / lookLength, look.z / lookLength};
            void* fire = api.Member(localModel.Get(), "FireModel");
            const bool firing = fire ? Flag(fire, "IsInProcess") : false;
            const auto shotEnd = fire ? api.Value<std::int64_t>(api.Get(fire, "get_ShotEndTs")) : 0;
            if (firing && (!aimWasFiring || shotEnd != aimShotEnd))
                ++aimShot;
            aimWasFiring = firing;
            aimShotEnd = shotEnd;
            void* weaponSlot = api.Member(localModel.Get(), "Weapon");
            void* hasWeapon = weaponSlot ? api.Get(weaponSlot, "get_HasValue") : nullptr;
            const bool armed = hasWeapon && api.Value<bool>(hasWeapon);
            void* weapon = armed ? api.Get(weaponSlot, "get_Value") : nullptr;
            const float range = weapon ? std::max(2.f, api.Number(api.Get(weapon, "get_Range"), 600.f)) : 600.f;
            const bool ready = armed && !firing;
            const bool bound = a.bind && (GetAsyncKeyState(a.bind) & 0x8000) != 0;
            std::vector<aim::Sample> samples;
            samples.reserve(characters.size());
            std::map<void*, std::array<int, 15>> vehicleParts;
            const float coarseFov = std::clamp(a.fov, .1f, 30.f);
            for (const auto& root : characters) {
                const auto found = details.find(root.Get());
                if (found == details.end())
                    continue;
                auto& info = found->second;
                if (!info.model.Get() || info.local || !Alive(root.Get()))
                    continue;
                Point center{};
                try {
                    center = api.Value<Point>(api.Call(position, api.Call(transform, root.Get())));
                } catch (const std::exception&) {
                    continue;
                }
                const bool inVehicle = Flag(api.Member(info.model.Get(), "InVehicleModel"), "IsInsideVehicle");
                if (inVehicle)
                    ++aimVehicleSeen;
                if (inVehicle && a.ignoreCars)
                    continue;
                std::array<Point, 64> vehiclePoints{};
                std::array<unsigned, 64> vehicleGroups{};
                unsigned vehicleCount{};
                if (inVehicle) {
                    if (!AimVehicleHitBoxes(info.simulated.Get(), vehiclePoints, vehicleGroups, vehicleCount))
                        continue;
                    ++aimVehicleNative;
                    for (unsigned i = 0; i < vehicleCount; ++i)
                        if (vehicleGroups[i]) {
                            center = vehiclePoints[i];
                            break;
                        }
                }
                const float dx = center.x - eye.x, dy = center.y - eye.y, dz = center.z - eye.z,
                            distance = std::sqrt(dx * dx + dy * dy + dz * dz);
                if (!std::isfinite(distance) || distance < 1.f || distance > range)
                    continue;
                const float cosine =
                    std::clamp((look.x * dx + look.y * dy + look.z * dz) / std::max(distance, .01f), -1.f, 1.f);
                const float angle = std::acos(cosine) * 57.2957795130823f -
                                    std::asin(std::clamp(2.5f / distance, 0.f, 1.f)) * 57.2957795130823f;
                if (angle > coarseFov)
                    continue;
                aim::Sample sample{};
                sample.id = info.entityId >= 0
                                ? static_cast<std::uint64_t>(info.entityId) + 1
                                : static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(root.Get()));
                sample.owner = api.Call(transform, root.Get());
                sample.health = info.health;
                sample.maxHealth = info.maximum;
                if (void* targetBody = api.Get(info.model.Get(), "get_BodyId"))
                    aimBodies.insert_or_assign(sample.owner, api.Value<AimBodyId>(targetBody));
                sample.kind = info.role == PlayerRole::Civilian ? AimCivilian
                              : info.role == PlayerRole::Robber ? AimRobs
                              : info.role == PlayerRole::Police ? AimPolice
                                                                : 0u;
                sample.ally = info.ally;
                sample.local = info.local;
                sample.clanMember = a.ignoreClanMembers && AimClanMember(info.publicId);
                sample.inVehicle = inVehicle;
                sample.knocked = Flag(api.Member(info.model.Get(), "KnockoutModel"), "IsKnockedOut") ||
                                 Flag(api.Member(info.model.Get(), "KnockdownModel"), "IsActive");
                sample.dead = Flag(info.model.Get(), "IsDead") || (info.health == 0.f && !sample.knocked);
                sample.immune = Flag(api.Member(info.model.Get(), "ImmuneStateModel"), "IsActive");
                try {
                    Skeleton(root.Get());
                } catch (const std::exception&) {
                    continue;
                }
                std::array<Point, 15> points{};
                std::array<bool, 15> valid{};
                for (size_t i = 0; i < info.bones.size(); ++i) {
                    void* bone = info.bones[i].Get();
                    if (!bone || !Alive(bone))
                        continue;
                    try {
                        points[i] = api.Value<Point>(api.Call(position, bone));
                    } catch (const std::exception&) {
                        continue;
                    }
                    valid[i] = std::isfinite(points[i].x) && std::isfinite(points[i].y) && std::isfinite(points[i].z);
                }
                if (inVehicle) {
                    std::array<int, 15> parts{};
                    parts.fill(-1);
                    for (size_t i = 0; i < points.size(); ++i) {
                        if (!valid[i])
                            continue;
                        const unsigned group = i == 2 ? AimHead : i < 2 ? AimBody : i < 9 ? AimArms : AimLegs;
                        float closest = std::numeric_limits<float>::infinity();
                        for (unsigned part = 0; part < vehicleCount; ++part)
                            if (vehicleGroups[part] & group) {
                                const float x = vehiclePoints[part].x - points[i].x,
                                            y = vehiclePoints[part].y - points[i].y,
                                            z = vehiclePoints[part].z - points[i].z;
                                const float gap = x * x + y * y + z * z;
                                if (gap < closest) {
                                    closest = gap;
                                    parts[i] = static_cast<int>(part);
                                }
                            }
                        valid[i] = parts[i] >= 0;
                        if (valid[i])
                            points[i] = vehiclePoints[static_cast<size_t>(parts[i])];
                    }
                    vehicleParts.emplace(sample.owner, parts);
                }
                for (size_t i = 0; i < points.size(); ++i) {
                    sample.bones[i] = {points[i].x, points[i].y, points[i].z};
                    sample.valid[i] = valid[i];
                }
                samples.push_back(std::move(sample));
                if (inVehicle)
                    ++aimVehicleSamples;
            }
            frame.aimSamples = static_cast<unsigned>(samples.size());
            aim::View view{};
            view.eye = {eye.x, eye.y, eye.z};
            view.look = {look.x, look.y, look.z};
            view.dt = std::clamp(dt, .001f, .05f);
            view.bound = bound;
            view.focused = focused;
            view.weaponReady = ready;
            view.firing = firing;
            view.shotIndex = aimShot;
            view.weaponRange = range;
            const aim::Sink sink{this, &AimVisible, nullptr, &AimTrigger, &AimSurface};
            const auto result = aimRuntime.Evaluate(a, view, samples, sink);
            aimShotValid = result.state == aim::Result::Selected;
            if (aimShotValid) {
                aimShotValue = result.direction;
                aimShotAt = tick;
                aimShotSettings = a;
                aimShotRange = range;
                aimShotValid = false;
                aimShotChance = result.chancePercent;
                for (const auto& root : characters) {
                    const auto found = details.find(root.Get());
                    if (found == details.end())
                        continue;
                    auto& info = found->second;
                    const auto id = info.entityId >= 0
                                        ? static_cast<std::uint64_t>(info.entityId) + 1
                                        : static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(root.Get()));
                    if (id != result.targetId || result.boneIndex >= info.bones.size())
                        continue;
                    const auto sample = std::find_if(samples.begin(), samples.end(), [&](const auto& item) {
                        return item.id == id;
                    });
                    if (sample == samples.end() || !sample->valid[result.boneIndex])
                        break;
                    aimTargetVehiclePart = -1;
                    if (sample->inVehicle) {
                        const auto parts = vehicleParts.find(result.owner);
                        if (parts == vehicleParts.end() || parts->second[result.boneIndex] < 0)
                            break;
                        aimTargetVehiclePart = parts->second[result.boneIndex];
                    }
                    if (aimTargetRoot.Get() != result.owner)
                        aimTargetRoot = Root(api, result.owner);
                    if (aimTargetBone.Get() != info.bones[result.boneIndex].Get())
                        aimTargetBone = Root(api, info.bones[result.boneIndex].Get());
                    if (aimTargetModel.Get() != info.model.Get())
                        aimTargetModel = Root(api, info.model.Get());
                    if (aimTargetSimulation.Get() != info.simulated.Get())
                        aimTargetSimulation = Root(api, info.simulated.Get());
                    aimTargetPublicId = info.publicId;
                    aimBoneOffset = result.aimPoint - sample->bones[result.boneIndex];
                    aimShotValid = aimTargetRoot.Get() && aimTargetBone.Get() && aimTargetModel.Get();
                    break;
                }
            }
            frame.aimTargetFound = result.state == aim::Result::Selected;
            frame.aimCandidates = result.candidates;
            frame.aimTarget = static_cast<unsigned>(result.targetId);
            switch (result.state) {
                case aim::Result::Disabled:
                    frame.aimState = "off";
                    break;
                case aim::Result::Menu:
                    frame.aimState = "menu";
                    break;
                case aim::Result::NoView:
                    frame.aimState = "no view";
                    break;
                case aim::Result::NoCandidate:
                    frame.aimState = "no target";
                    break;
                case aim::Result::Waiting:
                    frame.aimState = "reaction delay";
                    break;
                case aim::Result::Selected:
                    frame.aimState = result.chancePassed ? "tracking" : "hitchance skip";
                    break;
            }
        }

        void Integer(void* object, const char* property, int value) {
            api.Call(setInt, object, {api.string_new(property), &value});
        }

        void SetProperty(void* object, const char* method, void* value) {
            api.Call(api.Method(api.object_get_class(object), method, 1), object, {value});
        }

        void* VisibilitySourceMesh(void* renderer) {
            if (void* source = api.Get(renderer, "get_sharedMesh"))
                return source;
            void* object = api.Call(getGameObject, renderer);
            const auto component = api.Method(api.object_get_class(object), "GetComponent", 1, "System.Type");
            return api.Get(api.Call(component,
                                    object,
                                    {api.type_get_object(api.class_get_type(api.Class("UnityEngine", "MeshFilter")))}),
                           "get_sharedMesh");
        }

        bool ChamsGeometry(Mesh& mesh) {
            if (mesh.vehicle)
                return true;
            const auto unavailable = [&](const char* reason) {
                skinColorError = reason;
                ++skinColorFallbacks;
                if (void* source = mesh.sourceGeometry.Get()) {
                    auto& failure = geometryFailures[source];
                    if (!failure.source.Get())
                        failure.source = Root(api, source);
                    failure.seen = GetTickCount64();
                    failure.retry =
                        failure.seen + std::min<ULONGLONG>(30000, 1000ULL << std::min(failure.attempts, 5u));
                    ++failure.attempts;
                }
                return false;
            };
            mesh.sourceGeometry = Root(api, VisibilitySourceMesh(mesh.renderer.Get()));
            void* source = mesh.sourceGeometry.Get();
            if (!Alive(source))
                return unavailable("waiting for skin mesh");
            int attribute = 3;
            void* type = api.object_get_class(source);
            if (!api.Value<bool>(api.Call(api.Method(type, "HasVertexAttribute", 1), source, {&attribute})))
                return true;
            const auto integer = [&](const char* name) {
                return api.Value<int>(api.Call(api.Method(type, name, 1), source, {&attribute}));
            };
            const int count = api.Value<int>(api.Get(source, "get_vertexCount"));
            int stream = integer("GetVertexAttributeStream");
            const int offset = integer("GetVertexAttributeOffset"), format = integer("GetVertexAttributeFormat"),
                      dimension = integer("GetVertexAttributeDimension");
            const int buffers = api.Value<int>(api.Get(source, "get_vertexBufferCount"));
            if (stream < 0 || stream >= buffers)
                return unavailable("waiting for source skin vertex buffer");
            const int stride =
                api.Value<int>(api.Call(api.Method(type, "GetVertexBufferStride", 1), source, {&stream}));
            if (count <= 0 || count > 500000 || offset < 0 || stride <= 0 || format < 0 || format > 3 ||
                dimension < 1 || dimension > 4)
                return unavailable("unsupported skin vertex layout");
            const auto native = api.Method(type, "GetNativeVertexBufferPtr", 1);
            auto* original = static_cast<ID3D11Buffer*>(api.Value<void*>(api.TryCall(native, source, {&stream})));
            if (!original)
                return unavailable("source skin vertex buffer is not ready");
            std::vector<unsigned char> bytes;
            const auto read = geometryReadback.Read(original, bytes);
            if (read != mesh_io::ReadbackCache::State::Unavailable && buffers <= 4 &&
                !api.Value<bool>(api.Get(source, "get_isReadable"))) {
                std::vector<unsigned char> prefetched;
                for (int index = 0; index < buffers; ++index)
                    if (index != stream)
                        geometryReadback.Read(
                            static_cast<ID3D11Buffer*>(api.Value<void*>(api.TryCall(native, source, {&index}))),
                            prefetched);
                geometryReadback.Read(
                    static_cast<ID3D11Buffer*>(api.Value<void*>(api.Get(source, "GetNativeIndexBufferPtr"))),
                    prefetched);
            }
            if (read == mesh_io::ReadbackCache::State::Pending)
                return false;
            if (read != mesh_io::ReadbackCache::State::Ready)
                return unavailable("skin vertex readback unavailable");
            if (!mesh_io::WhiteColors(bytes,
                                      static_cast<size_t>(count),
                                      static_cast<size_t>(stride),
                                      static_cast<size_t>(offset),
                                      format,
                                      dimension))
                return true;
            Root copy(api,
                      api.Call(api.Method(api.Class("UnityEngine", "Object"), "Instantiate", 1, "UnityEngine.Object"),
                               nullptr,
                               {source}));
            if (!Alive(copy.Get()) || copy.Get() == source)
                return unavailable("skin mesh copy is not ready");
            mesh.cleanGeometry = std::move(copy);
            int retain = 32;
            api.Call(hideFlags, mesh.cleanGeometry.Get(), {&retain});
            if (api.Value<bool>(api.Get(mesh.cleanGeometry.Get(), "get_isReadable"))) {
                Root colors(api, api.array_new(api.Class("UnityEngine", "Color32"), static_cast<size_t>(count)));
                auto* data = static_cast<unsigned char*>(colors.Get()) + api.array_object_header_size();
                std::memset(data, 0xff, static_cast<size_t>(count) * 4u);
                SetProperty(mesh.cleanGeometry.Get(), "set_colors32", colors.Get());
            } else {
                const int copiedBuffers = api.Value<int>(api.Get(mesh.cleanGeometry.Get(), "get_vertexBufferCount"));
                if (stream >= copiedBuffers) {
                    if (buffers > 4)
                        return unavailable("unsupported skin stream count");
                    Root attributes(api, api.Get(source, "GetVertexAttributesAlloc"));
                    if (!attributes.Get())
                        return unavailable("skin vertex layout is unavailable");
                    std::vector<std::vector<unsigned char>> streams;
                    std::vector<int> strides;
                    for (int index = 0; index < buffers; ++index) {
                        const int width =
                            api.Value<int>(api.Call(api.Method(type, "GetVertexBufferStride", 1), source, {&index}));
                        std::vector<unsigned char> data;
                        if (index == stream)
                            data = bytes;
                        else {
                            const auto state = geometryReadback.Read(
                                static_cast<ID3D11Buffer*>(api.Value<void*>(api.Call(native, source, {&index}))), data);
                            if (state == mesh_io::ReadbackCache::State::Pending)
                                return false;
                            if (state != mesh_io::ReadbackCache::State::Ready)
                                return unavailable("skin stream readback unavailable");
                        }
                        if (width <= 0 || data.size() / static_cast<size_t>(width) < static_cast<size_t>(count))
                            return unavailable("incomplete skin vertex stream");
                        streams.push_back(std::move(data));
                        strides.push_back(width);
                    }

                    int indexFormat = api.Value<int>(api.Get(source, "get_indexFormat"));
                    int indexSize = indexFormat == 0 ? 2 : indexFormat == 1 ? 4 : 0;
                    std::vector<unsigned char> indexBytes;
                    const auto indexState = geometryReadback.Read(
                        static_cast<ID3D11Buffer*>(api.Value<void*>(api.Get(source, "GetNativeIndexBufferPtr"))),
                        indexBytes);
                    if (indexState == mesh_io::ReadbackCache::State::Pending)
                        return false;
                    if (indexState != mesh_io::ReadbackCache::State::Ready)
                        return unavailable("skin index readback unavailable");
                    if (!indexSize || indexBytes.empty())
                        return unavailable("empty skin index buffer");
                    int parts = api.Value<int>(api.Get(source, "get_subMeshCount"));
                    if (parts <= 0 || parts > 128)
                        return unavailable("unsupported skin submesh count");
                    std::vector<Root> submeshes;
                    for (int index = 0; index < parts; ++index) {
                        submeshes.emplace_back(api, api.Call(api.Method(type, "GetSubMesh", 1), source, {&index}));
                        if (!submeshes.back().Get())
                            return unavailable("skin submesh is unavailable");
                    }
                    std::vector<std::pair<std::int64_t, std::int64_t>> ranges;
                    for (const auto& part : submeshes)
                        ranges.emplace_back(api.Identifier(api.Get(part.Get(), "get_indexStart")),
                                            api.Identifier(api.Get(part.Get(), "get_indexCount")));
                    const int levels = std::max(1, api.Value<int>(api.Get(source, "get_lodCount")));
                    if (levels > 32)
                        return unavailable("unsupported skin LOD count");
                    std::vector<Root> lodRanges;
                    if (levels > 1)
                        for (int part = 0; part < parts; ++part)
                            for (int level = 0; level < levels; ++level) {
                                lodRanges.emplace_back(
                                    api, api.Call(api.Method(type, "GetLod", 2), source, {&part, &level}));
                                if (!lodRanges.back().Get())
                                    return unavailable("skin LOD range is unavailable");
                                ranges.emplace_back(api.Identifier(api.Field(lodRanges.back().Get(), "m_IndexStart")),
                                                    api.Identifier(api.Field(lodRanges.back().Get(), "m_IndexCount")));
                            }
                    int indices = mesh_io::IndexCountForRanges(ranges, indexBytes.size(), indexFormat);
                    if (!indices) {
                        const auto reason = "skin index ranges invalid: bytes=" + std::to_string(indexBytes.size()) +
                                            " format=" + std::to_string(indexFormat) +
                                            " parts=" + std::to_string(parts);
                        return unavailable(reason.c_str());
                    }
                    int vertices = count, zero = 0, flags = 0;
                    api.Call(api.Method(type, "SetVertexBufferParamsFromArray", 2),
                             mesh.cleanGeometry.Get(),
                             {&vertices, attributes.Get()});
                    for (int index = 0; index < buffers; ++index) {
                        void* data = streams[static_cast<size_t>(index)].data();
                        int width = strides[static_cast<size_t>(index)];
                        if (api.Value<int>(api.Call(api.Method(type, "GetVertexBufferStride", 1),
                                                    mesh.cleanGeometry.Get(),
                                                    {&index})) != width)
                            return unavailable("skin copy vertex layout changed");
                        api.Call(api.Method(type, "InternalSetVertexBufferData", 7),
                                 mesh.cleanGeometry.Get(),
                                 {&index, &data, &zero, &zero, &vertices, &width, &flags});
                    }
                    api.Call(api.Method(type, "SetIndexBufferParams", 2),
                             mesh.cleanGeometry.Get(),
                             {&indices, &indexFormat});
                    void* indexData = indexBytes.data();
                    api.Call(api.Method(type, "InternalSetIndexBufferData", 6),
                             mesh.cleanGeometry.Get(),
                             {&indexData, &zero, &zero, &indices, &indexSize, &flags});
                    SetProperty(mesh.cleanGeometry.Get(), "set_subMeshCount", &parts);
                    for (int index = 0; index < parts; ++index)
                        api.Call(api.Method(type, "SetSubMesh", 3),
                                 mesh.cleanGeometry.Get(),
                                 {&index, api.object_unbox(submeshes[static_cast<size_t>(index)].Get()), &flags});
                    if (void* bounds = api.Get(source, "get_bounds"))
                        SetProperty(mesh.cleanGeometry.Get(), "set_bounds", api.object_unbox(bounds));
                    if (levels > 1) {
                        int copiedLevels = levels;
                        SetProperty(mesh.cleanGeometry.Get(), "set_lodCount", &copiedLevels);
                        for (int part = 0; part < parts; ++part)
                            for (int level = 0; level < levels; ++level)
                                api.Call(api.Method(type, "SetLod", 4),
                                         mesh.cleanGeometry.Get(),
                                         {&part,
                                          &level,
                                          api.object_unbox(lodRanges[static_cast<size_t>(part * levels + level)].Get()),
                                          &flags});
                    }
                    if (api.Value<int>(api.Get(source, "get_bindposeCount")) !=
                            api.Value<int>(api.Get(mesh.cleanGeometry.Get(), "get_bindposeCount")) ||
                        api.Value<bool>(api.Get(source, "HasBoneWeights")) !=
                            api.Value<bool>(api.Get(mesh.cleanGeometry.Get(), "HasBoneWeights")) ||
                        api.Value<int>(api.Get(source, "get_blendShapeCount")) !=
                            api.Value<int>(api.Get(mesh.cleanGeometry.Get(), "get_blendShapeCount")))
                        return unavailable("skin copy lost animation data");
                    bool discard = false;
                    api.Call(api.Method(type, "UploadMeshData", 1), mesh.cleanGeometry.Get(), {&discard});
                }
                auto* target = static_cast<ID3D11Buffer*>(
                    api.Value<void*>(api.TryCall(native, mesh.cleanGeometry.Get(), {&stream})));
                if (!target || target == original)
                    return unavailable("skin mesh copy has no private vertex buffer");
                D3D11_BUFFER_DESC copiedDescription{};
                target->GetDesc(&copiedDescription);
                if (copiedDescription.ByteWidth != bytes.size() ||
                    (copiedDescription.Usage != D3D11_USAGE_DEFAULT &&
                     (copiedDescription.Usage != D3D11_USAGE_DYNAMIC ||
                      !(copiedDescription.CPUAccessFlags & D3D11_CPU_ACCESS_WRITE))))
                    return unavailable("skin mesh copy is not writable");
                mesh_io::WritePrivate(target, original, bytes);
            }
            void* owner = mesh.renderer.Get();
            if (!api.Get(owner, "get_sharedMesh")) {
                void* object = api.Call(getGameObject, owner);
                const auto component = api.Method(api.object_get_class(object), "GetComponent", 1, "System.Type");
                owner = api.Call(component,
                                 object,
                                 {api.type_get_object(api.class_get_type(api.Class("UnityEngine", "MeshFilter")))});
            }
            if (!Alive(owner))
                return unavailable("skin mesh owner is not ready");
            mesh.geometryOwner = Root(api, owner);
            SetProperty(owner, "set_sharedMesh", mesh.cleanGeometry.Get());
            geometryFailures.erase(source);
            return true;
        }

        void ClearVisibility(Mesh& mesh) {
            if (mesh.visibleRenderer.Get())
                visibilityRenderers.erase(mesh.visibleRenderer.Get());
            if (Alive(mesh.visibleObject.Get())) {
                bool active = false;
                if (Alive(mesh.visibleRenderer.Get()))
                    SetProperty(mesh.visibleRenderer.Get(), "set_enabled", &active);
                api.Call(destroy, nullptr, {mesh.visibleObject.Get()});
            }
            if (Alive(mesh.visibleFill.Get()))
                api.Call(destroy, nullptr, {mesh.visibleFill.Get()});
            mesh.visibleObject.Reset();
            mesh.visibleRenderer.Reset();
            mesh.visibleFill.Reset();
            mesh.visibleMaterials.Reset();
            mesh.visibleMesh.Reset();
            mesh.blendWeights.clear();
            mesh.visibleEnabled = -1;
            mesh.visibleFillState = {};
        }

        void VisibilityMesh(Mesh& mesh, void* tint) {
            auto* gameObjectClass = api.Class("UnityEngine", "GameObject");
            Root object(api, api.object_new(gameObjectClass));
            api.Call(api.Method(gameObjectClass, ".ctor", 1, "System.String"),
                     object.Get(),
                     {api.string_new("SHRIMP Visibility")});
            mesh.visibleObject = std::move(object);
            try {
                bool active = false;
                const auto setActive = api.Method(gameObjectClass, "SetActive", 1);
                api.Call(setActive, mesh.visibleObject.Get(), {&active});
                void *parent = api.Call(transform, mesh.renderer.Get()),
                     *child = api.Get(mesh.visibleObject.Get(), "get_transform");
                bool preserveWorld = false;
                api.Call(api.Method(api.object_get_class(child), "SetParent", 2), child, {parent, &preserveWorld});
                int layer = api.Value<int>(api.Get(api.Call(getGameObject, mesh.renderer.Get()), "get_layer"));
                SetProperty(mesh.visibleObject.Get(), "set_layer", &layer);
                int retain = 32;
                api.Call(hideFlags, mesh.visibleObject.Get(), {&retain});
                const bool skinned = api.Get(mesh.renderer.Get(), "get_sharedMesh") != nullptr;
                const auto addComponent = api.Method(gameObjectClass, "AddComponent", 1, "System.Type");
                mesh.visibleRenderer = Root(api,
                                            api.Call(addComponent,
                                                     mesh.visibleObject.Get(),
                                                     {api.type_get_object(api.class_get_type(
                                                         skinned ? rendererClass : vehicleRendererClass))}));
                if (!Alive(mesh.visibleRenderer.Get()))
                    throw std::runtime_error("Cannot create the visibility render pass");
                visibilityRenderers[mesh.visibleRenderer.Get()] = true;
                mesh.visibleMesh = Root(api, VisibilitySourceMesh(mesh.renderer.Get()));
                if (skinned) {
                    for (const char* property : {"sharedMesh", "bones", "rootBone"})
                        SetProperty(mesh.visibleRenderer.Get(),
                                    ("set_" + std::string(property)).c_str(),
                                    api.Get(mesh.renderer.Get(), ("get_" + std::string(property)).c_str()));
                    if (void* bounds = api.Get(mesh.renderer.Get(), "get_localBounds"))
                        SetProperty(mesh.visibleRenderer.Get(), "set_localBounds", api.object_unbox(bounds));
                    if (void* value = api.Get(mesh.renderer.Get(), "get_quality"))
                        SetProperty(mesh.visibleRenderer.Get(), "set_quality", api.object_unbox(value));
                    SetProperty(mesh.visibleRenderer.Get(), "set_updateWhenOffscreen", &active);
                } else {
                    void* filter =
                        api.Call(addComponent,
                                 mesh.visibleObject.Get(),
                                 {api.type_get_object(api.class_get_type(api.Class("UnityEngine", "MeshFilter")))});
                    SetProperty(filter, "set_sharedMesh", mesh.visibleMesh.Get());
                }
                int off = 0;
                SetProperty(mesh.visibleRenderer.Get(), "set_shadowCastingMode", &off);
                SetProperty(mesh.visibleRenderer.Get(), "set_receiveShadows", &active);
                SetProperty(mesh.visibleRenderer.Get(), "set_lightProbeUsage", &off);
                SetProperty(mesh.visibleRenderer.Get(), "set_reflectionProbeUsage", &off);
                api.Call(setOcclusion, mesh.visibleRenderer.Get(), {&active});
                const size_t count = api.Elements(mesh.original.Get()).size();
                mesh.visibleMaterials = Root(api, api.array_new(materialClass, count));
                if (mesh.fillMaterial.Get()) {
                    mesh.visibleFill = Root(api, api.object_new(materialClass));
                    api.Call(copyMaterial, mesh.visibleFill.Get(), {mesh.fillMaterial.Get()});
                    api.Call(hideFlags, mesh.visibleFill.Get(), {&retain});
                    tint = mesh.visibleFill.Get();
                }
                auto** slots = reinterpret_cast<void**>(static_cast<char*>(mesh.visibleMaterials.Get()) +
                                                        api.array_object_header_size());
                for (size_t i = 0; i < count; ++i)
                    api.gc_wbarrier_set_field(mesh.visibleMaterials.Get(), slots + i, tint);
                api.Call(setMaterials, mesh.visibleRenderer.Get(), {mesh.visibleMaterials.Get()});
                const int shapes =
                    skinned ? static_cast<int>(api.Number(api.Get(mesh.visibleMesh.Get(), "get_blendShapeCount"), 0.f))
                            : 0;
                if (shapes < 0 || shapes > 512)
                    throw std::runtime_error("Unexpected visibility blend shape count");
                mesh.blendWeights.assign(static_cast<size_t>(shapes), -1.f);
                active = true;
                api.Call(setActive, mesh.visibleObject.Get(), {&active});
            } catch (...) {
                ClearVisibility(mesh);
                throw;
            }
        }

        void SyncVisibility() {
            activeVisibilityRenderers = 0;
            unsigned created{};
            const auto now = GetTickCount64();
            for (auto& [key, mesh] : meshes) {
                static_cast<void>(key);
                if (!mesh.split)
                    continue;
                if (now < mesh.nextVisibility) {
                    if (mesh.visibleEnabled == 1)
                        ++activeVisibilityRenderers;
                    continue;
                }
                if (!Alive(mesh.renderer.Get()))
                    continue;
                bool enabled = api.Value<bool>(api.Get(mesh.renderer.Get(), "get_enabled")) &&
                               !api.Value<bool>(api.Get(mesh.renderer.Get(), "get_forceRenderingOff"));
                mesh.nextVisibility = now + (enabled ? 16 : 50);
                if (!enabled) {
                    if (!mesh.visibilityUnused)
                        mesh.visibilityUnused = now;
                    if (mesh.visibleRenderer.Get() && now - mesh.visibilityUnused >= 2000) {
                        ClearVisibility(mesh);
                        continue;
                    }
                } else
                    mesh.visibilityUnused = 0;
                if (enabled && !mesh.visibleRenderer.Get()) {
                    if (created >= 2)
                        continue;
                    const auto owner = details.find(mesh.owner);
                    if (owner == details.end())
                        continue;
                    ++created;
                    try {
                        VisibilityMesh(mesh, owner->second.ally ? allyVisibleMaterial.Get() : visibleMaterial.Get());
                    } catch (const std::exception& error) {
                        skinColorError = std::string(error.what()).substr(0, 96);
                        mesh.nextVisibility = now + 2000;
                        continue;
                    }
                }
                if (!Alive(mesh.visibleRenderer.Get()))
                    continue;
                if (mesh.visibleEnabled != static_cast<int>(enabled)) {
                    api.Call(rendererEnabled, mesh.visibleRenderer.Get(), {&enabled});
                    mesh.visibleEnabled = static_cast<int>(enabled);
                }
                if (!enabled)
                    continue;
                ++activeVisibilityRenderers;
                for (size_t i = 0; i < mesh.blendWeights.size(); ++i) {
                    int index = static_cast<int>(i);
                    const float weight = api.Value<float>(api.Call(blendWeight, mesh.renderer.Get(), {&index}));
                    if (weight != mesh.blendWeights[i]) {
                        float value = weight;
                        api.Call(setBlendWeight, mesh.visibleRenderer.Get(), {&index, &value});
                        mesh.blendWeights[i] = weight;
                    }
                }
            }
        }

        void RestoreMaterials(void* renderer, const Root& original, const Root& replacement) {
            if (!Alive(renderer))
                return;
            Root current(api, api.Call(getMaterials, renderer));
            const auto values = api.Elements(current.Get()), saved = api.Elements(original.Get()),
                       applied = api.Elements(replacement.Get());
            const size_t count = std::min({values.size(), saved.size(), applied.size()});
            bool changed = false;
            auto** slots =
                current.Get()
                    ? reinterpret_cast<void**>(static_cast<char*>(current.Get()) + api.array_object_header_size())
                    : nullptr;
            for (size_t i = 0; i < count; ++i)
                if (values[i] == applied[i] && saved[i] != applied[i]) {
                    api.gc_wbarrier_set_field(current.Get(), slots + i, saved[i]);
                    changed = true;
                }
            if (changed)
                api.Call(setMaterials, renderer, {current.Get()});
        }

        void Restore(Mesh& mesh) {
            ClearVisibility(mesh);
            auto* object = mesh.renderer.Get();
            if (Alive(object)) {
                RestoreMaterials(object, mesh.original, mesh.replacement);
                bool value = mesh.occlusion;
                api.Call(setOcclusion, object, {&value});
            }
            if (Alive(mesh.geometryOwner.Get()) &&
                api.Get(mesh.geometryOwner.Get(), "get_sharedMesh") == mesh.cleanGeometry.Get())
                SetProperty(mesh.geometryOwner.Get(), "set_sharedMesh", mesh.sourceGeometry.Get());
            if (Alive(mesh.cleanGeometry.Get()))
                api.Call(destroy, nullptr, {mesh.cleanGeometry.Get()});
            mesh.cleanGeometry.Reset();
            mesh.sourceGeometry.Reset();
            mesh.geometryOwner.Reset();
            if (mesh.fillMaterial.Get()) {
                api.Call(destroy, nullptr, {mesh.fillMaterial.Get()});
                mesh.fillMaterial.Reset();
            }
        }

        void RestoreForeground(Foreground& mesh) {
            RestoreMaterials(mesh.renderer.Get(), mesh.original, mesh.replacement);
            for (auto& value : mesh.materials)
                if (Alive(value.Get()))
                    api.Call(destroy, nullptr, {value.Get()});
        }

        void ProtectLocal(void* character, std::map<void*, bool>& present) {
            bool includeInactive = false, typedArray = false, recursive = true, reverse = false;
            Root renderers(api,
                           api.Call(children,
                                    api.Call(getGameObject, character),
                                    {api.type_get_object(api.class_get_type(api.Class("UnityEngine", "Renderer"))),
                                     &typedArray,
                                     &recursive,
                                     &includeInactive,
                                     &reverse,
                                     nullptr}));
            for (void* renderer : api.Elements(renderers.Get())) {
                if (!Alive(renderer))
                    continue;
                present[renderer] = true;
                auto old = foregroundMeshes.find(renderer);
                Root original(api, api.Call(getMaterials, renderer));
                auto source = api.Elements(original.Get());
                if (source.empty())
                    continue;
                if (old != foregroundMeshes.end() && source == api.Elements(old->second.replacement.Get()))
                    continue;
                if (old != foregroundMeshes.end()) {
                    RestoreForeground(old->second);
                    foregroundMeshes.erase(old);
                    original = Root(api, api.Call(getMaterials, renderer));
                    source = api.Elements(original.Get());
                }
                Foreground mesh{Root(api, renderer),
                                std::move(original),
                                Root(api, api.array_new(materialClass, source.size())),
                                {}};
                auto** slots = reinterpret_cast<void**>(static_cast<char*>(mesh.replacement.Get()) +
                                                        api.array_object_header_size());
                for (size_t i = 0; i < source.size(); ++i) {
                    void* value = source[i];
                    if (Alive(value)) {
                        Root copy(api, api.object_new(materialClass));
                        api.Call(copyMaterial, copy.Get(), {value});
                        int order = 5000, retain = 32;
                        api.Call(queue, copy.Get(), {&order});
                        api.Call(hideFlags, copy.Get(), {&retain});
                        value = copy.Get();
                        mesh.materials.push_back(std::move(copy));
                    }
                    api.gc_wbarrier_set_field(mesh.replacement.Get(), slots + i, value);
                }
                api.Call(setMaterials, renderer, {mesh.replacement.Get()});
                foregroundMeshes.insert_or_assign(renderer, std::move(mesh));
            }
        }

        void RestoreGlass() {
            const auto pass = api.Method(materialClass, "SetShaderPassEnabled", 2);
            constexpr const char* names[]{"DepthOnly", "DepthNormals", "DepthNormalsOnly"};
            for (auto& [key, value] : glassMaterials) {
                static_cast<void>(key);
                if (!Alive(value.material.Get()))
                    continue;
                api.Call(queue, value.material.Get(), {&value.order});
                for (size_t i = 0; i < value.depthPasses.size(); ++i)
                    api.Call(pass, value.material.Get(), {api.string_new(names[i]), &value.depthPasses[i]});
            }
            glassCleaning = glassSnapshotComplete = false;
            glassCleanup = {};
            glassMaterials.clear();
            checkedGlassMaterials.clear();
            glassSnapshot.Reset();
            glassIndex = 0;
            nextGlassScan = 0;
            glassShaders.clear();
        }

        void RestoreAll() {
            RestoreGlass();
            for (auto& [key, mesh] : meshes) {
                static_cast<void>(key);
                try {
                    Restore(mesh);
                } catch (const std::exception&) {}
            }
            meshes.clear();
            for (auto& [key, mesh] : foregroundMeshes) {
                static_cast<void>(key);
                try {
                    RestoreForeground(mesh);
                } catch (const std::exception&) {}
            }
            foregroundMeshes.clear();
        }

        void Material(const Settings& settings) {
            if (material.Get() && !Alive(material.Get())) {
                RestoreAll();
                material.Reset();
                nextScan = 0;
            }
            if (vehicleMaterial.Get() && !Alive(vehicleMaterial.Get())) {
                RestoreAll();
                vehicleMaterial.Reset();
                nextScan = 0;
            }
            if (allyMaterial.Get() && !Alive(allyMaterial.Get())) {
                RestoreAll();
                allyMaterial.Reset();
                nextScan = 0;
            }
            if (visibleMaterial.Get() && !Alive(visibleMaterial.Get())) {
                RestoreAll();
                visibleMaterial.Reset();
                nextScan = 0;
            }
            if (allyVisibleMaterial.Get() && !Alive(allyVisibleMaterial.Get())) {
                RestoreAll();
                allyVisibleMaterial.Reset();
                nextScan = 0;
            }
            if (!material.Get()) {
                materialStates[0].ready = false;
                void* shader = api.Call(findShader, nullptr, {api.string_new("Hidden/Internal-Colored")});
                if (!Alive(shader))
                    throw std::runtime_error("Chams shader is unavailable in this game build");
                Root candidate(api, api.object_new(materialClass));
                try {
                    api.Call(materialCtor, candidate.Get(), {shader});
                    int retain = 32;
                    api.Call(hideFlags, candidate.Get(), {&retain});
                    for (const char* property : {"_Color", "_ZTest", "_ZWrite", "_Cull", "_SrcBlend", "_DstBlend"})
                        if (!api.Value<bool>(api.Call(hasProperty, candidate.Get(), {api.string_new(property)})))
                            throw std::runtime_error(std::string("Chams shader lacks ") + property);
                    Integer(candidate.Get(), "_ZWrite", 0);
                    Integer(candidate.Get(), "_Cull", 0);
                    Integer(candidate.Get(), "_SrcBlend", 5);
                    Integer(candidate.Get(), "_DstBlend", 10);
                    int renderQueue = 4900;
                    api.Call(queue, candidate.Get(), {&renderQueue});
                    material = std::move(candidate);
                } catch (...) {
                    if (candidate.Get())
                        api.Call(destroy, nullptr, {candidate.Get()});
                    throw;
                }
            }
            const auto configure = [&](void* target, const PlayerStyle& style, bool visible, FillState& cached) {
                const bool split = style.visibilityColors && style.throughWalls;
                const int depth = visible ? 4 : split ? 5 : style.throughWalls ? 8 : 4;
                if (!cached.ready || cached.depth != depth) {
                    Integer(target, "_ZTest", depth);
                    cached.depth = depth;
                }
                const float* source =
                    style.visibilityColors ? (visible || !split ? style.visibleColor : style.hiddenColor) : style.color;
                std::array<float, 4> tint{source[0], source[1], source[2], source[3]};
                if (!cached.ready || cached.color != tint) {
                    api.Call(setColor, target, {api.string_new("_Color"), tint.data()});
                    cached.color = tint;
                }
                int order = visible ? 4901 : 4900;
                if (!cached.ready || cached.order != order) {
                    api.Call(queue, target, {&order});
                    cached.order = order;
                }
                cached.ready = true;
            };
            configure(material.Get(), settings, false, materialStates[0]);
            if (!allyMaterial.Get()) {
                materialStates[1].ready = false;
                Root candidate(api, api.object_new(materialClass));
                api.Call(copyMaterial, candidate.Get(), {material.Get()});
                int retain = 32;
                api.Call(hideFlags, candidate.Get(), {&retain});
                allyMaterial = std::move(candidate);
            }
            configure(allyMaterial.Get(), settings.ally, false, materialStates[1]);
            for (int group = 0; group < 2; ++group) {
                auto& target = group ? allyVisibleMaterial : visibleMaterial;
                auto& cached = materialStates[static_cast<size_t>(group) + 2];
                if (!target.Get()) {
                    cached.ready = false;
                    Root candidate(api, api.object_new(materialClass));
                    api.Call(copyMaterial, candidate.Get(), {material.Get()});
                    int retain = 32;
                    api.Call(hideFlags, candidate.Get(), {&retain});
                    target = std::move(candidate);
                }
                configure(target.Get(), settings.Options(group != 0), true, cached);
            }
            auto& cached = materialStates[4];
            if (!vehicleMaterial.Get()) {
                cached.ready = false;
                Root candidate(api, api.object_new(materialClass));
                api.Call(copyMaterial, candidate.Get(), {material.Get()});
                int retain = 32;
                api.Call(hideFlags, candidate.Get(), {&retain});
                vehicleMaterial = std::move(candidate);
            }
            const int depth = settings.vehicleThroughWalls ? 8 : 4;
            if (!cached.ready || cached.depth != depth) {
                Integer(vehicleMaterial.Get(), "_ZTest", depth);
                cached.depth = depth;
            }
            std::array<float, 4> vehicleTint{
                settings.vehicleColor[0], settings.vehicleColor[1], settings.vehicleColor[2], settings.vehicleColor[3]};
            if (!cached.ready || cached.color != vehicleTint) {
                api.Call(setColor, vehicleMaterial.Get(), {api.string_new("_Color"), vehicleTint.data()});
                cached.color = vehicleTint;
            }
            cached.ready = true;
        }

        void InstantLoot(bool enabled) {
            if (!enabled) {
                instantLootInventory.Reset();
                nextInstantLoot = 0;
                instantLootStatus = "off";
                return;
            }
            const auto now = GetTickCount64();
            if (now < nextInstantLoot)
                return;
            nextInstantLoot = now + 50;
            void* visible = api.Get(inventoryDialog.Get(), "get_IsVisible");
            Root current(api, api.Get(inventoryDialog.Get(), "get_CurrentInventoryModel"));
            if (!visible || !api.Value<bool>(visible) || !current.Get() ||
                !autoloot::Supported(api.class_get_name(api.object_get_class(current.Get())))) {
                instantLootInventory.Reset();
                instantLootStatus = "waiting for an open bag or container";
                return;
            }
            Root inventory(api, api.Get(current.Get(), "get_InventoryModel")),
                reveal(api, api.Get(current.Get(), "get_RevealContainerModel"));
            if (!inventory.Get())
                if (const auto page =
                        api.Method(api.object_get_class(current.Get()), "TryGetCurrentPage", 2, nullptr, false)) {
                    void* value{};
                    int id = -1;
                    if (api.Value<bool>(api.TryCall(page, current.Get(), {&value, &id})))
                        inventory = Root(api, value);
                }
            if (!inventory.Get() || !reveal.Get()) {
                instantLootStatus = "waiting for container contents";
                return;
            }
            if (inventory.Get() != instantLootInventory.Get())
                instantLootInventory = Root(api, inventory.Get());

            Root descriptions(api, api.Get(api.Get(inventory.Get(), "get_Description"), "get_Slots"));
            Root iterator(api, api.Get(descriptions.Get(), "GetEnumerator"));
            if (!iterator.Get())
                iterator = Root(api, api.Get(descriptions.Get(), "System.Collections.IEnumerable.GetEnumerator"));
            if (!iterator.Get()) {
                instantLootStatus = "waiting for inventory layout";
                return;
            }
            const auto findSlot = api.Method(api.object_get_class(inventory.Get()), "TryGetSlot", 2);
            const auto revealSlot = api.Method(api.object_get_class(reveal.Get()), "Remove", 1, "System.Int32");
            if (!lootRevealed)
                lootRevealed = api.Method(api.Class("Game.Battle.Inventory.Reveal", "InventoryRevealExtensions"),
                                          "IsRevealed",
                                          2,
                                          "Models.Models.InventorySlotModel.IInventorySlotModel");
            unsigned total{}, ready{};
            int lastIndex = -1, firstPending = INT_MAX;
            for (unsigned checked = 0; checked < 512; ++checked) {
                void* moved = api.Get(iterator.Get(), "MoveNext");
                if (!moved || !api.Value<bool>(moved))
                    break;
                Root description(api, api.Get(iterator.Get(), "get_Current"));
                void* found{};
                if (!description.Get() ||
                    !api.Value<bool>(api.Call(findSlot, inventory.Get(), {description.Get(), &found})) || !found)
                    continue;
                Root slot(api, found);
                const auto index = api.Identifier(api.Get(description.Get(), "get_Index"));
                if (index < 0 || index >= INT_MAX)
                    continue;
                int key = static_cast<int>(index);
                lastIndex = std::max(lastIndex, key);
                ++total;
                if (api.Value<bool>(api.Call(lootRevealed, nullptr, {slot.Get(), reveal.Get()}))) {
                    ++ready;
                    continue;
                }
                Root itemModel(api, api.Get(slot.Get(), "get_ItemModel")),
                    item(api, api.Get(itemModel.Get(), "get_Value"));
                void* empty = api.Get(itemModel.Get(), "get_IsEmpty");
                if (!item.Get() && (!empty || !api.Value<bool>(empty))) {
                    firstPending = std::min(firstPending, key);
                    continue;
                }
                api.Call(revealSlot, reveal.Get(), {&key});
                if (api.Value<bool>(api.Call(lootRevealed, nullptr, {slot.Get(), reveal.Get()})))
                    ++ready;
                else
                    firstPending = std::min(firstPending, key);
            }
            if (total) {
                const int target = firstPending == INT_MAX ? lastIndex + 1 : firstPending;
                const auto cursor = api.Identifier(api.Get(reveal.Get(), "get_Slot"));
                if (cursor >= 0 && cursor < target && target - cursor <= 512) {
                    const auto advance = api.Method(api.object_get_class(reveal.Get()), "IncrementSlot", 0);
                    for (auto step = cursor; step < target; ++step)
                        api.Call(advance, reveal.Get());
                }
            }
            instantLootStatus = std::to_string(ready) + "/" + std::to_string(total) + " slots revealed";
        }

        bool LootSlots(void* inventory, std::vector<Root>& slots, std::uint64_t& fingerprint) {
            if (!inventory)
                return false;
            Root descriptions(api, api.Get(api.Get(inventory, "get_Description"), "get_Slots"));
            Root iterator(api, api.Get(descriptions.Get(), "GetEnumerator"));
            if (!iterator.Get())
                iterator = Root(api, api.Get(descriptions.Get(), "System.Collections.IEnumerable.GetEnumerator"));
            const auto findSlot = api.Method(api.object_get_class(inventory), "TryGetSlot", 2, nullptr, false);
            if (!iterator.Get() || !findSlot)
                return false;
            fingerprint = 1469598103934665603ULL;
            for (unsigned checked = 0; checked <= 512; ++checked) {
                void* moved = api.Get(iterator.Get(), "MoveNext");
                if (!moved)
                    return false;
                if (!api.Value<bool>(moved))
                    return true;
                if (checked == 512)
                    return false;
                Root description(api, api.Get(iterator.Get(), "get_Current"));
                void* found{};
                if (!description.Get())
                    return false;
                autoloot::Mix(fingerprint,
                              static_cast<std::uint64_t>(api.Identifier(api.Member(description.Get(), "Index"))));
                void* result = api.TryCall(findSlot, inventory, {description.Get(), &found});
                if (!result)
                    return false;
                if (!api.Value<bool>(result) || !found) {
                    autoloot::Mix(fingerprint, 0);
                    continue;
                }
                slots.emplace_back(api, found);
                void* item = api.Get(api.Get(found, "get_ItemModel"), "get_Value");
                autoloot::Mix(fingerprint, reinterpret_cast<std::uintptr_t>(item));
                for (const char* member : {"StackModel", "AmmoModel", "DurabilityModel", "CumulativePointsModel"})
                    autoloot::Mix(
                        fingerprint,
                        static_cast<std::uint64_t>(api.Identifier(api.Member(api.Member(found, member), "Value"))));
            }
            return false;
        }

        void AutoLoot(const Settings& settings) {
            if (!settings.autoLoot) {
                autoLootGate.Reset();
                autoLootSession.Reset();
                autoLootContexts.Reset();
                nextAutoLoot = 0;
                autoLootStatus = "off";
                return;
            }
            const auto now = GetTickCount64();
            if (now < nextAutoLoot)
                return;
            nextAutoLoot = now + 125;
            Root current(api, api.Get(inventoryDialog.Get(), "get_CurrentInventoryModel"));
            if (!Flag(inventoryDialog.Get(), "IsVisible") || !current.Get()) {
                autoLootGate.Reset();
                autoLootSession.Reset();
                autoLootStatus = "waiting for an open bag or container";
                return;
            }
            const std::string kind = api.class_get_name(api.object_get_class(current.Get()));
            if (!autoloot::Supported(kind)) {
                autoLootGate.Reset();
                autoLootSession.Reset();
                autoLootStatus = "excluded inventory: " + kind;
                return;
            }
            DWORD foreground{};
            GetWindowThreadProcessId(GetForegroundWindow(), &foreground);
            if (settings.menuOpen || foreground != GetCurrentProcessId()) {
                autoLootStatus = "paused";
                return;
            }
            Root client(api, api.Get(api.Get(entities.Get(), "get_Player"), "get_ClientModel"));
            Root intention(api, api.Get(client.Get(), "get_InventoryIntention"));
            Root move(api, api.Get(inventoryModels.Get(), "get_ItemMoveModel")),
                drag(api, api.Get(inventoryModels.Get(), "get_InventoryDragAndDropModel"));
            Root busy(api, api.Get(client.Get(), "get_BusySlotsModel")),
                blocked(api, api.Get(client.Get(), "get_BlockedSlotsModel"));
            if (!intention.Get() || !move.Get() || !drag.Get() || !busy.Get() || !blocked.Get()) {
                autoLootStatus = "waiting for controls: intention=" + std::to_string(intention.Get() != nullptr) +
                                 " move=" + std::to_string(move.Get() != nullptr) +
                                 " drag=" + std::to_string(drag.Get() != nullptr) +
                                 " busy=" + std::to_string(busy.Get() != nullptr) +
                                 " blocked=" + std::to_string(blocked.Get() != nullptr);
                return;
            }
            Root inventory(api, api.Get(current.Get(), "get_InventoryModel")),
                reveal(api, api.Get(current.Get(), "get_RevealContainerModel"));
            auto entityId = api.Identifier(api.Get(current.Get(), "get_EntityId"));
            if (!inventory.Get())
                if (const auto page =
                        api.Method(api.object_get_class(current.Get()), "TryGetCurrentPage", 2, nullptr, false)) {
                    void* value{};
                    int id = -1;
                    if (api.Value<bool>(api.TryCall(page, current.Get(), {&value, &id}))) {
                        inventory = Root(api, value);
                        entityId = id;
                    }
                }
            Root destination(api, api.Get(api.Get(localModel.Get(), "get_PrivateModel"), "get_Inventory"));
            if (!inventory.Get() || !destination.Get() || !reveal.Get() || entityId < 0 || entityId > INT_MAX ||
                inventory.Get() == destination.Get()) {
                autoLootStatus = kind + ": waiting for contents; source=" + std::to_string(inventory.Get() != nullptr) +
                                 " destination=" + std::to_string(destination.Get() != nullptr) +
                                 " reveal=" + std::to_string(reveal.Get() != nullptr) +
                                 " entity=" + std::to_string(entityId);
                return;
            }
            if (autoLootSession.Open(reinterpret_cast<std::uintptr_t>(current.Get()),
                                     reinterpret_cast<std::uintptr_t>(inventory.Get()),
                                     entityId))
                autoLootGate.Reset();
            if (autoLootSession.Finished()) {
                autoLootStatus = "collection finished; manual transfers available";
                return;
            }
            if (Flag(move.Get(), "HasNewInput")) {
                autoLootSession.ManualInput();
                autoLootStatus = "waiting for queued input";
                return;
            }
            if (Flag(drag.Get(), "IsDragStarted") || Flag(drag.Get(), "IsDragged")) {
                autoLootSession.ManualInput();
                autoLootStatus = "paused while dragging";
                return;
            }
            Root busyItems(api, api.Member(busy.Get(), "_items"));
            if (!busyItems.Get())
                busyItems = Root(api, api.Member(busy.Get(), "Items"));
            const bool hasBusy = Flag(busy.Get(), "HasBusySlots");
            const auto containsBusy =
                busyItems.Get() ? api.Method(api.object_get_class(busyItems.Get()), "ContainsKey", 1, nullptr, false)
                                : nullptr;
            if (hasBusy && !containsBusy) {
                autoLootStatus = "waiting for busy-slot details";
                return;
            }
            std::vector<Root> sourceSlots, destinationSlots;
            std::uint64_t sourceHash{}, destinationHash{};
            if (!LootSlots(inventory.Get(), sourceSlots, sourceHash)) {
                autoLootStatus = kind + ": source layout unavailable";
                return;
            }
            if (!LootSlots(destination.Get(), destinationSlots, destinationHash)) {
                autoLootStatus = kind + ": destination layout unavailable";
                return;
            }
            const auto take = api.Method(api.object_get_class(intention.Get()), "TakeItems", 3);
            void* listClass = api.class_from_type(api.method_get_param(take, 0));
            if (!listClass || std::strcmp(api.class_get_name(listClass), "List`1"))
                throw std::runtime_error("Unsupported TakeItems collection");
            autoLootContexts = Root(api, api.object_new(listClass));
            api.Call(api.Method(listClass, ".ctor", 0), autoLootContexts.Get());
            const auto add = api.Method(listClass, "Add", 1);
            void* contextClass = api.Class("Game.Battle.Inventory", "ExternalItemMoveContext");
            const auto ctor = api.Method(contextClass, ".ctor", 4);
            const auto isBlocked = api.Method(api.object_get_class(blocked.Get()), "IsBlocked", 1);
            int id = static_cast<int>(entityId);
            unsigned available{}, pending{}, locked{}, filtered{};
            std::vector<int> submittedSlots;
            for (const bool selected : settings.autoLootRarities)
                autoloot::Mix(sourceHash, static_cast<std::uint64_t>(selected));
            autoloot::Mix(sourceHash, static_cast<std::uint64_t>(settings.autoLootCash));
            if (!lootRevealed)
                lootRevealed = api.Method(api.Class("Game.Battle.Inventory.Reveal", "InventoryRevealExtensions"),
                                          "IsRevealed",
                                          2,
                                          "Models.Models.InventorySlotModel.IInventorySlotModel");
            for (const auto& slot : sourceSlots) {
                const auto index = api.Identifier(api.Get(api.Get(slot.Get(), "get_Description"), "get_Index"));
                if (index < 0 || index > INT_MAX)
                    throw std::runtime_error("Inventory slot index unavailable");
                const int key = static_cast<int>(index);
                if (autoLootSession.Handled(key))
                    continue;
                if (hasBusy && api.Value<bool>(api.Call(containsBusy, busyItems.Get(), {slot.Get()}))) {
                    ++locked;
                    continue;
                }
                void* revealed = api.TryCall(lootRevealed, nullptr, {slot.Get(), reveal.Get()});
                const bool ready = revealed && api.Value<bool>(revealed);
                autoloot::Mix(sourceHash, static_cast<std::uint64_t>(ready));
                if (!ready) {
                    ++pending;
                    continue;
                }
                void* item = api.Get(slot.Get(), "get_ItemModel");
                if (!item || Flag(item, "IsEmpty") || !api.Get(item, "get_Value"))
                    continue;
                void* description = api.Get(item, "get_Value");
                const auto itemType = api.Text(api.Get(api.Member(description, "Type"), "ToString"));
                if (itemType.empty()) {
                    ++pending;
                    continue;
                }
                const int rarity = Rarity(api.Member(description, "Rarity"));
                const bool selected = itemType == "Cash"
                                          ? settings.autoLootCash
                                          : (rarity >= 0 && rarity < 7 && settings.autoLootRarities[rarity]);
                if (!selected) {
                    ++filtered;
                    continue;
                }
                Root context(api, api.object_new(contextClass));
                api.Call(ctor, context.Get(), {&id, reveal.Get(), inventory.Get(), slot.Get()});
                const bool isLocked = api.Value<bool>(api.Call(isBlocked, blocked.Get(), {context.Get()}));
                autoloot::Mix(sourceHash, static_cast<std::uint64_t>(isLocked));
                if (isLocked) {
                    ++locked;
                    continue;
                }
                api.Call(add, autoLootContexts.Get(), {context.Get()});
                submittedSlots.push_back(key);
                ++available;
            }
            if (!available) {
                if (!pending && !locked)
                    autoLootSession.Finish();
                autoLootStatus = kind + ": slots=" + std::to_string(sourceSlots.size()) +
                                 " pending=" + std::to_string(pending) + " blocked=" + std::to_string(locked) +
                                 " filtered=" + std::to_string(filtered);
                return;
            }
            const autoloot::Snapshot snapshot{reinterpret_cast<std::uintptr_t>(current.Get()),
                                              reinterpret_cast<std::uintptr_t>(inventory.Get()),
                                              sourceHash,
                                              destinationHash};
            if (!autoLootGate.Ready(snapshot, now))
                return;
            Root action(api, api.object_new(api.Class("Game.Battle.Inventory", "TakeItemAction")));
            int error{};
            const bool accepted = api.Value<bool>(
                api.Call(take, intention.Get(), {autoLootContexts.Get(), api.object_unbox(action.Get()), &error}));
            if (!accepted) {
                autoLootGate.Rejected(now);
                autoLootStatus = "waiting for room or an available item (" + std::to_string(error) + ")";
                return;
            }
            if (!Flag(inventoryDialog.Get(), "IsVisible") ||
                api.Get(inventoryDialog.Get(), "get_CurrentInventoryModel") != current.Get() ||
                Flag(move.Get(), "HasNewInput"))
                return;
            api.Call(api.Method(api.object_get_class(move.Get()), "set_NewInput", 1), move.Get(), {action.Get()});
            autoLootSession.Submit(submittedSlots);
            if (!pending && !locked)
                autoLootSession.Finish();
            autoLootGate.Submitted(now);
            ++autoLootRequests;
            autoLootStatus = "transfer queued (" + std::to_string(available) + " selected items; " +
                             std::to_string(filtered) + " filtered)";
        }

        bool KeepLootOpen(void* updater) {
            if (!previousSettings.autoLoot || !inventoryDialog.Get() ||
                api.Field(updater, "_dialogModel") != inventoryDialog.Get() ||
                !Flag(inventoryDialog.Get(), "IsVisible"))
                return false;
            void* current = api.Get(inventoryDialog.Get(), "get_CurrentInventoryModel");
            return current && autoloot::Supported(api.class_get_name(api.object_get_class(current)));
        }

        static void __fastcall LootCloseUpdate(void* updater, const void* method) {
            if (GetCurrentThreadId() == lootOwnerThread.load())
                if (auto* owner = lootOwner.load()) {
                    try {
                        if (owner->KeepLootOpen(updater)) {
                            ++owner->autoLootKeeps;
                            return;
                        }
                    } catch (const std::exception&) {}
                }
            if (lootCloseOriginal)
                lootCloseOriginal(updater, method);
        }

        static void __fastcall LootSendUpdate(void* updater, const void* method) {
            if (GetCurrentThreadId() == lootOwnerThread.load())
                if (auto* owner = lootOwner.load()) {
                    try {
                        if (owner->previousSettings.autoLoot && owner->inventoryModels.Get() &&
                            owner->api.Field(updater, "_model") ==
                                owner->api.Get(owner->inventoryModels.Get(), "get_ItemMoveModel")) {
                            ++owner->autoLootUpdates;
                            try {
                                owner->InstantLoot(owner->previousSettings.instantLoot);
                            } catch (const std::exception& error) {
                                owner->instantLootStatus = error.what();
                            }
                            owner->AutoLoot(owner->previousSettings);
                        }
                    } catch (const std::exception& error) {
                        owner->autoLootStatus = error.what();
                        owner->nextAutoLoot = GetTickCount64() + 2000;
                    }
                }
            if (lootUpdateOriginal)
                lootUpdateOriginal(updater, method);
        }

        void AutoLootTick(const Settings& settings) {
            if (!settings.autoLoot) {
                autoLootGate.Reset();
                autoLootSession.Reset();
                autoLootContexts.Reset();
                nextAutoLoot = 0;
                autoLootStatus = "off";
                return;
            }
            if (!lootUpdateReady) {
                const auto now = GetTickCount64();
                if (now < nextLootMethods)
                    return;
                nextLootMethods = now + 2000;
                const auto initialized = MH_Initialize();
                if (initialized != MH_OK && initialized != MH_ERROR_ALREADY_INITIALIZED)
                    throw std::runtime_error("Cannot attach inventory sender");
                const auto method =
                    api.Method(api.Class("Game.Battle.Inventory", "ItemSendMessageUpdater"), "Update", 0);
                void* code = *reinterpret_cast<void* const*>(method);
                if (!code)
                    throw std::runtime_error("Inventory sender unavailable");
                const auto created = MH_CreateHook(
                    code, reinterpret_cast<void*>(&LootSendUpdate), reinterpret_cast<void**>(&lootUpdateOriginal));
                if (created != MH_OK && (created != MH_ERROR_ALREADY_CREATED || !lootUpdateOriginal))
                    throw std::runtime_error("Cannot attach inventory sender");
                const auto enabled = MH_EnableHook(code);
                if (enabled != MH_OK && enabled != MH_ERROR_ENABLED)
                    throw std::runtime_error("Cannot enable inventory sender");
                lootUpdateReady = true;
            }
            if (!lootCloseReady) {
                const auto now = GetTickCount64();
                if (now < nextLootCloseMethods)
                    return;
                nextLootCloseMethods = now + 2000;
                const auto method = api.Method(
                    api.Class("Game.Battle.Inventory", "ExternalInventoryCloseOnEmptyUpdater"), "OnUpdate", 0);
                void* code = *reinterpret_cast<void* const*>(method);
                if (!code)
                    throw std::runtime_error("Inventory close handler unavailable");
                const auto created = MH_CreateHook(
                    code, reinterpret_cast<void*>(&LootCloseUpdate), reinterpret_cast<void**>(&lootCloseOriginal));
                if (created != MH_OK && (created != MH_ERROR_ALREADY_CREATED || !lootCloseOriginal))
                    throw std::runtime_error("Cannot attach inventory close handler");
                const auto enabled = MH_EnableHook(code);
                if (enabled != MH_OK && enabled != MH_ERROR_ENABLED)
                    throw std::runtime_error("Cannot enable inventory close handler");
                lootCloseReady = true;
            }
            lootOwnerThread = GetCurrentThreadId();
            lootOwner = this;
            if (!autoLootUpdates)
                autoLootStatus = "waiting for the inventory sender";
        }

        void HidingNotification(void* model, void* description, bool started) {
            if (!hidingEnabled || GetCurrentThreadId() != hidingThread || model != hidingNotifications.Get() ||
                !description)
                return;
            try {
                const auto id = api.Identifier(api.Get(description, "get_EntityId"));
                if (id < 0)
                    return;
                if (!started) {
                    ++hidingStops;
                    hiddenNames.Stop(id);
                    return;
                }
                ++hidingStarts;
                Point point;
                if (!Coordinates(api.Get(description, "get_Position"), point))
                    return;
                if (hiddenNames.Start(id, {point.x, point.y, point.z}, GetTickCount64()))
                    ++hidingMatches;
            } catch (const std::exception&) {}
        }

        static void __fastcall HidingStarted(void* model, void* description, const void* method) {
            if (hidingStartOriginal)
                hidingStartOriginal(model, description, method);
            if (GetCurrentThreadId() == hidingOwnerThread.load())
                if (auto* owner = hidingOwner.load())
                    owner->HidingNotification(model, description, true);
        }

        static void __fastcall HidingStopped(void* model, void* description, const void* method) {
            if (hidingStopOriginal)
                hidingStopOriginal(model, description, method);
            if (GetCurrentThreadId() == hidingOwnerThread.load())
                if (auto* owner = hidingOwner.load())
                    owner->HidingNotification(model, description, false);
        }

        void HidingMethods() {
            if (hidingReady)
                return;
            const auto now = GetTickCount64();
            if (now < nextHidingMethods)
                return;
            nextHidingMethods = now + 2000;
            const auto initialized = MH_Initialize();
            if (initialized != MH_OK && initialized != MH_ERROR_ALREADY_INITIALIZED)
                throw std::runtime_error("Cannot observe locker notifications");
            auto* type = api.Class("Game.Battle.HideObject", "HideAndSeekNotificationModel");
            const auto install = [&](const char* name, HidingEvent callback, HidingEvent& original) {
                const auto method = api.Method(type, name, 1);
                void* code = *reinterpret_cast<void* const*>(method);
                if (!code)
                    throw std::runtime_error("Locker notification method unavailable");
                const auto created =
                    MH_CreateHook(code, reinterpret_cast<void*>(callback), reinterpret_cast<void**>(&original));
                if (created != MH_OK && (created != MH_ERROR_ALREADY_CREATED || !original))
                    throw std::runtime_error("Cannot observe locker notification method");
                const auto enabled = MH_EnableHook(code);
                if (enabled != MH_OK && enabled != MH_ERROR_ENABLED)
                    throw std::runtime_error("Cannot enable locker notification observer");
            };
            install("EnqueueStartedHidingObject", &HidingStarted, hidingStartOriginal);
            install("EnqueueStoppedHidingObject", &HidingStopped, hidingStopOriginal);
            hidingReady = true;
            hidingOwnerThread = GetCurrentThreadId();
            hidingOwner = this;
        }

        void HiddenNames(const Settings& settings) {
            hidingEnabled =
                settings.enabled && ((settings.active && settings.names && settings.lockerNames) ||
                                     (settings.ally.active && settings.ally.names && settings.ally.lockerNames));
            if (!hidingEnabled) {
                hiddenNames.Reset();
                hiddenNameSlots.clear();
                hidingStatus = "off";
                return;
            }
            hidingThread = GetCurrentThreadId();
            HidingMethods();
            if (!hidingReady || !hidingNotifications.Get()) {
                hidingStatus = "waiting for locker notifications";
                return;
            }
            const auto now = GetTickCount64();
            if (now < nextHidingPoll)
                return;
            nextHidingPoll = now + 50;
            hiddenNames.Prune(now);
            const auto useHide = api.Method(
                api.Class("Models.References", "MutuallyExclusiveProcessesDescription"), "get_UseHideObject", 0);
            Root process(api, api.TryCall(useHide));
            if (!process.Get())
                throw std::runtime_error("Locker interaction description unavailable");
            for (const auto& root : entityModels) {
                void *entity = root.Get(), *model = api.Get(entity, "get_ServerModel");
                if (!model || model == localModel.Get())
                    continue;
                Root slot(api, api.Get(entity, "get_BattleCharacterSlotModel"));
                const auto publicId = api.Identifier(api.Get(slot.Get(), "get_PublicId"));
                if (publicId < 0)
                    continue;
                if (Flag(model, "IsDead")) {
                    hiddenNames.Forget(publicId);
                    continue;
                }
                if (const auto at = hiddenNames.Entries().find(publicId); at != hiddenNames.Entries().end()) {
                    Point current;
                    if (ModelPosition(model, current)) {
                        const auto point = at->second.position;
                        const float dx = current.x - point.x, dy = current.y - point.y, dz = current.z - point.z;
                        if (now - at->second.observed > 500 && dx * dx + dy * dy + dz * dz > 25.f)
                            hiddenNames.Forget(publicId);
                    }
                }
                void* interaction = api.Get(model, "get_ProlongedInteractionModel");
                if (api.Get(interaction, "get_Process") != process.Get())
                    continue;
                const auto locker = api.Identifier(api.Get(interaction, "get_EntityId")),
                           entityId = api.Identifier(api.Get(model, "get_Id"));
                if (locker < 0 || entityId < 0)
                    continue;
                bool ally = false;
                for (const auto& [view, info] : details) {
                    static_cast<void>(view);
                    if (info.publicId == publicId) {
                        ally = info.ally;
                        break;
                    }
                }
                const auto& style = settings.Options(ally);
                if (!style.active || !style.names || !style.lockerNames)
                    continue;
                const auto name = api.Text(api.Get(slot.Get(), "get_Nickname"));
                if (name.empty())
                    continue;
                hiddenNameSlots.insert_or_assign(publicId, Root(api, slot.Get()));
                hiddenNames.Observe({publicId, entityId, locker, name, ally, {}, now});
            }
            for (auto at = hiddenNameSlots.begin(); at != hiddenNameSlots.end();) {
                const auto item = hiddenNames.Entries().find(at->first);
                const bool reused = item != hiddenNames.Entries().end() &&
                                    api.Identifier(api.Get(at->second.Get(), "get_EntityId")) != item->second.entityId;
                if (!hiddenNames.Retains(at->first) || Flag(at->second.Get(), "IsEmpty") || reused ||
                    api.Identifier(api.Get(at->second.Get(), "get_PublicId")) != at->first) {
                    hiddenNames.Forget(at->first);
                    at = hiddenNameSlots.erase(at);
                } else
                    ++at;
            }
            hidingStatus = std::to_string(hiddenNames.Entries().size()) +
                           " names; starts/matched/stops=" + std::to_string(hidingStarts) + "/" +
                           std::to_string(hidingMatches) + "/" + std::to_string(hidingStops);
        }

        void GlassVisibility(bool enabled) {
            if (!enabled) {
                if (glassSnapshot.Get() || glassCleaning || !checkedGlassMaterials.empty())
                    RestoreGlass();
                return;
            }
            if (!glassSnapshot.Get() && !glassCleaning && GetTickCount64() < nextGlassScan)
                return;
            LARGE_INTEGER started{};
            QueryPerformanceCounter(&started);
            static const LONGLONG allowance = []() {
                LARGE_INTEGER frequency{};
                QueryPerformanceFrequency(&frequency);
                return std::max<LONGLONG>(1, frequency.QuadPart / 500);
            }();
            const auto exhausted = [&]() {
                LARGE_INTEGER current{};
                QueryPerformanceCounter(&current);
                return current.QuadPart - started.QuadPart >= allowance;
            };
            const auto now = GetTickCount64();
            if (!glassSnapshot.Get() && !glassCleaning && now >= nextGlassScan) {
                const auto findMaterials =
                    api.Method(api.Class("UnityEngine", "Resources"), "FindObjectsOfTypeAll", 1, "System.Type");
                glassSnapshot = Root(
                    api, api.Call(findMaterials, nullptr, {api.type_get_object(api.class_get_type(materialClass))}));
                glassIndex = 0;
                nextGlassScan = now + 2000;
                glassCleanup = checkedGlassMaterials.begin();
                glassCleaning = true;
                glassSnapshotComplete = glassSnapshot.Get() && api.array_length(glassSnapshot.Get()) <= 100000;
                if (glassSnapshotComplete)
                    ++glassGeneration;
            }
            size_t count = glassSnapshot.Get() ? api.array_length(glassSnapshot.Get()) : 0;
            if (count > 100000) {
                glassSnapshot.Reset();
                count = 0;
                glassIndex = 0;
            }
            const auto* values = glassSnapshot.Get()
                                     ? reinterpret_cast<void* const*>(static_cast<const char*>(glassSnapshot.Get()) +
                                                                      api.array_object_header_size())
                                     : nullptr;
            const auto setPass = api.Method(materialClass, "SetShaderPassEnabled", 2),
                       getPass = api.Method(materialClass, "GetShaderPassEnabled", 1);
            constexpr const char* passes[]{"DepthOnly", "DepthNormals", "DepthNormalsOnly"};
            for (unsigned budget = 0; glassIndex < count && budget < 96; ++glassIndex) {
                if ((glassIndex & 63u) == 0 && exhausted())
                    return;
                void* value = values[glassIndex];
                if (!value)
                    continue;
                if (const auto cached = checkedGlassMaterials.find(value); cached != checkedGlassMaterials.end()) {
                    cached->second.seen = glassGeneration;
                    continue;
                }
                if (exhausted())
                    return;
                ++budget;
                if (!Alive(value))
                    continue;
                checkedGlassMaterials.emplace(value, CheckedGlassMaterial{Root(api, value), glassGeneration});
                std::string shader = api.Text(api.Get(api.Get(value, "get_shader"), "get_name"));
                for (char& c : shader)
                    if (c >= 'A' && c <= 'Z')
                        c = static_cast<char>(c - 'A' + 'a');
                if (shader.find("glass") == std::string::npos)
                    continue;
                GlassMaterial saved{
                    Root(api, value), static_cast<int>(api.Number(api.Get(value, "get_renderQueue"), 3000.f)), {}};
                for (size_t i = 0; i < saved.depthPasses.size(); ++i)
                    saved.depthPasses[i] = api.Value<bool>(api.Call(getPass, value, {api.string_new(passes[i])}));
                glassMaterials.emplace(value, std::move(saved));
                int order = 4950;
                api.Call(queue, value, {&order});
                bool depth = false;
                for (const char* pass : passes)
                    api.Call(setPass, value, {api.string_new(pass), &depth});
                if (glassShaders.find(shader) == std::string::npos && glassShaders.size() < 512) {
                    if (!glassShaders.empty())
                        glassShaders += ",";
                    glassShaders += shader;
                }
            }
            if (glassIndex < count)
                return;
            if (glassCleaning) {
                while (glassCleanup != checkedGlassMaterials.end()) {
                    if (exhausted())
                        return;
                    auto at = glassCleanup++;
                    if (glassSnapshotComplete ? at->second.seen != glassGeneration
                                              : !Alive(at->second.material.Get())) {
                        glassMaterials.erase(at->first);
                        checkedGlassMaterials.erase(at);
                    }
                }
                glassCleaning = false;
            }
            glassSnapshot.Reset();
        }

        SceneWork Scan(bool apply, Settings settings) {
            int inactive = 0, sorting = 0;
            const auto cacheNow = GetTickCount64();
            geometryReadback.Trim(cacheNow);
            for (auto it = geometryFailures.begin(); it != geometryFailures.end();)
                if (cacheNow - it->second.seen > 60000)
                    it = geometryFailures.erase(it);
                else
                    ++it;
            scenePhase = "entities";
            auto entitiesWork = RefreshEntities();
            while (entitiesWork.Step())
                co_yield 0;
            iconBuilds = 0;
            co_yield 0;
            auto world = ReadWorld();
            while (world.Step())
                co_yield 0;
            auto bases = ReadBases();
            while (bases.Step())
                co_yield 0;
            std::map<void*, bool> present, seen, foreground;
            Root scanCamera(api, api.Call(mainCamera));
            const bool cameraReady = Alive(scanCamera.Get());
            const Point cameraPoint =
                cameraReady ? api.Value<Point>(api.Call(position, api.Call(transform, scanCamera.Get()))) : Point{};
            for (int kind = 0; kind < 2; ++kind) {
                const bool vehicle = kind == 1;
                if (vehicle) {
                    vehicleBindingPositions.clear();
                    for (const auto& model : vehicleModels) {
                        co_yield 0;
                        scenePhase = "vehicle positions";
                        Point point;
                        if (ModelPosition(model.Get(), point))
                            vehicleBindingPositions.emplace_back(model.Get(), point);
                    }
                }
                co_yield 0;
                scenePhase = vehicle ? "vehicle discovery" : "character discovery";
                const auto group = static_cast<size_t>(kind);
                const auto discovered = GetTickCount64();
                if (!viewSnapshots[group].Get() || discovered >= nextViewDiscovery[group]) {
                    viewSnapshots[group] =
                        Root(api,
                             api.Call(find,
                                      nullptr,
                                      {api.type_get_object(api.class_get_type(vehicle ? vehicleClass : characterClass)),
                                       &inactive,
                                       &sorting}));
                    nextViewDiscovery[group] = discovered + 2000;
                }
                Root objects(api, viewSnapshots[group].Get());
                std::vector<Root> next;
                for (auto* character : api.Elements(objects.Get())) {
                    co_yield 0;
                    scenePhase = vehicle ? "vehicle details" : "character details";
                    if (!Alive(character))
                        continue;
                    next.emplace_back(api, character);
                    seen[character] = true;
                    scenePhase = vehicle ? "vehicle details" : "character details";
                    try {
                        ReadDetails(character, vehicle);
                    } catch (const std::exception&) {
                        details[character].health = -1.f;
                    }
                    if (vehicle) {
                        co_yield 0;
                        scenePhase = "vehicle bounds";
                        if (!Alive(character))
                            continue;
                        auto boundsWork = VehicleBounds(character, details[character]);
                        try {
                            while (boundsWork.Step())
                                co_yield 0;
                        } catch (const std::exception&) {}
                        if (!Alive(character))
                            continue;
                    }
                    const auto& style = settings.Options(details[character].ally);
                    if (!vehicle) {
                        auto& info = details[character];
                        const bool valueEnabled = settings.enabled && style.active && style.playerValue && !info.local;
                        if (!valueEnabled)
                            ReadPlayerValue(info, false);
                        else if (GetTickCount64() >= info.nextValue) {
                            co_yield 0;
                            scenePhase = "player value";
                            if (!Alive(character))
                                continue;
                            ReadPlayerValue(info, true);
                        }
                    }
                    scenePhase = "renderer materials";
                    if (!apply || details[character].local ||
                        (vehicle ? !(settings.vehicles && settings.vehicleChams) : !(style.active && style.chams)))
                        continue;
                    if (cameraReady) {
                        const Point a = cameraPoint,
                                    b = api.Value<Point>(api.Call(position, api.Call(transform, character)));
                        const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z,
                                    limit = vehicle ? settings.vehicleDistance : style.distance;
                        if (dx * dx + dy * dy + dz * dz > limit * limit ||
                            (!vehicle && dx * dx + dy * dy + dz * dz < 1.f))
                            continue;
                    }
                    bool includeInactive = false, typedArray = false, recursive = true, reverse = false;
                    auto& cachedRenderers = details[character];
                    const auto rendererTime = GetTickCount64();
                    if (!cachedRenderers.drawRenderers.Get() || rendererTime >= cachedRenderers.nextRenderers) {
                        cachedRenderers.drawRenderers =
                            Root(api,
                                 api.Call(children,
                                          api.Call(getGameObject, character),
                                          {api.type_get_object(api.class_get_type(
                                               vehicle ? vehicleRendererClass : api.Class("UnityEngine", "Renderer"))),
                                           &typedArray,
                                           &recursive,
                                           &includeInactive,
                                           &reverse,
                                           nullptr}));
                        cachedRenderers.nextRenderers = rendererTime + 1000;
                    }
                    Root renderers(api, cachedRenderers.drawRenderers.Get());
                    for (auto* renderer : api.Elements(renderers.Get())) {
                        co_yield 0;
                        scenePhase = "renderer materials";
                        if (!Alive(character) || !Alive(renderer) || visibilityRenderers.contains(renderer))
                            continue;
                        if (!vehicle) {
                            const char* type = api.class_get_name(api.object_get_class(renderer));
                            if (std::strcmp(type, "SkinnedMeshRenderer") && std::strcmp(type, "MeshRenderer"))
                                continue;
                            if (!Alive(VisibilitySourceMesh(renderer)))
                                continue;
                        }
                        present[renderer] = true;
                        Root original(api, api.Call(getMaterials, renderer));
                        const auto originals = api.Elements(original.Get());
                        if (originals.empty() || originals.size() > 128)
                            continue;
                        auto previous = meshes.find(renderer);
                        void* sharedMaterial = vehicle
                                                   ? vehicleMaterial.Get()
                                                   : (details[character].ally ? allyMaterial.Get() : material.Get());
                        const auto applied = previous != meshes.end() ? api.Elements(previous->second.replacement.Get())
                                                                      : std::vector<void*>{};
                        const bool owned = originals == applied;
                        const bool needsFill = !vehicle && style.healthFill && details[character].health >= 0.f;
                        const bool split = !vehicle && style.visibilityColors && style.throughWalls;
                        const bool sameMesh =
                            previous == meshes.end() || vehicle ||
                            (previous->second.cleanGeometry.Get()
                                 ? previous->second.cleanGeometry.Get()
                                 : previous->second.sourceGeometry.Get()) == VisibilitySourceMesh(renderer);
                        if (owned && sameMesh && split == previous->second.split &&
                            needsFill == (previous->second.fillMaterial.Get() != nullptr) &&
                            (vehicle || needsFill || std::all_of(applied.begin(), applied.end(), [&](void* value) {
                                 return value == sharedMaterial;
                             })))
                            continue;
                        if (previous != meshes.end()) {
                            Restore(previous->second);
                            meshes.erase(previous);
                            original = Root(api, api.Call(getMaterials, renderer));
                        }
                        if (!vehicle) {
                            void* source = VisibilitySourceMesh(renderer);
                            if (const auto failed = geometryFailures.find(source); failed != geometryFailures.end()) {
                                failed->second.seen = GetTickCount64();
                                if (failed->second.seen < failed->second.retry)
                                    continue;
                            }
                        }
                        Root fill;
                        if (needsFill) {
                            void* shader = api.Call(findShader, nullptr, {api.string_new("UI/Default")});
                            if (Alive(shader)) {
                                fill = Root(api, api.object_new(materialClass));
                                api.Call(materialCtor, fill.Get(), {shader});
                                int retain = 32;
                                api.Call(hideFlags, fill.Get(), {&retain});
                                api.Call(keyword, fill.Get(), {api.string_new("UNITY_UI_CLIP_RECT")});
                                api.Call(keyword, fill.Get(), {api.string_new("UNITY_UI_ALPHACLIP")});
                                Integer(fill.Get(), "_UseUIAlphaClip", 1);
                                int renderQueue = 4900;
                                api.Call(queue, fill.Get(), {&renderQueue});
                                sharedMaterial = fill.Get();
                            }
                        }
                        const auto source = api.Elements(original.Get());
                        std::vector<void*> selected = source;
                        bool replaced = false;
                        for (auto& value : selected) {
                            if (vehicle) {
                                if (!Alive(value))
                                    continue;
                                void* shader = api.Get(value, "get_shader");
                                const float order = api.Number(api.Get(value, "get_renderQueue"), 3000.f);
                                if (order > 2500.f)
                                    continue;
                                std::string label =
                                    api.Text(api.Get(value, "get_name")) + " " + api.Text(api.Get(shader, "get_name"));
                                for (char& c : label)
                                    if (c >= 'A' && c <= 'Z')
                                        c = static_cast<char>(c - 'A' + 'a');
                                bool auxiliary = false;
                                for (const char* token :
                                     {"hidden/", "shadow", "volume", "occlud", "collider", "collision", "invisible"})
                                    if (label.find(token) != std::string::npos) {
                                        auxiliary = true;
                                        break;
                                    }
                                if (auxiliary)
                                    continue;
                            }
                            value = sharedMaterial;
                            replaced = true;
                        }
                        if (!replaced) {
                            present.erase(renderer);
                            continue;
                        }
                        Root replacement(api, api.array_new(materialClass, selected.size()));
                        auto** slots = reinterpret_cast<void**>(static_cast<char*>(replacement.Get()) +
                                                                api.array_object_header_size());
                        for (size_t i = 0; i < selected.size(); ++i)
                            api.gc_wbarrier_set_field(replacement.Get(), slots + i, selected[i]);
                        const bool occlusionBefore = api.Value<bool>(api.Call(getOcclusion, renderer));
                        Mesh mesh{Root(api, renderer),
                                  std::move(original),
                                  std::move(replacement),
                                  std::move(fill),
                                  occlusionBefore,
                                  vehicle,
                                  character,
                                  {},
                                  {},
                                  {},
                                  {},
                                  {},
                                  {}};
                        auto [stored, inserted] = meshes.insert_or_assign(renderer, std::move(mesh));
                        static_cast<void>(inserted);
                        try {
                            if (!ChamsGeometry(stored->second)) {
                                Restore(stored->second);
                                meshes.erase(stored);
                                continue;
                            }
                        } catch (const std::exception& error) {
                            skinColorError = std::string(error.what()).substr(0, 96);
                            Restore(stored->second);
                            meshes.erase(stored);
                            ++skinColorFallbacks;
                            continue;
                        }
                        stored->second.split = split;
                        try {
                            api.Call(setMaterials, renderer, {stored->second.replacement.Get()});
                            bool occlusion = false;
                            api.Call(setOcclusion, renderer, {&occlusion});
                        } catch (...) {
                            Restore(stored->second);
                            meshes.erase(stored);
                            throw;
                        }
                    }
                }
                if (vehicle)
                    vehicles = std::move(next);
                else
                    characters = std::move(next);
            }
            scenePhase = "renderer cleanup";
            for (auto item = details.begin(); item != details.end();)
                if (!seen.contains(item->first))
                    item = details.erase(item);
                else
                    ++item;
            for (auto item = meshes.begin(); item != meshes.end();) {
                co_yield 0;
                scenePhase = "renderer cleanup";
                if (!present.contains(item->first)) {
                    Restore(item->second);
                    item = meshes.erase(item);
                } else
                    ++item;
            }
            for (auto item = foregroundMeshes.begin(); item != foregroundMeshes.end();) {
                co_yield 0;
                scenePhase = "renderer cleanup";
                if (!foreground.contains(item->first)) {
                    RestoreForeground(item->second);
                    item = foregroundMeshes.erase(item);
                } else
                    ++item;
            }
        }

#include "robrun_misc.inl"
    public:
        Scene() {
            if (!api.thread_current())
                throw std::runtime_error("Unity window thread is not attached to IL2CPP");
            characterClass = api.Class("Game.Battle.EntityModel.BattleCharacter.Views", "BattleCharacterEntityView");
            vehicleClass = api.Class("Game.Battle.EntityModel.Vehicles.Views", "VehicleEntityView");
            vehicleRendererClass = api.Class("UnityEngine", "MeshRenderer");
            entryClass = api.Class("Start", "UnityEntry");
            rendererClass = api.Class("UnityEngine", "SkinnedMeshRenderer");
            materialClass = api.Class("UnityEngine", "Material");
            auto* object = api.Class("UnityEngine", "Object");
            auto* component = api.Class("UnityEngine", "Component");
            const auto pipeline = api.Method(
                api.Class("UnityEngine.Rendering", "GraphicsSettings"), "get_currentRenderPipeline", 0, nullptr, false);
            if (pipeline) {
                void* asset = api.TryCall(pipeline);
                renderPipeline = asset ? api.class_get_name(api.object_get_class(asset)) : "Built-in";
            }
            auto* camera = api.Class("UnityEngine", "Camera");
            auto* renderer = api.Class("UnityEngine", "Renderer");
            find = api.Method(object, "FindObjectsByType", 3, "System.Type");
            alive = api.Method(object, "op_Implicit", 1);
            transform = api.Method(component, "get_transform", 0);
            position = api.Method(api.Class("UnityEngine", "Transform"), "get_position", 0);
            mainCamera = api.Method(camera, "get_main", 0);
            viewport = api.Method(camera, "WorldToViewportPoint", 1);
            head = api.Method(characterClass, "get_HeadPosition", 0);
            getGameObject = api.Method(component, "get_gameObject", 0);
            children = api.Method(api.Class("UnityEngine", "GameObject"), "GetComponentsInternal", 6, "System.Type");
            getMaterials = api.Method(renderer, "get_sharedMaterials", 0);
            setMaterials = api.Method(renderer, "set_sharedMaterials", 1);
            getOcclusion = api.Method(renderer, "get_allowOcclusionWhenDynamic", 0);
            setOcclusion = api.Method(renderer, "set_allowOcclusionWhenDynamic", 1);
            rendererEnabled = api.Method(renderer, "set_enabled", 1);
            blendWeight = api.Method(rendererClass, "GetBlendShapeWeight", 1);
            setBlendWeight = api.Method(rendererClass, "SetBlendShapeWeight", 2);
            findShader = api.Method(api.Class("UnityEngine", "Shader"), "Find", 1);
            materialCtor = api.Method(materialClass, ".ctor", 1, "UnityEngine.Shader");
            setInt = api.Method(materialClass, "SetInt", 2, "System.String");
            setColor = api.Method(materialClass, "SetColor", 2, "System.String");
            copyMaterial = api.Method(materialClass, ".ctor", 1, "UnityEngine.Material");
            setVector = api.Method(materialClass, "SetVector", 2, "System.String");
            keyword = api.Method(materialClass, "EnableKeyword", 1, "System.String");
            inversePoint = api.Method(api.Class("UnityEngine", "Transform"), "InverseTransformPoint", 1);
            hasProperty = api.Method(materialClass, "HasProperty", 1, "System.String");
            queue = api.Method(materialClass, "set_renderQueue", 1);
            destroy = api.Method(object, "Destroy", 1);
            hideFlags = api.Method(object, "set_hideFlags", 1);
            auto* cursor = api.Class("UnityEngine", "Cursor");
            cursorState = api.Method(cursor, "get_lockState", 0);
            cursorLock = api.Method(cursor, "set_lockState", 1);
            cursorVisible = api.Method(cursor, "set_visible", 1);
            mouseCurrent = api.Method(api.Class("UnityEngine.InputSystem", "Mouse"), "get_current", 0);
            keyboardCurrent = api.Method(api.Class("UnityEngine.InputSystem", "Keyboard"), "get_current", 0);
            deviceEnabled = api.Method(api.Class("UnityEngine.InputSystem", "InputDevice"), "get_enabled", 0);
            auto* input = api.Class("UnityEngine.InputSystem", "InputSystem");
            disableDevice = api.Method(input, "DisableDevice", 2);
            enableDevice = api.Method(input, "EnableDevice", 1);
        }

        ~Scene() {
            if (lootOwner.load() == this) {
                lootOwner = nullptr;
                lootOwnerThread = 0;
            }
            if (hidingOwner.load() == this) {
                hidingOwner = nullptr;
                hidingOwnerThread = 0;
            }
            if (aimHookOwner == this) {
                aimShotValid = false;
                aimHookOwner = nullptr;
            }
            scanWork.Reset();
            try {
                MiscReset();
                SprintReset();
                ReleaseInput();
            } catch (const std::exception&) {}
            RestoreAll();
            for (void* value : {material.Get(),
                                allyMaterial.Get(),
                                vehicleMaterial.Get(),
                                visibleMaterial.Get(),
                                allyVisibleMaterial.Get()})
                if (value)
                    try {
                        api.Call(destroy, nullptr, {value});
                    } catch (const std::exception&) {}
        }

        Frame Tick(const Settings& settings) {
            scenePhase = "input";
            MenuInput(settings.menuOpen);
            Frame frame;
            const bool apply = settings.enabled &&
                               ((settings.active && settings.chams) || (settings.ally.active && settings.ally.chams) ||
                                (settings.vehicles && settings.vehicleChams));
            const auto now = GetTickCount64();
            const float dt = lastTick ? std::min(static_cast<float>(now - lastTick) * .001f, .1f) : .016f;
            lastTick = now;
            if (settings.healthFill != previousSettings.healthFill || settings.chams != previousSettings.chams ||
                settings.vehicleChams != previousSettings.vehicleChams ||
                settings.vehicles != previousSettings.vehicles) {
                RestoreAll();
                nextScan = 0;
            }
            if (settings.visibilityColors != previousSettings.visibilityColors ||
                settings.ally.visibilityColors != previousSettings.ally.visibilityColors ||
                settings.throughWalls != previousSettings.throughWalls ||
                settings.ally.throughWalls != previousSettings.ally.throughWalls) {
                RestoreAll();
                nextScan = 0;
            }
            if (settings.active != previousSettings.active || settings.ally.active != previousSettings.ally.active ||
                settings.ally.chams != previousSettings.ally.chams ||
                settings.ally.healthFill != previousSettings.ally.healthFill)
                nextScan = 0;
            if (settings.distance != previousSettings.distance ||
                settings.vehicleDistance != previousSettings.vehicleDistance)
                nextScan = std::min(nextScan, now + 100);
            previousSettings = settings;
            if (!apply && wasEnabled) {
                RestoreAll();
                chamsError.clear();
            }
            if (apply != wasEnabled)
                nextScan = 0;
            wasEnabled = apply;
            bool materialReady = apply;
            scenePhase = "materials";
            if (apply) {
                try {
                    Material(settings);
                    chamsError.clear();
                } catch (const std::exception& e) {
                    materialReady = false;
                    chamsError = e.what();
                    RestoreAll();
                    nextScan = 0;
                }
            }
            if (!nextScan)
                scanWork.Reset();
            if (!scanWork.Pending() && now >= nextScan) {
                scanWork = Scan(materialReady, settings);
                nextScan = now + 500;
            }
            if (scanWork.Pending()) {
                LARGE_INTEGER start{}, finish{}, frequency{};
                QueryPerformanceFrequency(&frequency);
                QueryPerformanceCounter(&start);
                auto stepStart = start;
                unsigned steps{};
                do {
                    const bool pending = scanWork.Step();
                    ++steps;
                    QueryPerformanceCounter(&finish);
                    const double elapsed = frequency.QuadPart > 0
                                               ? 1000.0 * static_cast<double>(finish.QuadPart - stepStart.QuadPart) /
                                                     static_cast<double>(frequency.QuadPart)
                                               : 0.0;
                    if (elapsed > frame.scanStepMilliseconds) {
                        frame.scanStepMilliseconds = elapsed;
                        frame.scanStepPhase = scenePhase;
                    }
                    stepStart = finish;
                    if (!pending)
                        break;
                } while (steps < 64 && finish.QuadPart - start.QuadPart < frequency.QuadPart * 3 / 4000);
                if (frequency.QuadPart > 0)
                    frame.scanMilliseconds = 1000.0 * static_cast<double>(finish.QuadPart - start.QuadPart) /
                                             static_cast<double>(frequency.QuadPart);
            }
            LARGE_INTEGER visibilityStarted{}, visibilityFinished{}, glassFinished{};
            QueryPerformanceCounter(&visibilityStarted);
            scenePhase = "visibility";
            SyncVisibility();
            QueryPerformanceCounter(&visibilityFinished);
            scenePhase = "glass";
            GlassVisibility(settings.enabled &&
                            ((settings.active && settings.chams && settings.visibilityColors) ||
                             (settings.ally.active && settings.ally.chams && settings.ally.visibilityColors)));
            QueryPerformanceCounter(&glassFinished);
            static const double ticksPerMillisecond = []() {
                LARGE_INTEGER frequency{};
                QueryPerformanceFrequency(&frequency);
                return static_cast<double>(frequency.QuadPart) / 1000.0;
            }();
            if (ticksPerMillisecond > 0.0) {
                frame.visibilityMilliseconds =
                    static_cast<double>(visibilityFinished.QuadPart - visibilityStarted.QuadPart) / ticksPerMillisecond;
                frame.glassMilliseconds =
                    static_cast<double>(glassFinished.QuadPart - visibilityFinished.QuadPart) / ticksPerMillisecond;
            }
            scenePhase = "inventory reveal";
            if (!settings.autoLoot || !lootUpdateReady)
                try {
                    InstantLoot(settings.instantLoot);
                } catch (const std::exception& error) {
                    instantLootStatus = error.what();
                    nextInstantLoot = now + 1000;
                }
            scenePhase = "auto loot";
            try {
                AutoLootTick(settings);
            } catch (const std::exception& error) {
                autoLootStatus = error.what();
                nextAutoLoot = now + 2000;
            }
            scenePhase = "locker names";
            try {
                HiddenNames(settings);
            } catch (const std::exception& error) {
                hidingStatus = error.what();
                nextHidingPoll = now + 2000;
            }
            scenePhase = "misc effects and inventory";
            try {
                MiscTick(settings);
            } catch (const std::exception& error) {
                miscStatus = error.what();
            }
            frame.inventoryValues = inventoryValueLabels;
            scenePhase = "omni sprint";
            SprintTick(settings);
            scenePhase = "preview";
            UpdatePreview(settings, frame, now);
            scenePhase = "health";
            for (const auto& root : characters) {
                const auto found = details.find(root.Get());
                if (found == details.end())
                    continue;
                auto& info = found->second;
                if (info.model.Get() && !info.local)
                    try {
                        Health(info, dt);
                    } catch (const std::exception&) {
                        info.health = -1.f;
                    }
            }
            scenePhase = "health materials";
            std::map<void*, Point> healthCuts;
            for (auto& [key, mesh] : meshes) {
                static_cast<void>(key);
                if (!mesh.fillMaterial.Get() || !Alive(mesh.renderer.Get()) || !Alive(mesh.owner))
                    continue;
                auto found = details.find(mesh.owner);
                if (found == details.end())
                    continue;
                std::array<float, 4> clip{-100000.f, -100000.f, 100000.f, 100000.f};
                if (found->second.ratio < .999f) {
                    auto cut = healthCuts.find(mesh.owner);
                    if (cut == healthCuts.end()) {
                        void* headTransform = api.Call(head, mesh.owner);
                        if (!Alive(headTransform))
                            continue;
                        const Point feet = api.Value<Point>(api.Call(position, api.Call(transform, mesh.owner)));
                        Point top = api.Value<Point>(api.Call(position, headTransform));
                        top.y += .2f;
                        cut = healthCuts
                                  .emplace(mesh.owner,
                                           Point{feet.x, feet.y + (top.y - feet.y) * found->second.ratio, feet.z})
                                  .first;
                    }
                    clip[3] = api.Value<Point>(
                                     api.Call(inversePoint, api.Call(transform, mesh.renderer.Get()), {&cut->second}))
                                  .y;
                }
                const auto& style = settings.Options(found->second.ally);
                const bool split = style.visibilityColors && style.throughWalls;
                for (void* target : {mesh.fillMaterial.Get(), mesh.visibleFill.Get()})
                    if (target) {
                        const bool visible = target == mesh.visibleFill.Get();
                        auto& cached = visible ? mesh.visibleFillState : mesh.fillState;
                        const int depth = visible ? 4 : split ? 5 : style.throughWalls ? 8 : 4;
                        if (!cached.ready || cached.clip != clip) {
                            api.Call(setVector, target, {api.string_new("_ClipRect"), clip.data()});
                            cached.clip = clip;
                        }
                        if (!cached.ready || cached.depth != depth) {
                            Integer(target, "unity_GUIZTestMode", depth);
                            cached.depth = depth;
                        }
                        const float* source = style.visibilityColors
                                                  ? (visible || !split ? style.visibleColor : style.hiddenColor)
                                                  : style.color;
                        std::array<float, 4> tint{source[0], source[1], source[2], source[3]};
                        if (!cached.ready || cached.color != tint) {
                            api.Call(setColor, target, {api.string_new("_Color"), tint.data()});
                            cached.color = tint;
                        }
                        int order = visible ? 4901 : 4900;
                        if (!cached.ready || cached.order != order) {
                            api.Call(queue, target, {&order});
                            cached.order = order;
                        }
                        cached.ready = true;
                    }
            }
            frame.characters = static_cast<unsigned>(characters.size());
            frame.meshes = static_cast<unsigned>(meshes.size());
            frame.message = chamsError.empty() ? (characters.empty() ? "Waiting for players" : "Player visuals active")
                                               : chamsError;
            if (chamsError.empty() && !characters.empty() &&
                std::none_of(details.begin(), details.end(), [](const auto& item) {
                    return item.second.model.Get() != nullptr;
                }))
                frame.message = dataStatus;
            scenePhase = "world camera";
            auto* camera = api.Call(mainCamera);
            Point cameraPosition{};
            const bool cameraAlive = Alive(camera);
            if (cameraAlive)
                cameraPosition = api.Value<Point>(api.Call(position, api.Call(transform, camera)));
            scenePhase = "silent aim";
            try {
                AimGuarded(settings, frame, cameraPosition, dt);
            } catch (const std::exception& error) {
                AimReset();
                frame.aimState = std::string("aim: ") + std::string(error.what()).substr(0, 48);
            }
            if (!settings.enabled)
                return frame;
            scenePhase = "map";
            try {
                ReadMap(frame, settings);
            } catch (const std::exception& error) {
                frame.diagnostics += std::string("; Map: ") + error.what();
            }
            if (settings.aim.enabled)
                frame.diagnostics +=
                    "; aim input calls/shots/applied/blocked=" + std::to_string(aimParamsCalls.load()) + "/" +
                    std::to_string(aimInputShots.load()) + "/" + std::to_string(aimAppliedCalls.load()) + "/" +
                    std::to_string(aimBlockedCalls.load()) +
                    " simulation calls/local=" + std::to_string(aimHookCalls.load()) + "/" +
                    std::to_string(aimLocalCalls.load()) + " bush=" + std::to_string(aimBushLayer) +
                    " blocker=" + aimLastBlocker + " inputError=" + aimInputError;
            if (settings.aim.enabled)
                frame.diagnostics +=
                    " world/rays=" + std::to_string(aimWorldCalls) + "/" + std::to_string(aimGameRayCalls) +
                    " worldError=" + aimWorldError + " transparent=" + std::to_string(aimTransparentHits) +
                    " glass=" + std::to_string(aimGlassSurface) +
                    " surface queries/hits=" + std::to_string(aimSurfaceCalls) + "/" + std::to_string(aimSurfaceHits);
            if (settings.aim.enabled)
                frame.diagnostics += " vehicle seen/native/samples=" + std::to_string(aimVehicleSeen) + "/" +
                                     std::to_string(aimVehicleNative) + "/" + std::to_string(aimVehicleSamples) +
                                     " vehicleError=" + aimVehicleError;
            if (settings.aim.enabled)
                frame.diagnostics +=
                    "; vehicle timing snapshot/interpolated=" + std::to_string(aimVehicleExact) + "/" +
                    std::to_string(aimVehiclePredicted) + " adjustment=" + std::to_string(aimVehicleLead) +
                    " step=" + std::to_string(aimVehicleStep) + " tick=" + std::to_string(aimRequestedShot.tick) +
                    " offset/period=" + std::to_string(aimVehicleOffset) + "/" + std::to_string(aimVehiclePeriod) +
                    " error=" + aimVehicleShotError;
            if (settings.aim.enabled)
                frame.diagnostics +=
                    "; shot geometry matched/different=" + std::to_string(aimObservedMatches) + "/" +
                    std::to_string(aimObservedDifferent) + " vehicle=" + std::to_string(aimObservedVehicle) +
                    " look=" + std::to_string(aimObservedLook) + " cameraGap=" + std::to_string(aimObservedCamera) +
                    " aimMiss=" + std::to_string(aimObservedMiss) +
                    " nativeMiss=" + std::to_string(aimObservedNativeMiss) +
                    " targetGap=" + std::to_string(aimObservedTargetGap) +
                    " ticks=" + std::to_string(aimObservedTickDelta) +
                    " interpolated=" + std::to_string(aimObservedInterpolated) +
                    " muzzle=" + std::to_string(aimObservedMuzzle) + " error=" + aimObservedError;
            if (settings.aim.enabled)
                frame.diagnostics +=
                    "; shot trace ready=" + std::to_string(aimTraceReady) +
                    " calls/targetContacts=" + std::to_string(aimTraceCalls) + "/" + std::to_string(aimTraceTargets) +
                    " moving=" + std::to_string(aimTraceMovingCalls) + "/" + std::to_string(aimTraceMovingTargets) +
                    " spread=" + std::to_string(aimTraceAngle) + " miss=" + std::to_string(aimTraceMiss) +
                    " targetGap=" + std::to_string(aimTraceGap) + " ticks=" + std::to_string(aimTraceTicks) +
                    " interpolated=" + std::to_string(aimTraceInterpolated) +
                    " closest=" + std::to_string(aimTraceClosest.value) + ":" + std::to_string(aimTraceClosest.type) +
                    " type/surface=" + std::to_string(aimTraceHitType) + "/" + std::to_string(aimTraceSurface) +
                    " error=" + aimTraceError;
            if (settings.omniSprint)
                frame.diagnostics += "; sprint=" + sprintStatus + " requests/inputs=" + std::to_string(sprintRequests) +
                                     "/" + std::to_string(sprintInputs);
            if (frame.map.open && !frame.map.mini) {
                frame.diagnostics += "; map players: " + std::to_string(frame.map.players.size()) +
                                     "; vehicles: " + std::to_string(frame.map.vehicles.size()) +
                                     "; loot: " + std::to_string(frame.map.loot.size());
                return frame;
            }
            scenePhase = "world projection";
            if (!cameraAlive) {
                frame.message = "Waiting for the game camera";
                return frame;
            }
            const auto viewMatrix = api.Value<std::array<float, 16>>(api.Member(camera, "worldToCameraMatrix"));
            const auto projectionMatrix = api.Value<std::array<float, 16>>(api.Member(camera, "projectionMatrix"));
            const CameraProjection projection(viewMatrix, projectionMatrix);
            frame.verticalFocalScale = aim_math::VerticalFocalScale(projectionMatrix);
            for (const auto& [id, item] : hiddenNames.Entries()) {
                static_cast<void>(id);
                const auto& style = settings.Options(item.ally);
                if (!style.active || !style.names || !style.lockerNames)
                    continue;
                Point point{item.position.x, item.position.y + 1.8f, item.position.z};
                const float dx = point.x - cameraPosition.x, dy = point.y - cameraPosition.y,
                            dz = point.z - cameraPosition.z;
                const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
                if (distance > style.distance)
                    continue;
                point = projection.Project(point);
                if (point.z > .01f && point.x >= 0.f && point.x <= 1.f && point.y >= 0.f && point.y <= 1.f)
                    frame.hiddenNames.push_back({point, distance, item.name, item.ally});
            }
            for (const auto& source : baseItems) {
                if (!settings.bases.kinds[static_cast<int>(source.kind)])
                    continue;
                BaseItem item = source;
                const float dx = item.point.x - cameraPosition.x, dy = item.point.y - cameraPosition.y,
                            dz = item.point.z - cameraPosition.z;
                item.distance = std::sqrt(dx * dx + dy * dy + dz * dz);
                if (item.distance > settings.bases.distance)
                    continue;
                item.point = projection.Project(item.point);
                if (item.point.z > .01f && item.point.x >= 0.f && item.point.x <= 1.f && item.point.y >= 0.f &&
                    item.point.y <= 1.f)
                    frame.bases.push_back(std::move(item));
            }
            if (settings.world.enabled)
                for (const auto& source : worldItems) {
                    WorldItem item = source;
                    const float dx = item.point.x - cameraPosition.x, dy = item.point.y - cameraPosition.y,
                                dz = item.point.z - cameraPosition.z;
                    item.distance = std::sqrt(dx * dx + dy * dy + dz * dz);
                    if (item.distance > settings.world.distance)
                        continue;
                    item.point = projection.Project(item.point);
                    if (item.point.z > .01f && item.point.x >= 0.f && item.point.x <= 1.f && item.point.y >= 0.f &&
                        item.point.y <= 1.f)
                        frame.loot.push_back(std::move(item));
                }
            for (const auto& root : characters) {
                auto* character = root.Get();
                if (!Alive(character) || details[character].local)
                    continue;
                const auto& style = settings.Options(details[character].ally);
                if (!style.active)
                    continue;
                if (style.lockerNames && hiddenNames.Hidden(details[character].publicId))
                    continue;
                Point feet = api.Value<Point>(api.Call(position, api.Call(transform, character)));
                auto* headTransform = api.Call(head, character);
                if (!Alive(headTransform))
                    continue;
                Point top = api.Value<Point>(api.Call(position, headTransform));
                top.y += .2f;
                const float dx = feet.x - cameraPosition.x, dy = feet.y - cameraPosition.y,
                            dz = feet.z - cameraPosition.z;
                const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
                if (distance < 1.f || distance > style.distance)
                    continue;
                feet = projection.Project(feet);
                top = projection.Project(top);
                if (feet.z > .01f && top.z > .01f) {
                    auto& info = details[character];
                    frame.players.push_back({feet,
                                             top,
                                             distance,
                                             info.health,
                                             info.maximum,
                                             info.ratio,
                                             info.name,
                                             info.weapon,
                                             info.ally,
                                             info.equipment,
                                             {}});
                    CopyPlayerDetails(frame.players.back(), info);
                    if (info.health >= 0)
                        ++frame.healthAvailable;
                    if (style.skeleton || style.boxes)
                        try {
                            auto& player = frame.players.back();
                            Point minimum{1e9f, 1e9f, 0}, maximum{-1e9f, -1e9f, 0};
                            bool valid = true, found = false;
                            for (auto [a, b] : Skeleton(character)) {
                                if (style.boxes)
                                    for (const auto joint : {a, b})
                                        for (int axis = 0; axis < 6; ++axis) {
                                            Point p = joint;
                                            const float pad = axis % 2 ? .14f : -.14f;
                                            if (axis / 2 == 0)
                                                p.x += pad;
                                            else if (axis / 2 == 1)
                                                p.y += pad;
                                            else
                                                p.z += pad;
                                            p = projection.Project(p);
                                            if (p.z <= .01f || !std::isfinite(p.x) || !std::isfinite(p.y)) {
                                                valid = false;
                                                continue;
                                            }
                                            found = true;
                                            minimum.x = std::min(minimum.x, p.x);
                                            minimum.y = std::min(minimum.y, p.y);
                                            maximum.x = std::max(maximum.x, p.x);
                                            maximum.y = std::max(maximum.y, p.y);
                                        }
                                if (style.skeleton) {
                                    a = projection.Project(a);
                                    b = projection.Project(b);
                                    if (a.z > .01f && b.z > .01f)
                                        player.bones.emplace_back(a, b);
                                }
                            }
                            if (found && valid) {
                                player.minimum = minimum;
                                player.maximum = maximum;
                                player.boundsValid = true;
                            }
                        } catch (const std::exception&) {}
                }
            }
            if (chamsError.empty() && !frame.players.empty() && !frame.healthAvailable) {
                unsigned tracked{}, available{}, privateModels{}, privateData{}, healthFields{};
                float localHealth = -1.f, localMaximum{};
                for (const auto& root : characters) {
                    const auto found = details.find(root.Get());
                    if (found == details.end() || !found->second.model.Get())
                        continue;
                    const auto& info = found->second;
                    if (info.local) {
                        localHealth = info.health;
                        localMaximum = info.maximum;
                        continue;
                    }
                    ++tracked;
                    if (info.health >= 0.f)
                        ++available;
                    if (info.privateModel)
                        ++privateModels;
                    if (info.privateData)
                        ++privateData;
                    if (info.healthField)
                        ++healthFields;
                }
                frame.message = "HP: " + std::to_string(available) + "/" + std::to_string(tracked) +
                                " remote players; local " + std::to_string(static_cast<int>(localHealth)) + "/" +
                                std::to_string(static_cast<int>(localMaximum)) +
                                "; private models/data/health fields " + std::to_string(privateModels) + "/" +
                                std::to_string(privateData) + "/" + std::to_string(healthFields) +
                                "; party health sources " + std::to_string(partyMembers.size());
            }
            const auto& cameraMatrix = projection.matrix;
            if (settings.vehicles)
                for (const auto& root : vehicles) {
                    void* vehicle = root.Get();
                    if (!Alive(vehicle))
                        continue;
                    void* collider = api.Get(vehicle, "get_Collider");
                    void* boundsValue = api.Get(collider, "get_bounds");
                    if (!boundsValue)
                        continue;
                    Bounds bounds = api.Value<Bounds>(boundsValue);
                    const float dx = bounds.center.x - cameraPosition.x, dy = bounds.center.y - cameraPosition.y,
                                dz = bounds.center.z - cameraPosition.z;
                    const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
                    if (distance > settings.vehicleDistance)
                        continue;
                    void* localTransform{};
                    void *center = api.Member(collider, "center"), *size = api.Member(collider, "size");
                    if (details[vehicle].vehicleBoundsValid) {
                        bounds = details[vehicle].vehicleBounds;
                        localTransform = api.Call(transform, vehicle);
                    } else if (center && size) {
                        bounds.center = api.Value<Point>(center);
                        bounds.extents = api.Value<Point>(size);
                        bounds.extents.x *= .5f;
                        bounds.extents.y *= .5f;
                        bounds.extents.z *= .5f;
                        localTransform = api.Call(transform, collider);
                    } else if (void* meshBounds = api.Member(api.Member(collider, "sharedMesh"), "bounds")) {
                        bounds = api.Value<Bounds>(meshBounds);
                        localTransform = api.Call(transform, collider);
                    }
                    const auto transformPoint =
                        api.Method(api.Class("UnityEngine", "Transform"), "TransformPoint", 1, "UnityEngine.Vector3");
                    Point minimum{1e9f, 1e9f, 0}, maximum{-1e9f, -1e9f, 0};
                    bool visible = true;
                    if (details[vehicle].vehicleBoundsValid && !details[vehicle].vehiclePoints.empty()) {
                        const auto matrix = api.Value<std::array<float, 16>>(
                            api.Member(api.Call(transform, vehicle), "localToWorldMatrix"));
                        for (const auto local : details[vehicle].vehiclePoints) {
                            const Point point{
                                matrix[0] * local.x + matrix[4] * local.y + matrix[8] * local.z + matrix[12],
                                matrix[1] * local.x + matrix[5] * local.y + matrix[9] * local.z + matrix[13],
                                matrix[2] * local.x + matrix[6] * local.y + matrix[10] * local.z + matrix[14]};
                            const float depth = cameraMatrix[3] * point.x + cameraMatrix[7] * point.y +
                                                cameraMatrix[11] * point.z + cameraMatrix[15];
                            if (depth <= .01f) {
                                visible = false;
                                break;
                            }
                            const float x = .5f + .5f *
                                                      (cameraMatrix[0] * point.x + cameraMatrix[4] * point.y +
                                                       cameraMatrix[8] * point.z + cameraMatrix[12]) /
                                                      depth,
                                        y = .5f + .5f *
                                                      (cameraMatrix[1] * point.x + cameraMatrix[5] * point.y +
                                                       cameraMatrix[9] * point.z + cameraMatrix[13]) /
                                                      depth;
                            if (!std::isfinite(x) || !std::isfinite(y)) {
                                visible = false;
                                break;
                            }
                            minimum.x = std::min(minimum.x, x);
                            minimum.y = std::min(minimum.y, y);
                            maximum.x = std::max(maximum.x, x);
                            maximum.y = std::max(maximum.y, y);
                        }
                    } else
                        for (int corner = 0; corner < 8; ++corner) {
                            Point point{bounds.center.x + ((corner & 1) ? bounds.extents.x : -bounds.extents.x),
                                        bounds.center.y + ((corner & 2) ? bounds.extents.y : -bounds.extents.y),
                                        bounds.center.z + ((corner & 4) ? bounds.extents.z : -bounds.extents.z)};
                            if (localTransform)
                                point = api.Value<Point>(api.Call(transformPoint, localTransform, {&point}));
                            point = projection.Project(point);
                            if (point.z <= .01f) {
                                visible = false;
                                break;
                            }
                            minimum.x = std::min(minimum.x, point.x);
                            minimum.y = std::min(minimum.y, point.y);
                            maximum.x = std::max(maximum.x, point.x);
                            maximum.y = std::max(maximum.y, point.y);
                        }
                    if (visible)
                        frame.vehicles.push_back({minimum, maximum, distance, details[vehicle].name});
                }
            unsigned roleCount{}, weapons{}, weaponIcons{};
            for (const auto& [view, info] : details) {
                static_cast<void>(view);
                if (info.role != PlayerRole::Unknown)
                    ++roleCount;
                if (!info.weaponItem.id.empty())
                    ++weapons;
                if (info.weaponItem.icon)
                    ++weaponIcons;
            }
            frame.diagnostics =
                "World: " + std::to_string(worldItems.size()) + "; bases: " + std::to_string(baseItems.size()) + "/" +
                std::to_string(baseModels.size()) + "; vehicles: " + std::to_string(vehicleModels.size()) + "; " +
                frame.diagnostics + "; map players: " + std::to_string(frame.map.players.size()) +
                "; preview: " + frame.previewStatus + (playerPreview ? playerPreview->materials : "") +
                (vehiclePreview ? vehiclePreview->materials : "") + "; " + rigDescription +
                "; roles: " + std::to_string(roleCount) + "; weapon icons: " + std::to_string(weaponIcons) + "/" +
                std::to_string(weapons) + "; icon atlas/cache: " + std::to_string(iconAtlases.size()) + "/" +
                std::to_string(itemViewDescriptions.size()) +
                (iconStatus.empty() ? "" : "; waiting for " + iconStatus) + "; pipeline: " + renderPipeline +
                "; visibility passes: " + std::to_string(visibilityRenderers.size()) +
                "; enabled visibility passes: " + std::to_string(activeVisibilityRenderers);
            frame.diagnostics += "; glass materials: " + std::to_string(glassMaterials.size()) + "/" +
                                 std::to_string(checkedGlassMaterials.size()) + " [" + glassShaders + "]";
            if (!miscStatus.empty())
                frame.diagnostics += "; Misc: " + miscStatus;
            if (settings.inventoryValues)
                frame.diagnostics +=
                    "; inventory prices hooks/updates/tracked/visible=" + std::to_string(inventoryHooks) + "/" +
                    std::to_string(inventoryUpdates) + "/" + std::to_string(inventoryPrices.size()) + "/" +
                    std::to_string(frame.inventoryValues.size());
            if (settings.playerValue || settings.ally.playerValue) {
                unsigned known{}, requested{};
                for (const auto& player : frame.players)
                    if (settings.Options(player.ally).playerValue) {
                        ++requested;
                        if (player.carriedValue >= 0)
                            ++known;
                    }
                frame.diagnostics += "; carried value: " + std::to_string(known) + "/" + std::to_string(requested);
                unsigned examined{}, caches{}, readable{}, nonzero{}, accounts{}, complete{};
                for (const auto& [view, info] : details) {
                    static_cast<void>(view);
                    if (info.local || !info.nextValue || now > info.nextValue + 2000 ||
                        !settings.Options(info.ally).playerValue)
                        continue;
                    ++examined;
                    caches += static_cast<unsigned>(info.valueSources.cache);
                    readable += static_cast<unsigned>(info.valueSources.cacheRead);
                    nonzero += static_cast<unsigned>(info.valueSources.cacheNonzero);
                    accounts += static_cast<unsigned>(info.valueSources.account);
                    complete += static_cast<unsigned>(info.valueSources.inventoryComplete);
                }
                frame.diagnostics += "; value sources: examined " + std::to_string(examined) + ", cache/read/nonzero " +
                                     std::to_string(caches) + "/" + std::to_string(readable) + "/" +
                                     std::to_string(nonzero) + ", account " + std::to_string(accounts) +
                                     ", full inventory " + std::to_string(complete);
            }
            if (settings.instantLoot)
                frame.diagnostics += "; instant loot: " + instantLootStatus;
            if (settings.autoLoot)
                frame.diagnostics += "; auto loot: " + autoLootStatus +
                                     "; transfer requests: " + std::to_string(autoLootRequests) +
                                     "; sender updates: " + std::to_string(autoLootUpdates) +
                                     "; kept open: " + std::to_string(autoLootKeeps);
            if (settings.lockerNames || settings.ally.lockerNames)
                frame.diagnostics += "; locker names: " + hidingStatus;
            if (skinColorFallbacks)
                frame.diagnostics +=
                    "; skin color fallback: " + std::to_string(skinColorFallbacks) + " " + skinColorError;
            return frame;
        }
    };
}
