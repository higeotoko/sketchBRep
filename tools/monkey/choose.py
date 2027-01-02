"""次に何をするかを種から決める（docs/lanes/monkeyprep1.md）。命令と引数の形は --schema の表から、動いた事のある引数は
tools/fuzz の corpus から。引数の崩し方は tools/fuzz/Sequence.cpp の Chooser と同じ考え。id は "@wall:2" の形で持つ。"""
import copy
import json
import os
import random
import re

ODD_NUMBERS = [0, -1, 1, 0.5, 1e-9, 1e-4, 1e6, 1e9, 2147483647, -2147483647, 910, 100000, 3e9, 1e300, 360, 90, 0.001, -0.0]
SAID = ("button", "check_box", "radio_button", "label", "panel", "group")  # 字が名前になる物（欄の字は中身）
KINDS = ["object", "wall", "wall", "slab", "roof", "room", "opening", "column", "beam", "stair", "Group", "Solid", "Face", "Curve",
         "Instance", "level", "material", "definition", "Guide", "Annotation"]
SYMBOL = re.compile(r"^@([^:]+):(\d+)$")
TEXTS = ["", "0", "-1", "910", "3640", "2730,1820", "1/3", "1e9", "-0.001", "abc", "名前", "１２３４", " ", "<b>&\"'", "🏠", "x" * 300, "2026-02-30", "NaN"]
FILES = ["m.sbr", "start.sbr", "out.step", "out.dxf", "out.pdf", "out.ifc", "out.stl", "out.jww", "out.brep", "out.iges", "out.3dm", "out.skp", "out.dae",
         "out.glb", "out.docx", "out.xml", "out.png", "broken.sbr", "broken.dxf", "no-such-file.step", "名前 と 空白.sbr"]
KEYS = ["Escape", "Escape", "Return", "Delete", "Tab", "Shift+Tab", "Space", "Up", "Down", "Left", "Right", "Backspace", "Home", "End", "PgUp", "PgDown",
        "Ctrl+Z", "Ctrl+Y", "Ctrl+A", "Ctrl+G", "Ctrl+D", "Shift+S", "F2", "F3", "F5", "+", "-", "1", "9", "0"] + list("ABCDEFGHIJKLMNOPQRSTUVWXYZ")
# 1 回に何十秒もかかる物は 10 回に 1 回だけ（Sequence.cpp と同じ）。
HEAVY = re.compile(r"drawing_set|^permit_c|^freeze_permit")


