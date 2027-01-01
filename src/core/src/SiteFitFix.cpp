// Lane sitefix1b (docs/lanes/sitefix1b.md): what does not fit, put right on the spot. See SiteFitFix.h.
#include "sbr/SiteFitFix.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>

#include <Bnd_Box.hxx>

#include "sbr/ConstructionDiagnostics.h"
#include "sbr/ConstructionFoundation.h"
#include "sbr/ConstructionWall.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/Fixtures.h"
#include "sbr/doc/FoundationRebar.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SelectionTools.h"
#include "sbr/geom/Measure.h"

namespace sbr::construction {
namespace {
using json = nlohmann::json;
using doc::Document;
using doc::Modeler;
using doc::Object;
using doc::ObjectId;
using doc::SiteFit;

std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
std::string whole(double v) { return std::to_string(std::llround(v)); }
std::string placeWords(const gp_Pnt& p) { return "（" + whole(p.X()) + ", " + whole(p.Y()) + "）"; }
json command(const char* name, json args) { return {{"command", name}, {"args", std::move(args)}}; }
bool ofPassage(const std::string& kind) { return kind == "column_in_passage" || kind == "bolt_in_passage" || kind == "bolt_beside_passage"; }

// One way to put it right.
struct Way {
  std::string title;
  json commands = json::array();
};
struct Ways {
  std::vector<Way> list;  // the nearest first
  std::string why;        // none: why
};

// --- the 人通口 told: its foundation and its row there ---
struct PassageAt {
  const Object* root = nullptr;
  json manifest, row;
  bool added = false;
};
std::optional<PassageAt> passageAt(const Document& document, const gp_Pnt& at) {
  for (const Object& root : document.objects()) {
    const std::string stored = attr(root, "foundation_plan");
    if (stored.empty()) continue;
    const json manifest = json::parse(stored, nullptr, false);
    if (!manifest.is_object() || !manifest.contains("inputs")) continue;
    for (const json& p : doc::foundationPassageRows(manifest))
      if (p.is_object() && p.contains("along") && p.contains("at") && p.at("at").is_array() && p.at("at").size() == 2 &&
          std::abs(p.at("at")[0].get<double>() - at.X()) < 0.5 && std::abs(p.at("at")[1].get<double>() - at.Y()) < 0.5)
        return PassageAt{&root, manifest, p, p.value("auto", false)};
  }
  return std::nullopt;
}
// The generated frame a thing is in; empty: in none.
ObjectId frameOf(const Document& document, ObjectId id) {
  for (const Object* o = document.find(id); o; o = o->parent.empty() ? nullptr : document.find(o->parent))
    if (const auto* group = std::get_if<doc::GroupNode>(&o->recipe.base); group && !group->constructionFrame.empty()) return o->id;
  return {};
}
// The frame made again with its own inputs, and the foundations on it after it.
std::optional<json> remadeFrame(const Document& document, const ObjectId& frame, std::string& why, const json& inputs = json::object()) {
  json commands = json::array({command("generate_frame", {{"replace", frame}, {"inputs", inputs}, {"preview", false}})});
  for (const json& f : json::parse(foundationsOnFrame(document, frame))) {
    if (!f.value("regenerable", false)) {
      why = f.value("why", std::string("この架構の基礎は、画面で選び直して作り直します"));
      return std::nullopt;
    }
    commands.push_back(command("generate_foundation", {{"replace", f.at("foundation")}, {"inputs", json::object()}, {"preview", false}}));
  }
  return commands;
}

Ways passageWays(const Document& document, const SiteFit& fit) {
  Ways out;
  const auto p = passageAt(document, fit.at);
  if (!p) return {{}, "この人通口の基礎を読めません"};
  const std::string place = doc::gridPlace(document, fit.at);
  if (p->added) {  // the program's own: made again, it goes round them; with the sill's joint in its way, the frame first
    if (!p->row.contains("sill_joint"))
      out.list.push_back({"基礎を同じ入力で作り直し、人通口（" + place + "）を置き直す",
                          json::array({command("generate_foundation", {{"replace", p->root->id}, {"inputs", json::object()}, {"preview", false}})})});
    ObjectId frame = p->manifest.at("inputs").value("frame", std::string());
    if (!frame.empty() && document.find(frame)) {
      std::string why;
      if (auto commands = remadeFrame(document, frame, why))
        out.list.push_back({"架構と基礎を同じ入力で作り直し、土台の継手と人通口（" + place + "）を置き直す", std::move(*commands)});
      else if (out.list.empty())
        out.why = why;
    }
    if (out.list.empty() && out.why.empty()) out.why = "この人通口の架構を読めません。基礎の画面で直します";
    return out;
  }
  // Put by a person: along its stem to the nearest places clear of what stands there.
  const double x = p->row.at("at")[0], y = p->row.at("at")[1], ax = p->row.at("along")[0], ay = p->row.at("along")[1], w = p->row.value("width", 600.0);
  const double stem = p->manifest.at("inputs").value("stem_width", 150.0), top = p->manifest.value("top_z", 0.0);
  std::vector<std::pair<double, double>> kept;  // where its middle may not be, along the stem from where it is
  for (const Object& o : document.objects()) {
    const std::string kind = attr(o, "kind");
    const bool bolt = kind == "anchor_bolt";
    if ((!bolt && kind != "column" && kind != "through_column") || o.shape.IsNull()) continue;
    const Bnd_Box b = document.worldBounds(o);
    if (b.IsVoid()) continue;
    const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax();
    const double cx = (lo.X() + hi.X()) / 2 - x, cy = (lo.Y() + hi.Y()) / 2 - y, s = cx * ax + cy * ay, t = -cx * ay + cy * ax;
    if (std::abs(t) > stem / 2 || (bolt ? std::abs((lo.Z() + hi.Z()) / 2 - top) > 1000 : std::abs(lo.Z() - top) > 600)) continue;
    const double half = (bolt ? 0.0 : (std::abs(ax) * (hi.X() - lo.X()) + std::abs(ay) * (hi.Y() - lo.Y())) / 2) + doc::kPassageEdgeMm + w / 2;
    kept.push_back({s - half, s + half});
  }
  std::vector<double> places;
  for (const auto& k : kept)
    for (const double d : {std::floor(k.first), std::ceil(k.second)})
      if (std::abs(d) >= 1.0 && std::abs(d) <= 3000.0 && std::none_of(kept.begin(), kept.end(), [&](const auto& q) { return d > q.first + 1e-6 && d < q.second - 1e-6; }))
        places.push_back(d);
  std::sort(places.begin(), places.end(), [](double a, double b) { return std::abs(a) != std::abs(b) ? std::abs(a) < std::abs(b) : a < b; });
  places.erase(std::unique(places.begin(), places.end()), places.end());
  if (places.size() > 6) places.resize(6);
  for (const double d : places) {
    const gp_Pnt to(std::round((x + ax * d) * 10) / 10, std::round((y + ay * d) * 10) / 10, 0);
    json passages = p->manifest.at("inputs").value("passages", json::array());
    bool found = false;
    for (json& q : passages)
      if (!q.value("auto", false) && std::abs(q.at("at")[0].get<double>() - x) < 0.5 && std::abs(q.at("at")[1].get<double>() - y) < 0.5) q["at"] = {to.X(), to.Y()}, found = true;
    if (!found) break;
    out.list.push_back({"人通口（" + place + "）を立上りに沿って " + whole(std::abs(d)) + " mm ずらす：" + placeWords(fit.at) + " → " + placeWords(to),
                        json::array({command("generate_foundation", {{"replace", p->root->id}, {"inputs", {{"passages", passages}}}, {"preview", false}})})});
  }
  if (out.list.empty()) out.why = "この立上りには、柱とボルトを避けて同じ幅の人通口を置ける所がありません。幅を小さくするか、別の立上りに置きます";
  return out;
}

Ways jointWays(const Document& document, const SiteFit& fit) {
  const ObjectId frame = fit.ids.empty() ? ObjectId() : frameOf(document, fit.ids.front());
  if (frame.empty()) return {{}, "この横架材は、架構の作成で作った物ではありません。材の長さを手で直します"};
  Ways out;
  if (auto commands = remadeFrame(document, frame, out.why)) out.list.push_back({"架構を同じ入力で作り直し、継手を上の柱からよける", std::move(*commands)});
  return out;
}

Ways deviceWays(const Document& document, const SiteFit& fit, const std::string& name) {
  if (!fit.to) return {{}, "この近くに空いた所がありません"};
  return {{{name + "（" + doc::gridPlace(document, fit.at) + "）を " + whole(fit.at.Distance(*fit.to)) + " mm ずらす：" + placeWords(fit.at) + " → " + placeWords(*fit.to),
            json::array({command("change_device", {{"id", fit.ids.front()}, {"position", {fit.to->X(), fit.to->Y(), fit.to->Z()}}})})}}, {}};
}

// The hood to its wall. The cooker under it goes with it, unless that takes it off the kitchen it is in.
Ways hatchWays(const Document& document, const SiteFit& fit) {
  if (!fit.to) return {{}, "この室の近くに空いた所がありません"};
  return deviceWays(document, fit, "床下点検口");
}
Ways hoodWays(const Document& document, const SiteFit& fit) {
  if (!fit.to) return {{}, "壁の位置を読めません"};
  const gp_Vec by(fit.at, *fit.to);
  const auto level = [](const gp_Pnt& a, const gp_Pnt& b) { return std::hypot(a.X() - b.X(), a.Y() - b.Y()); };
  std::optional<Modeler::DeviceInfo> cooker;
  for (const auto& d : Modeler::devicesIn(document))
    if (d.kind == "cooking_appliance" && std::abs(d.position.Z() - fit.at.Z()) < 2500 && level(d.position, fit.at) < 600 &&
        (!cooker || level(d.position, fit.at) < level(cooker->position, fit.at)))
      cooker = d;
  if (!cooker) return {{}, "このフードの下にこんろがありません。ダクトを入れるか、こんろの上へ動かします"};
  const bool stays = level(cooker->position, *fit.to) <= 300.0;  // still over it
  if (!stays)
    for (const auto& f : doc::fixturesIn(document)) {
      if (f.kind != "kitchen") continue;
      const auto holds = [&](const gp_Pnt& p) {
        const auto o = f.outline();
        double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
        for (const gp_Pnt& c : o) x0 = std::min(x0, c.X()), x1 = std::max(x1, c.X()), y0 = std::min(y0, c.Y()), y1 = std::max(y1, c.Y());
        return !o.empty() && p.X() > x0 && p.X() < x1 && p.Y() > y0 && p.Y() < y1;
      };
      if (holds(cooker->position) && !holds(cooker->position.Translated(by)))
        return {{}, "壁へ寄せると、こんろがキッチンから外れます。ダクトの材料・径・通る所を入れるか、キッチンごと壁のそばへ動かします"};
    }
  Ways out;
  const gp_Vec side = gp_Vec(-by.Y(), by.X(), 0).Normalized();
  for (const double along : {0.0, 50.0, -50.0, 100.0, -100.0, 150.0, -150.0}) {  // past a stud
    const gp_Pnt to = fit.to->Translated(side * along);
    json commands = json::array({command("change_device", {{"id", fit.ids.front()}, {"position", {to.X(), to.Y(), to.Z()}}})});
    if (!stays) {
      const gp_Pnt c = cooker->position.Translated(by);
      commands.push_back(command("change_device", {{"id", cooker->id}, {"position", {c.X(), c.Y(), c.Z()}}}));
    }
    out.list.push_back({std::string("レンジフード") + (stays ? "" : "とこんろ") + "を " + whole(by.Magnitude()) + " mm 壁へ寄せる" +
                            (along == 0.0 ? "" : "（柱・間柱を避けて、フードを横へ " + whole(std::abs(along)) + " mm）") + "：" + placeWords(fit.at) + " → " + placeWords(to),
                        std::move(commands)});
  }
  return out;
}

Ways waysOf(const Document& document, const SiteFit& fit) {
  if (ofPassage(fit.kind)) return passageWays(document, fit);
  if (fit.kind == "hatch_over_framing") return hatchWays(document, fit);
  if (fit.kind == "hood_off_wall") return hoodWays(document, fit);
  if (fit.kind == "outdoor_unit_meets") return deviceWays(document, fit, "外の機器");  // lane worklist1
  if (fit.kind == "ceiling_light_framing") return deviceWays(document, fit, "ダウンライト");
  if (fit.kind == "joint_under_post") return jointWays(document, fit);
  if (fit.kind == "floor_edge_loose") {  // lane subfloor1
    const ObjectId frame = fit.ids.empty() ? ObjectId() : frameOf(document, fit.ids.front());
    if (frame.empty()) return {{}, "この床下地合板の架構を読めません。" + fit.todo};
    Ways out;
    if (auto commands = remadeFrame(document, frame, out.why, {{"edge_joists", "beside_wall"}})) out.list.push_back({"壁ぎわの根太を際根太にして、床下地合板の端の下へ寄せる（架構を作り直す）", std::move(*commands)});
    return out;
  }
  return {{}, "直し方が 1 つに決まらないので、案は出しません" + (fit.todo.empty() ? std::string() : "。" + fit.todo)};
}

// The commands put in; the defaults an older version's frame takes as it is made again (generate_frame's defaults_changed), by name.
std::vector<std::string> run(Modeler& m, const json& commands) {
  std::vector<std::string> defaults;
  for (const json& c : commands) {
    const std::string name = c.at("command");
    const json& a = c.at("args");
    if (name == "generate_frame") {
      const auto r = m.generateFrame(a.dump());
      if (!r) throw std::runtime_error(r.error());
      const json changed = json::parse(*r).value("defaults_changed", json::object());
      for (const json& d : changed.value("items", json::array())) defaults.push_back(d.value("name", std::string()));
    } else if (name == "generate_foundation") {
      if (const auto r = m.generateFoundation(a.dump()); !r) throw std::runtime_error(r.error());
    } else {
      const auto devices = Modeler::devicesIn(m.document());
      const auto it = std::find_if(devices.begin(), devices.end(), [&](const auto& d) { return d.id == a.at("id"); });
      if (it == devices.end()) throw std::runtime_error("機器がありません");
      const json& p = a.at("position");
      if (const auto r = m.setDevice(it->id, gp_Pnt(p[0].get<double>(), p[1].get<double>(), p[2].get<double>()), it->airflow, it->note); !r) throw std::runtime_error(r.message());
    }
  }
  return defaults;
}

// --- what is looked at before and after ---
// One place told: what is wrong there, and with which thing. A 上の柱の下に継手 row has each beam and post of a kind in it: a place for each.
struct Spot {
  std::string group;  // the 人通口's three kinds as one; a beam's joint by its beam's kind
  ObjectId thing;     // a device: found again wherever it is put
  gp_Pnt at;
  std::string words;
};
bool same(const Spot& a, const Spot& b) {
  return a.group == b.group && ((!a.thing.empty() && a.thing == b.thing) ||
                                (std::hypot(a.at.X() - b.at.X(), a.at.Y() - b.at.Y()) < 1.0 && std::abs(a.at.Z() - b.at.Z()) < 1000.0));
}
std::vector<Spot> spotsOf(const Document& d, const SiteFit& f) {
  if (f.kind == "joint_under_post") {  // the post stays where it is; the timbers under it are made again
    std::vector<Spot> out;
    for (std::size_t i = 0; i + 1 < f.ids.size(); i += 2) {
      const Object *beam = d.find(f.ids[i]), *post = d.find(f.ids[i + 1]);
      if (!beam || !post) continue;
      const Bnd_Box b = d.worldBounds(*post);
      if (b.IsVoid()) continue;
      const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax();
      out.push_back({f.kind + "/" + attr(*beam, "kind"), {}, gp_Pnt((lo.X() + hi.X()) / 2, (lo.Y() + hi.Y()) / 2, lo.Z()), f.text});
    }
    if (!out.empty()) return out;
  }
  const bool device = f.kind == "hatch_over_framing" || f.kind == "hood_off_wall" || f.kind == "outdoor_unit_meets" || f.kind == "ceiling_light_framing";
  return {{ofPassage(f.kind) ? "passage" : f.kind, device && !f.ids.empty() ? f.ids.front() : ObjectId(), f.at, f.text}};
}
using Box = std::array<long long, 7>;  // a part's corners (mm) and, of the concrete, its volume (litres)
struct Parts {
  std::string name;
  std::vector<Box> boxes;
};
// What a person gave that hangs on a part of the frame: by the part's key or its id.
struct Given {
  std::string name, part;
  std::optional<Box> at;  // where that part is; none: there is no such part
};
struct State {
  std::vector<Spot> told;
  std::set<std::string> plan;  // stage 3's rows that want attention
  bool structure = false;
  int fails = 0, guide = 0, stale = 0, beams = 0;
  std::string walls, nValues;
  std::map<std::string, Parts> parts;  // of the frames and the foundations, by kind
  std::vector<Given> given;
  std::map<std::string, std::pair<std::string, double>> levels;  // id: its name and its height
  std::map<ObjectId, json> inputs;                               // of each frame and foundation
  std::map<std::string, int> onStems;                            // the foundations' insulation and envelope inputs
  json passages = json::array();
  bool labelsByHand = false;
};
long long bucket(double v) { return static_cast<long long>(std::floor(v + 0.137)); }  // to 1 mm, its edge off the halves the sizes make
Box boxOf(const Document& d, const Object& o, bool concrete) {
  Box out{};
  const Bnd_Box b = d.worldBounds(o);
  if (!b.IsVoid()) {
    const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax();
    out = {bucket(lo.X()), bucket(lo.Y()), bucket(lo.Z()), bucket(hi.X()), bucket(hi.Y()), bucket(hi.Z()), 0};
  }
  if (concrete && !o.shape.IsNull()) out[6] = bucket(geom::volume(o.shape) / 1e6);
  return out;
}
std::string partName(const Document& d, const Object& o) {
  static const std::map<std::string, std::string> kNames = {
      {"foundation_stem", "基礎の立上り"}, {"foundation_footing", "基礎のフーチング"}, {"foundation_edge_footing", "基礎の外周の根入れ"},
      {"foundation_ground_beam", "地中梁"}, {"foundation_slab", "基礎の底盤"}, {"foundation_damp_proof", "防湿コンクリート"},
      {"foundation_earth_floor", "土間コンクリート"}, {"foundation_earth_fill", "土間の下の埋め戻し"}, {"foundation_pad", "束石"},
      {"foundation_pile", "杭"}, {"foundation_post_footing", "独立柱の基礎"}, {"foundation_terrace", "テラスの基礎"},
      {"brace_plate", "筋かいの金物"}, {"bracket", "持ち出し材"}, {"rafter_hanger", "垂木掛け"}, {"wall_panel", "面材"}, {"panel_blocking", "面材の受け材"}};
  const std::string kind = attr(o, "kind");
  if (const auto it = kNames.find(kind); it != kNames.end()) return it->second;
  std::string label;
  doc::similarKey(d, o, doc::SimilarBy::Kind, &label);
  return label.empty() || label == kind ? std::string("ほかの部材") : label;  // no kind's own name before a person
}
json settingOf(const std::string& text) {
  json j = json::parse(text, nullptr, false);
  return j.is_object() ? j : json::object();
}
std::vector<Given> givenOf(const Document& d, const std::map<std::string, Box>& where) {
  std::vector<Given> out;
  const auto put = [&](const char* name, const std::string& part) {
    const auto it = where.find(part);
    out.push_back({name, part, it == where.end() ? std::nullopt : std::optional<Box>(it->second)});
  };
  const auto& s = d.settings();
  for (const auto& [key, mark] : Modeler::columnJointsOf(d)) put("柱頭・柱脚の接合方法", key);
  for (const auto& [key, product] : Modeler::floorPostProductsOf(d).posts) put("鋼製束の製品", key);
  const json joints = settingOf(s.frameJoints), check = settingOf(s.memberCheck), kept = settingOf(s.savedSelections);
  const json members = joints.value("members", json::object()), forces = check.value("forces", json::object());
  for (const auto& [key, v] : members.items()) put("継手の形・緊結", key);
  if (const json all = settingOf(s.projectOutline); all.contains("wood_joints") && all.at("wood_joints").is_object()) {  // lane jointsize1
    const json places = all.at("wood_joints").value("places", json::object());
    for (const auto& [key, v] : places.items()) put("継手の寸法", key.substr(0, key.find("/joint/")));
  }
  const auto member = [&](const std::string& key) {  // member:<key or id>, with or without its @storey
    if (key.rfind("member:", 0) != 0) return;
    const std::string part = key.substr(7);
    put("部材の検定の入力", where.count(part) ? part : part.substr(0, part.rfind('@')));
  };
  for (const auto& [key, v] : forces.items()) member(key);
  for (const json& key : check.value("wet", json::array()))
    if (key.is_string()) member(key.get<std::string>());
  for (const json& one : kept.value("selections", json::array()))
    for (const json& id : one.value("ids", json::array()))
      if (id.is_string()) put("名前を付けた選択", id.get<std::string>());
  return out;
}
State stateOf(const Document& d, bool structure) {
  State s;
  for (const SiteFit& f : doc::siteFits(d))
    for (Spot& spot : spotsOf(d, f)) s.told.push_back(std::move(spot));
  for (const auto& row : doc::permitPlanChecks(d))
    if (row.attention) s.plan.insert(row.item);
  s.structure = structure;
  if (!structure) return s;
  if (const auto r = structuralDiagnostics(d, "{}")) {
    const json j = json::parse(*r);
    s.fails = j.value("verdict", json::object()).value("fail", 0);
    s.walls = j.value("wall_quantity", json::object()).value("rows", json::array()).dump();
  }
  if (const auto r = columnNValues(d)) {
    std::vector<std::string> rows;
    for (const json& c : json::parse(*r).value("columns", json::array()))
      rows.push_back(c.value("column", json()).dump() + c.value("N", json()).dump());
    std::sort(rows.begin(), rows.end());
    for (const auto& row : rows) s.nValues += row;
  }
  s.beams = json::parse(doc::allBeamChecks(d)).value("counts", json::object()).value("over", 0);
  s.guide = doc::passageGuideReport(d).ng;
  if (const auto r = checkFoundation(d, "{}"))
    for (const json& p : json::parse(*r).value("plans", json::array())) s.stale += p.value("status", std::string()) != "current";
  std::map<std::string, Box> where;  // by key and by id
  for (const Object& o : d.objects()) {
    if (const auto* group = std::get_if<doc::GroupNode>(&o.recipe.base); group && !group->constructionFrame.empty())
      s.inputs[o.id] = json::parse(group->constructionFrame).value("inputs", json::object());
    if (const std::string plan = attr(o, "foundation_plan"); !plan.empty()) {
      const json manifest = json::parse(plan, nullptr, false);
      if (manifest.is_object()) {
        s.inputs[o.id] = manifest.value("inputs", json::object());
        for (const json& p : doc::foundationPassageRows(manifest)) s.passages.push_back(p);
      }
    }
    const std::string kind = attr(o, "kind"), key = attr(o, "frame_key");
    const bool concrete = kind.rfind("foundation_", 0) == 0 && kind != "foundation_plan";
    if (concrete)
      for (const char* on : {"insulation", "insulation_exposure", "envelope"}) s.onStems[on] += o.attributes.count(on) ? 1 : 0;
    if (kind.empty() || (key.empty() && !concrete)) continue;
    const Box b = boxOf(d, o, concrete);
    Parts& p = s.parts[kind];
    if (p.name.empty()) p.name = partName(d, o);
    p.boxes.push_back(b);
    where[o.id] = b;
    if (!key.empty()) where[key] = b;
  }
  for (auto& [kind, p] : s.parts) std::sort(p.boxes.begin(), p.boxes.end());
  for (const auto& l : d.settings().levels) s.levels[l.id] = {l.name, l.elevation};
  s.given = givenOf(d, where);
  s.labelsByHand = !settingOf(d.settings().labelPlacements).empty();
  return s;
}
// What is worse after; empty: nothing.
std::string worse(const State& a, const State& b) {
  std::map<std::string, int> was, now;
  for (const Spot& s : a.told) ++was[s.group];
  for (const Spot& s : b.told)
    if (++now[s.group] > was[s.group]) return s.words;
  for (const std::string& row : b.plan)
    if (!a.plan.count(row)) return "工程 3 の「" + row + "」が要確認になる";
  if (!b.structure) return {};
  if (b.fails > a.fails) return "構造の照合の不適合が " + std::to_string(a.fails) + " → " + std::to_string(b.fails) + " に増える";
  if (b.beams > a.beams) return "梁の計算で限度を超える所が " + std::to_string(a.beams) + " → " + std::to_string(b.beams) + " に増える";
  if (b.guide > a.guide) return "人通口が、審査マニュアル 図3-35 の例（柱から 300 mm 以内・柱の間隔 1.82 m 以下など。手引きで法令ではない）に合わなくなる";
  if (b.stale > a.stale) return "作り直しの要る基礎が増える";
  return {};
}
// Whether everything in `given` is still so in `now` (more may have been written beside it).
bool keeps(const json& given, const json& now) {
  if (given.is_number() && now.is_number()) return std::abs(given.get<double>() - now.get<double>()) < 1e-6;
  if (given.is_object()) {
    if (!now.is_object()) return false;
    for (const auto& [key, v] : given.items())
      if (!now.contains(key) || !keeps(v, now.at(key))) return false;
    return true;
  }
  if (given.is_array()) {
    if (!now.is_array() || given.size() != now.size()) return false;
    for (std::size_t i = 0; i < given.size(); ++i)
      if (!keeps(given[i], now[i])) return false;
    return true;
  }
  return given == now;
}
// The 人通口 a person gave: where, how wide.
json givenPassages(const json& inputs) {
  json out = json::array();
  for (const json& p : inputs.value("passages", json::array()))
    if (p.is_object() && !p.value("auto", false)) out.push_back({{"at", p.value("at", json())}, {"width", p.value("width", 600.0)}});
  return out;
}
// What a person gave that would be gone after; empty: nothing. (By names, each with how many.)
std::string lost(const State& a, const State& b, const json& commands) {
  if (!b.structure) return {};
  std::map<std::string, int> gone;
  for (std::size_t i = 0; i < a.given.size(); ++i) {
    const auto now = std::find_if(b.given.begin(), b.given.end(), [&](const Given& g) { return g.name == a.given[i].name && g.part == a.given[i].part; });
    if (a.given[i].at && (now == b.given.end() || !now->at)) ++gone[a.given[i].name];
  }
  for (const auto& [on, n] : a.onStems)
    if (const auto now = b.onStems.find(on); (now == b.onStems.end() ? 0 : now->second) < n)
      ++gone[on == "insulation" ? "基礎の断熱" : on == "envelope" ? "基礎の外皮の入力" : "基礎の断熱の外気に接する部分"];
  std::string out;
  for (const auto& [name, n] : gone) out += (out.empty() ? "" : "、") + name + " " + std::to_string(n) + " 件";
  if (!out.empty()) return "人が入れた値が、付く相手を失って消えます（" + out + "）";
  int changed = 0;
  for (const auto& [id, inputs] : a.inputs) {
    const auto now = b.inputs.find(id);
    json asked = inputs;
    for (const json& c : commands)
      if (c.at("args").value("replace", std::string()) == id) asked.merge_patch(c.at("args").value("inputs", json::object()));
    if (now == b.inputs.end() || !keeps(givenPassages(asked), givenPassages(now->second))) {
      ++changed;
      continue;
    }
    for (const auto& [key, v] : asked.items())
      if (key != "levels" && key != "passages" && !(now->second.contains(key) && keeps(v, now->second.at(key)))) ++changed;
  }
  return changed ? "架構・基礎に入れた値が " + std::to_string(changed) + " 件変わります" : std::string();
}
// What else is another after, in a few words each: what a person gave first, then the parts, then the figures.
std::vector<std::string> changesOf(const State& a, const State& b, const std::vector<std::string>& defaults, const gp_Pnt* passage) {
  std::vector<std::string> out;
  if (!b.structure) return out;
  const auto joined = [](const std::vector<std::string>& list) {
    std::string s;
    for (const std::string& one : list) s += (s.empty() ? "" : "、") + one;
    return s;
  };
  std::map<std::string, int> on;
  for (const Given& g : a.given) {
    const auto now = std::find_if(b.given.begin(), b.given.end(), [&](const Given& h) { return h.name == g.name && h.part == g.part; });
    if (g.at && now != b.given.end() && now->at && *now->at != *g.at) ++on[g.name];
  }
  std::vector<std::string> list;
  for (const auto& [name, n] : on) list.push_back(name + " " + std::to_string(n) + " 件");
  if (!list.empty()) out.push_back("人が入れた値の付く材が動きます：" + joined(list));
  if (!defaults.empty()) out.push_back("前の版から変わった決め方になります：" + joined(defaults));
  list.clear();
  for (const auto& [id, l] : a.levels)
    if (const auto now = b.levels.find(id); now == b.levels.end()) list.push_back(l.first + " が無くなる");
    else if (std::abs(now->second.second - l.second) > 0.5) list.push_back(l.first + " " + whole(l.second) + " → " + whole(now->second.second));
  if (!list.empty()) out.push_back("レベルが変わります：" + joined(list));

  std::vector<std::string> counts, moves;
  const auto unit = [](const std::string& kind) {
    if (kind == "joint" || kind.rfind("foundation_", 0) == 0) return std::string(" か所");
    if (kind == "wall_panel" || kind == "floor_sheathing") return std::string(" 枚");
    return std::string(kind == "column_connection" || kind.find("plate") != std::string::npos ? " 個" : " 本");
  };
  // the 人通口, the chosen one left out: the title says where it goes
  const auto places = [](const json& rows) {
    std::vector<Box> all;
    for (const json& p : rows)
      if (p.is_object() && p.contains("at") && p.at("at").is_array() && p.at("at").size() == 2)
        all.push_back({bucket(p.at("at")[0].get<double>()), bucket(p.at("at")[1].get<double>()), bucket(p.value("width", 600.0)), 0, 0, 0, 0});
    std::sort(all.begin(), all.end());
    return all;
  };
  const auto differ = [](const std::vector<Box>& x, const std::vector<Box>& y) {
    std::vector<Box> d;
    std::set_difference(x.begin(), x.end(), y.begin(), y.end(), std::back_inserter(d));
    return d;
  };
  const std::vector<Box> was = places(a.passages), now = places(b.passages);
  std::vector<Box> off = differ(was, now);
  std::size_t to = differ(now, was).size();
  const bool holes = !off.empty() || to > 0;
  if (was.size() != now.size()) counts.push_back("人通口 " + std::to_string(was.size()) + " → " + std::to_string(now.size()) + " か所");
  if (passage && to > 0) {
    const auto mine = std::find_if(off.begin(), off.end(), [&](const Box& p) { return p[0] == bucket(passage->X()) && p[1] == bucket(passage->Y()); });
    if (mine != off.end()) off.erase(mine), --to;
  }
  if (const std::size_t n = std::min(off.size(), to); n > 0) moves.push_back("人通口 " + std::to_string(n) + " か所");
  std::set<std::string> kinds;
  for (const State* s : {&a, &b})
    for (const auto& [kind, p] : s->parts) kinds.insert(kind);
  for (const std::string& kind : kinds) {
    const auto x = a.parts.find(kind), y = b.parts.find(kind);
    static const std::vector<Box> kNone;
    const auto &p = x == a.parts.end() ? kNone : x->second.boxes, &q = y == b.parts.end() ? kNone : y->second.boxes;
    const std::string name = x == a.parts.end() ? y->second.name : x->second.name;
    if (p.size() != q.size()) counts.push_back(name + " " + std::to_string(p.size()) + " → " + std::to_string(q.size()) + unit(kind));
    const std::size_t n = std::min(differ(p, q).size(), differ(q, p).size());
    if (n == 0 || (holes && kind == "foundation_stem")) continue;  // (a hole moved is a stem of another shape: told as the hole)
    moves.push_back(name + " " + std::to_string(n) + unit(kind));
  }
  if (!counts.empty()) out.push_back("数が変わります：" + joined(counts));
  if (!moves.empty()) out.push_back("位置か大きさが変わります：" + joined(moves));
  if (b.labelsByHand && !(counts.empty() && moves.empty())) out.push_back("図面で手で動かした文字は、動いた材の分が元の並びに戻ることがあります");
  if (a.walls != b.walls) out.push_back("壁量の表の数字が変わります");
  if (a.nValues != b.nValues) out.push_back("柱の N 値が変わります");
  if (b.fails < a.fails) out.push_back("構造の照合の不適合が " + std::to_string(a.fails) + " → " + std::to_string(b.fails) + " に減ります");
  return out;
}

const SiteFit& find(const std::vector<SiteFit>& fits, const std::string& key) {
  const auto keys = doc::siteFitKeys(fits);
  const auto at = std::find(keys.begin(), keys.end(), key);
  if (at == keys.end()) throw std::runtime_error("その「納まらない所」は、いまのモデルにありません。一覧を読み直します（何も変えていません）");
  return fits[static_cast<std::size_t>(at - keys.begin())];
}
}  // namespace

SiteFitFix siteFitFix(Modeler& m, const std::string& key) {
  const auto fits = doc::siteFits(m.document());
  const SiteFit& fit = find(fits, key);
  SiteFitFix out;
  out.key = key;
  const Ways ways = waysOf(m.document(), fit);
  out.why = ways.why;
  const std::vector<Spot> chosen = spotsOf(m.document(), fit);
  std::optional<State> before;
  std::string first;  // why the first (nearest) way is no good
  for (const Way& way : ways.list) {
    const bool structure = std::any_of(way.commands.begin(), way.commands.end(), [](const json& c) { return c.at("command") != "change_device"; });
    if (!before) before = stateOf(m.document(), structure);
    Modeler scratch;
    scratch.copyFrom(m);
    std::string why;
    try {
      const std::vector<std::string> defaults = run(scratch, way.commands);
      const State after = stateOf(scratch.document(), structure);
      // The very ones chosen are to be gone, and none of their kind told at a new place (it moved into the next one): fewer of
      // the kind in the house does not say that.
      const Spot* left = nullptr;
      const Spot* moved = nullptr;
      for (const Spot& s : after.told) {
        const auto isThere = [&](const std::vector<Spot>& list) { return std::any_of(list.begin(), list.end(), [&](const Spot& t) { return same(s, t); }); };
        if (!left && isThere(chosen)) left = &s;
        if (!moved && s.group == chosen.front().group && !isThere(before->told)) moved = &s;
      }
      if (left) why = "試すと、同じ所が残りました：" + left->words;
      else if (moved) why = "試すと、動いた先でまた同じ事が起きました：" + moved->words;
      else if (const std::string w = worse(*before, after); !w.empty()) why = "直すと、ほかの所が悪くなります：" + w;
      else if (const std::string gone = lost(*before, after, way.commands); !gone.empty()) why = "作り直すと、" + gone + "。架構・基礎の画面で作り直してから、消えた値・変わった値を入れ直します";
      else {
        out.ok = true, out.title = way.title, out.commands = way.commands, out.changes = changesOf(*before, after, defaults, ofPassage(fit.kind) ? &fit.at : nullptr), out.why.clear();
        return out;
      }
    } catch (const std::exception& e) {
      why = std::string("試すと、作り直せませんでした：") + e.what();
      if (why.find("requires_decision") != std::string::npos) why = "手で直した所がある架構・基礎なので、作り直すと手の直しが消えます。架構・基礎の画面で確かめてから作り直します";
    }
    if (first.empty()) first = why;
  }
  if (!first.empty()) out.why = first;
  return out;
}

json siteFitFixes(Modeler& m, const json& a) {
  const auto fits = doc::siteFits(m.document());
  const auto keys = doc::siteFitKeys(fits);
  const std::string wanted = a.value("fit", std::string());
  if (!wanted.empty()) find(fits, wanted);
  json out = {{"revision", m.history().revision()}, {"fits", json::array()}};
  for (std::size_t i = 0; i < fits.size(); ++i) {
    const SiteFit& f = fits[i];
    if (!doc::siteFitListed(f) || (!wanted.empty() && keys[i] != wanted)) continue;
    json row = {{"fit", keys[i]}, {"kind", f.kind}, {"text", f.text}, {"todo", f.todo}, {"ids", f.ids}, {"at", {std::round(f.at.X()), std::round(f.at.Y()), std::round(f.at.Z())}}};
    const SiteFitFix x = siteFitFix(m, keys[i]);
    if (x.ok) row["proposal"] = {{"title", x.title}, {"changes", x.changes}, {"commands", x.commands}};
    else row["proposal"] = nullptr, row["why"] = x.why;
    out["fits"].push_back(std::move(row));
  }
  return out;
}

json applySiteFitFix(Modeler& m, const json& a) {
  if (!a.contains("fit") || !a.at("fit").is_string()) throw std::runtime_error("fit に、一覧で読んだ「納まらない所」の印を渡します");
  const SiteFitFix x = siteFitFix(m, a.at("fit").get<std::string>());
  if (!x.ok) throw std::runtime_error("この所の案はありません（何も変えていません）：" + x.why);
  const bool preview = a.value("preview", false);
  if (!preview) {
    const int outer = m.history().groupDepth();
    m.history().beginGroup("納まらない所を直す");
    try {
      run(m, x.commands);
    } catch (const std::exception& e) {
      m.history().abortTo(outer);
      throw std::runtime_error(std::string("直せませんでした（全部取り消しました）：") + e.what());
    }
    m.history().endGroup();
  }
  int left = 0;
  for (const SiteFit& f : doc::siteFits(m.document())) left += doc::siteFitListed(f);
  json out = {{"preview", preview}, {"fit", x.key}, {"title", x.title}, {"changes", x.changes}, {"commands", x.commands}, {"revision", m.history().revision()}};
  if (!preview) out["fits_left"] = left;
  return out;
}
}  // namespace sbr::construction
