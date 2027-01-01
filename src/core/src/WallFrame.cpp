// Lane wallframe (M-6, docs/lanes/wallframe.md): the timber frame made from the walls drawn (see WallFrame.h).
//
// How the walls are read (no structural value is made here; the frame is made by generate_frame with its rules G-1〜G-7
// and the window-side rule of docs/452):
// - A wall is a wall made by the wall tool (its reference line, the 芯 it was drawn on), straight along X or Y, at least
//   1,800 mm high (a parapet or a 腰壁 is not a storey's wall). Its storey is from its bottom: the lowest walls are the
//   first storey, those 1,500 mm or more above them the second (generate_frame makes two storeys at most).
// - The grid: an existing structural grid (inputs.grid) when the walls stand on its lines - one asked for (grid), or
//   the only one in the model (outside other frames), or the frame's own when it is made again - "格子がある時は今までどおり".
//   Otherwise the grid is read from the walls: a line on each wall's 芯 and at each free end of a wall (an end that
//   meets no other wall), and between them lines at the module (910, or 1,000 when more of the walls' lines fall on it;
//   or the one given) counted from the first line, so the frame's columns and studs are spaced as on a drawn grid. A
//   wall line off the module that carries no outline is a secondary axis (補助の通り芯: no column of its own where it
//   crosses the outline).
// - A storey's plan is the cells its walls close: from outside the grid, every cell reached without crossing a wall
//   bay is outside. A bay is a wall's when the walls on its line cover half its length or more (a wall stopping at the
//   face of the one it meets, a T, still covers its bay). The second storey's plan is any such plan (lane upperfree: a
//   rectangle, an L, a plan with notches) standing on the first: its bays may reach out past the first storey's outline
//   (an overhang, 跳ね出し: generate_frame carries it on the second floor's beams run out over the first storey's wall).
// - Columns (generate_frame puts one on each grid point of an outline): at the interior walls' corners, T and cross
//   junctions and free ends, and along a long interior wall no farther apart than column_pitch (default two modules,
//   1,820: 慣行・要確認, not a law value), never in an opening. A second storey's column over a wall of the first has a
//   first-storey column under it; over a room (no wall of the first storey there) it stands on the floor beam
//   (no_first_storey_columns for the second storey's outline).
// - Under the first storey's interior walls, sills (interior_sills); the openings of every wall (opening_hosts,
//   omit_columns_in_openings: the generator's G-1〜G-7; opening_side_columns only when asked).
// - Levels: the model's levels named …GL, …基礎天端, …土台天端, …1FL, …2FL, …桁天端 when there (a frame's), else the walls'
//   bottoms (1FL, 2FL) and the lowest top of the top storey's outer walls (桁天端).
#include "sbr/WallFrame.h"
#include "sbr/FrameLine.h"  // lane outerface1: by the line a timber belongs to

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>

#include <Bnd_Box.hxx>
#include <ElCLib.hxx>
#include <IntCurvesFace_ShapeIntersector.hxx>
#include <Standard_Failure.hxx>
#include <gp_Lin.hxx>
#include <gp_Pnt.hxx>

#include "sbr/ConstructionFrame.h"
#include "sbr/ConstructionGuide.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/Modeler.h"

namespace sbr::construction {
namespace {
using json = nlohmann::json;
using doc::Document;
using doc::Object;

constexpr double kLineTol = 15;      // walls this close across are on one line (mm)
constexpr double kEndTol = 200;      // a wall's end this close to another wall's line meets it
constexpr double kStoreyGap = 1500;  // a wall this far above the lowest is the next storey's
constexpr double kStoreyWall = 1800; // lower walls are parapets / 腰壁, not a storey's
constexpr double kColumnHalf = 52.5; // half a 105 column: an opening this close to a point has the point in it

[[noreturn]] void refuse(const std::string& reason, const std::string& fix) {
  throw std::runtime_error("壁から架構を作れません（何も変えていません）：" + reason + " 直し方：" + fix);
}
std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
std::string mm(double v) { return std::to_string(std::llround(v)); }
// The generated frame's group holding `id`, else null.
const Object* frameRootOf(const Document& d, const doc::ObjectId& id) {
  for (const Object* o = d.find(id); o; o = o->parent.empty() ? nullptr : d.find(o->parent))
    if (const auto* g = std::get_if<doc::GroupNode>(&o->recipe.base); g && !g->constructionFrame.empty()) return o;
  return nullptr;
}

struct Wall {
  const Object* o = nullptr;
  bool alongX = true;  // runs along X (its 芯 is a line of the y family)
  double c = 0;        // across: y for alongX, x otherwise
  double s0 = 0, s1 = 0, z0 = 0, z1 = 0;
  // Lane bugfix1 (handson 9-2): the top on its 芯 (reference line). A wall fitted up to a roof (top_roof) has a sloping
  // top across its thickness; its box's top is the inner face's, above the roof's bearing on the 芯 by the slope × the
  // half thickness: the 桁 set there stood that much over the 垂木's seat (COM-01 on every 垂木). Else its box's top.
  double axisTop = 0;
  int storey = 0;
  std::vector<std::pair<double, double>> gaps;  // openings, along
  int openings = 0;
  bool outer = false;
};

struct Axis {
  double v = 0;
  std::string from;  // wall | free_end | fill | grid
  bool secondary = false;
};

// A storey's plan as cells (i, j): the bay between lines i..i+1 and j..j+1.
struct Plan {
  int nx = 0, ny = 0;
  std::vector<char> in;
  bool cell(int i, int j) const { return i >= 0 && j >= 0 && i < nx && j < ny && in[i * ny + j]; }
  int around(int i, int j) const { return cell(i - 1, j - 1) + cell(i, j - 1) + cell(i - 1, j) + cell(i, j); }
  bool contains(int i, int j) const { return around(i, j) > 0; }
  bool boundary(int i, int j) const { const int n = around(i, j); return n > 0 && n < 4; }
  int bayX(int i, int j) const { return cell(i, j - 1) + cell(i, j); }  // on y line j, between x i..i+1
  int bayY(int i, int j) const { return cell(i - 1, j) + cell(i, j); }  // on x line i, between y j..j+1
  bool empty() const { return std::find(in.begin(), in.end(), 1) == in.end(); }
};

struct Reader {
  const doc::Modeler& m;
  const Document& d;
  json options;
  std::string replacing;
  json warnings = json::array(), skipped = json::array();
  std::vector<Wall> walls;
  std::vector<Axis> ax, ay;  // grid lines, sorted
  double module = 910;
  std::string gridId;  // an existing grid used
  double ox = 0, oy = 0;
  int storeys = 1;
  int overhangBays = 0;  // lane upperfree: the second storey's bays out past the first storey
  double base[3] = {0, 0, 0};
  Plan plan[3];
  // walled[s][family][line][bay]: the walls covering that bay (family 0: x lines, bays along y; 1: y lines)
  std::map<std::tuple<int, int, int, int>, std::vector<int>> walled;

  Reader(const doc::Modeler& modeler, const json& opt, std::string rep)
      : m(modeler), d(modeler.document()), options(opt.is_object() ? opt : json::object()), replacing(std::move(rep)) {}

