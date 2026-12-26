"""Lane region1: write assets/national/jp-municipal-values.json from values.json (build_values.py) and the 特定行政庁's
snow / frost rules read for this lane (横浜市, 熊本県)."""
import json, os, sys, collections

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import lineage
import snow2  # lane snow2: 147 more, read on 2026-12-24
import snow_frost  # lane region2: the 特定行政庁's snow and frost rules read on 2026-12-22

OUT = sys.argv[1]
rows = json.load(open(os.path.join(HERE, "values.json"), encoding="utf-8"))
TODAY = "2026-12-21"

sources = {
    "seismic_z": {
        "title": "昭和55年建設省告示第1793号 第1（Zの数値。改正 昭和62年第1918号・平成19年第597号まで）",
        "url": "https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006623.pdf",
        "checked_on": TODAY, "record": "docs/lanes/region1.md §2",
        "citation": "昭和55年建設省告示第1793号 第1",
        "verification": "primary",
        "verification_text": "国交省の告示データベースの本文（PDF）で、表の市・郡・町村の名前を 1 つずつ読んだ",
        "names_as_of": "1980-11-27",
        "default_text": "(1)（(2)から(4)までに掲げる地方以外の地方）",
    },
    "wind_v0": {
        "title": "平成12年建設省告示第1454号 第2（V0。令和2年第1437号の改正は第1の地表面粗度区分で、第2の表は変わっていない）",
        "url": "http://web.archive.org/web/20241209002615/https://www.kenken.go.jp/japanese/research/lecture/h16/slide/06-1/ref/No6.htm",
        "url2": "https://www.mlit.go.jp/jutakukentiku/build/s20000523/n041.pdf",
        "checked_on": TODAY, "record": "docs/lanes/region1.md §2",
        "citation": "平成12年建設省告示第1454号 第2",
        "verification": "copy_checked",
        "verification_text": "告示の本文の写し（建築研究所 平成16年講習会資料）を、国交省が公開した告示案（平成12年5月）の名前と 1 つずつ突き合わせた。写しの誤字 15 か所は告示案の字で直した（記録 §2.2）。国交省の告示データベースに 1454 号の PDF は見当たらなかった",
        "names_as_of": "2000-05-31",
        "default_text": "(1)（(2)から(9)までに掲げる地方以外の地方）",
    },
    "energy_zone": {
        "title": "平成28年国土交通省告示第265号 別表第10（令和元年国土交通省告示第783号で改正、令和元年11月16日施行）",
        "url": "https://www.mlit.go.jp/jutakukentiku/shoenehou_assets/img/library/chiikikubun-sinkyuu.pdf",
        "checked_on": TODAY, "record": "docs/lanes/region1.md §2",
        "citation": "平成28年国交省告示第265号 別表第10",
        "verification": "primary",
        "verification_text": "国交省の地域区分新旧表（令和2年7月時点）の改正後の欄で、全部の市町村の名前と括弧の旧区域を読んだ。令和元年5月1日の行政区画（括弧内は平成13年8月1日の旧区画）による",
        "names_as_of": "2019-05-01", "former_as_of": "2001-08-01",
    },
    "lineage": {
        "title": "政府統計の総合窓口（e-Stat）市区町村名・コード：廃置分合等情報（1970〜）と各日の市区町村",
        "url": "https://www.e-stat.go.jp/municipalities/cities/absorption-separation-of-municipalities",
        "checked_on": TODAY,
        "note": "告示の日の市町村を、廃置分合（編入・新設合併・市制施行・名称変更・郡の区域変更・政令市への移行）でいまのコードまで送った。区域の一部だけの境界変更（字の付け替え）は廃置分合に入らないので見ていない",
    },
    "snow_yokohama": {
        "title": "横浜市建築基準法施行細則 第7条の4（垂直積雪量。令和8年5月1日最終改正）",
        "url": "https://www.city.yokohama.lg.jp/business/bunyabetsu/kenchiku/tetsuduki/jorei/saisoku.files/saisokuR80501.pdf",
        "checked_on": TODAY, "citation": "横浜市建築基準法施行細則 第7条の4", "verification": "primary",
        "verification_text": "市の細則の本文（PDF）で読んだ",
    },
    "frost_yokohama": {
        "title": "横浜市建築基準法施行細則（令和8年5月1日最終改正）の全文に凍結深度の定めは無い",
        "url": "https://www.city.yokohama.lg.jp/business/bunyabetsu/kenchiku/tetsuduki/jorei/saisoku.files/saisokuR80501.pdf",
        "checked_on": TODAY, "citation": "横浜市建築基準法施行細則", "verification": "primary",
        "verification_text": "細則の全文で「凍結」を探して無かった（条例・ほかの規則は見ていない）",
    },
    "snow_kumamoto": {
        "title": "熊本県建築基準法施行細則 第18条の3（垂直積雪量。県のページの抜粋）",
        "url": "https://www.pref.kumamoto.jp/uploaded/attachment/42449.pdf",
        "checked_on": TODAY, "citation": "熊本県建築基準法施行細則 第18条の3", "verification": "primary",
        "verification_text": "県が載せる細則の条の抜粋（表の全部）で読んだ。熊本市・八代市・天草市は各市の定め（ここでは読んでいない）",
    },
}

