#include "sbr/doc/JointDetails.h"
#include "sbr/doc/OtherColumns.h"  // lane housefix2

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "sbr/ConstructionQuantity.h"
#include "sbr/ConstructionWall.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/Document.h"
#include "JointFigures.h"
#include "PrecutTables.h"

namespace sbr::doc {
namespace {

using draw::Item;
using draw::Pen;
using json = nlohmann::json;

struct Section {
  double w = 0, d = 0;
};

// "120×240" (width × depth, as the take-off writes it).
std::optional<Section> parseSection(const std::string& text) {
  const std::string times = "×";
  const auto at = text.find(times);
  if (at == std::string::npos) return std::nullopt;
  char* end = nullptr;
  const double w = std::strtod(text.c_str(), &end);
  const double d = std::strtod(text.c_str() + at + times.size(), &end);
  if (!(w > 0 && d > 0)) return std::nullopt;
  return Section{w, d};
}

std::string mm(double v) {
  char text[32];
  std::snprintf(text, sizeof text, "%.0f", v);
  return text;
}

struct Figures {
  draw::View view;
  gp_Pnt2d P(double u, double v) const { return gp_Pnt2d(ox + u, oy + v); }
  double ox = 0, oy = 0;
  void box(Pen pen, double u0, double v0, double u1, double v1) {
    Item i;
    i.kind = Item::Kind::Polyline;
    i.pen = pen;
    i.closed = true;
    i.points = {P(u0, v0), P(u1, v0), P(u1, v1), P(u0, v1)};
    view.items.push_back(std::move(i));
  }
  void cut(std::vector<gp_Pnt2d> loop) {  // a cut part, filled (local coordinates already moved)
    Item fill;
    fill.kind = Item::Kind::Fill;
    fill.pen = Pen::Fill;
    fill.points = loop;
    view.items.push_back(fill);
    Item outline;
    outline.kind = Item::Kind::Polyline;
    outline.pen = Pen::Cut;
    outline.closed = true;
    outline.points = std::move(loop);
    view.items.push_back(std::move(outline));
  }
  void cutBox(double u0, double v0, double u1, double v1) { cut({P(u0, v0), P(u1, v0), P(u1, v1), P(u0, v1)}); }
  void timberCut(double u0, double v0, double u1, double v1) {  // 構造材の断面 (a box with its cross)
    box(Pen::Cut, u0, v0, u1, v1);
    line(Pen::Visible, u0, v0, u1, v1);
    line(Pen::Visible, u1, v0, u0, v1);
  }
  void line(Pen pen, double u0, double v0, double u1, double v1) {
    Item l;
    l.kind = Item::Kind::Line;
    l.pen = pen;
    l.points = {P(u0, v0), P(u1, v1)};
    view.items.push_back(std::move(l));
  }
  void circle(Pen pen, double u, double v, double r) {
    Item c;
    c.kind = Item::Kind::Arc;
    c.pen = pen;
    c.centre = P(u, v);
    c.radius = r;
    c.sweep = 2 * std::acos(-1.0);
    view.items.push_back(std::move(c));
  }
  void text(double u, double v, const std::string& words, double height = 2.5, int hAlign = 0) {
    Item t;
    t.kind = Item::Kind::Text;
    t.pen = Pen::Text;
    t.text = words;
    t.height = height;
    t.hAlign = hAlign;
    t.vAlign = 1;
    t.points = {P(u, v)};
    view.items.push_back(std::move(t));
  }
  // A leader from a part to its words, written left-aligned at the leader's end.
  void label(double u, double v, double tu, double tv, const std::string& words) {
    // Lane structdraw (C-7): words to the left of their part end at the leader (right-aligned); the leader's end was left
    // as a dot before words written rightwards from it (「･柱」).
    if (tu < u) {
      line(Pen::Text, u, v, tu + 20, tv);
      text(tu, tv, words, 2.5, 2);
      return;
    }
    line(Pen::Text, u, v, tu - 20, tv);
    text(tu, tv, words);
  }
  void dim(double u0, double v0, double u1, double v1, double du, double dv) {
    view.dimensions.push_back({P(u0, v0), P(u1, v1), gp_Vec2d(du, dv), mm(std::hypot(u1 - u0, v1 - v0))});
  }
  // The figure's title and its lines of notes under it (from v = top down).
  void caption(double u, double v, const std::string& title, const std::vector<std::string>& lines) {
    text(u, v, title, 3.5);
    double at = v - 110;
    for (const auto& l : lines) {
      text(u, at, l);
      at -= 85;
    }
  }
};

// Lane structdraw (C-7): the hardware of the marks, by their abbreviations (告示1460号 表三 as the N value calculation
// names them: CP-L, VP, HD-B20 ...).
std::string hardwareOf(const std::map<std::string, int>& marks) {
  std::string s;
  for (const auto& j : construction::jointMethods())
    if (marks.count(j.mark)) s += (s.empty() ? "" : "・") + j.abbreviation;
  return s.empty() ? std::string("金物") : s;
}

std::string joinMarks(const std::map<std::string, int>& marks) {
  std::string s;
  for (const auto& [mark, n] : marks) s += (s.empty() ? "" : "、") + mark + " " + std::to_string(n);
  return s;
}

}  // namespace

std::vector<draw::View> jointDetailViews(const Document& document, bool forWork) {
  // What the frame holds: hardware parts by kind, members' sections by role, the sill joints' offset.
  static const std::set<std::string> hardwareKinds{"anchor_bolt", "beam_end_plate", "brace_plate", "column_connection",
                                                   "floor_post", "joint"};
  std::map<std::string, int> counts;
  int sillJoints = 0;
  for (const Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || !hardwareKinds.count(kind->second)) continue;
    ++counts[kind->second];
    const auto key = o.attributes.find("frame_key");
    if (kind->second == "joint" && key != o.attributes.end() && key->second.rfind("sill/", 0) == 0) ++sillJoints;
  }
  if (counts.empty()) return {};
  std::map<std::string, Section> sections;
  if (const auto made = construction::takeOff(document)) {
    const json report = json::parse(*made, nullptr, false);
    if (report.is_object())
      for (const auto& row : report.value("rows", json::array())) {
        const std::string role = row.value("role", std::string());
        if (sections.count(role)) continue;
        if (const auto s = parseSection(row.value("section", std::string()))) sections[role] = *s;
      }
  }
  const auto section = [&](std::initializer_list<const char*> roles, Section fallback, bool* known = nullptr) {
    for (const char* r : roles)
      if (sections.count(r)) {
        if (known) *known = true;
        return sections.at(r);
      }
    if (known) *known = false;
    return fallback;
  };
  bool knownSill = false, knownColumn = false, knownBeam = false, knownBrace = false, knownGirder = false;
  const Section sill = section({"sill"}, {120, 120}, &knownSill);
  const Section column = section({"column", "through_column"}, {120, 120}, &knownColumn);
  const Section beam = section({"rim_beam", "eave_beam", "floor_beam"}, {120, 240}, &knownBeam);
  // (lane drawpolish4: a house of one storey has no 床梁: its 小屋梁 on its 桁, not a size of nothing in it)
  Section girder = section({"floor_beam", "rim_beam", "roof_beam", "eave_beam"}, {120, 240}, &knownGirder);
  // Lane structdraw (C-7): the beam's end on a member at least as deep (the 小梁 120×150 drawn under a 120×240 beam read
  // upside down): the deeper of the two carries the other.
  Section endBeam = section({"floor_beam", "rim_beam", "roof_beam", "eave_beam"}, {120, 240});
  {
    const Section rim = section({"rim_beam", "eave_beam", "floor_beam"}, {120, 240});
    girder = rim.d >= endBeam.d ? rim : endBeam;
    if (rim.d < endBeam.d) endBeam = rim;
  }
  const Section brace = section({"brace"}, {45, 90}, &knownBrace);
  double jointOffset = 150;
  for (const Object& o : document.objects())
    if (const auto* g = std::get_if<GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) {
      const json m = json::parse(g->constructionFrame, nullptr, false);
      if (m.is_object() && m.contains("inputs") && m.at("inputs").is_object() && m.at("inputs").contains("sill_joint_offset_mm") &&
          m.at("inputs").at("sill_joint_offset_mm").is_number())
        jointOffset = m.at("inputs").at("sill_joint_offset_mm").get<double>();
      break;
    }
  // The N-value joint marks at the heads and feet.
  std::map<std::string, int> heads, feet;
  std::map<std::string, std::vector<std::string>> headPlaces, footPlaces;  // lane jointdraw1
  int open = 0;
  if (const auto made = construction::columnNValues(document)) {
    const json n = json::parse(*made, nullptr, false);
    if (n.is_object())
      for (const auto& c : n.value("columns", json::array())) {
        if (c.value("status", std::string()) != "evaluated") {
          ++open;
          continue;
        }
        for (auto [at, into] : {std::pair{"head", &heads}, std::pair{"foot", &feet}}) {
          const std::string mark = c.value(at, std::string());
          if (mark.size() > 2 && mark.front() == '(') {
            ++(*into)[mark];
            const json place = c.value("at", json::array());
            if (place.size() == 2)
              (into == &heads ? headPlaces : footPlaces)[mark].push_back(c.value("floor", std::string()) + " " +
                                                                         gridPlace(document, place[0].get<double>(), place[1].get<double>()));
          }
        }
      }
  }
  const auto holdDown = [](const std::map<std::string, int>& marks) {
    std::map<std::string, int> out;
    for (const auto& [mark, n] : marks)
      if (mark == "(へ)" || mark == "(と)" || mark == "(ち)" || mark == "(り)" || mark == "(ぬ)") out[mark] = n;
    return out;
  };
  const auto other = [](const std::map<std::string, int>& marks) {
    std::map<std::string, int> out;
    for (const auto& [mark, n] : marks)
      if (!(mark == "(へ)" || mark == "(と)" || mark == "(ち)" || mark == "(り)" || mark == "(ぬ)")) out[mark] = n;
    return out;
  };
  const StructuralSpecs specs = structuralSpecsOf(document);
  const auto count = [&](const char* kind) { return counts.count(kind) ? counts.at(kind) : 0; };
  const std::string sizeNote = std::string("断面はモデルの部材") + (knownSill && knownColumn ? "" : "（無い物は 120 角で描いた）");

