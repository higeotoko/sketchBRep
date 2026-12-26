#include "sbr/doc/PermitChanges.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

#include <BRepGProp.hxx>
#include <Bnd_Box.hxx>
#include <GProp_GProps.hxx>
#include <nlohmann/json.hpp>

#include "sbr/WallTypes.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Furnishing.h"
#include "sbr/doc/RoofParts.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/ShadowRegulation.h"

namespace sbr::doc {

using nlohmann::json;

namespace {

constexpr const char* kWho = "軽微な変更かどうかは確認検査機関（建築主事等・指定確認検査機関）が決めます。";
constexpr const char* kLead =
    "規則第3条の2第1項：変更後も建築物の計画が建築基準関係規定に適合することが明らかなものに限る（それを示すのは設計者）。";

std::string fixed(double v, int places) {
  char b[32];
  std::snprintf(b, sizeof b, "%.*f", places, v);
  return b;
}
std::string mm(double v) { return fixed(std::round(v), 0); }

std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}

json freezeJson(const Document& document) {
  const json outline = json::parse(document.settings().projectOutline, nullptr, false);
  if (outline.is_object() && outline.contains("permit_freeze") && outline.at("permit_freeze").is_object())
    return outline.at("permit_freeze");
  return json();
}

double groundLevel(const Document& document) {
  for (const auto& l : document.settings().levels)
    if (l.name == "GL") return l.elevation;
  return 0.0;
}

// `legacy`: as the sets frozen before lane codereview3 were measured (compared with the same measure: with another, the storeys
// and the areas changed with nothing changed in the model).
json values(const Document& document, bool legacy = false) {
  json v = json::object();
  double top = -1e18;
  for (const Object& o : document.objects()) {
    const ObjectKind k = o.kind();
    if (k != ObjectKind::Solid && k != ObjectKind::Shell) continue;
    if (attr(o, "kind") == kFurnishing) continue;  // lane furniture1: no part of the building
    if (o.attributes.count(kRoofPartOf)) continue;  // docs/lanes/roofparts1.md: the building's height is its roof's
    const Bnd_Box b = document.worldBounds(o);
    if (b.IsVoid()) continue;
    double x0, y0, z0, x1, y1, z1;
    b.Get(x0, y0, z0, x1, y1, z1);
    top = std::max(top, z1);
  }
  if (top > -1e17) v["height_mm"] = std::round(top - groundLevel(document));
  if (legacy) {
    std::set<long long> floors;
    for (const auto& l : document.settings().levels)
      if (isFloorLevelName(l.name) && l.basement != "yes") floors.insert(std::llround(l.elevation));
    v["storeys"] = static_cast<int>(floors.size());
  } else {
    // Lane codereview3: the one storey count (buildingStoreys: not RFL nor a loft), 令2条1項8号's 階数 with the basements; the height as
    // the elevations and the form have it (shadowMeasure), not the top of an outdoor unit or of a neighbour's house.
    v["storeys"] = static_cast<int>(buildingStoreys(document).size());
    if (const ShadowMeasure m = shadowMeasure(document); m.heightMm && *m.heightMm > 0) v["height_mm"] = std::round(*m.heightMm);
  }
  const AreaTable areas = areaTable(document);
  if (areas.buildingKnown) v["building_area_m2"] = permitAreaValue(document, areas.buildingArea);
  if (legacy && areas.legalTotal > 0) {
    double above = 0;
    for (const AreaRow& row : areas.rows)
      if (row.legalKnown && row.regions > 0 && !row.basement) above += permitAreaValue(document, row.legalFloor);
    v["total_floor_area_m2"] = above;
  } else if (areas.legalTotal > 0 && legalFloorKnown(areas)) {
    v["total_floor_area_m2"] = permitTotalFloorArea(document, areas);
  }
  if (const auto& site = document.settings().siteBoundary)
    if (const auto g = document.siteBoundaryGeometry(site->outline)) v["site_area_m2"] = permitAreaValue(document, g->areaMm2);
  return v;
}

}  // namespace

PermitFreeze permitFreezeOf(const Document& document) {
  PermitFreeze out;
  const json f = freezeJson(document);
  if (!f.is_object() || !f.contains("snapshot")) return out;
  out.frozen = true;
  out.date = f.value("date", std::string());
  out.number = f.value("number", std::string());
  out.snapshot = f.at("snapshot").dump();
  return out;
}

