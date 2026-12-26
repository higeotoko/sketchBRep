"""Lane region1: the national region values per today's municipality code, from the notices' own text.

Z  : 昭55建告1793 第1 (MLIT notice DB PDF 00006623, read with pdfplumber) -> municipalities of 1980-11-27
V0 : 平12建告1454 第2 (建築研究所 H16 講習会資料の本文の写し, every name checked against MLIT's own draft n041 of
     2000-05) -> municipalities of 2000-05-31
省エネ: 平28国交告265 別表第10 (令和元年 783 号改正後; MLIT 地域区分新旧表 令和2年7月時点 の改正後の欄)
     -> municipalities of 2019-05-01; 括弧の旧区域 2001-08-01
Lineage: e-Stat 廃置分合等 (lineage.py).
"""
import csv, json, os, re, sys, collections, datetime

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lineage as L

SRC = L.SRC
PREFS = ["北海道", "青森県", "岩手県", "宮城県", "秋田県", "山形県", "福島県", "茨城県", "栃木県", "群馬県", "埼玉県", "千葉県",
         "東京都", "神奈川県", "新潟県", "富山県", "石川県", "福井県", "山梨県", "長野県", "岐阜県", "静岡県", "愛知県", "三重県",
         "滋賀県", "京都府", "大阪府", "兵庫県", "奈良県", "和歌山県", "鳥取県", "島根県", "岡山県", "広島県", "山口県", "徳島県",
         "香川県", "愛媛県", "高知県", "福岡県", "佐賀県", "長崎県", "熊本県", "大分県", "宮崎県", "鹿児島県", "沖縄県"]
PREF_RE = "|".join(PREFS)
VARIANTS = [("桧", "檜"), ("ヶ", "ケ"), ("諌", "諫"), ("梼", "檮"), ("條", "条"), ("狭間", "挾間"), ("舘", "館")]


def norm(s):
    for a, b in VARIANTS:
        s = s.replace(a, b)
    return s


KANJI_NUM = {"〇": 0, "一": 1, "二": 2, "三": 3, "四": 4, "五": 5, "六": 6, "七": 7, "八": 8, "九": 9}


def hokkaido_gun():
    gun = {}
    for r in csv.DictReader(open(os.path.join(SRC, "abs_all.csv"), encoding="utf-8")):
        if r["支庁・振興局等内郡"] and r["市区町村"]:
            gun[(r["都道府県"], r["標準地域コード"], r["市区町村"])] = r["支庁・振興局等内郡"]
    # Lane lawaudit1: the row of a merger that keeps the code and the name writes the 郡 after it. 八雲町 (2005-10-01 with
    # 熊石町): 二海郡 is the new 郡; in 1980 and 2000 the town was in 山越郡 (八雲町公式サイト 八雲町史). Read as 二海郡 it fell
    # out of 「山越郡」 of both notices (Z 1.0 for 0.9, V0 30 for 36).
    gun[("北海道", "01346", "八雲町")] = "山越郡"
    return gun


def hokkaido_gun_now():
    """北海道の町村の郡 as 北海道庁 lists the town halls' addresses (src/hk_addr.xlsx: 道内市町村の所在地・電話番号・メール
    アドレスなど, 2026-04-01; 「虻田郡ニセコ町字…」). For a town e-Stat's 廃置分合等 rows never name since 1970 (no merger, no
    change of name or 郡), so the 郡 it had in 1980 and 2000 is today's. The 北方領土's villages are not in the list."""
    import openpyxl
    sheet = openpyxl.load_workbook(os.path.join(SRC, "hk_addr.xlsx"), read_only=True).worksheets[0]
    out, town = {}, ""
    for row in sheet.iter_rows(values_only=True):
        cells = ["" if c is None else re.sub(r"[ 　]", "", str(c)).strip() for c in row]
        first = cells[0].split("\n")[0] if cells else ""
        if re.search("[市町村]$", first):
            town = first
        if not town or town.endswith("市"):
            continue
        for c in cells[1:]:
            m = re.match(r"(?:北海道)?([^0-9]{1,5}?郡)(.*)", c)
            if m and norm(m.group(2)).startswith(norm(town)):
                if out.setdefault(town, m.group(1)) != m.group(1):
                    raise ValueError("two 郡 for " + town)
    return out


