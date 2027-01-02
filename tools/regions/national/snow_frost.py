"""Lane region2 (docs/lanes/region2.md, 2 本目): the 特定行政庁's 垂直積雪量・多雪区域・凍結深度, as read from each one's own page
or 細則 on 2026-12-22. rows(now) gives {code: {"snow": ..., "frost": ...}} and the sources.

snow : {"value_m": v} one value for the whole municipality; {"split": [[区域, v], ...]} by area (the person chooses);
       {"needs": [...], "note": ...} by 大字 or the site's height above sea level: 未判定 until given (no value worked out here).
heavy: "none" (the authority says it designates none), "1m" (where the 垂直積雪量 is 1 m or more), "all" (all of it); absent:
       not read.
frost: {"none": True} only where the authority itself says it sets none; {"needs": ...} where it says to ask the town.
A municipality not named by the page (an 特定行政庁 of its own, not read) has no row.
"""
import re

READ = "2026-12-22"
SRC, ROWS, FROST, EVERY = {}, [], [], []


def source(key, title, url, citation, how):
    SRC[key] = {"title": title, "url": url, "checked_on": READ, "citation": citation, "verification": "primary",
                "verification_text": how, "record": "docs/lanes/region2.md（2 本目）"}


def names(s):
    return [n for n in re.split(r"[\s、・]+", s.strip()) if n]


def whole(pref, src, table, heavy=None, note=None):
    for v, towns in table.items():
        for n in names(towns):
            ROWS.append((pref, n, dict(value_m=v, source=src, **({"heavy": heavy} if heavy else {}), **({"note": note} if note else {}))))


def split(pref, src, table, heavy=None, note=None):
    for town, parts in table.items():
        ROWS.append((pref, town, dict(split=[[a, v] for a, v in parts], source=src, **({"heavy": heavy} if heavy else {}),
                                      **({"note": note} if note else {}))))


def needs(pref, src, towns, what, note, heavy=None):
    for n in names(towns):
        ROWS.append((pref, n, dict(needs=what, note=note, source=src, **({"heavy": heavy} if heavy else {}))))


def no_frost(pref, src, towns):
    for n in names(towns):
        FROST.append((pref, n, {"none": True, "source": src}))


HEIGHT, AREA = ["敷地の標高"], ["区域（町・大字）"]
OFFICIAL = "特定行政庁の公式ページで、表の全部を読んだ"
RULE = "細則の本文で読んだ"
KOKUJI = "告示1455号 第2 の式（敷地の標高・海率）で出した値がこれを下回る時は、その値でもよい"

# ------------------------------------------------------------------------------------------------------------- 熊本
source("snow_kumamoto_shi", "熊本市 特定行政庁が指定する事項等について 12（熊本市建築基準法施行細則 第23条の2）",
       "https://www.city.kumamoto.jp/kiji00326471/5_26471_361893_up_YW7PT7KL.pdf", "熊本市建築基準法施行細則 第23条の2",
       "市のページの文書で読んだ（例規集の本文は自動で開けないので、見ていない）")
needs("熊本県", "snow_kumamoto_shi", "熊本市", HEIGHT, "標高 150 m 未満は 0.25 m、150 m 以上は 0.30 m")

# ------------------------------------------------------------------------------------------------------------- 広島
source("snow_hiroshima", "広島県内垂直積雪量算定式及び各市町村基準垂直積雪量等一覧（令和2年1月1日施行）",
       "https://www.pref.hiroshima.lg.jp/uploaded/attachment/359421.pdf", "広島県建築基準法施行細則 第12条の3",
       OFFICIAL + "。多雪区域の指定が無い事は県のページ（soshiki/107/r2sekisetsu.html）で読んだ")
HIROSHIMA = {  # 旧市町村 (平成12年6月1日), 基準標高 lso, 基準垂直積雪量 do, α
    "竹原市": [("", 5, 0.20, 4)], "府中市": [("旧府中市", 70, 0.20, 4), ("旧上下町", 384, 0.40, 4)],
    "三次市": [("旧三次市", 196, 0.75, 36), ("旧甲奴町", 340, 0.40, 4), ("旧君田村", 214, 0.70, 36), ("旧布野村", 196, 0.75, 36),
            ("旧作木村", 124, 0.70, 36), ("旧吉舎町", 214, 0.40, 4), ("旧三良坂町", 182, 0.55, 36), ("旧三和町", 345, 0.40, 4)],
    "庄原市": [("旧庄原市", 325, 0.95, 36), ("旧総領町", 271, 0.40, 4), ("旧西城町", 378, 0.80, 36), ("旧東城町", 301, 0.45, 36),
            ("旧口和町", 302, 1.05, 36), ("旧高野町", 570, 1.90, 36), ("旧比和町", 438, 1.30, 36)],
    "大竹市": [("", 1, 0.20, 4)],
    "安芸高田市": [("旧吉田町", 203, 0.60, 36), ("旧八千代町", 272, 0.55, 36), ("旧美土里町", 398, 1.25, 36), ("旧高宮町", 173, 0.70, 36),
              ("旧甲田町", 191, 0.60, 36), ("旧向原町", 206, 0.40, 36)],
    "江田島市": [("", 4, 0.20, 4)], "府中町": [("", 4, 0.20, 4)], "海田町": [("", 4, 0.20, 4)], "熊野町": [("", 4, 0.20, 4)],
    "坂町": [("", 4, 0.20, 4)], "安芸太田町": [("", 320, 1.15, 36)],
    "北広島町": [("旧芸北町", 589, 2.05, 36), ("旧大朝町", 446, 1.40, 36), ("旧千代田町", 272, 0.55, 36), ("旧豊平町", 467, 1.20, 36)],
    "大崎上島町": [("", 5, 0.20, 4)], "世羅町": [("", 350, 0.35, 4)], "神石高原町": [("", 510, 0.45, 4)]}
for town, parts in HIROSHIMA.items():
    f = "、".join("%s%.4f×(標高−%d)＋%.2f" % (a + " " if a else "", k / 10000, h, d) for a, h, d, k in parts)
    needs("広島県", "snow_hiroshima", town, HEIGHT if len(parts) == 1 else ["旧市町村"] + HEIGHT,
          "d（m）＝ " + f + "。0.20 m を下回る時は 0.20 m", "none")
source("snow_hiroshima_shi", "広島市建築基準法施行細則 第18条の3（令和7年3月28日規則第32号まで）",
       "https://www.city.hiroshima.lg.jp/kikaku/houki/reiki_int/reiki_honbun/r500RG00000614.html", "広島市建築基準法施行細則 第18条の3", RULE)
needs("広島県", "snow_hiroshima_shi", "広島市", AREA,
      "0.30 m。ただし 安佐南区の伴・大塚・沼田町など、安佐北区の白木町・可部・三入・亀山・安佐町・あさひが丘など、安芸区阿戸町は 0.40 m、"
      "佐伯区湯来町・杉並台は 0.45 m（町名は細則の本文で確かめる）")
source("snow_hatsukaichi", "廿日市市建築基準法施行細則 第17条", "https://www.city.hatsukaichi.hiroshima.jp/reiki/reiki_honbun/m314RG00000467.html",
       "廿日市市建築基準法施行細則 第17条", RULE)
needs("広島県", "snow_hatsukaichi", "廿日市市", ["旧市町村"] + HEIGHT,
      "d（m）＝ 旧廿日市市・旧大野町 (標高−3)×0.0004＋0.20、旧宮島町 (標高−12)×0.0004＋0.20、旧佐伯町 (標高−317)×0.0004＋0.50、"
      "旧吉和村 (標高−579)×0.0036＋1.80")
source("snow_higashihiroshima", "東広島市 構造関係について（垂直積雪量の値）", "https://www.city.higashihiroshima.lg.jp/soshiki/toshi/4/30/38963.html",
       "東広島市 建築指導課のページ", OFFICIAL + "（細則の本文は見ていない）")
split("広島県", "snow_higashihiroshima", {"東広島市": [("安芸津町", 0.25), ("安芸津町のほか", 0.30)]})

# ------------------------------------------------------------------------------------------------------------ 神奈川
K12 = "神奈川県建築基準法施行細則 第12条の2"
for key, url, table in (
        ("snow_kanagawa_atsugi", "https://www.pref.kanagawa.jp/docs/hn6/machi/yokuarushitsumonsyu.html", {0.30: "海老名市 座間市 綾瀬市"}),
        ("snow_kanagawa_hiratsuka", "https://www.pref.kanagawa.jp/docs/rt3/cnt/f41067/index4.html", {0.30: "伊勢原市 寒川町 大磯町 二宮町"}),
        ("snow_kanagawa_yokosuka", "https://www.pref.kanagawa.jp/docs/wk7/cnt/f11875/p1070659.html", {0.30: "逗子市 三浦市 葉山町"})):
    source(key, "神奈川県 土木事務所のよくある質問（垂直積雪量・凍結深度）", url, K12, "県の所管の事務所のページで読んだ（細則の表は見ていない）")
    whole("神奈川県", key, table)
no_frost("神奈川県", "snow_kanagawa_atsugi", "海老名市 座間市 綾瀬市")
no_frost("神奈川県", "snow_kanagawa_yokosuka", "逗子市 三浦市 葉山町")
source("snow_kanagawa_kensei", "神奈川県 よくある質問と回答（建築指導班：足柄上郡・足柄下郡）", "https://www.pref.kanagawa.jp/docs/vd8/kenchikukeikakubu.html", K12,
       "県の所管の事務所のページで読んだ（細則の表は見ていない）")
whole("神奈川県", "snow_kanagawa_kensei", {0.30: "南足柄市 中井町 大井町 開成町 真鶴町 湯河原町", 0.40: "松田町 山北町", 0.45: "箱根町"})
no_frost("神奈川県", "snow_kanagawa_kensei", "南足柄市 中井町 大井町 開成町 松田町 山北町 箱根町 真鶴町 湯河原町")
source("snow_yokosuka", "横須賀市建築基準法等施行取扱規則 第22条", "https://www.city.yokosuka.kanagawa.jp/reiki/reiki_honbun/g204RG00000422.html",
       "横須賀市建築基準法等施行取扱規則 第22条", RULE)
needs("神奈川県", "snow_yokosuka", "横須賀市", HEIGHT, "0.30 m。標高 100 m を超える敷地は告示1455号 第2 の式の値")
source("snow_fujisawa", "藤沢市 垂直積雪量（2026年9月30日更新）",
       "https://www.city.fujisawa.kanagawa.jp/kentiku/machizukuri/kenchiku/kakunin/shinse-kensa/kakushukijun/kozo-kijun.html", "藤沢市のページ「垂直積雪量」", OFFICIAL)
whole("神奈川県", "snow_fujisawa", {0.30: "藤沢市"}, note=KOKUJI)
source("snow_chigasaki", "茅ヶ崎市 垂直積雪量、基準風速・地表面粗度区分", "https://www.city.chigasaki.kanagawa.jp/faq/1000015/1000639/1000724.html",
       "茅ヶ崎市のページ", OFFICIAL)
whole("神奈川県", "snow_chigasaki", {0.30: "茅ヶ崎市"})
source("snow_yamato", "大和市 建築物に関する質問・回答集", "https://www.city.yamato.lg.jp/gyosei/soshik/35/jyoreikijyun/14986.html", "大和市のページ", OFFICIAL)
whole("神奈川県", "snow_yamato", {0.30: "大和市"})
source("snow_kamakura", "鎌倉市の建築基準法の指定関係", "https://www.city.kamakura.kanagawa.jp/kenchikushidou/documents/siteikannkei.pdf", "鎌倉市の指定（令第86条第3項）", OFFICIAL)
whole("神奈川県", "snow_kamakura", {0.33: "鎌倉市"}, note=KOKUJI)
source("snow_odawara", "小田原市 垂直積雪量について", "https://www.city.odawara.kanagawa.jp/faq/p06150.html", "小田原市のページ", OFFICIAL)
needs("神奈川県", "snow_odawara", "小田原市", HEIGHT, "0.30 m。標高 70 m を超える所は告示1455号 第2 の式の値")
source("snow_hadano", "秦野市建築基準法施行細則 第11条の3", "https://www1.g-reiki.net/city.hadano/reiki_honbun/g213RG00000537.html", "秦野市建築基準法施行細則 第11条の3", RULE)
needs("神奈川県", "snow_hadano", "秦野市", ["丹沢大山国定公園の区域の内か外か"], "0.35 m 以上。国定公園の区域の中は告示1455号 第2 の式の値以上")

