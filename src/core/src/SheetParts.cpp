#include "WorkMarks.h"
#include "PrecutTables.h"  // lane housefix1
#include "sbr/ConstructionRoofParts.h"  // lane roofux1fix
#include "sbr/doc/SheetParts.h"

#include <Bnd_Box.hxx>
#include <gp_Pnt.hxx>
#include <gp_Trsf.hxx>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <optional>
#include <variant>

#include <nlohmann/json.hpp>
#include <map>
#include <set>
#include <tuple>

#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"  // lane houses7: voidRooms
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/doc/ConstructionSet.h"  // lane ceiling1
#include "sbr/doc/SubmissionSet.h"  // lane sheets3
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
  // Lane draftfix2 (製図レビュー A-15, 製図の慣行): the project at a glance, as covers write it: its use, zoning, structure and
  // storeys, and the areas, the same words as the 計画概要 (its rows, by their names).
  {
    const draw::Table outlineTable = scheduleTable(document, 10);
    for (const char* label : {"主要用途", "防火地域", "用途地域・高度地区・風致", "構造", "階数", "敷地面積", "建築面積", "延べ面積",
                              "建蔽率／容積率（計画と指定）", "最高の高さ・軒の高さ"})
      for (const auto& r : outlineTable.rows)
        if (r.size() >= 2 && r[0] == label) {
          t.rows.push_back({r[0], r[1]});
          break;
        }
  }
  row("図面", "図面リスト（" + listNumber + "）ほか 全 " + std::to_string(sheets) + " 枚");
  row("作成日", date);
  t.notes = coverNotes(document);  // docs/lanes/sheetnotes.md: 目的・凡例 (were the list's notes)
  return t;
}

Result<draw::Sheet> coverSheet(const Document& document, const draw::SheetSpec& spec, std::size_t sheets, const std::string& listNumber,
                               const std::string& heading) {
  draw::Table table = coverTable(document, spec.title.project, spec.title.date, sheets, listNumber);
  // Lane sheets3 (製図レビュー3 S-6): the application set's cover says its words as its sheets do (its legend 「範囲内」).
  if (spec.forSubmission) {
    for (auto& row : table.rows)
      for (auto& cell : row) cell = asSubmittedCalculation(cell, table.leftOutWords);
    for (auto& note : table.notes) note = asSubmittedCalculation(note, table.leftOutWords);
  }
  if (heading == coverPurposeWords(kConstructionPurpose)) asConstructionCover(table);  // lane ceiling1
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
  double lowest = sheet.paperHeight, left = sheet.paperWidth, right = 0.0;
  for (std::size_t k = 0; k < own; ++k) {
    const draw::Item& i = sheet.items[k];
    // A word's length on paper: full-width characters as wide as high, the others 0.6 (as the drawings reckon it).
    double words = 0.0;
    if (i.kind == draw::Item::Kind::Text)
      for (std::size_t c = 0; c < i.text.size();) {
        const unsigned char b = static_cast<unsigned char>(i.text[c]);
        const std::size_t n = b >= 0xF0 ? 4 : b >= 0xE0 ? 3 : b >= 0xC0 ? 2 : 1;
        words += (n == 1 ? 0.6 : 1.0) * i.height;
        c += n;
      }
    for (const gp_Pnt2d& p : i.points) {
      lowest = std::min(lowest, p.Y() / s);
      left = std::min(left, p.X() / s);
      right = std::max(right, p.X() / s + words);
    }
  }
  // Lane sheets3 (製図レビュー3 A-15): the name, the heading and the table in the middle of the paper (the table sat at the
  // top left, the right half and the bottom of the cover empty): across, under the name; down, halfway to the title block
  // (bottom right, 32 mm and a margin), which it stays above.
  const double room = lowest - (10.0 + 32.0 + 8.0);
  const double down = room > 10.0 ? room / 2 : 0.0;
  const double across = right > left ? std::clamp(sheet.paperWidth / 2 - (left + right) / 2, 0.0,
                                                  std::max(0.0, sheet.paperWidth - 15.0 - right)) : 0.0;
  if (down > 0 || across > 0) {
    for (std::size_t k = 0; k < own; ++k) {
      draw::Item& i = sheet.items[k];
      const gp_Vec2d by(across * s, -down * s);
      for (gp_Pnt2d& p : i.points) p.Translate(by);
      for (auto& hole : i.holes)
        for (gp_Pnt2d& p : hole) p.Translate(by);
      i.centre.Translate(by);
      i.labelAnchor.Translate(by);
    }
    lowest -= down;
  }
  words(table.rows.front()[1] == "未入力" ? std::string("（工事名 未入力）") : table.rows.front()[1], top - 14.0 - down, 9.0);
  words(heading, top - 28.0 - down, 6.0);
  // Whether it still fits (the table is short; a long one on a small paper).
  if (lowest < 10.0 + 4.0) {
    sheet.notes.push_back("表紙の表が紙の下にはみ出します。用紙を大きくします");
    sheet.overflows = true;
  }
  return sheet;
}

