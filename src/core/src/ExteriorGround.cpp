// Lane exterior3 (docs/lanes/exterior3.md): where a point of the site is in words, the ground's fall between the heights given, and
// what a person must look at outside the building. See ExteriorWorks.h.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>

#include "sbr/doc/Document.h"
#include "sbr/doc/ExteriorWorks.h"
#include "sbr/doc/Modeler.h"
#include "PrecutTables.h"  // gridPlace
#include "sbr/doc/SiteDrainage.h"
#include "sbr/doc/SiteFit.h"
#include "sbr/doc/SiteMarkers.h"

namespace sbr::doc {
namespace {
using At = std::array<double, 2>;

constexpr double kByBuilding = 1500.0;  // the ground this near a wall is the ground beside the building
constexpr double kLeastRun = 300.0;     // two heights nearer than this are one place (or a step)

std::string grouped(double v) {
  const long long n = std::llround(v);
  std::string s = std::to_string(std::llabs(n));
  for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) s.insert(static_cast<std::size_t>(i), ",");
  return (n < 0 ? "-" : "") + s;
}
std::string metresText(double v) {
  const long long h = std::llround(v);
  char buf[32];
  std::snprintf(buf, sizeof buf, "%s%.3f", h > 0 ? "+" : h < 0 ? "-" : "±", std::llabs(h) / 1000.0);
  return buf;
}
double toSegment(const At& p, const At& a, const At& b) {
  const double dx = b[0] - a[0], dy = b[1] - a[1], l2 = dx * dx + dy * dy;
  const double t = l2 > 0 ? std::clamp(((p[0] - a[0]) * dx + (p[1] - a[1]) * dy) / l2, 0.0, 1.0) : 0.0;
  return std::hypot(p[0] - a[0] - t * dx, p[1] - a[1] - t * dy);
}
bool insideOf(const std::vector<gp_Pnt>& o, const At& p) {
  bool in = false;
  for (std::size_t i = 0, j = o.size() - 1; i < o.size(); j = i++)
    if ((o[i].Y() > p[1]) != (o[j].Y() > p[1]) && p[0] < (o[j].X() - o[i].X()) * (p[1] - o[i].Y()) / (o[j].Y() - o[i].Y()) + o[i].X()) in = !in;
  return in;
}
// The storeys' outlines, seen from above.
struct Building {
  std::vector<std::vector<gp_Pnt>> outlines;
  explicit Building(const Document& document) {
    for (const FloorLevel& l : document.settings().levels)
      for (const auto& o : Modeler::enclosedOutlines(document, l.elevation))
        if (o.size() > 2) outlines.emplace_back(o.begin(), o.end());
  }
  bool holds(const At& p) const {
    return std::any_of(outlines.begin(), outlines.end(), [&](const auto& o) { return insideOf(o, p); });
  }
  double from(const At& p) const {  // 0 inside; 1e300 with no building
    if (holds(p)) return 0;
    double least = 1e300;
    for (const auto& o : outlines)
      for (std::size_t i = 0, j = o.size() - 1; i < o.size(); j = i++) least = std::min(least, toSegment(p, {o[j].X(), o[j].Y()}, {o[i].X(), o[i].Y()}));
    return least;
  }
  bool between(const At& a, const At& b) const {
    for (int k = 0; k <= 40; ++k)
      if (holds({a[0] + (b[0] - a[0]) * (k / 40.0), a[1] + (b[1] - a[1]) * (k / 40.0)})) return true;
    return false;
  }
  bool fallsTo(const At& high, const At& low) const {
    const double at = from(low);
    return at < kByBuilding && at < from(high) - 1.0;
  }
};
bool hasGrid(const Document& document) {
  return std::any_of(document.objects().begin(), document.objects().end(), [&](const Object& o) {
    const auto* node = std::get_if<GroupNode>(&o.recipe.base);
    return node && node->grid && document.isVisible(o.id) && (node->grid->x.size() > 1 || node->grid->y.size() > 1);  // as gridPlace
  });
}
}  // namespace

