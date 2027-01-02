// Lane beamcheck: see sbr/doc/BeamCheck.h.
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/SillCheck.h"
#include "sbr/FrameLine.h"  // lane outerface1: by the line a timber belongs to
#include "sbr/LimitText.h"  // lane wallsafe1
#include "sbr/Probe.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <tuple>

#include <BRepAdaptor_Curve.hxx>
#include <BRep_Tool.hxx>
#include <BRepBuilderAPI_MakeVertex.hxx>
#include <BRepClass3d_SolidClassifier.hxx>
#include <BRepExtrema_DistShapeShape.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepGProp.hxx>
#include <Bnd_Box.hxx>
#include <GProp_GProps.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>

#include "CheckMemo.h"  // lane calcspeed1
#include "FlatSolid.h"
#include "LoadShares.h"
#include "sbr/ConstructionFoundation.h"
#include "sbr/ConstructionFrame.h"
#include "sbr/ConstructionRoofFit.h"
#include "sbr/FrameJoints.h"  // base500: the 受け金物
#include "sbr/WallTypes.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/MemberCheck.h"  // lane houses6b
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PostCheck.h"
#include "sbr/geom/Measure.h"
#include "sbr/doc/SeismicLoad.h"
#include "sbr/doc/UndrawnWalls.h"  // lane gable2

namespace sbr::doc {
namespace {
using nlohmann::json;

constexpr double kSameDistance = 0.01;  // mm: two members this near to each other in distance are as near (lane houses6b)

std::string attr(const Object& o, const Document& d, const char* key) {
  const auto it = o.attributes.find(key);
  if (it != o.attributes.end()) return it->second;
  const auto* ref = std::get_if<ComponentInstance>(&o.recipe.base);
  const auto* def = ref ? d.findDefinition(ref->definitionId) : nullptr;
  if (def && def->objects.size() == 1) {
    const auto value = def->objects[0].attributes.find(key);
    if (value != def->objects[0].attributes.end()) return value->second;
  }
  return {};
}
std::string num(double v, int decimals);
std::string num(double v, int decimals) {
  char text[64];
  std::snprintf(text, sizeof text, "%.*f", decimals, v);
  std::string s = text;
  const std::size_t dot = s.find('.');
  const std::size_t end = dot == std::string::npos ? s.size() : dot;
  const std::size_t start = !s.empty() && s[0] == '-' ? 1 : 0;
  for (std::size_t i = end; i > start + 3; i -= 3) s.insert(i - 3, ",");
  return s;
}
struct Box {
  double x0, y0, z0, x1, y1, z1;
  double cx() const { return (x0 + x1) / 2; }
  double cy() const { return (y0 + y1) / 2; }
};
std::optional<Box> boxOf(const Document& d, const Object& o) {
  if (o.shape.IsNull()) return std::nullopt;
  const Bnd_Box b = construction::lineBounds(d, o);
  if (b.IsVoid()) return std::nullopt;
  Box out{};
  b.Get(out.x0, out.y0, out.z0, out.x1, out.y1, out.z1);
  return out;
}
bool beamRole(const std::string& kind) {
  return kind == "rim_beam" || kind == "floor_beam" || kind == "eave_beam" || kind == "roof_beam" || kind == "beam" || kind == "girder";
}
// Lane wallsfirst3: the depth a beam needs for its たわみ when it is `times` over the limit as deep as it is (I by the cube).
double depthForSag(double depth, double times) { return depth * std::cbrt(times); }
bool floorRole(const std::string& kind) { return kind == "rim_beam" || kind == "floor_beam" || kind == "beam" || kind == "girder"; }

// Lane gable2 (codereview12, 2 and 3): the floor beams of the model in plan, for who is beside a beam at a place. A beam beside it that
// stops partway is beside it only that far: chosen once for a span, the floor past its end was on no beam.
struct FloorAround {
  struct Beam {
    bool alongX = true;
    double line = 0, a = 0, b = 0, top = 0;
  };
  struct Slant {  // a beam not along X or Y, by its axis
    double x0 = 0, y0 = 0, x1 = 0, y1 = 0, top = 0;
  };
  struct Section {  // a part of a beam (positions along X or Y) with the same beams beside it
    double from = 0, to = 0;
    std::optional<double> below, above;  // their lines
  };
  static constexpr double kLevel = 200, kPast = 60;
  std::vector<Beam> beams;
  std::vector<Slant> slants;

