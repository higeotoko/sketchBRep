"""操作の列を流して見張る（docs/lanes/monkeyprep1.md）。本番も、縮める時も、もう一度流す時も、ここの Player 1 つを通る。"""
import json
import os
import re
import shutil
import time

import drive
import gate
from choose import SAID, SYMBOL

NUMBER = re.compile(r"[-+]?\d+\.?\d*(?:[eE][-+]?\d+)?")
UUID = re.compile(r"[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}")
NOT_CONTENT = {"app", "camera"}  # 中身でない物：書いたアプリの版と合計、視点
CLOSE = re.compile(r"キャンセル|閉じる|いいえ|破棄|保存しない|やめる|戻る|Cancel|Close|No$|OK")
UNDO_LIMIT = 500
# 画面では決まり：開いた家は断面で切らずに全体を見せる（MainWindow::leaveSectionCut、docs/lanes/uiwin1.md）。
BY_DESIGN = ("/sectionDisplay/cuts ",)
NOT_UNDONE = ("/scenes",)  # 決まり：シーンの足し引きは「元に戻す」の段にならない（命令 scene の説明のとおり）
REPLACES = re.compile(r"新規|開く|最近使った|置き換え|例題|見本")


def plain(text):
    """同じ原因を 1 つに見るための形：id・数・引用した字・場所を消す。"""
    text = UUID.sub("<id>", str(text))
    text = re.sub(r"[A-Za-z]:[\\/][^\s'\"」]*", "<file>", text)
    text = re.sub(r"'[^']{0,400}'|\"[^\"]{0,400}\"|「[^」]{0,400}」", "<字>", text)
    return " ".join(NUMBER.sub("#", text).split())[:200]


def same_number(a, b):
    return a == b or abs(a - b) <= 1e-9 * max(1.0, abs(a), abs(b))


def differences(a, b, at="", out=None):
    """違う所の道（番号は消す）。数は 1e-9 まで同じと見る。多くても 12。"""
    out = [] if out is None else out
    if len(out) >= 12 or a is b:
        return out
    if isinstance(a, dict) and isinstance(b, dict):
        for k in sorted(set(a) | set(b)):
            if not at and k in NOT_CONTENT:
                continue
            here = at + "/" + ("<id>" if UUID.fullmatch(k) else k)
            if k not in a or k not in b:
                out.append(here + (" 増えた" if k not in a else " 消えた"))
            else:
                differences(a[k], b[k], here, out)
    elif isinstance(a, list) and isinstance(b, list):
        if len(a) != len(b):
            out.append(f"{at} 数 {len(a)}→{len(b)}")
        else:
            for x, y in zip(a, b):
                differences(x, y, at + "[]", out)
    elif isinstance(a, bool) or isinstance(b, bool) or not (isinstance(a, (int, float)) and isinstance(b, (int, float))):
        if a != b and not (isinstance(a, str) and isinstance(b, str) and same_text(a, b)):
            out.append(f"{at} {str(a)[:60]!r}→{str(b)[:60]!r}")
    elif not same_number(a, b):
        out.append(f"{at} {a!r}→{b!r}")
    return out


