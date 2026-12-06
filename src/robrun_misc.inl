struct EffectState {
    Root object;
    bool original{}, renderer{};
};

std::map<void*, EffectState> miscEffects;
std::map<void*, ULONGLONG> smokeViewPoll;

struct InventoryPrice {
    Root view, context;
    ULONGLONG seen{};
    std::int64_t value = -1;
    ULONGLONG nextObserve{};
};

std::map<void*, InventoryPrice> inventoryPrices;
unsigned inventoryUpdates{};
using MiscUpdate = void(__fastcall*)(void*, const void*);
inline static MiscUpdate inventoryIconUpdate{}, inventoryStackUpdate{}, inventoryIconDispose{}, inventoryStackDispose{},
    smokeUpdate{};
inline static std::atomic<Scene*> miscOwner{};
inline static std::atomic<DWORD> miscThread{};
bool inventoryHooks{}, smokeHook{}, miscFlash{}, miscSmoke{}, miscValues{};
ULONGLONG nextEffects{}, nextMiscMethods{};
std::string miscStatus;

template <class Function>
bool MiscHook(const char* space, const char* type, const char* method, Function callback, Function& original) {
    const auto unavailable = [&](const char* operation, MH_STATUS status) {
        miscStatus = std::string(type) + "." + method + ": " + operation + " (" + MH_StatusToString(status) + ")";
        return false;
    };
    const auto initialized = MH_Initialize();
    if (initialized != MH_OK && initialized != MH_ERROR_ALREADY_INITIALIZED)
        return unavailable("initialize observer", initialized);
    const auto target = api.Method(api.Class(space, type), method, 0, nullptr, false);
    if (!target)
        return unavailable("find observer method", MH_ERROR_FUNCTION_NOT_FOUND);
    void* code = *reinterpret_cast<void* const*>(target);
    if (!code)
        return unavailable("find observer code", MH_ERROR_NOT_EXECUTABLE);
    const auto created = MH_CreateHook(code, reinterpret_cast<void*>(callback), reinterpret_cast<void**>(&original));
    if (created != MH_OK && !(created == MH_ERROR_ALREADY_CREATED && original))
        return unavailable("install observer", created);
    const auto enabled = MH_EnableHook(code);
    if (enabled != MH_OK && enabled != MH_ERROR_ENABLED)
        return unavailable("enable observer", enabled);
    return true;
}

void RemoveInventoryPrice(InventoryPrice& price) {
    price.value = -1;
}

void ObserveInventory(void* updater, bool disposing) {
    void* view = api.Member(updater, "_view");
    if (!view)
        return;
    if (disposing) {
        const auto found = inventoryPrices.find(view);
        if (found != inventoryPrices.end()) {
            RemoveInventoryPrice(found->second);
            inventoryPrices.erase(found);
        }
        return;
    }
    if (!miscValues || !Alive(view))
        return;
    ++inventoryUpdates;
    const auto existing = inventoryPrices.find(view);
    if (existing != inventoryPrices.end()) {
        existing->second.seen = GetTickCount64();
        if (existing->second.seen < existing->second.nextObserve)
            return;
        existing->second.nextObserve = existing->second.seen + 100;
    }
    void* context = api.Member(updater, "_itemMoveContext");
    if (!context)
        return;
    auto found = inventoryPrices.find(view);
    if (found == inventoryPrices.end()) {
        if (inventoryPrices.size() >= 512)
            return;
        InventoryPrice price;
        price.view = Root(api, view);
        price.context = Root(api, context);
        found = inventoryPrices.emplace(view, std::move(price)).first;
    } else if (found->second.context.Get() != context) {
        RemoveInventoryPrice(found->second);
        found->second.context = Root(api, context);
    }
    found->second.seen = GetTickCount64();
}

template <bool Stack, bool Dispose> static void __fastcall InventoryObserver(void* updater, const void* method) {
    const auto original = Stack ? (Dispose ? inventoryStackDispose : inventoryStackUpdate)
                                : (Dispose ? inventoryIconDispose : inventoryIconUpdate);
    if constexpr (!Dispose)
        original(updater, method);
    if (GetCurrentThreadId() == miscThread.load())
        if (auto* owner = miscOwner.load())
            try {
                owner->ObserveInventory(updater, Dispose);
            } catch (const std::exception& error) {
                owner->miscStatus = error.what();
            }
    if constexpr (Dispose)
        original(updater, method);
}

