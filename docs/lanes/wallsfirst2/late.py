"""架構の後：設備・仕上げ・材料・省エネ・高さと防火・点検・図面一式（kit.py の続き）。"""
import argparse, json
from kit import *


def equipment(h, c):
    z = dict(c["levels"]); fl = [z["1FL"], z.get("2FL", 0)]
    e = c["equip"]
    at = lambda s, x, y, up: [x * P, y * P, fl[s - 1] + up]
    d = [dict(kind="smoke_detector", position=at(s, x, y, 2350), mount="ceiling", note="煙式") for s, x, y in e["smoke"]]
    d += [dict(kind="supply_vent", position=at(s, x, y, 2000), airflow=f, note="100φ・防虫網・防火覆い付", outside_guard="深形フード・防虫網", flow_m3h=20) for s, x, y, f in e["vents"]]
    d += [dict(kind="exhaust_fan", position=at(s, x, y, up), airflow=f, note=n, flow_m3h=q, flow_source=SRC, outside_guard="深形フード・防虫網") for s, x, y, up, f, n, q in e["fans"]]
    hx, hy, hf = e["cook"]; ks = e.get("cook_storey", 1)
    d += [dict(kind="cooking_appliance", position=at(ks, hx, hy, 850), note="IHクッキングヒーター 電気 5.8kW", fuel="electric", heat=5.8),
          dict(kind="range_hood", position=at(ks, hx, hy, 1700), airflow=hf, note="レンジフード", flow_m3h=300, flow_source=SRC, hood="ro", outside_guard="深形フード"),
          dict(kind="floor_hatch", position=at(1, *e["hatch"], 0), note="450×600"), dict(kind="water_heater", position=[e["heater"][0] * P, e["heater"][1] * P, 0], note="電気ヒートポンプ給湯機")]
    d += [dict(kind="undercut", position=at(s, x, y, 0), airflow=f, note="アンダーカット 10mm") for s, x, y, f in e["undercuts"]]
    d += [dict(kind=k, position=[x * P, y * P, up]) for k, x, y, up in e["meters"]]
    h("place_device", devices=d)
    r = h("fit_devices"); print("      ", r["text"], [x["what"][:80] + "：" + x["why"] for x in r.get("left", [])])
    if "apply" in r: h("fit_devices", **r["apply"])
    h("place_fixture", fixtures=[dict(product=p, position=at(s, x, y, 0), **({"front": f} if f else {})) for p, s, x, y, f in e["fixtures"]])
    rooms = h("list_rooms", brief=True)["rooms"]
    live = [r for r in rooms if r["name"] in e["live"]]
    h("set_room_finish", ids=[r["id"] for r in live], fittings="木製フラッシュ戸")
    h("batch", brief=True, commands=[dict(command="set_room_ventilation", args=dict(id=r["id"], method="type3", air_pressure="f3star", capacity="calculated",
        capacity_basis="圧力損失の計算（架空）", fan_unit="24時間換気", fan_m3h=e["flow"])) for r in live])
    if "joined" in e: h("set_room_ventilation", id=next(r["id"] for r in rooms if r["name"] == e["joined"][0]), joined_with=next(r["id"] for r in rooms if r["name"] == e["joined"][1]))
    h("set_equipment", items=[dict(kind="heating_cooling", name="ルームエアコンディショナー", value="エネルギー消費効率区分（い）", count=len(live), location="各居室 壁付け", control="リモコン", source=SRC),
        dict(kind="ventilation", name="壁付け排気ファン（第3種）", model="架空-FAN100", value="比消費電力 0.3 W/(m3/h) 以下", count=len(e["fans"]), location="・".join(f[5].split(" ")[0] for f in e["fans"]), control="24時間連続運転", source=SRC),
        dict(kind="hot_water", name="電気ヒートポンプ給湯機", value="JIS効率 3.3", count=1, location="屋外", control="リモコン", source=SRC),
        dict(kind="lighting", name="LED照明", value="全てLED", count=len(rooms), location="各室", control="壁スイッチ", source=SRC)])
    h("set_electrical_service", supply="単相3線式 100V/200V", service="架空引込み", source=SRC)
    h("set_pipe_materials", rows=[dict(system="water", material="架橋ポリエチレン管", place="床下・壁内", diameter="13φ・16φ", measure="保温材 t10", source=SRC),
        dict(system="service", material="水道用ポリエチレン二層管", place="屋外埋設", diameter="20φ", measure="埋設深さ 300 以上", source=SRC),
        dict(system="hot_water", material="架橋ポリエチレン管", place="床下・壁内", diameter="13φ・16φ", measure="保温材 t10", source=SRC),
        dict(system="drain", material="硬質ポリ塩化ビニル管（VU）", place="床下・屋外埋設", diameter="50φ・75φ・100φ", measure="勾配 1/50・1/100", source=SRC)])
    h("set_plumbing_spec", items=dict(corrosion="樹脂管を使う", safety_device="給湯機に逃し弁・減圧弁", backflow="吐水口空間を確保", freeze="保温材 t10", tank_rust="該当なし（直結給水のため）",
        water_hammer="水撃防止器付きの水栓", gas_joint="該当なし（全電化）", gas_overflow="該当なし（全電化）", trap="封水深 50〜100 mm"))
    x0, y0, x1, y1 = c["site"]; b = e["drain"]
    h("set_site_drainage", points=[dict(kind="sewage_basin", at=p, name=f"汚水ます{i + 1}") for i, p in enumerate(b["sewage"])] + [dict(kind="rain_basin", at=p, name=f"雨水ます{i + 1}") for i, p in enumerate(b["rain"])]
        + [dict(kind="public_basin", at=b["public"], name="公共ます")] + [dict(kind="downspout", at=p) for p in b["down"]],
        routes=[dict(kind="sewage", points=b["sewage"] + [b["public"]], pipe="VUφ100", slope="1/100"), dict(kind="rain", points=b["rain"] + [b["outlet"]], pipe="VUφ100", slope="1/100")],
        rain_outlet="道路側溝", sewers=[dict(points=[[x0, y0 - 2000], [x1, y0 - 2000]], label="公共下水道 φ200")], no_retaining_wall=True, disposal="public_sewer", source=SRC)


