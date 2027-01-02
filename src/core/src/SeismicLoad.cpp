// Lane seismic1: see sbr/doc/SeismicLoad.h.
#include "sbr/doc/SeismicLoad.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

#include <BRepGProp.hxx>
#include <Bnd_Box.hxx>
#include <GProp_GProps.hxx>
#include <nlohmann/json.hpp>

#include "sbr/ConstructionRoofFit.h"
#include "sbr/RoofTypes.h"
#include "sbr/doc/AtticStorage.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RegionValues.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/ShadowRegulation.h"
#include "sbr/geom/Measure.h"

namespace sbr::doc {
namespace {
using json = nlohmann::json;

const char* kWhere = "ツール › 木造 › 建物の重さと地震力（AI では set_seismic_inputs）";

std::string num(double v, int digits) {
  char b[64];
  std::snprintf(b, sizeof b, "%.*f", digits, v);
  return b;
}
std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
json opt(const std::optional<double>& v) { return v ? json(*v) : json(nullptr); }
std::optional<double> numberOf(const json& o, const char* key) {
  if (!o.is_object() || !o.contains(key) || !o.at(key).is_number()) return std::nullopt;
  return o.at(key).get<double>();
}
std::string textOf(const json& o, const char* key) {
  return o.is_object() && o.contains(key) && o.at(key).is_string() ? o.at(key).get<std::string>() : std::string();
}
json objectOf(const std::string& text) {
  const json j = json::parse(text, nullptr, false);
  return j.is_object() ? j : json::object();
}
json member(const json& o, const char* key) {
  return o.is_object() && o.contains(key) && o.at(key).is_object() ? o.at(key) : json::object();
}
struct Box {
  double x0, y0, z0, x1, y1, z1;
};
std::optional<Box> boxOf(const Document& d, const Object& o) {
  if (o.shape.IsNull()) return std::nullopt;
  const Bnd_Box b = d.worldBounds(o);
  if (b.IsVoid()) return std::nullopt;
  Box out{};
  b.Get(out.x0, out.y0, out.z0, out.x1, out.y1, out.z1);
  return out;
}
const char* soilWords(int type) { return type == 1 ? "第一種地盤" : type == 2 ? "第二種地盤" : type == 3 ? "第三種地盤" : ""; }

// The members of a roof's frame that neither the roof's rows (下地及びたるき) nor the もや's cover.
// The area of a thin board or slab: its volume by its thickness when flat, half its surface when it slopes.
double boardAreaM2(const Document& d, const Object& o, const Box& b, bool sloped) {
  const TopoDS_Shape shape = d.worldShape(o);
  if (sloped) {
    GProp_GProps g;
    BRepGProp::SurfaceProperties(shape, g);
    return g.Mass() / 2 / 1e6;
  }
  return b.z1 - b.z0 > 1e-6 ? geom::volume(shape) / (b.z1 - b.z0) / 1e6 : 0.0;
}

// What a part of SeismicOtherPart measures on each storey.
struct Measured {
  std::vector<double> amount;
  std::vector<int> count;
  std::set<std::string> what;  // the names of the materials or of the parts, for the reader
};

using Others = std::map<std::string, Measured>;

// The roof a member of a 小屋組 holds up: the highest-bearing one over it that does not bear above it (a lean-to's 小屋束 stands
// higher than the upper floor's level and is still the lower storey's).
const construction::RoofFit* roofOver(const std::vector<construction::RoofFit>& roofs, const Box& b) {
  const construction::RoofFit* roof = nullptr;
  for (const auto& r : roofs)
    if (r.planeAt((b.x0 + b.x1) / 2, (b.y0 + b.y1) / 2) >= 0 && r.bearing <= b.z1 + 400 && (!roof || r.bearing > roof->bearing)) roof = &r;
  return roof;
}

Others measureOthers(const Document& document, const std::vector<SeismicStorey>& storeys) {
  Others out;
  const std::size_t n = storeys.size();
  if (n == 0) return out;
  const auto add = [&](const std::string& key, int storey, double amount, const std::string& what) {
    if (storey < 0 || !(amount > 0)) return;
    Measured& m = out[key];
    m.amount.resize(n, 0.0);
    m.count.resize(n, 0);
    m.amount[static_cast<std::size_t>(storey)] += amount;
    ++m.count[static_cast<std::size_t>(storey)];
    if (!what.empty()) m.what.insert(what);
  };
  // What bears a floor (a balcony, a 小屋裏物置, a slab): the storey standing under it, at least 1 m below its floor.
  const auto under = [&](double top) { return seismicStoreyAt(storeys, top - 1000); };
  const auto roofs = construction::roofsToFit(document, gp_Trsf());
  const auto roofStorey = [&](const construction::RoofFit& r) { return seismicStoreyAt(storeys, r.bearing - 300); };
  for (const auto& o : document.objects()) {
    const std::string kind = attr(o, "kind");
    if (roofFrameKind(kind)) {
      const auto b = boxOf(document, o);
      if (!b) continue;
      const construction::RoofFit* roof = roofOver(roofs, *b);
      add("roof_frame", roof ? roofStorey(*roof) : seismicStoreyAt(storeys, b->z0 - 300), geom::volume(document.worldShape(o)) / 1e9, "");
    } else if (kind == "balcony" || kind == "canopy") {
      const auto b = boxOf(document, o);
      if (!b) continue;
      const json made = objectOf(attr(o, kind.c_str()));
      const double area = overhangAreaM2(document, o);
      if (kind == "balcony") {
        const int s = under(numberOf(made, "top").value_or(b->z0 + 150));
        add("balcony", s, area, o.name);
        add("balcony_live", s, area, o.name);
      } else {
        add("canopy", seismicStoreyAt(storeys, b->z0), area, o.name);
      }
    } else if (kind == "baywindow") {  // lane sheeteyes2: was "bay_window", which no object has (BayWindow.cpp kKind)
      if (const auto b = boxOf(document, o)) add("bay_window", seismicStoreyAt(storeys, b->z0), 1, o.name);
    } else if (kind == "slab" || kind == "ceiling") {
      const std::string text = Modeler::insulationText(o);
      if (text.empty()) continue;
      const auto b = boxOf(document, o);
      if (!b) continue;
      const double area = boardAreaM2(document, o, *b, attr(o, "ceiling_shape") == "sloped");
      if (kind == "slab") add("insulation_floor", under(b->z1), area, text);
      else add("insulation_ceiling", seismicStoreyAt(storeys, b->z0), area, text);
    }
  }
  for (const auto& r : roofs) {
    const Object* o = document.find(r.id);
    if (!o) continue;
    std::string text = Modeler::insulationText(*o);
    if (text.empty())
      if (const auto* type = construction::roofType(attr(*o, "roof_type")))
        for (const auto& l : type->layers)
          if (l.name.find("断熱") != std::string::npos) text = l.name;
    if (text.empty()) continue;
    double slope = 0;
    for (const auto& p : r.planes) slope += p.planArea() * std::sqrt(1 + p.slope() * p.slope());
    add("insulation_roof", roofStorey(r), slope / 1e6, text);
  }
  for (const SeismicWallShare& share : seismicWallShares(document, storeys))
    if (const Object* o = document.find(share.id))
      if (const std::string text = Modeler::insulationText(*o); !text.empty())
        add("insulation_wall", static_cast<int>(share.storey), share.areaM2, text);
  for (const AtticStorage& a : atticStoragesOf(document).items) {
    const int s = under(a.floorZ);
    add("attic_floor", s, a.areaM2(), a.name);
    add("attic_live", s, a.areaM2(), a.name);
  }
  for (const auto& e : Modeler::equipmentOf(document))
    if (e.kind == "solar" || e.kind == "solar_hot_water") {
      int top = static_cast<int>(n) - 1;
      for (const auto& r : roofs) top = std::max(top, roofStorey(r));
      if (!out.count("solar")) add("solar", top, 1, e.name);
      else out["solar"].what.insert(e.name);
    }
  return out;
}

// `lost`: the levels that look like a storey and could not be read as one. Left out in silence, the storeys under them would
// be worked out without that storey's floor, live load and walls.
std::vector<SeismicStorey> storeysOf(const Document& document, std::vector<std::string>& ids, std::vector<std::string>& lost) {
  std::vector<SeismicStorey> out;
  std::vector<double> voids, told;  // told: the heights that need no more words
  for (const AreaRow& r : areaTable(document).rows) {
    if (r.basement) told.push_back(r.elevation);
    if (r.enclosedKnown && !r.legalKnown && !r.level.empty() && !r.basement) {
      told.push_back(r.elevation);
      lost.push_back(r.level + "：床面積が決まらない階です（" + (r.unreadableWalls > 0 ? "形の読めない壁が " + std::to_string(r.unreadableWalls) + " 枚" : std::string("壁の囲いと床の重なり")) + "）。この階を除いた重さは出しません");
    }
    if (!r.enclosedKnown || !r.legalKnown || r.level.empty() || r.basement || !(r.legalFloor > 0)) continue;
    const FloorLevel* level = nullptr;
    for (const FloorLevel& l : document.settings().levels)
      if (l.name == r.level && std::abs(l.elevation - r.elevation) < 1) level = &l;
    if (level && atticFloorLevel(document, *level)) continue;  // a 小屋裏物置's floor is no storey
    out.push_back({level ? level->id : r.level, r.level, r.elevation, std::round(r.legalFloor / 1e4) / 100});
    voids.push_back(r.voidArea / 1e6);
    ids.push_back(out.back().id);
    told.push_back(r.elevation);
  }
  const std::vector<FloorLevel>& levels = document.settings().levels;
  for (const FloorLevel& l : levels) {
    if (l.basement == "yes" || isGroundLevelName(l.name) || !levelIsStorey(levels, l) || atticFloorLevel(document, l)) continue;
    if (std::any_of(told.begin(), told.end(), [&](double z) { return std::abs(z - l.elevation) <= 300; })) continue;
    const double tall = floorLevelStorey(l.name) > 0 ? 1000 : 1800;  // codereview1: under a storey's own name (2FL) a lower wall tells it too
    const auto stands = [&](const Object& o) {  // a wall as tall as a storey's (a parapet, a handrail is lower)
      if (attr(o, "kind") != "wall") return false;
      const auto b = boxOf(document, o);
      return b && std::abs(b->z0 - l.elevation) <= 300 && b->z1 >= l.elevation + tall;
    };
    if (!std::any_of(document.objects().begin(), document.objects().end(), stands)) continue;
    told.push_back(l.elevation);
    lost.push_back(l.name + "：この高さに壁が立っていますが、囲いが閉じていないか床が無く、階として読めません。この階を除いた重さは出しません");
  }
  ceilingsByVoid(out, voids);
  return out;
}

// Lane codereview1: the floors that are storeys by their name and by the walls standing on them, but whose floor area is not read
// (a wall reshaped by hand, walls that do not close): left out, the house was worked out as one of fewer storeys.
std::vector<std::string> storeysNotRead(const Document& document, const std::vector<SeismicStorey>& storeys) {
  std::vector<std::string> out;
  std::set<std::string> basements;
  for (const AreaRow& r : areaTable(document).rows)
    if (r.basement) basements.insert(r.level);
  std::vector<Box> walls;
  for (const Object& o : document.objects())
    if (attr(o, "kind") == "wall")
      if (const auto b = boxOf(document, o); b && b->z1 - b->z0 > 1000) walls.push_back(*b);
  for (const FloorLevel& l : document.settings().levels) {
    if (floorLevelStorey(l.name) <= 0 || l.basement == "yes" || basements.count(l.name) || atticFloorLevel(document, l)) continue;
    if (std::any_of(storeys.begin(), storeys.end(), [&](const SeismicStorey& s) { return std::abs(s.elevation - l.elevation) < 1; })) continue;
    if (std::any_of(walls.begin(), walls.end(), [&](const Box& b) { return b.z0 >= l.elevation - 100 && b.z0 <= l.elevation + 300; })) out.push_back(l.name);
  }
  return out;
}

}  // namespace

std::vector<std::string> storeysLeftOut(const Document& document, const std::vector<double>& elevations) {
  std::vector<std::string> ids, lost, out;
  const std::vector<SeismicStorey> storeys = storeysOf(document, ids, lost);
  for (const std::string& name : storeysNotRead(document, storeys))
    out.push_back(name + "：壁が立っているのに床面積が読めません（壁の囲いが閉じていないか、形を手で変えた壁があります）。この階の重さが数えられないので、重さの和 Σwi を出しません");
  for (const SeismicStorey& s : storeys)
    if (floorLevelStorey(s.name) > 0 && std::none_of(elevations.begin(), elevations.end(), [&](double z) { return std::abs(z - s.elevation) < 1; }))
      out.push_back(s.name + "：モデルに在る階が、壁量の計算の入力の階に入っていません。この階の重さが下の階に載るので、重さの和 Σwi を出しません（木造の壁量の階の表に足します）");
  return out;
}

namespace {
struct Study {
  SeismicForce force;
  json report;
};

Study study(const Document& document) {
  Study out;
  SeismicForce& f = out.force;
  json notes = json::array(), factors = json::object();
  const auto miss = [&](const std::string& text) {
    if (std::find(f.missing.begin(), f.missing.end(), text) == f.missing.end()) f.missing.push_back(text);
  };
  const json in = objectOf(document.settings().seismicInputs);
  const json wall = objectOf(document.settings().wallCalculation);
  const json wallFloors = wall.contains("floors") && wall.at("floors").is_array() ? wall.at("floors") : json::array();

  std::vector<std::string> ids;
  std::vector<std::string> lost;
  const std::vector<SeismicStorey> storeys = storeysOf(document, ids, lost);
  const std::size_t n = storeys.size();
  for (const auto& text : lost) miss(text);
  if (n == 0) miss("建物の階（レベルと壁の囲い、床）がモデルから読めません");

  // ---- the factors ----
  {
    std::string basis;
    f.z = confirmedRegionValue(document, "seismic_z", &basis);
    json j = {{"value", opt(f.z)}, {"text", basis}};
    if (!f.z) {
      std::string why;
      for (const RegionCandidate& c : siteRegionValues(document).items)
        if (c.key == "seismic_z") why = c.text;
      why = "地震地域係数 Z が確定していません：" + why + "（申請 › 敷地・配置図 › 敷地の条例の条件… の地域の値で確定。AI では set_site_region accept）";
      j["missing"] = why;
      miss(why);
    }
    factors["z"] = j;
  }
  // A value of the wall quantity's inputs and the same thing typed here: one of them, or told when they differ.
  {
    const auto there = numberOf(wall, "height_m"), here = numberOf(in, "height_m");
    std::string text, why;
    if (there && here && std::abs(*there - *here) > 1e-6)
      why = "建築物の高さ h が 2 つあって違います：壁量計算の入力 " + num(*there, 3) + " m、地震力の入力 " + num(*here, 3) + " m（どちらかを直すか、地震力の方を空けます）";
    else if (there) f.heightM = there, text = "壁量計算の入力";
    else if (here) f.heightM = here, text = "入力の値";
    const ShadowMeasure measured = shadowMeasure(document);
    if (!f.heightM && why.empty()) {
      if (measured.known && measured.heightMm && *measured.heightMm > 0) f.heightM = *measured.heightMm / 1000, text = "モデルの最高の高さ（" + measured.groundName + "から）";
      else why = "建築物の高さ h（地盤面から。T に使う）が、モデルからも入力からも決まりません";
    } else if (f.heightM && measured.known && measured.heightMm && std::abs(*measured.heightMm / 1000 - *f.heightM) > 0.05) {
      notes.push_back("建築物の高さ h は入力の " + num(*f.heightM, 3) + " m を使いました。モデルの最高の高さは " + num(*measured.heightMm / 1000, 3) + " m です（確かめる）");
    }
    json j = {{"value", opt(f.heightM)}, {"text", text}};
    if (!why.empty()) j["missing"] = why, miss(why);
    factors["height"] = j;
  }
  if (f.heightM) f.t = seismicPeriodTimber(*f.heightM);
  factors["t"] = {{"value", opt(f.t)},
                  {"text", f.t ? "T = h(0.02 + 0.01α) = " + num(*f.heightM, 3) + " × 0.03 = " + num(*f.t, 3) + " 秒（告示第1793号 第二。木造なので α = 1 と見た）" : std::string()}};
  {
    const json soil = member(in, "soil");
    f.soilType = static_cast<int>(numberOf(soil, "type").value_or(0));  // a file's: any kind of value
    if (seismicTc(f.soilType) == 0.0) f.soilType = 0;
    json js = {{"value", f.soilType ? json(f.soilType) : json(nullptr)}, {"text", f.soilType ? std::string(soilWords(f.soilType)) + "（" + textOf(soil, "source") + "）" : std::string("未入力")}};
    json jr = {{"value", nullptr}, {"text", ""}};
    if (f.soilType) f.tc = seismicTc(f.soilType);
    if (f.t && f.tc) {
      f.rt = seismicRt(*f.t, *f.tc);
      const std::string cond = *f.t < *f.tc ? "T ＜ Tc なので 1" : *f.t < 2 * *f.tc ? "Tc ≦ T ＜ 2Tc：1 − 0.2(T/Tc − 1)²" : "2Tc ≦ T：1.6Tc/T";
      jr["text"] = "Rt = " + num(*f.rt, 3) + "（" + soilWords(f.soilType) + " Tc = " + num(*f.tc, 1) + " 秒、" + cond + "。告示第1793号 第二）";
    } else if (f.t && *f.t < seismicTc(1)) {
      // Shorter than the shortest Tc of the table: Rt = 1 whatever the ground is.
      f.rt = 1.0;
      jr["text"] = "Rt = 1（T = " + num(*f.t, 3) + " 秒が、いちばん短い第一種地盤の Tc = 0.4 秒より短いので、地盤の種別が未入力でもどの種別でも 1。告示第1793号 第二）";
    } else if (f.t) {
      const std::string why = "地盤の種別（第一種〜第三種。告示第1793号 第二の表）が入っていません。" + std::string(kWhere);
      jr["missing"] = why;
      miss(why);
    }
    jr["value"] = opt(f.rt);
    factors["soil"] = js;
    factors["tc"] = {{"value", opt(f.tc)}, {"text", ""}};
    factors["rt"] = jr;
  }
  {
    std::optional<bool> there, here;
    if (wall.contains("co_designated") && wall.at("co_designated").is_boolean()) there = wall.at("co_designated").get<bool>();
    if (in.contains("soft_ground") && in.at("soft_ground").is_boolean()) here = in.at("soft_ground").get<bool>();
    std::string text, why;
    if (there && here && *there != *here) why = "令第88条第2項の区域（地盤が著しく軟弱な区域）かどうかが、壁量計算の入力と地震力の入力で違います";
    else if (!there && !here) why = "令第88条第2項の区域（特定行政庁が規則で指定する、地盤が著しく軟弱な区域）かどうかが入っていません。" + std::string(kWhere);
    else {
      const bool soft = there ? *there : *here;
      f.c0 = soft ? 0.3 : 0.2;
      text = std::string("C0 = ") + (soft ? "0.3（令第88条第2項ただし書の区域内の木造。令第46条第2項第一号の基準に適合する物は除かれるが、見分けずに 0.3 とした）" : "0.2（令第88条第2項。下限の値）") +
             (there ? "：壁量計算の入力" : "：入力の値");
      if (f.soilType == 3 && !soft) notes.push_back("地盤は第三種ですが、令第88条第2項の区域ではないと入っています。区域は特定行政庁の規則の指定で決まります（基準は告示第1793号 第四：第三種地盤に該当する区域）");
    }
    json j = {{"value", opt(f.c0)}, {"text", text}};
    if (!why.empty()) j["missing"] = why, miss(why);
    factors["c0"] = j;
  }
  // 多雪区域 (令第86条第2項ただし書): the snow load is added there only.
  std::optional<bool> heavy;
  {
    std::string text, why;
    const SiteRegionValues values = siteRegionValues(document);
    const std::optional<bool> region = confirmedHeavySnow(values);
    const json given = member(in, "heavy_snow");
    if (given.contains("is") && given.at("is").is_boolean()) {
      heavy = given.at("is").get<bool>();
      text = std::string(*heavy ? "多雪区域" : "多雪区域ではない") + "（入力の値。出典：" + textOf(given, "source") + "）";
      if (region && *region != *heavy) notes.push_back("多雪区域かどうかが、入力の値と地域の値（特定行政庁の細則）で違います：入力の値を使いました（確かめる）");
    } else if (region) {
      heavy = region;
      text = std::string(*heavy ? "多雪区域" : "多雪区域ではない") + "（" + values.municipality->prefecture + values.municipality->name + "、地域の値）";
    } else {
      why = "多雪区域（令第86条第2項ただし書）かどうかが分かりません：地域の値の垂直積雪量を確定するか、出典つきで入れます。" + std::string(kWhere);
      miss(why);
    }
    json j = {{"value", heavy ? json(*heavy) : json(nullptr)}, {"text", text}};
    if (!why.empty()) j["missing"] = why;
    factors["heavy_snow"] = j;
  }

  // ---- the weights ----
  const json base = json::parse(seismicStoreyLoads(document, storeys, true));
  std::vector<std::vector<std::string>> lacks(n);
  std::vector<json> parts(n, json::array());
  std::vector<double> total(n, 0.0);  // kN
  std::vector<std::string> noRoof(n);
  for (std::size_t s = 0; s < n; ++s) {
    const json& b = base.at("storeys").at(s);
    for (const json& p : b.at("parts")) {
      const double kn = p.value("unit_n_m2", 0.0) * p.value("area_m2", 0.0) / 1000;
      parts[s].push_back({{"part", p.at("part")}, {"name", p.at("name")}, {"amount", p.at("area_m2")}, {"amount_unit", "㎡"}, {"unit_weight", p.at("unit_n_m2")},
                          {"unit_weight_unit", "N/㎡"}, {"kn", p.value("kn", kn)}, {"basis", p.at("basis")}});
    }
    noRoof[s] = b.value("no_roof", std::string());
    for (const json& m : b.at("missing"))
      if (m != noRoof[s]) lacks[s].push_back(m.get<std::string>());  // (the roof that is not there: below, with その他の荷重)
    total[s] = b.at("parts_kn").get<double>();  // (what is missing is in `lacks`: then it is not used)
  }
  Others measured = measureOthers(document, storeys);
  const json givenOthers = member(in, "others");
  json others = json::array();
  // Lane codereview1: a roof with no 桁・小屋梁・登り梁 in the model: its 小屋組 has a weight all the same. Lane codereview3: it is
  // given with that storey's own その他の荷重, whose source says 「小屋組」 (the one value for every storey's 小屋組, set to 0 for a 下屋,
  // took the main roof's away too).
  std::vector<bool> bare(n, false);
  std::vector<std::string> bareNames(n);  // lane structaudit2: a roof with none beside another that has one
  std::vector<double> snowPlan(n, 0.0), snowArea(n, 0.0);  // the roofs' plan, and that by 屋根形状係数 √cos(1.5β) (令第86条第4項)
  if (n > 0) {
    Measured& frame = measured["roof_frame"];
    frame.amount.resize(n, 0.0);
    frame.count.resize(n, 0);
    const auto roofs = construction::roofsToFit(document, gp_Trsf());
    std::set<ObjectId> framed;
    for (const auto& o : document.objects())
      if (roofFrameKind(attr(o, "kind")))
        if (const auto b = boxOf(document, o))
          if (const auto* roof = roofOver(roofs, *b)) framed.insert(roof->id);
    for (const auto& r : roofs) {
      const int at = seismicStoreyAt(storeys, r.bearing - 300);
      if (at < 0) continue;
      const auto s = static_cast<std::size_t>(at);
      double plan = 0;
      for (const auto& p : r.planes) {
        const double area = p.planArea() / 1e6, slope = std::atan(p.slope()) * 180 / 3.14159265358979323846;
        plan += area;
        snowPlan[s] += area;
        if (slope < 60) snowArea[s] += area * std::sqrt(std::cos(1.5 * slope * 3.14159265358979323846 / 180));
      }
      if (!(frame.amount[s] > 0)) bare[s] = true;
      else if (plan > 3 && !framed.count(r.id)) bare[s] = true, bareNames[s] += "「" + r.name + "」";
    }
    if (std::none_of(frame.amount.begin(), frame.amount.end(), [](double a) { return a > 0; }))
      measured.erase("roof_frame");
  }
  const LoadRow* live = loadTableRow("live_dwelling_seismic");
  for (const SeismicOtherPart& part : seismicOtherParts()) {
    const auto at = measured.find(part.key);
    const json given = member(givenOthers, part.key.c_str());
    if (at == measured.end()) {
      if (!given.empty()) notes.push_back("「" + part.label + "」に値が入っていますが、今のモデルにその部位はありません（使っていません）");
      continue;
    }
    const Measured& m = at->second;
    const bool isLive = part.key == "balcony_live";  // 令第85条第1項の表（八）→（一）の（は）: the row itself
    const std::optional<double> value = isLive && given.empty() ? std::optional<double>(live->value) : numberOf(given, "value");
    std::string what;
    for (const auto& w : m.what) what += (what.empty() ? "" : "・") + w;
    double all = 0;
    json where = json::array();
    const int digits = part.amountUnit == "㎥" ? 3 : part.amountUnit == "㎡" ? 2 : 0;
    const std::string text = !value ? "" : isLive && given.empty()
                                 ? "令第85条第1項の表（八）屋上広場又はバルコニー：（一）の数値による（は）地震力を計算する場合 " + num(*value, 0) + " N/㎡"
                                 : num(*value, 0) + " " + part.unit + "（入力の値。出典：" + textOf(given, "source") + "）";
    for (std::size_t s = 0; s < n; ++s) {
      if (!(m.amount[s] > 0)) continue;
      all += m.amount[s];
      where.push_back(storeys[s].name);
      const std::string amount = num(m.amount[s], digits) + " " + part.amountUnit;
      if (!value) {
        lacks[s].push_back(part.label + (what.empty() ? "" : "（" + what + "）") + " " + amount + " の重さ：令第84条の表に行が無く、値（" + part.unit + "）と出典が入っていません");
        parts[s].push_back({{"part", part.label}, {"name", what}, {"amount", m.amount[s]}, {"amount_unit", part.amountUnit}, {"unit_weight", nullptr},
                            {"unit_weight_unit", part.unit}, {"kn", nullptr}, {"basis", "未入力"}});
        continue;
      }
      const double kn = part.unit == "kN" ? *value : *value * m.amount[s] / 1000;
      total[s] += kn;
      parts[s].push_back({{"part", part.label}, {"name", what}, {"amount", m.amount[s]}, {"amount_unit", part.amountUnit}, {"unit_weight", *value},
                          {"unit_weight_unit", part.unit}, {"kn", std::round(kn * 1000) / 1000}, {"basis", text + (part.unit == "kN" ? "" : " × " + amount)}});
    }
    others.push_back({{"key", part.key}, {"label", part.label}, {"unit", part.unit}, {"amount", all}, {"amount_unit", part.amountUnit}, {"value", opt(value)},
                      {"source", textOf(given, "source")}, {"from", !given.empty() ? "given" : value ? "default" : "none"}, {"text", text}, {"what", what},
                      {"storeys", where}});
  }
  // Per storey: その他の荷重 and 積雪荷重, the wall quantity's (floors[].extra_kn / snow_kn) or typed here.
  const json own = member(in, "storeys");
  for (const auto& [name, v] : own.items())
    if (std::none_of(storeys.begin(), storeys.end(), [&](const SeismicStorey& s) { return s.name == name; }))
      notes.push_back("階「" + name + "」に入れた荷重は、今のモデルにその階が無いので使っていません");
  json storeyInputs = json::array();
  for (std::size_t s = 0; s < n; ++s) {
    json floor = json::object();
    for (const json& w : wallFloors)
      if (w.is_object() && (textOf(w, "name") == storeys[s].name || textOf(w, "id") == storeys[s].name)) floor = w;
    if (floor.empty() && wallFloors.size() == n && wallFloors.at(s).is_object()) floor = wallFloors.at(s);
    const json mine = member(own, storeys[s].name.c_str());
    if (!noRoof[s].empty()) {
      // Lane structmerge1: その他の荷重 can stand for the roof (structaudit1), when its source says so (as the 小屋組's, codereview3).
      const json& from = numberOf(floor, "extra_kn") ? floor : mine;
      const auto kn = numberOf(from, "extra_kn");
      if (kn && *kn > 0 && textOf(from, "extra_source").find("屋根") != std::string::npos)
        notes.push_back(storeys[s].name + "：屋根がモデルにありません。その重さは、この階の「その他の荷重」" + num(*kn, 2) + " kN（出典：" + textOf(from, "extra_source") + "）に入っている物として数えました");
      else
        lacks[s].push_back(noRoof[s]);
    }
    json row = {{"name", storeys[s].name}};
    for (const bool snow : {false, true}) {
      const char *key = snow ? "snow_kn" : "extra_kn", *from = snow ? "snow_source" : "extra_source";
      const std::string what = snow ? "積雪荷重" : "その他の荷重";
      const auto a = numberOf(floor, key), b = numberOf(mine, key);
      const auto kn = a ? a : b;
      const std::string source = textOf(a ? floor : mine, from);
      row[key] = opt(kn);
      row[from] = source;
      row[snow ? "snow_from" : "extra_from"] = a ? "wall" : b ? "given" : "none";
      if (a && b && std::abs(*a - *b) > 1e-9) {
        lacks[s].push_back(what + "が 2 つあって違います：壁量計算の入力 " + num(*a, 2) + " kN、地震力の入力 " + num(*b, 2) + " kN");
        continue;
      }
      if (!snow && bare[s]) {
        if (kn && *kn > 0 && source.find("小屋組") != std::string::npos)
          notes.push_back(storeys[s].name + "：小屋組の横架材がモデルにない屋根の重さは、この階の「その他の荷重」" + num(*kn, 2) + " kN（出典：" + source + "）に入っている物として数えました");
        else
          lacks[s].push_back("屋根" + bareNames[s] + "はありますが、小屋組の横架材（桁・小屋梁・登り梁など）がモデルになく、重さを数えられません：架構を作るか、"
                             "この階の「その他の荷重」に小屋組の重さを入れて、出典に「小屋組」と書きます");
      }
      if (snow && !(heavy && *heavy)) continue;  // added in a 多雪区域 only (令第88条第1項)
      if (snow && !kn) lacks[s].push_back("多雪区域なので、この階が支える屋根の積雪荷重 kN と出典（令第86条）が要ります（令第88条第1項）");
      // Lane structaudit2: a 0, or a value per ㎡, was taken as the whole roof's. A 多雪区域's S is of 1 m of snow or of 30 days of it (平12建告
      // 第1455号): 0.35 S is far over 100 N/㎡ even for the least of them.
      if (snow && kn && snowArea[s] > 1 && *kn < 0.1 * snowArea[s])
        lacks[s].push_back("積雪荷重 " + num(*kn, 2) + " kN は、この階に載る屋根（水平投影 " + num(snowPlan[s], 1) + " ㎡）には小さすぎます。1 ㎡ あたりの値ではなく、0.35 S（S は令第86条の積雪荷重）を屋根の全部で足した kN を入れます");
      if (!kn) continue;
      total[s] += *kn;
      if (!snow && *kn > 0 && !noRoof[s].empty() && source.find("屋根") != std::string::npos) row["roof_given"] = true;  // the 接地圧 counts it too
      parts[s].push_back({{"part", snow ? "積雪" : "その他"}, {"name", what + "（入力の値）"}, {"amount", nullptr}, {"amount_unit", ""}, {"unit_weight", nullptr},
                          {"unit_weight_unit", ""}, {"kn", *kn}, {"basis", std::string(a ? "壁量計算の入力" : "入力の値") + "。出典：" + source}});
    }
    storeyInputs.push_back(row);
  }

  // ---- the shear ----
  bool whole = n > 0 && lost.empty();
  for (std::size_t s = 0; s < n; ++s) {
    SeismicForceStorey r;
    r.levelId = ids[s];
    r.name = storeys[s].name;
    r.elevation = storeys[s].elevation;
    if (lacks[s].empty() && heavy) r.w = total[s];
    whole = whole && r.w;
    for (const auto& m : lacks[s]) miss(r.name + "：" + m);
    f.storeys.push_back(std::move(r));
  }
  json rows = json::array();
  if (whole) {
    double sum = 0;
    for (std::size_t s = n; s-- > 0;) f.storeys[s].sumW = sum += *f.storeys[s].w;
    for (std::size_t s = 0; s < n; ++s) {
      SeismicForceStorey& r = f.storeys[s];
      if (!(sum > 0) || !(*r.sumW > 0)) { miss(r.name + "：重さが 0 です"); continue; }
      r.alpha = *r.sumW / sum;
      if (f.t) r.ai = seismicAi(*r.alpha, *f.t);
      if (r.ai && f.z && f.rt && f.c0) {
        r.ci = *f.z * *f.rt * *r.ai * *f.c0;
        r.qi = *r.ci * *r.sumW;
      }
    }
    for (std::size_t s = 0; s < n; ++s)
      if (f.storeys[s].qi && (s + 1 == n || f.storeys[s + 1].qi)) f.storeys[s].pi = *f.storeys[s].qi - (s + 1 < n ? *f.storeys[s + 1].qi : 0.0);
  }
  f.ok = n > 0 && std::all_of(f.storeys.begin(), f.storeys.end(), [](const SeismicForceStorey& r) { return r.qi.has_value(); });
  for (std::size_t s = 0; s < n; ++s) {
    const SeismicForceStorey& r = f.storeys[s];
    json lines = json::array();
    if (r.w) lines.push_back("W = " + num(*r.w, 2) + " kN（" + r.name + " の自分の重さ）");
    if (r.sumW) lines.push_back("ΣW = " + num(*r.sumW, 2) + " kN（この階と上の階）");
    if (r.alpha) lines.push_back("αi = " + num(*r.sumW, 2) + " / " + num(*f.storeys[0].sumW, 2) + " = " + num(*r.alpha, 3));
    if (r.ai) lines.push_back("Ai = 1 + (1/√αi − αi) × 2T/(1 + 3T) = " + num(*r.ai, 3) + "（告示第1793号 第三）");
    if (r.ci) lines.push_back("Ci = Z·Rt·Ai·C0 = " + num(*f.z, 1) + " × " + num(*f.rt, 3) + " × " + num(*r.ai, 3) + " × " + num(*f.c0, 1) + " = " + num(*r.ci, 3) + "（令第88条第1項）");
    if (r.qi) lines.push_back("Qi = Ci·ΣW = " + num(*r.ci, 3) + " × " + num(*r.sumW, 2) + " = " + num(*r.qi, 2) + " kN");
    rows.push_back({{"floor", r.levelId}, {"name", r.name}, {"elevation_mm", r.elevation}, {"floor_m2", storeys[s].floorM2}, {"status", r.qi ? "ok" : "not_evaluated"},
                    {"w_kn", opt(r.w)}, {"sum_kn", opt(r.sumW)}, {"alpha", opt(r.alpha)}, {"ai", opt(r.ai)}, {"ci", opt(r.ci)}, {"qi_kn", opt(r.qi)},
                    {"pi_kn", opt(r.pi)}, {"parts", parts[s]}, {"missing", lacks[s]}, {"lines", lines}});
  }
  out.report = {
      {"status", f.ok ? "ok" : "not_evaluated"},
      {"storeys", rows},
      {"factors", factors},
      {"others", others},
      {"storey_inputs", storeyInputs},
      {"inputs", in},
      {"missing", f.missing},
      {"notes", notes},
      {"how", "屋根・壁・天井・床の重さは 申請 › 構造・材料の入力 › 荷重（AI では set_load_inputs）。表に行の無い部位・地盤の種別・区域は " + std::string(kWhere)},
      {"not_included", "数えていない物：階段（着く階の床の面積として数える）、床の高さの火打梁、軒裏（軒天井）の仕上げ、出窓以外の建具（壁の面積から開口を引かない事で見込む）、造作・設備機器・"
                       "ポーチの床と柱、手で描いた形、1階の床と1階の壁の下半分（基礎が負担）。重い物がある時は、階ごとの「その他の荷重」に出典つきで入れます"},
      {"reading", base.value("reading", std::string()) + "。吹抜けの上の天井は上の階、バルコニー・小屋裏物置の床は 1 m 以上下に床がある階、小屋組の横架材はその屋根が載る階"},
      {"basis", "建築基準法施行令 第88条第1項・第2項、第84条〜第86条（e-Gov 法令検索、令和8年11月24日施行の版、2026-12-24 に確認）、昭和55年建設省告示第1793号 第二・第三"
                "（改正 平成19年国土交通省告示第597号まで。国土交通省の告示の本文、2026-12-24 に確認）"},
      {"notice", "参考値です（構造計算書ではありません）。地上の階の地震力だけで、部材・壁・地盤の検定はしていません"}};
  return out;
}

struct Refused {
  std::string message;
};
double weight(const json& v, const std::string& what) {
  if (!v.is_number() || !std::isfinite(v.get<double>()) || v.get<double>() < 0 || v.get<double>() > 1e6) throw Refused{what + " は 0 以上の数で入れます"};
  return v.get<double>();
}
std::string sourceOf(const json& o, const char* key, const std::string& what) {
  std::string s = textOf(o, key);
  s.erase(0, std::min(s.find_first_not_of(" \t"), s.size()));
  if (s.empty()) throw Refused{what + " には出典（" + key + "）が要ります"};
  if (s.size() > 900 || s.find('\n') != std::string::npos) throw Refused{what + " の出典は 1 行、300 字までです"};
  return s;
}
void onlyKeys(const json& o, const std::set<std::string>& keys, const std::string& what) {
  if (!o.is_object()) throw Refused{what + " は object で入れます"};
  for (const auto& [k, v] : o.items())
    if (!keys.count(k)) throw Refused{what + " に「" + k + "」はありません"};
}
}  // namespace

double seismicTc(int soilType) { return soilType == 1 ? 0.4 : soilType == 2 ? 0.6 : soilType == 3 ? 0.8 : 0.0; }
double seismicRt(double t, double tc) {
  if (t < tc) return 1.0;
  if (t < 2 * tc) return 1.0 - 0.2 * (t / tc - 1.0) * (t / tc - 1.0);
  return 1.6 * tc / t;
}
double seismicAi(double alpha, double t) { return 1.0 + (1.0 / std::sqrt(alpha) - alpha) * 2.0 * t / (1.0 + 3.0 * t); }
double seismicPeriodTimber(double heightM) { return heightM * (0.02 + 0.01); }

const std::vector<SeismicOtherPart>& seismicOtherParts() {
  static const std::vector<SeismicOtherPart> parts = {
      {"roof_frame", "小屋組の横架材（桁・小屋梁・登り梁・小屋束・隅木・谷木）", "N/㎥", "㎥"},
      {"insulation_wall", "壁の断熱材", "N/㎡", "㎡"},
      {"insulation_roof", "屋根の断熱材", "N/㎡", "㎡"},
      {"insulation_ceiling", "天井の断熱材", "N/㎡", "㎡"},
      {"insulation_floor", "2階より上の床の断熱材", "N/㎡", "㎡"},
      {"attic_floor", "小屋裏物置の床", "N/㎡", "㎡"},
      {"attic_live", "小屋裏物置の積載荷重（実況）", "N/㎡", "㎡"},
      {"balcony", "バルコニーの床と手すり", "N/㎡", "㎡"},
      {"balcony_live", "バルコニーの積載荷重", "N/㎡", "㎡"},
      {"canopy", "庇", "N/㎡", "㎡"},
      {"bay_window", "出窓", "N/か所", "か所"},
      {"solar", "太陽光発電・太陽熱給湯の設備（全体）", "kN", "式"},
  };
  return parts;
}

std::vector<std::string> unreadStoreys(const Document& document) {
  std::vector<std::string> ids, lost;
  storeysOf(document, ids, lost);
  return lost;
}

SeismicForce seismicForce(const Document& document) {
  return document.keptButDevices<SeismicForce>("seismic_force", [&] { return study(document).force; });
}
bool roofFrameKind(const std::string& kind) {
  static const std::set<std::string> kinds = {"eave_beam", "roof_beam", "roof_post", "sloped_beam", "eave_arm", "verge_arm", "hip_rafter", "valley_rafter"};
  return kinds.count(kind) > 0;
}
double overhangAreaM2(const Document& document, const Object& object) {
  const auto b = boxOf(document, object);
  if (!b) return 0;
  const json made = objectOf(attr(object, attr(object, "kind").c_str()));
  double area = 0;
  if (made.contains("outline") && made.at("outline").is_array() && made.at("outline").size() >= 3) {
    const json& p = made.at("outline");
    for (std::size_t i = 0; i < p.size(); ++i) {
      const json &q = p.at(i), &r = p.at((i + 1) % p.size());
      area += q.at(0).get<double>() * r.at(1).get<double>() - r.at(0).get<double>() * q.at(1).get<double>();
    }
    area = std::abs(area) / 2 / 1e6;
  } else if (numberOf(made, "width") && numberOf(made, "depth")) {
    area = *numberOf(made, "width") * *numberOf(made, "depth") / 1e6;
  } else {
    area = (b->x1 - b->x0) * (b->y1 - b->y0) / 1e6;
  }
  return area;
}
std::optional<double> roofFrameUnitWeight(const Document& document) {
  return numberOf(member(member(objectOf(document.settings().seismicInputs), "others"), "roof_frame"), "value");
}

std::string seismicForceReport(const Document& document) {
  return document.keptButDevices<std::string>("seismic_force_report", [&] { return study(document).report.dump(); });
}

Result<std::string> seismicInputsText(const std::string& current, const std::string& change) {
  using R = Result<std::string>;
  json all = objectOf(current);
  const json c = json::parse(change, nullptr, false);
  try {
    onlyKeys(c, {"soil", "soft_ground", "height_m", "heavy_snow", "others", "storeys"}, "地震力の入力");
    for (const auto& [key, v] : c.items()) {
      if (v.is_null()) {
        all.erase(key);
        continue;
      }
      if (key == "soil") {
        onlyKeys(v, {"type", "source"}, "soil");
        if (!v.contains("type") || !v.at("type").is_number_integer() || seismicTc(v.at("type").get<int>()) == 0.0)
          throw Refused{"soil.type（地盤の種別）は 1（第一種）・2（第二種）・3（第三種）のどれかです"};
        all[key] = {{"type", v.at("type")}, {"source", sourceOf(v, "source", "地盤の種別")}};
      } else if (key == "soft_ground") {
        if (!v.is_boolean()) throw Refused{"soft_ground（令第88条第2項の区域か）は true / false です"};
        all[key] = v;
      } else if (key == "height_m") {
        if (!v.is_number() || !(v.get<double>() > 0) || v.get<double>() > 60) throw Refused{"height_m（建築物の高さ）は 0 より大きく 60 m までです"};
        all[key] = v;
      } else if (key == "heavy_snow") {
        onlyKeys(v, {"is", "source"}, "heavy_snow");
        if (!v.contains("is") || !v.at("is").is_boolean()) throw Refused{"heavy_snow.is（多雪区域か）は true / false です"};
        all[key] = {{"is", v.at("is")}, {"source", sourceOf(v, "source", "多雪区域かどうか")}};
      } else if (key == "others") {
        if (!v.is_object()) throw Refused{"others は {部位: {value, source}} の object です"};
        json kept = member(all, "others");
        for (const auto& [part, w] : v.items()) {
          const auto& known = seismicOtherParts();
          const auto at = std::find_if(known.begin(), known.end(), [&, k = part](const SeismicOtherPart& p) { return p.key == k; });
          if (at == known.end()) {
            std::string list;
            for (const auto& p : known) list += (list.empty() ? "" : "・") + p.key;
            throw Refused{"others に「" + part + "」はありません（" + list + "）"};
          }
          if (w.is_null()) {
            kept.erase(part);
            continue;
          }
          onlyKeys(w, {"value", "source"}, part);
          const double value = weight(w.value("value", json()), at->label + " の value（" + at->unit + "）");
          const std::string source = sourceOf(w, "source", at->label);
          // Lane structaudit2: kN for N (5 for 5,000 N/㎥) made the part weigh nothing. (kN parts: a value in N is only too heavy.)
          const double least = at->unit == "N/㎥" ? 1000 : at->unit == "N/か所" ? 50 : at->unit == "N/㎡" ? 5 : 0;
          if (value > 0 && value < least) throw Refused{at->label + " の値は " + at->unit + " で入れます（" + json(value).dump() + " は小さすぎます。kN の値なら 1,000 倍します）"};
          kept[part] = {{"value", value}, {"source", source}};
        }
        if (kept.empty()) all.erase(key);
        else all[key] = kept;
      } else {
        if (!v.is_object()) throw Refused{"storeys は {階の名前: {extra_kn, extra_source, snow_kn, snow_source}} の object です"};
        json kept = member(all, "storeys");
        for (const auto& [name, w] : v.items()) {
          if (w.is_null()) {
            kept.erase(name);
            continue;
          }
          onlyKeys(w, {"extra_kn", "extra_source", "snow_kn", "snow_source"}, name);
          json row = json::object();
          for (const auto& [kn, source, what] : {std::tuple{"extra_kn", "extra_source", "その他の荷重"}, std::tuple{"snow_kn", "snow_source", "積雪荷重"}})
            if (w.contains(kn) && !w.at(kn).is_null()) {
              row[kn] = weight(w.at(kn), name + " の" + what + " kN");
              row[source] = sourceOf(w, source, name + " の" + what);
            }
          if (row.empty()) kept.erase(name);
          else kept[name] = row;
        }
        if (kept.empty()) all.erase(key);
        else all[key] = kept;
      }
    }
  } catch (const Refused& r) {
    return R::failure(r.message);
  }
  return all.dump();
}

// Lane wronganswer1 (Loads.h).
RoofTimber roofTimberOf(const Document& document, const ObjectId& roofId, const std::set<ObjectId>* weighed) {
  RoofTimber out;
  const auto roofs = construction::roofsToFit(document, gp_Trsf());
  for (const auto& r : roofs)
    if (r.id == roofId)
      for (const auto& p : r.planes) out.slopeM2 += p.planArea() * std::sqrt(1 + p.slope() * p.slope()) / 1e6;
  if (!(out.slopeM2 > 0)) return out;
  for (const auto& o : document.objects()) {
    const std::string kind = attr(o, "kind");
    if (!roofFrameKind(kind) || o.shape.IsNull()) continue;
    const auto b = boxOf(document, o);
    if (!b) continue;
    const auto* roof = roofOver(roofs, *b);
    if (!roof || roof->id != roofId) continue;
    const double m3 = geom::volume(document.worldShape(o)) / 1e9;
    out.m3 += m3;
    if (weighed && weighed->count(o.id)) out.weighedM3 += m3;
  }
  const json given = member(member(objectOf(document.settings().seismicInputs), "others"), "roof_frame");
  if (const auto value = numberOf(given, "value")) out.unit = value, out.source = textOf(given, "source");
  return out;
}
std::string RoofTimber::missing(const std::string& roof) const {
  if (!(m3 > 0) || unit) return {};
  return "屋根「" + roof + "」は母屋・棟木が無いので、小屋組の材 " + num(m3, 3) + " ㎥ の重さが数えられません：小屋組の単位体積重量 N/㎥ と出典を「建物の重さと地震力」の"
         "「小屋組の横架材」に入れるか、荷重の「木造のもや」に小屋組の行（または値と出典）を入れます"
         "（AI は set_seismic_inputs {others: {roof_frame: {value, source}}}。値と出典は人に聞く）";
}
std::string RoofTimber::text() const {
  return "母屋・棟木なし：小屋組の材 " + num(m3, 3) + " ㎥ × " + num(unit.value_or(0), 0) + " N/㎥（入力の値。出典：" + source + "）を、屋根面 " + num(slopeM2, 2) + "㎡ に均した";
}

}  // namespace sbr::doc