draw::Table memberMarkTable(draw::View& view) {
  draw::Table t;
  const bool plain = !view.parts.empty();  // lane plainframe1: a 伏図 or a 軸組図: its words are its own
  if (view.members.empty() && !plain) return t;
  t.title = "部材符号表（" + view.spec.title + "）";
  // Lane drawlabels (docs/453 D-19): a row per symbol with its name and material (樹種等) as framing drawings' 部材符号表
  // have them; the pitch (@) in a column of its own, so a symbol marked once as a row (「S08 30×105 @910」) and once
  // alone (「S08 30×105」) is one row, not two.
  // Lane structdraw (C-2): the marks of one section differ by their length: the lengths and the count say how; the grade
  // given beside the material (樹種・等級).
  t.headers = {"符号", "名称", "断面 (mm)", "長さ (mm)", "本数", "樹種等", "等級", "間隔"};
  struct Row {
    std::string name, section, material, lengths, grade;
    int count = 0;
    std::vector<std::string> pitches;
  };
  std::map<std::string, Row> rows;  // symbol -> its row; ordered as the symbols (letters, then number)
  std::vector<std::string> order;
  bool noMaterial = false, noPartMaterial = false, beamDepths = false, spaced = false;
  for (draw::View::MemberMark& m : plain ? view.parts : view.members) {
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
    std::string inARow;  // lane sitefix2
    if (const std::size_t at = rest.find(kInARow); at != std::string::npos) inARow = rest.substr(at), rest = rest.substr(0, at);
    std::string pitch;
    if (const std::size_t at = rest.find(" @"); at != std::string::npos) {
      pitch = rest.substr(at + 1);
      rest = rest.substr(0, at);
    }
    // The same symbol with another section (not expected: take_off's marks are per section): told apart by the section.
    std::string key = symbol;
    if (const auto it = rows.find(key); it != rows.end() && it->second.section != rest) key = symbol + "（" + rest + "）";
    auto [it, fresh] = rows.try_emplace(key, Row{m.name, rest, m.material, m.lengths, m.grade, m.count, {}});
    if (fresh) order.push_back(key);
    if (pitch.empty() && m.spacing > 0.0) pitch = "@" + draw::placing::tenths(m.spacing);  // lane housefix1
    spaced = spaced || m.spacing > 0.0;
    if (!pitch.empty() && std::find(it->second.pitches.begin(), it->second.pitches.end(), pitch) == it->second.pitches.end())
      it->second.pitches.push_back(pitch);
    if (m.material.empty()) (construction::materialWithPart(m.role) ? noPartMaterial : noMaterial) = true;  // lane roofux1fix
    m.text = symbol;
    // Lane structdraw (A-3): on a 伏図 a beam's depth by its mark (「G06 240」), as precut plans write it: the 架構 read
    // without the table.
    static const std::set<std::string> kBeams = {"floor_beam", "rim_beam", "eave_beam", "roof_beam", "sloped_beam", "ridge"};
    if ((view.spec.kind == draw::ViewKind::Plan || view.spec.kind == draw::ViewKind::Section) && kBeams.count(m.role)) {  // C-3
      const std::string times = "×";
      if (const std::size_t x = rest.find(times); x != std::string::npos) {
        std::string depth = rest.substr(x + times.size());
        if (const std::size_t sp = depth.find(' '); sp != std::string::npos) depth = depth.substr(0, sp);
        if (!depth.empty() && std::isdigit(static_cast<unsigned char>(depth.front()))) {
          m.text += " " + depth;
          beamDepths = true;
        }
      }
    }
    m.text += inARow;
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
  for (const std::string& key : order) {
    const Row& r = rows.at(key);
    std::string pitches;
    for (const std::string& p : r.pitches) pitches += (pitches.empty() ? "" : "・") + p;
    t.rows.push_back({key, r.name, r.section, r.lengths, r.count > 0 ? std::to_string(r.count) : std::string(),
                      r.material.empty() ? "未入力" : r.material, r.grade.empty() ? "未入力" : r.grade, pitches});
  }
  if (plain) {
    for (auto& row : t.rows)
      for (std::string& cell : row)
        if (cell == "未入力") cell = "未定";
    return t;
  }
  t.notes = {"図の部材符号が通り芯の符号・寸法と重なるので、図には符号だけを書き、名称・断面（幅×せい）・樹種等・間隔（@）をこの表にまとめました。"};
  if (noMaterial) t.notes.push_back("樹種等の「未入力」：構造・材料の入力（使用構造材料）にその部位の材料がありません。");
  if (noPartMaterial) t.notes.push_back("鼻隠し・野地板の樹種等の「未入力」：鼻隠し・野地板を選び、属性の「屋根の部材」で入れます。");
  if (spaced) t.notes.push_back("間柱・大引の間隔は、となりに立つ柱・間柱、となりの大引・土台までの芯々です（割り付けの間隔。端の半端は書いていません）。");
  if (beamDepths) t.notes.push_back("伏図の梁・桁の符号の後の数は梁せい（mm）です。");
  return t;
}

namespace {
// Lane houses3 (家 D-3): whether a stair goes up through the second floor: it reaches that floor from below it. The steps up to
// an entrance outside (-1,100 to +360) were drawn as a hole of the second floor, out in the garden.
bool throughSecondFloor(const Document& document, const Bnd_Box& box) {
  std::optional<double> floor;
  for (const FloorLevel& l : document.settings().levels)
    if (floorLevelStorey(l.name) == 2 && (!floor || l.elevation < *floor)) floor = l.elevation;
  return !floor || (box.CornerMin().Z() < *floor - 600.0 && box.CornerMax().Z() > *floor - 600.0);
}
// Lane drawmarks (§12): the openings a framing plan's parts are not cut through (see framingParts).
std::vector<std::array<double, 4>> planOpenings(const Document& document, const std::string& preset) {
  std::vector<std::array<double, 4>> out;
  const int storey = preset == "first_floor" ? 1 : preset == "second_floor" ? 2 : 0;
  if (storey == 0) return out;
  for (const Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    if (storey == 2 && kind != o.attributes.end() && kind->second == "stair" && !o.shape.IsNull()) {
      const Bnd_Box b = document.worldBounds(o);
      if (b.IsVoid() || !throughSecondFloor(document, b)) continue;
      double x0, y0, z0, x1, y1, z1;
      b.Get(x0, y0, z0, x1, y1, z1);
      out.push_back({x0, y0, x1, y1});
    }
    const auto* node = std::get_if<GroupNode>(&o.recipe.base);
    if (!node || node->constructionFrame.empty()) continue;
    const auto manifest = nlohmann::json::parse(node->constructionFrame, nullptr, false);
    if (!manifest.is_object() || !manifest.contains("inputs") || !manifest.contains("grid")) continue;
    auto wanted = manifest.at("inputs").value("floor_openings", nlohmann::json::array());
    // Lane houses7 (E-3): and those the frame made itself under a 吹抜け's room.
    if (const auto made = manifest.value("void_openings", nlohmann::json::array()); wanted.is_array() && made.is_array())
      for (const auto& r : made) wanted.push_back(r);
    // Lane stairfix1: and those it made itself over a stair: only the ones given were read, so the plans, the ceilings and the
    // checks took the stair's own extent where the frame has whole bays open.
    if (const auto over = manifest.value("stair_holes", nlohmann::json::array()); wanted.is_array() && over.is_array())
      for (const auto& r : over)
        if (r.is_object() && r.contains("x") && r.contains("y") &&
            std::none_of(wanted.begin(), wanted.end(), [&](const auto& w) {
              return w.is_object() && w.value("storey", 2) == 2 && w.contains("x") && w.contains("y") && w.at("x") == r.at("x") && w.at("y") == r.at("y");
            }))
          wanted.push_back({{"storey", 2}, {"x", r.at("x")}, {"y", r.at("y")}});
    const Object* gridObject = manifest.at("grid").is_string() ? document.find(manifest.at("grid").get<std::string>()) : nullptr;
    const auto* gridNode = gridObject ? std::get_if<GroupNode>(&gridObject->recipe.base) : nullptr;
    if (!gridNode || !gridNode->grid || !wanted.is_array()) continue;
    const auto& grid = *gridNode->grid;
    const gp_Trsf w = document.worldTransform(*gridObject);
    const auto ends = manifest.value("stair_holes", nlohmann::json::array());  // lane framefix1
    for (const auto& r : wanted) {
      if (!r.is_object() || r.value("storey", 2) != storey || !r.contains("x") || !r.contains("y")) continue;
      // Lane framefix1: a stair's hole ends at the 受け梁 at the stair's end, not at the grid line past it.
      if (storey == 2 && ends.is_array()) {
        const auto own = std::find_if(ends.begin(), ends.end(), [&](const auto& e) { return e.contains("mm") && e.at("x") == r.at("x") && e.at("y") == r.at("y"); });
        if (own != ends.end()) {
          const auto& mm = own->at("mm");
          const gp_Pnt a = gp_Pnt(mm[0], mm[2], 0).Transformed(w), b = gp_Pnt(mm[1], mm[3], 0).Transformed(w);
          out.push_back({std::min(a.X(), b.X()), std::min(a.Y(), b.Y()), std::max(a.X(), b.X()), std::max(a.Y(), b.Y())});
          continue;
        }
      }
      const auto offset = [](const std::vector<GridAxis>& axes, const nlohmann::json& i) -> std::optional<double> {
        if (!i.is_number_integer() || i.get<int>() < 0 || i.get<std::size_t>() >= axes.size()) return std::nullopt;
        return axes[i.get<std::size_t>()].offset;
      };
      const auto x0 = offset(grid.x, r.at("x")[0]), x1 = offset(grid.x, r.at("x")[1]);
      const auto y0 = offset(grid.y, r.at("y")[0]), y1 = offset(grid.y, r.at("y")[1]);
      if (!x0 || !x1 || !y0 || !y1) continue;
      const gp_Pnt a = gp_Pnt(*x0, *y0, 0).Transformed(w), b = gp_Pnt(*x1, *y1, 0).Transformed(w);
      out.push_back({std::min(a.X(), b.X()), std::min(a.Y(), b.Y()), std::max(a.X(), b.X()), std::max(a.Y(), b.Y())});
    }
  }
  return out;
}

}  // namespace

std::vector<FloorHole> floorHoles(const Document& document, const std::string& preset) {
  const auto all = planOpenings(document, preset);
  // planOpenings gives the stairs first (as they come in the document) and the frame's holes; told apart here.
  std::vector<std::array<double, 4>> stairs, holes;
  const int storey = preset == "first_floor" ? 1 : 2;
  for (const Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    if (storey != 2 || kind == o.attributes.end() || kind->second != "stair" || o.shape.IsNull()) continue;
    const Bnd_Box b = document.worldBounds(o);
    if (b.IsVoid() || !throughSecondFloor(document, b)) continue;
    double x0, y0, z0, x1, y1, z1;
    b.Get(x0, y0, z0, x1, y1, z1);
    stairs.push_back({x0, y0, x1, y1});
  }
  for (const auto& r : all)
    if (std::find(stairs.begin(), stairs.end(), r) == stairs.end()) holes.push_back(r);
  const auto meet = [](const std::array<double, 4>& s, const std::array<double, 4>& h) {
    return s[0] < h[2] - 1 && s[2] > h[0] + 1 && s[1] < h[3] - 1 && s[3] > h[1] + 1;
  };
  std::vector<FloorHole> out;
  for (const auto& h : holes)
    out.push_back({h, std::any_of(stairs.begin(), stairs.end(), [&](const auto& s) { return meet(s, h); }), true});
  // A stair no hole of the frame is at: its own extent. (Lane houses7: also beside a 吹抜け's hole; with one, the stair's was left out.)
  for (const auto& s : stairs)
    if (std::none_of(holes.begin(), holes.end(), [&](const auto& h) { return meet(s, h); })) out.push_back({s, true, false});
  return out;
}

std::optional<std::array<double, 4>> frameHoleOver(const Document& document, const std::array<double, 4>& need) {
  constexpr double kTol = 60.0;  // the frame rounds to its bays with 50
  for (const FloorHole& hole : floorHoles(document, "second_floor")) {
    const auto& h = hole.at;
    if (hole.given && need[0] > h[0] - kTol && need[1] > h[1] - kTol && need[2] < h[2] + kTol && need[3] < h[3] + kTol) return h;
  }
  return std::nullopt;
}

std::vector<VoidRoom> voidRooms(const Document& document) {
  std::vector<VoidRoom> out;
  for (const RoomInfo& room : Modeler::roomsIn(document)) {
    if (!room.closed || room.centre.size() < 3) continue;
    const Object* marker = document.find(room.id);
    if (!marker || !isVoidRoom(room.name, roomFinishOf(*marker).use)) continue;
    bool second = false;
    for (const FloorLevel& l : document.settings().levels) second |= floorLevelStorey(l.name) == 2 && std::abs(l.elevation - room.at.Z()) < 1.0;
    if (!second) continue;
    VoidRoom v{room.id, room.name, {}};
    std::vector<double> xs, ys;
    bool square = true;
    for (std::size_t i = 0; i < room.centre.size(); ++i) {
      const gp_Pnt &a = room.centre[i], &b = room.centre[(i + 1) % room.centre.size()];
      square = square && (std::abs(a.X() - b.X()) < 1.0 || std::abs(a.Y() - b.Y()) < 1.0);
      xs.push_back(a.X());
      ys.push_back(a.Y());
    }
    for (auto* list : {&xs, &ys}) {
      std::sort(list->begin(), list->end());
      list->erase(std::unique(list->begin(), list->end(), [](double a, double b) { return b - a < 1.0; }), list->end());
    }
    const auto inside = [&](double x, double y) {
      bool in = false;
      const auto& ring = room.centre;
      for (std::size_t a = 0, b = ring.size() - 1; a < ring.size(); b = a++)
        if ((ring[a].Y() > y) != (ring[b].Y() > y) &&
            x < (ring[b].X() - ring[a].X()) * (y - ring[a].Y()) / (ring[b].Y() - ring[a].Y()) + ring[a].X())
          in = !in;
      return in;
    };
    // Bands across, each run of it inside the outline; a band like the one before it goes on from it.
    for (std::size_t j = 0; square && j + 1 < ys.size(); ++j) {
      const double y = (ys[j] + ys[j + 1]) / 2;
      for (std::size_t i = 0; i + 1 < xs.size(); ++i) {
        if (!inside((xs[i] + xs[i + 1]) / 2, y)) continue;
        std::size_t k = i;
        while (k + 2 < xs.size() && inside((xs[k + 1] + xs[k + 2]) / 2, y)) ++k;
        const auto before = std::find_if(v.parts.begin(), v.parts.end(), [&](const auto& p) {
          return std::abs(p[0] - xs[i]) < 1.0 && std::abs(p[2] - xs[k + 1]) < 1.0 && std::abs(p[3] - ys[j]) < 1.0;
        });
        if (before != v.parts.end()) (*before)[3] = ys[j + 1];
        else v.parts.push_back({xs[i], ys[j], xs[k + 1], ys[j + 1]});
        i = k;
      }
    }
    out.push_back(std::move(v));
  }
  return out;
}

std::vector<FloorHole> ceilingFloorHoles(const Document& document) {
  std::vector<FloorHole> out = floorHoles(document, "second_floor");
  const std::size_t given = out.size();
  for (const VoidRoom& v : voidRooms(document))
    for (const auto& p : v.parts)
      if (std::none_of(out.begin(), out.begin() + static_cast<std::ptrdiff_t>(given), [&](const FloorHole& h) {
            return p[0] < h.at[2] - 1 && p[2] > h.at[0] + 1 && p[1] < h.at[3] - 1 && p[3] > h.at[1] + 1;
          }))
        out.push_back({p, false, true});
  return out;
}

void addFloorHoleMarks(const Document& document, const draw::ViewSpec& spec, const gp_Trsf& toLocal, draw::View& view) {
  if (spec.kind != draw::ViewKind::Plan || (spec.framingPreset != "first_floor" && spec.framingPreset != "second_floor")) return;
  const double sp = spec.paperScale > 0 ? spec.paperScale : 50.0;
  for (const auto& [h, stair, given] : floorHoles(document, spec.framingPreset)) {
    (void)given;
    const auto uv = [&](double x, double y) {
      const gp_Pnt l = gp_Pnt(x, y, 0).Transformed(toLocal);
      return gp_Pnt2d(l.X(), l.Y());
    };
    const gp_Pnt2d a = uv(h[0], h[1]), b = uv(h[2], h[1]), c = uv(h[2], h[3]), d = uv(h[0], h[3]);
    draw::Item word;
    word.kind = draw::Item::Kind::Text;
    word.pen = draw::Pen::Text;
    word.text = stair ? "階段" : "吹抜";
    word.height = 3.0;
    word.hAlign = 1;
    word.vAlign = 1;
    word.points = {gp_Pnt2d((a.X() + c.X()) / 2, (a.Y() + c.Y()) / 2)};
    const std::vector<const draw::Item*> words{&word};
    for (const auto& [p, q] : {std::make_pair(a, c), std::make_pair(b, d)})
      for (const auto& [from, to] : draw::clearOfText(p, q, words, sp, 0.8)) {
        draw::Item cross;
        cross.kind = draw::Item::Kind::Line;
        cross.pen = draw::Pen::Visible;
        cross.points = {from, to};
        view.items.push_back(std::move(cross));
      }
    view.items.push_back(std::move(word));
    view.symbols.insert(stair ? "floor_hole_stair" : "floor_hole");
  }
}

namespace {
// Lane drawmarks (§12, the convention of a plan drawn in parts): the key plan (キープラン) in the part's corner: the whole
// plan's outline small (its long side 40 mm on paper), every part's frame in it, this part's in a thick line, the others'
// names (「1/2」); headed 「キープラン」. Paper mm, its top right corner at (0, 0) (View::keyPlan).
std::vector<draw::Item> keyPlanItems(const draw::View& whole, int axis, const std::vector<std::pair<double, double>>& spans,
                                     std::size_t index) {
  std::vector<draw::Item> out;
  const double w = whole.maxU - whole.minU, h = whole.maxV - whole.minV;
  if (w <= 0 || h <= 0) return out;
  const double k = 40.0 / std::max(w, h);  // paper mm per view mm
  const double left = -w * k, top = -5.0;  // under its heading
  const auto at = [&](double u, double v) { return gp_Pnt2d(left + (u - whole.minU) * k, top - (whole.maxV - v) * k); };
  const auto box = [&](double u0, double v0, double u1, double v1, draw::Pen pen) {
    draw::Item i;
    i.kind = draw::Item::Kind::Polyline;
    i.pen = pen;
    i.closed = true;
    i.points = {at(u0, v0), at(u1, v0), at(u1, v1), at(u0, v1)};
    out.push_back(std::move(i));
  };
  const auto words = [&](const gp_Pnt2d& p, const std::string& text, double height, int hAlign, int vAlign) {
    draw::Item i;
    i.kind = draw::Item::Kind::Text;
    i.pen = draw::Pen::Text;
    i.points = {p};
    i.text = text;
    i.height = height;
    i.hAlign = hAlign;
    i.vAlign = vAlign;
    out.push_back(std::move(i));
  };
  box(whole.minU, whole.minV, whole.maxU, whole.maxV, draw::Pen::Visible);
  for (std::size_t n = 0; n < spans.size(); ++n) {
    const auto [s0, s1] = spans[n];
    const double u0 = axis == 0 ? s0 : whole.minU, u1 = axis == 0 ? s1 : whole.maxU;
    const double v0 = axis == 0 ? whole.minV : s0, v1 = axis == 0 ? whole.maxV : s1;
    if (n == index) {
      box(u0, v0, u1, v1, draw::Pen::Cut);
      continue;
    }
    box(u0, v0, u1, v1, draw::Pen::Visible);
    words(at((u0 + u1) / 2, (v0 + v1) / 2), std::to_string(n + 1) + "/" + std::to_string(spans.size()), 2.5, 1, 1);
  }
  words(gp_Pnt2d(0, -3.5), "キープラン（太線がこの紙の区画）", 2.5, 2, 0);
  return out;
}
}  // namespace

namespace {
// As the set will lay it: its member marks as symbols (with their table on a sheet of its own) when they crowd.
bool framingFits(const Document& document, const draw::View& given, const std::string& title, double scale, const std::string& on) {
  std::optional<draw::View> shortened = given;
  std::vector<draw::Table> unused;
  memberMarksAsTable(document, shortened, unused, scale, on);
  draw::SheetSpec probe;
  probe.scale = scale;
  probe.paper = on;
  probe.title.drawing = title;
  const auto laid = draw::layoutSheet(*shortened, probe);
  return laid && !laid->overflows;
}
// A part reaches a little past its grid lines (the members on the line drawn in both, with their marks).
constexpr double kPast = 300.0;
}  // namespace

std::optional<FramingPart> framingWhole(const Document& document, const draw::ViewSpec& spec, const draw::View& made, double scale,
                                        const std::string& paper, const std::string& note) {
  const auto fits = [&](draw::View view) {
    if (!note.empty()) view.calculationNotes.push_back(note);
    return framingFits(document, view, spec.title, scale, paper);
  };
  FramingPart whole{spec, "", note, "", {}};
  if (paper == "auto" || fits(made)) return whole;
  // Lane drawlabels (docs/453 D-25): the whole plan within its own members' extent (as a part is), one sheet: a
  // 2階床伏図 smaller than the building's grid ran off with the whole grid drawn and was cut in two (例題G X7～X14), though
  // its own members fit the paper.
  if (made.maxU <= made.minU || made.maxV <= made.minV) return std::nullopt;
  whole.spec.window = std::array<double, 4>{made.minU - kPast, made.minV - kPast, made.maxU + kPast, made.maxV + kPast};
  if (const auto cut = draw::makeView(document, whole.spec); cut && fits(*cut)) return whole;
  return std::nullopt;
}

std::vector<FramingPart> framingParts(const Document& document, const draw::ViewSpec& spec, const draw::View& made, double scale,
                                      const std::string& paper) {
  if (auto one = framingWhole(document, spec, made, scale, paper, "")) return {std::move(*one)};
  std::vector<FramingPart> whole{{spec, "", "", ""}};
  const auto fits = [&](const draw::View& view, const std::string& on) { return framingFits(document, view, spec.title, scale, on); };
  char scaleText[32];
  std::snprintf(scaleText, sizeof scaleText, "1:%.0f", scale);
  // The grid lines across each way (u: the X lines, v: the Y lines), with their names.
  std::vector<std::pair<double, std::string>> lines[2];
  for (const draw::GridMark& g : made.grids) {
    const bool upright = std::abs(g.direction.Y()) > std::abs(g.direction.X());
    lines[upright ? 0 : 1].push_back({upright ? g.point.X() : g.point.Y(), g.name});
  }
  // Only the lines over this plan's own members (a 2階床伏図 smaller than the building's grid: its parts named and cut by
  // its own lines, 「X7～X11」, not the building's first line).
  for (int axis : {0, 1}) {
    const double lo = axis == 0 ? made.minU : made.minV, hi = axis == 0 ? made.maxU : made.maxV;
    auto& l = lines[axis];
    l.erase(std::remove_if(l.begin(), l.end(), [&](const auto& g) { return g.first < lo - 1.0 || g.first > hi + 1.0; }), l.end());
  }
  for (auto& l : lines) {
    std::sort(l.begin(), l.end());
    l.erase(std::unique(l.begin(), l.end(), [](const auto& a, const auto& b) { return std::abs(a.first - b.first) < 1.0; }), l.end());
  }
  // Lane drawmarks (§12, the convention of a plan drawn in parts): a cut does not run through a stairwell or a void
  // (吹抜け). Their plan rectangles (view mm: a framing plan sees the plan from above, u = x, v = y): the stairs (kind
  // stair) on the 2階床伏図 (the floor a stair comes up through), and the frame's floor_openings of the plan's storey.
  const auto openings = planOpenings(document, spec.framingPreset);
  const auto crosses = [&](int axis, double at) {
    for (const auto& o : openings)
      if ((axis == 0 ? o[0] : o[1]) + 1.0 < at && at < (axis == 0 ? o[2] : o[3]) - 1.0) return true;
    return false;
  };
  const auto tryCut = [&](int axis, int count, bool avoid) -> std::vector<FramingPart> {
    const auto& l = lines[axis];
    if (static_cast<int>(l.size()) < count + 1) return {};
    const double lo = axis == 0 ? made.minU : made.minV, hi = axis == 0 ? made.maxU : made.maxV;
    // The cuts: the grid lines nearest the even divisions, inner ones only, each once; with `avoid`, the nearest that
    // runs through no opening (else none: the next way is tried).
    std::vector<std::size_t> at;
    std::vector<std::string> through;  // the cuts that run through an opening (with avoid false)
    for (int k = 1; k < count; ++k) {
      const double want = lo + (hi - lo) * k / count;
      std::size_t best = 0;
      for (std::size_t i = 1; i + 1 < l.size(); ++i) {
        if (!at.empty() && i <= at.back()) continue;
        if (avoid && crosses(axis, l[i].first)) continue;
        if (best == 0 || std::abs(l[i].first - want) < std::abs(l[best].first - want)) best = i;
      }
      if (best == 0) return {};
      if (crosses(axis, l[best].first)) through.push_back(l[best].second);
      at.push_back(best);
    }
    // The parts' extents along the cut way (the grid lines between them; the drawing's ends at the ends), for the key plan.
    std::vector<std::pair<double, double>> spans;
    for (int k = 0; k < count; ++k)
      spans.push_back({k == 0 ? lo : l[at[k - 1]].first, k + 1 == count ? hi : l[at[k]].first});
    // Lane drawlabels (docs/453 D-25): the parts' note, as it will be on them, is in the drawing when it is tried (the
    // note was added after: 例題N's 小屋伏図（登り梁） fitted at 1:50 without it, ran off with it and was laid at 1:75 under
    // 「縮尺を下げずに」).
    std::string where;
    for (const std::size_t i : at) where += (where.empty() ? "" : "・") + l[i].second;
    std::string note = scaleText + std::string(" で ") + paper + " に入らないため、縮尺を下げずに " + where + " 通りで " +
                       std::to_string(count) + " つの区画に分けました（境の通りの部材は両方の紙に描いています。区画はキープラン）。";
    if (!through.empty()) {
      std::string names;
      for (const std::string& n : through) names += (names.empty() ? "" : "・") + n;
      note += names + " 通りは階段・吹抜けの開口を横切りますが、近くに開口を避けて入る通りが無いため、そのまま分けました。";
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
      // 「～」 (U+FF5E: Shift_JIS has it; the wave dash U+301C was written 「?」 in the DXF).
      part.suffix = "（" + std::to_string(k + 1) + "/" + std::to_string(count) + "：" + l[a].second + "～" + l[b].second + "）";
      part.spec.title = spec.title + part.suffix;
      const auto cut = draw::makeView(document, part.spec);
      if (!cut) return {};
      draw::View view = *cut;
      part.keyPlan = keyPlanItems(made, axis, spans, static_cast<std::size_t>(k));
      view.keyPlan = part.keyPlan;
      view.calculationNotes.push_back(note);
      if (!fits(view, paper)) return {};
      part.note = note;
      parts.push_back(std::move(part));
    }
    return parts;
  };
  // The longer way first (its parts the more even), two parts, then three, four; first with the cuts off the openings,
  // then (none of those fits) through them, told.
  const int longer = made.maxU - made.minU >= made.maxV - made.minV ? 0 : 1;
  for (const bool avoid : {true, false})
    for (int count = 2; count <= 4; ++count)
      for (const int axis : {longer, 1 - longer})
        if (auto parts = tryCut(axis, count, avoid); !parts.empty()) return parts;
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

bool memberMarksAsTable(const Document& document, std::optional<draw::View>& made, std::vector<draw::Table>& beside, double scale, const std::string& paper) {
  if (!made) return false;
  if (!made->parts.empty()) {  // lane plainframe1: always the table, and nothing of it on the drawing
    draw::View named = *made;
    draw::Table table = memberMarkTable(named);
    if (table.rows.empty()) return false;
    completeMemberMarks(document, table, false);
    beside.push_back(std::move(table));
    return true;
  }
  if (made->members.empty()) return false;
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
  completeMemberMarks(document, table, false);  // lane housefix1
  // Lane drawlabels (D-19): the table's 名称 says what each symbol's letters are; the drawing's line of them goes (one
  // line more cut 例題F's 小屋伏図 in two).
  made->calculationNotes.erase(std::remove_if(made->calculationNotes.begin(), made->calculationNotes.end(),
                                              [](const std::string& n) { return n.rfind("部材符号の頭の字", 0) == 0; }),
                               made->calculationNotes.end());
  made->calculationNotes.push_back("部材符号の断面・間隔は「" + table.title + "」に書きました。");
  beside.push_back(std::move(table));
  return true;
}

}  // namespace sbr::doc