void SuppressEffect(void* object, bool renderer) {
    if (!Alive(object))
        return;
    auto found = miscEffects.find(object);
    if (found == miscEffects.end()) {
        EffectState state;
        state.object = Root(api, object);
        state.renderer = renderer;
        state.original = api.Value<bool>(api.Get(object, renderer ? "get_forceRenderingOff" : "get_isActive"));
        found = miscEffects.emplace(object, std::move(state)).first;
    }
    bool value = renderer;
    if (api.Value<bool>(api.Get(object, renderer ? "get_forceRenderingOff" : "get_isActive")) == value)
        return;
    api.Call(api.Method(api.object_get_class(object), renderer ? "set_forceRenderingOff" : "SetActive", 1),
             object,
             {&value});
}

void SuppressSmoke(void* view) {
    if (!miscSmoke || !Alive(view))
        return;
    const auto now = GetTickCount64();
    auto& next = smokeViewPoll[view];
    if (now < next)
        return;
    next = now + 250;
    void* type = api.type_get_object(api.class_get_type(api.Class("UnityEngine", "Renderer")));
    bool inactive = true, typed = false, recursive = true, reverse = false;
    Root array(
        api,
        api.Call(children, api.Call(getGameObject, view), {type, &typed, &recursive, &inactive, &reverse, nullptr}));
    for (void* renderer : api.Elements(array.Get()))
        SuppressEffect(renderer, true);
}

static void __fastcall SmokeObserver(void* updater, const void* method) {
    smokeUpdate(updater, method);
    if (GetCurrentThreadId() == miscThread.load())
        if (auto* owner = miscOwner.load())
            try {
                if (owner->miscSmoke)
                    owner->SuppressSmoke(owner->api.Member(owner->api.Member(updater, "_smokescreen"), "Value"));
            } catch (const std::exception& error) {
                owner->miscStatus = error.what();
            }
}

void RestoreMiscEffects(bool flash, bool smoke) {
    for (auto it = miscEffects.begin(); it != miscEffects.end();) {
        auto& state = it->second;
        void* object = state.object.Get();
        const bool live = Alive(object);
        const bool keep =
            live &&
            (state.renderer
                 ? smoke
                 : (!std::strcmp(api.class_get_name(api.object_get_class(object)), "BlindedRendererFeature") ? flash
                                                                                                             : smoke));
        if (keep) {
            ++it;
            continue;
        }
        if (live)
            api.Call(
                api.Method(api.object_get_class(object), state.renderer ? "set_forceRenderingOff" : "SetActive", 1),
                object,
                {&state.original});
        it = miscEffects.erase(it);
    }
}

void ScanMiscEffects() {
    const auto resources = api.Method(api.Class("UnityEngine", "Resources"), "FindObjectsOfTypeAll", 1, "System.Type");
    const auto scan = [&](const char* space, const char* name, bool smokeView) {
        void* type = api.type_get_object(api.class_get_type(api.Class(space, name)));
        int inactive = 0, sort = 0;
        Root array(
            api, smokeView ? api.Call(find, nullptr, {type, &inactive, &sort}) : api.Call(resources, nullptr, {type}));
        for (void* object : api.Elements(array.Get()))
            if (smokeView)
                SuppressSmoke(object);
            else
                SuppressEffect(object, false);
    };
    if (miscFlash)
        scan("Game.Rendering.BlindedEffect", "BlindedRendererFeature", false);
    if (miscSmoke) {
        scan("Game.Rendering.SmokeScreenEffect", "SmokeScreenFeature", false);
        if (!smokeHook)
            scan("Game.Battle.Entities.Grenade.Views", "AerosolGrenadeVfxView", true);
    }
}

std::vector<InventoryValue> inventoryValueLabels;
Root inventoryCorners;
ULONGLONG nextInventoryPrices{}, nextEffectState{}, nextEffectCleanup{};

