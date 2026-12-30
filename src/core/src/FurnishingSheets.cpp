// The construction set's 造作の図 and 造作表 (FurnishingSheets.h).
#include "sbr/doc/FurnishingSheets.h"
#include "FitoutMarks.h"  // lane fitout1

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

#include "sbr/doc/Document.h"
#include "sbr/doc/Fixtures.h"
#include "sbr/doc/Furnishing.h"
#include "sbr/doc/Modeler.h"

namespace sbr::doc {
namespace {
using draw::Item;
using draw::Pen;

const std::string kOpen = "未入力";
// mm on paper
constexpr double kWords = 2.5, kTitle = 3.5, kLine = 4.0, kTier = 6.0, kGap = 11.0, kBetween = 14.0;

std::string mm(double v) {
  std::string d = std::to_string(std::llround(std::abs(v)));
  for (int i = static_cast<int>(d.size()) - 3; i > 0; i -= 3) d.insert(static_cast<std::size_t>(i), ",");
  return (std::llround(v) < 0 ? "-" : "") + d;
}
double wordsWidth(const std::string& text, double height) {  // mm on paper
  double w = 0;
  for (const unsigned char c : text) w += c >= 0xE0 ? 1.0 : c < 0x80 ? 0.6 : 0.0;
  return w * height;
}
Item segment(const gp_Pnt2d& a, const gp_Pnt2d& b, double width, Pen pen = Pen::Visible) {
  Item i;
  i.kind = Item::Kind::Line;
  i.pen = pen;
  i.points = {a, b};
  i.width = width;
  return i;
}
Item words(const gp_Pnt2d& at, const std::string& text, double height, int hAlign) {
  Item i;
  i.kind = Item::Kind::Text;
  i.pen = Pen::Text;
  i.points = {at};
  i.text = text;
  i.height = height;
  i.hAlign = hAlign;
  i.vAlign = 1;
  return i;
}
bool cabinet(const std::string& kind) { return furnishingCabinet(kind); }
bool bar(const std::string& kind) { return furnishingBar(kind); }
// What its `board` is (lane fitout1): a 紙巻器 has none.
std::string boardWords(const FurnishingSpec& s, bool sheet) {
  if (s.kind == "paper_holder") return {};
  if (bar(s.kind)) return "径 " + mm(s.board);
  if (s.kind == "mirror") return "厚さ " + mm(s.board);
  if (furnishingGuard(s.kind)) return "材の太さ " + mm(s.board);
  return (sheet ? "板の厚さ " : "板 t") + mm(s.board);
}

struct Group {  // the same thing, once for all the places it is at
  FurnishingInfo info;
  int count = 0;
  std::vector<std::string> rooms, problems;
};
std::vector<Group> groupsOf(const Document& document) {
  std::vector<Group> out;
  const auto once = [](std::vector<std::string>& to, const std::string& w) {
    if (!w.empty() && std::find(to.begin(), to.end(), w) == to.end()) to.push_back(w);
  };
  for (const FurnishingInfo& f : furnishingsIn(document)) {
    auto it = std::find_if(out.begin(), out.end(), [&](const Group& g) { return g.info.spec.mark == f.spec.mark; });
    if (it == out.end()) it = out.insert(out.end(), Group{f, 0, {}, {}});
    ++it->count;
    once(it->rooms, f.roomName.empty() ? std::string("（室の外）") : f.roomName + (f.level.empty() ? "" : "（" + f.level + "）"));
    for (const std::string& p : f.problems) once(it->problems, p);
  }
  // By the marks' figures: 造2 before 造10.
  const auto figure = [](const Group& g) {
    long long n = 0;
    for (const char c : g.info.spec.mark)
      if (c >= '0' && c <= '9' && n < 1000000000LL) n = n * 10 + (c - '0');
    return n;
  };
  std::stable_sort(out.begin(), out.end(), [&](const Group& a, const Group& b) { return figure(a) < figure(b); });
  return out;
}
std::string joined(const std::vector<std::string>& of, const char* by = "・") {
  std::string w;
  for (const std::string& o : of) w += (w.empty() ? "" : by) + o;
  return w;
}

// The hidden lines that lie on lines seen, taken out (the back's edges behind the front's: all level or upright here).
void offTheSeen(std::vector<Item>& items) {
  std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> seen;
  const auto runs = [](const Item& i, const auto& use) {
    if (i.kind != Item::Kind::Line && i.kind != Item::Kind::Polyline) return;
    for (std::size_t k = 1; k < i.points.size(); ++k) use(i.points[k - 1], i.points[k]);
    if (i.closed && i.points.size() > 2) use(i.points.back(), i.points.front());
  };
  std::vector<Item> kept, hidden;
  for (Item& i : items) {
    if (i.pen != Pen::Hidden) runs(i, [&](const gp_Pnt2d& a, const gp_Pnt2d& b) { seen.push_back({a, b}); });
    (i.pen == Pen::Hidden ? hidden : kept).push_back(std::move(i));
  }
  for (const Item& i : hidden)
    runs(i, [&](const gp_Pnt2d& a, const gp_Pnt2d& b) {
      const double length = a.Distance(b);
      if (length < 1.0) return;
      const gp_Vec2d way = gp_Vec2d(a, b) / length;
      std::vector<std::pair<double, double>> covered;
      for (const auto& [p, q] : seen) {
        if (std::abs(way.Crossed(gp_Vec2d(a, p))) > 0.5 || std::abs(way.Crossed(gp_Vec2d(a, q))) > 0.5) continue;
        const double s = way.Dot(gp_Vec2d(a, p)), t = way.Dot(gp_Vec2d(a, q));
        covered.push_back({std::min(s, t), std::max(s, t)});
      }
      std::sort(covered.begin(), covered.end());
      covered.push_back({length, length});
      double from = 0;
      for (const auto& [s, t] : covered) {
        if (std::min(s, length) - from > 1.0) {
          Item left = i;
          left.kind = Item::Kind::Line;
          left.closed = false;
          left.points = {a.Translated(way * from), a.Translated(way * std::min(s, length))};
          kept.push_back(std::move(left));
        }
        from = std::max(from, t);
      }
    });
  items = std::move(kept);
}

struct Block {
  std::string mark;
  draw::View view;  // from 0, 0 (lower left)
  double width = 0, height = 0;
};

// One 造作 by itself: the plan over the front, the section beside it; the floor and the wall it stands at as lines.
Result<Block> blockOf(const Group& g, double sp) {
  using R = Result<Block>;
  const FurnishingSpec& s = g.info.spec;
  Document alone;
  {
    Object o;
    o.id = "furnishing";
    o.name = g.info.label;
    o.recipe.base = ImportedShape{furnishingShape(s), "drawing"};
    if (const Status made = rebuild(o, alone.regenContext()); !made) return R::failure(made.message());
    std::vector<std::pair<Object, std::optional<std::size_t>>> one;
    one.push_back({std::move(o), std::nullopt});
    alone.insertMany(std::move(one));
  }
  const double w = s.width / 2, reach = furnishingReach(s), top = furnishingTop(s);
  const double into = s.kind == "niche" ? s.depth : 0.0;  // lane fitout1: in the wall, behind its line
  const int columns = s.doors + (s.drawers > 0 ? 1 : 0);
  Block b;
  b.mark = s.mark;
  const auto add = [&](draw::ViewSpec spec, double dx, double dy) -> Status {
    spec.paperScale = spec.hatchScale = sp;
    spec.annotations = spec.grid = spec.levels = false;
    spec.withoutSite = true;
    auto made = draw::makeView(alone, spec);
    if (!made) return Status::failure(made.error());
    draw::View v = std::move(*made);
    if (spec.hidden) offTheSeen(v.items);
    const auto shift = [&](gp_Pnt2d& p) { p.SetCoord(p.X() + dx, p.Y() + dy); };
    for (Item& i : v.items) {
      if (i.kind == Item::Kind::Text) continue;
      for (gp_Pnt2d& p : i.points) shift(p);
      for (auto& hole : i.holes)
        for (gp_Pnt2d& p : hole) shift(p);
      shift(i.centre), shift(i.labelAnchor);
      b.view.items.push_back(std::move(i));
    }
    b.view.hatchPatterns.insert(v.hatchPatterns.begin(), v.hatchPatterns.end());
    return Status::success();
  };
  // The front, seen from the room; its inside boards dashed behind the doors.
  const double left = 2.0 * sp, frontX = left + w;
  draw::ViewSpec front = draw::sectionView(gp_Pnt(0, -reach - 100.0, 0), gp_Dir(0, -1, 0));
  front.hidden = columns > 0 && s.tiers > 0;
  if (const Status made = add(front, frontX, 0); !made) return R::failure(made.message());
  // From above.
  const double planY = top + (kGap + 1.0) * sp + reach;  // its wall's line
  if (const Status made = add(draw::planView(top + 100.0), frontX, planY); !made) return R::failure(made.message());
  // Cut through a bay, seen from its left: the wall on the left.
  const double sideX = left + s.width + (2 * kTier + 10.0) * sp + into;
  const double bay = columns > 1 ? (s.drawers > 0 && s.drawersLeft ? 1.0 : -1.0) * (w - s.width / columns / 2) : 0.0;  // through a door
  if (const Status made = add(draw::sectionView(gp_Pnt(bay, 0, 0), gp_Dir(-1, 0, 0)), sideX, 0); !made) return R::failure(made.message());

  auto& items = b.view.items;
  const auto line = [&](double x0, double y0, double x1, double y1, const char* legend) {
    Item i = segment({x0, y0}, {x1, y1}, 0.35);
    i.legend = legend;
    items.push_back(std::move(i));
  };
  const char* const floor = "床・壁の仕上げ面";
  const double past = 2.0 * sp;
  line(left - past, 0, left + s.width + past, 0, floor);
  line(sideX, 0, sideX + reach + past, 0, floor);
  if (!furnishingGuard(s.kind)) {  // lane fitout1: no wall behind one that stands on the floor's edge
    line(sideX, 0, sideX, top + past, floor);
    line(left - past, planY, left + s.width + past, planY, floor);
  }

  auto& dims = b.view.dimensions;
  const auto across = [&](double x0, double x1, double y, double offset, const std::string& before = "") { dims.push_back({gp_Pnt2d(x0, y), gp_Pnt2d(x1, y), gp_Vec2d(0, offset), before + mm(x1 - x0)}); };
  const auto up = [&](double x, double z0, double z1, double offset) { dims.push_back({gp_Pnt2d(x, z0), gp_Pnt2d(x, z1), gp_Vec2d(offset, 0), mm(z1 - z0)}); };
  double under = 0;
  if (columns > 1) {
    for (int k = 0; k < columns; ++k) across(left + k * s.width / columns, left + (k + 1) * s.width / columns, 0, -kTier * sp);
    under += kTier * sp;
  }
  across(left, left + s.width, 0, -under - kTier * sp);
  // The heights: from the floor, up the right of the front; the whole on a tier of its own.
  std::vector<double> at{0.0};
  if (s.kind == "closet") {
    if (s.middle > 0) at.push_back(s.middle);
    if (s.upperDepth > 0) at.push_back(s.height);
  } else if (bar(s.kind) || s.kind == "counter") {
    at.push_back(s.mount);
  } else if (s.kind == "shelf") {
    for (int k = 0; k < s.tiers; ++k) at.push_back(s.mount + (s.tiers > 1 ? k * (s.height - s.board) / (s.tiers - 1) : 0.0));
    at.push_back(s.mount + s.height);
  } else {
    at.push_back(s.mount), at.push_back(s.mount + s.height);
  }
  std::sort(at.begin(), at.end());
  at.erase(std::unique(at.begin(), at.end(), [](double p, double q) { return std::abs(p - q) < 1.0; }), at.end());
  for (std::size_t k = 1; k < at.size(); ++k) up(left + s.width, at[k - 1], at[k], kTier * sp);
  if (at.size() > 2) up(left + s.width, 0, at.back(), 2 * kTier * sp);
  // The depth: by the section; a cabinet's boards inside too.
  if (into > 0) across(sideX - into, sideX, 0, -kTier * sp);
  else if (bar(s.kind)) across(sideX, sideX + s.depth, 0, -kTier * sp);
  else if (s.kind != "closet" || s.middle > 0) across(sideX, sideX + s.depth, 0, -kTier * sp);
  if (s.kind == "closet" && s.upperDepth > 0) across(sideX, sideX + s.upperDepth, top, kTier * sp);
  double right = sideX + reach + past;
  if (cabinet(s.kind) && s.tiers > 0) {
    double from = s.mount;
    for (int k = 1; k <= s.tiers + 1; ++k) {
      const double z = s.mount + k * (s.height - s.board) / (s.tiers + 1);
      up(sideX + reach, from, z, kTier * sp);
      from = z;
    }
    up(sideX + reach, from, s.mount + s.height, kTier * sp);
    right += kTier * sp;
  }

  const double captions = -(columns > 1 ? 2 : 1) * kTier * sp - 4.5 * sp;
  items.push_back(words({left + w, captions}, "正面", kWords, 1));
  items.push_back(words({sideX + std::max(reach / 2, 4.0 * sp), captions}, "断面", kWords, 1));
  items.push_back(words({left + w, planY - reach - 3.5 * sp}, "平面", kWords, 1));

  // Its words over it.
  const auto given = [](const std::string& w) { return w.empty() ? kOpen : w; };
  std::vector<std::string> said;
  said.push_back((g.rooms.empty() ? "" : joined(g.rooms, "、") + "　") + std::to_string(g.count) + " か所　" + boardWords(s, true) +
                 (cabinet(s.kind) && !(s.drawers > 0 && s.doors == 0) ? s.doors ? "　扉 " + std::to_string(s.doors) + " 枚" : std::string("　扉なし") : std::string()));
  if (const auto in = furnishingInsideWords(s); !in.empty()) said.push_back(joined(in, "　"));  // lane fitout1
  said.push_back("材料 " + given(s.material) + "　仕上 " + given(s.finish));
  said.push_back("金物 " + given(s.hardware) + (g.info.needsBacking() ? "　壁の下地の補強 " + given(s.backing) : ""));
  if (g.info.needsBacking()) said.push_back("壁の下地の範囲 " + (backingRangeWords(s) == "範囲 未入力" ? kOpen : backingRangeWords(s)));  // lane fitout1
  if (!s.note.empty()) said.push_back(s.note);
  b.width = right;
  const double least = 75.0 * sp;
  std::vector<std::string> lines;
  for (const std::string& of : said) {
    std::string line;
    for (std::size_t p = 0; p < of.size();) {
      std::size_t next = p + 1;
      while (next < of.size() && (static_cast<unsigned char>(of[next]) & 0xC0) == 0x80) ++next;
      if (!line.empty() && wordsWidth(line + of.substr(p, next - p), kWords) * sp > std::max(b.width, least)) lines.push_back(line), line.clear();
      line += of.substr(p, next - p);
      p = next;
    }
    lines.push_back(line);
  }
  const std::string title = s.mark + "　" + g.info.label;
  double wide = wordsWidth(title, kTitle);
  for (const std::string& l : lines) wide = std::max(wide, wordsWidth(l, kWords));
  b.width = std::max(b.width, wide * sp);
  double y = planY + into + (3.0 + static_cast<double>(lines.size()) * kLine) * sp;
  const double headTop = y + 6.0 * sp;
  items.push_back(words({0, y + 2.5 * sp}, title, kTitle, 0));
  items.push_back(segment({0, y}, {b.width, y}, 0, Pen::Text));
  for (const std::string& l : lines) items.push_back(words({0, y - kLine / 2 * sp}, l, kWords, 0)), y -= kLine * sp;

  const double low = captions - 2.0 * sp;
  b.height = headTop - low;
  const auto raise = [&](gp_Pnt2d& p) { p.SetY(p.Y() - low); };
  for (Item& i : items) {
    for (gp_Pnt2d& p : i.points) raise(p);
    for (auto& hole : i.holes)
      for (gp_Pnt2d& p : hole) raise(p);
    raise(i.centre), raise(i.labelAnchor);
  }
  for (auto& d : dims) raise(d.a), raise(d.b);
  return b;
}

struct PaperSize {
  const char* name;
  double width, height;  // mm for the drawing inside the frame, less the notes and the caption (as InteriorDetailSheets.cpp)
};
const PaperSize kPapers[] = {{"A4", 251, 98}, {"A3", 374, 193}, {"A2", 548, 316}, {"A1", 795, 490}};

struct StairRail {
  std::string name, level, side;
  double height = 0;
};
std::vector<StairRail> stairRails(const Document& document) {
  std::vector<StairRail> out;
  for (const Object& o : document.objects()) {
    if (!document.isVisible(o.id)) continue;
    const auto stair = stairInWorld(document, o);
    if (!stair || stair->handrail == "none") continue;
    out.push_back({o.name.empty() ? std::string("階段") : o.name, {}, stair->handrail == "both" ? "両側" : stair->handrail == "left" ? "上りの左" : stair->handrail == "right" ? "上りの右" : "",
                   stair->handrailHeight});
  }
  return out;
}
}  // namespace

std::vector<FurnishingSheet> furnishingSheets(const Document& document, const std::string& paper, std::vector<std::string>* notDrawn) {
  std::vector<FurnishingSheet> out;
  const std::vector<Group> groups = groupsOf(document);
  if (groups.empty()) return out;
  const PaperSize* size = &kPapers[1];
  for (const PaperSize& p : kPapers)
    if (paper == p.name) size = &p;

  // Each at the largest scale it goes on the paper at.
  std::vector<std::pair<double, std::vector<Block>>> scales{{20.0, {}}, {30.0, {}}, {50.0, {}}, {100.0, {}}};
  std::vector<std::string> undrawn;
  for (const Group& g : groups) {
    std::string why;
    for (auto& [sp, blocks] : scales) {
      auto b = blockOf(g, sp);
      if (!b) {
        why = b.error();
        break;
      }
      if (sp < 100.0 && (b->width > size->width * sp || b->height > size->height * 0.93 * sp)) continue;
      blocks.push_back(std::move(*b));
      break;
    }
    if (!why.empty()) undrawn.push_back(g.info.spec.mark + "（" + why + "）");
  }
  for (const auto& [sp, blocks] : scales) {
    if (blocks.empty()) continue;
    std::vector<FurnishingSheet> sheets;
    double room = size->height;
    for (int tries = 0; tries < 5; ++tries, room *= 0.9) {
      sheets.clear();
      double x = 0, y = 0, row = 0;
      for (const Block& b : blocks) {
        if (!sheets.empty() && x > 0 && x + b.width > size->width * sp) x = 0, y += row + 6.0 * sp, row = 0;
        if (sheets.empty() || (y > 0 && y + b.height > room * sp)) {
          sheets.emplace_back();
          sheets.back().scale = sp;
          x = y = row = 0;
        }
        FurnishingSheet& on = sheets.back();
        on.marks.push_back(b.mark);
        const double dx = x, dy = -y - b.height;
        const auto shift = [&](gp_Pnt2d& p) { p.SetCoord(p.X() + dx, p.Y() + dy); };
        for (Item i : b.view.items) {
          for (gp_Pnt2d& p : i.points) shift(p);
          for (auto& hole : i.holes)
            for (gp_Pnt2d& p : hole) shift(p);
          shift(i.centre), shift(i.labelAnchor);
          on.view.items.push_back(std::move(i));
        }
        for (draw::DimensionMark d : b.view.dimensions) shift(d.a), shift(d.b), on.view.dimensions.push_back(std::move(d));
        on.view.hatchPatterns.insert(b.view.hatchPatterns.begin(), b.view.hatchPatterns.end());
        ++on.view.objects;
        x += b.width + kBetween * sp;
        row = std::max(row, b.height);
      }
      bool fits = true;
      for (FurnishingSheet& s : sheets) {
        draw::View& v = s.view;
        v.spec = draw::sectionView(gp_Pnt(0, 0, 0), gp_Dir(0, -1, 0));
        v.spec.paperScale = v.spec.hatchScale = sp;
        v.spec.annotations = v.spec.grid = v.spec.levels = false;
        v.spec.withoutSite = true;
        v.spec.title = s.name = kFurnishingSheetTitle;
        double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
        for (const Item& i : v.items)
          for (const gp_Pnt2d& p : i.points) x0 = std::min(x0, p.X()), y0 = std::min(y0, p.Y()), x1 = std::max(x1, p.X()), y1 = std::max(y1, p.Y());
        v.minU = x0, v.minV = y0, v.maxU = x1, v.maxV = y1;
        v.calculationNotes = {"造…は造作の符号です（平面詳細図・展開図・造作表と同じ）。高さは床の仕上げから、奥行は壁の仕上げからの寸法です。",
                              "板の割り方・扉の開き勝手・カウンターを支える物・シンクや水栓の位置は、モデルに無いので描いていません。"};
        draw::SheetSpec spec;
        spec.scale = sp;
        spec.paper = size->name;
        spec.title.drawing = s.name;
        const auto laid = draw::layoutSheetWithTables(v, {}, spec);
        fits = fits && laid && !laid->overflows;
      }
      if (fits) break;
    }
    for (FurnishingSheet& s : sheets) out.push_back(std::move(s));
  }
  if (notDrawn) *notDrawn = undrawn;
  if (out.empty()) return out;
  if (!undrawn.empty()) out.back().view.calculationNotes.push_back("要確認：描けなかった造作：" + joined(undrawn) + "。");
  if (out.size() > 1)
    for (std::size_t k = 0; k < out.size(); ++k) out[k].view.spec.title = out[k].name = std::string(kFurnishingSheetTitle) + " " + std::to_string(k + 1);
  return out;
}

draw::Table furnishingTable(const Document& document) {
  draw::Table t;
  t.title = kFurnishingTableTitle;
  t.headers = {"符号", "名前", "室", "幅", "奥行", "高さ", "取付高さ", "材料", "仕上", "金物", "壁の下地の補強", "数", "備考"};
  t.keyColumns = 2;
  const auto given = [](const std::string& w) { return w.empty() ? kOpen : w; };
  std::vector<std::string> guides, problems;
  for (const Group& g : groupsOf(document)) {
    const FurnishingSpec& s = g.info.spec;
    std::string depth = mm(s.depth), height = mm(s.height), mount = furnishingKind(s.kind)->mountWord + " " + mm(s.mount), note;
    const auto say = [&](const std::string& w) { note += (note.empty() || w.empty() ? "" : "　") + w; };
    if (s.kind == "closet") {
      depth = (s.middle > 0 ? "中段 " + mm(s.depth) : "") + (s.middle > 0 && s.upperDepth > 0 ? "・" : "") + (s.upperDepth > 0 ? "枕棚 " + mm(s.upperDepth) : "");
      height = "―";
      mount = (s.middle > 0 ? "中段の上端 " + mm(s.middle) : "") + (s.middle > 0 && s.upperDepth > 0 ? "・" : "") + (s.upperDepth > 0 ? "枕棚の上端 " + mm(s.height) : "");
      say("板 t" + mm(s.board));
    } else if (bar(s.kind)) {
      depth = "壁から芯 " + mm(s.depth), height = "径 " + mm(s.board);
    } else {
      say(boardWords(s, false));
      if (s.kind == "shelf") say("棚板 " + std::to_string(s.tiers) + " 枚");
      else if (cabinet(s.kind)) say("中の棚板 " + std::to_string(s.tiers) + " 枚・扉 " + (s.doors ? std::to_string(s.doors) + " 枚" : std::string("なし")));
    }
    for (const std::string& w : furnishingInsideWords(s)) say(w);  // lane fitout1
    say(s.note);
    if (s.guide) say("寸法は目安"), guides.push_back(s.mark);
    for (const std::string& p : g.problems) problems.push_back(s.mark + "：" + p);
    t.rows.push_back({s.mark, g.info.label, joined(g.rooms, "、"), mm(s.width), depth, height, mount, given(s.material), given(s.finish), given(s.hardware),
                      g.info.needsBacking() ? given(s.backing) + "（" + backingRangeWords(s) + "）" : s.backing.empty() ? "―" : s.backing, std::to_string(g.count), note.empty() ? "―" : note});
  }
  for (const StairRail& r : stairRails(document))
    t.rows.push_back({"―", "手すり（" + r.name + "）", "階段", "―", "―", "―", "段鼻から " + mm(r.height), kOpen, kOpen, kOpen, kOpen, "1", "階段の部材" + (r.side.empty() ? std::string() : "・" + r.side)});
  if (t.rows.empty()) return t;
  t.notes.push_back("寸法は mm。取付高さは床の仕上げから。「未入力」は、まだ決まっていない所です。");
  if (!guides.empty()) t.notes.push_back("要確認：寸法が既定（目安）のままの造作：" + joined(guides) + "。決まりの寸法ではありません。");
  if (const std::string rail = guardHeightNote(furnishingsIn(document)); !rail.empty()) t.notes.push_back(rail);  // lane fitout1
  if (!problems.empty()) t.notes.push_back("要確認：" + joined(problems, "／") + "。");
  if (const auto bare = roomsWithoutFurnishings(document); !bare.empty()) t.notes.push_back("造作が" + kOpen + "の室：" + joined(bare, "、") + "。");
  std::set<std::string> products;
  for (const FixtureInfo& f : fixturesIn(document))
    if (f.kind == "kitchen" || f.kind == "washbasin") products.insert(fixtureKindLabel(f.kind));
  if (!products.empty()) t.notes.push_back("既製品の" + joined({products.begin(), products.end()}) + "は、製品の図によります（この表には入れていません）。");
  return t;
}
}  // namespace sbr::doc
