"""Lane snow2 (docs/lanes/snow2.md): the 特定行政庁's 垂直積雪量 for municipalities lane region2 left without one, as read on
2026-12-24 from the text of each 細則 / 告示 (its own page, or an official document that prints the article or its 別表).
A page that only explains the value without printing the rule is not used: it is listed in the lane's record instead.

The rows have snow_frost.py's shapes. Run this file to put the rows into assets/national/jp-municipal-values.json: only the
municipalities named here and their sources change, and a municipality that already has another source's row is an error.
"""
import json
import os
import sys

from snow_frost import names

READ = "2026-12-24"
SRC, ROWS = {}, []
HEIGHT, SEA, AREA = ["敷地の標高"], ["海率"], ["区域（町・大字）"]
RULE = "細則の本文で読んだ"
PRINTED = "特定行政庁の公式の文書に載っている、細則の条文・別表で読んだ"


def source(key, title, url, how=RULE, citation=None):
    SRC[key] = {"title": title, "url": url, "checked_on": READ, "citation": citation or title, "verification": "primary",
                "verification_text": how, "record": "docs/lanes/snow2.md"}


def _row(pref, towns, src, body, heavy, note):
    for n in names(towns):
        ROWS.append((pref, n, dict(body, **({"note": note} if note else {}), source=src, **({"heavy": heavy} if heavy else {}))))


def whole(pref, towns, src, v, heavy=None, note=None):
    _row(pref, towns, src, {"value_m": v}, heavy, note)


def split(pref, town, src, parts, heavy=None, note=None):
    _row(pref, town, src, {"split": [[a, v] for a, v in parts]}, heavy, note)


def needs(pref, towns, src, what, note, heavy=None):
    _row(pref, towns, src, {"needs": what}, heavy, note)


# ------------------------------------------------------------------------------------------------------------- 青森・岩手
source("snow_aomori_shi", "青森市建築基準法施行細則 第33条", "https://www.city.aomori.aomori.jp/area/reiki/reiki_honbun/r180RG00000440.html")
needs("青森県", "青森市", "snow_aomori_shi", AREA + HEIGHT + SEA,
      "青森地区の、敷地の標高 50 m 以内の市街化区域・市街化調整区域と、標高 50 m 以内の大字清水・内真部・左堰・小橋・六枚橋・後潟・四戸橋の都市計画区域外は 1.80 m 以上。"
      "浪岡地区の標高 50 m 以内の都市計画区域内は 1.50 m 以上。ほかは告示1455号 第2 の式（敷地の標高・海率）の値以上", "all")
source("snow_morioka", "盛岡市建築基準法施行細則 第15条", "https://www.city.morioka.iwate.jp/faq/1036934/sumai/kenchiku/1029066.html", PRINTED)
needs("岩手県", "盛岡市", "snow_morioka", HEIGHT, "d（m）＝ 0.0015×標高＋0.58", "1m")

# ------------------------------------------------------------------------------------------------------------- 宮城
source("snow_shiogama", "塩竈市建築基準法施行細則 第9条", "https://www.city.shiogama.miyagi.jp/uploaded/attachment/11765.pdf")
whole("宮城県", "塩竈市", "snow_shiogama", 0.40)
source("snow_osaki", "大崎市建築基準法施行細則 第21条・別表第3", "https://www.city.osaki.miyagi.jp/section/reiki/reiki_honbun/r294RG00001264.html")
needs("宮城県", "大崎市", "snow_osaki", AREA + HEIGHT,
      "0.6 m＝古川・三本木のうち東北新幹線の西側。0.75 m＝岩出山。1.2 m＝鳴子温泉の字 野際・天神・坂ノ上・川袋・田中・関口・滝岸・前森・大尺・木戸脇・小室・小室山・沢目木・前山・山際・水沼・畑山・中道・月山・堤下・原崎・黒崎・鶴田・竹原・境松・日向山・新小身川原・小身川原・南山・和田・不動山。"
      "1.5 m＝鳴子温泉の字 赤湯・鷲ノ巣・赤這・中野・沼井・馬場・要害・石ノ梅・上ノ原・沢・入沢・新田・通原・築沢・玉ノ木・川渡・横山・久田・蓬田・上川原・町西・町下・新町下・町・原。"
      "鳴子温泉のほかの区域は 0.002×標高＋1.4 m。ほかの区域は 0.4 m", "1m")

# ------------------------------------------------------------------------------------------------------------- 秋田・山形
source("snow_akita_shi", "秋田市建築基準法施行細則 第28条・別表", "https://www.city.akita.lg.jp/reiki_int/reiki_honbun/c302RG00000516.html")
needs("秋田県", "秋田市", "snow_akita_shi", AREA, "@akita", "all")
source("snow_yokote", "横手市建築基準法施行細則 第27条（別表）", "https://www.city.yokote.lg.jp/_res/projects/default_project/_page_/001/006/390/000040720.pdf", PRINTED)
split("秋田県", "横手市", "snow_yokote", [
    ("ほかの地域", 2.0), ("増田地域、山内地域（3.0 m の区域を除く）", 2.5),
    ("大字山内黒沢・山内南郷・山内三又、国有林地域、大字山内大松川の字外山・字福万", 3.0)], "all")
source("snow_yamagata_shi", "山形市建築基準法施行細則 第21条", "https://www.city.yamagata-yamagata.lg.jp/_res/projects/default_project/_page_/001/014/229/sisaisoku26.pdf", PRINTED)
needs("山形県", "山形市", "snow_yamagata_shi", AREA + HEIGHT, "蔵王温泉地区は d（m）＝ 0.0099×標高－0.37、ほかの地区は 1.2 m", "all")

# ------------------------------------------------------------------------------------------------------------- 栃木・群馬
source("snow_ashikaga", "足利市建築基準法施行細則 第23条", "https://www.city.ashikaga.tochigi.jp/manage/contents/upload/6509419e1f5f8.pdf")
whole("栃木県", "足利市", "snow_ashikaga", 0.30)
source("snow_tochigi_shi", "栃木市建築基準法施行細則 第25条", "https://www.city.tochigi.lg.jp/uploaded/attachment/41621.pdf")
whole("栃木県", "栃木市", "snow_tochigi_shi", 0.30)
source("snow_kanuma", "鹿沼市建築基準法施行細則 第20条", "https://www.city.kanuma.tochigi.jp/reiki/H414902100008/H414902100008_j.html")
whole("栃木県", "鹿沼市", "snow_kanuma", 0.40, note="地形の状況などでこれにより難い場合は、市長が別に定める（ただし書）")
source("snow_nikko", "日光市建築基準法施行細則 第19条", "https://www.city.nikko.lg.jp/section/reiki_int/reiki_honbun/r340RG00001249.html")
needs("栃木県", "日光市", "snow_nikko", AREA, "@nikko")
source("snow_isesaki", "伊勢崎市建築基準法施行細則 第19条（令和8年規則第28号で全部改正）", "https://www.city.isesaki.lg.jp/section/d1w_reiki/H417902100143/H417902100143_j.html",
       citation="伊勢崎市建築基準法施行細則 第19条")
split("群馬県", "伊勢崎市", "snow_isesaki", [("国道50号線以南", 0.30), ("国道50号線以北", 0.35)],
      note="告示1455号 第2 の式（敷地の標高）で出した値でもよい（同条2号）")

# ------------------------------------------------------------------------------------------------------------- 新潟
source("snow_nagaoka", "長岡市建築基準法施行細則 第14条・別表", "https://www.city.nagaoka.niigata.jp/shisei/cate03/jyourei/reiki/reiki_honbun/e403RG00000440.html")
split("新潟県", "長岡市", "snow_nagaoka", [
    ("長岡地域（太田地区を除く）", 2.50), ("長岡地域の太田地区", 4.00), ("中之島地域", 1.80), ("越路地域", 3.00), ("三島地域", 1.90),
    ("山古志地域", 4.00), ("小国地域", 3.20), ("和島地域", 1.30), ("寺泊地域（市長が別に定める山間部を除く）", 1.00),
    ("寺泊地域のうち市長が別に定める山間部", 1.70), ("栃尾地域", 3.10), ("与板地域", 1.80), ("川口地域", 3.00)], "all")
