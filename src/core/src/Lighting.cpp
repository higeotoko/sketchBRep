// Lane light1 (docs/lanes/light1.md): the lights, switches, outlets and air conditioners (Lighting.h): the kinds, what is
// kept, and where the placing puts them. The room's usual set is LightingProposal.cpp, the drawing LightingDrawing.cpp.
#include "sbr/doc/Lighting.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

#include <gp_Trsf.hxx>
#include <gp_Vec.hxx>
#include <nlohmann/json.hpp>

#include "LightingWalls.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Fixtures.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/ExteriorDevices.h"  // lane exterior3
#include "sbr/doc/RegionalRules.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc {

const std::vector<LightDeviceKind>& lightDeviceKinds() {
  // The heights are common habits in houses, no rule's values (docs/lanes/light1.md §3 says where each was read).
  static const std::string habit = "目安：住宅でよくある高さ（法令・規格の値ではない）";
  static const std::string switchHabit = "目安：床から 1,100～1,200 が標準的という配線器具メーカー（パナソニック）の案内による。法令・規格の値ではない";
  static const std::string ceiling = "天井付け（室の天井高さ）";
  static const std::vector<LightDeviceKind> kinds = {
      {"ceiling_light", "シーリングライト", "ceiling", "light", 0, ceiling},
      {"downlight", "ダウンライト", "ceiling", "light", 0, ceiling},
      {"wall_light", "壁付け照明", "wall", "light", 2000, habit},
      {"switch", "スイッチ", "wall", "switch", 1100, switchHabit},
      {"switch_3way", "スイッチ（3路）", "wall", "switch", 1100, switchHabit},
      {"outlet", "コンセント", "wall", "outlet", 250, habit},
      {"data_outlet", "LAN（情報コンセント）", "wall", "outlet", 250, habit},
      {"tv_outlet", "テレビ端子", "wall", "outlet", 250, habit},
      {"ac_indoor", "エアコン（室内機）", "wall", "air", 2150, "目安：天井と室内機の間を空けた高さ（製品の据付説明書で決める）"},
      {"ac_outdoor", "エアコン（室外機）", "ground", "air", 0, "地面・床に置く"},
      // Lane refcompare5: after the others, whose order the legends keep.
      {"intercom_main", "インターホン（親機）", "wall", "signal", 1400, habit},
      {"intercom_door", "インターホン（玄関子機）", "wall", "signal", 1400, habit},
      {"heater_remote", "給湯器リモコン", "wall", "signal", 1200, habit},
      // Lane fitout1: after those, for the same reason.
      {"switch_dimmer", "スイッチ（調光）", "wall", "switch", 1100, switchHabit},
      {"switch_motion", "スイッチ（人感）", "wall", "switch", 1100, switchHabit},
      {"floor_outlet", "床のコンセント", "floor", "outlet", 0, "床の仕上げの面"},
      {"furniture_outlet", "家具内のコンセント", "wall", "outlet", 900, habit},
      {"phone_outlet", "電話", "wall", "outlet", 250, habit},
      {"security_camera", "防犯カメラ", "wall", "signal", 2500, habit},
      // Lane exterior3: last, for the same reason. Outside: the height is over the ground.
      {"gate_light", "門灯", "site", "light", 1800, habit},
      {"garden_light", "庭園灯", "site", "light", 0, "地面に置く"},
      {"site_outlet", "外のコンセント", "site", "outlet", 300, habit}};
  return kinds;
}

const LightDeviceKind* lightDeviceKind(const std::string& kind) {
  for (const LightDeviceKind& k : lightDeviceKinds())
    if (k.key == kind) return &k;
  return nullptr;
}

bool isLightDeviceKind(const std::string& kind) { return lightDeviceKind(kind) != nullptr; }

bool isPowerOutlet(const std::string& kind) { return kind == "outlet" || kind == "floor_outlet" || kind == "furniture_outlet" || kind == "site_outlet"; }

bool dedicatedOutletUse(const std::string& use) {
  for (const char* word : {"専用", "エアコン", "冷蔵庫", "洗濯", "調理", "食洗", "食器洗", "レンジ", "IH", "ＩＨ", "オーブン", "給湯", "暖房", "乾燥機"})
    if (use.find(word) != std::string::npos) return true;
  return false;
}