def materials(h, c):
    q = lambda k: [o["id"] for o in h("query_objects", kind=k, fields=["id", "attributes", "name"])["objects"]]
    ws = h("query_objects", kind="wall", fields=["id", "attributes"])["objects"]
    outer = [o["id"] for o in ws if "exterior" in o["attributes"].get("wall_type", "")]
    roofs = q("roof")
    slabs = [o["id"] for o in h("query_objects", kind="slab", fields=["id", "attributes", "bounds"])["objects"]]
    h("set_insulation", ids=outer, material="高性能グラスウール 16K", thickness_mm=105, conductivity=0.038, placement="fill", source=SRC)
    h("set_insulation", ids=slabs[:1], material="押出法ポリスチレンフォーム 3種", thickness_mm=65, conductivity=0.028, placement="fill", exposure="other", source=SRC)
    fl2 = dict(c["levels"]).get("2FL"); up = c["footprint"][-1]  # 小屋裏・下屋の下の天井だけ（上に室のある天井は断熱しない）
    tops = []
    for o in h("query_objects", kind="ceiling", fields=["id", "attributes"])["objects"]:
        made = json.loads(o["attributes"]["ceiling_made"]); xy = [sum(p[k] for p in made["outline"]) / len(made["outline"]) / P for k in (0, 1)]
        if fl2 is None or made["underside"] > fl2 or not (min(p[0] for p in up) < xy[0] < max(p[0] for p in up) and min(p[1] for p in up) < xy[1] < max(p[1] for p in up)): tops.append(o["id"])
    h("set_insulation", ids=tops, material="吹込み用グラスウール 18K", thickness_mm=210, conductivity=0.038, placement="fill", position="ceiling", source=SRC)
    h("batch", brief=True, commands=[dict(command="set_opening_performance", args=dict(host=w, u_value=2.33, solar_gain=0.4, glass="Low-E複層 A12", source=SRC)) for w in c["_windows"](h, outer)])
    h("set_energy_route", route="spec", region=6, source=SRC)
    names = sorted({v for s in c["storeys"] for r in s[1] for k, v in r["finish"].items() if k in ("floor", "wall", "ceiling")})
    h("set_interior_materials", items=[dict(name=n, **{"class": "exempt"}, mark="F☆☆☆☆", fire="quasi_noncombustible" if n in ("ビニルクロス",) else "none", source=SRC) for n in names + ["木製フラッシュ戸"]])
    h("set_structural_materials", items=[dict(role="default", material="スギ製材", grade="E70 機械等級区分 JAS", moisture="D20", source=SRC), dict(role="sill", material="ヒノキ製材", grade="E90 機械等級区分 JAS", moisture="D20", treatment="加圧注入 K3", source=SRC),
        dict(role="rim_beam", material="ベイマツ製材", grade="E110 機械等級区分 JAS", moisture="D20", source=SRC), dict(role="floor_beam", material="ベイマツ製材", grade="E110 機械等級区分 JAS", moisture="D20", source=SRC),
        dict(role="eave_beam", material="ベイマツ製材", grade="E110 機械等級区分 JAS", moisture="D20", source=SRC), dict(role="roof_beam", material="ベイマツ製材", grade="E110 機械等級区分 JAS", moisture="D20", source=SRC)])
    h("set_beam_timber", roles={"default": {"row": "machine/beimatsu/E110"}})
    h("set_floor_post_products", products=[dict(name="鋼製束 架空型", adjust_min_mm=230, adjust_max_mm=600, load_kn=10, source=SRC)], use="鋼製束 架空型")
    h("set_foundation_ground", survey_method="スクリューウエイト貫入試験", survey_date="2026-11-01", soil="関東ローム", allowable_kn_m2=30, basis="告示1113号", improvement="なし", source=SRC)
    h("set_structural_specs", roofing="ガルバリウム鋼板 立平葺き t0.35", frame_method="軸組構法（昭56建告1100号の筋かい）", joints="平12建告1460号", wall_base="防水紙＋通気胴縁 t18", decay="土台：加圧注入 K3、柱・筋かい・下地：地面から 1 m 以内に防腐・防蟻薬剤塗布",
        source=SRC, underfloor_vent="packing", packing_cm2_per_m=75, rodent_guard=True, rafter_tie="ひねり金物 ST-15", water_heater="平12建告1388号による固定（アンカーボルト）")
    h("set_frame_joints", input={"roles": {r: {"spec": "okkake_daisen"} for r in ("rim_beam", "floor_beam", "eave_beam", "roof_beam", "purlin", "ridge")} | {"sill": {"spec": "koshikake_kama_kasugai"}, "floor_girder": {"spec": "koshikake_ari_kasugai"}}}, _may_fail=True)