# ------------------------------------------------------------------------------------------------------------- 東京
source("snow_tokyo", "東京都建築基準法施行細則 第32条", "https://www.reiki.metro.tokyo.lg.jp/reiki/reiki_honbun/g101RG00001281.html",
       "東京都建築基準法施行細則 第32条", RULE)
whole("東京都", "snow_tokyo", {0.30: "小金井市 狛江市 清瀬市 東久留米市 大島町 利島村 新島村 神津島村 三宅村 御蔵島村 八丈町 青ヶ島村 小笠原村",
                            0.35: "昭島市 東村山市 国立市 福生市 東大和市 武蔵村山市 多摩市 稲城市 羽村市 瑞穂町"}, note=KOKUJI)
needs("東京都", "snow_tokyo", "青梅市 あきる野市 日の出町", ["市街化区域の内か外か"] + HEIGHT, "市街化区域は 0.40 m、ほかは告示1455号 第2 の式の値")
needs("東京都", "snow_tokyo", "檜原村 奥多摩町", HEIGHT, "告示1455号 第2 の式の値")
for key, town, v, art, url in (
        ("snow_minato", "港区", 0.30, "港区建築基準法施行細則 第45条の4", "https://www1.g-reiki.net/city.minato.tokyo/reiki_honbun/g104RG00000278.html"),
        ("snow_sumida", "墨田区", 0.30, "墨田区建築基準法施行細則 第51条", "https://www.city.sumida.lg.jp/wkg/reiki_int/reiki_honbun/g108RG00000450.html"),
        ("snow_shinagawa", "品川区", 0.30, "品川区建築基準法施行細則 第50条", "https://www.city.shinagawa.tokyo.jp/reiki/H358902100039/H358902100039_j.html"),
        ("snow_meguro", "目黒区", 0.30, "目黒区建築基準法施行細則 第44条の2", "https://www1.g-reiki.net/meguro/reiki_honbun/g111RG00000598.html"),
        ("snow_ota", "大田区", 0.30, "大田区建築基準法施行規則 第14条の5", "https://www1.g-reiki.net/cityota.reiki/reiki_honbun/g112RG00000673.html"),
        ("snow_nerima", "練馬区", 0.30, "練馬区建築基準法施行規則 第46条", "https://www1.g-reiki.net/nerima/reiki_honbun/a100RG00000386.html"),
        ("snow_kodaira", "小平市", 0.35, "小平市建築基準法施行細則 第51条", "https://www.city.kodaira.tokyo.jp/kurashi/111/111549.html")):
    source(key, art, url, art, RULE)
    whole("東京都", key, {v: town}, note=None if town == "墨田区" else KOKUJI)
no_frost("東京都", "snow_kodaira", "小平市")
source("snow_mitaka", "三鷹市 建築物の構造計算に採用する風荷重及び積雪量", "https://www.city.mitaka.lg.jp/c_faq/062/062322.html", "三鷹市のページ", OFFICIAL)
whole("東京都", "snow_mitaka", {0.30: "三鷹市"})
source("snow_machida", "町田市 建築基準法取扱基準 1-5（町田市建築基準法施行細則 第36条）",
       "https://www.city.machida.tokyo.jp/kurashi/sumai/toshikei/t_01/kenchiku_toriatsukai_kizyun.files/k1-5.pdf", "町田市建築基準法施行細則 第36条", "市の取扱基準の文書で読んだ")
needs("東京都", "snow_machida", "町田市", AREA + HEIGHT, "常盤町・上小山田町・下小山田町・小山田桜台・相原町・小山町・小山ヶ丘は 0.0005×標高−0.06×海率＋0.28、ほかは 0.33 m")

# ------------------------------------------------------------------------------------------------------------ 北海道
source("snow_hokkaido", "北海道 垂直積雪量（建築基準法施行令第86条第3項に基づく道内市町村の垂直積雪量）", "https://www.pref.hokkaido.lg.jp/kn/ksd/kijun/sekisetu.html",
       "北海道のページ「垂直積雪量」（北海道建築基準法施行細則 第17条）", OFFICIAL + "（市の値も道のページの表による）")
HK = "北海道"
whole(HK, "snow_hokkaido", {
    0.60: "新冠町 新ひだか町 浦河町 様似町 えりも町",
    0.70: "鹿部町 登別市 白老町 平取町 釧路町 厚岸町 浜中町 根室市 函館市 室蘭市 苫小牧市",
    0.80: "千歳市 壮瞥町 厚真町 本別町 足寄町 白糠町",
    0.90: "恵庭市 北斗市 松前町 福島町 知内町 木古内町 七飯町 江差町 上ノ国町 厚沢部町 乙部町 安平町",
    1.00: "網走市 紋別市 大空町 美幌町 津別町 斜里町 清里町 小清水町 訓子府町 置戸町 佐呂間町 湧別町 池田町 豊頃町 陸別町 浦幌町 "
          "標茶町 弟子屈町 鶴居村 別海町 中標津町 標津町 羅臼町 北見市",
    1.10: "長万部町 由仁町 栗山町 猿払村",
    1.20: "芦別市 興部町 雄武町 士幌町 上士幌町 鹿追町",
    1.30: "奥尻町 今金町 島牧村 寿都町 南幌町 長沼町 富良野市 鷹栖町 東神楽町 当麻町 比布町 東川町 美瑛町 上富良野町 中富良野町 "
          "南富良野町 和寒町 剣淵町 初山別村 遠別町 天塩町 稚内市 幌延町 浜頓別町 豊富町 礼文町 滝上町 西興部村 豊浦町 音更町 新得町 "
          "清水町 芽室町 更別村 帯広市",
    1.40: "北広島市 当別町 新篠津村 共和町 岩内町 名寄市 苫前町 羽幌町 江別市",
    1.50: "泊村 神恵内村 積丹町 古平町 仁木町 余市町 愛別町 上川町 下川町 留萌市 増毛町 小平町 利尻町 利尻富士町 中札内村 大樹町 広尾町 小樽市",
    1.60: "美唄市 赤平市 三笠市 滝川市 砂川市 歌志内市 奈井江町 上砂川町 月形町 浦臼町 新十津川町 妹背牛町 秩父別町 雨竜町 北竜町",
    1.70: "占冠村 中川町", 1.80: "黒松内町 蘭越町 美深町 中頓別町", 2.10: "赤井川村 沼田町 音威子府村",
    2.30: "ニセコ町 真狩村 留寿都村 喜茂別町 京極町 倶知安町", 2.50: "幌加内町"}, "1m")
split(HK, "snow_hokkaido", {
    "石狩市": [("旧浜益村", 1.50), ("ほかの区域", 1.40)], "森町": [("旧砂原町", 0.70), ("旧森町", 0.90)],
    "八雲町": [("旧熊石町", 0.90), ("旧八雲町", 1.10)], "せたな町": [("旧大成町", 0.90), ("ほかの区域", 1.10)],
    "岩見沢市": [("旧栗沢町", 1.30), ("ほかの区域", 1.60)], "士別市": [("旧朝日町", 1.50), ("ほかの区域", 1.40)],
    "枝幸町": [("旧歌登町", 1.80), ("ほかの区域", 1.40)], "遠軽町": [("旧生田原町", 1.20), ("ほかの区域", 1.30)],
    "洞爺湖町": [("旧虻田町", 0.80), ("ほかの区域", 1.30)], "むかわ町": [("旧鵡川町", 0.70), ("旧穂別町", 0.90)],
    "日高町": [("旧門別町", 0.60), ("ほかの区域", 1.30)], "幕別町": [("旧忠類村", 1.30), ("ほかの区域", 1.10)],
    "釧路市": [("旧音別町", 0.90), ("旧阿寒町", 1.00), ("ほかの区域", 0.70)]}, "1m")
needs(HK, "snow_hokkaido", "夕張市", AREA, "清水沢地区ほか 1.50 m、ほかは 1.70 m", "1m")
needs(HK, "snow_hokkaido", "深川市", AREA, "多度志地区ほか 2.10 m、ほかは 1.60 m", "1m")
needs(HK, "snow_hokkaido", "札幌市", AREA, "南区の一部 1.90 m、ほかは 1.40 m（区域は札幌市の細則で確かめる）", "1m")
needs(HK, "snow_hokkaido", "旭川市", AREA, "江丹別（春日・嵐山を除く）2.30 m、ほかは 1.30 m", "1m")
needs(HK, "snow_hokkaido", "伊達市", AREA, "旧大滝村は 1.30 m と 1.70 m に分かれ、ほかは 0.70 m（道のページの区域の書き方がはっきりしないので市に確かめる）", "1m")

# ------------------------------------------------------------------------------------------------------------- 東北
source("snow_aomori", "青森県建築基準法施行細則（抄）第11条の2・別表", "https://www.pref.aomori.lg.jp/soshiki/kendo/kenju/files/kijyunhosekisetu.pdf",
       "青森県建築基準法施行細則 第11条の2・別表", "県のページの抄録で、表の全部を読んだ。区域は平成16年6月30日の市町村")
AOMORI = {0.80: "百石町 大間町 佐井村 名川町 南部町 福地村", 0.90: "三沢市 深浦町 下田町 三戸町 五戸町 階上町", 1.00: "六戸町 田子町",
          1.10: "十和田市 岩崎村 市浦村 小泊村 上北町", 1.20: "鰺ケ沢町 稲垣村 車力村 倉石村",
          1.30: "むつ市 木造町 大鰐町 尾上町 平賀町 田舎館村 新郷村", 1.40: "黒石市 碇ケ関村 横浜町 風間浦村",
          1.50: "東北町 六ケ所村 大畑町 東通村",
          1.60: "五所川原市 蟹田町 今別町 森田村 柏村 藤崎町 常盤村 板柳町 金木町 中里町 鶴田町 七戸町 十和田湖町 天間林村 川内町 脇野沢村",
          1.70: "平内町 三厩村 西目屋村", 1.80: "蓬田村 平舘村 野辺地町"}  # carried to today's towns by rows()
source("snow_iwate", "岩手県建築基準法施行細則 第15条（多雪区域及び垂直積雪量等のページ、令和8年5月1日更新）",
       "https://www1.g-reiki.net/pref.iwate/reiki_honbun/c101RG00001315.html", "岩手県建築基準法施行細則 第15条",
       RULE + "。凍結深度は県の説明資料（_page_/001/085/970/setumeisiryou2.pdf）で読んだ")
source("snow_miyagi", "宮城県 積雪荷重（宮城県建築基準法施行細則 第12条・別表第2、平成13年宮城県告示第145号）",
       "https://www.pref.miyagi.jp/soshiki/kentaku/02sekisetsukajuu.html", "宮城県建築基準法施行細則 第12条・別表第2", OFFICIAL)
whole("宮城県", "snow_miyagi", {0.40: "気仙沼市 名取市 角田市 多賀城市 岩沼市 東松島市 富谷市 大河原町 柴田町 亘理町 山元町 松島町 七ヶ浜町 利府町 大郷町 "
                                   "涌谷町 美里町 女川町 南三陸町"}, "none")
