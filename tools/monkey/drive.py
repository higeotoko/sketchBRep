"""囲いの中の sbr_cli / SketchBRep と 1 行ずつ話す。送る物は全部 gate.Gate を通る（docs/lanes/monkeyprep1.md）。"""
import json
import os
import queue
import re
import shutil
import socket
import threading
import time
import uuid

import fence
import gate

SILENT_SECONDS = 60      # これより長く答えなければ見つけた物にする
GIVE_UP_SECONDS = 240    # ここまで待って、遅いだけか、もう答えないかを分ける


class Gone(Exception):
    """落ちた（kind CRASH）か、答えない（HANG）。"""

    def __init__(self, kind, what):
        super().__init__(what)
        self.kind, self.what = kind, what


class Program:
    def __init__(self, settings, work, app):
        self.app, self.work = app, os.path.abspath(work)
        self.files = os.path.join(self.work, "files")
        self.commands = settings["schema_app" if app else "schema"]
        self.gate = gate.Gate(self.work, self.commands)
        self.slow = []           # (命令, 秒)：60 秒を超えたが答えた物
        fence.open_folder(self.work)
        os.makedirs(self.files, exist_ok=True)
        libs = settings["libs"]
        # 1 回の起動ごとに空の設定と復旧：前に落ちた時の「復旧しますか」の窓が、次の列に混ざらない。
        self.profile = os.path.join(self.work, "profiles", uuid.uuid4().hex[:8])
        os.makedirs(self.profile, exist_ok=True)
        env = {"PATH": os.pathsep.join([os.path.join(l, "bin") for l in libs] + [os.environ.get("PATH", "")]),
               "SBR_SASH_SECTIONS_DIR": "none", "SBR_TILES_OFFLINE": "1", "SBR_UNATTENDED": "1",
               "SBR_ENERGY_API_URL": "http://127.0.0.1:9/", "SBR_ENERGY_HOUSE_API_URL": "http://127.0.0.1:9/",
               "SBR_PROFILE_DIR": self.profile, "SBR_RECOVERY_DIR": os.path.join(self.profile, "recovery"), "SBR_TILE_CACHE": os.path.join(self.work, "tiles")}
        desktop = ""
        args = settings["cli"] if isinstance(settings["cli"], list) else [settings["cli"]]  # （一覧は selftest の偽物）
        if app:
            self.name = "sbr-monkey-" + uuid.uuid4().hex[:12]
            env.update(SBR_AI_BRIDGE_NAME=self.name, QT_QPA_PLATFORM=settings["platform"])
            for l in libs:
                if os.path.isdir(os.path.join(l, "lib", "qt6", "plugins")):
                    env["QT_PLUGIN_PATH"] = os.path.join(l, "lib", "qt6", "plugins")
            if fence.WINDOWS:
                env["QT_QPA_FONTDIR"] = "C:/Windows/Fonts"
                # 「windows」は、人の見ていない別のデスクトップでだけ使う。
                desktop = self.name if settings["platform"] == "windows" else ""
            args = [settings["app"], "--ai"]
        self.child = fence.Fenced(args, self.work, env, pipes=not app, desktop=desktop, memory_gb=settings.get("memory_gb", 6))
        self.link = None
        if fence.WINDOWS and not self.child.clipboard_refused():
            self.stop()
            raise OSError("クリップボードを断る囲いが効いていません")
        if app:
            self._connect()
        self.sent, self.came = queue.Queue(), queue.Queue()
        threading.Thread(target=self._talk, daemon=True).start()

    def _connect(self):
        began = time.time()
        while time.time() - began < 120:
            if self.child.poll() is not None:
                raise Gone("CRASH", "起動しない（" + self.ending() + "）")
            try:
                if fence.WINDOWS:
                    self.link = open("\\\\.\\pipe\\" + self.name, "r+b", buffering=0)
                else:
                    s = socket.socket(socket.AF_UNIX)
                    s.connect(os.path.join(self.work, self.name) if os.path.exists(os.path.join(self.work, self.name)) else "/tmp/" + self.name)
                    self.link = s.makefile("rwb", buffering=0)
                return
            except OSError:
                time.sleep(0.2)
        self.stop()
        raise Gone("HANG", "起動して 120 秒たっても口が開かない")

    def _talk(self):
        out, back = (self.link, self.link) if self.app else (self.child.stdin, self.child.stdout)
        while True:
            line = self.sent.get()
            if line is None:
                return
            try:
                view = memoryview(line)
                while view:
                    view = view[out.write(view) or 0:]
                if self.app:
                    parts = []
                    while not parts or not parts[-1].endswith(b"\n"):
                        got = back.read(1 << 16)
                        if not got:
                            raise OSError("切れた")
                        parts.append(got)
                    self.came.put(b"".join(parts))
                else:
                    got = back.readline()
                    self.came.put(got if got.endswith(b"\n") else None)
            except (OSError, ValueError):
                self.came.put(None)

    def _raw(self, request):
        line = json.dumps(request, ensure_ascii=True).encode() + b"\n"
        began = time.time()
        self.sent.put(line)
        try:
            got = self.came.get(timeout=GIVE_UP_SECONDS)
        except queue.Empty:
            raise Gone("HANG", f"{GIVE_UP_SECONDS} 秒たっても答えない") from None
        if got is None:
            for _ in range(50):
                if self.child.poll() is not None:
                    break
                time.sleep(0.1)
            raise Gone("CRASH", self.ending())
        took = time.time() - began
        if took > SILENT_SECONDS:
            self.slow.append((request.get("command"), round(took)))
        try:
            answer = json.loads(got.decode("utf-8", "replace"))
        except ValueError:
            return {"ok": False, "error": "", "unreadable": got[:200].decode("utf-8", "replace")}
        return answer if isinstance(answer, dict) else {"ok": False, "error": "", "unreadable": str(answer)[:200]}

    def ending(self):
        code = self.child.poll()
        text = ""
        try:
            with open(os.path.join(self.work, "stderr.txt"), encoding="utf-8", errors="replace") as f:
                text = " ".join(f.read()[-400:].split())
        except OSError:
            pass
        logs = os.path.join(self.profile, "logs")
        for n in sorted(os.listdir(logs)) if os.path.isdir(logs) else []:
            if "crash" in n.lower():
                text += " 記録 " + n
        return f"終わりの番号 {code if code is None else hex(code)} {text}".strip()

    # --- 送る口はここだけ -----------------------------------------------------------------------------------------
    def ask(self, command, args=None):
        """門を通して送り、答えを返す。門が断れば gate.Refused、落ちた・答えないは Gone。"""
        request = {"command": command, "args": {} if args is None else args}
        if command.startswith("ui_") and command not in ("ui_list", "ui_windows", "ui_capture"):
            if not self.app:
                raise gate.Refused("画面の無い時の画面の命令")
            top = self.top()
            widget, typed = None, ""
            if command in ("ui_click", "ui_set"):
                rows = self.widgets()
                widget = next((w for w in rows if w.get("ref") == args.get("widget")), None)
                typed = next((str(w.get("value", w.get("text", ""))) for w in rows if w.get("ref") == "fileNameEdit"), "")
            request = self.gate.screen(request, top, widget, typed)
        else:
            request = self.gate.command(request)
        return self._raw(request)

    def windows(self):
        return (self._raw({"command": "ui_windows", "args": {}}).get("result") or {}).get("windows", [])

    def top(self):
        modal = [w for w in self.windows() if w.get("modal")]
        return (modal[-1].get("class", "") if modal else "")

    def widgets(self, menus=False):
        r = self._raw({"command": "ui_list", "args": {"limit": 2000, "menus": menus}}).get("result") or {}
        self.menu_items = r.get("menu_items") or []
        self.title = r.get("window", r.get("title", ""))
        return r.get("widgets") or []

    def memory_mb(self):
        return self.child.memory_mb()

    def stop(self):
        if getattr(self, "sent", None):
            self.sent.put(None)
        self.child.stop()
        try:
            if self.link:
                self.link.close()
        except OSError:
            pass


def read_schema(cli, libs, app, work):
    """命令の表。囲いの中の sbr_cli に聞く。"""
    fence.open_folder(work)
    env = {"PATH": os.pathsep.join([os.path.join(l, "bin") for l in libs] + [os.environ.get("PATH", "")]), "SBR_SASH_SECTIONS_DIR": "none"}
    child = fence.Fenced([cli, "--schema-app" if app else "--schema"], work, env, pipes=True)
    text = child.stdout.read().decode("utf-8", "replace")
    child.stop()
    return json.loads(text)


def copy_program(path, folder):
    """exe は写しを使う：本体の build を読むだけにし、組み直しの邪魔もしない。"""
    os.makedirs(folder, exist_ok=True)
    to = os.path.join(folder, os.path.basename(path))
    if not os.path.exists(to) or os.path.getmtime(to) != os.path.getmtime(path):
        shutil.copy2(path, to)
    return to


JAPANESE = re.compile(r"[぀-ヿ一-鿿]")
