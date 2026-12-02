#include "CatHub/Paths.h"

#include <cstdlib>

namespace CatHub {

namespace {
fs::path Env(const char *name) {
  const char *value = std::getenv(name);
  return value && *value ? fs::path(value) : fs::path();
}
} // namespace

fs::path HomeDirectory() {
#if defined(_WIN32)
  return Env("USERPROFILE");
#else
  fs::path home = Env("HOME");
  return home.empty() ? fs::path(".") : home;
#endif
}

fs::path ConfigDirectory() {
#if defined(_WIN32)
  return Env("APPDATA") / "CatHub";
#else
  const fs::path xdg = Env("XDG_CONFIG_HOME");
  return (xdg.empty() ? HomeDirectory() / ".config" : xdg) / "CatHub";
#endif
}

fs::path DataDirectory() {
#if defined(_WIN32)
  return Env("APPDATA") / "CatHub";
#else
  const fs::path xdg = Env("XDG_DATA_HOME");
  return (xdg.empty() ? HomeDirectory() / ".local/share" : xdg) / "CatHub";
#endif
}

fs::path EnginesDirectory() { return DataDirectory() / "Engines"; }

} // namespace CatHub
