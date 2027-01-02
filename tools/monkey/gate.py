"""門：でたらめに選んだ操作を送る前に必ず通す所（docs/lanes/monkeyprep1.md）。送る口は drive.Program.ask 1 つで、そこから必ず呼ぶ。

断る物：外へ出る操作（地図・国の Web プログラム・メール・印刷・ブラウザー・ほかのソフト）、クリップボード、アプリの終了と
AI 連携の切り替え。ファイルの名前は、どれも作業フォルダーの files/ の中に直す。門の外側に fence.py の囲いがある。
"""
import os
import re

# 命令：名前か説明が、外へ送る・取る物。表から読むので、増えた命令にも当たる。
OUT_NAME = re.compile(r"(^|_)(send|fetch|upload|download|mail|print|browse|publish|post_to)(_|$)")
OUT_WORDS = re.compile(r"(?i)send the .{0,80}to the nation|\buploads?\b|\bdownloads?\b|e-mail|opens? the (web )?browser|system clipboard")
# ボタン・項目・タブの字。
OUT_TEXT = re.compile(r"送る|送信|に送|MCP|ChatGPT|ODA|SketchUp|国土地理院|地図を(取|見)|タイル|住所から|調べる（|ブラウザ|フォルダー?を開く|"
                      r"印刷|プリンター|メール|DWG|ホームページ|サイトを開|https?:|クリップボード|報告のしかた")
OUT_COPY = re.compile(r"(情報|設定|URL|ID|表|文|結果|一覧|キー).{0,4}コピー|^コピー")
OUT_MENU = re.compile(r"^AI 連携/|終了|MCP|ChatGPT|DWG|SketchUp|印刷|メール|ブラウザ|フォルダー?を開く|クリップボード|地図を(取|見)")
OUT_KEY = re.compile(r"(?i)^(ctrl|meta|cmd)\+(shift\+|alt\+)?(c|x|v|p|q|w|insert)$|^shift\+(insert|delete)$|alt\+(f4|tab)|meta|^(copy|cut|paste|print|save|open)$|sysreq|^ctrl\+(shift\+)?(o|s)$")
FILE_KEYS = {"file", "files", "folder", "directory", "image", "filename"}
LOOKS_LIKE_PLACE = re.compile(r"^\s*([A-Za-z]:|[\\/~]|\.\.?[\\/]|%\w+%|file:|https?:|ftp:|mailto:)|\.\.[\\/]")
ACCEPT = re.compile(r"開く|保存|選ぶ|選択|open|save|choose|^ok$", re.I)
CANCEL = re.compile(r"キャンセル|cancel|閉じる|close", re.I)


class Refused(Exception):
    """門が送らなかった。"""


