#define IMGUI_DEFINE_MATH_OPERATORS
#include "CatHub/HubUI.h"
#include "CatHub/Theme.h"

#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>
#include <nfd.hpp>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <iterator>

namespace CatHub {

using namespace Theme;

namespace {

std::string PickFolder(const fs::path &start) {
  NFD::UniquePath out;
  const std::string from = start.string();
  return NFD::PickFolder(out, from.empty() ? nullptr : from.c_str()) == NFD_OKAY ? std::string(out.get()) : std::string();
}

std::string PickProject() {
  NFD::UniquePath out;
  nfdfilteritem_t filter{"CatEngine Project", "catproj"};
  return NFD::OpenDialog(out, &filter, 1) == NFD_OKAY ? std::string(out.get()) : std::string();
}

bool Contains(std::string text, std::string part) {
  auto lower = [](std::string &s) { std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::tolower(c); }); };
  lower(text);
  lower(part);
  return text.find(part) != std::string::npos;
}

// "3 minutes ago"
std::string Ago(fs::file_time_type time) {
  if (time == fs::file_time_type{})
    return "-";
  using namespace std::chrono;
  const long long s = duration_cast<seconds>(fs::file_time_type::clock::now() - time).count();
  auto say = [](long long n, const char *unit) { return std::to_string(n) + " " + unit + (n == 1 ? "" : "s") + " ago"; };
  if (s < 60)
    return "Just now";
  if (s < 3600)
    return say(s / 60, "minute");
  if (s < 86400)
    return say(s / 3600, "hour");
  if (s < 86400 * 30)
    return say(s / 86400, "day");
  if (s < 86400 * 365)
    return say(s / (86400 * 30), "month");
  return say(s / (86400 * 365), "year");
}

ImU32 Col(const ImVec4 &c, float alpha = 1.0f) { return ImGui::GetColorU32({c.x, c.y, c.z, c.w * alpha}); }

float ButtonWidth(const char *label) {
  return ImGui::CalcTextSize(label, nullptr, true).x + ImGui::GetStyle().FramePadding.x * 2;
}

// Moves the cursor so that `width` ends at the right edge.
void AlignRight(float width) {
  ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, ImGui::GetContentRegionAvail().x - width));
}

bool ColoredButton(const char *label, const ImVec4 &color, const ImVec4 &hover, const ImVec4 &active, ImVec2 size = {}) {
  ImGui::PushStyleColor(ImGuiCol_Button, color);
  ImGui::PushStyleColor(ImGuiCol_ButtonHovered, hover);
  ImGui::PushStyleColor(ImGuiCol_ButtonActive, active);
  ImGui::PushStyleColor(ImGuiCol_Border, color);
  ImGui::PushStyleColor(ImGuiCol_Text, ImVec4{1, 1, 1, 1});
  const bool pressed = ImGui::Button(label, size);
  ImGui::PopStyleColor(5);
  return pressed;
}

// The blue one: a page's main action.
bool PrimaryButton(const char *label, ImVec2 size = {}) {
  return ColoredButton(label, kAccent, kAccentHover, kAccentActive, size);
}

bool DangerButton(const char *label, ImVec2 size = {}) {
  return ColoredButton(label, Rgb(150, 45, 42), Rgb(185, 58, 54), Rgb(125, 38, 35), size);
}

// A button that is only its text until hovered.
bool QuietButton(const char *label, ImVec2 size = {}) {
  ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{0, 0, 0, 0});
  ImGui::PushStyleColor(ImGuiCol_Border, ImVec4{0, 0, 0, 0});
  ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kHover);
  ImGui::PushStyleColor(ImGuiCol_ButtonActive, kActive);
  const bool pressed = ImGui::Button(label, size);
  ImGui::PopStyleColor(4);
  return pressed;
}

// A pill of colored text.
void Chip(const char *text, const ImVec4 &color) {
  const ImVec2 textSize = ImGui::CalcTextSize(text);
  const ImVec2 pos = ImGui::GetCursorScreenPos(), size{textSize.x + 16, textSize.y + 4};
  ImDrawList *draw = ImGui::GetWindowDrawList();
  draw->AddRectFilled(pos, pos + size, Col(color, 0.16f), size.y * 0.5f);
  draw->AddText(pos + ImVec2{8, 2}, Col(color), text);
  ImGui::Dummy(size);
}

void Spinner(float radius, const ImVec4 &color) {
  const ImVec2 pos = ImGui::GetCursorScreenPos(), center = pos + ImVec2{radius, radius};
  ImDrawList *draw = ImGui::GetWindowDrawList();
  const float start = (float)ImGui::GetTime() * 6.0f;
  draw->PathClear();
  for (int i = 0; i <= 24; ++i) {
    const float a = start + i / 24.0f * 4.5f;
    draw->PathLineTo(center + ImVec2{std::cos(a), std::sin(a)} * (radius - 1));
  }
  draw->PathStroke(Col(color), 0, 2.0f);
  ImGui::Dummy({radius * 2, radius * 2});
}

// A warning sign; its tooltip on hover.
void WarningSign(const char *tooltip) {
  const float size = ImGui::GetFrameHeight();
  const ImVec2 pos = ImGui::GetCursorScreenPos();
  ImGui::InvisibleButton("##Warning", {size, size});
  const ImVec2 c = pos + ImVec2{size * 0.5f, size * 0.5f};
  ImDrawList *draw = ImGui::GetWindowDrawList();
  draw->AddTriangleFilled(c + ImVec2{0, -8}, c + ImVec2{8, 6}, c + ImVec2{-8, 6}, Col(kWarn));
  draw->AddLine(c + ImVec2{0, -3}, c + ImVec2{0, 2}, Col(kSidebar), 2.0f);
  draw->AddCircleFilled(c + ImVec2{0, 4}, 1.2f, Col(kSidebar));
  if (ImGui::IsItemHovered())
    ImGui::SetTooltip("%s", tooltip);
}

// A page's title, with room on its right for buttons (`buttons` wide); leaves the cursor there.
void PageTitle(const char *title, float buttons) {
  const float y = ImGui::GetCursorPosY();
  ImGui::PushFont(Fonts.Title);
  ImGui::TextUnformatted(title);
  const float height = ImGui::GetTextLineHeight();
  ImGui::PopFont();
  ImGui::SameLine();
  ImGui::SetCursorPosY(y + (height - ImGui::GetFrameHeight()) * 0.5f);
  AlignRight(buttons);
}

void SectionTitle(const char *title) {
  ImGui::Dummy({0, 6});
  ImGui::PushFont(Fonts.Bold);
  ImGui::TextUnformatted(title);
  ImGui::PopFont();
  ImGui::Separator();
}