class Snap:
    """The municipalities at a date, and their 郡 (北海道: from e-Stat's 廃置分合等 rows, else unknown)."""

    def __init__(self, name):
        self.ents = L.snapshot(name)
        hk, hk_now = hokkaido_gun(), hokkaido_gun_now()
        for e in self.ents:
            if e["parent"].endswith("支庁") or e["pref"] == "北海道":  # a 支庁's towns: their 郡 from the 廃置分合等 rows
                e["gun"] = hk.get((e["pref"], e["code"], e["name"])) if not e["name"].endswith("市") else ""
                if e["gun"] is None and e["pref"] == "北海道" and not "01695" <= e["code"] <= "01700":
                    e["gun"] = hk_now.get(e["name"])
                if e["gun"] is None and e["pref"] == "東京都":
                    e["gun"] = ""  # 東京都の島の町村 belong to no 郡
            else:
                e["gun"] = e["parent"] if e["parent"].endswith("郡") else ""
        self.by_pref = collections.defaultdict(list)
        for e in self.ents:
            self.by_pref[e["pref"]].append(e)

    def names(self, pref):
        out = set()
        for e in self.by_pref[pref]:
            out.add(e["name"])
            if e["gun"]:
                out.add(e["gun"])
        if pref == "北海道":  # every 郡 the notices may name (the towns' membership may be unknown)
            out |= {g for (p, c, n), g in hokkaido_gun().items() if p == pref}
        return out


def tokenize(text, names, pref, problems):
    """Items of a list: ('name', X) or ('within', 郡, [towns]); text has no separators we can trust."""
    s = norm(re.sub(r"\s+", "", text))
    real = {norm(n): n for n in names}
    ordered = sorted(real, key=len, reverse=True)
    items, i = [], 0
    while i < len(s):
        if s[i] in "、":
            i += 1
            continue
        m = None
        for n in ordered:
            if s.startswith(n, i):
                m = n
                break
        if s.startswith("23区", i) or s.startswith("二十三区", i):
            items.append(("name", "特別区"))
            i += 3 if s.startswith("23区", i) else 4
            continue
        if not m and pref == "北海道":
            g = re.match(r"[^、（）]{1,4}?郡", s[i:])
            if g:
                m = g.group(0)
                real.setdefault(m, m)
        if not m:
            j = i
            while j < len(s) and s[j] not in "、" and not any(s.startswith(n, j) for n in ordered[:400] if len(n) > 2):
                j += 1
            problems.append((pref, s[i:j or i + 1]))
            i = max(j, i + 1)
            continue
        i += len(m)
        rest = s[i:]
        q = re.match(r"(（[^）]*）)?のうち", rest)
        q2 = re.match(r"（([^）]*支庁)）(?!のうち)", rest)
        if m.endswith("郡") and q2 and not q:  # 中川郡（上川支庁）: the 郡's part in that 支庁
            i += q2.end()
            items.append(("gun_in", real.get(m, m), q2.group(1)))
            continue
        if m.endswith("郡") and q:
            i += q.end()
            towns = []
            while True:
                t = None
                for n in ordered:
                    if s.startswith(n, i) and n[-1] in "町村":
                        t = n
                        break
                if not t:
                    problems.append((pref, "のうちの後: " + s[i:i + 12]))
                    break
                towns.append(real.get(t, t))
                i += len(t)
                if s.startswith("、", i):
                    i += 1
                    continue
                if s.startswith("及び", i):
                    i += 2
                    continue
                break
            items.append(("within", real.get(m, m), towns, (q.group(1) or "")))
        else:
            items.append(("name", real.get(m, m)))
    return items


def parse_groups(text, value_of_group):
    """[(value, pref, mode, body)] from a notice's list: mode 'whole' / 'within' / 'except'."""
    out = []
    for g in value_of_group(text):
        val, body = g
        parts = re.split(r"(?=(?:%s)(?:のうち|（|$|\n))" % PREF_RE, body)
        for p in parts:
            p = p.strip()
            if not p:
                continue
            m = re.match(r"(%s)(のうち|（(.*?)を除く。）)?(.*)" % PREF_RE, p, re.S)
            if not m:
                continue
            pref, kind, exc, rest = m.group(1), m.group(2) or "", m.group(3), m.group(4)
            mode = "within" if kind == "のうち" else ("except" if exc else "whole")
            out.append((val, pref, mode, rest if mode == "within" else (exc or "")))
    return out