bool InventoryRect(void* rect, void* camera, float width, float height, Point& minimum, Point& maximum) {
    if (!Alive(rect))
        return false;
    if (!inventoryCorners.Get())
        inventoryCorners = Root(api, api.array_new(api.Class("UnityEngine", "Vector3"), 4));
    const auto corners = api.Method(api.object_get_class(rect), "GetWorldCorners", 1, nullptr, false);
    if (!corners)
        return false;
    api.Call(corners, rect, {inventoryCorners.Get()});
    minimum = {1e6f, 1e6f, 0};
    maximum = {-1e6f, -1e6f, 0};
    const auto project = api.Method(api.Class("UnityEngine", "RectTransformUtility"), "WorldToScreenPoint", 2);
    for (Point point : api.Packed<Point>(inventoryCorners.Get(), 4)) {
        const auto xy = api.Value<std::array<float, 2>>(api.Call(project, nullptr, {camera, &point}));
        if (!std::isfinite(xy[0]) || !std::isfinite(xy[1]))
            return false;
        minimum.x = std::min(minimum.x, xy[0] / width);
        minimum.y = std::min(minimum.y, 1.f - xy[1] / height);
        maximum.x = std::max(maximum.x, xy[0] / width);
        maximum.y = std::max(maximum.y, 1.f - xy[1] / height);
    }
    return (maximum.x - minimum.x) * width >= 24.f && (maximum.y - minimum.y) * height >= 20.f;
}

void UpdateInventoryPrices() {
    const auto now = GetTickCount64();
    if (!miscValues) {
        inventoryValueLabels.clear();
        inventoryPrices.clear();
        nextInventoryPrices = 0;
        return;
    }
    if (now < nextInventoryPrices)
        return;
    nextInventoryPrices = now + 50;
    inventoryValueLabels.clear();
    if (inventoryPrices.empty())
        return;
    auto* screen = api.Class("UnityEngine", "Screen");
    const float width = api.Number(api.Call(api.Method(screen, "get_width", 0))),
                height = api.Number(api.Call(api.Method(screen, "get_height", 0)));
    if (width <= 0.f || height <= 0.f)
        return;
    const auto component = api.Class("UnityEngine", "Component"),
               canvasType = api.type_get_object(api.class_get_type(api.Class("UnityEngine", "Canvas")));
    const auto maskType = api.type_get_object(api.class_get_type(api.Class("UnityEngine.UI", "RectMask2D")));
    const auto parent = api.Method(component, "GetComponentInParent", 2, "System.Type");
    const auto calculate = api.Method(api.Class("Models.References", "TraderDescription"), "CountBaseSellPrice", 4);
    for (auto it = inventoryPrices.begin(); it != inventoryPrices.end();) {
        auto& price = it->second;
        if (!Alive(price.view.Get())) {
            RemoveInventoryPrice(price);
            it = inventoryPrices.erase(it);
            continue;
        }
        ++it;
        void *context = price.context.Get(), *icon = api.Member(price.view.Get(), "_icon"),
             *item = api.Member(api.Member(context, "ItemModel"), "Value");
        if (!item || !Flag(context, "Revealed") || !Alive(icon) || !Flag(icon, "isActiveAndEnabled") ||
            !Alive(api.Member(icon, "sprite")))
            continue;
        if (Flag(api.Member(icon, "canvasRenderer"), "cull"))
            continue;
        const auto count64 = api.Identifier(api.Member(context, "Count")),
                   ammo64 = api.Identifier(api.Member(context, "Ammo")),
                   durability64 = api.Identifier(api.Member(context, "Durability"));
        if (count64 <= 0 || count64 > INT_MAX || ammo64 < -1 || ammo64 > INT_MAX || durability64 < -1 ||
            durability64 > INT_MAX)
            continue;
        int count = static_cast<int>(count64), ammo = static_cast<int>(ammo64),
            durability = static_cast<int>(durability64);
        const auto value = api.Identifier(api.Call(calculate, nullptr, {item, &count, &ammo, &durability}));
        if (value < 0)
            continue;
        bool inactive = false;
        void *canvas = api.Call(parent, icon, {canvasType, &inactive}), *camera{};
        if (api.Value<int>(api.Member(canvas, "renderMode")) != 0)
            camera = api.Member(canvas, "worldCamera");
        InventoryValue label;
        label.value = value;
        label.clipMinimum = {0, 0, 0};
        label.clipMaximum = {1, 1, 0};
        if (!InventoryRect(api.Call(transform, icon), camera, width, height, label.minimum, label.maximum))
            continue;
        if (void* mask = api.Call(parent, icon, {maskType, &inactive}); Alive(mask)) {
            Point low, high;
            if (!InventoryRect(api.Member(mask, "rectTransform"), camera, width, height, low, high))
                continue;
            label.clipMinimum.x = std::max(0.f, low.x);
            label.clipMinimum.y = std::max(0.f, low.y);
            label.clipMaximum.x = std::min(1.f, high.x);
            label.clipMaximum.y = std::min(1.f, high.y);
        }
        if (label.maximum.x <= label.clipMinimum.x || label.minimum.x >= label.clipMaximum.x ||
            label.maximum.y <= label.clipMinimum.y || label.minimum.y >= label.clipMaximum.y)
            continue;
        inventoryValueLabels.push_back(label);
        price.value = value;
    }
}