source("snow_sanjo", "三条市建築基準法施行細則 第9条", "https://www.city.sanjo.niigata.jp/material/files/group/22/sekiseturyouR8.pdf", PRINTED)
needs("新潟県", "三条市", "snow_sanjo", AREA + HEIGHT + SEA,
      "旧三条市・旧栄町は 2.00 m。旧下田村（山間部等の区域）は d（m）＝ 0.0100×標高－1.20×海率（半径 40 km）＋2.28", "all")

# ------------------------------------------------------------------------------------------------------------- 石川
source("snow_kanazawa", "金沢市建築基準法施行規則 第14条・別表", "https://www4.city.kanazawa.lg.jp/material/files/group/12/28-01_02sikisoku.pdf")
split("石川県", "金沢市", "snow_kanazawa", [
    ("海岸線から 2 km 未満", 1.0), ("海岸線から 2 km 以上で北陸本線まで", 1.2), ("北陸本線から以南（2.0 m の地域を除く）", 1.5),
    ("金沢都市計画区域の外と、別表の町", 2.0)], "all", "@kanazawa")
source("snow_komatsu", "小松市建築基準法施行細則 第14条・別表", "https://www.city.komatsu.lg.jp/soshiki/1027/kenchiku/2332.html", PRINTED)
split("石川県", "小松市", "snow_komatsu", [
    ("国道305号・小松鶴来線の西側", 1.0), ("国道305号・小松鶴来線の東側（2.0 m・2.5 m の町を除く）", 1.5),
    ("光谷町など別表の 2.0 m の町", 2.0), ("新保町・花立町・丸山町・小原町・津江町", 2.5)],
      note="2.0 m の町：光谷町・池城町・松岡町・沢町・布橋町・塩原町・波佐羅町・観音下町・岩上町・西俣町・尾小屋町・大杉町・赤瀬町・打木町・上リ江町・瀬領町・波佐谷町・長谷町")
source("snow_kaga", "加賀市建築基準法施行規則 第13条", "https://www.city.kaga.ishikawa.jp/soshiki/kensetsu/kenchiku_shido/2/1739.html",
       "市の公式ページに載っている、規則の表で読んだ")
split("石川県", "加賀市", "snow_kaga", [
    ("国道8号・305号の中心線から北側", 1.0), ("国道8号・305号の中心線から南側（旧山中町を除く）", 1.5), ("旧山中町", 2.0)], "all",
      "国道8号が 2 路線に分かれる区間（福井県境〜箱宮町）は西側の路線、箱宮町交差点から小松市境までは国道305号の中心線")
source("snow_hakusan", "白山市建築基準法施行細則 第13条・別表", "https://www.city.hakusan.lg.jp/seikatsu/kenchiku/kenchikuseigen/1001677.html", PRINTED)
split("石川県", "白山市", "snow_hakusan", [
    ("県道松任寺井線・国道8号の西側（別表の区域）", 1.0), ("松任地区のほかの区域", 1.5), ("鶴来地区", 2.0),
    ("河内地区・吉野谷地区（中宮を除く）・鳥越地区", 2.5), ("吉野谷地区の中宮・尾口地区", 3.0), ("白峰地区", 4.0)], "all",
      "1.0 m の区域：県道松任寺井線の中心線と、同中心線と国道8号の交点から北側の国道8号の中心線から西側。ただし国道8号・県道三日市松任線の中心線と野々市市との境界線に囲まれた区域を除く")
source("snow_nonoichi", "野々市市建築基準法施行細則 第12条・別表", "https://www.city.nonoichi.lg.jp/soshiki/30/1391.html", PRINTED)
split("石川県", "野々市市", "snow_nonoichi", [("別表の道路の線の西側", 1.0), ("ほかの区域", 1.5)],
      note="別表の線：県道三日市松任線の中心線、国道8号との交点と、国道157号と県道野々市鶴来線の交点とを結ぶ国道157号の中心線、そこから金沢市境までの国道157号の中心線")

# ------------------------------------------------------------------------------------------------------------- 長野
NAGANO = "告示1455号 別表の区域の α・β・γ を使う"
source("snow_nagano_shi", "長野市建築基準法施行細則 第9条・別表", "https://www.city.nagano.nagano.jp/documents/1021/106228.pdf")
needs("長野県", "長野市", "snow_nagano_shi", AREA + HEIGHT,
      "d（m）＝ α×ls×c＋β×rs＋γ（rs＝0。" + NAGANO + "）。犀川以北の標高 900 m 未満と若穂支所の区域は ls 362・c 1.40、犀川以北の 900 m 以上は ls 敷地の標高・c 0.66、"
      "犀川以南の 500 m 未満（若穂を除く）は ls 356・c 1.05、犀川以南の 500 m 以上は ls 509・c 0.89。支所の区域は ls 敷地の標高（支所との差が 50 m 以内は支所の標高）で、"
      "c は豊野 0.30・戸隠 0.14・鬼無里 0.40・大岡 0.60・信州新町 1.00・中条 0.20", "1m")
source("snow_matsumoto", "松本市建築基準法施行細則 第7条（新旧対照表）", "https://www.city.matsumoto.nagano.jp/uploaded/attachment/113125.pdf",
       PRINTED + "。別表（区域と算式）は載っていないので読めていない", "松本市建築基準法施行細則 第7条")
needs("長野県", "松本市", "snow_matsumoto", AREA + HEIGHT, "0.78 m。ただし別表の区域は、別表の算式の値（別表の区域と算式は市で確かめる）")
source("snow_ueda", "上田市建築基準法施行細則 第9条・別表第2", "https://www.city.ueda.nagano.jp/contents/reiki/reiki_int/reiki_honbun/r360RG00000572.html")
needs("長野県", "上田市", "snow_ueda", AREA + HEIGHT,
      "d（m）＝ α×標高×c＋β×rs＋γ（rs＝0。" + NAGANO + "）。c は旧上田市 1.66・旧丸子町 1.50・旧真田町 2.00・旧武石村 1.20。市役所との標高差が 50 m 以内は市役所の標高", "1m")

# ------------------------------------------------------------------------------------------------------------- 岐阜・愛知・三重
source("snow_kakamigahara", "各務原市建築基準法施行細則 第17条", "http://www2.city.kakamigahara.lg.jp/reiki_int/reiki_honbun/i314RG00000533.html")
whole("岐阜県", "各務原市", "snow_kakamigahara", 0.30)
source("snow_kasugai", "春日井市建築基準法施行細則 第10条", "https://www2.city.kasugai.lg.jp/somu/reiki/reiki_honbun/e000RG00000354.html")
whole("愛知県", "春日井市", "snow_kasugai", 0.30)
source("snow_matsusaka", "松阪市建築基準法施行細則 第15条", "https://www.city.matsusaka.mie.jp/uploaded/attachment/98190.pdf")
split("三重県", "松阪市", "snow_matsusaka", [("飯高地域", 0.40), ("飯南地域", 0.35), ("ほかの区域", 0.30)])

# ------------------------------------------------------------------------------------------------------------- 滋賀
source("snow_otsu", "大津市建築基準法等施行細則 第10条の4・別表（令和8年4月1日改正）", "https://www.city.otsu.lg.jp/material/files/group/25/suityokusekiseturyor08.pdf", PRINTED,
       "大津市建築基準法等施行細則 第10条の4・別表")
needs("滋賀県", "大津市", "snow_otsu", AREA + HEIGHT,
      "0.75 m＝北小松・南小松・北比良・南比良・大物・荒川・木戸・八屋戸・南船路・伊香立上在地町・伊香立北在地町・伊香立上龍華町・伊香立途中町（標高 500 m 以下）。"
      "0.5 m＝和邇北浜・栗原（標高 500 m 以下）と、和邇中浜・和邇高城・和邇中・和邇南浜・和邇春日一〜三丁目・和邇今宿・小野・水明一・二丁目・朝日一・二丁目・湖青一・二丁目・山百合の丘・"
      "伊香立向在地町・伊香立生津町・伊香立下在地町・伊香立南庄町・伊香立下龍華町・真野六丁目・真野普門一〜三丁目・真野普門町・真野佐川町・真野大野一・二丁目・向陽町・美空町・花園町・清風町・陽明町・緑町・清和町。"
      "1.5 m＝葛川坂下町・葛川木戸口町・葛川中村町・葛川坊村町・葛川町居町・葛川梅ノ木町・葛川貫井町・葛川細川町（標高 500 m 以下）。"
      "前の 0.75 m・和邇北浜と栗原・葛川の区域で標高 500 m を超える所は告示1455号 第2 の式の値（小数第2位未満は切り上げ）。ほかは 0.3 m", "1m")
