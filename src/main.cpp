// Hand Toss: ready a potion or poison in either hand and throw it.
#include "RE/Skyrim.h"
#include "SKSE/SKSE.h"

#include <chrono>
#include <cmath>
#include <fstream>
#include <string>
#include <vector>

using namespace std::literals;
using Clock = std::chrono::steady_clock;

namespace
{
    struct Config
    {
        float speed = 1400.0f;
        float gravity = 900.0f;
        float radius = 200.0f;
        float offX = 0.0f, offY = 3.0f, offZ = 0.0f;
        bool  wheelMode = false;
    } cfg;

    void LoadConfig()
    {
        std::ifstream file("Data/SKSE/Plugins/HandToss.ini");
        std::string line;
        while (std::getline(file, line)) {
            const auto eq = line.find('=');
            if (eq == std::string::npos || line[0] == ';') continue;
            const auto key = line.substr(0, eq);
            const float v = std::strtof(line.c_str() + eq + 1, nullptr);
            if (key == "fSpeed") cfg.speed = v;
            else if (key == "fGravity") cfg.gravity = v;
            else if (key == "fSplashRadius") cfg.radius = v;
            else if (key == "fOffsetX") cfg.offX = v;
            else if (key == "fOffsetY") cfg.offY = v;
            else if (key == "fOffsetZ") cfg.offZ = v;
            else if (key == "bWheelMode") cfg.wheelMode = v != 0.0f;
        }
    }

    enum Hand { kLeft = 0, kRight = 1 };

    struct Readied
    {
        RE::AlchemyItem*               potion = nullptr;
        RE::TESObjectWEAP*             previous = nullptr;
        RE::TESForm*                   baseline = nullptr;
        bool                           sampled = false;
        int                            frames = 0;
        RE::NiPointer<RE::NiAVObject>  first, third;
    };

    struct Flying
    {
        RE::AlchemyItem*              potion;
        RE::NiPoint3                  pos, vel;
        float                         age = 0.0f;
        RE::NiPointer<RE::NiAVObject> model;
    };

    Readied             hands[2];
    std::vector<Flying> flying;
    bool                swallow[2] = { false, false };
    int                 lastHand = -1;
    bool                lastInMenu = false;
    Clock::time_point   lastPress;

    std::int32_t CountOf(RE::TESBoundObject* a_item)
    {
        auto counts = RE::PlayerCharacter::GetSingleton()->GetInventoryCounts();
        const auto it = counts.find(a_item);
        return it == counts.end() ? 0 : it->second;
    }

    void StripCollision(RE::NiAVObject* a_obj)
    {
        if (!a_obj) return;
        a_obj->collisionObject.reset();
        if (auto node = a_obj->AsNode()) {
            for (auto& child : node->GetChildren()) StripCollision(child.get());
        }
    }

    RE::NiPointer<RE::NiAVObject> MakeBottle(RE::AlchemyItem* a_potion)
    {
        RE::NiPointer<RE::NiNode> source;
        RE::BSModelDB::DBTraits::ArgsType args{};
        if (RE::BSModelDB::Demand(a_potion->GetModel(), source, args) != RE::BSResource::ErrorCode::kNone || !source) {
            return nullptr;
        }
        RE::NiPointer<RE::NiAVObject> copy{ static_cast<RE::NiAVObject*>(source->Clone()) };
        StripCollision(copy.get());
        return copy;
    }

    void Attach(RE::NiAVObject* a_parent, RE::NiAVObject* a_child, const RE::NiPoint3& a_local)
    {
        if (!a_parent || !a_parent->AsNode() || !a_child) return;
        a_child->local.translate = a_local;
        a_parent->AsNode()->AttachChild(a_child, true);
        RE::NiUpdateData data{};
        a_child->Update(data);
    }

    void Detach(RE::NiPointer<RE::NiAVObject>& a_obj)
    {
        if (a_obj && a_obj->parent) a_obj->parent->DetachChild(a_obj.get());
        a_obj.reset();
    }

    const RE::BGSEquipSlot* SlotFor(int a_hand)
    {
        auto defaults = RE::BGSDefaultObjectManager::GetSingleton();
        return defaults->GetObject<RE::BGSEquipSlot>(
            a_hand == kLeft ? RE::BGSDefaultObjectManager::DefaultObject::kLeftHandEquip
                            : RE::BGSDefaultObjectManager::DefaultObject::kRightHandEquip);
    }

