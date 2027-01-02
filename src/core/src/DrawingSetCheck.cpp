// Lane drawcheck (docs/lanes/drawcheck.md): the drawing set looked over for what is missing or wrong on its sheets.
// The words on words, lines through words and words off the paper are draw::checkSheet's (docs/247); here: the marks
// and their legend, what the structural sheets must show, the statements the 施行規則 第1条の3 asks for, the papers and
// scales, and the words' heights by use. Everything is read off the sheets as they are made (their items, the marks they
// say they drew), so a finding points at the sheet a person would look at; none says the building complies.
#include "sbr/doc/DrawingSetCheck.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <map>
#include <optional>
#include <regex>
#include <set>

#include "sbr/ConstructionWall.h"  // lane wallpart1
#include <nlohmann/json.hpp>
#include "sbr/doc/ColumnCheck.h"  // lane review10
#include "sbr/doc/Document.h"
#include "sbr/doc/FoundationGround.h"  // lane review10
#include "sbr/doc/DrawingStyle.h"
#include "sbr/doc/ConstructionSet.h"  // lane ceiling1
#include "sbr/doc/Schedules.h"
#include "sbr/doc/StructuralReport.h"  // lane report1
#include "sbr/doc/SheetNotes.h"  // lane auditfix1
#include "sbr/doc/PermitApplication.h"  // lane auditfix2
#include "sbr/doc/PipeSleeves.h"
#include "sbr/doc/WorkSetWords.h"  // lane drawfix2
#include "sbr/doc/SiteDrainage.h"  // lane rule13b
#include "sbr/doc/SubmissionSet.h"  // lane reviewfix1
#include "sbr/doc/VentilationUnits.h"  // lane auditfix2
#include "sbr/doc/VentilationBasis.h"  // lane refcompare2
#include "sbr/doc/Zoning.h"  // lane bugfix2
#include "sbr/doc/Mep.h"  // lane tablefix 8
#include "sbr/draw/Drawing.h"
#include "sbr/draw/SheetCheck.h"
#include "DrawingInternal.h"
#include "PlainFraming.h"

#include <BRepAdaptor_Curve.hxx>
#include <BRep_Tool.hxx>
#include <TopoDS_Edge.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>

namespace sbr::doc {

namespace {

using draw::Item;
using draw::Pen;

// Where the rules come from (docs/lanes/drawcheck.md §2). The law's words were read on e-Gov on 2026-12-17 (施行規則: the
// text as amended by 令和8年国土交通省令第88号; 施行令; 消防法).
constexpr const char* kTable1Plan = "建築基準法施行規則 第1条の3 第1項 表一（い）各階平面図（e-Gov 2026-12-17 確認）";
constexpr const char* kTable1Section = "建築基準法施行規則 第1条の3 第1項 表一（ろ）二面以上の断面図（e-Gov 2026-12-17 確認）";
constexpr const char* kTable1Elevation = "建築基準法施行規則 第1条の3 第1項 表一（ろ）二面以上の立面図（e-Gov 2026-12-17 確認）";
constexpr const char* kTable2Floor =
    "建築基準法施行規則 第1条の3 表二（十六）令第二章第二節（二面以上の断面図：最下階の居室の床が木造である場合における床の高さ及び"
    "防湿方法・換気孔の位置・ねずみの侵入を防ぐための設備の設置状況）、建築基準法施行令 第22条（e-Gov 2026-12-17 確認）";
constexpr const char* kTable2Stair =
    "建築基準法施行規則 第1条の3 表二（十六）令第二章第三節（各階平面図：階段、踊り場、手すり等の位置及び構造／二面以上の断面図："
    "その構造）、建築基準法施行令 第23条・第25条（e-Gov 2026-12-17 確認）";
constexpr const char* kTable2Alarm =
    "建築基準法施行規則 第1条の3 表二（六十五）消防法第九条の二（各階平面図：住宅用防災機器の位置及び種類）（e-Gov 2026-12-17 確認）";
// Lane rule13b: the law's words read on e-Gov on 2026-12-21 (施行規則 325M50004000040_20261124_508M60000800088; 施行令
// 325CO0000000338_20261124_508CO0000000355).
constexpr const char* kTable1Site =
    "建築基準法施行規則 第1条の3 第1項 表一（い）配置図「下水管、下水溝又はためますその他これらに類する施設の位置及び排出経路又は"
    "処理経路」（e-Gov 2026-12-21 確認）";
// Lane auditfix2: read on e-Gov on 2026-12-24, the same editions.
constexpr const char* kTable1Vicinity =
    "建築基準法施行規則 第1条の3 第1項 表一（い）付近見取図「方位、道路及び目標となる地物」（新3号の一戸建ての住宅でも省けない："
    "同 第5項第2号 表二）（e-Gov 2026-12-24 確認）";
constexpr const char* kForm = "建築基準法施行規則 第1条の3 第1項（別記第二号様式）・第3項（別記第三号様式）（e-Gov 2026-12-24 確認）";
constexpr const char* kVentilation =
    "建築基準法施行令 第20条の8 第1項第一号イ(1)(2)（1 台が 2 以上の居室に係る時は、それぞれの必要有効換気量の合計以上）、第20条の7 "
    "第1項第一号（経路の廊下などは居室に含む）（e-Gov 2026-12-24 確認）";
constexpr const char* kDesignerName =
    "建築基準法施行規則 第1条の3 第1項第一号「正本に添える図書にあつては、当該図書の設計者の氏名が記載されたものに限る。」"
    "（e-Gov 2026-12-21 確認）";
constexpr const char* kTable2Roofing =
    "建築基準法施行規則 第1条の3 第1項 表二（一）構造詳細図「屋根ふき材…の取付け部分の構造方法」・建築基準法施行令 第39条第2項"
    "（e-Gov 2026-12-21 確認）、昭和46年建設省告示第109号 第1";
constexpr const char* kOtherDrawing =
    "同 第6項：明示すべき事項は、他の図書に明示してその図書を添えれば、元の図書に書かなくてよい（一式のどの紙にあってもよい）";
constexpr const char* kExampleS3 =
    "確認申請図書の作成例（構造図）（日本住宅・木材技術センター、国交省住宅局の掲載 PDF 001329113）p.1〜4 の凡例";
constexpr const char* kExampleS4 = "熊本県「確認申請図書の作成例」p.8・p.14（▽GL と ▽平均地盤面を別の線、基礎の地上高さの寸法）";
constexpr const char* kPracticeLegend = "製図の慣行：図に描いた記号は凡例にあり、凡例の見本は図と同じ形";
constexpr const char* kPracticeText =
    "製図の慣行（draftfix2 A-7）：A3 に刷って読む字は 2.5 mm 以上（本人が字の高さを小さく選んだ時はその高さ）";
constexpr const char* kPracticeReference = "製図の慣行：ほかの図を参照する時は、図面一式にある図面の名前（図番）で書く";
constexpr std::array<const char*, 7> kPointing = {"に書", "にあり", "に描", "を見", "の表", "のとおり", "（A-"};  // after 「name」: points at it
constexpr const char* kPracticeScale =
    "製図の慣行：同じ種類の図は同じ縮尺（建築工事設計図書作成基準 p.10 の図面ごとの尺度、熊本県・愛知県の作成例の立面図は全て 1/100）";
constexpr const char* kPracticePaper = "紙に描いた物は枠の中（建築工事設計図書作成基準：原図の大きさと輪郭）";

bool contains(const std::string& s, const std::string& w) { return s.find(w) != std::string::npos; }
bool startsWith(const std::string& s, const std::string& w) { return s.rfind(w, 0) == 0; }
bool endsWith(const std::string& s, const std::string& w) {
  return s.size() >= w.size() && s.compare(s.size() - w.size(), w.size(), w) == 0;
}

std::string mmText(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%.1f", v);
  return b;
}

// ---- the kinds of sheet (by their names as the drawing set makes them) ----

bool isFloorPlan(const std::string& base) {  // 1FL 平面図, 2FL 平面図・建具表・室の表
  return contains(base, "平面図") && !contains(base, "金物") && !contains(base, "耐力壁") && !contains(base, "求積") &&
         !contains(base, "断熱") && !contains(base, "設備") && !contains(base, "配置");
}
bool isSection(const std::string& base) {  // A-A 断面図 (not 断熱範囲図（A-A 断面）, 高さ制限断面図, 道路斜線の断面)
  // Lane drawfix4: nor 「塀・門の断面図」 and 「舗装の断面図」, each of its own thing at its own scale.
  return endsWith(base, "断面図") && !endsWith(base, "の断面図") && !contains(base, "高さ制限") && !contains(base, "斜線") && !contains(base, "詳細");
}
bool isElevation(const std::string& base) { return endsWith(base, "立面図") && !contains(base, "展開"); }
bool isFoundationPlan(const std::string& base) { return contains(base, "基礎・土台伏図") || startsWith(base, "基礎伏図"); }
bool isFloorFraming(const std::string& base) { return contains(base, "床伏図"); }
bool isRoofFraming(const std::string& base) { return contains(base, "小屋伏図") || contains(base, "下屋伏図"); }
bool isKanabakari(const std::string& base) { return startsWith(base, "矩計図") && !contains(base, "構成"); }
// The storey of a 床伏図 (「2階床伏図」 -> 2), 0 when not written so.
int floorFramingStorey(const std::string& base) {
  static const std::regex re(R"((\d+)\s*階床伏図)");
  std::smatch m;
  if (std::regex_search(base, m, re)) return std::stoi(m[1]);
  static const std::regex fl(R"((\d+)\s*FL)");
  if (std::regex_search(base, m, fl)) return std::stoi(m[1]);
  return 0;
}
// The sheets whose marks a legend must explain (the structural drawings: the marks are their content).
bool marksNeedALegend(const std::string& base) {
  return contains(base, "伏図") || contains(base, "軸組図") || contains(base, "耐力壁配置図") || contains(base, "金物算定平面図");
}

// ---- reading a sheet ----

struct Box {
  double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
  void add(const gp_Pnt2d& p) {
    x0 = std::min(x0, p.X()), y0 = std::min(y0, p.Y()), x1 = std::max(x1, p.X()), y1 = std::max(y1, p.Y());
  }
  bool empty() const { return x0 > x1; }
  bool holds(const gp_Pnt2d& p, double pad = 0) const {
    return p.X() >= x0 - pad && p.X() <= x1 + pad && p.Y() >= y0 - pad && p.Y() <= y1 + pad;
  }
};

void extend(Box& b, const Item& i) {
  for (const gp_Pnt2d& p : i.points) b.add(p);
  if (i.kind == Item::Kind::Arc && i.radius > 0) {
    b.add({i.centre.X() - i.radius, i.centre.Y() - i.radius});
    b.add({i.centre.X() + i.radius, i.centre.Y() + i.radius});
  }
}

// The sheet's parts: the drawing (items before the legend), the legend (from its heading 「凡例」 to the frame), the frame.
struct Parts {
  std::size_t legendFirst = std::string::npos, legendEnd = std::string::npos;
  Box legend, frame;
};

Parts partsOf(const draw::Sheet& sheet) {
  Parts parts;
  for (std::size_t k = 0; k < sheet.items.size(); ++k) {
    const Item& i = sheet.items[k];
    if (i.pen == Pen::Frame) extend(parts.frame, i);
    if (parts.legendFirst == std::string::npos && i.kind == Item::Kind::Text && i.text == "凡例" && i.pen == Pen::Text)
      parts.legendFirst = k;
    else if (parts.legendFirst != std::string::npos && parts.legendEnd == std::string::npos &&
             (i.pen == Pen::Frame || i.pen == Pen::TitleBlock))
      parts.legendEnd = k;
  }
  if (parts.legendFirst != std::string::npos) {
    if (parts.legendEnd == std::string::npos) parts.legendEnd = sheet.items.size();
    for (std::size_t k = parts.legendFirst; k < parts.legendEnd; ++k) extend(parts.legend, sheet.items[k]);
  }
  return parts;
}

// A mark's shape: a small closed outline (a ring, a triangle, a square ...) as it is on paper, open or filled.
struct Shape {
  std::string form;  // ring, triangle, square, oblong, polygon5 ...
  bool filled = false;
  double size = 0;   // its largest extent on paper (mm)
  gp_Pnt2d centre;   // sheet units
  int pen = 0;
  std::string key() const { return form + (filled ? "（塗り）" : ""); }
};

std::string formWords(const std::string& key) {
  static const std::map<std::string, std::string> words = {
      {"ring", "○"}, {"ring（塗り）", "●"}, {"triangle", "△（▽）"}, {"triangle（塗り）", "▲（▼）"},
      {"square", "□"}, {"square（塗り）", "■"}, {"oblong", "細長い□"}, {"oblong（塗り）", "細長い■"}};
  const auto it = words.find(key);
  return it != words.end() ? it->second : key;
}

// `furniture`: the sheet's own marks too (in the notes' pen: the section cuts' arrows, the north mark, the leaders' dots),
// which no legend explains; without, only the drawing's marks (its lines' pens).
std::optional<Shape> shapeOf(const Item& i, double scale, bool furniture = false) {
  if (i.pen != Pen::Visible && i.pen != Pen::Cut && i.pen != Pen::Hidden && i.pen != Pen::Fill && !(furniture && i.pen == Pen::Text))
    return std::nullopt;
  if (draw::isFloorPattern(i) || draw::isUnderlay(i)) return std::nullopt;
  Shape s;
  if (i.kind == Item::Kind::Arc) {
    if (i.radius <= 0 || std::abs(i.sweep) < 2 * M_PI - 1e-6) return std::nullopt;
    s.form = "ring";
    s.size = 2 * i.radius / scale;
    s.centre = i.centre;
  } else if ((i.kind == Item::Kind::Polyline && i.closed) || i.kind == Item::Kind::Fill) {
    if (i.points.size() < 3 || !i.holes.empty()) return std::nullopt;
    s.filled = i.kind == Item::Kind::Fill;
    // The corners: points where the outline turns (a ring's many points turn a little each).
    std::vector<gp_Pnt2d> pts;
    for (const gp_Pnt2d& p : i.points)
      if (pts.empty() || pts.back().Distance(p) > 1e-6) pts.push_back(p);
    if (pts.size() > 2 && pts.front().Distance(pts.back()) < 1e-6) pts.pop_back();
    if (pts.size() < 3) return std::nullopt;
    Box b;
    double cx = 0, cy = 0;
    for (const gp_Pnt2d& p : pts) b.add(p), cx += p.X(), cy += p.Y();
    s.centre = gp_Pnt2d(cx / pts.size(), cy / pts.size());
    const double w = (b.x1 - b.x0) / scale, h = (b.y1 - b.y0) / scale;
    s.size = std::max(w, h);
    int corners = 0;
    const std::size_t n = pts.size();
    for (std::size_t k = 0; k < n; ++k) {
      const gp_Pnt2d& a = pts[(k + n - 1) % n];
      const gp_Pnt2d& p = pts[k];
      const gp_Pnt2d& c = pts[(k + 1) % n];
      const gp_Vec2d u(a, p), v(p, c);
      if (u.Magnitude() < 1e-9 || v.Magnitude() < 1e-9) continue;
      if (std::abs(u.Angle(v)) > 25.0 * M_PI / 180.0) ++corners;
    }
    if (n >= 10 && corners <= 1) s.form = "ring";
    else if (corners == 3) s.form = "triangle";
    else if (corners == 4) {
      const double lo = std::min(w, h), hi = std::max(w, h);
      // a square standing on its corner (◇) is a square too: its extents are equal
      s.form = lo > 0 && hi / lo <= 1.6 ? "square" : "oblong";
      // base506 (例題H 天井伏図): a board's cut face, 0.17 mm wide on paper: as thin as a pen's line, no symbol
      if (s.filled && lo < 0.3) return std::nullopt;
    } else
      s.form = "polygon" + std::to_string(corners);
  } else
    return std::nullopt;
  if (s.size < 0.4 || s.size > 6.0) return std::nullopt;  // a mark, not a member's outline or a hatch's speck
  s.pen = static_cast<int>(i.pen);
  return s;
}

// The squares drawn as four short lines (a column's □ on a framing plan, a member's cut on a 軸組図: their sides are
// separate lines, the × or the ring drawn over them): the closed 4-cycles of the short lines whose corners are square.
std::vector<std::pair<std::size_t, Shape>> segmentSquares(const std::vector<Item>& items, double scale) {
  std::vector<std::pair<std::size_t, Shape>> out;
  const double grid = 0.05 * scale;
  using Key = std::pair<long long, long long>;
  const auto key = [&](const gp_Pnt2d& p) { return Key{std::llround(p.X() / grid), std::llround(p.Y() / grid)}; };
  std::map<Key, std::vector<Key>> next;
  std::map<Key, gp_Pnt2d> where;
  std::map<Key, std::size_t> itemAt;  // an item of the cycle (for where it is in the sheet's order)
  for (std::size_t k = 0; k < items.size(); ++k) {
    const Item& i = items[k];
    if (i.kind != Item::Kind::Line || i.points.size() != 2) continue;
    if (i.pen != Pen::Visible && i.pen != Pen::Cut && i.pen != Pen::Hidden) continue;
    const double length = i.points[0].Distance(i.points[1]) / scale;
    if (length < 0.3 || length > 6.0) continue;
    const Key a = key(i.points[0]), b = key(i.points[1]);
    if (a == b) continue;
    next[a].push_back(b);
    next[b].push_back(a);
    where[a] = i.points[0];
    where[b] = i.points[1];
    itemAt[a] = k;
  }
  std::set<std::vector<Key>> seen;
  for (const auto& [a, fromA] : next)
    for (const Key& b : fromA) {
      if (!(a < b)) continue;
      for (const Key& c : next[b]) {
        if (c == a) continue;
        for (const Key& d : next[c]) {
          if (d == a || d == b) continue;
          const auto& fromD = next[d];
          if (std::find(fromD.begin(), fromD.end(), a) == fromD.end()) continue;
          std::vector<Key> cycle = {a, b, c, d};
          std::sort(cycle.begin(), cycle.end());
          if (!seen.insert(cycle).second) continue;
          const gp_Pnt2d pa = where[a], pb = where[b], pc = where[c], pd = where[d];
          const auto square = [](const gp_Pnt2d& p, const gp_Pnt2d& q, const gp_Pnt2d& r) {
            const gp_Vec2d u(q, p), v(q, r);
            return std::abs(u.Normalized().Dot(v.Normalized())) < 0.1;
          };
          if (!square(pd, pa, pb) || !square(pa, pb, pc) || !square(pb, pc, pd)) continue;
          Shape shape;
          Box box;
          for (const gp_Pnt2d& p : {pa, pb, pc, pd}) box.add(p);
          const double w = (box.x1 - box.x0) / scale, h = (box.y1 - box.y0) / scale;
          shape.size = std::max(w, h);
          if (shape.size < 0.4 || shape.size > 6.0) continue;
          shape.form = std::min(w, h) > 0 && std::max(w, h) / std::min(w, h) <= 1.6 ? "square" : "oblong";
          shape.centre = gp_Pnt2d((box.x0 + box.x1) / 2, (box.y0 + box.y1) / 2);
          shape.pen = static_cast<int>(Pen::Visible);
          out.push_back({itemAt[a], shape});
        }
      }
    }
  return out;
}

// The words on a sheet, one item each.
std::vector<const Item*> wordsOf(const draw::Sheet& sheet) {
  std::vector<const Item*> out;
  for (const Item& i : sheet.items)
    if (i.kind == Item::Kind::Text && !i.text.empty() && !i.points.empty()) out.push_back(&i);
  return out;
}

// Whether the words say `w` as given: not in a sentence that says it is missing, and not in a phrase left 未入力 (a table's
// cell joins several: 「換気孔 4000 mm ごと・300 cm²・ねずみよけ未入力」 says the 換気孔, not the ねずみよけ).
bool statesIn(const std::string& text, const std::string& w) {
  for (const char* absent : {"がありません", "書いていません", "描いていません", "ありません。"})
    if (contains(text, absent)) return false;
  for (std::size_t at = text.find(w); at != std::string::npos; at = text.find(w, at + w.size())) {
    std::size_t end = text.size();
    for (const char* stop : {"・", "、", "。", "；", "\n"}) end = std::min(end, text.find(stop, at + w.size()));
    if (text.substr(at, end - at).find("未入力") == std::string::npos) return true;
  }
  return false;
}
// A table's row says it only when none of its cells is left 未入力 (the row's title 「床の高さ・防湿方法」 is not the
// statement; its 内容 is): the cells on the same line of the sheet (their baselines within 0.6 mm on paper).
// Lane bugfix2 (コードレビュー 22): two words on one line of the paper are of one row of one table only when a rule of the
// table (a horizontal line within a row's height of them) runs under or over both (two tables side by side are apart).
bool oneTableRow(const draw::Sheet& sheet, const Item& a, const Item& b) {
  const double s = sheet.scale > 0 ? sheet.scale : 1.0;
  const double x0 = std::min(a.points[0].X(), b.points[0].X()), x1 = std::max(a.points[0].X(), b.points[0].X());
  // Lane readfix: a row with a cell of several lines is as high as they need: the rules of a table (Visible, the heading's
  // Cut) within the highest row's half.
  const double y = a.points[0].Y(), reach = 30.0 * s, nearby = (std::max(a.height, b.height) * 1.5 + 2.0) * s;
  double reachOf = nearby;
  const auto spans = [&](const gp_Pnt2d& p, const gp_Pnt2d& q) {
    return std::abs(p.Y() - q.Y()) < 1e-6 * s + 1e-9 && std::abs(p.Y() - y) <= reachOf && std::min(p.X(), q.X()) <= x0 + 1e-6 &&
           std::max(p.X(), q.X()) >= x1 - 1e-6;
  };
  for (const Item& i : sheet.items) {
    if (i.kind != Item::Kind::Line && i.kind != Item::Kind::Polyline) continue;
    reachOf = i.kind == Item::Kind::Line && (i.pen == Pen::Visible || i.pen == Pen::Cut) ? reach : nearby;
    for (std::size_t k = 0; k + 1 < i.points.size(); ++k)
      if (spans(i.points[k], i.points[k + 1])) return true;
    if (i.closed && i.points.size() > 2 && spans(i.points.back(), i.points.front())) return true;
  }
  return false;
}

// Lane perf7: the sheets' whole words, each sheet's put together once for one check (checkDrawingSetContents), on its thread.
class WordsOnce {
 public:
  WordsOnce() : before_(current()) { current() = this; }
  ~WordsOnce() { current() = before_; }
  WordsOnce(const WordsOnce&) = delete;
  WordsOnce& operator=(const WordsOnce&) = delete;
  static WordsOnce*& current() {
    thread_local WordsOnce* now = nullptr;
    return now;
  }
  const std::vector<Item>& of(const draw::Sheet& sheet) {
    const auto it = words_.find(&sheet);
    return it != words_.end() ? it->second : words_.emplace(&sheet, draw::wholeWords(sheet)).first->second;
  }