  double lx(int i) const { return ax[i].v; }
  double ly(int j) const { return ay[j].v; }
  int nx() const { return static_cast<int>(ax.size()) - 1; }
  int ny() const { return static_cast<int>(ay.size()) - 1; }
  std::string name(int i, int j) const { return "X" + std::to_string(i + 1) + "/Y" + std::to_string(j + 1); }
  std::optional<int> index(const std::vector<Axis>& axes, double v, double tol = kLineTol) const {
    for (std::size_t k = 0; k < axes.size(); ++k)
      if (std::abs(axes[k].v - v) <= tol) return static_cast<int>(k);
    return std::nullopt;
  }

  void readWalls() {
    std::set<std::string> wanted;
    if (options.contains("walls")) {
      if (!options.at("walls").is_array()) refuse("from_walls.walls は壁の id の配列です", "walls を外すと全部の壁を使います");
      for (const auto& w : options.at("walls")) wanted.insert(w.get<std::string>());
    }
    for (const auto& o : d.objects()) {
      if (attr(o, "kind") != "wall") continue;
      if (!wanted.empty() && !wanted.count(o.id)) continue;
      const std::string label = o.name.empty() ? o.id : o.name;
      const auto line = wallReferenceLine(o, d);
      if (!line) {
        skipped.push_back({{"wall", o.id}, {"name", label}, {"why", "芯の線が読めません（手で形を直した壁）"}});
        continue;
      }
      const gp_Dir dir = line->Direction();
      Wall w;
      w.o = &o;
      if (std::abs(dir.X()) > 0.9999) w.alongX = true;
      else if (std::abs(dir.Y()) > 0.9999) w.alongX = false;
      else {
        skipped.push_back({{"wall", o.id}, {"name", label}, {"why", "斜めの壁は架構に入れていません（通りは X・Y の向きだけ）"}});
        continue;
      }
      double x0, y0, z0, x1, y1, z1;
      construction::lineBounds(d, o).Get(x0, y0, z0, x1, y1, z1);
      w.z0 = z0, w.z1 = z1;
      w.axisTop = z1;
      if (!attr(o, "top_roof").empty()) {
        try {
          const gp_Lin axis(*line);
          const gp_Pnt on = ElCLib::Value(ElCLib::Parameter(axis, gp_Pnt((x0 + x1) / 2, (y0 + y1) / 2, axis.Location().Z())), axis);
          IntCurvesFace_ShapeIntersector cut;
          cut.Load(d.worldShape(o), 1e-6);
          cut.Perform(gp_Lin(gp_Pnt(on.X(), on.Y(), z0 - 1000), gp::DZ()), -1e9, 1e9);
          double top = -1e300;
          for (int k = 1; k <= cut.NbPnt(); ++k) top = std::max(top, cut.Pnt(k).Z());
          if (top > z0 + kStoreyWall - 1 && top <= z1 + 1e-6) w.axisTop = top;
        } catch (const Standard_Failure&) {
        }
      }
      if (z1 - z0 < kStoreyWall) {
        skipped.push_back({{"wall", o.id}, {"name", label}, {"why", "高さ " + mm(z1 - z0) + " mm の低い壁（手すり壁・腰壁）は階の壁として読みません"}});
        continue;
      }
      w.c = w.alongX ? line->Location().Y() : line->Location().X();
      w.s0 = w.alongX ? x0 : y0;
      w.s1 = w.alongX ? x1 : y1;
      if (const auto list = m.openings(o.id); list.ok())
        for (const auto& op : *list) {
          if (std::abs(op.normal.Z()) > 1e-6) continue;
          const double s = w.alongX ? op.center.X() : op.center.Y();
          w.gaps.emplace_back(s - op.along / 2, s + op.along / 2);
          ++w.openings;
        }
      walls.push_back(w);
    }
    if (walls.empty()) refuse("架構にできる壁がありません", "壁ツール（create_wall）で X・Y の向きの壁を描きます");
    // storeys by the walls' bottoms
    double low = 1e300;
    for (const auto& w : walls) low = std::min(low, w.z0);
    double second = 1e300;
    for (auto& w : walls) {
      if (w.z0 < low + kStoreyGap) w.storey = 1;
      else second = std::min(second, w.z0);
    }
    for (auto& w : walls)
      if (!w.storey) {
        if (w.z0 >= second + kStoreyGap)
          refuse("3 階以上の壁があります（壁「" + w.o->name + "」の下端 " + mm(w.z0) + " mm）",
                 "generate_frame の木造は 2 階までです。3 階の壁は from_walls.walls から外します");
        w.storey = 2;
      }
    storeys = second < 1e299 ? 2 : 1;
    base[1] = low;
    base[2] = second < 1e299 ? second : 0;
  }