namespace {
std::string attrOf(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
std::string dirText(const gp_Dir& d) {
  char buf[64];
  std::snprintf(buf, sizeof buf, "%.6f %.6f", d.X(), d.Y());
  return buf;
}
std::vector<std::string> split(const std::string& text) {
  std::vector<std::string> out;
  std::size_t from = 0;
  while (from < text.size()) {
    const std::size_t to = std::min(text.find(',', from), text.size());
    if (to > from) out.push_back(text.substr(from, to - from));
    from = to + 1;
  }
  return out;
}
const Object* lightObject(const Document& document, const ObjectId& id) {
  const Object* o = document.find(id);
  return o && attrOf(*o, "kind") == "device" && isLightDeviceKind(attrOf(*o, "device")) &&
                 std::holds_alternative<TextNote>(o->recipe.base)
             ? o
             : nullptr;
}
bool countable(const std::string& kind) {
  const LightDeviceKind* k = lightDeviceKind(kind);
  return k && (k->group == "switch" || k->group == "outlet");
}

// What is wrong with the values given for a device of `kind`; empty: nothing.
std::string problemOf(const std::string& kind, const LightDeviceInput& in) {
  if (in.count && (*in.count < 1 || *in.count > 10)) return "数（口数・連数）は 1〜10 です";
  if (in.count && *in.count != 1 && !countable(kind)) return "照明・エアコン・インターホンなどは 1 つずつ置きます（数はスイッチ・コンセントの口数・連数）";
  if ((in.earth.value_or(false) || in.weatherproof.value_or(false)) && !isPowerOutlet(kind)) return "アース付き・防雨形はコンセントに入れます";
  if (in.front && std::hypot(in.front->X(), in.front->Y()) < 1e-6) return "向き（front）は水平の向きです";
  for (const auto* t : {&in.product, &in.note, &in.use})
    if (*t && ((*t)->size() > 300 || (*t)->find_first_of("\r\n") != std::string::npos)) return "品番・注記・用途は 1 行、100 字までです";
  if (in.circuit && (in.circuit->size() > 12 || in.circuit->find_first_of("\r\n") != std::string::npos)) return "回路の番号は短く書きます（例：1、A1）";
  if (in.circuit && !in.circuit->empty() && lightDeviceKind(kind) && lightDeviceKind(kind)->group != "light" && !isPowerOutlet(kind) && kind != "intercom_main")
    return "回路の番号は、照明・コンセント・インターホン親機に入れます（スイッチは照明の、エアコンはコンセントの回路）";
  return {};
}
}  // namespace

std::vector<LightDevice> lightDevicesIn(const Document& document) {
  Document::readsDevices();
  std::vector<LightDevice> out;
  std::set<ObjectId> switches;
  for (const Object& o : document.objects()) {
    if (attrOf(o, "kind") != "device") continue;
    const LightDeviceKind* kind = lightDeviceKind(attrOf(o, "device"));
    const auto* note = std::get_if<TextNote>(&o.recipe.base);
    if (!kind || !note) continue;
    LightDevice d;
    d.id = o.id;
    d.kind = kind->key;
    const gp_Trsf w = document.worldTransform(o);
    d.position = note->position.Transformed(w);
    double x = 0, y = 0;
    if (std::sscanf(attrOf(o, "device_front").c_str(), "%lf %lf", &x, &y) == 2 && std::hypot(x, y) > 1e-9) {
      const gp_Dir f = gp_Dir(x, y, 0).Transformed(w);
      if (std::hypot(f.X(), f.Y()) > 1e-9) d.front = gp_Dir(f.X(), f.Y(), 0);
    }
    d.count = std::clamp(std::atoi(attrOf(o, "device_count").c_str()), 1, 10);
    d.earth = attrOf(o, "device_earth") == "1";
    d.weatherproof = attrOf(o, "device_weatherproof") == "1";
    d.product = attrOf(o, "device_product");
    d.note = attrOf(o, "device_note");
    d.guide = attrOf(o, "device_guide") == "1";
    d.circuit = attrOf(o, "device_circuit");  // lane refcompare5
    d.use = attrOf(o, "device_use");
    d.proposed = attrOf(o, "device_proposed") == "1";
    d.switches = split(attrOf(o, "light_switches"));
    if (kind->group == "switch") switches.insert(o.id);
    out.push_back(std::move(d));
  }
  for (LightDevice& d : out)
    d.switches.erase(std::remove_if(d.switches.begin(), d.switches.end(), [&](const ObjectId& id) { return !switches.count(id); }),
                     d.switches.end());
  return out;
}

Status changeLightDevice(Modeler& modeler, const ObjectId& id, const LightDeviceInput& in) {
  const Object* o = lightObject(modeler.document(), id);
  if (!o) return Status::failure("照明・スイッチ・コンセント・エアコンではありません: " + id);
  if (const std::string problem = problemOf(attrOf(*o, "device"), in); !problem.empty()) return Status::failure(problem);
  std::map<std::string, std::string> set;
  if (in.count) set["device_count"] = *in.count > 1 ? std::to_string(*in.count) : "";
  if (in.earth) set["device_earth"] = *in.earth ? "1" : "";
  if (in.weatherproof) set["device_weatherproof"] = *in.weatherproof ? "1" : "";
  if (in.product) set["device_product"] = *in.product;
  if (in.circuit) set["device_circuit"] = *in.circuit;  // lane refcompare5
  if (in.use) set["device_use"] = *in.use;
  if (in.guide) set["device_guide"] = *in.guide ? "1" : "";
  if (in.proposed) set["device_proposed"] = *in.proposed ? "1" : "";
  if (in.front) set["device_front"] = dirText(in.front->Transformed(modeler.document().worldTransform(*o).Inverted()));
  modeler.history().beginGroup("Edit light device");
  Status ok = Status::success();
  if (in.position || in.note) {
    const auto* note = std::get_if<TextNote>(&o->recipe.base);
    const gp_Pnt at = in.position.value_or(note->position.Transformed(modeler.document().worldTransform(*o)));
    ok = modeler.setDevice(id, at, std::nullopt, in.note.value_or(attrOf(*o, "device_note")));
  }
  for (const auto& [key, value] : set)
    if (ok) ok = modeler.setAttribute({id}, key, value);
  if (!ok) {
    modeler.history().abortGroup();
    return ok;
  }
  modeler.history().endGroup();
  return Status::success();
}

Result<ObjectId> placeLightDevice(Modeler& modeler, const LightDeviceInput& in) {
  using R = Result<ObjectId>;
  if (!isLightDeviceKind(in.kind)) return R::failure("照明・スイッチ・コンセント・エアコンの種類ではありません: " + in.kind);
  if (!in.position) return R::failure("置く位置（position）がありません");
  if (const std::string problem = problemOf(in.kind, in); !problem.empty()) return R::failure(problem);
  modeler.history().beginGroup("Place light device");
  const auto made = modeler.placeDevice(in.kind, *in.position, std::nullopt, in.note.value_or(std::string()));
  if (!made) {
    modeler.history().abortGroup();
    return R::failure(made.error());
  }
  LightDeviceInput rest = in;
  rest.position.reset();
  rest.note.reset();
  if (const Status ok = changeLightDevice(modeler, made.value(), rest); !ok) {
    modeler.history().abortGroup();
    return R::failure(ok.message());
  }
  modeler.history().endGroup();
  return made.value();
}

Status setLightSwitches(Modeler& modeler, const std::vector<ObjectId>& lights, const std::vector<ObjectId>& switches) {
  if (lights.empty()) return Status::failure("照明がありません");
  const auto groupOf = [&](const ObjectId& id) {
    const Object* o = lightObject(modeler.document(), id);
    return o ? lightDeviceKind(attrOf(*o, "device"))->group : std::string();
  };
  for (const ObjectId& id : lights)
    if (groupOf(id) != "light") return Status::failure("照明ではありません: " + id);
  std::vector<ObjectId> kept;
  for (const ObjectId& id : switches) {
    if (groupOf(id) != "switch") return Status::failure("スイッチではありません: " + id);
    if (std::find(kept.begin(), kept.end(), id) == kept.end()) kept.push_back(id);
  }
  std::string text;
  for (const ObjectId& id : kept) text += (text.empty() ? "" : ",") + id;
  return modeler.setAttribute(lights, "light_switches", text);
}

std::map<ObjectId, std::string> lightCircuitLetters(const Document& document) {
  static const std::vector<std::string> iroha = {"イ", "ロ", "ハ", "ニ", "ホ", "ヘ", "ト", "チ", "リ", "ヌ", "ル", "ヲ", "ワ", "カ", "ヨ",
                                                 "タ", "レ", "ソ", "ツ", "ネ", "ナ", "ラ", "ム", "ウ", "ノ", "オ", "ク", "ヤ", "マ", "ケ",
                                                 "フ", "コ", "エ", "テ", "ア", "サ", "キ", "ユ", "メ", "ミ", "シ", "ヒ", "モ", "セ", "ス"};
  const LightModel model = lightModel(document);
  std::vector<LightDevice> lights;
  for (const LightDevice& d : lightDevicesIn(document))
    if (!d.switches.empty()) lights.push_back(d);
  // From the lowest storey up, as the plans are read: from the top left.
  std::stable_sort(lights.begin(), lights.end(), [&](const LightDevice& a, const LightDevice& b) {
    const int sa = model.storeyOf(a), sb = model.storeyOf(b);
    if (sa != sb) return sa < sb;
    if (std::abs(a.position.Y() - b.position.Y()) > 1.0) return a.position.Y() > b.position.Y();
    return a.position.X() < b.position.X();
  });
  std::map<ObjectId, std::string> out;
  std::map<std::set<ObjectId>, std::string> letters;
  for (const LightDevice& d : lights) {
    const std::set<ObjectId> by(d.switches.begin(), d.switches.end());
    auto it = letters.find(by);
    if (it == letters.end()) {
      const std::size_t n = letters.size();
      it = letters.emplace(by, iroha[n % iroha.size()] + (n < iroha.size() ? "" : std::to_string(n / iroha.size() + 1))).first;
      for (const ObjectId& s : by) out[s] += (out[s].empty() ? "" : "・") + it->second;
    }
    out[d.id] = it->second;
  }
  return out;
}

// ---- the rooms and walls

namespace lighting {

bool inside(const std::vector<gp_Pnt>& outline, double x, double y) {
  bool in = false;
  for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++) {
    const gp_Pnt& a = outline[i];
    const gp_Pnt& b = outline[j];
    if ((a.Y() > y) != (b.Y() > y) && x < (b.X() - a.X()) * (y - a.Y()) / (b.Y() - a.Y()) + a.X()) in = !in;
  }
  return in;
}

namespace {
double signedArea(const std::vector<gp_Pnt>& outline) {
  double a = 0;
  for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++)
    a += outline[j].X() * outline[i].Y() - outline[i].X() * outline[j].Y();
  return a / 2;
}
}  // namespace

