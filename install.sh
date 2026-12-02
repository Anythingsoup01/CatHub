#!/usr/bin/env bash
# ---------------------------------------------------------------------------------------------
# CatHub installer: builds CatHub and puts a `cathub` command, an icon and a desktop entry on
# your system. Run from a CatHub checkout it builds that checkout; otherwise it downloads one.
# The same script updates and reinstalls it.
#
#   ./install.sh                  install (or finish an install)          [default]
#   ./install.sh update           pull the latest source and rebuild
#   ./install.sh reinstall        rebuild from scratch (a clean build directory)
#   ./install.sh uninstall        remove the command, icon and desktop entry (--purge: the
#                                 downloaded source too; your settings and engines stay)
#   ./install.sh status           where it is, which commit, whether it's built
#   ./install.sh launcher         (re)install the command, icon and desktop entry only
#   ./install.sh deps             install the system packages it needs (asks for sudo)
#
# Without a copy at hand:
#   curl -fsSL https://raw.githubusercontent.com/Anythingsoup01/CatHub/main/install.sh | bash
#
# Options (or the environment variables after them):
#   --source DIR    where the source and build live      CATHUB_SOURCE (this checkout, else
#                                                         ~/.local/share/CatHub/Source)
#   --bin DIR       where `cathub` goes                   CATHUB_BIN    (~/.local/bin)
#   --repo URL      the repository (when downloading)     CATHUB_REPO
#   --branch NAME   the branch to follow                  CATHUB_BRANCH (main)
#   --debug         a debug build (default: release)
#   --jobs N        parallel build jobs (default: 75% of the cores)
#   --purge         (uninstall) also delete the downloaded source
# ---------------------------------------------------------------------------------------------
set -euo pipefail

DATA="${XDG_DATA_HOME:-$HOME/.local/share}"
CATHUB_BIN="${CATHUB_BIN:-$HOME/.local/bin}"
CATHUB_REPO="${CATHUB_REPO:-https://github.com/Anythingsoup01/CatHub}"
CATHUB_BRANCH="${CATHUB_BRANCH:-main}"
BUILD_TYPE="Release"
CORES="$(nproc 2>/dev/null || echo 4)"
JOBS=$(( CORES * 3 / 4 > 0 ? CORES * 3 / 4 : 1 )) # (the rest keep the computer usable)
PURGE=0
COMMAND="install"

# This checkout, when the script is in one (not when it came through curl: then $0 is "bash").
HERE=""
if [[ -n "${BASH_SOURCE[0]:-}" && -f "${BASH_SOURCE[0]}" ]]; then
  dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
  [[ -f "$dir/src/CatHub/Main.cpp" ]] && HERE="$dir"
fi
DOWNLOADED="$DATA/CatHub/Source" # (beside CatHub's Engines folder: never delete the whole of it)
CATHUB_SOURCE="${CATHUB_SOURCE:-${HERE:-$DOWNLOADED}}"

while [[ $# -gt 0 ]]; do
  case "$1" in
    install|update|reinstall|uninstall|status|deps|launcher) COMMAND="$1" ;;
    --source) CATHUB_SOURCE="$2"; shift ;;
    --bin) CATHUB_BIN="$2"; shift ;;
    --repo) CATHUB_REPO="$2"; shift ;;
    --branch) CATHUB_BRANCH="$2"; shift ;;
    --debug) BUILD_TYPE="Debug" ;;
    --jobs) JOBS="$2"; shift ;;
    --purge) PURGE=1 ;;
    -h|--help) sed -n '2,29p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
    *) echo "Unknown option: $1 (see --help)" >&2; exit 2 ;;
  esac
  shift
done

SOURCE="$CATHUB_SOURCE"
BUILD="$SOURCE/build"
COMMAND_FILE="$CATHUB_BIN/cathub"
SELF="$SOURCE/install.sh"
DESKTOP="$DATA/applications/CatHub.desktop"
ICON="$DATA/icons/hicolor/scalable/apps/cathub.svg"

say() { printf '\033[1;36m==>\033[0m %s\n' "$*"; }
warn() { printf '\033[1;33m==>\033[0m %s\n' "$*" >&2; }
fail() { printf '\033[1;31m==>\033[0m %s\n' "$*" >&2; exit 1; }

# ---- Dependencies ----------------------------------------------------------------------------