  // the grid lines: an existing grid when every wall stands on it, else read from the walls
  void readGrid(json& report) {
    std::vector<double> lineX, lineY;  // the walls' lines
    const auto add = [](std::vector<double>& list, double v) {
      for (double x : list)
        if (std::abs(x - v) <= kLineTol) return;
      list.push_back(v);
    };
    for (const auto& w : walls) add(w.alongX ? lineY : lineX, w.c);
    // free ends: an end meeting no wall across it (of its storey), on the wall's own end (half a column inside)
    std::vector<double> freeX, freeY;
    for (const auto& w : walls)
      for (int end = 0; end < 2; ++end) {
        const double e = end == 0 ? w.s0 : w.s1;
        bool meets = false;
        for (const auto& o : walls) {
          if (o.alongX == w.alongX || o.storey != w.storey) continue;
          if (std::abs(o.c - e) <= kEndTol && w.c >= o.s0 - kEndTol && w.c <= o.s1 + kEndTol) meets = true;
        }
        if (!meets) add(w.alongX ? freeX : freeY, e + (end == 0 ? kColumnHalf : -kColumnHalf));
      }
    // an existing grid
    std::vector<std::string> candidates;
    if (options.contains("grid") && options.at("grid").is_string()) candidates.push_back(options.at("grid"));
    else
      for (const auto& o : d.objects()) {
        if (!m.gridSpec(o.id)) continue;
        const Object* root = frameRootOf(d, o.id);
        if (root && root->id != replacing) continue;  // another frame's
        if (root) {
          // the frame made again: its own grid, unless it was read from the walls (read them again)
          const json manifest = json::parse(std::get<doc::GroupNode>(root->recipe.base).constructionFrame, nullptr, false);
          if (manifest.is_object() && manifest.value("inputs", json::object()).contains("axes")) continue;
        }
        candidates.push_back(o.id);
      }
    std::string why;
    if (candidates.size() == 1) {
      const std::string id = candidates.front();
      const auto* spec = m.gridSpec(id);
      const Object* object = d.find(id);
      if (!spec || !object) refuse("grid「" + id + "」は通り芯ではありません", "grid を外すと壁から通り芯を読みます");
      const gp_Trsf t = d.worldTransform(*object);
      const bool plain = std::abs(t.Value(1, 1) - 1) < 1e-9 && std::abs(t.Value(2, 2) - 1) < 1e-9 && std::abs(t.ScaleFactor() - 1) < 1e-9;
      std::vector<Axis> gx, gy;
      for (const auto& a : spec->x) gx.push_back({a.offset + t.TranslationPart().X(), "grid"});
      for (const auto& a : spec->y) gy.push_back({a.offset + t.TranslationPart().Y(), "grid"});
      const auto byV = [](const Axis& a, const Axis& b) { return a.v < b.v; };
      std::sort(gx.begin(), gx.end(), byV);
      std::sort(gy.begin(), gy.end(), byV);
      std::string off;
      for (double v : lineX) if (!index(gx, v)) off += (off.empty() ? "" : "・") + std::string("x=") + mm(v);
      for (double v : lineY) if (!index(gy, v)) off += (off.empty() ? "" : "・") + std::string("y=") + mm(v);
      if (plain && off.empty()) {
        gridId = id;
        ax = gx, ay = gy;
        for (double v : freeX) if (!index(ax, v, kEndTol)) warnings.push_back("壁の端 x=" + mm(v) + " は通り芯の上に無いので、柱を立てていません");
        for (double v : freeY) if (!index(ay, v, kEndTol)) warnings.push_back("壁の端 y=" + mm(v) + " は通り芯の上に無いので、柱を立てていません");
        report["grid"] = {{"from", "grid"}, {"id", id}};
        return;
      }
      why = !plain ? "通り芯が回転・拡大されている" : "壁の芯 " + off + " が通り芯の上に無い";
      if (options.contains("grid"))
        refuse("通り芯「" + object->name + "」を使えません（" + why + "）", "壁を通り芯の上に描き直すか、grid を外して壁から通り芯を読みます");
      warnings.push_back("通り芯「" + object->name + "」は使わず、壁から通り芯を読みました（" + why + "）");
    } else if (candidates.size() > 1) {
      warnings.push_back("通り芯が " + std::to_string(candidates.size()) + " つあるので、壁から通り芯を読みました（使う時は from_walls.grid）");
    }
    // read from the walls
    std::sort(lineX.begin(), lineX.end());
    std::sort(lineY.begin(), lineY.end());
    const auto onModuleFrom = [](const std::vector<double>& lines, double from, double mod) {
      int n = 0;
      for (double v : lines) {
        const double k = (v - from) / mod;
        if (std::abs(k - std::round(k)) * mod <= 2) ++n;
      }
      return n;
    };
    // Lane wallsfirst3: the module is counted from the line that most lines stand on the module of (the first of them; the
    // first line when it does as well). Counted from an edge that hangs 455 over the storey below, the lines of the whole house
    // came between the walls' own: two lines to a module, columns and beams at every 455.
    const auto originOf = [&](const std::vector<double>& lines, double mod) {
      double from = lines.empty() ? 0 : lines.front();
      int most = onModuleFrom(lines, from, mod);
      for (double v : lines)
        if (const int n = onModuleFrom(lines, v, mod); n > most) most = n, from = v;
      return from;
    };
    const auto onModule = [&](const std::vector<double>& lines, double mod) { return onModuleFrom(lines, originOf(lines, mod), mod); };
    if (options.contains("module")) {
      module = options.at("module").get<double>();
      if (!(module >= 300 && module <= 3000)) refuse("module は 300〜3,000 mm です", "910 か 1000 を渡します");
    } else {
      const int a = onModule(lineX, 910) + onModule(lineY, 910), b = onModule(lineX, 1000) + onModule(lineY, 1000);
      module = b > a ? 1000 : 910;
    }
    // a free end within a quarter module of a wall's line or of the module from the first line is on that line
    const auto snap = [&](std::vector<double>& lines, std::vector<double>& free) {
      const double origin = originOf(lines, module);
      std::vector<double> snapped;
      for (double v : free) {
        double best = origin + std::round((v - origin) / module) * module;
        for (double l : lines)
          if (std::abs(l - v) < std::abs(best - v)) best = l;
        snapped.push_back(std::abs(best - v) <= module / 4 ? best : v);
      }
      free = snapped;
      for (double v : free) add(lines, v);
      std::sort(lines.begin(), lines.end());
    };
    snap(lineX, freeX);
    snap(lineY, freeY);
    const std::set<double> fromWall = [&] {
      std::set<double> s;
      for (const auto& w : walls) s.insert(w.c);
      return s;
    }();
    const auto build = [&](const std::vector<double>& lines, const std::vector<double>& free) {
      std::vector<Axis> out;
      const double origin = originOf(lines, module);
      for (std::size_t k = 0; k < lines.size(); ++k) {
        bool wall = false;
        for (double v : fromWall) wall = wall || std::abs(v - lines[k]) <= kLineTol;
        bool end = false;
        for (double v : free) end = end || std::abs(v - lines[k]) <= kLineTol;
        out.push_back({lines[k], wall ? "wall" : end ? "free_end" : "wall"});
        if (k + 1 == lines.size()) break;
        // fill at the module from the origin, not nearer than a quarter module to a line
        const double from = origin;
        for (long n = static_cast<long>(std::floor((lines[k] - from) / module)) + 1;; ++n) {
          const double v = from + n * module;
          if (v >= lines[k + 1] - module / 4) break;
          if (v <= lines[k] + module / 4) continue;
          out.push_back({v, "fill"});
        }
      }
      for (auto& a : out) {
        const double k = (a.v - origin) / module;
        a.secondary = a.from != "fill" && std::abs(k - std::round(k)) * module > 2;  // decided again with the plans
      }
      return out;
    };
    ax = build(lineX, freeX);
    ay = build(lineY, freeY);
    ox = ax.front().v, oy = ay.front().v;
    if (ax.size() > 41 || ay.size() > 41) refuse("通り芯が 40 間を超えます", "module を大きくするか、壁を分けて架構を 2 つにします");
    report["grid"] = {{"from", "walls"}, {"module", module}};
  }

  // which bays each storey's walls cover
  void readBays() {
    for (int n = 0; n < static_cast<int>(walls.size()); ++n) {
      const Wall& w = walls[n];
      const auto& lines = w.alongX ? ay : ax;
      const auto& along = w.alongX ? ax : ay;
      const auto k = index(lines, w.c);
      if (!k) continue;  // (an existing grid always has it)
      for (int a = 0; a + 1 < static_cast<int>(along.size()); ++a) {
        const double lo = along[a].v, hi = along[a + 1].v;
        if (std::min(w.s1, hi) - std::max(w.s0, lo) > 1) walled[{w.storey, w.alongX ? 1 : 0, *k, a}].push_back(n);
      }
    }
    // a bay is walled when its walls cover half of it
    for (auto it = walled.begin(); it != walled.end();) {
      const auto& [s, fam, k, a] = it->first;
      const auto& along = fam == 1 ? ax : ay;
      const double lo = along[a].v, hi = along[a + 1].v;
      double covered = 0;
      for (int n : it->second) covered += std::max(0.0, std::min(walls[n].s1, hi) - std::max(walls[n].s0, lo));
      if (covered < (hi - lo) / 2) it = walled.erase(it);
      else ++it;
    }
  }
  bool wallBay(int s, bool alongX, int line, int bay) const { return walled.count({s, alongX ? 1 : 0, line, bay}) > 0; }

