// Lane mep1 (docs/lanes/mep1.md): the building services on paper (Mep.h): the points' symbols, the fixtures' marks on
// the services plans, the 配管設備の系統図 and the 電気設備の構造詳細図 (connections only, no routes), and the tables.
//
// The symbols: the manual's 作成例 legend (確認申請・審査マニュアル 本編 p.58 凡例: 受電点 ⚡, 分電盤 the box half black,
// 給湯器 the box crossed, 混合水栓・水栓 the bow tie, 排水 ○, 追焚き □, 引込み管の M) where it has one; the others in the
// usual forms (JIS C 0303 / SHASE-S 001 not read: their shapes are not claimed to be theirs). Each one drawn is named
// in the legend.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <tuple>

#include "sbr/doc/AirPlan.h"  // lane refcompare5
#include "sbr/doc/Document.h"
#include "sbr/doc/DrawingStyle.h"
#include "sbr/doc/Fixtures.h"
#include "sbr/doc/Lighting.h"
#include "WorkMarks.h"
#include "sbr/doc/Lighting.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PipeSleeves.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SepticTank.h"
#include "sbr/doc/SiteDrainage.h"  // lane auditfix2

namespace sbr::draw {

namespace {
struct Pen2 {
  std::vector<Item>& out;
  gp_Pnt2d at;
  double unit;
  gp_Pnt2d P(double x, double y) const { return gp_Pnt2d(at.X() + x * unit, at.Y() + y * unit); }
  void seg(double x0, double y0, double x1, double y1) {
    Item i;
    i.kind = Item::Kind::Line;
    i.pen = Pen::Visible;
    i.points = {P(x0, y0), P(x1, y1)};
    out.push_back(i);
  }
  void poly(std::vector<std::pair<double, double>> pts, bool closed) {
    Item i;
    i.kind = Item::Kind::Polyline;
    i.pen = Pen::Visible;
    i.closed = closed;
    for (const auto& [x, y] : pts) i.points.push_back(P(x, y));
    out.push_back(i);
  }
  void fill(std::vector<std::pair<double, double>> pts) {
    Item i;
    i.kind = Item::Kind::Fill;
    i.pen = Pen::Visible;
    for (const auto& [x, y] : pts) i.points.push_back(P(x, y));
    out.push_back(i);
  }
  void box(double w, double h) { poly({{-w, -h}, {w, -h}, {w, h}, {-w, h}}, true); }
  void ring(double cx, double cy, double r) {
    Item i;
    i.kind = Item::Kind::Arc;
    i.pen = Pen::Visible;
    i.centre = P(cx, cy);
    i.radius = r * unit;
    i.start = 0;
    i.sweep = 2 * M_PI;
    out.push_back(i);
  }
  void word(const std::string& w, double height) {
    Item i;
    i.kind = Item::Kind::Text;
    i.pen = Pen::Text;
    i.points = {at};
    i.text = w;
    i.height = height;
    i.hAlign = 1;
    i.vAlign = 1;
    out.push_back(i);
  }
  void bowTie(double w, double h, bool filled) {
    const std::vector<std::pair<double, double>> left = {{-w, -h}, {0, 0}, {-w, h}}, right = {{w, -h}, {0, 0}, {w, h}};
    if (filled) {
      fill(left);
      fill(right);
    }
    poly(left, true);
    poly(right, true);
  }
};
}  // namespace

const std::vector<std::pair<std::string, std::string>>& mepMarkKinds() {
  static const std::vector<std::pair<std::string, std::string>> kinds = {
      {"mep_mark:mixed_tap", "混合水栓（給湯・給水）"},
      {"mep_mark:tap", "水栓（給水）"},
      {"mep_mark:drain", "排水（器具の排水口・器具トラップ）"},
      {"mep_mark:reheat", "追焚き"},
      {"mep_mark:sewage_basin", "汚水ます"},
      {"mep_mark:rain_basin", "雨水ます"},
      {"mep_mark:public_basin", "公共ます"},
      {"mep_mark:manhole", "マンホール"},
      {"mep_mark:downspout", "竪樋の位置"},
      {"mep_mark:septic_tank", "浄化槽（法第31条第2項）"}};
  return kinds;
}

// The box (paper mm, half sizes) the symbols with words in them keep clear of the plan's lines (docs/333's blanks), so a
// wall line does not run through 「Wh」 (例題H: the meter on the outer wall); 0: none.
std::pair<double, double> mepSymbolClear(const std::string& kind) {
  if (kind == "power_meter") return {2.0, 1.4};
  if (kind == "water_meter" || kind == "gas_cock") return {1.4, 1.4};
  if (kind == "gas_meter") return {2.2, 1.4};
  if (kind == "drain_stack" || kind == "cleanout") return {2.0, 2.0};
  if (kind == "vent_pipe" || kind == "trap") return {1.6, 1.6};
  return {0.0, 0.0};
}

std::vector<Item> mepSymbol(const std::string& kind, const gp_Pnt2d& at, double unit) {
  std::vector<Item> out;
  Pen2 p{out, at, unit};
  if (kind == "service_point") {  // the manual's 受電点: a bolt
    p.poly({{-0.9, 1.6}, {0.5, 0.15}, {-0.5, -0.15}, {0.9, -1.6}}, false);
    p.seg(0.9, -1.6, 0.85, -0.85);
    p.seg(0.9, -1.6, 0.25, -1.35);
  } else if (kind == "power_meter") {
    p.box(2.0, 1.4);
    p.word("Wh", 2.0);
  } else if (kind == "distribution_board") {  // the manual's 分電盤: a box, its lower right half black
    p.box(1.8, 0.9);
    p.fill({{-1.8, -0.9}, {1.8, -0.9}, {1.8, 0.9}});
  } else if (kind == "water_meter") {  // the manual's 引込み管の M in its box
    p.box(1.4, 1.4);
    p.word("M", 2.0);
  } else if (kind == "stop_valve") {  // a valve: the bow tie with its handle
    p.bowTie(1.0, 0.7, false);
    p.seg(0, 0, 0, 1.2);
    p.seg(-0.5, 1.2, 0.5, 1.2);
  } else if (kind == "outdoor_tap") {
    p.bowTie(0.9, 0.6, false);
    p.ring(0, 0, 1.4);
  } else if (kind == "drain_stack") {
    p.ring(0, 0, 2.0);
    p.word("PS", 2.0);
  } else if (kind == "vent_pipe") {
    p.ring(0, 0, 1.6);
    p.word("V", 2.0);
  } else if (kind == "trap") {
    p.ring(0, 0, 1.6);
    p.word("T", 2.0);
  } else if (kind == "cleanout") {
    p.ring(0, 0, 2.0);
    p.word("CO", 1.9);
  } else if (kind == "gas_meter") {
    p.box(2.2, 1.4);
    p.word("GM", 2.0);
  } else if (kind == "gas_cock") {  // the manual's ガス管 G in its box, small
    p.box(1.4, 1.4);
    p.word("G", 2.0);
  } else if (kind == "mep_mark:mixed_tap") {  // the manual's 混合水栓: the bow tie, black, on a ring
    p.ring(0, 0, 1.0);
    p.bowTie(0.7, 0.55, true);
  } else if (kind == "mep_mark:tap") {  // 水栓: the bow tie, white
    p.ring(0, 0, 1.0);
    p.bowTie(0.7, 0.55, false);
  } else if (kind == "mep_mark:drain") {  // 排水 ○
    p.ring(0, 0, 0.8);
  } else if (kind == "mep_mark:reheat") {  // 追焚き □
    p.box(0.6, 0.6);
  } else if (kind == "mep_mark:sewage_basin") {  // lane marks1 (公共建築の設備の標準図の凡例): a box 3.2 wide, a ring in it
    p.box(1.6, 1.6);
    p.ring(0, 0, 1.6);
  } else if (kind == "mep_mark:rain_basin") {
    p.box(1.6, 1.6);
    p.seg(-1.6, -1.6, 1.6, 1.6);
    p.seg(-1.6, 1.6, 1.6, -1.6);
  } else if (kind == "mep_mark:public_basin") {
    p.box(1.6, 1.6);
    p.word("公", 2.5);
  } else if (kind == "mep_mark:manhole") {
    p.ring(0, 0, 1.6);
    p.word("M", 2.0);
  } else if (kind == "mep_mark:downspout") {
    p.ring(0, 0, 0.8);
    p.seg(-0.8, 0, 0.8, 0);
    p.seg(0, -0.8, 0, 0.8);
  } else if (kind == "mep_mark:septic_tank") {
    p.box(4.4, 1.7);
    p.word("浄化槽", 2.5);
  }
  return out;
}

Item pipeStyle(const std::string& system) {
  Item i;
  i.kind = Item::Kind::Line;
  i.pen = Pen::Visible;
  if (system == "service") i.dash = 8, i.width = 0.5, i.rgb = 0x0050B0;
  else if (system == "water") i.dash = 4, i.width = 0.25, i.rgb = 0x0050B0;
  else if (system == "hot_water") i.dash = 5, i.width = 0.25, i.rgb = 0xC00000;
  else if (system == "drain") i.width = 0.35;
  else if (system == "vent") i.dash = 6, i.width = 0.25, i.rgb = 0x008000;
  else if (system == "gas") i.dash = 7, i.width = 0.25, i.rgb = 0xA06000;
  else if (system == "power") i.dash = 2, i.rgb = 0x9000A0;
  else if (system == "reheat") i.dash = 2, i.width = 0.35, i.rgb = 0xC00000;  // lane detailrest3
  return i;
}

std::vector<Item> pipeLine(const Item& style, const gp_Pnt2d& a, const gp_Pnt2d& b, double unit, bool lettered) {
  std::vector<Item> out;
  const double length = a.Distance(b) / unit;  // paper mm
  if (!(length > 1e-6)) return out;
  const gp_Vec2d u = gp_Vec2d(a, b) / length, n(-u.Y(), u.X());  // one paper mm along it and across it
  const auto put = [&](double from, double to) {
    if (to - from < 1e-6) return;
    Item i = style;
    i.points = {a.Translated(u * from), a.Translated(u * to)};
    out.push_back(std::move(i));
  };
  const char* letter = style.dash == 6 ? "V" : style.dash == 7 ? "G" : style.dash == 8 ? "M" : nullptr;
  double from = 0;
  if (letter && lettered && length >= 7.0)
    for (int k = 0, many = std::max(1, static_cast<int>(std::lround(length / 45.0))); k < many; ++k) {
      const double c = (k + 0.4) * length / many;  // (off the middle, where a riser or a 「当」 ring often is)
      put(from, c - 1.6);
      Item w;
      w.kind = Item::Kind::Text;
      w.pen = Pen::Text;
      w.points = {a.Translated(u * c)};
      w.text = letter;
      w.height = 2.5;
      w.hAlign = w.vAlign = 1;
      w.rgb = style.rgb;
      out.push_back(std::move(w));
      from = c + 1.6;
    }
  put(from, length);
  if (style.dash == 5 && length >= 2.0)
    for (int k = 0, many = std::max(1, static_cast<int>(std::lround(length / 12.0))); k < many; ++k) {
      const gp_Pnt2d c = a.Translated(u * ((k + 0.5) * length / many));
      Item t = style;
      t.dash = 0;
      t.legend.clear();
      t.points = {c.Translated(n * -0.8), c.Translated(n * 0.8)};
      out.push_back(std::move(t));
    }
  return out;
}

}  // namespace sbr::draw