// A field's label, above it.
void FieldLabel(const char *label) {
  ImGui::TextDisabled("%s", label);
}

// Centered in what's left of the page.
void EmptyState(const char *title, const char *hint) {
  const ImVec2 avail = ImGui::GetContentRegionAvail();
  ImGui::SetCursorPosY(ImGui::GetCursorPosY() + std::max(0.0f, avail.y * 0.35f));
  ImGui::PushFont(Fonts.Bold);
  ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (avail.x - ImGui::CalcTextSize(title).x) * 0.5f);
  ImGui::TextUnformatted(title);
  ImGui::PopFont();
  ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (avail.x - ImGui::CalcTextSize(hint).x) * 0.5f);
  ImGui::TextDisabled("%s", hint);
}

void TableHeaders() {
  ImGui::PushStyleColor(ImGuiCol_Text, kTextDim);
  ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4{0, 0, 0, 0});
  ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImVec4{0, 0, 0, 0});
  ImGui::TableHeadersRow();
  ImGui::PopStyleColor(3);
}

// A list row: the whole row clickable (widgets drawn on it after still work). Returns whether
// it was clicked; leaves the cursor at the first cell's top.
constexpr float kRowHeight = 46;
bool RowButton() {
  const ImVec2 cell = ImGui::GetCursorScreenPos();
  ImGui::PushStyleColor(ImGuiCol_Header, kHover);
  const bool clicked = ImGui::Selectable("##Row", false, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap,
                                         {0, kRowHeight});
  ImGui::PopStyleColor();
  ImGui::SetCursorScreenPos(cell);
  return clicked;
}

// Lines up a widget `height` tall in the middle of a row's cell.
void RowCenter(float height) {
  ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (kRowHeight - height) * 0.5f);
}

// The two lines of a row's first cell: a bold title, and dim text beneath.
void RowTitle(const char *title, const std::string &below, bool dim = false) {
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {8, 2});
  ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 3);
  ImGui::PushFont(Fonts.Bold);
  if (dim)
    ImGui::TextDisabled("%s", title);
  else
    ImGui::TextUnformatted(title);
  ImGui::PopFont();
  ImGui::TextDisabled("%s", below.c_str());
  ImGui::PopStyleVar();
}

bool MoreButton() {
  RowCenter(ImGui::GetFrameHeight());
  return QuietButton("...", {ImGui::GetFrameHeight() + 8, 0});
}

enum class Icon { Projects, Installs };

void DrawIcon(ImDrawList *draw, Icon icon, ImVec2 c, ImU32 color) {
  if (icon == Icon::Projects) {
    for (int y = 0; y < 2; ++y)
      for (int x = 0; x < 2; ++x) {
        const ImVec2 min = c + ImVec2{-7.0f + x * 8, -7.0f + y * 8};
        draw->AddRectFilled(min, min + ImVec2{6, 6}, color, 1.5f);
      }
  } else {
    draw->AddLine(c + ImVec2{0, -8}, c + ImVec2{0, 1}, color, 2.0f);
    draw->AddTriangleFilled(c + ImVec2{-5, -1}, c + ImVec2{5, -1}, c + ImVec2{0, 4}, color);
    draw->AddLine(c + ImVec2{-7, 7}, c + ImVec2{7, 7}, color, 2.0f);
  }
}

bool NavItem(const char *label, Icon icon, bool selected) {
  const ImVec2 pos = ImGui::GetCursorScreenPos(), size{ImGui::GetContentRegionAvail().x, 38};
  ImGui::PushID(label);
  const bool clicked = ImGui::InvisibleButton("##Nav", size);
  const bool hovered = ImGui::IsItemHovered();
  ImGui::PopID();
  ImDrawList *draw = ImGui::GetWindowDrawList();
  if (selected || hovered)
    draw->AddRectFilled(pos, pos + size, Col(selected ? kActive : kHover), 6.0f);
  if (selected)
    draw->AddRectFilled(pos + ImVec2{0, 9}, pos + ImVec2{3, size.y - 9}, Col(kAccent), 2.0f);
  const ImU32 color = Col(selected ? kText : kTextDim);
  DrawIcon(draw, icon, pos + ImVec2{24, size.y * 0.5f}, color);
  ImFont *font = selected ? Fonts.Bold : Fonts.Regular;
  draw->AddText(font, font->FontSize, pos + ImVec2{44, (size.y - font->FontSize) * 0.5f}, color, label);
  return clicked;
}

// A cat's head, for the logo.
void DrawLogo(ImDrawList *draw, ImVec2 c) {
  const ImU32 color = Col(kAccent);
  draw->AddTriangleFilled(c + ImVec2{-11, -3}, c + ImVec2{-9, -14}, c + ImVec2{-2, -8}, color);
  draw->AddTriangleFilled(c + ImVec2{11, -3}, c + ImVec2{9, -14}, c + ImVec2{2, -8}, color);
  draw->AddCircleFilled(c + ImVec2{0, 1}, 10.5f, color);
  draw->AddCircleFilled(c + ImVec2{-4, 0}, 1.6f, Col(kSidebar));
  draw->AddCircleFilled(c + ImVec2{4, 0}, 1.6f, Col(kSidebar));
}

// ---- Project templates ----

struct ProjectTemplate {
  const char *Id; // CatEditor --new-project ... --template <Id>
  const char *Name, *Summary, *Details;
};
constexpr ProjectTemplate kTemplates[] = {
    {"2d", "2D", "A 2D world",
     "Sprites and 2D physics: the 2D sample scene, with a player on the ground and an enemy."},
    {"3d", "3D", "A 3D world",
     "A lit 3D scene with physics: a camera and a light over the ground, and a cube and a sphere that fall "
     "onto it when you press Play."},
    {"vr", "VR Ready", "A 3D world for headsets",
     "The 3D scene on the Vulkan renderer, with the OpenXR package: it's downloaded as the project first "
     "opens, and its XR Rig takes the camera's place. Needs an OpenXR runtime (SteamVR, Monado, WiVRn...); "
     "without a headset, the rig's simulator stands in."},
};

