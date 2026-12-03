#pragma once

#include "CatHub/Paths.h"

#include <atomic>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace CatHub {

// ---- Engines ---------------------------------------------------------------------------------

struct Feature {
  std::string Id, Description;
};
struct FeatureGroup {
  std::string Name; // "Rendering"
  std::vector<Feature> Features;
};

// A build platform (CatBuild-<Platform>): one an engine offers (its Features.yaml), or one
// installed with it.
struct BuildPlatform {
  std::string Name;        // "Linux": as its manifest names it
  std::string Repository;  // a Git URL or a folder
  std::string Ref;         // a branch, tag or commit ("" = the default branch)
  std::string Description;
  std::string Commit;      // what's installed
  bool Visible = true;     // shown in the editor's Build panel
  bool Built = false;      // (its manifest is there)
};

// An engine's Features.yaml: what that version has (everything listed works).
struct EngineFeatures {
  bool Loaded = false;
  std::string Error;
  std::string Version;
  int ScriptAPI = 0, BuildPlatformAPI = 0;
  std::vector<FeatureGroup> Groups;
  std::vector<BuildPlatform> BuildPlatforms; // made for this version (the refs that work with it)
  bool Has(const std::string &id) const;
};

// An engine install. There may be several of one version (each with its own build platforms,
// say), so each has a name of its own, which is also its folder's:
//
//   <version>[-<label>]     0.1.0   0.1.0-quest   main   main-local
//
// <version> is the tag without its "v" (or the branch, or a local engine's Features.yaml
// version); the label is the user's, lowercase letters, digits, dots and dashes.
struct Engine {
  std::string Name;   // "0.1.0-quest": unique
  std::string Label;  // "quest" ("" = none)
  fs::path Root;      // the CatEngine checkout (the editor runs from here)
  bool Installed = false; // false: listed by CatHub but taken from elsewhere (a local engine)
  std::string Ref;    // the tag or branch it was installed from ("" = a local engine)
  EngineFeatures Features;
  std::vector<BuildPlatform> BuildPlatforms; // installed with it (<Root>/build/BuildPlatforms)

  fs::path Editor() const; // <Root>/build/CatEditor/CatEditor(.exe)
  bool Built() const;
  fs::path BuildPlatformsFolder() const; // <Root>/build/BuildPlatforms: what the editor loads
  void ReadBuildPlatforms();             // (from BuildPlatforms.yaml there)
  bool WriteBuildPlatforms() const;
  BuildPlatform *FindBuildPlatform(const std::string &name);
};

// The naming: "v0.1.0" -> "0.1.0"; "feature/x" -> "feature-x".
std::string VersionFromRef(const std::string &ref);
std::string Slug(const std::string &text);
std::string InstallName(const std::string &version, const std::string &label);

// ---- Projects --------------------------------------------------------------------------------

struct ProjectEntry {
  fs::path File;              // <folder>/<Name>.catproj
  std::string Name;           // from the .catproj
  std::string EngineVersion;  // the engine that last saved it ("" = older than the Hub)
  std::string Engine;         // the engine the user picked for it ("" = the one matching its version)
  fs::file_time_type Modified{}; // (its .catproj's)
  bool Missing = false;
};

// ---- The hub ---------------------------------------------------------------------------------

// Hub.yaml in the config folder:
//   EngineRepository: https://github.com/Anythingsoup01/CatEngine-CPP
//   Engines: [{Name, Root, Ref, Installed}]
//   Projects: [{File, Engine}]
class Hub {
public:
  Hub();
  ~Hub();

  void Load();
  void Save() const;

  std::string EngineRepository = "https://github.com/Anythingsoup01/CatEngine-CPP";
  std::vector<Engine> Engines;
  std::vector<ProjectEntry> Projects;

  // Releases: the repository's tags (asked for in the background).
  void FetchReleases();
  std::vector<std::string> GetReleases();
  bool FetchingReleases() const { return m_FetchingReleases; }
  std::string ReleasesError();

