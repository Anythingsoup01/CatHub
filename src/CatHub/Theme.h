#pragma once

#include <imgui.h>

namespace CatHub {

// CatHub's look: dark greys with a blue accent, in the manner of Unity Hub.
namespace Theme {

// The fonts: a sans-serif from the system when there is one (Noto Sans, DejaVu Sans, Segoe UI),
// else ImGui's own. Mono is for the log.
struct FontSet {
  ImFont *Regular = nullptr, *Bold = nullptr, *Title = nullptr, *Mono = nullptr;
};
extern FontSet Fonts;

void LoadFonts();
void Apply();

// The palette.
inline constexpr ImVec4 Rgb(int r, int g, int b, float a = 1.0f) { return {r / 255.0f, g / 255.0f, b / 255.0f, a}; }
inline constexpr ImVec4 kBackground = Rgb(35, 35, 35);    // the page
inline constexpr ImVec4 kSidebar = Rgb(25, 25, 25);       // the navigation, the log
inline constexpr ImVec4 kSurface = Rgb(42, 42, 42);       // popups, cards
inline constexpr ImVec4 kHover = Rgb(52, 52, 52);
inline constexpr ImVec4 kActive = Rgb(62, 62, 62);
inline constexpr ImVec4 kBorder = Rgb(56, 56, 56);
inline constexpr ImVec4 kText = Rgb(222, 222, 222);
inline constexpr ImVec4 kTextDim = Rgb(140, 140, 140);
inline constexpr ImVec4 kAccent = Rgb(33, 150, 243);
inline constexpr ImVec4 kAccentHover = Rgb(66, 165, 245);
inline constexpr ImVec4 kAccentActive = Rgb(25, 118, 210);
inline constexpr ImVec4 kGood = Rgb(102, 187, 106), kWarn = Rgb(255, 183, 77), kBad = Rgb(239, 83, 80);

} // namespace Theme
} // namespace CatHub