  // Two sheets, each within A3 at 1:20 (the paper of the permit set, docs/375): the columns' ends; the brace end,
  // the sill joint and the beam end. 構造詳細図 by name: the intake check (docs/286) looks for the drawing by it.
  std::vector<draw::View> pages;
  // Lane jointdraw1: in the construction set, the way of joining used most drawn with its hardware at 1:10 (the samples: a hold-down's foot, a strap's
  // head; the other ways are still in the figures below).
  if (forWork) {
    JointFigureInput in;
    in.sillW = sill.w, in.sillD = sill.d, in.columnW = column.w, in.beamW = beam.w, in.beamD = beam.d;
    in.sillKnown = knownSill, in.columnKnown = knownColumn, in.beamKnown = knownBeam;
    for (const Object& root : document.objects()) {
      const auto stored = root.attributes.find("foundation_plan");
      if (stored == root.attributes.end()) continue;
      const json manifest = json::parse(stored->second, nullptr, false);
      if (!manifest.is_object() || !manifest.contains("inputs") || manifest.at("inputs").value("type", std::string("strip")) == "pads") continue;
      in.foundation = manifest.at("inputs");
      in.packing = in.foundation.value("packing_mm", 20.0);
      break;
    }
    const std::string vent = structuralSpecsOf(document).underfloorVent;
    in.packingName = vent == "airtight" ? "気密パッキン" : vent == "packing" ? "基礎パッキン（換気）" : "基礎パッキン";
    const auto most = [&](const std::map<std::string, std::vector<std::string>>& of, const std::function<bool(const std::string&)>& is) {
      JointUse use;
      for (const auto& method : construction::jointMethods())
        if (const auto it = of.find(method.mark); it != of.end() && is(method.mark) && it->second.size() > use.places.size())
          use = {method.mark, method.name, method.abbreviation, it->second};
      return use;
    };
    const auto sheet = [&](draw::View view, const std::string& title, double scale) {
      view.spec.title = title;
      view.spec.paperScale = scale;
      pages.push_back(std::move(view));
    };
    int number = 0;
    if (const JointUse use = most(footPlaces, [](const std::string& m) { return holdDownBolts(m) > 0; }); !use.places.empty())
      sheet(holdDownFootFigure(in, use, ++number), "構造詳細図（柱脚の納まり）", kJointScale);
    if (const JointUse use = most(headPlaces, strapMark); !use.places.empty()) sheet(strapHeadFigure(in, use, ++number), "構造詳細図（柱頭の納まり）", kHeadScale);
  }
  Figures f;
  const auto begin = [&](const std::string& title) {
    f.view = draw::View{};
    f.view.spec.kind = draw::ViewKind::Section;
    f.view.spec.title = title;
  };
  const auto finish = [&] {
    f.view.calculationNotes.push_back(
        "継手・仕口・金物の形は記号です。製品（Zマーク金物等）は選んでいません。接合方法の記号と数は、"
        "柱頭柱脚金物算定表（N値計算、告示1460号 表三）と架構の部品から。" + sizeNote + "。");
    if (const std::string others = otherColumnNote(document); !others.empty()) f.view.calculationNotes.push_back(others);  // lane housefix2
    f.view.calculationNotes.push_back("数と位置は、接合金物の一覧・基礎・土台伏図・柱頭柱脚金物算定平面図と同じモデルによります。");
    pages.push_back(std::move(f.view));
  };
  begin("構造詳細図（柱脚・柱頭の仕口・金物）");
  const double rowTop = 0;

