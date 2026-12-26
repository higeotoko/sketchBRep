// docs/lanes/roofparts1.md: see RoofPartsApi.h.
#include "RoofPartsApi.h"

#include <cmath>
#include <stdexcept>

#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RoofParts.h"
#include "sbr/doc/RoofPartsJson.h"

namespace sbr::api::roofparts {
namespace {
using json = nlohmann::json;

double round1(double v) { return std::round(v * 10.0) / 10.0; }
json point(const gp_Pnt& p) { return json::array({round1(p.X()), round1(p.Y()), round1(p.Z())}); }

json row(const doc::Document& document, const doc::PlacedRoofPart& p) {
  json j = doc::roofPartJson(p.spec);  // (the keys add_roof_part takes)
  j.erase("way");
  j["at"] = {round1(p.spec.at[0]), round1(p.spec.at[1])};
  j["id"] = p.id;
  j["name"] = p.name;
  j["roof"] = p.roof;
  if (const doc::Object* roof = document.find(p.roof)) j["roof_name"] = roof->name;
  j["label"] = doc::roofPartWord(p.spec.kind);
  j["text"] = p.words();
  j["placed"] = p.lost.empty();
  if (!p.lost.empty()) j["problem"] = p.lost;
  if (p.lost.empty()) {
    if (p.length > 0) j["length_mm"] = round1(p.length);
    if (p.foot) j["foot"] = point(*p.foot), j["to_ground"] = p.ground;
    if (p.spec.kind == "snow_guard" && p.spec.shape == "clip") j["clips"] = p.count;
  }
  if (p.spec.kind == "skylight") {
    const bool asked = !p.spec.room.empty() && p.spec.daylightFactor && p.lost.empty();
    bool counted = false;  // lane fuzz2: by the function that counts (a room of that name that is not there counts nothing)
    if (asked)
      for (const doc::RoomInfo& r : doc::Modeler::roomsIn(document))
        for (const doc::PlacedRoofPart& one : doc::skylightsOf(document, r.id, r.name)) counted = counted || one.id == p.id;
    j["daylight"] = counted ? "室「" + (document.find(p.spec.room) ? document.find(p.spec.room)->name : p.spec.room) + "」の採光に、入れた採光補正係数で数える"
                  : asked   ? "採光に数えていない（室「" + p.spec.room + "」が無いか、同じ名前の室が 2 つ以上あります。室の id で入れます）"
                            : std::string("採光に数えていない（室 room と採光補正係数 daylight_factor の両方が要ります）");
  }
  return j;
}
std::string text(const json& a, const char* key) {
  if (!a.contains(key) || !a.at(key).is_string() || a.at(key).get<std::string>().empty()) throw std::runtime_error(std::string(key) + " が要ります");
  return a.at(key).get<std::string>();
}
json rows(const doc::Document& document, const std::vector<doc::ObjectId>& ids) {
  json out = json::array();
  for (const doc::ObjectId& id : ids)
    if (const doc::Object* o = document.find(id))
      if (const auto p = doc::roofPartOf(document, *o)) out.push_back(row(document, *p));
  return out;
}
}  // namespace

json list(const doc::Document& document, const json& args) {
  const std::string only = args.value("roof", std::string());
  if (!only.empty() && !document.find(only)) throw std::runtime_error("屋根が見つかりません");
  json parts = json::array(), roofs = json::array();
  for (const doc::PlacedRoofPart& p : doc::roofParts(document, true))
    if (only.empty() || p.roof == only) parts.push_back(row(document, p));
  for (const doc::Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "roof" || (!only.empty() && o.id != only)) continue;
    json lines = json::array();
    for (const char* k : {"roof_gutter", "ridge_vent"})
      for (const doc::RoofPartLine& l : doc::roofPartLines(document, o.id, k))
        lines.push_back({{"line", l.line}, {"from", point(l.a)}, {"to", point(l.b)}, {"length_mm", round1(l.a.Distance(l.b))}});
    roofs.push_back({{"id", o.id}, {"name", o.name}, {"lines", std::move(lines)}});
  }
  return {{"parts", std::move(parts)}, {"roofs", std::move(roofs)}};
}

