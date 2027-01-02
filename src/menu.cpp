// Settings page for SKSE Menu Framework. Does nothing if it isn't installed.
#include "config.h"

#include <filesystem>
#include <map>
#include <vector>

#define NOMINMAX
#include "SKSEMenuFramework.h"

namespace
{
    const char* status = "";

    void Slider(const char* a_label, float& a_value, float a_min, float a_max)
    {
        if (ImGuiMCP::SliderFloat(a_label, &a_value, a_min, a_max, "%.2f")) {
            regrip = true;
            status = "Not saved yet";
        }
    }

    void Toggle(const char* a_label, bool& a_value)
    {
        if (ImGuiMCP::Checkbox(a_label, &a_value)) status = "Not saved yet";
    }

    void SoundToggle(const char* a_label, RE::FormID& a_id, RE::FormID a_default)
    {
        bool on = a_id != 0;
        if (ImGuiMCP::Checkbox(a_label, &on)) {
            a_id = on ? a_default : 0;
            status = "Not saved yet";
        }
    }

    void __stdcall Render()
    {
        if (ImGuiMCP::Button("Save")) status = SaveConfig() ? "Saved" : "Could not save";
        if (ImGuiMCP::Button("Reload saved settings")) {
            LoadConfig();
            status = "Reloaded";
        }
        ImGuiMCP::Text("%s", status);

        ImGuiMCP::SeparatorText("Holding");
        Slider("Grip height", cfg.gripHeight, 0.0f, 1.0f);
        auto& l = cfg.grip[0];
        auto& r = cfg.grip[1];
        Slider("Right: rotate X", r.degrees.x, -180.0f, 180.0f);
        Slider("Right: rotate Y", r.degrees.y, -180.0f, 180.0f);
        Slider("Right: rotate Z", r.degrees.z, -180.0f, 180.0f);
        Slider("Right: move X", r.offset.x, -15.0f, 15.0f);
        Slider("Right: move Y", r.offset.y, -15.0f, 15.0f);
        Slider("Right: move Z", r.offset.z, -15.0f, 15.0f);
        Slider("Left: rotate X", l.degrees.x, -180.0f, 180.0f);
        Slider("Left: rotate Y", l.degrees.y, -180.0f, 180.0f);
        Slider("Left: rotate Z", l.degrees.z, -180.0f, 180.0f);
        Slider("Left: move X", l.offset.x, -15.0f, 15.0f);
        Slider("Left: move Y", l.offset.y, -15.0f, 15.0f);
        Slider("Left: move Z", l.offset.z, -15.0f, 15.0f);

        ImGuiMCP::SeparatorText("Throwing");
        Toggle("Swing animation", cfg.swing);
        Slider("Release delay (seconds)", cfg.releaseDelay, 0.0f, 1.0f);
        Slider("Speed", cfg.speed, 500.0f, 4000.0f);
        Slider("Gravity", cfg.gravity, 0.0f, 2500.0f);
        Slider("Spin", cfg.spin, 0.0f, 30.0f);
        Slider("Splash radius", cfg.radius, 50.0f, 800.0f);

        ImGuiMCP::SeparatorText("Impact");
        Slider("Effect size", cfg.effectScale, 0.2f, 5.0f);
        Slider("Effect duration (seconds)", cfg.effectSeconds, 0.5f, 10.0f);
        SoundToggle("Smash sound", cfg.breakSound, 0x10FE9A);
        SoundToggle("Glass clink", cfg.glassSound, 0x051786);

        ImGuiMCP::SeparatorText("Compatibility");
        Toggle("Favorites wheel mode", cfg.wheelMode);
    }
}

void RegisterMenu()
{
    if (!SKSEMenuFramework::IsInstalled()) return;
    SKSEMenuFramework::SetSection("Hand Toss");
    SKSEMenuFramework::AddSectionItem("Settings", Render);
}