std::vector<Wall> wallsOf(const std::vector<gp_Pnt>& outline) {
  std::vector<Wall> out;
  const bool ccw = outline.size() >= 3 && signedArea(outline) > 0;
  for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++) {
    const gp_Pnt &p = outline[j], &q = outline[i];
    const double ex = q.X() - p.X(), ey = q.Y() - p.Y(), length = std::hypot(ex, ey);
    if (length < 1.0) continue;
    Wall w;
    w.from = p;
    w.along = gp_Dir(ex, ey, 0);
    w.inward = ccw ? gp_Dir(-ey, ex, 0) : gp_Dir(ey, -ex, 0);
    w.length = length;
    out.push_back(w);
  }
  return out;
}

double Wall::at(const gp_Pnt& p) const { return (p.X() - from.X()) * along.X() + (p.Y() - from.Y()) * along.Y(); }
double Wall::off(const gp_Pnt& p) const { return (p.X() - from.X()) * inward.X() + (p.Y() - from.Y()) * inward.Y(); }
gp_Pnt Wall::point(double t, double z) const { return gp_Pnt(from.X() + along.X() * t, from.Y() + along.Y() * t, z); }

bool openingOn(const Wall& wall, const LightModel::Opening& o) {
  if (std::abs(o.normal.X() * wall.along.X() + o.normal.Y() * wall.along.Y()) > 0.1) return false;
  if (std::abs(wall.off(o.middle)) > o.depth / 2 + 120.0) return false;
  const double t = wall.at(o.middle);
  return t + o.width / 2 > 0 && t - o.width / 2 < wall.length;
}

