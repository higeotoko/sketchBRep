"""壁量が足りる家で屋根を高くする。入力した見付面積が古いままでも「足りる」のままか。KIND=brace_cross_45x90 python3 house.py x.sbr で作った家を使う。python3 stale_wind.py x.sbr 図の出力フォルダ"""
import json, os, sys
from mcp import Mcp
m = Mcp(sys.argv[1]); out = sys.argv[2]; os.makedirs(out, exist_ok=True)
objs = m.must("list_objects"); objs = objs.get("objects", objs)
roof = [o for o in objs if o["name"] == "屋根 1"][0]["id"]
est = m.must("structure_assist")["wind"]; print("モデルの概算", json.dumps(est, ensure_ascii=False)[:300])
inp = json.loads(json.dumps(m.must("check_wall_quantity")["inputs"]))
for f, e in zip(inp["floors"], est): f["wind_x_m2"], f["wind_y_m2"] = e["wind_x_m2"], e["wind_y_m2"]
m.must("set_wall_calculation", inputs=inp)
def show(t):
    print("==", t)
    for r in m.must("check_wall_quantity")["rows"]:
        print(r["name"], r["direction"], r["status"], "存在", round(r["known_existing_m"], 2), "風", r["wind_m"], "地震", round(r["earthquake_m"], 2), r.get("input_notes"))
    c = m.must("check_structure")
    print([(x["rule"], x["status"], x["message"][:120]) for x in c["checks"] if x.get("rule") == "LAT-01"], c["verdict"]["fail_items"])
    d = m.must("check_drawing_set", purpose="submit")
    print("図面の点検で見付を言う行:", [str(f)[:330] for f in d.get("findings", d.get("issues", [])) if "見付" in str(f)])
    p = m.must("permit_checks", stages=list(range(1, 13)))
    print("工程で見付・壁量を言う行:", [str(x)[:330] for x in (p.get("rows") or p.get("checks") or sum((s.get("items", s.get("rows", [])) for s in p.get("stages", [])), [])) if "見付" in str(x) or "壁量" in str(x)][:6])
show("初め"); m.must("change_roof", id=roof, pitch=10); show("屋根を 4 寸から 10 寸に")
print("表の書き出し", m.call("export_schedule", table="wall_quantity", path=os.path.join(out, "wall.dxf"))[0])
m.close()