    void Unready(int a_hand, bool a_restore)
    {
        auto& h = hands[a_hand];
        Detach(h.first);
        Detach(h.third);
        if (a_restore && h.previous && CountOf(h.previous) > 0) {
            RE::ActorEquipManager::GetSingleton()->EquipObject(
                RE::PlayerCharacter::GetSingleton(), h.previous, nullptr, 1, SlotFor(a_hand));
        }
        h = Readied{};
    }

    void Ready(int a_hand, RE::AlchemyItem* a_potion)
    {
        auto player = RE::PlayerCharacter::GetSingleton();
        if (hands[a_hand].potion == a_potion) {  // pick it again to put it away
            Unready(a_hand, true);
            return;
        }
        RE::TESObjectWEAP* previous = hands[a_hand].previous;
        Unready(a_hand, false);

        auto equipped = player->GetEquippedObject(a_hand == kLeft);
        if (auto weapon = equipped ? equipped->As<RE::TESObjectWEAP>() : nullptr) {
            previous = weapon;
            RE::ActorEquipManager::GetSingleton()->UnequipObject(player, weapon, nullptr, 1, SlotFor(a_hand));
        }

        auto& h = hands[a_hand];
        h.potion = a_potion;
        h.previous = previous;

        const auto nodeName = a_hand == kLeft ? "NPC L Hand [LHnd]"sv : "NPC R Hand [RHnd]"sv;
        const RE::NiPoint3 offset{ cfg.offX, cfg.offY, cfg.offZ };
        for (bool firstPerson : { true, false }) {
            auto root = player->Get3D(firstPerson);
            auto node = root ? root->GetObjectByName(nodeName) : nullptr;
            auto& bottle = firstPerson ? h.first : h.third;
            bottle = MakeBottle(a_potion);
            Attach(node, bottle.get(), offset);
            SKSE::log::info("bottle firstPerson={} handFound={} modelLoaded={}", firstPerson, node != nullptr, bottle != nullptr);
        }
    }

    void Splash(RE::AlchemyItem* a_potion, const RE::NiPoint3& a_at)
    {
        auto player = RE::PlayerCharacter::GetSingleton();
        std::vector<RE::NiPointer<RE::Actor>> targets;
        for (auto& handle : RE::ProcessLists::GetSingleton()->highActorHandles) {
            auto actor = handle.get();
            if (!actor || actor->IsDead() || !actor->Is3DLoaded()) continue;
            auto centre = actor->GetPosition();
            centre.z += actor->GetHeight() * 0.5f;
            if (centre.GetDistance(a_at) <= cfg.radius) targets.push_back(actor);
        }
        for (auto& actor : targets) {
            if (auto caster = actor->GetMagicCaster(RE::MagicSystem::CastingSource::kInstant)) {
                caster->CastSpellImmediate(a_potion, false, actor.get(), 1.0f, false, 0.0f, player);
            }
        }
    }

