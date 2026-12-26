// Lane sitefix1b (docs/lanes/sitefix1b.md): what does not fit, put right on the spot. See SiteFitFix.h.
#include "sbr/SiteFitFix.h"

#include <algorithm>
#include <cmath>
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
std::optional<json> remadeFrame(const Document& document, const ObjectId& frame, std::string& why) {
  json commands = json::array({command("generate_frame", {{"replace", frame}, {"inputs", json::object()}, {"preview", false}})});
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

Ways hatchWays(const Document& document, const SiteFit& fit) {
  if (!fit.to) return {{}, "この室の近くに空いた所がありません"};
  return {{{"床下点検口（" + doc::gridPlace(document, fit.at) + "）を " + whole(fit.at.Distance(*fit.to)) + " mm ずらす：" + placeWords(fit.at) + " → " + placeWords(*fit.to),
            json::array({command("change_device", {{"id", fit.ids.front()}, {"position", {fit.to->X(), fit.to->Y(), fit.to->Z()}}})})}}, {}};
}

// The hood to its wall. The cooker under it goes with it, unless that takes it off the kitchen it is in.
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
  if (fit.kind == "joint_under_post") return jointWays(document, fit);
  return {{}, "直し方が 1 つに決まらないので、案は出しません" + (fit.todo.empty() ? std::string() : "。" + fit.todo)};
}

void run(Modeler& m, const json& commands) {
  for (const json& c : commands) {
    const std::string name = c.at("command");
    const json& a = c.at("args");
    if (name == "generate_frame") {
      if (const auto r = m.generateFrame(a.dump()); !r) throw std::runtime_error(r.error());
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
}

// --- what is looked at before and after ---
struct State {
  std::map<std::string, std::pair<int, std::string>> told;  // by kind (the 人通口's three as one): how many, the first's words
  std::set<std::string> plan;                               // stage 3's rows that want attention
  bool structure = false;
  int fails = 0, guide = 0, stale = 0, beams = 0;
  std::string walls, nValues;
};
std::string groupOf(const std::string& kind) { return ofPassage(kind) ? "passage" : kind; }
State stateOf(const Document& d, bool structure) {
  State s;
  for (const SiteFit& f : doc::siteFits(d)) {
    auto& t = s.told[groupOf(f.kind)];
    t.first += f.kind == "joint_under_post" ? static_cast<int>(f.ids.size() / 2) : 1;  // (one for a kind of timber, with each pair in it)
    if (t.second.empty()) t.second = f.text;
  }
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
  return s;
}
// What is worse after; empty: nothing.
std::string worse(const State& a, const State& b) {
  for (const auto& [kind, now] : b.told) {
    const auto was = a.told.find(kind);
    if (now.first > (was == a.told.end() ? 0 : was->second.first)) return now.second;
  }
  for (const std::string& row : b.plan)
    if (!a.plan.count(row)) return "工程 3 の「" + row + "」が要確認になる";
  if (!b.structure) return {};
  if (b.fails > a.fails) return "構造の照合の不適合が " + std::to_string(a.fails) + " → " + std::to_string(b.fails) + " に増える";
  if (b.beams > a.beams) return "梁の計算で限度を超える所が " + std::to_string(a.beams) + " → " + std::to_string(b.beams) + " に増える";
  if (b.guide > a.guide) return "人通口が、審査マニュアル 図3-35 の例（柱から 300 mm 以内・柱の間隔 1.82 m 以下など。手引きで法令ではない）に合わなくなる";
  if (b.stale > a.stale) return "作り直しの要る基礎が増える";
  return {};
}
std::vector<std::string> changesOf(const State& a, const State& b) {
  std::vector<std::string> out;
  if (!b.structure) return out;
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
  std::optional<State> before;
  std::string first;  // why the first (nearest) way is no good
  for (const Way& way : ways.list) {
    const bool structure = std::any_of(way.commands.begin(), way.commands.end(), [](const json& c) { return c.at("command") != "change_device"; });
    if (!before) before = stateOf(m.document(), structure);
    Modeler scratch;
    scratch.copyFrom(m);
    std::string why;
    try {
      run(scratch, way.commands);
      const State after = stateOf(scratch.document(), structure);
      const auto left = after.told.find(groupOf(fit.kind));
      if (left != after.told.end() && left->second.first >= before->told.at(groupOf(fit.kind)).first) why = "試すと、同じ所が残りました：" + left->second.second;
      else if (const std::string w = worse(*before, after); !w.empty()) why = "直すと、ほかの所が悪くなります：" + w;
      else {
        out.ok = true, out.title = way.title, out.commands = way.commands, out.changes = changesOf(*before, after), out.why.clear();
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