  void readPlans() {
    for (int s = 1; s <= storeys; ++s) {
      Plan& p = plan[s];
      p.nx = nx(), p.ny = ny();
      std::vector<char> out(p.nx * p.ny, 0);
      std::vector<std::pair<int, int>> stack;
      const auto reach = [&](int i, int j) {
        if (i < 0 || j < 0 || i >= p.nx || j >= p.ny || out[i * p.ny + j]) return;
        out[i * p.ny + j] = 1;
        stack.emplace_back(i, j);
      };
      for (int i = 0; i < p.nx; ++i) {
        if (!wallBay(s, true, 0, i)) reach(i, 0);
        if (!wallBay(s, true, p.ny, i)) reach(i, p.ny - 1);
      }
      for (int j = 0; j < p.ny; ++j) {
        if (!wallBay(s, false, 0, j)) reach(0, j);
        if (!wallBay(s, false, p.nx, j)) reach(p.nx - 1, j);
      }
      while (!stack.empty()) {
        const auto [i, j] = stack.back();
        stack.pop_back();
        if (!wallBay(s, false, i + 1, j)) reach(i + 1, j);  // across the x line i+1
        if (!wallBay(s, false, i, j)) reach(i - 1, j);
        if (!wallBay(s, true, j + 1, i)) reach(i, j + 1);
        if (!wallBay(s, true, j, i)) reach(i, j - 1);
      }
      p.in.assign(p.nx * p.ny, 0);
      for (int n = 0; n < p.nx * p.ny; ++n) p.in[n] = !out[n];
      if (p.empty())
        refuse(std::to_string(s) + " 階の外周の壁が閉じていません（壁に囲まれた所がありません）",
               "外周の壁を角でつないで描きます（壁の端どうしが 200 mm 以内で会えば、つながっていると読みます）");
    }
    for (int s = storeys; s >= 1; --s) leaveCourtsOut(s);
    if (storeys == 2) {
      // Lane upperfree: an L, notches and an overhang are made; the second storey only has to stand on the first.
      bool on = false;
      for (int i = 0; i < nx() && !on; ++i)
        for (int j = 0; j < ny() && !on; ++j) on = plan[2].cell(i, j) && plan[1].cell(i, j);
      if (!on)
        refuse("2 階の床の下に 1 階がありません（2 階が 1 階の外周の外だけにあります）",
               "2 階の壁を 1 階の上に描きます（張り出しは、2 階の一部が 1 階の上にあれば作れます）");
      int out = 0;
      std::string where;
      for (int i = 0; i < nx(); ++i)
        for (int j = 0; j < ny(); ++j)
          if (plan[2].cell(i, j) && !plan[1].cell(i, j)) {
            if (!out++) where = name(i, j) + "〜" + name(i + 1, j + 1);
          }
      overhangBays = out;
      if (out)
        warnings.push_back("2 階が 1 階の外へ " + std::to_string(out) + " マス張り出しています（" + where + (out > 1 ? " ほか" : "") +
                           "）。床梁・胴差を 1 階の壁の上から持ち出して受けます。持ち出しの梁の断面は要確認です");
    }
  }

  // Lane drawreview7: a 中庭 (walls on all four sides and open to the sky) is not a part of the storey: 大引 and 小屋梁 ran through it
  // in the open air. It is one where the storey has rooms and none of them is there, no inner wall (wall_type interior_*) is
  // round it, a part of it is under no roof and, on the 1st storey, no 2nd. Without a roof drawn yet: an outer type on every wall round it.
  void leaveCourtsOut(int s) {
    Plan& p = plan[s];
    std::set<std::pair<int, int>> used;
    for (const auto& r : m.rooms()) {
      if (r.at.Z() < base[s] - 300 || r.at.Z() > base[s] + kStoreyGap) continue;
      for (int i = 0; i < p.nx; ++i)
        for (int j = 0; j < p.ny; ++j)
          if (r.at.X() > lx(i) - 1 && r.at.X() < lx(i + 1) + 1 && r.at.Y() > ly(j) - 1 && r.at.Y() < ly(j + 1) + 1)
            used.emplace(i, j);  // (a room's mark on a grid line: the bays on both sides)
    }
    if (used.empty()) return;
    std::vector<const Object*> roofs;
    for (const auto& o : d.objects())
      if (attr(o, "kind") == "roof" && !o.shape.IsNull()) roofs.push_back(&o);
    const auto roofed = [&](int i, int j) {
      const gp_Lin up(gp_Pnt((lx(i) + lx(i + 1)) / 2, (ly(j) + ly(j + 1)) / 2, base[s]), gp::DZ());
      for (const Object* o : roofs) {
        IntCurvesFace_ShapeIntersector cut;
        cut.Load(d.worldShape(*o), 1e-6);
        cut.Perform(up, 0, 1e9);
        if (cut.NbPnt() > 0) return true;
      }
      return false;
    };
    std::set<std::pair<int, int>> seen;
    for (int i0 = 0; i0 < p.nx; ++i0)
      for (int j0 = 0; j0 < p.ny; ++j0) {
        if (!p.cell(i0, j0) || seen.count({i0, j0})) continue;
        std::vector<std::pair<int, int>> piece{{i0, j0}};
        seen.emplace(i0, j0);
        std::set<int> round;  // its walls
        for (std::size_t n = 0; n < piece.size(); ++n) {
          const auto [i, j] = piece[n];
          const auto side = [&](bool alongX, int line, int bay, int u, int v) {
            if (const auto it = walled.find({s, alongX ? 1 : 0, line, bay}); it != walled.end()) {
              const auto& along = alongX ? ax : ay;  // (not the end of the next bay's wall, at the corner)
              for (const int n : it->second)
                if (std::min(walls[n].s1, along[bay + 1].v) - std::max(walls[n].s0, along[bay].v) > (along[bay + 1].v - along[bay].v) / 4) round.insert(n);
            }
            else if (p.cell(u, v) && seen.emplace(u, v).second) piece.emplace_back(u, v);
          };
          side(false, i + 1, j, i + 1, j), side(false, i, j, i - 1, j), side(true, j + 1, i, i, j + 1), side(true, j, i, i, j - 1);
        }
        const bool court = std::none_of(piece.begin(), piece.end(), [&](const auto& c) {
          return used.count(c) || (s == 1 && storeys == 2 && plan[2].cell(c.first, c.second));
        }) && std::any_of(piece.begin(), piece.end(), [&](const auto& c) {  // (the eaves round it reach out over its edges)
          return !roofed(c.first, c.second);
        }) && std::all_of(round.begin(), round.end(), [&](int n) {
          const std::string type = attr(*walls[n].o, "wall_type");
          return type.rfind("interior", 0) != 0 && (!roofs.empty() || type.rfind("exterior", 0) == 0);
        });
        if (!court) continue;
        int i1 = i0, j1 = j0, a = i0, b = j0;
        for (const auto& [i, j] : piece) p.in[i * p.ny + j] = 0, a = std::min(a, i), b = std::min(b, j), i1 = std::max(i1, i), j1 = std::max(j1, j);
        warnings.push_back(std::to_string(s) + " 階の " + name(a, b) + "〜" + name(i1 + 1, j1 + 1) +
                           " は、室も屋根も無く壁に囲まれているので中庭と読みました。中に床・梁・屋根の材は作りません（室なら室の印を置いて作り直します）");
      }
  }

