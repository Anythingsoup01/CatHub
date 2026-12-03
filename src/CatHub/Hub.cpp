#include <cctype>
#include "CatHub/Hub.h"

#include "CatHub/Process.h"

#include <yaml-cpp/yaml.h>

#include <algorithm>
#include <fstream>

namespace CatHub {

namespace {
fs::path ConfigFile() { return ConfigDirectory() / "Hub.yaml"; }

// The build platforms CatHub knows of, for engines that don't list any.
std::vector<BuildPlatform> KnownBuildPlatforms() {
  return {
      {"Linux", "https://github.com/Anythingsoup01/CatBuild-Linux", "main", "Games for Linux (x86_64, aarch64)", "", true, false},
      {"Android", "https://github.com/Anythingsoup01/CatBuild-Android", "main", "Games for Android phones and Quest headsets (in development)", "", true, false},
  };
}

// Build jobs: 75% of the cores (the rest keep the computer usable while it builds).
unsigned Jobs() {
  const unsigned n = std::thread::hardware_concurrency();
  return n ? std::max(1u, n * 3 / 4) : 3;
}
} // namespace

Hub::Hub() { Load(); }

Hub::~Hub() {
  if (m_Worker.joinable())
    m_Worker.join();
  if (m_ReleasesWorker.joinable())
    m_ReleasesWorker.join();
}

void Hub::Load() {
  Engines.clear();
  Projects.clear();
  std::error_code ec;
  if (fs::exists(ConfigFile(), ec)) {
    try {
      const YAML::Node root = YAML::LoadFile(ConfigFile().string());
      EngineRepository = root["EngineRepository"].as<std::string>(EngineRepository);
      for (const auto &e : root["Engines"]) {
        Engine engine;
        engine.Name = e["Name"].as<std::string>("");
        engine.Root = e["Root"].as<std::string>("");
        engine.Ref = e["Ref"].as<std::string>("");
        engine.Label = e["Label"].as<std::string>("");
        engine.Installed = e["Installed"].as<bool>(false);
        if (!engine.Name.empty() && !engine.Root.empty())
          Engines.push_back(std::move(engine));
      }
      for (const auto &p : root["Projects"]) {
        ProjectEntry project = ReadProject(p["File"].as<std::string>(""));
        project.Engine = p["Engine"].as<std::string>("");
        Projects.push_back(std::move(project));
      }
    } catch (const std::exception &e) {
      Log(std::string("Hub.yaml didn't read: ") + e.what());
    }
  }
  for (Engine &engine : Engines) {
    engine.Features = ReadFeatures(engine.Root);
    engine.ReadBuildPlatforms();
  }
}

void Hub::Save() const {
  YAML::Emitter out;
  out << YAML::BeginMap;
  out << YAML::Key << "EngineRepository" << YAML::Value << EngineRepository;
  out << YAML::Key << "Engines" << YAML::Value << YAML::BeginSeq;
  for (const Engine &e : Engines)
    out << YAML::Flow << YAML::BeginMap << YAML::Key << "Name" << YAML::Value << e.Name << YAML::Key << "Label" << YAML::Value << e.Label
        << YAML::Key << "Root" << YAML::Value << e.Root.string() << YAML::Key << "Ref" << YAML::Value << e.Ref << YAML::Key << "Installed"
        << YAML::Value << e.Installed << YAML::EndMap;
  out << YAML::EndSeq;
  out << YAML::Key << "Projects" << YAML::Value << YAML::BeginSeq;
  for (const ProjectEntry &p : Projects)
    out << YAML::Flow << YAML::BeginMap << YAML::Key << "File" << YAML::Value << p.File.string() << YAML::Key
        << "Engine" << YAML::Value << p.Engine << YAML::EndMap;
  out << YAML::EndSeq << YAML::EndMap;
  std::error_code ec;
  fs::create_directories(ConfigDirectory(), ec);
  std::ofstream(ConfigFile()) << out.c_str() << "\n";
}

// ---- Releases ----------------------------------------------------------------------------------

void Hub::FetchReleases() {
  if (m_FetchingReleases)
    return;
  if (m_ReleasesWorker.joinable())
    m_ReleasesWorker.join();
  m_FetchingReleases = true;
  m_ReleasesWorker = std::thread([this, repository = EngineRepository] {
    std::string output;
    const int code = Process::Run({"git", "ls-remote", "--tags", "--refs", "--", repository}, output);
    std::vector<std::string> tags;
    std::string error;
    if (code != 0)
      error = code < 0 ? "git isn't installed" : "couldn't reach " + repository + ": " + output;
    else {
      size_t start = 0;
      for (size_t nl; (nl = output.find('\n', start)) != std::string::npos; start = nl + 1) {
        const std::string line = output.substr(start, nl - start);
        if (const size_t at = line.find("refs/tags/"); at != std::string::npos)
          tags.push_back(line.substr(at + 10));
      }
      std::sort(tags.begin(), tags.end(), [](const auto &a, const auto &b) { return VersionLess(b, a); });
    }
    std::lock_guard lock(m_Mutex);
    m_Releases = std::move(tags);
    m_ReleasesError = std::move(error);
    m_FetchingReleases = false;
  });
}

std::vector<std::string> Hub::GetReleases() {
  std::lock_guard lock(m_Mutex);
  return m_Releases;
}

std::string Hub::ReleasesError() {
  std::lock_guard lock(m_Mutex);
  return m_ReleasesError;
}

// ---- Engines -----------------------------------------------------------------------------------

Engine *Hub::FindEngine(const std::string &name) {
  for (Engine &e : Engines)
    if (e.Name == name)
      return &e;
  return nullptr;
}

bool Hub::RunLogged(const std::vector<std::string> &args, const fs::path &directory) {
  std::string shown;
  for (const auto &a : args)
    shown += (shown.empty() ? "" : " ") + a;
  Log("$ " + shown);
  const int code = Process::Stream(args, [this](const std::string &line) { Log(line); }, directory);
  if (code != 0)
    Log(code < 0 ? "couldn't start " + args[0] + " (is it installed?)" : args[0] + " failed (" + std::to_string(code) + ")");
  return code == 0;
}

bool Hub::BuildEngine(const fs::path &root) {
  const std::string build = (root / "build").string(), jobs = std::to_string(Jobs());
  // As install.sh does: the editor, then what it loads (the script core, modules, physics).
  return RunLogged({"cmake", "-S", root.string(), "-B", build, "-DCMAKE_BUILD_TYPE=Release"}) &&
         RunLogged({"cmake", "--build", build, "--config", "Release", "-j", jobs}) &&
         RunLogged({"cmake", "--build", build, "--config", "Release", "-j", jobs, "--target", "CatScriptCore",
                    "CatModules", "CatPhysics"});
}

bool Hub::InstallBuildPlatform(const fs::path &engineRoot, BuildPlatform &platform, bool fetch) {
  Log("-- Build platform " + platform.Name + " --");
  const fs::path dir = engineRoot / "build" / "BuildPlatforms" / platform.Name;
  const fs::path source = dir / "source", build = dir / "build";
  std::error_code ec;
  if (fetch || !fs::exists(source / "CMakeLists.txt", ec)) {
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    if (!RunLogged({"git", "clone", "--", platform.Repository, source.string()}))
      return false;
    if (!platform.Ref.empty() && !RunLogged({"git", "-C", source.string(), "checkout", platform.Ref}))
      return false;
  }
  std::string commit;
  if (Process::Run({"git", "-C", source.string(), "rev-parse", "--short", "HEAD"}, commit) == 0)
    platform.Commit = commit.substr(0, commit.find_first_of("\r\n"));
  // Built against this engine's headers (the build platform API), into bin/ (what it loads).
  platform.Built = RunLogged({"cmake", "-S", source.string(), "-B", build.string(), "-DCMAKE_BUILD_TYPE=Release",
                              "-DCATENGINE_SOURCE_DIR=" + (engineRoot / "CatEngine" / "src").string(),
                              "-DCATBUILD_OUTPUT_DIR=" + (dir / "bin").string()}) &&
                   RunLogged({"cmake", "--build", build.string(), "--config", "Release", "-j", std::to_string(Jobs())}) &&
                   fs::exists(dir / "bin" / (platform.Name + ".catbuild"), ec);
  if (!platform.Built && fs::exists(build, ec))
    Log(platform.Name + ": no " + platform.Name + ".catbuild was built (does its manifest name it " + platform.Name + "?)");
  return platform.Built;
}

// The engine built for a platform, when it has a script for it (build-android.sh: the player and
// the script core for each Android ABI, with what the NDK hasn't downloaded and built). Run
// last, once everything else is compiled. Without it, the platform has nothing to put in a game.
bool Hub::BuildEngineForPlatform(const fs::path &engineRoot, BuildPlatform &platform) {
  std::string lower = platform.Name;
  for (char &c : lower)
    c = (char)std::tolower((unsigned char)c);
  const fs::path script = engineRoot / ("build-" + lower + ".sh");
  std::error_code ec;
  if (!fs::exists(script, ec))
    return true; // (the engine's desktop build is enough for it)
  Log("-- CatEngine for " + platform.Name + " (" + script.filename().string() + "): this takes a while --");
  if (!RunLogged({"bash", script.string(), "--jobs", std::to_string(Jobs())}, engineRoot)) {
    Log(platform.Name + ": the engine didn't build for it (see above); its targets stay unavailable until it does "
                        "(Build again)");
    platform.Built = false;
    return false;
  }
  return true;
}

// Every selected platform's library, then the engine for each (the slow part, last).
bool Hub::InstallBuildPlatforms(const fs::path &engineRoot, std::vector<BuildPlatform> &platforms, bool fetch) {
  bool ok = true;
  for (BuildPlatform &platform : platforms)
    ok &= InstallBuildPlatform(engineRoot, platform, fetch);
  for (BuildPlatform &platform : platforms)
    ok &= BuildEngineForPlatform(engineRoot, platform);
  return ok;
}

bool Hub::NameFree(const std::string &name) const {
  if (name.empty())
    return false;
  for (const Engine &e : Engines)
    if (e.Name == name)
      return false;
  std::error_code ec;
  return !fs::exists(EnginesDirectory() / name, ec);
}

bool Hub::InstallEngine(const std::string &ref, const std::string &label, const std::vector<BuildPlatform> &platforms,
                        std::string &error) {
  if (m_Busy || ref.empty()) {
    error = "CatHub is busy";
    return false;
  }
  const std::string name = InstallName(VersionFromRef(ref), label);
  if (!NameFree(name)) {
    error = name + " is taken: give this install a label of its own";
    return false;
  }
  const fs::path root = EnginesDirectory() / name;
  RunInBackground("Installing CatEngine " + name, [this, ref, name, label, root, platforms, repository = EngineRepository] {
    std::error_code ec;
    fs::create_directories(root.parent_path(), ec);
    if (!RunLogged({"git", "clone", "--branch", ref, "--depth", "1", "--recursive", "--shallow-submodules", "--",
                    repository, root.string()})) {
      fs::remove_all(root, ec);
      return false;
    }
    Engine engine;
    engine.Name = name;
    engine.Label = Slug(label);
    engine.Root = root;
    engine.Ref = ref;
    engine.Installed = true;
    engine.Features = ReadFeatures(root);
    const bool built = BuildEngine(root);
    // Listed even if something failed: Build again / Update repair it.
    {
      std::lock_guard lock(m_Mutex);
      m_Installed = engine;
    }
    if (!built)
      return false;
    // The build platforms: where and which ref, as this version says (it knows what works with it).
    std::vector<BuildPlatform> chosen = platforms;
    for (BuildPlatform &platform : chosen)
      for (const BuildPlatform &offered : engine.Features.BuildPlatforms)
        if (offered.Name == platform.Name) {
          platform.Repository = offered.Repository;
          platform.Ref = offered.Ref;
        }
    // Their libraries, then (once all the code is compiled) the engine for each: build-android.sh.
    const bool ok = InstallBuildPlatforms(root, chosen, true);
    engine.BuildPlatforms = chosen;
    engine.WriteBuildPlatforms();
    return ok;
  });
  return true;
}

void Hub::RebuildEngine(const std::string &name) {
  Engine *engine = FindEngine(name);
  if (!engine || m_Busy)
    return;
  RunInBackground("Building CatEngine " + name, [this, engine = *engine]() mutable {
    const fs::path root = engine.Root;
    if (!BuildEngine(root))
      return false;
    // Its build platforms at the commits this engine says work with it (its Features.yaml, as
    // it is now: the engine may have moved on since they were installed). One that differs is
    // fetched again at that ref.
    engine.ReadBuildPlatforms();
    const EngineFeatures features = ReadFeatures(root);
    std::error_code ec;
    for (BuildPlatform &platform : engine.BuildPlatforms)
      for (const BuildPlatform &offered : features.BuildPlatforms)
        if (offered.Name == platform.Name && !offered.Ref.empty() &&
            (offered.Ref != platform.Ref || offered.Repository != platform.Repository)) {
          Log(platform.Name + ": this engine wants " + offered.Ref + " (installed: " +
              (platform.Commit.empty() ? platform.Ref : platform.Commit) + "): fetching it");
          platform.Repository = offered.Repository;
          platform.Ref = offered.Ref;
          fs::remove_all(engine.BuildPlatformsFolder() / platform.Name / "source", ec); // (cloned again)
        }
    // (then each built against the engine as it is now, and the engine for them)
    const bool ok = InstallBuildPlatforms(root, engine.BuildPlatforms, false);
    engine.WriteBuildPlatforms();
    return ok;
  });
}

bool Hub::AddLocalEngine(const fs::path &root, const std::string &label, std::string &error) {
  std::error_code ec;
  if (!fs::exists(root / "CatEditor", ec) || !fs::exists(root / "CatEngine", ec)) {
    error = root.string() + " isn't a CatEngine checkout (no CatEditor and CatEngine folders)";
    return false;
  }
  for (const Engine &e : Engines)
    if (fs::equivalent(e.Root, root, ec)) {
      error = "it's listed already, as " + e.Name;
      return false;
    }
  Engine engine;
  engine.Root = fs::absolute(root);
  engine.Features = ReadFeatures(engine.Root);
  engine.Label = Slug(label.empty() ? "local" : label);
  engine.Name = InstallName(engine.Features.Version.empty() ? engine.Root.filename().string() : engine.Features.Version,
                            engine.Label);
  for (const Engine &e : Engines)
    if (e.Name == engine.Name) {
      error = engine.Name + " is taken: give it another label";
      return false;
    }
  engine.ReadBuildPlatforms();
  Engines.push_back(std::move(engine));
  Save();
  return true;
}

void Hub::AddBuildPlatform(const std::string &name, const BuildPlatform &platform) {
  Engine *engine = FindEngine(name);
  if (!engine || m_Busy || platform.Name.empty())
    return;
  RunInBackground("Adding " + platform.Name + " to " + name, [this, engine = *engine, platform]() mutable {
    BuildPlatform installed = platform;
    std::vector<BuildPlatform> one = {installed};
    const bool ok = InstallBuildPlatforms(engine.Root, one, true);
    installed = one.front();
    engine.ReadBuildPlatforms(); // (as it is now)
    if (BuildPlatform *existing = engine.FindBuildPlatform(installed.Name)) {
      installed.Visible = existing->Visible;
      *existing = installed;
    } else
      engine.BuildPlatforms.push_back(installed);
    engine.WriteBuildPlatforms();
    return ok;
  });
}

void Hub::UpdateBuildPlatform(const std::string &name, const std::string &platformName) {
  Engine *engine = FindEngine(name);
  if (!engine)
    return;
  if (const BuildPlatform *platform = engine->FindBuildPlatform(platformName))
    AddBuildPlatform(name, *platform);
}

bool Hub::RemoveBuildPlatform(const std::string &name, const std::string &platformName, std::string &error) {
  Engine *engine = FindEngine(name);
  if (!engine || m_Busy) {
    error = "CatHub is busy";
    return false;
  }
  std::error_code ec;
  fs::remove_all(engine->BuildPlatformsFolder() / platformName, ec);
  if (ec) {
    error = "couldn't delete it (is the editor using it?): " + ec.message();
    return false;
  }
  std::erase_if(engine->BuildPlatforms, [&](const BuildPlatform &p) { return p.Name == platformName; });
  return engine->WriteBuildPlatforms() || (error = "couldn't write BuildPlatforms.yaml", false);
}

bool Hub::SetBuildPlatformVisible(const std::string &name, const std::string &platformName, bool visible,
                                  std::string &error) {
  Engine *engine = FindEngine(name);
  BuildPlatform *platform = engine ? engine->FindBuildPlatform(platformName) : nullptr;
  if (!platform)
    return true;
  platform->Visible = visible;
  if (!engine->WriteBuildPlatforms()) {
    error = "couldn't write " + (engine->BuildPlatformsFolder() / "BuildPlatforms.yaml").string();
    return false;
  }
  return true;
}

std::vector<BuildPlatform> Hub::GetBuildPlatformCatalogue() const {
  std::vector<BuildPlatform> catalogue = KnownBuildPlatforms();
  for (const Engine &e : Engines)
    for (const BuildPlatform &offered : e.Features.BuildPlatforms) {
      auto it = std::find_if(catalogue.begin(), catalogue.end(), [&](const BuildPlatform &p) { return p.Name == offered.Name; });
      if (it == catalogue.end())
        catalogue.push_back(offered);
    }
  return catalogue;
}

bool Hub::RemoveEngine(const std::string &name, std::string &error) {
  auto it = std::find_if(Engines.begin(), Engines.end(), [&](const Engine &e) { return e.Name == name; });
  if (it == Engines.end())
    return true;
  if (it->Installed) {
    std::error_code ec;
    fs::remove_all(it->Root, ec);
    if (ec) {
      error = "couldn't delete " + it->Root.string() + ": " + ec.message();
      return false;
    }
  }
  Engines.erase(it);
  Save();
  return true;
}

Engine *Hub::EngineFor(const ProjectEntry &project) {
  if (Engine *picked = FindEngine(project.Engine))
    return picked;
  Engine *newest = nullptr;
  for (Engine &e : Engines) {
    if (!e.Built())
      continue;
    if (!project.EngineVersion.empty() && e.Features.Version == project.EngineVersion)
      return &e;
    if (!newest || VersionLess(newest->Features.Version, e.Features.Version))
      newest = &e;
  }
  return newest;
}

// ---- Projects ----------------------------------------------------------------------------------

bool Hub::AddProject(const fs::path &file, std::string &error) {
  if (file.extension() != ".catproj") {
    error = "that isn't a project (a .catproj)";
    return false;
  }
  const fs::path absolute = fs::absolute(file);
  RemoveProject(absolute);
  Projects.insert(Projects.begin(), ReadProject(absolute));
  Save();
  return true;
}

void Hub::RemoveProject(const fs::path &file) {
  std::erase_if(Projects, [&](const ProjectEntry &p) { return p.File == file; });
  Save();
}

void Hub::RefreshProjects() {
  for (ProjectEntry &p : Projects) {
    ProjectEntry read = ReadProject(p.File);
    read.Engine = p.Engine;
    p = std::move(read);
  }
}

bool Hub::OpenProject(const ProjectEntry &project, std::string &error) {
  const Engine *engine = EngineFor(project);
  if (!engine) {
    error = "there's no engine installed to open it with (Engines: install one)";
    return false;
  }
  if (!engine->Built()) {
    error = engine->Name + " isn't built";
    return false;
  }
  // The editor finds its files (Resources, the script core, modules) from its working directory.
  if (!Process::Launch({engine->Editor().string(), project.File.string()}, engine->Root)) {
    error = "couldn't start " + engine->Editor().string();
    return false;
  }
  // (Most recently opened first.)
  auto it = std::find_if(Projects.begin(), Projects.end(), [&](const ProjectEntry &p) { return p.File == project.File; });
  if (it != Projects.end())
    std::rotate(Projects.begin(), it, it + 1);
  Save();
  return true;
}

bool Hub::CreateProject(const fs::path &parent, const std::string &name, const std::string &engineName,
                        const std::string &projectTemplate, std::string &error) {
  const Engine *engine = FindEngine(engineName);
  if (!engine || !engine->Built()) {
    error = "pick an engine that's built";
    return false;
  }
  if (!engine->Features.Has("Editor.NewProjectArgument")) {
    error = engine->Name + " can't make projects from CatHub (it hasn't Editor.NewProjectArgument): open it and use File > New Project";
    return false;
  }
  if (name.empty() || name.find_first_of("/\\:*?\"<>|") != std::string::npos) {
    error = "give it a name that can be a folder's";
    return false;
  }
  const fs::path file = parent / name / (name + ".catproj");
  std::error_code ec;
  if (fs::exists(parent / name, ec) && !fs::exists(file, ec)) {
    error = (parent / name).string() + " exists already";
    return false;
  }
  std::vector<std::string> args = {engine->Editor().string(), "--new-project", parent.string(), name};
  if (!projectTemplate.empty()) {
    if (!engine->Features.Has("Editor.ProjectTemplates")) {
      error = engine->Name + " has no project templates (Editor.ProjectTemplates): pick a newer engine";
      return false;
    }
    args.insert(args.end(), {"--template", projectTemplate});
  }
  if (!Process::Launch(args, engine->Root)) {
    error = "couldn't start " + engine->Editor().string();
    return false;
  }
  ProjectEntry project;
  project.File = file;
  project.Name = name;
  project.EngineVersion = engine->Features.Version;
  project.Engine = engine->Name;
  RemoveProject(file);
  Projects.insert(Projects.begin(), project);
  Save();
  return true;
}

// ---- Background work ---------------------------------------------------------------------------

void Hub::RunInBackground(const std::string &what, std::function<bool()> work) {
  if (m_Worker.joinable())
    m_Worker.join();
  {
    std::lock_guard lock(m_Mutex);
    m_BusyWith = what;
  }
  Log("---- " + what + " ----");
  m_Busy = true;
  m_Worker = std::thread([this, what, work = std::move(work)] {
    const bool ok = work();
    Log(ok ? what + ": done" : what + ": failed");
    m_Finished = true;
  });
}

void Hub::Update() {
  if (!m_Finished)
    return;
  m_Finished = false;
  if (m_Worker.joinable())
    m_Worker.join();
  std::optional<Engine> installed;
  {
    std::lock_guard lock(m_Mutex);
    installed.swap(m_Installed);
  }
  if (installed) {
    std::erase_if(Engines, [&](const Engine &e) { return e.Name == installed->Name; });
    Engines.push_back(std::move(*installed));
    Save();
  }
  for (Engine &e : Engines) {
    e.Features = ReadFeatures(e.Root);
    e.ReadBuildPlatforms();
  }
  m_Busy = false;
}

std::string Hub::BusyWith() {
  std::lock_guard lock(m_Mutex);
  return m_BusyWith;
}

void Hub::Log(const std::string &line) {
  std::lock_guard lock(m_Mutex);
  m_Log.push_back(line);
  if (m_Log.size() > 5000)
    m_Log.erase(m_Log.begin(), m_Log.begin() + 1000);
}

std::vector<std::string> Hub::GetLog() {
  std::lock_guard lock(m_Mutex);
  return m_Log;
}

void Hub::ClearLog() {
  std::lock_guard lock(m_Mutex);
  m_Log.clear();
}

} // namespace CatHub