split("宮城県", "snow_miyagi", {"登米市": [("旧迫町・旧中田町・旧豊里町・旧米山町・旧南方町", 0.40), ("ほかの区域", 0.50)]}, "none")
needs("宮城県", "snow_miyagi", "村田町", AREA, "東北自動車道の東側と、西側で山形自動車道の北側は 0.40 m、ほかは 0.75 m", "none")
needs("宮城県", "snow_miyagi", "白石市 栗原市 蔵王町 七ヶ宿町 川崎町 丸森町 大和町 大衡村 加美町 色麻町", AREA + HEIGHT,
      "県の表（区域と標高の段）で決まる", "1m")
source("snow_akita", "秋田県建築基準法施行細則 第25条・別表第一（令和7年規則第39号まで）", "https://www1.g-reiki.net/pref_akita/reiki_honbun/u600RG00000641.html",
       "秋田県建築基準法施行細則 第25条・別表第一", RULE)
whole("秋田県", "snow_akita", {1.00: "男鹿市 八郎潟町 大潟村"}, "all")
needs("秋田県", "snow_akita", "能代市 三種町 八峰町 潟上市 五城目町 井川町 由利本荘市 にかほ市 鹿角市 小坂町 大館市 北秋田市 藤里町", AREA,
      "別表第一の地域（大字・字）ごとに 1.0 m から", "all")
source("snow_yamagata", "山形県 積雪の単位荷重・垂直積雪量（令和8年1月5日。県細則 第16条の2）", "https://www.pref.yamagata.jp/documents/50077/sekisetu.pdf",
       "山形県建築基準法施行細則 第16条の2", OFFICIAL)
YG = "告示1455号で出した値がこれを下回る時は、その値でもよい"
whole("山形県", "snow_yamagata", {1.0: "天童市 東根市 山辺町 中山町 河北町 三川町 遊佐町", 1.5: "寒河江市 上山市 白鷹町",
                               2.0: "米沢市 新庄市 村山市 長井市 尾花沢市 南陽市 西川町 朝日町 大江町 大石田町 金山町 最上町 舟形町 真室川町 大蔵村 "
                                    "鮭川村 戸沢村 高畠町 川西町", 2.5: "小国町 飯豊町"}, "all", YG)
split("山形県", "snow_yamagata", {"酒田市": [("旧酒田市", 1.0), ("ほかの区域", 1.5)], "庄内町": [("旧余目町", 1.5), ("旧立川町", 2.0)],
                               "鶴岡市": [("旧鶴岡市・旧藤島町", 1.5), ("旧羽黒町・旧櫛引町・旧温海町", 2.0), ("旧朝日村", 2.5)]}, "all", YG)
source("snow_koriyama", "郡山市建築基準法施行細則 第16条・第17条", "https://www1.g-reiki.net/koriyama/reiki_honbun/c504RG00000501.html",
       "郡山市建築基準法施行細則 第17条", RULE)
split("福島県", "snow_koriyama", {"郡山市": [("湖南町", 1.50), ("熱海町の高玉・熱海一〜六丁目・中山・石筵", 1.00), ("ほかの区域", 0.70)]}, "1m")

# ------------------------------------------------------------------------------------------------------------- 関東
source("snow_ibaraki", "茨城県 垂直積雪量（茨城県建築基準法等施行細則 第16条の4、市特定行政庁の表）",
       "https://www.pref.ibaraki.jp/doboku/kenshi/kenchiku/kenchiku/kijunnho/sekisetsu.html", "茨城県建築基準法等施行細則 第16条の4", OFFICIAL + "（市の値も県の表による）")
whole("茨城県", "snow_ibaraki", {
    0.30: "水戸市 土浦市 古河市 石岡市 結城市 龍ケ崎市 下妻市 常総市 笠間市 取手市 牛久市 ひたちなか市 鹿嶋市 潮来市 守谷市 那珂市 筑西市 坂東市 "
          "稲敷市 かすみがうら市 桜川市 神栖市 行方市 鉾田市 つくばみらい市 小美玉市 茨城町 大洗町 城里町 東海村 美浦村 阿見町 河内町 八千代町 "
          "五霞町 境町 利根町", 0.40: "日立市 常陸太田市 高萩市 北茨城市 常陸大宮市 大子町"})
needs("茨城県", "snow_ibaraki", "つくば市", HEIGHT, "0.30 m。告示1455号 第2 の式の値が 0.30 m を超える時は、その値")
source("snow_tochigi", "栃木県建築基準法施行細則 第21条の2（令和7年規則第40号まで）", "https://www.pref.tochigi.lg.jp/reiki/reiki_honbun/e101RG00000655.html",
       "栃木県建築基準法施行細則 第21条の2", RULE)
whole("栃木県", "snow_tochigi", {0.30: "真岡市 那須烏山市 下野市 上三川町 益子町 茂木町 市貝町 芳賀町 壬生町 野木町 那珂川町", 0.40: "矢板市 さくら市 塩谷町 高根沢町"})
split("栃木県", "snow_tochigi", {"那須町": [("大字湯本", 0.70), ("ほかの区域", 0.40)]})
source("snow_gunma", "群馬県 積雪荷重（垂直積雪量）・凍結深度について（2023年12月18日更新）", "https://www.pref.gunma.jp/site/kenchikugyousei/11688.html",
       "群馬県建築基準法施行細則 第18条", OFFICIAL)
whole("群馬県", "snow_gunma", {0.30: "玉村町 板倉町 明和町 千代田町 大泉町 邑楽町"}, "1m")
G1 = "渋川市 藤岡市 富岡市 安中市 みどり市 榛東村 吉岡町 上野村 神流町 下仁田町 南牧村 甘楽町 長野原町 嬬恋村 東吾妻町"
G2 = "沼田市 中之条町 草津町 高山村 片品村 川場村 昭和村"
needs("群馬県", "snow_gunma", G1, HEIGHT, "d（m）＝ 0.0005×標高＋0.28", "1m")
needs("群馬県", "snow_gunma", G2, HEIGHT, "d（m）＝ 0.0019×標高−0.16", "1m")
needs("群馬県", "snow_gunma", "みなかみ町", ["旧市町村"] + HEIGHT, "d（m）＝ 旧水上町 0.0052×標高＋0.29、旧月夜野町・旧新治村 0.0019×標高−0.16", "1m")
no_frost("群馬県", "snow_gunma", "玉村町 板倉町 明和町 千代田町 大泉町 邑楽町 みなかみ町 " + G1 + " " + G2)
source("snow_soka", "草加市建築基準法施行細則 第11条の2", "https://www1.g-reiki.net/soka/reiki_honbun/e322RG00000494.html", "草加市建築基準法施行細則 第11条の2", RULE)
whole("埼玉県", "snow_soka", {0.30: "草加市"})
source("snow_chiba_shi", "千葉市建築基準法施行細則 第17条の2（令和7年12月24日規則第70号まで）", "https://www1.g-reiki.net/chiba/reiki_honbun/g002RG00000607.html",
       "千葉市建築基準法施行細則 第17条の2", RULE)
whole("千葉県", "snow_chiba_shi", {0.30: "千葉市"}, "none")

# ------------------------------------------------------------------------------------------------------------- 中部
source("snow_niigata", "新潟県建築基準法施行細則 第14条・別表（令和7年規則第33号まで）", "https://www1.g-reiki.net/pref.niigata/reiki_honbun/e401RG00000827.html",
       "新潟県建築基準法施行細則 第14条・別表", RULE + "。「旧」の区域は平成16年2月29日の市町村")
whole("新潟県", "snow_niigata", {3.00: "小千谷市", 1.50: "加茂市", 2.10: "見附市", 1.20: "聖籠町 弥彦村", 1.40: "田上町", 1.00: "出雲崎町", 3.40: "湯沢町",
                              3.50: "津南町", 1.70: "刈羽村", 2.00: "関川村"}, "all")
whole("新潟県", "snow_niigata", {0.50: "粟島浦村"}, "none")
split("新潟県", "snow_niigata", {
    "十日町市": [("旧十日町市", 3.30), ("旧川西町", 3.00), ("旧中里村", 3.30), ("旧松代町", 3.60), ("旧松之山町", 3.70)],
    "村上市": [("旧村上市", 1.20), ("旧荒川町", 1.20), ("旧神林村", 1.30), ("旧朝日村", 2.20), ("旧山北町", 1.20)],
    "魚沼市": [("旧堀之内町", 3.00), ("旧小出町", 3.00), ("旧湯之谷村", 3.40), ("旧広神村", 3.10), ("旧守門村", 4.00), ("旧入広瀬村", 4.00)],
    "燕市": [("旧燕市", 1.20), ("旧分水町", 1.30), ("旧吉田町", 1.20)], "南魚沼市": [("旧塩沢町", 3.40), ("旧六日町", 3.00), ("旧大和町", 3.00)],
    "糸魚川市": [("旧糸魚川市", 1.40), ("旧能生町", 1.30), ("旧青海町", 1.50)], "胎内市": [("旧中条町", 1.20), ("旧黒川村", 1.40)],
    "妙高市": [("旧新井市", 2.50), ("旧妙高高原町", 3.00), ("旧妙高村", 3.00)], "五泉市": [("旧五泉市", 1.50), ("旧村松町", 1.70)],
    "阿賀町": [("旧津川町", 2.30), ("旧鹿瀬町", 2.30), ("旧上川村", 2.90), ("旧三川村", 2.50)],
    "阿賀野市": [("旧安田町", 1.30), ("旧京ケ瀬村", 1.20), ("旧水原町", 1.30), ("旧笹神村", 1.40)]}, "all")
needs("新潟県", "snow_niigata", "佐渡市", ["旧市町村"], "旧市町村ごとに 0.40〜0.90 m（細則の別表）", "none")
source("snow_niigata_shi", "新潟市 積雪荷重・凍結深度について（新潟市建築基準法施行細則 第10条）",
       "https://www.city.niigata.lg.jp/kurashi/jyutaku/kenchiku/kenchikukijunho/kenchiku_kakunin/sekisetsutoketsu.html", "新潟市建築基準法施行細則 第10条第3項",
       "市のページで読んだ（別表第2 の町名ごとの値は、ページのリンクの資料で確かめる）")
needs("新潟県", "snow_niigata_shi", "新潟市", AREA, "施行細則 別表第2 の区・町名ごとの値以上")
no_frost("新潟県", "snow_niigata_shi", "新潟市")
source("snow_ishikawa", "石川県が所管する区域の積雪荷重について（石川県建築基準法施行細則 第15条）", "https://www.pref.ishikawa.lg.jp/kenju/documents/sekiseturyou_180401.pdf",
       "石川県建築基準法施行細則 第15条・別表", OFFICIAL + "。多雪区域は細則の本文（g-reiki）で読んだ")
whole("石川県", "snow_ishikawa", {1.0: "内灘町 羽咋市 志賀町 中能登町", 1.5: "宝達志水町 穴水町"}, "all")
split("石川県", "snow_ishikawa", {"輪島市": [("町野町", 1.5), ("三井町・大和町", 2.0), ("ほかの区域", 1.0)], "珠洲市": [("若山町", 2.0), ("ほかの区域", 1.5)]}, "all")
needs("石川県", "snow_ishikawa", "能美市 川北町", ["県の資料の道路のどちら側か"], "道路の西側 1.0 m 以上、ほかは 1.5 m 以上", "all")
needs("石川県", "snow_ishikawa", "津幡町 能登町", AREA, "大字の表で 1.5 m 以上か 2.0 m 以上", "all")
needs("石川県", "snow_ishikawa", "かほく市", AREA, "木津・松浜・遠塚・浜北・秋浜・外日角・白尾は 1.0 m 以上、ほかは 1.5 m 以上", "all")
source("snow_yamanashi", "山梨県 垂直積雪量（山梨県建築基準法施行細則 第5条の3）", "https://www.pref.yamanashi.jp/kenchikujutaku/sinsa/suityokusekiseturyou.html",
       "山梨県建築基準法施行細則 第5条の3", OFFICIAL)
