// Lane partdetail2 (docs/lanes/partdetail2.md). See DetailInputs.h.
#include "sbr/doc/DetailInputs.h"

#include <algorithm>
#include <cmath>

#include <Bnd_Box.hxx>
#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"
#include "sbr/doc/EarthFloor.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/StandardSpecs.h"

namespace sbr::doc {
namespace {
using nlohmann::json;
constexpr const char* kDetail = "detail_inputs";
using Kind = DetailField::Kind;

std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
std::string figure(double v) {
  char text[32];
  std::snprintf(text, sizeof text, "%.10g", v);
  return text;
}
DetailField mm(const char* key, const char* label, double least, double most, const char* hint, const char* group) {
  return {key, label, Kind::Millimetres, least, most, hint, {}, group};
}
DetailField words(const char* key, const char* label, const char* hint, const char* group) { return {key, label, Kind::Words, 0, 0, hint, {}, group}; }
DetailField choice(const char* key, const char* label, std::vector<std::pair<std::string, std::string>> of, const char* hint, const char* group) {
  return {key, label, Kind::Choice, 0, 0, hint, std::move(of), group};
}

std::vector<DetailField> stairFields(const geom::StairSpec& s) {
  std::vector<DetailField> f;
  const char *board = "段の板", *side = "側板（ささら）", *ends = "上り始め・上りきり", *rail = "手すりの受け";
  const bool boards = s.style == "boards";
  if (!boards) f.push_back(mm("tread_thickness", "踏板の厚さ", 10, 100, "例：30", board));
  f.push_back(words("tread_material", "踏板の材", "例：タモ集成材", board));
  if (!boards) {
    f.push_back(choice("riser_board", "蹴込み板", {{"yes", "あり"}, {"no", "なし"}}, "段の前の立つ板", board));
    f.push_back(mm("riser_thickness", "蹴込み板の厚さ", 4, 60, "例：6", board));
  }
  if (!boards || s.riserBoards) {
    f.push_back(words("riser_material", "蹴込み板の材", "例：シナ合板", board));
    f.push_back(mm("riser_groove", "蹴込み板の溝の深さ", 1, 40, "踏板の裏に差し込む深さ", board));
  }
  if (s.stringer == "none" || s.stringer.empty()) {
    f.push_back(choice("stringer_form", "側板の形", {{"side", "側板（段をはさむ）"}, {"cut", "ささら桁（段を上に乗せる）"}}, "3D にも出すなら、階段の「側板（ささら桁）」で選びます", side));
    f.push_back(mm("stringer_thickness", "側板の厚さ", 12, 120, "例：36", side));
  }
  f.push_back(words("stringer_material", "側板の材", "例：スプルース集成材", side));
  f.push_back(mm("tread_housing", "踏板の差し込み", 1, 60, "側板に彫る溝の深さ", side));
  f.push_back(words("tread_fixing", "踏板の留め方", "例：くさび・接着剤", side));
  f.push_back(words("stringer_fixing", "側板の留め方", "例：間柱に木ねじ", side));
  f.push_back(words("foot_support", "上り始めの下の受け材", "例：大引 105 角を足す", ends));
  f.push_back(words("top_edge", "上りきりの框（段鼻）", "例：踏板と同じ材", ends));
  f.push_back(mm("handrail_diameter", "手すりの径", 20, 80, "丸い棒の太さ", rail));
  f.push_back(words("handrail_material", "手すりの材", "例：タモ集成材", rail));
  f.push_back(words("handrail_bracket", "手すりの受け", "例：鋼製ブラケット", rail));
  f.push_back(mm("bracket_pitch", "受けの間隔", 100, 2000, "受け金物の芯から芯", rail));
  f.push_back(words("handrail_backing", "受けの下地", "例：合板 12 を胴差の間に", rail));
  if (s.balusters != "none") {  // lane stairrail1
    const char* posts = "親柱・手すり子";
    f.push_back(words("newel_material", "親柱・手すり子の材", "例：タモ集成材", posts));
    f.push_back(words("newel_fixing", "親柱の留め方", "例：側板・段板に欠き込み、コーチボルト", posts));
    f.push_back(words("baluster_fixing", "手すり子の留め方", "例：上下とも丸ほぞに接着剤", posts));
  }
  return f;
}
std::vector<DetailField> entranceFields() {
  const char *step = "上がり框", *doma = "土間", *platform = "式台";
  return {words("step_material", "框の材", "例：ナラ集成材", step),
          words("step_finish", "框の仕上げ", "例：オイル塗り", step),
          words("step_fixing", "框の留め方", "例：床組の側から木ねじ・接着剤", step),
          words("step_panel", "框の下の板（幕板）", "例：同じ材。なければ「なし」", step),
          mm("doma_finish_thickness", "土間の仕上げの厚さ", 1, 100, "タイルなどの厚さ", doma),
          mm("doma_bed_thickness", "下地モルタルの厚さ", 1, 150, "コンクリートの上端から仕上げの裏まで", doma),
          {"doma_slope", "土間の勾配 1/", Kind::Ratio, 20, 1000, "例：100（外へ下がる）", {}, doma},
          words("doma_rebar", "土間の配筋", "例：D10 の間隔。構造の図と同じ物", doma),
          words("platform_support", "式台の受け", "式台そのものは「造作」の▼ › 式台で置きます", platform)};
}
std::vector<DetailField> deckFields(bool roof) {
  const char *floor = "床と勾配", *water = "防水の立上り・水切り", *cap = "手すり・笠木", *under = "下面";
  std::vector<DetailField> f;
  if (roof) f.push_back(words("waterproof", "床の防水", "例：FRP防水 2層", floor)), f.push_back(words("drain", "排水", "例：ドレン・オーバーフロー管", floor));
  f.push_back({"slope", "水勾配 1/", Kind::Ratio, 10, 500, "例：50", {}, floor});
  f.push_back(choice("slope_to", "水の流れる側", {{"out", "外（先）へ"}, {"in", "建物の側へ"}, {"side", "横へ"}}, "断面に矢印が出ます", floor));
  f.push_back(words("deck_board", "床の下地の板", "例：構造用合板 2 枚", floor));
  f.push_back(mm("deck_board_thickness", "下地の板の厚さ（計）", 5, 80, "例：24", floor));
  if (!roof) {
    f.push_back(words("deck_joist", "床の根太", "例：ベイマツ @303", floor));
    f.push_back(mm("deck_joist_width", "根太の幅", 20, 240, "", floor));
    f.push_back(mm("deck_joist_depth", "根太のせい", 20, 400, "", floor));
  }
  f.push_back(words("deck_finish", "防水の上の仕上げ", "例：樹脂デッキ。なければ「なし」", floor));
  f.push_back(mm("gutter_width", "溝の幅", 20, 500, "低い側の溝", floor));
  f.push_back(mm("gutter_depth", "溝の深さ", 5, 300, "", floor));
  f.push_back(mm("upstand_opening", "立上り：建具の下", 0, 1000, "防水の上端から", water));
  f.push_back(mm("upstand_wall", "立上り：壁・手すり壁", 0, 2000, "防水の上端から", water));
  f.push_back(words("sill_flashing", "掃出しの下の水切り", "例：サッシ付属・板金", water));
  f.push_back(words("edge_flashing", "床の先の水切り", "例：ガルバリウム鋼板", water));
  f.push_back(words("coping_material", "笠木", "例：アルミ既製品", cap));
  f.push_back(mm("coping_width", "笠木の幅", 40, 600, "", cap));
  f.push_back(mm("coping_height", "笠木の高さ", 5, 200, "", cap));
  f.push_back(words("parapet_frame", "手すり壁の下地", "例：柱 105 角と間柱", cap));
  f.push_back(words("rail_fixing", "手すりの取付け", "例：M12 ボルト 2 本で先の桁に", cap));
  if (!roof) f.push_back(words("soffit", "軒天", "例：けい酸カルシウム板", under)), f.push_back(mm("soffit_thickness", "軒天の厚さ", 3, 60, "", under));
  return f;
}
}  // namespace

bool isParapetOf(const Document& document, const Object& wall, const Object& slab) {
  if (attr(wall, "kind") != "wall" || !document.isVisible(wall.id) || wall.shape.IsNull() || slab.shape.IsNull()) return false;
  const Bnd_Box w = document.worldBounds(wall), s = document.worldBounds(slab);
  if (w.IsVoid() || s.IsVoid()) return false;
  double x0, y0, z0, x1, y1, z1, a0, b0, c0, a1, b1, c1;
  w.Get(x0, y0, z0, x1, y1, z1), s.Get(a0, b0, c0, a1, b1, c1);
  if (z1 < c1 + 100.0 || z1 > c1 + 1500.0 || z0 > c1 + 300.0 || z0 < c1 - 900.0) return false;
  if (x1 < a0 - 200.0 || x0 > a1 + 200.0 || y1 < b0 - 200.0 || y0 > b1 + 200.0) return false;
  // Along the floor's edge, not only touching it with its end (the parapet of the floor next to it).
  if (std::max(std::min(x1, a1 + 200.0) - std::max(x0, a0 - 200.0), std::min(y1, b1 + 200.0) - std::max(y0, b0 - 200.0)) < 600.0) return false;
  return std::max(x1 - x0, y1 - y0) > 600.0;
}

std::vector<ObjectId> roofDeckIds(const Document& document) {
  std::vector<ObjectId> out;
  double lowest = 1e300;
  for (const FloorLevel& l : document.settings().levels)
    if (isFloorLevelName(l.name)) lowest = std::min(lowest, l.elevation);
  if (lowest > 1e299) return out;
  for (const Object& slab : document.objects()) {
    if (attr(slab, "kind") != "slab" || !document.isVisible(slab.id) || slab.shape.IsNull()) continue;
    const Bnd_Box box = document.worldBounds(slab);
    if (box.IsVoid()) continue;
    double x0, y0, z0, x1, y1, z1;
    box.Get(x0, y0, z0, x1, y1, z1);
    if (z1 < lowest + 1500.0) continue;
    int parapets = 0;
    bool covered = false;
    const double cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
    for (const Object& o : document.objects()) {
      if (o.id == slab.id) continue;
      if (isParapetOf(document, o, slab)) ++parapets;
      const std::string kind = attr(o, "kind");
      if ((kind != "roof" && kind != "slab") || !document.isVisible(o.id) || o.shape.IsNull()) continue;
      const Bnd_Box b = document.worldBounds(o);
      if (b.IsVoid()) continue;
      double a0, b0, c0, a1, b1, c1;
      b.Get(a0, b0, c0, a1, b1, c1);
      covered = covered || (c1 > z1 + 500.0 && a0 < cx && a1 > cx && b0 < cy && b1 > cy);
    }
    if (parapets >= 2 && !covered) out.push_back(slab.id);
  }
  return out;
}

DetailPart detailPartOf(const Document& document, const Object& object) {
  const std::string kind = attr(object, "kind");
  if (kind == "stair") return stairInWorld(document, object) ? DetailPart::Stair : DetailPart::None;
  if (kind == "balcony") return DetailPart::Balcony;
  if (earthFloorOf(document, object)) return DetailPart::Entrance;
  if (kind == "slab") {
    const auto decks = roofDeckIds(document);
    if (std::find(decks.begin(), decks.end(), object.id) != decks.end()) return DetailPart::RoofDeck;
  }
  return DetailPart::None;
}
std::string detailPartLabel(DetailPart part) {
  switch (part) {
    case DetailPart::Stair: return "階段の納まり";
    case DetailPart::Entrance: return "上がり框・土間の納まり";
    case DetailPart::Balcony: return "バルコニーの納まり";
    case DetailPart::RoofDeck: return "屋上の床の納まり";
    case DetailPart::None: break;
  }
  return {};
}

std::string detailPartName(DetailPart part) {
  switch (part) {
    case DetailPart::Stair: return "stair";
    case DetailPart::Entrance: return "entrance";
    case DetailPart::Balcony: return "balcony";
    case DetailPart::RoofDeck: return "roof_deck";
    case DetailPart::None: break;
  }
  return {};
}
std::vector<DetailField> allDetailFields(DetailPart part) {
  switch (part) {
    case DetailPart::Stair: {  // one of neither boards nor side boards in the model: it is asked for all of them
      geom::StairSpec bare;
      bare.style.clear(), bare.stringer.clear(), bare.balusters.clear();
      return stairFields(bare);
    }
    case DetailPart::Entrance: return entranceFields();
    case DetailPart::Balcony: return deckFields(false);
    case DetailPart::RoofDeck: return deckFields(true);
    case DetailPart::None: break;
  }
  return {};
}

std::vector<DetailField> detailFields(const Document& document, const Object& object) {
  switch (detailPartOf(document, object)) {
    case DetailPart::Stair: return stairFields(*stairInWorld(document, object));
    case DetailPart::Entrance: return entranceFields();
    case DetailPart::Balcony: return deckFields(false);
    case DetailPart::RoofDeck: return deckFields(true);
    case DetailPart::None: break;
  }
  return {};
}

std::vector<std::pair<std::string, std::string>> detailModelValues(const Document& document, const Object& object) {
  std::vector<std::pair<std::string, std::string>> out;
  if (const auto s = attr(object, "kind") == "stair" ? stairInWorld(document, object) : std::nullopt) {
    if (s->style == "boards") {
      out.push_back({"踏板の厚さ", figure(s->thickness)});
      out.push_back({"蹴込み板", s->riserBoards ? "厚 " + figure(s->riserThickness) : "なし"});
    }
    if (s->stringer != "none" && !s->stringer.empty())
      out.push_back({s->stringerStyle == "cut" ? "ささら桁" : "側板", "厚 " + figure(s->stringerThickness)});
    if (s->balusters != "none") out.push_back({"親柱", figure(s->newelSize) + " 角"});
    if (s->nosing > 0) out.push_back({"段鼻の出", figure(s->nosing)});
  } else if (const auto e = earthFloorOf(document, object)) {
    out.push_back({"土間コンクリートの厚さ", figure(e->thickness)});
    out.push_back({"土間の高さ（FL から）", figure(e->floorOffset)});
  } else if (const json b = json::parse(attr(object, "balcony"), nullptr, false); b.is_object()) {
    out.push_back({"床の厚さ", figure(b.value("thickness", 0.0))});
    out.push_back({"出", figure(b.value("depth", 0.0))});
    if (b.value("rail", std::string()) != "none") out.push_back({"手すりの高さ", figure(b.value("rail_height", 0.0))});
  }
  return out;
}

std::optional<double> DetailValues::number(const std::string& key) const {
  const nlohmann::json all = nlohmann::json::parse(json, nullptr, false);
  if (!all.is_object() || !all.contains(key) || !all.at(key).is_number()) return std::nullopt;
  return all.at(key).get<double>();
}
std::string DetailValues::words(const std::string& key) const {
  const nlohmann::json all = nlohmann::json::parse(json, nullptr, false);
  return all.is_object() && all.contains(key) && all.at(key).is_string() ? all.at(key).get<std::string>() : std::string();
}
DetailValues detailValuesOf(const Object& object) {
  const std::string text = attr(object, kDetail);
  return text.empty() ? DetailValues{} : DetailValues{text};
}

Status setDetailInputs(Modeler& modeler, const ObjectId& id, const std::string& valuesJson) {
  const Object* o = modeler.document().find(id);
  if (!o) return Status::failure("Object not found");
  const auto fields = detailFields(modeler.document(), *o);
  if (fields.empty()) return Status::failure("納まりの寸法・材を入れられるのは、階段・土間のある室・バルコニー・屋上の床です：" + o->name);
  if (o->locked) return Status::failure("'" + o->name + "' is locked");
  const json given = json::parse(valuesJson, nullptr, false);
  if (!given.is_object() || given.empty()) return Status::failure("values に {項目: 値} を書きます（detail_inputs で項目を見ます）");
  json kept = json::parse(detailValuesOf(*o).json, nullptr, false);
  if (!kept.is_object()) kept = json::object();
  for (const auto& [key, value] : given.items()) {
    const auto f = std::find_if(fields.begin(), fields.end(), [&, k = key](const DetailField& x) { return x.key == k; });
    if (f == fields.end()) {
      std::string all;
      for (const DetailField& x : fields) all += (all.empty() ? "" : "、") + x.key;
      return Status::failure("この部位に無い項目です：" + key + "（使える項目：" + all + "）");
    }
    if (value.is_null() || (value.is_string() && value.get<std::string>().empty())) {
      kept.erase(key);
      continue;
    }
    if (f->kind == Kind::Millimetres || f->kind == Kind::Ratio) {
      if (!value.is_number() || !std::isfinite(value.get<double>()) || value.get<double>() < f->least || value.get<double>() > f->most)
        return Status::failure(f->label + "は " + figure(f->least) + "〜" + figure(f->most) + " の数です");
      kept[key] = value;
      continue;
    }
    if (!value.is_string()) return Status::failure(f->label + "は言葉で書きます");
    const std::string text = value.get<std::string>();
    if (f->kind == Kind::Choice) {
      if (std::none_of(f->choices.begin(), f->choices.end(), [&](const auto& c) { return c.first == text; })) {
        std::string all;
        for (const auto& c : f->choices) all += (all.empty() ? "" : " / ") + c.first + "（" + c.second + "）";
        return Status::failure(f->label + "は " + all + " のどれかです");
      }
    } else if (text.find_first_of("\r\n") != std::string::npos || text.size() > 180) {
      return Status::failure(f->label + "は 1 行、60 字までです");
    }
    kept[key] = text;
  }
  return modeler.setAttribute({id}, kDetail, kept.empty() ? std::string() : kept.dump());
}

std::string detailInputsJson(const Document& document, const ObjectId& id) {
  json parts = json::array();
  for (const Object& o : document.objects()) {
    if (!id.empty() && o.id != id) continue;
    const DetailPart part = detailPartOf(document, o);
    if (part == DetailPart::None) continue;
    const json values = json::parse(detailValuesOf(o).json, nullptr, false);
    json fields = json::array(), missing = json::array(), model = json::object();
    for (const DetailField& f : detailFields(document, o)) {
      const bool given = values.is_object() && values.contains(f.key);
      json row{{"key", f.key}, {"label", f.label}, {"group", f.group}, {"hint", f.hint}, {"given", given}, {"value", given ? values.at(f.key) : json()},
               {"kind", f.kind == Kind::Millimetres ? "mm" : f.kind == Kind::Ratio ? "ratio" : f.kind == Kind::Choice ? "choice" : "words"}};
      if (f.kind == Kind::Millimetres || f.kind == Kind::Ratio) row["least"] = f.least, row["most"] = f.most;
      if (!f.choices.empty()) {
        row["choices"] = json::object();
        for (const auto& [value, label] : f.choices) row["choices"][value] = label;
      }
      if (!given) {
        missing.push_back(f.label);
        json rows = json::array();
        for (const StandardChoice& c : standardChoices(document, "detail." + detailPartName(part) + "." + f.key + "#" + o.id)) {
          if (!c.problem.empty()) continue;
          rows.push_back({{"row", c.row.id}, {"value", c.row.value}, {"unit", c.row.unit}, {"source", c.row.origin()}, {"url", c.row.url}, {"standing", c.row.standing}});
          if (!c.row.confirm.empty()) rows.back()["confirm"] = c.row.confirm;
        }
        if (!rows.empty()) row["standards"] = std::move(rows);
      }
      fields.push_back(std::move(row));
    }
    for (const auto& [label, value] : detailModelValues(document, o)) model[label] = value;
    parts.push_back({{"id", o.id}, {"name", o.name}, {"part", detailPartName(part)}, {"label", detailPartLabel(part)}, {"fields", fields}, {"model", model}, {"missing", missing}});
  }
  return json{{"parts", parts}}.dump();
}
}  // namespace sbr::doc
