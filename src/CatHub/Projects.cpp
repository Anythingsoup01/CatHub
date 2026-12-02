#include "CatHub/Hub.h"

#include <yaml-cpp/yaml.h>

namespace CatHub {

ProjectEntry ReadProject(const fs::path &file) {
  ProjectEntry project;
  project.File = file;
  project.Name = file.stem().string();
  std::error_code ec;
  if (!fs::is_regular_file(file, ec)) {
    project.Missing = true;
    return project;
  }
  project.Modified = fs::last_write_time(file, ec);
  try {
    const YAML::Node node = YAML::LoadFile(file.string())["Project"];
    if (node) {
      project.Name = node["Name"].as<std::string>(project.Name);
      project.EngineVersion = node["EngineVersion"].as<std::string>("");
    }
  } catch (const std::exception &) {
    // (named after its file)
  }
  return project;
}

} // namespace CatHub