whole("山梨県", "snow_yamanashi", {0.50: "南部町 昭和町", 0.55: "韮崎市 甲斐市 市川三郷町 富士川町", 0.60: "早川町", 0.65: "大月市", 0.70: "小菅村 丹波山村",
                                0.75: "都留市 西桂町", 0.80: "富士吉田市 忍野村 鳴沢村 富士河口湖町", 0.85: "道志村", 0.95: "山中湖村"})
split("山梨県", "snow_yamanashi", {
    "笛吹市": [("旧石和町", 0.50), ("旧芦川村", 0.75), ("ほかの区域", 0.55)], "中央市": [("旧豊富村", 0.55), ("ほかの区域", 0.50)],
    "山梨市": [("旧三富村", 0.60), ("ほかの区域", 0.55)], "南アルプス市": [("旧芦安村", 0.75), ("ほかの区域", 0.55)],
    "上野原市": [("旧秋山村", 0.65), ("ほかの区域", 0.55)], "甲州市": [("旧大和村", 0.65), ("ほかの区域", 0.55)],
    "北杜市": [("旧明野村", 0.65), ("旧須玉町", 0.70), ("旧武川村", 0.75), ("旧小淵沢町", 0.85), ("ほかの区域", 0.80)],
    "身延町": [("旧身延町", 0.50), ("中之倉トンネル以東", 0.80), ("ほかの区域", 0.55)]})
source("snow_nagano", "長野県 構造計算における各基準値について（2026年10月1日更新）", "https://www.pref.nagano.lg.jp/kenchiku/infra/kensetsu/kakunin/kijunchi.html",
       "長野県建築基準法施行細則 別表第1", OFFICIAL)
source("snow_gifu", "岐阜県建築基準法施行細則 別表第一・別表第二（多雪区域及び垂直積雪量）", "https://www.pref.gifu.lg.jp/uploaded/attachment/24704.pdf",
       "岐阜県建築基準法施行細則 第13条・別表第一・別表第二", OFFICIAL)
GF = "表の値は庁舎の所在地を標準とする（備考）"
whole("岐阜県", "snow_gifu", {0.3: "多治見市 瑞浪市 羽島市 恵那市 美濃加茂市 土岐市 可児市 岐南町 笠松町 坂祝町 富加町 川辺町", 0.4: "輪之内町 安八町 七宗町 八百津町 白川町 御嵩町",
                           0.5: "神戸町 北方町 東白川村", 0.6: "美濃市 養老町", 0.7: "大野町", 0.8: "池田町", 0.9: "垂井町", 1.4: "関ケ原町", 3.8: "白川村"}, "1m", GF)
split("岐阜県", "snow_gifu", {
    "高山市": [("旧高山市・旧宮村・旧久々野町・旧朝日村", 1.2), ("旧国府町", 1.4), ("旧丹生川村", 1.5), ("旧高根村", 1.7), ("旧清見村", 1.9), ("旧上宝村", 2.5), ("旧荘川村", 2.6)],
    "関市": [("旧関市・旧武儀町", 0.4), ("旧武芸川町", 0.6), ("旧上之保村", 0.8), ("旧洞戸村", 1.0), ("旧板取村", 1.7)],
    "中津川市": [("旧中津川市", 0.3), ("旧蛭川村", 0.4), ("旧坂下町・旧福岡町", 0.5), ("旧川上村・旧付知町", 0.6), ("旧加子母村・旧山口村", 0.7)],
    "山県市": [("旧高富町", 0.4), ("旧伊自良村", 0.8), ("旧美山町", 1.0)], "瑞穂市": [("旧穂積町", 0.4), ("旧巣南町", 0.5)],
    "本巣市": [("旧真正町・旧糸貫町", 0.5), ("旧本巣町", 0.8), ("旧根尾村", 1.5)], "海津市": [("旧海津町", 0.3), ("旧平田町", 0.4), ("旧南濃町", 0.5)],
    "下呂市": [("旧金山町", 0.5), ("旧下呂町", 0.6), ("旧小坂町", 0.8), ("旧萩原町", 0.9), ("旧馬瀬村", 1.2)],
    "郡上市": [("旧美並村", 0.6), ("旧八幡町", 1.3), ("旧和良村", 1.4), ("旧大和町", 1.6), ("旧明宝村", 1.7), ("旧白鳥町", 2.3), ("旧高鷲村", 2.6)],
    "飛騨市": [("旧古川町・旧神岡町", 2.0), ("旧河合村", 2.7), ("旧宮川村", 2.8)],
    "揖斐川町": [("旧揖斐川町", 1.0), ("旧谷汲村", 1.1), ("旧春日村", 1.6), ("旧久瀬村", 1.7), ("旧藤橋村", 2.2), ("旧坂内村", 3.0)]}, "1m", GF)
source("snow_shizuoka", "静岡県内の垂直積雪量及び風速（令和8年4月1日作成。静岡県建築基準法施行細則 第10条の2、市の指定の一覧）",
       "https://www.pref.shizuoka.jp/_res/projects/default_project/_page_/001/052/541/kazetoyuki_r8.pdf", "静岡県建築基準法施行細則 第10条の2", OFFICIAL + "（市の値も県の一覧による）")
SZ = "告示1455号 第2 の式・ただし書の手法で敷地の区域を計算できる時は、その値でもよい（県細則）"
whole("静岡県", "snow_shizuoka", {0.25: "伊東市 下田市 東伊豆町 河津町 南伊豆町 松崎町 西伊豆町", 0.30: "熱海市 三島市 磐田市 掛川市 藤枝市 袋井市 湖西市 菊川市 伊豆の国市 "
                               "函南町 清水町 長泉町 吉田町 森町", 0.35: "裾野市", 0.45: "小山町", 0.55: "御殿場市"}, note=SZ)
whole("静岡県", "snow_shizuoka", {0.30: "沼津市 富士市 焼津市", 0.35: "富士宮市"})
split("静岡県", "snow_shizuoka", {"御前崎市": [("旧浜岡町", 0.25), ("ほかの区域", 0.30)], "牧之原市": [("旧相良町", 0.25), ("ほかの区域", 0.30)],
                                "島田市": [("平成20年3月までの島田市", 0.30), ("ほかの区域", 0.40)], "伊豆市": [("旧修善寺町・旧土肥町", 0.30), ("ほかの区域", 0.35)],
                                "川根本町": [("旧中川根町", 0.40), ("ほかの区域", 0.45)]}, note=SZ)
split("静岡県", "snow_shizuoka", {"浜松市": [("春野・佐久間・龍山地域自治区", 0.35), ("水窪地域自治区", 0.45), ("ほかの区域", 0.30)]})
needs("静岡県", "snow_shizuoka", "静岡市", ["都市計画区域の内か外か"] + AREA, "都市計画区域 0.30 m 以上、その外 0.40 m 以上、口坂本・井川・岩崎・上坂本・田代・小河内・入島・梅ケ島 0.55 m 以上")

# ------------------------------------------------------------------------------------------------------------- 近畿
source("snow_shiga", "滋賀県建築基準法等施行細則 第10条の2・別表（令和8年4月1日から）", "https://www.pref.shiga.lg.jp/documents/878/5594331.pdf",
       "滋賀県建築基準法等施行細則 第10条の2・別表", OFFICIAL)
whole("滋賀県", "snow_shiga", {0.30: "栗東市 野洲市 湖南市 竜王町", 0.75: "豊郷町 甲良町"}, "1m")
needs("滋賀県", "snow_shiga", "甲賀市", ["旧市町村"] + HEIGHT, "旧土山町は標高 320 m 以下 0.30 m・650 m 以下 0.50 m・それより上 0.75 m 以上、ほかは 0.30 m 以上", "1m")
needs("滋賀県", "snow_shiga", "高島市 米原市 多賀町", AREA + HEIGHT, "別表の区域と標高の段で 0.75 m 以上から", "1m")
needs("滋賀県", "snow_shiga", "日野町 愛荘町", AREA + HEIGHT, "別表の区域と標高の段（日野町 0.30〜0.75 m 以上、愛荘町 0.50〜1.00 m 以上）", "1m")
source("snow_kyoto", "京都府 構造計算の数値（京都府建築基準法施行細則 第19条・別表第5、凍結深度）", "https://www.pref.kyoto.jp/kenchiku/kozokeisan-suchi.html",
       "京都府建築基準法施行細則 第19条", OFFICIAL)
KT = "山間部などでこれを超える積雪が見込まれる所は、告示1455号で出した値による"
whole("京都府", "snow_kyoto", {0.3: "向日市 長岡京市 大山崎町 城陽市 八幡市 京田辺市 久御山町 井手町 宇治田原町 木津川市 笠置町 和束町 精華町 南山城村 亀岡市", 0.9: "舞鶴市",
                             1.1: "与謝野町", 1.5: "京丹後市 伊根町"}, "1m", KT)
needs("京都府", "snow_kyoto", "南丹市", AREA, "旧園部町・旧八木町 0.3 m、旧日吉町 0.5 m、旧美山町は大字で 1.5 m か 1.1 m", "1m")
needs("京都府", "snow_kyoto", "京丹波町", AREA, "大字の表で 0.9 m、ほかは 0.5 m", "1m")
needs("京都府", "snow_kyoto", "綾部市", AREA, "老富町・光野町・故屋岡町・五泉町・睦寄町・五津合町・八津合町は 1.1 m、ほかは 0.7 m", "1m")
needs("京都府", "snow_kyoto", "福知山市", AREA, "旧夜久野町・旧大江町 0.9 m、雲原・天座・坂浦など 1.1 m、ほかは 0.5 m", "1m")
needs("京都府", "snow_kyoto", "宮津市", AREA, "田原・日ヶ谷・大島など大字の表で 1.5 m、ほかは 1.1 m", "1m")
no_frost("京都府", "snow_kyoto", "向日市 長岡京市 大山崎町 城陽市 八幡市 京田辺市 久御山町 井手町 宇治田原町 木津川市 笠置町 和束町 精華町 南山城村 亀岡市 舞鶴市 "
         "与謝野町 京丹後市 伊根町 南丹市 京丹波町 綾部市 福知山市 宮津市")
source("snow_osaka", "大阪府建築基準法施行細則 第30条の2（令和6年規則第91号まで）", "https://www.pref.osaka.lg.jp/houbun/reiki/reiki_honbun/k201RG00000835.html",
       "大阪府建築基準法施行細則 第30条の2", RULE + "。建築主事等を置く市は除くとあるので、町村だけに入れた")
whole("大阪府", "snow_osaka", {0.29: "島本町 忠岡町 熊取町 田尻町 岬町 太子町 河南町"})
needs("大阪府", "snow_osaka", "豊能町 能勢町 千早赤阪村", HEIGHT, "d（m）＝ 0.0009×標高＋0.21")
source("snow_osaka_shi", "大阪市建築基準法施行細則 第15条の2の2（令和3年4月30日の版）", "https://www.city.osaka.lg.jp/toshikeikaku/cmsfiles/contents/0000119/119044/saisoku210430.pdf",
       "大阪市建築基準法施行細則 第15条の2の2", RULE)
whole("大阪府", "snow_osaka_shi", {0.21: "大阪市"})
source("snow_hyogo", "兵庫県 条例、規則等の閲覧について（建築確認の手続、建築基準の特例等を定める規則 第11条）", "https://web.pref.hyogo.lg.jp/ks29/wd30_000000089.html",
       "兵庫県 建築確認の手続、建築基準の特例等を定める規則 第11条", OFFICIAL + "。市の特定行政庁の一覧は無いので、名前のある市と町だけに入れた")
