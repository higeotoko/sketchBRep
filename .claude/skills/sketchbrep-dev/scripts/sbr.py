"""SketchBRep development helper: build / test / package / verify / ci / record / install, with short output.

Run from anywhere with the bundled Python, e.g.
  python -I .claude/skills/sketchbrep-dev/scripts/sbr.py test core --filter 'FoundationMat.*'
Full logs go to a temp folder; the summary prints their path when something fails.
Paths for this PC are in CONFIG; adjust them on another machine.
"""
from __future__ import annotations

import argparse
import datetime as dt
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path
import ctypes

# docs/336: a failure's details can hold characters the console's code page (cp932) has not (a test's own output read
# as bytes); printing them must not stop the run before the result line.
for _stream in (sys.stdout, sys.stderr):
    try:
        _stream.reconfigure(errors="replace")
    except (AttributeError, ValueError):
        pass

HERE = Path(__file__).resolve().parent
CONFIG = {
    "repo": Path(os.environ.get("SBR_REPO", HERE.parents[3])),
    "cmake": Path(r"C:\Users\enomo\Documents\Codex\sbr-build-env\Library\bin\cmake.exe"),
    "vcvars": Path(r"C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"),
    "dll_paths": [
        Path(r"C:\Users\enomo\Documents\Codex\2026-11-04\higeotoko-sketchbrep-claude-sketchbrep-modeler-spec\work\Library\bin"),
        Path(r"C:\Users\enomo\Documents\Codex\sbr-build-env\Library\bin"),
    ],
    # Delivery folder (not in Git): outputs\ for ZIPs and samples, work\ for extraction and temp.
    "delivery": Path(os.environ.get("SBR_DELIVERY_ROOT", r"C:\Users\enomo\Documents\Codex\2026-11-04\files-pasted-by-the-user-codex")),
    "runtime": Path(r"C:\Users\enomo\Documents\Codex\2026-11-04\higeotoko-sketchbrep-claude-sketchbrep-modeler-spec\work\timber-refinement-portable"),
    "dumpbin": Path(r"C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Tools\MSVC\14.44.35207\bin\Hostx64\x64\dumpbin.exe"),
    "github": "higeotoko/sketchBRep",
    "branch": "claude/sketchbrep-modeler-spec-4wnp0b",
    # docs/245: where the MCP client starts the app from (the owner's choice B, 2026-11-22).
    "install_dest": Path(os.environ.get("SBR_INSTALL_DEST", r"C:\Apps\SketchBrep")),
}
DEFAULT_TARGETS = ["sbr_core_tests", "sbr_cli", "sbr_gui_tests", "SketchBRep", "sbr_mcp", "sbr_phase0"]
# docs/374: lanes (git worktrees on lane/<name> branches) beside the main checkout, each with its own build, logs and
# test temp. The main checkout keeps the old places.
MAIN_REPO = Path(r"C:\Users\enomo\Documents\Codex\2026-11-04\higeotoko-sketchbrep-claude-sketchbrep-modeler-spec\work\sketchBRep")
LANES_DIR = MAIN_REPO.parent / "sketchBRep-lanes"
IS_LANE = CONFIG["repo"].resolve() != MAIN_REPO.resolve()
SUFFIX = f"-{CONFIG['repo'].name}" if IS_LANE else ""
LOGS = Path(tempfile.gettempdir()) / f"sbr-logs{SUFFIX}"
LOGS.mkdir(exist_ok=True)


def decode(data: bytes) -> str:
    for enc in ("utf-8", "cp932"):
        try:
            return data.decode(enc)
        except UnicodeDecodeError:
            pass
    return data.decode("utf-8", errors="replace")


def env_with_dlls() -> dict:
    env = os.environ.copy()
    env["PATH"] = os.pathsep.join(str(p) for p in CONFIG["dll_paths"]) + os.pathsep + env.get("PATH", "")
    return env


