#pragma once

#include <SKSE/Impl/PCH.h>
#include <RE/Skyrim.h>
#include <SKSE/SKSE.h>

// Windows defines GetObject as a macro, which breaks the game function of that name.
#ifdef GetObject
#undef GetObject
#endif

using namespace std::literals;