whole("兵庫県", "snow_hyogo", {0.40: "神河町", 0.30: "猪名川町 稲美町 播磨町 市川町 福崎町 太子町 上郡町 佐用町"}, "1m")
split("兵庫県", "snow_hyogo", {"香美町": [("村岡区・小代区", 2.0), ("香住区", 1.5)], "多可町": [("加美区", 0.40), ("ほかの区域", 0.30)]}, "1m")
needs("兵庫県", "snow_hyogo", "豊岡市 新温泉町", AREA, "大字の表で 2.0 m、ほかは 1.5 m", "1m")
needs("兵庫県", "snow_hyogo", "養父市 朝来市 宍粟市 丹波市 丹波篠山市", AREA, "大字の表で決まる（規則 第11条第2項 各号）", "1m")
source("frost_tajima", "兵庫県 但馬管内の積雪の単位荷重及び積雪量、凍結深度（2025年4月4日更新）", "https://web.pref.hyogo.lg.jp/tjk18/machidukuri/sekisetsuryou.html",
       "兵庫県 但馬県民局のページ", OFFICIAL)
no_frost("兵庫県", "frost_tajima", "豊岡市 養父市 朝来市 香美町 新温泉町")
source("snow_wakayama", "和歌山県建築基準法施行細則 第12条", "https://www.pref.wakayama.lg.jp/prefg/010100/reiki/reiki_honbun/k501RG00001003.html",
       "和歌山県建築基準法施行細則 第12条", RULE)
whole("和歌山県", "snow_wakayama", {0.96: "高野町", 0.35: "北山村", 0.30: "海南市 橋本市 有田市 御坊市 新宮市 紀の川市 岩出市 九度山町 湯浅町 広川町 美浜町 日高町 由良町 印南町 "
                                 "みなべ町 白浜町 上富田町 すさみ町 那智勝浦町 太地町 古座川町 串本町"})
split("和歌山県", "snow_wakayama", {"田辺市": [("龍神村", 0.55), ("中辺路町", 0.35), ("ほかの区域", 0.30)]})
needs("和歌山県", "snow_wakayama", "かつらぎ町 有田川町", AREA, "細則の別表の区域は 0.55 m、ほかは 0.30 m 以上")
needs("和歌山県", "snow_wakayama", "紀美野町 日高川町", AREA, "細則の別表の区域は 0.35 m、ほかは 0.30 m 以上")

# ------------------------------------------------------------------------------------------------------- 中国・四国・九州
source("snow_tottori", "鳥取県建築基準法施行細則 第6条・別表第3", "https://www1.g-reiki.net/tottori/reiki_honbun/k500RG00000763.html", "鳥取県建築基準法施行細則 別表第3",
       RULE + "。市の特定行政庁があるので、町村だけに入れた")
source("snow_okayama", "岡山県建築基準法施行細則 第17条・別表（垂直積雪量）", "https://www.pref.okayama.lg.jp/uploaded/life/1067518_10346745_misc.pdf",
       "岡山県建築基準法施行細則 第17条・別表", OFFICIAL + "。多雪区域の指定が無い事は県のページ（detail-114072.html）で読んだ")
for town, h, d, k in (("井原市", 40, .30, 4), ("高梁市", 63, .40, 4), ("備前市", 2, .26, 4), ("瀬戸内市", 3, .24, 4), ("赤磐市", 14, .28, 4), ("浅口市", 22, .26, 4),
                      ("和気町", 22, .28, 4), ("早島町", 3, .25, 4), ("里庄町", 22, .25, 4), ("矢掛町", 22, .29, 4), ("新庄村", 480, 1.40, 36),
                      ("勝央町", 105, .50, 4), ("奈義町", 244, .60, 4), ("西粟倉村", 319, .85, 36), ("久米南町", 129, .38, 4), ("吉備中央町", 291, .50, 4)):
    needs("岡山県", "snow_okayama", town, HEIGHT, "D（m）＝ (標高−%d)×%.4f＋%.2f" % (h, k / 10000, d), "none")
needs("岡山県", "snow_okayama", "真庭市 美作市 鏡野町 美咲町", ["旧市町村"] + HEIGHT, "県細則の別表の、旧町村ごとの式", "none")
source("snow_yamaguchi_shi", "山口市建築基準法施行細則 第25条", "https://www1.g-reiki.net/yamaguchi/reiki_honbun/r245RG00000501.html", "山口市建築基準法施行細則 第25条", RULE)
needs("山口県", "snow_yamaguchi_shi", "山口市", AREA + HEIGHT, "細則の表の、区域と標高の段")
source("snow_kagawa", "香川県 垂直積雪量（建築基準法施行細則 第26条、2026年11月28日更新）",
       "https://www.pref.kagawa.lg.jp/shakaikiban/kensetsu-kaihatsu/1008869/1008870/1008885/1008886/1008919/1008925.html", "香川県建築基準法施行細則 第26条", OFFICIAL)
for town, a, h in (("丸亀市", .3, 5), ("坂出市", .3, 2), ("善通寺市", .3, 32), ("観音寺市", .3, 4), ("さぬき市", .3, 3), ("東かがわ市", .3, 3), ("三豊市", .3, 14),
                   ("土庄町", .2, 2), ("小豆島町", .2, 3), ("三木町", .3, 27), ("直島町", .2, 2), ("宇多津町", .3, 2), ("綾川町", .4, 41), ("琴平町", .4, 70),
                   ("多度津町", .3, 3), ("まんのう町", .4, 85)):
    needs("香川県", "snow_kagawa", town, HEIGHT, "d（m）＝ %.1f＋(標高−%d)×0.0011" % (a, h))
source("snow_saijo", "西条市建築基準法施行細則 第25条・別表第2", "https://www1.g-reiki.net/city.saijo.ehime/reiki_honbun/r039RG00000757.html", "西条市建築基準法施行細則 第25条", RULE)
needs("愛媛県", "snow_saijo", "西条市", HEIGHT, "0.3 m。市役所の標高より高く、別表第2 の限度を超える時は同表の式で補正")
source("snow_kochi", "高知県建築基準法施行細則 第19条の2・別表第3・別表第4", "https://www.pref.kochi.lg.jp/doc/jyourei-toriatukai/file_contents/suityokusekiseturyou.pdf",
       "高知県建築基準法施行細則 第19条の2", OFFICIAL)
source("snow_fukuoka_shi", "福岡市建築基準法施行細則 第9条の2（令和7年規則第72号まで）", "https://www.city.fukuoka.lg.jp/d1w_reiki/reiki_honbun/q003RG00000800.html",
       "福岡市建築基準法施行細則 第9条の2", RULE)
whole("福岡県", "snow_fukuoka_shi", {0.20: "福岡市"})
source("snow_saga", "佐賀県建築基準法施行細則 第8条の2", "https://www1.g-reiki.net/pref.saga/reiki_honbun/q201RG00000883.html", "佐賀県建築基準法施行細則 第8条の2", RULE)
whole("佐賀県", "snow_saga", {0.20: "鹿島市 玄海町 白石町 太良町", 0.25: "鳥栖市 伊万里市 嬉野市 吉野ヶ里町 基山町 上峰町 みやき町 有田町 大町町 江北町", 0.30: "多久市"})
split("佐賀県", "snow_saga", {"唐津市": [("旧厳木町・旧相知町・旧肥前町", 0.25), ("旧七山村", 0.30), ("ほかの区域", 0.20)], "小城市": [("芦刈町", 0.20), ("ほかの区域", 0.25)],
                            "武雄市": [("山内町", 0.30), ("ほかの区域", 0.25)], "神埼市": [("脊振町", 0.40), ("ほかの区域", 0.25)]})
source("snow_nagasaki_shi", "長崎市 構造に関する規定（長崎市建築基準法施行細則 第21条）", "https://www.city.nagasaki.lg.jp/page/1940.html", "長崎市建築基準法施行細則 第21条", OFFICIAL)
needs("長崎県", "snow_nagasaki_shi", "長崎市", HEIGHT, "標高 60 m 以下 0.2 m、230 m 以下 0.3 m、390 m 以下 0.4 m、それより上は告示1455号 第2 の式の値", "none")


# ------------------------------------------------------------------------------------------------ 2 回目に読んだ分（同じ日）
def every(pref, src, value=None, need=None, note=None, heavy=None, skip="", only=None, frost=False):
    """Every municipality of a prefecture (but `skip`; only: those ending in one of these letters)."""
    EVERY.append((pref, src, value, need, note, heavy, set(names(skip)), only, frost))


# 熊本県・八代市・天草市
# （熊本県の所管区域は lane region1 が入れた：emit_json.py の snow_kumamoto。同じ細則 第18条の3 をもう一度読んで、値が同じと確かめた）
source("snow_yatsushiro", "八代市建築基準法施行細則 第26条", "https://www.city.yatsushiro.lg.jp/reiki/reiki_honbun/r371RG00000699.html", "八代市建築基準法施行細則 第26条", RULE)
needs("熊本県", "snow_yatsushiro", "八代市", AREA + HEIGHT, "0.20 m。坂本町・東陽町は標高 70 m 以下 0.25 m、泉町は標高 240 m 以下 0.35 m、"
      "それより上は 標高×0.06＋21（cm、1 未満切捨て）")
source("snow_amakusa", "天草市建築基準法施行細則 第31条", "https://www2.city.amakusa.kumamoto.jp/reiki/reiki_honbun/r351RG00001291.html", "天草市建築基準法施行細則 第31条", RULE)
split("熊本県", "snow_amakusa", {"天草市": [("牛深町・深海町・二浦町亀浦・二浦町早浦・魚貫町・久玉町", 0.15), ("ほかの区域", 0.20)]})

# 広島県の残りの特定行政庁
source("snow_mihara", "三原市 建築基準法施行細則 第25条", "https://www.city.mihara.hiroshima.jp/reiki_int/reiki_honbun/r150RG00000890.html", "三原市建築基準法施行細則 第25条", RULE)
split("広島県", "snow_mihara", {"三原市": [("大和町・久井町", 0.40), ("ほかの区域", 0.30)]})
source("snow_fukuyama", "福山市建築基準法施行細則 第4条の3", "https://www.city.fukuyama.hiroshima.jp/soumu/reiki_int/reiki_honbun/m308RG00000756.html", "福山市建築基準法施行細則 第4条の3", RULE)
needs("広島県", "snow_fukuyama", "福山市", AREA, "0.30 m。駅家町大字雨木・大字服部本郷、加茂町大字北山・字百谷・字粟根、山野町大字山野・大字矢川、"
      "新市町大字藤尾・大字金丸、神辺町字三谷は 0.40 m")

# 神奈川・東京の残り
source("snow_hiratsuka", "平塚市建築基準法施行細則 第13条", "https://www.city.hiratsuka.kanagawa.jp/common/200096715.pdf", "平塚市建築基準法施行細則 第13条", RULE)
whole("神奈川県", "snow_hiratsuka", {0.30: "平塚市"}, note=KOKUJI)
source("snow_kawasaki", "川崎市 建築物の構造・設備に関するよくある質問", "https://www.city.kawasaki.jp/500/page/0000017793.html", "川崎市建築基準法施行細則 第14条の2", OFFICIAL)
whole("神奈川県", "snow_kawasaki", {0.30: "川崎市"}, note=KOKUJI)
source("snow_sagamihara", "相模原市 建築審査に関するよくある質問Q＆A（令和7年4月1日）", "https://www.city.sagamihara.kanagawa.jp/_res/projects/default_project/_page_/001/004/796/qa_20250401_2.pdf",
       "相模原市の取扱規則 第13条の2", OFFICIAL)
split("神奈川県", "snow_sagamihara", {"相模原市": [("緑区の相原・大島・大山町・上九沢・下九沢・田名・西橋本・二本松・橋本・橋本台・東橋本・元橋本町", 0.35),
                                            ("緑区のほかの区域", 0.40), ("中央区・南区", 0.35)]}, "none")