def run(cmd, log: Path, cwd=None, env=None, timeout=None) -> tuple[int, str]:
    proc = subprocess.run(cmd, cwd=cwd, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=timeout)
    text = decode(proc.stdout)
    log.write_text(text, encoding="utf-8")
    return proc.returncode, text


def head(short=True) -> str:
    args = ["git", "rev-parse", "--short=7" if short else "--verify", "HEAD"]
    return subprocess.run(args, cwd=CONFIG["repo"], capture_output=True, text=True).stdout.strip()


# --- build ---------------------------------------------------------------------------
def extra_gui_targets() -> list[str]:
    """docs/415: the GUI test programs each lane adds (sbr_<name>_gui_tests), read from tests/CMakeLists.txt so a new
    one is built (and so tested) without being listed here by hand."""
    text = (CONFIG["repo"] / "tests" / "CMakeLists.txt").read_text(encoding="utf-8", errors="replace")
    names = re.findall(r"add_executable\((sbr_\w+_gui_tests)\b", text)
    return sorted(set(names) - {"sbr_gui_tests"})


def console_page() -> str:
    """Lane jointdraw2: ninja reads a file's headers from cl's 「メモ: インクルード ファイル:」 lines by the bytes the configure run saw (this
    PC's own code page). Built from a UTF-8 console (chcp 65001) the lines come in other bytes: every file made then is
    kept with no header at all, and is not made again when one changes (sbr_draw4_examples: classes of two sizes, C0000409)."""
    page = ctypes.windll.kernel32.GetACP() if os.name == "nt" else 0
    return f"chcp {page} >nul\r\n" if page else ""


def build(targets: list[str]) -> int:
    targets = targets or DEFAULT_TARGETS + extra_gui_targets()
    script = LOGS / "build.cmd"
    dlls = ";".join(str(p) for p in CONFIG["dll_paths"])
    script.write_text(
        "@echo off\r\n"
        f'call "{CONFIG["vcvars"]}" >nul\r\n'
        "if errorlevel 1 exit /b 1\r\n"
        f'set "PATH={dlls};%PATH%"\r\n'
        f'{console_page()}'
        f'"{CONFIG["cmake"]}" --build "{CONFIG["repo"] / "build"}" --target {" ".join(targets)} -j {os.environ.get("SBR_JOBS") or (3 if IS_LANE else 4)}\r\n',  # lanes: 3 (4 lanes at once, memory; 2026-12-02)
        encoding="ascii",
    )
    log = LOGS / "build.log"
    code, text = run(["cmd", "/c", str(script)], log)
    errors = [l for l in text.splitlines() if re.search(r"error C\d+|: error|error LNK|FAILED:", l)]
    if code == 0 and not errors:
        print(f"build ok ({' '.join(targets)})")
        return 0
    print(f"build FAILED (exit {code}); log: {log}")
    for line in errors[:15]:
        print("  " + line.strip()[:300])
    return 1


# --- tests ---------------------------------------------------------------------------
def test_core(filter_: str | None) -> int:
    exe = CONFIG["repo"] / "build" / "tests" / "sbr_core_tests.exe"
    log = LOGS / "core.log"
    tmp = CONFIG["delivery"] / "work" / f"test-temp{SUFFIX}"
    tmp.mkdir(parents=True, exist_ok=True)
    env = env_with_dlls()
    env["TEMP"] = env["TMP"] = str(tmp)
    cmd = [str(exe), "--gtest_brief=1"] + ([f"--gtest_filter={filter_}"] if filter_ else [])
    code, text = run(cmd, log, env=env, timeout=1800)
    lines = text.splitlines()
    for l in lines:
        if re.match(r"\[(==========|  PASSED  |  SKIPPED )\]", l) and ("ran" in l or "test" in l):
            print(l.strip())
    failed = [l for l in lines if l.startswith("[  FAILED  ]")]
    if failed:
        print(f"FAILED ({len(failed)}); log: {log}")
        for i, l in enumerate(lines):
            if re.search(r"\): error|Failure$", l):
                print("  " + " | ".join(x.strip() for x in lines[i:i + 5])[:400])
        for l in failed[:20]:
            print("  " + l.strip())
    return 0 if code == 0 else 1