json add(doc::Modeler& m, const json& args) {
  json given = args;
  const std::string kind = text(args, "kind");
  if (kind == "gutter") throw std::runtime_error("種類は roof_gutter（軒樋）です");
  if (!doc::isRoofPartKind(kind))
    throw std::runtime_error("種類 kind は roof_gutter（軒樋）・downspout（竪樋）・snow_guard（雪止め）・skylight（トップライト）・ridge_vent（換気棟）です");
  for (const char* key : {"roof", "all", "from_drainage"}) given.erase(key);
  if (args.value("from_drainage", false)) {
    if (kind != "downspout") throw std::runtime_error("from_drainage は竪樋（downspout）だけです");
    for (const char* key : {"at", "mark", "note", "line"})
      if (given.contains(key)) throw std::runtime_error(std::string("from_drainage の時は ") + key + " を入れません（配置図の排水の竪樋から取ります）");
    const auto spec = doc::roofPartFrom(given, doc::roofPartDefaults(kind));
    if (!spec) throw std::runtime_error(spec.error());
    const auto made = m.roofDownspoutsFromDrainage(*spec);
    if (!made) throw std::runtime_error(made.error());
    return {{"parts", rows(m.document(), *made)}};
  }
  const auto spec = doc::roofPartFrom(given, doc::roofPartDefaults(kind));
  if (!spec) throw std::runtime_error(spec.error());
  const std::string roof = text(args, "roof");
  std::vector<doc::RoofPartSpec> specs;
  if (args.value("all", false)) {
    if (kind != "roof_gutter" && kind != "snow_guard") throw std::runtime_error("all は軒樋と雪止めだけです");
    if (given.contains("at")) throw std::runtime_error("all の時は at を入れません（屋根のすべての軒先に付けます）");
    specs = m.roofPartsAlongAll(roof, *spec);
    if (specs.empty()) throw std::runtime_error(std::string("この屋根に、") + doc::roofPartWord(kind) + "の無い軒先はありません");
  } else {
    if (!given.contains("at")) throw std::runtime_error("位置 at [x, y]（mm）が要ります（軒樋・雪止めは all: true で全部の軒先）");
    specs.push_back(*spec);
  }
  const auto made = m.addRoofParts(roof, specs);
  if (!made) throw std::runtime_error(made.error());
  return {{"parts", rows(m.document(), *made)}};
}

json change(doc::Modeler& m, const json& args) {
  const std::string id = text(args, "id");
  const doc::Object* o = m.document().find(id);
  const auto now = o ? doc::roofPartOf(m.document(), *o) : std::nullopt;
  if (!now) throw std::runtime_error("屋根の部品が見つかりません");
  json given = args;
  given.erase("id");
  doc::RoofPartSpec base = now->spec;
  if (given.contains("at") || given.contains("line")) base.line.clear(), base.way = {0, 0};  // looked for again from there
  const auto spec = doc::roofPartFrom(given, base);
  if (!spec) throw std::runtime_error(spec.error());
  if (const auto done = m.changeRoofPart(id, *spec); !done) throw std::runtime_error(done.message());
  return rows(m.document(), {id}).at(0);
}

json remove(doc::Modeler& m, const json& args) {
  std::vector<doc::ObjectId> ids;
  if (args.contains("ids")) {
    if (!args.at("ids").is_array()) throw std::runtime_error("ids は配列で入れます");
    for (const json& one : args.at("ids")) ids.push_back(one.get<std::string>());
  }
  if (args.contains("id")) ids.push_back(text(args, "id"));
  if (ids.empty()) throw std::runtime_error("消す部品の id が要ります");
  for (const doc::ObjectId& id : ids) {
    const doc::Object* o = m.document().find(id);
    if (!o || !doc::roofPartOf(m.document(), *o)) throw std::runtime_error("屋根の部品が見つかりません：" + id);
  }
  if (const auto done = m.remove(ids); !done) throw std::runtime_error(done.message());
  return {{"removed", ids}};
}
}  // namespace sbr::api::roofparts
