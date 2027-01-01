"""Does the SketchBRep.exe of an extracted ZIP start, open a house and answer? (docs/lanes/winci1.md)

    python tools/ci/check_windows_app.py <extracted folder> <folder for the evidence> [--beside <folder of DLLs>]

Windows. The folder alone: PATH is Windows' own, no Qt variable is left, so a DLL or plugin missing from the ZIP shows
here. --beside: DLLs put beside the program for the check only (Mesa's OpenGL, on a machine without a graphics driver).
Starts the program with the practice house, waits for its window, asks it through the ZIP's own sbr_mcp what it holds and
for a picture of its 3D view, takes a picture of the screen, looks where every DLL it loaded came from, and closes it.
Writes app.json, screen.png, view.png. Exit code 0: all of it went well.
"""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time

HOUSE = "練習用_例題H.sbr"


def clean_environment(temp):
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith(("QT", "QML", "CONDA", "MAMBA", "SBR_"))}
    for key in [k for k in env if k.upper() == "PATH"]:
        del env[key]
    windir = env.get("WINDIR") or env.get("windir") or r"C:\Windows"
    env["PATH"] = rf"{windir}\System32;{windir}"
    env["TEMP"] = env["TMP"] = str(temp)
    return env


def windows_of(pid):
    """[(handle, title)] of the visible windows of this process that have a title."""
    import ctypes
    from ctypes import wintypes
    user = ctypes.WinDLL("user32")
    found = []

    @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def each(handle, _):
        owner = wintypes.DWORD()
        user.GetWindowThreadProcessId(handle, ctypes.byref(owner))
        if owner.value == pid and user.IsWindowVisible(handle):
            title = ctypes.create_unicode_buffer(512)
            user.GetWindowTextW(handle, title, 512)
            if title.value:
                found.append((handle, title.value))
        return True

    user.EnumWindows(each, 0)
    return found