  // 1. 柱脚：the column on the sill on the foundation (elevation along the sill).
  f.ox = 0;
  f.oy = rowTop;
  {
    const double stemTop = 0, stemShown = 400, half = 750;
    f.cutBox(-half, stemTop - stemShown, half, stemTop);
    f.box(Pen::Visible, -half, 0, half, sill.d);
    f.box(Pen::Visible, -column.w / 2, sill.d, column.w / 2, sill.d + 1000);
    f.box(Pen::Hidden, -15, sill.d - std::min(60.0, sill.d * 0.5), 15, sill.d);  // ほぞ（記号）
    const double bolt = 200;  // from the column's middle, on every set (docs/406 その 30), as the model's bolts
    f.line(Pen::Hidden, bolt, stemTop - 330, bolt, sill.d + 40);
    f.line(Pen::Visible, bolt - 30, sill.d + 10, bolt + 30, sill.d + 10);  // 座金（記号）
    f.dim(0.0, sill.d + 1000, bolt, sill.d + 1000, 0, 120);
    const bool hold = !holdDown(feet).empty();
    if (hold) {
      f.box(Pen::Visible, -column.w / 2 - 8, sill.d + 60, -column.w / 2, sill.d + 460);
      f.line(Pen::Hidden, -column.w / 2 - 40, stemTop - 330, -column.w / 2 - 40, sill.d + 100);
      f.label(-column.w / 2 - 8, sill.d + 400, -half - 1100, sill.d + 400, "引き寄せ金物 " + hardwareOf(holdDown(feet)));
      f.label(-column.w / 2 - 40, stemTop - 250, -half - 1100, stemTop - 250, "ホールダウン用アンカーボルト");
    }
    f.label(bolt, stemTop - 200, half + 150, stemTop - 200, "アンカーボルト");
    f.label(half - 100, sill.d / 2, half + 150, sill.d / 2 + 60, "土台 " + mm(sill.w) + "×" + mm(sill.d));
    const Section through = section({"through_column"}, column);
    f.label(column.w / 2, sill.d + 800, half + 150, sill.d + 800,
            "柱 " + mm(column.w) + "×" + mm(column.w) + (forWork && std::abs(through.w - column.w) > 0.5 ? "（通し柱 " + mm(through.w) + "×" + mm(through.w) + "）" : ""));
    f.label(0, stemTop - 100, -half - 1100, stemTop - 100, "基礎（立上り）");
    std::vector<std::string> lines{"N値の接合方法（柱脚）：" + (feet.empty() ? std::string("求めた柱なし") : joinMarks(feet))};
    lines.push_back("アンカーボルトは柱の芯から 200（国交省マニュアル 図3-41）");
    // Lane sheeteyes2 (例題F: 20 feet of (に) said to be かど金物 here, 羽子板ボルト on the table): each mark's own method.
    if (hold) lines.push_back("(へ)〜(ぬ)：引き寄せ金物（同等以上）");
    for (const auto& method : construction::jointMethods())
      if (const auto it = feet.find(method.mark); it != feet.end() && it->second > 0 && other(feet).count(method.mark))
        lines.push_back(std::string(method.mark) + "：" + method.name + "（同等以上）");
    f.caption(-half - 1100, stemTop - stemShown - 250, "1 柱脚（土台・基礎）", lines);
  }