def test_gui(names: list[str], match: str | None, scale1x: bool) -> int:
    exe = CONFIG["repo"] / "build" / "tests" / "sbr_gui_tests.exe"
    env = env_with_dlls()
    if scale1x:
        env["QT_SCALE_FACTOR"] = "0.5714"
    if match:
        listing = decode(subprocess.run([str(exe), "-functions"], env=env, capture_output=True).stdout)
        names += [n.strip().rstrip("()") for n in listing.splitlines() if n.strip() and re.search(match, n)]
    if not names:
        print("no GUI test selected")
        return 1
    out = LOGS / "gui.txt"
    code, _ = run([str(exe), *names, "-o", f"{out},txt"], LOGS / "gui.stdout.log", cwd=exe.parent, env=env, timeout=1800)
    text = decode(out.read_bytes()) if out.exists() else ""
    lines = text.splitlines()
    passed = sum(l.startswith("PASS") for l in lines)
    for l in lines:
        if l.startswith("Totals"):
            print(l.strip())
    for i, l in enumerate(lines):
        if l.startswith("FAIL!"):
            detail = [l.strip()] + [x.strip() for x in lines[i + 1:i + 4] if x.startswith((" ", "C:", "/"))]
            print("  " + " | ".join(detail)[:400])
    if code:
        print(f"GUI exit {code}; log: {out}  (175% display and clipboard can cause local-only failures; CI decides)")
    else:
        print(f"GUI ok ({passed - 2 if passed >= 2 else passed} conditions)")
    return 0 if code == 0 else 1


# --- package / verify / record ---------------------------------------------------------
def package() -> int:
    sha = head()
    if build(["SketchBRep", "sbr_cli", "sbr_mcp", "sbr_phase0"]):
        return 1
    d = CONFIG["delivery"]
    zip_path = d / "outputs" / f"SketchBRep-windows-x64-{sha}-local.zip"
    if zip_path.exists():
        print(f"ZIP already exists (not overwritten): {zip_path}")
        return 1
    cmd = [sys.executable, "-I", str(CONFIG["repo"] / "tools" / "package_windows_local.py"), "--runtime", str(CONFIG["runtime"]),
           "--build", "build", "--stage", str(d / "work" / f"stage-{sha}"), "--output", str(zip_path), "--dumpbin", str(CONFIG["dumpbin"])]
    # docs/182: the build's SketchUp SDK (CMake cache) -> its DLLs into the ZIP.
    cache = CONFIG["repo"] / "build" / "CMakeCache.txt"
    sdk = ""
    if cache.is_file():
        for line in cache.read_text(encoding="utf-8", errors="replace").splitlines():
            if line.startswith("SBR_SKETCHUP_SDK_DIR:"):
                sdk = line.split("=", 1)[1].strip()
    if sdk:
        cmd += ["--sketchup-sdk", sdk, "--vc-extra", str(CONFIG["dll_paths"][1] / "msvcp140_codecvt_ids.dll")]
    # docs/233: the Qt TLS plugin (HTTPS for 国土地理院's map tiles) from the build's Qt.
    qt_dir = ""
    if cache.is_file():
        for line in cache.read_text(encoding="utf-8", errors="replace").splitlines():
            if line.startswith("Qt6_DIR:"):
                qt_dir = line.split("=", 1)[1].strip()
    if qt_dir:
        tls = Path(qt_dir).parents[1] / "qt6" / "plugins" / "tls" / "qschannelbackend.dll"
        if tls.is_file():
            cmd += ["--qt-plugin", str(tls)]
    code, text = run(cmd, LOGS / "package.log", cwd=CONFIG["repo"])
    if code:
        print(f"package FAILED; log: {LOGS / 'package.log'}")
        return 1
    info = json.loads([l for l in text.splitlines() if l.startswith("{")][-1])
    print(f"ZIP {info['zip']}  {info['bytes']:,} bytes  sha256 {info['sha256']}")
    print(f"  dlls {info['runtime_dlls_verified']} / deps {info['binary_dependencies_checked']}  -> {zip_path}")
    if info.get("qt_plugins"):
        print("  Qt plugins: " + ", ".join(row["file"] for row in info["qt_plugins"]))
    if info.get("sketchup_sdk"):
        print("  SketchUp SDK: " + ", ".join(row["file"] for row in info["sketchup_sdk"]))
    return 0