  std::optional<double> beside(bool alongX, double line, double top, double at, int side) const {
    std::optional<double> out;
    for (const Beam& o : beams) {
      if (o.alongX != alongX || std::abs(o.top - top) > kLevel || (o.line - line) * side <= 1 || at < o.a - kPast || at > o.b + kPast) continue;
      if (!out || (o.line - *out) * side < 0) out = o.line;
    }
    return out;
  }
  // As it was chosen before, for a place with none: the nearest beside half of the span or more; else (lane beamgap1) the farthest.
  std::optional<double> mostly(bool alongX, double line, double top, double from, double to, int side) const {
    std::map<long long, double> along;
    for (const Beam& o : beams) {
      if (o.alongX != alongX || std::abs(o.top - top) > kLevel || (o.line - line) * side <= 1) continue;
      if (const double part = std::min(to, o.b) - std::max(from, o.a); part > 1) along[std::llround(o.line)] += part;
    }
    std::optional<double> half, any;
    for (const auto& [key, part] : along) {
      const double c = static_cast<double>(key);
      if (part >= (to - from) / 2 && (!half || (c - *half) * side < 0)) half = c;
      if (!any || (c - *any) * side > 0) any = c;
    }
    return half ? half : any;
  }
  // The parts of x0 .. x1 of the beam at `line`; from .. to: its span there.
  std::vector<Section> sections(bool alongX, double line, double top, double from, double to, double x0, double x1) const {
    std::vector<double> cuts{x0, x1};
    for (const Beam& o : beams) {
      if (std::abs(o.top - top) > kLevel) continue;
      if (o.alongX != alongX) cuts.push_back(o.line);
      else cuts.push_back(o.a), cuts.push_back(o.b);
    }
    std::sort(cuts.begin(), cuts.end());
    std::vector<Section> out;
    for (std::size_t c = 1; c < cuts.size(); ++c) {
      Section s;
      s.from = std::max(x0, cuts[c - 1]), s.to = std::min(x1, cuts[c]);
      if (s.to - s.from < 0.5) continue;
      const double at = (s.from + s.to) / 2;
      s.below = beside(alongX, line, top, at, -1), s.above = beside(alongX, line, top, at, 1);
      if (!s.below) s.below = mostly(alongX, line, top, from, to, -1);
      if (!s.above) s.above = mostly(alongX, line, top, from, to, 1);
      out.push_back(s);
    }
    return out;
  }
  // Does a slanting beam pass between this part and a beam beside it?
  bool slanted(bool alongX, double line, double top, const Section& s) const {
    for (const auto& other : {s.below, s.above}) {
      if (!other) continue;
      const double c0 = std::min(line, *other) + 30, c1 = std::max(line, *other) - 30;
      for (const Slant& o : slants) {
        if (std::abs(o.top - top) > kLevel) continue;
        const double p0 = alongX ? o.x0 : o.y0, p1 = alongX ? o.x1 : o.y1, q0 = alongX ? o.y0 : o.x0, q1 = alongX ? o.y1 : o.x1;
        double t0 = 0, t1 = 1;
        const auto cut = [&](double at, double step, double low, double high) {
          if (std::abs(step) < 1e-9) return at > low && at < high;
          double a = (low - at) / step, b = (high - at) / step;
          if (a > b) std::swap(a, b);
          t0 = std::max(t0, a), t1 = std::min(t1, b);
          return t0 < t1;
        };
        if (cut(p0, p1 - p0, s.from + 1, s.to - 1) && cut(q0, q1 - q0, c0, c1)) return true;
      }
    }
    return false;
  }
  // The axis of a body by its longest straight edge.
  static Slant axisOf(const TopoDS_Shape& shape, const Box& box) {
    double ux = 0, uy = 0, longest = 0;
    for (TopExp_Explorer e(shape, TopAbs_EDGE); e.More(); e.Next()) {
      const TopoDS_Edge edge = TopoDS::Edge(e.Current());
      if (BRep_Tool::Degenerated(edge)) continue;
      const gp_Pnt a = BRep_Tool::Pnt(TopExp::FirstVertex(edge)), b = BRep_Tool::Pnt(TopExp::LastVertex(edge));
      if (const double length = a.Distance(b); length > longest) longest = length, ux = (b.X() - a.X()) / 2, uy = (b.Y() - a.Y()) / 2;
    }
    return {box.cx() - ux, box.cy() - uy, box.cx() + ux, box.cy() + uy, box.z1};
  }
};
const char* const kSlantBeside = "この梁と隣の梁の間を斜めの梁が通るので、受ける床の幅が読めません";
bool inside(const construction::RoofFitLoop& loop, double x, double y) {
  bool in = false;
  for (std::size_t i = 0, j = loop.size() - 1; i < loop.size(); j = i++)
    if ((loop[i].y > y) != (loop[j].y > y) && x < (loop[j].x - loop[i].x) * (y - loop[i].y) / (loop[j].y - loop[i].y) + loop[i].x) in = !in;
  return in;
}

// A beam simply held at 0 and L under point loads (x mm, F N).
using Loads = std::vector<std::pair<double, double>>;
void uniform(Loads& out, double a, double b, double w, double L) {  // w N/mm from a to b, as short pieces
  if (b - a <= 1e-9 || w <= 0) return;
  const int n = std::max(1, static_cast<int>(std::ceil((b - a) / (L / 200))));
  const double step = (b - a) / n;
  for (int i = 0; i < n; ++i) out.emplace_back(a + (i + 0.5) * step, w * step);
}
struct Forces {
  double left = 0, right = 0, moment = 0;  // N, N, N mm
};
Forces forces(Loads loads, double L) {
  Forces f;
  std::sort(loads.begin(), loads.end());
  for (const auto& [x, F] : loads) {
    f.left += F * (L - x) / L;
    f.right += F * x / L;
  }
  for (const auto& [at, unused] : loads) {
    (void)unused;
    double m = f.left * at;
    for (const auto& [x, F] : loads) {
      if (x >= at) break;
      m -= F * (at - x);
    }
    f.moment = std::max(f.moment, m);
  }
  return f;
}
// Lane beamgap3: the largest shear of a span, N. At a support it is that of one side of it, not the reaction (both sides together, and
// what stands right over the support): on the span's side the loads between the supports and the moment of the end past it over the
// span, on the end's side the end's own loads. The other end's moment takes some off: not counted (its live load may be away).
std::array<double, 2> supportShears(const Loads& loads, double L, const std::array<double, 2>& endMoment, const std::array<double, 2>& endLoad) {
  constexpr double kOver = 1.0;  // mm: right over the support
  double left = endMoment[0] / L, right = endMoment[1] / L;
  for (const auto& [x, F] : loads)
    if (x > kOver && x < L - kOver) left += F * (L - x) / L, right += F * x / L;
  return {std::max(left, endLoad[0]), std::max(right, endLoad[1])};
}
double spanShear(const Loads& loads, double L, const std::array<double, 2>& endMoment, const std::array<double, 2>& endLoad) {
  const auto at = supportShears(loads, L, endMoment, endLoad);
  return std::max(at[0], at[1]);
}
double deflection(const Loads& loads, double L, double EI) {  // the largest, mm
  double most = 0;
  for (int i = 1; i < 200; ++i) {
    const double x = L * i / 200;
    double d = 0;
    for (const auto& [a, F] : loads) {
      const double b = L - a;
      d += x <= a ? F * b * x * (L * L - b * b - x * x) / (6 * EI * L) : F * a * (L - x) * (L * L - a * a - (L - x) * (L - x)) / (6 * EI * L);
    }
    most = std::max(most, d);
  }
  return most;
}
}  // namespace

namespace {
// Lane wood2 (docs/lanes/wood2.md): where the strengths of 集成材・LVL were read (2026-12-22, each table twice, compared cell by cell).
// 国土交通省「関係告示の改正案に係る意見募集結果について」(平成20年2月6日) の「改正告示新旧対照条文」: 表一〜表四 and the shear table in full. The
// amendments read since (平成30年告示81号, 令和2年821号, 令和7年771号, 令和8年336号) leave these tables 「（略）」: unchanged.
constexpr const char* kGlulamNotice = "平成13年国土交通省告示第1024号 第三 第二号イ ";
constexpr const char* kGlulamUrl = "（平成20年告示第117号の新旧対照条文 https://www.mlit.go.jp/pubcom/07/kekka/pubcomk132/02.pdf ";
// Lane structfig1 (2026-12-30): the whole notice is on no national site; the full text put up by 建築行政情報センター was read. The tables taken from it are
// 「（略）」 (= unchanged) in 令和2年告示第821号's 官報 (185〜186頁, read again the same day) and in 令和8年告示第336号's 新旧対照表.
constexpr const char* kFullTextUrl =
    "（（一財）建築行政情報センターが載せた全文の写し https://www.icba.or.jp/kenchikuhorei/2018tsuiho/505_523_9.1.pdf 、平成28年の改正まで。国のサイトの写しではなく、"
    "官報とは突き合わせていません。令和2年告示第821号の官報 https://www.mlit.go.jp/jutakukentiku/build/content/001381081.pdf では「（略）」＝変わっていません。";
constexpr const char* kFullTextUrlFirst =
    "（（一財）建築行政情報センターが載せた全文の写し https://www.icba.or.jp/kenchikuhorei/2018tsuiho/505_523_9.1.pdf 、平成28年の改正まで。国のサイトの写しではなく、"
    "官報とは突き合わせていません。令和8年告示第336号の新旧対照表 https://www.mlit.go.jp/jutakukentiku/build/content/001984784.pdf では「（略）」＝変わっていません。";
constexpr const char* kFullTextDay = "、2026-12-30 に読んだ）";
constexpr const char* kLvlSource =
    "平成13年国土交通省告示第1024号 第三 第二号イ 表六 A種構造用単板積層材（令和2年告示第821号、官報 令和2年8月28日 号外第178号 180〜185頁 "
    "https://www.mlit.go.jp/jutakukentiku/build/content/001381081.pdf ）";
}  // namespace

double glulamSizeFactor(int table, double depthMm) {
  struct Step { double upTo, factor; };
  // JAS 1152:2026 (https://www.maff.go.jp/j/jas/jas_standard/attach/pdf/index-484.pdf) 表19 p.18, 表28 p.24, read 2026-12-22.
  static const Step t19[] = {{100, 1.13}, {150, 1.08}, {200, 1.05}, {250, 1.02}, {300, 1.00}, {450, 0.96}, {600, 0.93}, {750, 0.91},
                             {900, 0.89}, {1050, 0.87}, {1200, 0.86}, {1350, 0.85}, {1500, 0.84}, {1650, 0.83}, {1800, 0.82}, {1e300, 0.80}};
  static const Step t28[] = {{100, 1.00}, {150, 0.96}, {200, 0.93}, {250, 0.90}, {300, 0.89}, {1e300, 0.85}};
  if (table == 19)
    for (const Step& s : t19)
      if (depthMm <= s.upTo + 1e-6) return s.factor;
  if (table == 28)
    for (const Step& s : t28)
      if (depthMm <= s.upTo + 1e-6) return s.factor;
  return 1.0;
}

const std::vector<LaminaSpecies>& laminaSpecies() {
  static const std::vector<LaminaSpecies> list = {
      {"kaba", "いたやかえで、かば、ぶな、みずなら、けやき及びアピトン", 4.8, 4.2},
      {"tamo", "たも、しおじ及びにれ", 4.2, 3.6},
      {"hinoki", "ひのき、ひば、からまつ、あかまつ、くろまつ、べいひ、ダフリカからまつ、サザンパイン、べいまつ、ホワイトサイプレスパイン及びウエスタンラーチ", 3.6, 3.0},
      {"tsuga", "つが、アラスカイエローシダー、べにまつ、ラジアタパイン及びべいつが", 3.3, 2.7},
      {"spruce", "もみ、とどまつ、えぞまつ、べいもみ、スプルース、ロッジポールパイン、ポンデローサパイン、おうしゅうあかまつ、ジャックパイン及びラワン", 3.0, 2.4},
      {"sugi", "すぎ及びべいすぎ", 2.7, 2.1},
  };
  return list;
}

const std::vector<LvlShearClass>& lvlShearClasses() {
  static const std::vector<LvlShearClass> list = {
      {"65V-55H", 'A', 4.2, 4.2}, {"60V-51H", 'A', 3.6, 3.6}, {"55V-47H", 'A', 3.6, 3.6}, {"50V-43H", 'A', 3.0, 3.0},
      {"45V-38H", 'A', 3.0, 3.0}, {"40V-34H", 'A', 2.4, 2.4}, {"35V-30H", 'A', 2.4, 2.4},
      {"65V-43H", 'B', 4.3, 2.8}, {"60V-40H", 'B', 4.0, 2.6}, {"55V-36H", 'B', 3.6, 2.4}, {"50V-33H", 'B', 3.3, 2.2}, {"45V-30H", 'B', 3.0, 2.0},
      {"40V-26H", 'B', 2.6, 1.7}, {"35V-23H", 'B', 2.3, 1.5}, {"30V-20H", 'B', 2.0, 1.3}, {"25V-16H", 'B', 1.6, 1.0},
  };
  return list;
}
std::optional<double> lvlShearStrength(const TimberStrengthRow& row, const std::string& shearClass) {
  const char kind = row.id.rfind("lvl/a/", 0) == 0 ? 'A' : row.id.rfind("lvl/b/", 0) == 0 ? 'B' : ' ';
  for (const auto& c : lvlShearClasses())
    if (c.id == shearClass && c.kind == kind) return std::min(c.fs, c.fsFlat);
  return std::nullopt;
}
std::string lvlShearText(const std::string& shearClass) {
  for (const auto& c : lvlShearClasses())
    if (c.id == shearClass)
      return "水平せん断区分 " + c.id + (c.fs > c.fsFlat ? "、使う向きが分からないので 平使い方向の低い方（縦使い方向は " + num(c.fs, 1) + "）" : std::string()) + "、告示第1024号 第三 " + (c.kind == 'A' ? "表九" : "表十");
  return {};
}

const std::vector<TimberStrengthRow>& timberStrengthRows() {
  // 平成12年建設省告示第1452号 (木材の基準強度Fc、Ft、Fb及びFsを定める件), the copy of 国土交通省 告示・通達データベース
  // (https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006531.pdf: amended up to 平成27年8月4日国土交通省告示第910号),
  // read on 2026-12-04. The amendment of 令和8年国土交通省告示第336号 (in force 2026-05-29) changes 第三号・第四号
  // (枠組壁工法) only, as 国住指第4367号 (令和8年3月3日) tells: the rows here (第一号・第二号・第五号) are not among them.
  // Fb and Fs (what the beam check uses), and Fc (lane colsize: the 柱の小径 by 告示1349号 第一第2項). 第二号's Fs: "樹種に応じ、前号の表の基準強度による".
  static const std::vector<TimberStrengthRow> rows = [] {
    std::vector<TimberStrengthRow> out;
    struct Species {
      const char* id;
      const char* name;
      double fs;
      double visual[6];  // 甲種構造材 一級・二級・三級, 乙種構造材 一級・二級・三級: Fb
      int group;         // 第二号's 樹種 group: 0, 1, 2
      double visualFc[6];  // lane colsize: the same rows' Fc (read on the same copy, 2026-12-08)
      double visualFt[6];  // lane timber2: the same rows' Ft (the same copy, 2026-12-24)
    };
    const Species species[] = {
        {"akamatsu", "あかまつ", 2.4, {33.6, 20.4, 14.4, 26.4, 16.8, 11.4}, 0, {27.0, 16.8, 11.4, 27.0, 16.8, 11.4}, {20.4, 12.6, 9.0, 16.2, 10.2, 7.2}},
        {"beimatsu", "べいまつ", 2.4, {34.2, 22.8, 17.4, 27.0, 18.0, 13.8}, 0, {27.0, 18.0, 13.8, 27.0, 18.0, 13.8}, {20.4, 13.8, 10.8, 16.2, 10.8, 8.4}},
        {"karamatsu", "からまつ", 2.1, {29.4, 25.8, 23.4, 23.4, 20.4, 17.4}, 1, {23.4, 20.4, 18.6, 23.4, 20.4, 18.6}, {18.0, 15.6, 13.8, 14.4, 12.6, 10.8}},
        {"dahurica_karamatsu", "ダフリカからまつ", 2.1, {36.0, 31.2, 27.6, 28.8, 25.2, 22.2}, 0, {28.8, 25.2, 22.2, 28.8, 25.2, 22.2}, {21.6, 18.6, 16.8, 17.4, 15.0, 13.2}},
        {"hiba", "ひば", 2.1, {34.8, 34.8, 29.4, 28.2, 27.6, 20.4}, 1, {28.2, 27.6, 23.4, 28.2, 27.6, 23.4}, {21.0, 21.0, 18.0, 16.8, 16.8, 12.6}},
        {"hinoki", "ひのき", 2.1, {38.4, 34.2, 28.8, 30.6, 27.0, 23.4}, 1, {30.6, 27.0, 23.4, 30.6, 27.0, 23.4}, {22.8, 20.4, 17.4, 18.6, 16.2, 13.8}},
        {"beitsuga", "べいつが", 2.1, {26.4, 26.4, 21.6, 21.0, 21.0, 17.4}, 0, {21.0, 21.0, 17.4, 21.0, 21.0, 17.4}, {15.6, 15.6, 13.2, 12.6, 12.6, 10.2}},
        {"ezomatsu_todomatsu", "えぞまつ及びとどまつ", 1.8, {34.2, 28.2, 17.4, 27.0, 22.8, 9.0}, 0, {27.0, 22.8, 13.8, 27.0, 22.8, 13.8}, {20.4, 17.4, 10.8, 16.2, 13.8, 5.4}},
        {"sugi", "すぎ", 1.8, {27.0, 25.8, 22.2, 21.6, 20.4, 18.0}, 2, {21.6, 20.4, 18.0, 21.6, 20.4, 18.0}, {16.2, 15.6, 13.8, 13.2, 12.6, 10.8}},
    };
    const char* visualId[6] = {"ko1", "ko2", "ko3", "otsu1", "otsu2", "otsu3"};
    const char* visualName[6] = {"甲種構造材 一級", "甲種構造材 二級", "甲種構造材 三級", "乙種構造材 一級", "乙種構造材 二級", "乙種構造材 三級"};
    for (const auto& s : species)
      for (int i = 0; i < 6; ++i) {
        out.push_back({std::string("visual/") + s.id + "/" + visualId[i], "目視等級区分", s.name, visualName[i], s.visual[i], s.fs, s.visualFc[i]});
        out.back().ft = s.visualFt[i];
      }
    // 第二号: E50 … E150 (the first group has no E50).
    const char* grade[6] = {"E50", "E70", "E90", "E110", "E130", "E150"};
    const double machine[3][6] = {{0, 12.0, 21.0, 30.6, 39.6, 48.6}, {13.8, 22.2, 30.6, 38.4, 46.8, 55.2}, {24.0, 29.4, 34.8, 40.8, 46.2, 51.6}};
    // Lane colsize: 第二号's Fc.
    const double machineFc[3][6] = {{0, 9.6, 16.8, 24.6, 31.8, 39.0}, {11.4, 18.0, 24.6, 31.2, 37.8, 44.4}, {19.2, 23.4, 28.2, 32.4, 37.2, 41.4}};
    // Lane timber2: 第二号's Ft.
    const double machineFt[3][6] = {{0, 7.2, 12.6, 18.6, 24.0, 29.4}, {8.4, 13.2, 18.6, 23.4, 28.2, 33.0}, {14.4, 17.4, 21.0, 24.6, 27.6, 31.2}};
    for (const auto& s : species)
      for (int i = 0; i < 6; ++i)
        if (machine[s.group][i] > 0) {
          out.push_back({std::string("machine/") + s.id + "/" + grade[i], "機械等級区分", s.name, grade[i], machine[s.group][i], s.fs,
                         machineFc[s.group][i]});
          out.back().ft = machineFt[s.group][i];
        }
    // Lane wood1: the JAS's E of the machine grades. 製材の日本農林規格 (平成19年農林水産省告示第1083号) 第6条, the table of 機械等級区分構造用製材:
    // E50 3.9以上5.9未満, E70 5.9以上7.8未満, E90 7.8以上9.8未満, E110 9.8以上11.8未満, E130 11.8以上13.7未満, E150 13.7以上 (GPa).
    // Read on the MAFF copy (https://www.maff.go.jp/j/jas/jas_kikaku/pdf/kikaku_40.pdf) on 2026-12-21. The grade is a range: the lower
    // limit is the design value (the larger deflection: the safer side for 告示1459号).
    {
      const double lowGpa[6] = {3.9, 5.9, 7.8, 9.8, 11.8, 13.7};
      for (auto& r : out) {
        if (r.kind != "機械等級区分") continue;
        for (int i = 0; i < 6; ++i)
          if (r.grade == grade[i]) {
            r.eLow = lowGpa[i] * 1000;
            r.eSource = "製材の日本農林規格（平成19年農林水産省告示第1083号）第6条 機械等級区分構造用製材の表：" + r.grade + " の曲げヤング係数は " +
                        num(lowGpa[i], 1) + " GPa 以上（等級の範囲の下限。平均値の規定は無い）";
          }
      }
    }
    // Lane wood1: 集成材. E from 集成材の日本農林規格 (平成19年農林水産省告示第1152号, 最終改正 平成24年農林水産省告示第1587号 as the MAFF copy
    // kikaku_47.pdf shows), 表15 (異等級構成集成材) and 表23 (同一等級構成集成材): 平均値 and 下限値, GPa. The design value is the 下限値.
    // Lane wood2: Fc / Ft / Fb from 告示1024号 第三 (above), and the same E in the JAS as it is now (JAS 1152:2026 表18・表27). A row
    // "glulam/same/E…" without F names no number of laminae: it keeps E only (a saved plan may have it).
    {
      struct G { const char* id; const char* species; const char* grade; double mean, low; };
      const G glulam[] = {
          {"glulam/sym/E170-F495", "対称異等級構成集成材", "E170-F495", 17.0, 14.0}, {"glulam/sym/E150-F435", "対称異等級構成集成材", "E150-F435", 15.0, 12.5},
          {"glulam/sym/E135-F375", "対称異等級構成集成材", "E135-F375", 13.5, 11.5}, {"glulam/sym/E120-F330", "対称異等級構成集成材", "E120-F330", 12.0, 10.0},
          {"glulam/sym/E105-F300", "対称異等級構成集成材", "E105-F300", 10.5, 9.0},  {"glulam/sym/E95-F270", "対称異等級構成集成材", "E95-F270", 9.5, 8.0},
          {"glulam/sym/E85-F255", "対称異等級構成集成材", "E85-F255", 8.5, 7.0},     {"glulam/sym/E75-F240", "対称異等級構成集成材", "E75-F240", 7.5, 6.5},
          {"glulam/sym/E65-F225", "対称異等級構成集成材", "E65-F225", 6.5, 5.5},     {"glulam/sym/E65-F220", "対称異等級構成集成材", "E65-F220", 6.5, 5.5},
          {"glulam/sym/E55-F200", "対称異等級構成集成材", "E55-F200", 5.5, 4.5},
          {"glulam/me/ME120-F330", "特定対称異等級構成集成材", "ME120-F330", 12.0, 10.0}, {"glulam/me/ME105-F300", "特定対称異等級構成集成材", "ME105-F300", 10.5, 9.0},
          {"glulam/me/ME95-F270", "特定対称異等級構成集成材", "ME95-F270", 9.5, 8.0},     {"glulam/me/ME85-F255", "特定対称異等級構成集成材", "ME85-F255", 8.5, 7.0},
          {"glulam/asym/E160-F480", "非対称異等級構成集成材", "E160-F480", 16.0, 13.5}, {"glulam/asym/E140-F420", "非対称異等級構成集成材", "E140-F420", 14.0, 11.5},
          {"glulam/asym/E125-F360", "非対称異等級構成集成材", "E125-F360", 12.5, 10.5}, {"glulam/asym/E110-F315", "非対称異等級構成集成材", "E110-F315", 11.0, 9.0},
          {"glulam/asym/E100-F285", "非対称異等級構成集成材", "E100-F285", 10.0, 8.5}, {"glulam/asym/E90-F255", "非対称異等級構成集成材", "E90-F255", 9.0, 7.5},
          {"glulam/asym/E80-F240", "非対称異等級構成集成材", "E80-F240", 8.0, 6.5},   {"glulam/asym/E70-F225", "非対称異等級構成集成材", "E70-F225", 7.0, 6.0},
          {"glulam/asym/E60-F210", "非対称異等級構成集成材", "E60-F210", 6.0, 5.0},   {"glulam/asym/E60-F205", "非対称異等級構成集成材", "E60-F205", 6.0, 5.0},
          {"glulam/asym/E50-F170", "非対称異等級構成集成材", "E50-F170", 5.0, 4.5},
          {"glulam/same/E190", "同一等級構成集成材", "E190", 19.0, 16.0}, {"glulam/same/E170", "同一等級構成集成材", "E170", 17.0, 14.0},
          {"glulam/same/E150", "同一等級構成集成材", "E150", 15.0, 12.5}, {"glulam/same/E135", "同一等級構成集成材", "E135", 13.5, 11.5},
          {"glulam/same/E120", "同一等級構成集成材", "E120", 12.0, 10.0}, {"glulam/same/E105", "同一等級構成集成材", "E105", 10.5, 9.0},
          {"glulam/same/E95", "同一等級構成集成材", "E95", 9.5, 8.0},     {"glulam/same/E85", "同一等級構成集成材", "E85", 8.5, 7.0},
          {"glulam/same/E75", "同一等級構成集成材", "E75", 7.5, 6.5},     {"glulam/same/E65", "同一等級構成集成材", "E65", 6.5, 5.5},
          {"glulam/same/E55", "同一等級構成集成材", "E55", 5.5, 4.5},
      };
      for (const G& g : glulam) {
        TimberStrengthRow r{g.id, "集成材", g.species, g.grade, 0.0, 0.0, 0.0};
        r.eMean = g.mean * 1000;
        r.eLow = g.low * 1000;
        r.eSource = std::string("集成材の日本農林規格（JAS 1152:2026）") + (std::string(g.id).rfind("glulam/same", 0) == 0 ? "表27" : "表18") +
                    "：曲げヤング係数 平均値 " + num(g.mean, 1) + "・下限値 " + num(g.low, 1) + " GPa（設計には下限値）";
        out.push_back(r);
      }
      // {row, Fc, Ft, Fb 積層方向 (表三: 正の曲げ), Fb 幅方向}
      struct S { const char* id; double fc, ft, fb, width, negative = 0; };  // negative: lane timber2, 表三 負の曲げ
      const S strength[] = {
      {"glulam/sym/E170-F495", 38.4, 33.5, 49.5, 35.4},
      {"glulam/sym/E150-F435", 33.4, 29.2, 43.5, 30.6},
      {"glulam/sym/E135-F375", 29.7, 25.9, 37.5, 27.6},
      {"glulam/sym/E120-F330", 25.9, 22.4, 33, 24},
      {"glulam/sym/E105-F300", 23.2, 20.2, 30, 21.6},
      {"glulam/sym/E95-F270", 21.7, 18.9, 27, 20.4},
      {"glulam/sym/E85-F255", 19.5, 17, 25.5, 18},
      {"glulam/sym/E75-F240", 17.6, 15.3, 24, 15.6},
      {"glulam/sym/E65-F225", 16.7, 14.6, 22.5, 15},
      {"glulam/sym/E65-F220", 15.3, 13.4, 22, 12.6},
      {"glulam/sym/E55-F200", 13.3, 11.6, 20, 10.2},
      {"glulam/me/ME120-F330", 20.2, 17.6, 33, 12.7},
      {"glulam/me/ME105-F300", 17.9, 15.6, 30, 11.7},
      {"glulam/me/ME95-F270", 16.6, 14.5, 27, 11.1},
      {"glulam/me/ME85-F255", 15.9, 13.9, 25.5, 11},
      {"glulam/asym/E160-F480", 36.5, 31.8, 48, 31.8, 34.5},
      {"glulam/asym/E140-F420", 31.7, 27.7, 42, 27, 28.5},
      {"glulam/asym/E125-F360", 28.2, 24.6, 36, 24, 25.5},
      {"glulam/asym/E110-F315", 24.5, 21.3, 31.5, 21.6, 24},
      {"glulam/asym/E100-F285", 22.1, 19.3, 28.5, 19.2, 22.5},
      {"glulam/asym/E90-F255", 20.7, 18.1, 25.5, 18, 21},
      {"glulam/asym/E80-F240", 18.5, 16.2, 24, 15, 19.5},
      {"glulam/asym/E70-F225", 16.6, 14.5, 22.5, 13.8, 18},
      {"glulam/asym/E60-F210", 15.7, 13.7, 21, 13.2, 16.5},
      {"glulam/asym/E60-F205", 14.3, 12.5, 20.5, 10.8, 16},
      {"glulam/asym/E50-F170", 12.2, 10.6, 17, 8.4, 14},
      };
      for (const S& s : strength)
        for (auto& r : out)
          if (r.id == s.id) {
            const std::string id = s.id;
            const bool me = id.rfind("glulam/me", 0) == 0, asym = id.rfind("glulam/asym", 0) == 0;
            r.fc = s.fc, r.ft = s.ft, r.fb = s.fb, r.fbOther = s.width, r.sizeTable = 19, r.fbNegative = s.negative;
            r.source = std::string(kGlulamNotice) + (me ? "表二 特定対称異等級構成集成材" : asym ? "表三 非対称異等級構成集成材（正の曲げ）" : "表一 対称異等級構成集成材") + kGlulamUrl +
                       (asym ? (s.fb > 23.5 ? "23頁" : "24頁") : me ? "22頁" : "21頁") + "）";
          }
      struct F { int layers; const char* grade; double mean, low, fc, ft, fb; };
      const F same[] = {
      // {grade, 平均値, 下限値 (GPa), Fc, Ft, Fb 積層方向} — 同一等級構成集成材: 4 枚以上・3 枚・2 枚 (表四)
      {4, "E190-F615", 19, 16, 50.3, 43.9, 61.5},
      {4, "E170-F540", 17, 14, 44.6, 38.9, 54},
      {4, "E150-F465", 15, 12.5, 39.2, 34.2, 46.5},
      {4, "E135-F405", 13.5, 11.5, 33.4, 29.2, 40.5},
      {4, "E120-F375", 12, 10, 30.1, 26.3, 37.5},
      {4, "E105-F345", 10.5, 9, 28.1, 24.5, 34.5},
      {4, "E95-F315", 9.5, 8, 26, 22.7, 31.5},
      {4, "E85-F300", 8.5, 7, 24.3, 21.2, 30},
      {4, "E75-F270", 7.5, 6.5, 22.3, 19.4, 27},
      {4, "E65-F255", 6.5, 5.5, 20.6, 18, 25.5},
      {4, "E55-F225", 5.5, 4.5, 18.6, 16.2, 22.5},
      {3, "E190-F555", 19, 16, 45.8, 40.3, 55.5},
      {3, "E170-F495", 17, 14, 40.5, 35.6, 49.5},
      {3, "E150-F435", 15, 12.5, 35.6, 31.4, 43.5},
      {3, "E135-F375", 13.5, 11.5, 30.4, 26.7, 37.5},
      {3, "E120-F330", 12, 10, 27.4, 24.1, 33},
      {3, "E105-F300", 10.5, 9, 25.5, 22.4, 30},
      {3, "E95-F285", 9.5, 8, 23.6, 20.8, 28.5},
      {3, "E85-F270", 8.5, 7, 22.1, 19.5, 27},
      {3, "E75-F255", 7.5, 6.5, 20.3, 17.8, 25.5},
      {3, "E65-F240", 6.5, 5.5, 18.8, 16.5, 24},
      {3, "E55-F225", 5.5, 4.5, 16.9, 14.9, 22.5},
      {2, "E190-F510", 19, 16, 45.8, 36.6, 51},
      {2, "E170-F450", 17, 14, 40.5, 32.4, 45},
      {2, "E150-F390", 15, 12.5, 35.6, 28.5, 39},
      {2, "E135-F345", 13.5, 11.5, 30.4, 24.3, 34.5},
      {2, "E120-F300", 12, 10, 27.4, 21.9, 30},
      {2, "E105-F285", 10.5, 9, 25.5, 20.4, 28.5},
      {2, "E95-F270", 9.5, 8, 23.6, 18.9, 27},
      {2, "E85-F255", 8.5, 7, 22.1, 17.7, 25.5},
      {2, "E75-F240", 7.5, 6.5, 20.3, 16.2, 24},
      {2, "E65-F225", 6.5, 5.5, 18.8, 15, 22.5},
      {2, "E55-F200", 5.5, 4.5, 16.9, 13.5, 20},
      };
      for (const F& s : same) {
        TimberStrengthRow r{std::string("glulam/same/") + s.grade, "集成材", std::string("同一等級構成集成材（ひき板 ") + (s.layers == 4 ? "4 枚以上" : s.layers == 3 ? "3 枚" : "2 枚") + "）",
                            s.grade, s.fb, 0.0, s.fc};
        // E55-F225 is a grade of 4 laminae or more and of 3 (with other values): the second one's id says its number
        for (const auto& have : out)
          if (have.id == r.id) r.id += "/" + std::to_string(s.layers);
        r.ft = s.ft;
        r.eMean = s.mean * 1000;
        r.eLow = s.low * 1000;
        r.sizeTable = 28;
        r.source = std::string(kGlulamNotice) + "表四 同一等級構成集成材" + kGlulamUrl + (s.layers == 2 || (s.layers == 3 && std::string(s.grade) == "E55-F225") ? "26頁" : "25頁") + "）";
        r.eSource = "集成材の日本農林規格（JAS 1152:2026）表27：曲げヤング係数 平均値 " + num(s.mean, 1) + "・下限値 " + num(s.low, 1) + " GPa（設計には下限値）";
        out.push_back(r);
      }
    }
    // Lane wood2: A種構造用単板積層材 (表六). Per 曲げヤング係数区分: E 平均値・下限値 (JAS 0701:2026 表8, GPa), the F of 特級・一級・二級, and their
    // {Fc, Ft, Fb}. A grade is named by its 平使い F (its own) and its 縦使い F (its own or a higher grade's): the Fb of 縦使い is that grade's.
    {
      struct L { int e; double mean, low; int f[3]; double v[3][3]; };
      const L lvl[] = {
      {180, 18, 15.5, {675, 580, 485}, {{46.8, 34.8, 58.2}, {45, 30, 49.8}, {42, 25.2, 42}}},
      {160, 16, 14, {600, 515, 430}, {{41.4, 31.2, 51.6}, {40.2, 27, 44.4}, {37.2, 22.2, 37.2}}},
      {140, 14, 12, {525, 450, 375}, {{36, 27, 45}, {34.8, 23.4, 39}, {32.4, 19.8, 32.4}}},
      {120, 12, 10.5, {450, 385, 320}, {{31.2, 23.4, 39}, {30, 19.8, 33}, {27.6, 16.8, 27.6}}},
      {110, 11, 9, {410, 350, 295}, {{28.2, 21.6, 35.4}, {27, 18, 30}, {25.8, 15.6, 25.8}}},
      {100, 10, 8.5, {375, 320, 270}, {{25.8, 19.8, 32.4}, {25.2, 16.8, 27.6}, {23.4, 14.4, 23.4}}},
      {90, 9, 7.5, {335, 290, 240}, {{23.4, 17.4, 28.8}, {22.8, 15, 25.2}, {21, 12.6, 21}}},
      {80, 8, 7, {300, 255, 215}, {{21, 15.6, 25.8}, {19.8, 13.2, 22.2}, {18.6, 11.4, 18.6}}},
      {70, 7, 6, {260, 225, 185}, {{18, 13.8, 22.8}, {17.4, 12, 19.8}, {16.2, 9.6, 16.2}}},
      {60, 6, 5, {225, 190, 160}, {{15.6, 12, 19.8}, {15, 10.2, 16.8}, {13.8, 8.4, 13.8}}},
      {50, 5, 4.2, {185, 160, 130}, {{12.7, 9.5, 15.9}, {12.3, 8.2, 13.7}, {11.1, 6.7, 11.1}}},
      };
      const char* level[3] = {"特級", "一級", "二級"};
      for (const L& l : lvl)
        for (int g = 0; g < 3; ++g)
          for (int k = 0; k <= g; ++k) {
            const std::string e = std::to_string(l.e) + "E", own = std::to_string(l.f[g]);
            const std::string grade = k == g ? e + "-" + own + "FHV" : e + "-" + own + "FH-" + std::to_string(l.f[k]) + "FV";
            TimberStrengthRow r{"lvl/a/" + grade, "単板積層材", std::string("A種構造用単板積層材 ") + level[g], grade, l.v[g][2], 0.0, l.v[g][0]};
            r.ft = l.v[g][1];
            r.fbOther = l.v[k][2];
            r.eMean = l.mean * 1000;
            r.eLow = l.low * 1000;
            r.source = kLvlSource;
            if (grade == "60E-160FH-190FV") r.source += "。官報の印刷は「60E－1600FH－190FV」（誤植と読んだ。数値の欄は明瞭）";
            r.eSource = "単板積層材の日本農林規格（JAS 0701:2026）表8：曲げヤング係数 平均値 " + num(l.mean, 1) + "・下限値 " + num(l.low, 1) + " GPa（設計には下限値）";
            out.push_back(r);
          }
    }
    // Lane structfig1: B種構造用単板積層材 (表七): {Fc, Ft, Fb} of 強軸 (the member along the grain of most of its veneers) and of 弱軸, two rows each: which
    // of the two a member is, only the person knows. No E: the JAS's table for B種 was not read.
    {
      struct L { int e; double strong[3], weak[3]; };
      const L lvl[] = {{140, {21.9, 18.3, 32.2}, {4.3, 2.9, 5.8}}, {120, {18.7, 15.6, 27.5}, {3.7, 2.5, 4.9}}, {110, {17.2, 14.4, 25.3}, {3.4, 2.3, 4.5}},
                       {100, {15.7, 13.2, 23.2}, {3.1, 2.1, 4.1}}, {90, {14.0, 11.7, 20.6}, {2.8, 1.8, 3.7}},  {80, {12.5, 10.5, 18.4}, {2.5, 1.6, 3.3}},
                       {70, {10.8, 9.0, 15.9}, {2.1, 1.4, 2.8}},   {60, {9.3, 7.8, 13.7}, {1.8, 1.2, 2.4}},    {50, {7.6, 6.3, 11.1}, {1.5, 1.0, 2.0}},
                       {40, {6.1, 5.1, 9.0}, {1.2, 0.8, 1.6}},     {30, {4.6, 3.9, 6.8}, {0.9, 0.6, 1.2}}};
      for (const L& l : lvl)
        for (const bool weak : {false, true}) {
          const double* v = weak ? l.weak : l.strong;
          const std::string e = std::to_string(l.e) + "E";
          TimberStrengthRow r{"lvl/b/" + e + (weak ? "/weak" : "/strong"), "単板積層材", "B種構造用単板積層材", e + (weak ? " 弱軸" : " 強軸"), v[2], 0.0, v[0]};
          r.ft = v[1];
          r.source = std::string(kGlulamNotice) + "表七 B種構造用単板積層材" + kFullTextUrl + "523-3頁" + kFullTextDay;
          out.push_back(r);
        }
    }
    // Lane timber2: with Ft (2026-12-24).
    out.push_back({"ungraded/matsu", "無等級材", "あかまつ、くろまつ及びべいまつ", "", 28.2, 2.4, 22.2});
    out.back().ft = 17.7;
    out.push_back({"ungraded/hinoki", "無等級材", "からまつ、ひば、ひのき、べいひ及びべいひば", "", 26.7, 2.1, 20.7});
    out.back().ft = 16.2;
    out.push_back({"ungraded/tsuga", "無等級材", "つが及びべいつが", "", 25.2, 2.1, 19.2});
    out.back().ft = 14.7;
    out.push_back({"ungraded/sugi", "無等級材", "もみ、えぞまつ、とどまつ、べにまつ、すぎ、べいすぎ及びスプルース", "", 22.2, 1.8, 17.7});
    out.back().ft = 13.5;
    out.push_back({"ungraded/kashi", "無等級材", "かし", "", 38.4, 4.2, 27.0});
    out.back().ft = 24.0;
    out.push_back({"ungraded/kuri", "無等級材", "くり、なら、ぶな、けやき", "", 29.4, 3.0, 21.0});
    out.back().ft = 18.0;
    return out;
  }();
  return rows;
}

// ---- Lane timber2 (docs/lanes/timber2.md): the rows of 告示1452号・1024号 not held before, each read twice (2026-12-24) ----
namespace {
constexpr const char* kReadDay = "、2026-12-24 に読んだ）";
constexpr const char* kFrameUrl =
    "（国土交通省 告示・通達データベースの本文 https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006531.pdf ";
constexpr const char* kFrameAmended =
    "令和8年国土交通省告示第336号（令和8年5月29日施行）の新旧対照表 https://www.mlit.go.jp/jutakukentiku/build/content/001984784.pdf ";
}  // namespace

std::string timberStrengthSource(const TimberStrengthRow& row) {
  if (!row.source.empty()) return row.source;
  const std::string item = row.kind == "目視等級区分" ? "第一号の表（1〜3頁）" : row.kind == "機械等級区分" ? "第二号の表（3〜4頁）" : row.kind == "無等級材" ? "第五号の表（8〜9頁）" : "";
  if (item.empty()) return {};
  return "平成12年建設省告示第1452号 " + item + kFrameUrl + "Fc・Fb・Fs は 2026-12-04・12-08、Ft は 2026-12-24 に読んだ）";
}

const std::vector<TimberStrengthRow>& frameTimberRows() {
  static const std::vector<TimberStrengthRow> rows = [] {
    std::vector<TimberStrengthRow> out;
    const char* gradeId[8] = {"ko_select", "ko1", "ko2", "ko3", "otsu_construction", "otsu_standard", "otsu_utility", "stud_joint"};
    const char* gradeName[8] = {"甲種 特級", "甲種 一級", "甲種 二級", "甲種 三級", "乙種 コンストラクション", "乙種 スタンダード", "乙種 ユーティリティ", "たて枠用たて継ぎ材"};
    // {Fc, Ft, Fb} in that order of grades. amended: a row 令和8年告示第336号 added.
    struct Group { const char* id; const char* name; double fs; const char* page; bool amended; double v[8][3]; };
    const Group groups[] = {
        {"dfir_l", "DFir-L", 2.4, "4頁", false, {{25.8, 24.0, 36.0}, {22.2, 16.2, 24.6}, {19.2, 15.0, 21.6}, {11.4, 8.4, 12.6}, {21.6, 11.4, 16.2}, {17.4, 6.6, 9.6}, {11.4, 3.0, 4.2}, {17.4, 6.6, 9.6}}},
        {"hem_tam", "Hem-Tam", 2.1, "4〜5頁", false, {{18.0, 13.8, 29.4}, {15.0, 8.4, 18.0}, {12.6, 6.6, 13.8}, {7.2, 3.6, 8.4}, {14.4, 4.8, 10.2}, {11.4, 3.0, 5.4}, {7.2, 1.2, 3.0}, {11.4, 3.0, 5.4}}},
        {"hem_fir", "Hem-Fir", 2.1, "5頁", false, {{24.0, 22.2, 34.2}, {20.4, 15.0, 23.4}, {18.6, 12.6, 20.4}, {10.8, 7.2, 12.0}, {19.8, 9.6, 15.6}, {16.8, 5.4, 9.0}, {10.8, 2.4, 4.2}, {16.8, 5.4, 9.0}}},
        {"spf", "S-P-F又はSpruce-Pine-Fir", 1.8, "5頁", false, {{20.4, 16.8, 30.0}, {18.0, 12.0, 22.2}, {17.4, 11.4, 21.6}, {10.2, 6.6, 12.6}, {18.6, 8.4, 16.2}, {15.6, 4.8, 9.0}, {10.2, 2.4, 4.2}, {15.6, 4.8, 9.0}}},
        {"w_cedar", "W Cedar", 1.8, "5〜6頁", false, {{15.0, 14.4, 23.4}, {12.6, 10.2, 16.8}, {10.2, 10.2, 16.2}, {6.0, 6.0, 9.6}, {11.4, 7.2, 12.0}, {9.0, 4.2, 6.6}, {6.0, 1.8, 3.6}, {9.0, 4.2, 6.6}}},
        {"syp", "SYP", 2.4, "6頁", false, {{24.1, 26.2, 39.0}, {20.7, 16.1, 24.4}, {18.7, 11.9, 18.5}, {10.7, 6.8, 10.6}, {19.9, 8.9, 13.9}, {16.5, 5.0, 7.8}, {10.7, 2.3, 3.7}, {16.5, 5.0, 7.8}}},
        {"js1", "JSⅠ", 2.1, "6頁", false, {{24.9, 20.6, 33.6}, {21.1, 14.1, 23.7}, {18.2, 12.5, 22.2}, {10.6, 7.3, 12.9}, {19.8, 9.5, 16.9}, {16.0, 5.3, 9.3}, {10.6, 2.5, 4.4}, {16.0, 5.3, 9.3}}},
        {"js2", "JSⅡ", 1.8, "6頁", false, {{15.7, 16.0, 28.4}, {15.7, 12.2, 20.4}, {15.7, 12.2, 19.5}, {9.1, 7.1, 11.3}, {15.7, 9.3, 14.8}, {13.8, 5.1, 8.2}, {9.1, 2.4, 3.9}, {13.8, 5.1, 8.2}}},
        {"js3", "JSⅢ", 2.1, "6〜7頁", false, {{20.9, 16.9, 22.5}, {18.3, 11.3, 16.1}, {17.0, 9.7, 15.5}, {9.8, 5.7, 9.0}, {17.9, 7.4, 11.8}, {14.9, 4.1, 6.5}, {9.8, 1.9, 3.1}, {14.9, 4.1, 6.5}}},
        {"js_a", "JS A", 2.4, "3〜4頁", true, {{23.8, 11.6, 22.2}, {20.8, 7.5, 16.0}, {19.2, 6.2, 15.4}, {11.1, 3.6, 8.9}, {20.3, 4.6, 11.6}, {17.0, 2.6, 6.5}, {11.1, 1.2, 3.1}, {17.0, 2.6, 6.5}}},
        {"js_t", "JS T", 1.8, "4頁", true, {{18.2, 18.0, 24.0}, {16.7, 13.1, 17.6}, {16.6, 12.9, 17.3}, {9.6, 7.5, 10.0}, {17.0, 9.7, 13.1}, {14.7, 5.4, 7.3}, {9.6, 2.6, 3.5}, {14.7, 5.4, 7.3}}},
    };
    for (const Group& g : groups)
      for (int i = 0; i < 8; ++i) {
        TimberStrengthRow r{std::string("frame/") + g.id + "/" + gradeId[i], "枠組壁工法構造用製材・たて継ぎ材", g.name, gradeName[i], g.v[i][2], g.fs, g.v[i][0]};
        r.ft = g.v[i][1];
        r.source = "平成12年建設省告示第1452号 第三号 表一" + (g.amended ? std::string("（") + kFrameAmended : std::string(kFrameUrl)) + g.page + kReadDay;
        out.push_back(r);
      }
    // 第四号, by Fb等級 since 令和8年告示第336号 (before: 35 MSR grades with the same values by their Fb).
    struct Msr { int fb; double fc, ft, value; };
    const Msr msr[] = {{900, 9.6, 5.4, 13.2},   {1200, 12.6, 9.0, 17.4},  {1350, 13.8, 11.4, 19.8}, {1450, 15.0, 12.0, 21.0}, {1500, 15.6, 13.2, 22.2}, {1650, 16.8, 15.0, 24.0},
                       {1800, 18.6, 17.4, 26.4}, {1950, 19.8, 20.4, 28.8}, {2100, 21.6, 23.4, 30.6}, {2250, 22.8, 25.8, 33.0}, {2400, 24.6, 28.2, 34.8}, {2550, 26.4, 30.0, 37.2},
                       {2700, 27.6, 31.2, 39.6}, {2850, 29.4, 33.6, 41.4}, {3000, 30.6, 34.8, 43.8}, {3150, 32.4, 36.6, 45.6}, {3300, 35.4, 38.4, 48.0}};
    for (const Msr& m : msr) {
      const std::string grade = std::to_string(m.fb) + "Fb";
      TimberStrengthRow r{"frame/msr/" + grade, "MSR枠組材・MSRたて継ぎ材", "（Fs は樹種群に応じ第三号の基準強度）", grade, m.value, 0.0, m.fc};
      r.ft = m.ft;
      r.source = std::string("平成12年建設省告示第1452号 第四号の表（") + kFrameAmended + "5頁" + kReadDay;
      out.push_back(r);
    }
    return out;
  }();
  return rows;
}

const std::vector<FrameSizeFactor>& frameSizeFactors() {
  static const std::string source = std::string("平成12年建設省告示第1452号 第三号 表二") + kFrameUrl + "7頁" + kReadDay;
  static const std::vector<FrameSizeFactor> list = {
      // 405 was added by 令和2年国土交通省告示第821号 第四条.
      {"106・205・206・306・405・406", 0.96, 0.84, 0.84, 1.0,
       "平成12年建設省告示第1452号 第三号 表二（令和2年国土交通省告示第821号 第四条、官報 令和2年8月28日 号外第178号 176頁 "
       "https://www.mlit.go.jp/jutakukentiku/build/content/001381081.pdf 、2026-12-24 に読んだ）"},
      {"208・408", 0.93, 0.75, 0.75, 1.0, source},
      {"210", 0.91, 0.68, 0.68, 1.0, source},
      {"212", 0.89, 0.63, 0.63, 1.0, source},
  };
  return list;
}

const std::vector<TimberStrengthRow>& decorativeColumnRows() {
  static const std::vector<TimberStrengthRow> rows = [] {
    std::vector<TimberStrengthRow> out;
    struct D { const char* id; const char* species; double fc, ft, fb; };
    const D list[] = {
        {"apitong", "アピトン", 36.6, 32.4, 45.6},
        {"kaba", "いたやかえで、かば、ぶな、みずなら、けやき、ダフリカからまつ、サザンパイン、べいまつ及びウエスタンラーチ", 31.8, 28.2, 40.2},
        {"hinoki", "ひのき、ひば、からまつ、あかまつ、くろまつ及びべいひ", 29.4, 25.8, 37.2},
        {"tsuga", "つが、たも、しおじ、にれ、アラスカイエローシダー、ラジアタパイン及びべいつが", 27.6, 24.0, 34.2},
        {"spruce", "もみ、とどまつ、えぞまつ、べいもみ、スプルース、ロッジポールパイン、べにまつ、ポンデローサパイン、おうしゅうあかまつ、ジャックパイン及びラワン", 25.2, 22.2, 31.2},
        {"sugi", "すぎ、べいすぎ及びホワイトサイプレスパイン", 24.0, 21.0, 29.4},
    };
    for (const D& d : list) {
      TimberStrengthRow r{std::string("glulam/column/") + d.id, "化粧ばり構造用集成柱", d.species, "", d.fb, 0.0, d.fc};
      r.ft = d.ft;
      r.source = std::string(kGlulamNotice) + "表五 化粧ばり構造用集成柱" + kGlulamUrl + "12頁" + kReadDay;
      if (r.species.find("ウエスタンラーチ") != std::string::npos) r.source += std::string("。ウエスタンラーチは後の改正で足された") + kFullTextUrl + "523頁" + kFullTextDay;
      out.push_back(r);
    }
    return out;
  }();
  return rows;
}

const std::vector<BearingStrengthRow>& bearingStrengthRows() {
  static const std::vector<BearingStrengthRow> rows = [] {
    std::vector<BearingStrengthRow> out;
    const std::string glulam = std::string("平成13年国土交通省告示第1024号 第三 第二号ロの表（今の表一）") + kGlulamUrl + "13〜14頁" + kReadDay;
    const std::string frame = std::string("平成13年国土交通省告示第1024号 第三 第一号ロ 表二（") + kFrameAmended + "7頁" + kReadDay;
    const std::string sawn = std::string("平成13年国土交通省告示第1024号 第三 第一号イ 表一") + kFullTextUrlFirst + "520頁" + kFullTextDay;
    const std::string group = std::string("平成13年国土交通省告示第1024号 第三 第一号ロ 表二") + kFullTextUrlFirst + "521頁" + kFullTextDay;
    const std::string lvl = std::string("平成13年国土交通省告示第1024号 第三 第二号ロ 表二") + kFullTextUrl + "523-4頁" + kFullTextDay;
    const char* kind = "製材・無等級材";
    out.push_back({"bearing/sawn/matsu", kind, "あかまつ、くろまつ及びべいまつ", 9.0, sawn});
    out.push_back({"bearing/sawn/hinoki", kind, "からまつ、ひば、ひのき、べいひ及びべいひば", 7.8, sawn});
    out.push_back({"bearing/sawn/sugi", kind, "つが、べいつが、もみ、えぞまつ、とどまつ、べにまつ、すぎ、べいすぎ及びスプルース", 6.0, sawn});
    out.push_back({"bearing/sawn/kashi", kind, "かし", 12.0, sawn});
    out.push_back({"bearing/sawn/kuri", kind, "くり、なら、ぶな及びけやき", 10.8, sawn});
    kind = "集成材等";
    out.push_back({"bearing/glulam/kaba", kind, "いたやかえで、かば、ぶな、みずなら、けやき、アピトン、たも、しおじ及びにれ", 10.8, glulam});
    out.push_back({"bearing/glulam/matsu", kind, "あかまつ、くろまつ、ダフリカからまつ、サザンパイン、べいまつ、ホワイトサイプレスパイン、ラワン及びウエスタンラーチ", 9.0,
                   glulam + "。ウエスタンラーチは後の改正で足された" + kFullTextUrl + "523-4頁" + kFullTextDay});
    out.push_back({"bearing/glulam/hinoki", kind, "ひのき、ひば、からまつ及びべいひ", 7.8, glulam});
    out.push_back({"bearing/glulam/sugi", kind,
                   "つが、アラスカイエローシダー、べにまつ、ラジアタパイン、べいつが、もみ、とどまつ、えぞまつ、べいもみ、スプルース、ロッジポールパイン、"
                   "ポンデローサパイン、おうしゅうあかまつ、すぎ、べいすぎ及びジャックパイン", 6.0, glulam});
    kind = "枠組壁工法構造用製材・たて継ぎ材";
    const std::pair<const char*, std::pair<const char*, double>> groups[] = {
        {"dfir_l", {"DFir-L", 9.0}}, {"hem_tam", {"Hem-Tam", 7.8}}, {"hem_fir", {"Hem-Fir", 6.0}}, {"spf", {"S-P-F又はSpruce-Pine-Fir", 6.0}},
        {"w_cedar", {"W Cedar", 6.0}}, {"syp", {"SYP", 9.0}}, {"js1", {"JSⅠ", 7.8}}, {"js2", {"JSⅡ", 6.0}}};
    for (const auto& [id, g] : groups) out.push_back({std::string("bearing/frame/") + id, kind, g.first, g.second, group});
    out.push_back({"bearing/frame/js3", kind, "JSⅢ", 7.8, frame});
    out.push_back({"bearing/frame/js_a", kind, "JS A", 9.0, frame});
    out.push_back({"bearing/frame/js_t", kind, "JS T", 6.0, frame});
    kind = "A種構造用単板積層材（めりこみ性能の表示の区分）";
    for (const auto& [mark, fcv] : {std::pair<const char*, double>{"180B", 18.0}, {"160B", 16.0}, {"135B", 13.5}, {"90B", 9.0}})
      out.push_back({std::string("bearing/lvl/") + mark, kind, mark, fcv, lvl});
    return out;
  }();
  return rows;
}

const std::vector<BearingAllowable>& bearingAllowables() {
  static const std::string source =
      std::string("平成13年国土交通省告示第1024号 第一 第一号イ(3)（木材）・第二号ロ(3)（集成材等）の表") + kGlulamUrl + "15〜18頁" + kReadDay;
  static const std::vector<BearingAllowable> list = {
      {"sill", "土台その他これに類する横架材（当該部材のめりこみによって他の部材の応力に変化が生じない場合に限る。）", 1.5, 1.5, 2.0, 2.0, source},
      {"other", "（一）項に掲げる部分以外の部分", 1.43, 1.1, 1.6, 2.0, source},
  };
  return list;
}

const std::vector<UnreadTimberRows>& unreadTimberRows() {
  static const std::vector<UnreadTimberRows> list = {
  };
  return list;
}

const TimberStrengthRow* timberStrengthRow(const std::string& id) {
  for (const auto& r : timberStrengthRows())
    if (r.id == id) return &r;
  return nullptr;
}

std::string timberStrengthBasis() {
  return "木材の基準強度：平成12年建設省告示第1452号 第一号（目視等級区分）・第二号（機械等級区分）・第五号（無等級材）"
         "（国土交通省 告示・通達データベースの本文、平成27年8月4日改正までの版、2026-12-04 に確認。令和8年告示第336号の改正は枠組壁工法の号だけ）。"
         "許容応力度：建築基準法施行令 第89条（長期 1.1F/3）。たわみ：平成12年建設省告示第1459号（木造のはり D/l＞1/12 は検証不要、"
         "それ以外はたわみ×変形増大係数 2 ÷ 有効長さ ≦ 1/250）。荷重：令第84条・第85条。"
         "集成材・A種構造用単板積層材：平成13年国土交通省告示第1024号 第三 第二号イ（平成20年の新旧対照条文・令和2年8月28日官報、2026-12-22 に確認）の Fc・Ft・Fb。"
         "B種構造用単板積層材は同じ号の表七。"
         "集成材の Fb には 集成材の日本農林規格（JAS 1152:2026）表19・表28 の寸法調整係数を乗じ、Fs はラミナの樹種で決まります（同告示）。"
         "単板積層材の Fs は、材に表示された水平せん断区分で決まります（表九・表十）。"
         "集成材等の許容応力度（長期 1.1F/3、短期 2F/3、積雪時は長期 × 1.3・短期 × 0.8）は、同告示 第一 第二号イの表。"
         "同告示の表七・表九・表十と第一の表は、（一財）建築行政情報センターが載せた全文の写し https://www.icba.or.jp/kenchikuhorei/2018tsuiho/505_523_9.1.pdf "
         "（平成28年の改正まで。国のサイトの写しではなく、官報とは突き合わせていません）で 2026-12-30 に読みました";
}

const std::vector<std::string>& beamTimberRoles() {
  static const std::vector<std::string> roles = {"default", "rim_beam", "floor_beam", "eave_beam", "roof_beam", "beam", "girder"};
  return roles;
}
std::string sagDenominatorText(double ratio) {
  if (!(ratio > 0)) return "∞";
  std::string text = num(1 / ratio, 0);
  if (ratio > 1.0 / 250 + 1e-12)
    for (int decimals = 1; decimals <= 3 && std::stod(text) >= 250.0; ++decimals) text = num(1 / ratio, decimals);
  return text;
}

// Lane uifix2 (docs/lanes/uifix2.md): every role its own words, as the properties panel names them (beam 梁, girder
// 大梁; both from the member tool or create_member, not the frame). Before, beam and girder were both 「梁」 and the
// 梁の材 tab showed two rows of the same name.
std::string beamRoleName(const std::string& role) {
  return role == "default" ? "ほかの梁（まとめて）" : role == "rim_beam" ? "胴差" : role == "floor_beam" ? "床梁" : role == "eave_beam" ? "桁"
       : role == "roof_beam" ? "小屋梁" : role == "girder" ? "大梁" : role == "beam" ? "梁（胴差・床梁などに分けていない梁）" : role;
}

std::vector<std::pair<std::string, BeamTimberChoice>> beamTimberOf(const Document& document) {
  std::vector<std::pair<std::string, BeamTimberChoice>> out;
  const json all = json::parse(document.settings().beamTimber, nullptr, false);
  if (!all.is_object()) return out;
  const json roles = all.value("roles", json::object());  // a named value: items() of a temporary dangles
  for (const auto& [role, j] : roles.items()) {
    if (!j.is_object()) continue;
    BeamTimberChoice c;
    c.row = j.value("row", std::string());
    if (j.contains("fb") && j.at("fb").is_number()) c.fb = j.at("fb").get<double>();
    if (j.contains("fs") && j.at("fs").is_number()) c.fs = j.at("fs").get<double>();
    c.source = j.value("source", std::string());
    if (j.contains("e") && j.at("e").is_number()) c.e = j.at("e").get<double>();
    c.eSource = j.value("e_source", std::string());
    c.lamina = j.value("lamina", std::string());  // lane wood2
    c.edgeJointUnrated = j.value("edge_joint_unrated", false);
    c.shearClass = j.value("shear_class", std::string());  // lane structfig1
    c.bearingClass = j.value("bearing_class", std::string());
    out.emplace_back(role, c);
  }
  return out;
}

Result<std::string> beamTimberText(const std::vector<std::pair<std::string, BeamTimberChoice>>& choices) {
  using R = Result<std::string>;
  json roles = json::object();
  const auto oneLine = [](const std::string& s) { return s.size() <= 300 && s.find('\n') == std::string::npos; };
  for (const auto& [role, c] : choices) {
    const auto& known = beamTimberRoles();
    if (std::find(known.begin(), known.end(), role) == known.end())
      return R::failure("梁の役が分かりません: " + role + "（default・rim_beam 胴差・floor_beam 床梁・eave_beam 桁・roof_beam 小屋梁・beam・girder）");
    const std::string label = beamRoleName(role);
    if (roles.contains(role)) return R::failure(label + "：同じ役が2回あります");
    json j = json::object();
    if (!c.row.empty()) {
      if (!timberStrengthRow(c.row))
        return R::failure(label + "：告示第1452号の行 " + c.row + " がありません（beam_timber の table に、選べる行があります。例：machine/sugi/E70、ungraded/matsu）");
      const auto* picked = timberStrengthRow(c.row);
      const bool glulam = picked->kind == "集成材";
      if (!c.lamina.empty()) {  // lane wood2: the laminae's species, for the Fs of 告示1024号
        if (!glulam || picked->fb <= 0)
          return R::failure(label + "：ラミナの樹種（lamina）は、基準強度の入った集成材の行に入れます（せん断の基準強度が樹種で決まるのは集成材だけです）");
        const auto& list = laminaSpecies();
        if (std::none_of(list.begin(), list.end(), [&](const LaminaSpecies& l) { return l.id == c.lamina; }))
          return R::failure(label + "：ラミナの樹種 " + c.lamina + " がありません（beam_timber の laminae にある id：kaba・tamo・hinoki・tsuga・spruce・sugi）");
        if (c.fb >= 0 || c.fs >= 0) return R::failure(label + "：ラミナの樹種か、基準強度の値と出典か、どちらか一方を入れます");
        j["lamina"] = c.lamina;
        if (c.edgeJointUnrated) j["edge_joint_unrated"] = true;
      } else if (c.edgeJointUnrated)
        return R::failure(label + "：幅はぎ未評価ラミナ（edge_joint_unrated）は、ラミナの樹種と一緒に入れます");
      if (!c.shearClass.empty()) {  // lane structfig1
        if (!lvlShearStrength(*picked, c.shearClass))
          return R::failure(label + "：水平せん断区分 " + c.shearClass + " は、この行にありません（単板積層材の行だけ。A種：65V-55H・60V-51H・55V-47H・50V-43H・45V-38H・40V-34H・35V-30H、"
                                    "B種：65V-43H・60V-40H・55V-36H・50V-33H・45V-30H・40V-26H・35V-23H・30V-20H・25V-16H）");
        if (c.fb >= 0 || c.fs >= 0) return R::failure(label + "：水平せん断区分か、基準強度の値と出典か、どちらか一方を入れます");
        j["shear_class"] = c.shearClass;
      }
      if (!c.bearingClass.empty()) {
        if (!bearingStrengthFcv(*picked, {}, c.bearingClass)) return R::failure(label + "：めりこみ性能の表示 " + c.bearingClass + " は、A種構造用単板積層材の行に、180B・160B・135B・90B のどれかで入れます");
        j["bearing_class"] = c.bearingClass;
      }
      if (picked->fb > 0 && picked->fs <= 0) {  // lane wood2: Fb of the notice; Fs by the lamina above, or the person's
        if (c.fb < 0 && c.fs >= 0) {
          if (!std::isfinite(c.fs) || c.fs <= 0 || c.fs > 50) return R::failure(label + "：せん断 Fs は 0 より大きく 50 以下の N/mm² です");
          if (c.source.empty()) return R::failure(label + "：せん断の基準強度の出典（材の証明書・告示の表など）が要ります");
          if (!oneLine(c.source)) return R::failure(label + "：出典は1行、100 字までです");
          j["fs"] = c.fs;
          j["source"] = c.source;
        } else if (c.fb >= 0) {  // both the person's own: they win (a plan of lane wood1)
          if (!std::isfinite(c.fb) || !std::isfinite(c.fs) || c.fb <= 0 || c.fs <= 0 || c.fb > 200 || c.fs > 50)
            return R::failure(label + "：自分の基準強度を使う時は、曲げ Fb と せん断 Fs（N/mm²）を両方入れます");
          if (c.source.empty()) return R::failure(label + "：基準強度の出典（材の認定書など）が要ります");
          if (!oneLine(c.source)) return R::failure(label + "：出典は1行、100 字までです");
          j["fb"] = c.fb;
          j["fs"] = c.fs;
          j["source"] = c.source;
        }
      } else if (picked->fb > 0) {
        if (c.fb >= 0 || c.fs >= 0) return R::failure(label + "：告示の行か、基準強度の値と出典か、どちらか一方を入れます");
      } else if (c.fb >= 0 || c.fs >= 0 || !c.source.empty()) {  // lane wood1: a grade with E only (集成材): its strength is the person's
        if (!std::isfinite(c.fb) || !std::isfinite(c.fs) || c.fb <= 0 || c.fs <= 0 || c.fb > 200 || c.fs > 50)
          return R::failure(label + "：" + picked->species + " " + picked->grade + " は基準強度が入っていない行です。曲げ Fb と せん断 Fs（N/mm²）を両方入れます");
        if (c.source.empty()) return R::failure(label + "：基準強度の出典（告示第1024号の表・材の認定書など）が要ります");
        if (!oneLine(c.source)) return R::failure(label + "：出典は1行、100 字までです");
        j["fb"] = c.fb;
        j["fs"] = c.fs;
        j["source"] = c.source;
      }
      j["row"] = c.row;
    } else {
      if (!c.shearClass.empty() || !c.bearingClass.empty()) return R::failure(label + "：水平せん断区分とめりこみ性能の表示は、単板積層材の行と一緒に入れます");
      if (!std::isfinite(c.fb) || !std::isfinite(c.fs) || c.fb <= 0 || c.fs <= 0 || c.fb > 200 || c.fs > 50)
        return R::failure(label + "：告示の行を選ぶか、曲げ Fb と せん断 Fs の基準強度（N/mm²。Fb は 200 以下、Fs は 50 以下）を両方入れます");
      if (c.source.empty()) return R::failure(label + "：基準強度の出典（告示の番号・材の規格の名前など）が要ります");
      if (!oneLine(c.source)) return R::failure(label + "：出典は1行、100 字までです");
      j["fb"] = c.fb;
      j["fs"] = c.fs;
      j["source"] = c.source;
    }
    if (c.e >= 0 || !c.eSource.empty()) {
      if (!std::isfinite(c.e) || c.e < 1000 || c.e > 30000)
        return R::failure(label + "：ヤング係数は N/mm² で、1,000 以上 30,000 以下で入れます（例：7,000）");
      if (c.eSource.empty()) return R::failure(label + "：ヤング係数の出典（材の規格・設計の規準の名前など）が要ります。令・告示第1452号には値がありません");
      if (!oneLine(c.eSource)) return R::failure(label + "：出典は1行、100 字までです");
      j["e"] = c.e;
      j["e_source"] = c.eSource;
    }
    roles[role] = j;
  }
  return roles.empty() ? std::string("{}") : json{{"roles", roles}}.dump();
}

namespace {
struct Timber {
  bool known = false;
  double fb = 0, fs = 0, e = -1;
  double upward = 1;  // lane struct1: 負の曲げ's Fb over fb (非対称異等級構成集成材; else 1)
  std::string text, eText, role;  // role: the choice that gave it
  std::string why;                // lane wood1: what is missing when a chosen row does not give the strength
  int sizeTable = 0;              // lane wood2: fb x glulamSizeFactor(sizeTable, the beam's depth)
  double factor(double depth) const { return glulamSizeFactor(sizeTable, depth); }
  double fbAt(double depth) const { return fb * factor(depth); }
  std::string factorText(double depth) const {
    return sizeTable ? "（Fb は せい " + num(depth, 0) + " mm の寸法調整係数 " + num(factor(depth), 2) + " を乗じた：JAS 1152 表" + std::to_string(sizeTable) + "）" : std::string();
  }
};
Timber timberFor(const std::vector<std::pair<std::string, BeamTimberChoice>>& given, const std::string& role) {
  Timber out;
  for (const std::string& key : {role, std::string("default")})
    for (const auto& [k, c] : given) {
      if (k != key || out.known) continue;
      out.role = key;
      const auto* row = c.row.empty() ? nullptr : timberStrengthRow(c.row);
      if (row && row->fb > 0 && row->fs <= 0 && c.fb <= 0) {  // lane wood2: 集成材・LVL (告示1024号)
        out.fb = row->fb, out.upward = lowerFb(*row) / row->fb;
        out.sizeTable = row->sizeTable;
        std::string shear;
        if (c.fs > 0) {
          out.fs = c.fs;
          shear = "Fs " + num(c.fs, 1) + "（出典：" + c.source + "）";
        } else if (const auto lvl = lvlShearStrength(*row, c.shearClass)) {  // lane structfig1
          out.fs = *lvl;
          shear = "Fs " + num(out.fs, 1) + "（" + lvlShearText(c.shearClass) + "）";
        } else
          for (const auto& l : laminaSpecies())
            if (l.id == c.lamina) {
              out.fs = l.fs * (c.edgeJointUnrated ? 0.6 : 1.0);
              shear = "Fs " + num(out.fs, 2) + "（ラミナ：" + l.species + (c.edgeJointUnrated ? "。幅はぎ未評価ラミナを含むので × 0.6" : "") + "）";
            }
        out.known = out.fs > 0;
        const std::string name = row->species + " " + row->grade;
        if (out.known)
          out.text = "告示第1024号 " + name + "（Fb " + num(row->fb, 1) + (row->kind == "単板積層材" && row->fbOther > row->fb ? "＝平使い。縦使いは " + num(row->fbOther, 1) : std::string()) +
                     "・" + shear + " N/mm²）";
        else
          out.why = row->kind == "集成材"
                        ? "梁の材：" + name + " のせん断の基準強度は、ラミナの樹種で決まります（告示第1024号 第三）。梁の材の欄で、ラミナの樹種を選びます"
                        : "梁の材：" + name + " のせん断の基準強度は、材に表示された水平せん断区分で決まります（告示第1024号 第三 表九・表十）。梁の材の欄で、水平せん断区分を選びます";
      } else if (row && row->fb > 0 && row->fs > 0) {
        out.known = true;
        out.fb = row->fb;
        out.fs = row->fs;
        out.text = "告示第1452号 " + row->kind + " " + row->species + (row->grade.empty() ? "" : " " + row->grade) + "（Fb " + num(row->fb, 1) + "・Fs " +
                   num(row->fs, 1) + " N/mm²）";
      } else if (c.fb > 0 && c.fs > 0) {
        out.known = true;
        out.fb = c.fb;
        out.fs = c.fs;
        out.text = "入力の値 Fb " + num(c.fb, 1) + "・Fs " + num(c.fs, 1) + " N/mm²（出典：" + c.source + "）";
      }
      if (row && !out.known && out.why.empty())
        out.why = "梁の材：" + row->kind + " " + row->species + " " + row->grade +
                  " の基準強度は、ひき板の積層数（4 枚以上・3 枚・2 枚）で決まります（告示第1024号 第三 表四）。F まで決まった等級（例：E120-F330）を選ぶか、Fb・Fs の値と出典を入れます";
      if (c.e > 0 && (out.known || row)) {
        out.e = c.e;
        out.eText = "ヤング係数 " + num(c.e, 0) + " N/mm²（出典：" + c.eSource + "）";
      } else if (row && row->eLow > 0 && row->verified) {
        out.e = row->eLow;
        out.eText = "ヤング係数 " + num(row->eLow, 0) + " N/mm²（" + row->eSource + "）";
      }
    }
  return out;
}
}  // namespace

std::string beamTimberReport(const Document& document) {
  const auto given = beamTimberOf(document);
  std::set<std::string> inModel;
  for (const auto& o : document.objects())
    if (const std::string kind = attr(o, document, "kind"); beamRole(kind)) inModel.insert(kind);
  json roles = json::array();
  for (const auto& role : beamTimberRoles()) {
    json choice = nullptr;
    for (const auto& [k, c] : given)
      if (k == role) {
        choice = !c.row.empty() ? json{{"row", c.row}} : json{{"fb", c.fb}, {"fs", c.fs}, {"source", c.source}};
        if (!c.row.empty() && c.fb > 0) choice.update(json{{"fb", c.fb}, {"fs", c.fs}, {"source", c.source}});
        else if (!c.row.empty() && c.fs > 0) choice.update(json{{"fs", c.fs}, {"source", c.source}});  // lane wood2
        if (!c.lamina.empty()) choice["lamina"] = c.lamina;
        if (c.edgeJointUnrated) choice["edge_joint_unrated"] = true;
        if (!c.shearClass.empty()) choice["shear_class"] = c.shearClass;  // lane structfig1
        if (!c.bearingClass.empty()) choice["bearing_class"] = c.bearingClass;
        if (c.e > 0) {
          choice["e"] = c.e;
          choice["e_source"] = c.eSource;
        }
      }
    const Timber t = timberFor(given, role);
    roles.push_back({{"role", role},
                     {"label", beamRoleName(role)},
                     {"in_model", role == "default" ? !inModel.empty() : inModel.count(role) > 0},
                     {"choice", choice},
                     {"from", !t.known ? "none" : t.role == role ? "given" : "default"},
                     {"fb", t.known ? json(t.fb) : json(nullptr)},
                     {"fs", t.known ? json(t.fs) : json(nullptr)},
                     {"e", t.e > 0 ? json(t.e) : json(nullptr)},
                     {"text", t.known ? t.text + (t.e > 0 ? "、" + t.eText : "、ヤング係数は未入力（たわみは出しません）")
                                      : !t.why.empty() ? t.why + (t.e > 0 ? "（" + t.eText + "）" : std::string())
                                                       : "未入力（告示第1452号の行か、基準強度の値と出典を入れます）"}});
  }
  json table = json::array();
  for (const auto& r : timberStrengthRows())
    table.push_back({{"id", r.id}, {"kind", r.kind}, {"species", r.species}, {"grade", r.grade},
                     {"fb", r.fb > 0 ? json(r.fb) : json(nullptr)}, {"fs", r.fs > 0 ? json(r.fs) : json(nullptr)}, {"strength_read", r.fb > 0},
                     {"fc", r.fc > 0 ? json(r.fc) : json(nullptr)}, {"ft", r.ft > 0 ? json(r.ft) : json(nullptr)},
                     {"e_low", r.eLow > 0 ? json(r.eLow) : json(nullptr)}, {"e_mean", r.eMean > 0 ? json(r.eMean) : json(nullptr)},
                     {"e_source", r.eLow > 0 ? json(r.eSource) : json(nullptr)}, {"verified", r.verified}});
  for (std::size_t k = 0; k < table.size(); ++k) {  // lane wood2: what only 集成材・LVL have
    const auto& r = timberStrengthRows()[k];
    table[k]["source"] = timberStrengthSource(r);  // lane timber2: 告示1452号's rows too
    if (r.source.empty()) continue;
    if (r.fbNegative > 0) table[k]["fb_negative"] = r.fbNegative;
    if (r.fbOther > 0) table[k][r.kind == "単板積層材" ? "fb_edge" : "fb_width"] = r.fbOther;
    if (r.sizeTable) table[k]["size_factor_table"] = r.sizeTable;
  }
  json laminae = json::array();
  for (const auto& l : laminaSpecies()) laminae.push_back({{"id", l.id}, {"species", l.species}, {"fs", l.fs}, {"fs_width", l.fsWidth}});
  json shears = json::array();  // lane structfig1
  for (const auto& c : lvlShearClasses())
    shears.push_back({{"id", c.id}, {"rows", c.kind == 'A' ? "lvl/a/" : "lvl/b/"}, {"fs", c.fs}, {"fs_flat", c.fsFlat}, {"source", std::string(kGlulamNotice) + (c.kind == 'A' ? "表九" : "表十") + kFullTextUrl + (c.kind == 'A' ? "523-3頁" : "523-4頁") + kFullTextDay}});
  // Lane timber2: the rows no check uses yet (none can be chosen for a role), and what could not be read.
  const auto plain = [](const std::vector<TimberStrengthRow>& rows) {
    json out = json::array();
    for (const auto& r : rows)
      out.push_back({{"id", r.id}, {"kind", r.kind}, {"species", r.species}, {"grade", r.grade}, {"fc", r.fc}, {"ft", r.ft}, {"fb", r.fb},
                     {"fs", r.fs > 0 ? json(r.fs) : json(nullptr)}, {"source", r.source}});
    return out;
  };
  json sizes = json::array(), bearing = json::array(), allowable = json::array(), unread = json::array();
  for (const auto& f : frameSizeFactors())
    sizes.push_back({{"sizes", f.sizes}, {"fc", f.fc}, {"ft", f.ft}, {"fb", f.fb}, {"fs", f.fs}, {"source", f.source}});
  for (const auto& r : bearingStrengthRows())
    bearing.push_back({{"id", r.id}, {"kind", r.kind}, {"species", r.species}, {"fcv", r.fcv}, {"source", r.source}});
  for (const auto& r : bearingAllowables())
    allowable.push_back({{"id", r.id}, {"part", r.part}, {"long_snow", r.longSnow}, {"long", r.longOther}, {"short_snow", r.shortSnow},
                         {"short", r.shortOther}, {"formula", "係数 × Fcv ÷ 3"}, {"source", r.source}});
  for (const auto& r : unreadTimberRows()) unread.push_back({{"where", r.where}, {"what", r.what}, {"why", r.why}});
  return json{{"roles", roles}, {"table", table}, {"laminae", laminae}, {"lvl_shear_classes", shears}, {"basis", timberStrengthBasis()},
              {"frame_table", plain(frameTimberRows())}, {"frame_size_factors", sizes}, {"decorative_columns", plain(decorativeColumnRows())},
              {"bearing", bearing}, {"bearing_allowable", allowable}, {"unread", unread}}.dump();
}

namespace {
std::string unreadRoofWords(const std::string& name) {
  return "屋根「" + name + "」は形を手で変えていて、下の面が読めないので、そこから来る荷重が出せません";
}
// How far 「以内」 can be trusted: the first lines of the assumptions, on the window and on the tables.
const std::string& countedLoadsText() {
  static const std::string text =
      "「以内」で数えている荷重：長期の固定荷重と積載荷重（屋根・もや・天井・床・床ばり・壁・バルコニー）。ほかの梁・柱・束を通って来る分も足します。"
      "荷重の値が無い梁、受ける梁が読めない荷重のある梁は「未評価」にします";
  return text;
}
// base505: the shares taken off for the 仕口. Not a law's: published by the prefectures, read in their own text on 2026-12-28.
const std::string& jointLossBasis() {
  static const std::string text =
      "判定には入れていない参考の数字です。減らし方は法令の値ではなく、群馬県林業試験場ほか「群馬県産横架材スパン表（第２版）」（平成27年10月）7・8頁の割合："
      "梁が片側に付く所と上から欠く所は 10%、両側は 20%、両側と上の柱が重なりせいが 240 mm 未満なら 30%、大入れ蟻掛けの端の有効断面積は幅 105 mm で 40%（表は 40〜50%）、幅 120 mm で 60%"
      "（側面の 10%・20% は、栃木県・宮城県のスパン表も同じ）。梁受け金物を使う時は、その資料の値で確かめます";
  return text;
}
const std::string& uncountedLoadsText() {
  static const std::string text =
      "「以内」で数えていない荷重：積雪・風・地震、桁・小屋梁・束・隅木・谷木の重さ、太陽光パネルなどの設備、小屋裏物置、階段、重い家具。"
      "断熱材・出窓・庇は、「建物の重さと地震力」に重さを入れた物だけ数えています。"
      "継手・仕口の欠き込み、めり込み、横座屈も見ていません。これらが効く梁は「以内」でも別に確かめます";
  return text;
}
// What check_beams found on the beams, for the check of the beams under the upper columns (it has its own spans and columns' loads):
// the walls taken place by place, the roof on a beam of the floor, the loads on the ends past the last supports, and what is not known.
struct BeamLine {
  std::vector<std::string> pieces, lacks;
  Loads placed, roof;                                    // N at world positions along the line
  Loads deck;                                            // lane gable2: of `placed` and `past`, a balcony's live load as for the stresses
  std::map<std::string, std::vector<double>> unknown;    // what is missing -> where
  double first = 0, last = 0;                            // its outermost supports
  std::array<std::vector<std::array<double, 3>>, 2> past;  // on the ends past them: {how far out, N, 1: the floor}
  std::array<std::vector<std::string>, 2> pastMissing;
  struct Result {
    double from, to, ratio;
    bool known, over;
    double left = 0, right = 0;  // lane frameends1: what it hands to its supports, N (all its loads)
    std::array<double, 2> endPosts{};  // and how much of that only stands on its end (a post over the support)
  };
  std::vector<Result> spans;  // what check_beams says of it
  struct Seat {                // lane wronganswer1: and of the 受け金物 it stands on
    double at;
    bool known, over;
    std::string told;
  };
  std::vector<Seat> seats;
  double need = 0;  // lane base522: over: the depth check_beams asks for, and its words of the way out
  std::string fix;
};
struct BeamWork {
  std::string text;             // check_beams
  std::vector<BeamLine> lines;
  std::set<std::string> split;  // the walls that are in `placed`
};
BeamWork beamWork(const Document& document);
}  // namespace

std::string upperColumnBeamChecks(const Document& document) {
  const std::string notice = "参考値です（構造計算書ではありません）。梁を両側の支えで単純に支えた形で、長期（固定荷重＋積載荷重）だけを見ています";
  json assumptions = json::array({
      countedLoadsText(),
      uncountedLoadsText(),
      "柱の荷重：その階の屋根を、いちばん近い柱が受けると見なしました（屋根面 × 屋根の行 ＋ もや ＋ 天井）",
      "梁の上の壁：梁の線の上に立つ壁の全部の高さ（軸組 150 N/㎡ ＋ 両面の仕上げ）。開口の分は引いていません。梁の線に乗らない壁・途中の梁を通り過ぎる壁・屋根まで描かれていない外壁、下屋の屋根、バルコニー、支えの外へ持ち出した端の荷重は、「横架材の検討」と同じ拾い方です",
      "床：梁の両側の、同じ向きの隣の梁までの半分ずつを等分布で載せました（床 ＋ 下の天井 ＋ 床ばり ＋ 積載）。吹抜け・階段の所も床として数えます（多め）",
      "梁から梁へは、柱と壁の分の反力だけを渡しました（床は、それぞれの梁が自分の幅で受けると見なす）。開口の上の 1 本の梁に掛かる床梁からは、床も入れた端の力の全部を渡しました",
      "梁は支えの間で単純に支えた形（両端ピン）。連続梁の効き、仕口・継手の欠き込みによる断面の欠損、柱脚のめり込み、横座屈、短期（地震・風・積雪）は見ていません",
      "曲げ σ＝M/Z（Z＝bh²/6）、せん断 τ＝1.5Q/(bh)：長方形の断面の式（材料力学）で、告示・令に式はありません。Q は支えの左右それぞれのせん断のうち大きい方で、支えの真上に載る荷重は梁のせん断に入れません",
  });
  const auto finish = [&](json rows, std::map<std::string, int>& counts) {
    return json{{"beams", std::move(rows)},
                {"counts", {{"within", counts["within"]}, {"over", counts["over"]}, {"not_evaluated", counts["not_evaluated"]}}},
                {"assumptions", assumptions},
                {"basis", timberStrengthBasis()},
                {"notice", notice}}
        .dump();
  };
  std::map<std::string, int> counts;
  const auto supports = construction::foundationSupports(document);
  const json report = supports ? json::parse(*supports, nullptr, false) : json();
  const json supportRows = report.is_object() ? report.value("rows", json::array()) : json::array();

  // The members, once.
  struct Piece {
    std::string id, kind;
    Box box;
    bool alongX;
  };
  std::vector<Piece> beams, columns, walls;
  std::map<std::string, std::string> wallType, names;
  std::map<std::string, double> wallWool;  // lane structfig1
  for (const auto& o : document.objects()) {
    const std::string kind = attr(o, document, "kind");
    const bool column = kind == "column" || kind == "through_column";
    if (!column && !beamRole(kind) && kind != "wall") continue;
    auto b = boxOf(document, o);
    if (!b) continue;
    if (kind == "wall" && o.attributes.count("sill_skirt"))  // lane sillwall: a wall is measured from its foot
      if (const auto foot = Modeler::wallFootZ(document, o)) b->z0 = std::max(b->z0, *foot);
    const Piece p{o.id, kind, *b, b->x1 - b->x0 >= b->y1 - b->y0};
    names[o.id] = o.name;
    if (column) columns.push_back(p);
    else if (kind == "wall") {
      if (std::min(b->x1 - b->x0, b->y1 - b->y0) > 400) continue;  // not along x or y
      walls.push_back(p);
      wallType[o.id] = attr(o, document, "wall_type");
      wallWool[o.id] = shares::insulationN(document, o, "insulation_wall");
    } else beams.push_back(p);
  }
  const auto pieceOf = [&](const std::vector<Piece>& list, const std::string& id) -> const Piece* {
    for (const auto& p : list)
      if (p.id == id) return &p;
    return nullptr;
  };

  // The spans, from the ways down of the columns carried by beams.
  struct OnIt {
    std::string id;
    double at;
  };
  struct Span {
    std::string key, role;
    std::vector<std::string> pieces;
    bool alongX = true;
    double line = 0, from = 0, to = 0, top = 0;
    std::vector<OnIt> columns;
    std::string leftKey, rightKey;  // the spans its ends land on ("" : a column that goes straight down)
    double leftAt = 0, rightAt = 0;
  };
  std::map<std::string, Span> spans;
  std::vector<std::string> order;
  std::function<std::string(const json&)> add = [&](const json& node) -> std::string {
    if (!node.is_object()) return {};
    char key[160];
    std::snprintf(key, sizeof key, "%s/%.0f/%.0f/%.0f/%.0f", node.value("axis", std::string("x")).c_str(), node.value("line_mm", 0.0),
                  node.value("from_mm", 0.0), node.value("to_mm", 0.0), node.value("top_mm", 0.0));
    if (!spans.count(key)) {
      Span s;
      s.key = key;
      s.role = node.value("role", std::string());
      const json pieces = node.value("beams", json::array());
      for (const auto& id : pieces) s.pieces.push_back(id.get<std::string>());
      s.alongX = node.value("axis", std::string("x")) == "x";
      s.line = node.value("line_mm", 0.0);
      s.from = node.value("from_mm", 0.0);
      s.to = node.value("to_mm", 0.0);
      s.top = node.value("top_mm", 0.0);
      spans[key] = s;
      order.push_back(key);
      const json left = node.value("left", json()), right = node.value("right", json());
      const std::string l = add(left), r = add(right);
      spans[key].leftKey = l;
      spans[key].rightKey = r;
      if (left.is_object()) spans[key].leftAt = left.value("at_mm", 0.0);
      if (right.is_object()) spans[key].rightAt = right.value("at_mm", 0.0);
    }
    return key;
  };
  std::vector<std::string> carried;  // the columns on beams
  for (const auto& row : supportRows) {
    if (row.value("status", std::string()) != "on_beam" || !row.contains("beam_span") || !row.at("beam_span").is_object()) continue;
    const json node = row.at("beam_span");
    const std::string key = add(node);
    const std::string id = row.value("id", std::string());
    // The first span is the one under the column's foot, unless the way went down a column first (then that column's).
    const Piece* column = pieceOf(columns, id);
    const double at = node.value("at_mm", 0.0);
    if (column && std::abs((spans[key].alongX ? column->box.cx() : column->box.cy()) - at) <= 60 &&
        column->box.z0 >= spans[key].top - 60 && column->box.z0 <= spans[key].top + 700) {  // on it, or on a beam lying on it
      spans[key].columns.push_back({id, at});
      carried.push_back(id);
    }
  }
  if (order.empty()) return finish(json::array(), counts);
  const BeamWork all = document.keptButDevices<BeamWork>("beam_work", [&] { return beamWork(document); });

  // The roof over each column: every cell of the roofs' plan goes to the nearest column that reaches that roof; with a frame under the roofs, what
  // comes down it (below).
  struct Share {
    double surfaceM2 = 0, ceilingM2 = 0, n = 0, timberN = 0;
    std::set<std::string> missing;
  };
  std::map<std::string, Share> shares;
  const LoadValue ceiling = loadValueFor(document, "ceiling");
  bool anyRoof = false;
  std::vector<std::string> purlinReadings;  // lane loads1
  const RoofsRead roofs = roofsRead(document);
  for (const auto& u : roofs.unread)  // lane beamgap3
    for (const auto& c : columns)
      if (c.box.z1 >= u.box.z0 - 600 && c.box.z0 < u.box.z0 - 600 && c.box.cx() > u.box.x0 - 100 && c.box.cx() < u.box.x1 + 100 && c.box.cy() > u.box.y0 - 100 && c.box.cy() < u.box.y1 + 100)
        shares[c.id].missing.insert(unreadRoofWords(u.name)), anyRoof = true;
  for (const auto& roof : roofs.fitted) {
    std::vector<const Piece*> under;
    for (const auto& c : columns)
      if (c.box.z1 >= roof.bearing - 600 && c.box.z0 < roof.bearing - 600) under.push_back(&c);
    if (under.empty()) continue;
    anyRoof = true;
    const Object* o = document.find(roof.id);
    const std::string key = "roof:" + (o ? attr(*o, document, "roof_type") : std::string());
    const LoadValue roofing = loadValueFor(document, key);
    const auto [purlins, widest] = roofPurlinSupports(document, roof);
    // The table's purlin rows stop at 4 m: a longer span has no row and the roof is not evaluated (lane loads1 read it as
    // the 4 m row; Owner 2026-12-21 (docs/406 その 13): 「読み替えはやめて未評価に戻して」).
    const LoadRow* purlin = purlins == 0 ? nullptr : loadTableRow(widest <= 2000 + 1 ? "purlin_2m" : widest <= 4000 + 1 ? "purlin_4m" : "");
    const LoadValue purlinChosen = loadValueFor(document, "purlin");  // lane beamgap2: the row / value a person chose goes before the reading
    const RoofTimber timbers = purlins == 0 && !purlinChosen.known ? roofTimberOf(document, roof.id) : RoofTimber{};  // lane wronganswer1
    const double purlinLoad = purlinChosen.known ? purlinChosen.value : purlin ? purlin->value : 0;  // (the timbers of a roof with no 母屋: after the frame has taken the roof, below)
    const double wool = o ? shares::insulationN(document, *o, "insulation_roof", attr(*o, document, "roof_type")) : 0;
    std::string lack;
    if (const std::string why = timbers.missing(roof.name); roofing.known && !why.empty()) lack = why;
    else if (!roofing.known) lack = "屋根「" + roof.name + "」の重さ：" + loadPartLabel(key) + " に当たる令第84条の行が決まっていません";
    else if (purlins > 0 && !purlin && !purlinChosen.known) lack = "屋根「" + roof.name + "」のもや：支点間の距離が " + num(widest, 0) + " mm で、令第84条の表（4 m 以下まで）に行がありません";
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
    for (const auto& plane : roof.planes)
      for (const auto& face : plane.faces)
        for (const auto& loop : face)
          for (const auto& p : loop) {
            x0 = std::min(x0, p.x);
            x1 = std::max(x1, p.x);
            y0 = std::min(y0, p.y);
            y1 = std::max(y1, p.y);
          }
    const double dx = (x1 - x0) / std::max(1.0, std::ceil((x1 - x0) / 100)), dy = (y1 - y0) / std::max(1.0, std::ceil((y1 - y0) / 100));  // no cell past the edges
    for (double x = x0 + dx / 2; x < x1; x += dx)
      for (double y = y0 + dy / 2; y < y1; y += dy) {
        const int plane = roof.planeAt(x, y);
        if (plane < 0) continue;
        const Piece* nearest = nullptr;
        double best = 1e300;
        for (const auto* c : under) {
          const double d = std::hypot(c->box.cx() - x, c->box.cy() - y);
          const bool before = nearest && (std::abs(c->box.cx() - nearest->box.cx()) > 0.5   ? c->box.cx() < nearest->box.cx()
                                          : std::abs(c->box.cy() - nearest->box.cy()) > 0.5 ? c->box.cy() < nearest->box.cy()
                                                                                            : c->box.z0 < nearest->box.z0 - 0.5);
          if (!nearest || d < best - kSameDistance || (d < best + kSameDistance && before)) {  // lane houses6b (D-1)
            best = d;
            nearest = c;
          }
        }
        Share& s = shares[nearest->id];
        const double slope = roof.planes[static_cast<std::size_t>(plane)].slope();
        const double surface = dx * dy / 1e6 * std::sqrt(1 + slope * slope);
        s.surfaceM2 += surface;
        if (!lack.empty()) s.missing.insert(lack);
        else s.n += surface * (roofing.value + purlinLoad + wool), s.timberN += surface * timbers.nPerM2();
        if (inside(roof.outline, x, y)) {
          s.ceilingM2 += dx * dy / 1e6;
          if (ceiling.known) s.n += dx * dy / 1e6 * ceiling.value;
          else s.missing.insert("天井の重さ：天井に当たる令第84条の行が決まっていません（せっこうボード張の行は表にありません）");
        }
      }
  }
  // Lane structfig1: where the frame takes the whole roof, each column has what comes down the rafters, the 母屋 and the 束 to it, as its axial force.
  bool byFrame = false;
  if (anyRoof && !carried.empty()) {
    double all = 0;
    for (const auto& [id, s] : shares) all += s.n;
    const ColumnAxials axials = columnAxials(document);
    byFrame = all > 1 && std::abs(axials.applied.roofG - all) < 0.02 * all;
    std::map<std::string, std::pair<double, double>> top;  // through more storeys: its highest part
    for (const auto& c : axials.columns)
      if (const auto it = top.find(c.id); it == top.end() || c.z1 > it->second.first) top[c.id] = {c.z1, c.sum.roofG};
    if (byFrame)
      for (auto& [id, s] : shares)
        if (const auto it = top.find(id); it != top.end()) s.n = std::max(0.0, it->second.second);
  }
  for (auto& [id, s] : shares) s.n += s.timberN;  // (the frame's own weight is not in what comes down the rafters)
  struct ColumnLoad {
    bool known = false;
    double n = 0;
    std::string text;
    std::vector<std::string> missing;
  };
  std::map<std::string, ColumnLoad> columnLoads;
  for (const auto& id : carried) {
    ColumnLoad load;
    const Piece* c = pieceOf(columns, id);
    bool storeyAbove = false;
    for (const auto& other : columns) storeyAbove = storeyAbove || other.box.z0 > c->box.z1 - 1;
    const auto it = shares.find(id);
    if (storeyAbove) load.missing.push_back("この柱の階の上に、さらに階があります（上の階の床の荷重の拾い方は未対応です）");
    else if (!anyRoof || it == shares.end())
      load.missing.push_back("この柱の上の屋根が読めません（屋根ツールで描いた屋根が、柱の頭の高さに見つかりません）");
    else if (!it->second.missing.empty()) load.missing.assign(it->second.missing.begin(), it->second.missing.end());
    else {
      load.known = true;
      load.n = it->second.n;
      load.text = byFrame ? "屋根と天井（垂木・母屋・束を通って来る分） ＝ " + num(load.n / 1000, 2) + " kN"
                          : "屋根面 " + num(it->second.surfaceM2, 2) + "㎡・天井 " + num(it->second.ceilingM2, 2) + "㎡ ＝ " + num(load.n / 1000, 2) + " kN";
    }
    columnLoads[id] = load;
  }

  // Each span's loads.
  const auto timber = beamTimberOf(document);
  const LoadValue floorGiven = loadValueFor(document, "floor"), live = loadValueFor(document, "floor_live");
  LoadValue floor = floorGiven;
  if (!floor.known) {
    const auto* row = loadTableRow("floor_tatami");
    floor.known = true;
    floor.value = row->value;
    floor.text = "令第84条 " + row->part + " " + row->name + " " + num(row->value, 0) + " N/㎡";
    assumptions.push_back("床の仕上げを選んでいないので、木造の床の行の大きい方（畳敷 340 N/㎡）で見ました（構造・材料の入力 › 荷重 の「1階の床」と同じ入力）");
  }
  // Lane beamgap2: the upper floors' own row, and the 床ばり a person chose, before the reading by the span.
  LoadValue floorUpper = loadValueFor(document, "floor_upper");
  if (!floorUpper.known) floorUpper = floor;
  const LoadValue beamChosen = loadValueFor(document, "floor_beam_upper");
  double lowestFoot = 1e300;
  for (const auto& c : columns) lowestFoot = std::min(lowestFoot, c.box.z0);
  // Lane loads1: the parts the table does not name (化粧スレート・サイディング・せっこうボード・天井) are READ as the nearest row
  // (Loads.cpp readingRow): told here, and in the result's "readings", so that nobody takes them for the table's own word.
  // Lane loadsets1: the loads chosen from a public document, with it: they stay with the numbers.
  for (const auto& t : chosenLoadSources(document)) assumptions.push_back("選んだ荷重の組　" + t);
  json readings = json::array();
  for (const auto& part : json::parse(loadInputsReport(document)).value("parts", json::array()))
    if (part.value("from", std::string()) == "reading") readings.push_back({{"key", part.value("key", std::string())}, {"label", part.value("label", std::string())}, {"text", part.value("text", std::string())}});
  for (const auto& t : purlinReadings) assumptions.push_back(t);
  if (!readings.empty()) {
    std::string list;
    for (const auto& r : readings) list += (list.empty() ? "" : "、") + r.at("label").get<std::string>();
    assumptions.push_back("表に行が無い物は、いちばん近い行で読み替えました（要確認。構造・材料の入力 › 荷重 で行を選ぶか、製品の値と出典を入れると置き換わります）：" + list);
  }
  // たわみ: 告示第1459号 第二 一 lets the live load be 令第85条の表 (は) (住宅の居室 600 N/㎡); a value of the person's own
  // (the real state) is used as it is.
  const double deflectionLive = live.from == "given" ? live.value : 600;
  assumptions.push_back(live.from == "given" ? "積載荷重は入力の値を、応力にもたわみにも使いました"
                                             : "積載荷重：応力は令第85条の表（一）（い）1,800 N/㎡（大ばりと読めば（ろ）1,300 N/㎡ を使える所を、多めに）、"
                                               "たわみは告示第1459号 第二 一 により（は）600 N/㎡");
  struct Worked {
    bool done = false, known = false;
    Loads carried, floorDead, live;  // positions from the span's start
    double columnsN = 0, wallsN = 0, passedN = 0, floorN = 0, liveN = 0, width = 0;
    double roofN = 0, pastN = 0;                 // lane beamgap3: a lower roof's end on it; the loads on its ends past the supports
    std::array<double, 2> endMoment{}, endN{}, endDown{};  // of those: the moment at the support, themselves, handed down (not the floor)
    std::vector<std::string> missing;
    Loads sagLess;                               // lane gable2: what the たわみ does not take of `carried` (a balcony's live load over 600 N/m2; below 0)
    std::array<double, 2> endDownLess{};         // and of endDown
    json columnRows = json::array();
    std::string floorText;
    const LoadRow* beamRow = nullptr;
  };
  FloorAround around;  // lane gable2: as check_beams
  for (const auto& b : beams) {
    if (!floorRole(b.kind)) continue;
    const Object* o = document.find(b.id);
    if (!o) continue;
    GProp_GProps solid;
    BRepGProp::VolumeProperties(document.worldShape(*o), solid);
    if (std::abs(solid.Mass()) < 0.9 * (b.box.x1 - b.box.x0) * (b.box.y1 - b.box.y0) * (b.box.z1 - b.box.z0)) around.slants.push_back(FloorAround::axisOf(document.worldShape(*o), b.box));
    else around.beams.push_back({b.alongX, b.alongX ? b.box.cy() : b.box.cx(), b.alongX ? b.box.x0 : b.box.y0, b.alongX ? b.box.x1 : b.box.y1, b.box.z1});
  }
  std::vector<std::pair<std::string, std::string>> hung;  // lane frameends1: a 床梁's piece, the beam it hangs on
  {
    std::map<std::string, std::string> byKey;
    for (const auto& b : beams)
      if (const Object* o = document.find(b.id)) byKey[attr(*o, document, "frame_id") + "|" + attr(*o, document, "frame_key")] = b.id;
    for (const auto& b : beams)
      if (const Object* o = document.find(b.id))
        if (const std::string on = attr(*o, document, "hung_on"); !on.empty())
          if (const auto host = byKey.find(attr(*o, document, "frame_id") + "|" + on); host != byKey.end()) hung.emplace_back(b.id, host->second);
  }
  std::map<std::string, Worked> worked;
  std::set<std::string> visiting;
  std::function<Worked&(const std::string&)> work = [&](const std::string& key) -> Worked& {
    Worked& w = worked[key];
    if (w.done || visiting.count(key)) return w;
    visiting.insert(key);
    const Span& s = spans[key];
    const double L = s.to - s.from;
    for (const auto& on : s.columns) {
      const ColumnLoad& load = columnLoads[on.id];
      w.columnRows.push_back({{"id", on.id}, {"name", names[on.id]}, {"at_mm", on.at - s.from},
                              {"load_kn", load.known ? json(std::round(load.n) / 1000) : json(nullptr)}, {"text", load.text}});
      if (!load.known) {
        for (const auto& m : load.missing)
          if (std::find(w.missing.begin(), w.missing.end(), m) == w.missing.end()) w.missing.push_back(m);
        continue;
      }
      w.carried.emplace_back(on.at - s.from, load.n);
      w.columnsN += load.n;
    }
    // Lane beamgap3: what check_beams put on these beams beside the plain walls of the line.
    const auto note = [&](const std::string& m) {
      if (std::find(w.missing.begin(), w.missing.end(), m) == w.missing.end()) w.missing.push_back(m);
    };
    bool lined = false;
    for (const BeamLine& line : all.lines) {
      if (std::none_of(s.pieces.begin(), s.pieces.end(), [&](const std::string& id) { return std::find(line.pieces.begin(), line.pieces.end(), id) != line.pieces.end(); })) continue;
      lined = true;
      for (const auto& m : line.lacks) note(m);
      for (const auto& [what, where] : line.unknown)
        if (std::any_of(where.begin(), where.end(), [&](double at) { return at >= s.from && at < s.to; })) note(what);
      for (const auto& [at, n] : line.placed)
        if (at >= s.from && at < s.to) w.carried.emplace_back(at - s.from, n), w.wallsN += n;
      const double less = live.known && live.value > 0 ? std::min(0.0, deflectionLive / live.value - 1) : 0.0;  // lane gable2
      for (const auto& [at, n] : line.deck) {
        if (at >= s.from && at < s.to) w.sagLess.emplace_back(at - s.from, n * less);
        else if (at < s.from && at < line.first && std::abs(line.first - s.from) <= 150) w.endDownLess[0] += n * less * (1 + (line.first - at) / L);
        else if (at >= s.to && at >= line.last && std::abs(line.last - s.to) <= 150) w.endDownLess[1] += n * less * (1 + (at - line.last) / L);
      }
      if (floorRole(s.role))  // (a beam of the roof: the columns take the roof here)
        for (const auto& [at, n] : line.roof)
          if (at >= s.from && at < s.to) w.carried.emplace_back(at - s.from, n), w.roofN += n;
      for (const std::size_t side : {std::size_t{0}, std::size_t{1}}) {
        if (std::abs((side == 0 ? line.first : line.last) - (side == 0 ? s.from : s.to)) > 150) continue;
        for (const auto& m : line.pastMissing[side]) note(m);
        for (const auto& [past, n, onFloor] : line.past[side]) {
          w.endMoment[side] += n * past;
          w.endN[side] += n;
          if (onFloor < 0.5) w.endDown[side] += n * (1 + past / L);
          w.pastN += n;
        }
      }
    }
    // The walls standing on its line.
    for (const auto& wall : walls) {
      if (lined && all.split.count(wall.id)) continue;
      if (wall.alongX != s.alongX || std::abs((s.alongX ? wall.box.cy() : wall.box.cx()) - s.line) > 100 || wall.box.z0 < s.top - 300 || wall.box.z0 > s.top + 300)
        continue;
      const double a = std::max(s.from, s.alongX ? wall.box.x0 : wall.box.y0), b = std::min(s.to, s.alongX ? wall.box.x1 : wall.box.y1);
      if (b - a <= 1) continue;
      const std::string type = wallType[wall.id];
      const LoadValue out = loadValueFor(document, "wall_out:" + type), in = loadValueFor(document, "wall_in:" + type);
      for (const auto& [side, v] : {std::pair<std::string, const LoadValue*>{"wall_out:", &out}, {"wall_in:", &in}})
        if (!v->known) {
          const std::string m = "梁の上の壁の重さ：" + loadPartLabel(side + type) + " に当たる令第84条の行が決まっていません";
          if (std::find(w.missing.begin(), w.missing.end(), m) == w.missing.end()) w.missing.push_back(m);
        }
      if (!out.known || !in.known) continue;
      const double perMm = (150 + out.value + in.value + wallWool[wall.id]) * (wall.box.z1 - wall.box.z0) / 1e6;  // N/mm
      uniform(w.carried, a - s.from, b - s.from, perMm, L);
      w.wallsN += perMm * (b - a);
    }
    // What the spans it carries hand down.
    for (const auto& otherKey : order) {
      const Span& other = spans[otherKey];
      for (const bool left : {true, false}) {
        if ((left ? other.leftKey : other.rightKey) != key) continue;
        const Worked& child = work(otherKey);
        if (!child.done || !child.known) {
          const std::string m = "この梁に載る梁の荷重が出せません";
          if (std::find(w.missing.begin(), w.missing.end(), m) == w.missing.end()) w.missing.push_back(m);
          continue;
        }
        const Forces f = forces(child.carried, other.to - other.from);
        const double reaction = (left ? f.left : f.right) + child.endDown[left ? 0 : 1], at = (left ? other.leftAt : other.rightAt) - s.from;
        if (reaction <= 0) continue;
        w.carried.emplace_back(std::clamp(at, 0.0, L), reaction);
        w.passedN += reaction;
        double reactionLess = child.endDownLess[left ? 0 : 1];  // lane gable2
        for (const auto& [x, n] : child.sagLess) reactionLess += n * (left ? 1 - x / (other.to - other.from) : x / (other.to - other.from));
        if (reactionLess < 0) w.sagLess.emplace_back(std::clamp(at, 0.0, L), std::max(reactionLess, -reaction));
      }
    }
    // Lane frameends1: the 床梁 hung on its sides (the frame's `hung_on`: the beam over an opening) hand it all they carry, the
    // floor too: their own floor is no part of this one's width. One that cannot be read leaves this one open.
    for (const auto& [piece, host] : hung) {
      if (std::find(s.pieces.begin(), s.pieces.end(), host) == s.pieces.end()) continue;
      const Piece* own = pieceOf(beams, piece);
      const double at = own ? (s.alongX ? own->box.cx() : own->box.cy()) : 0;
      if (!own || at < s.from || at >= s.to) continue;
      double reaction = 0;
      bool read = false;
      for (const BeamLine& line : all.lines)
        if (std::find(line.pieces.begin(), line.pieces.end(), piece) != line.pieces.end())
          for (const auto& one : line.spans)
            for (const bool left : {true, false})
              if (std::abs((left ? one.from : one.to) - s.line) <= 150) {
                read = one.known;
                reaction = left ? one.left : one.right;
                // (the column over the joint is this beam's own above, by its roof)
                if (std::any_of(s.columns.begin(), s.columns.end(), [&](const auto& c) { return std::abs(c.at - at) <= 60; })) reaction -= one.endPosts[left ? 0 : 1];
              }
      for (const auto& otherKey : order) {  // its columns and walls, handed down above
        const Span& other = spans[otherKey];
        if (std::find(other.pieces.begin(), other.pieces.end(), piece) == other.pieces.end()) continue;
        const Worked& child = worked[otherKey];
        if (!child.done || !child.known || (other.leftKey != key && other.rightKey != key)) continue;
        const Forces f = forces(child.carried, other.to - other.from);
        reaction -= other.leftKey == key ? f.left + child.endDown[0] : f.right + child.endDown[1];
      }
      if (!read) note("掛かる床梁から来る荷重が出せません（「横架材の検討」で、その床梁の未評価のわけを見ます）");
      else if (reaction > 0) w.carried.emplace_back(at - s.from, reaction), w.passedN += reaction;
    }
    // The floor on both sides (a beam of the floor only).
    if (floorRole(s.role)) {
      // The beams running the same way beside it, part by part (lane gable2: one that stops partway is beside it only that far).
      std::vector<std::array<double, 3>> parts;  // from, to (from the span's start), the width
      double thin = 1e300;
      for (const auto& part : around.sections(s.alongX, s.line, s.top, s.from, s.to, s.from, s.to)) {
        const double wide = (part.below ? (s.line - *part.below) / 2 : 0) + (part.above ? (*part.above - s.line) / 2 : 0);
        parts.push_back({part.from - s.from, part.to - s.from, wide});
        w.width = std::max(w.width, wide), thin = std::min(thin, wide);
        if (around.slanted(s.alongX, s.line, s.top, part)) note(kSlantBeside);
      }
      w.beamRow = loadTableRow(L <= 4000 + 1 ? "floor_beam_4m" : L <= 6000 + 1 ? "floor_beam_6m" : L <= 8000 + 1 ? "floor_beam_8m" : "");
      const bool high = lowestFoot < 1e299 && s.top > lowestFoot + 1500, chosen = high && beamChosen.known;
      const LoadValue& floorHere = high ? floorUpper : floor;
      const double beamLoad = chosen ? beamChosen.value : w.beamRow ? w.beamRow->value : 0;
      if (!w.beamRow && !chosen) w.missing.push_back("支えの間が " + num(L, 0) + " mm で、令第84条の床ばりの行（8 m 以下まで）にありません");
      if (!live.known) w.missing.push_back("床の積載荷重が未入力です");
      if (w.width > 0 && !ceiling.known) {
        const std::string m = "天井の重さ：天井に当たる令第84条の行が決まっていません（せっこうボード張の行は表にありません）";
        if (std::find(w.missing.begin(), w.missing.end(), m) == w.missing.end()) w.missing.push_back(m);
      }
      if ((w.beamRow || chosen) && live.known && (w.width <= 0 || ceiling.known)) {
        const double dead = floorHere.value + (w.width > 0 ? ceiling.value : 0) + beamLoad;
        for (const auto& [x0, x1, wide] : parts) {
          if (wide <= 0) continue;
          uniform(w.floorDead, x0, x1, dead * wide / 1e6, L);
          uniform(w.live, x0, x1, 1.0 * wide / 1e6, L);  // per 1 N/m2: scaled where used
          w.floorN += dead * wide / 1e6 * (x1 - x0);
          w.liveN += live.value * wide / 1e6 * (x1 - x0);
        }
        w.floorText = w.width > 0 ? "床の幅 " + (w.width - thin > 1 ? num(thin, 0) + "〜" : std::string()) + num(w.width, 0) + " mm ×（床 " + num(floorHere.value, 0) + " ＋ 天井 " + num(ceiling.value, 0) + " ＋ 床ばり " +
                                        num(beamLoad, 0) + " ＋ 積載 " + num(live.value, 0) + " N/㎡）"
                                  : std::string("同じ向きの隣の梁が見つからないので、床は載せていません");
      }
    }
    w.known = w.missing.empty();
    w.done = true;
    visiting.erase(key);
    return w;
  };

  json rows = json::array();
  for (const auto& key : order) {
    const Span& s = spans[key];
    const Worked& w = work(key);
    const double L = s.to - s.from;
    const std::string name = beamRoleName(s.role);
    json row = {{"id", s.pieces.empty() ? std::string() : s.pieces.front()}, {"beams", s.pieces}, {"role", s.role}, {"name", name},
                {"status", "not_evaluated"}, {"reason", ""}, {"missing", json::array()}, {"span_mm", L}, {"section", nullptr},
                {"columns", w.columnRows}, {"loads", nullptr}, {"bending", nullptr}, {"shear", nullptr}, {"deflection", nullptr}, {"text", ""}};
    // The section: the smallest of the pieces.
    double width = 0, depth = 0;
    bool differ = false;
    for (const auto& id : s.pieces)
      if (const Piece* p = pieceOf(beams, id)) {
        // (the box has a hair of slack around the shape)
        const double b = std::round((s.alongX ? p->box.y1 - p->box.y0 : p->box.x1 - p->box.x0) * 100) / 100, h = std::round((p->box.z1 - p->box.z0) * 100) / 100;
        if (width > 0 && (std::abs(b - width) > 0.5 || std::abs(h - depth) > 0.5)) differ = true;
        if (width <= 0 || b * h * h < width * depth * depth) {
          width = b;
          depth = h;
        }
      }
    const std::string head = name + (width > 0 ? " " + num(width, 0) + "×" + num(depth, 0) : std::string()) + "（支えの間 " + num(L, 0) + " mm）";
    if (width > 0) row["section"] = {{"width_mm", width}, {"depth_mm", depth}, {"smallest_of_pieces", differ}};
    std::vector<std::string> missing = w.missing;
    if (width <= 0 || L <= 1) missing.push_back("梁の断面・支えの間が読めません");
    const Timber t = timberFor(timber, s.role);
    if (!t.known)
      missing.push_back(!t.why.empty() ? t.why : "梁の材（樹種・等級）が入っていません。申請 › 構造・材料の入力 › 梁の材 で、告示第1452号の行か、基準強度の値と出典を入れます（AI では set_beam_timber）");
    if (!missing.empty()) {
      row["missing"] = missing;
      std::string why;
      for (const auto& m : missing) why += (why.empty() ? "" : "／") + m;
      row["reason"] = why;
      row["text"] = head + "：未評価（" + why + "）";
      ++counts["not_evaluated"];
      rows.push_back(row);
      continue;
    }
    Loads stress = w.carried, sag = w.carried;
    stress.insert(stress.end(), w.floorDead.begin(), w.floorDead.end());
    sag.insert(sag.end(), w.floorDead.begin(), w.floorDead.end());
    sag.insert(sag.end(), w.sagLess.begin(), w.sagLess.end());
    for (const auto& [x, perUnit] : w.live) {
      stress.emplace_back(x, perUnit * live.value);
      sag.emplace_back(x, perUnit * deflectionLive);
    }
    const Forces f = forces(stress, L);
    const double Z = width * depth * depth / 6, A = width * depth, I = width * depth * depth * depth / 12;
    const double most = std::max({f.moment, w.endMoment[0], w.endMoment[1]}), end = spanShear(stress, L, w.endMoment, w.endN);  // lane beamgap3
    const double sigma = most / Z, tau = 1.5 * end / A;
    const double fb = 1.1 * t.fbAt(depth) / 3, fs = 1.1 * t.fs / 3;  // lane wood2: 集成材 by its depth
    row["loads"] = {{"columns_kn", std::round(w.columnsN) / 1000}, {"walls_kn", std::round(w.wallsN) / 1000},
                    {"from_beams_kn", std::round(w.passedN) / 1000}, {"floor_dead_kn", std::round(w.floorN) / 1000},
                    {"live_kn", std::round(w.liveN) / 1000}, {"roof_kn", std::round(w.roofN) / 1000}, {"past_supports_kn", std::round(w.pastN) / 1000}, {"floor_width_mm", w.width}, {"floor_text", w.floorText}};
    row["timber"] = t.text + t.factorText(depth);
    row["bending"] = {{"m_knm", std::round(most / 1e4) / 100}, {"stress", std::round(sigma * 100) / 100},
                      {"allowable", std::round(fb * 100) / 100}, {"ratio", std::round(sigma / fb * 100) / 100}};
    row["shear"] = {{"q_kn", std::round(end / 10) / 100}, {"stress", std::round(tau * 100) / 100},
                    {"allowable", std::round(fs * 100) / 100}, {"ratio", std::round(tau / fs * 100) / 100}};
    const bool bendingOk = sigma <= fb + 1e-9, shearOk = tau <= fs + 1e-9;
    // たわみ (告示第1459号).
    json sagRow = {{"status", "not_applicable"}, {"text", "たわみ：告示第1459号の表は「床面に用いるはり」に限るので、" + name + "は対象外"}};
    bool sagOver = false, sagOpen = false;
    double sagTimes = 0;  // lane wallsfirst3: the たわみ over its limit, times
    if (floorRole(s.role)) {
      if (depth / L > 1.0 / 12 + 1e-12) {
        sagRow = {{"status", "not_needed"}, {"d_over_l", depth / L},
                  {"text", "たわみ：D/l ＝ " + num(depth, 0) + "/" + num(L, 0) + " ＞ 1/12 なので、告示第1459号 第一 により検証は要りません"}};
      } else if (t.e <= 0) {
        sagOpen = true;
        sagRow = {{"status", "not_evaluated"}, {"d_over_l", depth / L},
                  {"text", "たわみ：未評価（D/l ＝ 1/" + num(L / depth, 1) + " ≦ 1/12 で検証が要りますが、ヤング係数が入っていません。令・告示第1452号に値は無いので、"
                           "構造・材料の入力 › 梁の材 に値と出典を入れます）"}};
      } else {
        const double delta = deflection(sag, L, t.e * I), ratio = delta * 2 / L;
        sagOver = ratio > 1.0 / 250 + 1e-12;
        sagTimes = ratio * 250;
        sagRow = {{"status", sagOver ? "over" : "within"}, {"d_over_l", depth / L}, {"delta_mm", std::round(delta * 100) / 100},
                  {"ratio_denominator", ratio > 0 ? std::round(1 / ratio) : 0}, {"e_n_mm2", t.e},
                  {"text", "たわみ " + num(delta, 1) + " mm × 変形増大係数 2 ÷ " + num(L, 0) + " ＝ 1/" + sagDenominatorText(ratio) +
                           (sagOver ? " ＞ " : " ≦ ") + "1/250（" + t.eText + "）"}};
      }
    }
    row["deflection"] = sagRow;
    // Lane beamgap3: check_beams takes every beam standing on this one, here only those on the columns' way: its word where it is worse.
    bool worse = false, open = false, seatOver = false, seatOpen = false;
    std::string seatWords;
    double allNeed = 0;  // lane base522: the depth with every beam on it: 270 by the loads of here was over again by those
    std::string allFix;
    for (const BeamLine& line : all.lines) {
      if (std::none_of(s.pieces.begin(), s.pieces.end(), [&](const std::string& id) { return std::find(line.pieces.begin(), line.pieces.end(), id) != line.pieces.end(); })) continue;
      for (const auto& one : line.spans)
        if (std::min(one.to, s.to) - std::max(one.from, s.from) > 50) {
          worse = worse || (one.known && one.over), open = open || !one.known;
          if (one.known && one.over && line.need > allNeed) allNeed = line.need, allFix = line.fix;
        }
      // Lane wronganswer1: a support by a 受け金物 over what it may carry holds nothing up: 「以内」 was said of the beam on it.
      for (const auto& seat : line.seats) {
        if (seat.at < s.from - 60 || seat.at > s.to + 60) continue;
        if (seat.known && !seat.over) continue;
        (seat.over ? seatOver : seatOpen) = true;
        seatWords += (seatWords.empty() ? "" : "／") + seat.told;
      }
    }
    const bool alone = bendingOk && shearOk && !sagOver;  // (over by the other check only)
    const bool over = !alone || worse || seatOver;
    const std::string status = over ? "over" : sagOpen || seatOpen ? "not_evaluated" : "within";
    row["status"] = status;
    if (!over && sagOpen) row["reason"] = "たわみ：ヤング係数が入っていません";
    else if (!over && seatOpen) row["reason"] = "受け金物に掛かる力が出せません";
    std::string loadsText;
    const auto part = [&](const std::string& what, double n) {
      if (n > 0) loadsText += (loadsText.empty() ? "" : " ＋ ") + what + " " + num(n / 1000, 2);
    };
    part("柱 " + std::to_string(s.columns.size()) + " 本", w.columnsN);
    part("壁など", w.wallsN);
    part("下屋の屋根", w.roofN);
    part("持ち出した端", w.pastN);
    part("載る梁から", w.passedN);
    part("床", w.floorN);
    part("積載", w.liveN);
    row["text"] = head + "：" + (loadsText.empty() ? std::string("荷重 0") : loadsText + " kN") + "。曲げ " + besideLimit(sigma, fb, 2, !bendingOk) + (bendingOk ? " ≦ " : " ＞ ") + besideLimit(fb, sigma, 2, !bendingOk) +
                  " N/mm²（" + besideLimit(sigma / fb * 100, 100, 0, !bendingOk) + "%）、梁のせん断 " + besideLimit(tau, fs, 2, !shearOk) + (shearOk ? " ≦ " : " ＞ ") + besideLimit(fs, tau, 2, !shearOk) + " N/mm²（" +
                  besideLimit(tau / fs * 100, 100, 0, !shearOk) + "%）、" + sagRow.at("text").get<std::string>() + "。材：" + t.text +
                  (differ ? "。断面の違う梁が続くので、小さい方で見ました" : "") + (most > f.moment * (1 + 1e-9) ? "。曲げは、支えの外へ持ち出した所の付け根の値" : "");
    if (worse && alone) row["text"] = row["text"].get<std::string>() + "。この表では以内ですが、載る梁を全部入れた「横架材の検討」で超えるので「超える」にします";
    else if (open) row["text"] = row["text"].get<std::string>() + "。「横架材の検討」では、この梁に未評価の所があります。そちらの足りない入力も入れます";
    if (!seatWords.empty()) row["text"] = row["text"].get<std::string>() + "。支え：" + seatWords;
    if (alone && seatOver) row["fix"] = "直し方：許容耐力の足りる受け金物に替える、または柱を梁の下端まで伸ばす";
    if (alone && worse && !allFix.empty()) {  // (an over with no way out said was left where the first advice had been followed)
      row["fix"] = seatOver ? row["fix"].get<std::string>() + "。梁も超えています。" + allFix : allFix;
      row["text"] = row["text"].get<std::string>() + "。" + row["fix"].get<std::string>();
    }
    // Lane loads1: an NG ends with a way out (never a bare 「over」): the depth that would carry it (a rectangle's formulas, the
    // same width), or a shorter span, or a stronger timber. Lane wallsfirst3: for the たわみ too (by the depth's cube), so that a
    // beam made as deep as it says is not over again.
    if (!alone) {
      const double needBend = std::sqrt(6 * most / (width * fb)), needShear = 1.5 * end / (width * fs), needSag = sagOver ? depthForSag(depth, sagTimes) : 0;
      const double need = std::max(std::ceil(std::max({needBend, needShear, needSag}) / 30.0 - 1e-9) * 30.0, allNeed);  // to the next 30 mm
      const std::string fix = "直し方：せいを " + num(need, 0) + " mm 以上にする（幅 " + num(width, 0) + " mm のまま。いまは " + num(depth, 0) + " mm" +
            (sagOver ? "。たわみも入れた大きさ" : "") + "）、または支えの間 " + num(L, 0) + " mm の途中に柱・梁を足して短くする、または" +
            (!bendingOk || !shearOk ? "基準強度の高い材" : "ヤング係数の高い材") + "を梁の材で選ぶ";
      row["fix"] = fix;
      row["text"] = row["text"].get<std::string>() + "。" + fix;
    }
    ++counts[status];
    rows.push_back(row);
  }
  return finish(std::move(rows), counts);
}


// Lane beams2 (docs/lanes/beams2.md): every 横架材, not only the beams under an upper storey's column. Members lying level
// (床梁・胴差・大梁・梁・桁・小屋梁・母屋・棟木) are joined into runs (a line cut into pieces is one member); each run is held
// where a column or a 束 stands under it, or a beam lies under it (or meets it at its end at the same level); between two
// supports it is a simply supported span. What it carries: the floor (a beam of the floor: half way to the next beam each
// side), the roof (a 母屋・棟木・桁: the roof surface nearest to it, a rafter held by it), a ceiling, the walls on its line,
// and the reactions of the posts and beams standing on it (a post takes the reactions of what it holds up, and hands them
// to the beam under its foot). Joists, rafters and studs are not checked. A reference check, as upperColumnBeamChecks.
// Lane sheetfix1 (A-3): spans told by their length alone. Not a law's value: the end of the shortest 床ばり row (and the last
// もや row) of 令第84条's table, over which a beam is a long one for a house.
constexpr double kLongSpanMm = 4000;
// Lane beamgap3: an end past the last support is worked out to 1,000 mm (a drawn 1,000 is a hair more by its box).
constexpr double kEndMm = 1001;
// Lane member1: `snow` and `out` only add to what is worked out (the snow beside G + P, the spans' forces told); the report is as before.
static std::string beamChecksMade(const Document& document, const std::optional<BeamSnow>& snow, std::vector<BeamSpanForces>* out, BeamWork* kept = nullptr);
namespace {
BeamWork beamWork(const Document& document) {
  BeamWork work;
  work.text = beamChecksMade(document, std::nullopt, nullptr, &work);
  return work;
}
}  // namespace
double columnHeadShort(const Document& document, const ObjectId& column) {
  const Object* c = document.find(column);
  const auto box = c ? boxOf(document, *c) : std::nullopt;
  if (!box) return 0;
  double least = 1e300;
  for (const auto& o : document.objects()) {
    const std::string kind = attr(o, document, "kind");
    if (!beamRole(kind)) continue;
    const auto b = boxOf(document, o);
    if (!b || box->cx() < b->x0 - 60 || box->cx() > b->x1 + 60 || box->cy() < b->y0 - 60 || box->cy() > b->y1 + 60) continue;
    const double gap = b->z0 - box->z1;
    if (gap < -400 || gap > 400) continue;
    if (gap > 10.01) least = std::min(least, gap);
  }
  return least < 1e299 ? least : 0;
}

std::string allBeamChecks(const Document& document) {  // lane perf7: worked out once while the model stays
  return document.keptButDevices<BeamWork>("beam_work", [&] { return beamWork(document); }).text;
}
std::array<double, 2> BeamSpanForces::sideShearN(double snowTimes) const {
  if (spanMm <= 0) return {};
  Loads loads = stressLoads;
  for (const auto& [x, n] : snowLoads) loads.emplace_back(x, n * snowTimes);
  return supportShears(loads, spanMm, {pastMomentNmm[0] + snowTimes * pastSnowMomentNmm[0], pastMomentNmm[1] + snowTimes * pastSnowMomentNmm[1]},
                       {pastN[0] + snowTimes * pastSnowN[0], pastN[1] + snowTimes * pastSnowN[1]});
}
std::vector<BeamSpanForces> beamSpanForces(const Document& document, const std::optional<BeamSnow>& snow) {
  // Lane structview1: every chapter of the beams asks for the same spans; kept while the document stays the same (Document::kept).
  char key[96] = "beam_span_forces";
  if (snow) std::snprintf(key, sizeof key, "beam_span_forces:%.17g:%d", snow->perM2, snow->slopeFactor ? 1 : 0);
  return document.kept<std::vector<BeamSpanForces>>(key, [&] {
    SBR_PROBE("beam_span_forces");
    std::vector<BeamSpanForces> out;
    beamChecksMade(document, snow, &out);
    return out;
  });
}
static std::string beamChecksMade(const Document& document, const std::optional<BeamSnow>& snow, std::vector<BeamSpanForces>* out, BeamWork* kept) {
  const construction::checkmemo::Pass pass;  // lane calcspeed1
  const std::string snowWords = snowNotCounted(document);  // lane houses6b (C-3)
  const std::string notice = (snowWords.empty() ? std::string() : snowWords + "\n") + "参考値です（構造計算書ではありません）。横架材を、柱・束・下の梁で支えられた間ごとに単純に支えた形で、長期（固定荷重＋積載荷重）だけを見ています";
  json assumptions = json::array({
      countedLoadsText(),
      uncountedLoadsText(),
      "見る横架材：床梁・胴差・大梁・梁・桁・小屋梁・母屋・棟木。登り梁・斜めの梁は、計算せず「未評価」で並べます。根太・垂木・間柱・土台は見ていません",
      "支え：柱・束が梁の下に付く所、下に梁がある所、同じ高さの梁に突き付く端。支えの間ごとに、両端を支えた単純梁として見ます（連続梁の効きは見ない）",
      "床：梁の両側の、同じ向きの隣の梁までの半分ずつを等分布で載せました（床 ＋ 床ばり ＋ 積載。上の階の床は、下の階の天井も。1 階の床の下には天井が無いので足さない）。吹抜け・階段の所も床として数えます（多め）",
      "小梁が大梁に載る所の床は、間の短い向きに渡る梁（同じ間なら、せいの低い方）だけが直に受け、大梁へは小梁の端の力で来ると見ました（同じ床を 2 回数えない）",
      "屋根：屋根面（勾配なり）の重さ（屋根 ＋ もや）は、垂木の向きに上と下の母屋・棟木・桁・隅木・谷木へ、てこの割合で渡しました（柱の軸力と同じ）。軒の出は、桁を支点に、次の母屋を持ち上げる側に効きます。天井は、最上階では屋根の下の桁・小屋梁のうちいちばん近い梁が受けると見なしました",
      "母屋・棟木の端が、隅木・谷木に付く所も支えと見ます。その反力は、隅木・谷木を支える両側の束・柱・梁へ、近い方へ多く（てこの割合で）渡しました（隅木・谷木そのものの曲げは見ていません）",
      "柱・束は、受ける梁の反力を足して、足の下の梁に渡します（小屋組の横架材の重さを入れた時は、小屋束の重さも）。梁の上の壁は、梁の線の上に立つ壁の全部の高さ（軸組 150 N/㎡ ＋ 両面の仕上げ）、開口の分は引いていません",
      "壁が途中の梁を通り過ぎて上へ続く所は、その梁から上を、その梁に載せました。壁の頭から屋根までが描かれていない外壁（妻の三角・片流れの高い側）は、同じ壁が屋根まであると見て足しました",
      "どの梁の線にも乗らない壁は、床を通して両側の隣の梁に渡ると見て、X 方向・Y 方向の梁のそれぞれに全部を載せました（多め）",
      "屋根が上の階の壁で終わる所（下屋の垂木掛け）は、その端の分を、壁の下の床の梁に載せました",
      "曲げ σ＝M/Z（Z＝bh²/6）、せん断 τ＝1.5Q/(bh)：長方形の断面の式（材料力学）で、告示・令に式はありません。Q は支えの左右それぞれのせん断のうち大きい方で、支えの真上に載る荷重は梁のせん断に入れません。たわみ（告示第1459号）は床面に用いるはりだけ",
      "梁の端が最後の支えの外へ 1,000 mm まで出ている所（軒の出・ケラバ）は、そこに載る屋根・床・壁・柱・梁の荷重も入れ、端の支えを固定端と見た片持ち（曲げ ＝ 荷重 × 支えからの距離）でも曲げを見て、大きい方を使いました。持ち出した先のたわみは見ていません",
      "バルコニー：床と手すりの重さ（入力の値）を、床の下の両側の梁に、X 方向・Y 方向のそれぞれへ全部載せました（多め）。積載は、令第85条の表（八）により住宅の居室と同じで、梁の間の床として数えています",
      "非対称異等級構成の集成材で、持ち出しの付け根の曲げ（上側が引張）が支配しそうな所は、負の曲げの低い Fb で見ました",
      "基準強度は、集成材のほかは、梁せいによる低減をしていません（せい 300 mm を超える製材・単板積層材の曲げの寸法の低減は、令・告示の本文に無い）",
  });
  const auto frameWeight = roofFrameUnitWeight(document);  // lane struct1: N/m3, as the earthquake's weight has it
  if (frameWeight) assumptions.push_back("桁・小屋梁の重さは、「建物の重さと地震力」に入れた小屋組の横架材の値 " + num(*frameWeight, 0) + " N/㎥ で載せました（上の「数えていない荷重」には入りません）");
  // ---- the members, once
  struct Piece {
    std::string id, kind, name;
    Box box;
    bool alongX = true;
    bool slanted = false;  // lane beamgap1: not level along X or Y: its box is not its section
    bool receives = false;  // lane beamend1: the frame's own 受け梁 (beam_support), made to be under another beam
    std::string overhang;   // lane wallsfirst3: the frame's mark of an overhang: cantilever | carried
  };
  std::vector<Piece> members, posts, walls;
  std::map<std::string, std::string> wallType;
  std::map<std::string, double> wallWool;  // lane structfig1: N/m2 of its 断熱材, where the person gave it
  struct WallLine {  // lane beamgap2: a wall by its own line in plan (any direction), from t0 to t1
    std::string id, name, type;
    double x = 0, y = 0, ux = 1, uy = 0, t0 = 0, t1 = 0, z0 = 0, z1 = 0, thick = 0;
    bool square = true, alongX = true, line = true;  // along X or Y (it is in `walls` too); its line is read
    std::optional<WallFace> face;                    // lane gable1: its own head, where that is not level
  };
  std::vector<WallLine> wallLines;
  for (const auto& o : document.objects()) {
    const std::string kind = attr(o, document, "kind");
    const bool post = kind == "column" || kind == "through_column" || kind == "roof_post";
    const bool member = beamRole(kind) || kind == "purlin" || kind == "ridge" || kind == "sloped_beam";  // lane beamgap1: a 登り梁 is named (未評価), not left out
    if (!post && !member && kind != "wall") continue;
    auto b = boxOf(document, o);
    if (!b) continue;
    if (kind == "wall" && o.attributes.count("sill_skirt"))
      if (const auto foot = Modeler::wallFootZ(document, o)) b->z0 = std::max(b->z0, *foot);
    Piece p{o.id, kind, o.name, *b, b->x1 - b->x0 >= b->y1 - b->y0};
    if (post) posts.push_back(p);
    else if (kind == "wall") {
      WallLine w;
      w.id = o.id, w.name = o.name, w.type = attr(o, document, "wall_type");
      w.z0 = b->z0, w.z1 = b->z1, w.thick = std::min(b->x1 - b->x0, b->y1 - b->y0);
      w.x = b->cx(), w.y = b->cy();
      if (const auto line = construction::wallReferenceLine(o, document); line && std::abs(line->Direction().Z()) < 1e-6) {
        w.ux = line->Direction().X(), w.uy = line->Direction().Y();
        if (std::min(std::abs(w.ux), std::abs(w.uy)) < 1e-3) p.alongX = std::abs(w.ux) > std::abs(w.uy);  // (a stub shorter than it is thick)
      } else if (w.thick <= 400) {
        w.ux = p.alongX ? 1 : 0, w.uy = p.alongX ? 0 : 1;
      } else {
        w.line = false;
      }
      w.alongX = p.alongX;
      w.square = w.line && std::min(std::abs(w.ux), std::abs(w.uy)) < 1e-3 && (p.alongX ? b->y1 - b->y0 : b->x1 - b->x0) <= 400;
      const double half = std::abs(w.ux) >= std::abs(w.uy) ? (b->x1 - b->x0) / 2 / std::max(0.5, std::abs(w.ux)) : (b->y1 - b->y0) / 2 / std::max(0.5, std::abs(w.uy));
      w.t0 = -half, w.t1 = half;
      if (!w.square && w.line) w.thick = 150;
      if (auto face = w.line ? wallFace(document, o) : std::nullopt; face && !face->head.empty()) w.face = std::move(face);
      wallLines.push_back(w);
      wallWool[o.id] = shares::insulationN(document, o, "insulation_wall");
      if (!w.square) continue;
      if (std::min(b->x1 - b->x0, b->y1 - b->y0) > 400) continue;
      walls.push_back(p);
      wallType[o.id] = attr(o, document, "wall_type");
    } else {
      if (b->z1 - b->z0 > 2.2 * std::min(b->x1 - b->x0, b->y1 - b->y0) && std::max(b->x1 - b->x0, b->y1 - b->y0) < 1.2 * (b->z1 - b->z0)) continue;  // upright
      GProp_GProps solid;
      BRepGProp::VolumeProperties(document.worldShape(o), solid);
      p.slanted = kind == "sloped_beam" || std::abs(solid.Mass()) < 0.9 * (b->x1 - b->x0) * (b->y1 - b->y0) * (b->z1 - b->z0);
      p.receives = !attr(o, document, "beam_support").empty();
      p.overhang = attr(o, document, "overhang");
      members.push_back(p);
    }
  }
  double ground = 1e300;  // the lowest foot of a column
  for (const auto& p : posts)
    if (p.kind != "roof_post") ground = std::min(ground, p.box.z0);
  const auto upperFloor = [&](double z) { return ground < 1e299 && z > ground + 1500; };
  // ---- runs
  struct Run {
    std::string kind, name;
    std::vector<std::string> pieces;
    bool alongX = true;
    double line = 0, a = 0, b = 0, top = 0, bottom = 0, width = 0, depth = 0;
    std::vector<double> sup;          // support positions along the run
    std::vector<int> bearer;          // the run under each support (-1: ground / unknown)
    std::vector<double> bearerAt;     // where on that run
    std::vector<const char*> heldBy;  // lane structbase2: BeamSpanForces::heldBy
    std::string noSupport;
    std::string shortPosts;           // lane beamend1: the columns under it whose heads stop short of it, no support
    struct Seat {
      double at = 0, gap = 0, capacityN = 0;
      std::string product, source, column;
    };
    std::vector<Seat> seats;          // base500: such a column with a 受け金物 the person gave: a support, its force compared
    bool slanted = false;
    double rise = 0;                  // lane structfig1: of a 登り梁 that is worked out (BeamSpanForces::rise)
    bool reaching = false, onTips = false;  // lane wallsfirst3: a 跳ね出し梁; the beam across the tips of those
    int before = -1, after = -1;      // lane sheetfix1: the run whose end touches this one's start / end (cut at a change of section)
    Loads roofLoad;                   // N at positions along the run (the roof / ceiling cells it gets)
    double roofN = 0, ceilN = 0;
    Loads wallLoad;                   // lane beamgap2: N at positions along the run, of the walls taken place by place
    std::map<std::string, std::vector<double>> wallUnknown;  // what such a wall lacks -> where on the run
    Loads postLoad;                   // lane structload1: the 小屋束 standing on it, their own weight
    Loads deckLoad;                   // lane structload1: a balcony's live load as for the stresses (the たわみ takes its own)
    Loads snowLoad;                   // lane member1: S (令第86条), N at positions along the run
  };
  std::vector<Run> runs;
  {
    std::map<std::tuple<bool, long long, long long, std::string>, std::vector<const Piece*>> groups;
    for (const auto& m : members) {
      const double cross = m.alongX ? m.box.cy() : m.box.cx();
      // Lane houses6b (D-1): places on the half of a step (2,730 = 136.5 × 20) read again a hair off do not change group.
      groups[{m.alongX, std::llround((cross + 0.01) / 20.0), std::llround((m.box.z1 + 0.01) / 10.0), m.kind}].push_back(&m);
    }
    for (auto& [key, list] : groups) {
      std::sort(list.begin(), list.end(), [&](const Piece* x, const Piece* y) {
        return (std::get<0>(key) ? x->box.x0 : x->box.y0) < (std::get<0>(key) ? y->box.x0 : y->box.y0);
      });
      Run cur;
      bool open = false;
      const auto close = [&] {
        if (open) runs.push_back(cur);
        open = false;
      };
      // Lane sheetfix1 (A-1): short pieces between crossing beams of the same height (床小梁 between 大梁) are beams of their
      // own: the run ends where a beam across, in one piece past this line on both sides, passes the joint. A joint in the
      // open (継手) with one section goes on as one run.
      const auto crossed = [&](const Piece& p, double line, double joint) {
        return std::any_of(members.begin(), members.end(), [&](const Piece& q) {
          // Lane beamend1: or of another height, where the joint is within its body (two lowered floors' beams on both sides of one beam: each
          // hangs on it, and as one run their loads went past it).
          const bool within = p.box.z1 > q.box.z0 + 10 && p.box.z1 < q.box.z1;
          if (q.kind == "sloped_beam" || q.alongX == p.alongX || (std::abs(q.box.z1 - p.box.z1) > 80 && !within)) return false;
          const double at = q.alongX ? q.box.cy() : q.box.cx(), half = (q.alongX ? q.box.y1 - q.box.y0 : q.box.x1 - q.box.x0) / 2;
          const double from = q.alongX ? q.box.x0 : q.box.y0, to = q.alongX ? q.box.x1 : q.box.y1;
          return std::abs(at - joint) <= half + 20 && from < line - 100 && to > line + 100;
        });
      };
      int touching = -1;
      for (const Piece* p : list) {
        const double s = p->alongX ? p->box.x0 : p->box.y0, e = p->alongX ? p->box.x1 : p->box.y1;
        const double w = std::round((p->alongX ? p->box.y1 - p->box.y0 : p->box.x1 - p->box.x0) * 100) / 100, h = std::round((p->box.z1 - p->box.z0) * 100) / 100;
        if (open && (s > cur.b + 20 || p->kind == "sloped_beam")) close();  // lane structfig1: a 登り梁 on each side of the 棟 is its own beam
        else if (open) {
          const bool other = std::abs(w - cur.width) > 0.5 || std::abs(h - cur.depth) > 0.5;
          if (other || crossed(*p, cur.line, (cur.b + s) / 2)) {
            const bool ends = other && !crossed(*p, cur.line, (cur.b + s) / 2);
            close();
            if (ends) touching = static_cast<int>(runs.size()) - 1;
          }
        }
        if (!open) {
          cur = Run{};
          cur.kind = p->kind;
          cur.alongX = p->alongX;
          cur.line = p->alongX ? p->box.cy() : p->box.cx();
          cur.a = s;
          cur.b = e;
          cur.top = p->box.z1;
          cur.bottom = p->box.z0;
          cur.width = w;
          cur.depth = h;
          cur.name = p->name;
          if (touching >= 0) {
            runs[static_cast<std::size_t>(touching)].after = static_cast<int>(runs.size());
            cur.before = touching;
            touching = -1;
          }
          open = true;
        } else {
          cur.b = std::max(cur.b, e);
          cur.top = std::max(cur.top, p->box.z1);
          cur.bottom = std::min(cur.bottom, p->box.z0);
        }
        cur.pieces.push_back(p->id);
        cur.slanted = cur.slanted || p->slanted;
        cur.reaching = cur.reaching || p->overhang == "cantilever";
        cur.onTips = cur.onTips || p->overhang == "carried";
      }
      close();
    }
  }
  if (runs.empty()) {
    return json{{"beams", json::array()}, {"counts", {{"within", 0}, {"over", 0}, {"not_evaluated", 0}}}, {"by_kind", json::object()},
                {"by_storey", json::object()}, {"assumptions", assumptions}, {"basis", timberStrengthBasis()}, {"notice", notice}}.dump();
  }
  // ---- supports
  // Lane beams3: a 母屋・棟木's end may rest on a hip or valley rafter (a hip roof's purlins end on its hips), which the
  // frame has no 束 under: the end is a support. The rafters themselves are not checked (the reaction goes to them).
  struct RafterShape {
    Box box;
    TopoDS_Shape shape;
  };
  std::vector<RafterShape> hipRafters;
  for (const auto& o : document.objects()) {
    const std::string kind = attr(o, document, "kind");
    if (kind.size() > 7 && kind.compare(kind.size() - 7, 7, "_rafter") == 0)
      if (const auto b = boxOf(document, o)) hipRafters.push_back({*b, document.worldShape(o)});
  }
  // Lane beamgap1: a 登り梁's box is as tall as the roof: only a post that meets the beam itself, with no level beam at its head, holds it.
  const auto holdsSloped = [&](const Piece& p, const Run& r) {
    for (const Run& q : runs) {
      const double along = q.alongX ? p.box.cx() : p.box.cy(), cross = q.alongX ? p.box.cy() : p.box.cx();
      if (!q.slanted && std::abs(cross - q.line) <= std::max(60.0, q.width / 2 + 40) && along >= q.a - 60 && along <= q.b + 60 && p.box.z1 >= q.bottom - 60 && p.box.z1 <= q.top + 60) return false;
    }
    const Object* post = document.find(p.id);
    for (const auto& id : r.pieces)
      try {
        const Object* beam = document.find(id);
        if (!post || !beam) continue;
        BRepExtrema_DistShapeShape apart(document.worldShape(*post), document.worldShape(*beam));
        if (apart.IsDone() && apart.Value() <= 30) return true;
      } catch (const Standard_Failure&) {
        return true;
      }
    return false;
  };
  // what holds a post's foot: a run whose top is at the foot and which the post stands on
  const auto bearerOf = [&](const Piece& p, int self, std::vector<const Piece*>& adrift) {
    int bearer = -1;
    double bearerAt = 0;
    const Piece* foot = &p;  // lane beamgap1: a post right on another post's head: that one's foot is asked
    for (int step = 0; step < 8 && foot && bearer < 0; ++step) {
      const Box& f = foot->box;
      for (std::size_t j = 0; j < runs.size(); ++j) {
        if (static_cast<int>(j) == self) continue;
        const Run& q = runs[j];
        if (q.slanted || std::abs(q.top - f.z0) > 80) continue;
        const double qAt = q.alongX ? f.cx() : f.cy(), qLine = q.alongX ? f.cy() : f.cx();
        if (std::abs(qLine - q.line) > std::max(60.0, q.width / 2 + 40) || qAt < q.a - 60 || qAt > q.b + 60) continue;
        bearer = static_cast<int>(j);
        bearerAt = qAt;
        break;
      }
      if (bearer >= 0 || ground > 1e299 || f.z0 <= ground + 600) break;  // on a beam, or down on the 土台
      const Piece* under = nullptr;
      for (const auto& q : posts)
        if (q.id != foot->id && q.box.z0 < f.z0 - 20 && q.box.z1 >= f.z0 - 80 && std::abs(q.box.cx() - f.cx()) <= 100 && std::abs(q.box.cy() - f.cy()) <= 100) under = &q;
      if (!under) adrift.push_back(foot);
      foot = under;
    }
    return std::make_pair(bearer, bearerAt);
  };
  // Lane beamend1 (codereview13): what holds a beam is read by the members themselves, not by the runs made of them. Two beams of two
  // lowered rooms that meet at the line of the beam between them are one run, and each only ends at that beam's side.
  std::map<std::string, const Piece*> memberOf;
  for (const auto& p : members) memberOf[p.id] = &p;
  struct Under {
    double from = 0, to = 0;  // along the member that lies under
    bool through = false;     // past the beam on both sides
  };
  const auto from = [](const Piece& p) { return p.alongX ? p.box.x0 : p.box.y0; };
  const auto to = [](const Piece& p) { return p.alongX ? p.box.x1 : p.box.y1; };
  // A column at that place with its head at that height (10 mm).
  const auto headAt = [&](double x, double y, double z) {
    return std::any_of(posts.begin(), posts.end(), [&](const Piece& p) {
      return std::abs(p.box.cx() - x) <= 60 && std::abs(p.box.cy() - y) <= 60 && std::abs(p.box.z1 - z) <= 10 && p.box.z0 < z - 20;
    });
  };
  // The members of q that r lies on: a top at r's foot (10 mm) and half r's width or more on it; or up into r (80 mm, 渡りあご) by one member that
  // runs on past r on both sides, or by a 受け梁 of the frame that ends there over its own column.
  const auto liesOn = [&](const Run& r, const Run& q) {
    std::vector<Under> list;
    for (const auto& id : q.pieces) {
      const Piece& p = *memberOf.at(id);
      const double into = p.box.z1 - r.bottom, s = from(p), e = to(p), half = r.width / 2;
      const bool through = s < r.line - half - 20 && e > r.line + half + 20;
      const bool on = std::min(e, r.line + half) - std::max(s, r.line - half) >= half - 1;
      const bool ends = p.receives && on && headAt(q.alongX ? r.line : q.line, q.alongX ? q.line : r.line, p.box.z0);
      if ((std::abs(into) <= 10 && on) || (into > 0 && into <= 80.01 && (through || ends))) list.push_back({s, e, through});
    }
    return list;
  };
  // A head below r's foot: at the foot of a deeper beam of the same height beside r there (the frame lets a column down to the lowest beam over
  // it): r is held through that joint, told as 要確認. 1; at the foot of a lower beam that comes to r's side: 2; else 0.
  const auto headBeside = [&](const Piece& post, const Run& r, double at) {
    int kindAt = 0;
    for (const Piece& g : members) {
      if (g.slanted || std::abs(g.box.z0 - post.box.z1) > 10 || g.box.z0 > r.bottom - 10) continue;
      const double x = r.alongX ? at : r.line, y = r.alongX ? r.line : at, reach = r.width / 2 + 20;
      if (x < g.box.x0 - reach || x > g.box.x1 + reach || y < g.box.y0 - reach || y > g.box.y1 + reach) continue;
      if (std::abs(g.box.z1 - r.top) <= 10) return 1;
      if (g.alongX != r.alongX && g.box.z1 > r.bottom + 10 && g.box.z1 < r.top - 10) kindAt = 2;
    }
    return kindAt;
  };
  const auto placeOf = [&](const Run& r, double at) { return "X " + num(r.alongX ? at : r.line, 0) + "・Y " + num(r.alongX ? r.line : at, 0); };
  std::vector<std::vector<std::pair<double, double>>> shortHeads(runs.size());  // per run: where, and how far below its foot
  std::vector<std::pair<std::size_t, std::size_t>> beside;                      // a beam at r's foot that stops at its side
  std::vector<std::string> apartFrom, throughJoint;                             // told: a 受け梁 that does not touch; a head at the deeper beam's foot
  // base500: the 受け金物 given to a column (set_frame_joints, use beam_seat).
  const json jointInput = construction::frameJointsInput(document);
  const json jointRows = jointInput.at("members").empty() ? json::array() : construction::jointSpecs(document);
  std::set<std::string> sharedSeats;  // lane codereview14: a column copied with its number: whose the hardware is cannot be told
  const auto seatOf = [&](const Piece& p) -> std::optional<json> {
    const Object* o = jointInput.at("members").empty() ? nullptr : document.find(p.id);
    if (!o) return std::nullopt;
    const auto c = construction::jointChoice(jointRows, jointInput, construction::columnJointKey(document, jointInput, *o), p.kind, "beam_seat");
    if (!c)
      if (const int more = construction::columnsSharingSeat(document, jointInput, *o); more > 0) sharedSeats.insert(construction::memberJointKey(*o));
    return c && c->problem.empty() ? std::optional<json>(c->input) : std::nullopt;
  };
  std::vector<const Piece*> adrift;  // lane beamgap1: the posts of the upper floors that hold a beam up and stand on nothing
  std::vector<std::vector<std::tuple<double, int, double, int>>> allFound(runs.size());
  for (std::size_t i = 0; i < runs.size(); ++i) {
    Run& r = runs[i];
    auto& found = allFound[i];  // position, bearer, bearer position, 0 a post (-1: one that goes on up) / 1 a beam / 2 a beam it lies on (a post wins at one place)
    const auto lineOf = [&](const Box& b) { return r.alongX ? b.cy() : b.cx(); };
    const auto alongOf = [&](const Box& b) { return r.alongX ? b.cx() : b.cy(); };
    for (const auto& p : posts) {
      if (std::abs(lineOf(p.box) - r.line) > std::max(60.0, r.width / 2 + 40)) continue;
      const double at = alongOf(p.box);
      if (at < r.a - 60 || at > r.b + 60) continue;
      const bool under = p.box.z1 >= r.bottom - 60 && p.box.z1 <= r.top + 60 && p.box.z0 < r.bottom - 20;
      const bool through = p.box.z0 < r.bottom - 20 && p.box.z1 > r.top + 20;
      if (const double gap = r.bottom - p.box.z1; r.kind != "sloped_beam" && !r.slanted && gap > 10.01 && p.box.z0 < r.bottom - 20) {  // lane beamend1
        const int head = headBeside(p, r, at);
        if (under && head == 1)
          throughJoint.push_back(placeOf(r, at) + "（" + num(gap, 0) + " mm）");
        else {
          const auto seat = gap <= 400 ? seatOf(p) : std::nullopt;
          if (!seat) {
            if (under || head == 2) shortHeads[i].emplace_back(at, gap);
            continue;
          }
          r.seats.push_back({at, gap, seat->at("capacity_kn").get<double>() * 1000, seat->value("product", std::string()), seat->value("source", std::string()), p.id});
          const auto [seatBearer, seatBearerAt] = bearerOf(p, static_cast<int>(i), adrift);
          found.emplace_back(at, seatBearer, seatBearerAt, 0);
          continue;
        }
      }
      if (!under && !through) continue;
      if (r.kind == "sloped_beam" && !holdsSloped(p, r)) continue;
      const auto [bearer, bearerAt] = bearerOf(p, static_cast<int>(i), adrift);
      found.emplace_back(at, bearer, bearerAt, through ? -1 : 0);
    }
    for (std::size_t j = 0; j < runs.size(); ++j) {
      if (j == i) continue;
      const Run& q = runs[j];
      if (r.kind == "sloped_beam" || q.slanted || q.alongX == r.alongX) continue;  // (a slanted one is no support: the longer span)
      if (r.line < q.a - 60 || r.line > q.b + 60) continue;  // q does not reach this run's line
      if (q.line < r.a - 60 || q.line > r.b + 60) continue;
      // This run lies on q: q's top is at its foot; or up into it (渡りあご) where q runs on past it on both sides. (Lane gable2: a beam of
      // a lowered floor ends at this one's side with its top a little over this one's foot, or passes under it: it holds nothing.)
      if (!liesOn(r, q).empty())
        found.emplace_back(q.line, static_cast<int>(j), r.line, 2);
      // Lane wallsfirst3: the beam across the tips of the 跳ね出し梁 lies on them, and holds none of them up. Read by the corners'
      // rule below each of them had a support at its tip, the beam there none: a cantilever was 「以内」 as a beam on two supports.
      else if (r.reaching && q.onTips && std::abs(q.top - r.top) <= 80) continue;
      else if (r.onTips && q.reaching && std::abs(q.top - r.top) <= 80)
        found.emplace_back(q.line, static_cast<int>(j), r.line, 1);
      // Lane beams3: where q ends at this run's line too (a corner: each would hold the other up, a loop) only the shorter run
      // rests on the longer (a balcony's front beam on the tips of the beams that reach out to it; the column is the support
      // of the corner of two beams as long as each other).
      else if (std::abs(q.top - r.top) <= 80 && (std::abs(q.line - r.a) <= q.width / 2 + 60 || std::abs(q.line - r.b) <= q.width / 2 + 60) &&
               (!(std::abs(r.line - q.a) <= r.width / 2 + 60 || std::abs(r.line - q.b) <= r.width / 2 + 60) || r.b - r.a < q.b - q.a - 1))  // butts into q
        found.emplace_back(q.line, static_cast<int>(j), r.line, 1);
      else if (std::abs(q.top - r.bottom) <= 10)
        beside.emplace_back(i, j);
      for (const auto& id : q.pieces)
        if (const Piece& p = *memberOf.at(id); p.receives && p.box.z1 < r.bottom - 10 && p.box.z1 >= r.bottom - 80 && r.line >= from(p) - 10 && r.line <= to(p) + 10 &&
                                               headAt(q.alongX ? r.line : q.line, q.alongX ? q.line : r.line, p.box.z0))
          apartFrom.push_back(placeOf(r, q.line) + "（" + num(r.bottom - p.box.z1, 0) + " mm）");
    }
    if ((r.kind == "purlin" || r.kind == "ridge") && !hipRafters.empty())
      for (const double end : {r.a, r.b}) {
        bool held = false;
        for (const auto& [at, bearer, bearerAt, kindOf] : found) held = held || std::abs(at - end) <= 150;
        if (held) continue;
        const double zc = (r.top + r.bottom) / 2, px = r.alongX ? end : r.line, py = r.alongX ? r.line : end;
        for (std::size_t n = 0; n < hipRafters.size(); ++n) {
          const RafterShape& h = hipRafters[n];
          if (px < h.box.x0 - 120 || px > h.box.x1 + 120 || py < h.box.y0 - 120 || py > h.box.y1 + 120 || zc < h.box.z0 - 120 || zc > h.box.z1 + 120) continue;
          try {
            BRepExtrema_DistShapeShape dist(BRepBuilderAPI_MakeVertex(gp_Pnt(px, py, zc)).Vertex(), h.shape);
            if (dist.IsDone() && dist.Value() <= std::max(60.0, r.width / 2 + 30)) {
              found.emplace_back(end, -2 - static_cast<int>(n), 0.0, 1);  // lane beamgap3: which one holds it
              break;
            }
          } catch (const Standard_Failure&) {
          }
        }
      }
    std::sort(found.begin(), found.end());
  }
  const auto settle = [&](std::size_t i) {
    Run& r = runs[i];
    r.sup.clear(), r.bearer.clear(), r.bearerAt.clear(), r.heldBy.clear();
    std::vector<bool> fromPost;
    const auto held = [](int kindOf, int bearer) { return kindOf < 0 ? "through" : kindOf == 0 ? "post" : bearer >= 0 ? "beam" : ""; };
    const auto& found = allFound[i];
    for (const auto& [at, bearer, bearerAt, kindOf] : found) {
      if (!r.sup.empty() && at - r.sup.back() < 60) {
        // one place, two supports: the post holds it up (a corner where two beams butt each other stands on its column)
        if (kindOf < 0 || (kindOf == 0 && !fromPost.back())) r.heldBy.back() = held(kindOf, bearer);
        if (kindOf <= 0 && !fromPost.back()) r.bearer.back() = bearer, r.bearerAt.back() = bearerAt, fromPost.back() = true;
        else if (kindOf <= 0 && fromPost.back() && r.bearer.back() < 0 && bearer >= 0) r.bearer.back() = bearer, r.bearerAt.back() = bearerAt;
        continue;
      }
      fromPost.push_back(kindOf <= 0);
      r.heldBy.push_back(held(kindOf, bearer));
      r.sup.push_back(at);
      r.bearer.push_back(bearer);
      r.bearerAt.push_back(bearerAt);
    }
  };
  for (std::size_t i = 0; i < runs.size(); ++i) settle(i);
  // Lane structverify3: a corner of two beams with no column under it, out past the columns (a 跳ね出し): the one that reaches out there from two columns
  // of its own holds the other's end, whichever is the longer (as long as each other: neither did, and the front's load at the corner was in the next
  // beam alone).
  for (std::size_t i = 0; i < runs.size(); ++i)
    for (std::size_t j = 0; j < runs.size(); ++j) {
      const Run &r = runs[i], &q = runs[j];  // may q hold r's end?
      if (r.slanted || q.slanted || r.kind == "sloped_beam" || q.kind == "sloped_beam" || r.alongX == q.alongX || std::abs(q.top - r.top) > 80) continue;
      const auto endAt = [](const Run& one, const Run& two) { return std::abs(one.line - two.a) <= one.width / 2 + 60 || std::abs(one.line - two.b) <= one.width / 2 + 60; };
      if (!endAt(q, r) || !endAt(r, q)) continue;
      const auto posts2 = [&](std::size_t k, double place) {  // its own columns: how many, how far past the last of them the place is, and is one there
        int held = 0;
        bool there = false;
        double lo = 1e300, hi = -1e300;
        for (const auto& [at, bearer, bearerAt, kindOf] : allFound[k]) {
          if (bearer <= -2 && std::abs(at - place) <= 150) there = true;  // a hip rafter holds both there
          if (kindOf > 0) continue;
          ++held, lo = std::min(lo, at), hi = std::max(hi, at), there = there || std::abs(at - place) <= 150;
        }
        return std::tuple{held, held == 0 ? 0.0 : std::max(lo - place, place - hi), there};
      };
      const auto [own, ownOut, ownThere] = posts2(i, q.line);
      const auto [theirs, out, there] = posts2(j, r.line);
      if (ownThere || there || own >= 2 || theirs < 2 || out <= 60 || out > 1000) continue;
      const auto drop = [](auto& list, std::size_t bearer, double place) {
        list.erase(std::remove_if(list.begin(), list.end(), [&](const auto& f) { return std::get<1>(f) == static_cast<int>(bearer) && std::get<3>(f) == 1 && std::abs(std::get<0>(f) - place) <= 150; }), list.end());
      };
      drop(allFound[j], i, r.line), drop(allFound[i], j, q.line);
      allFound[i].emplace_back(q.line, static_cast<int>(j), r.line, 1);
      std::sort(allFound[i].begin(), allFound[i].end());
      settle(i), settle(j);
    }
  // Lane structfig1 (structverify2 2・4): a beam `i` that ends at beam `q`'s side was held by it, whatever held q. Where q is not held at two places (a
  // balcony's front beam on the tips of the beams that reach out), or goes out more than 1,000 mm to that place while i stands on its own posts and
  // comes nearer (a porch's corner), it is i's tip that holds q.
  {
    const std::vector<Run> before = runs;
    for (std::size_t i = 0; i < runs.size(); ++i) {
      const Run& r = before[i];
      if (r.slanted || r.kind == "sloped_beam") continue;
      auto& mine = allFound[i];
      for (std::size_t n = 0; n < mine.size(); ++n) {
        const auto [at, bearer, bearerAt, kindOf] = mine[n];
        if (kindOf != 1 || bearer < 0) continue;
        const Run& q = before[static_cast<std::size_t>(bearer)];
        const auto past = [](const Run& beam, double place, int but, int& held) {  // how far out of its own supports the place is
          double lo = 1e300, hi = -1e300;
          held = 0;
          for (std::size_t s = 0; s < beam.sup.size(); ++s)
            if (beam.bearer[s] != but) ++held, lo = std::min(lo, beam.sup[s]), hi = std::max(hi, beam.sup[s]);
          return held == 0 ? 1e300 : std::max({0.0, lo - place, place - hi});
        };
        int own = 0, theirs = 0;
        const double out = past(r, at, bearer, own), far = past(q, r.line, static_cast<int>(i), theirs);
        // Lane structverify3: a place of q on another beam's tip holds q no better than this one does (the front beam of a 跳ね出し on the side beams' tips
        // is held by every beam that reaches out to it, not they by it).
        for (std::size_t s = 0; s < q.sup.size(); ++s)
          if (const int k = q.bearer[s]; k >= 0 && k != static_cast<int>(i)) {
            int its = 0;
            if (const double reach = past(before[static_cast<std::size_t>(k)], q.line, bearer, its); its >= 2 && reach > 60 && reach < 1e299) --theirs;
          }
        if (own < 2 || out <= 60 || out > 1000 || !(theirs < 2 || (far > 1000 && out < far / 2))) continue;
        allFound[static_cast<std::size_t>(bearer)].emplace_back(r.line, static_cast<int>(i), at, 1);
        std::sort(allFound[static_cast<std::size_t>(bearer)].begin(), allFound[static_cast<std::size_t>(bearer)].end());
        mine.erase(mine.begin() + static_cast<std::ptrdiff_t>(n--));
        settle(i), settle(static_cast<std::size_t>(bearer));
      }
    }
  }
  // Lane gable2: a beam under this one holds it only when it is held at two places itself, this one not counted (else it may hang on this one).
  std::vector<std::pair<std::size_t, int>> unheldUnder;
  for (bool changed = true; changed;) {
    changed = false;
    for (std::size_t i = 0; i < runs.size(); ++i) {
      const auto unheld = [&](const std::tuple<double, int, double, int>& f) {
        if (std::get<3>(f) != 2) return false;
        const Run& q = runs[static_cast<std::size_t>(std::get<1>(f))];
        // Lane beamend1: a member that ends under this one is held by its own supports: at a joint the other side does not hold it.
        const auto under = liesOn(runs[i], q);
        return std::none_of(under.begin(), under.end(), [&](const Under& u) {
          int held = 0;
          for (std::size_t n = 0; n < q.sup.size(); ++n) held += q.bearer[n] != static_cast<int>(i) && (u.through || (q.sup[n] > u.from - 60 && q.sup[n] < u.to + 60));
          return held >= 2;
        });
      };
      auto& found = allFound[i];
      const auto kept = std::stable_partition(found.begin(), found.end(), [&](const auto& f) { return !unheld(f); });
      if (kept == found.end()) continue;
      for (auto it = kept; it != found.end(); ++it) unheldUnder.emplace_back(i, std::get<1>(*it));
      found.erase(kept, found.end());
      settle(i);
      changed = true;
    }
  }
  for (const auto& [i, j] : beside)  // lane beamend1: not held itself, it may hang on that one: its load there is not known
    if (std::count_if(runs[j].bearer.begin(), runs[j].bearer.end(), [&](int b) { return b != static_cast<int>(i); }) < 2) unheldUnder.emplace_back(i, static_cast<int>(j));
  // Lane sheetfix1 (A-1): where a run was cut only because the section changes (no beam across), the end away from a post
  // hangs on the other piece's end near its post (a 継手 past a column): that end is held there, its load on that piece's
  // nearest support.
  const std::vector<Run> asFound = runs;
  const auto endHeld = [&](const Run& r, bool atEnd) {
    return !r.sup.empty() && (atEnd ? r.b - r.sup.back() : r.sup.front() - r.a) <= 300;
  };
  for (Run& r : runs)
    for (const bool atEnd : {false, true}) {
      const int beside = atEnd ? r.after : r.before;
      if (beside < 0) continue;
      const Run& self = asFound[static_cast<std::size_t>(&r - runs.data())];
      const Run& other = asFound[static_cast<std::size_t>(beside)];
      if (endHeld(self, atEnd) || !endHeld(other, !atEnd)) continue;
      const double at = atEnd ? r.b : r.a, on = atEnd ? other.sup.front() : other.sup.back();
      r.sup.insert(atEnd ? r.sup.end() : r.sup.begin(), at);
      r.bearer.insert(atEnd ? r.bearer.end() : r.bearer.begin(), beside);
      r.bearerAt.insert(atEnd ? r.bearerAt.end() : r.bearerAt.begin(), on);
      r.heldBy.insert(atEnd ? r.heldBy.end() : r.heldBy.begin(), "beam");
    }
  std::set<ObjectId> postsWeighed;
  if (frameWeight)  // lane structload1: a 小屋束's own weight, on the beam under its foot (the columns' check and the building's weight have it)
    for (const auto& p : posts) {
      const Object* o = p.kind == "roof_post" ? document.find(p.id) : nullptr;
      if (!o) continue;
      std::vector<const Piece*> none;
      if (const auto [on, at] = bearerOf(p, -1, none); on >= 0) {
        Run& r = runs[static_cast<std::size_t>(on)];
        r.postLoad.emplace_back(at - r.a, geom::volume(document.worldShape(*o)) / 1e9 * *frameWeight);
        postsWeighed.insert(o->id);
      }
    }
  for (std::size_t i = 0; i < runs.size(); ++i)  // lane beamend1: the columns that stop short, where nothing else holds the beam
    for (const auto& [at, gap] : shortHeads[i])
      if (Run& r = runs[i]; std::none_of(r.sup.begin(), r.sup.end(), [&](double s) { return std::abs(s - at) <= 150; }))
        r.shortPosts += (r.shortPosts.empty() ? "" : "、") + placeOf(r, at) + "（" + num(gap, 0) + " mm 下）";
  for (Run& r : runs) {
    if (r.shortPosts.empty()) continue;
    r.shortPosts = "柱の頭がこの梁の下端まで届いていません：" + r.shortPosts + "。支えに数えていません（柱を伸ばすか、柱を選んで属性パネルの「柱の頭の受け金物」に製品・資料・許容耐力を入れます）";
  }
  // Lane structfig1: a 登り梁 along X or Y that lies on two level beams or posts at least, with nothing on it but the roof, is worked out by its
  // plan: upright loads and upright reactions, no thrust (the 棟木 is held up by its own posts). The others stay as they were: not read.
  const UndrawnWalls undrawnWalls(document);
  const RoofsRead& roofs = undrawnWalls.roofs();  // lane beamgap3: those reshaped by hand too
  const std::vector<construction::RoofFit>& fitted = roofs.fitted;
  std::map<std::pair<std::size_t, std::size_t>, std::vector<std::size_t>> slopedOf;  // roof, plane -> its 登り梁, by their lines
  {
    std::map<std::pair<std::size_t, std::size_t>, bool> whole;
    const auto slopedMeets = [&](const Run& one, const Run& other) {
      for (const auto& a : one.pieces)
        for (const auto& b : other.pieces) {
          const Box &p = memberOf.at(a)->box, &q = memberOf.at(b)->box;
          if (p.x0 > q.x1 + 30 || q.x0 > p.x1 + 30 || p.y0 > q.y1 + 30 || q.y0 > p.y1 + 30 || p.z0 > q.z1 + 30 || q.z0 > p.z1 + 30) continue;
          try {
            const Object *first = document.find(a), *second = document.find(b);
            if (!first || !second) return true;
            BRepExtrema_DistShapeShape apart(document.worldShape(*first), document.worldShape(*second));
            if (!apart.IsDone() || apart.Value() <= 30) return true;
          } catch (const Standard_Failure&) {
            return true;
          }
        }
      return false;
    };
    for (std::size_t i = 0; i < runs.size(); ++i) {
      Run& r = runs[i];
      if (r.kind != "sloped_beam") continue;
      const Object* o = document.find(r.pieces.front());
      const auto expanded = o ? construction::frameMemberObject(document, *o) : std::nullopt;
      const Object* part = expanded ? &*expanded : o;
      const auto* line = part ? std::get_if<LinearMember>(&part->recipe.base) : nullptr;
      if (!line || line->section.kind != geom::Section::Kind::Rectangle || std::abs(line->roll) > 1e-6) continue;
      const gp_Trsf world = document.parentTransform(*o) * part->transform;
      const gp_Pnt p = line->start.Transformed(world), q = line->end.Transformed(world);
      const double along = r.alongX ? q.X() - p.X() : q.Y() - p.Y(), across = r.alongX ? q.Y() - p.Y() : q.X() - p.X();
      if (std::abs(along) < 300 || std::abs(across) > 1 || std::abs(r.width - line->section.width) > 1) continue;  // (askew in plan)
      const double rise = (q.Z() - p.Z()) / along;
      if (std::abs(rise) < 1e-4 || std::abs(rise) > 2) continue;
      const double depth = line->section.depth, upright = depth * std::sqrt(1 + rise * rise);
      const auto topAt = [&](double at) { return r.top - std::abs(rise) * (rise > 0 ? r.b - at : at - r.a); };
      // the plane of the roof it is under
      std::optional<std::pair<std::size_t, std::size_t>> under;
      const double middle = (r.a + r.b) / 2, mx = r.alongX ? middle : r.line, my = r.alongX ? r.line : middle;
      // (lane topublic: the one right under the roof's edge, a けらば with no 出, is under it by half its width)
      const auto planeOver = [&](const construction::RoofFit& roof) {
        int k = roof.planeAt(mx, my);
        for (const double by : {-r.width / 2, r.width / 2})
          if (k < 0) k = roof.planeAt(mx + (r.alongX ? 0 : by), my + (r.alongX ? by : 0));
        return k;
      };
      for (std::size_t n = 0; n < fitted.size() && !under; ++n)
        if (const int k = planeOver(fitted[n]); k >= 0) {
          const auto& plane = fitted[n].planes[static_cast<std::size_t>(k)];
          if (std::abs((r.alongX ? plane.a : plane.b) - rise) < 0.02 && std::abs(r.alongX ? plane.b : plane.a) < 0.02 && std::abs(plane.z(mx, my) - topAt(middle)) < 300)
            under = {n, static_cast<std::size_t>(k)};
        }
      if (!under) continue;
      whole.emplace(*under, true);
      std::vector<std::tuple<double, int, double, int>> held;
      for (const auto& f : allFound[i])
        if (std::get<3>(f) <= 0) held.push_back(f);  // posts that meet it (holdsSloped)
      bool clear = true;
      std::vector<std::pair<double, std::size_t>> beside2;
      for (std::size_t j = 0; j < runs.size() && clear; ++j) {
        const Run& u = runs[j];
        if (j == i || !slopedMeets(r, u)) continue;
        if (u.kind == "sloped_beam") continue;  // (the one over the 棟: each on the 棟木)
        if (u.slanted) clear = false;
        else if (u.alongX == r.alongX) {  // along it: a tie that ends at the 桁 it lies on, or the 登り梁 lies along a beam
          const double at = rise > 0 ? r.b - (r.top - u.top - upright) / rise : r.a + (r.top - u.top - upright) / -rise;  // where its foot is as high as that one's top
          beside2.emplace_back(at, j);
        } else {
          const double at = u.line, foot = topAt(at) - upright;
          int own = 0;
          for (const int b : u.bearer) own += b != static_cast<int>(i);
          if (u.bottom > foot + upright / 2 || own < 2) clear = false;  // it lies on the 登り梁, or may hang on it
          else if (at < r.a - 60 || at > r.b + 60 || r.line < u.a - 60 || r.line > u.b + 60) clear = false;
          else held.emplace_back(std::clamp(at, r.a, r.b), static_cast<int>(j), r.line, 1);
        }
      }
      allFound[i] = held;
      std::sort(allFound[i].begin(), allFound[i].end());
      settle(i);
      for (const auto& [at, j] : beside2) {
        const bool near = std::any_of(r.sup.begin(), r.sup.end(), [&](double s) {
          return std::abs(s - at) <= 600 && std::any_of(runs[j].sup.begin(), runs[j].sup.end(), [&](double t) { return std::abs(t - s) <= 150; });
        });
        clear = clear && near;  // (touched beside the support: nothing of the roof goes there)
      }
      if (!clear || r.sup.size() < 2 || r.sup.front() - r.a > kEndMm || r.b - r.sup.back() > kEndMm) {
        whole[*under] = false;
        continue;
      }
      r.rise = rise, r.depth = depth;
      slopedOf[*under].push_back(i);
    }
    // 垂木・隅木・谷木 in the plane take its roof somewhere else.
    for (const auto& o : document.objects()) {
      const std::string kind = attr(o, document, "kind");
      if (kind.size() < 6 || kind.compare(kind.size() - 6, 6, "rafter") != 0) continue;
      const auto b = boxOf(document, o);
      if (!b) continue;
      for (auto& [key, ok] : whole)
        if (const auto& roof = fitted[key.first]; roof.planeAt(b->cx(), b->cy()) == static_cast<int>(key.second) &&
                                                  std::abs(roof.planes[key.second].z(b->cx(), b->cy()) - (b->z0 + b->z1) / 2) < 400) ok = false;
    }
    for (const auto& [key, ok] : whole) {
      if (ok) continue;
      for (const std::size_t i : slopedOf[key]) runs[i].rise = 0;
      slopedOf.erase(key);
    }
    for (auto& [key, list] : slopedOf) std::sort(list.begin(), list.end(), [&](std::size_t x, std::size_t y) { return runs[x].line < runs[y].line; });
    for (Run& r : runs)
      if (r.kind == "sloped_beam" && r.rise == 0) r.sup.clear(), r.bearer.clear(), r.bearerAt.clear(), r.heldBy.clear();
    if (!slopedOf.empty())
      assumptions.push_back("登り梁は、水平に測った支えの間と、鉛直の荷重・鉛直の反力で見ます（棟木と桁が鉛直に支え、外へ開く力は出ないと見る）。屋根の荷重は両どなりの登り梁と半分ずつ受け、登り梁の端の反力を棟木・桁に集中荷重で載せます。"
                            "勾配の向きの軸の力は、応力度を 2 倍して曲げに足し、せん断は鉛直の力のまま比べます（どちらも安全側）。材は小屋梁の材で見ます");
  }
  // What a 登り梁 takes of the roof at a place (shares::slopedParts): past the last one as a cantilever over it; the next one's relief is not taken here.
  std::map<std::pair<std::size_t, std::size_t>, std::vector<shares::SlopedBar>> slopedBars;
  std::map<std::size_t, std::pair<std::size_t, std::size_t>> planeOf;  // a 登り梁 worked out -> its roof and plane, for the columns (PostAxial.cpp)
  for (const auto& [key, list] : slopedOf)
    for (const std::size_t i : list) slopedBars[key].push_back({static_cast<int>(i), runs[i].alongX, runs[i].line, runs[i].a, runs[i].b}), planeOf[i] = key;
  for (Run& r : runs)
    if (r.rise != 0) continue;
    else if (r.slanted) r.noSupport = "X・Y の方向にまっすぐでない（斜めか、傾いた）梁なので、断面と支えの間が読めません（未対応です。別に計算します）";
    else if (r.sup.size() < 2) r.noSupport = "支えが 2 つ以上見つかりません（柱・束・下の梁で支えられている所が読めません）" + (r.shortPosts.empty() ? "" : "。" + r.shortPosts);
  // ---- the roofs: surface down the rafters to the members above and below (shares::roofParts, the columns' axial force's too), the top ceiling to
  // the nearest member
  const LoadValue ceiling = loadValueFor(document, "ceiling");
  const LoadValue live = loadValueFor(document, "floor_live");
  json readings = json::array();
  for (const auto& part : json::parse(loadInputsReport(document)).value("parts", json::array()))
    if (part.value("from", std::string()) == "reading") readings.push_back(part.value("label", std::string()));
  std::vector<std::string> purlinReadings;
  std::vector<std::vector<std::string>> roofMissing(runs.size());  // per run: the roof/ceiling loads that have no value, all of them
  const auto lacks = [&](int run, const std::string& what) {
    auto& list = roofMissing[static_cast<std::size_t>(run)];
    if (std::find(list.begin(), list.end(), what) == list.end()) list.push_back(what);
  };
  const auto segDistance = [](const Run& r, double x, double y) {
    const double along = r.alongX ? x : y, cross = r.alongX ? y : x;
    const double d = along < r.a ? r.a - along : along > r.b ? along - r.b : 0.0;
    return std::hypot(d, cross - r.line);
  };
  // Lane houses6b (D-1): a cell half way between two members went to the one a rounding made nearer, and the loads were not the
  // same after the file was opened again. Members as near as each other are told apart by their place.
  const auto placedBefore = [](const Run& a, const Run& b) {
    if (a.alongX != b.alongX) return a.alongX;
    if (std::abs(a.line - b.line) > 0.5) return a.line < b.line;
    if (std::abs(a.a - b.a) > 0.5) return a.a < b.a;
    if (std::abs(a.top - b.top) > 0.5) return a.top > b.top;
    return a.kind < b.kind;
  };
  const auto calledAt = [](const Run& r) {  // by its place: the names of the frame's members are not for people
    const std::string kind = r.kind == "purlin" ? "母屋" : r.kind == "ridge" ? "棟木" : r.kind == "sloped_beam" ? "登り梁" : beamRoleName(r.kind);
    return kind + (r.alongX ? "（Y " : "（X ") + num(std::abs(r.line) < 0.5 ? 0.0 : r.line, 0) + "）";
  };
  // Lane beamgap3: a hip / valley rafter hands the ends of the 母屋・棟木 on it to what holds it: the posts and the beams it lies on, the two
  // beside the place by the lever rule. One whose holders are not read leaves the beams there without that load: they are told so.
  struct HipLoad {
    std::size_t run, sup;  // the end that lies on the rafter
    double share, at;      // the part of its reaction, and where on the run that takes it
  };
  std::vector<std::vector<HipLoad>> hipLoads(runs.size());
  struct Holder {
    double t;
    int kind;  // 0 a post, 1 a beam held right there, 2 a beam
    int bearer;
    double at;
  };
  struct HipHold {  // lane structfig1: by hipRafters: its axis in plan (from its middle) and the places that hold it, for the roof that lies on it
    double ux = 0, uy = 0, half = 0;
    std::vector<std::vector<Holder>> places;
    // The places beside t and the parts of a load there; `reach`: how far past the last ones; `both`: past them the other one is relieved.
    std::vector<std::pair<std::size_t, double>> partsAt(double t, double reach, bool both) const {
      for (std::size_t i = 0; i < places.size(); ++i) {
        const double here = places[i].front().t;
        if (std::abs(here - t) <= 150) return {{i, 1.0}};
        if (i + 1 >= places.size()) continue;
        const double next = places[i + 1].front().t, part = (t - here) / (next - here);
        if (t > here && t < next) return {{i, 1 - part}, {i + 1, part}};
        if (i == 0 && t < here && here - t <= reach) return both ? std::vector<std::pair<std::size_t, double>>{{0, 1 - part}, {1, part}} : std::vector<std::pair<std::size_t, double>>{{0, 1 - part}};
        if (i + 2 == places.size() && t > next && t - next <= reach) return both ? std::vector<std::pair<std::size_t, double>>{{i + 1, part}, {i, 1 - part}} : std::vector<std::pair<std::size_t, double>>{{i + 1, part}};
      }
      return {};
    }
  };
  std::vector<HipHold> hipHolds(hipRafters.size());
  for (std::size_t n = 0; n < hipRafters.size(); ++n) {
    const RafterShape& h = hipRafters[n];
    const int code = -2 - static_cast<int>(n);
    std::vector<std::pair<std::size_t, std::size_t>> on;
    for (std::size_t k = 0; k < runs.size(); ++k)
      for (std::size_t s = 0; s < runs[k].sup.size(); ++s)
        if (runs[k].bearer[s] == code) on.emplace_back(k, s);
    double ux = 0, uy = 0, longest = 0;
    for (TopExp_Explorer e(h.shape, TopAbs_EDGE); e.More(); e.Next()) {
      const BRepAdaptor_Curve c(TopoDS::Edge(e.Current()));
      const gp_Pnt a = c.Value(c.FirstParameter()), b = c.Value(c.LastParameter());
      const double plan = std::hypot(b.X() - a.X(), b.Y() - a.Y());
      if (plan > longest) longest = plan, ux = (b.X() - a.X()) / plan, uy = (b.Y() - a.Y()) / plan;
    }
    const auto place = [&](double x, double y) { return (x - h.box.cx()) * ux + (y - h.box.cy()) * uy; };
    const auto beside = [&](double x, double y) { return std::abs((x - h.box.cx()) * uy - (y - h.box.cy()) * ux); };
    const auto flatRafter = construction::FlatSolids::of(h.shape);  // lane calcspeed1
    const auto meets = [&](const TopoDS_Shape& other) {
      // Lane calcspeed1: clear of each other by more than that on one side of a face: no need of the distance. The rest is kept by the two
      // shapes' content and placement (CheckMemo.h).
      if (flatRafter)
        if (const auto flat = construction::FlatSolids::of(other); flat && flatRafter->clearOf(*flat, 30)) return false;
      const std::string a = construction::checkmemo::shapeKey(other), b = construction::checkmemo::shapeKey(h.shape);
      return construction::checkmemo::remember("rafter_meets", a.empty() || b.empty() ? std::string() : a + b, std::function<bool()>([&] {
        try {
          BRepExtrema_DistShapeShape apart(other, h.shape);
          return apart.IsDone() && apart.Value() <= 30;
        } catch (const Standard_Failure&) {
          return false;
        }
      }));
    };
    const auto hangs = [&](int q, double at) {  // that run is held by a rafter there
      if (q < 0) return false;
      const Run& u = runs[static_cast<std::size_t>(q)];
      for (std::size_t s = 0; s < u.sup.size(); ++s)
        if (std::abs(u.sup[s] - at) <= 150 && u.bearer[s] < -1) return true;
      return false;
    };
    std::vector<Holder> holders;
    if (longest > 1) {
      for (const auto& p : posts) {
        if (p.box.cx() < h.box.x0 || p.box.cx() > h.box.x1 || p.box.cy() < h.box.y0 || p.box.cy() > h.box.y1 || p.box.z1 < h.box.z0 - 60 || p.box.z0 > h.box.z0 + 20) continue;
        if (beside(p.box.cx(), p.box.cy()) > 100) continue;
        const Object* o = document.find(p.id);
        if (!o || !meets(document.worldShape(*o))) continue;
        const auto [bearer, at] = bearerOf(p, -1, adrift);
        holders.push_back({place(p.box.cx(), p.box.cy()), 0, bearer, at});
      }
      for (std::size_t q = 0; q < runs.size(); ++q) {
        const Run& u = runs[q];
        const double across = u.alongX ? uy : ux;
        if (u.slanted || std::abs(across) < 0.1 || u.top < h.box.z0 - 60 || u.bottom > h.box.z1) continue;
        const double t = (u.line - (u.alongX ? h.box.cy() : h.box.cx())) / across, at = (u.alongX ? h.box.cx() + t * ux : h.box.cy() + t * uy);
        if (at < u.a - 60 || at > u.b + 60 || std::abs(t) > longest / 2 + 300) continue;
        const bool touches = std::any_of(u.pieces.begin(), u.pieces.end(), [&](const std::string& id) {
          const Object* o = document.find(id);
          return o && meets(document.worldShape(*o));
        });
        if (!touches) continue;
        // Right over a support of the beam the load goes straight down it. A 母屋 that hangs on a rafter itself holds one only there.
        int here = -1;
        for (std::size_t s = 0; s < u.sup.size(); ++s)
          if (std::abs(u.sup[s] - at) <= 150 && u.bearer[s] >= -1 && !hangs(u.bearer[s], u.bearerAt[s])) here = static_cast<int>(s);
        if (here >= 0) holders.push_back({t, 1, u.bearer[static_cast<std::size_t>(here)], u.bearerAt[static_cast<std::size_t>(here)]});
        else if (std::none_of(u.bearer.begin(), u.bearer.end(), [](int b) { return b < -1; })) holders.push_back({t, 2, static_cast<int>(q), at});
      }
    }
    std::sort(holders.begin(), holders.end(), [](const Holder& a, const Holder& b) { return a.t < b.t; });
    HipHold& hold = hipHolds[n];
    hold.ux = ux, hold.uy = uy, hold.half = longest / 2;
    std::vector<std::vector<Holder>>& places = hold.places;  // the holders within 100 of each other are one place: a post first, else one held there, else each beam the whole
    for (const Holder& one : holders) {
      if (places.empty() || one.t - places.back().front().t > 100) places.emplace_back();
      places.back().push_back(one);
    }
    for (auto& list : places) {
      const int best = std::min_element(list.begin(), list.end(), [](const Holder& a, const Holder& b) { return a.kind < b.kind; })->kind;
      list.erase(std::remove_if(list.begin(), list.end(), [&](const Holder& one) { return one.kind != best; }), list.end());
      if (best < 2) list.resize(1);
    }
    for (const auto& [k, s] : on) {
      const Run& r = runs[k];
      const double x = r.alongX ? r.sup[s] : r.line, y = r.alongX ? r.line : r.sup[s], t = place(x, y);
      const auto parts = hold.partsAt(t, 1000, false);  // place, share
      if (parts.empty()) {
        const std::string told = "近くの隅木・谷木（X " + num(x, 0) + "・Y " + num(y, 0) + " の所）を支える束・梁が読めないので、そこに付く" + (r.kind == "ridge" ? "棟木" : "母屋") + "から来る荷重が出せません";
        for (std::size_t q = 0; q < runs.size(); ++q)
          if (const Run& u = runs[q]; q != k && !u.slanted && u.top <= r.top + 100 && u.top >= h.box.z0 - 1000 &&
                                      (segDistance(u, x, y) <= 1000 || std::any_of(holders.begin(), holders.end(), [&](const Holder& one) { return one.bearer == static_cast<int>(q); })))
            lacks(static_cast<int>(q), told);
        continue;
      }
      for (const auto& [i, share] : parts)
        for (const Holder& one : places[i])
          if (one.bearer >= 0) hipLoads[static_cast<std::size_t>(one.bearer)].push_back({k, s, share, one.at});
    }
  }
  // Lane base522: the 登り梁 on a 桁・母屋・棟木 whose posts stand closer than them: the roof there comes at their ends, not evenly.
  struct SlopedEnd {
    double at = 0, from = 0, to = 0;  // where on the beam (its own line's axis); the part of the roof it is under, across the beam
    std::vector<double> held;         // the lines of the roof's beams it lies on, this one too
  };
  std::vector<std::vector<SlopedEnd>> slopedOn(runs.size());
  std::vector<std::string> slopedPoints, slopedAtPost;  // told
  // Lane beamgap1: what hands its load to nobody (a post on no beam, a beam whose supports are not read, a slanted beam) told
  // nothing to the beams there: they were within without it.
  for (const Piece* p : adrift)
    for (std::size_t q = 0; q < runs.size(); ++q) {
      const Run& u = runs[q];
      if (!u.slanted && std::abs(u.top - p->box.z0) <= 300 && segDistance(u, p->box.cx(), p->box.cy()) <= 1000)
        lacks(static_cast<int>(q), "近くに、真下に梁も柱も無い上の階の柱・束（X " + num(p->box.cx(), 0) + "・Y " + num(p->box.cy(), 0) + "）があり、その荷重を受ける梁が読めません");
    }
  {
    std::map<std::string, const Piece*> pieceOf;
    for (const auto& m : members) pieceOf[m.id] = &m;
    for (const auto& [run, under] : unheldUnder)
      if (floorRole(runs[run].kind) || beamRole(runs[run].kind))
        lacks(static_cast<int>(run), "この梁の下に接する" + calledAt(runs[static_cast<std::size_t>(under)]) + "の支えが 2 つ読めないので、この梁を支えるのか、この梁に下がるのかが読めません");
    // The two bodies meet (30 mm allowed), and `upper` does not only lie on top of `lower`'s place the other way round.
    const auto rests = [&](const Run& upper, const Run& lower) {
      for (const auto& a : upper.pieces)
        for (const auto& b : lower.pieces) {
          const Box &p = pieceOf.at(a)->box, &q = pieceOf.at(b)->box;
          if (p.x0 > q.x1 + 30 || q.x0 > p.x1 + 30 || p.y0 > q.y1 + 30 || q.y0 > p.y1 + 30 || p.z0 > q.z1 + 30 || q.z0 > p.z1 + 30) continue;
          try {
            const Object *one = document.find(a), *two = document.find(b);
            if (!one || !two) continue;
            BRepExtrema_DistShapeShape apart(document.worldShape(*one), document.worldShape(*two));
            if (!apart.IsDone() || apart.Value() > 30) continue;
            // (lane gable2: side to side at another height, as a lowered floor's beam: which point of the faces is told is chance)
            if (std::abs(p.z1 - q.z1) > 80 && std::min(p.z1, q.z1) - std::max(p.z0, q.z0) > 5) return true;
            if (apart.Value() > 1e-6 || apart.NbSolution() == 0 || apart.PointOnShape2(1).Z() > q.z0 + 5) return true;  // (at its foot: `lower` lies on it)
          } catch (const Standard_Failure&) {
            return true;
          }
        }
      return false;
    };
    const auto open = [&](const Run& r) { return r.slanted || r.sup.size() < 2 || r.sup.front() - r.a > kEndMm || r.b - r.sup.back() > kEndMm; };
    // A 登り梁's own share of the roof is on the 桁, the 母屋 and the 棟木 by the nearest place, evenly; what rests on it (a 母屋) is not, nor
    // is its end on another beam. Evenly is not less than the ends of 登り梁 only where they stand at half the span or closer.
    std::vector<std::vector<double>> ends(runs.size());  // where 登り梁 meet a beam that has the roof
    std::vector<std::vector<std::size_t>> under(runs.size());  // lane base522: per 登り梁, the beams it meets
    std::vector<std::vector<double>> held(runs.size());        // and the lines of those across it that have the roof
    const auto hasRoof = [](const Run& u) { return u.kind == "purlin" || u.kind == "ridge" || u.kind == "eave_beam"; };
    for (std::size_t r = 0; r < runs.size(); ++r) {
      if (runs[r].kind != "sloped_beam" || runs[r].rise != 0) continue;
      for (std::size_t q = 0; q < runs.size(); ++q) {
        if (runs[q].slanted || !rests(runs[r], runs[q])) continue;
        under[r].push_back(q);
        if (hasRoof(runs[q]) && runs[q].alongX != runs[r].alongX) held[r].push_back(runs[q].line);
      }
    }
    // Lane base522: a 小屋梁 right under a 登り梁, along it, touched only where its foot crosses the 桁 over the 小屋梁's own support (within the
    // beam's depth of it): that end is the 桁's, whose roof goes down the same post. Clear of it between the supports, it gets nothing.
    const auto onlyAtSupports = [&](std::size_t r, const Run& u) {
      if (u.alongX != runs[r].alongX || u.sup.size() < 2) return false;
      const double reach = u.depth;
      std::vector<double> at{u.a - reach - 1};
      at.insert(at.end(), u.sup.begin(), u.sup.end());
      at.push_back(u.b + reach + 1);
      for (std::size_t n = 0; n + 1 < at.size(); ++n) {
        const double from = at[n] + reach, to = at[n + 1] - reach;
        if (to - from < 1) continue;
        const gp_Pnt low(u.alongX ? from : u.line - u.width / 2, u.alongX ? u.line - u.width / 2 : from, u.bottom);
        const gp_Pnt high(u.alongX ? to : u.line + u.width / 2, u.alongX ? u.line + u.width / 2 : to, u.top);
        try {
          const TopoDS_Shape middle = BRepPrimAPI_MakeBox(low, high).Shape();
          for (const auto& id : runs[r].pieces) {
            const Object* beam = document.find(id);
            if (!beam) return false;
            BRepExtrema_DistShapeShape apart(document.worldShape(*beam), middle);
            if (!apart.IsDone() || apart.Value() <= 30) return false;
          }
        } catch (const Standard_Failure&) {
          return false;
        }
      }
      // where it does touch, a 桁 (母屋・棟木) under the 登り梁 stands at that support
      for (const double s : u.sup) {
        const gp_Pnt low(u.alongX ? s - reach : u.line - u.width / 2, u.alongX ? u.line - u.width / 2 : s - reach, u.bottom);
        const gp_Pnt high(u.alongX ? s + reach : u.line + u.width / 2, u.alongX ? u.line + u.width / 2 : s + reach, u.top);
        try {
          const TopoDS_Shape place = BRepPrimAPI_MakeBox(low, high).Shape();
          for (const auto& id : runs[r].pieces) {
            const Object* beam = document.find(id);
            BRepExtrema_DistShapeShape apart(document.worldShape(*beam), place);
            if (!apart.IsDone()) return false;
            if (apart.Value() <= 30 && std::none_of(held[r].begin(), held[r].end(), [&](double line) { return std::abs(line - s) <= 100; })) return false;
          }
        } catch (const Standard_Failure&) {
          return false;
        }
      }
      return true;
    };
    const auto slopedWords = [&](std::size_t r) { return "この梁に掛かる" + calledAt(runs[r]) + "の反力は計算していないので、そこから来る荷重が出せません"; };
    for (std::size_t r = 0; r < runs.size(); ++r) {
      if (runs[r].kind != "sloped_beam") continue;
      for (const std::size_t q : under[r]) {
        const Run& u = runs[q];
        if (!hasRoof(u)) {
          if (onlyAtSupports(r, u)) slopedAtPost.push_back(calledAt(u));
          else lacks(static_cast<int>(q), slopedWords(r));
        } else if (u.alongX != runs[r].alongX) ends[q].push_back(runs[r].line);
      }
    }
    for (std::size_t q = 0; q < runs.size(); ++q) {
      const Run& u = runs[q];
      std::sort(ends[q].begin(), ends[q].end());
      double apart = ends[q].size() < 2 ? 1e300 : 0;
      for (std::size_t k = 1; k < ends[q].size(); ++k) apart = std::max(apart, ends[q][k] - ends[q][k - 1]);
      bool wide = false;
      for (std::size_t s = 0; s + 1 < u.sup.size(); ++s)
        for (const double at : ends[q]) wide = wide || (at > u.sup[s] + 100 && at < u.sup[s + 1] - 100 && apart > (u.sup[s + 1] - u.sup[s]) / 2 + 60);
      // Lane within1: and its columns on a beam below. Evenly, a column has half the spans beside it; under a 登り梁 with none at the columns next to it
      // it has more, and the beam it stands on was within with that left out.
      std::vector<std::size_t> heavier;
      for (std::size_t s = 0; s < u.sup.size() && !ends[q].empty(); ++s) {
        if (u.bearer[s] < 0) continue;
        const double at = u.sup[s], before = s > 0 ? u.sup[s - 1] : u.a, after = s + 1 < u.sup.size() ? u.sup[s + 1] : u.b;
        const double even = (s > 0 ? (at - before) / 2 : at - u.a) + (s + 1 < u.sup.size() ? (after - at) / 2 : u.b - at);
        double points = 0;  // what the 登り梁 that end near it hand it, each with the run halfway to its neighbours
        for (std::size_t k = 0; k < ends[q].size(); ++k) {
          const double x = ends[q][k], from = k > 0 ? (ends[q][k - 1] + x) / 2 : u.a, to = k + 1 < ends[q].size() ? (x + ends[q][k + 1]) / 2 : u.b;
          double part = 0;
          if (std::abs(x - at) <= 1) part = 1;
          else if (x < at) part = s == 0 ? 1 : std::max(0.0, (x - before) / (at - before));
          else part = s + 1 == u.sup.size() ? 1 : std::max(0.0, (after - x) / (after - at));
          points += part * (to - from);
        }
        if (points > 1.05 * even + 1) heavier.push_back(s);
      }
      if (!wide && heavier.empty()) continue;
      // Lane base522: then the roof is put on at their ends. Each needs a second beam of the roof to lie on, or its end's force is not read.
      bool read = true;
      std::vector<SlopedEnd> list;
      for (std::size_t r = 0; r < runs.size(); ++r)
        if (runs[r].kind == "sloped_beam" && u.alongX != runs[r].alongX && std::count(under[r].begin(), under[r].end(), q)) {
          read = read && held[r].size() >= 2;
          list.push_back({runs[r].line, runs[r].a, runs[r].b, held[r]});
        }
      if (!read || list.size() < 2) {
        if (wide) lacks(static_cast<int>(q), "登り梁の間隔が、この梁の支えの間の半分より広いので、登り梁の端の集中荷重を等分布で見られません（登り梁のもう一方の端を受ける桁・母屋・棟木が読めません）");
        for (const std::size_t s : heavier)
          lacks(u.bearer[s], "この梁に載る柱・束（" + placeOf(u, u.sup[s]) + "）は、登り梁の端の荷重が集まる所なので、等分布で見た荷重より大きくなります（登り梁のもう一方の端を受ける桁・母屋・棟木が読めません）");
        continue;
      }
      std::sort(list.begin(), list.end(), [](const SlopedEnd& a, const SlopedEnd& b) { return a.at < b.at; });
      slopedOn[q] = std::move(list);
      slopedPoints.push_back(calledAt(u));
    }
    std::vector<bool> silent(runs.size(), false);
    for (std::size_t r = 0; r < runs.size(); ++r) {
      silent[r] = open(runs[r]) && runs[r].kind != "sloped_beam";
      if (runs[r].kind == "sloped_beam" && runs[r].rise == 0)
        for (std::size_t k = 0; k < runs.size() && !silent[r]; ++k) silent[r] = k != r && !runs[k].slanted && open(runs[k]) && rests(runs[k], runs[r]);
    }
    for (std::size_t r = 0; r < runs.size(); ++r) {
      if (!silent[r]) continue;
      for (std::size_t q = 0; q < runs.size(); ++q) {
        const Run& u = runs[q];
        if (q == r || u.slanted || std::count(runs[r].bearer.begin(), runs[r].bearer.end(), static_cast<int>(q))) continue;
        if (std::count(u.bearer.begin(), u.bearer.end(), static_cast<int>(r))) {  // lane within1: a support that is held at no two places itself is none
          if (!runs[r].slanted && runs[r].sup.size() < 2) lacks(static_cast<int>(q), "この梁の支えに数えた" + calledAt(runs[r]) + "の支えが読めないので、この梁が支えられているかが読めません");
          continue;
        }
        if (rests(runs[r], u)) lacks(static_cast<int>(q), runs[r].kind == "sloped_beam" ? slopedWords(r) : "この梁に接する" + calledAt(runs[r]) + "の支えが読めないので、そこから来る荷重が出せません");
      }
    }
  }
  std::vector<std::string> lostRoofs;
  std::set<std::size_t> looseHips;  // lane structfig1: the 隅木 whose holders are not read, told once
  std::vector<Box> slopedCeilings;  // lane structfig1: boards along the roof: the 登り梁 they hang on take them too
  if (!slopedOf.empty())
    for (const auto& o : document.objects())
      if (attr(o, document, "kind") == "ceiling" && attr(o, document, "ceiling_shape") == "sloped")
        if (const auto b = boxOf(document, o)) slopedCeilings.push_back(*b);
  for (const auto& u : roofs.unread)
    for (std::size_t q = 0; q < runs.size(); ++q) {
      const Run& b = runs[q];
      const double x0 = b.alongX ? b.a : b.line, x1 = b.alongX ? b.b : b.line, y0 = b.alongX ? b.line : b.a, y1 = b.alongX ? b.line : b.b;
      if (!b.slanted && x0 < u.box.x1 + 100 && x1 > u.box.x0 - 100 && y0 < u.box.y1 + 100 && y1 > u.box.y0 - 100 && b.top >= u.box.z0 - 1000 && b.top <= u.box.z1 + 250)
        lacks(static_cast<int>(q), unreadRoofWords(u.name));
    }
  std::set<ObjectId> weighed;  // the roof's timbers whose own weight is on the beams already (frameWeight, below and above)
  if (frameWeight) {
    for (const Run& r : runs)
      if (roofFrameKind(r.kind) && !r.slanted) weighed.insert(r.pieces.begin(), r.pieces.end());
    weighed.insert(postsWeighed.begin(), postsWeighed.end());
  }
  const LoadValue purlinChosen = loadValueFor(document, "purlin"), beamChosen = loadValueFor(document, "floor_beam_upper");  // lane beamgap2: chosen by a person
  for (const auto& roof : fitted) {
    const Object* o = document.find(roof.id);
    const std::string key = "roof:" + (o ? attr(*o, document, "roof_type") : std::string());
    const LoadValue roofing = loadValueFor(document, key);
    const auto [purlins, widest] = roofPurlinSupports(document, roof);
    // A purlin span over 4 m has no row in the table: not evaluated (Owner 2026-12-21 (docs/406 その 13): 「読み替えはやめて未評価に戻して」).
    const LoadRow* purlin = purlins == 0 ? nullptr : loadTableRow(widest <= 2000 + 1 ? "purlin_2m" : widest <= 4000 + 1 ? "purlin_4m" : "");
    const bool purlinUnknown = purlins > 0 && !purlin && !purlinChosen.known;
    const RoofTimber timbers = purlins == 0 && !purlinChosen.known ? roofTimberOf(document, roof.id, &weighed) : RoofTimber{};  // lane wronganswer1; those read here have their own weight on them
    const std::string timbersMissing = timbers.missing(roof.name);
    const double purlinLoad = purlinChosen.known ? purlinChosen.value : purlin ? purlin->value : timbers.nPerM2();
    const double wool = o ? shares::insulationN(document, *o, "insulation_roof", attr(*o, document, "roof_type")) : 0;
    std::vector<int> ceilers;
    // The rafters' members; of them the beam of the floor where the roof ends against the wall on it (lane beamgap1: a 下屋's 垂木掛け hands that end down
    // the wall), and the 隅木・谷木 (from runs.size() on).
    std::vector<shares::RoofBar> carriers;
    bool carried = false;
    for (std::size_t i = 0; i < runs.size(); ++i) {
      const Run& r = runs[i];
      if (r.slanted) continue;
      if (const int role = shares::roofRole(roof, r.kind, r.alongX, r.line, r.a, r.b, r.top); role > 0)
        carriers.push_back(shares::levelBar(static_cast<int>(i), r.alongX, r.line, r.a, r.b, role == 2)), carried = carried || role == 1;
      const auto under = [&](double k) {
        const double at = r.a + k * (r.b - r.a), x = r.alongX ? at : r.line, y = r.alongX ? r.line : at;
        const int plane = roof.planeAt(x, y);
        return plane >= 0 && r.top <= roof.planes[static_cast<std::size_t>(plane)].z(x, y) + 250;
      };
      if ((r.kind == "roof_beam" || r.kind == "eave_beam") && r.top >= roof.bearing - 700 && r.top <= roof.bearing + 150 && (under(0.5) || under(0.25) || under(0.75))) ceilers.push_back(static_cast<int>(i));
    }
    for (std::size_t n = 0; n < hipRafters.size(); ++n) {
      const Box& h = hipRafters[n].box;
      const HipHold& hold = hipHolds[n];
      const int plane = roof.planeAt(h.cx(), h.cy());
      const double off = plane < 0 ? 1e300 : (h.z0 + h.z1) / 2 - roof.planes[static_cast<std::size_t>(plane)].z(h.cx(), h.cy());
      if (hold.half > 50 && off < 250 && off > -600)
        carriers.push_back({static_cast<int>(runs.size() + n), h.cx() - hold.half * hold.ux, h.cy() - hold.half * hold.uy, hold.ux, hold.uy, 2 * hold.half, true, false});
    }
    if (!carried) carriers.clear();
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
    for (const auto& plane : roof.planes)
      for (const auto& face : plane.faces)
        for (const auto& loop : face)
          for (const auto& p : loop) x0 = std::min(x0, p.x), x1 = std::max(x1, p.x), y0 = std::min(y0, p.y), y1 = std::max(y1, p.y);
    if (carriers.empty()) {
      lostRoofs.push_back(roof.name);
      // Lane codereview1: the beams that hold its frame up do not have its load: not 「within」 without it.
      for (const int c : ceilers) lacks(c, "屋根「" + roof.name + "」の荷重を受ける母屋・棟木・桁が見つからないので、この梁にかかる屋根の荷重が出せません");
    }
    const double dx = (x1 - x0) / std::max(1.0, std::ceil((x1 - x0) / 100)), dy = (y1 - y0) / std::max(1.0, std::ceil((y1 - y0) / 100));  // no cell past the edges
    for (double x = x0 + dx / 2; x < x1; x += dx)
      for (double y = y0 + dy / 2; y < y1; y += dy) {
        const int plane = roof.planeAt(x, y);
        if (plane < 0) continue;
        const double slope = roof.planes[static_cast<std::size_t>(plane)].slope();
        const double surface = dx * dy / 1e6 * std::sqrt(1 + slope * slope);
        const auto nearest = [&](const std::vector<int>& list) {
          int best = -1;
          double bd = 1e300;
          for (int idx : list) {
            const double d = segDistance(runs[static_cast<std::size_t>(idx)], x, y);
            if (best < 0 || d < bd - kSameDistance ||
                (d < bd + kSameDistance && placedBefore(runs[static_cast<std::size_t>(idx)], runs[static_cast<std::size_t>(best)])))
              bd = d, best = idx;
          }
          return best;
        };
        // Lane base522: where on the beam this load comes: at the 登り梁 each side of it, by the lever rule; past the last one more than itself. (How much of
        // it is this beam's, the eaves too, is roofParts'.)
        const auto placed = [&](int c, const Run& r, double from, double share) {
          const double along = r.a + from, across = r.alongX ? y : x;
          std::vector<const SlopedEnd*> near;
          for (const auto& one : slopedOn[static_cast<std::size_t>(c)])
            if (across >= one.from - 60 && across <= one.to + 60) near.push_back(&one);
          std::vector<std::pair<double, double>> out{{from, share}};
          if (near.empty()) return out;
          std::size_t next = 0;
          while (next < near.size() && near[next]->at < along) ++next;
          if (near.size() == 1) out = {{near[0]->at, share}};
          else if (next == 0) out = {{near[0]->at, share * (1 + (near[0]->at - along) / std::max(1.0, near[1]->at - near[0]->at))}};
          else if (next == near.size()) out = {{near[next - 1]->at, share * (1 + (along - near[next - 1]->at) / std::max(1.0, near[next - 1]->at - near[next - 2]->at))}};
          else {
            const double a = near[next - 1]->at, b = near[next]->at, toB = b - a > 1 ? (along - a) / (b - a) : 1.0;
            out = {{a, share * (1 - toB)}, {b, share * toB}};
          }
          for (auto& one : out) one.first = std::clamp(one.first, r.a, r.b) - r.a;
          return out;
        };
        const auto bear = [&](int c, double at, double share) {
          Run& r = runs[static_cast<std::size_t>(c)];
          if (r.rise == 0) at = std::clamp(at, 0.0, r.b - r.a);  // (an eaves past a 登り梁's end bends it from where it is)
          if (snow) {  // lane member1: on the horizontal projection
            const double degrees = std::atan(slope) * 180 / M_PI;
            const double mu = !snow->slopeFactor ? 1.0 : degrees > 60 ? 0.0 : std::sqrt(std::max(0.0, std::cos(1.5 * degrees * M_PI / 180)));
            for (const auto& [place, part] : placed(c, r, at, share)) r.snowLoad.emplace_back(place, dx * dy / 1e6 * snow->perM2 * mu * part);
          }
          if (!roofing.known) lacks(c, "屋根「" + roof.name + "」の重さ：" + loadPartLabel(key) + " に当たる令第84条の行が決まっていません");
          else if (purlinUnknown) lacks(c, "屋根「" + roof.name + "」のもや：支点間の距離が " + num(widest, 0) + " mm で、令第84条の表（4 m 以下まで）に行がありません");
          else if (!timbersMissing.empty()) lacks(c, timbersMissing);
          else {
            const double n = surface * (roofing.value + purlinLoad + wool);
            for (const auto& [place, part] : placed(c, r, at, share)) {
              r.roofLoad.emplace_back(place, n * part);
              r.roofN += n * part;
            }
          }
        };
        const auto own = slopedOf.find({static_cast<std::size_t>(&roof - fitted.data()), static_cast<std::size_t>(plane)});
        if (own != slopedOf.end()) {  // lane structfig1: a roof on 登り梁: what they hold up gets their reactions
          const auto part = shares::slopedParts(slopedBars.at(own->first), x, y).front();
          const int c = part.index;
          const double share = part.share, at = part.at - runs[static_cast<std::size_t>(c)].a;
          bear(c, at, share);
          if (std::any_of(slopedCeilings.begin(), slopedCeilings.end(), [&](const Box& b) { return x > b.x0 && x < b.x1 && y > b.y0 && y < b.y1; })) {
            if (!ceiling.known) lacks(c, "天井の重さ：天井に当たる令第84条の行が決まっていません（せっこうボード張の行は表にありません）");
            else runs[static_cast<std::size_t>(c)].roofLoad.emplace_back(at, surface * ceiling.value * share), runs[static_cast<std::size_t>(c)].ceilN += surface * ceiling.value * share;
          }
        }
        for (const auto& part : own != slopedOf.end() ? std::vector<shares::RoofPart>{} : shares::roofParts(roof, carriers, x, y)) {
          if (part.index < static_cast<int>(runs.size())) {
            bear(part.index, part.at, part.share);
            continue;
          }
          const std::size_t n = static_cast<std::size_t>(part.index) - runs.size();
          const auto onto = hipHolds[n].partsAt(part.at - hipHolds[n].half, 3000, true);
          if (onto.empty() && looseHips.insert(n).second) {
            const Box& h = hipRafters[n].box;
            const std::string told = "隅木・谷木（X " + num(h.cx(), 0) + "・Y " + num(h.cy(), 0) + " の所）を支える束・梁が読めないので、そこに載る屋根の荷重が出せません";
            for (std::size_t q = 0; q < runs.size(); ++q)
              if (const Run& u = runs[q]; !u.slanted && u.top <= h.z1 + 100 && u.top >= h.z0 - 1000 && (u.alongX ? u.b > h.x0 - 150 && u.a < h.x1 + 150 && u.line > h.y0 - 150 && u.line < h.y1 + 150
                                                                                                                : u.b > h.y0 - 150 && u.a < h.y1 + 150 && u.line > h.x0 - 150 && u.line < h.x1 + 150))
                lacks(static_cast<int>(q), told);
          }
          for (const auto& [i, k] : onto)
            for (const Holder& one : hipHolds[n].places[i])
              if (one.bearer >= 0) bear(one.bearer, one.at - runs[static_cast<std::size_t>(one.bearer)].a, part.share * k);
        }
        if (inside(roof.outline, x, y))
          if (const int c = nearest(ceilers); c >= 0) {
            Run& r = runs[static_cast<std::size_t>(c)];
            if (!ceiling.known) lacks(c, "天井の重さ：天井に当たる令第84条の行が決まっていません（せっこうボード張の行は表にありません）");
            else {
              const double n = dx * dy / 1e6 * ceiling.value;
              r.roofLoad.emplace_back(std::clamp(r.alongX ? x : y, r.a, r.b) - r.a, n);
              r.ceilN += n;
            }
          }
      }
  }
  FloorAround around;  // lane gable2
  for (const auto& r : runs) {
    if (!floorRole(r.kind)) continue;
    if (!r.slanted) around.beams.push_back({r.alongX, r.line, r.a, r.b, r.top});
    else
      for (const auto& id : r.pieces)
        if (const Object* o = document.find(id))
          if (const auto b = boxOf(document, *o)) around.slants.push_back(FloorAround::axisOf(document.worldShape(*o), *b));
  }
  // Lane gable1: the floor of one bay goes one way where its beams stand on each other: to the pair the shorter way across, and from there
  // to the beam they stand on (which had it a second time, straight from the floor). As near both ways: the shallower pair (小梁); as deep: half
  // each. A bay whose beams all stand on columns is taken by each of them, as before. The part a beam of this direction takes there.
  const auto standsOn = [&](int a, int b) {
    // (right over a support of the other it does not load it: a corner on one post)
    const Run &u = runs[static_cast<std::size_t>(a)], &v = runs[static_cast<std::size_t>(b)];
    for (std::size_t s = 0; s < u.bearer.size(); ++s)
      if (u.bearer[s] == b && std::none_of(v.sup.begin(), v.sup.end(), [&](double at) { return std::abs(at - u.bearerAt[s]) <= 100; })) return true;
    return false;
  };
  const auto floorPart = [&](bool alongX, double x, double y, double z) {
    struct Pair {
      int low = -1, high = -1;
      double gap = 0, depth = 0;
    } pair[2];
    for (int way = 0; way < 2; ++way) {
      Pair& p = pair[way];
      const double along = way == 0 ? x : y, across = way == 0 ? y : x;
      for (std::size_t q = 0; q < runs.size(); ++q) {
        const Run& r = runs[q];
        if (r.slanted || !floorRole(r.kind) || r.alongX != (way == 0) || std::abs(r.top - z) > 200 || along < r.a - FloorAround::kPast || along > r.b + FloorAround::kPast) continue;
        if (r.line <= across && (p.low < 0 || r.line > runs[static_cast<std::size_t>(p.low)].line)) p.low = static_cast<int>(q);
        if (r.line > across && (p.high < 0 || r.line < runs[static_cast<std::size_t>(p.high)].line)) p.high = static_cast<int>(q);
      }
      if (p.low < 0 || p.high < 0) return 1.0;
      const Run &a = runs[static_cast<std::size_t>(p.low)], &b = runs[static_cast<std::size_t>(p.high)];
      p.gap = b.line - a.line, p.depth = std::min(a.depth, b.depth);
    }
    bool met = false;
    for (const int a : {pair[0].low, pair[0].high})
      for (const int b : {pair[1].low, pair[1].high}) met = met || standsOn(a, b) || standsOn(b, a);
    if (!met) return 1.0;
    const Pair &mine = pair[alongX ? 0 : 1], &other = pair[alongX ? 1 : 0];
    if (std::abs(mine.gap - other.gap) > 1) return mine.gap < other.gap ? 1.0 : 0.0;
    if (std::abs(mine.depth - other.depth) > 1) return mine.depth < other.depth ? 1.0 : 0.0;
    return 0.5;
  };
  // ---- the walls, place by place (lane beamgap2): what the plain sum of a span (a wall on the beam's line, from its foot to its
  // head) does not see. A beam the wall passes takes the wall above it; an outer wall that ends at the plates goes on up to the
  // roof (妻の三角・片流れの高い側); a wall on no beam's line is on the floor, and the beams beside it hold that.
  std::set<std::string> split;  // the walls taken wholly here
  std::vector<std::string> lostWalls;
  {
    std::vector<Box> groundHeld;  // 土台・大引
    for (const auto& o : document.objects())
      if (const std::string kind = attr(o, document, "kind"); kind == "sill" || kind == "floor_girder")
        if (const auto b = boxOf(document, o)) groundHeld.push_back(*b);
    const auto offLine = [](const Run& r, double x, double y) { return (r.alongX ? y : x) - r.line; };
    const auto reaches = [](const Run& r, double x, double y, double past) {
      const double along = r.alongX ? x : y;
      return along >= r.a - past && along <= r.b + past;
    };
    for (const WallLine& w : wallLines) {
      const double length = w.t1 - w.t0;
      const LoadValue out = loadValueFor(document, "wall_out:" + w.type), in = loadValueFor(document, "wall_in:" + w.type);
      const double wool = wallWool[w.id];
      const auto give = [&](std::size_t q, double x, double y, double mm2) {
        Run& r = runs[q];
        if (mm2 <= 0) return;
        const double at = std::clamp(r.alongX ? x : y, r.a, r.b) - r.a;
        for (const auto& [side, v] : {std::pair<std::string, const LoadValue*>{"wall_out:", &out}, {"wall_in:", &in}})
          if (!v->known) r.wallUnknown["梁の上の壁の重さ：" + loadPartLabel(side + w.type) + " に当たる令第84条の行が決まっていません"].push_back(at);
        if (out.known && in.known) r.wallLoad.emplace_back(at, (150 + out.value + in.value + wool) * mm2 / 1e6);
      };
      const auto lose = [&](double x, double y, double mm) {
        const std::string told = "「" + w.name + "」（X " + num(x, 0) + "・Y " + num(y, 0) + " の所、長さ " + num(mm, 0) + " mm）";
        lostWalls.push_back(told);
        for (std::size_t q = 0; q < runs.size(); ++q)
          if (!runs[q].slanted && std::abs(runs[q].top - w.z0) <= 600 && segDistance(runs[q], x, y) <= 1000 + mm / 2)
            lacks(static_cast<int>(q), "近くの壁" + told + "の荷重を受ける梁が読めません");
      };
      if (!w.line) {
        if (upperFloor(w.z0)) lose(w.x, w.y, 2 * std::max(w.t1, 0.0));
        continue;
      }
      if (length < 1) continue;
      const int cells = std::max(1, static_cast<int>(std::ceil(length / 50)));
      const double step = length / cells;
      struct Cell {
        double x, y, head, from, to;       // the drawn head here; the undrawn wall from..to (to <= from: none)
        std::vector<std::size_t> over;     // the beams it passes, low to high
      };
      std::vector<Cell> places;
      std::vector<UndrawnWalls::Place> heads;
      for (int k = 0; k < cells; ++k) {
        const double t = w.t0 + (k + 0.5) * step;
        Cell c{w.x + t * w.ux, w.y + t * w.uy, w.z1, 0, 0, {}};
        if (w.face) c.head = std::clamp(w.face->headAt(w.face->along(c.x, c.y)), w.z0, w.z1);
        heads.push_back({c.x, c.y, c.head});
        places.push_back(std::move(c));
      }
      const Object* wallObject = document.find(w.id);
      const auto up = wallObject ? undrawnWalls.over(*wallObject, heads, w.z1, w.square, w.alongX) : UndrawnWalls::Over{};
      const bool undrawn = up.any;
      bool whole = undrawn || w.face;  // lane gable1: a sloping head, by its height at each place
      for (Cell& c : places) {
        if (undrawn) std::tie(c.from, c.to) = up.gaps[static_cast<std::size_t>(&c - places.data())];
        if (!w.square) continue;
        for (std::size_t q = 0; q < runs.size(); ++q) {
          const Run& r = runs[q];
          if (r.slanted || !beamRole(r.kind) || r.alongX != w.alongX || std::abs(offLine(r, c.x, c.y)) > 100 || !reaches(r, c.x, c.y, 60)) continue;
          if (r.top > w.z0 + 1000 && (c.head > r.top + 300 || c.to > std::max(c.from, r.top) + 1)) c.over.push_back(q);
        }
        std::sort(c.over.begin(), c.over.end(), [&](std::size_t a, std::size_t b) { return runs[a].top < runs[b].top; });
        whole = whole || !c.over.empty();
      }
      if (whole) split.insert(w.id);
      double lostFrom = 0, lostTo = 0;
      const auto told = [&] {
        if (lostTo - lostFrom > 150) lose(w.x + (lostFrom + lostTo) / 2 * w.ux, w.y + (lostFrom + lostTo) / 2 * w.uy, lostTo - lostFrom);
        lostFrom = lostTo = 0;
      };
      for (int k = 0; k < cells; ++k) {
        const Cell& c = places[static_cast<std::size_t>(k)];
        const auto height = [&](double lo, double hi) {
          return std::max(0.0, std::min(hi, c.head) - std::max(lo, w.z0)) + std::max(0.0, std::min(hi, c.to) - std::max(lo, c.from));
        };
        double upTo = c.over.empty() ? 1e300 : runs[c.over.front()].top;
        for (std::size_t n = 0; n < c.over.size(); ++n) {
          double next = 1e300;  // (two beams at one height both take it)
          for (std::size_t m = n + 1; m < c.over.size() && next > 1e299; ++m)
            if (runs[c.over[m]].top > runs[c.over[n]].top + 100) next = runs[c.over[m]].top;
          give(c.over[n], c.x, c.y, height(runs[c.over[n]].top, next) * step);
        }
        // the wall's foot
        const double foot = (c.over.empty() ? height(-1e300, 1e300) : height(-1e300, upTo)) * step;
        bool held = false;
        if (w.square)
          for (std::size_t q = 0; q < runs.size(); ++q) {
            const Run& r = runs[q];
            if (r.alongX != w.alongX || std::abs(r.top - w.z0) > 300 || std::abs(offLine(r, c.x, c.y)) > 100 || !reaches(r, c.x, c.y, 200)) continue;
            held = true;
            if (whole && !r.slanted && reaches(r, c.x, c.y, step)) give(q, c.x, c.y, foot);
          }
        const bool upper = upperFloor(w.z0);
        if (!held && !upper)
          held = std::any_of(groundHeld.begin(), groundHeld.end(), [&](const Box& b) {
            return c.x >= b.x0 - 100 && c.x <= b.x1 + 100 && c.y >= b.y0 - 100 && c.y <= b.y1 + 100 && std::abs(b.z1 - w.z0) <= 300;
          });
        if (!held) {
          // On the floor: the beams of each direction next to it on both sides share it as a floor between them would (each direction
          // the whole, as the floor's own load: more, not less).
          for (const bool alongX : {true, false}) {
            int below = -1, above = -1, on = -1;
            for (std::size_t q = 0; q < runs.size(); ++q) {
              const Run& r = runs[q];
              if (r.slanted || !beamRole(r.kind) || r.alongX != alongX || std::abs(r.top - w.z0) > 300 || !reaches(r, c.x, c.y, 60)) continue;
              const double d = offLine(r, c.x, c.y);
              if (std::abs(d) <= r.width / 2 + (w.square && w.alongX == alongX ? w.thick / 2 : 25)) on = static_cast<int>(q);
              else if (d > 0 && (below < 0 || r.line > runs[static_cast<std::size_t>(below)].line)) below = static_cast<int>(q);
              else if (d < 0 && (above < 0 || r.line < runs[static_cast<std::size_t>(above)].line)) above = static_cast<int>(q);
            }
            if (on >= 0) give(static_cast<std::size_t>(on), c.x, c.y, foot), held = true;
            else if (below >= 0 && above >= 0) {
              const auto lo = static_cast<std::size_t>(below), hi = static_cast<std::size_t>(above);
              const double part = offLine(runs[lo], c.x, c.y) / (runs[hi].line - runs[lo].line);
              give(lo, c.x, c.y, foot * (1 - part)), give(hi, c.x, c.y, foot * part), held = true;
            }
          }
          if (!held && !upper) held = true;  // (the ground's floor: on the slab or its own footing)
        }
        const double t = w.t0 + k * step;
        if (held) told();
        else {
          if (lostTo <= lostFrom) lostFrom = t;
          lostTo = t + step;
        }
      }
      told();
    }
  }
  if (!lostWalls.empty()) {
    std::string list;
    for (const auto& n : lostWalls) list += (list.empty() ? "" : "、") + n;
    assumptions.push_back("受ける梁が読めなかった上の階の壁（荷重はどの梁にも載せていません。近くの梁は未評価にしました）：" + list);
  }
  // ---- the balconies (lane beamgap3): one body, its floor and its rail. Its weight goes to the beams under its floor, the ones on both
  // sides of a place by the lever rule, each direction the whole. The live load is there as the floor's between those beams (令第85条の表
  // （八）: a balcony takes the numbers of （一）); a beam that takes no floor gets it here.
  std::vector<std::string> lostBalconies;
  std::vector<std::pair<construction::RoofFitLoop, double>> decks;  // lane structload1: where a balcony is, and its floor's top
  {
    const json others = json::parse(document.settings().seismicInputs, nullptr, false);
    std::optional<double> weight;
    if (others.is_object() && others.contains("others") && others.at("others").is_object())
      if (const json given = others.at("others").value("balcony", json::object()); given.is_object() && given.contains("value") && given.at("value").is_number()) weight = given.at("value").get<double>();
    for (const auto& o : document.objects()) {
      if (attr(o, document, "kind") != "balcony") continue;
      const auto box = boxOf(document, o);
      if (!box) continue;
      const json made = json::parse(attr(o, document, "balcony"), nullptr, false);
      construction::RoofFitLoop outline = {{box->x0, box->y0}, {box->x1, box->y0}, {box->x1, box->y1}, {box->x0, box->y1}};
      double top = box->z0 + 150, thick = 150;
      const auto number = [&](const char* key) { return made.is_object() && made.contains(key) && made.at(key).is_number() ? std::optional<double>(made.at(key).get<double>()) : std::nullopt; };
      // (as made: moved by hand, its box is what is left to go by)
      if (made.is_object() && made.contains("min") && made.at("min").is_array() && made.at("min").size() == 3 && std::abs(made.at("min")[0].get<double>() - box->x0) < 5 &&
          std::abs(made.at("min")[1].get<double>() - box->y0) < 5 && std::abs(made.at("min")[2].get<double>() - box->z0) < 5) {
        top = number("top").value_or(top), thick = number("thickness").value_or(thick);
        if (made.contains("outline") && made.at("outline").is_array() && made.at("outline").size() >= 3) {
          outline.clear();
          for (const auto& p : made.at("outline")) outline.push_back({p.at(0).get<double>(), p.at(1).get<double>()});
        }
      } else if (const auto z0 = made.is_object() && made.contains("min") && made.at("min").is_array() && made.at("min").size() == 3 ? std::optional<double>(made.at("min")[2].get<double>()) : std::nullopt; z0 && number("top")) {
        top = *number("top") + box->z0 - *z0, thick = number("thickness").value_or(thick);
      }
      decks.emplace_back(outline, top);
      const auto near = [&](const Run& r) { return !r.slanted && beamRole(r.kind) && r.top >= top - thick - 300 && r.top <= top + 100; };
      const double cell = 100;
      double whole = 0, lost = 0;
      for (double x = box->x0 + cell / 2; x < box->x1; x += cell)
        for (double y = box->y0 + cell / 2; y < box->y1; y += cell) {
          if (!inside(outline, x, y)) continue;
          const double area = cell * cell / 1e6;
          whole += area;
          bool held = false;
          const auto give = [&](int q, double part) {
            Run& r = runs[static_cast<std::size_t>(q)];
            const double at = std::clamp(r.alongX ? x : y, r.a, r.b) - r.a;
            held = true;
            if (!weight) r.wallUnknown["バルコニー「" + o.name + "」の床と手すりの重さが入っていません（令第84条の表に行がありません。「建物の重さと地震力」の窓の「バルコニーの床と手すり」に、値 N/㎡ と出典を入れます）"].push_back(at);
            else r.wallLoad.emplace_back(at, *weight * area * part);
            if (floorRole(r.kind)) return;
            if (live.known) r.deckLoad.emplace_back(at, live.value * area * part);
            else r.wallUnknown["床の積載荷重が未入力です"].push_back(at);
          };
          for (const bool alongX : {true, false}) {
            int below = -1, above = -1, on = -1;
            for (std::size_t q = 0; q < runs.size(); ++q) {
              const Run& r = runs[q];
              const double along = alongX ? x : y, d = (alongX ? y : x) - r.line;
              if (r.alongX != alongX || !near(r) || along < r.a - 60 || along > r.b + 60) continue;
              if (std::abs(d) <= r.width / 2 + 25) on = static_cast<int>(q);
              else if (d > 0 && (below < 0 || r.line > runs[static_cast<std::size_t>(below)].line)) below = static_cast<int>(q);
              else if (d < 0 && (above < 0 || r.line < runs[static_cast<std::size_t>(above)].line)) above = static_cast<int>(q);
            }
            const auto off = [&](int q) { return std::abs((alongX ? y : x) - runs[static_cast<std::size_t>(q)].line); };
            if (on >= 0) give(on, 1);
            else if (below >= 0 && above >= 0) {
              const double part = off(below) / (off(below) + off(above));
              give(below, 1 - part), give(above, part);
            } else if (const int only = below >= 0 ? below : above; only >= 0 && off(only) <= 300) {
              give(only, 1);  // (its edge past the last beam)
            }
          }
          if (!held) lost += area;
        }
      if (lost > 0.05 * whole && upperFloor(top)) {
        lostBalconies.push_back("「" + o.name + "」");
        for (std::size_t q = 0; q < runs.size(); ++q) {
          const Run& r = runs[q];
          const double x0 = r.alongX ? r.a : r.line, x1 = r.alongX ? r.b : r.line, y0 = r.alongX ? r.line : r.a, y1 = r.alongX ? r.line : r.b;
          if (!r.slanted && std::abs(r.top - top) <= 600 && x0 < box->x1 + 300 && x1 > box->x0 - 300 && y0 < box->y1 + 300 && y1 > box->y0 - 300)
            lacks(static_cast<int>(q), "バルコニー「" + o.name + "」の床を両側で受ける梁が読めないので、そこから来る荷重が出せません");
        }
      }
    }
  }
  if (!lostBalconies.empty()) {
    std::string list;
    for (const auto& n : lostBalconies) list += (list.empty() ? "" : "、") + n;
    assumptions.push_back("床を受ける梁が読めないバルコニー（取り付く梁は未評価にしました）：" + list);
  }
  // ---- lane structfig1: what the person weighed for the earthquake and hangs on the frame, where the columns' axial force has it: a 出窓・庇 on the
  // beam of its wall, a ceiling's 断熱材 on the nearest beams over it.
  {
    std::vector<shares::LevelBeam> level;
    for (std::size_t q = 0; q < runs.size(); ++q)
      if (const Run& r = runs[q]; !r.slanted && beamRole(r.kind)) level.push_back({static_cast<int>(q), r.alongX, r.line, r.a, r.b, r.top});
    const auto overCeiling = shares::otherWeight(document, "insulation_ceiling");
    for (const auto& o : document.objects()) {
      const std::string kind = attr(o, document, "kind");
      const bool bay = kind == "baywindow", canopy = kind == "canopy";
      if (!bay && !canopy && !(kind == "ceiling" && overCeiling && shares::insulated(o, {}))) continue;
      const auto b = boxOf(document, o);
      if (!b) continue;
      if (bay || canopy) {
        const auto weight = shares::otherWeight(document, bay ? "bay_window" : "canopy");
        const auto on = weight ? shares::hangPlace(level, {b->x0, b->y0, b->z0, b->x1, b->y1, b->z1}, ground) : shares::HangPlace{};
        if (on.index < 0) continue;
        Run& r = runs[static_cast<std::size_t>(on.index)];
        const double n = *weight * (bay ? 1.0 : overhangAreaM2(document, o));
        for (int k = 0; k < 10; ++k) r.wallLoad.emplace_back(on.a + (k + 0.5) * (on.b - on.a) / 10 - r.a, n / 10);
        continue;
      }
      std::vector<std::vector<construction::RoofFitLoop>> faces;
      shares::topFaces(document.worldShape(o), faces);
      const int nx = std::max(1, static_cast<int>(std::ceil((b->x1 - b->x0) / 100))), ny = std::max(1, static_cast<int>(std::ceil((b->y1 - b->y0) / 100)));
      const double dx = (b->x1 - b->x0) / nx, dy = (b->y1 - b->y0) / ny;
      for (int i = 0; i < nx; ++i)
        for (int j = 0; j < ny; ++j) {
          const double x = b->x0 + (i + 0.5) * dx, y = b->y0 + (j + 0.5) * dy;
          bool in = faces.empty();
          for (const auto& face : faces) {
            bool here = false;
            for (const auto& loop : face) here ^= shares::inOutline(loop, x, y);
            in = in || here;
          }
          if (!in) continue;
          int best = -1;
          double least = 2000;
          for (const auto& u : level) {
            if (u.top <= b->z0 || u.top >= b->z1 + 1500) continue;
            if (const double off = segDistance(runs[static_cast<std::size_t>(u.index)], x, y); off <= least) least = off, best = u.index;
          }
          if (best < 0) continue;
          Run& r = runs[static_cast<std::size_t>(best)];
          r.wallLoad.emplace_back(std::clamp(r.alongX ? x : y, r.a, r.b) - r.a, *overCeiling * dx * dy / 1e6);
        }
    }
  }
  if (!roofs.byShape.empty() || !roofs.unread.empty()) {
    std::string read, unread;
    for (const auto& n : roofs.byShape) read += (read.empty() ? "" : "、") + n;
    for (const auto& u : roofs.unread) unread += (unread.empty() ? "" : "、") + u.name;
    if (!read.empty()) assumptions.push_back("形を手で変えた屋根は、いまの形の下の面から重さを拾いました：" + read);
    if (!unread.empty()) assumptions.push_back("形を手で変えていて面が読めない屋根（下の梁は未評価にしました）：" + unread);
  }
  // ---- the floor: the lowest floor has no ceiling under it
  double lowestFloorTop = 1e300;
  for (const auto& r : runs)
    if (floorRole(r.kind)) lowestFloorTop = std::min(lowestFloorTop, r.top);
  // Lane beamgap1: the lowest floor that has beams may be the 2nd one (the 1st on 大引 or a slab): the ceiling under it was left out.
  bool ceilingUntold = false;
  const LoadValue floorGiven = loadValueFor(document, "floor");
  LoadValue floor = floorGiven;
  if (!floor.known) {
    const auto* row = loadTableRow("floor_tatami");
    floor.known = true, floor.value = row->value;
    assumptions.push_back("床の仕上げを選んでいないので、木造の床の行の大きい方（畳敷 340 N/㎡）で見ました（構造・材料の入力 › 荷重 の「1階の床」と同じ入力）");
  }
  // Lane beamgap1: the upper floors' own row (the columns' check takes it; here the 1st floor's was taken for every floor).
  LoadValue floorUpper = loadValueFor(document, "floor_upper");
  if (!floorUpper.known) floorUpper = floor;
  // Lane loadsets1: the loads chosen from a public document, with it: they stay with the numbers.
  for (const auto& t : chosenLoadSources(document)) assumptions.push_back("選んだ荷重の組　" + t);
  const double deflectionLive = live.from == "given" ? live.value : 600;
  assumptions.push_back(live.from == "given" ? "積載荷重は入力の値を、応力にもたわみにも使いました"
                                             : "積載荷重：応力は令第85条の表（一）（い）1,800 N/㎡（大ばりと読めば（ろ）1,300 N/㎡ を使える所を、多めに）、たわみは告示第1459号 第二 一 により（は）600 N/㎡");
  for (const auto& t : purlinReadings) assumptions.push_back(t);
  if (!readings.empty()) {
    std::string list;
    for (const auto& r : readings) list += (list.empty() ? "" : "、") + r.get<std::string>();
    assumptions.push_back("表に行が無い物は、いちばん近い行で読み替えました（要確認。構造・材料の入力 › 荷重 で行を選ぶか、製品の値と出典を入れると置き換わります）：" + list);
  }
  const auto tellPlaces = [&](std::vector<std::string> places, const std::string& before, const std::string& after) {  // lane beamend1
    std::sort(places.begin(), places.end());
    places.erase(std::unique(places.begin(), places.end()), places.end());
    if (places.empty()) return;
    std::string list;
    for (std::size_t n = 0; n < places.size() && n < 6; ++n) list += (n ? "、" : "") + places[n];
    assumptions.push_back(before + list + (places.size() > 6 ? " ほか " + num(static_cast<double>(places.size() - 6), 0) + " か所" : "") + after);
  };
  tellPlaces(apartFrom, "柱の上の受け梁が上の梁に触れていない所は、支えに数えていません（かっこの中はすき間）：", "。すき間が無い納まりなら、受け梁の高さを直します（要確認）");
  tellPlaces(throughJoint, "柱の頭が、そこで横に付く成の大きい梁の下端にあり、この梁の下端まで届いていない所は、仕口で柱に渡ると見て支えに数えました（かっこの中は離れ）：", "。柱の頭の納まりを決めます（要確認）");
  tellPlaces(slopedPoints, "登り梁の間隔が支えの間の半分より広い梁と、載る柱・束ごとに掛かる登り梁の数がそろわない梁は、屋根の荷重を、登り梁の付く所に集めて載せました（登り梁と登り梁の間・軒の出は、てこの割合で）：", "。登り梁そのものの断面は計算していません");
  tellPlaces(slopedAtPost, "登り梁の足元が、桁との交わりで小屋梁の端にも触れる所は、そこの屋根の荷重を桁が受け、支えの柱へ渡ると見ました（小屋梁の曲げには入れていません）：", "");
  if (!lostRoofs.empty()) {
    std::string list;
    for (const auto& n : lostRoofs) list += (list.empty() ? "" : "、") + n;
    assumptions.push_back("屋根の荷重を受ける母屋・棟木・桁が見つからない屋根（その屋根の荷重はどの梁にも載せていません）：" + list);
  }
  const auto timber = beamTimberOf(document);
  // Is there a floor (床板・床) at this place?
  std::vector<std::pair<Box, TopoDS_Shape>> floorBodies;
  for (const auto& o : document.objects())
    if (const std::string kind = attr(o, document, "kind"); kind == "slab" || kind == "floor_sheathing")
      if (const auto b = boxOf(document, o)) floorBodies.emplace_back(*b, document.worldShape(o));
  const auto floorAt = [&](double x, double y, double z) {
    return std::any_of(floorBodies.begin(), floorBodies.end(), [&](const auto& f) {
      const Box& b = f.first;
      if (x < b.x0 || x > b.x1 || y < b.y0 || y > b.y1 || std::abs(b.z1 - z) > 300) return false;
      try {
        // (on its top face: a board cut at a column is a compound, whose inside is not told; lane gable2)
        BRepExtrema_DistShapeShape apart(BRepBuilderAPI_MakeVertex(gp_Pnt(x, y, b.z1)).Vertex(), f.second);
        return apart.IsDone() && (apart.InnerSolution() || apart.Value() <= 5);
      } catch (const Standard_Failure&) {
        return true;
      }
    });
  };
  // Lane gable2 (codereview12): the floor a run takes, place by place: `once` false takes the whole of its width.
  struct FloorBit {
    double from = 0, to = 0, wide = 0, deadWide = 0;  // along the run; mm of floor; those of them that are a balcony's
    double both = 0;                                  // the width to the beams beside it, whoever takes the floor
    std::array<double, 2> part{}, half{};             // below / above: the share it takes of the half width there
  };
  const auto floorBits = [&](const Run& r, double from, double to, double x0, double x1, bool once) {
    std::vector<FloorBit> out;
    for (const auto& s : around.sections(r.alongX, r.line, r.top, from, to, x0, x1)) {
      FloorBit bit;
      bit.from = s.from, bit.to = s.to;
      const double at = (s.from + s.to) / 2;
      for (const std::size_t side : {std::size_t{0}, std::size_t{1}}) {
        const auto& beam = side == 0 ? s.below : s.above;
        if (!beam) continue;
        const double cross = r.line + (*beam - r.line) / 4, x = r.alongX ? at : cross, y = r.alongX ? cross : at;
        // On an end past the supports a side counts where the beam beside it goes that far too, or a floor is there.
        const bool past = at < from || at > to;
        if (past && !around.beside(r.alongX, r.line, r.top, at, side == 0 ? -1 : 1) && !floorAt(x, y, r.top)) continue;
        bit.half[side] = std::abs(*beam - r.line) / 2;
        bit.part[side] = once ? floorPart(r.alongX, x, y, r.top) : 1.0;
        bit.both += bit.half[side];
        const double wide = bit.half[side] * bit.part[side];
        bit.wide += wide;
        if (wide > 0 && std::any_of(decks.begin(), decks.end(), [&](const auto& k) { return std::abs(k.second - r.top) <= 600 && inside(k.first, x, y); }) && !floorAt(x, y, r.top)) bit.deadWide += wide;
      }
      out.push_back(bit);
    }
    return out;
  };
  // The guard: every place of every floor on beams is taken by them once in all. What is short makes the beams round it 未評価.
  // (Twice: a bay whose beams all stand on columns is taken both ways, on the heavy side. It is told, not refused.)
  json floorBalance;
  {
    struct Patch {
      double x0, x1, y0, y1, z, part;
    };
    std::vector<Patch> patches;
    std::vector<double> own(runs.size(), 0);
    for (std::size_t i = 0; i < runs.size(); ++i) {
      const Run& r = runs[i];
      if (r.slanted || !floorRole(r.kind)) continue;
      const bool held = r.noSupport.empty();
      const auto lay = [&](double from, double to, double x0, double x1) {
        for (const auto& s : around.sections(r.alongX, r.line, r.top, from, to, x0, x1))
          if (around.slanted(r.alongX, r.line, r.top, s)) lacks(static_cast<int>(i), kSlantBeside);
        for (const FloorBit& bit : floorBits(r, from, to, x0, x1, true))
          for (const std::size_t side : {std::size_t{0}, std::size_t{1}}) {
            if (bit.part[side] * bit.half[side] <= 0) continue;
            const double c0 = side == 0 ? r.line - bit.half[side] : r.line, c1 = side == 0 ? r.line : r.line + bit.half[side];
            patches.push_back(r.alongX ? Patch{bit.from, bit.to, c0, c1, r.top, bit.part[side]} : Patch{c0, c1, bit.from, bit.to, r.top, bit.part[side]});
            own[i] += (bit.to - bit.from) * bit.part[side] * bit.half[side] / 1e6;
          }
      };
      if (!held) lay(r.a, r.b, r.a, r.b);  // (not worked out: what it would take is not lost)
      else
        for (std::size_t j = 0; j + 1 < r.sup.size(); ++j)
          lay(r.sup[j], r.sup[j + 1], j == 0 && r.sup[j] - r.a > 150 ? r.a : r.sup[j], j + 2 == r.sup.size() && r.b - r.sup[j + 1] > 150 ? r.b : r.sup[j + 1]);
    }
    constexpr double step = 100, off = 53.7;
    std::vector<double> levels;
    std::set<std::tuple<std::size_t, long, long>> seen;
    std::vector<double> lost(runs.size(), 0);
    double whole = 0, shortArea = 0, twice = 0;
    for (const auto& [b, shape] : floorBodies) {
      const double z = b.z1;
      std::vector<const Patch*> here;
      for (const Patch& p : patches)
        if (std::abs(p.z - z) <= 300 && p.x0 < b.x1 && p.x1 > b.x0 && p.y0 < b.y1 && p.y1 > b.y0) here.push_back(&p);
      std::vector<std::size_t> close;
      for (std::size_t q = 0; q < runs.size(); ++q)
        if (floorRole(runs[q].kind) && !runs[q].slanted && std::abs(runs[q].top - z) <= 300) close.push_back(q);
      if (close.empty()) continue;  // (on the ground)
      std::size_t level = 0;
      while (level < levels.size() && std::abs(levels[level] - z) > 150) ++level;
      if (level == levels.size()) levels.push_back(z);
      GProp_GProps solid;
      BRepGProp::VolumeProperties(shape, solid);
      const bool plain = std::abs(solid.Mass()) > 0.999 * (b.x1 - b.x0) * (b.y1 - b.y0) * (b.z1 - b.z0) - 1;
      BRepClass3d_SolidClassifier within;
      if (!plain) within.Load(shape);
      for (long ix = std::lround(std::floor(b.x0 / step)); ix * step + off < b.x1; ++ix)
        for (long iy = std::lround(std::floor(b.y0 / step)); iy * step + off < b.y1; ++iy) {
          const double x = ix * step + off, y = iy * step + off;
          if (x < b.x0 || y < b.y0) continue;
          if (!plain) {
            within.Perform(gp_Pnt(x, y, (b.z0 + b.z1) / 2), 1e-3);
            if (within.State() != TopAbs_IN) continue;
          }
          if (!seen.insert({level, ix, iy}).second) continue;
          // (over a beam or by it, past its centre line to the wall's face: half a wall and the finish)
          bool over = false;
          std::array<int, 4> round{-1, -1, -1, -1};
          for (const std::size_t q : close) {
            const Run& r = runs[q];
            if (segDistance(r, x, y) <= 150) {
              over = true;
              break;
            }
            const double along = r.alongX ? x : y, d = (r.alongX ? y : x) - r.line;
            if (along < r.a - FloorAround::kPast || along > r.b + FloorAround::kPast) continue;
            int& nearest = round[(r.alongX ? 0 : 2) + (d > 0 ? 0 : 1)];
            if (nearest < 0 || std::abs(d) < std::abs((r.alongX ? y : x) - runs[static_cast<std::size_t>(nearest)].line)) nearest = static_cast<int>(q);
          }
          if (over || std::all_of(round.begin(), round.end(), [](int q) { return q < 0; })) continue;
          double taken = 0;
          for (const Patch* p : here)
            if (x >= p->x0 && x < p->x1 && y >= p->y0 && y < p->y1) taken += p->part;
          const double area = step * step / 1e6;
          whole += area;
          if (taken > 1.001) twice += area * (taken - 1);
          if (taken > 0.999) continue;
          shortArea += area * (1 - taken);
          for (const int q : round)
            if (q >= 0) lost[static_cast<std::size_t>(q)] += area * (1 - taken);
        }
    }
    for (std::size_t q = 0; q < runs.size(); ++q)
      if (lost[q] > std::max(0.05, 0.01 * own[q]))
        lacks(static_cast<int>(q), "この梁のそばの床 " + num(lost[q], 1) + "㎡ が、どの梁にも載っていません（床の面積の釣り合いが合わないので、受ける床の幅が読めません）");
    const auto round2 = [](double v) { return std::round(v * 100) / 100; };
    floorBalance = {{"floor_m2", round2(whole)}, {"short_m2", round2(shortArea)}, {"both_ways_m2", round2(twice)}, {"balanced", shortArea <= 0.05}};
    if (shortArea > 0.05) assumptions.push_back("床の面積の照らし合わせ：床 " + num(whole, 1) + "㎡ のうち " + num(shortArea, 1) + "㎡ が、どの梁にも載っていません（そばの梁は未評価にしました）");
  }
  // ---- spans, worked from the top down
  struct Span {
    bool done = false, known = false, over = false, sagOpen = false;
    std::vector<std::string> missing;
    double L = 0, sigma = 0, fb = 0, tau = 0, fs = 0, ratio = 0, left = 0, right = 0, moment = 0, shear = 0;
    double sagRatio = 0;
    double roofSagMm = 0;  // base500: a roof's beam's たわみ (the creep's 2 in it), told as a size only
    std::string sagText, status, text;
    int sizeTable = 0;     // lane wood2: 集成材's 寸法調整係数, and its words
    std::string sizeText;
    double columnsN = 0, wallsN = 0, floorN = 0, liveN = 0, width = 0, roofN = 0;
    std::array<double, 2> endPosts{};  // lane frameends1: the posts right over its supports, N
    bool hangRules = false;  // the largest moment is that of an end past its last support
    double snowLeft = 0, snowRight = 0;                 // lane member1: S's reactions; G + P + a S below
    std::array<double, 3> snowMoment{}, snowShear{};
    std::string timber;
    std::array<std::vector<std::array<double, 3>>, 2> past;  // lane beamgap3: the loads on the ends past the supports (BeamLine)
    std::array<std::vector<std::string>, 2> pastMissing;     // and what is not known of them
    std::vector<std::string> floorMissing;                   // a floor beside it with no beam to share it
    std::array<double, 2> pastMoment{}, pastLoad{}, pastSnowMoment{}, pastSnowLoad{};  // lane structbase2: BeamSpanForces has them too
    double upward = 1, sagLeft = 0, sagRight = 0, youngs = 0;  // lane beam2: the reactions under the たわみ's loads
    std::string youngsText;
    Loads stressOn, sagOn, snowOn;
  };
  std::vector<std::vector<Span>> spans(runs.size());
  const bool told = out != nullptr;  // lane beam2: the loads are kept
  double plainWallsN = 0;            // lane structfig1: of the walls that are not taken place by place
  for (std::size_t i = 0; i < runs.size(); ++i) spans[i].resize(runs[i].noSupport.empty() ? runs[i].sup.size() - 1 : 0);
  std::vector<std::string> noFloor;  // lane beamgap1: the floor beams with no beam beside them
  std::set<std::pair<std::size_t, std::size_t>> visiting;
  std::function<Span&(std::size_t, std::size_t)> work = [&](std::size_t i, std::size_t j) -> Span& {
    Span& w = spans[i][j];
    if (w.done || visiting.count({i, j})) return w;
    visiting.insert({i, j});
    const Run& r = runs[i];
    const double from = r.sup[j], to = r.sup[j + 1], L = to - from;
    w.L = L;
    const auto note = [&](const std::string& m) {
      if (std::find(w.missing.begin(), w.missing.end(), m) == w.missing.end()) w.missing.push_back(m);
    };
    Loads dead, liveU, carried;  // dead: N at x; liveU: per 1 N/m2; carried: points
    Loads carriedSag;            // lane beam2: carried, with the たわみ's live load (lane structload1: what check_beams works out too)
    // Lane beamgap1: what is on an end past the run's first / last support (posts, beams, walls, the floor) was dropped, and the roof
    // there was put on the support with no moment. A load F at `past` mm out gives F x past at the support (a cantilever's moment; G + P
    // and S apart) and F (1 + past / L) to it. (The lift at the other support is not taken off.)
    const bool firstSpan = j == 0, lastSpan = j + 2 == r.sup.size();
    std::array<double, 2> hang{}, hangSnow{}, hangN{}, hangSnowN{};  // the moments at the supports, and the loads themselves
    bool onFloor = false;
    const auto put = [&](Loads& list, double pos, double n, std::array<double, 2>* turn) {
      const double past = pos < 0 ? -pos : pos > L ? pos - L : 0.0;
      list.emplace_back(std::clamp(pos, 0.0, L), n * (1 + past / L));
      if (turn) (*turn)[pos < 0 ? 0 : 1] += n * past;
      if (turn && past > 0) (turn == &hang ? hangN : hangSnowN)[pos < 0 ? 0 : 1] += n;
      if (turn == &hang && past > 0) w.past[pos < 0 ? 0 : 1].push_back({past, n, onFloor ? 1.0 : 0.0});
    };
    // The ends longer than what a post's half and a beam's end make: {from, to} from the span's start.
    std::vector<std::pair<double, double>> ends;
    if (firstSpan && from - r.a > 150) ends.emplace_back(r.a - from, 0.0);
    if (lastSpan && r.b - to > 150) ends.emplace_back(L, r.b - from);
    const auto noteAt = [&](const std::string& m, double pos) {  // (what is not known on an end is told apart)
      note(m);
      if (pos < -1 || pos > L + 1) w.pastMissing[pos < 0 ? 0 : 1].push_back(m);
    };
    // roof / ceiling cells it gets
    for (const std::string& m : roofMissing[i]) note(m);
    for (const auto& [x, n] : r.roofLoad) {
      const double pos = x + r.a - from;
      if ((pos >= 0 || firstSpan) && (pos < L || lastSpan)) put(dead, pos, n, &hang), w.roofN += n;
    }
    for (const auto& [x, n] : r.postLoad) {  // lane structload1
      const double pos = x + r.a - from;
      if ((pos >= 0 || firstSpan) && (pos < L || lastSpan)) put(dead, pos, n, &hang), w.roofN += n;
    }
    double ownN = 0;  // lane struct1: its own weight: not a load that was read
    if (frameWeight && roofFrameKind(r.kind)) {
      const double perMm = *frameWeight * r.width * r.depth / 1e9 * std::sqrt(1 + r.rise * r.rise);
      uniform(dead, 0, L, perMm, L);
      w.roofN += perMm * L;
      ownN = perMm * (L + (firstSpan ? from - r.a : 0) + (lastSpan ? r.b - to : 0));
      for (const auto& [x0, x1] : ends) put(dead, (x0 + x1) / 2, perMm * (x1 - x0), &hang), w.roofN += perMm * (x1 - x0);  // lane structmerge1: its ends too
    }
    Loads snowOn;  // lane member1
    for (const auto& [x, n] : r.snowLoad) {
      const double pos = x + r.a - from;
      if ((pos >= 0 || j == 0) && (pos < L || j + 2 == r.sup.size())) put(snowOn, pos, n, &hangSnow);
    }
    // walls on the line
    for (const auto& [x, n] : r.wallLoad) {
      const double pos = x + r.a - from;
      if ((pos >= 0 || firstSpan) && (pos < L || lastSpan)) {
        put(carried, pos, n, &hang), w.wallsN += n;
        put(carriedSag, pos, n, nullptr);
      }
    }
    for (const auto& [x, n] : r.deckLoad) {
      const double pos = x + r.a - from;
      if ((pos >= 0 || firstSpan) && (pos < L || lastSpan)) put(carried, pos, n, &hang), w.wallsN += n, put(carriedSag, pos, live.value > 0 ? n * deflectionLive / live.value : n, nullptr);
    }
    for (const auto& [what, where] : r.wallUnknown)
      for (const double x : where)
        if (const double pos = x + r.a - from; (pos >= 0 || firstSpan) && (pos < L || lastSpan)) {
          noteAt(what, pos);
          break;
        }
    for (const auto& wall : walls) {
      if (split.count(wall.id)) continue;  // lane beamgap2: taken place by place
      if (wall.alongX != r.alongX || std::abs((r.alongX ? wall.box.cy() : wall.box.cx()) - r.line) > 100 || wall.box.z0 < r.top - 300 || wall.box.z0 > r.top + 300) continue;
      const double wallFrom = r.alongX ? wall.box.x0 : wall.box.y0, wallTo = r.alongX ? wall.box.x1 : wall.box.y1;
      const double a = std::max(from, wallFrom), b = std::min(to, wallTo);
      std::vector<std::pair<double, double>> past;  // the parts on the ends past the supports
      for (const auto& [x0, x1] : ends)
        if (const double c = std::max(x0, wallFrom - from), e = std::min(x1, wallTo - from); e - c > 150) past.emplace_back(c, e);
      // Lane structfig1: what is nearer the support than that, and at a corner the wall's end past the beam's own (to its outer face, as the columns'
      // axial force has it), is on the support at once.
      double low = 0, high = 0;
      if (firstSpan) {
        const double start = r.a - wallFrom > 300 ? r.a : wallFrom;
        low = std::min(from, wallTo) - start;
        for (const auto& [c, e] : past) low -= c < 0 ? e - c : 0;
      }
      if (lastSpan) {
        const double end = wallTo - r.b > 300 ? r.b : wallTo;
        high = end - std::max(to, wallFrom);
        for (const auto& [c, e] : past) high -= c < 0 ? 0 : e - c;
      }
      low = std::max(0.0, low), high = std::max(0.0, high);
      if (b - a <= 1 && past.empty() && low + high <= 1) continue;
      const std::string type = wallType[wall.id];
      const LoadValue out = loadValueFor(document, "wall_out:" + type), in = loadValueFor(document, "wall_in:" + type);
      for (const auto& [side, v] : {std::pair<std::string, const LoadValue*>{"wall_out:", &out}, {"wall_in:", &in}})
        if (!v->known) {
          const std::string m = "梁の上の壁の重さ：" + loadPartLabel(side + type) + " に当たる令第84条の行が決まっていません";
          note(m);
          for (const auto& [c, e] : past) noteAt(m, (c + e) / 2);
        }
      if (!out.known || !in.known) continue;
      const double perMm = (150 + out.value + in.value + wallWool[wall.id]) * (wall.box.z1 - wall.box.z0) / 1e6;
      plainWallsN += perMm * (std::max(0.0, b - a) + low + high);
      for (const auto& [pos, mm] : {std::pair<double, double>{0, low}, {L, high}})
        if (mm > 1) put(carried, pos, perMm * mm, &hang), put(carriedSag, pos, perMm * mm, nullptr), w.wallsN += perMm * mm;
      if (b - a > 1) uniform(carried, a - from, b - from, perMm, L), w.wallsN += perMm * (b - a);
      if (b - a > 1) uniform(carriedSag, a - from, b - from, perMm, L);
      for (const auto& [c, e] : past) {
        put(carried, (c + e) / 2, perMm * (e - c), &hang), w.wallsN += perMm * (e - c), plainWallsN += perMm * (e - c);
        put(carriedSag, (c + e) / 2, perMm * (e - c), nullptr);
      }
    }
    // what a support of another run gets from the spans on both sides of it (nothing: not worked out)
    struct Reaction {
      double stress = 0, snow = 0, sag = 0;  // sag: lane beam2, with the たわみ's live load
    };
    const auto reactionAt = [&](std::size_t k, std::size_t s) -> std::optional<Reaction> {
      Reaction sum;
      // Lane codereview1: held in one place only, it is not worked out and its load is not known; so with an end that is not worked out.
      bool ok = !spans[k].empty() && runs[k].sup.front() - runs[k].a <= kEndMm && runs[k].b - runs[k].sup.back() <= kEndMm;
      for (const int side : {-1, 0}) {  // the span left of the support, the span right of it
        const long idx = static_cast<long>(s) + side;
        if (idx < 0 || idx >= static_cast<long>(spans[k].size())) continue;
        const Span& u = work(k, static_cast<std::size_t>(idx));
        if (!u.done || !u.known) {
          ok = false;
          continue;
        }
        sum.stress += side == -1 ? u.right : u.left;
        sum.snow += side == -1 ? u.snowRight : u.snowLeft;
        sum.sag += side == -1 ? u.sagRight : u.sagLeft;
      }
      if (!ok) return std::nullopt;
      return sum;
    };
    for (const HipLoad& h : hipLoads[i]) {  // lane beamgap3: through a hip / valley rafter
      if ((h.at < from - 1e-9 && !firstSpan) || (h.at >= to && !lastSpan)) continue;
      const auto got = reactionAt(h.run, h.sup);
      if (!got) {
        noteAt("隅木・谷木を通って来る母屋・棟木の荷重が出せません", h.at - from);
        continue;
      }
      if (got->stress > 0) put(carried, h.at - from, got->stress * h.share, &hang), w.columnsN += got->stress * h.share;
      if (got->sag > 0) put(carriedSag, h.at - from, got->sag * h.share, nullptr);
      if (got->snow > 0) put(snowOn, h.at - from, got->snow * h.share, &hangSnow);
    }
    // what stands on it: posts and beams whose reaction lands here
    for (std::size_t k = 0; k < runs.size(); ++k) {
      if (k == i) continue;
      for (std::size_t s = 0; s < runs[k].sup.size(); ++s) {
        if (runs[k].bearer[s] != static_cast<int>(i)) continue;
        const double at = runs[k].bearerAt[s];
        if ((at < from - 1e-9 && !firstSpan) || (at >= to && !lastSpan)) continue;
        const auto got = reactionAt(k, s);
        if (!got) {
          noteAt("この梁に載る柱・梁の荷重が出せません", at - from);
          continue;
        }
        const auto [reaction, snowReaction, sagReaction] = *got;
        if (sagReaction > 0) put(carriedSag, at - from, sagReaction, nullptr);
        if (reaction > 0 && runs[k].top > r.top + 600)  // lane frameends1: down through a post
          for (const int e : {0, 1})
            if (std::abs(at - (e == 0 ? from : to)) <= 60) w.endPosts[e] += reaction;
        if (reaction > 0) put(carried, at - from, reaction, &hang), w.columnsN += reaction;  // (told apart from the walls: load_kn had them twice)
        if (snowReaction > 0) put(snowOn, at - from, snowReaction, &hangSnow);
      }
    }
    // the floor
    const LoadRow* beamRow = nullptr;
    if (floorRole(r.kind)) {
      const std::vector<FloorBit> bits = floorBits(r, from, to, from, to, true);
      const auto sectionsHere = around.sections(r.alongX, r.line, r.top, from, to, from, to);
      const bool someBelow = std::any_of(sectionsHere.begin(), sectionsHere.end(), [](const auto& s) { return s.below.has_value(); });
      const bool someAbove = std::any_of(sectionsHere.begin(), sectionsHere.end(), [](const auto& s) { return s.above.has_value(); });
      for (const double side : {-1.0, 1.0}) {
        if (side < 0 ? someBelow : someAbove) continue;
        const double cross = r.line + side * (r.width / 2 + 250);
        bool there = false;
        for (const double k : {0.25, 0.5, 0.75}) there = there || floorAt(r.alongX ? from + k * L : cross, r.alongX ? cross : from + k * L, r.top);
        if (there) w.floorMissing.push_back("この梁の" + std::string(r.alongX ? (side < 0 ? "−Y" : "＋Y") : (side < 0 ? "−X" : "＋X")) + " 側に床がありますが、同じ向きの隣の梁が見つからないので、受ける床の幅が読めません"), note(w.floorMissing.back());
      }
      for (const FloorBit& bit : bits) w.width = std::max(w.width, bit.both);
      // Over 8 m the table has no 床ばり row: not evaluated, never read as the 8 m row (docs/406 その 13, no 読み替え).
      beamRow = loadTableRow(L <= 4000 + 1 ? "floor_beam_4m" : L <= 6000 + 1 ? "floor_beam_6m" : L <= 8000 + 1 ? "floor_beam_8m" : "");
      const bool high = upperFloor(r.top) || r.top > lowestFloorTop + 600, chosen = high && beamChosen.known;
      if (!beamRow && !chosen && w.width > 0) note("支えの間が " + num(L, 0) + " mm で、令第84条の床ばりの行（8 m 以下まで）にありません");
      if (!live.known) note("床の積載荷重が未入力です");
      const bool ceilingBelow = r.top > lowestFloorTop + 600 || (upperFloor(r.top) && ceiling.known);
      ceilingUntold = ceilingUntold || (w.width > 0 && !ceilingBelow && upperFloor(r.top));
      if (w.width > 0 && ceilingBelow && !ceiling.known) note("天井の重さ：天井に当たる令第84条の行が決まっていません（せっこうボード張の行は表にありません）");
      if ((beamRow || chosen) && live.known && (w.width <= 0 || !ceilingBelow || ceiling.known)) {
        const double d = (high ? floorUpper : floor).value + (w.width > 0 && ceilingBelow ? ceiling.value : 0) + (chosen ? beamChosen.value : beamRow->value);
        // Lane structload1: the width it takes straight from the floor at a place (from the span's start), cut where beams across begin.
        bool once = true;  // (a span that would be left with nothing at all takes its own width, as a bay on columns: 0 % is no answer)
        // A balcony's place has its own floor's weight (wallLoad above), so of the floor's rows it takes the 床ばり only; on an end past the
        // supports a side counts where the beam beside it goes that far too, or a floor is there.
        const double deckDead = chosen ? beamChosen.value : beamRow->value;
        if (w.columnsN + w.wallsN + w.roofN <= 1e-6) once = std::any_of(bits.begin(), bits.end(), [](const FloorBit& bit) { return bit.wide > 0; });
        const auto weightOf = [&](const FloorBit& bit) { return (bit.wide - bit.deadWide) * d + bit.deadWide * deckDead; };  // N/mm x 1e6
        for (const FloorBit& bit : once ? bits : floorBits(r, from, to, from, to, false)) {
          if (bit.wide <= 0) continue;
          const double x0 = bit.from - from, x1 = bit.to - from, weight = weightOf(bit);
          uniform(dead, x0, x1, weight / 1e6, L);
          uniform(liveU, x0, x1, 1.0 * bit.wide / 1e6, L);
          w.floorN += weight / 1e6 * (x1 - x0);
          w.liveN += live.value * bit.wide / 1e6 * (x1 - x0);
        }
        for (const auto& [e0, e1] : ends)  // lane beamgap1: the floor goes on over the end
          for (const FloorBit& bit : floorBits(r, from, to, from + e0, from + e1, once)) {
            const double x0 = bit.from - from, x1 = bit.to - from, out = e0 < 0 ? -(x0 + x1) / 2 : (x0 + x1) / 2 - L;
            const double area = bit.wide * (x1 - x0) / 1e6, deadN = weightOf(bit) * (x1 - x0) / 1e6;
            if (area <= 0) continue;
            onFloor = true;
            put(dead, (x0 + x1) / 2, deadN, &hang);
            onFloor = false;
            w.past[e0 < 0 ? 0 : 1].push_back({out, live.value * area, 1.0});
            put(liveU, (x0 + x1) / 2, area, nullptr);
            hang[e0 < 0 ? 0 : 1] += live.value * area * out;
            hangN[e0 < 0 ? 0 : 1] += live.value * area;
            w.floorN += deadN, w.liveN += live.value * area;
          }
      }
      if (w.width <= 0) {
        const std::string which = num(r.width, 0) + "×" + num(r.depth, 0) + (r.alongX ? "（Y " : "（X ") + num(r.line, 0) + "）";
        if (std::find(noFloor.begin(), noFloor.end(), which) == noFloor.end()) noFloor.push_back(which);
      }
    }
    // (nothing to carry was found: 0 % would read as a pass. Another span of a roof's member with a load tells that the roof was read)
    if (w.missing.empty() && r.roofLoad.empty() && w.roofN - ownN + w.wallsN + w.columnsN + w.floorN + w.liveN <= 1e-6) note("この支えの間に載る荷重（床・屋根・壁・柱・梁）が 1 つも読めません");
    const Timber t = timberFor(timber, r.kind == "purlin" || r.kind == "ridge" || r.kind == "sloped_beam" ? "roof_beam" : r.kind);
    if (!t.known) note(!t.why.empty() ? t.why : "梁の材（樹種・等級）が入っていません。申請 › 構造・材料の入力 › 梁の材 で、告示第1452号の行か、基準強度の値と出典を入れます（AI では set_beam_timber）");
    if (r.width <= 0 || L <= 1) note("梁の断面・支えの間が読めません");
    if (!w.missing.empty()) {
      w.done = true;
      visiting.erase({i, j});
      return w;
    }
    Loads stress = dead, sag = dead;
    stress.insert(stress.end(), carried.begin(), carried.end());
    sag.insert(sag.end(), carriedSag.begin(), carriedSag.end());
    for (const auto& [x, perUnit] : liveU) {
      stress.emplace_back(x, perUnit * live.value);
      sag.emplace_back(x, perUnit * deflectionLive);
    }
    const Forces f = forces(stress, L), g = forces(sag, L);
    w.sagLeft = g.left, w.sagRight = g.right;
    w.shear = spanShear(stress, L, hang, hangN);
    w.pastMoment = hang, w.pastLoad = hangN, w.pastSnowMoment = hangSnow, w.pastSnowLoad = hangSnowN;
    w.left = f.left, w.right = f.right, w.moment = std::max({f.moment, hang[0], hang[1]});
    w.hangRules = w.moment > f.moment * (1 + 1e-9);
    if (snow) {  // lane member1
      const Forces s = forces(snowOn, L);
      w.snowLeft = s.left, w.snowRight = s.right;
      constexpr std::array<double, 3> times{0.35, 0.7, 1.0};
      for (std::size_t k = 0; k < times.size(); ++k) {
        Loads both = stress;
        for (const auto& [x, n] : snowOn) both.emplace_back(x, n * times[k]);
        const Forces b = forces(both, L);
        w.snowMoment[k] = std::max({b.moment, hang[0] + times[k] * hangSnow[0], hang[1] + times[k] * hangSnow[1]}), w.snowShear[k] = spanShear(both, L, {hang[0] + times[k] * hangSnow[0], hang[1] + times[k] * hangSnow[1]},
                                   {hangN[0] + times[k] * hangSnowN[0], hangN[1] + times[k] * hangSnowN[1]});
      }
    }
    w.timber = t.text;
    if (told) {  // lane beam2
      w.sagOn = sag;
      w.stressOn = stress, w.snowOn = snowOn;
      w.youngs = std::max(0.0, t.e), w.youngsText = t.eText;
    }
    const double Z = r.width * r.depth * r.depth / 6, A = r.width * r.depth, I = r.width * r.depth * r.depth * r.depth / 12;
    w.sigma = w.moment / Z;
    if (r.rise != 0) {  // lane structfig1: along the slope
      BeamSpanForces slope;
      slope.rise = r.rise, slope.widthMm = r.width, slope.depthMm = r.depth;
      w.sigma += slope.slopeStress(w.shear);
    }
    w.tau = 1.5 * w.shear / A;
    w.upward = t.upward;
    w.fb = 1.1 * t.fbAt(r.depth) / 3;  // lane wood2: 集成材 by its depth
    // Lane structmerge1: over the support an end bends the beam upward (上側引張): 非対称異等級構成集成材 has the lower Fb of 負の曲げ there.
    if (const double most = std::max(hang[0] + hangSnow[0], hang[1] + hangSnow[1]); w.upward < 1 && most > f.moment * w.upward) w.fb *= w.upward, w.upward = 1;
    w.sizeTable = t.sizeTable;
    w.sizeText = t.factorText(r.depth);
    w.fs = 1.1 * t.fs / 3;
    w.sagText = "たわみ：告示第1459号の表は「床面に用いるはり」に限るので対象外";
    // base500 (compare3: 例題H's 小屋梁 of 7,280 mm between its supports read 「以内」 with not a word of its sag): the size, no verdict.
    if (!floorRole(r.kind)) {
      if (t.e > 0) {
        w.roofSagMm = deflection(sag, L, t.e * I) * 2 * (1 + r.rise * r.rise);  // (along the slope: longer, and the load square to it less)
        w.sagText += "。大きさは参考で、固定荷重だけ・変形増大係数 2 を入れて " + num(w.roofSagMm, 1) + " mm" + (w.roofSagMm > 0.05 ? "（支えの間の 1/" + num(L / w.roofSagMm, 0) + "）" : std::string());
      } else {
        w.sagText += "（ヤング係数を入れると、大きさを参考で出します）";
      }
    }
    if (floorRole(r.kind)) {
      if (r.depth / L > 1.0 / 12 + 1e-12) w.sagText = "たわみ：D/l ＞ 1/12 なので、告示第1459号 第一 により検証は要りません";
      else if (t.e <= 0) {
        w.sagOpen = true;
        w.sagText = "たわみ：未評価（D/l ＝ 1/" + num(L / r.depth, 1) + " ≦ 1/12 で検証が要りますが、ヤング係数が入っていません。構造・材料の入力 › 梁の材 の「" + beamRoleName(r.kind == "purlin" || r.kind == "ridge" ? "roof_beam" : r.kind) + "」（なければ「ほかの梁」）の行に、ヤング係数と出典を入れます）";
      } else {
        const double delta = deflection(sag, L, t.e * I), ratio = delta * 2 / L;
        w.sagRatio = ratio * 250;
        if (ratio > 1.0 / 250 + 1e-12) w.over = true;
        w.sagText = "たわみ " + num(delta, 1) + " mm × 変形増大係数 2 ÷ " + num(L, 0) + " ＝ 1/" + sagDenominatorText(ratio) + (ratio > 1.0 / 250 + 1e-12 ? " ＞ " : " ≦ ") + "1/250";
      }
    }
    if (w.sigma > w.fb + 1e-9 || w.tau > w.fs + 1e-9) w.over = true;
    w.ratio = std::max({w.sigma / w.fb, w.tau / w.fs, w.sagRatio});
    w.known = true;
    w.done = true;
    visiting.erase({i, j});
    return w;
  };
  // ---- the rows
  int longSpans = 0;
  std::vector<std::string> seatsTold;
  std::vector<std::pair<double, std::string>> needOf(runs.size());  // lane base522: the same, its depth and its way out
  std::vector<std::vector<BeamLine::Seat>> seatsOf(runs.size());  // lane wronganswer1: for the check of the beams under the upper columns
  // The force of one beam on a 受け金物 of its: the reactions of the spans on both sides; none when it cannot be worked out.
  const auto seatForce = [&](std::size_t i, const Run::Seat& seat) -> std::optional<double> {
    const Run& r = runs[i];
    if (!r.noSupport.empty() || r.sup.empty() || r.sup.front() - r.a > kEndMm || r.b - r.sup.back() > kEndMm || !r.shortPosts.empty()) return std::nullopt;
    for (std::size_t s = 0; s < r.sup.size(); ++s) {
      if (std::abs(r.sup[s] - seat.at) > 60) continue;
      double force = 0;
      if (s > 0) {
        const Span& w = work(i, s - 1);
        if (!w.known) return std::nullopt;
        force += w.right;
      }
      if (s < spans[i].size()) {
        const Span& w = work(i, s);
        if (!w.known) return std::nullopt;
        force += w.left;
      }
      return force;
    }
    return std::nullopt;
  };
  std::vector<std::pair<double, std::string>> roofSags;  // base500: over 1/250, the floor beams' figure
  int jointSeen = 0, jointOpen = 0;                       // base505: the beams looked at with the 仕口 taken off, and the ends with no share
  std::pair<double, std::string> jointMost{0, ""};
  std::vector<std::pair<double, std::string>> jointCuts;  // base505: over with the 仕口 taken off, though not without
  std::map<std::string, int> counts;
  std::map<std::string, std::map<std::string, int>> byKind, byStorey;
  json rows = json::array();
  std::vector<std::pair<double, std::string>> levelsByHeight;
  for (const auto& l : document.settings().levels) levelsByHeight.emplace_back(l.elevation, l.name);
  std::sort(levelsByHeight.begin(), levelsByHeight.end());
  for (std::size_t i = 0; i < runs.size(); ++i) {
    const Run& r = runs[i];
    std::string storey = "—";
    for (const auto& [z, name] : levelsByHeight)
      if (z <= r.top + 100) storey = name;
    const std::string kindName = r.kind == "purlin" ? "母屋" : r.kind == "ridge" ? "棟木" : r.kind == "sloped_beam" ? "登り梁" : beamRoleName(r.kind);
    const std::string head = r.slanted && r.rise == 0 ? calledAt(r) : kindName + " " + num(r.width, 0) + "×" + num(r.depth, 0);
    json row = {{"id", r.pieces.front()}, {"beams", r.pieces}, {"kind", r.kind}, {"name", kindName}, {"storey", storey}, {"axis", r.alongX ? "x" : "y"},
                {"line_mm", std::round(r.line)}, {"start_mm", std::round(r.a)}, {"end_mm", std::round(r.b)}, {"status", "not_evaluated"},
                {"reason", ""}, {"missing", json::array()}, {"length_mm", std::round(r.b - r.a)}, {"section", {{"width_mm", r.width}, {"depth_mm", r.depth}, {"smallest_of_pieces", false}}},
                {"spans", json::array()}, {"text", ""}};
    // Lane wallasd1 (docs/lanes/structurecalc.md): where the run is held, and by which other run (null: by a post that goes on down),
    // for the walls standing on it (WallLineCheck).
    row["supports"] = json::array();
    for (std::size_t s = 0; s < r.sup.size(); ++s)
      row["supports"].push_back({{"at_mm", r.sup[s]}, {"on", r.bearer[s] < 0 ? json(nullptr) : json(runs[static_cast<std::size_t>(r.bearer[s])].pieces.front())},
                                 {"on_at_mm", r.bearerAt[s]}});
    row["top_mm"] = r.top;
    if (const auto plane = planeOf.find(i); plane != planeOf.end()) row["carries_roof"] = {{"roof", fitted[plane->second.first].id}, {"plane", plane->second.second}};
    std::string status = "within";
    std::vector<std::string> missing;
    bool seatOver = false;
    if (!r.noSupport.empty()) {
      missing.push_back(r.noSupport);
      status = "not_evaluated";
      if (out) {  // lane member1: told, not left out
        BeamSpanForces f;
        f.id = r.pieces.front(), f.pieces = r.pieces, f.kind = r.kind, f.name = kindName, f.storey = storey, f.alongX = r.alongX;
        f.lineMm = r.line, f.fromMm = r.a, f.toMm = r.b, f.widthMm = r.width, f.depthMm = r.depth, f.missing = {r.noSupport};
        f.topMm = r.top, f.runStartMm = r.a, f.runEndMm = r.b, f.floorBeam = floorRole(r.kind);  // lane beam2
        out->push_back(std::move(f));
      }
    } else {
      // a beam end that runs past its last support (a cantilever) is not worked out
      if (r.sup.front() - r.a > kEndMm || r.b - r.sup.back() > kEndMm) missing.push_back("梁の端が支えの外に " + num(std::max(r.sup.front() - r.a, r.b - r.sup.back()), 0) + " mm 出ています（1,000 mm までの持ち出しは、片持ちの曲げを見ますが、それを超える持ち出しの計算は未対応です）");
      if (!r.shortPosts.empty()) missing.push_back(r.shortPosts);  // lane beamend1
      const std::vector<std::string> ofRun = missing;  // lane member1: the run's own, before its spans'
      std::size_t worst = 0, widest = 0;
      double worstRatio = -1;
      bool anyOver = false, anyOpen = false;
      for (std::size_t j = 0; j < spans[i].size(); ++j) {
        const Span& w = work(i, j);
        if (out) {  // lane member1
          BeamSpanForces f;
          f.id = r.pieces.front(), f.pieces = r.pieces, f.kind = r.kind, f.name = kindName, f.storey = storey, f.alongX = r.alongX;
          f.lineMm = r.line, f.fromMm = r.sup[j], f.toMm = r.sup[j + 1], f.spanMm = w.L, f.widthMm = r.width, f.depthMm = r.depth;
          f.known = w.known && ofRun.empty();
          f.missing = ofRun;
          for (const auto& m : w.missing)
            if (std::find(f.missing.begin(), f.missing.end(), m) == f.missing.end()) f.missing.push_back(m);
          f.momentNmm = w.moment, f.shearN = w.shear, f.snowMomentNmm = w.snowMoment, f.snowShearN = w.snowShear;
          f.fb = w.fb * 3 / 1.1, f.fbUpward = f.fb * w.upward, f.fs = w.fs * 3 / 1.1, f.timber = w.timber + w.sizeText;
          f.sagText = w.sagText, f.sagRatio = w.sagRatio, f.sagOpen = w.sagOpen;
          f.stressLoads = w.stressOn, f.sagLoads = w.sagOn, f.snowLoads = w.snowOn;  // lane beam2
          f.youngs = w.youngs, f.youngsText = w.youngsText;
          f.topMm = r.top, f.runStartMm = r.a, f.runEndMm = r.b, f.floorBeam = floorRole(r.kind);
          f.pastMomentNmm = w.pastMoment, f.pastN = w.pastLoad, f.pastSnowMomentNmm = w.pastSnowMoment, f.pastSnowN = w.pastSnowLoad;  // lane structbase2
          f.rise = r.rise;
          f.heldBy = {r.heldBy[j], r.heldBy[j + 1]};
          for (const std::size_t e : {std::size_t{0}, std::size_t{1}})
            if (const int on = r.bearer[j + e]; on >= 0) f.onRun[e] = runs[static_cast<std::size_t>(on)].pieces.front(), f.onRunMm[e] = r.bearerAt[j + e];
          out->push_back(std::move(f));
        }
        if (w.L > spans[i][widest].L + 0.5) widest = j;
        json sj = {{"from_mm", std::round(r.sup[j])}, {"to_mm", std::round(r.sup[j + 1])}, {"span_mm", std::round(w.L)}};
        if (!w.known) {
          for (const auto& m : w.missing)
            if (std::find(missing.begin(), missing.end(), m) == missing.end()) missing.push_back(m);
          sj["status"] = "not_evaluated";
        } else {
          sj["status"] = w.over ? "over" : w.sagOpen ? "not_evaluated" : "within";
          sj["bending_ratio"] = ratioRounded(w.sigma / w.fb, 2);
          sj["shear_ratio"] = ratioRounded(w.tau / w.fs, 2);
          sj["load_kn"] = std::round((w.columnsN + w.wallsN + w.floorN + w.liveN + w.roofN)) / 1000;
          anyOver = anyOver || w.over;
          anyOpen = anyOpen || w.sagOpen;
          if (w.ratio > worstRatio) worstRatio = w.ratio, worst = j;
        }
        row["spans"].push_back(sj);
      }
      // base500: the force on each 受け金物 (the reactions of the spans on both sides) against what its own document allows.
      for (const Run::Seat& seat : r.seats) {
        if (std::none_of(r.sup.begin(), r.sup.end(), [&](double at) { return std::abs(at - seat.at) <= 60; })) continue;
        // Lane codereview14: of every beam the same hardware holds (two that cross over the column), not each against the whole of it.
        double force = 0;
        bool known = true;
        int held = 0;
        const auto own = seatForce(i, seat);
        for (std::size_t k = 0; k < runs.size(); ++k)
          for (const Run::Seat& other : runs[k].seats) {
            if (other.column != seat.column) continue;
            ++held;
            const auto one = seatForce(k, other);
            known = known && one.has_value(), force += one.value_or(0);
          }
        const bool over = known && force > seat.capacityN * (1 + 1e-9);
        const std::string told = "受け金物「" + seat.product + "」（" + placeOf(r, seat.at) + "、柱の頭は " + num(seat.gap, 0) + " mm 下）：" +
                                 (known ? "長期の力 " + num(force / 1000, 2) + (held > 1 ? "（この金物に載る梁 " + std::to_string(held) + " 本の計）" : std::string()) + (over ? " ＞ " : " ≦ ") + "許容耐力 " + num(seat.capacityN / 1000, 2) + " kN（資料：" + seat.source + "）"
                                        : std::string("掛かる力が出せないので、許容耐力と比べていません"));
        row["seats"].push_back({{"at_mm", std::round(seat.at)}, {"product", seat.product}, {"source", seat.source}, {"gap_mm", std::round(seat.gap)}, {"capacity_kn", seat.capacityN / 1000},
                                {"force_kn", known ? json(std::round(force) / 1000) : json(nullptr)}, {"status", !known ? "not_evaluated" : over ? "over" : "within"}, {"text", told}});
        if (held > 1) row["seats"].back()["own_force_kn"] = own ? json(std::round(*own) / 1000) : json(nullptr);
        seatsTold.push_back(told);
        seatsOf[i].push_back({seat.at, known, over, told});
        seatOver = seatOver || over;
      }
      const bool beamOver = anyOver;  // lane codereview14: the beam's own is told beside the hardware's
      anyOver = anyOver || seatOver;
      if (anyOver) status = "over";
      else if (!missing.empty() || anyOpen) status = "not_evaluated";
      // Lane sheetfix1 (A-2): the widest span between supports, worked out or not (the worst of the worked-out ones may be a
      // short one beside it).
      const Span& wide = spans[i][widest];
      row["max_span_mm"] = std::round(wide.L);
      row["max_span_known"] = wide.known;
      if (worstRatio >= 0) {
        const Span& w = spans[i][worst];
        row["worst_span"] = {{"span_mm", std::round(w.L)}, {"load_kn", std::round(w.columnsN + w.wallsN + w.floorN + w.liveN + w.roofN) / 1000},
                             {"deflection_ratio", w.sagRatio > 0 ? json(ratioRounded(w.sagRatio, 2)) : json(nullptr)}, {"deflection_open", w.sagOpen}, {"bending", {{"stress", std::round(w.sigma * 100) / 100}, {"allowable", std::round(w.fb * 100) / 100}, {"ratio", ratioRounded(w.sigma / w.fb, 2)}}},
                             {"shear", {{"stress", std::round(w.tau * 100) / 100}, {"allowable", std::round(w.fs * 100) / 100}, {"ratio", ratioRounded(w.tau / w.fs, 2)}}},
                             {"deflection", w.sagText}};
        std::string text = head + (wide.L > w.L + 1 ? "（計算した支えの間 " + num(w.L, 0) + " mm。最大の支えの間は " + num(wide.L, 0) + " mm" + (wide.known ? "" : "で未計算") + "）" : "（最大の支えの間 " + num(w.L, 0) + " mm）") + "：曲げ " + num(w.sigma, 2) + (w.sigma <= w.fb ? " ≦ " : " ＞ ") + num(w.fb, 2) + " N/mm²（" +
                           besideLimit(w.sigma / w.fb * 100, 100, 0, w.sigma > w.fb + 1e-9) + "%）、梁のせん断 " + num(w.tau, 2) + (w.tau <= w.fs ? " ≦ " : " ＞ ") + num(w.fs, 2) + " N/mm²（" + besideLimit(w.tau / w.fs * 100, 100, 0, w.tau > w.fs + 1e-9) + "%）、" + w.sagText + w.sizeText +
                           (w.hangRules ? "。曲げは、支えの外へ持ち出した所の付け根の値" : "");
        if (seatOver) {
          row["fix"] = "直し方：受け金物を許容耐力の大きい物に替える、または柱を梁の下端まで伸ばす";
          text += "。" + row["fix"].get<std::string>();
        }
        if (beamOver) {
          // Lane wallsfirst3: deep enough for the たわみ too, and for every span of the beam (not only the worst one's bending:
          // a beam made 270 by this line was over again by its たわみ).
          double need = 0;
          bool sagToo = false;
          for (const Span& one : spans[i]) {
            if (!one.known || !(one.fb > 0) || !(one.fs > 0)) continue;
            double deep = std::max(std::sqrt(6 * one.moment / (r.width * one.fb)), 1.5 * one.shear / (r.width * one.fs));
            if (one.sagRatio > 1) deep = std::max(deep, depthForSag(r.depth, one.sagRatio)), sagToo = true;
            deep = std::ceil(deep / 30.0 - 1e-9) * 30.0;
            if (one.sizeTable)  // lane wood2: the Fb of 集成材 falls with the depth
              for (const double fbOne = one.fb / glulamSizeFactor(one.sizeTable, r.depth);
                   deep < 3000 && 6 * one.moment / (r.width * deep * deep) > fbOne * glulamSizeFactor(one.sizeTable, deep);)
                deep += 30;
            need = std::max(need, deep);
          }
          const std::string fix = "直し方：せいを " + num(need, 0) + " mm 以上にする（幅 " + num(r.width, 0) + " mm のまま。いまは " + num(r.depth, 0) + " mm" +
                                  (sagToo ? "。たわみも入れた大きさ" : "") + "）、または支えの間 " + num(w.L, 0) + " mm の途中に柱・束・梁を足して短くする、または" +
                                  (w.sigma > w.fb || w.tau > w.fs ? "基準強度の高い材" : "ヤング係数の高い材") + "を梁の材で選ぶ";
          row["fix"] = seatOver ? row["fix"].get<std::string>() + "。梁も超えています。" + fix : fix;
          needOf[i] = {need, fix};
          text += seatOver ? "。梁も超えています。" + fix : "。" + fix;
        }
        row["text"] = text;
      }
    }
    row["status"] = status;
    if (!missing.empty()) {
      row["missing"] = missing;
      std::string why;
      for (const auto& m : missing) why += (why.empty() ? "" : "／") + m;
      row["reason"] = why;
      if (row.value("text", std::string()).empty()) row["text"] = head + "：未評価（" + why + "）";
      else if (status == "not_evaluated") row["text"] = row["text"].get<std::string>() + "（未評価の所：" + why + "）";
    } else if (status == "not_evaluated") {
      row["reason"] = "たわみ：ヤング係数が入っていません";
    }
    // base500: a roof's beam's sag where it is the largest for its span.
    {
      const Span* most = nullptr;
      for (const Span& w : spans[i])
        if (w.known && w.roofSagMm > 0 && (!most || w.roofSagMm / w.L > most->roofSagMm / most->L)) most = &w;
      if (most) {
        const double part = most->roofSagMm / most->L;
        row["roof_sag"] = {{"span_mm", std::round(most->L)}, {"mm", std::round(most->roofSagMm * 10) / 10}, {"ratio_denominator", std::round(1 / part)}};
        if (part > 1.0 / 250 + 1e-12)
          roofSags.emplace_back(part, head + (r.slanted && r.rise == 0 ? std::string() : (r.alongX ? "（Y " : "（X ") + num(r.line, 0) + "）") + " 支えの間 " + num(most->L, 0) + " mm で " + num(most->roofSagMm, 0) + " mm（1/" + num(1 / part, 0) + "）");
      }
    }
    // base505 (compare3: SumiCAD takes the 仕口 off, SketchBRep said nothing of them): what the cuts of the 仕口 make of the ratios, beside
    // the verdict, never in it. The shares are those the prefectures' published span tables use (jointLossBasis).
    {
      json worstCut;
      double cutMost = 0, endMost = 0;
      json endCut;
      for (std::size_t j = 0; j < spans[i].size(); ++j) {
        const Span& w = spans[i][j];
        if (!w.known || r.slanted || r.width <= 0) continue;
        struct Cut {
          double at;
          bool low = false, high = false, top = false;
        };
        std::vector<Cut> cuts;
        for (std::size_t k = 0; k < runs.size(); ++k) {
          if (k == i) continue;
          const Run& u = runs[k];
          for (std::size_t s = 0; s < u.bearer.size(); ++s) {
            if (u.bearer[s] != static_cast<int>(i)) continue;
            const double at = u.bearerAt[s];
            if (at < r.sup[j] + 60 || at > r.sup[j + 1] - 60) continue;
            auto it = std::find_if(cuts.begin(), cuts.end(), [&](const Cut& c) { return std::abs(c.at - at) <= 150; });
            if (it == cuts.end()) it = cuts.insert(cuts.end(), Cut{at});
            if (u.bottom >= r.top - 1 || (!u.slanted && u.alongX == r.alongX)) it->top = true;  // a post's ほぞ, or what lies on it
            else if (u.slanted) it->low = true;                                              // (its side is not read: one)
            else {
              it->low = it->low || u.a < r.line - r.width / 2 - 60;
              it->high = it->high || u.b > r.line + r.width / 2 + 60;
            }
          }
        }
        for (const Cut& c : cuts) {
          const int sides = (c.low ? 1 : 0) + (c.high ? 1 : 0);
          double loss = 0.1 * sides + (c.top ? 0.1 : 0.0);
          if (sides == 2 && c.top && r.depth >= 240) loss = 0.2;  // the table's 30 % is for a depth under 240 mm
          if (loss <= 0) continue;
          const double ratio = w.ratio / (1 - loss);
          if (ratio <= cutMost) continue;
          cutMost = ratio;
          const std::string what = sides == 2 ? (c.top ? "両側の梁と上の柱・束など" : "両側の梁") : sides == 1 ? (c.top ? "片側の梁と上の柱・束など" : "片側の梁") : "上の柱・束など";
          worstCut = {{"at_mm", std::round(c.at)}, {"loss", loss}, {"what", what}, {"span_mm", std::round(w.L)}, {"bending_ratio", ratioRounded(w.sigma / w.fb / (1 - loss), 2)},
                      {"shear_ratio", ratioRounded(w.tau / w.fs / (1 - loss), 2)}, {"deflection_ratio", w.sagRatio > 0 ? json(ratioRounded(w.sagRatio / (1 - loss), 2)) : json(nullptr)},
                      {"ratio", ratioRounded(ratio, 2)}, {"over", ratio > 1 + 1e-9}};
        }
        // the end that butts into another beam: the part of it the other beam holds
        for (const int end : {0, 1}) {
          const std::size_t s = j + static_cast<std::size_t>(end);
          const int b = r.bearer[s];
          if (b < 0 || r.bottom >= runs[static_cast<std::size_t>(b)].top - 1 || runs[static_cast<std::size_t>(b)].alongX == r.alongX) continue;
          const double share = r.width >= 120 - 0.5 ? 0.6 : r.width >= 105 - 0.5 ? 0.4 : 0.0;
          if (share <= 0) {
            if (endCut.is_null()) endCut = {{"ratio", nullptr}, {"over", false}, {"text", "幅 105 mm 未満の梁の仕口は、表に値が無いので未評価"}};
            continue;
          }
          const double force = end == 0 ? w.left : w.right, ratio = 1.5 * force / (share * r.width * r.depth) / w.fs;
          if (ratio <= endMost) continue;
          endMost = ratio;
          endCut = {{"at_mm", std::round(r.sup[s])}, {"force_kn", std::round(force) / 1000}, {"area_share", share}, {"ratio", ratioRounded(ratio, 2)}, {"over", ratio > 1 + 1e-9}};
        }
      }
      if (!worstCut.is_null() || !endCut.is_null()) {
        const bool overCut = !worstCut.is_null() && worstCut.at("over").get<bool>(), overEnd = !endCut.is_null() && endCut.at("over").get<bool>();
        row["joint_loss"] = {{"cut", worstCut}, {"end", endCut}, {"over", overCut || overEnd}};
        if (status != "over" && (cutMost > 0 || endMost > 0)) ++jointSeen;
        if (!endCut.is_null() && endCut.at("ratio").is_null()) ++jointOpen;
        if (status != "over" && std::max(cutMost, endMost) > jointMost.first)
          jointMost = {std::max(cutMost, endMost), head + (r.alongX ? "（Y " : "（X ") + num(r.line, 0) + "）の" + (endMost > cutMost ? "端の仕口のせん断" : "欠かれた断面")};
        if (status != "over" && (overCut || overEnd)) {
          std::string told = head + (r.alongX ? "（Y " : "（X ") + num(r.line, 0) + "）";
          if (overCut) told += " 断面を " + num(worstCut.at("loss").get<double>() * 100, 0) + "% 減らすと許容の " + besideLimit(cutMost * 100, 100, 0, true) + "%（" + worstCut.at("what").get<std::string>() + "）";
          if (overEnd) told += std::string(overCut ? "、" : " ") + "端の仕口のせん断が許容の " + besideLimit(endMost * 100, 100, 0, true) + "%";
          row["joint_loss"]["text"] = told;
          jointCuts.emplace_back(std::max(cutMost, endMost), told);
        }
      }
    }
    // Lane sheetfix1 (A-3): a long span is told by its length even when it could not be worked out (a missing load). Not a verdict.
    {
      json over = json::array();
      double most = 0;
      for (std::size_t j = 0; j < spans[i].size(); ++j)
        if (spans[i][j].L > kLongSpanMm + 1 && !spans[i][j].known) {
          over.push_back({{"from_mm", std::round(r.sup[j])}, {"to_mm", std::round(r.sup[j + 1])}, {"span_mm", std::round(spans[i][j].L)}});
          most = std::max(most, spans[i][j].L);
        }
      const bool loose = spans[i].empty() && r.b - r.a > kLongSpanMm + 1;
      if (!over.empty() || loose) {
        const std::string told = loose ? "支えが 2 つ読めない長さ " + num(r.b - r.a, 0) + " mm の梁（" + num(kLongSpanMm / 1000, 0) + " m を超える）。計算はしていません"
                                       : "支えの間が " + num(most, 0) + " mm と長い（" + num(kLongSpanMm / 1000, 0) + " m を超える）。計算はしていません";
        row["long_span"] = {{"span_mm", std::round(loose ? r.b - r.a : most)}, {"supports_found", !loose}, {"spans", over}, {"text", told}};
        row["text"] = row.value("text", std::string()) + "。" + told;
        ++longSpans;
      }
    }
    ++counts[status];
    ++byKind[r.kind][status];
    ++byStorey[storey][status];
    rows.push_back(row);
  }
  if (kept) {  // lane beamgap3: for the check of the beams under the upper columns
    kept->split = split;
    for (std::size_t i = 0; i < runs.size(); ++i) {
      const Run& r = runs[i];
      BeamLine line;
      line.pieces = r.pieces, line.lacks = roofMissing[i], line.seats = seatsOf[i];
      line.need = needOf[i].first, line.fix = needOf[i].second;
      for (const auto& [at, n] : r.wallLoad) line.placed.emplace_back(at + r.a, n);
      for (const auto& [at, n] : r.deckLoad) line.placed.emplace_back(at + r.a, n), line.deck.emplace_back(at + r.a, n);
      for (const auto& [at, n] : r.roofLoad) line.roof.emplace_back(at + r.a, n);
      for (const auto& [at, n] : r.postLoad) line.roof.emplace_back(at + r.a, n);
      for (const auto& [what, where] : r.wallUnknown)
        for (const double at : where) line.unknown[what].push_back(at + r.a);
      line.first = line.last = 1e300;
      if (r.noSupport.empty()) {
        line.first = r.sup.front(), line.last = r.sup.back();
        for (const std::size_t side : {std::size_t{0}, std::size_t{1}}) {
          const double out = side == 0 ? r.sup.front() - r.a : r.b - r.sup.back();
          const Span& w = side == 0 ? spans[i].front() : spans[i].back();
          if (out > kEndMm) line.pastMissing[side].push_back("梁の端が支えの外に " + num(out, 0) + " mm 出ています（1,000 mm を超える持ち出しの計算は未対応です）");
          else line.pastMissing[side] = w.pastMissing[side];
          line.past[side] = w.past[side];
        }
      }
      for (std::size_t j = 0; j < spans[i].size(); ++j) {
        const Span& w = spans[i][j];
        for (const auto& m : w.floorMissing) line.lacks.push_back(m);
        line.spans.push_back({r.sup[j], r.sup[j + 1], w.ratio, w.known, w.over, w.left, w.right, w.endPosts});
      }
      kept->lines.push_back(std::move(line));
    }
  }
  if (!noFloor.empty()) {
    std::string list;
    for (const auto& n : noFloor) list += (list.empty() ? "" : "、") + n;
    assumptions.push_back("床を受けると読めなかった床の梁（同じ向きの隣の梁が見つからない。床の荷重は載せていません。床があれば、この結果は使えません）：" + list);
  }
  if (ceilingUntold) assumptions.push_back("天井の行を選んでいないので、いちばん下の床の梁に、その下の階の天井の重さを入れていません（構造・材料の入力 › 荷重 で天井を選ぶと入ります）");
  const auto countsJson = [](const std::map<std::string, int>& c) {
    const auto at = [&](const char* k) { const auto it = c.find(k); return it == c.end() ? 0 : it->second; };
    return json{{"within", at("within")}, {"over", at("over")}, {"not_evaluated", at("not_evaluated")}};
  };
  json kindJson = json::object(), storeyJson = json::object();
  for (const auto& [k, c] : byKind) kindJson[k] = countsJson(c);
  for (const auto& [k, c] : byStorey) storeyJson[k] = countsJson(c);
  if (!sharedSeats.empty())
    assumptions.push_back("受け金物を入れた柱と同じ番号の柱がほかにもあります（柱か架構を写した時の物。" + std::to_string(sharedSeats.size()) +
                          " 種類）。どの柱の金物か決められないので、どれも支えに数えていません（要確認。受け金物のある柱を選んで、1 か所ずつ入れ直します）");
  if (!seatsTold.empty()) {
    std::string list;
    for (const auto& s : seatsTold) list += (list.empty() ? "" : "／") + s;
    assumptions.push_back("柱の頭が届かない所を受け金物で支えた梁（要確認。取り付けの方法と、短期・引抜きの力は見ていません）：" + list);
  }
  if (!roofSags.empty()) {
    std::sort(roofSags.begin(), roofSags.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    std::string list;
    for (std::size_t k = 0; k < std::min<std::size_t>(roofSags.size(), 4); ++k) list += (list.empty() ? "" : "、") + roofSags[k].second;
    assumptions.push_back("たわみの大きい屋根の梁 " + std::to_string(roofSags.size()) + " 本（要確認）：" + list + (roofSags.size() > 4 ? " ほか" : "") +
                          "。床の梁の限度 1/250（告示第1459号）と比べた知らせで、屋根の梁に当たる法令の限度ではありません。支えを足すか、せいを上げると小さくなります");
  }
  const std::string jointLeft = jointOpen > 0 ? "幅 105 mm 未満の梁の端 " + std::to_string(jointOpen) + " 本は、割合が無いので見ていません。" : "";
  if (jointCuts.empty() && jointSeen > 0)
    assumptions.push_back("仕口の欠きを入れても、判定で超えていない梁のうち計算できた " + std::to_string(jointSeen) + " 本は許容以内です（いちばん大きいのは " + jointMost.second + " で許容の " + besideLimit(jointMost.first * 100, 100, 0, false) + "%）。" + jointLeft + jointLossBasis());
  if (!jointCuts.empty()) {
    std::sort(jointCuts.begin(), jointCuts.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    std::string list;
    for (std::size_t k = 0; k < std::min<std::size_t>(jointCuts.size(), 4); ++k) list += (list.empty() ? "" : "、") + jointCuts[k].second;
    assumptions.push_back("仕口の欠きを入れると許容を超える梁 " + std::to_string(jointCuts.size()) + " 本（要確認）：" + list + (jointCuts.size() > 4 ? " ほか" : "") + "。" + jointLeft + jointLossBasis());
  }
  if (longSpans > 0)
    assumptions.push_back("支えの間が " + num(kLongSpanMm / 1000, 0) + " m を超えて計算できなかった梁 " + std::to_string(longSpans) +
                          " 本は、長さだけを知らせています（" + num(kLongSpanMm / 1000, 0) + " m は知らせるための目安で、法令の限度ではありません。足りない入力を入れると計算します）");
  // Lane sheetfix1 (A-4): the eaves with no 桁 under them.
  json edges = json::array();
  for (const auto& e : unsupportedRoofEdges(document))
    edges.push_back({{"roof", e.roof}, {"name", e.name}, {"from", {std::round(e.x0), std::round(e.y0)}}, {"to", {std::round(e.x1), std::round(e.y1)}},
                     {"length_mm", std::round(e.lengthMm)}, {"inside_mm", e.insideMm < 0 ? json(nullptr) : json(std::round(e.insideMm))},
                     {"overhang_mm", std::round(e.overhangMm)}, {"text", unsupportedRoofEdgeText(e)}});
  // Lane structfig1: what lies straight on the beams, not what one beam hands another: to be laid beside what comes down the columns.
  double roofKn = 0, ceilingKn = 0, wallsKn = plainWallsN / 1000;
  for (const Run& r : runs) {
    roofKn += r.roofN / 1000, ceilingKn += r.ceilN / 1000;
    for (const auto& [at, n] : r.wallLoad) wallsKn += n / 1000;
  }
  const auto kn3 = [](double v) { return std::round(v * 1000) / 1000; };
  const json straight = {{"roof", kn3(roofKn)}, {"ceiling", kn3(ceilingKn)}, {"walls_and_hung", kn3(wallsKn)}};
  return json{{"beams", rows}, {"counts", countsJson(counts)}, {"by_kind", kindJson}, {"by_storey", storeyJson}, {"assumptions", assumptions}, {"straight_kn", straight},
              {"basis", timberStrengthBasis()}, {"notice", notice}, {"floor_balance", floorBalance}, {"unsupported_roof_edges", edges}}.dump();
}

std::vector<UnsupportedRoofEdge> unsupportedRoofEdges(const Document& document) {
  std::vector<UnsupportedRoofEdge> out;
  std::vector<Box> beams, posts;
  std::vector<bool> roofMember;
  for (const auto& o : document.objects()) {
    const std::string kind = attr(o, document, "kind");
    const bool post = kind == "column" || kind == "through_column" || kind == "roof_post";
    const bool roofOnly = kind == "purlin" || kind == "ridge" || kind == "eave_beam";
    if (!post && !roofOnly && !beamRole(kind)) continue;
    const auto b = boxOf(document, o);
    if (!b) continue;
    if (post) posts.push_back(*b);
    else beams.push_back(*b), roofMember.push_back(roofOnly);
  }
  const double reach = 200;  // a member this near the bearing line in plan is under it (half a wall)
  for (const auto& roof : construction::roofsToFit(document, gp_Trsf())) {
    const auto at = [&](double x, double y) { return roof.planeAt(x, y); };
    // Under the roof at (x, y): a member there whose top is at the roof's underside (its section's depth and a 火打 below it).
    const auto held = [&](double x, double y, double z) {
      const auto near = [&](const Box& b, double low, double high) {
        const double dx = std::max({b.x0 - x, 0.0, x - b.x1}), dy = std::max({b.y0 - y, 0.0, y - b.y1});
        return std::hypot(dx, dy) <= reach && b.z1 >= z - low && b.z1 <= z + high;
      };
      return std::any_of(beams.begin(), beams.end(), [&](const Box& b) { return near(b, 500, 200); }) ||
             std::any_of(posts.begin(), posts.end(), [&](const Box& b) { return near(b, 500, 400); });
    };
    // A roof with no member of a roof frame under it is not framed yet (or is a canopy): allBeamChecks names it otherwise.
    bool framed = false;
    for (std::size_t i = 0; i < beams.size() && !framed; ++i)
      framed = roofMember[i] && at(beams[i].cx(), beams[i].cy()) >= 0 && beams[i].z1 >= roof.bearing - 250;
    if (!framed || roof.outline.size() < 3) continue;
    double area = 0;
    for (std::size_t i = 0; i < roof.outline.size(); ++i) {
      const auto &p = roof.outline[i], &q = roof.outline[(i + 1) % roof.outline.size()];
      area += p.x * q.y - q.x * p.y;
    }
    for (std::size_t i = 0; i < roof.outline.size(); ++i) {
      const auto &p = roof.outline[i], &q = roof.outline[(i + 1) % roof.outline.size()];
      const double length = std::hypot(q.x - p.x, q.y - p.y);
      if (length < 300) continue;
      const double ux = (q.x - p.x) / length, uy = (q.y - p.y) / length;
      const double nx = area > 0 ? uy : -uy, ny = area > 0 ? -ux : ux;  // outwards
      const double step = 50;
      std::optional<UnsupportedRoofEdge> open;
      const auto close = [&] {
        if (open && open->lengthMm >= 300) out.push_back(*open);
        open.reset();
      };
      for (double t = step / 2; t < length; t += step) {
        const double x = p.x + ux * t, y = p.y + uy * t;
        const int plane = at(x - nx * 5, y - ny * 5);
        bool lone = false;
        double inside = -1, overhang = 0;
        if (plane >= 0) {
          const auto& f = roof.planes[static_cast<std::size_t>(plane)];
          const double fall = -(f.a * nx + f.b * ny);  // > 0: falls outwards
          // An eave: the rafters come down square to it. A verge (ケラバ) is the purlins' ends, a high side the wall's.
          if (fall > 0.9 * f.slope() && !held(x, y, f.z(x, y))) {
            lone = true;
            for (double d = step; d <= 6000 && at(x - nx * d, y - ny * d) >= 0; d += step) {
              const double ix = x - nx * d, iy = y - ny * d;
              if (held(ix, iy, roof.planes[static_cast<std::size_t>(at(ix, iy))].z(ix, iy))) {
                inside = d + reach;
                break;
              }
            }
            for (const double by : {10.0, 1.0, 0.1})  // to the edge itself (750 read as 740 in tens)
              while (overhang < 3000 && at(x + nx * (overhang + by), y + ny * (overhang + by)) >= 0) overhang += by;
          }
        }
        if (!lone) {
          close();
          continue;
        }
        if (open && std::abs(open->insideMm - inside) > step) close();
        if (!open) {
          open = UnsupportedRoofEdge{roof.id, roof.name, x - ux * step / 2, y - uy * step / 2, 0, 0, 0, inside, overhang};
        }
        open->x1 = x + ux * step / 2, open->y1 = y + uy * step / 2;
        open->lengthMm += step;
        open->overhangMm = std::max(open->overhangMm, overhang);
      }
      close();
    }
  }
  return out;
}

std::string unsupportedRoofEdgeText(const UnsupportedRoofEdge& e) {
  std::string text = "屋根「" + e.name + "」の軒（" + num(e.x0, 0) + ", " + num(e.y0, 0) + "）〜（" + num(e.x1, 0) + ", " + num(e.y1, 0) + "）の長さ " +
                     num(e.lengthMm, 0) + " mm に、屋根を受ける桁・柱がありません。";
  text += e.insideMm < 0 ? std::string("内側にも受ける桁・梁が見つかりません。")
                         : "いちばん近い桁・梁は約 " + num(e.insideMm, 0) + " mm 内側で、軒の出 " + num(e.overhangMm, 0) + " mm と合わせて約 " + num(e.insideMm + e.overhangMm, 0) +
                               " mm を垂木が持ち出します。";
  return text + "直し方：この軒の下に桁と柱を足す、または屋根をその所で切ります（強さの計算はしていません）";
}

// ---- lane windbeam1 (docs/lanes/structurecalc.md)
double parallelFactor(const std::string& rowKind, bool panel) {
  if (rowKind == "目視等級区分" || rowKind == "無等級材") return panel ? 1.25 : 1.15;
  if (rowKind == "機械等級区分") return panel ? 1.15 : 1.0;
  return 1.0;
}
BeamStrength beamStrengthOf(const Document& document, const std::string& kind) {
  BeamStrength out;
  const std::string role = kind == "purlin" || kind == "ridge" || kind == "sloped_beam" ? "roof_beam" : kind;
  const auto given = beamTimberOf(document);
  const Timber t = timberFor(given, role);
  if (!t.known) {
    out.missing = t.why.empty() ? beamRoleName(role) + "の材（申請 › 構造・材料の入力 › 梁の材。AI は set_beam_timber）" : t.why;
    return out;
  }
  out.fb = out.fbSide = t.fb, out.fbUpward = t.fb * t.upward, out.fs = t.fs, out.youngs = std::max(0.0, t.e), out.sizeTable = t.sizeTable, out.text = t.text;
  for (const auto& [k, c] : given)
    if (k == t.role && !c.row.empty() && c.fb <= 0)
      if (const auto* row = timberStrengthRow(c.row)) {
        out.rowKind = row->kind, out.ft = row->ft, out.fc = row->fc;
        if (row->sizeTable && row->fbOther > 0) out.fbSide = row->fbOther;
      }
  return out;
}

}  // namespace sbr::doc
