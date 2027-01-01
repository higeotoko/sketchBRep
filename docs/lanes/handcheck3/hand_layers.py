"""壁の層ごとの面積（設計寸法。開口は全部引く）：層の芯の線で測る。外壁は出隅 − 入隅 = 4 なので、芯から d ずれた線の長さは 周長 ＋ 8d。
室内の壁は、外壁の内面・相手の壁の面まで。値は hand.py の壁の高さ（1 階＝階高、2 階＝屋根の下面まで）を使う。"""
import json
from spec import H, M, CORE, BOARD
from hand import run, K, per, inner_lines, _inside, under, op_area
OFF = dict(サイディング=52.5+9+18+8, 通気胴縁=52.5+9+9, 構造用面材=52.5+4.5, 軸組=0.0, せっこうボード=-(52.5+6.25))
def outer(h, d):
    """外壁の、芯から外へ d mm の面の面積（開口は引かない）。出隅・入隅の分と、屋根の下面が軒へ下がる分（勾配 × d。妻の壁は 0、片流れの高い側は上がる）。"""
    fl1, fl2, pl = [v/1000 for v in h["lv"]]; d /= 1000
    A = run(h)["外壁 総面積 壁芯"]+8*d*((fl2-fl1)+(pl-fl2))
    for r in h["roofs"]:
        x0, y0, x1, y1 = [v*K for v in r["r"]]; k = r["p"]/10
        if r["kind"] == "hip": low = 2*(x1-x0+y1-y0)
        elif r["kind"] == "gable": low = 2*(x1-x0)
        elif r.get("wall"):                              # 壁付き（西が壁）：低い側だけ。高い側の入隅で、妻の壁が d 短い（高さは棟側）
            low = y1-y0; A -= d*k*(x1-x0)
        else: low = 0; A += 4*d*k*(y1-y0)                # 独立の片流れ：低い側と高い側で消える。高い側の出隅 2 つは、壁 2 枚ずつが d 長い（軒高より上の分）
        A -= low*k*d
    return A
def rows():
    return {k: {n: round(outer(h, d)-sum(op_area(o) for o in h["op"] if "side" in o), 3) for n, d in OFF.items()} for k, h in H.items()}
if __name__ == "__main__":
    for k, r in rows().items(): print(k, r)