void DrawTemplateIcon(ImDrawList *draw, int index, ImVec2 c, ImU32 color, ImU32 back) {
  if (index == 0) { // a sprite and a ball
    draw->AddRectFilled(c + ImVec2{-12, -1}, c + ImVec2{1, 11}, color, 2.0f);
    draw->AddCircleFilled(c + ImVec2{6, -5}, 6.5f, color);
  } else if (index == 1) { // a cube
    const ImVec2 top = c + ImVec2{0, -12}, ur = c + ImVec2{11, -6}, lr = c + ImVec2{11, 6}, bottom = c + ImVec2{0, 12},
                 ll = c + ImVec2{-11, 6}, ul = c + ImVec2{-11, -6}, mid = c;
    draw->AddQuadFilled(ul, top, ur, mid, color);
    draw->AddQuadFilled(ul, mid, bottom, ll, (color & 0x00FFFFFF) | 0xB0000000);
    draw->AddQuadFilled(mid, ur, lr, bottom, (color & 0x00FFFFFF) | 0x70000000);
  } else { // a headset
    draw->AddRectFilled(c + ImVec2{-14, -8}, c + ImVec2{14, 8}, color, 6.0f);
    draw->AddCircleFilled(c + ImVec2{-6.5f, 0}, 3.8f, back);
    draw->AddCircleFilled(c + ImVec2{6.5f, 0}, 3.8f, back);
    draw->AddTriangleFilled(c + ImVec2{-3.5f, 8.5f}, c + ImVec2{3.5f, 8.5f}, c + ImVec2{0, 3.5f}, back);
  }
}

// A template to pick: its icon, name and what it is.
bool TemplateCard(int index, bool selected, bool enabled) {
  const ProjectTemplate &t = kTemplates[index];
  const ImVec2 pos = ImGui::GetCursorScreenPos(), size{ImGui::GetContentRegionAvail().x, 64};
  ImGui::PushID(index);
  const bool clicked = ImGui::InvisibleButton("##Template", size) && enabled;
  const bool hovered = ImGui::IsItemHovered();
  ImGui::PopID();
  ImDrawList *draw = ImGui::GetWindowDrawList();
  draw->AddRectFilled(pos, pos + size, Col(selected ? kActive : hovered && enabled ? kHover : kSurface), 6.0f);
  if (selected)
    draw->AddRect(pos, pos + size, Col(kAccent), 6.0f, 0, 2.0f);
  const float alpha = enabled ? 1.0f : 0.4f;
  const ImVec2 box = pos + ImVec2{10, 10};
  draw->AddRectFilled(box, box + ImVec2{44, 44}, Col(kSidebar), 6.0f);
  DrawTemplateIcon(draw, index, box + ImVec2{22, 22}, Col(selected ? kAccent : kTextDim, alpha), Col(kSidebar));
  draw->AddText(Fonts.Bold, Fonts.Bold->FontSize, pos + ImVec2{66, 13}, Col(kText, alpha), t.Name);
  draw->AddText(Fonts.Regular, Fonts.Regular->FontSize, pos + ImVec2{66, 35}, Col(kTextDim, alpha), t.Summary);
  return clicked;
}

} // namespace

void HubUI::Error(const std::string &message) {
  m_Error = message;
  m_ShowError = true; // (opened by Draw: the popup belongs to the main window's ID stack)
}

void HubUI::Draw() {
  m_Hub.Update();
  const ImGuiViewport *viewport = ImGui::GetMainViewport();
  ImGui::SetNextWindowPos(viewport->WorkPos);
  ImGui::SetNextWindowSize(viewport->WorkSize);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0);
  ImGui::Begin("CatHub", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                   ImGuiWindowFlags_NoBringToFrontOnFocus);
  ImGui::PopStyleVar(2);

  // ---- The sidebar ----
  ImGui::PushStyleColor(ImGuiCol_ChildBg, kSidebar);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {12, 18});
  ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 0);
  ImGui::BeginChild("##Sidebar", {220, 0}, ImGuiChildFlags_AlwaysUseWindowPadding);
  ImGui::PopStyleVar(2);
  ImGui::PopStyleColor();
  DrawSidebar();
  ImGui::EndChild();
  ImGui::SameLine(0, 0);

  // ---- The page ----
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {28, 22});
  ImGui::BeginChild("##Main", {0, 0}, ImGuiChildFlags_AlwaysUseWindowPadding);
  ImGui::PopStyleVar();
  const bool showLog = m_Hub.Busy() || !m_Hub.GetLog().empty();
  const float logHeight = showLog ? std::max(150.0f, ImGui::GetContentRegionAvail().y * 0.3f) : 0.0f;
  ImGui::BeginChild("##Page", {0, showLog ? -(logHeight + ImGui::GetStyle().ItemSpacing.y) : 0});
  if (m_Page == 0)
    DrawProjects();
  else
    DrawEngines();
  ImGui::EndChild();
  if (showLog)
    DrawLog();
  ImGui::EndChild();

  if (m_ShowError) {
    m_ShowError = false;
    ImGui::OpenPopup("CatHub##Error");
  }
  if (ImGui::BeginPopupModal("CatHub##Error", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
    ImGui::PushTextWrapPos(480);
    ImGui::TextUnformatted(m_Error.c_str());
    ImGui::PopTextWrapPos();
    ImGui::Spacing();
    AlignRight(100);
    if (PrimaryButton("OK", {100, 0}))
      ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
  }
  ImGui::End();
}

void HubUI::DrawSidebar() {
  ImDrawList *draw = ImGui::GetWindowDrawList();
  const ImVec2 top = ImGui::GetCursorScreenPos();
  DrawLogo(draw, top + ImVec2{20, 14});
  ImGui::SetCursorScreenPos(top + ImVec2{42, 14 - Fonts.Title->FontSize * 0.5f});
  ImGui::PushFont(Fonts.Title);
  ImGui::TextUnformatted("CatHub");
  ImGui::PopFont();
  ImGui::Dummy({0, 14});

  if (NavItem("Projects", Icon::Projects, m_Page == 0))
    m_Page = 0;
  if (NavItem("Installs", Icon::Installs, m_Page == 1))
    m_Page = 1;

  // What's going on, at the bottom.
  if (m_Hub.Busy()) {
    const float lines = ImGui::GetTextLineHeightWithSpacing() * 2 + 8;
    ImGui::SetCursorPosY(std::max(ImGui::GetCursorPosY(), ImGui::GetWindowHeight() - lines - 18));
    ImGui::Separator();
    Spinner(7, kAccent);
    ImGui::SameLine();
    ImGui::PushTextWrapPos(0);
    ImGui::TextDisabled("%s...", m_Hub.BusyWith().c_str());
    ImGui::PopTextWrapPos();
  }
}

// ---- Projects ----------------------------------------------------------------------------------

