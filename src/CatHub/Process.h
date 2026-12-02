#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace CatHub {

// Programs CatHub runs: git, cmake, curl, and the engines' editors.
class Process {
public:
  // Runs `args` (args[0] from the PATH; no shell) in `directory`, waiting; what it printed (both
  // streams) goes to `output`. Its exit code, -1 if it couldn't start.
  static int Run(const std::vector<std::string> &args, std::string &output, const std::filesystem::path &directory = {});
  // The same, each line it prints passed to `line` as it comes (a build's log).
  static int Stream(const std::vector<std::string> &args, const std::function<void(const std::string &)> &line,
                    const std::filesystem::path &directory = {});
  // Starts `args` in `directory` on its own: not waited for, and still running when CatHub
  // closes. False if it couldn't start.
  static bool Launch(const std::vector<std::string> &args, const std::filesystem::path &directory);
};

} // namespace CatHub