std::string permitSnapshot(const Document& document, bool withSheets) {
  json s;
  s["values"] = values(document);
  s["measure"] = 2;  // how the values were taken (lane codereview3); none: values(document, true)
  json objects = json::object(), openings = json::object();
  std::map<std::string, std::string> fittings;  // lane codereview3: what each opening is, besides its place and size
  for (const OpeningRow& o : openingSchedule(document).rows)
    fittings[o.host + "#" + std::to_string(o.index)] = o.fitting + "｜" + o.product + "｜" + o.fireSpec + "｜" + o.fireCertification;
  for (const Object& o : document.objects()) {
    const ObjectKind k = o.kind();
    if (k == ObjectKind::Guide || k == ObjectKind::Annotation || k == ObjectKind::Image || k == ObjectKind::Empty) continue;
    if (attr(o, "kind") == kFurnishing) continue;  // lane furniture1: not on the application's drawings
    json e{{"k", attr(o, "kind")}, {"n", shownName(o.name)}};
    const Bnd_Box b = document.worldBounds(o);
    if (!b.IsVoid()) {
      double x0, y0, z0, x1, y1, z1;
      b.Get(x0, y0, z0, x1, y1, z1);
      // Lane codereview3: its surface too: a hole in a floor, a roof turned within the same box.
      GProp_GProps surface;
      BRepGProp::SurfaceProperties(o.shape, surface);
      e["s"] = std::round(surface.Mass() / 1e4);  // to 1/100 m2
      e["b"] = {std::round(x0), std::round(y0), std::round(z0), std::round(x1), std::round(y1), std::round(z1)};
    }
    if (attr(o, "kind") == "wall") {
      e["t"] = attr(o, "wall_type");
      e["ext"] = Modeler::exteriorWallNormal(document, o).has_value();
      const json marks = json::parse(attr(o, "opening_marks").empty() ? std::string("{}") : attr(o, "opening_marks"), nullptr, false);
      if (const auto found = Modeler::openingsIn(document, o.id))
        for (const auto& p : *found) {
          const std::string key = p.id.empty() ? std::to_string(p.index) : p.id;
          std::string mark;
          if (marks.is_object() && marks.contains(key) && marks.at(key).is_object()) mark = marks.at(key).value("mark", std::string());
          openings[o.id + "/" + key] = {{"host", o.id}, {"hn", shownName(o.name)}, {"w", std::round(p.width)}, {"h", std::round(p.height)},
                                        {"off", std::round(p.offset)}, {"sill", std::round(p.sill)}, {"mark", mark},
                                        {"fit", fittings[o.id + "#" + std::to_string(p.index)] +
                                                     (p.shape().raked() ? "｜上の辺 " + p.shape().heightWords() : std::string())}};  // lane slopewin1
        }
    }
    objects[o.id] = std::move(e);
  }
  s["objects"] = std::move(objects);
  s["openings"] = std::move(openings);
  json sheets = json::array();
  DrawingSetSpec spec;
  spec.cache = sharedDrawingSetCache();  // lane perf6: with what the set just shown or checked has made
  if (withSheets)
    if (const auto set = drawingSet(document, spec))
      for (std::size_t i = 0; i < set->names.size() && i < set->numbers.size(); ++i) sheets.push_back({set->numbers[i], set->names[i]});
  s["sheets"] = std::move(sheets);
  return s.dump();
}