def verify() -> int:
    sha = head()
    env = os.environ.copy()
    env["SBR_DELIVERY_ROOT"] = str(CONFIG["delivery"])
    env["SBR_REPO"] = str(CONFIG["repo"])
    env["PYTHONIOENCODING"] = "utf-8"
    ok = 0
    for name in ("verify_portable_pads.py", "verify_portable_mat.py"):
        log = LOGS / f"{name}.log"
        code, text = run([sys.executable, "-I", str(HERE / name), sha], log, env=env, timeout=1800)
        record = [l for l in text.splitlines() if l.startswith("{")]
        if code or not record:
            print(f"{name} FAILED; log: {log}")
            print("  " + " | ".join(text.strip().splitlines()[-3:])[:400])
            ok = 1
            continue
        r = json.loads(record[-1])
        keep = {k: v for k, v in r.items() if k in ("gui_actual_conditions", "gui_failures", "check_structure", "structure_markers",
                                                     "save_reopen_status", "slab_m3", "stem_m3", "edge_footing_m3", "ground_beam_m3")}
        print(f"{name}: ok {json.dumps(keep, ensure_ascii=False)}")
    return ok


def record() -> int:
    sha = head()
    out = CONFIG["delivery"] / "outputs"
    day = dt.date.today().isoformat()
    dest = CONFIG["repo"] / "docs" / "validation"
    for src, suffix in ((f"portable-{sha}-verification.json", ""), (f"portable-{sha}-mat-verification.json", "-mat")):
        if (out / src).exists():
            shutil.copy2(out / src, dest / f"{day}-portable-{sha}{suffix}.json")
            print(f"copied docs/validation/{day}-portable-{sha}{suffix}.json")
        else:
            print(f"missing {src} (run verify first)")
    zip_path = out / f"SketchBRep-windows-x64-{sha}-local.zip"
    if zip_path.exists():
        sha256 = (out / (zip_path.name + ".sha256")).read_text(encoding="utf-8").split()[0]
        print(f"| コード | `{head(False)}` |\n| ZIP | `{zip_path.name}`（Codex のチャットフォルダの `outputs\\`） |\n"
              f"| サイズ | {zip_path.stat().st_size:,} bytes |\n| SHA256 | `{sha256}` |")
    return 0


# --- CI --------------------------------------------------------------------------------
def ci(wait: bool) -> int:
    sha = head(False)
    gh = ["gh", "run", "list", "-R", CONFIG["github"], "--commit", sha, "--json", "databaseId,event,status,conclusion"]
    while True:
        runs = json.loads(subprocess.run(gh, capture_output=True, text=True).stdout or "[]")
        if not runs:
            print(f"no CI run for {sha[:7]} (docs-only push, or not pushed yet)")
            return 1
        r = runs[0]
        if r["status"] == "completed" or not wait:
            break
        time.sleep(30)
    print(f"run {r['databaseId']} ({r['event']}) {r['status']} {r.get('conclusion') or ''}")
    if r["status"] != "completed":
        return 0
    log = decode(subprocess.run(["gh", "run", "view", str(r["databaseId"]), "-R", CONFIG["github"], "--log"], capture_output=True).stdout)
    seen = set()
    for l in log.splitlines():
        m = re.search(r"(Totals:.*|\d+% tests passed.*|The following tests FAILED.*|\*\*\*Failed.*|\*\*\*Exception.*|SEGFAULT.*|FAIL!.*)", l)
        if m and "36;1m" not in l:
            job = l.split("\t", 1)[0]
            text = f"{job}: {m.group(1)[:200]}"
            if text not in seen:
                seen.add(text)
                print("  " + text)
    return 0 if r.get("conclusion") == "success" else 1


