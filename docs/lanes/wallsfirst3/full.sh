#!/bin/bash
# 壁と窓・戸だけの家を描き（draw.py）、申請図まで通す（run1.py）。full.sh l|c|w sbr_cli 作業フォルダ（空の物）
here=$(cd "$(dirname "$0")" && pwd); export SBR=$(realpath "$2") OUT=$(mkdir -p "$3" && realpath "$3"); cd "$OUT" || exit 1
python3 "$here/draw.py" "$1" || exit 1
(setsid python3 "$here/mcpd.py" serve "$1" "$OUT/$1_walls.sbr" >/dev/null 2>&1 &)
for i in $(seq 100); do [ -S "$1.sock" ] && break; sleep .2; done
python3 "$here/run1.py" "$1" site shell frame equip mat out look sheets; python3 "$here/mcpd.py" "$1" quit