std::vector<std::pair<double, double>> freeOn(const LightModel& model, const Wall& wall, double floorZ, double z, double half) {
  std::vector<std::pair<double, double>> taken;
  for (const LightModel::Opening& o : model.openings)
    if (o.bottom - 80.0 < z && z < o.top + 80.0 && openingOn(wall, o)) {
      const double t = wall.at(o.middle);
      taken.push_back({t - o.width / 2 - half - 40.0, t + o.width / 2 + half + 40.0});  // 40: the frame round it
    }
  for (const LightModel::Fixture& f : model.fixtures) {
    if (f.outline.empty() || f.kind == "unit_bath" || std::abs(f.outline.front().Z() - floorZ) > 700.0 || z > floorZ + f.height) continue;
    double t0 = 1e18, t1 = -1e18, nearest = 1e18, farthest = -1e18;
    for (const gp_Pnt& p : f.outline) {
      t0 = std::min(t0, wall.at(p)), t1 = std::max(t1, wall.at(p));
      nearest = std::min(nearest, wall.off(p)), farthest = std::max(farthest, wall.off(p));
    }
    if (nearest < 250.0 && farthest > 0) taken.push_back({t0 - half, t1 + half});
  }
  // Lane refcompare5: no wall there, the next room begins right on the line (an alcove, a room open to the hall).
  for (const LightRoom& r : model.rooms) {
    if (!r.inner || r.outline.size() < 3 || std::abs(r.floorZ - floorZ) > 700.0) continue;
    for (std::size_t i = 0, j = r.outline.size() - 1; i < r.outline.size(); j = i++) {
      const gp_Pnt &a = r.outline[j], &b = r.outline[i];
      if (std::abs(wall.off(a)) > 30.0 || std::abs(wall.off(b)) > 30.0) continue;
      const double t0 = std::max(0.0, std::min(wall.at(a), wall.at(b))), t1 = std::min(wall.length, std::max(wall.at(a), wall.at(b)));
      if (t1 - t0 < 1.0) continue;
      const gp_Pnt m = wall.point((t0 + t1) / 2, 0);
      if (inside(r.outline, m.X() - wall.inward.X() * 60.0, m.Y() - wall.inward.Y() * 60.0)) taken.push_back({t0 - half, t1 + half});
    }
  }
  for (const gp_Pnt& p : model.vents)
    if (std::abs(p.Z() - z) < 240.0 && std::abs(wall.off(p)) < 200.0) taken.push_back({wall.at(p) - half - 120.0, wall.at(p) + half + 120.0});
  std::sort(taken.begin(), taken.end());
  std::vector<std::pair<double, double>> out;
  double from = half + 30.0;
  const double end = wall.length - half - 30.0;
  for (const auto& [a, b] : taken) {
    if (a > from) out.push_back({from, std::min(a, end)});
    from = std::max(from, b);
  }
  if (from <= end) out.push_back({from, end});
  out.erase(std::remove_if(out.begin(), out.end(), [](const auto& r) { return r.second < r.first; }), out.end());
  return out;
}