# --- lanes (docs/374) ----------------------------------------------------------------------
def git(*args: str, cwd: Path | None = None) -> subprocess.CompletedProcess:
    return subprocess.run(["git", *args], cwd=cwd or MAIN_REPO, capture_output=True, text=True, encoding="utf-8", errors="replace")


def lane_new(name: str) -> int:
    """A worktree on lane/<name> from the main checkout's HEAD, configured like the main build (its own build folder)."""
    if IS_LANE:
        print("lane new は本体のチェックアウトから使う")
        return 1
    if not re.fullmatch(r"[a-z0-9][a-z0-9-]{0,30}", name):
        print("レーンの名前は英小文字・数字・ハイフン（31 字まで）")
        return 1
    where = LANES_DIR / name
    if where.exists():
        print(f"もうある: {where}")
        return 1
    LANES_DIR.mkdir(exist_ok=True)
    made = git("worktree", "add", str(where), "-b", f"lane/{name}")
    if made.returncode:
        print(made.stderr.strip()[:400])
        return 1
    # The main build's settings, and its openNURBS sources (no download).
    cache = (MAIN_REPO / "build" / "CMakeCache.txt").read_text(encoding="utf-8", errors="replace").splitlines()
    keep = ("CMAKE_BUILD_TYPE", "CMAKE_PREFIX_PATH", "CMAKE_MAKE_PROGRAM", "SBR_SKETCHUP_SDK_DIR", "SBR_WITH_OPENNURBS",
            "SBR_BUILD_APP", "SBR_BUILD_TESTS", "SBR_BUILD_TOOLS")
    defs = []
    for line in cache:
        m = re.match(r"([A-Za-z_0-9]+):[A-Z]+=(.*)", line)
        if m and m.group(1) in keep and m.group(2):
            defs.append(f'-D{m.group(1)}={m.group(2)}')
    nurbs = MAIN_REPO / "build" / "_deps" / "opennurbs-src"
    if nurbs.is_dir():
        defs.append(f"-DFETCHCONTENT_SOURCE_DIR_OPENNURBS={nurbs.as_posix()}")
    dlls = ";".join(str(p) for p in CONFIG["dll_paths"])
    script = LOGS / f"configure-{name}.cmd"
    script.write_text(
        "@echo off\r\n"
        f'call "{CONFIG["vcvars"]}" >nul\r\n'
        "if errorlevel 1 exit /b 1\r\n"
        f'set "PATH={dlls};%PATH%"\r\n'
        f'{console_page()}'
        f'"{CONFIG["cmake"]}" -S "{where}" -B "{where / "build"}" -G Ninja ' + " ".join(f'"{d}"' for d in defs) + "\r\n",
        encoding="utf-8",
    )
    code, text = run(["cmd", "/c", str(script)], LOGS / f"configure-{name}.log")
    if code:
        print(f"configure FAILED; log: {LOGS / f'configure-{name}.log'}")
        print("  " + " | ".join(text.strip().splitlines()[-4:])[:400])
        return 1
    print(f"lane {name}: {where}  branch lane/{name}  (configured; first build there is a full build)")
    print(f'  build: cd "{where}" && python -I .claude/skills/sketchbrep-dev/scripts/sbr.py build')
    return 0