no_frost("神奈川県", "snow_sagamihara", "相模原市")
for key, towns, v, art, url in (
        ("snow_kokubunji", "国分寺市", 0.35, "国分寺市建築基準法施行細則 第16条", "https://www.city.kokubunji.tokyo.jp/area/reiki_int/reiki_honbun/c000RG00001224.html"),
        ("snow_fuchu", "府中市", 0.35, "府中市建築基準法施行細則 第32条の2", "https://www.city.fuchu.tokyo.jp/kurashi/machi/kenchiku/saisoku_kokuji.files/sekousaisoku.pdf"),
        ("snow_tachikawa", "立川市", 0.35, "立川市建築基準法施行細則 第15条", "https://www.city.tachikawa.lg.jp/_res/projects/default_project/_page_/001/006/846/kijunhousaisoku.pdf"),
        ("snow_musashino", "武蔵野市", 0.30, "武蔵野市建築基準法施行細則 第14条の3", "https://www.city.musashino.lg.jp/faq/kurashi_tetsuzuki/jutaku_shinchiku_zokaichiku/1054726.html"),
        ("snow_nakano", "中野区", 0.30, "中野区建築基準法施行細則 第49条", "https://www.city.tokyo-nakano.lg.jp/reiki/reiki_honbun/q600RG00000211.html"),
        ("snow_shinjuku", "新宿区", 0.30, "新宿区建築基準法施行細則 第45条の2", "http://www.city.shinjuku.lg.jp/seikatsu/kenchikus01_002010.html"),
        ("snow_katsushika", "葛飾区", 0.30, "葛飾区建築基準法施行細則 第42条の3", "https://www.city.katsushika.lg.jp/keikaku/reiki_int/reiki_honbun/g123RG00000478.html")):
    source(key, art, url, art, OFFICIAL if key in ("snow_musashino", "snow_shinjuku") else RULE)
    whole("東京都", key, {v: towns}, note=None if key in ("snow_shinjuku", "snow_katsushika") else KOKUJI)
no_frost("東京都", "snow_musashino", "武蔵野市")
source("snow_arakawa", "荒川区建築基準法施行細則 第43条の2", "https://www.city.arakawa.tokyo.jp/reiki_int/reiki_honbun/p800RG00000525.html", "荒川区建築基準法施行細則 第43条の2", RULE)
needs("東京都", "snow_arakawa", "荒川区", HEIGHT, "0.30 m。告示1455号 第2 の式の値が 0.30 m を上回る時は、その値")
source("snow_hachioji", "八王子市 垂直積雪量、凍結深度、地表面粗度区分・基準風速", "https://www.city.hachioji.tokyo.jp/jigyosha/005/10101/p031267.html", "八王子市建築基準法施行細則 第35条", OFFICIAL)
needs("東京都", "snow_hachioji", "八王子市", ["市街化区域の内か外か"] + HEIGHT, "市街化区域は 0.40 m、ほかは告示1455号 第2 の式の値")
no_frost("東京都", "snow_hachioji", "八王子市")

# 関東・東北の残り
source("snow_chiba", "千葉県建築基準法令関係取扱基準集 2026年版（千葉県特定行政庁連絡協議会）「垂直積雪量について」",
       "https://www.pref.chiba.lg.jp/kenchiku/iken/r07/documents/kijun2026.pdf", "千葉県建築基準法施行細則 第16条の2 と県内 14 市の細則",
       "県のページの取扱基準集で読んだ（県内の各特定行政庁の値は全て 30 cm、多雪区域の指定は無い）。県と千葉市は細則の本文でも読んだ")
every("千葉県", "snow_chiba", 0.30, heavy="none", skip="千葉市")
source("snow_saitama", "埼玉県 構造規定の取扱い", "https://www.pref.saitama.lg.jp/a1106/kouzoukitei.html", "埼玉県のページ「垂直積雪量について」",
       OFFICIAL + "。県内の特定行政庁を除くとあるので、町村だけに入れた")
every("埼玉県", "snow_saitama", need=HEIGHT, note="0.30 m。告示1455号 第2 の式の値が 0.30 m を超える時は、その値", only=("町", "村"))
source("snow_kawagoe", "川越市建築基準法施行細則 第11条の3", "https://www.city.kawagoe.saitama.jp/reiki_int/reiki_honbun/e302RG00000607.html", "川越市建築基準法施行細則 第11条の3", RULE)
whole("埼玉県", "snow_kawagoe", {0.30: "川越市"})
source("snow_utsunomiya", "宇都宮市 建築基準法に基づく構造計算で用いる積雪量", "https://www.city.utsunomiya.lg.jp/faq/sumai/kakunin/1001373.html", "宇都宮市建築基準法施行細則 第14条", OFFICIAL)
whole("栃木県", "snow_utsunomiya", {0.34: "宇都宮市"})
source("snow_takasaki", "高崎市建築基準法施行細則 第24条", "https://www.city.takasaki.gunma.jp/reiki/reiki_honbun/e203RG00000694.html", "高崎市建築基準法施行細則 第24条", RULE)
needs("群馬県", "snow_takasaki", "高崎市", HEIGHT, "0.35 m。標高 140 m を超える所は告示1455号の値", "1m")
source("snow_maebashi", "前橋市 積雪量について", "https://www.city.maebashi.gunma.jp/soshiki/toshikeikakubu/kenchikushido/gyomu/4/2342.html", "前橋市のページ（多雪区域は前橋市建築基準法等施行規則 第18条）", OFFICIAL)
needs("群馬県", "snow_maebashi", "前橋市", AREA + HEIGHT, "国道353号以北は告示1455号の式の値、県道34号・3号以北で国道353号以南は 0.40 m か式の値、ほかは 0.35 m か式の値", "1m")
source("snow_fukushima", "福島県内の垂直積雪量一覧（福島県建築基準法施行細則 第18条・第19条）", "https://www.pref.fukushima.lg.jp/uploaded/attachment/197217.pdf",
       "福島県建築基準法施行細則 第18条・第19条", OFFICIAL + "。多雪区域（1 m 以上の区域）は細則の本文（attachment/429431.pdf）で読んだ")
whole("福島県", "snow_fukushima", {
    0.30: "南相馬市 新地町 広野町 楢葉町 富岡町 大熊町 双葉町", 0.50: "伊達市 桑折町 国見町 矢祭町 塙町",
    0.70: "本宮市 須賀川市 鏡石町 石川町 玉川村 浅川町 三春町 中島村 矢吹町 棚倉町 泉崎村", 0.90: "田村市 平田村 古殿町 小野町 鮫川村 川内村 葛尾村 飯舘村",
    1.50: "会津若松市 会津坂下町 湯川村 柳津町 会津美里町", 2.00: "三島町 磐梯町 下郷町", 2.50: "西会津町", 3.00: "金山町 昭和村 檜枝岐村", 3.50: "只見町"}, "1m")
split("福島県", "snow_fukushima", {
    "川俣町": [("山木屋", 0.90), ("ほかの区域", 0.50)], "天栄村": [("大字湯本", 1.50), ("ほかの区域", 0.70)], "相馬市": [("玉野", 0.90), ("ほかの区域", 0.30)],
    "浪江町": [("津島", 0.90), ("ほかの区域", 0.30)], "喜多方市": [("熱塩加納町", 2.00), ("山都町・高郷町", 2.50), ("ほかの区域", 1.50)],
    "北塩原村": [("大字大塩", 2.50), ("大字檜原", 3.00), ("ほかの区域", 2.00)], "猪苗代町": [("大字若宮・大字蚕養・字山神原", 2.50), ("ほかの区域", 2.00)],
    "いわき市": [("遠野支所の所管区域", 0.40), ("田人支所の所管区域", 0.50), ("三和支所・川前支所の所管区域", 0.80), ("ほかの区域", 0.30)]}, "1m")
needs("福島県", "snow_fukushima", "二本松市 大玉村 白河市 西郷村 南会津町", AREA, "県の一覧の大字・字で決まる", "1m")
source("snow_fukushima_shi", "福島市 建築基準法に基づく構造計算に必要な指定数値（積雪荷重等）", "https://www.city.fukushima.fukushima.jp/soshiki/12/1061/3/402.html", "福島市のページ", OFFICIAL)
needs("福島県", "snow_fukushima_shi", "福島市", AREA + HEIGHT, "0.50 m。土湯温泉町・飯坂町茂庭・李平と、大笹生・佐原・飯坂町中野・町庭坂・在庭坂・桜本の標高 400 m 以上は 1.00 m（多雪区域）", "1m")
no_frost("福島県", "snow_fukushima_shi", "福島市")
source("snow_sendai", "仙台市 構造計算で必要となる数値について（仙台市建築基準法施行細則 第14条の2・別表第3）",
       "https://www.city.sendai.jp/kenchikushido-kanri/jigyosha/taisaku/kenchiku/gyose/oshirase/kozo.html", "仙台市建築基準法施行細則 第14条の2・別表第3", OFFICIAL)
needs("宮城県", "snow_sendai", "仙台市", AREA, "東北縦貫自動車道の西側の境から東は 0.40 m、西は市の表の町名ごとに 0.50 m から")
no_frost("宮城県", "snow_sendai", "仙台市")

# 中部の残り
source("snow_toyama", "富山県 垂直積雪量、風荷重の地表面粗度区分、基準風速V0、凍結深度及び法22条区域について", "https://www.pref.toyama.jp/1507/kurashi/soudanshisetsu/madoguchi/kj00010131.html",
       "富山県のページ（富山市・高岡市を除く県全域）", OFFICIAL)
TY = "標高 200 m 以下 1.50 m 以上、400 m 以下 2.00 m 以上、400 m を超える所 2.50 m 以上"
every("富山県", "snow_toyama", need=HEIGHT, note=TY, heavy="all", skip="富山市 高岡市", frost=True)
source("snow_toyama_shi", "富山市 積雪量、凍結深度について確認したい", "https://www.city.toyama.lg.jp/shisei/machizukuri/1010808/1010812/1006432.html", "富山市建築基準法施行細則 第24条", OFFICIAL)
needs("富山県", "snow_toyama_shi", "富山市", HEIGHT, TY, "all")
no_frost("富山県", "snow_toyama_shi", "富山市")
source("snow_fukui", "福井県 建築基準法施行令第86条に基づく垂直積雪量（建築基準法施行細則 第23条・第24条・別表）", "https://www.pref.fukui.lg.jp/doc/kenchikujyuutakuka/suityokusekiseturyou.html",
       "福井県建築基準法施行細則 第23条・第24条・別表", OFFICIAL + "。多雪区域（福井市を除く県下全域）は細則の本文で読んだ")
FK = "表の値以上。実況の積雪量が著しく違う区域は、実況の値とすることができる（第24条）"
whole("福井県", "snow_fukui", {1.75: "敦賀市", 3.00: "勝山市 池田町", 2.00: "鯖江市"}, "all", FK)
SEA = "海岸線から 2 km 以内"
split("福井県", "snow_fukui", {
    "小浜市": [(SEA, 1.0), ("ほかの区域", 1.5)], "大野市": [("旧和泉村", 3.75), ("ほかの区域", 3.0)], "あわら市": [(SEA, 1.0), ("旧芦原町のほかの区域", 1.5), ("旧金津町のほかの区域", 1.75)],
    "越前市": [("旧王子保村・旧坂口村・旧白山村", 2.25), ("ほかの区域", 2.0)],
    "坂井市": [(SEA, 1.0), ("旧三国町のほかの区域", 1.5), ("旧春江町・旧坂井町", 1.75), ("旧丸岡町", 2.0)],
    "永平寺町": [("旧松岡町", 2.0), ("旧永平寺町", 2.25), ("旧上志比村", 2.5)],
    "南越前町": [(SEA, 1.0), ("旧河野村のほかの区域", 1.5), ("旧南条町", 2.5), ("旧今庄町", 2.75)],
    "越前町": [(SEA, 1.0), ("旧越前町のほかの区域", 1.5), ("旧朝日町・旧織田町・旧宮崎村", 2.0)], "美浜町": [(SEA, 1.0), ("ほかの区域", 1.5)],
    "高浜町": [(SEA, 1.0), ("ほかの区域", 1.5)], "おおい町": [(SEA, 1.0), ("旧名田庄村", 2.0), ("ほかの区域", 1.5)],
    "若狭町": [("旧三方町の" + SEA, 1.0), ("旧三方町のほかの区域", 1.75), ("旧上中町", 2.0)]}, "all", FK)