  // the walls' place: outline or interior; the lines that are secondary
  void classify() {
    for (const auto& [key, list] : walled) {
      const auto& [s, fam, k, a] = key;
      const int bays = fam == 1 ? plan[s].bayX(a, k) : plan[s].bayY(k, a);
      if (bays == 1)
        for (int n : list) walls[n].outer = true;
    }
    if (!gridId.empty()) {
      for (auto& a : ax) a.secondary = false;
      for (auto& a : ay) a.secondary = false;
      return;
    }
    // a line off the module stays primary when it carries an outline
    for (int fam = 0; fam < 2; ++fam) {
      auto& axes = fam == 0 ? ax : ay;
      for (int k = 0; k < static_cast<int>(axes.size()); ++k) {
        if (!axes[k].secondary) continue;
        bool outline = k == 0 || k + 1 == static_cast<int>(axes.size());
        for (int s = 1; s <= storeys && !outline; ++s)
          for (int a = 0; a + 1 < static_cast<int>((fam == 0 ? ay : ax).size()) && !outline; ++a)
            outline = (fam == 0 ? plan[s].bayY(k, a) : plan[s].bayX(a, k)) == 1;
        if (outline) axes[k].secondary = false;
      }
    }
  }

  // whether the point (i, j) is in an opening of a wall of storey s on a line through it
  bool inOpening(int s, int i, int j) const {
    for (const auto& w : walls) {
      if (w.storey != s) continue;
      const double c = w.alongX ? ly(j) : lx(i), t = w.alongX ? lx(i) : ly(j);
      if (std::abs(w.c - c) > kLineTol || t < w.s0 - 1 || t > w.s1 + 1) continue;
      for (const auto& [g0, g1] : w.gaps)
        if (t > g0 - kColumnHalf && t < g1 + kColumnHalf) return true;
    }
    return false;
  }
  // the walled bays at a point: {east, west, north, south}
  std::array<bool, 4> arms(int s, int i, int j) const {
    return {i < nx() && wallBay(s, true, j, i), i > 0 && wallBay(s, true, j, i - 1), j < ny() && wallBay(s, false, i, j),
            j > 0 && wallBay(s, false, i, j - 1)};
  }

