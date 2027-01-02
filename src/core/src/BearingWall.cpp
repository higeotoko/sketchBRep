#include "sbr/BearingWall.h"
#include "sbr/FrameLine.h"  // lane outerface1: by the line a timber belongs to

#include <algorithm>
#include <functional>
#include <tuple>
#include <chrono>
#include <cmath>
#include <deque>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <stdexcept>

#include <gp_Ax1.hxx>
#include <gp_Pnt.hxx>
#include <gp_Trsf.hxx>

#include "sbr/ConstructionDiagnostics.h"
#include "sbr/ConstructionFoundation.h"
#include "sbr/ConstructionFrame.h"
#include "sbr/ConstructionGuide.h"
#include "sbr/ConstructionWall.h"
#include "sbr/FrameBraces.h"
#include "sbr/PanelWalls.h"
#include "sbr/Probe.h"
#include "sbr/WallSupport.h"
#include "sbr/WallTypes.h"
#include "sbr/doc/WallLineCheck.h"
#include "sbr/doc/Modeler.h"

namespace sbr::embedded {
extern const char* const kTimber_bearing_walls[];
extern const unsigned kTimber_bearing_walls_parts;
}  // namespace sbr::embedded
namespace sbr::construction {

namespace {
using json = nlohmann::json;
using doc::Document;
using doc::Object;

// A refusal: what does not stand as a bearing wall, with the rule it breaks and how to put it right.
struct Refusal {
  std::string rule, reason, fix;
};
struct Refused : std::runtime_error {
  std::vector<Refusal> list;
  explicit Refused(std::vector<Refusal> l) : std::runtime_error("refused"), list(std::move(l)) {}
};
[[noreturn]] void refuse(const std::string& rule, const std::string& reason, const std::string& fix) {
  throw Refused({{rule, reason, fix}});
}
json refusalsJson(const std::vector<Refusal>& list) {
  json out = json::array();
  for (const auto& r : list) out.push_back({{"rule", r.rule}, {"reason", r.reason}, {"fix", r.fix}});
  return out;
}
std::string refusalText(const std::vector<Refusal>& list, const std::string& head = "耐力壁を入れられません（何も変えていません）。") {
  std::string text = head;
  for (const auto& r : list) text += "［" + r.rule + "］" + r.reason + " 直し方：" + r.fix + "　";
  return text;
}

std::string attr(const Object& o, const std::string& key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? "" : it->second;
}
std::string mm(double v) { return std::to_string(std::llround(v)); }

// The generated timber frame: its group, manifest, grid (sorted by offset, as the recipe indexes it) and levels.
struct Frame {
  // Lane houses6: its id, not the object: the frame made again on this very model puts another object there (it was read after that).
  doc::ObjectId id;
  json manifest, inputs;
  doc::GridSpec grid;
  gp_Trsf world, local;
  std::map<std::string, double> level;
  int storeys = 1;
  double base(int storey) const { return level.at(storey == 1 ? "sill_top" : "second_fl"); }
  double top(int storey) const {
    return storey == 1 && storeys == 2 ? level.at("second_fl") : level.at("eave_top");
  }
  gp_Pnt at(int i, int j, double z = 0) const {
    gp_Pnt p(grid.x.at(i).offset, grid.y.at(j).offset, 0);
    p.Transform(world);
    p.SetZ(z);
    return p;
  }
  std::string name(int i, int j) const { return grid.x.at(i).name + "/" + grid.y.at(j).name; }
  // The grid crossing within `tolerance` of a plan point.
  std::optional<std::pair<int, int>> index(const gp_Pnt& p, double tolerance = 60) const {
    gp_Pnt q(p.X(), p.Y(), world.TranslationPart().Z());
    q.Transform(local);
    std::optional<int> i, j;
    for (std::size_t k = 0; k < grid.x.size(); ++k)
      if (std::abs(grid.x[k].offset - q.X()) <= tolerance) i = static_cast<int>(k);
    for (std::size_t k = 0; k < grid.y.size(); ++k)
      if (std::abs(grid.y[k].offset - q.Y()) <= tolerance) j = static_cast<int>(k);
    if (!i || !j) return std::nullopt;
    return std::make_pair(*i, *j);
  }
  // "X6/Y1" by the frame's grid names.
  std::optional<std::pair<int, int>> named(const std::string& text) const {
    const auto slash = text.find('/');
    if (slash == std::string::npos) return std::nullopt;
    const std::string a = text.substr(0, slash), b = text.substr(slash + 1);
    std::optional<int> i, j;
    for (std::size_t k = 0; k < grid.x.size(); ++k)
      if (grid.x[k].name == a || grid.x[k].name == b) i = static_cast<int>(k);
    for (std::size_t k = 0; k < grid.y.size(); ++k)
      if (grid.y[k].name == a || grid.y[k].name == b) j = static_cast<int>(k);
    if (!i || !j) return std::nullopt;
    return std::make_pair(*i, *j);
  }
};

std::vector<const Object*> frameRoots(const Document& d) {
  std::vector<const Object*> out;
  for (const auto& o : d.objects())
    if (const auto* g = std::get_if<doc::GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) out.push_back(&o);
  return out;
}

Frame frameOf(const doc::Modeler& m, const std::string& wanted) {
  const Document& d = m.document();
  const auto roots = frameRoots(d);
  Frame f;
  const Object* root = nullptr;
  if (!wanted.empty()) {
    for (const auto* r : roots)
      if (r->id == wanted) root = r;
    if (!root) refuse("FRAME", "frame「" + wanted + "」は木造架構ではありません", "list_objects で架構のグループの id を選びます");
  } else if (roots.size() == 1) {
    root = roots.front();
  } else if (roots.empty()) {
    refuse("FRAME", "木造架構がありません（耐力壁は架構の筋かい・柱と一緒に入れます）",
           "壁を選んで属性パネルの「壁から架構を作る」か、ツール › 木造 › 木造架構を作成・作り直し... で架構を作ってから入れます（AI は generate_frame）");
  } else {
    refuse("FRAME", "木造架構が " + std::to_string(roots.size()) + " つあります", "frame に架構のグループの id を渡します");
  }
  f.id = root->id;
  f.manifest = json::parse(std::get<doc::GroupNode>(root->recipe.base).constructionFrame);
  f.inputs = f.manifest.value("inputs", json::object());
  const std::string gridId = f.manifest.value("grid", std::string());
  const auto* spec = m.gridSpec(gridId);
  const auto* gridObject = d.find(gridId);
  if (!spec || !gridObject) refuse("FRAME", "架構の通り芯が見つかりません", "ツール › 木造 › 木造架構を作成・作り直し... で架構を作り直します（AI は generate_frame）");
  f.grid = *spec;
  const auto order = [](auto& list) {
    std::sort(list.begin(), list.end(), [](const auto& a, const auto& b) { return a.offset < b.offset; });
  };
  order(f.grid.x);
  order(f.grid.y);
  f.world = d.worldTransform(*gridObject);
  f.local = f.world.Inverted();
  const json levelIds = f.manifest.value("levels", json::object());  // kept: items() of a temporary would dangle
  for (const auto& [key, id] : levelIds.items())
    for (const auto& l : d.settings().levels)
      if (id.is_string() && l.id == id.get<std::string>()) f.level[key] = l.elevation;
  for (const char* key : {"sill_top", "eave_top"})
    if (!f.level.count(key)) refuse("FRAME", "架構の高さ（" + std::string(key) + "）が見つかりません", "ツール › 木造 › 木造架構を作成・作り直し... で架構を作り直します（AI は generate_frame）");
  f.storeys = f.level.count("second_fl") ? 2 : 1;
  return f;
}

bool isColumn(const Object& o) {
  const std::string role = attr(o, "kind");
  return (role == "column" || role == "through_column") && attr(o, "material_class") == "timber" &&
         attr(o, "display_only") != "true" && !o.isContainer();
}
// A column standing through most of [z0, z1] at the plan point.
std::optional<std::string> columnAt(const Document& d, const gp_Pnt& p, double z0, double z1) {
  for (const auto& o : d.objects()) {
    if (!isColumn(o)) continue;
    const Bnd_Box b = construction::lineBounds(d, o);
    if (b.IsVoid()) continue;
    double x0, y0, bz0, x1, y1, bz1;
    b.Get(x0, y0, bz0, x1, y1, bz1);
    if (p.X() < x0 - 1 || p.X() > x1 + 1 || p.Y() < y0 - 1 || p.Y() > y1 + 1) continue;
    if (std::min(bz1, z1) - std::max(bz0, z0) < (z1 - z0) / 2) continue;
    return o.id;
  }
  return std::nullopt;
}

// The wall calculation saved, or nothing.
json savedWalls(const Document& d) {
  const std::string& text = d.settings().wallCalculation;
  if (text.empty()) return json();
  json in = json::parse(text, nullptr, false);
  return in.is_discarded() ? json() : in;
}
json tableOf(const json& in) {
  if (in.is_object() && in.contains("table_snapshot") && in.at("table_snapshot").is_object()) return in.at("table_snapshot");
  return json::parse(wallTables());
}

// A wall of the wall calculation in plan: its floor, direction, line and interval (world mm), when it has start/end.
struct WallSpan {
  std::string id, floor, direction;
  double line = 0, a = 0, b = 0;
  bool ok = false;
};
WallSpan spanOf(const doc::Modeler& m, const json& w) {
  WallSpan s;
  s.id = w.value("id", std::string());
  s.floor = w.value("floor", std::string());
  s.direction = w.value("direction", std::string());
  json a = w.value("start", json()), b = w.value("end", json());
  if (w.contains("grid") && w.at("grid").is_string()) {
    const auto* spec = m.gridSpec(w.at("grid").get<std::string>());
    const auto* object = m.document().find(w.at("grid").get<std::string>());
    const auto resolve = [&](const json& axes) -> json {
      if (!spec || !object || !axes.is_array() || axes.size() != 2) return json();
      const auto* x = spec->find(axes[0].get<std::string>());
      const auto* y = spec->find(axes[1].get<std::string>());
      if (!x || !y) return json();
      const auto p = gp_Pnt(x->offset, y->offset, 0).Transformed(m.document().worldTransform(*object));
      return json::array({p.X(), p.Y()});
    };
    a = resolve(w.value("start_axes", json()));
    b = resolve(w.value("end_axes", json()));
  }
  if (!a.is_array() || !b.is_array() || a.size() < 2 || b.size() < 2) return s;
  const bool x = s.direction == "X";
  s.line = a[x ? 1 : 0].get<double>();
  s.a = std::min(a[x ? 0 : 1].get<double>(), b[x ? 0 : 1].get<double>());
  s.b = std::max(a[x ? 0 : 1].get<double>(), b[x ? 0 : 1].get<double>());
  s.ok = true;
  return s;
}

// The fails of check_structure (check_frame's rows, the wall quantity, the supports), keyed so a regeneration's new
// object ids do not make them new: rule, reason, the targets by their frame keys, and where (10 mm).
std::map<std::string, json> failsNow(const Document& d) {
  std::map<std::string, json> out;
  const auto report = structuralDiagnostics(d, "{}");
  if (!report) return out;
  const json r = json::parse(*report);
  for (const auto& row : r.value("checks", json::array())) {
    if (row.value("status", std::string()) != "fail") continue;
    std::vector<std::string> targets;
    for (const auto& t : row.value("targets", json::array())) {
      if (!t.is_string()) continue;
      const Object* o = d.find(t.get<std::string>());
      const std::string key = o ? attr(*o, "frame_key") : std::string();
      targets.push_back(key.empty() ? t.get<std::string>() : key);
    }
    std::sort(targets.begin(), targets.end());
    std::string key = row.value("rule", std::string()) + "|" + row.value("reason_code", std::string()) + "|";
    for (const auto& t : targets) key += t + ",";
    key += "|";
    for (const auto& p : row.value("at", json::array()))
      if (p.is_array())
        for (const auto& v : p)
          if (v.is_number()) key += std::to_string(std::llround(v.get<double>() / 10)) + ",";
    out.emplace(key, row);
  }
  return out;
}

// Lane structfig1 (docs/lanes/structurecalc.md その 19): the fails of a model, and those of the frame made again alone on it, kept while the model is
// the same (the last few): proposals try one wall after another on copies of one model, and worked out the same two every time.
using Fails = std::map<std::string, json>;
class KeptFails {
 public:
  template <class Work>
  Fails of(std::uint64_t model, const std::string& what, const Work& work) {
    if (model == 0) return work();
    const auto key = std::make_pair(model, what);
    {
      const std::lock_guard<std::mutex> lock(mutex_);
      for (const auto& [k, fails] : kept_)
        if (k == key) return fails;
    }
    Fails fails = work();
    const std::lock_guard<std::mutex> lock(mutex_);
    kept_.emplace_front(key, fails);
    if (kept_.size() > 6) kept_.pop_back();
    return fails;
  }