source("snow_hikone", "彦根市建築基準法等施行細則 第9条の3（令和8年4月1日施行）", "https://www.city.hikone.lg.jp/material/files/group/44/suichokusekisetsuryou.pdf", PRINTED,
       "彦根市建築基準法等施行細則 第9条の3")
split("滋賀県", "彦根市", "snow_hikone", [
    ("武奈町・男鬼町", 1.5), ("中山町・善谷町・荘厳寺町・仏生寺町・笹尾町のうち、定めた道路の東側", 1.0), ("ほかの区域", 0.75)], "1m",
      "定めた道路：市道中山道線（米原市境から市道下矢倉仏生寺線まで）・市道下矢倉仏生寺線（県道水谷彦根線まで）・県道水谷彦根線（多賀町境まで）")
source("snow_nagahama", "長浜市建築基準法等施行細則 第11条の2・別表（令和8年4月1日改正）", "https://www.city.nagahama.lg.jp/cmsfiles/contents/0000001/1672/sekisetsuryor8.pdf", PRINTED,
       "長浜市建築基準法等施行細則 第11条の2・別表")
needs("滋賀県", "長浜市", "snow_nagahama", AREA + HEIGHT, "@nagahama", "1m")
source("snow_moriyama", "守山市建築基準法施行細則 第10条の2（令和8年規則第8号で追加）", "https://www2.city.moriyama.lg.jp/reiki_int/reiki_honbun/i400RG00000300.html",
       citation="守山市建築基準法施行細則 第10条の2")
whole("滋賀県", "守山市", "snow_moriyama", 0.30)
source("snow_higashiomi", "東近江市垂直積雪量の指定告示（平成17年告示第190号。令和8年告示第60号まで）", "https://www2.city.higashiomi.shiga.jp/reiki_int/reiki_honbun/r151RG00000737.html",
       "告示の本文で読んだ。値は別図（市役所に備え置き）で、別図は読めていない", "東近江市垂直積雪量の指定告示")
needs("滋賀県", "東近江市", "snow_higashiomi", AREA, "区域ごとの値は告示の別図による。別図は市の建築指導課で縦覧（この表には値が無い）", "1m")

# ------------------------------------------------------------------------------------------------------------- 京都・大阪・兵庫・奈良
source("snow_uji", "宇治市建築基準法施行細則 第8条", "https://reiki-web.city.uji.kyoto.jp/reiki/reiki_honbun/k106RG00000336.html")
needs("京都府", "宇治市", "snow_uji", HEIGHT, "0.30 m。告示1455号 第2 の式の値が 0.30 m を超える時は、その値")
source("snow_osaka_cities", "大阪府建築基準法施行細則 第30条の2（令和6年規則第91号まで）", "https://www.pref.osaka.lg.jp/houbun/reiki/reiki_honbun/k201RG00000835.html",
       RULE + "。建築主事等を置く市を除くとあり、府の「特定行政庁一覧」（17 市）に無い市に入れた。多雪区域の指定が無い事は府のページで読んだ", "大阪府建築基準法施行細則 第30条の2")
whole("大阪府", "泉大津市 貝塚市 泉佐野市 富田林市 河内長野市 松原市 大東市 柏原市 摂津市 高石市 藤井寺市 泉南市 四條畷市 交野市 大阪狭山市 阪南市", "snow_osaka_cities", 0.29, "none")
source("snow_ibaraki_shi", "茨木市 建築基準法施行細則 第38条の2", "https://www.city.ibaraki.osaka.jp/office/hobun/reiki_int/reiki_honbun/k213RG00000395.html")
whole("大阪府", "茨木市", "snow_ibaraki_shi", 0.29, note="区域の特性により必要な時は 0.0009×標高＋0.21 m の値以上とする事ができる（ただし書）")
source("snow_suita", "吹田市建築基準法施行細則 第37条", "https://www2.city.suita.osaka.jp/reiki/d1w_reiki/H346902100009/H346902100009_j.html")
whole("大阪府", "吹田市", "snow_suita", 0.29, note="地域の事情により必要な時は、市長が別に定める事ができる（ただし書）")
source("snow_takatsuki", "高槻市建築基準法施行細則 第72条", "https://www.city.takatsuki.osaka.jp/bunsyo/reiki_int/reiki_honbun/k209RG00000284.html")
whole("大阪府", "高槻市", "snow_takatsuki", 0.29)
source("snow_hyogo_cities", "兵庫県 建築確認の手続、建築基準の特例等を定める規則 第11条", "https://web.pref.hyogo.lg.jp/ks29/wd30_000000089.html",
       "規則の本文で読んだ。県の「特定行政庁一覧」（令和8年4月現在。documents/tokuteigyouseityou26.pdf）に無い市に、「前各号以外の区域」の値を入れた")
whole("兵庫県", "洲本市 相生市 赤穂市 西脇市 三木市 小野市 加西市 南あわじ市 淡路市 加東市 たつの市", "snow_hyogo_cities", 0.30, "1m")
source("snow_kawanishi", "川西市建築基準法施行細則 第20条の2", "https://www2.city.kawanishi.hyogo.jp/reiki/reiki_honbun/k319RG00000507.html")
whole("兵庫県", "川西市", "snow_kawanishi", 0.30)
source("snow_sanda", "三田市建築基準法施行細則 第23条", "https://www.city.sanda.lg.jp/material/files/group/37/kenchikukijyunhousekousaisoku_20260401.pdf")
whole("兵庫県", "三田市", "snow_sanda", 0.40)
source("snow_takasago", "高砂市建築基準法施行細則 第10条の2", "https://www.city.takasago.lg.jp/material/files/group/41/takasagokentikusaisoku20250630.pdf")
whole("兵庫県", "高砂市", "snow_takasago", 0.30)
source("snow_ikoma", "生駒市建築基準法施行細則 第19条", "https://www.city.ikoma.lg.jp/html/reiki_int/reiki_honbun/k410RG00000349.html")
needs("奈良県", "生駒市", "snow_ikoma", HEIGHT, "標高 220 m 以下 0.3 m、330 m 以下 0.4 m、440 m 以下 0.5 m、550 m 以下 0.6 m、550 m を超える所 0.7 m")

# ------------------------------------------------------------------------------------------------------------- 鳥取・島根
source("snow_tottori_shi", "鳥取市建築基準法施行細則 第5条の2", "https://www.city.tottori.lg.jp/page/5862.html", "市の公式ページに載っている、細則の式と表で読んだ")
needs("鳥取県", "鳥取市", "snow_tottori_shi", AREA + HEIGHT,
      "d（m）＝ 基準積雪量＋係数×標高。国府町 1.2＋0.0056×標高、福部町 1.2＋0.0036×標高、気高町・青谷町・鹿野町 0.8＋0.0036×標高、ほかの区域 1.0＋0.0036×標高。2.5 m を超える時は 2.5 m", "1m")
source("snow_sakaiminato", "鳥取県建築基準法施行細則の垂直積雪量（県の文書「積雪荷重の見直しについて」）", "http://www.pref.tottori.lg.jp/secure/139358/sekisetsu_kajuu.pdf",
       "県の公式の文書に載っている、細則の表で読んだ。鳥取市・米子市・倉吉市は別とあり、境港市は表に名前がある", "鳥取県建築基準法施行細則 第6条・別表第3")
needs("鳥取県", "境港市", "snow_sakaiminato", HEIGHT, "d（m）＝ 0.6＋0.0036×標高。2.5 m を超える時は 2.5 m", "1m")
source("snow_matsue", "松江市 建築基準法施行細則（抜粋） 第13条", "https://www.city.matsue.lg.jp/material/files/group/93/sekisetu_kazyuu.pdf", PRINTED, "松江市建築基準法施行細則 第13条")
needs("島根県", "松江市", "snow_matsue", AREA + HEIGHT,
      "d（m）＝ 鹿島町 (標高－22)×0.0036＋0.74、島根町 (標高－4)×0.0036＋0.70、美保関町 (標高－6)×0.0036＋0.69、八雲町 (標高－31)×0.0036＋0.60、玉湯町 (標高－3)×0.0036＋0.56、"
      "宍道町 (標高－3)×0.0036＋0.54、八束町 (標高－17)×0.0036＋0.55、東出雲町 (標高－3)×0.0036＋0.53、ほかの区域 (標高－17)×0.0036＋0.63", "1m")
