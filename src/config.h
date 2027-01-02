#pragma once

#include <atomic>
#include <cstdlib>
#include <fstream>
#include <string>

struct Grip
{
    RE::NiPoint3 offset{ 0.0f, 0.0f, 0.0f };
    RE::NiPoint3 degrees{ 0.0f, 0.0f, 0.0f };
};

struct Config
{
    float speed = 1400.0f;
    float gravity = 900.0f;
    float radius = 200.0f;
    float gripHeight = 0.4f;     // where the fist holds the bottle: 0 = base, 1 = cork
    float releaseDelay = 0.25f;  // seconds into the swing
    float spin = 10.0f;          // radians per second in flight
    Grip  grip[2];               // left, right
    // Skyrim.esm form IDs
    RE::FormID breakSound = 0x10FE9A;    // QSTTG01UrnSmashSD
    RE::FormID glassSound = 0x051786;    // PHYBottleSmallHSD
    RE::FormID potionEffect = 0x10FDF8;  // MAGDwarvenSteamImpact (white cloud)
    RE::FormID poisonEffect = 0x0FFF4A;  // MAGPoisonSprayImpact
    float      effectScale = 1.0f;
    float      effectSeconds = 2.5f;
    bool       swing = true;
    bool       wheelMode = false;
};

inline Config            cfg;
inline std::atomic<bool> regrip{ false };

// Shipped defaults, then your own saved settings, which updates don't overwrite.
inline constexpr auto kDefaultIni = "Data/SKSE/Plugins/HandToss.ini";
inline constexpr auto kUserIni = "Data/SKSE/Plugins/HandToss_user.ini";

inline void ReadIni(const char* a_path)
{
    std::ifstream file(a_path);
    std::string line;
    while (std::getline(file, line)) {
        const auto eq = line.find('=');
        if (eq == std::string::npos || line[0] == ';') continue;
        const auto key = line.substr(0, eq);
        const float v = std::strtof(line.c_str() + eq + 1, nullptr);
        const auto id = static_cast<RE::FormID>(std::strtoul(line.c_str() + eq + 1, nullptr, 16));
        auto& l = cfg.grip[0];
        auto& r = cfg.grip[1];
        if (key == "fSpeed") cfg.speed = v;
        else if (key == "fGravity") cfg.gravity = v;
        else if (key == "fSplashRadius") cfg.radius = v;
        else if (key == "fGripHeight") cfg.gripHeight = v;
        else if (key == "fReleaseDelay") cfg.releaseDelay = v;
        else if (key == "fSpin") cfg.spin = v;
        else if (key == "sBreakSound") cfg.breakSound = id;
        else if (key == "sGlassSound") cfg.glassSound = id;
        else if (key == "sPotionEffect") cfg.potionEffect = id;
        else if (key == "sPoisonEffect") cfg.poisonEffect = id;
        else if (key == "fEffectScale") cfg.effectScale = v;
        else if (key == "fEffectSeconds") cfg.effectSeconds = v;
        else if (key == "bSwing") cfg.swing = v != 0.0f;
        else if (key == "bWheelMode") cfg.wheelMode = v != 0.0f;
        else if (key == "fLeftOffsetX") l.offset.x = v;
        else if (key == "fLeftOffsetY") l.offset.y = v;
        else if (key == "fLeftOffsetZ") l.offset.z = v;
        else if (key == "fLeftRotX") l.degrees.x = v;
        else if (key == "fLeftRotY") l.degrees.y = v;
        else if (key == "fLeftRotZ") l.degrees.z = v;
        else if (key == "fRightOffsetX") r.offset.x = v;
        else if (key == "fRightOffsetY") r.offset.y = v;
        else if (key == "fRightOffsetZ") r.offset.z = v;
        else if (key == "fRightRotX") r.degrees.x = v;
        else if (key == "fRightRotY") r.degrees.y = v;
        else if (key == "fRightRotZ") r.degrees.z = v;
    }
}

inline void LoadConfig()
{
    cfg = Config{};
    ReadIni(kDefaultIni);
    ReadIni(kUserIni);
    regrip = true;
}

inline bool SaveConfig()
{
    std::ofstream out(kUserIni);
    const auto& l = cfg.grip[0];
    const auto& r = cfg.grip[1];
    out << "fGripHeight=" << cfg.gripHeight
        << "\nfRightRotX=" << r.degrees.x << "\nfRightRotY=" << r.degrees.y << "\nfRightRotZ=" << r.degrees.z
        << "\nfRightOffsetX=" << r.offset.x << "\nfRightOffsetY=" << r.offset.y << "\nfRightOffsetZ=" << r.offset.z
        << "\nfLeftRotX=" << l.degrees.x << "\nfLeftRotY=" << l.degrees.y << "\nfLeftRotZ=" << l.degrees.z
        << "\nfLeftOffsetX=" << l.offset.x << "\nfLeftOffsetY=" << l.offset.y << "\nfLeftOffsetZ=" << l.offset.z
        << "\nbSwing=" << cfg.swing << "\nfReleaseDelay=" << cfg.releaseDelay << "\nfSpin=" << cfg.spin
        << "\nfSpeed=" << cfg.speed << "\nfGravity=" << cfg.gravity << "\nfSplashRadius=" << cfg.radius
        << "\nfEffectScale=" << cfg.effectScale << "\nfEffectSeconds=" << cfg.effectSeconds
        << "\nbWheelMode=" << cfg.wheelMode << std::hex
        << "\nsBreakSound=0x" << cfg.breakSound << "\nsGlassSound=0x" << cfg.glassSound
        << "\nsPotionEffect=0x" << cfg.potionEffect << "\nsPoisonEffect=0x" << cfg.poisonEffect << '\n';
    out.flush();
    return out.good();
}

void RegisterMenu();  // menu.cpp
void InstallPoisonHook();              // poison.cpp
bool TryReady(RE::AlchemyItem* a_item);  // main.cpp