def assign(snap, groups, default, label, problems):
    """value per entity index of the snapshot; None for unknown."""
    val = {}
    unknown = set()
    for idx, e in enumerate(snap.ents):
        val[idx] = default
    by_name = collections.defaultdict(list)
    for idx, e in enumerate(snap.ents):
        by_name[(e["pref"], e["name"])].append(idx)
    by_gun = collections.defaultdict(list)
    for idx, e in enumerate(snap.ents):
        if e["gun"]:
            by_gun[(e["pref"], e["gun"])].append(idx)
    hk_unknown = [idx for idx, e in enumerate(snap.ents) if e["pref"] == "北海道" and e["gun"] is None]

    def targets(pref, items):
        out = set()
        for it in items:
            if it[0] == "name":
                n = it[1]
                if n == "特別区":
                    out |= {i for i, e in enumerate(snap.ents) if e["pref"] == "東京都" and e["name"].endswith("区")}
                elif (pref, n) in by_name and not n.endswith("郡"):
                    out |= set(by_name[(pref, n)])
                elif n.endswith("郡"):
                    out |= set(by_gun.get((pref, n), []))
                    if not by_gun.get((pref, n)):
                        problems.append((label, pref, "郡 with no towns", n))
                    if pref == "北海道":
                        unknown.update(hk_unknown)  # a 郡 named: the towns of unknown 郡 may be in it
                else:
                    problems.append((label, pref, "no such", n))
            elif it[0] == "gun_in":
                _, gun, shicho = it
                out |= {i for i in by_gun.get((pref, gun), []) if snap.ents[i]["parent"] == shicho}
                if pref == "北海道":
                    unknown.update(hk_unknown)
            else:
                _, gun, towns, note = it
                for t in towns:
                    hit = [i for i in by_name.get((pref, t), []) if snap.ents[i]["gun"] in (gun, None)]
                    if not hit:
                        problems.append((label, pref, "town not in 郡", gun + note, t))
                    out |= set(hit)
        return out

    for v, pref, mode, body in groups:
        if mode == "whole":
            for i, e in enumerate(snap.ents):
                if e["pref"] == pref:
                    val[i] = v
        elif mode == "except":
            items = tokenize(body.replace("及び", "、"), snap.names(pref), pref, problems)
            ex = targets(pref, items)
            for i, e in enumerate(snap.ents):
                if e["pref"] == pref and i not in ex:
                    val[i] = v
        else:
            items = tokenize(body, snap.names(pref), pref, problems)
            for i in targets(pref, items):
                val[i] = v
    for i in unknown:
        if snap.ents[i]["gun"] is None:
            val[i] = None
    return val


def per_today(snap, snap_name, snap_date, val):
    by, lost, missing, now = L.carry(snap_name, snap_date)
    index = {(e["code"], e["name"]): i for i, e in enumerate(snap.ents)}
    out = {}
    for code, ents in by.items():
        vals = [(val[index[(e["code"], e["name"])]], e) for e in ents]
        distinct = {v for v, _ in vals}
        if None in distinct:
            out[code] = {"unverified": True, "parts": [{"former": e["name"], "value": v} for v, e in vals]}
        elif len(distinct) == 1:
            out[code] = {"value": vals[0][0]}
        else:
            out[code] = {"split": [{"former": e["name"], "value": v} for v, e in vals]}
    return out, now


# ---------------------------------------------------------------------------------------------------------------- Z
def z_groups_text():
    t = open(os.path.join(SRC, "z.txt"), encoding="utf-8").read()
    a = t.index("第一 Zの数値")
    b = t.index("第二 Rtを算出する方法")
    body = re.sub(r"<<PAGE>>", "", t[a:b])
    return body


def z_value_groups(body):
    marks = [(m.start(), m.group(1)) for m in re.finditer(r"（(二|三|四)）(?!に掲げる|から|まで)", body)]  # not 「（（三）に掲げる市及び郡を除く。）」 (lane lawaudit1: 大分県・宮崎県 were read as （三）)
    vals = {"二": 0.9, "三": 0.8, "四": 0.7}
    out = []
    for k, (pos, n) in enumerate(marks):
        end = marks[k + 1][0] if k + 1 < len(marks) else len(body)
        seg = body[pos + 3:end]
        seg = re.sub(r"[〇一]\W[〇一二三四五六七八九]", "", seg)  # the value written at the head line (〇・九 …)
        out.append((vals[n], seg))
    return out