source("snow_izumo", "出雲市建築基準法の施行に関する規則 第12条", "https://www.city.izumo.shimane.jp/www/contents/1316157872641/index.html", PRINTED)
needs("島根県", "出雲市", "snow_izumo", AREA + HEIGHT,
      "表の標高までは一定、ほかは式：出雲・多伎 20 m まで 0.65 m・(標高－20)×0.0036＋0.65、平田 3 m まで 0.63 m・(標高－3)×0.0036＋0.63、佐田 68 m まで 0.72 m・(標高－68)×0.0036＋0.72、"
      "湖陵 6 m まで 0.59 m・(標高－6)×0.0036＋0.59、大社 3 m まで 0.66 m・(標高－3)×0.0036＋0.66、斐川 8 m まで 0.60 m・(標高－8)×0.0036＋0.60（平成17年3月22日の合併前の区域）", "1m")

# ------------------------------------------------------------------------------------------------------------- 岡山
source("snow_okayama_shi", "岡山市建築基準法施行細則 第21条", "https://www.city.okayama.jp/jigyosha/cmsfiles/contents/0000006/6048/saisoku_R7.3.31.pdf")
needs("岡山県", "岡山市", "snow_okayama_shi", HEIGHT, "d（m）＝ (標高－2.0)×0.0004＋0.26")
source("snow_tsuyama", "津山市建築基準法施行細則 第20条・別表", "https://www.city.tsuyama.lg.jp/common/photo/free/files/10581/202108201537100669485.pdf",
       PRINTED + "。多雪区域の指定が無い事も同じ文書で読んだ")
needs("岡山県", "津山市", "snow_tsuyama", AREA + HEIGHT,
      "d（m）＝ 阿波 (標高－424)×0.0036＋2.11、旧加茂町 (標高－235)×0.0036＋0.82、旧勝北町 (標高－172)×0.0004＋0.40、旧久米町 (標高－129)×0.0004＋0.50、旧津山市 (標高－100)×0.0004＋0.40（別表は町・字の名前で書く）", "none")
source("snow_kasaoka", "笠岡市建築基準法施行細則 第27条", "https://www.city.kasaoka.okayama.jp/reiki_int/reiki_honbun/m206RG00001058.html")
needs("岡山県", "笠岡市", "snow_kasaoka", HEIGHT, "d（m）＝ (標高－4)×0.0004＋0.25")
source("snow_niimi", "新見市建築基準法等に関する規則 第25条", "https://www.city.niimi.okayama.jp/media_images/files/170222____________________________________________________.pdf")
needs("岡山県", "新見市", "snow_niimi", AREA + HEIGHT,
      "標高 300 m 未満の値から、300 m 以上は 100 m ごとに 0.1 m ずつ増える。"
      "300 m 未満 0.4 m（700 m 以上 800 m 未満 0.9 m まで）＝新見・正田・唐松・石蟹・長屋・井倉・法曽・草間・足見・土橋・豊永佐伏・豊永赤馬・豊永宇山・金谷、哲多町の矢戸・老栄・荻尾・成松・本郷・宮河内・花木。"
      "300 m 未満 0.5 m（800 m 以上 900 m 未満 1.1 m まで）＝高尾・馬塚・上熊谷・下熊谷・上市・西方・神郷下神代、哲多町の蚊家・田淵・大野、哲西町の大竹・畑木・八鳥・大野部・矢田・上神代。"
      "300 m 未満 0.6 m（900 m 以上 1,000 m 未満 1.3 m まで）＝大佐の小阪部・永富・小南・田治部・布瀬。"
      "300 m 未満 0.7 m（1,100 m 以上 1.6 m まで）＝菅生・坂本・足立・大佐上刑部・神郷油野・神郷高瀬・神郷釜村")

# ------------------------------------------------------------------------------------------------------------- 山口
source("snow_ube", "宇部市建築基準法施行細則 第12条（抜粋）", "https://www.city.ube.yamaguchi.jp/machizukuri/kenchiku/kenchikukakunin/1005751.html", PRINTED, "宇部市建築基準法施行細則 第12条")
needs("山口県", "宇部市", "snow_ube", AREA + HEIGHT,
      "大字 芦河内・荒瀬・櫟原・今富・棯小野・瓜生野・奥万倉・小野・木田・車地・末信・棚井・西吉部・西万倉・如意寺・東吉部・東万倉・広瀬・藤河内・船木・矢矯・山中・吉見・善和は、標高 300 m 以上 0.60 m・300 m 未満 0.40 m。ほかの区域は 0.30 m")
source("snow_hagi", "萩市建築基準法施行細則 第25条・別表第2", "https://www.city.hagi.lg.jp/reiki/reiki_honbun/r146RG00000549.html")
needs("山口県", "萩市", "snow_hagi", AREA + HEIGHT,
      "（標高 600 m 以上／300 m 以上 600 m 未満／300 m 未満）大字鈴野川・弥富上・弥富下 1.60／1.40／1.20 m。大字佐々並 1.10／0.90／0.70 m。ほかの区域 0.70／0.50／0.30 m。"
      "大字片俣・吉部上・吉部下・高佐上・高佐下は標高によらず 1.50 m。（標高 300 m 以上／未満）大字黒川・紫福・福井上・福井下 1.10／0.80 m。"
      "大字上小川西分・上小川東分・川上（笹尾・野戸呂）・下小川・中小川・山田（北木間・西木間・東木間）1.00／0.80 m。大字江崎・上田万・川上（笹尾・野戸呂を除く）・下田万 0.70／0.50 m")
source("snow_hofu", "防府市建築基準法施行細則 第25条・別表第2", "https://www.city.hofu.yamaguchi.jp/reiki1/reiki_honbun/m407RG00000692.html")
needs("山口県", "防府市", "snow_hofu", HEIGHT, "標高 300 m 以上は 0.50 m、300 m 未満は 0.30 m")
source("snow_iwakuni", "岩国市建築基準法施行細則 第28条・別表第2", "https://www.city.iwakuni.lg.jp/uploaded/attachment/30503.pdf", PRINTED)
needs("山口県", "岩国市", "snow_iwakuni", AREA + HEIGHT,
      "（標高 900 m 以上／600 m 以上／300 m 以上／300 m 未満）錦町の宇佐・宇佐郷・大原 2.10／1.90／1.70／1.10 m。錦町の大野・須川・深川 1.50／1.30／1.10／0.90 m。錦町の中ノ瀬・野谷・広瀬・府谷 1.20／1.00／0.80／0.60 m。"
      "（600 m 以上／300 m 以上／300 m 未満）本郷町の宇塚・西黒沢・波野・本郷・本谷 1.30／1.10／0.70 m。"
      "美和町の阿賀・秋掛・生見・大根川・釜ケ原・上駄床・岸根・北中山・黒沢・佐坂・渋前・下畑・瀬戸ノ内・田ノ口・中垣内・長谷・滑・西畑・日宛・百合谷 1.00／0.80／0.50 m。ほかの区域 0.70／0.50／0.30 m。"
      "（300 m 以上／未満）美川町の小川・四馬神・添谷・南桑・根笠 0.60／0.40 m。柱島・甲島は 0.20 m")
source("snow_shunan", "周南市建築基準法施行細則 第25条・別表第2", "https://www.city.shunan.lg.jp/uploaded/attachment/19616.pdf", PRINTED)
needs("山口県", "周南市", "snow_shunan", AREA + HEIGHT,
      "（標高 600 m 以上／300 m 以上 600 m 未満／300 m 未満）大字鹿野下・鹿野中・須万（奥畑・秘密尾）・巣山・金峰（奥谷・郷・菅蔵）1.80／0.60／0.40 m。ほかの区域 0.70／0.50／0.30 m。"
      "（900 m 以上／600 m 以上／600 m 未満）大字大潮 1.50／1.30／1.10 m。大字鹿野上 1.20／1.00／0.80 m。"
      "（300 m 以上／未満）大字須万（奥畑・秘密尾を除く）・金峰（奥谷・郷・菅蔵を除く）0.70／0.40 m。大字馬神・垰・高瀬・夏切・米光 0.60／0.40 m")

