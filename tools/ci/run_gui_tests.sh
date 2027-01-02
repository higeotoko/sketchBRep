#!/bin/bash
# The GUI tests side by side, each on a display of its own (tests/GuiSlots.cmake, docs/lanes/guisplit1.md).
#   cmake -S . -B build -DSBR_GUI_SLOTS=8 ... && cmake --build build
#   tools/ci/run_gui_tests.sh build [more ctest arguments]
# SBR_GUI_JOBS: how many at once (default: the number of processors).
set -u
build=${1:?build folder}
shift
slots=$(sed -n 's/^SBR_GUI_SLOTS:[A-Z]*=//p' "$build/CMakeCache.txt")
if [ "${slots:-1}" -le 1 ]; then
  echo "configure with -DSBR_GUI_SLOTS=8 (now: ${slots:-not set})" >&2
  exit 2
fi
root=/tmp/sbr-gui
servers=()
stop() { [ ${#servers[@]} -eq 0 ] || kill "${servers[@]}" 2>/dev/null; wait 2>/dev/null; }
trap stop EXIT
# The servers started together each try to make this folder, and the ones that lose stop (lane struct1).
[ -d /tmp/.X11-unix ] || mkdir -m 1777 /tmp/.X11-unix
for ((k = 1; k <= slots; ++k)); do
  mkdir -p "$root/$k/home" "$root/$k/tmp" "$root/$k/run"
  chmod 700 "$root/$k/run"
  Xvfb ":$((90 + k))" -screen 0 1600x1000x24 -nolisten tcp >"$root/$k/xvfb.log" 2>&1 &
  servers+=($!)
done
for ((k = 1; k <= slots; ++k)); do
  for ((i = 0; i < 100; ++i)); do
    [ -S "/tmp/.X11-unix/X$((90 + k))" ] && break
    sleep 0.1
  done
  if ! kill -0 "${servers[k - 1]}" 2>/dev/null || [ ! -S "/tmp/.X11-unix/X$((90 + k))" ]; then
    echo "Xvfb :$((90 + k)) did not start:" >&2
    cat "$root/$k/xvfb.log" >&2
    exit 2
  fi
done
# Mesa's software OpenGL takes a thread per processor in every test; side by side they only get in each other's way.
export LP_NUM_THREADS=${LP_NUM_THREADS:-1}
ctest --test-dir "$build" --output-on-failure -L gui -j "${SBR_GUI_JOBS:-$(nproc)}" "$@"