std::optional<double> nearestFree(const std::vector<std::pair<double, double>>& free, double t) {
  std::optional<double> best;
  for (const auto& [a, b] : free) {
    const double c = std::clamp(t, a, b);
    if (!best || std::abs(c - t) < std::abs(*best - t)) best = c;
  }
  return best;
}

double halfWidth(const std::string& kind) { return kind == "ac_indoor" ? 420.0 : kind == "ac_outdoor" ? 400.0 : kind == "wall_light" ? 100.0 : 60.0; }

std::vector<OuterWall> outerWalls(const LightModel& model, int storey) {
  std::vector<OuterWall> out;
  for (const LightRoom& r : model.rooms) {
    if (r.storey != storey) continue;
    const auto faces = r.inner ? wallsOf(r.outline) : std::vector<Wall>();
    for (Wall w : wallsOf(r.centre)) {
      const gp_Pnt mid = w.point(w.length / 2, 0);
      const double px = mid.X() - w.inward.X() * 400.0, py = mid.Y() - w.inward.Y() * 400.0;
      if (std::any_of(model.rooms.begin(), model.rooms.end(),
                      [&](const LightRoom& q) { return q.storey == storey && inside(q.centre, px, py); }))
        continue;
      // Half the wall: from its centre to the room's face of it.
      double half = 75.0;
      for (const Wall& f : faces)
        if (f.inward.Dot(w.inward) > 0.99) {
          const double d = w.off(f.from);
          if (d > 10.0 && d < 250.0) half = std::min(half == 75.0 ? 250.0 : half, d);
        }
      OuterWall o;
      o.room = r.id;
      o.wall = w;
      o.wall.from = gp_Pnt(w.from.X() - w.inward.X() * half, w.from.Y() - w.inward.Y() * half, w.from.Z());
      o.wall.inward = w.inward.Reversed();  // the way out
      out.push_back(o);
    }
  }
  return out;
}

}  // namespace lighting

