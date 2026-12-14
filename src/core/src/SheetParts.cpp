#include "sbr/doc/SheetParts.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cctype>
#include <map>
#include <set>
#include <tuple>

#include "sbr/doc/Document.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/draw/SheetCheck.h"

namespace sbr::doc {

namespace {

const std::string kCrowded = "部材符号が混み合っています";

std::string valueOf(const std::map<std::string, std::string>& outline, const char* key) {
  const auto it = outline.find(key);
  return it == outline.end() ? std::string() : projectOutlineText(key, it->second);
}

}  // namespace

draw::Table coverTable(const Document& document, const std::string& project, const std::string& date, std::size_t sheets,
                       const std::string& listNumber) {
  const auto outline = projectOutline(document);
  draw::Table t;
  t.title = "表紙";
  t.headers = {"項目", "内容"};
  const auto row = [&](const char* label, const std::string& value) { t.rows.push_back({label, value.empty() ? "未入力" : value}); };
  row("工事名", project.empty() ? valueOf(outline, "project_name") : project);
  row("建築主", valueOf(outline, "client"));
  std::string place = valueOf(outline, "address");
  if (const std::string residence = valueOf(outline, "residence"); !residence.empty())
    place += (place.empty() ? "" : "（住居表示 ") + residence + (place.empty() ? "" : "）");
  row("建築場所", place);
  std::string designer = designerOnDrawings(document);
  if (designer.empty()) designer = valueOf(outline, "designer");
  row("設計者", designer);
  row("図面", "図面リスト（" + listNumber + "）ほか 全 " + std::to_string(sheets) + " 枚");
  row("作成日", date);
  t.notes = coverNotes(document);  // docs/lanes/sheetnotes.md: 目的・凡例 (were the list's notes)
  return t;
}

Result<draw::Sheet> coverSheet(const Document& document, const draw::SheetSpec& spec, std::size_t sheets, const std::string& listNumber) {
  const draw::Table table = coverTable(document, spec.title.project, spec.title.date, sheets, listNumber);
  // The table's own items (drawn first, before the frame and the title block) are moved down under the heading.
  draw::SheetSpec bare = spec;
  bare.frame = false;
  const auto alone = draw::tableSheet(table, bare);
  if (!alone) return alone;
  auto made = draw::tableSheet(table, spec);
  if (!made) return made;
  draw::Sheet sheet = std::move(*made);
  const double s = sheet.scale;
  constexpr double kHeading = 42.0;  // paper mm above the table for the heading
  const std::size_t own = std::min(alone->items.size(), sheet.items.size());
  for (std::size_t k = 0; k < own; ++k) {
    draw::Item& i = sheet.items[k];
    for (gp_Pnt2d& p : i.points) p.SetY(p.Y() - kHeading * s);
    for (auto& hole : i.holes)
      for (gp_Pnt2d& p : hole) p.SetY(p.Y() - kHeading * s);
    i.centre.SetY(i.centre.Y() - kHeading * s);
    i.labelAnchor.SetY(i.labelAnchor.Y() - kHeading * s);
  }
  const auto words = [&](const std::string& text, double y, double height) {
    draw::Item w;
    w.kind = draw::Item::Kind::Text;
    w.pen = draw::Pen::Text;
    w.points = {gp_Pnt2d(sheet.paperWidth / 2 * s, y * s)};
    w.text = text;
    w.height = height;
    w.hAlign = 1;
    w.vAlign = 1;
    sheet.items.push_back(std::move(w));
  };
  const double top = sheet.paperHeight - 10.0;  // the frame's top
  words(table.rows.front()[1] == "未入力" ? std::string("（工事名 未入力）") : table.rows.front()[1], top - 14.0, 9.0);
  words("図面一式", top - 28.0, 6.0);
  // Whether it still fits (the table is short; a long one on a small paper).
  double lowest = sheet.paperHeight;
  for (std::size_t k = 0; k < own; ++k)
    for (const gp_Pnt2d& p : sheet.items[k].points) lowest = std::min(lowest, p.Y() / s);
  if (lowest < 10.0 + 4.0) {
    sheet.notes.push_back("表紙の表が紙の下にはみ出します。用紙を大きくしてください");
    sheet.overflows = true;
  }
  return sheet;
}

draw::Table memberMarkTable(draw::View& view) {
  draw::Table t;
  if (view.members.empty()) return t;
  t.title = "部材符号表（" + view.spec.title + "）";
  t.headers = {"符号", "断面 (mm)・間隔"};
  std::map<std::string, std::string> rows;  // symbol -> the rest; ordered as the symbols (letters, then number)
  std::vector<std::string> order;
  for (draw::View::MemberMark& m : view.members) {
    const std::size_t space = m.text.find(' ');
    if (space == std::string::npos) continue;  // a symbol only already
    std::string symbol = m.text.substr(0, space), rest = m.text.substr(space + 1);
    // 「R05 ほか 45×60 @448」: the symbol keeps its 「ほか」.
    const std::string others = "ほか";
    if (rest.rfind(others, 0) == 0) {
      symbol += others;
      rest = rest.substr(others.size());
      while (!rest.empty() && rest.front() == ' ') rest.erase(rest.begin());
    }
    // The same symbol with another section (not expected: take_off's marks are per section): told apart by the rest.
    std::string key = symbol;
    if (const auto it = rows.find(key); it != rows.end() && it->second != rest) key = symbol + "（" + rest + "）";
    if (!rows.count(key)) {
      rows[key] = rest;
      order.push_back(key);
    }
    m.text = symbol;
  }
  std::sort(order.begin(), order.end(), [](const std::string& a, const std::string& b) {
    const auto split = [](const std::string& s) {
      std::size_t i = 0;
      while (i < s.size() && std::isalpha(static_cast<unsigned char>(s[i]))) ++i;
      std::size_t j = i;
      while (j < s.size() && std::isdigit(static_cast<unsigned char>(s[j]))) ++j;
      return std::make_tuple(s.substr(0, i), j > i ? std::stoi(s.substr(i, j - i)) : 0, s.substr(j));
    };
    return split(a) < split(b);
  });
  for (const std::string& key : order) t.rows.push_back({key, rows.at(key)});
  t.notes = {"図の部材符号が通り芯の符号・寸法と重なるので、図には符号だけを書き、断面（幅×せい）と間隔（@）をこの表にまとめました。"};
  return t;
}

std::vector<FramingPart> framingParts(const Document& document, const draw::ViewSpec& spec, const draw::View& made, double scale,
                                      const std::string& paper) {
  std::vector<FramingPart> whole{{spec, "", "", ""}};
  if (paper == "auto") return whole;
  // As the set will lay it: its member marks as symbols (with their table on a sheet of its own) when they crowd.
  const auto fits = [&](const draw::View& given, const std::string& on) {
    std::optional<draw::View> shortened = given;
    std::vector<draw::Table> unused;
    memberMarksAsTable(shortened, unused, scale, on);
    const draw::View& view = *shortened;
    draw::SheetSpec probe;
    probe.scale = scale;
    probe.paper = on;
    probe.title.drawing = spec.title;
    const auto laid = draw::layoutSheet(view, probe);
    return laid && !laid->overflows;
  };
  if (fits(made, paper)) return whole;
  char scaleText[32];
  std::snprintf(scaleText, sizeof scaleText, "1:%.0f", scale);
  // The grid lines across each way (u: the X lines, v: the Y lines), with their names.
  std::vector<std::pair<double, std::string>> lines[2];
  for (const draw::GridMark& g : made.grids) {
    const bool upright = std::abs(g.direction.Y()) > std::abs(g.direction.X());
    lines[upright ? 0 : 1].push_back({upright ? g.point.X() : g.point.Y(), g.name});
  }
  for (auto& l : lines) {
    std::sort(l.begin(), l.end());
    l.erase(std::unique(l.begin(), l.end(), [](const auto& a, const auto& b) { return std::abs(a.first - b.first) < 1.0; }), l.end());
  }
  // A part reaches a little past its grid lines (the members on the line drawn in both, with their marks).
  constexpr double kPast = 300.0;
  const auto tryCut = [&](int axis, int count) -> std::vector<FramingPart> {
    const auto& l = lines[axis];
    if (static_cast<int>(l.size()) < count + 1) return {};
    const double lo = axis == 0 ? made.minU : made.minV, hi = axis == 0 ? made.maxU : made.maxV;
    // The cuts: the grid lines nearest the even divisions, inner ones only, each once.
    std::vector<std::size_t> at;
    for (int k = 1; k < count; ++k) {
      const double want = lo + (hi - lo) * k / count;
      std::size_t best = 0;
      for (std::size_t i = 1; i + 1 < l.size(); ++i)
        if (best == 0 || std::abs(l[i].first - want) < std::abs(l[best].first - want)) best = i;
      if (best == 0 || (!at.empty() && best <= at.back())) return {};
      at.push_back(best);
    }
    std::vector<FramingPart> parts;
    for (int k = 0; k < count; ++k) {
      const std::size_t a = k == 0 ? 0 : at[k - 1], b = k + 1 == count ? l.size() - 1 : at[k];
      // Within the members' own extent (and a little past it): the grid lines beyond the members this plan frames are
      // left out of a part (a 2階床伏図 smaller than the building's grid drew the whole grid on each part).
      const double from = k == 0 ? lo - kPast : l[a].first - kPast, to = k + 1 == count ? hi + kPast : l[b].first + kPast;
      const double olo = (axis == 0 ? made.minV : made.minU) - kPast, ohi = (axis == 0 ? made.maxV : made.maxU) + kPast;
      FramingPart part{spec, "", "", ""};
      part.spec.window = axis == 0 ? std::array<double, 4>{from, olo, to, ohi} : std::array<double, 4>{olo, from, ohi, to};
      // Its own name (the caption, the title block, its 部材符号表): which part of the plan it is.
      part.suffix = "（" + std::to_string(k + 1) + "/" + std::to_string(count) + "：" + l[a].second + "〜" + l[b].second + "）";
      part.spec.title = spec.title + part.suffix;
      const auto view = draw::makeView(document, part.spec);
      if (!view || !fits(*view, paper)) return {};
      parts.push_back(std::move(part));
    }
    std::string where;
    for (const std::size_t i : at) where += (where.empty() ? "" : "・") + l[i].second;
    for (FramingPart& part : parts)
      part.note = scaleText + std::string(" で ") + paper + " に入らないため、縮尺を下げずに " + where + " 通りで " +
                  std::to_string(count) + " つの区画に分けました（境の通りの部材は両方の紙に描いています）。";
    return parts;
  };
  // The longer way first (its parts the more even), two parts, then three, four.
  const int longer = made.maxU - made.minU >= made.maxV - made.minV ? 0 : 1;
  for (int count = 2; count <= 4; ++count)
    for (const int axis : {longer, 1 - longer})
      if (auto parts = tryCut(axis, count); !parts.empty()) return parts;
  // Not in four parts either: the whole on a larger paper.
  static const char* larger[] = {"A4", "A3", "A2", "A1"};
  bool past = false;
  for (const char* p : larger) {
    if (!past) {
      past = paper == p;
      continue;
    }
    if (fits(made, p)) {
      whole.front().paper = p;
      whole.front().note = scaleText + std::string(" で ") + paper + " に入らず、区画に分けても入らないため、縮尺を下げずに " + p +
                           " の紙にしました。";
      return whole;
    }
  }
  // Not on A1 either: as before (the set makes it smaller), and the sheet says so.
  whole.front().note = scaleText + std::string(" では区画に分けても A1 にも入らないため、縮尺を下げました（縮尺は図の名前の横）。");
  return whole;
}

bool memberMarksAsTable(std::optional<draw::View>& made, std::vector<draw::Table>& beside, double scale, const std::string& paper) {
  if (!made || made->members.empty()) return false;
  draw::SheetSpec probe;
  probe.scale = scale;
  probe.paper = paper;
  probe.title.drawing = made->spec.title;
  auto laid = draw::layoutSheet(*made, probe);
  // As the set lays it: on a fixed paper, at the next smaller scale while it does not fit (docs/378).
  for (double step : {1.5, 2.0, 3.0}) {
    if (paper == "auto" || !laid || !laid->overflows) break;
    probe.scale = scale * step;
    laid = draw::layoutSheet(*made, probe);
  }
  if (!laid) return false;
  // Crowded: the layout says so, or a mark is written on other words (the grid's marks, a dimension's value) or a
  // line through it (the last places tried keep clear of the other marks only).
  std::set<std::string> marks;
  for (const draw::View::MemberMark& m : made->members) marks.insert(m.text);
  bool crowded = std::any_of(laid->notes.begin(), laid->notes.end(), [](const std::string& n) { return n.rfind(kCrowded, 0) == 0; });
  for (const draw::SheetFinding& f : draw::checkSheet(*laid, 500))
    crowded = crowded || ((f.kind == "text_on_text" || f.kind == "line_through_text") && (marks.count(f.text) || marks.count(f.other)));
  if (!crowded) return false;
  draw::Table table = memberMarkTable(*made);
  if (table.rows.empty()) return false;
  made->calculationNotes.push_back("部材符号の断面・間隔は「" + table.title + "」に書きました。");
  beside.push_back(std::move(table));
  return true;
}

}  // namespace sbr::doc