    void Throw(int a_hand)
    {
        auto  player = RE::PlayerCharacter::GetSingleton();
        auto& h = hands[a_hand];
        auto  potion = h.potion;
        SKSE::log::info("throw hand={} count={}", a_hand, CountOf(potion));
        if (CountOf(potion) <= 0) {
            Unready(a_hand, true);
            return;
        }

        const float pitch = player->data.angle.x;
        const float yaw = player->data.angle.z;
        const RE::NiPoint3 dir{ std::sin(yaw) * std::cos(pitch), std::cos(yaw) * std::cos(pitch), -std::sin(pitch) };

        Flying f{ potion };
        f.pos = player->GetPosition();
        f.pos.z += player->GetHeight() * 0.85f;
        f.pos += dir * 30.0f;
        f.vel = dir * cfg.speed;
        f.model = MakeBottle(potion);
        if (auto root = player->Get3D(false); root && root->parent) {
            Attach(root->parent, f.model.get(), f.pos - root->parent->world.translate);
        }
        flying.push_back(f);

        player->RemoveItem(potion, 1, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
        if (CountOf(potion) <= 0) Unready(a_hand, true);
    }

    // True if the path between two points is blocked; a_to becomes the hit point.
    bool HitsWorld(const RE::NiPoint3& a_from, RE::NiPoint3& a_to)
    {
        auto player = RE::PlayerCharacter::GetSingleton();
        auto cell = player->GetParentCell();
        auto world = cell ? cell->GetbhkWorld() : nullptr;
        if (!world) return false;

        const float scale = RE::bhkWorld::GetWorldScale();
        RE::bhkPickData pick{};
        pick.rayInput.from = a_from * scale;
        pick.rayInput.to = a_to * scale;
        player->GetCollisionFilterInfo(pick.rayInput.filterInfo);
        {
            RE::BSReadLockGuard lock(world->worldLock);
            world->PickObject(pick);
        }
        if (!pick.rayOutput.HasHit()) return false;
        a_to = a_from + (a_to - a_from) * pick.rayOutput.hitFraction;
        return true;
    }

    bool HitsActor(const RE::NiPoint3& a_at)
    {
        for (auto& handle : RE::ProcessLists::GetSingleton()->highActorHandles) {
            auto actor = handle.get();
            if (!actor || actor->IsDead() || !actor->Is3DLoaded()) continue;
            auto centre = actor->GetPosition();
            const float height = actor->GetHeight();
            const float dx = centre.x - a_at.x, dy = centre.y - a_at.y;
            if (std::sqrt(dx * dx + dy * dy) < 40.0f && a_at.z > centre.z && a_at.z < centre.z + height) return true;
        }
        return false;
    }

    void Tick(float a_delta)
    {
        for (int i = 0; i < 2; ++i) {
            auto& h = hands[i];
            if (!h.potion) continue;
            auto now = RE::PlayerCharacter::GetSingleton()->GetEquippedObject(i == kLeft);
            if (!h.sampled) {
                if (++h.frames > 30) { h.baseline = now; h.sampled = true; }
            } else if (now != h.baseline || CountOf(h.potion) <= 0) {
                Unready(i, false);  // something else was equipped, or none left
            }
        }

        for (std::size_t i = 0; i < flying.size();) {
            auto& f = flying[i];
            f.age += a_delta;
            f.vel.z -= cfg.gravity * a_delta;
            RE::NiPoint3 next = f.pos + f.vel * a_delta;
            const bool hit = HitsWorld(f.pos, next) || HitsActor(next) || f.age > 5.0f;
            f.pos = next;
            if (f.model && f.model->parent) {
                f.model->local.translate = f.pos - f.model->parent->world.translate;
                RE::NiUpdateData data{};
                f.model->Update(data);
            }
            if (hit) {
                Splash(f.potion, f.pos);
                Detach(f.model);
                flying.erase(flying.begin() + i);
            } else {
                ++i;
            }
        }
    }

    // Catches a potion as it is picked, before drinking animation mods see it.
    struct EquipHook
    {
        static void thunk(RE::ActorEquipManager* a_manager, RE::Actor* a_actor, RE::TESBoundObject* a_object, std::uint64_t a_params)
        {
            auto potion = a_object ? a_object->As<RE::AlchemyItem>() : nullptr;
            if (potion && a_actor && a_actor->IsPlayerRef()) {
                const auto age = Clock::now() - lastPress;
                SKSE::log::info("used '{}' poison={} food={} lastHand={} msSincePress={} pressedInMenu={}",
                    potion->GetName(), potion->IsPoison(), potion->IsFood(), lastHand,
                    std::chrono::duration_cast<std::chrono::milliseconds>(age).count(), lastInMenu);
                const bool fromMenu = lastInMenu && age < 2000ms;
                const bool fromWheel = cfg.wheelMode && age < 1500ms;
                if (!potion->IsFood() && lastHand >= 0 && (fromMenu || fromWheel)) {
                    const int hand = lastHand;
                    lastHand = -1;
                    Ready(hand, potion);
                    return;
                }
            }
            func(a_manager, a_actor, a_object, a_params);
        }
        static inline REL::Relocation<decltype(thunk)> func;

        // Installed after loading a game so that it runs before other mods' hooks here.
        static void Install()
        {
            static bool done = false;
            if (done) return;
            done = true;
            REL::Relocation<std::uintptr_t> site{ RELOCATION_ID(37938, 38894), REL::VariantOffset(0xE5, 0x170, 0xE5) };
            if (*reinterpret_cast<const std::uint8_t*>(site.address()) != 0xE8) {
                SKSE::log::error("potion hook: unexpected game code, not installed");
                return;
            }
            func = SKSE::GetTrampoline().write_call<5>(site.address(), thunk);
            SKSE::log::info("potion hook installed");
        }
    };

    struct UpdateHook
    {
        static void thunk(RE::PlayerCharacter* a_this, float a_delta)
        {
            func(a_this, a_delta);
            Tick(a_delta);
        }
        static inline REL::Relocation<decltype(thunk)> func;
    };

    struct AttackHook
    {
        static void thunk(RE::AttackBlockHandler* a_this, RE::ButtonEvent* a_event, RE::PlayerControlsData* a_data)
        {
            auto events = RE::UserEvents::GetSingleton();
            int  hand = -1;
            if (a_event->QUserEvent() == events->leftAttack) hand = kLeft;
            else if (a_event->QUserEvent() == events->rightAttack) hand = kRight;

            if (hand >= 0) {
                if (a_event->IsDown() && hands[hand].potion) {
                    swallow[hand] = true;
                    Throw(hand);
                    return;
                }
                if (swallow[hand]) {
                    if (a_event->IsUp()) swallow[hand] = false;
                    return;
                }
            }
            func(a_this, a_event, a_data);
        }
        static inline REL::Relocation<decltype(thunk)> func;
    };

    class InputSink : public RE::BSTEventSink<RE::InputEvent*>
    {
    public:
        RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_events, RE::BSTEventSource<RE::InputEvent*>*) override
        {
            if (!a_events) return RE::BSEventNotifyControl::kContinue;
            auto map = RE::ControlMap::GetSingleton();
            auto events = RE::UserEvents::GetSingleton();
            for (auto e = *a_events; e; e = e->next) {
                auto button = e->AsButtonEvent();
                if (!button || !button->IsDown()) continue;
                const auto device = button->GetDevice();
                auto ui = RE::UI::GetSingleton();
                if (ui->IsMenuOpen(RE::FavoritesMenu::MENU_NAME) || ui->IsMenuOpen(RE::InventoryMenu::MENU_NAME)) {
                    SKSE::log::info("menu press: device={} key={} event='{}' leftKey={} rightKey={}",
                        static_cast<int>(device), button->GetIDCode(), button->QUserEvent().c_str(),
                        map->GetMappedKey(events->leftAttack, device), map->GetMappedKey(events->rightAttack, device));
                }
                if (button->GetIDCode() == map->GetMappedKey(events->leftAttack, device)) {
                    lastHand = kLeft;
                    lastPress = Clock::now();
                    lastInMenu = ui->IsMenuOpen(RE::FavoritesMenu::MENU_NAME) || ui->IsMenuOpen(RE::InventoryMenu::MENU_NAME);
                } else if (button->GetIDCode() == map->GetMappedKey(events->rightAttack, device)) {
                    lastHand = kRight;
                    lastPress = Clock::now();
                    lastInMenu = ui->IsMenuOpen(RE::FavoritesMenu::MENU_NAME) || ui->IsMenuOpen(RE::InventoryMenu::MENU_NAME);
                } else if (button->QUserEvent() == events->accept) {
                    lastHand = -1;  // a normal "use" press: drink as usual
                }
            }
            return RE::BSEventNotifyControl::kContinue;
        }
    };