void HubUI::DrawProjects() {
  const float spacing = ImGui::GetStyle().ItemSpacing.x;
  PageTitle("Projects", ButtonWidth("Add") + ButtonWidth("New project") + spacing);
  if (ImGui::Button("Add")) {
    std::string error;
    if (const std::string file = PickProject(); !file.empty() && !m_Hub.AddProject(file, error))
      Error(error);
  }
  if (ImGui::IsItemHovered())
    ImGui::SetTooltip("Add a project you have (its .catproj)");
  ImGui::SameLine();
  if (PrimaryButton("New project")) {
    m_OpenNewProject = true;
    if (m_NewParent.empty())
      m_NewParent = HomeDirectory().string();
    if (!m_Hub.FindEngine(m_NewEngine)) {
      m_NewEngine.clear();
      for (auto it = m_Hub.Engines.rbegin(); it != m_Hub.Engines.rend(); ++it)
        if (it->Built()) {
          m_NewEngine = it->Name;
          break;
        }
    }
  }
  ImGui::Dummy({0, 4});

  // The search, on the right; how many on the left.
  ImGui::AlignTextToFramePadding();
  ImGui::TextDisabled("%zu project%s", m_Hub.Projects.size(), m_Hub.Projects.size() == 1 ? "" : "s");
  ImGui::SameLine();
  const float searchWidth = 280, refreshWidth = ButtonWidth("Refresh");
  AlignRight(searchWidth + spacing + refreshWidth);
  if (QuietButton("Refresh"))
    m_Hub.RefreshProjects();
  if (ImGui::IsItemHovered())
    ImGui::SetTooltip("Read their names and versions again");
  ImGui::SameLine();
  ImGui::SetNextItemWidth(searchWidth);
  ImGui::InputTextWithHint("##Search", "Search", &m_Search);
  ImGui::Spacing();

  if (m_Hub.Projects.empty()) {
    EmptyState("No projects yet", "Make one with New project, or Add one you have.");
    DrawNewProject();
    return;
  }

  const ProjectEntry *open = nullptr;
  fs::path remove;
  if (ImGui::BeginTable("##Projects", 4, ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_ScrollY)) {
    ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn("Modified", ImGuiTableColumnFlags_WidthFixed, 140);
    ImGui::TableSetupColumn("Engine", ImGuiTableColumnFlags_WidthFixed, 240);
    ImGui::TableSetupColumn("##More", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFrameHeight() + 8);
    ImGui::TableSetupScrollFreeze(0, 1);
    TableHeaders();
    for (ProjectEntry &project : m_Hub.Projects) {
      if (!m_Search.empty() && !Contains(project.Name, m_Search) && !Contains(project.File.string(), m_Search))
        continue;
      ImGui::PushID(project.File.string().c_str());
      ImGui::TableNextRow();
      const Engine *engine = m_Hub.EngineFor(project);
      const bool canOpen = !project.Missing && engine;

      ImGui::TableNextColumn();
      if (RowButton() && canOpen)
        open = &project;
      if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal) && !canOpen)
        ImGui::SetTooltip(project.Missing ? "It isn't there any more" : "No engine to open it with: install one");
      RowTitle(project.Name.c_str(), project.File.parent_path().string() + (project.Missing ? "  (not found)" : ""),
               project.Missing);

      ImGui::TableNextColumn();
      RowCenter(ImGui::GetTextLineHeight());
      ImGui::TextDisabled("%s", Ago(project.Modified).c_str());

      ImGui::TableNextColumn();
      RowCenter(ImGui::GetFrameHeight());
      const bool mismatch = engine && !project.EngineVersion.empty() && engine->Features.Version != project.EngineVersion;
      const std::string preview = project.Engine.empty() ? (engine ? engine->Name + " (auto)" : "No engine") : project.Engine;
      ImGui::SetNextItemWidth(mismatch ? -(ImGui::GetFrameHeight() + 4) : -1);
      ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_FrameBg));
      const bool comboOpen = ImGui::BeginCombo("##Engine", preview.c_str());
      ImGui::PopStyleColor();
      if (comboOpen) {
        if (ImGui::Selectable("Automatic", project.Engine.empty()))
          project.Engine.clear(), m_Hub.Save();
        if (ImGui::IsItemHovered())
          ImGui::SetTooltip("The engine of the version it was saved with, else the newest");
        for (const Engine &e : m_Hub.Engines)
          if (ImGui::Selectable(e.Name.c_str(), project.Engine == e.Name))
            project.Engine = e.Name, m_Hub.Save();
        ImGui::EndCombo();
      }
      if (mismatch) {
        ImGui::SameLine(0, 4);
        const std::string tip = "Saved with " + project.EngineVersion + ": opening it with " + engine->Name + " (" +
                                (engine->Features.Version.empty() ? "an unknown version" : engine->Features.Version) +
                                ") may change it for good";
        WarningSign(tip.c_str());
      }

      ImGui::TableNextColumn();
      if (MoreButton())
        ImGui::OpenPopup("##More");
      if (ImGui::BeginPopup("##More")) {
        if (ImGui::MenuItem("Open", nullptr, false, canOpen))
          open = &project;
        if (ImGui::MenuItem("Copy path"))
          ImGui::SetClipboardText(project.File.parent_path().string().c_str());
        ImGui::Separator();
        if (ImGui::MenuItem("Remove from list"))
          remove = project.File;
        if (ImGui::IsItemHovered())
          ImGui::SetTooltip("Its files stay");
        ImGui::EndPopup();
      }
      ImGui::PopID();
    }
    ImGui::EndTable();
  }
  if (open) {
    std::string error;
    if (!m_Hub.OpenProject(*open, error))
      Error("Couldn't open " + open->Name + ": " + error);
  }
  if (!remove.empty())
    m_Hub.RemoveProject(remove);
  DrawNewProject();
}