# ------------------------------------------------------------------------------------------------------------- 愛媛
source("snow_niihama", "新居浜市建築基準法施行規則 第21条・別表第2・別表第3", "https://www.city.niihama.lg.jp/kouhou/reiki_int/reiki_honbun/o206RG00000560.html")
needs("愛媛県", "新居浜市", "snow_niihama", AREA + HEIGHT, "別子山は 1.1 m（標準標高 694 m より 90 m を超えて高い敷地は (標高－694)×0.0011＋1.1 m）。ほかの区域は 0.3 m")

# ------------------------------------------------------------------------------------------------------------- 佐賀・大分・宮崎
source("snow_saga_shi", "佐賀市建築基準法施行細則 第8条（令和4年規則第19号まで）", "https://www.city.saga.lg.jp/material/files/group/27/p1h7u3nidrrv71sa21s7k1sd110qv4.pdf",
       citation="佐賀市建築基準法施行細則 第8条")
split("佐賀県", "佐賀市", "snow_saga_shi", [("諸富町・川副町・東与賀町・久保田町", 0.20), ("富士町", 0.35), ("三瀬村三瀬・三瀬村藤原・三瀬村杠", 0.45), ("ほかの区域", 0.25)])
F6, F3 = "0.0006×標高－0.09×海率＋0.21", "0.0003×標高－0.05×海率＋0.10"
R20 = "（海率は半径 20 km）"
source("snow_beppu", "別府市建築基準法施行細則 第32条の2", "https://www.city.beppu.oita.jp/doc/seikatu/sumai_tosi/sumai/beppu_saisoku.pdf")
needs("大分県", "別府市", "snow_beppu", HEIGHT + SEA, "d（m）＝ " + F3 + R20 + "。市街化区域内は 0.15 m とする事ができる")
source("snow_nakatsu", "中津市建築基準法施行細則 第17条の2", "https://www.city-nakatsu.jp/d1w_reiki/H408902100028/H408902100028_j.html")
needs("大分県", "中津市", "snow_nakatsu", AREA + HEIGHT + SEA,
      "三光は標高 100 m 以下 0.25 m・200 m 以下 0.35 m、本耶馬渓町・耶馬溪町は 200 m 以下 0.35 m、山国町は 300 m 以下 0.40 m。それより高い所は d（m）＝ " + F6 + R20 + "。ほかの区域は 0.25 m")
source("snow_saiki", "佐伯市建築基準法施行細則 第30条", "https://www.city.saiki.oita.jp/reiki/reiki_honbun/r159RG00000775.html")
needs("大分県", "佐伯市", "snow_saiki", HEIGHT + SEA, "d（m）＝ " + F3 + R20 + "。標高 200 m 以下は 0.15 m とする事ができる")
source("snow_usa", "宇佐市建築基準法施行細則 第25条", "https://www.city.usa.oita.jp/material/files/group/72/saisoku.pdf")
needs("大分県", "宇佐市", "snow_usa", AREA + HEIGHT + SEA, "@usa")
source("snow_oita", "大分県建築基準法施行細則 第25条の3", "https://www.pref.oita.jp/uploaded/life/2222594_3992020_misc.pdf", RULE + "（PDF は画像なので、目で読んだ）")
OITA = "d（m）＝ " + F3 + R20 + "。"
needs("大分県", "津久見市 国東市 姫島村 日出町", "snow_oita", HEIGHT + SEA, OITA + "標高 200 m 以下は 0.15 m による事ができる")
needs("大分県", "竹田市 豊後大野市 由布市 九重町 玖珠町", "snow_oita", HEIGHT + SEA, OITA + "標高 500 m 以下は 0.25 m による事ができる")
needs("大分県", "臼杵市", "snow_oita", AREA + HEIGHT + SEA, OITA + "標高 200 m 以下（野津町を除く）は 0.15 m、野津町の標高 500 m 以下は 0.25 m による事ができる")
needs("大分県", "杵築市", "snow_oita", AREA + HEIGHT + SEA, OITA + "標高 200 m 以下（大田を除く）は 0.15 m、大田の標高 500 m 以下は 0.25 m による事ができる")
needs("大分県", "豊後高田市", "snow_oita", HEIGHT + SEA, "d（m）＝ " + F6 + R20 + "。標高 200 m 以下は 0.35 m による事ができる")
source("snow_hyuga", "日向市建築基準法施行細則 第16条", "https://www.hyugacity.jp/reiki_new/reiki_honbun/q607RG00001204.html")
needs("宮崎県", "日向市", "snow_hyuga", HEIGHT + SEA,
      "0.15 m。標高 166 m を超える所は d（m）＝ " + F3 + R20 + "（0.15 m 未満の時は 0.15 m）。166 m 以下で式の値が 0.15 m に満たない時は、その値とする事ができる")

# ------------------------------------------------------------------------------------------------------------- 長い区域の表
# ============================================================================================================== 例規集の本文
# The rest was read in each municipality's own 例規集, opened from its web site. Two of the services have no address for one
# article (legal-square) or for one law's search (ods-jg): there the address is the 例規集's front page.
SEARCHED = "市の例規集で、細則を検索して本文を読んだ（URL は例規集の入口）"
MAY_BE_LESS = "告示1455号 第2 の式（敷地の標高・海率）の値がこれに満たない時は、その値とする事ができる"
OR_MORE = "「以上」と定めている"


def d1(key, title, jctcd, houcd):
    source(key, title, "https://ops-jg.d1-law.com/opensearch/SrJbF01/init?jctcd=%s&houcd=%s" % (jctcd, houcd))


def square(key, title, host):
    source(key, title, "https://%s.legal-square.com/HAS-Shohin/page/SJSrbLogin.jsf" % host, SEARCHED)


def static(key, title, base, houcd):
    source(key, title, "%s/%s/%s_j.html" % (base, houcd, houcd))


EN3 = "https://en3-jg.d1-law.com/%s/d1w_reiki"

d1("snow_hirosaki", "弘前市建築基準法施行細則 第17条", "8A7A02175C", "H418902100148")
whole("青森県", "弘前市", "snow_hirosaki", 1.30, "all", OR_MORE)
d1("snow_ishinomaki", "石巻市建築基準法施行細則 第9条", "8A7A20E9FC", "H417902100211")
whole("宮城県", "石巻市", "snow_ishinomaki", 0.40)

d1("snow_sano", "佐野市建築基準法施行細則 第17条", "8A7A6DF88E", "H417902100191")
whole("栃木県", "佐野市", "snow_sano", 0.30)
d1("snow_ohtawara", "大田原市建築基準法施行規則 第17条", "8A7A6DF8EF", "H423902100047")
split("栃木県", "大田原市", "snow_ohtawara", [("狭原・小船渡・湯津上・佐良土・蛭畑・蛭田・新宿・片府田", 0.30), ("ほかの区域", 0.40)])
d1("snow_nasushiobara", "那須塩原市建築基準法施行細則 第16条", "8A7A6DF8F2", "H418902100002")
split("栃木県", "那須塩原市", "snow_nasushiobara", [
    ("関谷・金沢・宇津野・下大貫・上大貫・高阿津・下田野・遅野沢・蟇沼・折戸・上横林・横林・接骨木", 0.50),
    ("板室・塩原・中塩原・上塩原", 0.60), ("湯本塩原", 1.00), ("ほかの区域", 0.40)])
square("snow_ota_gunma", "太田市建築基準法施行細則 第18条", "krr125")
whole("群馬県", "太田市", "snow_ota_gunma", 0.30)
static("snow_tatebayashi", "館林市建築基準法施行細則 第19条", "https://www.city.tatebayashi.gunma.jp/reiki", "H363902100005")
whole("群馬県", "館林市", "snow_tatebayashi", 0.30)