    void Reset()
    {
        Unready(kLeft, false);
        Unready(kRight, false);
        for (auto& f : flying) Detach(f.model);
        flying.clear();
        swallow[0] = swallow[1] = false;
        lastHand = -1;
    }

    void OnMessage(SKSE::MessagingInterface::Message* a_msg)
    {
        switch (a_msg->type) {
        case SKSE::MessagingInterface::kInputLoaded:
            {
                static InputSink sink;
                RE::BSInputDeviceManager::GetSingleton()->AddEventSink(&sink);
                break;
            }
        case SKSE::MessagingInterface::kDataLoaded:
            {
                REL::Relocation<std::uintptr_t> player{ RE::VTABLE_PlayerCharacter[0] };
                UpdateHook::func = player.write_vfunc(0xAD, UpdateHook::thunk);
                REL::Relocation<std::uintptr_t> attack{ RE::VTABLE_AttackBlockHandler[0] };
                AttackHook::func = attack.write_vfunc(0x4, AttackHook::thunk);
                SKSE::log::info("hooks installed");
                break;
            }
        case SKSE::MessagingInterface::kPostLoadGame:
            EquipHook::Install();
            break;
        case SKSE::MessagingInterface::kNewGame:
            EquipHook::Install();
            Reset();
            break;
        case SKSE::MessagingInterface::kPreLoadGame:
            Reset();
            break;
        }
    }
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
    SKSE::Init(a_skse, { .trampoline = true, .trampolineSize = 64 });
    LoadConfig();
    SKSE::GetMessagingInterface()->RegisterListener(OnMessage);
    return true;
}