void HubUI::DrawNewProject() {
  if (m_OpenNewProject) {
    m_OpenNewProject = false;
    ImGui::OpenPopup("New project");
  }
  if (!ImGui::BeginPopupModal("New project", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    return;
  const Engine *engine = m_Hub.FindEngine(m_NewEngine);
  // Engines older than templates make their own default (a 2D project).
  const bool templates = !engine || engine->Features.Has("Editor.ProjectTemplates");

  // ---- The templates, on the left ----
  ImGui::BeginGroup();
  ImGui::TextDisabled("Template");
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {8, 6});
  ImGui::BeginChild("##Templates", {300, 3 * 70.0f});
  for (int i = 0; i < (int)std::size(kTemplates); ++i)
    if (TemplateCard(i, templates && m_NewTemplate == i, templates))
      m_NewTemplate = i;
  ImGui::EndChild();
  ImGui::PopStyleVar();
  ImGui::EndGroup();
  ImGui::SameLine(0, 20);

  // ---- What it is, and where it goes, on the right ----
  const float width = 400;
  ImGui::BeginGroup();
  const ProjectTemplate &chosen = kTemplates[templates ? m_NewTemplate : 0];
  ImGui::PushFont(Fonts.Title);
  ImGui::TextUnformatted(templates ? chosen.Name : "Default");
  ImGui::PopFont();
  ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + width);
  if (templates)
    ImGui::TextDisabled("%s", chosen.Details);
  else
    ImGui::TextColored(kWarn, "%s has no templates: it makes its own default project (2D). Pick a newer engine for 3D or VR.",
                       engine->Name.c_str());
  ImGui::PopTextWrapPos();
  ImGui::Dummy({0, 6});

  FieldLabel("Project name");
  ImGui::SetNextItemWidth(width);
  ImGui::InputText("##Name", &m_NewName);
  FieldLabel("Location");
  ImGui::SetNextItemWidth(width - 90 - ImGui::GetStyle().ItemSpacing.x);
  ImGui::InputText("##Location", &m_NewParent);
  ImGui::SameLine();
  if (ImGui::Button("Browse...", {90, 0}))
    if (const std::string picked = PickFolder(m_NewParent); !picked.empty())
      m_NewParent = picked;
  FieldLabel("Engine");
  ImGui::SetNextItemWidth(width);
  if (ImGui::BeginCombo("##Engine", m_NewEngine.empty() ? "Pick one" : m_NewEngine.c_str())) {
    for (const Engine &e : m_Hub.Engines) {
      ImGui::BeginDisabled(!e.Built());
      if (ImGui::Selectable(e.Name.c_str(), m_NewEngine == e.Name))
        m_NewEngine = e.Name;
      ImGui::EndDisabled();
    }
    ImGui::EndCombo();
  }
  ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + width);
  ImGui::TextDisabled("It's made in %s", (fs::path(m_NewParent) / m_NewName).string().c_str());
  ImGui::PopTextWrapPos();
  ImGui::EndGroup();

  ImGui::Dummy({0, 8});
  AlignRight(100 * 2 + ImGui::GetStyle().ItemSpacing.x);
  if (ImGui::Button("Cancel", {100, 0}))
    ImGui::CloseCurrentPopup();
  ImGui::SameLine();
  ImGui::BeginDisabled(m_NewName.empty() || m_NewEngine.empty());
  if (PrimaryButton("Create", {100, 0})) {
    std::string error;
    if (!m_Hub.CreateProject(m_NewParent, m_NewName, m_NewEngine, templates ? chosen.Id : "", error))
      Error("Couldn't make it: " + error);
    ImGui::CloseCurrentPopup();
  }
  ImGui::EndDisabled();
  ImGui::EndPopup();
}

// ---- Installs ----------------------------------------------------------------------------------

void HubUI::DrawEngines() {
  if (!m_ReleasesAsked) {
    m_ReleasesAsked = true;
    m_Hub.FetchReleases();
  }
  if (Engine *engine = m_Hub.FindEngine(m_SelectedEngine))
    DrawEngine(*engine);
  else
    DrawEngineList();
  DrawReleasePicker();
  DrawInstall();
  DrawAddLocal();
}

void HubUI::DrawEngineList() {
  const float spacing = ImGui::GetStyle().ItemSpacing.x;
  PageTitle("Installs", ButtonWidth("Add local") + ButtonWidth("Install Engine") + spacing);
  ImGui::BeginDisabled(m_Hub.Busy());
  if (ImGui::Button("Add local")) {
    m_OpenAddLocal = true;
    m_LocalRoot.clear();
    m_LocalLabel = "local";
  }
  if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
    ImGui::SetTooltip("A CatEngine checkout you build yourself");
  ImGui::SameLine();
  if (PrimaryButton("Install Engine"))
    m_OpenReleases = true;
  ImGui::EndDisabled();
  ImGui::Dummy({0, 4});

  if (m_Hub.Engines.empty()) {
    if (m_Hub.Busy()) {
      ImGui::Spacing();
      Spinner(8, kAccent);
      ImGui::SameLine();
      ImGui::TextDisabled("Installing...");
    } else
      EmptyState("No engines installed", "Install one with Install Engine, or add one you build yourself.");
    return;
  }

  std::string manage, rebuild, remove;
  if (ImGui::BeginTable("##Engines", 4, ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_ScrollY)) {
    ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn("Build platforms", ImGuiTableColumnFlags_WidthFixed, 220);
    ImGui::TableSetupColumn("Status", ImGuiTableColumnFlags_WidthFixed, 110);
    ImGui::TableSetupColumn("##More", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFrameHeight() + 8);
    ImGui::TableSetupScrollFreeze(0, 1);
    TableHeaders();
    for (const Engine &e : m_Hub.Engines) {
      ImGui::PushID(e.Name.c_str());
      ImGui::TableNextRow();
      ImGui::TableNextColumn();
      if (RowButton())
        manage = e.Name;
      std::string below = "CatEngine " + (e.Features.Version.empty() ? std::string("(version unknown)") : e.Features.Version);
      below += e.Ref.empty() ? "  ·  local" : "  ·  from " + e.Ref;
      below += "  ·  " + e.Root.string();
      RowTitle(e.Name.c_str(), below);

      ImGui::TableNextColumn();
      RowCenter(ImGui::GetTextLineHeight());
      std::string platforms;
      for (const BuildPlatform &p : e.BuildPlatforms)
        platforms += (platforms.empty() ? "" : ", ") + p.Name;
      ImGui::TextDisabled("%s", platforms.empty() ? "None" : platforms.c_str());

      ImGui::TableNextColumn();
      RowCenter(ImGui::GetTextLineHeight() + 4);
      if (!e.Built())
        Chip("Not built", kWarn);
      else if (!e.Installed)
        Chip("Local", kAccent);
      else
        Chip("Ready", kGood);

      ImGui::TableNextColumn();
      if (MoreButton())
        ImGui::OpenPopup("##More");
      if (ImGui::BeginPopup("##More")) {
        if (ImGui::MenuItem("Manage"))
          manage = e.Name;
        if (ImGui::MenuItem("Build again", nullptr, false, !m_Hub.Busy()))
          rebuild = e.Name;
        if (ImGui::MenuItem("Copy path"))
          ImGui::SetClipboardText(e.Root.string().c_str());
        ImGui::Separator();
        ImGui::PushStyleColor(ImGuiCol_Text, kBad);
        if (ImGui::MenuItem(e.Installed ? "Uninstall" : "Remove from list", nullptr, false, !m_Hub.Busy()))
          remove = e.Name;
        ImGui::PopStyleColor();
        if (ImGui::IsItemHovered())
          ImGui::SetTooltip(e.Installed ? "Deletes its folder" : "Takes it off the list (its folder stays)");
        ImGui::EndPopup();
      }
      ImGui::PopID();
    }
    ImGui::EndTable();
  }
  if (!manage.empty())
    m_SelectedEngine = manage;
  if (!rebuild.empty())
    m_Hub.RebuildEngine(rebuild);
  if (!remove.empty()) {
    std::string error;
    if (!m_Hub.RemoveEngine(remove, error))
      Error(error);
  }
}