# 熊本県 細則 第18条の3: one value for the whole town only where the table says so without a district or a height.
KUMAMOTO_WHOLE = {"苓北町": 0.15, "荒尾市": 0.20, "水俣市": 0.20, "玉名市": 0.20, "宇土市": 0.20, "上天草市": 0.20,
                  "玉東町": 0.20, "長洲町": 0.20, "嘉島町": 0.20, "氷川町": 0.20, "芦北町": 0.20, "津奈木町": 0.20}
KUMAMOTO_OWN = {"熊本市", "八代市", "天草市"}  # 特定行政庁 of their own


def compact(v, key):
    if "value" in v:
        return v["value"]
    if "split" in v:
        return {"split": [[p["former"], p["value"]] for p in v["split"]]}
    if "unverified" in v:
        why = ("北方領土の村。告示は郡の名で掲げ、北海道庁の町村の一覧（所在地）に無いので郡を確かめていない"
               if key in ("seismic_z", "wind_v0") else "確かめていない")
        return {"unverified": why}
    return None


municipalities = collections.OrderedDict()
for r in rows:
    m = {"p": r["pref"], "n": r["name"]}
    for key, src in (("seismic_z", "z"), ("wind_v0", "v0"), ("energy_zone", "energy_zone")):
        v = compact(r[src], key)
        if v is not None:
            m[key] = v
    if r["pref"] == "神奈川県" and r["name"] == "横浜市":
        m["snow"] = {"value_m": 0.30, "source": "snow_yokohama",
                     "note": "告示1455号 第2 の式で出した値が 30 cm を下回る時は、その値（ただし書）"}
        m["frost"] = {"none": True, "source": "frost_yokohama"}
    if r["pref"] == "熊本県" and r["name"] not in KUMAMOTO_OWN:
        if r["name"] in KUMAMOTO_WHOLE:
            m["snow"] = {"value_m": KUMAMOTO_WHOLE[r["name"]], "source": "snow_kumamoto"}
        else:
            m["snow"] = {"needs": ["区域（大字・旧町）", "敷地の標高"], "source": "snow_kumamoto",
                         "note": "細則の表で、町の中の区域と敷地の標高で値が分かれる（その他の区域は 0.06×標高＋21 cm、1 cm 未満切り捨て）。区域と標高を入れるまで未判定"}
    municipalities[r["code"]] = m

by2001, _, _, now = lineage.carry("ac_2001.csv", "2001-08-01")
more, more_sources = snow_frost.rows(now, by2001)
for code, row in more.items():
    for key, value in row.items():
        if key in municipalities[code]:
            raise ValueError("%s %s is given twice" % (code, key))
        municipalities[code][key] = value
sources.update(more_sources)
sources["hokkaido_gun"] = {
    "title": "北海道 道内市町村の所在地・電話番号・メールアドレスなど（令和8年4月1日現在）",
    "url": "https://www.pref.hokkaido.lg.jp/ss/scs/2020dounaisityousonsyozaiti.html", "checked_on": "2026-12-22",
    "note": "北海道の町村の郡を、役場の所在地（「虻田郡ニセコ町…」）で読んだ。e-Stat の廃置分合に 1970 年から一度も出ない町村は、告示の日も同じ郡",
}

rest, rest_sources = snow2.rows(municipalities)
for code, row in rest.items():
    if "snow" in municipalities[code]:
        raise ValueError("%s snow is given twice" % code)
    municipalities[code]["snow"] = row
if set(rest_sources) & set(sources):
    raise ValueError("source names given twice: %s" % sorted(set(rest_sources) & set(sources)))
sources.update(rest_sources)

doc = {
    "id": "jp-municipal-values",
    "note": "lane region1（docs/lanes/region1.md）：市区町村ごとの国の告示の値（Z・V0・省エネの地域の区分）と、特定行政庁の積雪・凍結深度（読んだ所だけ）。値は「候補」：人が確定するまで判定に使わない。unverified の行は確定もできない",
    "checked_on": "2026-12-22",
    "sources": sources,
    "municipalities": municipalities,
}
os.makedirs(os.path.dirname(OUT), exist_ok=True)
with open(OUT, "w", encoding="utf-8", newline="\n") as f:
    # one line per source and per municipality: the build embeds it in pieces cut at line breaks (docs/394)
    f.write("{\n")
    for k in ("id", "note", "checked_on"):
        f.write("%s:%s,\n" % (json.dumps(k), json.dumps(doc[k], ensure_ascii=False)))
    f.write('"sources":{\n')
    f.write(",\n".join("%s:%s" % (json.dumps(k), json.dumps(v, ensure_ascii=False, separators=(",", ":"))) for k, v in sources.items()))
    f.write('\n},\n"municipalities":{\n')
    f.write(",\n".join("%s:%s" % (json.dumps(k), json.dumps(v, ensure_ascii=False, separators=(",", ":"))) for k, v in municipalities.items()))
    f.write("\n}\n}\n")
c = collections.Counter()
for m in municipalities.values():
    for k in ("seismic_z", "wind_v0", "energy_zone"):
        v = m.get(k)
        c[(k, "split" if isinstance(v, dict) and "split" in v else "unverified" if isinstance(v, dict) else "none" if v is None else "value")] += 1
    for k in ("snow", "frost"):
        v = m.get(k)
        if v is not None:
            c[(k, "none" if v.get("none") else "split" if "split" in v else "needs" if "needs" in v else "value")] += 1
print(sorted(c.items()), os.path.getsize(OUT))
