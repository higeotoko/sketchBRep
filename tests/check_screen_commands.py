"""Every entrance of the screen has its command (docs/lanes/mcpgap1.md; the owner: 「AI が MCP だけで全部を動かせる事」).

Holds the entrances read from src/app (tools/survey/screen_entries.py) against tests/data/screen_commands.tsv, and the
commands named there against what the program has (sbr_cli --schema-app):

    python3 tests/check_screen_commands.py <repo> <sbr_cli>
    python3 tests/check_screen_commands.py <repo> <sbr_cli> --add    writes a row 「？」 per new entrance, takes the gone ones out

Fails on: an entrance that is not in the table, a row whose entrance is gone, a command or an argument the program does not
have, and 「画面だけ」 without its reason.
"""
import json
import pathlib
import subprocess
import sys

ONLY = "画面だけ："
repo, cli = pathlib.Path(sys.argv[1]), sys.argv[2]
sys.dont_write_bytecode = True
sys.path.insert(0, str(repo / "tools/survey"))
import screen_entries  # noqa: E402

table = repo / "tests/data/screen_commands.tsv"
lines = table.read_text(encoding="utf-8").splitlines()
head = [line for line in lines if line.startswith("#")]
rows, wrong = {}, []
for number, line in enumerate(lines, 1):
    if not line or line.startswith("#"):
        continue
    cells = line.split("\t")
    if len(cells) != 4 or not all(cells):
        wrong.append(f"{number} 行目：ファイル・種類・字・命令の 4 つがタブで並んでいません")
        continue
    if tuple(cells[:3]) in rows:
        wrong.append(f"{number} 行目：同じ入口が 2 行あります：{cells[0]} {cells[2]}")
    rows[tuple(cells[:3])] = (cells[3], number)

entries = screen_entries.entries(repo)
used, new = set(), []
for (name, kind, words), line in entries.items():
    row = next((k for k in ((name, kind, words), ("*", kind, words)) if k in rows), None)
    if row:
        used.add(row)
    else:
        new.append((name, kind, words))
        wrong.append(f"src/app/{name}:{line} の入口「{words}」（{kind}）が表にありません。同じ事をする命令を表に書くか、"
                     f"わざと画面だけなら「{ONLY}訳」と書きます（--add で行の形だけ作れます）")
for key, (_, number) in rows.items():
    if key not in used:
        wrong.append(f"{number} 行目：もう画面に無い入口です：{key[0]}「{key[2]}」（字が変わったのなら、新しい字に直します）")

schema = json.loads(subprocess.run([cli, "--schema-app"], capture_output=True, check=True).stdout)
commands = {c["name"]: c["input_schema"].get("properties", {}) for c in schema}
for (name, _, words), (said, number) in rows.items():
    if said.startswith(ONLY):
        if len(said) < len(ONLY) + 6:
            wrong.append(f"{number} 行目：「画面だけ」の訳がありません：{name}「{words}」")
        continue
    for one in said.split(", "):
        command, _, argument = one.partition(".")
        if command not in commands:
            wrong.append(f"{number} 行目：無い命令です：{one}")
        elif argument and argument not in commands[command]:
            wrong.append(f"{number} 行目：{command} に無い欄です：{argument}")

if "--add" in sys.argv[3:]:
    kept = [(k, v[0]) for k, v in rows.items() if k in used] + [(k, "？") for k in new]
    table.write_text("\n".join(head + ["\t".join([*k, v]) for k, v in sorted(kept)]) + "\n", encoding="utf-8")
    print(f"{len(new)} 行を足し、{len(rows) - len(used)} 行を外しました")
    sys.exit(0)

for line in wrong:
    print(line)
only = sum(said.startswith(ONLY) for said, _ in rows.values())
print(f"入口 {len(entries)}・表 {len(rows)} 行（命令のある物 {len(rows) - only}・わざと画面だけ {only}）・命令 {len(commands)}・違い {len(wrong)}")
sys.exit(1 if wrong else 0)
