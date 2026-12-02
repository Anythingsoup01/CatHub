#include "CatHub/Hub.h"

#include <yaml-cpp/yaml.h>

#include <cctype>
#include <fstream>

namespace CatHub {

bool EngineFeatures::Has(const std::string &id) const {
  for (const FeatureGroup &group : Groups)
    for (const Feature &feature : group.Features)
      if (feature.Id == id)
        return true;
  return false;
}

fs::path Engine::Editor() const {
#if defined(_WIN32)
  const fs::path release = Root / "build/CatEditor/Release/CatEditor.exe";
  return fs::exists(release) ? release : Root / "build/CatEditor/CatEditor.exe";
#else
  return Root / "build/CatEditor/CatEditor";
#endif
}

bool Engine::Built() const {
  std::error_code ec;
  return fs::is_regular_file(Editor(), ec);
}

fs::path Engine::BuildPlatformsFolder() const { return Root / "build" / "BuildPlatforms"; }

BuildPlatform *Engine::FindBuildPlatform(const std::string &name) {
  for (BuildPlatform &p : BuildPlatforms)
    if (p.Name == name)
      return &p;
  return nullptr;
}

void Engine::ReadBuildPlatforms() {
  BuildPlatforms.clear();
  const fs::path file = BuildPlatformsFolder() / "BuildPlatforms.yaml";
  std::error_code ec;
  if (!fs::exists(file, ec))
    return;
  try {
    for (const auto &e : YAML::LoadFile(file.string())["BuildPlatforms"]) {
      BuildPlatform p;
      p.Name = e["Name"].as<std::string>("");
      p.Repository = e["Repository"].as<std::string>("");
      p.Ref = e["Ref"].as<std::string>("");
      p.Commit = e["Commit"].as<std::string>("");
      p.Visible = e["Visible"].as<bool>(true);
      p.Built = fs::exists(BuildPlatformsFolder() / p.Name / "bin" / (p.Name + ".catbuild"), ec);
      if (!p.Name.empty())
        BuildPlatforms.push_back(std::move(p));
    }
  } catch (const std::exception &) {
    // (none, until it's written again)
  }
}

bool Engine::WriteBuildPlatforms() const {
  YAML::Emitter out;
  out << YAML::Comment("Written by CatHub: the build platforms installed with this engine. The editor shows those that "
                       "are Visible (File > Build).");
  out << YAML::BeginMap << YAML::Key << "BuildPlatforms" << YAML::Value << YAML::BeginSeq;
  for (const BuildPlatform &p : BuildPlatforms)
    out << YAML::Flow << YAML::BeginMap << YAML::Key << "Name" << YAML::Value << p.Name << YAML::Key << "Repository"
        << YAML::Value << p.Repository << YAML::Key << "Ref" << YAML::Value << p.Ref << YAML::Key << "Commit"
        << YAML::Value << p.Commit << YAML::Key << "Visible" << YAML::Value << p.Visible << YAML::EndMap;
  out << YAML::EndSeq << YAML::EndMap;
  std::error_code ec;
  fs::create_directories(BuildPlatformsFolder(), ec);
  std::ofstream file(BuildPlatformsFolder() / "BuildPlatforms.yaml");
  file << out.c_str() << "\n";
  return (bool)file;
}

std::string VersionFromRef(const std::string &ref) {
  const bool tagged = ref.size() > 1 && (ref[0] == 'v' || ref[0] == 'V') && std::isdigit((unsigned char)ref[1]);
  return Slug(tagged ? ref.substr(1) : ref);
}

std::string Slug(const std::string &text) {
  std::string out;
  for (unsigned char c : text) {
    if (std::isalnum(c) || c == '.')
      out += (char)std::tolower(c);
    else if (!out.empty() && out.back() != '-')
      out += '-';
  }
  while (!out.empty() && (out.back() == '-' || out.back() == '.'))
    out.pop_back();
  while (!out.empty() && out.front() == '.')
    out.erase(out.begin());
  return out;
}

std::string InstallName(const std::string &version, const std::string &label) {
  const std::string v = Slug(version), l = Slug(label);
  return l.empty() ? v : v.empty() ? l : v + "-" + l;
}

EngineFeatures ReadFeatures(const fs::path &engineRoot) {
  EngineFeatures features;
  const fs::path file = engineRoot / "Features.yaml";
  if (!fs::exists(file)) {
    features.Error = "it has no Features.yaml (older than CatHub)";
    return features;
  }
  try {
    const YAML::Node root = YAML::LoadFile(file.string());
    features.Version = root["Version"].as<std::string>("");
    features.ScriptAPI = root["ScriptAPI"].as<int>(0);
    features.BuildPlatformAPI = root["BuildPlatformAPI"].as<int>(0);
    for (const auto &e : root["BuildPlatforms"]) {
      BuildPlatform p;
      p.Name = e["Name"].as<std::string>("");
      p.Repository = e["Repository"].as<std::string>("");
      p.Ref = e["Ref"].as<std::string>("");
      p.Description = e["Description"].as<std::string>("");
      if (!p.Name.empty() && !p.Repository.empty())
        features.BuildPlatforms.push_back(std::move(p));
    }
    for (const auto &group : root["Features"]) {
      FeatureGroup g{group.first.as<std::string>(), {}};
      for (const auto &f : group.second)
        g.Features.push_back({f["Id"].as<std::string>(""), f["Description"].as<std::string>("")});
      features.Groups.push_back(std::move(g));
    }
    features.Loaded = true;
  } catch (const std::exception &e) {
    features.Error = std::string("Features.yaml didn't read: ") + e.what();
  }
  return features;
}

bool VersionLess(const std::string &a, const std::string &b) {
  size_t i = 0, j = 0;
  while (i < a.size() && j < b.size()) {
    if (std::isdigit((unsigned char)a[i]) && std::isdigit((unsigned char)b[j])) {
      size_t ei = i, ej = j;
      while (ei < a.size() && std::isdigit((unsigned char)a[ei]))
        ++ei;
      while (ej < b.size() && std::isdigit((unsigned char)b[ej]))
        ++ej;
      const unsigned long long na = std::stoull(a.substr(i, ei - i)), nb = std::stoull(b.substr(j, ej - j));
      if (na != nb)
        return na < nb;
      i = ei, j = ej;
    } else {
      if (a[i] != b[j])
        return a[i] < b[j];
      ++i, ++j;
    }
  }
  return a.size() - i < b.size() - j;
}

} // namespace CatHub
