#include "CatHub/HubUI.h"

#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>
#include <nfd.hpp>

#include <algorithm>
#include <cctype>

namespace CatHub {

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

const ImVec4 kGood{0.45f, 0.8f, 0.45f, 1.0f}, kWarn{0.95f, 0.75f, 0.3f, 1.0f}, kBad{0.9f, 0.4f, 0.35f, 1.0f};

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
  ImGui::Begin("CatHub", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                   ImGuiWindowFlags_NoBringToFrontOnFocus);

  // ---- The pages ----
  ImGui::BeginChild("##Pages", {160, 0}, ImGuiChildFlags_Borders);
  ImGui::TextDisabled("CatHub");
  ImGui::Spacing();
  if (ImGui::Selectable("Projects", m_Page == 0))
    m_Page = 0;
  if (ImGui::Selectable("Engines", m_Page == 1))
    m_Page = 1;
  ImGui::EndChild();
  ImGui::SameLine();

  ImGui::BeginGroup();
  const bool showLog = m_Hub.Busy() || !m_Hub.GetLog().empty();
  const float logHeight = showLog ? ImGui::GetContentRegionAvail().y * 0.3f : 0.0f;
  ImGui::BeginChild("##Page", {0, showLog ? -logHeight : 0});
  if (m_Page == 0)
    DrawProjects();
  else
    DrawEngines();
  ImGui::EndChild();
  if (showLog)
    DrawLog();
  ImGui::EndGroup();

