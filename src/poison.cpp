// Poisons don't go through the same route as potions: menus hand them to
// UsePoisonFromInventory, so that function is intercepted here.
#include "config.h"

#include <MinHook.h>

namespace
{
    using Func = void (*)(RE::PlayerCharacter*, RE::AlchemyItem*);
    Func original = nullptr;

    void Thunk(RE::PlayerCharacter* a_player, RE::AlchemyItem* a_poison)
    {
        if (a_poison && TryReady(a_poison)) return;  // readied for throwing instead
        original(a_player, a_poison);
    }
}

void InstallPoisonHook()
{
    const REL::Relocation<std::uintptr_t> target{ RELOCATION_ID(39406, 40481) };
    const auto address = reinterpret_cast<void*>(target.address());

    const auto init = MH_Initialize();
    const bool ok = (init == MH_OK || init == MH_ERROR_ALREADY_INITIALIZED) &&
                    MH_CreateHook(address, reinterpret_cast<void*>(&Thunk), reinterpret_cast<void**>(&original)) == MH_OK &&
                    MH_EnableHook(address) == MH_OK;
    SKSE::log::info("poison hook installed={}", ok);
}