int LightModel::storeyAt(double z) const {
  int out = -1;
  for (std::size_t i = 0; i < storeys.size(); ++i)
    if (storeys[i].second <= z + 1.0) out = static_cast<int>(i);
  return out;
}

const LightRoom* LightModel::roomAt(const gp_Pnt& p) const {
  for (const LightRoom& r : rooms) {
    const double next = r.storey + 1 < static_cast<int>(storeys.size()) ? storeys[static_cast<std::size_t>(r.storey + 1)].second : 1e18;
    if (p.Z() >= std::min(r.floorZ, storeys.empty() || r.storey < 0 ? r.floorZ : storeys[static_cast<std::size_t>(r.storey)].second) - 50.0 &&
        p.Z() < next - 1.0 && lighting::inside(r.centre, p.X(), p.Y()))
      return &r;
  }
  return nullptr;
}

const LightRoom* LightModel::roomOf(const LightDevice& d) const {
  const LightDeviceKind* kind = lightDeviceKind(d.kind);
  if (!kind || kind->place == "ground" || kind->place == "site") return nullptr;
  gp_Pnt p = d.position;
  if (d.front) p.Translate(gp_Vec(*d.front) * 60.0);
  return roomAt(p);
}

double LightModel::heightOf(const LightDevice& d) const {
  const LightDeviceKind* kind = lightDeviceKind(d.kind);
  if (kind && kind->place == "ground") return 0;
  if (kind && kind->place == "site") return d.position.Z() - groundZ;  // lane exterior3
  if (const LightRoom* r = roomOf(d)) return d.position.Z() - r->floorZ;
  if (standFaceAt(stands, d.position, 100.0)) return d.position.Z() - groundZ;
  const int s = storeyOf(d);
  return d.position.Z() - (s < 0 ? 0.0 : storeys[static_cast<std::size_t>(s)].second);
}

int LightModel::storeyOf(const LightDevice& d) const {
  // The unit on a balcony stands a little under its storey's floor.
  const LightDeviceKind* kind = lightDeviceKind(d.kind);
  if (kind && kind->place == "site") return storeys.empty() ? -1 : 0;  // lane exterior3
  return std::max(storeys.empty() ? -1 : 0, storeyAt(d.position.Z() + (kind && (kind->place == "ground" || kind->place == "floor") ? 300.0 : 0.0)));
}