  if (m_ShowError) {
    m_ShowError = false;
    ImGui::OpenPopup("CatHub##Error");
  }
  if (ImGui::BeginPopupModal("CatHub##Error", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
    ImGui::PushTextWrapPos(480);
    ImGui::TextUnformatted(m_Error.c_str());
    ImGui::PopTextWrapPos();
    if (ImGui::Button("OK", {120, 0}))
      ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
  }
  ImGui::End();
}

// ---- Projects ----------------------------------------------------------------------------------

void HubUI::DrawProjects() {
  ImGui::TextUnformatted("Projects");
  ImGui::SameLine(ImGui::GetContentRegionAvail().x - 330);
  if (ImGui::Button("New Project...")) {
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
  ImGui::SameLine();
  if (ImGui::Button("Add Existing...")) {
    std::string error;
    if (const std::string file = PickProject(); !file.empty() && !m_Hub.AddProject(file, error))
      Error(error);
  }
  ImGui::SameLine();
  if (ImGui::Button("Refresh"))
    m_Hub.RefreshProjects();
  ImGui::SetNextItemWidth(-1);
  ImGui::InputTextWithHint("##Search", "Search projects", &m_Search);
  ImGui::Spacing();

  if (m_Hub.Projects.empty())
    ImGui::TextDisabled("No projects yet: make one, or add one you have.");

  const ProjectEntry *open = nullptr;
  fs::path remove;
  if (ImGui::BeginTable("##Projects", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_ScrollY)) {
    ImGui::TableSetupColumn("Project", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn("Saved with", ImGuiTableColumnFlags_WidthFixed, 110);
    ImGui::TableSetupColumn("Opens with", ImGuiTableColumnFlags_WidthFixed, 200);
    ImGui::TableSetupColumn("##Actions", ImGuiTableColumnFlags_WidthFixed, 110);
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableHeadersRow();
    for (ProjectEntry &project : m_Hub.Projects) {
      if (!m_Search.empty() && !Contains(project.Name, m_Search) && !Contains(project.File.string(), m_Search))
        continue;
      ImGui::PushID(project.File.string().c_str());
      ImGui::TableNextRow();
      ImGui::TableNextColumn();
      ImGui::BeginDisabled(project.Missing);
      if (ImGui::Selectable(project.Name.c_str(), false, ImGuiSelectableFlags_AllowDoubleClick) &&
          ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
        open = &project;
      ImGui::EndDisabled();
      ImGui::TextDisabled("%s%s", project.File.parent_path().string().c_str(), project.Missing ? "  (not found)" : "");

      ImGui::TableNextColumn();
      ImGui::TextUnformatted(project.EngineVersion.empty() ? "-" : project.EngineVersion.c_str());

      ImGui::TableNextColumn();
      const Engine *engine = m_Hub.EngineFor(project);
      const std::string preview = project.Engine.empty() ? (engine ? engine->Name + " (auto)" : "No engine") : project.Engine;
      ImGui::SetNextItemWidth(-1);
      if (ImGui::BeginCombo("##Engine", preview.c_str())) {
        if (ImGui::Selectable("Automatic", project.Engine.empty()))
          project.Engine.clear(), m_Hub.Save();
        if (ImGui::IsItemHovered())
          ImGui::SetTooltip("The engine of the version it was saved with, else the newest");
        for (const Engine &e : m_Hub.Engines)
          if (ImGui::Selectable(e.Name.c_str(), project.Engine == e.Name))
            project.Engine = e.Name, m_Hub.Save();
        ImGui::EndCombo();
      }
      if (engine && !project.EngineVersion.empty() && engine->Features.Version != project.EngineVersion) {
        ImGui::TextColored(kWarn, "Saved with %s", project.EngineVersion.c_str());
        if (ImGui::IsItemHovered())
          ImGui::SetTooltip("Opening it with %s (%s) may change it for good", engine->Name.c_str(),
                            engine->Features.Version.empty() ? "an unknown version" : engine->Features.Version.c_str());
      }

      ImGui::TableNextColumn();
      ImGui::BeginDisabled(project.Missing || !engine);
      if (ImGui::Button("Open"))
        open = &project;
      ImGui::EndDisabled();
      ImGui::SameLine();
      if (ImGui::Button("X"))
        remove = project.File;
      if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Take it off the list (its files stay)");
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
    ImGui::OpenPopup("New Project");
  }
  if (!ImGui::BeginPopupModal("New Project", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    return;
  ImGui::SetNextItemWidth(360);
  ImGui::InputText("Name", &m_NewName);
  ImGui::SetNextItemWidth(360 - 80);
  ImGui::InputText("##Location", &m_NewParent);
  ImGui::SameLine();
  if (ImGui::Button("Browse...", {72, 0}))
    if (const std::string picked = PickFolder(m_NewParent); !picked.empty())
      m_NewParent = picked;
  ImGui::SameLine();
  ImGui::TextUnformatted("Location");
  ImGui::SetNextItemWidth(360);
  if (ImGui::BeginCombo("Engine", m_NewEngine.empty() ? "Pick one" : m_NewEngine.c_str())) {
    for (const Engine &e : m_Hub.Engines) {
      ImGui::BeginDisabled(!e.Built());
      if (ImGui::Selectable(e.Name.c_str(), m_NewEngine == e.Name))
        m_NewEngine = e.Name;
      ImGui::EndDisabled();
    }
    ImGui::EndCombo();
  }
  ImGui::TextDisabled("It's made in %s", (fs::path(m_NewParent) / m_NewName).string().c_str());
  ImGui::Spacing();
  if (ImGui::Button("Create", {120, 0})) {
    std::string error;
    if (m_Hub.CreateProject(m_NewParent, m_NewName, m_NewEngine, error))
      ImGui::CloseCurrentPopup();
    else {
      Error("Couldn't make it: " + error);
      ImGui::CloseCurrentPopup();
    }
  }
  ImGui::SameLine();
  if (ImGui::Button("Cancel", {120, 0}))
    ImGui::CloseCurrentPopup();
  ImGui::EndPopup();
}

// ---- Engines -----------------------------------------------------------------------------------

void HubUI::DrawEngines() {
  if (!m_ReleasesAsked) {
    m_ReleasesAsked = true;
    m_Hub.FetchReleases();
  }
  ImGui::BeginChild("##EngineList", {280, 0}, ImGuiChildFlags_Borders);
  ImGui::SeparatorText("Installed");
  if (m_Hub.Engines.empty())
    ImGui::TextDisabled("None yet");
  for (const Engine &e : m_Hub.Engines) {
    if (ImGui::Selectable(e.Name.c_str(), m_SelectedEngine == e.Name))
      m_SelectedEngine = e.Name;
    if (ImGui::IsItemHovered() && !e.Features.Version.empty())
      ImGui::SetTooltip("CatEngine %s%s", e.Features.Version.c_str(), e.Ref.empty() ? " (local)" : (", from " + e.Ref).c_str());
    ImGui::SameLine(200);
    if (!e.Built())
      ImGui::TextColored(kWarn, "not built");
    else if (!e.Installed)
      ImGui::TextDisabled("local");
  }
  ImGui::BeginDisabled(m_Hub.Busy());
  if (ImGui::Button("Add a local engine...")) {
    m_OpenAddLocal = true;
    m_LocalRoot.clear();
    m_LocalLabel = "local";
  }
  ImGui::EndDisabled();
  if (ImGui::IsItemHovered())
    ImGui::SetTooltip("A CatEngine checkout you build yourself");

  ImGui::SeparatorText("Releases");
  ImGui::BeginDisabled(m_Hub.FetchingReleases());
  if (ImGui::SmallButton("Refresh"))
    m_Hub.FetchReleases();
  ImGui::EndDisabled();
  const std::vector<std::string> releases = m_Hub.GetReleases();
  if (m_Hub.FetchingReleases())
    ImGui::TextDisabled("Asking %s...", m_Hub.EngineRepository.c_str());
  else if (const std::string error = m_Hub.ReleasesError(); !error.empty())
    ImGui::TextColored(kBad, "%s", error.c_str());
  else if (releases.empty())
    ImGui::TextDisabled("No releases yet");
  ImGui::BeginDisabled(m_Hub.Busy());
  for (const std::string &tag : releases) {
    ImGui::PushID(tag.c_str());
    ImGui::TextUnformatted(tag.c_str());
    ImGui::SameLine(200);
    if (ImGui::SmallButton("Install..."))
      OpenInstall(tag, false);
    ImGui::PopID();
  }
  ImGui::Spacing();
  ImGui::TextDisabled("A branch (in development):");
  ImGui::SetNextItemWidth(150);
  ImGui::InputText("##Branch", &m_Branch);
  ImGui::SameLine(200);
  if (ImGui::SmallButton("Install...##Branch") && !m_Branch.empty())
    OpenInstall(m_Branch, true);
  ImGui::EndDisabled();
  ImGui::EndChild();

  ImGui::SameLine();
  ImGui::BeginChild("##EngineDetails");
  if (Engine *engine = m_Hub.FindEngine(m_SelectedEngine))
    DrawEngine(*engine);
  else
    ImGui::TextDisabled(m_Hub.Busy() ? "Installing..." : "Pick an engine to see what it has.");
  ImGui::EndChild();
  DrawInstall();
  DrawAddLocal();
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
  ImGui::SetNextWindowSize({560, 0}, ImGuiCond_Appearing);
  if (!ImGui::BeginPopupModal("Install CatEngine", nullptr))
    return;
  ImGui::Text("CatEngine %s", m_InstallRef.c_str());
  ImGui::Spacing();
  ImGui::SetNextItemWidth(200);
  ImGui::InputTextWithHint("Label", "optional: quest, testing...", &m_InstallLabel);
  ImGui::SameLine();
  ImGui::TextDisabled("(?)");
  if (ImGui::IsItemHovered())
    ImGui::SetTooltip("Installs of one version are told apart by a label: <version>-<label>.\n"
                      "Lowercase letters, digits, dots and dashes.");
  const std::string name = InstallName(VersionFromRef(m_InstallRef), m_InstallLabel);
  const bool free = m_Hub.NameFree(name);
  ImGui::Text("Installs as");
  ImGui::SameLine();
  ImGui::TextColored(free ? kGood : kBad, "%s", name.c_str());
  if (!free) {
    ImGui::SameLine();
    ImGui::TextColored(kBad, "(taken: give it a label)");
  }
  ImGui::TextDisabled("in %s", (EnginesDirectory() / name).string().c_str());

  ImGui::SeparatorText("Build platforms");
  ImGui::TextWrapped("Grabbed and built with the engine. Those flagged Visible show in the editor's Build panel "
                     "(changeable later, on the engine's page).");
  if (ImGui::BeginTable("##Picks", 3, ImGuiTableFlags_RowBg)) {
    ImGui::TableSetupColumn("Install", ImGuiTableColumnFlags_WidthFixed, 50);
    ImGui::TableSetupColumn("Visible", ImGuiTableColumnFlags_WidthFixed, 50);
    ImGui::TableSetupColumn("Platform", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableHeadersRow();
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
      ImGui::TextUnformatted(pick.Platform.Name.c_str());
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

  ImGui::Spacing();
  ImGui::BeginDisabled(!free || m_Hub.Busy());
  if (ImGui::Button("Install", {120, 0})) {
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
  ImGui::SameLine();
  if (ImGui::Button("Cancel", {120, 0}))
    ImGui::CloseCurrentPopup();
  ImGui::EndPopup();
}

void HubUI::DrawAddLocal() {
  if (m_OpenAddLocal) {
    m_OpenAddLocal = false;
    ImGui::OpenPopup("Add a local engine");
  }
  if (!ImGui::BeginPopupModal("Add a local engine", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    return;
  ImGui::SetNextItemWidth(320);
  ImGui::InputTextWithHint("##Root", "a CatEngine checkout", &m_LocalRoot);
  ImGui::SameLine();
  if (ImGui::Button("Browse..."))
    if (const std::string picked = PickFolder(m_LocalRoot.empty() ? HomeDirectory() : fs::path(m_LocalRoot)); !picked.empty())
      m_LocalRoot = picked;
  ImGui::SetNextItemWidth(200);
  ImGui::InputText("Label", &m_LocalLabel);
  const EngineFeatures features = m_LocalRoot.empty() ? EngineFeatures{} : ReadFeatures(m_LocalRoot);
  const std::string name =
      InstallName(features.Version.empty() ? fs::path(m_LocalRoot).filename().string() : features.Version,
                  m_LocalLabel.empty() ? "local" : m_LocalLabel);
  if (!m_LocalRoot.empty()) {
    const bool taken = m_Hub.FindEngine(name) != nullptr;
    ImGui::Text("Listed as");
    ImGui::SameLine();
    ImGui::TextColored(taken ? kBad : kGood, "%s%s", name.c_str(), taken ? " (taken: another label)" : "");
  }
  ImGui::BeginDisabled(m_LocalRoot.empty());
  if (ImGui::Button("Add", {120, 0})) {
    std::string error;
    if (m_Hub.AddLocalEngine(m_LocalRoot, m_LocalLabel, error))
      m_SelectedEngine = name;
    else
      Error("Couldn't add it: " + error);
    ImGui::CloseCurrentPopup();
  }
  ImGui::EndDisabled();
  ImGui::SameLine();
  if (ImGui::Button("Cancel", {120, 0}))
    ImGui::CloseCurrentPopup();
  ImGui::EndPopup();
}

void HubUI::DrawEngine(Engine &engine) {
  const EngineFeatures &f = engine.Features;
  ImGui::Text("%s", engine.Name.c_str());
  ImGui::TextDisabled("CatEngine %s%s", f.Version.empty() ? "(version unknown)" : f.Version.c_str(),
                      engine.Ref.empty() ? ", local" : (", from " + engine.Ref).c_str());
  ImGui::TextDisabled("%s", engine.Root.string().c_str());
  if (engine.Built())
    ImGui::TextColored(kGood, "Built");
  else
    ImGui::TextColored(kWarn, "Not built: build it before opening projects with it");

  ImGui::BeginDisabled(m_Hub.Busy());
  if (ImGui::Button("Build again"))
    m_Hub.RebuildEngine(engine.Name);
  if (ImGui::IsItemHovered())
    ImGui::SetTooltip("The engine, then its build platforms");
  ImGui::SameLine();
  if (ImGui::Button(engine.Installed ? "Uninstall" : "Forget")) {
    std::string error;
    const std::string name = engine.Name;
    if (!m_Hub.RemoveEngine(name, error))
      Error(error);
    else
      m_SelectedEngine.clear();
    ImGui::EndDisabled();
    return;
  }
  if (ImGui::IsItemHovered())
    ImGui::SetTooltip(engine.Installed ? "Deletes its folder" : "Takes it off the list (its folder stays)");
  ImGui::EndDisabled();

  DrawEngineBuildPlatforms(engine);

  ImGui::SeparatorText("Features");
  if (!f.Loaded) {
    ImGui::TextColored(kWarn, "%s", f.Error.c_str());
    return;
  }
  ImGui::Text("Script API %d    Build platform API %d", f.ScriptAPI, f.BuildPlatformAPI);
  size_t count = 0;
  for (const FeatureGroup &g : f.Groups)
    count += g.Features.size();
  ImGui::TextDisabled("%zu features: everything listed works", count);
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
  ImGui::SeparatorText("Build platforms");
  ImGui::TextDisabled("The editor's Build panel shows the Visible ones (its Refresh picks up changes).");
  ImGui::BeginDisabled(m_Hub.Busy());
  if (engine.BuildPlatforms.empty())
    ImGui::TextDisabled("None installed");
  else if (ImGui::BeginTable("##BuildPlatforms", 4, ImGuiTableFlags_RowBg)) {
    ImGui::TableSetupColumn("Visible", ImGuiTableColumnFlags_WidthFixed, 50);
    ImGui::TableSetupColumn("Platform", ImGuiTableColumnFlags_WidthFixed, 110);
    ImGui::TableSetupColumn("From", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn("##Actions", ImGuiTableColumnFlags_WidthFixed, 140);
    ImGui::TableHeadersRow();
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
      ImGui::TextUnformatted(p.Name.c_str());
      if (!p.Built) {
        ImGui::SameLine();
        ImGui::TextColored(kBad, "(!)");
        if (ImGui::IsItemHovered())
          ImGui::SetTooltip("It didn't build (the log says why): Update tries again");
      }
      ImGui::TableNextColumn();
      ImGui::TextDisabled("%s @ %s%s%s", p.Repository.c_str(), p.Ref.empty() ? "default" : p.Ref.c_str(),
                          p.Commit.empty() ? "" : " ", p.Commit.c_str());
      ImGui::TableNextColumn();
      if (ImGui::SmallButton("Update"))
        m_Hub.UpdateBuildPlatform(engine.Name, p.Name);
      if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Fetches it again at its ref and builds it against this engine");
      ImGui::SameLine();
      if (ImGui::SmallButton("Remove"))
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
  ImGui::BeginChild("##Log", {0, 0}, ImGuiChildFlags_Borders);
  if (m_Hub.Busy())
    ImGui::Text("%s...", m_Hub.BusyWith().c_str());
  else if (ImGui::SmallButton("Clear"))
    m_Hub.ClearLog();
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
  ImGui::EndChild();
}

} // namespace CatHub