 private:
  std::map<const draw::Sheet*, std::vector<Item>> words_;
  WordsOnce* before_;
};

bool says(const std::vector<const draw::Sheet*>& sheets, const std::vector<std::string>& words) {
  for (const draw::Sheet* s : sheets) {
    std::vector<Item> own;
    if (!WordsOnce::current()) own = draw::wholeWords(*s);
    const std::vector<Item>& all = WordsOnce::current() ? WordsOnce::current()->of(*s) : own;
    const double tol = 0.6 * (s->scale > 0 ? s->scale : 1.0);
    for (const Item& i : all)
      for (const std::string& w : words) {
        if (!statesIn(i.text, w)) continue;
        const bool blankRow = std::any_of(all.begin(), all.end(), [&](const Item& o) {
          return &o != &i && std::abs(o.angle - i.angle) < 1e-6 && std::abs(o.points[0].Y() - i.points[0].Y()) < tol &&
                 startsWith(o.text, "未入力") && oneTableRow(*s, i, o);
        });
        if (!blankRow) return true;
      }
  }
  return false;
}

bool hasSymbol(const draw::Sheet& sheet, std::initializer_list<const char*> keys) {
  for (const char* k : keys)
    if (sheet.symbols.count(k)) return true;
  return false;
}
bool hasSymbolPrefix(const draw::Sheet& sheet, const std::string& prefix) {
  return std::any_of(sheet.symbols.begin(), sheet.symbols.end(), [&](const std::string& s) { return startsWith(s, prefix); });
}

gp_Pnt2d onPaper(const gp_Pnt2d& p, double scale) { return {p.X() / scale, p.Y() / scale}; }

}  // namespace

std::string sheetBaseName(const std::string& name) {
  // （1/2）, （1/2：Y1～Y6）: the last bracket, when it starts with the page (bytes, not a regex: the words are UTF-8)
  const std::string open = "（", close = "）";
  const std::size_t at = name.rfind(open);
  if (at == std::string::npos || !endsWith(name, close)) return name;
  static const std::regex page(R"(^\d+/\d+)");
  if (!std::regex_search(name.substr(at + open.size()), page)) return name;
  std::string out = name.substr(0, at);
  while (!out.empty() && out.back() == ' ') out.pop_back();
  return out;
}

std::vector<SiteOverhang> siteOverhangs(const Document& document) {
  std::vector<SiteOverhang> out;
  const auto& site = document.settings().siteBoundary;
  if (!site) return out;
  const auto geometry = document.siteBoundaryGeometry(site->outline);
  if (!geometry || geometry->vertices.size() < 3) return out;
  const std::vector<gp_Pnt>& v = geometry->vertices;
  const std::size_t n = v.size();
  const auto roads = document.siteRoadEdges(*geometry);
  const auto registeredRoad = [&](std::size_t k) {
    const gp_Pnt &a = v[k], &b = v[(k + 1) % n];
    return std::any_of(roads.begin(), roads.end(), [&](const SiteRoadEdge& r) {
      const auto near = [](const gp_Pnt& p, const gp_Pnt& q) { return std::hypot(p.X() - q.X(), p.Y() - q.Y()) < 1.0; };
      return (near(r.edge[0], a) && near(r.edge[1], b)) || (near(r.edge[0], b) && near(r.edge[1], a));
    });
  };
  // Lane bugfix2 (コードレビュー 8): a 隅切り (the short edge between two roads' edges) is of the road too.
  std::vector<bool> road(n);
  for (std::size_t k = 0; k < n; ++k) road[k] = registeredRoad(k);
  for (std::size_t k = 0; k < n; ++k)
    if (!road[k] && road[(k + n - 1) % n] && road[(k + 1) % n] && v[k].Distance(v[(k + 1) % n]) <= 5000.0) road[k] = true;
  // Lane bugfix2 (コードレビュー 7): each edge as the distances are measured from: a 法42条2項 road under 4 m by its setback
  // line, 2 m from the road's centre line (Zoning.cpp measuredBoundaryLines, docs/304), the others as they are.
  const auto measured = measuredBoundaryLines(document);
  std::vector<std::array<gp_Pnt, 2>> line(n);
  for (std::size_t k = 0; k < n; ++k) line[k] = measured.size() == n ? measured[k] : std::array<gp_Pnt, 2>{v[k], v[(k + 1) % n]};
  double area2 = 0;
  for (std::size_t i = 0; i < n; ++i) area2 += v[i].X() * v[(i + 1) % n].Y() - v[(i + 1) % n].X() * v[i].Y();
  const bool ccw = area2 > 0;
  const auto inside = [&](double x, double y) {
    bool in = false;
    for (std::size_t i = 0, j = n - 1; i < n; j = i++)
      if ((v[i].Y() > y) != (v[j].Y() > y) && x < (v[j].X() - v[i].X()) * (y - v[i].Y()) / (v[j].Y() - v[i].Y()) + v[i].X()) in = !in;
    return in;
  };
  // How far a point is out past edge k (its outer side; negative: inside it), and how far from the edge's segment.
  const auto past = [&](std::size_t k, double x, double y) {
    const gp_Pnt &a = line[k][0], &b = line[k][1];
    double dx = b.X() - a.X(), dy = b.Y() - a.Y();
    const double len = std::hypot(dx, dy);
    if (len < 1e-9) return -1e300;
    dx /= len, dy /= len;
    const double ox = ccw ? dy : -dy, oy = ccw ? -dx : dx;  // outward
    return (x - a.X()) * ox + (y - a.Y()) * oy;
  };
  const auto segmentDistance = [&](std::size_t k, double x, double y) {
    const gp_Pnt &a = line[k][0], &b = line[k][1];
    const double dx = b.X() - a.X(), dy = b.Y() - a.Y(), l2 = dx * dx + dy * dy;
    const double t = l2 > 1e-9 ? std::clamp(((x - a.X()) * dx + (y - a.Y()) * dy) / l2, 0.0, 1.0) : 0.0;
    return std::hypot(x - (a.X() + t * dx), y - (a.Y() + t * dy));
  };
  for (const Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || o.id == site->outline || o.shape.IsNull() || !document.isVisible(o.id)) continue;
    const std::string& k = kind->second;
    if (k != "roof" && k != "canopy" && k != "balcony" && k != "baywindow" && k != "wall" && k != "porch") continue;  // porch: lane houses3 (家 B-7)
    // Lane bugfix2 (コードレビュー 24): the part's corners and points along its edges (a roof's edge across a 旗竿地's
    // inner corner has no corner of its own outside).
    std::vector<gp_Pnt> points;
    const TopoDS_Shape shape = document.worldShape(o);
    for (TopExp_Explorer e(shape, TopAbs_VERTEX); e.More(); e.Next()) points.push_back(BRep_Tool::Pnt(TopoDS::Vertex(e.Current())));
    for (TopExp_Explorer e(shape, TopAbs_EDGE); e.More(); e.Next()) {
      const TopoDS_Edge& edge = TopoDS::Edge(e.Current());
      if (BRep_Tool::Degenerated(edge)) continue;
      BRepAdaptor_Curve c(edge);
      const double t0 = c.FirstParameter(), t1 = c.LastParameter();
      const double length = c.Value(t0).Distance(c.Value(t1));
      const int pieces = std::clamp(static_cast<int>(length / 100.0), 1, 400);
      for (int i = 1; i < pieces; ++i) points.push_back(c.Value(t0 + (t1 - t0) * i / pieces));
    }
    std::map<std::size_t, double> furthest;  // by edge
    for (const gp_Pnt& p : points) {
      const bool outOfSite = !inside(p.X(), p.Y());
      double nearest = 1e300;
      for (std::size_t i = 0; i < n; ++i) nearest = std::min(nearest, segmentDistance(i, p.X(), p.Y()));
      for (std::size_t i = 0; i < n; ++i) {
        const double over = past(i, p.X(), p.Y());
        if (over <= 1.0) continue;
        // Inside the site, only a road's setback line is crossed (its edge moved in); outside it, every edge whose outer
        // side the point is on and which it is nearest to (a corner's two edges alike: コードレビュー 8).
        const bool setback = road[i] && !outOfSite && segmentDistance(i, p.X(), p.Y()) <= over + 1.0;
        const bool beyond = outOfSite && segmentDistance(i, p.X(), p.Y()) <= nearest + 1.0;
        if (setback || beyond) furthest[i] = std::max(furthest[i], over);
      }
    }
    for (const auto& [edge, over] : furthest) out.push_back({o.id, o.name, k, edge, road[edge], over});
  }
  return out;
}