namespace sbr::doc {

const char* const kPlumbingSystemTitle = "配管設備の系統図";
const char* const kElectricalDetailTitle = "電気設備の構造詳細図（受電設備の配線）";
const char* const kPipeMaterialTitle = "配管設備の使用材料表";
const char* const kPlumbingSpecTitle = "配管設備の仕様書";
const char* const kFixtureTableTitle = "衛生器具表";

namespace {
const char* const kPlanSuffix = " 給排水衛生・電気設備図";
const char* const kBasis = "建築基準法施行規則 第1条の3 第4項 表一（e-Gov、2026-11-24 施行の版、2026-12-17 確認）";
}  // namespace

std::string mepPlanTitle(const std::string& storey) { return storey.empty() ? std::string(kPlanSuffix + 1) : storey + kPlanSuffix; }

bool isMepSheet(const std::string& name) {
  const std::string suffix = kPlanSuffix + 1;
  if (name.size() >= suffix.size() && name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0) return true;
  for (const char* t : {kPlumbingSystemTitle, kElectricalDetailTitle, kPipeMaterialTitle, kPlumbingSpecTitle, kDrainCalcTitle,
                        kSepticSpecTitle})  // lane septic
    if (name.rfind(t, 0) == 0) return true;  // a table's pages are "…（2/3）"
  return false;
}

std::string mepSheetPurpose(const std::string& name) { return isMepSheet(name) ? "submission" : std::string(); }

draw::Table pipeMaterialTable(const Document& document) {
  draw::Table t;
  t.title = kPipeMaterialTitle;
  t.headers = {"系統", "部位", "材料の種別", "管径", "措置（保温・防露・防食など）", "資料"};
  const PlumbingData d = plumbingOf(document);
  for (const auto& [key, label] : pipeSystems())
    for (const PipeMaterial& r : d.materials)
      if (r.system == key)
        t.rows.push_back({label, r.place.empty() ? "―" : r.place, r.material, r.diameter.empty() ? "―" : r.diameter,
                          r.measure.empty() ? "―" : r.measure, r.source.empty() ? "―" : r.source});
  if (t.rows.empty())
    for (const char* key : {"water", "hot_water", "drain", "vent"}) t.rows.push_back({pipeSystemLabel(key), "―", "未入力", "―", "―", "―"});
  // Lane auditfix2 (審査の目 B-15): the outdoor drains' pipe as the 配置図 writes it (the site's drainage), when no 排水管 row says it.
  // Lane drawreview7 (例題E・F・G・K・N): the 雨水管 is another pipe: a 排水管 row (the 汚水's) does not say it, unless it names 雨水.
  {
    const auto drainRow = [&](bool rain) {
      return std::any_of(d.materials.begin(), d.materials.end(), [&](const PipeMaterial& m) {
        return m.system == "drain" && (!rain || (m.place + m.material + m.measure).find("雨水") != std::string::npos);
      });
    };
    std::vector<std::string> outdoors;
    const SiteDrainage site = siteDrainageOf(document);
    for (const DrainageRoute& r : site.routes) {
      const std::string w = drainageRouteName(r.kind) + "\n" + r.pipe;
      if (!r.pipe.empty() && !drainRow(r.kind == "rain") && std::find(outdoors.begin(), outdoors.end(), w) == outdoors.end()) outdoors.push_back(w);
    }
    for (const std::string& w : outdoors)
      t.rows.push_back({w.substr(0, w.find('\n')), "屋外（配置図）", w.substr(w.find('\n') + 1), "―", "―", site.source.empty() ? "―" : site.source});
  }
  t.notes.push_back(std::string("配管設備に用いる材料の種別（") + kBasis + "（十）「配管設備の使用材料表」）。人が入れた値のまま。");
  t.notes.push_back("材料・管径の適否は照らしていません（令第129条の2の4・告示の構造方法は設計者が確かめる）。");
  return t;
}

draw::Table plumbingSpecTable(const Document& document) {
  draw::Table t;
  t.title = kPlumbingSpecTitle;
  t.headers = {"明示すべき事項（表一（十））", "内容", "状態"};
  const PlumbingData d = plumbingOf(document);
  for (const PlumbingSpecItem& i : plumbingSpecItems()) {
    const auto it = d.spec.find(i.key);
    t.rows.push_back({i.words, it == d.spec.end() ? "未入力" : it->second, it == d.spec.end() ? "未入力" : "入力済み"});
  }
  t.notes.push_back(std::string(kBasis) + "（十）「配管設備の仕様書」の 9 項目。該当しない項目は「該当なし（理由）」と書く。");
  t.notes.push_back("内容は人が入れた値のまま（既定値は入れない）。審査の合否ではありません。");
  return t;
}

namespace {
// A tree list: each node a row, its children under it and to the right; the lines from a node down its left and over
// to each child. Coordinates in mm on paper times `scale`. Returns the rows' bottom (paper mm, negative).
// Lane marks1: `system`: what its lines carry (runSystems; empty: plain lines), drawn and named as on the plans; `signs`: the
// nodes that have a sign of the site's drainage.
double drawTree(draw::View& view, const std::vector<SystemNode>& nodes, double x0, double y0, double scale,
                const std::string& heading, const std::string& system = {}, const std::map<std::string, std::string>& signs = {}) {
  const double row = 7.0, indent = 9.0, h = 2.5;
  const auto P = [&](double x, double y) { return gp_Pnt2d(x * scale, y * scale); };
  const auto text = [&](double x, double y, const std::string& w, double height, int hAlign = 0) {
    draw::Item i;
    i.kind = draw::Item::Kind::Text;
    i.pen = draw::Pen::Text;
    i.points = {P(x, y)};
    i.text = w;
    i.height = height;
    i.hAlign = hAlign;
    i.vAlign = 1;
    view.items.push_back(i);
  };
  const auto line = [&](double xa, double ya, double xb, double yb, bool hot) {
    const std::string carried = hot ? "hot_water" : system;
    draw::Item style = draw::pipeStyle(carried);
    if (!carried.empty()) style.legend = runSystemLabel(carried);
    // (the letters on the branches, not on the stem they meet)
    for (draw::Item& i : draw::pipeLine(style, P(xa, ya), P(xb, yb), scale, xa != xb)) view.items.push_back(std::move(i));
  };
  text(x0, y0, heading, 3.5);
  double y = y0 - row * 1.3;
  std::map<std::string, std::pair<double, double>> placed;  // id -> (x, y) of its mark
  std::set<std::string> ids;
  for (const SystemNode& n : nodes) ids.insert(n.id);
  // Depth-first from the roots (a node whose parent is not in the list is a root).
  std::function<void(const std::string&, int)> visit = [&](const std::string& id, int depth) {
    for (const SystemNode& n : nodes) {
      if (n.id != id) continue;
      const double x = x0 + depth * indent;
      if (!n.parent.empty() && placed.count(n.parent)) {
        const auto [px, py] = placed.at(n.parent);
        line(px, py - (signs.count(n.parent) ? 1.6 : 1.2), px, y, n.hot);
        line(px, y, x - 1.6, y, n.hot);
      }
      // The mark: the point's symbol, else a small box.
      std::string symbol = n.kind == "meter" ? "water_meter" : n.kind == "stop_valve" ? "stop_valve"
                         : n.kind == "stack" ? "drain_stack" : n.kind == "vent_pipe" ? "vent_pipe"
                         : n.kind == "trap" ? "trap" : n.kind == "cleanout" ? "cleanout" : "";
      if (n.kind == "service") symbol = "service_point";
      if (n.kind == "board") symbol = "distribution_board";
      if (n.kind == "meter" && n.id != "grid" && n.label.find("電力量計") != std::string::npos) symbol = "power_meter";
      if (n.kind == "heater") symbol = "";
      if (n.kind == "fixture" && n.label.find("排水") != std::string::npos) symbol = "mep_mark:drain";
      if (n.kind == "fixture" && n.label.find("給湯") != std::string::npos) symbol = "mep_mark:mixed_tap";
      else if (n.kind == "fixture" && n.label.find("給水") != std::string::npos) symbol = "mep_mark:tap";
      if (n.kind == "tap") symbol = "outdoor_tap";
      if (const auto sign = signs.find(n.id); sign != signs.end()) symbol = sign->second;
      auto items = draw::mepSymbol(symbol, P(x, y), scale);
      if (items.empty()) {
        draw::Item b;
        b.kind = draw::Item::Kind::Polyline;
        b.pen = draw::Pen::Visible;
        b.closed = true;
        b.points = {P(x - 1.2, y - 1.0), P(x + 1.2, y - 1.0), P(x + 1.2, y + 1.0), P(x - 1.2, y + 1.0)};
        if (n.kind == "heater") view.items.push_back(b), b.kind = draw::Item::Kind::Line, b.points = {P(x - 1.2, y - 1.0), P(x + 1.2, y + 1.0)};
        items.push_back(b);
      }
      for (auto& i : items) view.items.push_back(std::move(i));
      text(x + 2.4, y, n.note.empty() ? n.label : n.label + "　［" + n.note + "］", h);
      placed[n.id] = {x, y};
      y -= row;
      for (const SystemNode& c : nodes)
        if (c.parent == n.id) visit(c.id, depth + 1);
      return;
    }
  };
  for (const SystemNode& n : nodes)
    if (n.parent.empty() || !ids.count(n.parent)) visit(n.id, 0);
  return y;
}

void frame(draw::View& view, double scale, double width, double bottom) {
  view.minU = -5 * scale;
  view.maxU = width * scale;
  view.minV = (bottom - 5) * scale;
  view.maxV = 10 * scale;
}
}  // namespace

draw::View plumbingSystemView(const Document& document, double scale) {
  draw::View view;
  view.spec.title = kPlumbingSystemTitle;
  view.notToScale = true;  // lane sheets3 (N-8): a 系統図
  const PlumbingSystem s = plumbingSystem(document);
  double bottom = 0;
  bottom = std::min(bottom, drawTree(view, s.supply, 0, 0, scale, "給水・給湯（水道 → メーター → 止水弁 → 器具）", "water"));
  std::map<std::string, std::string> signs = {{"rain_basin", "mep_mark:rain_basin"}, {"downspout", "mep_mark:downspout"}};  // lane marks1
  for (const DrainBasin& b : drainBasins(document)) signs["basin:" + std::to_string(b.number)] = "mep_mark:" + b.kind;
  const double drainBottom = drawTree(view, s.drain, 140, 0, scale, "排水（器具 → ます → 末端の連結先。下から上へ流れる）", "drain", signs);
  bottom = std::min(bottom, drainBottom);
  if (!s.rain.empty())  // lane auditfix1
    bottom = std::min(bottom, drawTree(view, s.rain, 140, drainBottom - 10, scale, "雨水（竪樋 → 雨水ます → 放流先。下から上へ流れる）", {}, signs));
  // The gas, when there is any.
  std::vector<SystemNode> gas;
  const std::vector<ObjectId> burning = gasHeaters(document);  // base504
  bool heated = false;
  for (const Modeler::DeviceInfo& d : Modeler::devicesIn(document))
    if (d.kind == "water_heater" && std::find(burning.begin(), burning.end(), d.id) != burning.end()) {
      heated = true;
      gas.push_back({d.id, "", "heater", "給湯器（ガス）", "", false});
    } else if (d.kind == "gas_meter" || d.kind == "gas_cock") {
      std::string label;
      for (const auto& [key, words] : Modeler::deviceKinds())
        if (key == d.kind) label = words;
      gas.push_back({d.id, "", d.kind, d.note.empty() ? label : label + "（" + d.note + "）", "", false});
    }
  if (std::any_of(gas.begin(), gas.end(), [](const SystemNode& n) { return n.kind != "heater"; })) {
    std::string meter;
    for (const SystemNode& n : gas)
      if (n.kind == "gas_meter" && meter.empty()) meter = n.id;
    for (SystemNode& n : gas)
      if (n.kind == "gas_cock" || n.kind == "heater") n.parent = meter;
    bottom = std::min(drawTree(view, gas, 0, bottom - 10, scale, heated ? "ガス（ガスメーター → ガス栓・給湯器）" : "ガス（ガスメーター → ガス栓）", "gas"), bottom);
  }
  frame(view, scale, 280, bottom);
  view.calculationNotes.push_back(std::string("配管設備の系統図（") + kBasis +
                                  "（十））：配管設備の種類・末端の連結先・給水管の止水弁・排水トラップ・通気管の位置を、"
                                  "器具と点の接続の関係から描いた。経路・管径・勾配は、この図には描いていない。");
  view.calculationNotes.push_back(std::string("器具の排水の行き先は、人が選ばなければ最寄りの汚水ます") +
                                  (buildingStoreys(document).size() == 1 ? "。" : "（2 階以上は最寄りの排水立て管）。"));
  for (const std::string& n : s.notes) view.calculationNotes.push_back("未入力：" + n);
  return view;
}

draw::View electricalDetailView(const Document& document, double scale) {
  draw::View view;
  view.spec.title = kElectricalDetailTitle;
  view.notToScale = true;  // lane sheets3 (N-8): the wiring's connections
  const PlumbingSystem s = plumbingSystem(document);
  const PlumbingData d = plumbingOf(document);
  std::vector<SystemNode> nodes = s.electrical;
  if (nodes.empty()) nodes.push_back({"grid", "", "main", "配電線（電気事業者）", "", false});
  // Lane drawreview7: what the title goes through and is not placed, whatever else is given (引込み alone hid them all).
  std::string missing;
  for (const auto& [kind, name] : {std::pair{"service", "受電点"}, std::pair{"meter", "電力量計"}, std::pair{"board", "分電盤"}})
    if (std::none_of(nodes.begin(), nodes.end(), [&, k = std::string(kind)](const SystemNode& n) { return n.kind == k; }))
      missing += (missing.empty() ? "" : "・") + std::string(name);
  if (!missing.empty()) nodes.front().note = missing + " 未入力";
  const double bottom = drawTree(view, nodes, 0, 0, scale, "受電設備の電気配線（配電線 → 受電点 → 電力量計 → 分電盤）");
  frame(view, scale, 200, bottom);
  view.calculationNotes.push_back(std::string("電気設備の構造詳細図（") + kBasis + "（五））：受電設備の電気配線の状況。"
                                  "常用の電源の種類：" + (d.electrical.supply.empty() ? "未入力" : d.electrical.supply) +
                                  (d.electrical.service.empty() ? "" : "／引込み：" + d.electrical.service) + "。");
  view.calculationNotes.push_back("予備電源・非常用の照明装置は住宅では通常なし（あれば別に描く）。回路・コンセント・照明は、この図には描いていない。");
  if (!d.electrical.source.empty()) view.calculationNotes.push_back("資料：" + d.electrical.source);
  return view;
}

namespace {
// Lane marks1: a pipe's letter (V, G, M) that another line, a ring or a word of the plan is on goes along its own pipe, the gap with it, to
// the nearest place clear of them (within the two pieces of line beside it). With none (a short pipe through a wall), the letter is left
// out and the line goes on: its dashes and the legend still say what it is.
void slidePipeLetters(const std::vector<std::size_t>& letters, double unit, draw::View& view) {
  using Item = draw::Item;
  for (auto one = letters.rbegin(); one != letters.rend(); ++one) {  // from the last: taking one out moves none before it
    const std::size_t at = *one;
    if (at == 0 || at + 1 >= view.items.size()) continue;
    Item &before = view.items[at - 1], &word = view.items[at], &after = view.items[at + 1];
    if (before.kind != Item::Kind::Line || after.kind != Item::Kind::Line) continue;
    const gp_Vec2d gap(before.points[1], after.points[0]);
    if (std::abs(gap.Magnitude() - 3.2 * unit) > 1e-3 * unit) continue;
    const gp_Vec2d u = gap.Normalized();
    const double back = before.points[0].Distance(before.points[1]) / unit - 0.8, on = after.points[0].Distance(after.points[1]) / unit - 0.8;
    const auto clear = [&](const gp_Pnt2d& c) {
      const double hw = 1.3 * unit, hh = 1.7 * unit;
      for (std::size_t k = 0; k < view.items.size(); ++k) {
        const Item& i = view.items[k];
        if (k + 1 >= at && k <= at + 1) continue;
        if (i.kind == Item::Kind::Arc) {
          const double d = i.centre.Distance(c);
          if (std::abs(d - i.radius) < 1.9 * unit) return false;
        } else if (i.kind == Item::Kind::Text) {
          if (!i.points.empty() && std::abs(i.points[0].Y() - c.Y()) < (i.height / 2 + 1.7) * unit &&
              std::abs(i.points[0].X() - c.X()) < (0.3 * i.height * static_cast<double>(i.text.size()) / 2 + 1.3) * unit)
            return false;
        } else if (i.pen != draw::Pen::Grid && (i.kind == Item::Kind::Line || i.kind == Item::Kind::Polyline)) {
          for (std::size_t s = 0; s + 1 < i.points.size() + (i.closed ? 1 : 0); ++s) {
            const gp_Pnt2d &a = i.points[s], &b = i.points[(s + 1) % i.points.size()];
            double t0 = 0, t1 = 1;
            const double p[4] = {a.X() - b.X(), b.X() - a.X(), a.Y() - b.Y(), b.Y() - a.Y()};
            const double q[4] = {a.X() - c.X() + hw, c.X() + hw - a.X(), a.Y() - c.Y() + hh, c.Y() + hh - a.Y()};
            bool hit = true;
            for (int e = 0; e < 4 && hit; ++e) {
              if (std::abs(p[e]) < 1e-12) hit = q[e] > 0;
              else if (p[e] < 0) t0 = std::max(t0, q[e] / p[e]);
              else t1 = std::min(t1, q[e] / p[e]);
            }
            if (hit && t0 < t1) return false;
          }
        }
      }
      return true;
    };
    const gp_Pnt2d from = word.points[0];
    if (clear(from)) continue;
    bool placed = false;
    for (double by = 1.0; by <= std::max(back, on); by += 1.0) {
      const bool ahead = by <= on && clear(from.Translated(u * (by * unit)));
      if (!ahead && !(by <= back && clear(from.Translated(u * (-by * unit))))) continue;
      const gp_Vec2d d = u * ((ahead ? by : -by) * unit);
      word.points[0].Translate(d);
      before.points[1].Translate(d);
      after.points[0].Translate(d);
      placed = true;
      break;
    }
    if (placed) continue;
    before.points[1] = after.points[1];
    view.items.erase(view.items.begin() + static_cast<std::ptrdiff_t>(at), view.items.begin() + static_cast<std::ptrdiff_t>(at + 2));
  }
}
}  // namespace

namespace {
std::string sizeWords(const PipeRun& r) { return r.size + (r.slope.empty() ? "" : " i=" + r.slope); }
}  // namespace
void addMepPlanMarks(const Document& document, const draw::ViewSpec& spec, draw::View& view) {
  const double cutZ = spec.frame.Location().Z();
  double nextFloor = cutZ + 3000.0;
  for (const FloorLevel& l : document.settings().levels)
    if (isFloorLevelName(l.name) && l.elevation > cutZ + 1.0) nextFloor = std::min(nextFloor, l.elevation);
  const double lowest = mepPlanLowest(document, cutZ, spec.depth);
  const gp_Pnt o = spec.frame.Location();
  const gp_Dir xd = spec.frame.XDirection(), yd = spec.frame.YDirection();
  const auto uv = [&](const gp_Pnt& p) {
    const gp_Vec v(o, p);
    return gp_Pnt2d(v.Dot(gp_Vec(xd)), v.Dot(gp_Vec(yd)));
  };
  const double unit = spec.paperScale > 0 ? spec.paperScale : 100.0;
  // Lane sitefix2 (A-9): the construction set's words, placed once every line and symbol is drawn.
  std::vector<draw::View::BracingMark> fixtureWords;
  std::vector<PipeWords> pipeWords;
  std::vector<std::size_t> pipeLetters;  // lane marks1: the pipes' V, G and M in the view's items
  int drawn = 0, unplaced = 0, givenPlaces = 0, otherProduct = 0;  // lane refcompare5
  int openReheat = 0;  // lane detailrest3
  paleServicesUnderlay(document, view);  // lane plainplan1: under the application's services too
  const double markHeight = textHeights(document).mark;
    // The boxes of the words on the plan (paper mm × unit; a character about its height wide) and of the services'
    // symbols with letters: the runs' lines stop at them.
    std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> wordBoxes;
    for (const draw::Item& i : view.items) {
      if (i.kind != draw::Item::Kind::Text || i.points.empty() || i.text.empty()) continue;
      std::size_t chars = 0;
      for (unsigned char ch : i.text) chars += (ch & 0xC0) != 0x80;
      std::size_t wide = 0;
      for (std::size_t k = 0; k < i.text.size(); ++k) wide += static_cast<unsigned char>(i.text[k]) >= 0xE0;
      const double h = i.height * unit, w = (static_cast<double>(chars - wide) * 0.6 + static_cast<double>(wide)) * h;
      const double x0 = i.points[0].X() - (i.hAlign == 1 ? w / 2 : i.hAlign == 2 ? w : 0.0);
      const double y0 = i.points[0].Y() - (i.vAlign == 1 ? h / 2 : i.vAlign == 2 ? h : 0.0);
      const double pad = 0.4 * unit;
      wordBoxes.push_back({gp_Pnt2d(x0 - pad, y0 - pad), gp_Pnt2d(x0 + w + pad, y0 + h + pad)});
    }
    // Lane housefix2: each fixture's tap and drain marks as drawn (moved off the words), for its pipes to end at.
    std::map<ObjectId, std::pair<gp_Pnt2d, gp_Pnt2d>> fixtureMarks;
    std::map<ObjectId, gp_Pnt2d> reheatMarks;  // lane detailrest3
    std::vector<gp_Pnt2d> deviceAt;  // docs/467 §5: every services symbol of this storey, with letters or not
    for (const Modeler::DeviceInfo& d : Modeler::devicesIn(document)) {
      if (!mepSystemOf(d.kind).empty() && d.position.Z() >= lowest && d.position.Z() < nextFloor) deviceAt.push_back(uv(d.position));
      if (!isMepDeviceKind(d.kind) || d.position.Z() < lowest || d.position.Z() >= nextFloor) continue;
      const auto [hw, hh] = draw::mepSymbolClear(d.kind);
      if (hw <= 0) continue;
      const gp_Pnt2d c = uv(d.position);
      wordBoxes.push_back({gp_Pnt2d(c.X() - hw * unit, c.Y() - hh * unit), gp_Pnt2d(c.X() + hw * unit, c.Y() + hh * unit)});
    }
  // Lane sheeteyes2 (例題K: the 2階 toilet's tap and drain on the wall behind it; 例題G: the kitchen's by the こんろ): the fixtures'
  // rooms, so a mark moved off the words stays in its room.
  std::vector<std::vector<gp_Pnt2d>> rooms;
  for (const RoomInfo& r : Modeler::roomsIn(document)) {
    if (!r.closed || r.at.Z() < lowest || r.at.Z() >= nextFloor) continue;
    std::vector<gp_Pnt2d> outline;
    for (const gp_Pnt& p : r.inner.size() >= 3 ? r.inner : r.centre) outline.push_back(uv(p));
    rooms.push_back(std::move(outline));
  }
  const auto within = [](const std::vector<gp_Pnt2d>& outline, const gp_Pnt2d& p) {
    bool in = false;
    for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++)
      if ((outline[i].Y() > p.Y()) != (outline[j].Y() > p.Y()) &&
          p.X() < (outline[j].X() - outline[i].X()) * (p.Y() - outline[i].Y()) / (outline[j].Y() - outline[i].Y()) + outline[i].X())
        in = !in;
    return in;
  };
  struct FixtureEnd {  // a run's old end at a kitchen's middle -> its sink, for the supply's runs and the drain's
    gp_Pnt2d from, to;
    bool supply, drain;
  };
  std::vector<FixtureEnd> fixtureEnds;
  const std::vector<PipeRun> allRuns = serviceRunsIn(document);  // lane plainplan1
  for (const FixturePlumbing& f : fixturePlumbing(document)) {
    if (f.position.Z() < lowest || f.position.Z() >= nextFloor) continue;
    gp_Pnt2d at = uv(f.at);
    // Lane refcompare5: what the person gave the place of stands there, never moved; on the permit's sheet too (lane detailrest2:
    // one thing in one place on every sheet).
    const auto &tapAt = f.details.tapAt, &drainAt = f.details.drainAt;
    if (!tapAt || !drainAt) ++unplaced;
    if (tapAt || drainAt) ++givenPlaces;
    if ((tapAt || drainAt) && f.details.positionsForOther) ++otherProduct;
    // Lane sheeteyes2: a run drawn to a kitchen's middle ends at its sink, but not where the person gave the tap's or the
    // drain's own place.
    if (f.at.Distance(f.position) > 1.0 && (!tapAt || !drainAt)) fixtureEnds.push_back({uv(f.position), at, !tapAt, !drainAt});
    // The taps and the drain side by side at the fixture's centre (the fixture's own symbol is drawn by the plan); moved
    // off the words there (例題I: the bath's marks on the room's name 浴室), the first place near that is clear.
    const bool looseReheat = f.reheat && !f.details.reheatAt;  // lane detailrest3: its place not given
    if (!tapAt || !drainAt || looseReheat) {
      const double x0 = -2.4, x1 = 2.2, y0 = looseReheat ? -2.3 : -1.1, y1 = 1.1;
      const auto clear = [&](const gp_Pnt2d& c) {
        return std::none_of(wordBoxes.begin(), wordBoxes.end(), [&](const auto& b) {
          return c.X() + x1 * unit > b.first.X() && c.X() + x0 * unit < b.second.X() && c.Y() + y1 * unit > b.first.Y() &&
                 c.Y() + y0 * unit < b.second.Y();
        });
      };
      const auto room = std::find_if(rooms.begin(), rooms.end(), [&](const auto& r) { return within(r, at); });
      std::vector<gp_Pnt2d> body;
      for (const gp_Pnt& p : f.outline) body.push_back(uv(p));
      // The nearest clear place: on the fixture itself, else in its room; a place past its walls is never taken.
      std::optional<gp_Pnt2d> best;
      double bestCost = 1e300;
      for (int ix = -12; ix <= 12; ++ix)
        for (int iy = -12; iy <= 12; ++iy) {
          const gp_Pnt2d c(at.X() + ix * 0.5 * unit, at.Y() + iy * 0.5 * unit);
          const double cost = std::hypot(ix, iy) + (body.size() >= 3 && !within(body, c) ? 100.0 : 0.0);
          if (cost >= bestCost - 1e-9 || (room != rooms.end() && !within(*room, c)) || !clear(c)) continue;
          best = c;
          bestCost = cost;
        }
      if (best) at = *best;
      wordBoxes.push_back({gp_Pnt2d(at.X() + x0 * unit, at.Y() + y0 * unit), gp_Pnt2d(at.X() + x1 * unit, at.Y() + y1 * unit)});
    }
    const std::string tap = f.hot ? "mep_mark:mixed_tap" : "mep_mark:tap";
    const gp_Pnt2d tapMark = tapAt ? uv(*tapAt) : gp_Pnt2d(at.X() - 1.3 * unit, at.Y());
    const gp_Pnt2d drainMark = drainAt ? uv(*drainAt) : gp_Pnt2d(at.X() + 1.3 * unit, at.Y());
    fixtureMarks[f.id] = {tapMark, drainMark};
    for (draw::Item& i : draw::mepSymbol(tap, tapMark, unit)) view.items.push_back(std::move(i));
    for (draw::Item& i : draw::mepSymbol("mep_mark:drain", drainMark, unit)) view.items.push_back(std::move(i));
    view.symbols.insert(tap);
    view.symbols.insert("mep_mark:drain");
    if (f.reheat || f.details.reheatAt) {
      const gp_Pnt2d reheatMark = f.details.reheatAt ? uv(*f.details.reheatAt) : gp_Pnt2d(at.X(), at.Y() - 1.6 * unit);
      reheatMarks[f.id] = reheatMark;
      if (looseReheat) ++openReheat;
      for (draw::Item& i : draw::mepSymbol("mep_mark:reheat", reheatMark, unit)) view.items.push_back(std::move(i));
      view.symbols.insert("mep_mark:reheat");
    }
    draw::View::BracingMark mark;
    mark.at = gp_Pnt2d(at.X(), at.Y() + 2.2 * unit);
    if (drainAt) mark.at = gp_Pnt2d(drainMark.X(), drainMark.Y() + 2.2 * unit);
    mark.target = drainMark;  // lane drawpolish1: the drain's own symbol
    mark.text = "排水→" + (f.drain.key.empty() ? std::string("未入力") : f.drain.name);
    if (!f.label.empty()) mark.longer = f.label + "→" + (f.drain.key.empty() ? std::string("未入力") : f.drain.name);  // lane drawsmall3
    mark.height = markHeight;  // lane drawcheck §11: a mark's words at the project's height (2.5 mm: the readable height), not 2.0
    // Lane plainplan1: a fixture whose drain is drawn to where it goes says no words of it.
    const bool drawnOut = !f.drain.key.empty() && std::any_of(allRuns.begin(), allRuns.end(), [&](const PipeRun& r) { return r.system == "drain" && (r.from == f.id || r.to == f.id); });
    if (drawnOut) {
      ++drawn;
      continue;
    }
    if (spec.workInFull) fixtureWords.push_back(mark);
    else view.bracingMarks.push_back(mark);
    ++drawn;
  }
  {  // Lane sheeteyes1: what this sheet does not draw, said on it (its title says 電気設備; the devices are on the floor plan)
    bool electrical = false;
    std::vector<std::string> elsewhere;
    for (const auto& device : Modeler::devicesIn(document)) {
      if (mepSystemOf(device.kind) == "electrical") electrical = true;
      const char* name = device.kind == "exhaust_fan" || device.kind == "range_hood" ? "換気扇" : device.kind == "supply_vent" ? "給気口"
                         : device.kind == "smoke_detector" || device.kind == "heat_detector" ? "住宅用防災機器" : nullptr;
      if (name && std::find(elsewhere.begin(), elsewhere.end(), name) == elsewhere.end()) elsewhere.push_back(name);
    }
    std::string text;
    for (const std::string& name : elsewhere) text += (text.empty() ? "" : "・") + name;
    if (!text.empty()) text += "の位置は各階平面図。";
    if (!electrical) text += "電気の機器（電力量計・分電盤）の位置は未入力。";
    if (!text.empty() && !spec.workInFull) view.calculationNotes.push_back(text);
    // Lane drawpolish4 (設備屋の目, 例題E・H): the plan the electrician opens says it itself, not only the 系統図.
    const auto devices = Modeler::devicesIn(document);
    if (spec.workInFull && std::none_of(devices.begin(), devices.end(), [](const Modeler::DeviceInfo& x) { return isLightDeviceKind(x.kind); }))
      view.calculationNotes.push_back("未入力：照明・コンセント・スイッチの位置と回路。この図にも、この図面の組のほかの図にも描いていません。");
  }
  if (serviceRunsIn(document).empty())
    view.calculationNotes.push_back("配管・配線の経路は未入力（設備 ▸ 配管を引く／経路の案を出す）。管の種別と材料は配管設備の使用材料表、つながりは配管設備の系統図。");
  const PlumbingData d = plumbingOf(document);
  if (!d.electrical.supply.empty()) view.calculationNotes.push_back("常用の電源の種類：" + d.electrical.supply);
  // Lane septic: on the lowest storey's sheet, the septic tank where it is (when it lies by the plan: the sheet is the
  // building's, the site plan shows it in any case), with where its water goes.
  if (const SiteDrainage site = siteDrainageOf(document); sewageDisposalOf(document) == "septic") {
    double lowestFloor = cutZ;
    for (const FloorLevel& l : document.settings().levels)
      if (isFloorLevelName(l.name)) lowestFloor = std::min(lowestFloor, l.elevation);
    if (cutZ < lowestFloor + 1500.0) {
      double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
      for (const draw::Item& i : view.items)
        for (const gp_Pnt2d& p : i.points) x0 = std::min(x0, p.X()), y0 = std::min(y0, p.Y()), x1 = std::max(x1, p.X()), y1 = std::max(y1, p.Y());
      const double margin = 3000.0;
      const int count = static_cast<int>(site.septicTanks.size());
      for (int k = 0; k < count; ++k) {
        const SepticTank& t = site.septicTanks[static_cast<std::size_t>(k)];
        const gp_Pnt2d c = uv(gp_Pnt(t.at[0], t.at[1], cutZ));
        if (x0 > x1 || c.X() < x0 - margin || c.X() > x1 + margin || c.Y() < y0 - margin || c.Y() > y1 + margin) continue;
        const double hw = t.widthMm > 0 ? t.widthMm / 2 : 4.4 * unit, hl = t.lengthMm > 0 ? t.lengthMm / 2 : 1.7 * unit;
        draw::Item box;
        box.kind = draw::Item::Kind::Polyline;
        box.pen = draw::Pen::Visible;
        box.closed = true;
        box.points = {gp_Pnt2d(c.X() - hw, c.Y() - hl), gp_Pnt2d(c.X() + hw, c.Y() - hl), gp_Pnt2d(c.X() + hw, c.Y() + hl),
                      gp_Pnt2d(c.X() - hw, c.Y() + hl)};
        view.items.push_back(box);
        if (hw >= 4.2 * unit && hl >= 1.6 * unit)  // lane marks1: its name in it (the crossed box is the 雨水ます)
          for (draw::Item& i : draw::mepSymbol("mep_mark:septic_tank", c, unit))
            if (i.kind == draw::Item::Kind::Text) view.items.push_back(std::move(i));
        view.symbols.insert("mep_mark:septic_tank");
        draw::View::BracingMark mark;
        mark.at = gp_Pnt2d(c.X(), c.Y() + hl + 2.5 * unit);
        mark.target = gp_Pnt2d(c.X(), c.Y() + hl);  // lane drawpolish1
        mark.text = septicTankLabel(t, k, count) + "→" + (t.discharge.empty() ? std::string("放流先 未入力") : t.discharge);
        mark.height = markHeight;
        view.bracingMarks.push_back(mark);
      }
      view.calculationNotes.push_back(
          std::string("汚水は浄化槽へ（法第31条第2項）") +
          "。位置・放流先は配置図、汚物処理性能・処理対象人員・処理方式・各槽の有効容量は浄化槽の仕様書（表一（四））。");
    }
  }
  // Lane mep1 段 2: the runs of this storey: each system its line (pipeStyle; colour too), the legend's row its pipe and material (使用材料表), a run going up or down
  // marked ○ (立て管・立上り), and its size and slope written by it.
  {
    const PlumbingData given = plumbingOf(document);
    const auto legendOf = [&](const std::string& system) {
      std::string words = runSystemLabel(system);
      std::string material;
      for (const PipeMaterial& m : given.materials)
        if (m.system == system) {
          material += (material.empty() ? "" : "／") + m.material + (m.diameter.empty() ? "" : " " + m.diameter);
          if (material.size() > 120) break;
        }
      return material.empty() ? words : words + "　" + material;
    };
    int runs = 0;
    // Lane plainplan1: what most pipes of a system are (「75φ i=1/50」) is said once, in a note; the others say theirs beside them.
    std::map<std::string, std::string> usual;
    if (!spec.workInFull) {
      std::map<std::string, std::map<std::string, int>> counted;
      for (const PipeRun& r : allRuns)
        if (!r.size.empty()) ++counted[r.system][sizeWords(r)];
      for (const auto& [system, words] : counted) {
        const auto most = std::max_element(words.begin(), words.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
        if (most->second >= 3) usual[system] = most->first;
      }
    }
    std::vector<std::string> usualHere;  // of the systems drawn on this storey
    std::set<int> basinsHere;  // lane housefix2: the basins the runs of this storey end at
    int basinsDrawn = 0;
    for (const PipeRun& r : serviceRunsIn(document)) {
      draw::Item style = draw::pipeStyle(r.system);
      style.legend = legendOf(r.system);
      double longest = 0;
      gp_Pnt2d mid;
      PipeWords along{runSystemLabel(r.system), {}, style.rgb, {}};
      bool any = false, riser = false, toldStorey = false;
      // The line is broken where words are (a room's name, a symbol's letters), as if they were written on white.
      const auto writeBroken = [&](const gp_Pnt2d& pa, const gp_Pnt2d& pb) {
        std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> letters;  // lane marks1
        std::vector<std::pair<double, double>> inside;
        for (const auto& [lo, hi] : wordBoxes) {
          double t0 = 0.0, t1 = 1.0;
          bool hit = true;
          const double p[4] = {-(pb.X() - pa.X()), pb.X() - pa.X(), -(pb.Y() - pa.Y()), pb.Y() - pa.Y()};
          const double q[4] = {pa.X() - lo.X(), hi.X() - pa.X(), pa.Y() - lo.Y(), hi.Y() - pa.Y()};
          for (int k = 0; k < 4 && hit; ++k) {
            if (std::abs(p[k]) < 1e-12) hit = q[k] > 0;
            else {
              const double t = q[k] / p[k];
              if (p[k] < 0) t0 = std::max(t0, t);
              else t1 = std::min(t1, t);
              hit = t0 < t1;
            }
          }
          if (hit) inside.push_back({t0, t1});
        }
        std::sort(inside.begin(), inside.end());
        // Lane sheeteyes2 (例題K の 2 階のトイレの排水管): a short run under the words from end to end is still a pipe: whole.
        double hidden = 0.0, reached = 0.0;
        for (const auto& [i0, i1] : inside) {
          hidden += std::max(0.0, i1 - std::max(i0, reached));
          reached = std::max(reached, i1);
        }
        if (hidden > 0.8) inside.clear();
        double from = 0.0;
        const auto put = [&](double u0, double u1, bool under = false) {
          if (u1 - u0 < 1e-6) return;
          draw::Item line = style;
          line.points = {gp_Pnt2d(pa.X() + (pb.X() - pa.X()) * u0, pa.Y() + (pb.Y() - pa.Y()) * u0),
                         gp_Pnt2d(pa.X() + (pb.X() - pa.X()) * u1, pa.Y() + (pb.Y() - pa.Y()) * u1)};
          if (under) view.items.push_back(line);
          else
            for (draw::Item& i : draw::pipeLine(style, line.points[0], line.points[1], unit)) {
              if (i.kind == draw::Item::Kind::Text) pipeLetters.push_back(view.items.size());
              if (i.kind == draw::Item::Kind::Text)
                letters.push_back({i.points[0].Translated(gp_Vec2d(-1.3, -1.4) * unit), i.points[0].Translated(gp_Vec2d(1.3, 1.4) * unit)});
              view.items.push_back(std::move(i));
            }
        };
        const double whole = pa.Distance(pb);
        for (const auto& [i0, i1] : inside) {
          if (i0 > from) put(from, i0);
          // Lane housefix2: along a room's name the gap is as long as the name and the pipe reads as cut off there: a thin
          // line goes on through it (the words stay readable).
          if (const double g0 = std::max(from, i0); (i1 - g0) * whole > 6.0 * unit) {
            const double width = style.width;
            style.width = 0.09;
            put(g0, i1, true);
            style.width = width;
          }
          from = std::max(from, i1);
        }
        if (from < 1.0) put(from, 1.0);
        wordBoxes.insert(wordBoxes.end(), letters.begin(), letters.end());  // (the words after it keep clear of its letters)
      };
      std::vector<gp_Pnt> points = r.points;  // lane sheeteyes2: a run drawn to a kitchen's middle ends at its sink
      for (const FixtureEnd& end : fixtureEnds) {
        if (!(r.system == "drain" || r.system == "vent" ? end.drain : end.supply)) continue;
        const gp_Pnt2d &from = end.from, &to = end.to;
        const gp_Vec2d leg(from, to);
        const gp_Vec more = gp_Vec(xd) * leg.X() + gp_Vec(yd) * leg.Y();
        // Its end moved (with its riser there), not a leg added back from the old one: two mouths were read (例題J・K). The leg
        // before kept square: its other end moves along with it, unless that is the run's far end.
        const auto moveEnd = [&](std::vector<gp_Pnt>& run) {
          std::size_t first = run.size();
          while (first > 0 && uv(run[first - 1]).Distance(from) < 1.0) --first;
          if (first == run.size() || first == 0) return;
          const gp_Vec2d last(uv(run[first - 1]), from);
          const gp_Vec2d along = std::abs(last.X()) >= std::abs(last.Y()) ? gp_Vec2d(leg.X(), 0) : gp_Vec2d(0, leg.Y());
          const gp_Vec2d across = leg - along;
          for (std::size_t k = first; k < run.size(); ++k) run[k].Translate(more);
          if (across.Magnitude() < 1.0) return;
          const gp_Vec shift = gp_Vec(xd) * across.X() + gp_Vec(yd) * across.Y();
          if (first >= 2 && std::abs(gp_Vec2d(uv(run[first - 2]), uv(run[first - 1])).Dot(last)) < 1.0) run[first - 1].Translate(shift);
          else run.insert(run.begin() + first, run[first].Translated(-shift));
        };
        moveEnd(points);
        std::reverse(points.begin(), points.end());
        moveEnd(points);
        std::reverse(points.begin(), points.end());
      }
      for (std::size_t i = 1; i < points.size(); ++i) {
        const gp_Pnt& a = points[i - 1];
        const gp_Pnt& b = points[i];
        const bool aIn = a.Z() >= lowest && a.Z() < nextFloor, bIn = b.Z() >= lowest && b.Z() < nextFloor;
        const gp_Pnt2d pa = uv(a), pb = uv(b);
        const double length = pa.Distance(pb);
        if (length < 1.0) {  // up or down: marked where it passes this storey
          // Not over a symbol with words (the meter, the stack's PS, a vent's V): the symbol says where it is.
          const bool onSymbol = std::any_of(wordBoxes.begin(), wordBoxes.end(), [&](const auto& box) {
            const double r = 1.2 * unit;
            return pa.X() > box.first.X() - r && pa.X() < box.second.X() + r && pa.Y() > box.first.Y() - r && pa.Y() < box.second.Y() + r;
          });
          const bool onDevice = std::any_of(deviceAt.begin(), deviceAt.end(), [&](const gp_Pnt2d& c) { return c.Distance(pa) < 2.5 * unit; });
          const bool here = aIn || bIn || (std::min(a.Z(), b.Z()) < lowest && std::max(a.Z(), b.Z()) >= nextFloor);
          // base500: a supply that goes on up beside the PS or under a fixture has no ○ of its own, and is still told.
          const bool supply = r.system == "water" || r.system == "hot_water" || r.system == "service" || r.system == "gas" || r.system == "reheat";
          const bool hiddenRise = (onSymbol || onDevice) && supply && here && std::max(a.Z(), b.Z()) >= nextFloor;
          // Lane codereview14: beside one told already (the hot beside the cold: its word lies over this one): told with it, no second ○.
          const bool toldBeside = supply && here && std::any_of(view.bracingMarks.begin(), view.bracingMarks.end(), [&](const auto& k) {
            return k.target && k.target->Distance(pa) < 4.0 * unit && (k.text == "上の階へ" || k.text == "下の階へ" || k.text == "上下の階へ");
          });
          if (onSymbol && toldBeside && !hiddenRise) riser = any = true;
          if ((onSymbol || onDevice) && !hiddenRise) continue;
          if (here && (!riser || (supply && !toldStorey && std::max(a.Z(), b.Z()) >= nextFloor))) {
            if (!hiddenRise)
              for (draw::Item& i2 : draw::mepSymbol("mep_mark:drain", pa, unit * 1.2)) {
                i2.rgb = style.rgb;
                view.items.push_back(std::move(i2));
              }
            // base500 (drawreview7, 例題K の 2 階の便器の給水管): a ○ whose pipe goes on to the storey over this one, or comes from under it, says so.
            const bool pipe = r.system != "power";
            if (const bool up = std::max(a.Z(), b.Z()) >= nextFloor, down = std::min(a.Z(), b.Z()) < lowest; pipe && (up || down) && !toldStorey) {
              toldStorey = true;
              const std::string word = up && down ? "上下の階へ" : up ? "上の階へ" : "下の階へ";
              // Two pipes going up side by side (例題H の給水と給湯) are told once.
              if (std::any_of(view.bracingMarks.begin(), view.bracingMarks.end(),
                              [&](const auto& k) { return k.text == word && k.target && k.target->Distance(pa) < 4.0 * unit; })) {
                riser = any = true;  // (lane codereview14: `any` too: 「立上り」 was written beside it)
                continue;
              }
              const double half = 2.6 * markHeight * unit, tall = markHeight * unit;
              gp_Pnt2d place(pa.X(), pa.Y() - 2.8 * unit);
              for (const auto& [dx, dy] : std::vector<std::pair<double, double>>{{0, -2.8}, {0, 2.8}, {5.5, 0}, {-5.5, 0}, {5.5, -4}, {-5.5, -4}, {5.5, 4}, {-5.5, 4}}) {
                const gp_Pnt2d c(pa.X() + dx * unit, pa.Y() + dy * unit);
                if (std::any_of(wordBoxes.begin(), wordBoxes.end(), [&](const auto& box) {
                      return c.X() + half > box.first.X() && c.X() - half < box.second.X() && c.Y() + tall > box.first.Y() && c.Y() - tall < box.second.Y();
                    }))
                  continue;
                place = c;
                break;
              }
              draw::View::BracingMark mark;
              mark.at = place;
              mark.target = pa;
              mark.text = word;
              mark.height = markHeight;
              view.bracingMarks.push_back(mark);
              wordBoxes.push_back({gp_Pnt2d(place.X() - half, place.Y() - tall), gp_Pnt2d(place.X() + half, place.Y() + tall)});
            }
            riser = true;
            any = true;
          }
          continue;
        }
        if (!aIn || !bIn) continue;
        writeBroken(pa, pb);
        along.segments.push_back({pa, pb});
        any = true;
        if (length > longest) longest = length, mid = gp_Pnt2d((pa.X() + pb.X()) / 2, (pa.Y() + pb.Y()) / 2);
      }
      // Lane housefix2: an end at a fixture of this storey: a pipe that only comes up (or goes down) there had nothing on this
      // storey's sheet, its ○ being under the fixture's marks (例題K: the 2nd storey 便器's 給水管). Its ○ goes beside them and a
      // line joins the two; a run drawn level here is joined from its end to the mark it is for.
      bool upright = false, fromBelow = false;
      if (r.points.size() > 1 && (r.system == "water" || r.system == "service" || r.system == "hot_water" || r.system == "drain" || r.system == "reheat")) {
        const auto join = [&](const gp_Pnt2d& a, const gp_Pnt2d& b) {
          for (draw::Item& i : draw::pipeLine(style, a, b, unit)) view.items.push_back(std::move(i));
          along.segments.push_back({a, b});
        };
        for (const bool start : {true, false}) {
          const auto mark = fixtureMarks.find(start ? r.from : r.to);
          if (mark == fixtureMarks.end()) continue;
          const bool drain = r.system == "drain";
          const auto reheat = r.system == "reheat" ? reheatMarks.find(mark->first) : reheatMarks.end();
          if (r.system == "reheat" && reheat == reheatMarks.end()) continue;
          const gp_Pnt2d to = drain ? mark->second.second : r.system == "reheat" ? reheat->second : mark->second.first;
          const double radius = (drain ? 0.8 : 1.0) * unit;
          const gp_Pnt& end = start ? points.front() : points.back();  // (as moved to a kitchen's sink above: lane sheeteyes2)
          const gp_Pnt& next = start ? points[1] : points[points.size() - 2];
          if (any) {
            const gp_Pnt2d a = uv(end);
            const double gap = a.Distance(to);
            if (gap > radius + 0.2 * unit && gap < 1500.0)
              join(a, gp_Pnt2d(to.X() + (a.X() - to.X()) * radius / gap, to.Y() + (a.Y() - to.Y()) * radius / gap));
            continue;
          }
          if (uv(end).Distance(uv(next)) >= 1.0 || (end.Z() >= nextFloor && next.Z() >= nextFloor) || (end.Z() < lowest && next.Z() < lowest)) continue;
          const double sign = drain ? 1.0 : -1.0;
          gp_Pnt2d ring(to.X() + sign * 4.0 * unit, to.Y());
          for (const auto& [dx, dy] : std::vector<std::pair<double, double>>{{sign * 4, 0}, {0, -4}, {0, 4}, {sign * 4, -3}, {sign * 4, 3}, {0, -6}, {0, 6}, {sign * 7, 0}}) {
            const gp_Pnt2d c(to.X() + dx * unit, to.Y() + dy * unit);
            const double clear = 1.2 * unit;
            if (std::any_of(wordBoxes.begin(), wordBoxes.end(), [&](const auto& b) {
                  return c.X() > b.first.X() - clear && c.X() < b.second.X() + clear && c.Y() > b.first.Y() - clear && c.Y() < b.second.Y() + clear;
                }))
              continue;
            ring = c;
            break;
          }
          for (draw::Item& i2 : draw::mepSymbol("mep_mark:drain", ring, unit * 1.2)) {
            i2.rgb = style.rgb;
            view.items.push_back(std::move(i2));
          }
          wordBoxes.push_back({gp_Pnt2d(ring.X() - unit, ring.Y() - unit), gp_Pnt2d(ring.X() + unit, ring.Y() + unit)});
          const double gap = ring.Distance(to), own = 0.96 * unit;
          join(gp_Pnt2d(ring.X() + (to.X() - ring.X()) * own / gap, ring.Y() + (to.Y() - ring.Y()) * own / gap),
               gp_Pnt2d(to.X() + (ring.X() - to.X()) * radius / gap, to.Y() + (ring.Y() - to.Y()) * radius / gap));
          mid = gp_Pnt2d(ring.X(), ring.Y() - 2.4 * unit);
          longest = std::max(longest, gap);
          any = upright = true;
          fromBelow = std::min(end.Z(), next.Z()) < lowest;
        }
      }
      if (any)
        for (const std::string& end : {r.from, r.to})
          if (end.rfind("basin:", 0) == 0) basinsHere.insert(std::atoi(end.c_str() + 6));
      if (!any) continue;
      ++runs;
      const auto common = usual.find(r.system);
      const bool asUsual = common != usual.end() && common->second == sizeWords(r);
      if (asUsual) {
        const std::string said = runSystemLabel(r.system) + " " + common->second;
        if (std::find(usualHere.begin(), usualHere.end(), said) == usualHere.end()) usualHere.push_back(said);
      }
      // A pipe of no size, where a note says what the unmarked ones are: it says so itself.
      std::string words = asUsual ? std::string() : r.size.empty() && common != usual.end() ? std::string("管径 未定") : r.size;
      if (upright) words = (words.empty() ? "" : words + " ") + std::string(r.system == "drain" ? (fromBelow ? "下の階へ立下り" : "立下り") : fromBelow ? "下の階から立上り" : "立上り");
      if (!r.slope.empty() && !asUsual) words += (words.empty() ? "" : " ") + std::string("i=") + r.slope;
      if (spec.workInFull) {
        along.words = words;
        if (!words.empty() && longest > 0) pipeWords.push_back(std::move(along));
      } else if (!words.empty() && longest > 0) {
        draw::View::BracingMark mark;
        mark.at = mid;
        if (upright) mark.target = gp_Pnt2d(mid.X(), mid.Y() + 2.4 * unit);  // lane drawreview6: its ○ (above)
        mark.text = words;
        mark.height = markHeight;
        view.bracingMarks.push_back(mark);
      }
    }
    // Lane housefix2: the basins the drains of this sheet run to, where they are, with their names.
    for (const DrainBasin& b : drainBasins(document)) {
      if (!basinsHere.count(b.number)) continue;
      const gp_Pnt2d c = uv(gp_Pnt(b.at[0], b.at[1], cutZ));
      for (draw::Item& i : draw::mepSymbol("mep_mark:" + b.kind, c, unit)) view.items.push_back(std::move(i));  // lane marks1
      view.symbols.insert("mep_mark:" + b.kind);
      draw::View::BracingMark mark;
      mark.at = gp_Pnt2d(c.X(), c.Y() - 2.8 * unit);
      mark.target = c;  // lane drawreview6: a leader to the ます, not to the bare paper under it
      mark.text = b.name;
      mark.height = markHeight;
      view.bracingMarks.push_back(mark);
      ++basinsDrawn;
    }
    if (basinsDrawn > 0) view.calculationNotes.push_back("ますは、この図の排水の行き先（大きさ・深さは配置図と排水の計算書）。");
    if (runs > 0) {
      view.symbols.insert("mep_runs");
      view.calculationNotes.push_back("配管・配線：○は立て管・立上り、数字は管径と勾配。材料は配管設備の使用材料表による。");
      std::string said;
      for (const std::string& one : usualHere) said += (said.empty() ? "" : "、") + one;
      if (!said.empty()) view.calculationNotes.push_back("特記なき管：" + said + "。");
    }
  }
  if (spec.workInFull) {  // lane refcompare4: what a plumber or an electrician would take from this sheet and must not
    // Lane refcompare5: only of the fixtures whose places are not given.
    if (unplaced > 0)
      view.calculationNotes.push_back((givenPlaces == 0 ? std::string("水栓と排水の記号") : "位置が未入力の水栓・排水（器具 " + std::to_string(unplaced) + " 台）の記号") +
                                      "は器具のまん中あたりに置いた印で、立ち上げの位置ではない。水栓・排水の位置は器具の製品図・施工図による。");
    if (givenPlaces > 0)
      view.calculationNotes.push_back("位置を入れた水栓・排水（器具 " + std::to_string(givenPlaces) + " 台）は、その位置に描いた（寸法は" + std::string(kFixtureTableTitle) + "）。");
    if (openReheat > 0)  // lane detailrest3
      view.calculationNotes.push_back("未入力：追焚きの口の位置（浴室 " + std::to_string(openReheat) + " か所。□ は浴室のまん中あたりに置いた印）。");
    if (otherProduct > 0)
      view.calculationNotes.push_back("要確認：製品を変える前に入れた水栓・排水の位置のままの器具 " + std::to_string(otherProduct) + " 台。");
    const std::vector<LightDevice> devices = lightDevicesIn(document);
    const auto anyOf = [&](bool air) { return std::any_of(devices.begin(), devices.end(), [&](const LightDevice& d) { return (lightDeviceKind(d.kind)->group == "air") == air; }); };
    std::string open;
    if (!anyOf(false)) open = "照明・スイッチ・コンセント";
    if (!anyOf(true)) open += std::string(open.empty() ? "" : "、") + "エアコン";
    view.calculationNotes.push_back((open.empty() ? std::string() : "未入力：" + open + "（描いていないだけで、工事が無いという意味ではない）。") + (anyOf(false) || anyOf(true) ? "照明・コンセント・エアコンの位置は電灯・コンセント図、" : "") +
                                    (hasAirDevices(document) ? "給気口・換気扇・レンジフードの位置と、ダクト・冷媒管は換気・空調図。" : "給気口・換気扇・レンジフードは未入力。"));
    if (drawn == 0 && deviceAt.empty() && pipeWords.empty()) view.calculationNotes.push_back("この階に、給排水の器具・電気の設備・配管の入力は無い。");
  }
  if (spec.workInFull) {  // lane detailrest3: where a pipe goes through the structure, ringed and numbered as the table has it
    std::vector<PipeClash> here;
    for (PipeClash& c : pipeClashes(document))
      if (c.at.Z() >= lowest && c.at.Z() < nextFloor) here.push_back(std::move(c));
    // Those in one place on the plan (pipes side by side, or one over another) are one ring with their numbers: 「当8・16」「当25〜27」.
    struct Ringed {
      gp_Pnt2d at;
      std::vector<int> sleeves, numbers;
    };
    std::vector<Ringed> places;
    for (const PipeClash& c : here) {
      const gp_Pnt2d p = uv(c.at);
      const auto same = std::find_if(places.begin(), places.end(), [&](const auto& q) { return q.at.Distance(p) < 2.0 * unit; });
      Ringed& one = same == places.end() ? places.emplace_back(Ringed{p, {}, {}}) : *same;
      (c.sleeve > 0 ? one.sleeves : one.numbers).push_back(c.sleeve > 0 ? c.sleeve : c.number);
    }
    for (const auto& [p, sleeves, numbers] : places) {
      draw::Item circle;
      circle.kind = draw::Item::Kind::Arc, circle.pen = draw::Pen::Visible, circle.width = 0.35, circle.rgb = 0xD00000;
      circle.centre = p, circle.radius = 1.3 * unit, circle.start = 0, circle.sweep = 2 * 3.14159265358979;
      view.items.push_back(circle);
      draw::View::BracingMark mark;
      mark.at = mark.target.emplace(p);
      mark.text = numbersTogether("S", sleeves);  // lane drawfix2: by the foundation's own numbers
      if (!numbers.empty()) mark.text += std::string(mark.text.empty() ? "" : "・") + "当";
      for (std::size_t i = 0; i < numbers.size();) {
        std::size_t to = i + 1;
        while (to < numbers.size() && numbers[to] == numbers[to - 1] + 1) ++to;
        if (i) mark.text += "・";
        mark.text += std::to_string(numbers[i]);
        if (to - i > 2) mark.text += "〜" + std::to_string(numbers[to - 1]);
        else if (to - i == 2) mark.text += "・" + std::to_string(numbers[i + 1]);
        i = to;
      }
      mark.height = markHeight;
      fixtureWords.push_back(mark);
    }
    if (!here.empty())
      view.calculationNotes.push_back("要確認：配管が構造に当たる所 " + std::to_string(here.size()) + " か所：" + pipeClashGroups(here) + "。赤い○は配管が構造に当たる所（S は基礎・土台伏図のスリーブの番号）。どこで何を決めるかは「" + kPipeClashTitle + "」。");
  }
  slidePipeLetters(pipeLetters, unit, view);
  if (spec.workInFull) placeServiceWords(pipeWords, fixtureWords, markHeight, unit, view);  // lane sitefix2 (A-9)
  // The points with words in their symbols: the plan's lines kept out of them.
  for (const Modeler::DeviceInfo& d : Modeler::devicesIn(document)) {
    if (!isMepDeviceKind(d.kind) || d.position.Z() < lowest || d.position.Z() >= nextFloor) continue;
    const auto [hw, hh] = draw::mepSymbolClear(d.kind);
    if (hw <= 0) continue;
    const gp_Pnt2d c = uv(d.position);
    view.blanks.push_back({gp_Pnt2d(c.X() - hw * unit, c.Y() - hh * unit), gp_Pnt2d(c.X() + hw * unit, c.Y() + hh * unit)});
  }
  // The legend names what this sheet is for (lane mep1, the coordinator 2026-12-18: 例題G の設備図の凡例が断熱材・筋かいの行
  // まで持って伸び、図の題に重なった): the services' symbols, the fixtures' marks and the runs' lines only; the plan's
  // building marks (columns, braces, insulation, fire equipment …) are not explained here (the 平面図 does), and the
  // insulation line (断熱ライン) is not drawn.
  for (auto it = view.symbols.begin(); it != view.symbols.end();) {
    const std::string& k = *it;
    const bool services = k.rfind("mep_mark:", 0) == 0 || k == "mep_runs" ||
                          (k.rfind("device:", 0) == 0 && !mepSystemOf(k.substr(7, k.find('|') - 7)).empty());
    it = services ? std::next(it) : view.symbols.erase(it);
  }
  view.hatchPatterns.clear();
  view.items.erase(std::remove_if(view.items.begin(), view.items.end(),
                                  [](const draw::Item& i) { return i.pen == draw::Pen::Insulation; }),
                   view.items.end());
  if (drawn == 0) view.notes.push_back("この階に衛生器具はありません");
}

// Lane refcompare5: the 衛生器具表 of the construction set.
draw::Table fixtureTable(const Document& document) {
  draw::Table t;
  t.title = kFixtureTableTitle;
  t.headers = {"種類", "製品（カタログ）", "品番", "付属品・色", "給湯", "数", "階・室", "水栓・給水の位置", "排水の位置"};
  std::map<ObjectId, FixtureInfo> placed;
  for (const FixtureInfo& f : fixturesIn(document)) placed[f.id] = f;
  using Key = std::tuple<std::size_t, std::string, std::string, std::string, bool>;
  std::map<Key, std::vector<FixturePlumbing>> rows;
  const auto& kinds = fixtureKinds();
  int noPart = 0, noPlace = 0, check = 0;
  std::set<std::string> sources;
  for (FixturePlumbing& f : fixturePlumbing(document)) {
    const auto order = static_cast<std::size_t>(std::find_if(kinds.begin(), kinds.end(), [&](const auto& k) { return k.first == f.kind; }) - kinds.begin());
    const FixtureInfo& info = placed[f.id];
    const FixtureDetails& d = f.details;
    const std::string part = !d.partNumber.empty() ? d.partNumber + (d.partForOther ? "（要確認）" : "")
                             : info.product && !info.product->model.empty() ? info.product->model + "（カタログ）" : std::string();
    noPart += part.empty();
    noPlace += !d.tap.side || !d.tap.back || !d.tap.height || !d.drain.side || !d.drain.back;
    check += d.partForOther || d.positionsForOther;
    if (!d.positionSource.empty()) sources.insert(d.positionSource);
    rows[{order, info.productId, part, d.accessories + (!d.accessories.empty() && d.partForOther ? "（要確認）" : ""), f.hot}].push_back(std::move(f));
  }
  for (const auto& [key, fixtures] : rows) {
    const auto& [order, product, part, accessories, hot] = key;
    const FixtureFamily* family = nullptr;
    const FixtureProduct* p = fixtureProduct(product, &family);
    std::vector<std::pair<std::string, int>> where;
    std::string taps, drains;
    for (const FixturePlumbing& f : fixtures) {
      const std::string at = f.level + (f.level.empty() || f.room.empty() ? "" : " ") + (f.room.empty() ? std::string(f.level.empty() ? "室 未入力" : "（室の外）") : f.room);
      const auto same = std::find_if(where.begin(), where.end(), [&](const auto& w) { return w.first == at; });
      if (same == where.end()) where.push_back({at, 1});
      else ++same->second;
      const std::string lead = fixtures.size() > 1 ? at + "：" : std::string(), look = f.details.positionsForOther ? "（要確認）" : "";
      const auto add = [&](std::string& to, const FixtureOutlet& o, bool height) {
        to += (to.empty() ? "" : "／") + lead + fixtureOutletText(o, height) + (o.empty() ? "" : look);
      };
      add(taps, f.details.tap, true);
      if (f.reheat || !f.details.reheat.empty()) taps += "、追焚きの口 " + fixtureOutletText(f.details.reheat, true) + (f.details.reheat.empty() ? "" : look);  // lane detailrest3
      add(drains, f.details.drain, false);
    }
    std::string places;
    for (const auto& [at, count] : where) places += (places.empty() ? "" : "、") + at + (count > 1 ? " " + std::to_string(count) + " 台" : "");
    t.rows.push_back({fixtures.front().label, p ? (family ? family->maker + " " : std::string()) + p->label : product + "（カタログに無い）",
                      part.empty() ? "未入力" : part, accessories.empty() ? "未入力" : accessories, hot ? "あり" : "給水だけ",
                      std::to_string(fixtures.size()), places, taps, drains});
  }
  if (t.rows.empty()) return t;
  t.notes.push_back("位置は mm。左右は器具に向かって、器具の芯から。背からは器具の背（壁側の面）から前へ。高さは床から。");
  if (noPart > 0) t.notes.push_back("未入力：品番 " + std::to_string(noPart) + " 台。");
  if (noPlace > 0) t.notes.push_back("未入力：水栓・排水の位置がそろっていない器具 " + std::to_string(noPlace) + " 台（器具の製品図・施工図による）。");
  if (check > 0) t.notes.push_back("要確認：製品を変える前に入れた品番・付属品・位置のままの器具 " + std::to_string(check) + " 台。");
  for (const std::string& s : sources) t.notes.push_back("位置の資料：" + s);
  t.notes.push_back("品番・付属品・位置は人が入れた値のまま。製品どうしの合い（水栓・排水金具・トラップ）は見ていない。");
  return t;
}

}  // namespace sbr::doc