namespace {

// The frozen set's sheets whose names hold one of `words` (number and name), else the words themselves.
std::string drawingsOf(const json& sheets, std::initializer_list<const char*> words) {
  std::vector<std::string> found;
  for (const auto& s : sheets) {
    if (!s.is_array() || s.size() != 2) continue;
    const std::string name = s[1].get<std::string>();
    for (const char* w : words)
      if (name.find(w) != std::string::npos) {
        found.push_back(s[0].get<std::string>() + " " + name);
        break;
      }
  }
  std::string out;
  if (found.empty()) {
    for (const char* w : words) out += (out.empty() ? "" : "・") + std::string(w);
    return out + "（確認済の図書の番号を書き足す）";
  }
  for (std::size_t i = 0; i < found.size() && i < 4; ++i) out += (i ? "、" : "") + found[i];
  if (found.size() > 4) out += " ほか " + std::to_string(found.size() - 4) + " 枚";
  return out;
}

bool boxDiffers(const json& a, const json& b) {
  if (!a.is_array() || !b.is_array() || a.size() != 6 || b.size() != 6) return a != b;
  for (std::size_t i = 0; i < 6; ++i)
    if (std::abs(a[i].get<double>() - b[i].get<double>()) > 1.0) return true;
  return false;
}

std::string category(const std::string& kind) {
  if (kind == "device" || kind == "fixture" || kind == "pipe_run") return "equipment";
  if (kind == "roof" || kind == "roof_flashing" || isRoofPartKind(kind)) return "roof";
  if (kind == "stair") return "stair";
  if (kind == "ceiling") return "ceiling";
  if (kind == "room") return "room";
  return "other";
}

}  // namespace