UNLESS_MORE = "30 cm。告示1455号 第2 の式（標高・海率）の値が 30 cm を超える時は、その値"
d1("snow_kawaguchi", "川口市建築基準法施行細則 第4条の2", "8A7FF957ED", "H355902100021")
whole("埼玉県", "川口市", "snow_kawaguchi", 0.30)
d1("snow_ageo", "上尾市建築基準法の施行及び同法関係事務の実施に関する規則 第11条の2", "8A7FF95858", "H363902100014")
whole("埼玉県", "上尾市", "snow_ageo", 0.30)
d1("snow_kasukabe", "春日部市建築基準法施行細則 第10条の2", "8A7FF95853", "H417902100159")
whole("埼玉県", "春日部市", "snow_kasukabe", 0.30)
square("snow_sayama", "狭山市建築基準法施行細則 第9条", "kre316")
whole("埼玉県", "狭山市", "snow_sayama", 0.32)
static("snow_kumagaya", "熊谷市建築基準法施行細則 第8条", EN3 % "kumagaya", "H417902100190")
needs("埼玉県", "熊谷市", "snow_kumagaya", HEIGHT + SEA, UNLESS_MORE)
d1("snow_tokorozawa", "所沢市建築基準法施行細則 第10条の3", "8A7FF957F2", "H356902100018")
needs("埼玉県", "所沢市", "snow_tokorozawa", HEIGHT + SEA, UNLESS_MORE)
square("snow_kuki", "久喜市建築基準法施行細則 第8条", "krr387")
needs("埼玉県", "久喜市", "snow_kuki", HEIGHT + SEA, UNLESS_MORE)

d1("snow_chiyoda", "千代田区建築基準法施行細則 第41条の5", "8A8016805F", "H340902100009")
whole("東京都", "千代田区", "snow_chiyoda", 0.30, None, MAY_BE_LESS)
square("snow_chuo", "中央区建築基準法施行細則 第52条", "krg103")
whole("東京都", "中央区", "snow_chuo", 0.30)
square("snow_bunkyo", "文京区建築基準法施行細則 第35条", "krg106")
whole("東京都", "文京区", "snow_bunkyo", 0.30, None, MAY_BE_LESS)
d1("snow_setagaya", "世田谷区建築基準法施行細則 第50条", "8A801680C5", "H358902100019")
whole("東京都", "世田谷区", "snow_setagaya", 0.30, None, MAY_BE_LESS)
square("snow_shibuya", "渋谷区建築基準法施行細則 第55条", "krg114")
whole("東京都", "渋谷区", "snow_shibuya", 0.30, None, MAY_BE_LESS)
d1("snow_suginami", "杉並区建築基準法施行細則 第51条", "8A801680C8", "H340902100021")
whole("東京都", "杉並区", "snow_suginami", 0.30, None, MAY_BE_LESS)
square("snow_toshima", "豊島区建築基準法施行細則 第45条", "krl600")
whole("東京都", "豊島区", "snow_toshima", 0.30)
d1("snow_kita", "東京都北区建築基準法施行細則 第50条", "8A801680CA", "H358902100012")
whole("東京都", "北区", "snow_kita", 0.30, None, MAY_BE_LESS)
d1("snow_itabashi", "東京都板橋区建築基準法施行細則 第45条", "8A801680CC", "H340902100021")
whole("東京都", "板橋区", "snow_itabashi", 0.30, None, MAY_BE_LESS)
static("snow_adachi", "足立区建築基準法施行細則 第49条", EN3 % "adachi", "H340902100006")
whole("東京都", "足立区", "snow_adachi", 0.30, None, MAY_BE_LESS)
d1("snow_edogawa", "江戸川区建築基準法施行細則 第60条", "8A80168121", "H411902100067")
whole("東京都", "江戸川区", "snow_edogawa", 0.30)
d1("snow_chofu", "調布市建築基準法施行細則 第40条", "8A8016A3F2", "H407902100020")
whole("東京都", "調布市", "snow_chofu", 0.30)
square("snow_nishitokyo", "西東京市建築基準法施行細則 第16条", "krg140")
whole("東京都", "西東京市", "snow_nishitokyo", 0.30, None, MAY_BE_LESS)
source("snow_kanagawa", "神奈川県建築基準法施行細則 第12条の2", "https://ods-jg.d1-law.com/opensearch?jctcd=8A8025C23A",
       "県の法規集で、細則を検索して本文を読んだ（URL は法規集の入口）")
whole("神奈川県", "愛川町 清川村", "snow_kanagawa", 0.40, None, "局地的な地形などでこれにより難い時は、知事が別に定める所による")

d1("snow_kashiwazaki", "柏崎市建築基準法施行細則 第10条・別表第3（多雪区域は第9条）", "8A8035768F", "H362902100001")
needs("新潟県", "柏崎市", "snow_kashiwazaki", AREA, "@kashiwazaki", "all")
square("snow_shibata", "新発田市建築基準法施行細則 第11条", "krz200")
split("新潟県", "新発田市", "snow_shibata", [
    ("平地部（豊浦町・紫雲寺町の地域を除く）", 1.30), ("編入前の豊浦町地域の平地部", 1.40), ("編入前の紫雲寺町地域の平地部", 1.20), ("山間部", 2.00)],
    "all", "平地部と山間部の境は細則に書かれていないので、市で確かめる")
square("snow_joetsu", "上越市建築基準法施行細則 第9条・別表", "krm900")
split("新潟県", "上越市", "snow_joetsu", [
    ("下の 13 区のほか、海岸線から 1 km 以内", 1.40), ("下の 13 区のほか、その他の区域", 2.50), ("安塚区", 3.60), ("浦川原区", 3.00), ("大島区", 3.60),
    ("牧区", 3.60), ("柿崎区", 1.50), ("大潟区", 1.40), ("吉川区", 2.80), ("頸城区", 1.80), ("中郷区", 2.50), ("板倉区", 3.00), ("清里区", 3.00),
    ("三和区", 2.10), ("名立区", 1.20)], "all")

static("snow_tsu", "津市建築基準法施行取扱規則 第12条", EN3 % "tsu", "H418902100199")
split("三重県", "津市", "snow_tsu", [("美杉地区のほか", 0.30), ("美杉地区", 0.40)], None, OR_MORE)
static("snow_suzuka", "鈴鹿市建築基準法施行細則 第22条", EN3 % "suzuka", "H411902100029")
needs("三重県", "鈴鹿市", "snow_suzuka", ["区域（細則の別図）"],
      "別図の区域の区分ごとに 30 cm 以上・40 cm 以上・50 cm 以上。別図の区域の線はこの表に無いので、市で確かめる")

static("snow_kishiwada", "岸和田市建築基準法施行細則 第67条", EN3 % "kishiwada", "H360902100004")
whole("大阪府", "岸和田市", "snow_kishiwada", 0.30, None, OR_MORE)
static("snow_moriguchi", "守口市建築基準法施行規則 第35条", EN3 % "moriguchi", "H347902100010")
whole("大阪府", "守口市", "snow_moriguchi", 0.21, None, OR_MORE)
static("snow_kadoma", "門真市建築基準法施行細則 第47条", EN3 % "kadoma", "H413902100003")
whole("大阪府", "門真市", "snow_kadoma", 0.21, None, OR_MORE)
square("snow_hirakata", "枚方市建築基準法施行細則 第34条の3", "kro600")
whole("大阪府", "枚方市", "snow_hirakata", 0.28, None, OR_MORE)
d1("snow_yao", "八尾市建築基準法施行規則 第29条の2", "8A85C0D651", "H348902100010")
whole("大阪府", "八尾市", "snow_yao", 0.29, None, OR_MORE)
d1("snow_higashiosaka", "東大阪市建築基準法施行細則 第14条の2", "8A85C0D6B1", "H345902100017")
whole("大阪府", "東大阪市", "snow_higashiosaka", 0.29)
static("snow_itami", "伊丹市建築基準法施行細則 第10条", EN3 % "itami", "H346902100014")
whole("兵庫県", "伊丹市", "snow_itami", 0.30)
d1("snow_nara_shi", "奈良市建築基準法施行細則 第16条", "8A85DFA88B", "H401902100045")
needs("奈良県", "奈良市", "snow_nara_shi", HEIGHT,
      "標高 220 m 以下 0.3 m、220 m を超え 330 m 以下 0.4 m、440 m 以下 0.5 m、550 m 以下 0.6 m、660 m 以下 0.7 m、660 m を超える区域 0.8 m")
square("snow_wakayama_shi", "和歌山市建築基準法施行細則 第14条の2", "krt800")
whole("和歌山県", "和歌山市", "snow_wakayama_shi", 0.30)