class Chooser:
    def __init__(self, seed, commands, corpus, app=False):
        self.r = random.Random(seed)
        self.app = app
        self.schema = {c["name"]: c.get("input_schema") or {} for c in commands if not c["name"].startswith("ui_")}
        self.effect = {c["name"]: c.get("effect", "") for c in commands}
        self.names = sorted(self.schema)
        self.known = {}
        for s in corpus:
            if s["command"] in self.schema:
                self.known.setdefault(s["command"], []).append(s.get("args", {}))
        # ほかの物を指さない、モデルを変える呼び出し：白紙に物を置く始めの数個に使う。
        self.makers = [{"command": n, "args": a} for n, some in sorted(self.known.items()) if self.effect.get(n) == "model_write"
                       for a in some if a and "@" not in json.dumps(a) and "$" not in json.dumps(a)]
        self.round = []          # まだこの回りで出していない命令
        self.pressed = {}        # 画面の物 → 押した回数（少ない物から）
        self.tools = []
        for c in commands:
            if c["name"] == "ui_tool":
                m = re.search(r"\(([^)]*'tool'[^)]*)\)|'tool':\s*([^)]*)\)", c.get("description", ""))
                self.tools = re.findall(r"\b[a-z]+(?:_[a-z]+)*\b", (m.group(1) or m.group(2)).split(":")[-1]) if m else []

    # --- 命令 --------------------------------------------------------------------------------------------------------
    def command(self):
        """(命令, 引数, 「正しい」「少し外れ」「めちゃくちゃ」)"""
        r = self.r
        roll = r.random()
        if roll < 0.05:
            return {"command": "undo", "args": {}}, "正しい"
        if roll < 0.08:
            return {"command": "redo", "args": {}}, "正しい"
        if roll < 0.095:
            return {"command": "save", "args": {"path": "m.sbr", "replace": True}}, "正しい"
        if roll < 0.11:
            return {"command": "open", "args": {"path": r.choice(["m.sbr", "start.sbr"]), "discard": True}}, "正しい"
        if roll < 0.15 and "batch" in self.schema:
            steps = [self._one()[0] for _ in range(r.randint(2, 4))]
            steps = [s for s in steps if s["command"] not in ("batch", "preview", "propose")]
            if r.random() < 0.25:
                return {"command": "preview", "args": {"commands": steps}}, "正しい"
            return {"command": "batch", "args": {"commands": steps, **({"atomic": False} if r.random() < 0.25 else {})}}, "正しい"
        return self._one()

    def furnish(self):
        """白紙の始め：動いた事のある「作る」呼び出しを 10〜25 個。"""
        return [copy.deepcopy(self.r.choice(self.makers)) for _ in range(self.r.randint(10, 25))] if self.makers else []

    def _name(self):
        if not self.round:
            self.round = self.names[:]
            self.r.shuffle(self.round)
        return self.round.pop() if self.r.random() < 0.6 else self.r.choice(self.names)

    def _one(self):
        r = self.r
        name = self._name()
        while HEAVY.search(name) and r.random() < 0.9:
            name = self._name()
        known = self.known.get(name)
        if known and r.random() < 0.85:
            args = copy.deepcopy(r.choice(known))
            if r.random() < 0.7:
                args = self._retarget(args)
        else:
            args = self._object(self.schema[name])
        roll = r.random()
        if roll < 0.5:
            return {"command": name, "args": args}, "正しい"
        if roll < 0.82:
            for _ in range(r.randint(1, 2)):
                args = self._spoil(args)
            return {"command": name, "args": args if isinstance(args, dict) else {}}, "少し外れ"
        keys = list((self.schema[name].get("properties") or {})) or ["id"]
        args = {k: self._nonsense(0) for k in r.sample(keys, min(len(keys), r.randint(1, 4)))}
        if r.random() < 0.2:
            args[r.choice(["ｘ", "", "id ", "path"])] = self._nonsense(0)
        return {"command": name, "args": args if r.random() < 0.95 else self._nonsense(1)}, "めちゃくちゃ"

    def _id(self):
        return f"@{self.r.choice(KINDS)}:{self.r.randrange(40)}"

    def _retarget(self, v):
        if isinstance(v, str):
            m = SYMBOL.match(v)
            return f"@{m.group(1)}:{self.r.randrange(40)}" if m else v
        if isinstance(v, list):
            return [self._retarget(x) for x in v]
        return {k: self._retarget(x) for k, x in v.items()} if isinstance(v, dict) else v

    def _odd_number(self, was=910):
        r = self.r
        was = was if isinstance(was, (int, float)) and abs(was) < 1e300 else 910
        return r.choice([-was, was * 1000, was / 1000, was + r.choice([1, -1, 0.5])] + r.choices(ODD_NUMBERS, k=3))

    def _nonsense(self, depth):
        r = self.r
        k = r.randrange(13)
        if k < 8:
            return [None, "", "no-such-id", [], {}, r.random() < 0.5, "棟 <\"&'> 🏠\n2", "x" * 3000][k]
        if k == 8:
            return self._id()
        if k == 9 and depth < 4:
            return [self._nonsense(depth + 1) for _ in range(r.randint(1, 4))]
        if k == 10 and depth < 4:
            return {r.choice(["id", "x", "points", "", "kind"]): self._nonsense(depth + 1) for _ in range(r.randint(1, 3))}
        return self._odd_number()

    def _spoil(self, v):
        r = self.r
        if isinstance(v, (dict, list)) and v and r.random() < 0.85:
            at = r.choice(list(v)) if isinstance(v, dict) else r.randrange(len(v))
            roll = r.random()
            if roll < 0.12:
                del v[at]
            elif roll < 0.2 and isinstance(v, list):
                v.append(copy.deepcopy(v[at]))
            else:
                v[at] = self._spoil(v[at])
            return v
        if isinstance(v, bool):
            return not v if r.random() < 0.7 else self._nonsense(1)
        if isinstance(v, (int, float)) and r.random() < 0.75:
            return self._odd_number(v)
        return self._nonsense(1)

    def _object(self, schema, depth=0):
        r, need = self.r, set(schema.get("required") or [])
        return {k: self._value(s, k, depth + 1) for k, s in (schema.get("properties") or {}).items()
                if r.random() < (0.97 if k in need else 0.35)}

    def _value(self, s, key, depth):
        r = self.r
        if depth > 6 or not isinstance(s, dict):
            return 1
        for many in ("anyOf", "oneOf"):
            if s.get(many):
                return self._value(r.choice(s[many]), key, depth + 1)
        if s.get("enum"):
            return r.choice(s["enum"])
        t = s.get("type")
        t = r.choice(t) if isinstance(t, list) and t else t
        if t == "number":
            return r.randrange(40) * 91.0
        if t == "integer":
            return r.randrange(6)
        if t == "boolean":
            return r.random() < 0.5
        if t == "null":
            return None
        if t == "array":
            if key in ("points", "outline", "polygon", "boundary"):
                x, y = r.choice([910, 1820, 3640]), r.choice([910, 2730, 4550])
                return [[0, 0, 0], [x, 0, 0], [x, y, 0], [0, y, 0]]
            if s.get("items"):
                return [self._value(s["items"], key, depth + 1) for _ in range(r.randint(1, 3))]
            return [self._id() for _ in range(r.randint(1, 3))] if key.endswith("s") else [r.randrange(8) * 910 for _ in range(3)]
        if t == "object":
            return self._object(s, depth)
        if t == "string":
            if key in ("path", "file", "folder", "files"):
                return r.choice(FILES) if r.random() < 0.8 else self._id()
            if key in ("name", "text", "title"):
                return r.choice(["名前", "1FL", "壁 1"])
            return self._id() if re.search(r"(^|_)(id|host|wall|room|roof|object)$", key) or r.random() < 0.5 else r.choice(TEXTS)
        return r.choice([self._id(), self._id(), r.randrange(10) * 455, [r.randrange(8) * 910 for _ in range(3)]])

    # --- 画面 --------------------------------------------------------------------------------------------------------
    def _least(self, things, key):
        """押した回数の少ない物から選ぶ。"""
        few = min(self.pressed.get(key(t), 0) for t in things)
        one = self.r.choice([t for t in things if self.pressed.get(key(t), 0) <= few])
        self.pressed[key(one)] = self.pressed.get(key(one), 0) + 1
        return one

    def _point(self):
        r = self.r
        if r.random() < 0.05:
            return [self._odd_number() for _ in range(3)]
        return [r.randrange(-2, 24) * 455.0, r.randrange(-2, 24) * 455.0, r.choice([0.0, 0.0, 0.0, 590.0, 3000.0, 6000.0])]

    def screen(self, top, widgets, menus, allowed):
        """いま見えている物から 1 つ。allowed(step) は門が通す物だけを残す。"""
        r = self.r
        nth, named, near = {}, [], ""
        for w in widgets:
            if w.get("kind") == "label":
                near = re.sub(r"<[^>]*>", "", str(w.get("text", "")))[:60]
            what = [w.get("kind"), str(w.get("text", ""))[:60] if w.get("kind") in SAID else "",
                    str(w.get("tooltip", ""))[:60], w["ref"] if not str(w.get("ref", "")).startswith("#") else ""]
            key = json.dumps(what)
            nth[key] = nth.get(key, -1) + 1
            # 5 つ目は欄の前の見出し（表なら列の名前）：触れた物の表だけに使い、探す時は見ない。
            beside = " | ".join(map(str, w["headers"]))[:200] if w.get("headers") else near if w.get("kind") not in SAID else ""
            named.append(("~" + json.dumps(what + [beside], ensure_ascii=False) + f"#{nth[key]}", w))
        live = [(n, w) for n, w in named if w.get("enabled", True)]
        if top == "QFileDialog":
            roll = r.random()
            pick = [n for n, w in live if w.get("ref") == "fileNameEdit"]
            if roll < 0.45 and pick:
                return {"command": "ui_set", "args": {"widget": pick[0], "value": r.choice(FILES)}}
            steps = [{"command": "ui_click", "args": {"widget": n}} for n, w in live if w.get("kind") == "button"]
            steps = [s for s in steps if allowed(s)]
            return r.choice(steps) if steps and roll < 0.9 else {"command": "ui_key", "args": {"key": "Escape"}}
        for _ in range(30):
            step = self._dialog(live) if top else self._main(live, menus)
            if step and allowed(step):
                return step
        return {"command": "ui_key", "args": {"key": "Escape"}}

    def _touch(self, live):
        r = self.r
        live = [t for t in live if t[1].get("kind") not in ("label", "panel")]
        if not live:
            return None
        name, w = self._least(live, lambda t: t[0])
        args, kind = {"widget": name}, w.get("kind")
        if kind == "button" and ("checked" not in w or r.random() < 0.6):
            return {"command": "ui_click", "args": args}
        if "checked" in w:
            return {"command": "ui_set", "args": {**args, "value": not w["checked"]}}
        if w.get("rows") and w.get("headers"):
            row, col = r.randrange(len(w["rows"])), r.randrange(len(w["headers"]))
            return {"command": "ui_set", "args": {**args, "row": row, "column": col, "value": r.choice(TEXTS + [True, False, 910, 0])}}
        names = w.get("items") or w.get("tabs")
        if names:
            one = r.choice(names)
            one = one.get("text", "") if isinstance(one, dict) else one
            return {"command": "ui_set", "args": {**args, "value": one if r.random() < 0.9 else r.choice(TEXTS)}}
        return {"command": "ui_set", "args": {**args, "value": r.choice(TEXTS + [0, 1, -5, 910, 1e9])}}

    def _dialog(self, live):
        roll = self.r.random()
        if roll < 0.08:
            return {"command": "ui_key", "args": {"key": self.r.choice(["Escape", "Return", "Tab", "Down", "Space"])}}
        closing = [(n, w) for n, w in live if w.get("kind") == "button" and re.search(r"OK|キャンセル|閉じる|はい|いいえ|適用|作成|入れる", str(w.get("text", "")))]
        return {"command": "ui_click", "args": {"widget": self.r.choice(closing)[0]}} if closing and roll < 0.25 else self._touch(live)

    def _main(self, live, menus):
        r, roll = self.r, self.r.random()
        if roll < 0.28:
            items = [m["path"] for m in menus if m.get("enabled") and not m["path"].endswith("/")]
            return {"command": "ui_trigger", "args": {"action": self._least(items, lambda p: p)}} if items else None
        if roll < 0.40 and self.tools:
            return {"command": "ui_tool", "args": {"tool": self._least(self.tools, lambda p: "tool " + p)}}
        if roll < 0.58:
            args = {"points": [self._point() for _ in range(r.randint(1, 4))], "async": True}
            if r.random() < 0.15:
                args["button"] = r.choice(["right", "middle"])
            if r.random() < 0.2:
                args["modifiers"] = [r.choice(["ctrl", "shift", "alt"])]
            if r.random() < 0.1:
                args["double"] = True
            return {"command": "ui_view_click", "args": args}
        if roll < 0.62:
            return {"command": "ui_view_drag", "args": {"from": self._point(), "to": self._point(), "async": True}}
        if roll < 0.64:
            return {"command": "ui_view_hover", "args": {"at": self._point()}}
        if roll < 0.70:
            return {"command": "ui_type", "args": {"text": r.choice(TEXTS), "async": True}}
        if roll < 0.76:
            return {"command": "ui_key", "args": {"key": r.choice(KEYS)}}
        if roll < 0.79:
            return {"command": "ui_plan", "args": r.choice([{}, {"off": True}, {"level": self._id()}])}
        if roll < 0.82:
            return {"command": "select", "args": {"ids": [self._id() for _ in range(r.randint(1, 3))]}}
        if roll < 0.87:
            return self.command()[0]
        return self._touch(live)


def read_corpus(root):
    """動いた事のある呼び出し。fuzz の物を全部使う。"""
    out = []
    for name in ("corpus.jsonl", "extra.jsonl", "small_house.jsonl"):
        path = os.path.join(root, "tools", "fuzz", name)
        if os.path.exists(path):
            with open(path, encoding="utf-8") as f:
                for line in f:
                    try:
                        step = json.loads(line)
                    except ValueError:
                        continue
                    if isinstance(step, dict) and isinstance(step.get("command"), str) and isinstance(step.get("args", {}), dict):
                        out.append(step)
    return out
