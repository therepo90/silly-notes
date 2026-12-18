#!/usr/bin/env bash
# Builds and starts SillyNotes. Usage: scripts/run.sh [debug|release] [app args, e.g. --data-dir /c/tmp/notes]
# Starting it twice opens two processes on the same notes; both stay in step (ADR 0003).
source "$(dirname "${BASH_SOURCE[0]}")/lib.sh"

CONFIG="${1:-release}"
shift || true
"$ROOT_DIR/scripts/build.sh" "$CONFIG"

BUILD_CONFIG="$([[ "$CONFIG" == debug ]] && echo Debug || echo Release)"
case "$PLATFORM" in
  windows) APP="$ROOT_DIR/build/windows/$BUILD_CONFIG/SillyNotes.exe" ;;
  macos) APP="$ROOT_DIR/build/macos/$BUILD_CONFIG/SillyNotes.app/Contents/MacOS/SillyNotes" ;;
esac

[[ -x "$APP" ]] || fail "Not found: $APP"
step "Start $APP"
"$APP" "$@" &
ok "SillyNotes started (pid $!)"