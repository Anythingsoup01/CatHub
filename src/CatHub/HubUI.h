#pragma once

#include "CatHub/Hub.h"

namespace CatHub {

// CatHub's window, laid out like Unity Hub: a sidebar (Projects, Installs) beside the page.
// Projects: open, create, add. Installs: the engines installed (each with a page of its own:
// build platforms, features), and Install Engine (a release or a branch).
class HubUI {
public:
  explicit HubUI(Hub &hub) : m_Hub(hub) {}
  void Draw();

private:
  void DrawSidebar();
  void DrawProjects();
  void DrawNewProject();
  void DrawEngines();
  void DrawEngineList();
  void DrawReleasePicker();
  void DrawEngine(Engine &engine);
  void DrawEngineBuildPlatforms(Engine &engine);
  void OpenInstall(const std::string &ref, bool branch);
  void DrawInstall();
  void DrawAddLocal();
  void DrawLog();
  void Error(const std::string &message);

  Hub &m_Hub;
  int m_Page = 0;
  std::string m_Search;
  std::string m_SelectedEngine;
  std::string m_Branch = "main";
  // The install dialog.
  struct Pick {
    BuildPlatform Platform;
    bool Install = true;
  };
  bool m_OpenInstall = false, m_OpenAddLocal = false, m_OpenReleases = false;
  std::string m_InstallRef, m_InstallLabel;
  std::vector<Pick> m_InstallPicks;
  std::string m_CustomName, m_CustomURL, m_CustomRef = "main";
  std::string m_LocalRoot, m_LocalLabel = "local";
  std::string m_NewName = "NewProject", m_NewParent, m_NewEngine;
  int m_NewTemplate = 1; // (an index into the templates: 3D)
  bool m_OpenNewProject = false;
  std::string m_Error;
  bool m_ShowError = false;
  bool m_ReleasesAsked = false;
};

} // namespace CatHub