def outside(h, c):
    h("pin_to_grid")
    fp = c["footprint"][0]
    h("set_site_ground", samples=[[x * P, y * P, 0] for x, y in fp], datum="設計GL", datum_z=0, confirm_building_placement=True, source=SRC)
    x0, y0, x1, y1 = c["site"]
    lows = c["zone"].startswith("low")
    h("set_height_study", ground_z=0, road=dict(edge_z=c["road_w"] * 1000 * 1.25, slope=1.25, width_m=c["road_w"], distance_m=20, setback_m=0), neighbor=None if lows else dict(rise_m=20, slope=1.25),
        **({"north_rise_m": 5 if lows else 10} if lows or c["zone"].startswith("mid_high") else {}), district=False, single_north_road=False,
        boundaries=[[[x1, y0, 0], [x1, y1, 0]], [[x1, y1, 0], [x0, y1, 0]], [[x0, y1, 0], [x0, y0, 0]]])
    h("set_fire_spread_conditions", boundaries=[dict(start=[x1, y0], end=[x1, y1]), dict(start=[x1, y1], end=[x0, y1]), dict(start=[x0, y1], end=[x0, y0])], parallel_road_confirmed=True, source=SRC)
    h("set_fire_envelope", wall="w_ho_siding", eave="e_shielded", roof="r_noncomb", source=SRC)
    h("apply_daylight_factors", ventilation=True)


def look(h, c):
    p = h("permit_checks")
    for s in p["stages"]:
        for r in s["rows"]:
            if r["attention"] and s["stage"] <= 10: print(f"   [{s['stage']}] {r['item']} {r['state']} → {r.get('command', '-')}：{r['details'][:260]!r}")


def sheets(h, c):
    for purpose in ("submit", "construction"):
        r = h("check_drawing_set", purpose=purpose, brief=True)
        print(json.dumps({k: v for k, v in r.items() if k not in ("sheets",)}, ensure_ascii=False)[:1500])
        for s in r.get("sheets", []): print("   ", json.dumps(s, ensure_ascii=False)[:500])
    h("save", path=str((h.dir / f"{h.name}.sbr").resolve()))
    out = h.dir / f"{h.name}_set"; out.mkdir(exist_ok=True)
    r = h("export_drawing_set", folder=str(out.resolve()), purpose="submit", format="dxf", brief=True)
    print("      ", {k: (v if not isinstance(v, (list, dict)) else len(v)) for k, v in r.items()}, len(list(out.iterdir())), "files")


def hosts_with_openings(h, walls):
    return [x["host"] for x in h("list_openings", brief=True)["hosts"] if x["host"] in walls and x["openings"]]


STEPS = [site, walls, frame, equipment, materials, outside, look, sheets]


class late:
    @staticmethod
    def main(house, name, argv):
        a = argparse.ArgumentParser(); a.add_argument("exe"); a.add_argument("folder"); a.add_argument("--until", type=int, default=99); a.add_argument("--start", type=int, default=1); a.add_argument("--open")
        a.add_argument("--save-each", action="store_true")
        o = a.parse_args(argv)
        house["_windows"] = hosts_with_openings
        h = Mcp(o.exe, o.folder, name, o.open)
        try:
            for i, s in enumerate(STEPS, 1):
                if not o.start <= i <= o.until: continue
                before = h.n; print(f"-- {i} {s.__name__}"); s(h, house); print(f"-- {i} {s.__name__}: {h.n - before} calls")
                if o.save_each:
                    n = h.n; h("save", path=str((h.dir / f"{name}_{i}.sbr").resolve())); h.n = n
        finally: h.report()