std::string siteOverhangText(const SiteOverhang& s) {
  const std::string what = s.kind == "roof" ? "屋根" : s.kind == "canopy" ? "庇" : s.kind == "balcony" ? "バルコニー" : s.kind == "baywindow" ? "出窓" : s.kind == "porch" ? "ポーチ・外の段" : "壁";
  char mm[32];
  std::snprintf(mm, sizeof mm, "%.0f", s.overMm);
  return what + "「" + s.name + "」が" + (s.road ? "道路境界線" : "隣地境界線") + "（敷地の辺 " + std::to_string(s.edge + 1) + "）を " + mm +
         " mm 越えています" +
         (s.road ? "。建築物は道路に突き出して建築できません（建築基準法 第44条第1項）。軒の出・位置を直します。"
                 : "。敷地（令第1条第一号：建築物のある一団の土地）の外、隣地の上に出ています。軒の出・位置を直すか、扱いを審査機関に確かめます。");
}

std::string drawingFindingSeverity(const std::string& kind) {
  static const std::set<std::string> errors = {
      "off_paper",          "does_not_fit",      "tiny_text",         "text_on_text",     "frame_through_roof",
      "mark_not_in_legend", "structure_missing", "statement_missing", "drawing_off_paper", "height_mismatch",
      "ventilation_short",  // lane auditfix2 (令第20条の8)
      "coverage_over",      // lane houses3 (法第53条)
      "wind_area_short", "member_in_opening",  // lane auditfix1
      "wall_model_short",  // lane oneanswer1
      "outside_rule",  // lane review10: a 規定外 row of the set's own tables (基礎の構造方法 告示1347号, 柱の小径 令第43条)
      "over_site_boundary"};  // lane drawcheck §12: a road's side (a neighbour's: warning, given with the finding)
  return errors.count(kind) ? "error" : "warning";
}