  // 2. 柱頭：the column under a horizontal member.
  f.ox = 3300;
  f.oy = rowTop;
  {
    const double half = 750, top = 1100;
    f.box(Pen::Visible, -half, top - beam.d, half, top);
    f.box(Pen::Visible, -column.w / 2, top - beam.d - 1000, column.w / 2, top - beam.d);
    f.box(Pen::Hidden, -15, top - beam.d, 15, top - beam.d + std::min(90.0, beam.d * 0.5));  // ほぞ（記号）
    const auto marks = other(heads);
    if (!heads.empty()) f.box(Pen::Visible, column.w / 2, top - beam.d - 300, column.w / 2 + 8, top - 40);  // 金物（記号）
    f.label(half - 100, top - beam.d / 2, half + 150, top - beam.d / 2, "横架材 " + mm(beam.w) + "×" + mm(beam.d));
    f.label(-column.w / 2, top - beam.d - 600, half + 150, top - beam.d - 600, "柱");
    if (!heads.empty())
      f.label(column.w / 2 + 8, top - beam.d - 200, half + 150, top - beam.d - 300, "柱頭金物 " + hardwareOf(heads));
    std::vector<std::string> lines{"N値の接合方法（柱頭）：" + (heads.empty() ? std::string("求めた柱なし") : joinMarks(heads))};
    if (open > 0) lines.push_back("N値を求められない柱 " + std::to_string(open) + "（柱頭柱脚金物算定表）");
    f.caption(-half, top - beam.d - 1000 - 250, "2 柱頭（横架材）", lines);
  }