source("snow_fukui_shi", "福井市 垂直積雪量一覧表", "https://www.city.fukui.lg.jp/kurasi/jutaku/kentikubutu/sekisetu.html", "福井市のページ「垂直積雪量一覧表」", OFFICIAL)
needs("福井県", "snow_fukui_shi", "福井市", AREA, "市の一覧表の町名ごとに 1.00〜2.50 m 以上（表に無い町は 2.00 m 以上）")
source("snow_nagoya", "名古屋市 構造関係でよくあるお問い合わせ", "https://www.city.nagoya.jp/jigyou/toshikeikaku/1018015/1018021/1018031/1018032/1018041.html", "名古屋市建築基準法等施行細則 第29条の2", OFFICIAL)
whole("愛知県", "snow_nagoya", {0.30: "名古屋市"}, "none")
no_frost("愛知県", "snow_nagoya", "名古屋市")
source("snow_ichinomiya", "一宮市 構造計算の積雪荷重の垂直積雪量", "https://www.city.ichinomiya.aichi.jp/faq/1005668/1006004/1007572.html", "一宮市建築基準法施行細則 第9条", OFFICIAL)
whole("愛知県", "snow_ichinomiya", {0.30: "一宮市"})
source("snow_toyota", "豊田市建築基準法施行細則 第14条", "https://www2.city.toyota.aichi.jp/reiki_int/reiki_honbun/i513RG00000458.html", "豊田市建築基準法施行細則 第14条", RULE)
needs("愛知県", "snow_toyota", "豊田市", AREA, "細則の表の町名ごとに 0.35 m 以上・0.40 m 以上など")
source("snow_mie", "三重県内で建築する場合の建築基準法関連法規制状況について", "https://www.pref.mie.lg.jp/JUTAKU/HP/35808031084.htm", "三重県建築基準法施行細則 第11条・別表第三", OFFICIAL)
whole("三重県", "snow_mie", {0.25: "志摩市 尾鷲市 南伊勢町 紀北町 御浜町 紀宝町", 0.30: "伊勢市 鳥羽市 木曽岬町 朝日町 川越町 多気町 明和町 玉城町 度会町",
                          0.40: "名張市 亀山市 伊賀市 東員町 菰野町"})
split("三重県", "snow_mie", {"熊野市": [("紀和町", 0.30), ("ほかの区域", 0.25)], "大台町": [("旧大台町", 0.30), ("旧宮川村", 0.40)],
                          "大紀町": [("大内山", 0.40), ("ほかの区域", 0.35)], "いなべ市": [("員弁町・大安町", 0.40), ("ほかの区域", 0.50)]})
no_frost("三重県", "snow_mie", "志摩市 尾鷲市 南伊勢町 紀北町 御浜町 紀宝町 伊勢市 鳥羽市 木曽岬町 朝日町 川越町 多気町 明和町 玉城町 度会町 名張市 亀山市 伊賀市 東員町 "
         "菰野町 熊野市 大台町 大紀町 いなべ市")
source("snow_yokkaichi", "四日市市建築基準法施行細則 第6条", "https://www.city.yokkaichi.mie.jp/reiki/reiki_honbun/i603RG00000752.html", "四日市市建築基準法施行細則 第6条", RULE + "（別図の区域は見ていない）")
needs("三重県", "snow_yokkaichi", "四日市市", ["細則の別図の区域"], "別図の区域ごとに 0.30・0.40・0.50 m 以上")

# 近畿の残り
source("snow_kyoto_shi", "京都市建築基準法施行細則 第31条（令和7年7月1日施行分）", "https://www.city.kyoto.lg.jp/tokei/cmsfiles/contents/0000165/165372/tokekomi0701.pdf",
       "京都市建築基準法施行細則 第31条", RULE + "。凍結深度の規定が無い事は市の質疑事項（0000285544）で読んだ")
needs("京都府", "snow_kyoto_shi", "京都市", HEIGHT, "d（cm）＝ 標高 400 m 以下 0.09×標高＋21、400 m を超える所 1.1×(0.09×標高＋21)。30 cm（京北区域は 50 cm）を下回らない")
no_frost("京都府", "snow_kyoto_shi", "京都市")
source("snow_sakai", "堺市建築基準法施行細則 第15条の2", "https://www.city.sakai.lg.jp/reiki/reiki_honbun/s000RG00000431.html", "堺市建築基準法施行細則 第15条の2", RULE)
whole("大阪府", "snow_sakai", {0.30: "堺市"})
source("snow_kobe", "神戸市建築基準法施行細則 第9条", "https://www1.g-reiki.net/city.kobe/reiki_honbun/k302RG00000803.html", "神戸市建築基準法施行細則 第9条",
       RULE + "。多雪区域の指定が無い事は市のページで読んだ")
needs("兵庫県", "snow_kobe", "神戸市", ["北区かほかの区か"] + HEIGHT, "北区 0.50 m、ほかの区 0.30 m、標高 700 m を超える所 0.90 m", "none")
for key, town, art, url in (
        ("snow_amagasaki", "尼崎市", "尼崎市建築基準法施行細則 第13条", "https://www.city.amagasaki.hyogo.jp/kurashi/tosi_seibi/kentiku/077_kijunhou/077_kentikukijun_qa/index.html"),
        ("snow_kakogawa", "加古川市", "加古川市建築基準法施行細則 第11条の2", "https://www.city.kakogawa.lg.jp/section/reiki_int/reiki_honbun/k312RG00000562.html"),
        ("snow_takarazuka", "宝塚市", "宝塚市建築基準法施行細則 第13条", "https://www2.city.takarazuka.hyogo.jp/reiki_int/reiki_honbun/k316RG00000547.html"),
        ("snow_nishinomiya", "西宮市", "西宮市建築基準法施行細則 第3条", "https://www.nishi.or.jp/jigyoshajoho/kenchiku/kenchikukijyunhou/sekisetsuryo.html"),
        ("snow_akashi", "明石市", "明石市建築基準法施行細則 第2条の3", "https://www.city.akashi.lg.jp/tosei/ken_anzen_ka/machizukuri/kenchiku/kakunin/mokuji/kenchikukijun/kakushutoriatsukai.html")):
    source(key, art, url, art, RULE if key in ("snow_kakogawa", "snow_takarazuka") else OFFICIAL)
    whole("兵庫県", key, {0.30: town})
source("snow_himeji", "姫路市 建築基準法関係法令等", "https://www.city.himeji.lg.jp/sangyo/0000013738.html", "姫路市建築基準法施行細則 第11条の3", OFFICIAL)
split("兵庫県", "snow_himeji", {"姫路市": [("安富町", 0.40), ("ほかの区域", 0.30)]}, "none")
source("snow_nara", "奈良県 垂直積雪量について（奈良県建築基準法施行細則 第20条）", "https://www.pref.nara.lg.jp/n155/65562.html", "奈良県建築基準法施行細則 第20条", OFFICIAL)
every("奈良県", "snow_nara", need=HEIGHT, note="県の表の区域と標高の段で 0.3〜0.9 m、それより高い所は 標高×0.0009＋0.21（m、小数第二位切捨て）", skip="奈良市 橿原市 生駒市")
source("snow_kashihara", "橿原市 特定行政庁が指定する事項", "https://www.city.kashihara.nara.jp/soshiki/1010/gyomu/1/2/1/571.html", "橿原市建築基準法施行細則 第20条", OFFICIAL)
whole("奈良県", "snow_kashihara", {0.30: "橿原市"}, "none")

# 中国・四国・九州の残り
source("snow_shimane", "島根県の積雪荷重（島根県建築基準法施行細則 第11条の3）", "https://www.pref.shimane.lg.jp/kenchikujuutaku/kijyunhou/index.data/111001sekisetuitirann.pdf",
       "島根県建築基準法施行細則 第11条の3", OFFICIAL)
every("島根県", "snow_shimane", need=["旧市町村"] + HEIGHT, note="細則の表の旧市町村ごとの値。基準の標高を超える所は (標高−基準の標高)×0.0036 を足す", heavy="1m", skip="松江市 出雲市")
source("snow_yamaguchi", "山口県 建築基準法施行令第86条の垂直積雪量（平成30年4月1日現在）", "https://www.pref.yamaguchi.lg.jp/soshiki/134/24200.html", "山口県建築基準法施行細則 第25条・別表第2", OFFICIAL)
whole("山口県", "snow_yamaguchi", {0.30: "和木町 田布施町"})
split("山口県", "snow_yamaguchi", {"山陽小野田市": [("大字厚狭", 0.40), ("ほかの区域", 0.30)]})
needs("山口県", "snow_yamaguchi", "下松市 光市 平生町", HEIGHT, "標高 300 m 未満 0.30 m、300 m 以上 0.50 m")
needs("山口県", "snow_yamaguchi", "周防大島町 上関町", HEIGHT, "標高 300 m 未満 0.20 m、300 m 以上 0.40 m")
needs("山口県", "snow_yamaguchi", "長門市 柳井市 美祢市 阿武町", AREA + HEIGHT, "県の表の区域と標高の段")
source("snow_ehime", "愛媛県 積雪荷重（垂直積雪量）（愛媛県垂直積雪量に関する規則）", "https://www.pref.ehime.jp/page/2097.html", "愛媛県垂直積雪量に関する規則（平成12年規則第42号）", OFFICIAL)
for v, towns in ((.2, "八幡浜市 伊予市 上島町 松前町 伊方町 愛南町"), (.3, "四国中央市"), (.4, "宇和島市 大洲市"), (.5, "砥部町 内子町"), (.6, "西予市 東温市 松野町 鬼北町"), (1.3, "久万高原町")):
    needs("愛媛県", "snow_ehime", towns, HEIGHT, "%.1f m。敷地と役場の標高の差が県の表の限度を超える時は、式で補正した値" % v, "none")
source("snow_imabari", "今治市建築基準法施行細則 第18条", "https://www.city.imabari.ehime.jp/reikishu/reiki_honbun/r059RG00000636.html", "今治市建築基準法施行細則 第18条", RULE)
needs("愛媛県", "snow_imabari", "今治市", ["山間部かどうか"] + AREA, "0.30 m（波方町・大西町・菊間町・吉海町・宮窪町・伯方町・上浦町・大三島町・関前は 0.20 m）。山間部は告示1455号の式の値")
source("snow_tokushima", "徳島県建築基準法施行細則 第7条の5・別表第2", "https://reiki.pref.tokushima.lg.jp/reiki_honbun/o001RG00000931.html", "徳島県建築基準法施行細則 第7条の5・別表第2", RULE)
for a, do, towns in ((.0011, .3, "鳴門市 小松島市 松茂町 北島町 藍住町 板野町"), (.0011, .4, "石井町 上板町"), (.0011, .5, "吉野川市 阿波市 美馬市 三好市 佐那河内村 つるぎ町 東みよし町"),
                     (.0011, .6, "神山町"), (.0004, .2, "阿南市 牟岐町 美波町 海陽町"), (.0004, .3, "勝浦町 那賀町"), (.0004, .4, "上勝町")):
    needs("徳島県", "snow_tokushima", towns, HEIGHT, "d（m）＝ %.4f×(標高−役場の標高)＋%.1f" % (a, do))