def dlls_of(process):
    """The path of every DLL the process has loaded."""
    import ctypes
    from ctypes import wintypes
    kernel, api = ctypes.WinDLL("kernel32", use_last_error=True), ctypes.WinDLL("psapi")
    kernel.OpenProcess.restype = wintypes.HANDLE
    api.EnumProcessModulesEx.argtypes = [wintypes.HANDLE, ctypes.c_void_p, wintypes.DWORD, ctypes.c_void_p, wintypes.DWORD]
    api.GetModuleFileNameExW.argtypes = [wintypes.HANDLE, wintypes.HMODULE, wintypes.LPWSTR, wintypes.DWORD]
    kernel.CloseHandle.argtypes = [wintypes.HANDLE]
    handle = kernel.OpenProcess(0x0410, False, process.pid)  # to ask about it and to read its memory
    if not handle:
        raise RuntimeError(f"the process cannot be read: {ctypes.get_last_error()}")
    modules, size = (wintypes.HMODULE * 2048)(), wintypes.DWORD()
    api.EnumProcessModulesEx(handle, modules, ctypes.sizeof(modules), ctypes.byref(size), 3)
    paths = []
    for module in modules[: size.value // ctypes.sizeof(wintypes.HMODULE)]:
        name = ctypes.create_unicode_buffer(1024)
        api.GetModuleFileNameExW(handle, module, name, 1024)
        paths.append(name.value)
    kernel.CloseHandle(handle)
    return paths


def picture_of_screen(file):
    script = ("Add-Type -AssemblyName System.Windows.Forms, System.Drawing; "
              "$b = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds; "
              "$p = New-Object System.Drawing.Bitmap $b.Width, $b.Height; "
              "[System.Drawing.Graphics]::FromImage($p).CopyFromScreen($b.Location, [System.Drawing.Point]::Empty, $b.Size); "
              f"$p.Save('{file}')")
    subprocess.run(["powershell", "-NoProfile", "-Command", script], check=True, timeout=60)


def ask(folder, env, *commands):
    """The answers of the running program, asked through the ZIP's own sbr_mcp (it does not start another)."""
    lines = [{"jsonrpc": "2.0", "id": 0, "method": "initialize", "params": {
        "protocolVersion": "2025-06-18", "capabilities": {}, "clientInfo": {"name": "ci", "version": "1"}}}]
    lines += [{"jsonrpc": "2.0", "id": n, "method": "tools/call", "params": {"name": name, "arguments": arguments}}
              for n, (name, arguments) in enumerate(commands, 1)]
    answer = subprocess.run([str(folder / "sbr_mcp.exe"), "--no-launch"], input="".join(json.dumps(x) + "\n" for x in lines),
                            capture_output=True, text=True, encoding="utf-8", errors="replace", env=env, timeout=300)
    replies = {r.get("id"): r for r in map(json.loads, filter(None, answer.stdout.splitlines()))}
    out = []
    for n, (name, _) in enumerate(commands, 1):
        result = replies.get(n, {}).get("result", {})
        text = next((c["text"] for c in result.get("content", []) if c.get("type") == "text"), "")
        if n not in replies or result.get("isError", True):
            raise RuntimeError(f"{name}: {json.dumps(replies.get(n), ensure_ascii=False)[:600]} {answer.stderr[:300]}")
        out.append(json.loads(text))
    return out


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("folder", type=Path)
    parser.add_argument("evidence", type=Path)
    parser.add_argument("--beside", type=Path)
    args = parser.parse_args()
    folder, evidence = args.folder.resolve(), args.evidence.resolve()
    evidence.mkdir(parents=True, exist_ok=True)
    temp = evidence / "temp"
    temp.mkdir(exist_ok=True)
    shipped = {f.name.lower() for f in folder.rglob("*.dll")}
    for dll in args.beside.glob("*.dll") if args.beside else []:
        shutil.copy2(dll, folder / dll.name)
    env = clean_environment(temp)
    record = {"folder": str(folder), "build": json.loads((folder / "BUILD_INFO.json").read_text(encoding="utf-8"))["code_commit"]}
    process = subprocess.Popen([str(folder / "SketchBRep.exe"), "--ai", str(folder / "examples" / HOUSE)],
                               env=env, cwd=folder)
    try:
        start = time.time()
        title = None
        while title is None:
            if process.poll() is not None:
                raise RuntimeError(f"SketchBRep.exe ended by itself: exit code {process.returncode} ({process.returncode & 0xFFFFFFFF:#010x})")
            record["windows"] = [t for _, t in windows_of(process.pid)]
            title = next((t for t in record["windows"] if t.startswith("練習用_例題H") and t.endswith("SketchBRep")), None)
            if title is None and time.time() - start > 180:
                raise RuntimeError(f"no window with the house after 180 s: {record['windows']}")
            time.sleep(0.5)
        record.update(title=title, seconds_to_open=round(time.time() - start, 1))
        listed, view = ask(folder, env, ("list_objects", {"brief": True}), ("capture_view", {}))
        record["objects"] = len(listed if isinstance(listed, list) else listed.get("objects", []))
        if record["objects"] < 50:
            raise RuntimeError(f"the house was not opened: {json.dumps(listed, ensure_ascii=False)[:400]}")
        shutil.copy2(view["image_path"], evidence / "view.png")
        picture_of_screen(evidence / "screen.png")
        record["seconds_seen_running"] = round(time.time() - start, 1)
        # Nothing but the ZIP's own and Windows' DLLs (and the ones put beside it here).
        loaded = dlls_of(process)
        windir = env.get("WINDIR", r"C:\Windows").lower()
        record["dlls_from_zip"] = sum(Path(p).name.lower() in shipped and p.lower().startswith(str(folder).lower()) for p in loaded)
        record["dlls_from_elsewhere"] = [p for p in loaded if not p.lower().startswith((windir, str(folder).lower()))]
        if record["dlls_from_elsewhere"]:
            raise RuntimeError(f"DLLs from outside the ZIP: {record['dlls_from_elsewhere']}")
        # Closed as a person closes it: nothing was changed, so nothing is asked.
        import ctypes
        for handle, text in windows_of(process.pid):
            if text == title:
                ctypes.WinDLL("user32").PostMessageW(ctypes.c_void_p(handle), 0x0010, None, None)  # WM_CLOSE
        try:
            record["exit_code"] = process.wait(60)
        except subprocess.TimeoutExpired:
            picture_of_screen(evidence / "not-closed.png")
            raise RuntimeError(f"it did not close: {[t for _, t in windows_of(process.pid)]}")
        if record["exit_code"] != 0:
            raise RuntimeError(f"exit code {record['exit_code']} when closed")
        record["ok"] = True
    except Exception as error:
        record.update(ok=False, error=str(error))
        try:
            picture_of_screen(evidence / "failed.png")
        except Exception as second:
            record["no_picture"] = str(second)
    finally:
        if process.poll() is None:
            process.kill()
            process.wait(30)  # its files are let go of, or the folder below cannot be cleared
        shutil.rmtree(temp, ignore_errors=True)
        (evidence / "app.json").write_text(json.dumps(record, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(record, ensure_ascii=False, indent=2))
    return 0 if record["ok"] else 1


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    sys.exit(main())