  // What an install named this way would be called, and whether it's free.
  bool NameFree(const std::string &name) const;
  // Clones `ref` (a tag, or a branch) with its submodules into Engines/<name>/ and builds it, then
  // grabs and builds the build platforms picked (their refs: the ones the engine's
  // Features.yaml gives, else as picked), in the background (its output: GetLog).
  bool InstallEngine(const std::string &ref, const std::string &label, const std::vector<BuildPlatform> &platforms,
                     std::string &error);
  // Builds an engine again (a failed install; a branch after pulling), then its build platforms.
  void RebuildEngine(const std::string &name);
  // Lists an engine built elsewhere (a CatEngine checkout), as <version>-<label>.
  bool AddLocalEngine(const fs::path &root, const std::string &label, std::string &error);

  // An engine's build platforms. Add and update fetch and build in the background; Visible is
  // written at once (the editor reads it as its Build panel opens).
  void AddBuildPlatform(const std::string &engine, const BuildPlatform &platform);
  void UpdateBuildPlatform(const std::string &engine, const std::string &platform);
  bool RemoveBuildPlatform(const std::string &engine, const std::string &platform, std::string &error);
  bool SetBuildPlatformVisible(const std::string &engine, const std::string &platform, bool visible, std::string &error);
  // Those any engine offers, and the ones CatHub knows: for picking at install.
  std::vector<BuildPlatform> GetBuildPlatformCatalogue() const;
  // Forgets it; an installed one is also deleted.
  bool RemoveEngine(const std::string &name, std::string &error);
  Engine *FindEngine(const std::string &name);
  // The engine to open a project with: the one picked for it, else the one whose version it
  // was saved with, else the newest.
  Engine *EngineFor(const ProjectEntry &project);

  bool AddProject(const fs::path &file, std::string &error);
  void RemoveProject(const fs::path &file);
  void RefreshProjects(); // (names and versions read again)
  bool OpenProject(const ProjectEntry &project, std::string &error);
  // CatEditor --new-project <parent> <name> [--template <projectTemplate>], with `engine`.
  // projectTemplate: "2d", "3d" or "vr" (engines with Editor.ProjectTemplates), or "" for the
  // engine's own default.
  bool CreateProject(const fs::path &parent, const std::string &name, const std::string &engine,
                     const std::string &projectTemplate, std::string &error);

  bool Busy() const { return m_Busy; }
  std::string BusyWith();
  std::vector<std::string> GetLog();
  void ClearLog();
  // Once a frame: finishes background work (engines found again after an install).
  void Update();

private:
  void RunInBackground(const std::string &what, std::function<bool()> work);
  bool BuildEngine(const fs::path &root);
  // Into <engine>/build/BuildPlatforms/<Name>: fetched at its ref (unless `fetch` is false), built
  // against the engine; returns it with its commit.
  bool InstallBuildPlatform(const fs::path &engineRoot, BuildPlatform &platform, bool fetch);
  // The engine built for the platform by its script (build-android.sh), when it has one.
  bool BuildEngineForPlatform(const fs::path &engineRoot, BuildPlatform &platform);
  // The platforms' libraries, then the engine for each of them, last.
  bool InstallBuildPlatforms(const fs::path &engineRoot, std::vector<BuildPlatform> &platforms, bool fetch);
  bool RunLogged(const std::vector<std::string> &args, const fs::path &directory = {});
  void Log(const std::string &line);

  std::thread m_Worker, m_ReleasesWorker;
  std::atomic<bool> m_Busy{false}, m_Finished{false}, m_FetchingReleases{false};
  std::mutex m_Mutex;
  std::string m_BusyWith, m_ReleasesError;
  std::vector<std::string> m_Log, m_Releases;
  std::optional<Engine> m_Installed; // (an install that finished: listed in Update)
};

EngineFeatures ReadFeatures(const fs::path &engineRoot);
ProjectEntry ReadProject(const fs::path &file);
// "v0.10.2" > "v0.9": the parts compared as numbers where they are.
bool VersionLess(const std::string &a, const std::string &b);

} // namespace CatHub
