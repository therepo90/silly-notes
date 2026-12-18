#!/usr/bin/env bash
# Downloads the dependencies into deps/ (ADR 0002). Skips what is already there.
# Usage: scripts/deps.sh
source "$(dirname "${BASH_SOURCE[0]}")/lib.sh"

DEPS_DIR="$ROOT_DIR/deps"
DOWNLOADS_DIR="$DEPS_DIR/downloads"
PY_DIR="$DEPS_DIR/.python"

# Official Qt binaries from the online installer's repository (no Qt account needed). Checksums come from
# download.qt.io; the files from a mirror (download.qt.io redirects to mirrors that are not always reachable).
QT_VERSION="6.11.3"
QT_DIR="$DEPS_DIR/qt-$QT_VERSION-msvc2022_64"
QT_PATH="online/qtsdkrepository/windows_x86/desktop/qt6_6113/qt6_6113_msvc2022_64"
QT_MIRRORS=("https://download.qt.io/" "https://ftp.fau.de/qtproject/" "https://qt.mirror.constant.com/")
QT_STAMP="6.11.3-0-202610220312"
QT_SUFFIX="Windows-Windows_11_24H2-MSVC2022-Windows-Windows_11_24H2-X86_64.7z"
# module name | package directory | file that shows it is unpacked
QT_MODULES=(
  "qtbase|qt.qt6.6113.win64_msvc2022_64|bin/Qt6Core.dll"
  "qtsvg|qt.qt6.6113.win64_msvc2022_64|bin/Qt6Svg.dll"
  "qtmultimedia|qt.qt6.6113.addons.qtmultimedia.win64_msvc2022_64|bin/Qt6Multimedia.dll"
)

# Qlementine source release (MIT), built by our CMake (ADR 0006).
QLEMENTINE_VERSION="1.6.0"
QLEMENTINE_DIR="$DEPS_DIR/qlementine-$QLEMENTINE_VERSION"
QLEMENTINE_URL="https://github.com/oclero/qlementine/archive/refs/tags/v$QLEMENTINE_VERSION.zip"
QLEMENTINE_SHA256="25281a6b673c95716b5ded7a612db3ec7958203581091d0f3db74d83e8937065"

[[ "$PLATFORM" == windows ]] || fail "Only Windows is scripted so far; macOS dependencies are not set up yet"
start_log deps
mkdir -p "$DOWNLOADS_DIR"

# HTTPS is intercepted on the owner's machine; --ca-native makes curl trust the Windows certificate store.
download() { curl --fail --location --silent --show-error --ca-native --connect-timeout 15 --output "$2" "$1"; }

# Python with py7zr extracts the .7z Qt archives (Windows' own tar cannot read LZMA).
python_tools() {
  if [[ ! -x "$PY_DIR/Scripts/python.exe" ]]; then
    run "Create Python venv for extraction" py -3 -m venv "$PY_DIR" >&2
    run "Install py7zr" "$PY_DIR/Scripts/python.exe" -m pip install --quiet --disable-pip-version-check py7zr >&2
  fi
  echo "$PY_DIR/Scripts/python.exe"
}

for module in "${QT_MODULES[@]}"; do
  IFS='|' read -r name package marker <<<"$module"
  if [[ -f "$QT_DIR/$marker" ]]; then
    ok "Qt $name already in $QT_DIR"
    continue
  fi
  archive="$QT_STAMP$name-$QT_SUFFIX"
  file="$DOWNLOADS_DIR/$name.7z"
  expected="$(curl --fail --silent --location --ca-native "https://download.qt.io/$QT_PATH/$package/$archive.sha1" | cut -c1-40)"
  [[ ${#expected} -eq 40 ]] || fail "No checksum for Qt $name"
  fetched=false
  for mirror in "${QT_MIRRORS[@]}"; do
    step "Download Qt $name from $mirror"
    if download "$mirror$QT_PATH/$package/$archive" "$file" >>"$LOG_FILE" 2>&1 &&
      [[ "$(sha1sum "$file" | cut -d' ' -f1)" == "$expected" ]]; then
      fetched=true
      break
    fi
  done
  $fetched || fail "Could not download Qt $name with a matching checksum"
  ok "Qt $name checksum verified"
  python="$(python_tools)"
  run "Extract Qt $name" "$python" -I -c 'import py7zr, sys; py7zr.SevenZipFile(sys.argv[1]).extractall(sys.argv[2])' \
    "$file" "$QT_DIR"
done

if [[ -d "$QLEMENTINE_DIR" ]]; then
  ok "Qlementine already in $QLEMENTINE_DIR"
else
  run "Download Qlementine $QLEMENTINE_VERSION" download "$QLEMENTINE_URL" "$DOWNLOADS_DIR/qlementine.zip"
  [[ "$(sha256sum "$DOWNLOADS_DIR/qlementine.zip" | cut -d' ' -f1)" == "$QLEMENTINE_SHA256" ]] ||
    fail "Qlementine archive checksum mismatch"
  ok "Qlementine checksum verified"
  python="$(python_tools)"
  run "Extract Qlementine" "$python" -I -m zipfile -e "$DOWNLOADS_DIR/qlementine.zip" "$DEPS_DIR"
fi

ok "Dependencies ready in deps/"