# The system packages, by distribution family. (GLFW and yaml-cpp are fetched when missing, but
# the system's build faster; GTK 3 is for the file dialogs.)
packages() {
  if command -v pacman >/dev/null; then
    echo "pacman -S --needed base-devel cmake git pkgconf glfw yaml-cpp mesa gtk3"
  elif command -v apt-get >/dev/null; then
    echo "apt-get install -y build-essential cmake git pkg-config libglfw3-dev libyaml-cpp-dev libgl-dev libgtk-3-dev"
  elif command -v dnf >/dev/null; then
    echo "dnf install -y gcc-c++ cmake git pkgconf glfw-devel yaml-cpp-devel mesa-libGL-devel gtk3-devel"
  elif command -v zypper >/dev/null; then
    echo "zypper install -y gcc-c++ cmake git pkg-config libglfw-devel yaml-cpp-devel Mesa-libGL-devel gtk3-devel"
  fi
}

check_tools() {
  local missing=()
  for tool in git cmake c++ pkg-config; do
    command -v "$tool" >/dev/null || missing+=("$tool")
  done
  if [[ ${#missing[@]} -gt 0 ]]; then
    warn "Missing: ${missing[*]}"
    local cmd; cmd="$(packages)"
    [[ -n "$cmd" ]] && warn "Install what CatHub needs with:  $SELF deps   (runs: sudo $cmd)"
    fail "Install those first."
  fi
  if ! pkg-config --exists gtk+-3.0 2>/dev/null; then
    warn "GTK 3 (its development files) isn't installed: the file dialogs need it."
    fail "Install it with:  $SELF deps"
  fi
  local want have
  want="$(grep -oE 'cmake_minimum_required\(VERSION [0-9.]+' "$SOURCE/CMakeLists.txt" 2>/dev/null | grep -oE '[0-9.]+$' || true)"
  have="$(cmake --version | head -1 | grep -oE '[0-9]+(\.[0-9]+)+')"
  if [[ -n "$want" && "$(printf '%s\n%s\n' "$want" "$have" | sort -V | head -1)" != "$want" ]]; then
    fail "CMake $have is older than the $want CatHub needs."
  fi
}

install_deps() {
  local cmd; cmd="$(packages)"
  [[ -z "$cmd" ]] && fail "I don't know this distribution's package manager: install a C++20 compiler, CMake, git, pkg-config, GLFW, yaml-cpp, OpenGL and GTK 3 yourself."
  say "Installing the system packages (sudo $cmd)"
  # shellcheck disable=SC2086
  sudo $cmd
  say "CatHub builds engines too: CatEngine's own packages come from its installer ('install.sh deps' in CatEngine)."
}

# ---- Source ----------------------------------------------------------------------------------

fetch() {
  [[ -f "$SOURCE/CMakeLists.txt" ]] && return
  command -v git >/dev/null || fail "git isn't installed: install it first."
  say "Downloading CatHub into $SOURCE"
  mkdir -p "$(dirname "$SOURCE")"
  git clone --branch "$CATHUB_BRANCH" "$CATHUB_REPO" "$SOURCE"
}

update_source() {
  [[ -d "$SOURCE/.git" ]] || fail "No CatHub checkout at $SOURCE: run the installer first."
  if [[ -n "$(git -C "$SOURCE" status --porcelain --untracked-files=no)" ]]; then
    fail "There are local changes in $SOURCE: commit or stash them first (git -C '$SOURCE' stash)."
  fi
  say "Updating the source ($CATHUB_BRANCH)"
  git -C "$SOURCE" fetch origin "$CATHUB_BRANCH"
  git -C "$SOURCE" checkout -q "$CATHUB_BRANCH"
  git -C "$SOURCE" merge --ff-only "origin/$CATHUB_BRANCH"
}

# ---- Build -----------------------------------------------------------------------------------

build() {
  check_tools
  say "Configuring ($BUILD_TYPE)"
  cmake -S "$SOURCE" -B "$BUILD" -DCMAKE_BUILD_TYPE="$BUILD_TYPE"
  say "Building with $JOBS jobs"
  cmake --build "$BUILD" -j "$JOBS"
}

# ---- The command, icon and desktop entry -----------------------------------------------------

install_launcher() {
  [[ -x "$BUILD/CatHub" ]] || fail "CatHub isn't built yet ($BUILD/CatHub): run '$SELF install'."
  mkdir -p "$CATHUB_BIN" "$(dirname "$DESKTOP")" "$(dirname "$ICON")"
  # (A copy: it needs nothing from its build folder, so the checkout can move or go.)
  install -m 755 "$BUILD/CatHub" "$COMMAND_FILE"
  cat > "$ICON" <<'EOF'
<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64">
  <rect width="64" height="64" rx="14" fill="#232323"/>
  <path d="M13 31 L16 9 L29 20 Z M51 31 L48 9 L35 20 Z" fill="#2196F3"/>
  <circle cx="32" cy="35" r="19" fill="#2196F3"/>
  <circle cx="24.5" cy="33" r="3" fill="#191919"/>
  <circle cx="39.5" cy="33" r="3" fill="#191919"/>
</svg>
EOF
  cat > "$DESKTOP" <<EOF
[Desktop Entry]
Type=Application
Name=CatHub
Comment=Install CatEngine versions and open projects with them
Exec=$COMMAND_FILE
Icon=cathub
Terminal=false
Categories=Development;Game;
StartupWMClass=CatHub
EOF
  command -v update-desktop-database >/dev/null && update-desktop-database -q "$(dirname "$DESKTOP")" 2>/dev/null || true
  command -v gtk-update-icon-cache >/dev/null && gtk-update-icon-cache -q -t "$DATA/icons/hicolor" 2>/dev/null || true
  say "Installed: run 'cathub' (or CatHub from your applications menu)"
  case ":$PATH:" in
    *":$CATHUB_BIN:"*) ;;
    *) warn "$CATHUB_BIN isn't on your PATH: add  export PATH=\"$CATHUB_BIN:\$PATH\"  to your shell's profile." ;;
  esac
  command -v cmake >/dev/null && command -v git >/dev/null ||
    warn "CatHub needs git and CMake when it runs (to install engines): install them too."
}

status() {
  if [[ ! -f "$SOURCE/CMakeLists.txt" ]]; then
    echo "Source:   none (would go in $SOURCE)"
  elif [[ -d "$SOURCE/.git" ]]; then
    echo "Source:   $SOURCE ($(git -C "$SOURCE" rev-parse --abbrev-ref HEAD) @ $(git -C "$SOURCE" log -1 --format='%h %s'))"
  else
    echo "Source:   $SOURCE"
  fi
  if [[ -x "$BUILD/CatHub" ]]; then
    echo "Built:    $BUILD/CatHub ($(date -r "$BUILD/CatHub" '+%Y-%m-%d %H:%M'))"
  else
    echo "Built:    no"
  fi
  if [[ -x "$COMMAND_FILE" ]]; then
    local note=""
    [[ -x "$BUILD/CatHub" ]] && ! cmp -s "$BUILD/CatHub" "$COMMAND_FILE" && note=" (older than the build: '$SELF launcher')"
    echo "Command:  $COMMAND_FILE$note"
  else
    echo "Command:  not installed"
  fi
  if [[ -d "$SOURCE/.git" ]] && git -C "$SOURCE" fetch -q origin "$CATHUB_BRANCH" 2>/dev/null; then
    local behind; behind="$(git -C "$SOURCE" rev-list --count "HEAD..origin/$CATHUB_BRANCH")"
    [[ "$behind" -gt 0 ]] && echo "Updates:  $behind new commit(s): '$SELF update'" || echo "Updates:  up to date"
  fi
}

uninstall() {
  rm -f "$COMMAND_FILE" "$DESKTOP" "$ICON"
  say "Removed the 'cathub' command, its icon and the desktop entry"
  if [[ "$PURGE" -eq 1 ]]; then
    # Only a source this script downloaded: never a checkout of yours.
    if [[ "$SOURCE" == "$DOWNLOADED" && -d "$SOURCE" ]]; then
      rm -rf "$SOURCE"
      say "Removed $SOURCE"
    else
      echo "Left $SOURCE alone: it's your checkout, not one the installer downloaded."
    fi
  fi
  echo "Your settings (~/.config/CatHub) and installed engines ($DATA/CatHub/Engines) are still there."
}

case "$COMMAND" in
  deps) install_deps ;;
  install) fetch; build; install_launcher ;;
  update) update_source; build; install_launcher ;;
  reinstall)
    fetch
    say "Removing the old build"
    rm -rf "$BUILD"
    build
    install_launcher
    ;;
  uninstall) uninstall ;;
  status) status ;;
  launcher) install_launcher ;;
esac