  finish();
  begin("構造詳細図（筋かい・継手・梁端）");

  // 3. 筋かいの端：a brace at the foot of a column, on the sill.
  f.ox = 0;
  f.oy = 1600;
  {
    f.box(Pen::Visible, -400, -sill.d, 1300, 0);
    f.box(Pen::Visible, -column.w, 0, 0, 1100);
    // The brace up from the corner, at the angle of one bay (910) under a storey (2,730): a symbol of the slope.
    const double ang = std::atan2(2730.0, 910.0);
    const gp_Vec2d along(std::cos(ang), std::sin(ang)), across(-std::sin(ang), std::cos(ang));
    const double len = 1050;
    const gp_Vec2d w = across * (brace.d / 2);
    const gp_Pnt2d a(0 + brace.d / 2 / std::sin(ang), 0), b = a.Translated(along * len);
    // Lane structdraw (C-7): the brace's end cut at the sill's top and the column's face (it lay over both), as it is fitted
    // (the band from before the corner, kept where u >= 0 and v >= 0).
    std::vector<gp_Pnt2d> band{a.Translated(-along * 400 - w), a.Translated(-along * 400 + w), b.Translated(w), b.Translated(-w)};
    for (int side = 0; side < 2; ++side) {
      std::vector<gp_Pnt2d> kept;
      const auto in = [&](const gp_Pnt2d& p) { return side == 0 ? p.X() >= 0 : p.Y() >= 0; };
      for (std::size_t k = 0; k < band.size(); ++k) {
        const gp_Pnt2d& p = band[k];
        const gp_Pnt2d& q = band[(k + 1) % band.size()];
        if (in(p)) kept.push_back(p);
        if (in(p) != in(q)) {
          const double t = side == 0 ? p.X() / (p.X() - q.X()) : p.Y() / (p.Y() - q.Y());
          kept.emplace_back(p.X() + (q.X() - p.X()) * t, p.Y() + (q.Y() - p.Y()) * t);
        }
      }
      band = std::move(kept);
    }
    Item br;
    br.kind = Item::Kind::Polyline;
    br.pen = Pen::Visible;
    br.closed = true;
    for (const gp_Pnt2d& p : band) br.points.push_back(f.P(p.X(), p.Y()));
    f.view.items.push_back(br);
    if (count("brace_plate") > 0) f.box(Pen::Visible, 0, 0, 160, 260);  // 筋かい端金物
    f.label(160, 200, 700, 300, "筋かい端金物（筋かいプレート等）");
    f.label(b.X() * 0.7, b.Y() * 0.7, 700, 900, "筋かい " + mm(brace.w) + "×" + mm(brace.d));
    f.label(-column.w / 2, 950, 700, 1050, "柱");
    f.label(1100, -sill.d / 2, 1450, -sill.d / 2, "土台");
    f.caption(-400, -sill.d - 250, "3 筋かいの端",
              {"筋かい端金物 " + std::to_string(count("brace_plate")) + " か所（製品未選定）",
               "筋かいの勾配は記号（1 層の例。実際の幅と高さはその階の筋かいによる）"});
  }

