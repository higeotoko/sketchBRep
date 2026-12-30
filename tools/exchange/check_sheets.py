#!/usr/bin/env python3
"""図面一式の PDF・DXF を、別の読み手（ezdxf・PyMuPDF）で開いて、紙に置いた物（sheets.json）と照らす（docs/lanes/exchange2.md）。

    ninja -C build sbr_write_sheets
    QT_QPA_PLATFORM=offscreen build/tests/sbr_write_sheets examples/example_h.sbr <フォルダ> keep
    python3 tools/exchange/check_sheets.py <フォルダ> ... [-v]

見る物：DXF は ezdxf の検査・字・字の高さと位置・塗り・画層・線種・紙の大きさと縮尺。PDF は紙の大きさ・字が検索できるか・字が紙から
出ないか・字の形が入っているか。線の位置・色・太さと JWW は compare_sheets.py。ezdxf と PyMuPDF は確かめにだけ使う。
"""
import collections, json, math, pathlib, sys, unicodedata

import ezdxf
import pymupdf
from ezdxf import bbox

MM = 25.4 / 72
total, said = collections.Counter(), []


def bad(what, where, detail=""):
    total["×" + what] += 1
    said.append(f"{where} {what} {detail}")


def plain(s):
    """空白を除き、形の同じ字を 1 つに。"""
    return "".join(unicodedata.normalize("NFKC", s).translate(str.maketrans("〜−—―", "~---")).split())


def check_dxf(path, sheet, where):
    doc = ezdxf.readfile(path)
    audit = doc.audit()
    for e in list(audit.errors) + list(audit.fixes): bad("ezdxf の検査", where, e.message)
    if doc.encoding != "cp932": bad("字の符号", where, doc.encoding)
    scale, w, h = sheet["scale"], sheet["width"], sheet["height"]
    far = doc.header["$EXTMAX"]
    if abs(far[0] / scale - w) > 0.01 or abs(far[1] / scale - h) > 0.01: bad("DXF の紙の大きさ", where, far)
    space = doc.modelspace()
    kinds = collections.Counter(e.dxftype() for e in space)
    total["DXF 部品"] += sum(kinds.values())
    want = sheet["kinds"]
    if kinds["LINE"] != want.get("line", 0): bad("DXF の線の数", where, (kinds["LINE"], want.get("line", 0)))
    if kinds["ARC"] + kinds["CIRCLE"] != want.get("arc", 0): bad("DXF の円弧の数", where)
    if kinds["POLYLINE"] != want.get("polyline", 0): bad("DXF の折れ線の数", where)
    if want.get("fill", 0) and kinds["SOLID"] < want["fill"]: bad("DXF の塗りの数", where, (kinds["SOLID"], want["fill"]))
    used = {e.dxf.layer for e in space} - {l.dxf.name for l in doc.layers}
    used |= {e.dxf.linetype.upper() for e in space if e.dxf.hasattr("linetype")} - {l.dxf.name.upper() for l in doc.linetypes}
    if used: bad("表に無い画層・線種", where, used)
    words = [e for e in space if e.dxftype() == "TEXT"]
    total["DXF 字"] += len(words)
    if any("?" in e.dxf.text and "?" not in "".join(t[0] for t in sheet["texts"]) for e in words): bad("DXF の字が ?", where)
    k = 0
    for text, x, y, height, angle, ha, va in sheet["texts"]:  # in the same order; a long one in parts
        if k >= len(words): bad("DXF の字が足りない", where, text); break
        first = words[k]
        parts = first.dxf.text
        if abs(first.dxf.height / scale - height) > 1e-3: bad("DXF の字の高さ", where, (text, first.dxf.height / scale, height))
        if abs(math.remainder(math.degrees(angle) - first.dxf.rotation, 360)) > 1e-3: bad("DXF の字の向き", where, text)
        k += 1
        while len(text.encode("cp932", "replace")) > 200 and k < len(words) and plain(parts) != plain(text) and plain(text).startswith(plain(parts + words[k].dxf.text)):
            parts += words[k].dxf.text; k += 1
        if parts == first.dxf.text:
            at = first.dxf.align_point if (ha or va) else first.dxf.insert
            if math.hypot(at[0] / scale - x, at[1] / scale - y) > 0.01: bad("DXF の字の位置", where, text)
    box = bbox.extents((e for e in space if e.dxftype() != "TEXT"), fast=True)
    if box.has_data and (box.extmin.x < -0.5 * scale or box.extmin.y < -0.5 * scale or box.extmax.x > (w + 0.5) * scale or box.extmax.y > (h + 0.5) * scale):
        bad("DXF の線が紙の外", where, (box.extmin / scale, box.extmax / scale))
    return kinds


def check_pdf(page, sheet, where):
    w, h = page.rect.width * MM, page.rect.height * MM
    if abs(w - sheet["width"]) > 0.2 or abs(h - sheet["height"]) > 0.2: bad("PDF の紙の大きさ", where, (w, h))
    total["PDF 紙"] += 1
    chars = collections.Counter()
    for block in page.get_text("rawdict")["blocks"]:
        for line in block.get("lines", []):
            for span in line["spans"]:
                for c in span["chars"]:
                    if c["c"].isspace(): continue
                    total["PDF 字"] += 1
                    x0, y0, x1, y1 = c["bbox"]
                    if c["c"] == "\ufffd": bad("PDF の字の符号が無い", where)
                    if (x0 + x1) / 2 < 0 or (y0 + y1) / 2 < 0 or (x0 + x1) / 2 > page.rect.width or (y0 + y1) / 2 > page.rect.height:
                        bad("PDF の字が紙の外", where, c["c"])
                    chars.update(plain(c["c"]))
    want = collections.Counter(c for t in sheet["texts"] for c in plain(t[0]))
    off = (want - chars) + (chars - want)
    if off: bad("PDF の字の数", where, dict(off))
    for font in page.get_fonts():
        if font[1] in ("n/a", ""): bad("PDF に字の形が入っていない", where, font)
    joined = plain(page.get_text())
    for text, *_ in sheet["texts"]:
        total["PDF 検索した言葉"] += 1
        if plain(text) not in joined: bad("PDF で検索できない", where, text)


verbose = "-v" in sys.argv
for folder in [pathlib.Path(a) for a in sys.argv[1:] if a != "-v"]:
    sheets = json.loads((folder / "sheets.json").read_text(encoding="utf-8"))
    whole = pymupdf.open(folder / "set.pdf")
    if len(whole) != len(sheets): bad("一式の PDF の枚数", folder.name, len(whole))
    papers = collections.Counter()
    for i, sheet in enumerate(sheets):
        where = f"{folder.name}/{sheet['number']} {sheet['name']}"
        papers[sheet["paper"], sheet["scale"]] += 1
        check_dxf(folder / (sheet["number"] + ".dxf"), sheet, where)
        check_pdf(whole[i], sheet, where)
    size = {e: sum(p.stat().st_size for p in folder.glob("*." + e)) for e in ("dxf", "jww")}
    print(f"{folder.name}: {len(sheets)} 枚、一式の PDF {(folder / 'set.pdf').stat().st_size / 1e6:.1f} MB、DXF 計 {size['dxf'] / 1e6:.1f} MB、JWW 計 {size['jww'] / 1e6:.1f} MB、紙と縮尺 {dict(papers)}")
for k, v in sorted(total.items()): print(f"  {k}: {v}")
for line in said if verbose else said[:15]: print("   ", line)
sys.exit(any(k.startswith("×") for k in total))