class Gate:
    def __init__(self, work, commands):
        self.files = os.path.join(os.path.abspath(work), "files")
        self.effect = {c["name"]: c.get("effect", "") for c in commands}
        self.out = {c["name"] for c in commands if OUT_NAME.search(c["name"]) or OUT_WORDS.search(c.get("description", ""))}

    def inside(self, name):
        """どんな名前も files/ の中の 1 つの名前にする。"""
        last = re.split(r"[\\/]", str(name).strip())[-1]
        last = re.sub(r'[<>:"|?*\x00-\x1f]', "_", last).strip(". ")[:80] or "nameless"
        if re.match(r"(?i)^(con|prn|aux|nul|com\d|lpt\d)(\.|$)", last):
            last = "_" + last
        if last.lower().endswith(".dwg"):
            last += ".dxf"  # DWG は別のソフトを起動する
        return os.path.join(self.files, last).replace("\\", "/")

    def _clean(self, v, key, files):
        if isinstance(v, dict):
            if isinstance(v.get("command"), str):
                return self.command(v)
            return {k: self._clean(x, k, files) for k, x in v.items()}
        if isinstance(v, list):
            return [self._clean(x, key, files) for x in v]
        if isinstance(v, str) and (key in FILE_KEYS or (key == "path" and files) or LOOKS_LIKE_PLACE.search(v)):
            return self.inside(v)
        return v

    def command(self, request):
        """送ってよい形に直した写しを返す。送れない物は Refused。"""
        name = request["command"]
        if name in self.out or OUT_NAME.search(name):
            raise Refused("外へ出る命令：" + name)
        args = request.get("args", {})
        return {**request, "args": self._clean(args, "", self.effect.get(name) == "external_io")}

    def screen(self, request, top, widget, typed_name):
        """ui_* の 1 つ。top = いま前にある窓の class、widget = 押す物（ui_list の 1 行、無ければ None）、
        typed_name = ファイルを選ぶ窓に今入っている名前。"""
        name, args = request["command"], request.get("args", {})
        if name == "ui_trigger" and OUT_MENU.search(str(args.get("action", ""))):
            raise Refused("押さない項目：" + str(args.get("action")))
        keys = [args.get("key")] if name == "ui_key" else args.get("keys", []) if name == "ui_type" else []
        for k in keys:
            if OUT_KEY.search(str(k).replace(" ", "")):
                raise Refused("押さないキー：" + str(k))
        if name in ("ui_click", "ui_set"):
            if widget is None:
                raise Refused("一覧に無い物は押さない")
            said = " ".join(str(widget.get(k, "")) for k in ("text", "tooltip", "ref"))
            text = str(widget.get("text", ""))
            if OUT_TEXT.search(text) or OUT_COPY.search(text) or (not text and OUT_TEXT.search(said)):
                raise Refused("押さない物：" + said[:80])
            if name == "ui_set" and isinstance(args.get("value"), str) and OUT_TEXT.search(args["value"]):
                raise Refused("選ばない項目：" + args["value"][:80])
        if top == "QFileDialog":
            # ここで触れるのは名前の欄と、名前が files/ の中の時の「開く・保存」と、やめる事だけ。
            if name == "ui_set" and widget.get("ref") == "fileNameEdit":
                return {**request, "args": {**args, "value": self.inside(args.get("value", ""))}}
            if name == "ui_key" and args.get("key") == "Escape":
                return request
            if name == "ui_click" and CANCEL.search(str(widget.get("text", "")).replace("&", "")):
                return request
            here = os.path.normcase(os.path.normpath(typed_name)) if typed_name else ""
            if name == "ui_click" and ACCEPT.search(str(widget.get("text", "")).replace("&", "")) and here.startswith(os.path.normcase(os.path.normpath(self.files)) + os.sep):
                return request
            raise Refused("ファイルの窓で触らない物")
        return self.command(request)


# 外へ出る口が src に増えた時に気付くための見張り（selftest が読む）。口：その口を今持っているファイル。
OUTLETS = {
    r"QDesktopServices::openUrl|ShellExecute": {"HelpWindow.cpp", "MainWindow.cpp"},
    r"QApplication::clipboard\(\)|QGuiApplication::clipboard\(\)": {"HelpWindow.cpp", "LayoutStoreyUi.cpp", "MainWindow.cpp", "SheetTable.cpp"},
    r"QPrintDialog|QPrintPreview": {"DrawingExport.cpp"},
    r"QNetworkAccessManager|QTcpSocket|QSslSocket": {"EnergyWebClient.cpp", "VicinityMapFetcher.cpp", "McpHttpServer.cpp"},
    r"QProcess\b": {"DwgConverter.cpp"},
}


def new_outlets(root):
    """一覧に無いファイルの口。[(ファイル, 口)]"""
    found = []
    for folder, _, names in os.walk(os.path.join(root, "src")):
        for n in names:
            if n.endswith((".cpp", ".h")):
                with open(os.path.join(folder, n), encoding="utf-8", errors="replace") as f:
                    text = re.sub(r"//[^\n]*|#include[^\n]*", "", f.read())
                stem = n.rsplit(".", 1)[0]
                found += [(n, p) for p, known in OUTLETS.items() if re.search(p, text) and stem not in {k.rsplit(".", 1)[0] for k in known}]
    return found