  json makeInputs(json& report) {
    json inputs = json::object();
    if (!gridId.empty()) {
      inputs["grid"] = gridId;
    } else {
      json xs = json::array(), ys = json::array();
      for (const auto& a : ax) xs.push_back(std::round((a.v - ox) * 1000) / 1000);
      for (const auto& a : ay) ys.push_back(std::round((a.v - oy) * 1000) / 1000);
      inputs["axes"] = {{"x", xs}, {"y", ys}};
      inputs["module"] = module;
    }
    inputs["storeys"] = storeys;
    // the first storey's plan
    const auto rect = [](int x0, int x1, int y0, int y1) { return json{{"x", {x0, x1}}, {"y", {y0, y1}}}; };
    const auto planJson = [&](const Plan& p) -> json {
      int x0 = 1 << 30, x1 = -1, y0 = 1 << 30, y1 = -1, n = 0;
      for (int i = 0; i < p.nx; ++i)
        for (int j = 0; j < p.ny; ++j)
          if (p.cell(i, j)) x0 = std::min(x0, i), x1 = std::max(x1, i + 1), y0 = std::min(y0, j), y1 = std::max(y1, j + 1), ++n;
      if (n == (x1 - x0) * (y1 - y0)) return rect(x0, x1, y0, y1);
      {
        // rows of cells, joined upward where they are the same
        std::vector<std::array<int, 4>> rects;
        for (int j = 0; j < p.ny; ++j)
          for (int i = 0; i < p.nx;) {
            if (!p.cell(i, j)) { ++i; continue; }
            const int a = i;
            while (i < p.nx && p.cell(i, j)) ++i;
            bool joined = false;
            for (auto& r : rects)
              if (r[0] == a && r[1] == i && r[3] == j) r[3] = j + 1, joined = true;
            if (!joined) rects.push_back({a, i, j, j + 1});
          }
        json list = json::array();
        for (const auto& r : rects) list.push_back(rect(r[0], r[1], r[2], r[3]));
        return json{{"rectangles", list}};
      }
    };
    inputs["first_floor"] = planJson(plan[1]);
    report["first_floor"] = inputs["first_floor"];
    if (storeys == 2) {
      // lane upperfree: a rectangle as before, else its rectangles as the first storey's
      inputs["second_floor"] = planJson(plan[2]);
      report["second_floor"] = inputs["second_floor"];
      if (overhangBays) report["overhang_bays"] = overhangBays;
    }
    // the ridge along the longer side of the top storey
    {
      const Plan& p = plan[storeys];
      double x0 = 1e300, x1 = -1e300, y0 = 1e300, y1 = -1e300;
      for (int i = 0; i < p.nx; ++i)
        for (int j = 0; j < p.ny; ++j)
          if (p.cell(i, j)) x0 = std::min(x0, lx(i)), x1 = std::max(x1, lx(i + 1)), y0 = std::min(y0, ly(j)), y1 = std::max(y1, ly(j + 1));
      inputs["ridge_axis"] = x1 - x0 >= y1 - y0 ? "x" : "y";
    }
    // secondary axes
    {
      json sx = json::array(), sy = json::array();
      for (int k = 0; k < static_cast<int>(ax.size()); ++k) if (ax[k].secondary) sx.push_back(k);
      for (int k = 0; k < static_cast<int>(ay.size()); ++k) if (ay[k].secondary) sy.push_back(k);
      if (!sx.empty() || !sy.empty()) inputs["secondary_axes"] = {{"x", sx}, {"y", sy}};
    }
    // columns of the interior walls
    const double pitch = options.value("column_pitch", 2 * module);
    if (!(pitch >= 300)) refuse("column_pitch は 300 mm 以上です", "既定（モジュールの 2 倍）なら外します");
    std::map<std::pair<int, int>, std::pair<int, std::string>> asked;  // point -> storey mask, why
    json notInOpenings = json::array();
    const auto ask = [&](int s, int i, int j, const std::string& why) {
      if (inOpening(s, i, j)) {
        notInOpenings.push_back({{"at", name(i, j)}, {"storey", s}, {"why", why}});
        return;
      }
      auto& e = asked[{i, j}];
      e.first |= s == 1 ? 1 : 2;
      if (e.second.empty()) e.second = why;
    };
    for (int s = 1; s <= storeys; ++s) {
      const Plan& p = plan[s];
      for (int i = 0; i <= nx(); ++i)
        for (int j = 0; j <= ny(); ++j) {
          if (!p.contains(i, j)) continue;
          const auto a = arms(s, i, j);
          // the interior bays at this point
          const bool inner[4] = {a[0] && p.bayX(i, j) == 2, a[1] && p.bayX(i - 1, j) == 2, a[2] && p.bayY(i, j) == 2,
                                 a[3] && p.bayY(i, j - 1) == 2};
          if (!inner[0] && !inner[1] && !inner[2] && !inner[3]) continue;
          const int deg = a[0] + a[1] + a[2] + a[3];
          const bool straight = deg == 2 && ((a[0] && a[1]) || (a[2] && a[3]));
          if (p.boundary(i, j)) {
            // an interior wall meeting the outline: the outline's column (made by the generator unless the line is
            // secondary)
            if ((a[2] || a[3]) && ax[i].secondary) ask(s, i, j, "T");
            else if ((a[0] || a[1]) && ay[j].secondary) ask(s, i, j, "T");
            continue;
          }
          if (deg == 1) ask(s, i, j, "end");
          else if (deg >= 3) ask(s, i, j, deg == 4 ? "cross" : "T");
          else if (!straight) ask(s, i, j, "corner");
        }
      // along long interior walls: no farther apart than the pitch
      for (int fam = 0; fam < 2; ++fam) {
        const bool alongX = fam == 1;
        const int lines = alongX ? ny() : nx(), bays = alongX ? nx() : ny();
        for (int k = 0; k <= lines; ++k)
          for (int a = 0; a < bays;) {
            const auto interior = [&](int b) {
              return wallBay(s, alongX, k, b) && (alongX ? p.bayX(b, k) : p.bayY(k, b)) == 2;
            };
            if (!interior(a)) { ++a; continue; }
            int b = a;
            while (b < bays && interior(b)) ++b;
            const auto at = [&](int t) { return alongX ? lx(t) : ly(t); };
            const auto point = [&](int t) { return alongX ? std::make_pair(t, k) : std::make_pair(k, t); };
            const auto hasColumn = [&](int t) {
              const auto pt = point(t);
              const auto e = asked.find(pt);
              return p.boundary(pt.first, pt.second) || (e != asked.end() && (e->second.first & (s == 1 ? 1 : 2)));
            };
            int last = a;
            for (int t = a + 1; t <= b; ++t) {
              if (hasColumn(t)) { last = t; continue; }
              if (t < b && at(t + 1) - at(last) > pitch + 1) {
                const auto pt = point(t);
                const bool secondary = alongX ? ax[t].secondary : ay[t].secondary;
                if (!secondary && !inOpening(s, pt.first, pt.second)) {
                  ask(s, pt.first, pt.second, "pitch");
                  last = t;
                }
              }
            }
            a = b;
          }
      }
    }
    // a second storey's column over a wall of the first has a first-storey column under it
    json columns = json::array(), columnsReport = json::array();
    for (auto& [pt, e] : asked) {
      if (!(e.first & 2)) continue;
      const auto a = arms(1, pt.first, pt.second);
      if ((a[0] || a[1] || a[2] || a[3]) && !(e.first & 1) && !inOpening(1, pt.first, pt.second)) e.first |= 1, e.second += "+under";
    }
    for (const auto& [pt, e] : asked)
      for (int s = 1; s <= 2; ++s)
        if (e.first & (s == 1 ? 1 : 2)) {
          columns.push_back({{"at", {pt.first, pt.second}}, {"storey", s}});
          columnsReport.push_back({{"at", name(pt.first, pt.second)}, {"storey", s}, {"why", e.second}});
        }
    if (!columns.empty()) inputs["columns"] = columns;
    report["columns"] = columnsReport;
    if (!notInOpenings.empty()) report["columns_not_in_openings"] = notInOpenings;
    // the second storey's outline over a room of the first
    if (storeys == 2) {
      json upperOnly = json::array(), names = json::array();
      for (int i = 0; i <= nx(); ++i)
        for (int j = 0; j <= ny(); ++j) {
          if (!plan[2].boundary(i, j) || plan[1].boundary(i, j)) continue;
          const auto a = arms(1, i, j);
          if (a[0] || a[1] || a[2] || a[3]) continue;
          upperOnly.push_back({i, j});
          names.push_back(name(i, j));
        }
      if (!upperOnly.empty()) inputs["no_first_storey_columns"] = upperOnly;
      report["upper_columns_on_beams"] = names;
      // the second storey's walls with no wall of the first under them
      // Lane wallframe2: each has a beam under it. Along Y: the floor beam of its line (one is made on a line that has
      // none of its own: upper_wall_beams); along X: the cross beams of its line, from floor beam to floor beam (the
      // generator runs them on across a line with no floor beam). On the second storey's outline: the 胴差.
      json over = json::array(), beamsUnder = json::array();
      for (const auto& [key, list] : walled) {
        const auto& [s, fam, k, a] = key;
        if (s != 2 || walled.count({1, fam, k, a})) continue;
        const bool alongX = fam == 1;
        const auto from = alongX ? name(a, k) : name(k, a), to = alongX ? name(a + 1, k) : name(k, a + 1);
        const bool rim = alongX ? plan[2].bayX(a, k) == 1 : plan[2].bayY(k, a) == 1;
        std::string carried, line = std::string(alongX ? "Y" : "X") + std::to_string(k + 1);
        if (rim) carried = "胴差（" + line + " 通り）";
        else if (!alongX) carried = std::string("床梁（") + line + " 通り" + (ax[k].secondary ? "。この壁のために足す" : "") + "）";
        else carried = "床梁（" + line + " 通り、直交する床梁から床梁まで）";
        over.push_back({{"wall", walls[list.front()].o->id}, {"from", from}, {"to", to}, {"carried_by", carried}});
        if (!rim) beamsUnder.push_back(alongX ? json{{"from", {a, k}}, {"to", {a + 1, k}}} : json{{"from", {k, a}}, {"to", {k, a + 1}}});
      }
      report["upper_walls_over_rooms"] = over;
      inputs["upper_wall_beams"] = beamsUnder;  // always (empty too), as interior_studs
    }
    // interior sills under the first storey's interior walls
    if (options.value("interior_sills", true)) {
      json sills = json::array();
      for (int fam = 0; fam < 2; ++fam) {
        const bool alongX = fam == 1;
        const int lines = alongX ? ny() : nx(), bays = alongX ? nx() : ny();
        for (int k = 0; k <= lines; ++k)
          for (int a = 0; a < bays;) {
            const auto interior = [&](int b) {
              return wallBay(1, alongX, k, b) && (alongX ? plan[1].bayX(b, k) : plan[1].bayY(k, b)) == 2;
            };
            if (!interior(a)) { ++a; continue; }
            int b = a;
            while (b < bays && interior(b)) ++b;
            sills.push_back(alongX ? json{{"from", {a, k}}, {"to", {b, k}}} : json{{"from", {k, a}}, {"to", {k, b}}});
            a = b;
          }
      }
      if (!sills.empty()) inputs["interior_sills"] = sills;
    }
    // Lane wallframe2: the studs of the interior walls, storey by storey (the generator puts one in the middle of each
    // bay, as on the outline; the openings' uprights take the studs near them).
    // Always written (empty when asked not to): made again over a frame (replace), the frame's inputs are taken first and
    // a key not written would keep the studs made before.
    {
      json studs = json::array();
      for (int s = 1; s <= storeys; ++s)
        for (int fam = 0; fam < 2; ++fam) {
          const bool alongX = fam == 1;
          const int lines = alongX ? ny() : nx(), bays = alongX ? nx() : ny();
          for (int k = 0; k <= lines; ++k)
            for (int a = 0; a < bays;) {
              const auto interior = [&](int b) {
                return wallBay(s, alongX, k, b) && (alongX ? plan[s].bayX(b, k) : plan[s].bayY(k, b)) == 2;
              };
              if (!interior(a)) { ++a; continue; }
              int b = a;
              while (b < bays && interior(b)) ++b;
              json run = alongX ? json{{"from", {a, k}}, {"to", {b, k}}} : json{{"from", {k, a}}, {"to", {k, b}}};
              run["storey"] = s;
              studs.push_back(run);
              a = b;
            }
        }
      inputs["interior_studs"] = options.value("interior_studs", true) ? studs : json::array();
    }
    // openings
    json hosts = json::array();
    for (const auto& w : walls)
      if (w.openings > 0) hosts.push_back(w.o->id);
    if (!hosts.empty()) {
      inputs["opening_hosts"] = hosts;
      inputs["omit_columns_in_openings"] = true;
      // the generator's default: the uprights beside each opening are 受け (G-2), its columns stay where they stand (G-6).
      // A column on each side of a wide opening (auto) stands on the half module, off the grid crossings, which
      // check_frame's MOD-01 fails today: asked for only (from_walls.opening_side_columns).
      if (options.contains("opening_side_columns")) inputs["opening_side_columns"] = options.at("opening_side_columns");
    }
    // levels
    json levels = json::object();
    const auto bySuffix = [&](const std::string& suffix) -> const doc::FloorLevel* {
      const doc::FloorLevel* found = nullptr;
      for (const auto& l : m.levels())
        if (l.name.size() >= suffix.size() && l.name.compare(l.name.size() - suffix.size(), suffix.size(), suffix) == 0) {
          if (found) return nullptr;  // two: not guessed
          found = &l;
        }
      return found;
    };
    json levelReport = json::object();
    const doc::FloorLevel* gl = bySuffix("GL");
    const doc::FloorLevel* fl1 = bySuffix("1FL");
    for (const auto& [key, suffix] : std::vector<std::pair<std::string, std::string>>{
             {"foundation_top", "基礎天端"}, {"sill_top", "土台天端"}, {"first_fl", "1FL"}, {"second_fl", "2FL"}, {"eave_top", "桁天端"}})
      if (const auto* l = bySuffix(suffix); l && (storeys == 2 || key != "second_fl")) {
        levels[key] = l->id;
        levelReport[key] = {{"level", l->name}, {"z", l->elevation}};
      }
    if (!levels.contains("first_fl")) levels["first_fl"] = base[1], levelReport["first_fl"] = {{"z", base[1]}, {"from", "1 階の壁の下端"}};
    if (storeys == 2 && !levels.contains("second_fl"))
      levels["second_fl"] = base[2], levelReport["second_fl"] = {{"z", base[2]}, {"from", "2 階の壁の下端"}};
    if (!levels.contains("eave_top")) {
      double top = 1e300;
      for (const auto& w : walls)
        if (w.storey == storeys && w.outer) top = std::min(top, w.axisTop);
      if (top < 1e299) levels["eave_top"] = top, levelReport["eave_top"] = {{"z", top}, {"from", "最上階の外周の壁の上端（芯の所）の低い方"}};
    }
    inputs["levels"] = levels;
    double glZ = gl ? gl->elevation : (fl1 ? fl1->elevation : base[1]) - 600;
    if (!gl) warnings.push_back("GL のレベルが無いので、1FL の 600 mm 下を GL にしました（慣行・要確認。set_levels で直せます）");
    levelReport["gl"] = {{"z", glZ}, {"from", gl ? gl->name : "1FL − 600（仮）"}};
    report["levels"] = levelReport;
    if (gridId.empty()) inputs["origin"] = {ox, oy, glZ};
    // Lane frame5 (N3-02): made again over a frame that was made on a grid, the frame's own inputs are taken first and a
    // grid left in them wins over the lines read from the walls: the plan stopped at that grid's last line (a lean-to
    // drawn east of it, X14〜X17, had no plan, no 小屋組, and left the floor and foundation sheets at X14). null takes it away.
    if (gridId.empty() && !replacing.empty()) inputs["grid"] = nullptr;
    return inputs;
  }

