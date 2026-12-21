"""Lane region1: municipalities at a date carried forward to today's codes through e-Stat's 廃置分合等 records.

Data (SBR_NATIONAL_SRC, default ./src: fetched as docs/lanes/region1.md §2 lists; not in git):
  ac_YYYY.csv  市区町村 at a date (標準地域コード, 都道府県, 政令市・郡・支庁, 市区町村)
  abs_all.csv  廃置分合等 1970-01-01 .. 2026-12-31 (with 支庁・振興局等内郡)
"""
import csv, re, sys, os, collections

SRC = os.environ.get("SBR_NATIONAL_SRC") or os.path.join(os.path.dirname(os.path.abspath(__file__)), "src")
TOKEN = re.compile(r"([^、()（）\s,，]+?)\((?:[^()]*?、)?(\d{5})\)")


def is_ward(code):
    # 政令市の区 (xx101..xx199, not 東京都の特別区)
    # 政令市 whose own code is in that range: 川崎・相模原・浜松・堺・福岡
    return code[:2] != "13" and 101 <= int(code[2:]) <= 199 and code not in ("14130", "14150", "22130", "27140", "40130")


def is_aggregate(code):
    # 政令市 itself (xx100/130/140/150) is kept; 13100 特別区部 is an aggregate
    return code == "13100"


def snapshot(name):
    out = []
    for r in csv.DictReader(open(os.path.join(SRC, name), encoding="utf-8")):
        code, pref, parent, self_ = r["標準地域コード"], r["都道府県"], r["政令市･郡･支庁･振興局等"], r["市区町村"]
        if not self_ and parent.endswith("市") and (code[2:] == "100" or code in ("14130", "14150", "22130", "27140", "40130")):
            self_, parent = parent, ""  # the 政令市 itself
        if not self_ or is_ward(code) or is_aggregate(code):
            continue
        out.append({"code": code, "pref": pref, "parent": parent, "name": self_})
    return out


def events():
    rows = list(csv.DictReader(open(os.path.join(SRC, "abs_all.csv"), encoding="utf-8")))
    seen, out = set(), []
    for r in rows:
        key = (r["廃置分合等施行年月日"], r["改正事由"], r["事由パターン"])
        if key in seen:
            continue
        seen.add(key)
        out.append({"date": r["廃置分合等施行年月日"], "kind": r["事由パターン"], "text": r["改正事由"]})
    # within a day: the mergers first, then the changes of name / kind (牛堀町 into 潮来町, then 潮来町 a city)
    out.sort(key=lambda e: (e["date"], 0 if ("合併" in e["kind"]) else 1))
    return out, rows


def city_of(code, cities):
    if not is_ward(code):
        return code
    best = None
    for c in cities:
        if c[:2] == code[:2] and int(c) < int(code) and (best is None or int(c) > int(best)):
            best = c
    return best or code


def moves(ev, cities):
    """[(from codes), to code] of one event; [] when it changes no municipality."""
    k, t = ev["kind"], ev["text"].strip().split("\n")[0].strip()
    if k in ("郡の廃止", "郡の新設", "区の新設", "分離", "区の再編"):
        return []
    toks = [(n, c) for n, c in TOKEN.findall(t)]
    if not toks:
        return []
    if all(is_ward(c) for _, c in toks):
        return []  # the wards of one city: no municipality changes
    if k == "編入合併":
        head, _, tail = t.partition("が")
        src = [c for _, c in TOKEN.findall(head)]
        dst = TOKEN.findall(tail)
        if not src or not dst:
            raise ValueError(t)
        return [(src, city_of(dst[0][1], cities))]
    if k.startswith("新設合併"):
        m = re.search(r"合併し、(.+?)を新設$", t.strip())
        if not m:
            raise ValueError(t)
        tail = m.group(1)
        head = t[: t.index("合併し、")]
        src = [c for _, c in TOKEN.findall(head)]
        made = TOKEN.findall(tail)
        if made:
            return [(src, city_of(made[-1][1], cities))]
        # コード追加なし: the new one keeps the code of the source of its name
        same = [c for n, c in TOKEN.findall(head) if n == tail] or [c for n, c in TOKEN.findall(head) if n.endswith(tail)]
        if len(same) != 1:
            raise ValueError("no code for %s: %s" % (tail, t))
        return [(src, same[0])]
    if k == "郡の区域変更":
        head, _, tail = t.partition("が")
        a, b = [c for _, c in TOKEN.findall(head)], [c for _, c in TOKEN.findall(tail)]
        if len(a) != len(b):
            raise ValueError(t)
        return [([x], y) for x, y in zip(a, b)]
    if k in ("町制施行", "市制施行", "名称変更", "都市種別変更", "政令指定都市施行"):
        if len(toks) < 2:
            return []
        return [([toks[0][1]], city_of(toks[1][1], cities))]
    raise ValueError("unknown kind %s: %s" % (k, t))


def carry(snap_name, snap_date):
    """{today's code: [entities of the snapshot]} and the entities' end codes."""
    ents = snapshot(snap_name)
    evs, _ = events()
    cities = {e["code"] for name in ("ac_1980.csv", "ac_2000.csv", "ac_2001.csv", "ac_2019.csv", "ac_now.csv")
              for e in snapshot(name) if int(e["code"][2:]) % 10 == 0 or e["code"][2:] in ("100", "130", "140", "150")}
    cur = {i: e["code"] for i, e in enumerate(ents)}
    for ev in evs:
        if ev["date"] <= snap_date:
            continue
        for src, dst in moves(ev, cities):
            srcs = {city_of(c, cities) for c in src}
            for i in cur:
                if cur[i] in srcs:
                    cur[i] = dst
    now = {e["code"]: e for e in snapshot("ac_now.csv")}
    by = collections.defaultdict(list)
    lost = []
    for i, e in enumerate(ents):
        if cur[i] in now:
            by[cur[i]].append(e)
        else:
            lost.append((e, cur[i]))
    missing = [c for c in now if c not in by]
    return by, lost, missing, now


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    for snap, d in (("ac_1980.csv", "1980-11-27"), ("ac_2000.csv", "2000-05-31"), ("ac_2001.csv", "2001-08-01"), ("ac_2019.csv", "2019-05-01")):
        by, lost, missing, now = carry(snap, d)
        print(snap, "entities ->", sum(len(v) for v in by.values()), "today", len(now), "lost", len(lost), "missing", len(missing))
        for e, c in lost[:8]:
            print("   lost", e, c)
        for c in missing[:8]:
            print("   missing", now[c])