void HubUI::DrawReleasePicker() {
  if (m_OpenReleases) {
    m_OpenReleases = false;
    ImGui::OpenPopup("Install Engine");
  }
  ImGui::SetNextWindowSize({560, 460}, ImGuiCond_Appearing);
  bool keep = true;
  if (!ImGui::BeginPopupModal("Install Engine", &keep))
    return;
  if (ImGui::BeginTabBar("##Kinds")) {
    if (ImGui::BeginTabItem("Releases")) {
      ImGui::AlignTextToFramePadding();
      ImGui::TextDisabled("From %s", m_Hub.EngineRepository.c_str());
      ImGui::SameLine();
      AlignRight(ButtonWidth("Refresh"));
      ImGui::BeginDisabled(m_Hub.FetchingReleases());
      if (QuietButton("Refresh"))
        m_Hub.FetchReleases();
      ImGui::EndDisabled();

      const std::vector<std::string> releases = m_Hub.GetReleases();
      if (m_Hub.FetchingReleases()) {
        Spinner(7, kAccent);
        ImGui::SameLine();
        ImGui::TextDisabled("Asking for releases...");
      } else if (const std::string error = m_Hub.ReleasesError(); !error.empty()) {
        ImGui::PushTextWrapPos(0);
        ImGui::TextColored(kBad, "%s", error.c_str());
        ImGui::PopTextWrapPos();
      } else if (releases.empty())
        ImGui::TextDisabled("No releases yet: try a branch.");

      if (!releases.empty() && ImGui::BeginTable("##Releases", 2, ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_ScrollY,
                                                 {0, -ImGui::GetFrameHeightWithSpacing()})) {
        ImGui::TableSetupColumn("Version", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("##Install", ImGuiTableColumnFlags_WidthFixed, 90);
        for (size_t i = 0; i < releases.size(); ++i) {
          const std::string &tag = releases[i];
          ImGui::PushID(tag.c_str());
          ImGui::TableNextRow(0, 40);
          ImGui::TableNextColumn();
          ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (40 - 12 - ImGui::GetTextLineHeight()) * 0.5f);
          ImGui::PushFont(Fonts.Bold);
          ImGui::TextUnformatted(tag.c_str());
          ImGui::PopFont();
          if (i == 0) {
            ImGui::SameLine();
            Chip("Latest", kGood);
          }
          ImGui::TableNextColumn();
          ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (40 - 12 - ImGui::GetFrameHeight()) * 0.5f);
          ImGui::BeginDisabled(m_Hub.Busy());
          if (PrimaryButton("Install", {-1, 0})) {
            OpenInstall(tag, false);
            ImGui::CloseCurrentPopup();
          }
          ImGui::EndDisabled();
          ImGui::PopID();
        }
        ImGui::EndTable();
      }
      ImGui::EndTabItem();
    }
    if (ImGui::BeginTabItem("Branch")) {
      ImGui::PushTextWrapPos(0);
      ImGui::TextDisabled("A branch is the engine in development: newer than the releases, and it may not work.");
      ImGui::PopTextWrapPos();
      ImGui::Spacing();
      FieldLabel("Branch");
      ImGui::SetNextItemWidth(-(100 + ImGui::GetStyle().ItemSpacing.x));
      ImGui::InputText("##Branch", &m_Branch);
      ImGui::SameLine();
      ImGui::BeginDisabled(m_Hub.Busy() || m_Branch.empty());
      if (PrimaryButton("Install", {100, 0})) {
        OpenInstall(m_Branch, true);
        ImGui::CloseCurrentPopup();
      }
      ImGui::EndDisabled();
      ImGui::EndTabItem();
    }
    ImGui::EndTabBar();
  }
  ImGui::EndPopup();
}

void HubUI::OpenInstall(const std::string &ref, bool) {
  m_InstallRef = ref;
  m_InstallLabel.clear();
  m_InstallPicks.clear();
  // (This computer's own platform ticked: the one Build And Run needs.)
#if defined(_WIN32)
  const char *host = "Windows";
#elif defined(__APPLE__)
  const char *host = "macOS";
#else
  const char *host = "Linux";
#endif
  for (const BuildPlatform &p : m_Hub.GetBuildPlatformCatalogue())
    m_InstallPicks.push_back({p, p.Name == host});
  m_CustomName.clear();
  m_CustomURL.clear();
  m_CustomRef = "main";
  m_OpenInstall = true;
}