std::vector<PermitChange> permitChanges(const Document& document) {
  std::vector<PermitChange> out;
  const json f = freezeJson(document);
  if (!f.is_object() || !f.contains("snapshot")) return out;
  const json then = f.at("snapshot");
  const json sheets = then.value("sheets", json::array());
  const std::string who = kWho;

  const json now = json::parse(permitSnapshot(document, false), nullptr, false);  // lane perf6: once for the openings and the objects

  // The building's values (規則第3条の2第1項 第二号〜第六号).
  {
    const json a = then.value("values", json::object()), b = values(document, !then.contains("measure"));
    const auto num = [](const json& j, const char* k) { return j.contains(k) && j.at(k).is_number() ? j.at(k).get<double>() : NAN; };
    struct Value {
      const char* key;
      const char* name;
      const char* unit;
      int places;
      double scale;
      const char* down;      // the 号 for a smaller value (nullptr: none)
      const char* downNote;  // its exceptions
      bool upMinor;          // a greater value is the 軽微 one (敷地面積, 第二号)
    };
    static const Value list[] = {
        {"height_mm", "建築物の高さ", "m", 3, 0.001, "第三号", "建築物の高さの最低限度が定められている区域内の建築物を除く。", false},
        {"storeys", "建築物の階数", "", 0, 1, "第四号", "", false},
        {"building_area_m2", "建築面積", "m²", 2, 1, "第五号",
         "日影規制の区域で外壁が隣地境界線等から後退しない場合・建築面積の最低限度の区域を除く。", false},
        {"total_floor_area_m2", "床面積の合計（延べ面積）", "m²", 2, 1, "第六号",
         "延べ面積が増加するもの（イ）・容積率の最低限度の区域（ロ）を除く。", false},
        {"site_area_m2", "敷地面積", "m²", 2, 1, "第二号", "変更前の敷地の一部が除かれる場合を除く。", true},
    };
    for (const Value& v : list) {
      const double x = num(a, v.key), y = num(b, v.key);
      if (!std::isnan(x) && std::isnan(y))  // lane codereview3: known then and not now is a change too
        out.push_back({std::string(v.name) + "の変更（今のモデルで出せない）", kPermitUndecided, "値が出せないので、どの号に当たるかを決められません",
                       drawingsOf(sheets, {"計画概要"}), std::string(v.name) + " " + fixed(x * v.scale, v.places) + v.unit + " → 未評価", who, {}});
      if (std::isnan(x) || std::isnan(y)) continue;
      const double tolerance = v.places == 0 ? 0.5 : std::pow(10.0, -v.places) * 0.5 / v.scale;
      if (std::abs(x - y) <= tolerance) continue;
      const bool up = y > x;
      PermitChange c;
      c.summary = std::string(v.name) + " " + fixed(x * v.scale, v.places) + v.unit + " → " + fixed(y * v.scale, v.places) + v.unit +
                  (std::string(v.key) == "height_mm" ? "（モデルの GL から最も高い所まで）" : "");
      c.item = std::string(v.name) + "の変更（" + (up ? "増加" : "減少") + "）";
      const bool minor = v.upMinor ? up : !up;
      if (minor) {
        c.verdict = kPermitMinor;
        c.article = v.down;
        c.note = std::string(v.downNote) + who;
      } else {
        c.verdict = kPermitPlanChange;
        c.article = std::string("第3条の2 のどの号にも当たらない（") + v.down + "は" + (v.upMinor ? "敷地面積が増加する" : "減少する") +
                    "場合だけ）";
        c.note = "法第6条第1項後段の計画の変更（確認の申請）が要る見込み。" + who;
      }
      const std::string key = v.key;
      c.drawings = key == "height_mm"   ? drawingsOf(sheets, {"立面図", "断面図", "計画概要"})
                   : key == "storeys"   ? drawingsOf(sheets, {"平面図", "立面図", "断面図", "計画概要"})
                   : key == "site_area_m2" ? drawingsOf(sheets, {"配置図", "敷地面積", "計画概要"})
                                           : drawingsOf(sheets, {"求積図", "面積の表", "計画概要"});
      out.push_back(std::move(c));
    }
  }

  // Openings (第十五号).
  {
    const json a = then.value("openings", json::object());
    const json b = now.value("openings", json::object());
    const auto label = [](const json& o) {
      const std::string mark = o.value("mark", std::string());
      // the person's mark, else its size (the marks the drawings give are made when they are drawn)
      return (mark.empty() ? "開口 " + mm(o.value("w", 0.0)) + "×" + mm(o.value("h", 0.0)) : mark) + "、" + o.value("hn", std::string());
    };
    const std::string exceptions = "令第117条で令第5章第2節の適用を受ける建築物の開口部（イ）・非常用の進入口（ロ）に係る変更は除く：当たらないか確かめる。";
    for (const auto& [key, o] : a.items()) {
      if (!b.contains(key)) {
        PermitChange c{"開口部を無くす変更（" + label(o) + "）", kPermitUndecided,
                       "第十五号は「開口部の位置及び大きさの変更」。無くす変更が当たるかは審査機関の判断",
                       drawingsOf(sheets, {"平面図", "立面図", "建具表"}),
                       "幅 " + mm(o.value("w", 0.0)) + "・高さ " + mm(o.value("h", 0.0)) + " mm の開口を無くした", who, {o.value("host", std::string())}};
        out.push_back(std::move(c));
        continue;
      }
      const json& n = b.at(key);
      std::vector<std::string> parts;
      for (const auto& [k, words] : std::initializer_list<std::pair<const char*, const char*>>{{"w", "幅"}, {"h", "高さ"}, {"off", "壁の端から"}, {"sill", "下端の高さ"}})
        if (std::abs(o.value(k, 0.0) - n.value(k, 0.0)) > 1.0) parts.push_back(std::string(words) + " " + mm(o.value(k, 0.0)) + " → " + mm(n.value(k, 0.0)) + " mm");
      if (o.contains("fit") && n.contains("fit") && o.at("fit") != n.at("fit"))  // lane codereview3
        out.push_back({"建具・防火の性能の変更（" + label(n) + "）", kPermitUndecided,
                       "第十五号は「開口部の位置及び大きさの変更」。建具・防火設備の変更が当たる号は審査機関の判断",
                       drawingsOf(sheets, {"平面図", "立面図", "建具表"}), "建具の種類・品番・防火の仕様のどれかを変えた", who, {n.value("host", std::string())}});
      if (parts.empty()) continue;
      std::string summary;
      for (const auto& p : parts) summary += (summary.empty() ? "" : "、") + p;
      out.push_back({"開口部の位置及び大きさの変更（" + label(n) + "）", kPermitMinor, "第十五号", drawingsOf(sheets, {"平面図", "立面図", "建具表"}),
                     summary, exceptions + who, {n.value("host", std::string())}});
    }
    for (const auto& [key, n] : b.items())
      if (!a.contains(key))
        out.push_back({"開口部を設ける変更（" + label(n) + "）", kPermitUndecided,
                       "第十五号は「開口部の位置及び大きさの変更」。新しく設ける変更が当たるかは審査機関の判断",
                       drawingsOf(sheets, {"平面図", "立面図", "建具表"}),
                       "幅 " + mm(n.value("w", 0.0)) + "・高さ " + mm(n.value("h", 0.0)) + " mm の開口を設けた", who, {n.value("host", std::string())}});
  }

  // The objects (walls 第十一号, equipment 第十六号, ceilings 第十二号; the rest 未判定).
  {
    const json a = then.value("objects", json::object());
    const json b = now.value("objects", json::object());
    struct Group {
      std::vector<ObjectId> ids;
      std::vector<std::string> names;
    };
    std::map<std::pair<std::string, std::string>, Group> groups;  // (category, what) -> objects
    const auto change = [&](const std::string& id, const json* before, const json* after) {
      const json& o = after ? *after : *before;
      const std::string kind = o.value("k", std::string());
      const std::string what = !before ? "added" : !after ? "removed" : "changed";
      if (kind == "wall") {
        // Lane codereview3: outer before or after; and a wall whose type does not say inner is not taken for a partition.
        const auto outer = [](const json* w) { return w && w->value("ext", false); };
        const auto partition = [](const json* w) {
          if (!w) return true;
          const auto preset = construction::wallType(w->value("t", std::string()));
          return preset && !preset->exterior;
        };
        const bool ext = outer(before) || outer(after);
        const bool unknown = !ext && !(partition(before) && partition(after));
        const bool typeChanged = before && after && before->value("t", std::string()) != after->value("t", std::string());
        const std::string name = o.value("n", std::string());
        if (ext) {
          out.push_back({"外壁の変更（" + name + "）", kPermitUndecided,
                         "外壁は構造耐力上主要な部分・防火上の部分になりうる。号に当たるかは審査機関の判断",
                         drawingsOf(sheets, {"平面図", "立面図", "断面図", "矩計図"}),
                         what == "added" ? "外壁を設けた" : what == "removed" ? "外壁を無くした" : (typeChanged ? "外壁の種類を変えた" : "外壁の位置・大きさを変えた"),
                         who, {id}});
        } else if (unknown) {
          out.push_back({"壁の変更（" + name + "）", kPermitUndecided,
                         "壁の種類が無いので、外壁か間仕切壁かを決められません（間仕切壁の位置の変更なら第十一号）。壁の種類を入れるか、図で確かめる",
                         drawingsOf(sheets, {"平面図", "立面図", "断面図"}),
                         what == "added" ? "壁を設けた" : what == "removed" ? "壁を無くした" : "壁の種類・位置・大きさを変えた", who, {id}});
        } else if (what == "changed") {
          out.push_back({std::string(typeChanged ? "間仕切壁の材料又は構造の変更" : "間仕切壁の位置の変更") + "（" + name + "）", kPermitMinor, "第十一号",
                         drawingsOf(sheets, {"平面図"}),
                         typeChanged ? before->value("t", std::string()) + " → " + after->value("t", std::string()) : "間仕切壁を動かした",
                         "主要構造部である物・防火上主要なものを除く（耐力壁なら構造耐力上主要な部分で第十一号ではない）：当たらないか確かめる。" +
                             std::string(typeChanged ? "第十三号の表の材料・構造を変える時は表の下欄の物に限る。" : "") + who,
                         {id}});
        } else {
          out.push_back({std::string(what == "added" ? "間仕切壁を設ける変更" : "間仕切壁を無くす変更") + "（" + name + "）", kPermitUndecided,
                         "第十一号は間仕切壁の「位置の変更」と材料・構造の変更。設ける・無くす変更が当たるかは審査機関の判断",
                         drawingsOf(sheets, {"平面図"}), what == "added" ? "間仕切壁を設けた" : "間仕切壁を無くした", who, {id}});
        }
        return;
      }
      const std::string cat = category(kind);
      if (cat == "room") return;  // a room's area is told by the 床面積 row
      Group& g = groups[{cat, what}];
      g.ids.push_back(id);
      g.names.push_back(o.value("n", std::string()));
    };
    for (const auto& [id, o] : a.items()) {
      if (!b.contains(id)) change(id, &o, nullptr);
      else if (boxDiffers(o.value("b", json()), b.at(id).value("b", json())) || o.value("t", std::string()) != b.at(id).value("t", std::string()))
        change(id, &o, &b.at(id));
      else if (o.contains("s") && b.at(id).contains("s") && std::abs(o.at("s").get<double>() - b.at(id).at("s").get<double>()) > 1.0 &&
               o.value("k", std::string()) != "wall")  // (a wall's openings are told by themselves)
        change(id, &o, &b.at(id));
    }
    for (const auto& [id, o] : b.items())
      if (!a.contains(id)) change(id, nullptr, &o);
    for (const auto& [key, g] : groups) {
      const auto& [cat, what] = key;
      std::string names;
      for (std::size_t i = 0; i < g.names.size() && i < 4; ++i) names += (i ? "・" : "") + g.names[i];
      if (g.names.size() > 4) names += " ほか " + std::to_string(g.names.size() - 4);
      const std::string verb = what == "added" ? "設けた" : what == "removed" ? "無くした" : "位置・大きさを変えた";
      PermitChange c;
      c.ids = g.ids;
      c.summary = names + "（" + std::to_string(g.ids.size()) + " 個）の" + verb;
      if (cat == "equipment") {
        c.item = "建築設備の材料、位置又は能力の変更";
        c.verdict = what == "changed" ? kPermitMinor : kPermitUndecided;
        c.article = what == "changed" ? "第十六号" : "第十六号は材料・位置・能力の変更。設ける・無くす変更が当たるかは審査機関の判断";
        c.note = "性能が低下する材料の変更・能力が減少する変更を除く：当たらないか確かめる。" + who;
        c.drawings = drawingsOf(sheets, {"設備", "平面図"});
      } else if (cat == "ceiling") {
        c.item = "天井の位置の変更";
        c.verdict = what == "changed" ? kPermitMinor : kPermitUndecided;
        c.article = what == "changed" ? "第十二号" : "第十二号は天井の材料・構造・位置の変更。設ける・無くす変更が当たるかは審査機関の判断";
        c.note = "特定天井とする変更を除く。" + who;
        c.drawings = drawingsOf(sheets, {"天井", "断面図", "矩計図"});
      } else if (cat == "roof") {
        c.item = "屋根の変更";
        c.verdict = kPermitUndecided;
        c.article = "屋根の形・高さの変更に当たる号は無い（屋根ふき材の材料・位置は第十一号）。審査機関の判断";
        c.note = who;
        c.drawings = drawingsOf(sheets, {"立面図", "断面図", "屋根伏図", "小屋伏図", "矩計図"});
      } else if (cat == "stair") {
        c.item = "階段の変更";
        c.verdict = kPermitUndecided;
        c.article = "階段の変更に当たる号ははっきりしない。審査機関の判断";
        c.note = who;
        c.drawings = drawingsOf(sheets, {"平面図", "断面図", "階段"});
      } else {
        c.item = "構造部材・その他の部分の変更";
        c.verdict = kPermitUndecided;
        c.article = "構造耐力上主要な部分の変更は第八号〜第十号の条件（構造計算・特定木造建築物ほか）による。審査機関の判断";
        c.note = who;
        c.drawings = drawingsOf(sheets, {"伏図", "軸組図", "構造", "平面図"});
      }
      out.push_back(std::move(c));
    }
  }
  return out;
}