std::vector<DrawingSetFinding> checkDrawingSetContents(const Document& document, const DrawingSet& set) {
  std::vector<DrawingSetFinding> out;
  WordsOnce wordsOnce;
  const std::size_t n = std::min(set.sheets.size(), set.names.size());
  std::vector<std::string> base(n);
  for (std::size_t i = 0; i < n; ++i) base[i] = sheetBaseName(set.names[i]);
  const auto add = [&](std::size_t sheet, const std::string& kind, std::string text, std::string other, std::string basis,
                       std::optional<gp_Pnt2d> at = std::nullopt, double height = 0.0, std::string severity = {}) {
    // Lane ceiling1: what 施行規則 第1条の3 asks of the application's drawings is not asked of the construction set (its site
    // plan's boundary, its notices ... are the application's; the other checks are the same).
    if (set.purpose == kConstructionPurpose && kind == "statement_missing") return;
    DrawingSetFinding f;
    f.sheet = sheet;
    f.kind = kind;
    f.severity = severity.empty() ? drawingFindingSeverity(kind) : severity;
    f.text = std::move(text);
    f.other = std::move(other);
    f.basis = std::move(basis);
    if (at) f.hasAt = true, f.at = *at;
    f.height = height;
    out.push_back(std::move(f));
  };
  const auto sheetsWhere = [&](const auto& pred) {
    std::vector<std::size_t> out;
    for (std::size_t i = 0; i < n; ++i)
      if (pred(base[i])) out.push_back(i);
    return out;
  };
  const auto sheetPointers = [&](const std::vector<std::size_t>& ids) {
    std::vector<const draw::Sheet*> out;
    for (std::size_t i : ids) out.push_back(&set.sheets[i]);
    return out;
  };
  std::vector<std::size_t> all(n);
  for (std::size_t i = 0; i < n; ++i) all[i] = i;

  // ---- 1. the papers: the drawing's lines inside the frame ----
  for (std::size_t i = 0; i < n; ++i) {
    const draw::Sheet& sheet = set.sheets[i];
    const double s = sheet.scale > 0 ? sheet.scale : 1.0;
    const Parts parts = partsOf(sheet);
    const double pw = sheet.paperWidth * s, ph = sheet.paperHeight * s;
    int offPaper = 0, offFrame = 0;
    std::optional<gp_Pnt2d> firstPaper, firstFrame;
    for (const Item& item : sheet.items) {
      if (item.kind == Item::Kind::Text || item.kind == Item::Kind::Image || item.pen == Pen::Frame || item.pen == Pen::TitleBlock)
        continue;
      Box b;
      extend(b, item);
      if (b.empty()) continue;
      const double tol = 0.5 * s;  // half a millimetre on paper: a line drawn on the frame is in it
      if (b.x0 < -tol || b.y0 < -tol || b.x1 > pw + tol || b.y1 > ph + tol) {
        if (offPaper++ == 0) firstPaper = onPaper(gp_Pnt2d(b.x0 < -tol ? b.x0 : b.x1, b.y0 < -tol ? b.y0 : b.y1), s);
      } else if (!parts.frame.empty() && (b.x0 < parts.frame.x0 - tol || b.y0 < parts.frame.y0 - tol ||
                                           b.x1 > parts.frame.x1 + tol || b.y1 > parts.frame.y1 + tol)) {
        if (offFrame++ == 0) firstFrame = onPaper(gp_Pnt2d(b.x0, b.y0), s);
      }
    }
    if (offPaper > 0)
      add(i, "drawing_off_paper", "図の線 " + std::to_string(offPaper) + " 本が紙の外に出ています（刷ると切れます）。縮尺か紙を見直します。", {},
          kPracticePaper, firstPaper);
    if (offFrame > 0)
      add(i, "drawing_off_frame", "図の線 " + std::to_string(offFrame) + " 本が枠の外（紙の余白）に出ています。", {}, kPracticePaper, firstFrame);
  }

  // Lane report1: the 構造計算書 is text and tables: what is asked of the drawings (their scales, statements, references) is
  // not asked of it.
  if (structureBookPurpose(set.purpose)) return out;
  // ---- 1b. lane drawfix2: every sleeve of the table by its number on the foundation plan ----
  for (std::size_t i = 0; i < n; ++i) {
    if (!contains(base[i], "伏図") || !contains(base[i], "基礎")) continue;
    std::vector<std::string> told = notesWhole(set.sheets[i]);
    told.insert(told.end(), set.sheets[i].leftOutWords.begin(), set.sheets[i].leftOutWords.end());  // lane plainframe1
    for (const std::string& note : told) {
      const std::string head = kSleevesNotNamed;
      const auto at = note.find(head);
      if (at == std::string::npos) continue;
      const std::string names = note.substr(at + head.size(), note.find("。", at) - at - head.size());
      add(i, "sleeve_not_on_plan", "スリーブの番号 " + names + " が図に書けていません（混んでいて置く場所がありません）。縮尺を上げるか、図の字を動かします。", names,
          "表「" + std::string(kSleeveTableTitle) + "」の番号と図の番号を照らし合わせる（製図の慣行）");
    }
  }

  // ---- 2. the scales of one kind of drawing ----
  struct Group {
    const char* name;
    bool (*member)(const std::string&);
    bool strict;
  };
  static const Group groups[] = {
      {"立面図", [](const std::string& b) { return isElevation(b); }, true},
      {"各階平面図", [](const std::string& b) { return isFloorPlan(b); }, true},
      {"断面図", [](const std::string& b) { return isSection(b); }, false},
      {"床伏図", [](const std::string& b) { return isFloorFraming(b); }, false},
      {"軸組図", [](const std::string& b) { return contains(b, "軸組図"); }, false},
      {"耐力壁配置図", [](const std::string& b) { return contains(b, "耐力壁配置図"); }, false},
      {"柱頭柱脚金物算定平面図", [](const std::string& b) { return contains(b, "金物算定平面図"); }, false},
      {"床面積求積図", [](const std::string& b) { return contains(b, "床面積求積図"); }, false},
      {"断熱範囲図（平面）", [](const std::string& b) { return startsWith(b, "断熱範囲図") && contains(b, "FL"); }, false},
  };
  for (const Group& g : groups) {
    const auto ids = sheetsWhere(g.member);
    if (ids.size() < 2) continue;
    std::map<long, int> count;
    for (std::size_t i : ids) ++count[std::lround(set.sheets[i].scale)];
    if (count.size() < 2) continue;
    // The scale most of them are at (the larger drawing when as many): the others are pointed at.
    long common = 0;
    int most = -1;
    for (const auto& [scale, c] : count)
      if (c > most) most = c, common = scale;
    for (std::size_t i : ids) {
      const long sc = std::lround(set.sheets[i].scale);
      if (sc == common) continue;
      add(i, "scale_mismatch",
          std::string(g.name) + "の縮尺がそろっていません：この紙は 1:" + std::to_string(sc) + "、ほかの " + std::to_string(most) +
              " 枚は 1:" + std::to_string(common) + "。並べて見比べる図なので同じ縮尺にします。",
          "1:" + std::to_string(sc), kPracticeScale, std::nullopt, 0.0, g.strict ? "error" : "warning");
    }
  }

  // ---- 2b. lane readfix: the sheets pointed at by name are in the set ----
  {
    std::set<std::string> known(base.begin(), base.end());
    for (std::size_t i = 0; i < n; ++i) {
      if (const std::string name = sheetBaseName(set.sheets[i].title); !name.empty()) known.insert(name);
      for (const Item* t : wordsOf(set.sheets[i]))
        if (t->height >= 4.0 && t->pen != Pen::TitleBlock) known.insert(sheetBaseName(t->text));  // a drawing's or a table's title on it
    }
    const auto aKindOfSheet = [](std::string name) {  // named as a drawing or a table is, its bracket apart
      if (const auto at = name.find("（"); at != std::string::npos) name.erase(at);
      return endsWith(name, "図") || endsWith(name, "表") || endsWith(name, "説明書") || endsWith(name, "一覧");
    };
    const auto withoutNumber = [](std::string s) {  // 「構造詳細図（べた基礎の断面）（A-131）」
      static const std::regex number(R"(（[A-Z]-\d+(〜)?）)");
      return s.find("（") == std::string::npos ? s : std::regex_replace(s, number, "");
    };
    // Lane ceiling1: the construction set's list names the sheets left out of it and where they are: found there
    // (lane sitefix3: from the list itself only — on any other sheet a man on the site has no such paper to turn to).
    std::string leftOut;
    for (std::size_t i = 0; i < n; ++i)
      if (contains(set.sheets[i].title, "図面リスト（実施図）"))
        for (const Item* t : wordsOf(set.sheets[i])) leftOut += t->text;
    const auto there = [&](const std::string& name) {
      return known.count(name) || std::any_of(known.begin(), known.end(), [&](std::string k) {
               // (lane drawpolish4: 「1FL 展開図 2」 is one of the 展開図)
               if (const auto at = k.rfind(' '); at != std::string::npos && at + 1 < k.size() && k.find_first_not_of("0123456789", at + 1) == std::string::npos) k.erase(at);
               // Lane houses2 (例題J・K): 「軸組図」 is the set's 「X1通り軸組図」… (the grid line's name before the kind).
               return endsWith(k, " " + name) || endsWith(k, "通り" + name) || startsWith(k, name + "（");  // 平面図: the 1FL 平面図; 配置図: the 配置図（検討用）
             });
    };
    for (std::size_t i = 0; i < n; ++i) {
      const std::vector<Item>& words = wordsOnce.of(set.sheets[i]);
      const double s = set.sheets[i].scale > 0 ? set.sheets[i].scale : 1.0;
      std::set<std::string> told;
      const bool list = contains(set.sheets[i].title, "図面リスト（実施図）");
      // Lane reviewfix1: the application's list names the 構造詳細図 left out of it as not here (a note of several lines, each
      // its own words on the sheet: told by the sheet, not by how the note begins).
      const bool submitList = contains(set.sheets[i].title, "図面リスト（提出用）");
      const auto missing = [&](const std::string& name, const Item& at) {
        if (name.empty() || there(name) || (list && contains(leftOut, name)) || !told.insert(name).second) return;
        add(i, "sheet_reference_missing", "「" + name + "」を見るように書いていますが、その名前の紙がこの図面一式にありません。", name,
            kPracticeReference, onPaper(at.points.front(), s), at.height);
      };
      std::optional<Item> column;  // a table's 詳しくは
      for (const Item& t : words) {
        if (t.pen == Pen::TitleBlock) continue;
        if (t.text == "詳しくは") {
          column = t;
          continue;
        }
        const std::string text = withoutNumber(t.text);
        if (column && std::abs(t.points.front().X() - column->points.front().X()) < 0.01 * s && t.height == column->height &&
            t.points.front().Y() < column->points.front().Y()) {
          // the names joined by 「・」 (a name may have one in it: 基礎・地盤説明書)
          const std::string dot = "・";
          for (std::size_t at = 0; at < text.size();) {
            std::size_t longest = 0;
            for (const std::string& k : known)
              if (k.size() > longest && text.compare(at, k.size(), k) == 0 &&
                  (at + k.size() == text.size() || text.compare(at + k.size(), dot.size(), dot) == 0))
                longest = k.size();
            std::size_t end = longest ? at + longest : std::min(text.find(dot, at), text.size());
            if (const std::string name = text.substr(at, end - at); !longest && aKindOfSheet(name) && !contains(name, "別途")) missing(name, t);
            at = end < text.size() ? end + dot.size() : end;
          }
          continue;
        }
        const std::string open = "「", close = "」";
        for (std::size_t at = text.find(open); at != std::string::npos; at = text.find(open, at + open.size())) {
          const std::size_t end = text.find(close, at);
          if (end == std::string::npos) break;
          const std::string name = sheetBaseName(text.substr(at + open.size(), end - at - open.size())), after = text.substr(end + close.size());
          const bool points = std::any_of(kPointing.begin(), kPointing.end(), [&](const char* w) { return startsWith(after, w); });
          if (points && aKindOfSheet(name)) missing(name, t);
        }
        if (submitList) continue;
        const std::string detail = "構造詳細図（", shut = "）";
        for (std::size_t at = text.find(detail); at != std::string::npos; at = text.find(detail, at + detail.size())) {
          const std::size_t end = text.find(shut, at);
          if (end == std::string::npos) break;
          const std::string name = text.substr(at, end + shut.size() - at), after = text.substr(end + shut.size());
          if (name == kDetailNotAttached) continue;  // lane reviewfix1: said to be left out
          // (its whole name: not the 電気設備の構造詳細図（…）, a drawing of another name)
          const std::string before = text.substr(0, at);
          static const char* const starts[] = {"「", "・", "と", "、", "は", "：", "。"};
          if (!before.empty() && std::none_of(std::begin(starts), std::end(starts), [&](const char* w) { return endsWith(before, w); })) continue;
          if (startsWith(after, "は描か") || std::isdigit(static_cast<unsigned char>(name[detail.size()]))) continue;
          missing(name, t);
        }
      }
    }
  }

  // ---- 3. the words' heights by their use ----
  const TextHeights chosen = textHeights(document);
  for (std::size_t i = 0; i < n; ++i) {
    const draw::Sheet& sheet = set.sheets[i];
    const double s = sheet.scale > 0 ? sheet.scale : 1.0;
    // Marks' own words (a detector's 煙 in its ring): words of one or two characters inside a small closed shape.
    std::vector<Shape> rings;
    std::vector<const Item*> bubbles;  // the grid's bubbles: their names shrink to fit the circle (a symbol's own words)
    for (const Item& item : sheet.items) {
      if (auto shape = shapeOf(item, s, true)) rings.push_back(*shape);
      if (item.pen == Pen::GridLabel && item.kind == Item::Kind::Arc && item.radius > 0) bubbles.push_back(&item);
    }
    int small = 0;
    const Item* first = nullptr;
    double least = 1e9;
    for (const Item* t : wordsOf(sheet)) {
      if (t->pen == Pen::TitleBlock || t->pen == Pen::Frame) continue;
      if (t->height < draw::kSmallestTextMm) continue;  // checkSheet's tiny_text
      double want = kReadableTextHeight;
      if (t->pen == Pen::Dimension) want = std::min(want, chosen.dimension);
      else if (t->pen == Pen::Level) want = std::min({want, chosen.level, chosen.levelValue});
      else want = std::min({want, chosen.note, chosen.mark, chosen.room});
      if (t->height >= want - 0.05) continue;
      if (t->pen == Pen::GridLabel && std::any_of(bubbles.begin(), bubbles.end(), [&](const Item* b) {
            return b->centre.Distance(t->points[0]) <= b->radius;
          }))
        continue;
      // a mark's own words: short, inside a mark
      std::size_t chars = 0;
      for (unsigned char c : t->text) chars += (c & 0xC0) != 0x80;
      if (chars <= 2 && std::any_of(rings.begin(), rings.end(), [&](const Shape& r) {
            return r.centre.Distance(t->points[0]) <= r.size * s;
          }))
        continue;
      if (small++ == 0) first = t;
      least = std::min(least, t->height);
    }
    if (small > 0)
      add(i, "small_text",
          "読む字が " + std::to_string(small) + " か所、用途の高さ（2.5 mm）より小さく書かれています（いちばん小さい " + mmText(least) +
              " mm）。A3 に刷った紙や縮小コピーで読みにくくなります。",
          first->text, kPracticeText, onPaper(first->points[0], s), first->height);
  }

  // ---- 4. the marks and the legend ----
  // A mark is the shapes drawn at one centre (a through column: its □ in a ring; a 小屋束: its ring, or its cut □ in the
  // ring). The legend's samples are read the same way. A mark is said to be in the legend when a sample is the same
  // shapes; when a sample has its outer shape only, the sample and the drawing differ (a warning); when none has even that,
  // the mark is not in the legend: an error for a symbol (a ring, a triangle, anything filled), a warning for a bare □
  // (a post's own outline looks so too).
  for (std::size_t i = 0; i < n; ++i) {
    if (!marksNeedALegend(base[i])) continue;
    const draw::Sheet& sheet = set.sheets[i];
    const double s = sheet.scale > 0 ? sheet.scale : 1.0;
    const Parts parts = partsOf(sheet);
    std::vector<std::pair<std::size_t, Shape>> shapes = segmentSquares(sheet.items, s);
    for (std::size_t k = 0; k < sheet.items.size(); ++k)
      if (const auto shape = shapeOf(sheet.items[k], s)) shapes.push_back({k, *shape});
    std::vector<Shape> inDrawing, inLegend;
    for (const auto& [k, shape] : shapes) {
      if (parts.legendFirst != std::string::npos && k >= parts.legendFirst && k < parts.legendEnd) inLegend.push_back(shape);
      else if (!parts.frame.empty() && !parts.frame.holds(shape.centre)) continue;
      else if (!parts.legend.empty() && parts.legend.holds(shape.centre, 1.0 * s)) continue;
      else if (shape.form == "oblong" && !shape.filled) continue;  // a short member's outline (240 mm at 1:50), not a mark
      else inDrawing.push_back(shape);
    }
    // The marks: the shapes at one centre (within 0.3 mm on paper), named by their forms, the largest first.
    struct Mark {
      std::string key, outer;
      std::vector<std::string> forms;
      gp_Pnt2d centre;
      std::vector<double> sizes;  // each shape's size on paper (mm), as `forms` (lane drawfix 2026-12-20)
    };
    const auto marksOf = [&](std::vector<Shape> list) {
      std::vector<Mark> out;
      std::vector<bool> used(list.size(), false);
      std::sort(list.begin(), list.end(), [](const Shape& x, const Shape& y) { return x.size > y.size; });
      for (std::size_t a = 0; a < list.size(); ++a) {
        if (used[a]) continue;
        std::vector<std::string> forms = {formWords(list[a].key())};
        std::vector<double> sizes = {list[a].size};
        for (std::size_t b = a + 1; b < list.size(); ++b)
          if (!used[b] && list[b].centre.Distance(list[a].centre) <= 0.3 * s) {
            used[b] = true;
            const std::string f = formWords(list[b].key());
            // a □ in a □ is read as one □ (a post's own outline in its symbol's □; the 二重の□ too, in the legend as in the
            // drawing, so they are compared alike). Lane bugfix2 (コードレビュー 26): only the □: a ○ in a ○ (◎) is not a ○.
            const bool square = f == formWords("square") || f == formWords("oblong");
            if (!square || std::find(forms.begin(), forms.end(), f) == forms.end()) forms.push_back(f), sizes.push_back(list[b].size);
          }
        std::string key;
        for (std::size_t f = 0; f < forms.size(); ++f) key += (f == 0 ? "" : "の中に") + forms[f];
        out.push_back({key, forms.front(), forms, list[a].centre, sizes});
      }
      return out;
    };
    // whether every shape of `part` is among those of `whole`
    const auto within = [](const Mark& part, const Mark& whole) {
      return std::all_of(part.forms.begin(), part.forms.end(),
                         [&](const std::string& f) { return std::find(whole.forms.begin(), whole.forms.end(), f) != whole.forms.end(); });
    };
    const auto drawn = marksOf(inDrawing), samples = marksOf(inLegend);
    std::map<std::string, std::vector<const Mark*>> byKey;
    for (const Mark& m : drawn) byKey[m.key].push_back(&m);
    const auto sampleWith = [&](const auto& pred) { return std::any_of(samples.begin(), samples.end(), pred); };
    // Lane drawfix 2026-12-20 (S3 日本住宅・木材技術センター「確認申請図書の作成例（構造図）」p.4 小屋伏図): a 小屋束 standing
    // over a column is drawn over the column's mark (the small ○ over the 下階柱's ×; over a 通し柱's large ○), and the legend
    // names each mark on its own row. A mark of rings alone (a × is no shape here), each ring a size of its own (the larger
    // at least 1.5 times the smaller), is read as those samples drawn over each other when as many legend samples that are
    // one ring each have the rings' sizes in the same proportion, smallest to smallest (each ring over its sample within
    // 1.35 times of the others': the marks of a sheet are drawn for one scale, which may not be the legend's). Rings of one
    // size (two marks of one kind at one point), or a ring with a △ / □ (an M12 and an M16 at one point), are told as before.
    const auto overlaidSamples = [&](const Mark& m) {
      if (m.forms.size() < 2 || m.sizes.size() != m.forms.size()) return false;
      // Lane drawpolish2 (例題I の基礎・土台伏図): and a column's □ in a pile's ring under it, each with its own row. (A ring
      // about as large as the □, an M12 at the column's place, is still told by the sizes below.)
      if (std::any_of(m.forms.begin(), m.forms.end(), [](const std::string& f) { return f != formWords("ring") && f != formWords("square"); })) return false;
      std::vector<std::pair<double, std::string>> own;
      for (std::size_t k = 0; k < m.sizes.size(); ++k) own.push_back({m.sizes[k], m.forms[k]});
      std::sort(own.begin(), own.end());
      std::vector<double> sizes;
      for (const auto& [size, form] : own) sizes.push_back(size);
      for (std::size_t k = 1; k < sizes.size(); ++k)
        if (sizes[k] < 1.5 * sizes[k - 1]) return false;
      std::vector<std::pair<double, std::string>> rows;  // the legend's samples of one ring or one □, their sizes
      for (const Mark& sample : samples)
        if (sample.forms.size() == 1 && (sample.forms.front() == formWords("ring") || sample.forms.front() == formWords("square")) &&
            !sample.sizes.empty() && sample.sizes.front() > 0)
          rows.push_back({sample.sizes.front(), sample.forms.front()});
      std::sort(rows.begin(), rows.end());
      // each choice of as many rows, in order of size, paired with the rings in order of size
      const std::size_t n = sizes.size();
      std::vector<std::size_t> pick;
      const std::function<bool(std::size_t)> fits = [&](std::size_t from) -> bool {
        if (pick.size() == n) {
          double lo = 1e300, hi = 0;
          for (std::size_t k = 0; k < n; ++k) {
            if (rows[pick[k]].second != own[k].second) return false;
            const double f = sizes[k] / rows[pick[k]].first;
            lo = std::min(lo, f), hi = std::max(hi, f);
          }
          return lo >= 0.4 && hi <= 2.5 && hi <= 1.35 * lo;
        }
        for (std::size_t r = from; r < rows.size(); ++r) {
          pick.push_back(r);
          if (fits(r + 1)) return true;
          pick.pop_back();
        }
        return false;
      };
      return fits(0);
    };
    for (const auto& [key, marks] : byKey) {
      const Mark& m = *marks.front();
      // a bare □ is not told: a member's own outline seen from above (a post, a 転び止め between 登り梁: 例題N's
      // 小屋伏図（登り梁）, which draws no column) is one too, and the sheet cannot tell them from a symbol
      if (key == "□") continue;
      if (sampleWith([&](const Mark& x) { return x.key == key; })) continue;
      if (overlaidSamples(m)) continue;
      const std::string count = std::to_string(marks.size());
      // the sample with the most of its shapes (コードレビュー 26: by their number, not the words' bytes)
      std::string part;
      std::size_t partForms = 0;
      for (const Mark& x : samples)
        if (within(x, m) && x.forms.size() > partForms) part = x.key, partForms = x.forms.size();
      if (!part.empty())
        add(i, "legend_sample_differs",
            "図の記号「" + key + "」（" + count + " か所）と同じ形の見本が凡例にありません（一部の「" + part +
                "」の見本はあります）。凡例の見本を図と同じ形にするか、記号が重なっていないか確かめます。",
            key, kPracticeLegend, onPaper(m.centre, s));
      else if (parts.legendFirst == std::string::npos)
        add(i, "mark_not_in_legend", "図に記号「" + key + "」が " + count + " か所ありますが、この紙に凡例がありません。", key, kPracticeLegend,
            onPaper(m.centre, s), 0.0, key == "□" ? "warning" : "error");
      else
        add(i, "mark_not_in_legend",
            "図の記号「" + key + "」（" + count + " か所）が凡例にありません（同じ形の見本がありません）。" +
                (key == "□" ? std::string("柱・束の切り口なら、凡例に「柱」などの行を足します。") : std::string()),
            key, kPracticeLegend, onPaper(m.centre, s), 0.0, key == "□" ? "warning" : "error");
    }
    // A page of a split drawing has the legend of the whole drawing: a sample of a mark on another page is not unused.
    const bool page = base[i] != set.names[i];
    std::set<std::string> told;
    for (const Mark& x : samples) {
      if (page) break;
      if (x.key == "□" && set.sheets[i].symbols.count("member_cut")) continue;  // lane plainframe1: 「切断した構造材」: a cut beam is as tall as it is
      if (byKey.count(x.key) || !told.insert(x.key).second) continue;
      // drawn as a part of a larger mark (the column's □ in a through column's ring): used
      if (std::any_of(drawn.begin(), drawn.end(), [&](const Mark& m) { return within(x, m); })) continue;
      add(i, "legend_sample_unused", "凡例の見本「" + x.key + "」と同じ形の記号が図にありません。図の記号と見本の形が違わないか確かめます。", x.key,
          kPracticeLegend, onPaper(x.centre, s));
    }
  }

  // ---- 5. what the structural sheets must show ----
  const auto structure = [&](std::size_t at, const std::string& text, const std::string& what, const char* basis) {
    add(at, "structure_missing", text, what, basis);
  };
  // the pages of one drawing (「基礎・土台伏図（1/3）」...) together
  std::map<std::string, std::vector<std::size_t>> drawings;
  std::vector<std::string> order;
  for (std::size_t i = 0; i < n; ++i) {
    // The roof framing plans together (「小屋伏図（桁の高さ）」 and 「小屋伏図（登り梁）」: the roof is read on one of them).
    const std::string key = isRoofFraming(base[i]) ? (contains(base[i], "下屋伏図") ? std::string("下屋伏図") : std::string("小屋伏図")) : base[i];
    if (!drawings.count(key)) order.push_back(key);
    drawings[key].push_back(i);
  }
  const auto anySymbol = [&](const std::vector<std::size_t>& pages, std::initializer_list<const char*> keys) {
    return std::any_of(pages.begin(), pages.end(), [&](std::size_t p) { return hasSymbol(set.sheets[p], keys); });
  };
  static const std::regex beamMark(R"(^(G|B|DS|KG|KB)\d{1,3}$)");
  static const std::regex beamMarkWithDepth(R"(^(G|B|DS|KG|KB)\d{1,3}\s+\d{2,3}$)");
  // Lane bugfix2 (コードレビュー 17): a pitch standing alone (「4/10」「4.5 / 10」「4寸」), not a date's figures (「2026/10/05」
  // 「12/10」 in the title block: those words are not read either).
  static const std::regex pitch(R"(((^|[^0-9./])\d{1,2}(\.\d+)?\s*/\s*10($|[^0-9/]))|(\d+(\.\d+)?\s*寸))");
  for (const std::string& name : order) {
    const auto& pages = drawings[name];
    const std::size_t first = pages.front();
    if (isFoundationPlan(name)) {
      // Lane codereview4: the first storey's columns whose metal is not decided (N over 5.6, not evaluated), told whatever △ there are.
      for (std::size_t p : pages) {
        const auto words = wordsOf(set.sheets[p]);
        const auto open = std::find_if(words.begin(), words.end(), [&](const Item* t) { return contains(t->text, "N値が 5.6 を超えるか未評価"); });
        if (open == words.end()) continue;
        add(first, "structure_missing", name + "に引き寄せ金物の決まっていない柱があります（「" + (*open)->text + "」）。耐力壁を分けるか、構造計算で金物を決めます。",
            "引き寄せ金物", kExampleS3, std::nullopt, 0.0, "warning");
        break;
      }
      // Lane plainframe1: the columns are on the 土台伏図 where the concrete and the sills are two sheets.
      const auto sills = drawings.find("土台伏図");
      const bool apart = sills != drawings.end();
      if (!anySymbol(apart ? sills->second : pages, {"column_cut", "through_column", "frame_column", "column_both", "frame_through"}))
        structure(apart ? sills->second.front() : first, (apart ? sills->first : name) + "に柱（管柱・通し柱）が描かれていません。アンカーボルトが耐力壁の両端・柱の脇にあるか図で確かめられません。", "柱",
                  kExampleS3);
      if (!anySymbol(pages, {"anchor_bolt"}))
        structure(first, name + "にアンカーボルト（M12 ○）がありません。", "アンカーボルト M12", kExampleS3);
      if (!anySymbol(pages, {"hold_down_anchor"})) {
        // The plan says why there are none: none needed (the N値 table), or the N値 not worked out (then 未評価).
        std::string why;
        for (std::size_t p : pages)
          for (const Item* t : wordsOf(set.sheets[p]))
            if (contains(t->text, "ホールダウン用アンカーボルト") || contains(t->text, "引き寄せ金物用")) why = t->text;
        if (why.empty())  // lane plainframe1: 「N値計算の結果が無い」 is told in the check's list, not on the paper
          for (std::size_t p : pages)
            for (const std::string& w : set.sheets[p].leftOutWords)
              if (contains(w, "ホールダウン用アンカーボルト")) why = w;
        if (why.empty())
          structure(first, name + "に、引き寄せ金物用のアンカーボルト（M16 △）も、要らない理由の注記もありません。", "アンカーボルト M16",
                    kExampleS3);
        else if (contains(why, "結果が無い"))
          add(first, "structure_missing",
              name + "に引き寄せ金物用のアンカーボルト（M16 △）がありません。N値計算の結果が無いので、要るかどうか未評価です（「" + why + "」）。",
              "アンカーボルト M16", kExampleS3, std::nullopt, 0.0, "warning");
      }
    } else if (isFloorFraming(name)) {
      const int storey = floorFramingStorey(name);
      if (storey >= 2 && !anySymbol(pages, {"lower_column", "column_both", "column_cut", "through_column", "frame_through"}))
        structure(first, name + "に下の階の柱（×）が描かれていません。梁がどこで柱に支えられるか読めません。", "下の階の柱", kExampleS3);
      std::vector<std::string> bare;
      int withDepth = 0;
      for (std::size_t p : pages)
        for (const Item* t : wordsOf(set.sheets[p])) {
          if (std::regex_match(t->text, beamMarkWithDepth)) ++withDepth;
          else if (std::regex_match(t->text, beamMark) && bare.size() < 50) bare.push_back(t->text);
        }
      if (!bare.empty()) {
        std::string list;
        std::set<std::string> seen;
        for (const std::string& b : bare)
          if (seen.insert(b).second && seen.size() <= 6) list += (list.empty() ? "" : "・") + b;
        structure(first,
                  name + "の梁の符号 " + std::to_string(bare.size()) + " か所に梁せいがありません（" + list +
                      (seen.size() > 6 ? " ほか" : "") + "）。伏図の梁は符号の後にせいを書きます（例「G06 240」）。",
                  list, kExampleS3);
      }
    } else if (isRoofFraming(name)) {
      const bool arrow = anySymbol(pages, {"roof_fall", "sloped_beam"});
      bool pitched = false;
      for (std::size_t p : pages)
        for (const Item* t : wordsOf(set.sheets[p]))
          if (t->pen != Pen::TitleBlock && t->pen != Pen::Frame) pitched = pitched || std::regex_search(t->text, pitch);
      if (!arrow || !pitched)
        structure(first,
                  name + "に屋根の" + std::string(!arrow && !pitched ? "流れの矢印と勾配" : !arrow ? "流れの矢印" : "勾配（「4/10」など）") +
                      "がありません。どの向きにどれだけ下がる屋根を受けるか読めません。",
                  !arrow ? "流れの矢印" : "勾配", "製図の慣行（伏図の屋根面ごとの勾配矢印）");
    } else if (isKanabakari(name)) {
      for (std::size_t p : pages) {
        const draw::Sheet& sheet = set.sheets[p];
        // the ground: the ground line (the GL's thick line), or the GL / 地盤面 drawn as a level (its line, ▽ and name)
        bool groundLine = std::any_of(sheet.items.begin(), sheet.items.end(), [](const Item& i) { return i.pen == Pen::Ground; });
        bool glWord = false, baseWord = false;
        for (const Item* t : wordsOf(sheet)) {
          const bool ground = contains(t->text, "GL") || contains(t->text, "地盤面");
          glWord = glWord || ground;
          groundLine = groundLine || (ground && t->pen == Pen::Level);
          baseWord = baseWord || contains(t->text, "基礎天端");
        }
        if (!groundLine || !glWord)
          structure(p, set.names[p] + "に地盤面（GL）の線" + std::string(groundLine ? "の名前" : "") + "がありません。高さの寸法の起点が読めません。",
                    "地盤面の線", kExampleS4);
        if (!baseWord)
          structure(p, set.names[p] + "に基礎の高さ（▽基礎天端と、地盤面からの寸法）がありません。", "基礎の高さ", kExampleS4);
      }
    }
  }

  // ---- 6. the statements the 施行規則 第1条の3 asks the drawings for ----
  const auto plans = sheetsWhere([](const std::string& b) { return isFloorPlan(b); });
  const auto sections = sheetsWhere([](const std::string& b) { return isSection(b); });
  const auto elevations = sheetsWhere([](const std::string& b) { return isElevation(b); });
  const auto kanabakari = sheetsWhere([](const std::string& b) { return isKanabakari(b); });
  const auto everySheet = sheetPointers(all);
  const auto statement = [&](std::size_t at, const std::string& text, const std::string& what, const std::string& basis) {
    add(at, "statement_missing", text, what, basis);
  };
  const std::size_t firstPlan = plans.empty() ? DrawingSetFinding::kWholeSet : plans.front();
  const std::size_t firstSection = !sections.empty() ? sections.front() : !kanabakari.empty() ? kanabakari.front() : DrawingSetFinding::kWholeSet;
  // The building has these: stairs, columns through two storeys, braces, a timber lowest floor (a 1階床伏図).
  bool stairs = false;
  for (const Object& o : document.objects()) {
    const auto k = o.attributes.find("kind");
    if (k != o.attributes.end() && k->second == "stair" && document.isVisible(o.id)) stairs = true;
  }
  const bool timberGroundFloor = !sheetsWhere([](const std::string& b) { return isFloorFraming(b) && floorFramingStorey(b) == 1; }).empty();
  const bool anyBuilding = !plans.empty();
  if (anyBuilding) {
    // 表一（い）: the plans and the sections are each "二面以上" only for the sections and elevations.
    if (sections.size() + kanabakari.size() < 2)
      statement(firstSection, "断面図が " + std::to_string(sections.size() + kanabakari.size()) + " 面しかありません（二面以上）。", "断面図", kTable1Section);
    if (elevations.size() < 2)
      statement(firstPlan, "立面図が " + std::to_string(elevations.size()) + " 面しかありません（二面以上）。", "立面図", kTable1Elevation);
    // 表一（ろ）断面図: 地盤面、各階の床及び天井の高さ、軒及びひさしの出、建築物の各部分の高さ.
    if (!sections.empty()) {
      const auto sectionSheets = sheetPointers(sections);
      struct Want {
        std::vector<std::string> words;
        const char* what;
      };
      const Want wants[] = {{{"GL", "地盤面"}, "地盤面"},
                            {{"FL"}, "各階の床の高さ"},
                            {{"CH", "天井高", "天井の高さ"}, "天井の高さ"},
                            {{"軒の出"}, "軒の出"},
                            {{"軒高", "最高の高さ", "最高高さ"}, "建築物の各部分の高さ（軒高・最高の高さ）"}};
      for (const Want& w : wants)
        if (!says(sectionSheets, w.words) && !says(sheetPointers(kanabakari), w.words))
          statement(sections.front(), "断面図に「" + std::string(w.what) + "」がありません。", w.what, kTable1Section);
    }
    // 表二（六十五）: 住宅用防災機器の位置及び種類 on the plans.
    const bool alarms = std::any_of(plans.begin(), plans.end(), [&](std::size_t p) {
      return hasSymbolPrefix(set.sheets[p], "device:smoke_detector|") || hasSymbolPrefix(set.sheets[p], "device:heat_detector|");
    });
    if (!alarms)
      statement(firstPlan, "各階平面図に住宅用防災機器（住宅用火災警報器など）の位置と種類がありません。", "住宅用防災機器", kTable2Alarm);
    // 表一（い）: 通し柱の位置, 壁及び筋かいの位置及び種類 (on the plans, or another drawing: 第6項).
    bool throughColumns = false, braces = false;
    for (std::size_t i = 0; i < n; ++i) {
      throughColumns = throughColumns || hasSymbol(set.sheets[i], {"through_column", "through_column_box", "frame_through", "through_column_elevation"});
      braces = braces || hasSymbol(set.sheets[i], {"brace", "brace_double"});
    }
    bool planThrough = false, planBraces = false;
    for (std::size_t p : plans) {
      planThrough = planThrough || hasSymbol(set.sheets[p], {"through_column", "through_column_box", "frame_through"});
      planBraces = planBraces || hasSymbol(set.sheets[p], {"brace", "brace_double"});
    }
    const auto bracingPlans = sheetsWhere([](const std::string& b) { return contains(b, "耐力壁配置図"); });
    for (std::size_t p : bracingPlans) {
      planThrough = planThrough || hasSymbol(set.sheets[p], {"through_column", "through_column_box", "frame_through"});
      planBraces = planBraces || hasSymbol(set.sheets[p], {"brace", "brace_double", "bearing_wall"});
    }
    if (throughColumns && !planThrough)
      statement(firstPlan, "通し柱は伏図・軸組図にありますが、各階平面図（または耐力壁配置図）に通し柱の位置がありません。", "通し柱の位置",
                std::string(kTable1Plan) + "。" + kOtherDrawing);
    if (braces && !planBraces)
      statement(firstPlan, "筋かいは軸組図にありますが、各階平面図（または耐力壁配置図）に筋かいの位置と種類がありません。", "筋かいの位置及び種類",
                std::string(kTable1Plan) + "。" + kOtherDrawing);
    // 表二（十六）令第二章第三節: stairs.
    if (stairs) {
      if (!says(sheetPointers(plans), {"階段"}) && !says(sheetPointers(plans), {"UP", "上り", "DN"}))
        statement(firstPlan, "各階平面図に階段の位置（「階段」・上りの矢印の字）がありません。", "階段の位置", kTable2Stair);
      if (!says(everySheet, {"手すり", "手摺"}))
        statement(firstPlan, "階段の手すり（令第25条）の位置と構造が、平面図・断面図・ほかのどの紙にもありません。", "手すり",
                  std::string(kTable2Stair) + "。" + kOtherDrawing);
      if (!(says(everySheet, {"蹴上"}) && says(everySheet, {"踏面"})))
        statement(firstSection, "階段の構造（蹴上げ・踏面の寸法、令第23条）が、断面図・ほかのどの紙にもありません。", "階段の構造",
                  std::string(kTable2Stair) + "。" + kOtherDrawing);
    }
    // 表二（十六）令第二章第二節: a timber lowest floor's height and 防湿, the 換気孔, the ねずみよけ (令22条).
    if (timberGroundFloor) {
      // Lane bugfix2 (コードレビュー 23): the 令第22条 ただし書 said in one place (one text with both), not the two words found
      // anywhere apart in the set (a 「ただし書」 of another article).
      bool exempt = false;
      for (const draw::Sheet* sh : everySheet)
        for (const Item& t : wordsOnce.of(*sh))
          exempt = exempt || ((statesIn(t.text, "ただし書")) && (statesIn(t.text, "令第22条") || statesIn(t.text, "令22条")));
      if (!says(everySheet, {"防湿"}))
        statement(firstSection, "最下階の木造の床の防湿方法（令第22条：防湿フィルム・土間コンクリートなど）が、断面図・ほかのどの紙にもありません。",
                  "防湿方法", std::string(kTable2Floor) + "。" + kOtherDrawing);
      if (!exempt && !says(everySheet, {"換気孔", "基礎パッキン", "気密パッキン"}))
        statement(firstSection, "外壁の床下部分の換気孔（令第22条：5 m 以下ごとに 300 cm² 以上。基礎パッキンならその旨）の位置が、どの紙にもありません。",
                  "換気孔", std::string(kTable2Floor) + "。" + kOtherDrawing);
      if (!exempt && !says(everySheet, {"ねずみ", "気密パッキン"}))
        statement(firstSection, "ねずみの侵入を防ぐための設備（令第22条）の設置状況が、どの紙にもありません（未入力を含む）。", "ねずみよけ",
                  std::string(kTable2Floor) + "。" + kOtherDrawing);
    }
  }

  // 表一（ろ）二面以上の立面図「延焼のおそれのある部分の外壁及び軒裏の構造」(模擬審査 S-5): elevations that mark the walls
  // in the 延焼のおそれのある部分 state the 軒裏 over them too; written 未入力, it is the person's input still to come (a
  // warning: the drawing says what is missing), not written at all, an error.
  if (!elevations.empty()) {
    const auto elevationSheets = sheetPointers(elevations);
    bool walls = false;  // the walls in the 延焼のおそれのある部分 marked (their construction given or 未入力)
    for (const draw::Sheet* sh : elevationSheets)
      for (const Item* t : wordsOf(*sh)) walls = walls || contains(t->text, "延焼のおそれのある部分の外壁");
    if (walls && !says(elevationSheets, {"延焼のおそれのある部分の軒裏", "軒裏："})) {
      bool blank = false;
      for (const draw::Sheet* sh : elevationSheets)
        for (const Item* t : wordsOf(*sh)) blank = blank || (contains(t->text, "軒裏") && contains(t->text, "未入力"));
      add(elevations.front(), "statement_missing",
          blank ? "立面図の延焼のおそれのある部分の軒裏の構造が未入力です（構造の仕様（防火）で選びます）。"
                : "立面図に延焼のおそれのある部分の軒裏の構造がありません（外壁だけ）。",
          "軒裏の構造", kTable1Elevation, std::nullopt, 0.0, blank ? "warning" : "");
    }
  }

  // ---- 6b. lane rule13b: the rest of the 施行規則 第1条の3 ----
  {
    bool roofs = false;
    for (const Object& o : document.objects()) {
      const auto k = o.attributes.find("kind");
      if (k != o.attributes.end() && k->second == "roof" && document.isVisible(o.id)) roofs = true;
    }
    // 表一（い）配置図: the rain's way (the site plan writes it in one line, 「雨水の排出経路：…」, naming what is 未入力).
    const auto sitePlans = sheetsWhere([](const std::string& b) { return contains(b, "配置図"); });
    if (roofs && !sitePlans.empty()) {
      // the note's line with the lines it wraps onto: the next words while a 「（」 is open or they go on with 「→」「（」
      const auto count = [](const std::string& s, const std::string& w) {
        std::size_t c = 0;
        for (std::size_t at = s.find(w); at != std::string::npos; at = s.find(w, at + w.size())) ++c;
        return c;
      };
      std::string line;
      for (const draw::Sheet* sh : sheetPointers(sitePlans)) {
        const auto words = wordsOf(*sh);
        for (std::size_t k = 0; k < words.size() && line.empty(); ++k) {
          if (!contains(words[k]->text, "雨水の排出経路")) continue;
          line = words[k]->text;
          for (std::size_t j = k + 1; j < words.size() && j <= k + 4; ++j) {
            std::string next = words[j]->text;  // a wrapped line starts with the note's indent (spaces, 全角の空白)
            for (bool trimmed = true; trimmed;) {
              trimmed = false;
              for (const std::string space : {std::string(" "), std::string("　")})
                if (next.rfind(space, 0) == 0) {
                  next.erase(0, space.size());
                  trimmed = true;
                }
            }
            const bool open = count(line, "（") > count(line, "）");
            if (words[j]->pen != words[k]->pen || !(open || next.rfind("→", 0) == 0 || next.rfind("（", 0) == 0)) break;
            line += next;
          }
        }
      }
      if (line.empty())
        statement(sitePlans.front(), "配置図に雨水の排出経路（竪樋・雨水ます・雨水管・雨水の放流先）がありません。", "雨水の排出経路", kTable1Site);
      else if (contains(line, "未入力")) {
        // the names in 「（未入力：竪樋・…）」 or 「未入力（竪樋・…）」
        std::string what = line.substr(line.find("未入力") + std::string("未入力").size());
        for (const char* lead : {"：", "（"})
          if (what.rfind(lead, 0) == 0) what = what.substr(std::string(lead).size());
        if (const auto close = what.find("）"); close != std::string::npos) what = what.substr(0, close);
        add(sitePlans.front(), "statement_missing", "配置図の雨水の排出経路に未入力の物があります（" + what + "。排水の入力で入れます）。",
            "雨水の排出経路", kTable1Site, std::nullopt, 0.0, "warning");
      }
    }
    // 表二（一）構造詳細図: how the roofing is fixed (令第39条第2項): the 外壁・屋根の構成's 「屋根ふき材の取付け」 or the 仕様表's
    // 「屋根ふき材の固定方法」; 未入力 there (no roof build-up chosen) is the person's input still to come.
    if (roofs && n > 0) {
      bool said = false, blank = false;
      std::size_t where = DrawingSetFinding::kWholeSet;
      for (std::size_t i = 0; i < n; ++i)
        for (const Item& t : wordsOnce.of(set.sheets[i])) {
          if (contains(t.text, "屋根ふき材の取付け") || contains(t.text, "屋根ふき材の固定方法")) {
            said = true;
            if (where == DrawingSetFinding::kWholeSet) where = i;
          }
          if (contains(t.text, "屋根の構成") && (contains(t.text, "未入力") || contains(t.text, "出していない"))) blank = true;
        }
      if (!said) {
        const auto details = sheetsWhere([](const std::string& b) { return contains(b, "構造詳細図"); });
        statement(details.empty() ? DrawingSetFinding::kWholeSet : details.front(),
                  "屋根ふき材の取付け部分の構造方法（令第39条第2項・告示109号 第1）が、構造詳細図・ほかのどの紙にもありません。",
                  "屋根ふき材の取付け", std::string(kTable2Roofing) + "。" + kOtherDrawing);
      } else if (blank) {
        add(where, "statement_missing",
            "屋根ふき材の取付け部分の構造方法が未入力です（屋根のプロパティの「屋根の構成」で選びます）。", "屋根ふき材の取付け",
            kTable2Roofing, std::nullopt, 0.0, "warning");
      }
    }
    // 第1項第一号: the designer's name on every paper (the title block of each sheet: the tables' and the cover's too).
    {
      const auto outline = projectOutline(document);
      const auto it = outline.find("form_designer_name");
      const std::string name = it == outline.end() ? std::string() : it->second;
      if (name.find_first_not_of(" \t　") == std::string::npos) {
        if (n > 0)
          add(DrawingSetFinding::kWholeSet, "statement_missing",
              "設計者の氏名が未入力です（計画概要の「設計者の氏名」）。図面の表題欄に入りません。", "設計者の氏名", kDesignerName,
              std::nullopt, 0.0, "warning");
      } else {
        for (std::size_t i = 0; i < n; ++i) {
          bool block = false, named = false;
          for (const Item& t : set.sheets[i].items) {
            if (t.kind != Item::Kind::Text) continue;
            block = block || t.pen == Pen::TitleBlock;
            named = named || contains(t.text, name);
          }
          if (block && !named) statement(i, set.names[i] + "の表題欄に設計者の氏名がありません。", "設計者の氏名", kDesignerName);
        }
      }
    }
  }

  // ---- 6c. lane auditfix2 (docs/lanes/auditfix2.md): what stops the application and was told nowhere ----
  {
    // A-8: no 付近見取図 in the set (a real site: its boundary given), not even a word of it.
    const auto maps = sheetsWhere([](const std::string& b) { return contains(b, "付近見取図") || contains(b, "附近見取図"); });
    if (!plans.empty() && maps.empty() && document.settings().siteBoundary)
      statement(DrawingSetFinding::kWholeSet,
                "付近見取図がありません（申請に要る図書）。申請 › 敷地・配置図 › 付近見取図の位置 で、敷地の緯度・経度を入れます（AI は set_vicinity_map）。",
                "付近見取図", kTable1Vicinity);
    // A-9: the forms' items still 未入力, the main ones named with where they are given.
    if (std::any_of(set.names.begin(), set.names.end(), [](const std::string& s) { return contains(s, "確認申請書") || contains(s, "建築計画概要書"); })) {
      struct Main {
        const char *words, *what, *where;
        const char* also = "";  // the item too, of a heading's several (the 氏名, not the 郵便番号)
      };
      static const Main kMain[] = {
          {"【1．建築主】", "建築主の氏名", "計画概要の項目", "氏名"},
          {"【1．建築主】", "建築主の住所", "計画概要の項目", "住所"},
          {"設計者", "設計者の氏名", "計画概要の項目", "氏名"},
          {"【1．地名地番】", "地名地番", "計画概要の項目"},
          {"【イ．幅員】", "道路の幅員", "敷地の道路"},
          {"【ロ．敷地と接している部分の長さ】", "接道の長さ", "敷地の道路"},
          {"【イ．敷地面積】", "敷地面積", "敷地境界"},
          {"【ロ．用途地域等】", "用途地域", "高さの制限の設定・計画概要の項目"},
          {"建築物の容積率】", "指定容積率", "計画概要の項目"},
          {"建築物の建蔽率】", "指定建蔽率", "計画概要の項目"},
          {"【8．主要用途】", "主要用途", "計画概要の項目"},
          {"【9．工事種別】", "工事種別", "計画概要の項目"},
          {"【10．建築面積】", "建築面積・建蔽率", "敷地境界・工事種別（改築・移転は「改築・移転の範囲」も）"},
          {"【11．延べ面積】", "延べ面積・容積率", "敷地境界・工事種別（改築・移転は「改築・移転の範囲」も）"},
          {"【イ．最高の高さ】", "最高の高さ", "計画概要の項目（最高の高さ）"},
          {"【ロ．階数】", "階数", "計画概要の項目（地上階数・地下階数）"},
          {"【ハ．構造】", "構造", "計画概要の項目"},
      };
      std::vector<std::string> mainItems;
      std::size_t rest = 0;
      std::string others;
      std::set<std::string> seen;
      for (const PermitFormFace& face : permitApplicationFaces(document, set.names, set.purpose)) {
        if (contains(face.title, "概要書")) continue;  // the same items again
        for (const std::string& item : face.missing) {
          const Main* found = nullptr;
          if (contains(face.title, "第二面") || contains(face.title, "第三面"))
            for (const Main& m : kMain)
              // (lane houses3: 「氏名のフリガナ」 is not the 氏名: a name given was told to be missing)
              if (!found && contains(item, m.words) && contains(item, m.also) && !contains(item, "フリガナ")) found = &m;
          if (!found) {
            if (++rest <= 6) others += (others.empty() ? "" : "・") + item;
          } else if (seen.insert(found->what).second) {
            mainItems.push_back(std::string(found->what) + "（" + found->where + "）");
          }
        }
      }
      std::size_t at = DrawingSetFinding::kWholeSet;
      for (std::size_t i = 0; i < n && at == DrawingSetFinding::kWholeSet; ++i)
        if (contains(set.names[i], mainItems.empty() ? "確認申請書（第四面）" : "確認申請書（第三面）")) at = i;
      if (!mainItems.empty()) {
        std::string list;
        for (const auto& m : mainItems) list += (list.empty() ? "" : "、") + m;
        add(at, "statement_missing",
            "確認申請書・建築計画概要書の主な欄が未入力です：" + list + "。かっこの所で入れます（計画概要の項目は 申請 › 計画概要の項目、AI は set_project_outline）。",
            "申請書の主な欄", kForm, std::nullopt, 0.0, "warning");
      }
      if (rest > 0)
        add(at, "statement_missing",
            "確認申請書のほかの欄が " + std::to_string(rest) + " か所 未入力です：" + others + (rest > 6 ? " ほか" : "") +
                "。計画概要の項目・構造と防火の仕様で入れるか、申請書に書きます。",
            "申請書のほかの欄", kForm, std::nullopt, 0.0, "warning");
    }
    // Lane houses3 (家 C-4): the 建蔽率 over its limit was told by no check.
    if (const std::string over = coverageExceeded(document); !over.empty()) {
      const auto where = sheetsWhere([](const std::string& b) { return contains(b, "計画概要"); });
      add(where.empty() ? DrawingSetFinding::kWholeSet : where.front(), "coverage_over", over, "建蔽率", "建築基準法 第53条");
    }
    // Lane houses3 (家 B-8): a 居室 short of daylight by the factors given: the 開口の表 said so, the check nothing. Under 1/10 it
    // stops; from 1/10 to 1/7 the minister's measures may do (not looked at here).
    {
      const auto light = sheetsWhere([](const std::string& b) { return contains(b, "採光"); });
      for (const RoomOpeningInput& r : roomOpeningInputs(document).rooms) {
        const RoomDaylightCheck check = roomDaylightCheck(r);
        if (check.daylightState != "参考値を外れる") continue;
        const bool paired = !r.room.joinedWith.empty() && !r.pairedName.empty();
        const double floor = r.room.centreArea + (paired ? r.pairedFloor : 0.0), area = r.daylightArea + (paired ? r.pairedDaylight : 0.0);
        add(light.empty() ? DrawingSetFinding::kWholeSet : light.front(), "daylight_short",
            "室「" + r.room.name + "」の採光が足りません：" + check.daylightText + "。窓を大きくする・隣地から離す・上の階や軒の出を見直します。", r.room.name,
            "建築基準法 第28条第1項、施行令 第19条第3項・第20条", std::nullopt, 0.0, area < floor / 10.0 ? "error" : "warning");
      }
    }
    // A-2: a ventilation unit short of what its rooms need.
    const auto air = sheetsWhere([](const std::string& b) { return contains(b, "必要換気量の計算") || contains(b, "換気経路の表"); });
    if (!air.empty())
      for (const VentilationUnitNeed& u : ventilationUnits(document, ventilationFromPlacedFans(document))) {  // lane codereview2: as the sheet
        if (!u.cutOff.empty())  // lane review10: the way as drawn does not get to the exhaust
          add(air.front(), "ventilation_way_open",
              u.label() + "：" + u.cutOffWords() + "。戸のアンダーカット・ガラリ、又は通気口を平面図に置いて（機器ツール。AI は place_device）、"
                          "排気のある室までつなぎます。",
              u.name.empty() ? u.roomNames.front() : u.name, kVentilation);
        if (!u.comparable() || u.enough()) continue;
        char flow[160];
        if (u.airflow + 1e-9 < u.required) std::snprintf(flow, sizeof flow, "有効換気量 %.1f m³/h ＜ 必要 %.2f m³/h", u.airflow, u.required);
        else std::snprintf(flow, sizeof flow, "共に受け持つ設備と合わせて %.1f m³/h ＜ 必要 %.2f m³/h", u.groupAirflow, u.groupRequired);
        add(air.front(), "ventilation_short",
            u.label() + "の 24 時間換気が足りません：" + flow + "（受け持ち：" + u.served() +
                "）。機器の有効換気量を必要量以上の物にして、室のプロパティの「機械換気の量」に入れます。",
            u.name.empty() ? u.roomNames.front() : u.name, kVentilation);
      }
    // Lane refcompare2: how the 天井裏等 are kept from the rooms, not given or doubtful: one finding for the set.
    {
      std::string missing, doubtful;
      for (const AtticMeasure& m : atticMeasures(document)) {
        if (m.state == "入力済み") continue;
        std::string& to = m.state == "未入力" ? missing : doubtful;
        if (("、" + to + "、").find("、" + m.label() + "、") == std::string::npos) to += (to.empty() ? "" : "、") + m.label();
      }
      if (!missing.empty() || !doubtful.empty())
        add(air.empty() ? DrawingSetFinding::kWholeSet : air.front(), "attic_hcho_missing",
            "天井裏等のホルムアルデヒドの措置が決まっていません：" + (missing.empty() ? std::string() : missing + " は未入力") +
                (missing.empty() || doubtful.empty() ? "" : "、") +
                (doubtful.empty() ? std::string() : doubtful + " は第三種換気で「居室の空気圧を天井裏等以上」の入力（負圧になりやすい）") +
                "。室のプロパティの「天井裏等との空気圧」（AI は set_room_ventilation の air_pressure）で、本文・イ・ロのどれかを入れます。",
            "天井裏等", "平成15年国土交通省告示第274号 第一第三号");
    }
  }

  // ---- 6c'. lane wallpart1 (docs/406 その 33): bearing walls left out of the wall quantity (it cannot be told whether they count) ----
  if (document.settings().wallCalculation != "{}")
    if (const auto made = construction::checkWallQuantity(document)) {
      const nlohmann::json report = nlohmann::json::parse(*made, nullptr, false);
      const auto at = sheetsWhere([&](const std::string& b) { return contains(b, "壁量計算表"); });
      if (report.is_object())
        for (const auto& row : report.value("rows", nlohmann::json::array())) {
          if (!row.contains("walls_left_out")) continue;
          const std::string where = row.value("name", std::string()) + " " + row.value("direction", std::string()) + " 方向";
          add(at.empty() ? DrawingSetFinding::kWholeSet : at.front(), "walls_left_out",
              where + "の壁量に、数えていない耐力壁があります：" + construction::leftOutWords(row) + "。訳を直すか、数えられる耐力壁に替えます。その壁に付く柱の金物は要確認です。",
              where, "建築基準法施行令 第46条第4項");
        }
      if (report.is_object())  // lane outerface1: 面材 that do not touch their timbers
        for (const auto& row : report.value("panel_contact_notices", nlohmann::json::array())) {
          const std::string name = row.value("name", std::string());
          const auto plans = sheetsWhere([&](const std::string& b) { return contains(b, "耐力壁配置図") && contains(b, name); });
          add(plans.empty() ? DrawingSetFinding::kWholeSet : plans.front(), "panel_off_timber", row.value("text", std::string()),
              name + " " + row.value("direction", std::string()) + " 方向", row.value("basis", std::string()));
        }
      if (report.is_object())  // lane gable1: single braces that all lean one way
        for (const auto& row : report.value("brace_notices", nlohmann::json::array())) {
          const std::string name = row.value("name", std::string());
          const auto plans = sheetsWhere([&](const std::string& b) { return contains(b, "耐力壁配置図") && contains(b, name); });
          add(plans.empty() ? DrawingSetFinding::kWholeSet : plans.front(), "braces_one_way", row.value("text", std::string()),
              name + " " + row.value("direction", std::string()) + " 方向", row.value("basis", std::string()));
        }
    }

  // ---- 6d. lane review10: what the set's own tables say is outside a rule, told by the check too (例題H's 根入れ 50 mm read 「規定外」
  // on two sheets and the check had no error of it) ----
  {
    const auto sheetOf = [&](std::initializer_list<const char*> names) {
      for (const char* name : names)
        if (const auto at = sheetsWhere([&](const std::string& b) { return contains(b, name); }); !at.empty()) return at.front();
      return DrawingSetFinding::kWholeSet;
    };
    const std::size_t foundationSheet = sheetOf({"基礎・地盤説明書", "仕様表", "基礎伏図"});
    for (const FoundationRow& r : foundationGroundStudy(document).rows)
      if (r.result == "規定外")
        add(foundationSheet, "outside_rule",
            r.part + "の" + r.item + "が規定外です：" + r.value + "（" + r.rule + "）。基礎の計画・地盤の入力を直すか、構造計算で確かめて資料を付けます。",
            r.part + " " + r.item, std::string("平成12年建設省告示第1347号・令第38条（") + kFoundationNoticeSource + "）");
    const std::size_t columnSheet = sheetOf({"柱の小径", "仕様表"});
    for (const ColumnRow& r : columnRows(document)) {
      const double size = std::min(r.widthMm, r.depthMm);
      const bool thin = r.requiredMm && size + 1e-9 < *r.requiredMm, slender = r.slenderness > 150.0 + 1e-9;
      if (!thin && !slender) continue;
      char text[240];
      if (thin)
        std::snprintf(text, sizeof text, "%d階の%s %.0f×%.0f（%d 本、横架材間 %.0f mm）の小径が、必要な小径 %.1f mm に足りません", r.storey, r.role.c_str(),
                      r.widthMm, r.depthMm, r.count, r.distanceMm, *r.requiredMm);
      else
        std::snprintf(text, sizeof text, "%d階の%s %.0f×%.0f（%d 本、横架材間 %.0f mm）の有効細長比 %.1f が 150 を超えています", r.storey, r.role.c_str(),
                      r.widthMm, r.depthMm, r.count, r.distanceMm, r.slenderness);
      add(columnSheet, "outside_rule", std::string(text) + "。柱の断面を大きくするか、横架材間を短くします。", "柱の小径",
          thin ? "令第43条第1項・第2項" : "令第43条第6項");
    }
  }

  // ---- 7. the heights of one level, the same on every sheet (模擬審査 S-3) ----
  // A level mark is its name and its height on one line (▽ then 「平均地盤面 +63」: the name's words, then the height's
  // words, both of the level's pen, at the same height on the paper). The 地盤面 (平均地盤面 or 地盤面), the GL and each
  // floor (1FL, 2FL ...) are compared over the sheets; a level written at two heights is told on the sheets of the fewer.
  // The 基礎天端 and the 軒高 are not (a 矩計図's 軒高 is of its one wall).
  {
    static const std::regex value(R"(^(±0|[+-]?[0-9][0-9,]*|−[0-9][0-9,]*)$)");
    static const std::regex floorName(R"(^([0-9]+|R)FL$)");
    const auto keyOf = [](const std::string& name) -> std::string {
      if (contains(name, "地盤面")) return "地盤面";
      if (isGroundLevelName(name)) return "GL";
      if (std::regex_match(name, floorName)) return name;
      // Lane bugfix2 (コードレビュー 15): 「1階」「1F」 are the 1FL (lane bugfix4: floorLevelStorey, the one reading of every
      // caller); a basement's 「地下1階」 is the B1FL
      if (const int storey = floorLevelStorey(name)) return (storey < 0 ? "B" : "") + std::to_string(std::abs(storey)) + "FL";
      return std::string();
    };
    // The model's levels whose names say no storey nor the ground (a floor named 「床」): their heights are not compared;
    // said once, not passed over (コードレビュー 15).
    {
      std::vector<std::string> unread;
      for (const FloorLevel& l : document.settings().levels) {
        const std::string& name = l.name;
        if (floorLevelStorey(name) != 0 || isGroundLevelName(name) || contains(name, "地盤面") || std::regex_search(name, std::regex("RFL$"))) continue;
        static const char* const datums[] = {"基礎", "土台", "軒", "最高", "天井", "棟", "桁", "胴差", "小屋", "屋根", "GL"};
        if (std::any_of(std::begin(datums), std::end(datums), [&](const char* d) { return contains(name, d); })) continue;
        if (std::find(unread.begin(), unread.end(), name) == unread.end()) unread.push_back(name);
      }
      if (!unread.empty()) {
        std::string list;
        for (const auto& u : unread) list += (list.empty() ? "" : "・") + u;
        add(DrawingSetFinding::kWholeSet, "height_unchecked",
            "レベル「" + list + "」は名前から階が読めないので、図面どうしの高さを比べていません（階の床は「1FL」「1階」などの名前にします）。",
            list, std::string(kTable1Section) + "・立面図", std::nullopt, 0.0, "warning");
      }
    }
    const auto heightOf = [](std::string v) -> double {
      if (v == "±0") return 0.0;
      double sign = 1.0;
      if (startsWith(v, "−")) sign = -1.0, v.erase(0, std::string("−").size());
      else if (!v.empty() && (v[0] == '-' || v[0] == '+')) sign = v[0] == '-' ? -1.0 : 1.0, v.erase(0, 1);
      v.erase(std::remove(v.begin(), v.end(), ','), v.end());
      return sign * std::stod(v);
    };
    // key -> height (rounded mm) -> the sheets that write it
    std::map<std::string, std::map<long, std::vector<std::size_t>>> heights;
    // Lane plainframe1: the structure's sheets write their heights from the 設計GL and say so; compared from the set's ±0.
    const double framingAbove = draw::detail::framingDatumZ(document) - draw::detail::levelDatumZ(document);
    std::vector<bool> fromDesignGL(n, false);
    for (std::size_t i = 0; i < n; ++i) {
      for (const std::string& note : notesWhole(set.sheets[i])) fromDesignGL[i] = fromDesignGL[i] || contains(note, "高さは設計GL（±0）から");
      std::vector<const Item*> levelWords;
      for (const Item* t : wordsOf(set.sheets[i]))
        if (t->pen == Pen::Level) levelWords.push_back(t);
      std::set<std::pair<std::string, long>> seen;
      for (const Item* v : levelWords) {
        if (!std::regex_match(v->text, value)) continue;
        const gp_Pnt2d& at = v->points.front();
        const Item* name = nullptr;
        for (const Item* w : levelWords) {
          if (w == v || std::regex_match(w->text, value)) continue;
          const gp_Pnt2d& p = w->points.front();
          if (std::abs(p.Y() - at.Y()) > 0.3 || p.X() >= at.X()) continue;
          if (!name || p.X() > name->points.front().X()) name = w;
        }
        if (!name) continue;
        const long h = std::lround(heightOf(v->text) + (fromDesignGL[i] ? framingAbove : 0.0));
        for (std::size_t from = 0; from <= name->text.size();) {  // 「GL・基礎天端」: levels at one height share a line
          const std::size_t end = std::min(name->text.find("・", from), name->text.size());
          const std::string key = keyOf(name->text.substr(from, end - from));
          if (!key.empty() && seen.insert({key, h}).second) heights[key][h].push_back(i);
          from = end + std::string("・").size();
        }
      }
    }
    const auto signedMm = [](long h) { return h == 0 ? std::string("±0") : (h > 0 ? "+" : "−") + std::to_string(std::labs(h)); };
    for (const auto& [key, byHeight] : heights) {
      if (byHeight.size() < 2) continue;
      // The height most sheets write; the others are told, each with the sheets of the others' heights.
      long most = byHeight.begin()->first;
      for (const auto& [h, sheets] : byHeight)
        if (sheets.size() > byHeight.at(most).size()) most = h;
      // Lane bugfix2 (コードレビュー 25): as many sheets for two heights (a section and a 矩計図): neither is taken as right;
      // every side is told, against the other.
      const std::size_t mostCount = byHeight.at(most).size();
      const bool tie = std::count_if(byHeight.begin(), byHeight.end(), [&](const auto& e) { return e.second.size() == mostCount; }) > 1;
      // Lane persona1a (F-22): a sheet that writes the level at two heights itself has two levels of that name (the
      // model's 1FL and a frame's 「木造架構 1 1FL」): said so, not against itself; the others name the other sheets only.
      std::map<std::size_t, std::vector<long>> onSheet;
      for (const auto& [h, sheets] : byHeight)
        for (std::size_t sheet : sheets) onSheet[sheet].push_back(h);
      for (const auto& [h, sheets] : byHeight) {
        if (h == most && !tie) continue;
        // the height told against: the most written, or (a tie) the first other of as many sheets
        long against = most;
        if (h == most)
          for (const auto& [o, s] : byHeight)
            if (o != h && s.size() == mostCount) {
              against = o;
              break;
            }
        for (std::size_t sheet : sheets) {
          if (onSheet.at(sheet).size() > 1) {
            std::string both;
            for (long v : onSheet.at(sheet)) both += (both.empty() ? "" : "・") + signedMm(v);
            add(sheet, "height_mismatch",
                set.names[sheet] + "に「" + key + "」の高さが " + std::to_string(onSheet.at(sheet).size()) + " つ（" + both +
                    "）書かれています。同じ名前「" + key + "」のレベルがモデルに 2 つ以上あります（架構の 1FL など）。レベル編集で 1 つにします。",
                key + " " + signedMm(h), std::string(kTable1Section) + "・立面図。建築基準法施行令 第2条第2項（地盤面）");
            continue;
          }
          std::string where;
          std::size_t listed = 0;
          for (std::size_t other : byHeight.at(against))
            if (other != sheet && ++listed <= 3) where += (where.empty() ? "" : "・") + set.numbers[other] + " " + set.names[other];
          if (listed > 3) where += " ほか";
          add(sheet, "height_mismatch",
              set.names[sheet] + "の「" + key + "」の高さ " + signedMm(h) + " が、" + where + "の " + signedMm(against) +
                  " と違います" + (fromDesignGL[sheet] && std::abs(framingAbove) >= 0.5 ? "（設計GL からの値を、ほかの図の ±0 に直して比べた）" : "") +
                  "。高さの基準（±0）と値を図面どうしでそろえます。",
              key + " " + signedMm(h), std::string(kTable1Section) + "・立面図。建築基準法施行令 第2条第2項（地盤面）");
        }
      }
    }
  }

  // ---- 8. the 見付面積算定図's parts against the wall calculation's input (lane draw6, 区切りの点検 C-1) ----
  // The sheet gives the input (the value the 壁量計算表 uses); its parts drawn summing to another value is a 食い違い between
  // the sheet's drawing and its value (and the 壁量計算表): told on that sheet, to put right in the input or the shape. A
  // warning: which is right (the person's own 算定 or the model's shape) is the person's to say.
  // Lane auditfix1 (審査 A-1): where the parts' sum turns an enough wall quantity short, an error of its own.
  const auto shortfalls = set.windAreas.empty() ? std::vector<WindAreaShortfall>{} : windAreaShortfalls(document);
  for (const auto& w : set.windAreas) {
    const auto m2 = [](double v) {
      char b[32];
      std::snprintf(b, sizeof b, "%.2f", v);
      return std::string(b);
    };
    // Lane houses2: the same where they read the same on the sheets (「19.00 と 19.00 が違う」 was told where a sum lay on the half
    // of the last digit), or are the same rounded (a sum on that half, given rounded up).
    if (!w.usedM2 || m2(*w.usedM2) == m2(w.partsM2) || std::llround(*w.usedM2 * 100) == std::llround(w.partsM2 * 100) ||
        m2(*w.usedM2) == m2(std::ceil(w.partsM2 * 100 - 1e-6) / 100))  // lane handcheck2: rounded up, as it is taken
      continue;
    std::size_t sheet = DrawingSetFinding::kWholeSet;
    for (std::size_t i = 0; i < n && sheet == DrawingSetFinding::kWholeSet; ++i)
      if (base[i] == w.sheet || startsWith(set.names[i], w.sheet)) sheet = i;
    const auto shortfall = std::find_if(shortfalls.begin(), shortfalls.end(),
                                        [&](const WindAreaShortfall& s) { return s.storey == w.storey && s.direction == w.direction; });
    if (shortfall != shortfalls.end() && !shortfall->toConfirm) {  // (toConfirm, lane wallpart1: a warning below)
      add(sheet, "wind_area_short",
          "見付面積を図の区画の和にすると壁量が足りない：" + shortfall->text + "。木造の壁量の窓で見付面積を直し、耐力壁を足します。",
          w.storey + " " + w.direction + " 方向", "建築基準法施行令 第46条第4項。昭和56年建設省告示第1100号 第三第1項第二号（見付面積）");
      continue;
    }
    add(sheet, "wind_area_differs",
        "見付面積の入力と図の区画が違う：" + w.storey + "の " + w.direction + " 方向の見付面積は、壁量計算の入力 " + m2(*w.usedM2) +
            " m²、図の区画の和 " + m2(w.partsM2) + " m²。算定図と壁量計算表が同じ値になるよう、木造の壁量の窓で入力を直すか、"
            "モデルの形を確かめます。" +
            (shortfall != shortfalls.end() ? shortfall->text + "。" : std::string()),
        w.storey + " " + w.direction + " 方向", "昭和56年建設省告示第1100号 第三第1項第二号（見付面積）。見付面積算定図は壁量計算の見付面積の根拠の図");
  }
  // ---- 8'. lane oneanswer1: enough by the values given, not by the model's (床面積・h・重さ・下屋, or a 見付面積 with no 算定図 in the
  // set): the one judgement of checkWallQuantity, told on the 壁量計算表 and the 四分割.
  if (document.settings().wallCalculation != "{}")
    if (const auto made = construction::checkWallQuantity(document)) {
      const nlohmann::json report = nlohmann::json::parse(*made, nullptr, false);
      for (const auto& [list, table, what] : {std::tuple{"rows", "壁量計算表", "壁量"}, std::tuple{"quarter_balance", "四分割", "四分割"}}) {
        std::size_t sheet = DrawingSetFinding::kWholeSet;
        for (std::size_t i = 0; i < n && sheet == DrawingSetFinding::kWholeSet; ++i)
          if (startsWith(base[i], table)) sheet = i;
        for (const auto& row : report.is_object() ? report.value(list, nlohmann::json::array()) : nlohmann::json::array()) {
          if (!construction::wallRowModelShort(row)) continue;
          const std::string name = row.value("name", std::string()), direction = row.value("direction", std::string()), where = name + " " + direction + " 方向";
          // (by the 見付面積 alone: told above, on its own drawing)
          if (std::string(list) == "rows" &&
              std::any_of(out.begin(), out.end(), [&](const DrawingSetFinding& f) { return f.kind == "wind_area_short" && f.other == where; }))
            continue;
          std::string why;
          for (const auto& r : row.value("reasons", nlohmann::json::array())) why += (why.empty() ? "" : "。") + r.get<std::string>();
          add(sheet, "wall_model_short",
              where + "の" + what + "：" + why + "。木造の壁量の窓で入力を今のモデルに合わせ、足りなければ耐力壁を足します。", where,
              "建築基準法施行令 第46条第4項、昭和56年建設省告示第1100号 第三・第四");
        }
      }
    }
  // ---- 9. the pipes' materials: the 仕様表 (構造の仕様) against the 使用材料表 (lane tablefix 8) ----
  for (const PipeMaterialMatch& m : pipeMaterialMatches(document)) {
    if (m.state != "食い違い") continue;
    std::size_t sheet = DrawingSetFinding::kWholeSet;
    for (std::size_t i = 0; i < n && sheet == DrawingSetFinding::kWholeSet; ++i)
      if (startsWith(set.names[i], kPipeMaterialTitle)) sheet = i;
    add(sheet, "pipe_material_differs", m.text + "。正しい方にそろえます（構造の仕様の給排水管、又は配管設備の使用材料表の行）。", m.what,
        "建築基準法施行規則 第1条の3 第4項 表一（十）「配管設備の使用材料表」と、仕様表の 令第129条の2の4 の行。同じ管の材料が2枚で違うと、どちらで審査するか決まらない");
  }
  return out;
}

}  // namespace sbr::doc