def lane_list() -> int:
    out = git("worktree", "list", "--porcelain").stdout
    base = CONFIG["branch"]
    for block in out.strip().split("\n\n"):
        fields = dict(l.split(" ", 1) for l in block.splitlines() if " " in l)
        branch = fields.get("branch", "").replace("refs/heads/", "")
        path = fields.get("worktree", "")
        ahead = git("rev-list", "--count", f"{base}..{branch}").stdout.strip() if branch.startswith("lane/") else ""
        behind = git("rev-list", "--count", f"{branch}..{base}").stdout.strip() if branch.startswith("lane/") else ""
        dirty = git("status", "--porcelain", cwd=Path(path)).stdout.strip() if path else ""
        extra = f"  ahead {ahead} / behind {behind}" if ahead else ""
        print(f"{branch or '(detached)'}  {path}{extra}{'  (未コミットあり)' if dirty else ''}")
    return 0


def lane_remove(name: str) -> int:
    """Removes a lane's worktree when it has nothing uncommitted and its branch is merged (the branch is kept)."""
    where = LANES_DIR / name
    if git("status", "--porcelain", cwd=where).stdout.strip():
        print("未コミットの変更がある。消さない")
        return 1
    if git("rev-list", "--count", f"{CONFIG['branch']}..lane/{name}").stdout.strip() not in ("0", ""):
        print(f"lane/{name} に、作業ブランチへまだマージしていないコミットがある。消さない")
        return 1
    done = git("worktree", "remove", str(where))
    print(done.stderr.strip()[:300] or f"removed {where} (branch lane/{name} is kept)")
    return done.returncode


def main_only(what: str) -> bool:
    if IS_LANE:
        print(f"{what} はレーンでは使わない（ZIP・検証・記録・インストールは本体のまとめ役が流す、docs/374）")
    return IS_LANE


# --- install (docs/245) ------------------------------------------------------------------
def install(close_app: bool) -> int:
    """The ZIP of HEAD (sbr.py package) into the folder the MCP client starts the app from."""
    zip_path = CONFIG["delivery"] / "outputs" / f"SketchBRep-windows-x64-{head()}-local.zip"
    if not zip_path.exists():
        print(f"no {zip_path.name} (run package first)")
        return 1
    cmd = [sys.executable, "-I", str(CONFIG["repo"] / "tools" / "install_windows_local.py"),
           "--zip", str(zip_path), "--dest", str(CONFIG["install_dest"])] + (["--close-app"] if close_app else [])
    proc = subprocess.run(cmd, capture_output=True)
    print(decode(proc.stdout).strip() or decode(proc.stderr).strip())
    return proc.returncode


def main() -> int:
    p = argparse.ArgumentParser(prog="sbr")
    sub = p.add_subparsers(dest="cmd", required=True)
    b = sub.add_parser("build"); b.add_argument("targets", nargs="*")
    t = sub.add_parser("test"); t.add_argument("kind", choices=["core", "gui"]); t.add_argument("names", nargs="*")
    t.add_argument("--filter"); t.add_argument("--match"); t.add_argument("--scale1x", action="store_true")
    sub.add_parser("package"); sub.add_parser("verify"); sub.add_parser("record")
    c = sub.add_parser("ci"); c.add_argument("--wait", action="store_true")
    i = sub.add_parser("install"); i.add_argument("--close-app", action="store_true")
    ln = sub.add_parser("lane"); ln.add_argument("action", choices=["new", "list", "remove"]); ln.add_argument("name", nargs="?")
    a = p.parse_args()
    if a.cmd == "lane":
        if a.action == "list":
            return lane_list()
        if not a.name:
            print("レーンの名前が要る")
            return 1
        return lane_new(a.name) if a.action == "new" else lane_remove(a.name)
    if a.cmd in ("package", "verify", "record", "install") and main_only(a.cmd):
        return 1
    if a.cmd == "build":
        return build(a.targets)
    if a.cmd == "install":
        return install(a.close_app)
    if a.cmd == "test":
        return test_core(a.filter) if a.kind == "core" else test_gui(a.names, a.match, a.scale1x)
    return {"package": package, "verify": verify, "record": record}[a.cmd]() if a.cmd != "ci" else ci(a.wait)


if __name__ == "__main__":
    sys.exit(main())