static("snow_kurayoshi", "倉吉市建築基準法施行規則 第6条", "https://www.city.kurayoshi.lg.jp/d1w_reiki", "H411902100011")
needs("鳥取県", "倉吉市", "snow_kurayoshi", HEIGHT, "d（m）＝ 0.8＋0.0036×標高（敷地の中心）。2.5 を超える時は 2.5", "1m")
square("snow_kurashiki", "倉敷市建築基準法施行細則 第19条の2", "krm203")
needs("岡山県", "倉敷市", "snow_kurashiki", HEIGHT, "d（m）＝ (標高－2)×0.0004＋0.26")
static("snow_kure", "呉市建築基準法施行細則 第11条の2", "https://www.city.kure.lg.jp/~reiki", "H406902100009")
whole("広島県", "呉市", "snow_kure", 0.25)
square("snow_onomichi", "尾道市建築基準法施行細則 第16条", "krm306")
needs("広島県", "尾道市", "snow_onomichi", HEIGHT, "d（m）＝ 0.0004×標高＋0.2")
square("snow_matsuyama", "松山市建築基準法施行規則 第14条の2", "kro202")
needs("愛媛県", "松山市", "snow_matsuyama", ["区域（島か、島のほかか）"] + HEIGHT,
      "島嶼部 0.2 m。ほかの区域は 0.3 m、敷地の標高が 93 m を超える時は d（m）＝ (標高－23)×0.0014＋0.3（地形などで適当でないと市長が認める時を除く）")
static("snow_omuta", "大牟田市建築基準法施行細則 第8条の2", EN3 % "omuta", "H412902100038")
whole("福岡県", "大牟田市", "snow_omuta", 0.19)
d1("snow_nobeoka", "延岡市建築基準法施行細則 第14条の2", "8A91AC49CD", "H411902100015")
needs("宮崎県", "延岡市", "snow_nobeoka", HEIGHT + SEA,
      "0.15 m。標高 166 m を超える所は d（m）＝ 0.0003×標高－0.05×海率＋0.1（海率は半径 20 km。0.15 未満の時は 0.15）")

LONG = {
    "kashiwazaki": (
        "西山町地域・高柳町地域のほか：下に名前の無い区域 1.30 m。大字の 1.70 m＝矢田・小黒須・飯塚・五十土・成沢・曽地・曽地新田・花田・吉井・上条・宮之窪・山口・佐水・芋川・古町・"
        "小田山新田。2.00 m＝谷根。2.50 m＝宮平・与板・加納・善根・森近・大沢・石曽根・山室・久米・水上・細越・野田・宮川新田・木沢・田屋・南条・本条・北条・東条・小島・山澗・旧広田・"
        "大広田・西長鳥・東長鳥・吉井黒川。3.00 m＝女谷・折居・市野新田・清水谷・谷川新田。西山町地域：西山町の 1.00 m＝石地・尾町・大津・大崎・甲田・浜忠。1.70 m＝坂田・二田・"
        "鬼王・黒部・長嶺・後谷・西山・和田・新保・五日市・内方・大坪・北野・妙法寺・中央台・緑が丘・田沢・藤掛・池浦・礼拝・鎌田・下山田・伊毛・上山田・尾野内・灰爪・別山。高柳町地域：3.50 m"),
    "akita": (
        "別表：(1) 1.0 m＝(2)、(3)および(4)に掲げる区域以外。(2) 1.5 m＝山内、太平((4)に掲げる区域を除く。)、下北手寒川、宝川および通沢、上北手大山田、"
        "小山田および古野、上新城小又、白山および湯ノ里((4)に掲げる区域を除く。)、河辺((3)および(4)に掲げる区域を除く。)ならびに雄和((3)および(4)に掲げる区域を除く。)。"
        "(3) 2.0 m＝仁別((4)に掲げる区域を除く。)、河辺岩見(穴渕、石垣、泉倉、上田面、上野、後又、鵜養、鵜養前田面、小又川端、貝住沢口、川鹿沢、萱森、萱森上野、萱森下野、萱森下谷地、"
        "萱森留見瀬、萱森中谷地、小出沢、小出沢川南、下田面、杉沢、杉沢川端、杉沢台、杉沢台下、杉沢前田面、杉ノ脇、砂崩、仙翁台、善知鳥坂、岨谷尻、塚ノ台、中島、中曽根、中ノ台、中畑野、新川、"
        "新川上田面、二階渕、東、松沢、茗荷沢口、茂および森ノ越に限る。)および三内(尼沢、岩谷袋、三内段、三内段ノ下、三内中段、下モ田、砂子渕、岨ノ下、高畑、土渕、沼袋、丸舞、丸舞口、"
        "柳台および脇袋に限る。)ならびに雄和萱ケ沢、碇田、神ケ村、新波および向野。(4) 2.5 m＝仁別務沢国有林野、砥沢国有林野、仁別沢国有林野および粟畑台国有林野、"
        "上新城小又小又沢国有林野および白山白山沢国有林野、太平山谷谷山国有林野、寺庭柿木坂国有林野および八田矢櫃国有林野ならびに河辺三内財の神国有林野および岩見岩見山国有林野"),
    "nikko": (
        "0.50 m＝今市・今市本町・並木町・瀬川・瀬尾・平ケ崎・千本木・下の内・吉沢・室瀬・土沢・文挾町・小倉・小代・長畑・明神・板橋・手岡・岩崎・大桑町・川室・大渡・町谷・轟・芹沼・豊田・"
        "倉ケ崎・倉ケ崎新田・小百・原宿・佐下部・栗原・高柴・大沢町・水無・森友・荊沢・針貝・大室・薄井沢・根室・山口・猪倉・木和田島・塩野室町・矢野口・沢又・嘉多蔵・沓掛・小林・川治温泉川治・"
        "川治温泉高原・藤原・鬼怒川温泉滝・鬼怒川温泉大原・小佐越・柄倉・高徳。0.60 m＝上鉢石町・中鉢石町・下鉢石町・稲荷町1丁目・稲荷町2丁目・稲荷町3丁目・御幸町・石屋町・松原町・相生町・"
        "東和町・若杉町・宝殿・安川町・匠町・本町・山内・萩垣面・花石町・久次良町・清滝安良沢町・清滝和の代町・清滝桜ヶ丘町・清滝丹勢町・清滝中安戸町・清滝新細尾町・清滝町・清滝1丁目・清滝2丁目・"
        "清滝3丁目・清滝4丁目・細尾町・所野・七里・野口・和泉・山久保・日光・丹勢・南小来川・宮小来川・東小来川・中小来川・西小来川・滝ヶ原・足尾町本山・足尾町愛宕下・足尾町赤倉・足尾町南橋・"
        "足尾町深沢・足尾町上間藤・足尾町上の平・足尾町下間藤・足尾町掛水・足尾町向原・足尾町赤沢・足尾町松原・足尾町通洞・足尾町砂畑・足尾町中才・足尾町遠下・足尾町・黒部・西川・日向・日蔭・上栗山・"
        "若間・野門。1.00 m＝横川・上三依・中三依・芹沢・独鈷沢・五十里。1.20 m＝中宮祠・土呂部。1.50 m＝湯西川・川俣。2.50 m＝湯元"),
    "kanazawa": (
        "2.0 m の別表の町：小豆沢町・浅川町・朝加屋町・相合谷町・天池町・石黒町・打尾町・上山町・永安町・鴛原町・小原町・角間町・金川町・上中町・上辰巳町・上涌波町・樫見町・北袋町・清瀬町・"
        "小二又町・古郷町・駒帰町・下谷町・芝原町・白見町・城力町・新保町・下鴛原町・下涌波町・正部町・菅池町・末町・瀬領町・俵町・平等本町・高池町・高坂町・辰巳町・平町・茅原町・坪野町・伝燈寺町・"
        "戸室新保・戸室別所・藤六町・中山町・七曲町・中戸町・梨木町・鳴瀬元町・西市瀬町・羽場町・東荒屋町・東市瀬町・東町・平栗・袋板屋町・別所町・北陽台１丁目・北陽台２丁目・北陽台３丁目・牧町・"
        "水淵町・三小牛町・宮野町・娚杉町・薬師町・山川町・湯谷原町・湯涌町・湯涌荒屋町・湯涌田子島町・蓮如町・蓮花町"),
    "nagahama": (
        "別表の大字ごとの値（以上）。長浜地区：0.9 m＝宮前町・神前町・高田町・大宮町・元浜町・三ツ矢町・三ツ矢元町・末広町・南呉服町・公園町・殿町・鐘紡町・朝日町・北船町・港町・一の宮町・"
        "大島町・八幡東町・南高田町・三和町・地福寺町・平方町・四ツ塚町・勝町・大辰巳町・室町・永久寺町・大戌亥町・下坂中町・寺田町・田村町・高橋町・下坂浜町・平方南町・弥高町・新庄寺町・新庄中町・"
        "新庄馬場町・小沢町・下之郷町・森町・相撲町・祇園町・列見町・十里町・神照町・八幡中山町・中山町・分木町・加田町・加田今町、1.1 m＝宮司町・小堀町・大東町・今川町・七条町・南小足町・"
        "新栄町・加納町・榎木町・南田附町・川崎町・山階町・口分田町・保田町・今町・国友町・泉町・春近町・石田町・堀部町・保多町・垣籠町・東上坂町・西上坂町・千草町・八条町・本庄町・常喜町・鳥羽上町・"
        "名越町・布勢町・小一条町。びわ地区：0.9 m＝細江町・曽根町・錦織町・落合町・難波町・新居町・野寺町・八木浜町・大浜町・南浜町・川道町・小観音寺町・稲葉町・弓削町・香花寺町・富田町・"
        "十九町・上八木町・下八木町・早崎町・益田町・安養寺町。浅井地区（標高 250 m を超える所は式ア）：1.1 m＝内保町・大路町・三田町・八島町・平塚町・尊勝寺町・山ノ前町・西野町・尊野町・"
        "湯次町・田川町・野村町、1.3 m＝大依町・高畑町・力丸町・野田町・木尾町・上野町・小室町・黒部町・池奥町・瓜生町・須賀谷町・北ノ郷町・東野町・飯山町・当目町・大門町・乗倉町・西主計町・"
        "東主計町・南郷町・相撲庭町・今荘町・佐野町・南池町・北池町、1.5 m＝竜安寺町・谷口町・北野町・小野寺・醍醐町・徳山町・法楽寺町・野瀬町・草野町・西村町・太田町・郷野町・鍛冶屋町・岡谷町、"
        "1.7 m＝高山町・寺師町。虎姫地区：0.9 m＝唐国町・月ヶ瀬町・大寺町・大井町・西大井町・桜町・柿ノ木・長田町・新旭町・酢・五村・田町、1.1 m＝中野町・三川町・宮部町。"
        "湖北地区（標高 250 m を超える所は式ア）：0.9 m＝湖北町小今・湖北町賀・湖北町馬渡・湖北町大安寺・湖北町南速水・湖北町小倉・湖北町山本・湖北町五坪・大光寺町・湖北町田中・"
        "湖北町海老江・湖北町延勝寺・湖北町今西・湖北町津里・湖北町石川・湖北東尾上町・湖北町尾上、1.1 m＝小谷郡上町・小谷美濃山町・下山田・湖北町二俣・小谷丁野町・湖北町山脇・湖北町河毛・"
        "湖北町別所・湖北町留目・湖北町伊部・湖北高田町・湖北町速水・湖北町八日市・湖北町青名・湖北町猫口・湖北町沢・湖北今町、1.3 m＝小谷上山田町。"
        "高月地区（標高 250 m を超える所は式イ）：高月町の 0.9 m＝片山、1.1 m＝宇根・東阿閉・西阿閉、1.3 m＝井口・持寺・洞戸・尾山・保延寺・雨森・柏原・渡岸寺・落川・馬上・"
        "森本・高月・東柳野・柳野中・西柳野・重則・松尾・西野・熊野・東高田・布施・唐川・横山・東物部・西物部・磯野、1.5 m＝高野。"
        "木之本地区（標高 250 m を超える所は式ウ）：木之本町の 1.3 m＝木之本・廣瀬・黒田・田部・千田・大音・飯浦・山梨子・西山・田居・北布施・赤尾、1.5 m＝大見・川合・古橋・石道・"
        "小山、1.7 m＝音羽・杉野・杉本、1.9 m＝金居原。西浅井地区（標高 250 m を超える所は式ウ）：西浅井町の 1.1 m＝菅浦、1.3 m＝塩津浜・月出、1.5 m＝祝山・野坂・"
        "塩津中・岩熊・大浦・八田部・山田・小山・山門・中・庄・黒山、1.7 m＝余・集福寺・沓掛・横波。余呉地区（標高 250 m を超える所は式ウ）：余呉町の 1.7 m＝坂口・下余呉・中之郷・"
        "八戸・川並・文室・国安・東野・新堂・今市、1.9 m＝下丹生・上丹生・池原・小谷、2.1 m＝摺墨・菅並・柳ヶ瀬、式ウ＝小原・田戸・奥川並・鷲見・尾羽梨・針川・椿坂・中河内。"
        "式ア d（m）＝0.0052×標高＋0.39、式イ 0.0052×標高＋0.59、式ウ 0.0052×標高＋0.99（小数第2位は切り上げ）。2 以上の大字にわたる敷地は大きい方"),
    "usa": (
        "d（m）＝ 旧宇佐市 0.0006×標高－0.09×海率＋0.21、旧院内町・旧安心院町 0.0003×標高－0.05×海率＋0.10（海率は半径 20 km）。"
        "標高 500 m 以下は 0.25 m とする事ができる"),
}