 private:
  std::mutex mutex_;
  std::deque<std::pair<std::pair<std::uint64_t, std::string>, Fails>> kept_;
};
KeptFails& keptFails() {
  static KeptFails kept;
  return kept;
}
Fails failsOf(const Document& d) {
  return keptFails().of(d.contentStamp(), {}, [&] { return failsNow(d); });
}

// The parts a fail row is about, by name (two at most): 「A と B」, for the reason of a refusal (lane refbuild2: a clash was told
// without the parts it is between).
std::string partsOf(const Document& d, const json& row) {
  std::vector<std::string> names;
  for (const auto& t : row.value("targets", json::array()))
    if (const Object* o = t.is_string() ? d.find(t.get<std::string>()) : nullptr)
      if (std::find(names.begin(), names.end(), o->name) == names.end()) names.push_back(o->name);
  if (names.empty()) return {};
  std::string out = "（" + names[0];
  if (names.size() > 1) out += " と " + names[1];
  if (names.size() > 2) out += " ほか " + std::to_string(names.size() - 2) + " つ";
  return out + "）";
}

// Lane refbuild2: the refusals of the new fail rows, a row each, but the 面材 of two bearing walls meeting in an inside corner
// (入隅) are one, with what to do: since lane refbuild4 a sheet stops at the other on
// a 受け材 (ConstructionFrame panelCorner), so this is left for a cross, both walls' sheets running on through the column.
std::vector<Refusal> refusalsOf(const Document& after, const json& fresh) {
  std::vector<Refusal> out;
  std::set<std::string> corners;
  // Lane wallsfirst2: the clash check's summing-up row (3 KB, naming no part) says nothing the rows of the pairs do not.
  const auto pairRow = [](const json& row) {
    return row.value("rule", std::string()) == "COM-01" && row.value("reason_code", std::string()) == "solid_intersection" && row.value("targets", json::array()).size() == 2;
  };
  const bool pairs = std::any_of(fresh.begin(), fresh.end(), pairRow);
  for (const auto& row : fresh) {
    if (pairs && row.value("rule", std::string()) == "COM-01" && !pairRow(row)) continue;
    std::set<std::string> walls;
    bool panels = row.value("rule", std::string()) == "COM-01";
    for (const auto& t : row.value("targets", json::array())) {
      const Object* o = t.is_string() ? after.find(t.get<std::string>()) : nullptr;
      const auto kind = o ? o->attributes.find("kind") : std::map<std::string, std::string>::const_iterator();
      const bool part = o && kind != o->attributes.end() && (kind->second == "wall_panel" || kind->second == "panel_blocking") &&
                        o->attributes.count("bearing_wall");
      panels = panels && part;
      if (part) walls.insert(o->attributes.at("bearing_wall"));
    }
    if (panels && walls.size() == 2) {
      const std::string pair = *walls.begin() + " と " + *walls.rbegin();
      if (corners.insert(pair).second)
        out.push_back({"COM-01", "入れると新しく満たさない所が出ます：耐力壁 " + pair + " の面材どうしが、柱の所で交差して当たります" + partsOf(after, row),
                       "どちらかの壁の面材を反対の面に張るか、当たる柱の所で壁を分けて入れます（端が柱で止まる壁は、受け材で納めます）"});
      continue;
    }
    out.push_back({row.value("rule", std::string()), "入れると新しく満たさない所が出ます：" + row.value("message", std::string()) + partsOf(after, row),
                   row.value("fix", std::string()).empty() ? "区間・種類を変えます" : row.value("fix", std::string())});
  }
  return out;
}

// The interval asked for, in grid indices, with its storey.
struct Interval {
  int storey = 1;
  std::pair<int, int> from, to;
  bool alongX = true;
};

// The openings on walls along the interval's line in its storey that overlap it.
std::vector<std::string> openingsOver(const doc::Modeler& m, const Frame& f, const Interval& iv) {
  std::vector<std::string> found;
  const Document& d = m.document();
  const gp_Pnt a = f.at(iv.from.first, iv.from.second), b = f.at(iv.to.first, iv.to.second);
  const gp_Vec axis(a, b);
  const double length = axis.Magnitude();
  if (length < 1) return found;
  const gp_Dir dir(axis);
  const double z0 = f.base(iv.storey), z1 = f.top(iv.storey);
  for (const auto& o : d.objects()) {
    if (attr(o, "kind") != "wall") continue;
    const auto line = wallReferenceLine(o, d);
    if (!line || !line->Direction().IsParallel(dir, 1e-3)) continue;
    const gp_Vec off(a, line->Location());
    if (std::abs(off.X() * dir.Y() - off.Y() * dir.X()) > 60) continue;
    const auto openings = m.openings(o.id);
    if (!openings) continue;
    for (const auto& op : *openings) {
      if (op.center.Z() < z0 - 1 || op.center.Z() > z1 + 1) continue;
      const double c = gp_Vec(a, op.center).Dot(gp_Vec(dir));
      const double lo = c - op.along / 2, hi = c + op.along / 2;
      if (std::min(hi, length) - std::max(lo, 0.0) > 1)
        found.push_back("壁「" + o.name + "」の開口「" + (op.name.empty() ? std::to_string(op.index + 1) : op.name) + "」（幅 " +
                        mm(op.along) + " mm、" + f.name(iv.from.first, iv.from.second) + " から " + mm(std::max(lo, 0.0)) +
                        "〜" + mm(std::min(hi, length)) + " mm）");
    }
  }
  return found;
}

// The storey of a z (world mm) in the frame.
int storeyOfZ(const Frame& f, double z) { return f.storeys == 2 && z >= f.level.at("second_fl") - 400 ? 2 : 1; }

struct Resolved {
  Frame frame;
  Interval iv;
  const Object* wall = nullptr;
};

Resolved resolve(const doc::Modeler& m, const json& a) {
  const Document& d = m.document();
  Resolved r{frameOf(m, a.value("frame", std::string()))};
  const Frame& f = r.frame;
  std::optional<int> storey;
  if (a.contains("storey")) {
    if (!a.at("storey").is_number_integer() || a.at("storey") < 1 || a.at("storey") > f.storeys)
      refuse("INPUT", "storey は 1〜" + std::to_string(f.storeys) + " です", "階を 1 か 2 で渡します");
    storey = a.at("storey").get<int>();
  }
  if (a.contains("wall") && a.at("wall").is_string()) {
    r.wall = d.find(a.at("wall").get<std::string>());
    if (!r.wall || attr(*r.wall, "kind") != "wall")
      refuse("INPUT", "wall「" + a.at("wall").get<std::string>() + "」は壁ではありません", "list_objects で壁の id を選びます");
    const Bnd_Box b = construction::lineBounds(d, *r.wall);
    double x0, y0, z0, x1, y1, z1;
    b.Get(x0, y0, z0, x1, y1, z1);
    const int s = storeyOfZ(f, z0 + 1);
    if (storey && *storey != s)
      refuse("INPUT", "壁「" + r.wall->name + "」は " + std::to_string(s) + " 階の壁です（storey " + std::to_string(*storey) + " と合いません）",
             "storey を外すか、その階の壁を選びます");
    storey = s;
  }
  // The two ends: from / to (a grid crossing "X6/Y1", a column id or [x, y]) or columns [id, id].
  const auto endOf = [&](const json& v, std::optional<double>& z) -> std::pair<int, int> {
    if (v.is_string()) {
      const std::string text = v.get<std::string>();
      if (const auto* o = d.find(text)) {
        if (!isColumn(*o)) refuse("INPUT", "「" + o->name + "」は柱ではありません", "柱か通り芯の交点（\"X6/Y1\"）を渡します");
        const Bnd_Box b = construction::lineBounds(d, *o);
        double x0, y0, z0, x1, y1, z1;
        b.Get(x0, y0, z0, x1, y1, z1);
        z = (z0 + z1) / 2;
        const auto at = f.index(gp_Pnt((x0 + x1) / 2, (y0 + y1) / 2, 0));
        if (!at) refuse("INPUT", "柱「" + o->name + "」は架構の通り芯の交点にありません", "通り芯の交点の柱を選びます");
        return *at;
      }
      if (const auto at = f.named(text)) return *at;
      refuse("INPUT", "「" + text + "」は架構の通り芯の交点（\"X6/Y1\"）でも柱の id でもありません", "get_object で通り芯の名前を確かめます");
    }
    if (v.is_array() && v.size() >= 2 && v[0].is_number() && v[1].is_number()) {
      if (const auto at = f.index(gp_Pnt(v[0].get<double>(), v[1].get<double>(), 0))) return *at;
      refuse("INPUT", "点 [" + mm(v[0].get<double>()) + ", " + mm(v[1].get<double>()) + "] は架構の通り芯の交点にありません（60 mm 以内）",
             "通り芯の交点を渡します。壁の端に通り芯が無い時は、そこに補助の通り芯を足して（set_grid）、架構を作り直してから入れます");
    }
    refuse("INPUT", "区間の端は、通り芯の交点（\"X6/Y1\"）・柱の id・[x, y] です", "from と to、または columns [柱, 柱] を渡します");
  };
  std::optional<double> zA, zB;
  if (a.contains("columns")) {
    const auto& c = a.at("columns");
    if (!c.is_array() || c.size() != 2) refuse("INPUT", "columns は柱 2 本の id です", "columns: [柱の id, 柱の id]");
    r.iv.from = endOf(c[0], zA);
    r.iv.to = endOf(c[1], zB);
  } else if (a.contains("from") && a.contains("to")) {
    r.iv.from = endOf(a.at("from"), zA);
    r.iv.to = endOf(a.at("to"), zB);
  } else if (r.wall) {
    // the whole wall: its two ends on the grid
    const auto line = wallReferenceLine(*r.wall, d);
    const Bnd_Box b = construction::lineBounds(d, *r.wall);
    double x0, y0, z0, x1, y1, z1;
    b.Get(x0, y0, z0, x1, y1, z1);
    if (!line) refuse("INPUT", "壁「" + r.wall->name + "」の芯の線が読めません", "from と to で区間を渡します");
    const gp_Dir dir = line->Direction();
    const bool alongX = std::abs(dir.X()) > std::abs(dir.Y());
    const gp_Pnt p0 = alongX ? gp_Pnt(x0, line->Location().Y(), 0) : gp_Pnt(line->Location().X(), y0, 0);
    const gp_Pnt p1 = alongX ? gp_Pnt(x1, line->Location().Y(), 0) : gp_Pnt(line->Location().X(), y1, 0);
    // the wall's box reaches past its line's ends by half its thickness: the nearest crossings inside
    const auto near = [&](const gp_Pnt& p, int sign) -> std::pair<int, int> {
      // (or stops short of it at the face of the wall it meets): the nearest crossing either way, inward first
      for (double t = 0; t <= 300; t += 5)
        for (const double d : {sign * t, -sign * t}) {
          const gp_Pnt q = alongX ? gp_Pnt(p.X() + d, p.Y(), 0) : gp_Pnt(p.X(), p.Y() + d, 0);
          if (const auto at = f.index(q, 5)) return *at;
        }
      refuse("INPUT", "壁「" + r.wall->name + "」の端が架構の通り芯の交点にありません", "from と to で区間を渡します");
    };
    r.iv.from = near(p0, 1);
    r.iv.to = near(p1, -1);
  } else {
    refuse("INPUT", "区間がありません", "wall と from・to（通り芯の交点か柱）、または columns [柱, 柱] を渡します");
  }
  if (!storey && zA) storey = storeyOfZ(f, *zA);
  if (!storey) storey = 1;
  r.iv.storey = *storey;
  const auto& [i, j] = r.iv.from;
  const auto& [u, v] = r.iv.to;
  if ((i != u && j != v) || (i == u && j == v))
    refuse("G-0", "区間 " + f.name(i, j) + "〜" + f.name(u, v) + " は 1 本の通り芯の上にありません",
           "同じ通りの上の 2 つの交点（柱）を選びます");
  r.iv.alongX = j == v;
  if (r.wall) {
    // the interval lies on the wall drawn
    const auto line = wallReferenceLine(*r.wall, d);
    const gp_Pnt pa = f.at(i, j), pb = f.at(u, v);
    bool on = false;
    if (line) {
      const gp_Dir dir = line->Direction();
      const auto off = [&](const gp_Pnt& p) {
        const gp_Vec w(line->Location(), p);
        return std::abs(w.X() * dir.Y() - w.Y() * dir.X());
      };
      const Bnd_Box b = construction::lineBounds(d, *r.wall);
      double x0, y0, z0, x1, y1, z1;
      b.Get(x0, y0, z0, x1, y1, z1);
      // Lane shapes3 (B-2): a wall stops at the face of the one it meets, half that one's thickness short of the crossing (65 for an
      // inner wall of 130): with 60 allowed there the whole wall was refused, and layout_bearing_walls left it out without a word.
      const bool alongX = std::abs(dir.X()) > std::abs(dir.Y());
      const double ax = alongX ? 160 : 60, ay = alongX ? 60 : 160;
      const auto inside = [&](const gp_Pnt& p) { return p.X() > x0 - ax && p.X() < x1 + ax && p.Y() > y0 - ay && p.Y() < y1 + ay; };
      on = off(pa) < 60 && off(pb) < 60 && inside(pa) && inside(pb);
    }
    if (!on)
      refuse("INPUT", "区間 " + f.name(i, j) + "〜" + f.name(u, v) + " は壁「" + r.wall->name + "」の上にありません",
             "その壁の上の柱か交点を選ぶか、wall を外します");
  }
  return r;
}

const json& kindsData() {
  static const json data = [] {
    std::string text;
    for (unsigned k = 0; k < embedded::kTimber_bearing_walls_parts; ++k) text += embedded::kTimber_bearing_walls[k];
    return json::parse(text);
  }();
  return data;
}

// What the kind makes: the brace's section and pattern (none for a 面材 row).
struct KindPlan {
  std::string spec, spec2, braceSection, pattern;  // pattern "" for no brace
  json entry, entry2;
  // Lane facepanel (M-7): the 面材 row (kind or kind2) and its 別表第二 item, "" when none; the rows the model's table
  // snapshot lacks (taken from the current table, added to the snapshot with the wall).
  std::string panelSpec, panelItem;
  // Lane refbuild1: the 面材 row of the other face (別表第十一(一): 第二号〜第六号の壁どうし), "" when one face only.
  std::string panelSpec2, panelItem2;
  json added = json::object();
  // Lane wallrates3: a brace row the frame does not make (鉄筋の筋かい, 告示1100号 別表第一 (二)): the wall and its end
  // columns only, counted without comparing with the frame's braces (frame_member: false in bearing_walls.json).
  std::string unframedBrace;
};
KindPlan kindOf(const json& table, const json& a) {
  KindPlan k;
  if (!a.contains("kind") || !a.at("kind").is_string())
    refuse("INPUT", "kind（壁の倍率の表の行）がありません", "get_construction_guide の wall_tables か check_wall_quantity の table_snapshot の行（例 brace_45x90）を渡します");
  const auto& entries = table.at("entries");
  // Lane facepanel (M-7): a row the model's saved table lacks but the current table has (the 面材 rows (一)(二)(三)(五)
  // added 2026-12-15) is taken from the current table and added to the saved one with the wall (told).
  static const json current = json::parse(wallTables());
  const auto rowOf = [&](const std::string& id, json& out) {
    if (entries.contains(id)) {
      out = entries.at(id);
      return true;
    }
    if (current.at("entries").contains(id)) {
      out = current.at("entries").at(id);
      k.added[id] = out;
      return true;
    }
    return false;
  };
  k.spec = a.at("kind");
  if (!rowOf(k.spec, k.entry))
    refuse("KIND", "kind「" + k.spec + "」は壁量の表の行にありません", "表の行（例 brace_45x90・brace_cross_45x90・plywood_n50_150・plywood_cn50_75_9）から選びます");
  if (a.contains("kind2") && a.at("kind2").is_string()) {
    k.spec2 = a.at("kind2");
    if (!rowOf(k.spec2, k.entry2)) refuse("KIND", "kind2「" + k.spec2 + "」は壁量の表の行にありません", "表の行から選びます");
    // Lane refbuild1: 別表第十一(一) pairs two walls of 第二号〜第六号 too: the 面材 on both faces of the frame.
    const bool boards = pairedBoards(k.entry, k.spec, k.entry2, k.spec2);
    if (!boards && k.entry.value("brace", false) == k.entry2.value("brace", false))
      refuse("KIND", "併用は、筋かいの行 1 つと面材等の行 1 つか、面材の行 2 つ（両面に張る）です（告示1100号 第一第十三号・別表第十一(一)）",
             "kind と kind2 を、筋かいと面材等にするか、どちらも別表第二の面材の行（同じ行でよい）にします");
    for (const json* e : {&k.entry, &k.entry2})  // lane lawaudit1: 別表第十一 pairs 第七号の土塗壁 with no 筋かい
      if (e->value("notice_item", std::string()) == "7")
        refuse("KIND", "土塗壁（告示1100号 第一第七号）と筋かいの併用は、告示の併用の組にありません（第一第十三号・別表第十一）",
               "土塗壁は別表第一(一)の行 mud_wall（0.5）にするか、筋かいだけの行にします");
  }
  const std::string braceSpec = k.entry.value("brace", false) ? k.spec : (!k.spec2.empty() && k.entry2.value("brace", false) ? k.spec2 : "");
  // the 面材 row and its item of 告示1100号 別表第二 (the frame makes its sheets only for (一)〜(十四), lane wallrates)
  k.panelSpec = !k.entry.value("brace", false) ? k.spec : (!k.spec2.empty() && !k.entry2.value("brace", false) ? k.spec2 : "");
  if (!k.panelSpec.empty()) k.panelItem = panelItemOf(k.panelSpec == k.spec ? k.entry : k.entry2, k.panelSpec);
  if (!k.spec2.empty() && pairedBoards(k.entry, k.spec, k.entry2, k.spec2)) {
    k.panelSpec2 = k.spec2;
    k.panelItem2 = panelItemOf(k.entry2, k.spec2);
  }
  if (braceSpec.empty()) return k;
  const auto& kinds = kindsData().at("kinds");
  if (kinds.contains(braceSpec) && !kinds.at(braceSpec).value("frame_member", true)) {
    k.unframedBrace = braceSpec;
    return k;
  }
  std::string section = a.value("brace_section", std::string()), pattern = a.value("pattern", std::string());
  if (kinds.contains(braceSpec)) {
    if (section.empty()) section = kinds.at(braceSpec).value("brace_section", std::string());
    if (pattern.empty()) pattern = kinds.at(braceSpec).value("pattern", std::string());
  }
  if (section.empty() || (pattern != "single" && pattern != "cross"))
    refuse("KIND", "筋かいの行「" + braceSpec + "」の断面と片掛け・たすき掛けが分かりません",
           "brace_section（例 TIMBER-45x90）と pattern（single / cross）を渡します");
  static const json roles = json::parse(guideData("timber")).at("roles");
  const auto& allowed = roles.at("entries").at("brace").at("sections");
  if (std::find(allowed.begin(), allowed.end(), json(section)) == allowed.end())
    refuse("KIND", "筋かいの断面「" + section + "」は筋かいの断面の表（roles.json brace）にありません", "TIMBER-15x90・TIMBER-30x90・TIMBER-45x90・TIMBER-90x90 から選びます");
  k.braceSection = section;
  k.pattern = pattern;
  return k;
}

// Everything the bearing wall changes, worked out (not yet made).
struct Plan {
  Resolved where;
  KindPlan kind;
  std::string id, floor;
  json frameInputs;   // the patch for generate_frame (whole lists)
  json wallEntry;     // the wall calculation's wall
  json wallInputs;    // the whole wall calculation after
  json columnsAdded = json::array(), sillsAdded = json::array();
  std::vector<std::string> notes;
  json panel;                                 // lane facepanel (M-7): the 面材's spec (null: none)
  json panel2;                                // lane refbuild1: the other face's (null: one face only)
  std::vector<std::string> panelProblems;     // what in it does not meet the notice's row
};

// Lane facepanel (M-7): the drawn wall the interval lies on (its type's layers: the 面材), when none was passed.
const Object* wallUnder(const Document& d, const gp_Pnt& pa, const gp_Pnt& pb, double z0, double z1) {
  const gp_Pnt mid((pa.X() + pb.X()) / 2, (pa.Y() + pb.Y()) / 2, (z0 + z1) / 2);
  for (const auto& o : d.objects()) {
    if (attr(o, "kind") != "wall") continue;
    double x0, y0, q0, x1, y1, q1;
    construction::lineBounds(d, o).Get(x0, y0, q0, x1, y1, q1);
    if (mid.X() > x0 - 1 && mid.X() < x1 + 1 && mid.Y() > y0 - 1 && mid.Y() < y1 + 1 && mid.Z() > q0 && mid.Z() < q1) return &o;
  }
  return nullptr;
}

bool sameRun(const json& e, int storey, const std::pair<int, int>& p, const std::pair<int, int>& q, bool overlapOnly) {
  if (!e.is_object() || !e.contains("from") || !e.contains("to")) return false;
  if (e.value("storey", 1) != storey) return false;
  const json f = e.at("from"), t = e.at("to");
  if (!f.is_array() || !t.is_array() || f.size() != 2 || t.size() != 2) return false;
  const int i = f[0], j = f[1], u = t[0], v = t[1];
  const bool alongX = j == v, ours = p.second == q.second;
  if (alongX != ours) return false;
  if (alongX ? (j != p.second) : (i != p.first)) return false;
  const int lo = alongX ? std::min(i, u) : std::min(j, v), hi = alongX ? std::max(i, u) : std::max(j, v);
  const int plo = alongX ? std::min(p.first, q.first) : std::min(p.second, q.second);
  const int phi = alongX ? std::max(p.first, q.first) : std::max(p.second, q.second);
  return overlapOnly ? std::min(hi, phi) > std::max(lo, plo) : (lo == plo && hi == phi);
}

Plan plan(const doc::Modeler& m, const json& a) {
  const Document& d = m.document();
  Plan p{resolve(m, a)};
  const Frame& f = p.where.frame;
  const Interval& iv = p.where.iv;
  const json wallIn = savedWalls(d);
  if (!wallIn.is_object() || !wallIn.contains("floors") || !wallIn.at("floors").is_array() || wallIn.at("floors").empty())
    refuse("WALLS", "壁量の計算の入力（階の床面積・荷重）がありません（耐力壁は壁量の壁としても入れます）",
           "木造 › 木造の壁量... の窓で、階ごとの床面積・荷重を入れてから入れます（モデルから読める値は入っています。AI は set_wall_calculation の floors）");
  const auto& floors = wallIn.at("floors");
  if (static_cast<int>(floors.size()) < iv.storey)
    refuse("WALLS", "壁量の計算に " + std::to_string(iv.storey) + " 階がありません", "木造 › 木造の壁量... の窓で、その階を下から順に入れます（AI は set_wall_calculation の floors）");
  p.floor = floors.at(iv.storey - 1).at("id").get<std::string>();
  const json table = tableOf(wallIn);
  p.kind = kindOf(table, a);
  const std::string a0 = f.name(iv.from.first, iv.from.second), b0 = f.name(iv.to.first, iv.to.second);
  // G-1〜G-3, G-5: an opening in the interval (a まぐさ・窓台 there, or the end column in the opening).
  if (const auto open = openingsOver(m, f, iv); !open.empty()) {
    std::string list;
    for (const auto& o : open) list += (list.empty() ? "" : "、") + o;
    refuse("G-1〜G-3・G-5", "区間 " + a0 + "〜" + b0 + " に開口があります：" + list +
                              "。耐力壁は、開口の無い、横架材から横架材までの壁です（開口の上下は まぐさ・窓台、脇は受けで、筋かいも面材も入りません）",
           "開口の無い区間を選ぶか、開口を壁に沿って動かして（選択の道具で開口をドラッグ。AI は move_opening）から入れます");
  }
  // A brace already there (the frame's braces) on that run.
  for (const auto& b : f.inputs.value("braces", json::array()))
    if (sameRun(b, iv.storey, iv.from, iv.to, true))
      refuse("EXISTS", "区間 " + a0 + "〜" + b0 + "（" + std::to_string(iv.storey) + " 階）には、もう筋かいがあります" +
                           (b.contains("wall") ? "（耐力壁 " + b.at("wall").get<std::string>() + "）" : ""),
             "別の区間を選ぶか、先にその筋かいを外します（筋かいか壁を選んで属性パネルの「耐力壁を外す」。AI は remove_bearing_wall）");
  // A wall of the wall calculation already on it (the same interval is not counted twice, 告示1100号).
  const std::string direction = iv.alongX ? "X" : "Y";
  const gp_Pnt pa = f.at(iv.from.first, iv.from.second), pb = f.at(iv.to.first, iv.to.second);
  const double line = iv.alongX ? pa.Y() : pa.X();
  const double lo = iv.alongX ? std::min(pa.X(), pb.X()) : std::min(pa.Y(), pb.Y());
  const double hi = iv.alongX ? std::max(pa.X(), pb.X()) : std::max(pa.Y(), pb.Y());
  std::set<std::string> ids;
  json walls = wallIn.value("walls", json::array());
  for (const auto& w : walls) {
    ids.insert(w.value("id", std::string()));
    const WallSpan s = spanOf(m, w);
    if (!s.ok || s.floor != p.floor || s.direction != direction || std::abs(s.line - line) > 1) continue;
    if (std::min(s.b, hi) - std::max(s.a, lo) <= 1) continue;
    if (w.contains("semi")) continue;  // a 準耐力壁等 on the same interval is counted with it (告示1100号 第二)
    refuse("EXISTS", "区間 " + a0 + "〜" + b0 + " に、壁量の壁「" + s.id + "」（" + w.value("spec", std::string()) + "）が重なっています（同じ区間は 2 度数えません）",
           "別の区間を選ぶか、木造 › 木造の壁量... の窓で壁「" + s.id + "」を外してから入れます（AI は set_wall_calculation）");
  }
  p.id = a.value("id", std::string());
  if (p.id.empty()) {
    // Lane guifix4 (hands-on 7-2): on from the highest number there now, so a number below it that was taken away is
    // not handed out again (the highest one taken away can be: nothing keeps it, docs/lanes/guifix4.md §4).
    int last = 0;
    for (const std::string& id : ids)
      if (id.size() > 2 && id.rfind("bw", 0) == 0 && id.find_first_not_of("0123456789", 2) == std::string::npos &&
          id.size() < 11)
        last = std::max(last, std::stoi(id.substr(2)));
    for (int n = last + 1;; ++n)
      if (!ids.count("bw" + std::to_string(n))) {
        p.id = "bw" + std::to_string(n);
        break;
      }
  } else if (ids.count(p.id)) {
    refuse("INPUT", "壁の id「" + p.id + "」はもう使われています", "id を外すか別の id にします");
  }
  // The frame's inputs after: the braces (single: from → to, the foot at from; cross: both), a sill under a first
  // storey's brace inside the plan (横架材 to 横架材), the columns at a 面材 wall's ends that have none.
  json braces = f.inputs.value("braces", json::array());
  const auto brace = [&](const std::pair<int, int>& s, const std::pair<int, int>& e) {
    json b = {{"storey", iv.storey}, {"from", {s.first, s.second}}, {"to", {e.first, e.second}},
              {"section", p.kind.braceSection}, {"wall", p.id}};
    if (iv.storey == 1) b["sill"] = true;
    braces.push_back(b);
  };
  if (!p.kind.pattern.empty()) {
    brace(iv.from, iv.to);
    if (p.kind.pattern == "cross") brace(iv.to, iv.from);
    p.frameInputs["braces"] = braces;
  }
  const double z0 = f.base(iv.storey), z1 = f.top(iv.storey);
  json columns = f.inputs.value("columns", json::array());
  for (const auto& end : {iv.from, iv.to}) {
    const gp_Pnt at = f.at(end.first, end.second);
    if (columnAt(d, at, z0, z1)) continue;
    p.columnsAdded.push_back(f.name(end.first, end.second));
    if (p.kind.pattern.empty())
      columns.push_back({{"at", {end.first, end.second}}, {"storey", iv.storey}, {"wall", p.id}});
  }
  if (p.kind.pattern.empty() && !p.columnsAdded.empty()) p.frameInputs["columns"] = columns;
  if (p.kind.pattern.empty() && iv.storey == 1) {
    json sills = f.inputs.value("interior_sills", json::array());
    sills.push_back({{"from", {iv.from.first, iv.from.second}}, {"to", {iv.to.first, iv.to.second}}, {"if_inside", true}, {"wall", p.id}});
    p.frameInputs["interior_sills"] = sills;
  }
  // Lane facepanel (M-7): the 面材 as frame parts (generate_frame's panels): its spec from what is given, the drawn
  // wall's 面材 layer (the wall type's 構造用合板), else the row's own; checked against 告示1100号 別表第二.
  if (!p.kind.unframedBrace.empty())  // lane wallrates3 (鉄筋の筋かい)
    p.notes.push_back("「" + p.kind.unframedBrace + "」：" + kindsData().at("kinds").at(p.kind.unframedBrace).value("note", std::string()));
  if (!p.kind.panelSpec.empty()) {
    if (a.contains("panel") && !a.at("panel").is_object()) refuse("INPUT", "panel は面材の仕様（オブジェクト）です", "{material, thickness_mm, nail, edge_spacing_mm, field_spacing_mm} を渡します");
    const json& kinds = kindsData().at("kinds");
    if (p.kind.panelItem.empty() && kinds.contains(p.kind.panelSpec) && kinds.at(p.kind.panelSpec).contains("note"))
      p.notes.push_back("「" + p.kind.panelSpec + "」：" + kinds.at(p.kind.panelSpec).at("note").get<std::string>());  // lane wallrates (木ずり)
    else if (p.kind.panelItem.empty())
      p.notes.push_back("面材の行「" + p.kind.panelSpec + "」は告示1100号 別表第二 (一)〜(十四) のどれでもないので、面材の板は作りません（壁量の壁だけ）");
    else {
      const Object* host = p.where.wall ? p.where.wall : wallUnder(d, pa, pb, f.base(iv.storey), f.top(iv.storey));
      json layers = json::array();
      bool exterior = false;
      if (host) {
        layers = json::parse(attr(*host, "wall_layers").empty() ? "[]" : attr(*host, "wall_layers"), nullptr, false);
        if (layers.is_discarded()) layers = json::array();
        if (const auto type = construction::wallType(attr(*host, "wall_type")); type) exterior = type->exterior;
      }
      p.panel = completePanel(p.kind.panelItem, a.value("panel", json::object()), layers, exterior);
      if (host) p.panel["host"] = host->id;
      p.panelProblems = panelProblems(p.kind.panelItem, p.panel);
      json panels = f.inputs.value("panels", json::array());
      json entry = p.panel;
      entry.erase("defaults");
      entry.erase("layer");
      entry.erase("host");
      entry.erase("ratio");
      entry["storey"] = iv.storey;
      entry["from"] = {iv.from.first, iv.from.second};
      entry["to"] = {iv.to.first, iv.to.second};
      entry["wall"] = p.id;
      panels.push_back(entry);
      if (!p.kind.panelItem2.empty()) {  // lane refbuild1: the other face
        if (a.contains("panel2") && !a.at("panel2").is_object())
          refuse("INPUT", "panel2 は反対の面の面材の仕様（オブジェクト）です", "{material, thickness_mm, nail, edge_spacing_mm, field_spacing_mm} を渡します");
        json given = a.value("panel2", json::object());
        if (!a.contains("panel2") && p.kind.panelSpec2 == p.kind.panelSpec) {  // the same board and nails on both faces
          for (const char* key : {"material", "thickness_mm", "class", "nail", "edge_spacing_mm", "field_spacing_mm", "sheet_width_mm", "sheet_height_mm"})
            if (p.panel.contains(key)) given[key] = p.panel.at(key);
        }
        given["side"] = p.panel.value("side", std::string()) == "inside" ? "outside" : "inside";
        p.panel2 = completePanel(p.kind.panelItem2, given, json::array(), exterior);
        for (const auto& why : panelProblems(p.kind.panelItem2, p.panel2)) p.panelProblems.push_back("反対の面：" + why);
        json other = p.panel2;
        other.erase("defaults");
        other.erase("ratio");
        other["storey"] = entry.at("storey");
        other["from"] = entry.at("from");
        other["to"] = entry.at("to");
        other["wall"] = p.id;
        // The side the first sheets are not on, whatever they were told (an inner line has no outside).
        if (p.panel.contains("side")) other["side"] = p.panel.at("side");
        other["other_face"] = true;
        panels.push_back(other);
      }
      p.frameInputs["panels"] = panels;
    }
  }
  // The wall calculation's wall: its interval in world mm, its height between the 横架材 (measured later on the frame).
  json entry = {{"id", p.id},
                {"floor", p.floor},
                {"direction", direction},
                {"spec", p.kind.spec},
                {"start", json::array({pa.X(), pa.Y()})},
                {"end", json::array({pb.X(), pb.Y()})},
                {"height_mm", a.contains("height_mm") && a.at("height_mm").is_number() ? a.at("height_mm").get<double>() : z1 - z0},
                {"verified", a.value("verified", false)}};
  if (!p.kind.spec2.empty()) entry["spec2"] = p.kind.spec2;
  if (!p.kind.pattern.empty() || !p.kind.unframedBrace.empty()) entry["bay_mm"] = hi - lo;
  if (p.panel.is_object()) entry["panel"] = p.panel;
  if (p.panel2.is_object()) entry["panel2"] = p.panel2;
  entry["bearing_wall"] = {{"frame", f.id}, {"storey", iv.storey}, {"from", a0}, {"to", b0},
                           {"columns_added", p.columnsAdded}};
  if (!p.kind.unframedBrace.empty()) entry["bearing_wall"]["unframed_brace"] = true;
  if (!p.kind.pattern.empty()) {
    entry["bearing_wall"]["pattern"] = p.kind.pattern;
    entry["bearing_wall"]["brace_section"] = p.kind.braceSection;
  }
  if (p.where.wall) entry["bearing_wall"]["host"] = p.where.wall->id;
  p.wallEntry = entry;
  p.wallInputs = wallIn;
  for (const auto& [id, row] : p.kind.added.items()) {
    if (!p.wallInputs.contains("table_snapshot") || !p.wallInputs.at("table_snapshot").is_object())
      p.wallInputs["table_snapshot"] = json::parse(wallTables());
    p.wallInputs["table_snapshot"]["entries"][id] = row;
    p.notes.push_back("壁量の表（保存した表）に行「" + id + "」（" + row.value("name", id) + "）を今の表から足しました");
  }
  return p;
}

// Lane structfig1 (docs/lanes/structurecalc.md その 19): 倍率を上げる — a wall that is counted already gets a 面材 on its 筋かい, or a better row in place of the
// 面材 it has: its entry in the wall calculation, and the sheets where the frame makes its parts. Its interval, its columns and its braces stay.
struct Raise {
  std::string id;
  Interval iv;
  json entry;                     // the wall calculation's, after
  json panels = json::array();    // the frame's sheets of it, in place of those it had
  json added = json::object();    // rows the saved table lacks
};
Raise raiseOf(const doc::Modeler& m, const Frame& f, const json& wallIn, const json& a) {
  Raise r;
  r.id = a.value("id", std::string());
  const std::string board = a.value("kind", std::string());
  for (const auto& w : wallIn.is_object() ? wallIn.value("walls", json::array()) : json::array())
    if (w.value("id", std::string()) == r.id) r.entry = w;
  if (r.id.empty() || r.entry.is_null() || r.entry.contains("semi")) refuse("INPUT", "倍率を上げる耐力壁「" + r.id + "」が、壁量の計算の耐力壁にありません", "check_wall_quantity の walls の id を渡します");
  const json table = tableOf(wallIn), entries = table.at("entries");
  const std::string spec = r.entry.value("spec", std::string());
  const bool braced = entries.contains(spec) && entries.at(spec).value("brace", false);
  json kinds = {{"kind", braced ? spec : board}};
  if (braced) kinds["kind2"] = board;
  const KindPlan k = kindOf(table, kinds);
  r.added = k.added;
  r.entry["spec"] = k.spec;
  if (braced) r.entry["spec2"] = k.spec2;
  const WallSpan s = spanOf(m, r.entry);
  const auto point = [&](double along) { return s.direction == "X" ? gp_Pnt(along, s.line, 0) : gp_Pnt(s.line, along, 0); };
  const auto from = s.ok ? f.index(point(s.a)) : std::nullopt, to = s.ok ? f.index(point(s.b)) : std::nullopt;
  const auto& floors = wallIn.at("floors");
  for (std::size_t n = 0; n < floors.size(); ++n)
    if (floors[n].value("id", std::string()) == s.floor) r.iv.storey = static_cast<int>(n) + 1;
  if (!from || !to || r.iv.storey > f.storeys) refuse("INPUT", "耐力壁「" + r.id + "」の端が架構の通り芯の交点にないので、面材を張れません", "木造 › 木造の壁量... の窓で、壁の端を通り芯に合わせます");
  r.iv.from = *from, r.iv.to = *to, r.iv.alongX = from->second == to->second;
  const bool parts = braced || r.entry.contains("panel");  // (a wall of the calculation alone has nothing in the frame, and gets nothing)
  if (!parts || k.panelItem.empty()) return r;
  const std::string name = f.name(from->first, from->second) + "〜" + f.name(to->first, to->second);
  if (const auto open = openingsOver(m, f, r.iv); !open.empty()) refuse("G-1〜G-3・G-5", std::to_string(r.iv.storey) + " 階 " + name + " の耐力壁 " + r.id + " に開口があるので、面材を張れません：" + open.front(), "開口の無い壁を選びます");
  const Object* host = wallUnder(m.document(), f.at(from->first, from->second), f.at(to->first, to->second), f.base(r.iv.storey), f.top(r.iv.storey));
  json layers = json::array();
  bool exterior = false;
  if (host) {
    layers = json::parse(attr(*host, "wall_layers").empty() ? "[]" : attr(*host, "wall_layers"), nullptr, false);
    if (layers.is_discarded()) layers = json::array();
    if (const auto type = construction::wallType(attr(*host, "wall_type")); type) exterior = type->exterior;
  }
  json given = a.value("panel", json::object());
  if (const json had = r.entry.value("panel", json::object()); had.contains("side") && !given.contains("side")) given["side"] = had.at("side");
  json panel = completePanel(k.panelItem, given, layers, exterior);
  if (const auto wrong = panelProblems(k.panelItem, panel); !wrong.empty()) refuse("PANEL", "耐力壁「" + r.id + "」（" + name + "）の面材：" + wrong.front(), "壁の型の面材の層か、張る面を変えます");
  if (host) panel["host"] = host->id;
  r.entry["panel"] = panel;
  for (const char* key : {"defaults", "layer", "host", "ratio"}) panel.erase(key);
  panel["storey"] = r.iv.storey, panel["from"] = {from->first, from->second}, panel["to"] = {to->first, to->second}, panel["wall"] = r.id;
  r.panels.push_back(panel);
  return r;
}

json makeFrame(doc::Modeler& target, const std::string& root, const json& inputs, const json& a, json& foundations);
// Lane structfig1: the fails of `m` with its frame made again alone.
Fails failsMadeAgain(const doc::Modeler& m, const std::string& root, const json& a) {
  return keptFails().of(m.document().contentStamp(), root + "|" + (a.contains("on_modified") ? a.at("on_modified").dump() : std::string()), [&] {
    doc::Modeler again;
    again.copyFrom(m);
    json ignored = json::array();
    makeFrame(again, root, json::object(), a, ignored);
    return failsNow(again.document());
  });
}

// The frame made again with the plan's inputs, on `target`.
json generate(doc::Modeler& target, const std::string& root, const json& inputs, const json& a) {
  json args = {{"system", "timber"}, {"recipe", "post_beam_2storey"}, {"replace", root}, {"inputs", inputs}};
  if (a.contains("on_modified")) args["on_modified"] = a.at("on_modified");
  const auto done = target.generateFrame(args.dump());
  if (!done) {
    const std::string why = done.error();
    if (why.find("requires_decision") != std::string::npos)
      refuse("FRAME", "架構に手で直した部材があります（作り直すと消えるか残すかを決める必要があります）：" + why,
             "残すなら on_modified: \"preserve\" を付けて入れます");
    if (why.find("Column is outside the frame") != std::string::npos)  // lane wallmove1
      refuse("FRAME", "架構を作り直せません：柱を立てる所が架構の範囲（1 階・2 階の形）の外になります", "壁を架構の範囲の中に置くか、架構の範囲を決め直してから、もう一度");
    if (why.find("An interior sill must lie on one grid line inside the frame") != std::string::npos)
      refuse("FRAME", "架構を作り直せません：内部の土台が架構の範囲（1 階の形）の外に出ます", "壁を架構の範囲の中に置くか、架構の範囲を決め直します");
    if (why.find("brace must be on one grid line") != std::string::npos || why.find("Upper brace is outside second floor") != std::string::npos)
      refuse("FRAME", "架構を作り直せません：筋かいの区間が、架構の範囲（1 階・2 階の形）の外に出ます", "壁を架構の範囲の中に置くか、架構の範囲を決め直します");
    refuse("FRAME", "架構を作り直せません：" + why, "区間・階を確かめます（架構の範囲の外、筋かいの途中に出隅・入隅など）");
  }
  return json::parse(*done);
}

// The frame made again on `target` with `inputs`, and the foundation plans made from it (by the frame, regenerable)
// made again with their own inputs, in the same step: a 土台 added under a bearing wall stands on its 基礎 (check_
// foundation_supports). A plan that cannot be made again (hand edited, by sills or posts) is refused with how to do it.
json makeFrame(doc::Modeler& target, const std::string& root, const json& inputs, const json& a, json& foundations) {
  const std::string before = foundationsOnFrame(target.document(), root);
  probe::Laps lap("make frame");
  json result = generate(target, root, inputs, a);
  lap("frame");
  const json now = json::parse(foundationsNow(target.document(), before));
  for (const auto& fd : now) {
    if (fd.value("status", std::string()) == "current") continue;
    const std::string name = fd.value("name", std::string("基礎"));
    if (!fd.value("regenerable", false) || !fd.contains("args") || !fd.at("args").is_object())
      refuse("FOUNDATION", "基礎「" + name + "」は前の土台から作られていて、同じ入力では作り直せません（" + fd.value("why", std::string()) + "）",
             "基礎を作り直してから（generate_foundation）入れます");
    const auto done = target.generateFoundation(fd.at("args").dump());
    if (!done)
      refuse("FOUNDATION", "基礎「" + name + "」を同じ入力で作り直せません：" + done.error(),
             "基礎の手直しを残すかを決めて generate_foundation で作り直してから入れます");
    foundations.push_back({{"foundation", fd.value("foundation", json())}, {"name", name}, {"remade", true}});
  }
  lap("foundations");
  return result;
}

// The 横架材上端間 of the wall: from the top of the member under the brace's foot to the top of the one over its head.
std::optional<double> measuredHeight(const Document& d, const std::string& id, const std::vector<FrameBrace>& braces) {
  std::optional<double> best;
  for (const auto& b : braces) {
    const Object* o = d.find(b.id);
    if (!o || attr(*o, "bearing_wall") != id || !b.evaluable) continue;
    double over = -1e300, under = -1e300;
    for (const auto& h : b.high.horizontals)
      if (const Object* ho = d.find(h)) {
        double x0, y0, z0, x1, y1, z1;
        construction::lineBounds(d, *ho).Get(x0, y0, z0, x1, y1, z1);
        over = std::max(over, z1);
      }
    for (const auto& h : b.low.horizontals)
      if (const Object* ho = d.find(h)) {
        double x0, y0, z0, x1, y1, z1;
        construction::lineBounds(d, *ho).Get(x0, y0, z0, x1, y1, z1);
        under = std::max(under, z1);
      }
    if (over > -1e299 && under > -1e299) best = std::round(over - under);
  }
  return best;
}

std::optional<double> measuredHeight(const Document& d, const std::string& id) { return measuredHeight(d, id, frameBraces(d)); }

// The heights of these walls of the calculation, where the model's 横架材 are farther apart than what was put in for them.
void fillHeights(const Document& d, json& wallInputs, const std::set<std::string>& ids) {
  if (ids.empty()) return;
  for (const doc::WallHeight& h : doc::wallHeightsOf(d, wallInputs.dump()))
    if (ids.count(h.id) && h.isShort())
      for (auto& w : wallInputs["walls"])
        if (w.value("id", std::string()) == h.id) w["height_mm"] = h.model;
}

// The end columns' 柱頭・柱脚 joints (N value, 告示1460号 表三 / 第二号 表一・表二): column_n_values' rows at the ends.
json jointsAt(const Document& d, const std::string& floor, const std::vector<gp_Pnt>& ends) {
  json out = json::array();
  const auto n = columnNValues(d);
  if (!n) return out;
  const json report = json::parse(*n);
  for (const auto& p : ends) {
    json row = {{"at", {std::round(p.X()), std::round(p.Y())}}, {"status", "not_evaluated"}};
    bool found = false;
    for (const auto& c : report.value("columns", json::array())) {
      if (c.value("floor_id", std::string()) != floor || !c.contains("at")) continue;
      if (std::hypot(c.at("at")[0].get<double>() - p.X(), c.at("at")[1].get<double>() - p.Y()) > 1) continue;
      found = true;
      for (const char* key : {"column", "status", "N", "joint", "joint_name", "head", "foot", "reasons"})
        if (c.contains(key)) row[key] = c.at(key);
      if (c.contains("table_way")) row["table_way"] = c.at("table_way");
    }
    if (!found) row["reasons"] = json::array({"N値の表にこの柱がありません（壁量の計算の壁・階の平面を確かめます）"});
    row["method"] = "N値計算法（建築基準法施行令 第47条第1項・平12建告1460号 第二号ただし書ロ 表三）、並びに 第二号ただし書イ の表一・表二（table_way）";
    row["product"] = "選んでいません（表三の接合方法と同等以上の金物を選ぶのは人。set_joint_products）";
    out.push_back(row);
  }
  return out;
}

// The wall quantity's row for the floor and direction, and the wall's own row.
json quantityOf(const Document& d, const std::string& floor, const std::string& direction, const std::string& id) {
  json out = json::object();
  const auto r = checkWallQuantity(d);
  if (!r) return out;
  const json report = json::parse(*r);
  for (const auto& row : report.value("rows", json::array()))
    if (row.value("floor", std::string()) == floor && row.value("direction", std::string()) == direction)
      out["row"] = {{"floor", floor}, {"name", row.value("name", floor)}, {"direction", direction},
                    {"existing_m", row.value("existing_m", json())},
                    {"required_m", row.value("required_m", json())}, {"status", row.value("status", json())},
                    {"reasons", row.value("reasons", json::array())}};
  for (const auto& row : report.value("rows", json::array()))
    if (row.value("floor", std::string()) == floor && row.value("direction", std::string()) == direction) carryLeftOut(row, out["row"]);
  if (!id.empty())
    for (const auto& w : report.value("walls", json::array()))
      if (w.value("id", std::string()) == id) {
        json wall = json::object();
        for (const char* key : {"spec", "ratio", "length_mm", "effective_m", "status", "reasons", "frame_braces", "height_factor"})
          if (w.contains(key)) wall[key] = w.at(key);
        out["wall"] = wall;
      }
  out["notice"] = report.value("notice", std::string());
  return out;
}

// Lane trialguide1: the storeys (floor ids) whose walls, with those just put in, are enough: 「壁入力完了」 is ticked for them
// in the same undo step (the 壁量's window had to be opened a second time for it). Enough: with the tick, the storey's wall
// quantity and its 四分割 pass in both directions, tried on a copy; short of it, or anything not evaluated, nothing is
// ticked (the storey's walls are still being put in). {marked: [names], balance: [names enough in length only],
// not_evaluated: [{name, reasons}]}: lane trialwalk1: a storey whose quantity cannot be worked out at all (nothing but an
// empty 入力根拠, and eighteen walls later still no word of it) says what is lacking.
json completeWhenEnough(doc::Modeler& m, const std::set<std::string>& storeys) {
  json out = {{"marked", json::array()}, {"balance", json::array()}, {"not_evaluated", json::array()}};
  json in = savedWalls(m.document());
  if (!in.is_object() || !in.contains("floors") || !in.at("floors").is_array()) return out;
  json tried = in;
  std::set<std::string> open;
  for (auto& f : tried["floors"]) {
    const std::string id = f.value("id", std::string());
    if (!storeys.count(id) || f.value("walls_complete", false)) continue;
    f["walls_complete"] = true;
    open.insert(id);
  }
  if (open.empty()) return out;
  doc::Modeler scratch;
  scratch.copyFrom(m);
  if (!scratch.setWallCalculation(tried.dump())) return out;
  const auto checked = checkWallQuantity(scratch.document());
  if (!checked) return out;
  const json report = json::parse(*checked);
  const auto passes = [&report](const char* list, const std::string& floor) {
    int directions = 0;
    const json rows = report.value(list, json::array());
    for (const auto& r : rows) {
      if (r.value("floor", std::string()) != floor) continue;
      if (r.value("status", std::string()) != "pass") return false;
      ++directions;
    }
    return directions == 2;
  };
  for (auto& f : in["floors"]) {
    const std::string id = f.value("id", std::string());
    if (!open.count(id)) continue;
    json lacking = json::array();
    bool modelShort = false;  // lane oneanswer1: enough by the values given by hand only
    const json rows = report.value("rows", json::array());
    for (const auto& r : rows)
      if (r.value("floor", std::string()) == id && r.value("status", std::string()) == "not_evaluated") {
        modelShort = modelShort || r.value("model_short", false);
        for (const auto& why : r.value("reasons", json::array()))
          if (std::find(lacking.begin(), lacking.end(), why) == lacking.end()) lacking.push_back(why);
      }
    if (!lacking.empty()) out["not_evaluated"].push_back({{"name", f.value("name", id)}, {"reasons", lacking}, {"model_short", modelShort}});
    if (!passes("rows", id)) continue;
    const bool balanced = passes("quarter_balance", id);
    if (balanced) f["walls_complete"] = true;
    out[balanced ? "marked" : "balance"].push_back(f.value("name", id));
  }
  if (!out.at("marked").empty())
    if (const auto done = m.setWallCalculation(in.dump()); !done) throw std::runtime_error(done.message());
  return out;
}

json diffFails(const std::map<std::string, json>& before, const std::map<std::string, json>& after) {
  json added = json::array();
  for (const auto& [key, row] : after)
    if (!before.count(key)) added.push_back(row);
  return added;
}

// The trial: the plan made on a scratch copy, its effect and the new fails.
struct Trial {
  Plan p;
  json frameResult, effect, foundations = json::array();
  std::vector<Refusal> refusals;
};

Trial trial(const doc::Modeler& m, const json& a) {
  json timing = json::object();
  auto clock = std::chrono::steady_clock::now();
  const auto lap = [&](const char* what) {
    const auto now = std::chrono::steady_clock::now();
    timing[what] = std::llround(std::chrono::duration<double, std::milli>(now - clock).count());
    clock = now;
  };
  Trial t{plan(m, a)};
  Plan& p = t.p;
  const Frame& f = p.where.frame;
  const Interval& iv = p.where.iv;
  doc::Modeler scratch;
  scratch.copyFrom(m);
  t.frameResult = p.frameInputs.empty() ? json::object() : makeFrame(scratch, f.id, p.frameInputs, a, t.foundations);
  if (!a.contains("height_mm"))
    if (const auto h = measuredHeight(scratch.document(), p.id)) p.wallEntry["height_mm"] = *h;
  p.wallInputs["walls"].push_back(p.wallEntry);
  if (!a.contains("height_mm")) fillHeights(scratch.document(), p.wallInputs, {p.id});  // lane structfig1
  p.wallEntry = p.wallInputs["walls"].back();
  if (const auto done = scratch.setWallCalculation(p.wallInputs.dump()); !done)
    refuse("WALLS", "壁量の壁を入れられません：" + done.message(), "木造 › 木造の壁量... の窓で入力を確かめます（AI は set_wall_calculation）");
  lap("frame_ms");
  // The end columns now: a brace's end always has one (G-4); a 2nd storey's needs what holds it (TMB-01 below).
  const Document& after = scratch.document();
  const double z0 = f.base(iv.storey), z1 = f.top(iv.storey);
  std::vector<gp_Pnt> ends = {f.at(iv.from.first, iv.from.second), f.at(iv.to.first, iv.to.second)};
  for (const auto& e : ends)
    if (!columnAt(after, e, z0, z1))
      t.refusals.push_back({"G-4", "端 " + mm(e.X()) + ", " + mm(e.Y()) + " に柱を立てられませんでした（" + std::to_string(iv.storey) + " 階）",
                            "その点に柱を立てられる区間（土台か、柱で受けた梁の上）を選びます"});
  // New fails of check_structure: what the wall's frame breaks (BRC-01 brace ends, COM-02/TMB-02 bearing, TMB-01 the
  // column over nothing, LAT-01/02 the wall quantity, SUPPORT ...). The frame made again alone may change rows too:
  // those are not this wall's, told apart on a copy made again without it.
  const auto before = failsOf(m.document());
  lap("check_before_ms");
  const auto now = failsOf(after);
  lap("check_after_ms");
  json fresh = diffFails(before, now);
  json regenOnly = json::array();
  if (!fresh.empty() && !p.frameInputs.empty()) {
    const auto base = failsMadeAgain(m, f.id, a);
    json kept = json::array();
    for (const auto& [key, row] : now)
      if (!before.count(key)) (base.count(key) ? regenOnly : kept).push_back(row);
    fresh = kept;
  }
  // A model with no foundation made from the frame yet: the 土台 under the wall waits for the foundation like every other
  // 土台 (generate_foundation from the frame); told, not refused.
  json waiting = json::array();
  if (json::parse(foundationsOnFrame(m.document(), f.id)).empty()) {
    json kept = json::array();
    for (const auto& row : fresh) (row.value("rule", std::string()) == "SUPPORT" ? waiting : kept).push_back(row);
    fresh = kept;
  }
  for (auto& r : refusalsOf(after, fresh)) t.refusals.push_back(std::move(r));
  lap("regeneration_only_ms");
  json fixed = diffFails(now, before);
  const std::string direction = iv.alongX ? "X" : "Y";
  t.effect = {{"wall_quantity_before", quantityOf(m.document(), p.floor, direction, "")},
              {"wall_quantity_after", quantityOf(after, p.floor, direction, p.id)},
              {"hardware", jointsAt(after, p.floor, ends)},
              {"fails_before", before.size()},
              {"fails_after", now.size()},
              {"fails_fixed", fixed},
              {"fails_from_regeneration", regenOnly},
              {"foundation_needed", waiting},
              {"foundations_remade", t.foundations}};
  lap("effect_ms");
  t.effect["timing"] = timing;
  return t;
}

json describe(const Trial& t) {
  const Plan& p = t.p;
  const Frame& f = p.where.frame;
  const Interval& iv = p.where.iv;
  json braces = json::array();
  if (!p.kind.pattern.empty()) {
    braces.push_back({{"from", f.name(iv.from.first, iv.from.second)}, {"to", f.name(iv.to.first, iv.to.second)},
                      {"section", p.kind.braceSection}});
    if (p.kind.pattern == "cross")
      braces.push_back({{"from", f.name(iv.to.first, iv.to.second)}, {"to", f.name(iv.from.first, iv.from.second)},
                        {"section", p.kind.braceSection}});
  }
  json out = {{"id", p.id},
              {"frame", f.id},
              {"storey", iv.storey},
              {"floor", p.floor},
              {"from", f.name(iv.from.first, iv.from.second)},
              {"to", f.name(iv.to.first, iv.to.second)},
              {"direction", iv.alongX ? "X" : "Y"},
              {"kind", p.kind.spec},
              {"kind_name", p.kind.entry.value("name", p.kind.spec)},
              {"ratio", p.kind.entry.value("ratio", json())},
              {"braces", braces},
              {"pattern", p.kind.pattern.empty() ? json("panel") : json(p.kind.pattern)},
              {"columns_added", p.columnsAdded},
              {"wall", p.wallEntry},
              {"effect", t.effect},
              {"status", t.refusals.empty() ? "ok" : "refused"},
              {"refused", refusalsJson(t.refusals)}};
  if (!p.kind.spec2.empty()) out["kind2"] = p.kind.spec2;
  for (const auto& n : p.notes) out["notes"].push_back(n);
  if (p.panel.is_object()) {
    out["panel"] = p.panel;
    if (p.panel2.is_object()) out["panel2"] = p.panel2;  // lane refbuild1
    out["panel_problems"] = p.panelProblems;
    out["panel_basis"] = {{"rule", panelData().at("joint_rule")},
                          {"combination", panelData().at("combination_rule")},
                          {"source", panelData().at("source")},
                          {"layout", panelData().at("layout").at("note")}};
    if (!p.panelProblems.empty())
      out["warnings"].push_back("面材の仕様が告示1100号 別表第二の行に合わないので、壁量に数えません（未評価）。理由は panel_problems");
    if (t.frameResult.is_object())
      for (const auto& n : t.frameResult.value("panels", json::array())) {
        if (n.value("wall", std::string()) == p.id) out["panel_frame"] = n;
        // Lane refbuild4: an inside corner with another wall's 面材, this one's or that one's
        for (const auto& c : n.value("corners", json::array()))
          if (n.value("wall", std::string()) == p.id || c.value("with", std::string()) == p.id) {
            json row = c;
            row["wall"] = n.at("wall");
            out["panel_corners"].push_back(row);
          }
      }
    if (out.contains("panel_corners")) {
      std::set<std::string> which;
      for (const auto& c : out.at("panel_corners")) which.insert(c.at("wall").get<std::string>());
      std::string names;
      for (const auto& w : which) names += (names.empty() ? "" : "・") + w;
      out["warnings"].push_back("入隅でほかの耐力壁の面材と当たるので、受け材を入れて止めました。耐力壁 " + names +
                                " は壁量に数えません（未評価：告示1100号に当てはまる号が無い）。数えるなら、どちらかの面材を反対の面に張ります（panel の side）");
    }
  }
  if (!p.wallEntry.value("verified", false))
    out["warnings"].push_back("verified が false なので、壁量には数えません（施工・断面・接合を含む壁の仕様を確かめたら verified: true で入れます。形からは決めません）。");
  if (t.frameResult.is_object() && t.frameResult.contains("warnings"))
    for (const auto& w : t.frameResult.at("warnings")) out["frame_warnings"].push_back(w);
  out["basis"] = {{"brace_ends", "建築基準法施行令 第45条第3項（両端を柱か横架材に金物で緊結、一方は柱と横架材の仕口）・平12建告1460号 第一号"},
                  {"wall_ratio", "壁の倍率は壁量の表の行（昭56建告1100号 令6国交告447号改正 別表第一・第二、令46条第4項）"},
                  {"joints", "柱頭・柱脚：令47条第1項・平12建告1460号 第二号（N値計算法 表三、表一・表二）。製品は選ばない"},
                  {"e_gov_read", "2026-12-14（e-Gov 法令検索 325CO0000000338 の 第43条・第45条〜第47条）"}};
  return out;
}

json withRevision(json out, const doc::Modeler& m) {
  out["revision"] = const_cast<doc::Modeler&>(m).history().revision();  // history() has no const form
  return out;
}
}  // namespace

const nlohmann::json& bearingWallKinds() { return kindsData(); }

nlohmann::json addBearingWall(doc::Modeler& m, const nlohmann::json& a) {
  const bool preview = a.value("preview", true);
  if (a.contains("expected_revision") && a.at("expected_revision") != m.history().revision())
    throw std::runtime_error("The model changed; preview the bearing wall again");
  // The trial of the preview at this state, kept (one), so the apply after it does not work it out again.
  static struct {
    const doc::Modeler* m = nullptr;
    long long revision = -1;
    std::uint64_t stamp = 0;  // Document::modelStamp(), never the same for two states (lane fuzz2: a preview's copy has the same address and counts)
    std::string args;
    std::optional<Trial> trial;
  } kept;
  json key = a;
  for (const char* k : {"preview", "expected_revision"}) key.erase(k);
  Trial t;
  try {
    if (kept.trial && kept.m == &m && kept.revision == m.history().revision() && kept.stamp == m.document().modelStamp() &&
        kept.args == key.dump())
      t = *kept.trial;
    else {
      t = trial(m, a);
      kept = {&m, m.history().revision(), m.document().modelStamp(), key.dump(), t};
    }
  } catch (const Refused& r) {
    if (!preview) throw std::runtime_error(refusalText(r.list));
    return withRevision({{"preview", true}, {"status", "refused"}, {"refused", refusalsJson(r.list)}}, m);
  }
  json out = describe(t);
  if (preview) {
    out["preview"] = true;
    out = withRevision(out, m);
    if (t.refusals.empty()) out["apply"] = {{"preview", false}, {"expected_revision", m.history().revision()}};
    return out;
  }
  if (!t.refusals.empty()) throw std::runtime_error(refusalText(t.refusals));
  if (!a.contains("expected_revision") && !m.history().inGroup())
    throw std::runtime_error("Preview first and supply expected_revision, or apply inside a revision-checked batch/proposal");
  kept.trial.reset();
  const int openBefore = m.history().groupDepth();
  m.history().beginGroup("耐力壁を入れる");
  try {
    json foundations = json::array();
    if (!t.p.frameInputs.empty()) makeFrame(m, t.p.where.frame.id, t.p.frameInputs, a, foundations);
    if (const auto done = m.setWallCalculation(t.p.wallInputs.dump()); !done) throw std::runtime_error(done.message());
    if (a.value("complete_when_enough", false)) out["walls_complete"] = completeWhenEnough(m, {t.p.floor});  // lane trialguide1
    m.history().endGroup();
  } catch (const Refused& r) {
    m.history().abortTo(openBefore);
    throw std::runtime_error(refusalText(r.list));
  } catch (...) {
    m.history().abortTo(openBefore);
    throw;
  }
  out["preview"] = false;
  return withRevision(out, m);
}

nlohmann::json removeBearingWall(doc::Modeler& m, const nlohmann::json& a) {
  const bool preview = a.value("preview", true);
  if (a.contains("expected_revision") && a.at("expected_revision") != m.history().revision())
    throw std::runtime_error("The model changed; preview again");
  const std::string id = a.value("id", std::string());
  json in = savedWalls(m.document());
  if (id.empty() || !in.is_object()) throw std::runtime_error("id（add_bearing_wall で入れた壁の id）を渡します");
  json walls = json::array(), removed;
  for (const auto& w : in.value("walls", json::array()))
    if (w.value("id", std::string()) == id) removed = w;
    else walls.push_back(w);
  if (removed.is_null() || !removed.contains("bearing_wall"))
    throw std::runtime_error("「" + id + "」は add_bearing_wall で入れた壁ではありません（bearing_walls で一覧を読めます）");
  in["walls"] = walls;
  const std::string frame = removed.at("bearing_wall").value("frame", std::string());
  Frame f;
  try {
    f = frameOf(m, frame);
  } catch (const Refused& r) {
    throw std::runtime_error(refusalText(r.list));
  }
  json inputs = json::object();
  for (const char* key : {"braces", "columns", "interior_sills", "panels"}) {  // panels: lane facepanel (M-7)
    json kept = json::array();
    bool changed = false;
    for (const auto& e : f.inputs.value(key, json::array()))
      if (e.is_object() && e.value("wall", std::string()) == id) changed = true;
      else kept.push_back(e);
    if (changed) inputs[key] = kept;
  }
  json out = {{"id", id}, {"frame", frame}, {"frame_inputs_changed", inputs.size()}, {"wall", removed}};
  if (preview) {
    out["preview"] = true;
    out["apply"] = {{"preview", false}, {"expected_revision", m.history().revision()}};
    return withRevision(out, m);
  }
  if (!a.contains("expected_revision") && !m.history().inGroup())
    throw std::runtime_error("Preview first and supply expected_revision, or apply inside a revision-checked batch/proposal");
  const int openBefore = m.history().groupDepth();
  m.history().beginGroup("耐力壁を外す");
  try {
    json foundations = json::array();
    if (!inputs.empty()) makeFrame(m, f.id, inputs, a, foundations);
    out["foundations_remade"] = foundations;
    if (const auto done = m.setWallCalculation(in.dump()); !done) throw std::runtime_error(done.message());
    m.history().endGroup();
  } catch (const Refused& r) {
    m.history().abortTo(openBefore);
    throw std::runtime_error(refusalText(r.list));
  } catch (...) {
    m.history().abortTo(openBefore);
    throw;
  }
  out["preview"] = false;
  return withRevision(out, m);
}

// ---- Lane wallmove1 (docs/lanes/wallmove1.md): the bearing walls put on the walls drawn now, in one step ----
namespace {
// An index in the plan of the frame: along its X lines or its Y lines, by the family a wall's own line is of.
int lineOf(const json& p, bool alongX) { return p.at(alongX ? 1 : 0).get<int>(); }
int placeOn(const json& p, bool alongX) { return p.at(alongX ? 0 : 1).get<int>(); }
json pointOf(int along, int line, bool alongX) { return alongX ? json::array({along, line}) : json::array({line, along}); }
bool isPoint(const json& p) { return p.is_array() && p.size() == 2 && p[0].is_number_integer() && p[1].is_number_integer(); }

struct FitItem {
  std::string id, floor, action, text;  // move | move_line | remove | choose | refused
  json candidates = json::array();
  int storey = 1;
  WallSpan span;
  bool alongX = true;                   // in the frame's plan
  bool semi = false;                    // a 準耐力壁等
  std::optional<DrawnWall> to;
  std::optional<std::pair<int, int>> from, until;  // its ends on the grid as it was
  double offset = 0;                    // of the wall's line now, in the grid's plan
  std::string lineId;                   // the grid line it goes to
};
struct FitPlan {
  Frame frame;
  std::vector<FitItem> items;
  std::optional<doc::GridSpec> grid;  // when a line is moved or added
  json inputs = json::object(), walls;
  bool any = false;
};
bool holds(const DrawnWall& w, const WallSpan& s, double line, double z0, double z1, bool partial) {
  WallInterval at;
  at.alongX = s.direction == "X", at.line = line, at.a = s.a, at.b = s.b, at.z0 = z0, at.z1 = z1, at.partial = partial;
  return wallMissing({w}, at).empty();
}

FitPlan fitPlan(const doc::Modeler& m, const json& a) {
  const Document& d = m.document();
  const auto checked = checkWallQuantity(d);
  if (!checked) refuse("WALLS", "壁量の計算を読めません：" + checked.error(), "木造 › 木造の壁量... の窓で入力を確かめます");
  const json report = json::parse(*checked);
  const json off = report.value("walls_off", json::array());
  FitPlan p;
  p.walls = savedWalls(d);
  if (off.empty()) return p;
  std::string frameId = a.value("frame", std::string());
  if (frameId.empty() && p.walls.contains("frame") && p.walls.at("frame").is_string() && d.find(p.walls.at("frame").get<std::string>()))
    frameId = p.walls.at("frame").get<std::string>();
  p.frame = frameOf(m, frameId);
  const Frame& f = p.frame;
  std::set<std::string> only, drop;
  if (a.contains("walls")) for (const auto& id : a.at("walls")) only.insert(id.get<std::string>());
  if (a.contains("remove")) for (const auto& id : a.at("remove")) drop.insert(id.get<std::string>());
  const json to = a.value("to", json::object());
  std::set<std::string> offIds;
  for (const auto& o : off) offIds.insert(o.at("id").get<std::string>());
  for (const auto* asked : {&only, &drop})
    for (const auto& id : *asked)
      if (!offIds.count(id)) refuse("INPUT", "耐力壁「" + id + "」は、描いた壁と合っています（または無い id です）", "check_wall_quantity の walls_off の id を渡します");
  std::map<std::string, int> storeyOf;
  {
    int n = 0;
    const json floors = p.walls.value("floors", json::array());
    for (const auto& fl : floors) storeyOf[fl.value("id", std::string())] = ++n;
  }
  const std::vector<DrawnWall> drawn = drawnWalls(d);
  // Whether the frame has its own parts under or in the wall there already (a 土台 all along the interval, an upright inside it): a
  // wall that was there when the frame was made, not the one that moved.
  const auto framed = [&](const DrawnWall& wall, const WallSpan& s, double z0, double z1) {
    for (const auto& o : d.objects()) {
      const std::string kind = attr(o, "kind");
      const bool sill = kind == "sill", upright = kind == "stud" || kind == "column" || kind == "through_column" || kind == "opening_stud";
      if ((!sill && !upright) || attr(o, "frame_key").empty()) continue;
      const Bnd_Box box = construction::lineBounds(d, o);
      if (box.IsVoid()) continue;
      double x0, y0, b0, x1, y1, b1;
      box.Get(x0, y0, b0, x1, y1, b1);
      const double a0 = wall.alongX ? x0 : y0, a1 = wall.alongX ? x1 : y1, middle = wall.alongX ? (y0 + y1) / 2 : (x0 + x1) / 2;
      if (middle < wall.across0 || middle > wall.across1) continue;
      if (sill && b1 < z0 + 100 && b1 > z0 - 300 && a0 < s.a + 160 && a1 > s.b - 160) return true;
      if (upright && std::min(b1, z1) - std::max(b0, z0) > (z1 - z0) / 2 && a0 > s.a + 100 && a1 < s.b - 100) return true;
    }
    return false;
  };
  std::map<std::string, json> entries;
  std::vector<WallSpan> spans;
  for (const auto& w : p.walls.at("walls")) {
    entries[w.value("id", std::string())] = w;
    spans.push_back(spanOf(m, w));
  }
  for (const auto& o : off) {
    FitItem it;
    it.id = o.at("id").get<std::string>(), it.floor = o.at("floor").get<std::string>();
    if (!only.empty() && !only.count(it.id)) continue;
    const std::string place = o.at("name").get<std::string>() + "・" + o.at("place").get<std::string>() + " の耐力壁 " + it.id;
    const json& w = entries.at(it.id);
    it.storey = storeyOf.count(it.floor) ? storeyOf.at(it.floor) : 1;
    it.span = spanOf(m, w), it.semi = w.contains("semi");
    if (it.storey > f.storeys || !it.span.ok) {
      it.action = "refused", it.text = place + "：架構の階か位置と対応しないので、直せません（木造の壁量の窓で直します）";
      p.items.push_back(it);
      continue;
    }
    const double z0 = f.base(it.storey), z1 = f.top(it.storey);
    const bool worldX = it.span.direction == "X";
    const auto world = [&](double along, double line) { return worldX ? gp_Pnt(along, line, 0) : gp_Pnt(line, along, 0); };
    it.from = f.index(world(it.span.a, it.span.line)), it.until = f.index(world(it.span.b, it.span.line));
    {
      const gp_Pnt l0 = world(it.span.a, it.span.line).Transformed(f.local), l1 = world(it.span.b, it.span.line).Transformed(f.local);
      it.alongX = std::abs(l1.X() - l0.X()) > std::abs(l1.Y() - l0.Y());
    }
    const auto remove = [&](const std::string& why) {
      it.action = "remove";
      it.text = place + " を外します（" + why + "。その筋かい・面材も外れます）";
    };
    if (drop.count(it.id)) {
      remove("選んだ通り");
    } else if (o.at("kind") == "opening") {
      remove(o.at("reason").get<std::string>() + "。開口を動かして残すなら、外さずに開口の方を直します");
    } else {
      bool partial = false;
      for (const auto& r : report.at("walls"))
        if (r.value("id", std::string()) == it.id) partial = r.value("semi_part", std::string()) == "腰壁・垂れ壁";
      std::vector<const DrawnWall*> found, others;  // others: near it, but there before it too
      const std::string wanted = to.contains(it.id) ? to.at(it.id).get<std::string>() : std::string();
      const std::string host = w.contains("bearing_wall") ? w.at("bearing_wall").value("host", std::string()) : std::string();
      for (const auto& wall : drawn) {
        if (wall.alongX != worldX || !holds(wall, it.span, wall.line, z0, z1, partial)) continue;
        if (!wanted.empty() ? wall.id != wanted : false) continue;
        // Another wall of the calculation stands on it there already.
        const bool taken = std::any_of(spans.begin(), spans.end(), [&](const WallSpan& s) {
          return s.ok && s.id != it.id && !offIds.count(s.id) && s.floor == it.floor && s.direction == it.span.direction && s.line >= wall.across0 - 1 &&
                 s.line <= wall.across1 + 1 && std::min(s.b, it.span.b) - std::max(s.a, it.span.a) > 1;
        });
        if (taken) continue;
        if (wall.id == host) {  // the wall it was put in on
          found = {&wall};
          break;
        }
        if (wanted.empty() && std::abs(wall.line - it.span.line) > 1000) continue;
        (wanted.empty() && framed(wall, it.span, z0, z1) ? others : found).push_back(&wall);
      }
      const auto candidate = [&](const DrawnWall* c) {
        it.candidates.push_back({{"id", c->id}, {"name", c->name}, {"away_mm", std::llround(std::abs(c->line - it.span.line))}});
      };
      if (found.size() != 1)
        for (const auto* c : others) candidate(c);
      if (!wanted.empty() && found.empty()) refuse("INPUT", "壁「" + wanted + "」は、耐力壁 " + it.id + " の区間を受けられません（平行でない・短い・もう耐力壁がある）", "別の壁を選びます");
      if (found.size() > 1) {
        it.action = "choose";
        std::string names;
        for (const auto* c : found) {
          candidate(c);
          names += (names.empty() ? "「" : "、「") + c->name + "」（" + mm(std::abs(c->line - it.span.line)) + " mm）";
        }
        it.text = place + "：移す先の壁が決まりません。近くの平行な壁：" + names + "。どれかを選ぶか、外します";
      } else if (found.empty()) {
        remove(o.at("reason").get<std::string>());
      } else {
        it.action = "move", it.to = *found.front();
        const gp_Pnt at = world(it.span.a, it.to->line).Transformed(f.local);
        it.offset = it.alongX ? at.Y() : at.X();
        it.text = place + " を、壁「" + it.to->name + "」へ " + mm(std::abs(it.to->line - it.span.line)) + " mm 移します";
        if (!it.from || !it.until) it.text += "（通り芯の交点に無いので、壁量の計算だけ）";
      }
    }
    p.items.push_back(it);
  }

  // The grid lines: one there already, the old one moved (nothing drawn is left on it), or a new one beside it.
  doc::GridSpec grid = f.grid;
  bool gridChanged = false;
  std::map<std::string, std::vector<std::string>> added;  // family -> names of the new lines (no column of their own)
  for (auto& it : p.items) {
    if (it.action != "move" || !it.from || !it.until || !it.lineId.empty()) continue;
    const auto& was = it.alongX ? f.grid.y : f.grid.x;
    auto& axes = it.alongX ? grid.y : grid.x;
    const auto old = static_cast<std::size_t>(it.alongX ? it.from->second : it.from->first);
    const bool worldX = it.span.direction == "X";
    const auto together = [&](const FitItem& o) {
      return o.from && o.until && o.alongX == it.alongX && static_cast<std::size_t>(o.alongX ? o.from->second : o.from->first) == old;
    };
    // A line there already that the wall stands on.
    const doc::GridAxis* there = nullptr;
    for (const auto& ax : axes) {
      if (ax.id == was[old].id) continue;
      const double line = it.to->line + (ax.offset - it.offset);
      if (std::abs(ax.offset - it.offset) > 200 || !holds(*it.to, it.span, line, f.base(it.storey), f.top(it.storey), true)) continue;
      if (!there || std::abs(ax.offset - it.offset) < std::abs(there->offset - it.offset)) there = &ax;
    }
    if (there) {
      it.lineId = there->id;
      it.text += "（通り芯 " + there->name + " の上）";
      continue;
    }
    bool used = false;  // by a wall drawn, in any storey
    for (const auto& wall : drawn)
      used = used || (wall.alongX == worldX && wall.across0 <= it.span.line && wall.across1 >= it.span.line);
    bool same = std::all_of(p.items.begin(), p.items.end(), [&](const FitItem& o) {
      return !together(o) || o.action == "remove" || (o.action == "move" && std::abs(o.offset - it.offset) <= 1);
    });
    for (const auto& s : spans)  // one asked about by itself: the others on the line stay
      if (s.ok && offIds.count(s.id) && s.direction == it.span.direction && std::abs(s.line - it.span.line) < 1 &&
          std::none_of(p.items.begin(), p.items.end(), [&](const FitItem& o) { return o.id == s.id; }))
        same = false;
    const bool between = (old == 0 || it.offset > was[old - 1].offset + 10) && (old + 1 >= was.size() || it.offset < was[old + 1].offset - 10);
    if (!used && same && between) {
      for (auto& ax : axes)
        if (ax.id == was[old].id) ax.offset = it.offset;
      gridChanged = true;
      for (auto& o : p.items)
        if (together(o) && o.action == "move")
          o.action = "move_line", o.lineId = was[old].id, o.text += "（通り芯 " + was[old].name + " に残る壁が無いので、通り芯ごと動かします）";
      continue;
    }
    if (old == 0 || old + 1 == was.size()) {
      it.action = "refused";
      it.text += "：できません。架構の外周の通り芯 " + was[old].name + " の一部の壁だけが動いているので、架構の範囲（1 階・2 階の形）を決め直して作り直します";
      continue;
    }
    std::string name;
    {  // "Y6a": after the line before it
      const doc::GridAxis* before = nullptr;
      for (const auto& ax : was)
        if (ax.offset < it.offset && (!before || ax.offset > before->offset)) before = &ax;
      const std::string head = before ? before->name : (it.alongX ? "Y0" : "X0");
      for (char c = 'a'; c <= 'z'; ++c) {
        name = head + c;
        if (std::none_of(axes.begin(), axes.end(), [&](const auto& ax) { return ax.name == name; })) break;
      }
    }
    const std::string id = "a" + std::to_string(grid.nextId++);
    axes.push_back({id, name, it.offset});
    std::sort(axes.begin(), axes.end(), [](const auto& l, const auto& r) { return l.offset < r.offset; });
    added[it.alongX ? "y" : "x"].push_back(name);
    gridChanged = true;
    it.lineId = id;
    it.text += "（通り芯 " + name + " を足します）";
  }
  if (gridChanged) p.grid = grid;

  // The frame's inputs, by the lines' numbers after.
  std::map<int, int> nowX, nowY;
  const auto numbers = [](const auto& was, const auto& now, std::map<int, int>& out) {
    for (std::size_t i = 0; i < was.size(); ++i)
      for (std::size_t k = 0; k < now.size(); ++k)
        if (now[k].id == was[i].id) out[static_cast<int>(i)] = static_cast<int>(k);
  };
  numbers(f.grid.x, grid.x, nowX), numbers(f.grid.y, grid.y, nowY);
  const auto moved = [&](const json& pt) {
    const int i = pt[0], j = pt[1];
    return json::array({nowX.count(i) ? nowX.at(i) : i, nowY.count(j) ? nowY.at(j) : j});
  };
  const char* const kinds[] = {"braces", "panels", "columns", "interior_sills", "interior_studs"};
  std::map<std::string, json> lists;
  for (const char* key : kinds) {
    json list = f.inputs.contains(key) && f.inputs.at(key).is_array() ? f.inputs.at(key) : json::array();
    for (auto& e : list) {
      if (isPoint(e)) e = moved(e);
      else if (e.is_object())
        for (const char* k : {"at", "from", "to"})
          if (e.contains(k) && isPoint(e.at(k))) e[k] = moved(e.at(k));
    }
    lists[key] = list;
  }
  const std::map<std::string, json> before = lists;
  const auto worldOf = [&](const json& pt) {
    gp_Pnt q(grid.x.at(pt[0].get<std::size_t>()).offset, grid.y.at(pt[1].get<std::size_t>()).offset, 0);
    return q.Transformed(f.world);
  };
  // Whether a wall drawn stands at the place, in the storey (only those along `alongX`'s direction, or any).
  const auto wallAt = [&](const gp_Pnt& q, int storey, std::optional<bool> worldX) {
    return std::any_of(drawn.begin(), drawn.end(), [&](const DrawnWall& w) {
      if (worldX && w.alongX != *worldX) return false;
      const double along = w.alongX ? q.X() : q.Y(), across = w.alongX ? q.Y() : q.X();
      return w.z1 > f.base(storey) + 300 && w.z0 < (f.base(storey) + f.top(storey)) / 2 && along >= w.a - 1 && along <= w.b + 1 && across >= w.across0 - 1 &&
             across <= w.across1 + 1;
    });
  };
  for (auto& it : p.items) {
    const bool gone = it.action == "remove";
    if (!gone && it.action != "move") continue;
    if (!it.from || !it.until) continue;
    const json from = moved(json::array({it.from->first, it.from->second})), until = moved(json::array({it.until->first, it.until->second}));
    const int line = lineOf(from, it.alongX), lo = std::min(placeOn(from, it.alongX), placeOn(until, it.alongX)),
              hi = std::max(placeOn(from, it.alongX), placeOn(until, it.alongX));
    int next = line;
    const auto& axes = it.alongX ? grid.y : grid.x;
    for (std::size_t k = 0; k < axes.size(); ++k)
      if (!gone && axes[k].id == it.lineId) next = static_cast<int>(k);
    const auto within = [&](const json& e) {  // a brace or sheet of this interval
      if (!e.is_object() || !e.contains("from") || !e.contains("to") || !isPoint(e.at("from")) || !isPoint(e.at("to"))) return false;
      if (e.contains("wall") && e.at("wall").is_string()) return e.at("wall") == it.id;
      if (it.semi) return false;  // lane codereview14: a 準耐力壁's are named; the brace beside it is the 耐力壁's, which counts it
      return e.value("storey", 1) == it.storey && lineOf(e.at("from"), it.alongX) == line && lineOf(e.at("to"), it.alongX) == line &&
             std::min(placeOn(e.at("from"), it.alongX), placeOn(e.at("to"), it.alongX)) >= lo && std::max(placeOn(e.at("from"), it.alongX), placeOn(e.at("to"), it.alongX)) <= hi;
    };
    const auto put = [&](json& e, const char* k) { e[k] = pointOf(placeOn(e.at(k), it.alongX), next, it.alongX); };
    for (const char* key : {"braces", "panels"}) {
      json list = json::array();
      for (json e : lists[key]) {
        if (within(e)) {
          if (gone) continue;
          put(e, "from"), put(e, "to");
        }
        list.push_back(e);
      }
      lists[key] = list;
    }
    const bool worldX = it.span.direction == "X";
    const auto reached = [&](int k) {  // along the wall that moved
      const gp_Pnt q = worldOf(pointOf(k, line, it.alongX));
      const double along = worldX ? q.X() : q.Y();
      return !gone && along >= it.to->a - 160 && along <= it.to->b + 160;
    };
    json columns = json::array();
    const auto addColumn = [&](const json& c) {
      if (std::find(columns.begin(), columns.end(), c) == columns.end()) columns.push_back(c);
    };
    for (const json& c : lists["columns"]) {
      const json at = isPoint(c) ? c : c.is_object() && c.contains("at") ? c.at("at") : json();
      const int storey = c.is_object() ? c.value("storey", 0) : 0;
      const bool own = c.is_object() && c.contains("wall") && c.at("wall") == it.id;
      if (own && gone) continue;
      if (!isPoint(at) || lineOf(at, it.alongX) != line || (storey != 0 && storey != it.storey) || (!own && !reached(placeOn(at, it.alongX)))) {
        addColumn(c);
        continue;
      }
      json there = c.is_object() ? c : json{{"at", at}};
      there["at"] = pointOf(placeOn(at, it.alongX), next, it.alongX);
      if (storey == 0) there["storey"] = it.storey;  // (an object needs its storey, in a one-storey house too)
      const gp_Pnt q = worldOf(at);
      const bool stays = !own && wallAt(q, it.storey, std::nullopt);
      if (stays) addColumn(c);
      else if (!own && storey == 0 && f.storeys == 2) addColumn({{"at", at}, {"storey", 3 - it.storey}});
      addColumn(there);
    }
    lists["columns"] = columns;
    if (!gone && !lists["panels"].empty())  // a 面材 wall's ends: the new line has no column of its own
      for (const int k : {lo, hi}) {
        const json at = pointOf(k, next, it.alongX);
        const bool panel = std::any_of(lists["panels"].begin(), lists["panels"].end(), [&](const json& e) { return within(e) || (e.value("wall", std::string()) == it.id); });
        if (panel && std::none_of(columns.begin(), columns.end(), [&](const json& c) { return (isPoint(c) ? c : c.value("at", json())) == at; }))
          lists["columns"].push_back({{"at", at}, {"storey", it.storey}});
      }
    for (const char* key : {"interior_sills", "interior_studs"}) {
      const bool sills = std::string(key) == "interior_sills";
      if (sills && it.storey != 1) continue;
      json list = json::array();
      for (const json& e : lists[key]) {
        const bool own = e.is_object() && e.contains("wall") && e.at("wall") == it.id;
        if (own && gone) continue;
        if (!e.is_object() || !isPoint(e.value("from", json())) || !isPoint(e.value("to", json())) || lineOf(e.at("from"), it.alongX) != line ||
            lineOf(e.at("to"), it.alongX) != line || (!sills && e.value("storey", 0) != it.storey) || gone) {
          list.push_back(e);
          continue;
        }
        const int s0 = std::min(placeOn(e.at("from"), it.alongX), placeOn(e.at("to"), it.alongX)),
                  s1 = std::max(placeOn(e.at("from"), it.alongX), placeOn(e.at("to"), it.alongX));
        for (int k = s0, start = s0; k < s1; ++k) {
          const auto goes = [&](int b) {
            if (own) return true;
            const gp_Pnt q0 = worldOf(pointOf(b, line, it.alongX)), q1 = worldOf(pointOf(b + 1, line, it.alongX));
            return reached(b) && reached(b + 1) && !wallAt(gp_Pnt((q0.X() + q1.X()) / 2, (q0.Y() + q1.Y()) / 2, 0), it.storey, worldX);
          };
          if (k + 1 < s1 && goes(k + 1) == goes(k)) continue;
          json part = e;
          const int to1 = goes(k) ? next : line;
          part["from"] = pointOf(start, to1, it.alongX), part["to"] = pointOf(k + 1, to1, it.alongX);
          list.push_back(part);
          start = k + 1;
        }
      }
      lists[key] = list;
    }
  }
  for (const auto& [key, list] : lists)
    if (list != before.at(key) || (p.grid && !list.empty())) p.inputs[key] = list;
  if (p.grid) {
    p.inputs["grid"] = f.manifest.at("grid");
    if (!added.empty()) {
      json secondary = f.inputs.contains("secondary_axes") && f.inputs.at("secondary_axes").is_object() ? f.inputs.at("secondary_axes") : json::object();
      for (const char* family : {"x", "y"}) {
        json list = json::array();
        const json was = secondary.value(family, json::array());
        const auto& now = family[0] == 'x' ? nowX : nowY;
        for (const auto& s : was) list.push_back(s.is_number_integer() && now.count(s.get<int>()) ? json(now.at(s.get<int>())) : s);
        if (added.count(family))
          for (const auto& name : added.at(family)) list.push_back(name);
        if (!list.empty()) secondary[family] = list;
      }
      p.inputs["secondary_axes"] = secondary;
    }
  }

  // The walls of the calculation.
  json walls = json::array();
  for (json w : p.walls.at("walls")) {
    const std::string id = w.value("id", std::string());
    const auto it = std::find_if(p.items.begin(), p.items.end(), [&](const FitItem& i) { return i.id == id; });
    if (it != p.items.end() && it->action == "remove") {
      p.any = true;
      continue;
    }
    if (it != p.items.end() && (it->action == "move" || it->action == "move_line")) {
      p.any = true;
      double line = it->to->line;
      const auto& axes = it->alongX ? grid.y : grid.x;
      const auto axis = std::find_if(axes.begin(), axes.end(), [&](const auto& ax) { return ax.id == it->lineId; });
      if (axis != axes.end()) line += axis->offset - it->offset;
      const bool worldX = it->span.direction == "X";
      const json start = w.value("start", json());
      const bool turned = start.is_array() && start.size() >= 2 && std::abs(start[worldX ? 0 : 1].get<double>() - it->span.b) < 1;
      const double s0 = turned ? it->span.b : it->span.a, s1 = turned ? it->span.a : it->span.b;
      for (const char* k : {"grid", "start_axes", "end_axes"}) w.erase(k);
      w["start"] = worldX ? json::array({s0, line}) : json::array({line, s0});
      w["end"] = worldX ? json::array({s1, line}) : json::array({line, s1});
      if (w.contains("bearing_wall")) {
        w["bearing_wall"]["host"] = it->to->id;
        if (axis != axes.end())
          for (const char* k : {"from", "to"}) {
            const auto at = f.named(w.at("bearing_wall").value(k, std::string()));
            if (at) w["bearing_wall"][k] = it->alongX ? f.grid.x.at(at->first).name + "/" + axis->name : axis->name + "/" + f.grid.y.at(at->second).name;
          }
      }
    }
    // Lane wronganswer1: an end on a line that goes along (a wall across the moved one, set by 「X3/Y2 to X3/Y3」): its brace goes to
    // the line's new place with the frame, and its length in the calculation stayed the old one.
    if (w.contains("bearing_wall") && w.at("bearing_wall").is_object()) {
      const auto named = [&](const std::string& axis) {
        for (const char* k : {"from", "to"}) {
          const std::string at = w.at("bearing_wall").value(k, std::string());
          const auto slash = at.find('/');
          if (slash != std::string::npos && (at.substr(0, slash) == axis || at.substr(slash + 1) == axis)) return true;
        }
        return false;
      };
      for (const FitItem& line : p.items) {
        if (line.action != "move_line") continue;
        const auto& axes = line.alongX ? grid.y : grid.x;
        const auto& before = line.alongX ? f.grid.y : f.grid.x;
        const auto now = std::find_if(axes.begin(), axes.end(), [&](const auto& ax) { return ax.id == line.lineId; });
        const auto old = std::find_if(before.begin(), before.end(), [&](const auto& ax) { return ax.id == line.lineId; });
        if (now == axes.end() || old == before.end() || !named(old->name)) continue;
        const std::size_t c = line.span.direction == "X" ? 1 : 0;
        if (it != p.items.end() && it->span.direction == line.span.direction) continue;  // (put on its own line above)
        const double to = line.to->line + now->offset - line.offset, from = to - (now->offset - old->offset);
        for (const char* end : {"start", "end"})
          if (const json at = w.value(end, json()); at.is_array() && at.size() >= 2 && at[c].is_number() && std::abs(at[c].get<double>() - from) < 1) w[end][c] = to;
      }
    }
    walls.push_back(w);
  }
  p.walls["walls"] = walls;
  return p;
}

json putFit(doc::Modeler& target, const FitPlan& p, const json& a, json& foundations) {
  json how = a;
  if (!how.contains("on_modified")) how["on_modified"] = "preserve";  // parts put right by hand stay (framefix2, lowerfix2)
  // A frame of before lane sameid1 / framefix1 has no record of its lines and of its parts' places: made as it is once first, so
  // that what its inputs and the parts put right by hand name by the lines' numbers goes with the lines.
  json hosts = json::object();  // a wall deleted since is no wall with openings of the frame's any more
  if (const json was = p.frame.inputs.value("opening_hosts", json::array()); was.is_array()) {
    json left = json::array();
    for (const auto& h : was)
      if (h.is_string() && target.document().find(h.get<std::string>())) left.push_back(h);
    if (left != was) hosts["opening_hosts"] = left;
  }
  if (p.grid && !(p.frame.manifest.contains("grid_lines") && p.frame.manifest.contains("part_places"))) generate(target, p.frame.id, hosts, how);
  if (p.grid) {
    const std::string gridId = p.frame.manifest.at("grid").get<std::string>();
    // A line that goes where its wall is already must not take the walls pinned to it along once more: let go, and pinned again there.
    std::vector<doc::ObjectId> pinned;
    for (const auto& it : p.items) {
      if (it.action != "move_line") continue;
      for (const doc::Object& o : target.document().objects())
        if (const std::string pin = attr(o, "wall_grid_pin"); pin.find("\"" + it.lineId + "\"") != std::string::npos && pin.find(gridId) != std::string::npos &&
                                                              std::find(pinned.begin(), pinned.end(), o.id) == pinned.end())
          pinned.push_back(o.id);
    }
    if (!pinned.empty())
      if (const auto loose = target.unpinFromGrid(pinned); !loose) refuse("GRID", "壁の通り芯への留めを外せません：" + loose.error(), "壁のロックを外してから、もう一度");
    if (const auto done = target.setGrid(gridId, *p.grid); !done) refuse("GRID", "通り芯を直せません：" + done.message(), "通り芯を直してから、もう一度");
    if (!pinned.empty()) target.pinToGrid(pinned, gridId);  // those whose ends are on crossings
  }
  json told = json::array();  // what the frame made again asks a person to look at
  if (!p.inputs.empty()) {
    json inputs = p.inputs;
    inputs.update(hosts);
    const json made = makeFrame(target, p.frame.id, inputs, how, foundations);
    for (const auto& w : made.value("warnings", json::array()))
      if (w.is_string() && w.get<std::string>().rfind("要確認", 0) == 0) told.push_back(w);
  }
  if (const auto done = target.setWallCalculation(p.walls.dump()); !done)
    refuse("WALLS", "壁量の計算に入れられません：" + done.message(), "木造 › 木造の壁量... の窓で入力を確かめます");
  // What was moved has to stand on its wall now.
  const auto after = checkWallQuantity(target.document());
  const json report = after ? json::parse(*after) : json::object();
  for (const auto& o : report.value("walls_off", json::array()))
    for (const auto& it : p.items)
      if (it.id == o.value("id", std::string()) && (it.action == "move" || it.action == "move_line"))
        refuse("WALLS", "移した耐力壁がまだ壁と合いません：" + o.value("text", std::string()), "壁の位置を通り芯に合わせるか、耐力壁を外して入れ直します");
  return told;
}
}  // namespace

nlohmann::json fitWallHeights(doc::Modeler& m, const nlohmann::json& a) {
  const bool preview = a.value("preview", true), all = a.value("all", false);
  if (a.contains("expected_revision") && a.at("expected_revision") != m.history().revision()) throw std::runtime_error("The model changed; preview again");
  if (!preview && !a.contains("expected_revision") && !m.history().inGroup())
    throw std::runtime_error("Preview first and supply expected_revision, or apply inside a revision-checked batch/proposal");
  std::set<std::string> only;
  if (a.contains("walls"))
    for (const auto& id : a.at("walls")) only.insert(id.get<std::string>());
  json inputs = json::parse(normalizeWallInputs(m.document().settings().wallCalculation));
  std::map<std::string, doc::WallHeight> read;
  for (auto& h : doc::wallHeightsOf(m.document())) read[h.id] = h;
  json out = {{"preview", preview}, {"items", json::array()}, {"unread", json::array()}};
  for (auto& w : inputs["walls"]) {
    const std::string id = w.value("id", std::string());
    if (!only.empty() && !only.erase(id)) continue;
    const auto it = read.find(id);
    if (it == read.end()) {
      out["unread"].push_back(id);
      continue;
    }
    const doc::WallHeight& h = it->second;
    if (!h.isShort() && !(all && *h.given > h.model + doc::kHeightShort)) continue;
    out["items"].push_back({{"id", id}, {"floor", h.floor}, {"given_mm", h.given ? json(*h.given) : json(nullptr)}, {"model_mm", h.model}});
    w["height_mm"] = h.model;
  }
  if (!only.empty() && a.contains("walls")) throw std::runtime_error("壁量計算に無い壁です：" + *only.begin());
  const auto n = out["items"].size();
  out["status"] = n == 0 ? "nothing" : "ok";
  out["text"] = n == 0 ? "モデルの高さ（横架材の上端の間）より小さい壁はありません" : std::to_string(n) + " 枚の壁の高さを、モデルの横架材の上端の間の高さに" + (preview ? "します" : "しました");
  if (n > 0 && !preview)
    if (const auto done = m.setWallCalculation(inputs.dump()); !done) throw std::runtime_error(done.message());
  if (n > 0 && preview) out["apply"] = {{"preview", false}, {"expected_revision", m.history().revision()}};
  return withRevision(out, m);
}

nlohmann::json fitBearingWalls(doc::Modeler& m, const nlohmann::json& a) {
  const bool preview = a.value("preview", true);
  if (a.contains("expected_revision") && a.at("expected_revision") != m.history().revision())
    throw std::runtime_error("The model changed; preview again");
  json out = {{"preview", preview}, {"items", json::array()}};
  FitPlan p;
  try {
    p = fitPlan(m, a);
  } catch (const Refused& r) {
    if (!preview) throw std::runtime_error(refusalText(r.list, "耐力壁を今の壁に合わせられません（何も変えていません）。"));
    out["status"] = "refused", out["refused"] = refusalsJson(r.list);
    return withRevision(out, m);
  }
  if (p.items.empty()) {
    out["status"] = "nothing", out["text"] = "描いた壁と合わない耐力壁はありません";
    return withRevision(out, m);
  }
  std::set<std::pair<std::string, std::string>> rows;
  int undecided = 0;
  for (const auto& it : p.items) {
    json row = {{"id", it.id}, {"floor", it.floor}, {"direction", it.span.direction}, {"action", it.action}, {"text", it.text}};
    if (it.to) row["to_wall"] = it.to->id;
    if (!it.candidates.empty()) row["candidates"] = it.candidates;
    out["items"].push_back(row);
    rows.insert({it.floor, it.span.direction});
    undecided += it.action == "choose" || it.action == "refused";
  }
  out["undecided"] = undecided;
  if (!p.any) {
    if (!preview) throw std::runtime_error("移す先が決まらないので、何も変えていません。" + p.items.front().text);
    out["status"] = "refused";
    out["refused"] = json::array();
    for (const auto& it : p.items) out["refused"].push_back({{"rule", "WALLS"}, {"reason", it.text}, {"fix", "移す先の壁（to）か、外す耐力壁（remove）を選びます"}});
    return withRevision(out, m);
  }
  const auto effect = [&](const Document& before, const Document& after, const json& foundations) {
    out["effect"] = {{"rows", json::array()}, {"foundations_remade", foundations}};
    for (const auto& [floor, direction] : rows)
      out["effect"]["rows"].push_back({{"floor", floor}, {"direction", direction}, {"before", quantityOf(before, floor, direction, "").value("row", json())},
                                       {"after", quantityOf(after, floor, direction, "").value("row", json())}});
  };
  if (preview) {
    doc::Modeler scratch;
    scratch.copyFrom(m);
    json foundations = json::array();
    try {
      if (const json told = putFit(scratch, p, a, foundations); !told.empty()) out["frame_warnings"] = told;
      effect(m.document(), scratch.document(), foundations);
      const json more = diffFails(failsOf(m.document()), failsOf(scratch.document()));
      json& fails = out["effect"]["new_fails"] = json::array();
      for (const auto& row : more)  // the pairs themselves say it: not the sum of them
        if (row.value("reason_code", std::string()) != "collisions_found") fails.push_back(row);
    } catch (const Refused& r) {
      out["status"] = "refused", out["refused"] = refusalsJson(r.list);
      return withRevision(out, m);
    }
    out["status"] = "ok";
    out["apply"] = {{"preview", false}, {"expected_revision", m.history().revision()}};
    return withRevision(out, m);
  }
  if (!a.contains("expected_revision") && !m.history().inGroup())
    throw std::runtime_error("Preview first and supply expected_revision, or apply inside a revision-checked batch/proposal");
  const Document before = m.document();
  const int openBefore = m.history().groupDepth();
  m.history().beginGroup("耐力壁を今の壁に合わせる");
  try {
    json foundations = json::array();
    if (const json told = putFit(m, p, a, foundations); !told.empty()) out["frame_warnings"] = told;
    m.history().endGroup();
    effect(before, m.document(), foundations);
  } catch (const Refused& r) {
    m.history().abortTo(openBefore);
    throw std::runtime_error(refusalText(r.list, "耐力壁を今の壁に合わせられません（何も変えていません）。"));
  } catch (...) {
    m.history().abortTo(openBefore);
    throw;
  }
  out["status"] = "ok";
  return withRevision(out, m);
}

nlohmann::json bearingWalls(const doc::Modeler& m) {
  const Document& d = m.document();
  json out = {{"walls", json::array()}};
  const json in = savedWalls(d);
  if (!in.is_object()) return withRevision(out, m);
  json report;
  if (const auto r = checkWallQuantity(d)) report = json::parse(*r);
  for (const auto& w : in.value("walls", json::array())) {
    if (!w.contains("bearing_wall")) continue;
    const auto& b = w.at("bearing_wall");
    json row = {{"id", w.value("id", std::string())}, {"floor", w.value("floor", std::string())},
                {"direction", w.value("direction", std::string())}, {"storey", b.value("storey", 1)},
                {"from", b.value("from", std::string())}, {"to", b.value("to", std::string())},
                {"start", w.value("start", json())}, {"end", w.value("end", json())},
                {"kind", w.value("spec", std::string())}, {"pattern", b.value("pattern", std::string("panel"))},
                {"brace_section", b.value("brace_section", json())}, {"columns_added", b.value("columns_added", json::array())},
                {"verified", w.value("verified", false)}, {"height_mm", w.value("height_mm", json())},
                {"frame", b.value("frame", json())}, {"host", b.value("host", json())}};
    if (w.contains("spec2")) row["kind2"] = w.at("spec2");
    // the frame's braces made for it, now
    json braces = json::array();
    for (const auto& fb : frameBraces(d)) {
      const Object* o = d.find(fb.id);
      if (!o || attr(*o, "bearing_wall") != row["id"].get<std::string>()) continue;
      braces.push_back({{"id", fb.id}, {"key", fb.name}, {"low_columns", fb.low.posts}, {"high_columns", fb.high.posts},
                        {"low_horizontals", fb.low.horizontals}, {"high_horizontals", fb.high.horizontals}});
    }
    row["frame_braces"] = braces;
    // Lane facepanel (M-7): the 面材's spec, what in it does not meet the notice's row, and its frame parts now (the
    // sheets with their material, thickness, nail and spacing; the studs under the joints; the 受け材).
    if (w.contains("panel")) {
      json panel = w.at("panel");
      row["panel"] = panel;
      row["panel_problems"] = panelProblems(panel.value("item", std::string()), panel);
      if (w.contains("panel2") && w.at("panel2").is_object()) {  // lane refbuild1: the other face
        row["panel2"] = w.at("panel2");
        for (const auto& why : panelProblems(w.at("panel2").value("item", std::string()), w.at("panel2")))
          row["panel_problems"].push_back("反対の面：" + why);
      }
      json sheets = json::array(), studs = json::array(), blocks = json::array();
      for (const auto& o : d.objects()) {
        if (attr(o, "bearing_wall") != row["id"].get<std::string>()) continue;
        const std::string kind = attr(o, "kind");
        if (kind == "wall_panel") {
          json sheet = {{"id", o.id}, {"key", attr(o, "frame_key")}, {"sheet", attr(o, "panel_sheet")}};
          for (const char* k : {"panel_face", "panel_material", "panel_material_name", "panel_thickness_mm", "panel_nail", "panel_edge_spacing_mm",
                                "panel_field_spacing_mm", "panel_grade", "panel_exterior", "panel_nails_estimate", "panel_on_floor"})
            if (!attr(o, k).empty()) sheet[std::string(k).substr(6)] = attr(o, k);
          sheets.push_back(sheet);
        } else if (kind == "stud") {
          studs.push_back({{"id", o.id}, {"key", attr(o, "frame_key")}, {"for", attr(o, "panel_support")}});
        } else if (kind == "panel_blocking") {
          blocks.push_back({{"id", o.id}, {"key", attr(o, "frame_key")}});
        }
      }
      row["panel_sheets"] = sheets;
      row["panel_studs"] = studs;
      row["panel_blocking"] = blocks;
    }
    // Lane outerface1: its sheets against the timbers they are nailed to
    for (const auto& notice : report.value("panel_contact_notices", json::array()))
      for (const auto& own : notice.value("per_wall", json::array()))
        if (own.value("wall", std::string()) == row["id"])
          row["panel_contact"] = {{"status", "要確認"}, {"max_gap_mm", own.at("max_gap_mm")}, {"text", "面材の裏が" + own.at("text").get<std::string>() + "離れています"}, {"basis", notice.at("basis")}};
    // its share of the wall quantity, and its storey and direction's row
    for (const auto& r : report.value("walls", json::array()))
      if (r.value("id", std::string()) == row["id"]) {
        json q = json::object();
        for (const char* key : {"ratio", "length_mm", "effective_m", "status", "reasons", "height_factor"})
          if (r.contains(key)) q[key] = r.at(key);
        q["counted"] = r.value("reasons", json::array()).empty();
        row["wall_quantity"] = q;
      }
    for (const auto& r : report.value("rows", json::array()))
      if (r.value("floor", std::string()) == row["floor"] && r.value("direction", std::string()) == row["direction"])
        row["storey_row"] = {{"existing_m", r.value("existing_m", json())}, {"required_m", r.value("required_m", json())},
                             {"status", r.value("status", json())}}, carryLeftOut(r, row["storey_row"]);
    // the end columns' joints
    std::vector<gp_Pnt> ends;
    for (const char* key : {"start", "end"})
      if (w.contains(key) && w.at(key).is_array() && w.at(key).size() >= 2)
        ends.emplace_back(w.at(key)[0].get<double>(), w.at(key)[1].get<double>(), 0);
    row["hardware"] = jointsAt(d, row["floor"].get<std::string>(), ends);
    out["walls"].push_back(row);
  }
  out["notice"] = report.value("notice", std::string());
  out["count"] = out["walls"].size();
  return withRevision(out, m);
}

nlohmann::json bearingWallChoices(const doc::Modeler& m, const std::vector<doc::ObjectId>& selection) {
  const Document& d = m.document();
  json out = {{"intervals", json::array()}, {"kinds", json::array()}};
  const json in = savedWalls(d);
  json table = tableOf(in);
  // Lane facepanel (M-7): the current table's rows the saved one lacks are offered too (added with the wall).
  const json current = json::parse(wallTables());  // kept: a loop over a part of what is gone reads freed memory
  for (const auto& [id, e] : current.at("entries").items())
    if (!table.at("entries").contains(id)) table["entries"][id] = e;
  // Lane wallrates: in the notice's order: the braces (片掛け, then たすき掛け, by section), 別表第一's 木ずり, 別表第二
  // (一)〜(十四), then the rows of the person's own table.
  std::vector<std::pair<std::tuple<int, double, std::string>, json>> kinds;
  for (const auto& [id, e] : table.at("entries").items()) {
    if (e.contains("combined")) continue;
    json kind = {{"id", id}, {"name", e.value("name", id)}, {"ratio", e.value("ratio", json())}, {"brace", e.value("brace", false)}};
    std::string item;
    if (!e.value("brace", false))
      if (item = panelItemOf(e, id); !item.empty()) kind["panel"] = panelChoices(item);
    const auto bw = kindsData().at("kinds");
    int group = 9;
    double order = 0;
    if (e.value("brace", false) && bw.contains(id)) {
      group = bw.at(id).value("pattern", std::string()) == "cross" ? 1 : 0;
      order = e.value("ratio", 0.0);
    } else if (e.contains("table1_item")) {
      group = 2;
      order = e.value("ratio", 0.0);
    } else if (!item.empty()) {
      group = 3;
      order = std::stod(item);
    } else if (const std::string no = e.value("notice_item", std::string()); no == "3" || no == "4" || no == "5" || no == "7") {
      // Lane wallrates3: 告示1100号 第一第三号 (胴縁), 第四号 (真壁の受け材), 第五号 (貫), 第七号 (土塗壁), each by its table's item.
      group = no == "3" ? 4 : no == "4" ? 5 : no == "5" ? 6 : 7;
      const std::string n = e.value("table3_item", e.value("table5_item", std::string("0")));
      order = std::stod(n);
    }
    kinds.push_back({{group, order, id}, kind});
  }
  std::stable_sort(kinds.begin(), kinds.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
  for (auto& [key, kind] : kinds) out["kinds"].push_back(std::move(kind));
  if (selection.empty()) return out;
  try {
    const Frame f = frameOf(m, "");
    const auto add = [&](const json& args, const std::pair<int, int>& s, const std::pair<int, int>& e, int storey) {
      const double length = f.at(s.first, s.second).Distance(f.at(e.first, e.second));
      json row = {{"args", args}, {"from", f.name(s.first, s.second)}, {"to", f.name(e.first, e.second)}, {"storey", storey},
                  {"length_mm", std::llround(length)}};
      // Lane blankwalk5: where it stands, for the screen to light it (the two ends in plan, its foot and its head).
      const gp_Pnt p = f.at(s.first, s.second), q = f.at(e.first, e.second);
      row["ends_mm"] = {{p.X(), p.Y()}, {q.X(), q.Y()}};
      row["z_mm"] = {f.base(storey), f.top(storey)};
      row["label"] = std::to_string(storey) + "階 " + f.name(s.first, s.second) + "〜" + f.name(e.first, e.second) + "（" +
                     std::to_string(std::llround(length)) + " mm）";
      Interval iv{storey, s, e, s.second == e.second};
      if (!openingsOver(m, f, iv).empty()) row["blocked"] = "開口があります";
      for (const auto& b : f.inputs.value("braces", json::array()))
        if (sameRun(b, storey, s, e, true)) row["blocked"] = "もう筋かいがあります";
      out["intervals"].push_back(row);
    };
    // Lane guidefix1 (docs/lanes/guide2.md 不具合 11): several walls: the bays of each, for add_bearing_walls at once.
    const bool walls = selection.size() > 1 && std::all_of(selection.begin(), selection.end(), [&](const doc::ObjectId& id) {
      const doc::Object* o = d.find(id);
      return o && attr(*o, "kind") == "wall";
    });
    if (walls) {
      for (const doc::ObjectId& id : selection) {
        const json one = bearingWallChoices(m, {id});
        for (const auto& row : one.at("intervals")) {
          const auto same = std::find_if(out["intervals"].begin(), out["intervals"].end(), [&](const json& r) {
            return r.at("storey") == row.at("storey") && r.at("from") == row.at("from") && r.at("to") == row.at("to");
          });
          if (same == out["intervals"].end()) out["intervals"].push_back(row);
        }
        if (one.contains("problem") && !out.contains("problem")) out["problem"] = one.at("problem");
      }
      return out;
    }
    if (selection.size() == 2) {
      json a = {{"columns", selection}};
      const Resolved r = resolve(m, a);
      add(a, r.iv.from, r.iv.to, r.iv.storey);
      return out;
    }
    if (selection.size() != 1) return out;
    const Object* wall = d.find(selection.front());
    if (!wall || attr(*wall, "kind") != "wall") return out;
    // the whole wall, then bay by bay between the grid crossings on it
    const Resolved r = resolve(m, json{{"wall", wall->id}});
    const auto& [i, j] = r.iv.from;
    const auto& [u, v] = r.iv.to;
    const bool alongX = j == v;
    const int lo = alongX ? std::min(i, u) : std::min(j, v), hi = alongX ? std::max(i, u) : std::max(j, v);
    for (int k = lo; k < hi; ++k) {
      const std::pair<int, int> s = alongX ? std::make_pair(k, j) : std::make_pair(i, k);
      const std::pair<int, int> e = alongX ? std::make_pair(k + 1, j) : std::make_pair(i, k + 1);
      add(json{{"wall", wall->id}, {"from", f.name(s.first, s.second)}, {"to", f.name(e.first, e.second)}}, s, e, r.iv.storey);
    }
  } catch (const Refused& r) {
    out["problem"] = r.list.empty() ? std::string() : r.list.front().reason + " " + r.list.front().fix;
  } catch (const std::exception& e) {
    out["problem"] = e.what();
  }
  return out;
}

// Lane gui2 (docs/453 §2.3): the bearing walls a drawn wall holds (add_bearing_wall's host), or the one `id` names,
// read from the wall calculation alone (cheap: for the properties panel's 「耐力壁を外す」).
nlohmann::json bearingWallsHosted(const doc::Document& d, const doc::ObjectId& wall, const std::string& id) {
  json out = json::array();
  const json in = savedWalls(d);
  if (!in.is_object()) return out;
  const json table = tableOf(in);
  const auto nameOf = [&](const std::string& kind) {
    const json entries = table.value("entries", json::object());
    return entries.contains(kind) ? entries.at(kind).value("name", kind) : kind;
  };
  for (const auto& w : in.value("walls", json::array())) {
    if (!w.contains("bearing_wall")) continue;
    const json& b = w.at("bearing_wall");
    const std::string wid = w.value("id", std::string());
    const bool hosted = !wall.empty() && b.value("host", json()).is_string() && b.at("host").get<std::string>() == wall;
    if (!hosted && (id.empty() || wid != id)) continue;
    json row = {{"id", wid}, {"kind", w.value("spec", std::string())}, {"kind_name", nameOf(w.value("spec", std::string()))},
                {"storey", b.value("storey", 1)}, {"from", b.value("from", std::string())}, {"to", b.value("to", std::string())},
                {"verified", w.value("verified", false)}};
    if (w.contains("spec2")) row["kind2_name"] = nameOf(w.at("spec2").get<std::string>());
    out.push_back(row);
  }
  return out;
}
// Lane fix1 (docs/lanes/fix1.md): one column of the frame at a grid crossing, in one storey, as the frame's own (generate_frame
// inputs.columns {at, storey}, the frame made again with its hand edits kept as the person chooses: on_modified). Previewed
// first: what it fixes and every new fail of check_structure it would bring (refused then, nothing changed). No section is
// chosen here: the frame's own column section (the person changes sections elsewhere; a bigger post is never proposed).
nlohmann::json addFrameColumn(doc::Modeler& m, const nlohmann::json& a) {
  const bool preview = a.value("preview", true);
  if (a.contains("expected_revision") && a.at("expected_revision") != m.history().revision())
    throw std::runtime_error("The model changed; preview the column again");
  try {
    const Frame f = frameOf(m, a.value("frame", std::string()));
    if (!a.contains("at")) refuse("INPUT", "柱を立てる所がありません", "at に通り芯の交点（\"X3/Y2\"）か [x, y] を渡します");
    std::optional<std::pair<int, int>> ij;
    const json& at = a.at("at");
    if (at.is_string()) ij = f.named(at.get<std::string>());
    else if (at.is_array() && at.size() >= 2) ij = f.index(gp_Pnt(at[0].get<double>(), at[1].get<double>(), 0), 1.0);
    if (!ij) refuse("INPUT", "架構の通り芯の交点ではありません", "通り芯の交点（\"X3/Y2\"）を選びます。交点の無い所は通り芯を足してから");
    const int storey = a.value("storey", 1);
    if (storey < 1 || storey > f.storeys) refuse("INPUT", "その階はこの架構にありません", "storey を 1 か 2 にします");
    const gp_Pnt p = f.at(ij->first, ij->second);
    if (const auto there = columnAt(m.document(), p, f.base(storey), f.top(storey)))
      refuse("COLUMN", "そこには柱がもうあります（" + *there + "）", "ほかの交点を選びます");
    json columns = f.inputs.value("columns", json::array());
    columns.push_back({{"at", {ij->first, ij->second}}, {"storey", storey}});
    const json inputs = {{"columns", columns}};
    const auto before = failsOf(m.document());
    doc::Modeler scratch;
    scratch.copyFrom(m);
    json foundations = json::array();
    makeFrame(scratch, f.id, inputs, a, foundations);
    std::vector<Refusal> refusals;
    if (!columnAt(scratch.document(), p, f.base(storey), f.top(storey)))
      refusals.push_back({"G-4", "交点 " + f.name(ij->first, ij->second) + " に柱が立ちませんでした（" + std::to_string(storey) + " 階）",
                          "柱を受ける土台か梁のある交点を選びます"});
    const auto now = failsOf(scratch.document());
    json fresh = diffFails(before, now);
    if (!fresh.empty()) {  // the frame made again alone may change rows too: not this column's
      const auto base = failsMadeAgain(m, f.id, a);
      json kept = json::array();
      for (const auto& [key, row] : now)
        if (!before.count(key) && !base.count(key)) kept.push_back(row);
      fresh = kept;
    }
    for (const auto& row : fresh)
      refusals.push_back({row.value("rule", std::string()), "立てると新しく満たさない所が出ます：" + row.value("message", std::string()),
                          row.value("fix", std::string()).empty() ? "ほかの交点を選びます" : row.value("fix", std::string())});
    json out = {{"frame", f.id},
                {"at", f.name(ij->first, ij->second)},
                {"point", {p.X(), p.Y()}},
                {"storey", storey},
                {"effect", {{"fails_before", before.size()}, {"fails_after", now.size()}, {"fails_fixed", diffFails(now, before)},
                            {"foundations_remade", foundations}}},
                {"status", refusals.empty() ? "ok" : "refused"},
                {"refused", refusalsJson(refusals)}};
    if (preview) {
      out["preview"] = true;
      out = withRevision(out, m);
      if (refusals.empty()) out["apply"] = {{"preview", false}, {"expected_revision", m.history().revision()}};
      return out;
    }
    if (!refusals.empty()) throw Refused(refusals);
    if (!a.contains("expected_revision") && !m.history().inGroup())
      throw std::runtime_error("Preview first and supply expected_revision, or apply inside a revision-checked batch/proposal");
    const int openBefore = m.history().groupDepth();
    m.history().beginGroup("架構に柱を立てる");
    try {
      json made = json::array();
      makeFrame(m, f.id, inputs, a, made);
      m.history().endGroup();
    } catch (...) {
      m.history().abortTo(openBefore);
      throw;
    }
    out["preview"] = false;
    return withRevision(out, m);
  } catch (const Refused& r) {
    if (!preview) {
      std::string text = "柱を立てられません（何も変えていません）。";
      for (const auto& x : r.list) text += "［" + x.rule + "］" + x.reason + " 直し方：" + x.fix + "　";
      throw std::runtime_error(text);
    }
    return withRevision({{"preview", true}, {"status", "refused"}, {"refused", refusalsJson(r.list)}}, m);
  }
}
// Lane fix2 (docs/lanes/fix2.md): the wall calculation's table row of a kind (name, ratio, conditions), the table the
// project saved, else the current one. Read only.
nlohmann::json bearingWallKindRow(const doc::Document& d, const std::string& kind) {
  const json table = tableOf(savedWalls(d));
  const json entries = table.value("entries", json::object());
  return entries.contains(kind) ? entries.at(kind) : json();
}

// Lane structfig1 (add_bearing_walls raise_joints): the 金物 put at the column ends that were enough for the N値 and are not any more with the
// walls: each to the method now needed. {key: {was, mark}}.
json jointsToRaise(const Document& before, const Document& after) {
  const auto& methods = jointMethods();
  const auto rank = [&](const std::string& mark) {
    for (std::size_t k = 0; k < methods.size(); ++k)
      if (methods[k].mark == mark) return static_cast<int>(k);
    return -1;
  };
  const auto shorts = [&](const Document& d) {
    std::map<std::string, std::pair<std::string, std::string>> out;
    const auto n = columnNValues(d);
    if (!n) return out;
    const json report = json::parse(*n);
    for (const auto& c : report.value("columns", json::array())) {
      const json put = c.value("installed", json::object());
      for (const char* end : {"head", "foot"}) {
        if (!put.contains(end) || !put.at(end).is_string()) continue;
        const std::string have = put.at(end).get<std::string>(), need = c.value(end, std::string()), key = c.value(std::string(end) + "_key", std::string());
        if (!key.empty() && rank(need) >= 0 && rank(have) < rank(need)) out[key] = {have, need};
      }
    }
    return out;
  };
  json out = json::object();
  using Shorts = std::map<std::string, std::pair<std::string, std::string>>;
  static std::mutex mutex;  // (those of the model the walls are tried on, again and again)
  static std::pair<std::uint64_t, Shorts> kept;
  const std::uint64_t model = before.contentStamp();
  Shorts was;
  {
    const std::lock_guard<std::mutex> lock(mutex);
    if (model == 0 || kept.first != model) kept = {model, shorts(before)};
    was = kept.second;
  }
  for (const auto& [key, marks] : shorts(after))
    if (!was.count(key)) out[key] = {{"was", marks.first}, {"mark", marks.second}};
  return out;
}

// Lane fix2: several bearing walls put in together, the frame made again ONCE for all of them (add_bearing_walls).
// Each wall is planned on the model as it is (as add_bearing_wall plans it: refused with the reason as before); their
// frame inputs and wall-calculation walls are merged; then the frame is made again once and checked once: the end columns
// stand (G-4), no new fail of check_structure (a fail the frame made again alone brings is told apart, as before).
nlohmann::json addBearingWalls(doc::Modeler& m, const nlohmann::json& a, const std::function<void(const std::string&)>& step) {
  const bool preview = a.value("preview", true);
  if (a.contains("expected_revision") && a.at("expected_revision") != m.history().revision())
    throw std::runtime_error("The model changed; preview the bearing walls again");
  const json list = a.value("walls", json::array()), better = a.value("raise", json::array());
  if (!list.is_array() || !better.is_array() || (list.empty() && better.empty())) throw std::runtime_error("walls: the bearing walls to put in (each as add_bearing_wall's args)");
  const auto say = [&](const std::string& what) {
    if (step) step(what);
  };
  try {
    const Document& d = m.document();
    const Frame f = frameOf(m, a.value("frame", std::string()));
    // the ids: free bwN for those not given (each planned on the same model would take the same one)
    std::set<std::string> ids;
    const json saved = savedWalls(d);
    if (saved.is_object())
      for (const auto& w : saved.value("walls", json::array())) ids.insert(w.value("id", std::string()));
    int next = 1;
    say("耐力壁の区間を確かめています");
    std::vector<Plan> plans;
    for (json w : list) {
      if (!w.contains("id")) {
        while (ids.count("bw" + std::to_string(next))) ++next;
        w["id"] = "bw" + std::to_string(next);
      }
      ids.insert(w.at("id").get<std::string>());
      if (a.contains("on_modified") && !w.contains("on_modified")) w["on_modified"] = a.at("on_modified");
      plans.push_back(plan(m, w));
    }
    // the frame's inputs after all of them, and the wall calculation after all of them
    json merged = json::object();
    json wallInputs = plans.empty() ? saved : plans.front().wallInputs;
    std::vector<Raise> raises;  // lane structfig1
    for (const json& r : better) raises.push_back(raiseOf(m, f, saved, r));
    for (const Plan& p : plans) {
      for (const auto& [key, items] : p.frameInputs.items()) {
        json& into = merged.contains(key) ? merged[key] : (merged[key] = f.inputs.value(key, json::array()));
        for (const auto& item : items)
          if (std::find(into.begin(), into.end(), item) == into.end()) into.push_back(item);
      }
      if (p.wallInputs.contains("table_snapshot") && p.wallInputs.at("table_snapshot").is_object()) {
        const json entries = p.wallInputs.at("table_snapshot").value("entries", json::object());  // kept: items() of a temporary dangles
        for (const auto& [id, row] : entries.items()) wallInputs["table_snapshot"]["entries"][id] = row;
      }
    }
    json walls = wallInputs.value("walls", json::array());
    for (const Raise& r : raises) {
      for (json& w : walls)
        if (w.value("id", std::string()) == r.id) w = r.entry;
      if (!r.added.empty() && (!wallInputs.contains("table_snapshot") || !wallInputs.at("table_snapshot").is_object())) wallInputs["table_snapshot"] = json::parse(wallTables());
      for (const auto& [id, row] : r.added.items()) wallInputs["table_snapshot"]["entries"][id] = row;
      if (r.panels.empty()) continue;
      const json now = merged.contains("panels") ? merged.at("panels") : f.inputs.value("panels", json::array());
      json kept = json::array();
      for (const json& p : now)
        if (!p.is_object() || p.value("wall", std::string()) != r.id) kept.push_back(p);
      for (const json& p : r.panels) kept.push_back(p);
      merged["panels"] = kept;
    }
    for (const Plan& p : plans) walls.push_back(p.wallEntry);
    wallInputs["walls"] = walls;
    std::vector<Interval> places;  // of every wall put in or made better: what a new fail is about
    for (const Plan& p : plans) places.push_back(p.where.iv);
    for (const Raise& r : raises) places.push_back(r.iv);
    std::map<std::string, json> before;
    {
      SBR_PROBE("bearing walls: fails before");
      before = failsOf(d);
    }
    json raisedJoints = json::object();
    doc::Modeler untouched;  // (see below)
    const auto run = [&](doc::Modeler& target, json& foundations) {
      if (!merged.empty()) {
        say("架構を作り直しています（1 回）");
        SBR_PROBE("bearing walls: frame");
        makeFrame(target, f.id, merged, a, foundations);
      }
      // the height measured on the frame made again, unless given (as add_bearing_wall)
      probe::Laps lap("bearing walls");
      const std::vector<FrameBrace> braces = plans.empty() ? std::vector<FrameBrace>() : frameBraces(target.document());  // (once for all of them)
      for (auto& w : wallInputs["walls"])
        for (std::size_t k = 0; k < plans.size(); ++k)
          if (w.value("id", std::string()) == plans[k].id && !list.at(k).contains("height_mm"))
            if (const auto h = measuredHeight(target.document(), plans[k].id, braces)) w["height_mm"] = *h;
      std::set<std::string> free;  // lane structfig1: a 面材 wall's, from the 横架材 over and under it
      for (std::size_t k = 0; k < plans.size(); ++k)
        if (!list.at(k).contains("height_mm")) free.insert(plans[k].id);
      lap("measured");
      fillHeights(target.document(), wallInputs, free);
      lap("heights");
      if (const auto done = target.setWallCalculation(wallInputs.dump()); !done)
        refuse("WALLS", "壁量の壁を入れられません：" + done.message(), "木造 › 木造の壁量... の窓で入力を確かめます（AI は set_wall_calculation）");
      lap("put");
      if (!a.value("raise_joints", false)) return;
      raisedJoints = jointsToRaise(preview ? d : untouched.document(), target.document());
      std::map<std::string, std::string> marks;
      for (const auto& [key, j] : raisedJoints.items()) marks[key] = j.at("mark").get<std::string>();
      if (marks.empty()) return;
      if (const auto done = target.setColumnJoints(marks); !done) refuse("JOINTS", "柱頭・柱脚の金物を上げられません：" + done.message(), "柱頭・柱脚の金物の窓で入れます（AI は set_column_joints）");
      lap("joints");
    };
    // On a copy (preview) or on the model inside one undo step (apply; taken back whole on a refusal).
    doc::Modeler scratch;
    if (preview) scratch.copyFrom(m);
    doc::Modeler& target = preview ? scratch : m;
    json foundations = json::array();
    const int outer = target.history().groupDepth();
    const bool nested = outer > 0;
    // Lane houses6: the model as it was, to tell what the frame made again alone brings: applied, `m` itself is changed below.
    if (!preview && (!merged.empty() || a.value("raise_joints", false))) untouched.copyFrom(m);
    if (!preview) {
      if (!a.contains("expected_revision") && !nested)
        throw std::runtime_error("Preview first and supply expected_revision, or apply inside a revision-checked batch/proposal");
      target.history().beginGroup("耐力壁をまとめて入れる");
    }
    std::vector<Refusal> refusals;
    json fixed = json::array(), quantity = json::array(), hardware = json::array();
    std::map<std::string, json> now;
    try {
      run(target, foundations);
      say("確かめています");
      const Document& after = target.document();
      for (const Plan& p : plans) {
        const Interval& iv = p.where.iv;
        for (const auto& e : {f.at(iv.from.first, iv.from.second), f.at(iv.to.first, iv.to.second)})
          if (!columnAt(after, e, f.base(iv.storey), f.top(iv.storey)))
            refusals.push_back({"G-4", "端 " + mm(e.X()) + ", " + mm(e.Y()) + " に柱を立てられませんでした（" + std::to_string(iv.storey) + " 階、" + p.id + "）",
                                "その点に柱を立てられる区間（土台か、柱で受けた梁の上）を選びます"});
        hardware.push_back({{"id", p.id},
                            {"from", f.name(iv.from.first, iv.from.second)},
                            {"to", f.name(iv.to.first, iv.to.second)},
                            {"joints", jointsAt(after, p.floor, {f.at(iv.from.first, iv.from.second), f.at(iv.to.first, iv.to.second)})}});
      }
      {
        SBR_PROBE("bearing walls: fails after");
        now = failsOf(after);
      }
      json fresh = diffFails(before, now);
      if (!fresh.empty() && !merged.empty()) {
        SBR_PROBE("bearing walls: frame alone");
        say("架構だけ作り直した時の結果と比べています");
        const auto base = failsMadeAgain(preview ? m : untouched, f.id, a);
        json kept = json::array();
        for (const auto& [key, row] : now)
          if (!before.count(key) && !base.count(key)) kept.push_back(row);
        fresh = kept;
      }
      // Lane wallsfirst2: of several walls put in, which one a new fail is about: told by its ends (the braces are numbered anew).
      for (auto& row : fresh) {
        std::string whose;
        for (const auto& t : row.value("targets", json::array())) {
          const Object* o = t.is_string() ? after.find(t.get<std::string>()) : nullptr;
          if (!o || !o->attributes.count("frame_key")) continue;
          const Bnd_Box box = construction::lineBounds(after, *o);
          if (box.IsVoid()) continue;
          const gp_Pnt lo = box.CornerMin(), hi = box.CornerMax(), mid((lo.X() + hi.X()) / 2, (lo.Y() + hi.Y()) / 2, (lo.Z() + hi.Z()) / 2);
          if (attr(*o, "frame_key").rfind("brace", 0) != 0 && !o->attributes.count("bearing_wall")) continue;
          for (const Interval& iv : places) {
            const gp_Pnt s0 = f.at(iv.from.first, iv.from.second), e0 = f.at(iv.to.first, iv.to.second);
            if (mid.Z() < f.base(iv.storey) || mid.Z() > f.top(iv.storey)) continue;
            if (std::hypot(mid.X() - (s0.X() + e0.X()) / 2, mid.Y() - (s0.Y() + e0.Y()) / 2) > 200) continue;
            const std::string name = std::to_string(iv.storey) + " 階 " + f.name(iv.from.first, iv.from.second) + "〜" + f.name(iv.to.first, iv.to.second);
            if (whose.find(name) == std::string::npos) whose += (whose.empty() ? "" : "・") + name;
          }
        }
        if (!whose.empty()) row["message"] = "耐力壁 " + whose + "：" + row.value("message", std::string());
      }
      for (auto& r : refusalsOf(after, fresh)) refusals.push_back(std::move(r));
      fixed = diffFails(now, before);
      const auto q = checkWallQuantity(after);
      if (q)
        for (const auto& r : json::parse(*q).value("rows", json::array()))
          quantity.push_back({{"floor", r.value("floor", json())}, {"direction", r.value("direction", json())},
                              {"existing_m", r.value("existing_m", json())}, {"required_m", r.value("required_m", json())},
                              {"status", r.value("status", json())}}), carryLeftOut(r, quantity.back());
    } catch (...) {
      if (!preview) target.history().abortTo(outer);
      throw;
    }
    json completed;
    if (!preview) {
      if (!refusals.empty()) {
        target.history().abortTo(outer);
        throw Refused(refusals);
      }
      if (a.value("complete_when_enough", false)) {  // lane trialguide1
        std::set<std::string> storeys;
        for (const Plan& p : plans) storeys.insert(p.floor);
        for (const Raise& r : raises) storeys.insert(r.entry.value("floor", std::string()));
        try {
          completed = completeWhenEnough(target, storeys);
        } catch (...) {
          target.history().abortTo(outer);
          throw;
        }
      }
      target.history().endGroup();
    }
    json idsOut = json::array();
    for (const Plan& p : plans) idsOut.push_back(p.id);
    json raisedOut = json::array();
    for (const Raise& r : raises) raisedOut.push_back(r.id);
    json out = {{"preview", preview},
                {"walls", idsOut},
                {"status", refusals.empty() ? "ok" : "refused"},
                {"refused", refusalsJson(refusals)},
                {"effect", {{"fails_before", before.size()}, {"fails_after", now.size()}, {"fails_fixed", fixed},
                            {"wall_quantity_after", quantity}, {"hardware", hardware}, {"foundations_remade", foundations}}}};
    if (!raisedOut.empty()) out["raised"] = raisedOut;
    if (a.value("raise_joints", false)) out["joints_raised"] = raisedJoints;
    if (!completed.is_null()) out["walls_complete"] = completed;
    out = withRevision(out, m);
    if (preview && refusals.empty()) out["apply"] = {{"preview", false}, {"expected_revision", m.history().revision()}};
    return out;
  } catch (const Refused& r) {
    if (!preview) throw std::runtime_error(refusalText(r.list));
    return withRevision({{"preview", true}, {"status", "refused"}, {"refused", refusalsJson(r.list)}}, m);
  }
}

// Lane structview1.
nlohmann::json freeFrameCrossings(const doc::Modeler& m, std::pair<double, double> from, std::pair<double, double> to, double topMm) {
  json out = json::array();
  try {
    const Frame f = frameOf(m, "");
    int storey = 1;
    for (int s = 2; s <= f.storeys; ++s)
      if (std::abs(f.top(s) - topMm) < std::abs(f.top(storey) - topMm)) storey = s;
    const gp_Pnt a(from.first, from.second, 0), b(to.first, to.second, 0);
    const double length = a.Distance(b);
    if (length < 1) return out;
    const gp_Dir along(gp_Vec(a, b));
    for (int i = 0; i < static_cast<int>(f.grid.x.size()); ++i)
      for (int j = 0; j < static_cast<int>(f.grid.y.size()); ++j) {
        const gp_Pnt at = f.at(i, j);
        const gp_Vec to2(a, gp_Pnt(at.X(), at.Y(), 0));
        const double t = to2.Dot(gp_Vec(along));
        if (t < 100 || t > length - 100 || to2.Crossed(gp_Vec(along)).Magnitude() > 30) continue;
        if (columnAt(m.document(), at, f.base(storey), f.top(storey))) continue;
        out.push_back({{"at", f.name(i, j)}, {"storey", storey}, {"along_mm", t}});
      }
  } catch (const Refused&) {
    return json::array();
  }
  return out;
}
nlohmann::json crossingSills(const doc::Modeler& m, std::pair<double, double> from, std::pair<double, double> to, const std::vector<std::array<double, 4>>& others) {
  std::vector<json> found;
  try {
    const Frame f = frameOf(m, "");
    const double dx = to.first - from.first, dy = to.second - from.second, length = std::hypot(dx, dy);
    if (length < 1) return json::array();
    const double ux = dx / length, uy = dy / length;
    const int nx = static_cast<int>(f.grid.x.size()), ny = static_cast<int>(f.grid.y.size());
    const auto along = [&](const gp_Pnt& p) { return (p.X() - from.first) * ux + (p.Y() - from.second) * uy; };
    const auto off = [&](const gp_Pnt& p) { return (p.Y() - from.second) * ux - (p.X() - from.first) * uy; };
    // A crossing held by a beam that runs along the one asked about.
    const auto held = [&](const gp_Pnt& p) {
      return std::any_of(others.begin(), others.end(), [&](const auto& o) {
        const double vx = o[2] - o[0], vy = o[3] - o[1], l = std::hypot(vx, vy);
        if (l < 1 || std::abs(vx * uy - vy * ux) > 0.02 * l) return false;
        const double t = ((p.X() - o[0]) * vx + (p.Y() - o[1]) * vy) / l, c = std::abs((p.X() - o[0]) * vy - (p.Y() - o[1]) * vx) / l;
        return c < 60 && t > -60 && t < l + 60;
      });
    };
    for (int i = 0; i < nx; ++i)
      for (int j = 0; j < ny; ++j) {
        const gp_Pnt on = f.at(i, j);
        const double t = along(on);
        if (t < 300 || t > length - 300 || std::abs(off(on)) > 60) continue;
        const gp_Pnt next = i + 1 < nx ? f.at(i + 1, j) : f.at(i - 1, j);
        const bool alongX = std::abs(off(next) - off(on)) < 1;  // the beam goes along the grid's i
        for (const int way : {1, -1}) {
          int a = i, b = j;
          bool reached = false;
          while (!reached) {
            (alongX ? b : a) += way;
            if (a < 0 || b < 0 || a >= nx || b >= ny) break;
            reached = held(f.at(a, b));
          }
          if (!reached) continue;
          json sills = f.inputs.value("interior_sills", json::array());
          sills.push_back({{"from", {std::min(i, a), std::min(j, b)}}, {"to", {std::max(i, a), std::max(j, b)}}});
          found.push_back({{"frame", f.id}, {"at", alongX ? f.grid.x.at(static_cast<std::size_t>(i)).name : f.grid.y.at(static_cast<std::size_t>(j)).name}, {"from", {std::min(i, a), std::min(j, b)}}, {"to", {std::max(i, a), std::max(j, b)}},
                           {"from_name", f.name(std::min(i, a), std::min(j, b))}, {"to_name", f.name(std::max(i, a), std::max(j, b))}, {"off_mm", std::abs(t - length / 2)}, {"interior_sills", sills}});
        }
      }
  } catch (const Refused&) {
    return json::array();
  }
  std::stable_sort(found.begin(), found.end(), [](const json& l, const json& r) { return l.at("off_mm").get<double>() < r.at("off_mm").get<double>(); });
  return found;
}
void remakeFrame(doc::Modeler& m, const std::string& frame, const nlohmann::json& inputs, const nlohmann::json& args) {
  const int openBefore = m.history().groupDepth();
  m.history().beginGroup("架構を作り直す");
  try {
    json foundations = json::array();
    makeFrame(m, frame, inputs, args, foundations);
    m.history().endGroup();
  } catch (const Refused& r) {
    m.history().abortTo(openBefore);
    throw std::runtime_error(refusalText(r.list));
  } catch (...) {
    m.history().abortTo(openBefore);
    throw;
  }
}

// Lane fix2: a column of the frame at a grid crossing without making the frame again: the crossing, and none there yet.
// {status ok | refused, at, storey, reason}. The frame made again checks it at apply (add_frame_column).
nlohmann::json frameColumnCandidate(const doc::Modeler& m, const nlohmann::json& at, int storey) {
  try {
    const Frame f = frameOf(m, "");
    std::optional<std::pair<int, int>> ij;
    if (at.is_string()) ij = f.named(at.get<std::string>());
    else if (at.is_array() && at.size() >= 2) ij = f.index(gp_Pnt(at[0].get<double>(), at[1].get<double>(), 0), 1.0);
    if (!ij) return {{"status", "refused"}, {"reason", "架構の通り芯の交点ではありません"}};
    if (storey < 1 || storey > f.storeys) return {{"status", "refused"}, {"reason", "その階はこの架構にありません"}};
    if (columnAt(m.document(), f.at(ij->first, ij->second), f.base(storey), f.top(storey)))
      return {{"status", "refused"}, {"reason", "そこには柱がもうあります"}};
    return {{"status", "ok"}, {"at", f.name(ij->first, ij->second)}, {"storey", storey}};
  } catch (const Refused& r) {
    return {{"status", "refused"}, {"reason", r.list.empty() ? std::string() : r.list.front().reason}};
  }
}
}  // namespace sbr::construction