# --------------------------------------------------------------------------------------------------------------- V0
V0_FIXES = {  # the 建築研究所 copy's misprints, each found as written in MLIT's draft n041 (checked below)
    "小博市": "小樽市", "美農市": "美濃市", "美農加茂市": "美濃加茂市", "宝飾郡": "宝飯郡", "三万郡": "三方郡",
    "野市市": "野田市", "朝霧市": "朝霞市", "東大津市": "泉大津市", "営崎県": "宮崎県", "営崎郡": "宮崎郡",
    "始良郡": "姶良郡", "五ケ煎町": "五ヶ瀬町", "牛掘町": "牛堀町", "南秋郡": "南秋田郡",
    "鹿島市　鹿島郡のうち神栖町": "鹿嶋市　鹿島郡のうち神栖町",
}
# names the vertical text of the draft splits or writes with another glyph, each seen there by eye (src/n041.txt, the vertical text read by vertical_text.py):
# 佐賀町 「…佐|賀町及び大方町」, 奈良尾町 「有川町及び奈良|尾町」, 細江町 「引佐郡のうち細-6江町」, 檜山郡 「桧山郡爾志郡」,
# 檮原町 「梼原町」, 諫早市 「諫早市」, 四條畷市 「四條畷市」
DRAFT_SEEN = {"佐賀町", "奈良尾町", "細江町", "檜山郡", "檮原町", "諌早市", "四条畷市"}


def v0_body():
    t = open(os.path.join(SRC, "v0_kenken.txt"), encoding="utf-8").read()
    a = t.index("(2)から(9)までに掲げる地方以外の地方")
    b = t.index("第3\n令第87条第1項")
    body = t[a:b]
    for k, v in V0_FIXES.items():
        body = body.replace(k, v)
    return body


def v0_value_groups(body):
    marks = [(m.start(), int(m.group(1))) for m in re.finditer(r"\n\((\d)\)\n", body)]
    out = []
    for k, (pos, n) in enumerate(marks):
        end = marks[k + 1][0] if k + 1 < len(marks) else len(body)
        seg = body[pos:end]
        v = int(re.search(r"\n(\d\d)\n", seg).group(1))
        seg = re.sub(r"\n\d\d\n", "\n", seg[4:])
        out.append((v, seg))
    return out


def check_v0_against_draft(body, problems):
    draft = re.sub(r"\s|<<PAGE \d+>>", "", open(os.path.join(SRC, "n041.txt"), encoding="utf-8").read())
    a = draft.find("第二令第八十七条")
    draft = draft[a:]
    names = set(re.findall(r"[^\s　、()0-9]+?(?:市|郡|町|村|区)", body.replace("のうち", "　").replace("及び", "　")))
    misses = sorted(n for n in names if n not in draft and n.replace("ヶ", "ケ") not in draft and n.replace("ケ", "ヶ") not in draft)
    misses = [n for n in misses if n not in DRAFT_SEEN]
    for n in misses:
        problems.append(("V0 draft", "not in MLIT draft", n))
    return misses


# ----------------------------------------------------------------------------------------------------------- 省エネ
def energy_rows():
    t = open(os.path.join(SRC, "chiiki_L.txt"), encoding="utf-8").read()
    a = t.index("地域の区分 都道府県名 市町村")
    b = t.index("備考 この表に掲げる区域")
    body = re.sub(r"\n\d+/17\n<<PAGE>>\n|\n<<PAGE>>\n", "\n", t[a:b])
    body = body.replace("（削る） （削る）", "")
    lines = body.split("\n")[1:]
    rows, zone, pref, buf = [], None, None, []

    def flush():
        if pref and buf:
            rows.append((zone, pref, "".join(buf)))

    for ln in lines:
        ln = ln.strip()
        if not ln:
            continue
        m = re.match(r"^([1-8]) (%s) (.*)$" % PREF_RE, ln)
        m2 = re.match(r"^(%s) (.*)$" % PREF_RE, ln)
        if m:
            flush()
            zone, pref, buf = int(m.group(1)), m.group(2), [m.group(3)]
        elif m2:
            flush()
            pref, buf = m2.group(1), [m2.group(2)]
        elif re.match(r"^[1-8]( |$)", ln):
            flush()
            zone, pref, buf = int(ln[0]), None, []
        else:
            buf.append(ln)
    flush()
    return rows