std::string outsidePlace(const Document& document, double x, double y) {
  if (hasGrid(document)) return gridPlace(document, x, y);
  struct Side {
    double off;
    std::string name;
    double dx, dy;
  };
  std::vector<Side> sides;
  const auto rows = siteBoundaryRows(document).rows;
  for (std::size_t i = 0; i < rows.size(); ++i) {
    const SiteBoundaryRow& r = rows[i];
    const double dx = r.next.X() - r.at.X(), dy = r.next.Y() - r.at.Y(), l = std::hypot(dx, dy);
    if (l < 1.0) continue;
    sides.push_back({toSegment({x, y}, {r.at.X(), r.at.Y()}, {r.next.X(), r.next.Y()}), r.name + "-" + rows[(i + 1) % rows.size()].name, dx / l, dy / l});
  }
  if (sides.size() < 2) return gridPlace(document, x, y);
  std::stable_sort(sides.begin(), sides.end(), [](const Side& a, const Side& b) { return a.off < b.off; });
  // The nearest, and the nearest of those that run another way: two distances that cross.
  const auto other = std::find_if(sides.begin() + 1, sides.end(), [&](const Side& s) { return std::abs(s.dx * sides[0].dy - s.dy * sides[0].dx) > 0.5; });
  std::string out = sides[0].name + " から " + grouped(sides[0].off);
  if (other != sides.end()) out += "・" + other->name + " から " + grouped(other->off);
  return out;
}

std::string ExteriorGroundFall::slope() const {
  if (level()) return "平ら";
  if (step()) return "段差";
  char buf[48];
  std::snprintf(buf, sizeof buf, "1/%lld（%.1f%%）", std::llround(runMm / dropMm), dropMm / runMm * 100.0);
  return buf;
}

std::vector<ExteriorGroundFall> exteriorGroundFalls(const Document& document) {
  std::vector<ExteriorGroundFall> out;
  const ExteriorWorks works = exteriorWorksOf(document);
  const auto& h = works.heights;
  if (h.size() < 2) return out;
  const Building building(document);
  std::set<std::pair<std::size_t, std::size_t>> asked, pairs;
  const auto indexAt = [&](double x, double y) {
    std::size_t best = 0;
    for (std::size_t i = 1; i < h.size(); ++i)
      if (std::hypot(h[i].at[0] - x, h[i].at[1] - y) < std::hypot(h[best].at[0] - x, h[best].at[1] - y)) best = i;
    return best;
  };
  for (const auto& s : works.slopes)
    if (const std::size_t i = indexAt(s[0], s[1]), j = indexAt(s[2], s[3]); i != j) asked.insert(std::minmax(i, j));
  for (std::size_t i = 0; i < h.size(); ++i) {
    std::optional<std::size_t> nearest;
    double least = 1e300;
    for (std::size_t j = 0; j < h.size(); ++j) {
      if (j == i || h[j].existing != h[i].existing) continue;
      const double d = std::hypot(h[i].at[0] - h[j].at[0], h[i].at[1] - h[j].at[1]);
      if (d >= kLeastRun && d < least - 1.0 && !building.between(h[i].at, h[j].at)) least = d, nearest = j;
    }
    if (nearest && !asked.count(std::minmax(i, *nearest))) pairs.insert(std::minmax(i, *nearest));
  }
  for (const auto* list : {&asked, &pairs})
    for (const auto& [i, j] : *list) {
      ExteriorGroundFall f;
      const bool down = h[i].heightMm >= h[j].heightMm;
      f.high = down ? i : j, f.low = down ? j : i;
      f.runMm = std::hypot(h[i].at[0] - h[j].at[0], h[i].at[1] - h[j].at[1]);
      f.dropMm = h[f.high].heightMm - h[f.low].heightMm;
      f.asked = list == &asked;
      f.toBuilding = !f.level() && building.fallsTo(h[f.high].at, h[f.low].at);
      out.push_back(f);
    }
  return out;
}

draw::Table exteriorGroundTable(const Document& document) {
  draw::Table t;
  t.title = kExteriorGroundTitle;
  t.headers = {"高い点（位置）", "高さ", "低い点（位置）", "高さ", "距離", "高さの差", "勾配", "確かめ"};
  t.keyColumns = 1;
  const ExteriorWorks works = exteriorWorksOf(document);
  const auto falls = exteriorGroundFalls(document);
  const auto name = [&](const ExteriorHeight& h) {
    return (h.name.empty() ? std::string() : h.name + "　") + (h.existing ? "現況 " : "") + outsidePlace(document, h.at[0], h.at[1]);
  };
  std::set<std::size_t> told;
  bool building = false;
  for (const ExteriorGroundFall& f : falls) {
    const ExteriorHeight &high = works.heights[f.high], &low = works.heights[f.low];
    told.insert(f.high), told.insert(f.low);
    building = building || f.toBuilding;
    t.rows.push_back({name(high), metresText(high.heightMm), name(low), metresText(low.heightMm), grouped(f.runMm), grouped(f.dropMm), f.slope(),
                      f.toBuilding ? "要確認：水が建物の側へ流れる" : f.level() ? "水が流れない（平ら）" : high.existing != low.existing ? "計画と現況の差" : f.asked ? "選んだ 2 点" : "―"});
  }
  for (std::size_t i = 0; i < works.heights.size(); ++i)
    if (!told.count(i)) t.rows.push_back({name(works.heights[i]), metresText(works.heights[i].heightMm), "―", "―", "―", "―", "―", "比べる点が無い"});
  if (t.rows.empty()) return t;
  t.notes = {"高さは図面の ±0 から（m）、距離と差は mm。水は高い点から低い点へ流れる。選んだ 2 点と、近い 2 点どうし（建物を挟まない所）。"};
  if (building) t.notes.push_back("「建物の側へ流れる」は、低い点が建物の近く（" + grouped(kByBuilding) + " mm 以内）で、高い点より建物に近い所。側溝・雨水ますで受けるなら、このままでもよい。");
  t.notes.push_back("勾配がよいかの判定ではない。");
  return t;
}

