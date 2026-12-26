"""docs/lanes/houses3.md：`export_drawing_set` の DXF を、見るための絵（PNG）と字の一覧（sheets.txt）にする。

    uv run --with pillow python tools/examples/houses3/sheets_png.py <DXF のフォルダ> <絵のフォルダ> [--width 2400] [--only A-24,A-27]

画面を出さない sbr_cli には絵を出す命令が無いので、その代わり。線の太さ・字の形はアプリの PDF と違う。
"""
import argparse
import math
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

COLORS = {"CUT": (0, 0, 0), "HIDDEN": (120, 120, 220), "HEIGHT_LIMIT": (0, 90, 230), "DIMENSION": (0, 120, 0),
          "BOUNDARY": (200, 0, 0), "GRID": (190, 110, 0), "TEXT": (0, 0, 0)}
FONTS = {}

FACES = ("C:/Windows/Fonts/msgothic.ttc", "/usr/share/fonts/opentype/ipafont-gothic/ipag.ttf", "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc", "/usr/share/fonts/truetype/wqy/wqy-zenhei.ttc")
FACE = next((f for f in FACES if Path(f).is_file()), FACES[0])


def font(px):
    px = max(6, int(px))
    if px not in FONTS:
        FONTS[px] = ImageFont.truetype(FACE, px)
    return FONTS[px]


def color(layer):
    for key, value in COLORS.items():
        if key in layer.upper():
            return value
    return (60, 60, 60)


def read(path):
    raw = path.read_bytes()
    try:
        text = raw.decode("utf-8")
    except UnicodeDecodeError:
        text = raw.decode("cp932", "replace")
    lines = text.splitlines()
    ents, cur, inside = [], None, False
    for i in range(0, len(lines) - 1, 2):
        code, value = lines[i].strip(), lines[i + 1]
        if code == "0":
            cur = {"type": value.strip()}
            ents.append(cur)
        elif cur is not None:
            cur.setdefault(code, value)
            if cur["type"] == "SECTION" and code == "2":
                inside = value.strip() == "ENTITIES"
        if cur is not None and code == "0":
            cur["in"] = inside
    shapes, poly = [], None
    for e in ents:
        if not e.get("in"):
            continue
        kind, layer = e["type"], e.get("8", "")
        at = lambda a, b: (float(e[a]), float(e[b]))  # noqa: B023
        if kind == "POLYLINE":
            poly = {"layer": layer, "pts": [], "closed": int(e.get("70", "0")) & 1}
        elif kind == "VERTEX" and poly is not None:
            poly["pts"].append(at("10", "20"))
        elif kind == "SEQEND" and poly is not None:
            shapes.append(("poly", poly))
            poly = None
        elif kind == "LINE":
            shapes.append(("poly", {"layer": layer, "pts": [at("10", "20"), at("11", "21")], "closed": 0}))
        elif kind == "SOLID":
            pts = [at("10", "20"), at("11", "21")] + ([at("13", "23")] if "13" in e else []) + [at("12", "22")]
            shapes.append(("solid", {"layer": layer, "pts": pts}))
        elif kind == "CIRCLE":
            shapes.append(("circle", {"layer": layer, "pts": [at("10", "20")], "r": float(e["40"])}))
        elif kind == "TEXT":
            p = at("11", "21") if "11" in e else at("10", "20")
            shapes.append(("text", {"layer": layer, "pts": [p], "h": float(e["40"]), "s": e.get("1", ""), "a": float(e.get("50", "0")),
                                    "ha": int(e.get("72", "0")), "va": int(e.get("73", "0"))}))
    return shapes


def draw(shapes, width):
    xs = [p[0] for _, s in shapes for p in s["pts"]]
    ys = [p[1] for _, s in shapes for p in s["pts"]]
    x0, y0 = min(xs), min(ys)
    scale = (width - 20) / max(1.0, max(xs) - x0)
    height = int((max(ys) - y0) * scale) + 20
    img = Image.new("RGB", (width, height), "white")
    d = ImageDraw.Draw(img)

    def at(p):
        return (10 + (p[0] - x0) * scale, height - 10 - (p[1] - y0) * scale)

    for kind, s in shapes:
        c = color(s["layer"])
        pts = [at(p) for p in s["pts"]]
        if kind == "solid":
            d.polygon(pts, fill=(170, 170, 170))
        elif kind == "circle":
            (x, y), r = pts[0], s["r"] * scale
            d.ellipse([x - r, y - r, x + r, y + r], outline=c)
        elif kind == "poly" and len(pts) > 1:
            pts += [pts[0]] if s["closed"] else []
            if "HIDDEN" in s["layer"].upper():
                for a, b in zip(pts, pts[1:]):
                    n = max(1, int(math.dist(a, b) / 8))
                    for i in range(0, n, 2):
                        q = [(a[0] + (b[0] - a[0]) * t / n, a[1] + (b[1] - a[1]) * t / n) for t in (i, min(n, i + 1))]
                        d.line(q, fill=c, width=1)
            else:
                d.line(pts, fill=c, width=2 if "CUT" in s["layer"].upper() else 1)
    for kind, s in shapes:
        if kind != "text" or not s["s"].strip():
            continue
        px, c = s["h"] * scale * 1.15, color(s["layer"])
        f = font(px)
        w = d.textlength(s["s"], font=f)
        # The word's box about its anchor, then turned about the anchor.
        ox = {0: 0, 1: -w / 2, 2: -w, 4: -w / 2}.get(s["ha"], 0)
        oy = {0: -px, 1: -px, 2: -px / 2, 3: 0}.get(s["va"], -px)
        x, y = at(s["pts"][0])
        if abs(s["a"]) < 0.01:
            d.text((x + ox, y + oy), s["s"], font=f, fill=c)
            continue
        word = Image.new("RGBA", (int(w) + 4, int(px * 1.3) + 4), (255, 255, 255, 0))
        ImageDraw.Draw(word).text((2, 2), s["s"], font=f, fill=c + (255,))
        turned = word.rotate(s["a"], expand=True)
        t = math.radians(s["a"])
        mx, my = ox + w / 2, oy + px / 2
        cx, cy = x + mx * math.cos(t) + my * math.sin(t), y - mx * math.sin(t) + my * math.cos(t)
        img.paste(turned, (int(cx - turned.width / 2), int(cy - turned.height / 2)), turned)
    return img


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("dxf")
    ap.add_argument("png")
    ap.add_argument("--width", type=int, default=2400)
    ap.add_argument("--only", default="")
    a = ap.parse_args()
    sys.stdout.reconfigure(encoding="utf-8", errors="backslashreplace")
    out = Path(a.png)
    out.mkdir(parents=True, exist_ok=True)
    only = {s for s in a.only.split(",") if s}
    words = []
    for path in sorted(Path(a.dxf).glob("*.dxf"), key=lambda p: [int(t) if t.isdigit() else t for t in p.name.replace("_", "-").split("-")[1:2]]):
        if only and path.name.split("_")[0] not in only:
            continue
        shapes = read(path)
        if not shapes:
            print("空の紙", path.name)
            continue
        draw(shapes, a.width).save(out / (path.stem + ".png"))
        words.append("## " + path.stem)
        words += [s["s"] for k, s in shapes if k == "text" and s["s"].strip()]
    (out / "sheets.txt").write_text("\n".join(words) + "\n", encoding="utf-8")
    print(len(list(out.glob("*.png"))), "枚")


if __name__ == "__main__":
    main()
