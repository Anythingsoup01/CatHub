#include "CatHub/Theme.h"

#include <filesystem>
#include <initializer_list>
#include <string>

namespace CatHub::Theme {

FontSet Fonts;

namespace {

// The first of these that exists.
std::string FindFont(std::initializer_list<const char *> candidates) {
  std::error_code ec;
  for (const char *path : candidates)
    if (std::filesystem::is_regular_file(path, ec))
      return path;
  return {};
}

} // namespace

void LoadFonts() {
  ImGuiIO &io = ImGui::GetIO();
  const std::string regular = FindFont({
#if defined(_WIN32)
      "C:/Windows/Fonts/segoeui.ttf",
#endif
      "/usr/share/fonts/inter/Inter-Regular.ttf",
      "/usr/share/fonts/noto/NotoSans-Regular.ttf",
      "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf",
      "/usr/share/fonts/google-noto/NotoSans-Regular.ttf",
      "/usr/share/fonts/TTF/DejaVuSans.ttf",
      "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
      "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans.ttf",
  });
  const std::string bold = FindFont({
#if defined(_WIN32)
      "C:/Windows/Fonts/seguisb.ttf",
      "C:/Windows/Fonts/segoeuib.ttf",
#endif
      "/usr/share/fonts/inter/Inter-SemiBold.ttf",
      "/usr/share/fonts/noto/NotoSans-SemiBold.ttf",
      "/usr/share/fonts/noto/NotoSans-Bold.ttf",
      "/usr/share/fonts/truetype/noto/NotoSans-Bold.ttf",
      "/usr/share/fonts/google-noto/NotoSans-Bold.ttf",
      "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf",
      "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
      "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans-Bold.ttf",
  });

  // (The first font added is the default.)
  ImFontConfig config;
  config.OversampleH = 2;
  Fonts.Regular = regular.empty() ? io.Fonts->AddFontDefault() : io.Fonts->AddFontFromFileTTF(regular.c_str(), 16.0f, &config);
  const std::string &heavy = bold.empty() ? regular : bold;
  if (heavy.empty()) {
    Fonts.Bold = Fonts.Regular;
    ImFontConfig big;
    big.SizePixels = 26.0f;
    Fonts.Title = io.Fonts->AddFontDefault(&big);
  } else {
    Fonts.Bold = io.Fonts->AddFontFromFileTTF(heavy.c_str(), 16.0f, &config);
    Fonts.Title = io.Fonts->AddFontFromFileTTF(heavy.c_str(), 26.0f, &config);
  }
  Fonts.Mono = io.Fonts->AddFontDefault();
}

void Apply() {
  ImGuiStyle &style = ImGui::GetStyle();
  ImGui::StyleColorsDark(&style);
  style.WindowPadding = {16, 16};
  style.FramePadding = {10, 6};
  style.ItemSpacing = {8, 8};
  style.ItemInnerSpacing = {6, 6};
  style.CellPadding = {10, 6};
  style.ScrollbarSize = 10;
  style.GrabMinSize = 10;
  style.WindowBorderSize = 0;
  style.ChildBorderSize = 1;
  style.PopupBorderSize = 1;
  style.FrameBorderSize = 1;
  style.WindowRounding = 8;
  style.ChildRounding = 6;
  style.FrameRounding = 4;
  style.PopupRounding = 6;
  style.ScrollbarRounding = 6;
  style.GrabRounding = 4;
  style.TabRounding = 4;
  style.SeparatorTextBorderSize = 1;
  style.SeparatorTextPadding = {0, 6};
  style.WindowTitleAlign = {0.0f, 0.5f};

  ImVec4 *c = style.Colors;
  c[ImGuiCol_Text] = kText;
  c[ImGuiCol_TextDisabled] = kTextDim;
  c[ImGuiCol_WindowBg] = kBackground;
  c[ImGuiCol_ChildBg] = {0, 0, 0, 0};
  c[ImGuiCol_PopupBg] = kSurface;
  c[ImGuiCol_Border] = kBorder;
  c[ImGuiCol_BorderShadow] = {0, 0, 0, 0};
  c[ImGuiCol_FrameBg] = Rgb(28, 28, 28);
  c[ImGuiCol_FrameBgHovered] = Rgb(32, 32, 32);
  c[ImGuiCol_FrameBgActive] = Rgb(26, 26, 26);
  c[ImGuiCol_TitleBg] = kSurface;
  c[ImGuiCol_TitleBgActive] = kSurface;
  c[ImGuiCol_TitleBgCollapsed] = kSurface;
  c[ImGuiCol_MenuBarBg] = kSidebar;
  c[ImGuiCol_ScrollbarBg] = {0, 0, 0, 0};
  c[ImGuiCol_ScrollbarGrab] = Rgb(70, 70, 70);
  c[ImGuiCol_ScrollbarGrabHovered] = Rgb(90, 90, 90);
  c[ImGuiCol_ScrollbarGrabActive] = Rgb(110, 110, 110);
  c[ImGuiCol_CheckMark] = kAccent;
  c[ImGuiCol_SliderGrab] = kAccent;
  c[ImGuiCol_SliderGrabActive] = kAccentActive;
  c[ImGuiCol_Button] = Rgb(60, 60, 60);
  c[ImGuiCol_ButtonHovered] = Rgb(74, 74, 74);
  c[ImGuiCol_ButtonActive] = Rgb(50, 50, 50);
  c[ImGuiCol_Header] = kActive;
  c[ImGuiCol_HeaderHovered] = kHover;
  c[ImGuiCol_HeaderActive] = kActive;
  c[ImGuiCol_Separator] = kBorder;
  c[ImGuiCol_SeparatorHovered] = kAccent;
  c[ImGuiCol_SeparatorActive] = kAccent;
  c[ImGuiCol_ResizeGrip] = {0, 0, 0, 0};
  c[ImGuiCol_ResizeGripHovered] = kAccent;
  c[ImGuiCol_ResizeGripActive] = kAccent;
  c[ImGuiCol_Tab] = {0, 0, 0, 0};
  c[ImGuiCol_TabHovered] = kHover;
  c[ImGuiCol_TabSelected] = kActive;
  c[ImGuiCol_TabSelectedOverline] = kAccent;
  c[ImGuiCol_TabDimmed] = {0, 0, 0, 0};
  c[ImGuiCol_TabDimmedSelected] = kActive;
  c[ImGuiCol_TableHeaderBg] = {0, 0, 0, 0};
  c[ImGuiCol_TableBorderStrong] = kBorder;
  c[ImGuiCol_TableBorderLight] = Rgb(48, 48, 48);
  c[ImGuiCol_TableRowBg] = {0, 0, 0, 0};
  c[ImGuiCol_TableRowBgAlt] = Rgb(255, 255, 255, 0.02f);
  c[ImGuiCol_TextSelectedBg] = Rgb(33, 150, 243, 0.35f);
  c[ImGuiCol_NavCursor] = kAccent;
  c[ImGuiCol_ModalWindowDimBg] = Rgb(0, 0, 0, 0.6f);
}

} // namespace CatHub::Theme
