#pragma once

#include <filesystem>

namespace CatHub {

namespace fs = std::filesystem;

// Where CatHub keeps things:
//   Linux    config  $XDG_CONFIG_HOME/CatHub (~/.config/CatHub)
//            data    $XDG_DATA_HOME/CatHub (~/.local/share/CatHub): Engines/<version>/
//   Windows  both    %APPDATA%\CatHub
fs::path ConfigDirectory();
fs::path DataDirectory();
fs::path EnginesDirectory(); // <data>/Engines
fs::path HomeDirectory();

} // namespace CatHub