source("snow_tokushima_shi", "徳島市建築基準法施行細則 第7条の5", "http://reiki.city.tokushima.tokushima.jp/reiki_honbun/o002RG00000413.html", "徳島市建築基準法施行細則 第7条の5", RULE)
needs("徳島県", "snow_tokushima_shi", "徳島市", AREA + HEIGHT, "d（m）＝ 0.0011×(標高−5)＋0.3（渋野町・八多町・入田町・上八万町・下町・一宮町・国府町は ＋0.35）。標高 5 m 未満は 5 m とする")
source("snow_fukuoka", "福岡県所管区域の垂直積雪量（福岡県建築基準法施行細則 第7条の3・別表第2）", "https://www.pref.fukuoka.lg.jp/uploaded/life/778628_62557821_misc.pdf",
       "福岡県建築基準法施行細則 第7条の3・別表第2", OFFICIAL + "。県のよくある質問（oshiete-hiroba.html）が今も示す表。表の「筑紫郡那珂川町」は今の那珂川市")
whole("福岡県", "snow_fukuoka", {
    0.17: "芦屋町 行橋市 宗像市 福津市 苅田町 吉富町 新宮町", 0.18: "水巻町 岡垣町 遠賀町 豊前市 古賀市 築上町", 0.19: "柳川市 大川市 みやま市",
    0.20: "鞍手町 中間市 大木町 志免町 粕屋町", 0.21: "直方市 小竹町 筑後市 小郡市 大刀洗町 大野城市 宮若市 宇美町 須恵町 久山町 上毛町",
    0.22: "春日市 糸田町 福智町 那珂川市 篠栗町 みやこ町", 0.23: "飯塚市 桂川町 筑前町 筑紫野市 広川町 太宰府市 香春町 川崎町 朝倉市 大任町 嘉麻市",
    0.24: "田川市 うきは市", 0.25: "添田町", 0.26: "赤村"}, "none")
split("福岡県", "snow_fukuoka", {"八女市": [("旧黒木町", 0.27), ("旧立花町", 0.23), ("旧矢部村", 0.41), ("旧星野村", 0.36), ("ほかの区域", 0.22)],
                              "東峰村": [("旧小石原村", 0.47), ("旧宝珠山村", 0.29)], "糸島市": [("旧志摩町", 0.16), ("ほかの区域", 0.17)]}, "none")
source("snow_kurume", "久留米市建築基準法施行細則 第9条の2", "https://www1.city.kurume.fukuoka.jp/reiki_int/reiki_honbun/q005RG00000425.html", "久留米市建築基準法施行細則 第9条の2", RULE)
whole("福岡県", "snow_kurume", {0.21: "久留米市"})
source("snow_kitakyushu", "北九州市 垂直積雪量について", "https://www.city.kitakyushu.lg.jp/contents/924_01380.html", "北九州市建築基準法施行細則 第4条の2", OFFICIAL)
needs("福岡県", "snow_kitakyushu", "北九州市", HEIGHT, "標高 250 m 未満 0.20 m、500 m 未満 0.35 m、500 m 以上 0.50 m")
source("snow_nagasaki", "長崎県 よくある質問 Q33（長崎県建築基準法施行細則 第32条）", "https://www.pref.nagasaki.jp/doc/page-749985.html", "長崎県建築基準法施行細則 第32条", OFFICIAL)
every("長崎県", "snow_nagasaki", need=AREA + HEIGHT, note="細則の表の 3 つの区域と標高の段で 0.2 m から（告示1455号の式の値でもよい）", skip="長崎市 佐世保市")
source("snow_sasebo", "佐世保市 積雪荷重について（よくある質問）", "https://faq.city.sasebo.lg.jp/faqfa2/public/web/knowledge1232.html", "佐世保市建築基準法施行細則 第25条", OFFICIAL)
needs("長崎県", "snow_sasebo", "佐世保市", HEIGHT, "標高 2 m 以下 0.20 m、160 m 以下 0.30 m、330 m 以下 0.40 m、それより上は細則 第25条")
source("snow_oita_shi", "大分市 開発建築指導課のよくある質問", "https://www.city.oita.oita.jp/o172/shitsumon/kenshido.html", "大分市建築基準法施行細則 第11条の4", OFFICIAL)
needs("大分県", "snow_oita_shi", "大分市", HEIGHT + ["海率"], "0.15 m と告示1455号の式の値の大きい方")
source("snow_miyazaki", "宮崎県所管区域の垂直積雪量について（建築基準法施行細則 第13条の2）", "http://www.pref.miyazaki.lg.jp/kenchikujutaku/kurashi/shakaikiban/20190611160345.html",
       "宮崎県建築基準法施行細則 第13条の2", OFFICIAL)
MZ = "%.2f m。標高 %d m を超える所は 0.0003×標高−0.05×海率＋0.1（%.2f を下回らない）"
needs("宮崎県", "snow_miyazaki", "日南市 串間市 西都市 三股町 高原町 国富町 綾町 高鍋町 新富町 木城町 川南町 都農町 門川町", HEIGHT, MZ % (.15, 166, .15))
needs("宮崎県", "snow_miyazaki", "えびの市 西米良村 諸塚村 椎葉村 高千穂町 日之影町 五ヶ瀬町", HEIGHT, MZ % (.25, 500, .25))
needs("宮崎県", "snow_miyazaki", "小林市 美郷町", AREA + HEIGHT, "小林市須木・美郷町南郷区 0.25 m、ほかの区域 0.15 m。標高 500 m・166 m を超える所は式の値")
source("snow_miyazaki_shi", "宮崎市 都市計画区域内の建築基準法関連規制", "https://www.city.miyazaki.miyazaki.jp/business/architecture/Confirmation/2077.html", "宮崎市のページ「垂直積雪量」", OFFICIAL)
whole("宮崎県", "snow_miyazaki_shi", {0.15: "宮崎市"})
source("snow_kagoshima", "鹿児島県 建築基準法施行細則 第19条の2", "http://www.pref.kagoshima.jp/ah12/documents/83382_20200908084043-1.pdf", "鹿児島県建築基準法施行細則 第19条の2",
       RULE + "。多雪区域が無い事は県の取扱い（令和7年4月）で読んだ。0.00 m と定める島の市町村は、値の欄に入れられないので入れていない")
KG = "局所的な地形の影響を受ける敷地は、実況に応じた値を足す（ただし書）"
whole("鹿児島県", "snow_kagoshima", {0.20: "枕崎市 指宿市 長島町 錦江町 南大隅町", 0.30: "鹿屋市 阿久根市 垂水市 日置市 曽於市 いちき串木野市 志布志市 姶良市 大崎町 東串良町",
                                0.40: "出水市 伊佐市 さつま町 湧水町"}, "none", KG)
split("鹿児島県", "snow_kagoshima", {
    "薩摩川内市": [("旧川内市", 0.30), ("旧樋脇町・旧入来町・旧東郷町・旧祁答院町", 0.40), ("旧里村・旧上甑村・旧下甑村・旧鹿島村", 0.20)],
    "南さつま市": [("旧加世田市・旧金峰町", 0.30), ("旧笠沙町・旧大浦町・旧坊津町", 0.20)], "南九州市": [("旧頴娃町", 0.20), ("旧知覧町・旧川辺町", 0.30)],
    "霧島市": [("旧国分市・旧溝辺町・旧隼人町・旧福山町", 0.30), ("旧横川町・旧牧園町・旧霧島町", 0.40)], "肝付町": [("旧内之浦町", 0.20), ("旧高山町", 0.30)]}, "none", KG)
source("snow_kagoshima_shi", "鹿児島市建築基準法施行細則 第9条の2", "http://g-reiki.city.kagoshima.lg.jp/kagoshima2/reiki_honbun/q702RG00000599.html", "鹿児島市建築基準法施行細則 第9条の2", RULE)
split("鹿児島県", "snow_kagoshima_shi", {"鹿児島市": [("喜入の町（瀬々串・中名・喜入・一倉・前之浜・生見）", 0.20), ("ほかの区域", 0.30)]}, note=KG)


def rows(now, carried_2001):
    """{code: {"snow", "frost"}}: every name must be one municipality of today, once; the 青森 table by the towns of its day."""
    code = {}
    for c, e in now.items():
        if "01695" <= c <= "01700":
            continue
        code.setdefault((e["pref"], e["name"]), []).append(c)
    out = {}

    def put(pref, name, key, row):
        for a, b in (("ヶ", "ケ"), ("ケ", "ヶ"), ("", "")):
            if (pref, name) in code:
                break
            if (pref, name.replace(a, b)) in code and a:
                name = name.replace(a, b)
        hit = code.get((pref, name), [])
        if len(hit) != 1:
            raise ValueError("%s %s: %d municipalities" % (pref, name, len(hit)))
        if row["source"] not in SRC:
            raise ValueError("no source " + row["source"])
        if key in out.setdefault(hit[0], {}):
            raise ValueError("%s %s: %s twice" % (pref, name, key))
        out[hit[0]][key] = row

    for pref, name, row in ROWS:
        put(pref, name, "snow", row)
    for pref, name, row in FROST:
        put(pref, name, "frost", row)
    # 青森県: the table's towns are those of 2004-06-30; today's town takes the value of its former ones
    old = {n: v for v, towns in AOMORI.items() for n in names(towns)}
    fold = lambda s: s.replace("ヶ", "ケ")
    old = {fold(k): v for k, v in old.items()}
    used = set()
    for c, e in now.items():
        if e["pref"] != "青森県" or e["name"] in ("青森市", "弘前市", "八戸市"):  # 特定行政庁 of their own (第11条の2)
            continue
        parts = [(p["name"], old.get(fold(p["name"]))) for p in carried_2001[c]]
        if any(v is None for _, v in parts):
            raise ValueError("青森県 %s: %s" % (e["name"], parts))
        used |= {fold(n) for n, _ in parts}
        base = {"source": "snow_aomori", "heavy": "all"}
        if len({v for _, v in parts}) == 1:
            put("青森県", e["name"], "snow", dict(value_m=parts[0][1], **base))
        else:
            put("青森県", e["name"], "snow", dict(split=[["旧" + n, v] for n, v in parts], **base))
    if set(old) - used:
        raise ValueError("青森県: not used %s" % (set(old) - used))
    for pref, src, value, need, note, heavy, skip, only, frost in EVERY:
        there = {e["name"] for e in now.values() if e["pref"] == pref}
        if skip - there:
            raise ValueError("%s: %s" % (pref, skip - there))
        for name in there - skip:
            if only and not name.endswith(only):
                continue
            row = dict(value_m=value, source=src) if value is not None else dict(needs=need, note=note, source=src)
            put(pref, name, "snow", dict(row, **({"heavy": heavy} if heavy else {})))
            if frost:
                put(pref, name, "frost", {"none": True, "source": src})
    # whole prefectures worked out from the site's height (and 海率): the ones the authority names as its own left out
    for pref, src, skip, only_towns, what, note, heavy in (
            ("岩手県", "snow_iwate", {"盛岡市"}, False, HEIGHT + ["海率"], "d（m）＝ α×標高＋β×海率＋γ（細則の表の、区域ごとの係数）", "1m"),
            ("長野県", "snow_nagano", {"長野市", "松本市", "上田市"}, False, HEIGHT, "県細則の式（区域の係数と標高）。大北・北信の市町村は建設事務所が別に定める値", "1m"),
            ("高知県", "snow_kochi", {"高知市"}, False, HEIGHT, "d（m）＝ 基準垂直積雪量＋(標高−役場の標高)×0.0004 か 0.0014（別表の市町村ごとの値）", None),
            ("鳥取県", "snow_tottori", set(), True, HEIGHT, "別表第3 の値＋標高×係数。2.5 m まで", "1m")):
        for c, e in now.items():
            if e["pref"] == pref and e["name"] not in skip and not (only_towns and e["name"].endswith("市")):
                put(pref, e["name"], "snow", dict(needs=what, note=note, source=src, **({"heavy": heavy} if heavy else {})))
                if pref == "岩手県":
                    put(pref, e["name"], "frost", {"none": True, "source": src})
                if pref == "長野県":
                    put(pref, e["name"], "frost", {"needs": ["市町村の定め"], "source": src, "note": "県としては定めていない。市町村が定めている所がある（県のページ）"})
    return out, SRC