void HubUI::DrawInstall() {
  if (m_OpenInstall) {
    m_OpenInstall = false;
    ImGui::OpenPopup("Install CatEngine");
  }
  ImGui::SetNextWindowSize({600, 0}, ImGuiCond_Appearing);
  if (!ImGui::BeginPopupModal("Install CatEngine", nullptr))
    return;
  ImGui::PushFont(Fonts.Title);
  ImGui::Text("CatEngine %s", m_InstallRef.c_str());
  ImGui::PopFont();
  ImGui::Spacing();

  FieldLabel("Label (optional)");
  ImGui::SetNextItemWidth(260);
  ImGui::InputTextWithHint("##Label", "quest, testing...", &m_InstallLabel);
  ImGui::SameLine();
  ImGui::AlignTextToFramePadding();
  ImGui::TextDisabled("(?)");
  if (ImGui::IsItemHovered())
    ImGui::SetTooltip("Installs of one version are told apart by a label: <version>-<label>.\n"
                      "Lowercase letters, digits, dots and dashes.");
  const std::string name = InstallName(VersionFromRef(m_InstallRef), m_InstallLabel);
  const bool free = m_Hub.NameFree(name);
  ImGui::AlignTextToFramePadding();
  ImGui::TextDisabled("Installs as");
  ImGui::SameLine();
  Chip(name.c_str(), free ? kGood : kBad);
  if (!free) {
    ImGui::SameLine();
    ImGui::TextColored(kBad, "taken: give it a label");
  }
  ImGui::TextDisabled("in %s", (EnginesDirectory() / name).string().c_str());

  SectionTitle("Build platforms");
  ImGui::PushTextWrapPos(0);
  ImGui::TextDisabled("Grabbed and built with the engine. Those flagged Visible show in the editor's Build panel "
                      "(changeable later, on the engine's page).");
  ImGui::PopTextWrapPos();
  if (ImGui::BeginTable("##Picks", 3, ImGuiTableFlags_BordersInnerH)) {
    ImGui::TableSetupColumn("Install", ImGuiTableColumnFlags_WidthFixed, 56);
    ImGui::TableSetupColumn("Visible", ImGuiTableColumnFlags_WidthFixed, 56);
    ImGui::TableSetupColumn("Platform", ImGuiTableColumnFlags_WidthStretch);
    TableHeaders();
    for (Pick &pick : m_InstallPicks) {
      ImGui::PushID(pick.Platform.Name.c_str());
      ImGui::TableNextRow();
      ImGui::TableNextColumn();
      ImGui::Checkbox("##Install", &pick.Install);
      ImGui::TableNextColumn();
      ImGui::BeginDisabled(!pick.Install);
      ImGui::Checkbox("##Visible", &pick.Platform.Visible);
      ImGui::EndDisabled();
      ImGui::TableNextColumn();
      ImGui::AlignTextToFramePadding();
      ImGui::PushFont(Fonts.Bold);
      ImGui::TextUnformatted(pick.Platform.Name.c_str());
      ImGui::PopFont();
      if (!pick.Platform.Description.empty()) {
        ImGui::SameLine();
        ImGui::TextDisabled("%s", pick.Platform.Description.c_str());
      }
      if (ImGui::IsItemHovered())
        ImGui::SetTooltip("%s @ %s\n(the engine's Features.yaml may give another ref: it wins)",
                          pick.Platform.Repository.c_str(), pick.Platform.Ref.c_str());
      ImGui::PopID();
    }
    ImGui::EndTable();
  }
  if (ImGui::TreeNode("Another, from a Git repository")) {
    ImGui::InputTextWithHint("Name", "as its manifest names it", &m_CustomName);
    ImGui::InputTextWithHint("Repository", "https://...", &m_CustomURL);
    ImGui::InputTextWithHint("Ref", "a branch, tag or commit", &m_CustomRef);
    ImGui::BeginDisabled(m_CustomName.empty() || m_CustomURL.empty());
    if (ImGui::Button("Add to the list")) {
      BuildPlatform custom;
      custom.Name = m_CustomName;
      custom.Repository = m_CustomURL;
      custom.Ref = m_CustomRef;
      std::erase_if(m_InstallPicks, [&](const Pick &p) { return p.Platform.Name == custom.Name; });
      m_InstallPicks.push_back({custom, true});
      m_CustomName.clear();
      m_CustomURL.clear();
    }
    ImGui::EndDisabled();
    ImGui::TreePop();
  }

  ImGui::Dummy({0, 8});
  AlignRight(110 * 2 + ImGui::GetStyle().ItemSpacing.x);
  if (ImGui::Button("Cancel", {110, 0}))
    ImGui::CloseCurrentPopup();
  ImGui::SameLine();
  ImGui::BeginDisabled(!free || m_Hub.Busy());
  if (PrimaryButton("Install", {110, 0})) {
    std::vector<BuildPlatform> platforms;
    for (const Pick &pick : m_InstallPicks)
      if (pick.Install)
        platforms.push_back(pick.Platform);
    std::string error;
    if (m_Hub.InstallEngine(m_InstallRef, m_InstallLabel, platforms, error))
      m_SelectedEngine = name;
    else
      Error(error);
    ImGui::CloseCurrentPopup();
  }
  ImGui::EndDisabled();
  ImGui::EndPopup();
}