def energy_assign(problems):
    snap = Snap("ac_2019.csv")
    old = Snap("ac_2001.csv")
    by19, _, _, now = L.carry("ac_2019.csv", "2019-05-01")
    by01, _, _, _ = L.carry("ac_2001.csv", "2001-08-01")
    code19 = {}
    for code, ents in by19.items():
        for e in ents:
            if "01695" <= code <= "01700":
                continue  # 北方領土の村 (no row of the table; 泊村 is 後志's)
            code19[(e["pref"], norm(e["name"]))] = code
    special = [c for c, ents in by19.items() if ents[0]["pref"] == "東京都" and ents[0]["name"].endswith("区")]
    result = {}
    for zone, pref, text in energy_rows():
        text = norm(text.replace("(", "（").replace(")", "）")).replace("東京23区", "特別区")
        if text.strip("、") in ("全ての市町", "全ての市町村"):
            for e in snap.by_pref[pref]:
                c = code19[(pref, norm(e["name"]))]
                result.setdefault(c, []).append((zone, None, None))
            continue
        for item in re.findall(r"[^、（]+(?:（[^）]*）)?", text):
            item = item.strip("、 ")
            if not item:
                continue
            m = re.match(r"^(.+?)(?:（(.*)）)?$", item)
            name, cond = m.group(1), m.group(2)
            if name == "特別区":
                for c in special:
                    result.setdefault(c, []).append((zone, None, None))
                continue
            if (pref, name) not in code19:
                problems.append(("energy", pref, "no such 2019 name", name))
                continue
            c = code19[(pref, name)]
            if not cond:
                result.setdefault(c, []).append((zone, None, None))
                continue
            mm = re.match(r"^(.*)に限る。$|^(.*)を除く。$", cond)
            olds = re.split(r"、", (mm.group(1) or mm.group(2)))
            olds = [o.replace("旧", "", 1) for o in olds]
            kind = "only" if mm.group(1) else "except"
            parts = {norm(e["name"]) for e in by01.get(c, [])}
            for o in olds:
                if o not in parts and not any(p.endswith(o) or o.endswith(p) for p in parts):
                    # 「旧勢多郡東村」: a 郡 written before the name
                    if not any(o.endswith(p) for p in parts):
                        problems.append(("energy", pref, name, "former not found", o, sorted(parts)))
            result.setdefault(c, []).append((zone, kind, olds))
    out = {}
    for code in now:
        rows = result.get(code)
        if not rows:
            out[code] = {"missing": True}
            continue
        parts = [norm(e["name"]) for e in by01.get(code, [])]
        if len(rows) == 1 and rows[0][1] is None:
            out[code] = {"value": rows[0][0]}
            continue
        zone_of = {}
        for zone, kind, olds in rows:
            def hit(p):
                return any(p == o or o.endswith(p) for o in olds)
            for p in parts:
                if kind is None or (kind == "only" and hit(p)) or (kind == "except" and not hit(p)):
                    if p in zone_of and zone_of[p] != zone:
                        problems.append(("energy", code, "two zones for", p, zone_of[p], zone))
                    zone_of[p] = zone
        left = [p for p in parts if p not in zone_of]
        if left:
            problems.append(("energy", code, now[code]["name"], "former parts with no zone", left))
        zs = set(zone_of.values())
        if len(zs) == 1 and not left:
            out[code] = {"value": zs.pop()}
        else:
            out[code] = {"split": [{"former": p, "value": zone_of.get(p)} for p in parts]}
    return out


def main():
    sys.stdout.reconfigure(encoding="utf-8")
    problems = []
    # Z
    s80 = Snap("ac_1980.csv")
    zg = parse_groups(z_groups_text(), z_value_groups)
    zval = assign(s80, zg, 1.0, "Z", problems)
    z, now = per_today(s80, "ac_1980.csv", "1980-11-27", zval)
    # V0
    s00 = Snap("ac_2000.csv")
    body = v0_body()
    check_v0_against_draft(body, problems)
    vg = parse_groups(body, v0_value_groups)
    vval = assign(s00, vg, 30, "V0", problems)
    v0, _ = per_today(s00, "ac_2000.csv", "2000-05-31", vval)
    # 省エネ
    en = energy_assign(problems)
    rows = []
    for code, e in sorted(now.items()):
        rows.append({"code": code, "pref": e["pref"], "name": e["name"], "parent": e["parent"],
                     "z": z.get(code, {"missing": True}), "v0": v0.get(code, {"missing": True}),
                     "energy_zone": en.get(code, {"missing": True})})
    json.dump(rows, open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "values.json"), "w", encoding="utf-8"), ensure_ascii=False, indent=0)
    json.dump(problems, open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "problems.json"), "w", encoding="utf-8"), ensure_ascii=False, indent=0)
    for key in ("z", "v0", "energy_zone"):
        c = collections.Counter(next(iter(r[key])) for r in rows)
        print(key, dict(c))
    print("problems", len(problems))
    for p in problems[:80]:
        print("  ", p)


if __name__ == "__main__":
    main()