void siteFitsOfTheExterior(const Document& document, std::vector<SiteFit>& out) {
  const auto tell = [&](const char* kind, const At& at, std::string text, std::string todo) {
    SiteFit f;
    f.kind = kind, f.text = std::move(text), f.todo = std::move(todo);
    f.at = gp_Pnt(at[0], at[1], 0);
    f.workOnly = true;
    out.push_back(std::move(f));
  };
  const SiteDrainage d = siteDrainageOf(document);
  for (const DrainageFall& fall : drainageFalls(d)) {
    if (!fall.uphill() && !fall.differs()) continue;
    const std::string pipe = drainageRouteName(d.routes[fall.route].kind) + "「" + drainagePointCode(d, fall.from) + "」→「" + drainagePointCode(d, fall.to) + "」";
    if (fall.uphill())
      tell("drain_uphill", d.points[fall.to].at, pipe + "：下流の管底が" + (fall.dropMm < -0.5 ? " " + grouped(-fall.dropMm) + " mm 高く、逆に流れる" : std::string("同じ高さで、流れない")),
           "ますの管底の高さか、管の向き（点の順）を直します（敷地の排水・擁壁）");
    else
      tell("drain_slope_differs", d.points[fall.to].at, pipe + "：管底の差は " + grouped(fall.dropMm) + " mm（" + fall.slope() + "）で、入力した勾配 " + d.routes[fall.route].slope + " と合わない",
           "管底の高さか勾配のどちらかを直します（敷地の排水・擁壁）");
  }
  const auto inverts = drainageInverts(d);
  for (std::size_t i = 0; i < d.points.size(); ++i)
    if (const std::string problem = basinProblem(d.points[i], inverts[i]); !problem.empty())
      tell("basin_depth", d.points[i].at, "ます「" + drainagePointCode(d, i) + "」：" + problem.substr(std::string("要確認：").size()), "ますの天端・深さ・管底の高さを直します（敷地の排水・擁壁）");

  const ExteriorWorks works = exteriorWorksOf(document);
  const auto marks = exteriorMarks(works);
  for (const ExteriorGroundFall& f : exteriorGroundFalls(document))
    if (f.toBuilding && !works.heights[f.high].existing && !works.heights[f.low].existing)
      tell("ground_to_building", works.heights[f.low].at,
           "地面（計画高）が建物の側へ下がっている：" + outsidePlace(document, works.heights[f.high].at[0], works.heights[f.high].at[1]) + " → " +
               outsidePlace(document, works.heights[f.low].at[0], works.heights[f.low].at[1]) + (f.step() ? "（段差）" : "（" + f.slope() + "）"),
           "計画高を直すか、低い所に側溝・雨水ますを置きます（外構）");
  const Building building(document);
  for (std::size_t i = 0; i < works.works.size(); ++i) {
    const ExteriorWork& w = works.works[i];
    if (w.status == "remove" || w.points.empty()) continue;
    if (w.fall && building.fallsTo({(*w.fall)[0], (*w.fall)[1]}, {(*w.fall)[2], (*w.fall)[3]}))
      tell("ground_to_building", {(*w.fall)[2], (*w.fall)[3]}, marks[i] + " " + exteriorKindName(w.kind) + "の水の流れる向きが建物の側", "向きを逆にするか、低い側に側溝・雨水ますを置きます（外構）");
    if (exteriorKindIsStructure(w.kind))
      tell("exterior_building", w.points.front(), marks[i] + " " + exteriorKindName(w.kind) + "（" + exteriorSizeText(w) + (w.heightMm > 0 ? "、高さ " + grouped(w.heightMm) : std::string("、高さ 未入力")) + "）：" + kExteriorBuildingWords,
           "建築物に当たるかを、審査する所（特定行政庁・指定確認検査機関）に確かめます。当たる時は、建物として入れて、申請の図と面積に加えます（今は入っていません）");
  }
}
}  // namespace sbr::doc