void MiscTick(const Settings& settings) {
    miscOwner = this;
    miscThread = GetCurrentThreadId();
    const auto now = GetTickCount64();
    const bool effectsChanged = settings.noFlash != miscFlash || settings.noSmoke != miscSmoke;
    if (effectsChanged)
        nextEffects = 0;
    miscFlash = settings.noFlash;
    miscSmoke = settings.noSmoke;
    miscValues = settings.inventoryValues;
    if (effectsChanged || now >= nextEffectCleanup) {
        nextEffectCleanup = now + 500;
        RestoreMiscEffects(miscFlash, miscSmoke);
    }
    if (!miscSmoke || smokeViewPoll.size() > 512)
        smokeViewPoll.clear();
    if (((miscSmoke && !smokeHook) || (miscValues && !inventoryHooks)) && now >= nextMiscMethods) {
        miscStatus.clear();
        nextMiscMethods = now + 2000;
        try {
            if (miscSmoke && !smokeHook)
                smokeHook = MiscHook("Game.Battle.Entities.Grenade.Updaters",
                                     "GrenadeSmokescreenUpdater",
                                     "OnUpdate",
                                     &SmokeObserver,
                                     smokeUpdate);
            if (miscValues && !inventoryHooks) {
                bool installed = MiscHook("Game.Battle.Inventory",
                                          "InventorySlotIconUpdater",
                                          "OnUpdate",
                                          &InventoryObserver<false, false>,
                                          inventoryIconUpdate);
                installed = MiscHook("Game.Battle.Inventory",
                                     "InventorySlotIconUpdater",
                                     "Dispose",
                                     &InventoryObserver<false, true>,
                                     inventoryIconDispose) &&
                            installed;
                installed = MiscHook("Game.Battle.Inventory.Slot",
                                     "InventoryItemStackIconUpdater",
                                     "OnUpdate",
                                     &InventoryObserver<true, false>,
                                     inventoryStackUpdate) &&
                            installed;
                installed = MiscHook("Game.Battle.Inventory.Slot",
                                     "InventoryItemStackIconUpdater",
                                     "Dispose",
                                     &InventoryObserver<true, true>,
                                     inventoryStackDispose) &&
                            installed;
                inventoryHooks = installed;
            }
        } catch (const std::exception& error) {
            miscStatus = error.what();
        }
    }
    if ((miscFlash || miscSmoke) && now >= nextEffects) {
        nextEffects = now + 5000;
        ScanMiscEffects();
    }
    if (now >= nextEffectState) {
        nextEffectState = now + 50;
        for (auto& [key, effect] : miscEffects) {
            static_cast<void>(key);
            if (!effect.renderer)
                SuppressEffect(effect.object.Get(), false);
        }
    }
    UpdateInventoryPrices();
}

void MiscReset() {
    if (miscOwner.load() == this) {
        miscOwner = nullptr;
        miscThread = 0;
    }
    miscFlash = miscSmoke = miscValues = false;
    for (auto& [key, price] : inventoryPrices) {
        static_cast<void>(key);
        RemoveInventoryPrice(price);
    }
    inventoryPrices.clear();
    inventoryValueLabels.clear();
    inventoryCorners.Reset();
    smokeViewPoll.clear();
    RestoreMiscEffects(false, false);
}