def rows(municipalities):
    """{code: snow row}, sources. municipalities: the table's own {code: {"p":…, "n":…}}."""
    code = {}
    for c, m in municipalities.items():
        code.setdefault((m["p"], m["n"]), []).append(c)
    out = {}
    for pref, name, row in ROWS:
        hit = code.get((pref, name), [])
        if len(hit) != 1 or hit[0] in out:
            raise ValueError("%s %s: %d municipalities, or twice" % (pref, name, len(hit)))
        if row.get("note", "").startswith("@"):
            row = dict(row, note=LONG[row["note"][1:]])
        out[hit[0]] = row
    return out, SRC


def merge(path, prefectures=None):
    """Put the rows into the table's file, line by line: nothing else in it changes."""
    with open(path, encoding="utf-8", newline="") as f:
        text = f.read()
    doc = json.loads(text)
    new, sources = rows(doc["municipalities"])
    taken = [k for k in sources if k in doc["sources"] and doc["sources"][k].get("record") != "docs/lanes/snow2.md"]
    if taken:
        raise ValueError("another lane's sources have these names: " + ", ".join(taken))
    new = {c: r for c, r in new.items() if not prefectures or doc["municipalities"][c]["p"] in prefectures}
    dump = lambda k, v: json.dumps(k) + ":" + json.dumps(v, ensure_ascii=False, separators=(",", ":"))
    used = {r["source"] for r in new.values()}
    lines, at, out = text.split("\n"), "", []
    for line in lines:
        if line.startswith('"sources":') or line.startswith('"municipalities":'):
            at = line.split('"')[1]
        key = line.split('"')[1] if line.startswith('"') else ""
        if at == "sources" and key in sources:
            continue  # written again below
        if at == "sources" and line == "},":
            keep = [k for k in sources if k in used or k in doc["sources"]]
            if keep:
                out[-1] = out[-1].rstrip(",") + ","
                out += [dump(k, sources[k]) + "," for k in keep]
                out[-1] = out[-1][:-1]
            at = ""
        if at == "municipalities" and key in new:
            m = doc["municipalities"][key]
            if "snow" in m and m["snow"]["source"] not in sources:
                raise ValueError("%s %s already has %s" % (m["p"], m["n"], m["snow"]["source"]))
            had = {k: v for k, v in m.items() if k not in ("snow", "frost")}
            m = dict(had, snow=new[key], **({"frost": m["frost"]} if "frost" in m else {}))
            line = dump(key, m) + ("," if line.endswith(",") else "")
        out.append(line)
    with open(path, "w", encoding="utf-8", newline="") as f:
        f.write("\n".join(out))
    return len(new)


if __name__ == "__main__":
    table = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "assets", "national", "jp-municipal-values.json")
    print(merge(table, set(sys.argv[1:])))