void HubUI::DrawAddLocal() {
  if (m_OpenAddLocal) {
    m_OpenAddLocal = false;
    ImGui::OpenPopup("Add a local engine");
  }
  if (!ImGui::BeginPopupModal("Add a local engine", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    return;
  const float width = 440;
  FieldLabel("CatEngine checkout");
  ImGui::SetNextItemWidth(width - 90 - ImGui::GetStyle().ItemSpacing.x);
  ImGui::InputTextWithHint("##Root", "a folder", &m_LocalRoot);
  ImGui::SameLine();
  if (ImGui::Button("Browse...", {90, 0}))
    if (const std::string picked = PickFolder(m_LocalRoot.empty() ? HomeDirectory() : fs::path(m_LocalRoot)); !picked.empty())
      m_LocalRoot = picked;
  FieldLabel("Label");
  ImGui::SetNextItemWidth(width);
  ImGui::InputText("##Label", &m_LocalLabel);
  const EngineFeatures features = m_LocalRoot.empty() ? EngineFeatures{} : ReadFeatures(m_LocalRoot);
  const std::string name =
      InstallName(features.Version.empty() ? fs::path(m_LocalRoot).filename().string() : features.Version,
                  m_LocalLabel.empty() ? "local" : m_LocalLabel);
  if (!m_LocalRoot.empty()) {
    const bool taken = m_Hub.FindEngine(name) != nullptr;
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("Listed as");
    ImGui::SameLine();
    Chip(name.c_str(), taken ? kBad : kGood);
    if (taken) {
      ImGui::SameLine();
      ImGui::TextColored(kBad, "taken: another label");
    }
  }
  ImGui::Dummy({0, 8});
  AlignRight(100 * 2 + ImGui::GetStyle().ItemSpacing.x);
  if (ImGui::Button("Cancel", {100, 0}))
    ImGui::CloseCurrentPopup();
  ImGui::SameLine();
  ImGui::BeginDisabled(m_LocalRoot.empty());
  if (PrimaryButton("Add", {100, 0})) {
    std::string error;
    if (m_Hub.AddLocalEngine(m_LocalRoot, m_LocalLabel, error))
      m_SelectedEngine = name;
    else
      Error("Couldn't add it: " + error);
    ImGui::CloseCurrentPopup();
  }
  ImGui::EndDisabled();
  ImGui::EndPopup();
}

void HubUI::DrawEngine(Engine &engine) {
  const EngineFeatures &f = engine.Features;
  if (QuietButton("<  Installs")) {
    m_SelectedEngine.clear();
    return;
  }

  const float spacing = ImGui::GetStyle().ItemSpacing.x;
  const char *removeLabel = engine.Installed ? "Uninstall" : "Remove from list";
  PageTitle(engine.Name.c_str(), ButtonWidth("Build again") + ButtonWidth(removeLabel) + spacing);
  ImGui::BeginDisabled(m_Hub.Busy());
  if (ImGui::Button("Build again"))
    m_Hub.RebuildEngine(engine.Name);
  if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
    ImGui::SetTooltip("The engine, then its build platforms");
  ImGui::SameLine();
  if (DangerButton(removeLabel)) {
    std::string error;
    const std::string name = engine.Name;
    if (!m_Hub.RemoveEngine(name, error))
      Error(error);
    else
      m_SelectedEngine.clear();
    ImGui::EndDisabled();
    return;
  }
  if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
    ImGui::SetTooltip(engine.Installed ? "Deletes its folder" : "Takes it off the list (its folder stays)");
  ImGui::EndDisabled();

  // What it is.
  if (engine.Built())
    Chip("Built", kGood);
  else
    Chip("Not built: build it before opening projects with it", kWarn);
  ImGui::SameLine();
  Chip(("CatEngine " + (f.Version.empty() ? std::string("(version unknown)") : f.Version)).c_str(), kAccent);
  ImGui::SameLine();
  Chip(engine.Ref.empty() ? "Local" : ("From " + engine.Ref).c_str(), kTextDim);
  ImGui::TextDisabled("%s", engine.Root.string().c_str());

  DrawEngineBuildPlatforms(engine);

  SectionTitle("Features");
  if (!f.Loaded) {
    ImGui::TextColored(kWarn, "%s", f.Error.c_str());
    return;
  }
  size_t count = 0;
  for (const FeatureGroup &g : f.Groups)
    count += g.Features.size();
  ImGui::TextDisabled("Script API %d  ·  Build platform API %d  ·  %zu features (everything listed works)", f.ScriptAPI,
                      f.BuildPlatformAPI, count);
  for (const FeatureGroup &group : f.Groups) {
    if (!ImGui::CollapsingHeader((group.Name + " (" + std::to_string(group.Features.size()) + ")").c_str(),
                                 ImGuiTreeNodeFlags_DefaultOpen))
      continue;
    if (ImGui::BeginTable(group.Name.c_str(), 2, ImGuiTableFlags_RowBg)) {
      ImGui::TableSetupColumn("Id", ImGuiTableColumnFlags_WidthFixed, 230);
      ImGui::TableSetupColumn("What", ImGuiTableColumnFlags_WidthStretch);
      for (const Feature &feature : group.Features) {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextDisabled("%s", feature.Id.c_str());
        ImGui::TableNextColumn();
        ImGui::TextWrapped("%s", feature.Description.c_str());
      }
      ImGui::EndTable();
    }
  }
}

void HubUI::DrawEngineBuildPlatforms(Engine &engine) {
  SectionTitle("Build platforms");
  ImGui::TextDisabled("The editor's Build panel shows the Visible ones (its Refresh picks up changes).");
  ImGui::BeginDisabled(m_Hub.Busy());
  if (engine.BuildPlatforms.empty())
    ImGui::TextDisabled("None installed");
  else if (ImGui::BeginTable("##BuildPlatforms", 4, ImGuiTableFlags_BordersInnerH)) {
    ImGui::TableSetupColumn("Visible", ImGuiTableColumnFlags_WidthFixed, 56);
    ImGui::TableSetupColumn("Platform", ImGuiTableColumnFlags_WidthFixed, 130);
    ImGui::TableSetupColumn("From", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn("##Actions", ImGuiTableColumnFlags_WidthFixed, 170);
    TableHeaders();
    std::string remove;
    for (BuildPlatform &p : engine.BuildPlatforms) {
      ImGui::PushID(p.Name.c_str());
      ImGui::TableNextRow();
      ImGui::TableNextColumn();
      bool visible = p.Visible;
      if (ImGui::Checkbox("##Visible", &visible)) {
        std::string error;
        if (!m_Hub.SetBuildPlatformVisible(engine.Name, p.Name, visible, error))
          Error(error);
      }
      ImGui::TableNextColumn();
      ImGui::AlignTextToFramePadding();
      ImGui::PushFont(Fonts.Bold);
      ImGui::TextUnformatted(p.Name.c_str());
      ImGui::PopFont();
      if (!p.Built) {
        ImGui::SameLine();
        WarningSign("It didn't build (the log says why): Update tries again");
      }
      ImGui::TableNextColumn();
      ImGui::AlignTextToFramePadding();
      ImGui::TextDisabled("%s @ %s%s%s", p.Repository.c_str(), p.Ref.empty() ? "default" : p.Ref.c_str(),
                          p.Commit.empty() ? "" : " ", p.Commit.c_str());
      ImGui::TableNextColumn();
      if (ImGui::Button("Update"))
        m_Hub.UpdateBuildPlatform(engine.Name, p.Name);
      if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Fetches it again at its ref and builds it against this engine");
      ImGui::SameLine();
      if (QuietButton("Remove"))
        remove = p.Name;
      ImGui::PopID();
    }
    ImGui::EndTable();
    if (!remove.empty()) {
      std::string error;
      if (!m_Hub.RemoveBuildPlatform(engine.Name, remove, error))
        Error(error);
    }
  }
  // Add one: those this version offers first (with the refs that work with it), then the rest.
  std::vector<BuildPlatform> offered = engine.Features.BuildPlatforms;
  for (const BuildPlatform &p : m_Hub.GetBuildPlatformCatalogue())
    if (std::none_of(offered.begin(), offered.end(), [&](const BuildPlatform &o) { return o.Name == p.Name; }))
      offered.push_back(p);
  if (ImGui::BeginCombo("##AddBuildPlatform", "Add a build platform", ImGuiComboFlags_WidthFitPreview)) {
    for (const BuildPlatform &p : offered) {
      const bool installed = engine.FindBuildPlatform(p.Name) != nullptr;
      if (ImGui::Selectable(p.Name.c_str(), false, installed ? ImGuiSelectableFlags_Disabled : 0))
        m_Hub.AddBuildPlatform(engine.Name, p);
      if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s%s%s @ %s", p.Description.c_str(), p.Description.empty() ? "" : "\n", p.Repository.c_str(),
                          p.Ref.c_str());
    }
    ImGui::EndCombo();
  }
  ImGui::EndDisabled();
}

void HubUI::DrawLog() {
  ImGui::PushStyleColor(ImGuiCol_ChildBg, kSidebar);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {14, 10});
  ImGui::BeginChild("##Log", {0, 0}, ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding);
  ImGui::PopStyleVar();
  ImGui::PopStyleColor();
  if (m_Hub.Busy()) {
    Spinner(7, kAccent);
    ImGui::SameLine();
    ImGui::PushFont(Fonts.Bold);
    ImGui::Text("%s...", m_Hub.BusyWith().c_str());
    ImGui::PopFont();
  } else {
    ImGui::AlignTextToFramePadding();
    ImGui::PushFont(Fonts.Bold);
    ImGui::TextUnformatted("Log");
    ImGui::PopFont();
    ImGui::SameLine();
    AlignRight(ButtonWidth("Clear"));
    if (QuietButton("Clear"))
      m_Hub.ClearLog();
  }
  ImGui::Separator();
  ImGui::PushFont(Fonts.Mono);
  ImGui::PushStyleColor(ImGuiCol_Text, Rgb(185, 185, 185));
  ImGui::BeginChild("##Lines");
  const std::vector<std::string> lines = m_Hub.GetLog();
  ImGuiListClipper clipper;
  clipper.Begin((int)lines.size());
  while (clipper.Step())
    for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i)
      ImGui::TextUnformatted(lines[i].c_str());
  if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
    ImGui::SetScrollHereY(1.0f);
  ImGui::EndChild();
  ImGui::PopStyleColor();
  ImGui::PopFont();
  ImGui::EndChild();
}

} // namespace CatHub
