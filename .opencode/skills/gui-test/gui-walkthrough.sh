#!/usr/bin/env bash
# gui-test skill: register, build, run, and remove a temporary GUI walkthrough
# suite that drives the real main window under Xvfb (xcb, not offscreen).
#
#   gui-walkthrough.sh start <driver>            copy the template, register it
#   gui-walkthrough.sh run <driver> [out] [fn…]  build, run under Xvfb, report
#   gui-walkthrough.sh clean                     delete the suite, unregister it
#
# <driver> is a Qt Test driver list in crates/pictura-app/cpp/tests/CMakeLists.txt
# (PICTURA_QT_TEST_DRIVER_<driver>: type, layers, paint, ...). Run from the
# repository root. Heavy commands go through scripts/with-build-lock.sh.
# Optional: PICTURA_GUI_TEST_MEMORY_MAX=4G runs the build inside a
# `systemd-run --user --scope` memory cap (low-RAM hosts).
set -euo pipefail

SKILL_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(git rev-parse --show-toplevel)"
TESTS="$ROOT/crates/pictura-app/cpp/tests"
SUITE=tst_gui_walkthrough
SOURCE="$TESTS/$SUITE.cpp"
CMAKELISTS="$TESTS/CMakeLists.txt"
cd "$ROOT"

die() { echo "gui-walkthrough: $*" >&2; exit 1; }

capped() {
  if [[ -n "${PICTURA_GUI_TEST_MEMORY_MAX:-}" ]]; then
    systemd-run --user --scope -q -p "MemoryMax=$PICTURA_GUI_TEST_MEMORY_MAX" \
      -p "MemorySwapMax=$PICTURA_GUI_TEST_MEMORY_MAX" "$@"
  else
    "$@"
  fi
}

need_driver() {
  [[ -n "${1:-}" ]] || die "name a driver (see PICTURA_QT_TEST_DRIVER_* in $CMAKELISTS)"
  grep -q "^set(PICTURA_QT_TEST_DRIVER_$1\$" "$CMAKELISTS" \
    || die "no driver list PICTURA_QT_TEST_DRIVER_$1"
}

check_tools() {
  local missing=()
  command -v xvfb-run >/dev/null || missing+=("xvfb-run (Fedora: xorg-x11-server-Xvfb; Debian: xvfb)")
  command -v xauth >/dev/null || missing+=("xauth (Fedora: xorg-x11-xauth; Debian: xauth)")
  local qmake plugin
  qmake=$(command -v qmake6 || command -v qmake || true)
  plugin=${qmake:+$("$qmake" -query QT_INSTALL_PLUGINS)/platforms/libqxcb.so}
  if [[ -z "$plugin" || ! -e "$plugin" ]]; then
    missing+=("the Qt xcb plugin (Fedora: qt6-qtbase-gui; Debian: libqt6gui6)")
  elif ldd "$plugin" | grep -q "not found"; then
    missing+=("libraries of $plugin: $(ldd "$plugin" | awk '/not found/ {print $1}' | tr '\n' ' ')(libxcb-cursor: Fedora xcb-util-cursor, Debian libxcb-cursor0)")
  fi
  ((${#missing[@]} == 0)) || die "missing: ${missing[*]}"
}

cmd_start() {
  need_driver "${1:-}"
  [[ -e "$SOURCE" ]] && die "$SOURCE already exists; edit it or run clean first"
  cp "$SKILL_DIR/walkthrough_template.cpp" "$SOURCE"
  sed -i "/^set(PICTURA_QT_TEST_DRIVER_$1\$/a\\    $SUITE" "$CMAKELISTS"
  echo "gui-walkthrough: wrote $SOURCE and registered it in driver '$1'"
}

cmd_run() {
  need_driver "${1:-}"
  local driver=$1 out=${2:-} ; shift $(( $# >= 2 ? 2 : 1 ))
  [[ -e "$SOURCE" ]] || die "no $SOURCE; run start first"
  check_tools
  out=${out:-$(mktemp -d -t pictura-gui-XXXXXX)}
  mkdir -p "$out"
  capped bash scripts/with-build-lock.sh -- bash -c \
    "cmake -S . -B build -G Ninja >/dev/null && cmake --build build --target pictura tst_driver_$driver"
  local log="$out/walkthrough.log" status=0
  WALKTHROUGH_DIR="$out" QT_QPA_PLATFORM=xcb QT_SCALE_FACTOR=1 \
    timeout "${PICTURA_GUI_TEST_TIMEOUT:-600}" \
    xvfb-run -a -s "-screen 0 1920x1080x24" \
    "./build/crates/pictura-app/cpp/tests/tst_driver_$driver" --suite "$SUITE" "$@" \
    >"$log" 2>&1 || status=$?
  grep -E "STEP (OK|FAIL)|^(PASS|FAIL!)|QFATAL|Totals" "$log" || true
  echo "gui-walkthrough: screenshots and log in $out (exit $status)"
  ls "$out"/*.png 2>/dev/null | sed 's/^/  /'
  return "$status"
}

cmd_clean() {
  rm -f "$SOURCE"
  sed -i "/^    $SUITE\$/d" "$CMAKELISTS"
  if [[ -d build ]]; then
    capped bash scripts/with-build-lock.sh -- cmake -S . -B build -G Ninja >/dev/null
  fi
  git status --short -- "$TESTS"
  echo "gui-walkthrough: removed $SUITE"
}

case "${1:-}" in
  start) shift; cmd_start "$@" ;;
  run) shift; cmd_run "$@" ;;
  clean) shift; cmd_clean ;;
  *) sed -n '2,13p' "$0"; exit 2 ;;
esac