def same_text(a, b):
    """形状の字（OCCT の書き出し）は数ごとに比べる。"""
    if abs(len(a) - len(b)) > max(200, len(a) // 10) or len(a) < 40:
        return False
    x, y = NUMBER.findall(a), NUMBER.findall(b)
    return len(x) == len(y) and NUMBER.sub("#", a) == NUMBER.sub("#", b) and all(same_number(float(p), float(q)) for p, q in zip(x, y))


def where(lines):
    return "・".join(sorted({plain(re.split(r" (?:数|増えた|消えた|'|\")| [-\dTFN]", l)[0]) for l in lines}))[:200]


class Player:
    def __init__(self, settings, work, app, careful=False):
        self.settings, self.work, self.app, self.careful = settings, work, app, careful
        self.program = None
        self.finds, self.touched, self.words, self.memory = [], {}, {}, []
        self.sizes = 0

    # --- 始め・終わり -------------------------------------------------------------------------------------------------
    def begin(self, start):
        """start の写しを開く（None は白紙）。"""
        if self.program is None:
            self.program = drive.Program(self.settings, self.work, self.app)
        p = self.program
        for name, text in (("broken.sbr", '{"format": "SketchBRep", "objects": [{"id": 3'), ("broken.dxf", "0\nSECTION\n2\nENTITIES\n0\nLINE\n10\nabc")):
            with open(os.path.join(p.files, name), "w", encoding="utf-8") as f:
                f.write(text)
        here = os.path.join(p.files, "start.sbr")
        if start:
            if os.path.abspath(start) != os.path.abspath(here):
                shutil.copyfile(start, here)
            r = p.ask("open", {"path": "start.sbr", "discard": True})
        else:
            r = p.ask("new_document", {"discard": True})
            p.ask("save_copy", {"path": "start.sbr", "replace": True})
        if not r.get("ok"):
            raise RuntimeError("始まりを開けません：" + str(r)[:300])
        self.first = self.now = self.snapshot()
        self.index, self.reset_at, self.step, self.last = None, 0, 0, "(始め)"

    def stop(self):
        if self.program:
            self.program.stop()
            self.program = None

    def snapshot(self):
        p = self.program
        r = p.ask("save_copy", {"path": "snap.sbr", "replace": True})
        if not r.get("ok"):
            self.found("SAVE", "save_copy", str(r.get("error")))
            return None
        path = os.path.join(p.files, "snap.sbr")
        self.sizes = os.path.getsize(path)
        try:
            with open(path, encoding="utf-8") as f:
                return json.load(f)
        except ValueError as e:
            self.found("SAVE", "save_copy", "読めない JSON を書いた：" + str(e))
            return None

    def found(self, kind, command, what, where_=None):
        self.finds.append({"kind": kind, "command": command, "what": str(what)[:600], "at": self.step if hasattr(self, "step") else 0,
                           "key": f"{kind}|{command}|{where_ if where_ is not None else plain(what)}"})

    # --- id の言い換え --------------------------------------------------------------------------------------------------
    def _ids(self):
        if self.index is None:
            p, index = self.program, {"object": [], "definition": []}
            rows = (p.ask("query_objects", {"fields": ["id", "kind", "attributes", "definition"], "limit": 1000000}).get("result") or {}).get("objects", [])
            for o in rows:
                index["object"].append(o["id"])
                index.setdefault((o.get("attributes") or {}).get("kind") or o.get("kind", ""), []).append(o["id"])
                if o.get("definition") and o["definition"] not in index["definition"]:
                    index["definition"].append(o["definition"])
            for kind, command, key in (("level", "get_levels", "levels"), ("material", "list_materials", "materials")):
                index[kind] = [x["id"] for x in (p.ask(command).get("result") or {}).get(key, []) if isinstance(x, dict) and "id" in x]
            index["opening"] = [o.get("name") or o.get("id") for h in (p.ask("list_openings").get("result") or {}).get("hosts", []) for o in h.get("openings", [])
                                if o.get("name") or o.get("id")]
            self.index = index
        return self.index

    def _resolve(self, v):
        if isinstance(v, str) and v.startswith("@"):
            if v == "@revision":
                for command in ("site_fit_fixes", "bearing_walls"):
                    r = self.program.ask(command).get("result")
                    if isinstance(r, dict) and "revision" in r:
                        return r["revision"]
                return 1
            m = SYMBOL.match(v)
            if m:
                index = self._ids()
                # 無い種類は、半分はほかの物で代わりにする（「種類が違う」の断りも見る）。
                ids = index.get(m.group(1)) or (index["object"] if int(m.group(2)) % 2 else None)
                return ids[int(m.group(2)) % len(ids)] if ids else "no-such-" + m.group(1)
            return v
        if isinstance(v, list):
            return [self._resolve(x) for x in v]
        return {self._resolve(k): self._resolve(x) for k, x in v.items()} if isinstance(v, dict) else v

    def _widget(self, name):
        """「~[種類, 字, 説明, 名前]#n」を、いまの一覧の ref にする。"""
        base, n = name.rsplit("#", 1)
        kind, text, tip, ref = json.loads(base[1:])[:4]
        same = [w for w in self.program.widgets() if w.get("kind") == kind and str(w.get("tooltip", ""))[:60] == tip and
                (w.get("ref") == ref if ref else str(w.get("ref", "")).startswith("#")) and
                (kind not in SAID or str(w.get("text", ""))[:60] == text)]
        if int(n) >= len(same):
            raise gate.Refused("いまの窓に無い物：" + text)
        return same[int(n)]["ref"]

    # --- 1 つ ---------------------------------------------------------------------------------------------------------
    def do(self, step, close_look=False):
        """1 つ送って見る。落ちた・答えない時は drive.Gone がそのまま上がる（見つけた物は書いてある）。"""
        self.step += 1
        name, args = step["command"], step.get("args", {})
        screen = name.startswith("ui_")
        effect = self.program.gate.effect.get(name, "")
        label = self.label(step)
        try:
            if self.now is None and not screen and (self.careful or close_look or self.sizes < 400000):
                self.now = self.snapshot()
            sent = self._resolve(args)
            before = self.look(True) if screen and name not in ("ui_list", "ui_windows") and (self.careful or close_look or self.sizes < 400000) else None
            if isinstance(sent, dict) and isinstance(sent.get("widget"), str) and sent["widget"].startswith("~"):
                sent["widget"] = self._widget(sent["widget"])
            self.last = label
            r = self.program.ask(name, sent)
            if before is not None and isinstance(sent, dict) and sent.get("async"):
                # 答えの後から 1 点 0.08 秒で動く：終わる前に次を送ると、次の物が変えたように見える。
                time.sleep(0.2 + 0.1 * len(sent.get("points") or [0]))
            after = self.look(before is not None) if screen and name != "ui_list" else {}
        except gate.Refused:
            self.count(name, "門", label)
            return None
        except drive.Gone as gone:
            self.count(name, "送った", label)
            self.found(gone.kind, label, gone.what, "")
            raise
        for command, seconds in self.program.slow:
            self.found("SLOW", label, f"{seconds} 秒かかって答えた（{command}）", "")
        self.program.slow = []
        ok = bool(r.get("ok"))
        self.count(name, "できた" if ok else "断った", label)
        if str(args.get("widget", "") if isinstance(args, dict) else "").startswith("~"):
            for beside in json.loads(args["widget"][1:].rsplit("#", 1)[0])[4].split(" | "):
                self.touched.setdefault("画面 欄 " + beside, {})["できた" if ok else "断った"] = 1
        if screen:
            self.now = self.index = None
            if REPLACES.search(label) or self.program.top() == "QFileDialog":
                self.first = None  # 画面から別のファイルになったかもしれない：初めとは比べない
            elif before:
                self.screen_refused(label, before, after, "" if ok else str(r.get("error") or "断った"))
            return ok
        if ok:
            if effect not in ("read", ""):
                self.index = None
                if name in ("open", "new_document"):
                    self.first = self.now = self.snapshot()
                else:
                    self.now = None
            return True
        error = r.get("error")
        if not isinstance(error, str) or not error.strip():
            self.found("EMPTY", name, "断った訳が空：" + str(r)[:200], "")
        elif not drive.JAPANESE.search(error):
            self.words.setdefault(f"{name}|{plain(error)}", error[:300])
        partly = isinstance(args, dict) and args.get("atomic") is False
        if self.now is not None and not partly:
            after = self.snapshot()
            diff = differences(self.now, after) if after is not None else []
            if diff:
                self.found("REFUSED_CHANGED", name, f"{str(error)[:160]} ⇒ " + "；".join(diff), where(diff))
                self.index = None
            self.now = after
        return False

    def label(self, step):
        name, args = step["command"], step.get("args", {})
        if name == "ui_trigger":
            return "項目 " + str(args.get("action"))
        if name == "ui_tool":
            return "道具 " + str(args.get("tool"))
        if name in ("ui_click", "ui_set") and str(args.get("widget", "")).startswith("~"):
            kind, text, tip, ref = json.loads(args["widget"][1:].rsplit("#", 1)[0])[:4]
            return f"{kind} {text or tip or ref}"
        return name

    def count(self, name, how, label):
        for key in {"命令 " + name, "画面 " + label if name in ("ui_click", "ui_set", "ui_trigger", "ui_tool") else "命令 " + name}:
            row = self.touched.setdefault(key, {})
            row[how] = row.get(how, 0) + 1

    def screen_refused(self, label, before, after, why):
        """画面：断った（命令が断った・断りの字が出た・注意の窓が出た）のに、保存する中身が変わったか。"""
        told, warned = [(x.get("refused") or {}).get("count", 0) for x in (before, after)], [
            sum(w.get("icon") == "warning" for w in x.get("windows", [])) for x in (before, after)]
        if not why and told[1] > told[0]:
            why = str(after["refused"].get("text"))
        if not why and warned[1] > warned[0]:
            why = "注意の窓：" + "・".join(str(w.get("title")) for w in after["windows"] if w.get("icon") == "warning")
        a, b = before.get("model"), after.get("model")
        if why and a and b and a != b:
            parts = "・".join(k for k in sorted(set(a) | set(b)) if a.get(k) != b.get(k))
            self.found("REFUSED_CHANGED", label, f"{why[:160]} ⇒ 変わった所：{parts}", parts)

    def look(self, model=False):
        """画面：いま出ている断りの窓と状態の字。model は、保存する中身の印も（読むだけ。save_copy は途中の道具をやめさせるので使わない）。"""
        r = self.program.ask("ui_windows", {"model": True} if model else {}).get("result") or {}
        for key in ("status", "message"):
            said = str(r.get(key) or "")
            if re.search(r"[A-Za-z]{3,} [a-z]{2,} ", said) and not drive.JAPANESE.search(said):
                self.found("ENGLISH", self.last, said)
        for w in r.get("windows", []):
            if w.get("class") == "QMessageBox" and w.get("modal"):
                said = " ".join(re.sub(r"<[^>]*>", "", str(x.get("text", ""))) for x in self.program.widgets() if x.get("kind") == "label").strip()
                if not said:
                    self.found("EMPTY", self.last, "字の無い知らせの窓：" + str(w.get("title")), "")
                elif not drive.JAPANESE.search(said):
                    self.found("ENGLISH", self.last, said)
        return r

    def close_windows(self):
        """開いている窓を、やめる方のボタンと Esc で全部閉じる。"""
        p = self.program
        for turn in range(40):
            top = p.top()
            if not top:
                # 道具の途中をやめる（2 回で選択の道具に戻る）。popup の表もこれで閉じる。
                for _ in range(2):
                    p.ask("ui_key", {"key": "Escape"})
                if not p.top():
                    return True
                continue
            buttons = [w for w in p.widgets() if w.get("kind") == "button" and w.get("enabled", True) and CLOSE.search(str(w.get("text", "")).replace("&", ""))]
            buttons.sort(key=lambda w: "OK" in str(w.get("text", "")))
            try:
                if turn % 3 < 2 and buttons:
                    p.ask("ui_click", {"widget": buttons[min(turn // 6, len(buttons) - 1)]["ref"]})
                else:
                    p.ask("ui_key", {"key": "Escape"})
            except gate.Refused:
                pass
        self.found("CLOSE", p.top(), f"40 回でも閉じない窓（{p.title}）", "")
        return False

    # --- 区切り -------------------------------------------------------------------------------------------------------
    def finish(self, measure=True):
        """全部戻す → 初めと同じか。やり直す → 元と同じか。保存して開き直す → 同じか。白紙でメモリを読む。
        返す物：次の続きに使えるファイル（無理なら None）。"""
        self.step += 1
        label = "(区切り)"
        self.last = label
        p = self.program
        try:
            if self.app and not self.close_windows():
                return None
            now = self.snapshot()
            if now is None:
                return None
            back = 0
            while back < UNDO_LIMIT and (p.ask("undo").get("result") or {}).get("undone"):
                back += 1
            if back < UNDO_LIMIT:
                there = self.snapshot()
                diff = [d for d in (differences(self.first, there) if there and self.first else []) if not d.startswith(NOT_UNDONE)]
                if diff:
                    self.found("UNDO_ALL", label, f"{back} 回戻した後：" + "；".join(diff), where(diff))
                for _ in range(back):
                    p.ask("redo")
                here = self.snapshot()
                diff = differences(now, here) if here else []
                if diff:
                    self.found("REDO_ALL", label, f"{back} 回やり直した後：" + "；".join(diff), where(diff))
                now = here or now
            kept = self.reopen(now)
            if measure:
                p.ask("new_document", {"discard": True})
                self.memory.append(round(p.memory_mb()))
            return kept
        except drive.Gone as gone:
            self.found(gone.kind, self.last, gone.what, "")
            raise
        finally:
            self.index = self.now = None

    def reopen(self, now):
        p = self.program
        r = p.ask("save", {"path": "again.sbr", "replace": True})
        if not r.get("ok"):
            self.found("SAVE", "save", str(r.get("error")))
            return None
        r = p.ask("open", {"path": "again.sbr", "discard": True})
        if not r.get("ok"):
            self.found("REOPEN", "(区切り)", "自分で保存したファイルを開けない：" + str(r.get("error")))
            return None
        then = self.snapshot()
        diff = [d for d in (differences(now, then) if then else []) if not (self.app and d.startswith(BY_DESIGN))]
        if diff:
            self.found("REOPEN", "(区切り)", "；".join(diff), where(diff))
        return os.path.join(p.files, "again.sbr")


def play(settings, work, app, start, steps, want=None):
    """列を新しいプログラムで流す。見つけた物の一覧を返す。want（鍵の集まり）が出たらそこで止める。"""
    player = Player(settings, work, app, careful=want is None or any(k.startswith("REFUSED") for k in want))
    try:
        player.begin(start)
        for s in steps:
            player.do(s)
            if want and any(f["key"] in want for f in player.finds):
                return player.finds
        player.finish(measure=False)
    except drive.Gone:
        pass
    except (RuntimeError, OSError) as e:
        player.found("START", "(始め)", str(e), "")
    finally:
        player.stop()
    return player.finds