  json wallsReport() const {
    json out = json::array();
    for (const auto& w : walls) {
      const auto& lines = w.alongX ? ay : ax;
      const auto k = index(lines, w.c);
      std::string line = k ? std::string(w.alongX ? "Y" : "X") + std::to_string(*k + 1) : "";
      out.push_back({{"wall", w.o->id}, {"name", w.o->name}, {"storey", w.storey}, {"line", line},
                     {"along", w.alongX ? "x" : "y"}, {"c", std::round(w.c)}, {"from_mm", std::round(w.s0)},
                     {"to_mm", std::round(w.s1)}, {"z0", std::round(w.z0)}, {"z1", std::round(w.z1)},
                     {"place", w.outer ? "outline" : "interior"}, {"openings", w.openings}});
    }
    return out;
  }
};

const json& rolesData() {
  static const json data = json::parse(guideData("timber"));
  return data;
}
}  // namespace

json wallFrameInputs(const doc::Modeler& m, const json& options, const std::string& replacing) {
  Reader r(m, options, replacing);
  json report = json::object();
  r.readWalls();
  r.readGrid(report);
  r.readBays();
  r.readPlans();
  r.classify();
  json inputs = r.makeInputs(report);
  json axes = json::object();
  for (const char* f : {"x", "y"}) {
    json list = json::array();
    const auto& a = f[0] == 'x' ? r.ax : r.ay;
    for (std::size_t k = 0; k < a.size(); ++k)
      list.push_back({{"name", std::string(f[0] == 'x' ? "X" : "Y") + std::to_string(k + 1)}, {"at", std::round(a[k].v)},
                      {"from", a[k].from}, {"secondary", a[k].secondary}});
    axes[f] = list;
  }
  report["axes"] = axes;
  report["storeys"] = r.storeys;
  report["walls"] = r.wallsReport();
  report["skipped"] = r.skipped;
  report["warnings"] = r.warnings;
  report["options"] = options.is_object() ? options : json::object();
  // what the walls decide, to tell later whether they still read the same (frame_from_walls stale)
  json decided = inputs;
  decided.erase("levels");
  decided.erase("grid");  // lane frame5: only a way of taking the frame's old grid away
  report["decided"] = decided;
  return json{{"inputs", inputs}, {"report", report}};
}

void sizeWallFrameBeams(const doc::Modeler& m, json& args, json& report) {
  json beams = json::array();
  if (!report.value("options", json::object()).value("size_beams", true)) return;
  json& inputs = args["inputs"];
  json chosen = inputs.value("member_sections", json::object());
  const json given = chosen;  // the sections asked for: kept where the table decides nothing
  std::map<std::string, json> givenUp;  // beams no section of the table holds: their last row
  const json& roles = rolesData().at("roles").at("entries");
  for (int round = 0; round < 6; ++round) {
    doc::Modeler scratch;
    scratch.copyFrom(m);
    json trial = args;
    trial.erase("expected_revision");
    trial["inputs"]["member_sections"] = chosen;
    const auto made = scratch.generateFrame(trial.dump());
    if (!made.ok()) return;  // generate_frame itself says what is wrong
    const json made_json = json::parse(*made);
    const std::string frame = made_json.value("frame", std::string());
    std::set<doc::ObjectId> mine;
    for (const auto& id : scratch.document().subtree(frame)) mine.insert(id);
    const json checks = json::parse(doc::upperColumnBeamChecks(scratch.document()));
    beams = json::array();
    bool bumped = false;
    for (const auto& row : checks.value("beams", json::array())) {
      std::vector<std::string> keys;
      std::string catalog;
      bool reachesOut = false;  // lane upperfree: a beam of an overhang
      for (const auto& id : row.value("beams", json::array())) {
        const Object* o = scratch.document().find(id.get<std::string>());
        if (!o || !mine.count(o->id)) continue;
        if (const auto k = attr(*o, "frame_key"); !k.empty()) keys.push_back(k);
        reachesOut = reachesOut || !attr(*o, "overhang").empty();
      }
      if (keys.empty()) continue;
      const std::string role = row.value("role", std::string());
      const std::string status = row.value("status", std::string());
      json entry = {{"beams", keys}, {"role", role}, {"span_mm", row.value("span_mm", json())},
                    {"section", row.value("section", json())}, {"check", status}, {"text", row.value("text", std::string())}};
      if (givenUp.count(keys.front())) {
        beams.push_back(givenUp.at(keys.front()));
        continue;
      }
      // Lane upperfree: a beam reaching out past the first storey (跳ね出し梁) or carried out there: the check reckons a
      // beam held at both ends only, and no table gives a cantilever's section: it keeps its section, 要確認.
      if (reachesOut) {
        entry["status"] = "要確認";
        entry["why"] = "跳ね出し梁（またはその先の梁）です。参考値の計算は両端で支えた梁だけで、表にも持ち出しの断面が無いので、断面は元のままです。設計で決めます";
        beams.push_back(entry);
        continue;
      }
      if (status == "over" && roles.contains(role)) {
        // the next deeper section of the same width in the role's table
        const double w = row.at("section").value("width_mm", 0.0), dep = row.at("section").value("depth_mm", 0.0);
        std::string next;
        double best = 1e300;
        for (const auto& id : roles.at(role).value("sections", json::array())) {
          const auto s = section(id.get<std::string>());
          if (std::abs(s.width - w) < 0.5 && s.depth > dep + 0.5 && s.depth < best) best = s.depth, next = id.get<std::string>();
        }
        if (!next.empty() && round < 5) {
          for (const auto& k : keys) chosen[k] = next;
          bumped = true;
          entry["status"] = "deeper";
        } else {
          // no section of the table holds it: the beam keeps the section it had before sizing (never the deepest
          // tried, which would look decided)
          entry["status"] = "要確認";
          entry["why"] = "表（roles.json の " + role + "）の一番深い断面（" + mm(w) + "×" + mm(dep) +
                         "）でも参考値を超えます。断面は元のままにしました。梁の下に柱・壁を足すか、断面を設計で決めます";
          for (const auto& k : keys) {
            if (given.contains(k)) chosen[k] = given.at(k);
            else chosen.erase(k);
          }
          givenUp[keys.front()] = entry;
          bumped = true;  // made once more with the section it had
        }
      } else if (status == "within") {
        entry["status"] = "chosen";
        entry["why"] = "表の断面で参考値（上の階の柱を受ける梁の照合）の範囲内";
      } else {
        entry["status"] = "要確認";
        entry["why"] = "表で決められません：" + row.value("reason", std::string("未評価"));
        if (row.contains("missing")) entry["missing"] = row.at("missing");
      }
      beams.push_back(entry);
    }
    if (!bumped) break;
  }
  if (!chosen.empty()) inputs["member_sections"] = chosen;
  report["beams"] = beams;
}

json wallFrameMembers(const Document& d, const std::string& frame, const json& report) {
  json out = json::array();
  if (frame.empty() || !d.find(frame)) return out;
  struct Member {
    std::string role, key;
    double x0, y0, z0, x1, y1, z1;
  };
  std::vector<Member> members;
  for (const auto& id : d.subtree(frame)) {
    const Object* o = d.find(id);
    if (!o) continue;
    const std::string role = attr(*o, "kind"), key = attr(*o, "frame_key");
    if (role.empty() || key.empty() || key.rfind("grid/", 0) == 0) continue;
    const Bnd_Box b = construction::lineBounds(d, *o);
    if (b.IsVoid()) continue;
    Member mb{role, key};
    b.Get(mb.x0, mb.y0, mb.z0, mb.x1, mb.y1, mb.z1);
    members.push_back(mb);
  }
  for (const auto& w : report.value("walls", json::array())) {
    const bool alongX = w.value("along", std::string()) == "x";
    const double c = w.value("c", 0.0), s0 = w.value("from_mm", 0.0), s1 = w.value("to_mm", 0.0);
    const double z0 = w.value("z0", 0.0), z1 = w.value("z1", 0.0);
    std::map<std::string, int> counts;
    for (const auto& mb : members) {
      const double cx = (mb.x0 + mb.x1) / 2, cy = (mb.y0 + mb.y1) / 2;
      const double across = alongX ? cy : cx;
      const double lo = alongX ? mb.x0 : mb.y0, hi = alongX ? mb.x1 : mb.y1;
      if (std::abs(across - c) > 60) continue;
      if (std::min(hi, s1 + 60) - std::max(lo, s0 - 60) <= 0) continue;
      if (mb.z1 < z0 - 400 || mb.z0 > z1 + 50) continue;
      // a member along the wall's line, or standing on it (a column, a stud)
      const double alongSize = hi - lo, acrossSize = alongX ? mb.y1 - mb.y0 : mb.x1 - mb.x0;
      if (alongSize < acrossSize && alongSize > 200) continue;
      ++counts[mb.role];
    }
    out.push_back({{"wall", w.at("wall")}, {"name", w.value("name", std::string())}, {"storey", w.value("storey", 0)},
                   {"line", w.value("line", std::string())}, {"place", w.value("place", std::string())},
                   {"members", counts}});
  }
  return out;
}

json frameFromWalls(const doc::Modeler& m) {
  const Document& d = m.document();
  json frames = json::array();
  for (const auto& o : d.objects()) {
    const auto* g = std::get_if<doc::GroupNode>(&o.recipe.base);
    if (!g || g->constructionFrame.empty()) continue;
    const json manifest = json::parse(g->constructionFrame, nullptr, false);
    if (!manifest.is_object()) continue;
    const json inputs = manifest.value("inputs", json::object());
    if (!inputs.contains("from_walls")) continue;
    const json record = inputs.at("from_walls");
    json entry = {{"frame", o.id}, {"name", o.name}, {"record", record}, {"members", wallFrameMembers(d, o.id, record)}};
    try {
      const json again = wallFrameInputs(m, record.value("options", json::object()), o.id);
      const json now = again.at("report").at("decided"), then = record.value("decided", json::object());
      json changed = json::array();
      for (const auto& [k, v] : now.items())
        if (!then.contains(k) || then.at(k) != v) changed.push_back(k);
      for (const auto& [k, v] : then.items())
        if (!now.contains(k)) changed.push_back(k);
      entry["stale"] = !changed.empty();
      entry["changed"] = changed;
      if (!changed.empty())
        entry["text"] = "壁が架構を作った時から変わっています（" + changed.dump() + "）。generate_frame {from_walls, replace} で作り直せます";
    } catch (const std::exception& e) {
      entry["stale"] = true;
      entry["text"] = e.what();
    }
    frames.push_back(entry);
  }
  return json{{"frames", frames}};
}

std::vector<std::string> framesInStepWithWalls(const doc::Modeler& m) {
  std::vector<std::string> out;
  for (const auto& f : frameFromWalls(m).value("frames", json::array()))
    if (!f.value("stale", true)) out.push_back(f.value("frame", std::string()));
  return out;
}

std::string frameRecordInStep(const doc::Modeler& m, const std::string& frame) {
  const Object* o = m.document().find(frame);
  const auto* g = o ? std::get_if<doc::GroupNode>(&o->recipe.base) : nullptr;
  if (!g) return {};
  json manifest = json::parse(g->constructionFrame, nullptr, false);
  if (!manifest.is_object() || !manifest.contains("inputs") || !manifest["inputs"].contains("from_walls")) return {};
  json& record = manifest["inputs"]["from_walls"];
  record["decided"] = wallFrameInputs(m, record.value("options", json::object()), frame).at("report").at("decided");
  return manifest.dump();
}
}  // namespace sbr::construction