draw::Table permitChangeTable(const Document& document) {
  draw::Table t{"軽微な変更説明書", {"変更の項目", "該当号", "変更された設計図書", "変更の概要", "備考"}, {}, {}};
  const PermitFreeze f = permitFreezeOf(document);
  if (!f.frozen) return t;
  int plan = 0, undecided = 0;
  for (const PermitChange& c : permitChanges(document)) {
    if (c.verdict == kPermitMinor) {
      // the row's 備考: the 号's own exceptions to confirm (who decides is said once, in the notes)
      std::string note = c.note;
      if (const auto at = note.find(kWho); at != std::string::npos) note.erase(at, std::string(kWho).size());
      t.rows.push_back({c.item, c.article, c.drawings, c.summary, note});
    }
    else if (c.verdict == kPermitPlanChange) ++plan;
    else ++undecided;
  }
  t.notes.push_back("確認済証：" + f.number + "（" + f.date + "）。この日に凍結した図書・モデルとの違い。");
  t.notes.push_back(std::string(kLead) + "建築基準法施行規則 第3条の2 第1項（e-Gov、令和8年11月24日施行の版）。");
  if (plan || undecided)
    t.notes.push_back("このほか、計画変更が要る見込み " + std::to_string(plan) + " 件・未判定 " + std::to_string(undecided) +
                      " 件はこの説明書に載せていない（変更の一覧で見る）。");
  t.notes.push_back("列は熊本県の軽微な変更説明書（参考様式）による。変更後の図書は、確認済の図書に変更部分を赤書き等で示す。");
  t.notes.push_back(kWho);
  return t;
}

}  // namespace sbr::doc