LightModel lightModel(const Document& document) {
  LightModel m;
  for (const FloorLevel& l : document.settings().levels)
    if (isFloorLevelName(l.name)) m.storeys.push_back({l.name, l.elevation});
  if (m.storeys.empty())
    for (const FloorLevel& l : document.settings().levels)
      if (!isGroundLevelName(l.name)) m.storeys.push_back({l.name, l.elevation});
  std::sort(m.storeys.begin(), m.storeys.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
  for (auto& storey : m.storeys) storey.first = levelLabel(document, storey.first);  // as the sheets say it: 1FL
  if (m.storeys.empty()) m.storeys.push_back({"", 0.0});
  m.groundZ = m.storeys.front().second;
  for (const FloorLevel& l : document.settings().levels)
    if (isGroundLevelName(l.name)) m.groundZ = l.elevation;

  std::map<ObjectId, RoomRow> rows;
  for (const RoomRow& r : roomSchedule(document).rows) rows[r.id] = r;
  for (const RoomInfo& r : Modeler::roomsIn(document)) {
    if (!r.closed || r.centre.size() < 3) continue;
    LightRoom room;
    room.id = r.id;
    room.name = r.name;
    room.storey = std::max(0, m.storeyAt(r.at.Z() + 50.0));
    room.level = m.storeys[static_cast<std::size_t>(room.storey)].first;
    room.floorZ = m.storeys[static_cast<std::size_t>(room.storey)].second;
    room.centre = r.centre;
    room.inner = r.innerKnown && r.inner.size() >= 3;
    room.outline = room.inner ? r.inner : r.centre;
    room.areaM2 = (room.inner ? r.innerArea : r.centreArea) / 1e6;
    double ceiling = 2400.0;
    if (const auto row = rows.find(r.id); row != rows.end()) {
      room.kind = row->second.kind;
      room.floorZ += row->second.floorOffset.value_or(0.0);
      if (row->second.ceilingHeight > 0) ceiling = row->second.ceilingHeight, room.ceilingGiven = true;
    }
    room.ceilingZ = room.floorZ + ceiling;
    m.rooms.push_back(std::move(room));
  }

  std::map<ObjectId, nlohmann::json> fittings;
  for (const OpeningRow& r : openingSchedule(document).rows) {
    if (std::abs(r.normal.Z()) > 0.1) continue;  // a hole in a floor or a roof
    LightModel::Opening o;
    o.normal = gp_Dir(r.normal.X(), r.normal.Y(), 0);
    o.width = r.width;
    o.depth = r.depth;
    o.bottom = r.bottom;
    o.top = r.bottom + r.height;
    o.middle = gp_Pnt(r.center.X() - o.normal.X() * r.depth / 2, r.center.Y() - o.normal.Y() * r.depth / 2, r.bottom);
    double floor = m.storeys.front().second;
    for (const auto& [name, z] : m.storeys)
      if (z <= r.bottom + 400.0) floor = z;
    o.door = r.bottom < floor + 100.0 && r.height > 1700.0;
    if (!fittings.count(r.host)) {
      const Object* host = document.find(r.host);
      fittings[r.host] = nlohmann::json::parse(host ? attrOf(*host, "opening_fittings") : std::string(), nullptr, false);
    }
    // The handle's side (OpeningSymbols.cpp: a hinge is seen from the side the door opens to, a slide from the cut side).
    if (const auto& all = fittings.at(r.host); all.is_object() && all.contains(r.openingId) && all.at(r.openingId).is_object()) {
      const auto& f = all.at(r.openingId);
      const std::string type = f.value("type", std::string());
      if (type == "swing_single" || type == "swing_unequal") {
        const bool hingeHigh = (f.value("hinge", std::string("left")) == "right") == (f.value("swing", std::string("in")) == "out");
        o.latch = hingeHigh ? -1 : 1;
      } else if (type == "sliding_single" || type == "sliding_pocket") {
        o.latch = f.value("slide", std::string("left")) == "right" ? -1 : 1;
      } else if (type == "folding") {
        o.latch = f.value("fold", std::string("left")) == "right" ? -1 : 1;
      }
    }
    m.openings.push_back(o);
  }
  for (const FixtureInfo& f : fixturesIn(document)) {
    if (!f.product) continue;
    // A kitchen's wall over the worktop is free (its hanging cupboards are not known here).
    m.fixtures.push_back({f.kind, f.outline(), f.kind == "kitchen" ? 900.0 : f.product->height > 0 ? f.product->height : 900.0});
  }
  m.stands = standFaces(document);
  for (const Modeler::DeviceInfo& d : Modeler::devicesIn(document))
    if (!isLightDeviceKind(d.kind)) m.vents.push_back(d.position);
  return m;
}

// ---- the fit

Result<LightFit> fitLightDevice(const LightModel& model, const std::string& kindKey, const gp_Pnt& pick, std::optional<double> given) {
  using R = Result<LightFit>;
  using namespace lighting;
  const LightDeviceKind* kind = lightDeviceKind(kindKey);
  if (!kind) return R::failure("照明・スイッチ・コンセント・エアコンの種類ではありません: " + kindKey);
  if (given && (*given < 0 || *given > 10000)) return R::failure("高さは床から 0〜10,000 mm です");
  const auto mm = [](double v) { return std::to_string(std::llround(v)); };
  const LightRoom* room = model.roomAt(gp_Pnt(pick.X(), pick.Y(), pick.Z() + 60.0));
  // Lane exterior3: a thing of the site; and one for a wall pointed at by a 門柱 or a 塀 (an intercom, an outlet) goes on it.
  if (kind->place == "site" && room) return R::failure(kind->label + "は室の外に置きます（" + room->name + " の中です）");
  if (kind->place == "site" || (!room && kind->place == "wall" && kind->group != "switch" && kind->group != "air" && standFaceAt(model.stands, pick, 600.0)))
    return fitSiteDevice(model.stands, model.groundZ, kindKey, pick, given);
  LightFit out;
  const double floorZ = room ? room->floorZ : pick.Z();
  if (kind->place == "ceiling") {
    const double z = given ? floorZ + *given : room ? room->ceilingZ : pick.Z() + 2400.0;
    out.position = gp_Pnt(pick.X(), pick.Y(), z);
    out.height = z - floorZ;
    if (room) out.room = room->id;
    out.said = !room ? "室の外（天井が分からないので 床＋" + mm(out.height) + "）"
                     : room->name + " の天井（床から " + mm(out.height) + (room->ceilingGiven || given ? "" : "。天井高さが未入力なので 2,400 とした") + "）";
    return out;
  }
  if (kind->place == "floor") {  // lane fitout1
    if (!room) return R::failure(std::string(kind->label) + "は室の中に置きます");
    out.position = gp_Pnt(pick.X(), pick.Y(), floorZ);
    out.room = room->id;
    out.said = room->name + " の床";
    return out;
  }
  const double half = halfWidth(kindKey);
  if (kind->place == "ground" && room) return R::failure("室外機は室の外に置きます（" + room->name + " の中です）");
  double h = given.value_or(kind->height);
  // An indoor unit under its room's ceiling: its middle 250 mm down at least.
  if (kindKey == "ac_indoor" && !given && room) h = std::min(h, room->ceilingZ - room->floorZ - 250.0);
  const double z = floorZ + h;

  struct Candidate {
    double distance = 0;
    gp_Pnt at;
    gp_Dir front{0, 1, 0};
    bool slid = false;
  };
  std::optional<Candidate> best;
  const auto look = [&](const Wall& wall, double floor) {
    const auto free = freeOn(model, wall, floor, z, half);
    const double t = std::clamp(wall.at(pick), 0.0, wall.length);
    const auto spot = nearestFree(free, t);
    if (!spot) return;
    // The wall nearest the click, and then the free place on it: a place far along costs more than another wall near by.
    const gp_Pnt foot = wall.point(t, 0), put = wall.point(*spot, z);
    const double away = std::hypot(pick.X() - foot.X(), pick.Y() - foot.Y()), slide = std::abs(*spot - t);
    const double d = away + slide * 1.5;
    if (!best || d < best->distance) best = Candidate{d, put, wall.inward, slide > 1.0 && t > half + 31.0 && t < wall.length - half - 31.0};
  };
  if (room) {
    for (const Wall& w : wallsOf(room->outline)) look(w, room->floorZ);
    if (!best) return R::failure(room->name + " に " + kind->label + " を置ける壁がありません（高さ " + mm(h) + " では建具・器具でふさがっています）");
    out.room = room->id;
    out.said = room->name + " の壁、床から " + mm(h);
  } else {
    const int storey = std::max(0, model.storeyAt(pick.Z() + 50.0));
    for (const OuterWall& w : outerWalls(model, storey)) look(w.wall, pick.Z());
    if (!best) return R::failure("近くに壁がありません（室を作ると、室の壁・外壁に付きます）");
    out.said = kind->place == "ground" ? std::string("外壁の外、地面の上") : "外壁の外側、床から " + mm(h);
  }
  if (best->slid) out.said += "（建具・器具をよけた所）";
  out.position = best->at;
  out.front = best->front;
  out.height = h;
  if (kind->place == "ground") {
    // Off the wall: 100 mm behind it and half its own depth (300 mm); the lowest storey's on the ground.
    const bool lowest = std::max(0, model.storeyAt(pick.Z() + 50.0)) == 0;
    out.position = gp_Pnt(best->at.X() + best->front.X() * 250.0, best->at.Y() + best->front.Y() * 250.0, lowest ? std::min(model.groundZ, pick.Z()) : pick.Z());
    out.height = 0;
    if (!lowest) out.said = "外壁の外、この階の床の高さ（ベランダなど）";
  }
  return out;
}

Result<std::vector<LightFit>> fitLightRow(const LightModel& model, const std::string& kind, const gp_Pnt& from, const gp_Pnt& to,
                                          int count, std::optional<double> height) {
  using R = Result<std::vector<LightFit>>;
  if (count < 1 || count > 100) return R::failure("並べる数は 1〜100 です");
  std::vector<LightFit> out;
  for (int i = 0; i < count; ++i) {
    const double t = count == 1 ? 0.5 : static_cast<double>(i) / (count - 1);
    const gp_Pnt p(from.X() + (to.X() - from.X()) * t, from.Y() + (to.Y() - from.Y()) * t, from.Z());
    auto fit = fitLightDevice(model, kind, p, height);
    if (!fit) return R::failure(fit.error());
    if (std::none_of(out.begin(), out.end(), [&](const LightFit& f) { return f.position.Distance(fit->position) < 100.0; }))
      out.push_back(fit.value());
  }
  return out;
}

}  // namespace sbr::doc