  // 4. 土台の継手（plan）: a column jointOffset before the joint, the anchor bolt 200 past it on the upper piece.
  f.ox = 0;
  f.oy = 0;
  {
    const double half = 1100;
    f.box(Pen::Visible, -half, -sill.w / 2, 0, sill.w / 2);
    f.box(Pen::Visible, 0, -sill.w / 2, half, sill.w / 2);
    // The joint: a step across (a symbol, not the joint's kind).
    f.line(Pen::Cut, 0, -sill.w / 2, 0, sill.w / 2);
    f.line(Pen::Visible, -60, -sill.w / 6, 0, -sill.w / 6);
    f.line(Pen::Visible, -60, sill.w / 6, 0, sill.w / 6);
    f.line(Pen::Visible, -60, -sill.w / 6, -60, sill.w / 6);
    f.timberCut(-jointOffset - column.w / 2, -column.w / 2, -jointOffset + column.w / 2, column.w / 2);
    f.circle(Pen::Cut, 200, 0, 20);
    f.dim(-jointOffset, sill.w / 2, 0, sill.w / 2, 0, 200);
    f.dim(0, sill.w / 2, 200, sill.w / 2, 0, 200);
    f.label(200, -15, 500, -sill.w / 2 - 200, "アンカーボルト（上木側）");
    f.label(0, -sill.w / 2, -300, -sill.w / 2 - 350, "継手");
    f.label(-jointOffset, column.w / 2, -jointOffset - 500, sill.w / 2 + 330, "柱");
    f.caption(-half, -sill.w / 2 - 600, "4 土台の継手（平面）",
              {"継手 " + std::to_string(sillJoints) + " か所。形：" +
                   (specs.joints.empty() ? std::string("仕様未選定（図の段は記号）") : specs.joints),
               "柱から " + mm(jointOffset) + " 先で継ぎ、上木側の継手から 200 にアンカーボルト",
               "（国交省マニュアル 図3-41）"});  // lane sectab: no record number on the paper
  }

  // 5. 梁端（plan）: a beam ending on a girder, with its end hardware.
  f.ox = 2900;
  f.oy = 1600;
  {
    const double half = 900;
    f.box(Pen::Visible, -half, -girder.w / 2, half, girder.w / 2);
    f.box(Pen::Visible, -endBeam.w / 2, girder.w / 2, endBeam.w / 2, girder.w / 2 + 800);
    if (count("beam_end_plate") > 0) {
      f.box(Pen::Visible, endBeam.w / 2, -girder.w / 2 + 20, endBeam.w / 2 + 8, girder.w / 2 + 350);  // 梁端金物
      f.circle(Pen::Visible, endBeam.w / 2 + 4, girder.w / 2 + 250, 8);
    }
    f.label(endBeam.w / 2 + 8, girder.w / 2 + 200, 500, girder.w / 2 + 500, "梁端金物（羽子板ボルト等）");
    f.label(half - 100, 0, half + 150, 0, "受け材 " + (knownGirder ? mm(girder.w) + "×" + mm(girder.d) : std::string("（断面 未入力）")));
    f.label(0, girder.w / 2 + 700, 500, girder.w / 2 + 800, "梁 " + (knownGirder ? mm(endBeam.w) + "×" + mm(endBeam.d) : std::string("（断面 未入力）")));
    f.caption(-half, -girder.w / 2 - 300, "5 梁端（平面）",
              {"梁端金物 " + std::to_string(count("beam_end_plate")) + " か所（製品未選定）",
               "継手・仕口の構造方法：" + (specs.joints.empty() ? std::string("未入力（構造の仕様）") : specs.joints)});
  }

  finish();
  return pages;
}

}  // namespace sbr::doc
