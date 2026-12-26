// Lane stepcrawl1: see sbr/doc/FoundationStepPassage.h.
#include "sbr/doc/FoundationStepPassage.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <Bnd_Box.hxx>

#include "EarthFloorParts.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/FoundationDeep.h"
#include "sbr/doc/FoundationDeepWork.h"
#include "sbr/doc/FoundationRebar.h"
#include "sbr/doc/UnderfloorReach.h"

namespace sbr::doc {
namespace {
using nlohmann::json;

std::string whole(double v) {
  std::string d = std::to_string(std::llround(std::abs(v)));
  for (int i = static_cast<int>(d.size()) - 3; i > 0; i -= 3) d.insert(static_cast<std::size_t>(i), ",");
  return (v < -0.5 ? "-" : "") + d;
}
std::string decimals(double v, int n) {
  char text[48];
  std::snprintf(text, sizeof text, "%.*f", n, v);
  return text;
}
json manifestOf(const Document& document, const ObjectId& plan) {
  const Object* root = document.find(plan);
  if (!root) return json();
  const auto stored = root->attributes.find("foundation_plan");
  return stored == root->attributes.end() ? json() : json::parse(stored->second, nullptr, false);
}
std::string sizeWords(double width, double height, double sill) {
  return "幅 " + whole(width) + "・高さ " + whole(height) + "・下端 高い側の底盤から " + whole(sill);
}
std::vector<ObjectId> plansWith(const Document& document) {
  std::vector<ObjectId> out;
  for (const Object& o : document.objects())
    if (const auto stored = o.attributes.find("foundation_plan"); stored != o.attributes.end() && stored->second.find("\"step_passages\"") != std::string::npos) out.push_back(o.id);
  return out;
}
std::string placeName(const std::vector<DeepFoundation>& deep, const ObjectId& plan, int no) {
  if (no == 0) return "ふだんの床下";
  for (const DeepFoundation& d : deep)
    if (d.plan == plan && d.no == no && !d.roomName.empty()) return "「" + d.roomName + "」の下";
  return "掘り下げ " + std::to_string(no);
}
}  // namespace

std::optional<double> loweredBoards(const Document& document, const ObjectId& room) {
  std::optional<double> low;
  if (room.empty()) return low;
  for (const Object& o : document.objects()) {
    if (o.isContainer() || o.shape.IsNull() || floorparts::attribute(document, o, "kind") != "floor_sheathing" ||
        floorparts::attribute(document, o, "lowered_floor_room") != room)
      continue;
    const double z = document.worldBounds(o).CornerMin().Z();
    low = low ? std::min(*low, z) : z;
  }
  return low;
}
bool stepBoardsOver(const Document& document, const std::vector<ObjectId>& rooms, double z1) {
  return std::any_of(rooms.begin(), rooms.end(), [&](const ObjectId& room) {
    const auto z = loweredBoards(document, room);
    return z && *z < z1 - 1;
  });
}

std::vector<StepPassage> stepPassages(const Document& document, const ObjectId& plan) {
  std::vector<StepPassage> out;
  const json m = manifestOf(document, plan);
  if (!m.is_object() || !m.contains("step_passages") || !m.at("step_passages").is_array()) return out;
  std::vector<json> given;
  for (const auto& p : m.value("inputs", json::object()).value("passages", json::array()))
    if (p.is_object() && p.value("from", std::string()) == "step") given.push_back(p);
  const auto deep = deepFoundations(document);
  for (const json& r : m.at("step_passages")) {
    StepPassage p;
    p.plan = plan;
    p.no = r.value("no", 0), p.made = r.value("status", std::string()) == "made", p.why = r.value("why", std::string());
    p.x = r.at("at")[0], p.y = r.at("at")[1];
    p.width = r.value("width", 0.0), p.height = r.value("height", 0.0), p.sill = r.value("sill", 0.0);
    if (p.no >= 1 && p.no <= static_cast<int>(given.size())) p.reinforcement = given[static_cast<std::size_t>(p.no) - 1].value("reinforcement", json::object());
    if (p.made) {
      p.ax = r.at("along")[0], p.ay = r.at("along")[1];
      p.highZ = r.value("high_z", 0.0), p.lowZ = r.value("low_z", 0.0), p.stemTop = r.value("stem_top_z", 0.0);
      p.z0 = r.value("z0", 0.0), p.z1 = r.value("z1", 0.0);
      p.left = r.value("left_zone", 0), p.right = r.value("right_zone", 0);
      p.concreteM3 = r.value("concrete_mm3", 0.0) / 1e9, p.wall = r.value("wall_mm", 0.0);
      p.places = placeName(deep, plan, std::max(p.left, p.right)) + "と" + placeName(deep, plan, std::min(p.left, p.right));
      double top = p.z1;
      for (const DeepFoundation& d : deep)
        if (d.plan == plan && (d.no == p.left || d.no == p.right))
          if (const auto z = loweredBoards(document, d.room); z && *z < top) top = *z, p.boards = *z;
      p.clear = std::max(0.0, top - p.z0);
      p.passable = p.clear >= p.height - 1;
    }
    out.push_back(std::move(p));
  }
  return out;
}

std::string stepPassageWords(const StepPassage& p) {
  if (!p.made) return "今の形に合わなくなったので開けていない（" + p.why + "）";
  if (!p.passable)
    return "下げた床の板が開口に掛かり、残る高さは " + whole(p.clear) + " mm。入力した高さ " + whole(p.height) + " mm では通れない";
  return "開口は入力した高さ " + whole(p.height) + " mm のまま通っている" +
         (p.height < kCrawlHeightMm ? "。要確認：長期使用構造等の基準の床下の有効高さ " + whole(kCrawlHeightMm) + " mm より低い（この家に掛かる義務とは限らない）" : "");
}

json stepPassagesJson(const Document& document, const ObjectId& plan) {
  json out = json::array();
  const auto r3 = [](double v) { return std::round(v * 1000) / 1000; };
  const json m = manifestOf(document, plan);
  const auto all = stepPassages(document, plan);
  for (const StepPassage& p : all) {
    json row = {{"no", p.no}, {"at", {p.x, p.y}}, {"width", p.width}, {"height", p.height}, {"sill", p.sill}, {"status", p.made ? "made" : "off"}, {"text", stepPassageWords(p)}};
    if (!p.made) row["why"] = p.why;
    else {
      row["along"] = {p.ax, p.ay}, row["between"] = p.places, row["zones"] = {p.left, p.right};
      row["z0"] = p.z0, row["z1"] = p.z1, row["higher_floor_z"] = p.highZ, row["lower_floor_z"] = p.lowZ, row["stem_top_z"] = p.stemTop;
      row["clear_mm"] = std::round(p.clear), row["passable"] = p.passable;
      row["concrete_less_m3"] = r3(p.concreteM3), row["wall_mm"] = p.wall, row["form_less_m2"] = r3(p.formLessM2()), row["form_more_m2"] = r3(p.formMoreM2());
      row["reinforcement"] = p.reinforcement.empty() ? json("未入力") : p.reinforcement;
      const DeepBar cut = stepStemCut(document, plan, p.no);
      row["stem_bars_cut"] = cut.given ? json{{"bar", cut.bar}, {"count", cut.count}, {"each_mm", std::round(cut.eachMm)}, {"how", cut.how}} : json(cut.how);
    }
    for (const json& r : m.at("step_passages"))
      if (r.value("no", 0) == p.no && r.contains("moved_from")) row["moved_from"] = r.at("moved_from");
    out.push_back(std::move(row));
  }
  return out;
}

json stepWaysJson(const Document& document, const ObjectId& plan) {
  json out = json::array();
  for (const UnderfloorWay& w : underfloorReach(document).ways)
    if (w.plan == plan)
      out.push_back({{"zone", w.zone}, {"other", w.other}, {"by", w.by}, {"passable", w.passable}, {"clear_mm", w.by == "none" ? json() : json(std::round(w.clear))},
                     {"passage", w.passage ? json(w.passage) : json()}, {"text", w.words}});
  return out;
}

std::vector<std::string> stepRowNotes(const json& rows) {
  std::vector<std::string> out;
  if (!rows.is_array()) return out;
  for (const json& r : rows) {
    const std::string name = "段差の人通口 " + std::to_string(r.value("no", 0)) + "（" + sizeWords(r.value("width", 0.0), r.value("height", 0.0), r.value("sill", 0.0)) + "）";
    const auto point = [](const json& at) { return "(" + whole(at[0].get<double>()) + ", " + whole(at[1].get<double>()) + ")"; };
    if (r.value("status", std::string()) == "off")
      out.push_back(name + "は、掘り下げた所か立上りが変わって合わなくなったので開けていません：" + r.value("why", std::string()) + "。位置か寸法を直すか、入力から外します（入力は残しています）。");
    else if (r.contains("moved_from"))
      out.push_back(name + "は、掘り下げた所と一緒に " + point(r.at("moved_from")) + " から " + point(r.at("at")) + " へ動かしました。位置を確かめます（要確認）。");
  }
  return out;
}

draw::Table stepPassageTable(const Document& document) {
  draw::Table t;
  t.title = "基礎の段差の人通口の表";
  t.headers = {"番号・所", "幅×高さ mm", "下端・上端 mm（高い側の底盤から）", "通れる高さ", "減るコンクリート m³", "型枠 m²（減る／増える）", "切れる立上りの縦筋"};
  for (const ObjectId& plan : plansWith(document))
    for (const StepPassage& p : stepPassages(document, plan)) {
      const std::string name = std::to_string(p.no) + (p.made ? "　" + p.places + "の間" : "");
      if (!p.made) {
        t.rows.push_back({name, whole(p.width) + "×" + whole(p.height), whole(p.sill) + "・" + whole(p.sill + p.height), "開けていない：" + p.why, "—", "—", "—"});
        continue;
      }
      const DeepBar cut = stepStemCut(document, plan, p.no);
      t.rows.push_back({name, whole(p.width) + "×" + whole(p.height), whole(p.sill) + "・" + whole(p.sill + p.height), stepPassageWords(p), decimals(p.concreteM3, 3),
                        decimals(p.formLessM2(), 2) + "／" + decimals(p.formMoreM2(), 2),
                        cut.given ? cut.bar + " " + std::to_string(cut.count) + " 本 × " + whole(cut.eachMm) + " mm（計算）" : cut.how});
    }
  if (t.rows.empty()) return t;
  t.notes = {kStepPassageUnjudged,
             "幅・高さ・位置は人が決めた値です。人通口の寸法を決めた法令の値は、読んだ範囲では見つかっていません。",
             "コンクリートの減る量は作った形から、型枠は壁の両面が減り、開口の両脇と上の面が増えるとして数えています（下の面は数えていません）。基礎のコンクリートの形には、開けた分をもう引いてあります。"};
  return t;
}

std::optional<draw::View> stepPassageDetailView(const Document& document) {
  using draw::Item;
  using draw::Pen;
  // One of those made: first one whose bars are given.
  std::optional<StepPassage> one;
  int made = 0;
  for (const ObjectId& plan : plansWith(document))
    for (const StepPassage& p : stepPassages(document, plan)) {
      if (!p.made) continue;
      ++made;
      if (!one || (one->reinforcement.empty() && !p.reinforcement.empty())) one = p;
    }
  if (!one) return std::nullopt;
  const StepPassage& p = *one;
  const json m = manifestOf(document, p.plan);
  const json in = m.value("inputs", json::object()), rebar = in.value("rebar", json::object());
  const double thick = in.value("type", std::string("strip")) == "mat" ? in.value("slab_thickness", 150.0) : in.value("footing_thickness", 150.0);
  const double cover = rebar.is_object() ? rebar.value("cover_stem", 40.0) : 40.0;
  const json& rf = p.reinforcement;
  const double extend = rf.value("extend", 0.0), anchorage = rf.value("anchorage", 0.0), w = p.width / 2;
  // Heights from the lower side's floor.
  const double o0 = p.z0 - p.lowZ, o1 = p.z1 - p.lowZ, high = p.highZ - p.lowZ, top = p.stemTop - p.lowZ;
  const double half = w + std::max(600.0, extend + 300);
  const auto P = [](double u, double v) { return gp_Pnt2d(u, v); };
  draw::View view;
  view.spec.kind = draw::ViewKind::Elevation;
  view.spec.title = "構造詳細図（段差の人通口）";
  const auto poly = [&](Pen pen, std::vector<gp_Pnt2d> points, bool closed) {
    Item l;
    l.kind = Item::Kind::Polyline;
    l.pen = pen;
    l.closed = closed;
    l.points = std::move(points);
    view.items.push_back(std::move(l));
  };
  const auto dim = [&](gp_Pnt2d a, gp_Pnt2d b, gp_Vec2d offset) { view.dimensions.push_back({a, b, offset, whole(a.Distance(b))}); };
  const auto name = [&](gp_Pnt2d at, const std::string& text, bool area) {
    view.bracingMarks.push_back({at, text, 2.5});
    view.bracingMarks.back().area = area;
  };
  poly(Pen::Visible, {P(-half, 0), P(half, 0), P(half, top), P(-half, top)}, true);
  poly(Pen::Cut, {P(-w, o0), P(w, o0), P(w, o1), P(-w, o1)}, true);
  poly(Pen::Cut, {P(-half, 0), P(-half, -thick), P(half, -thick), P(half, 0)}, true);
  if (high > 1) {
    poly(Pen::Hidden, {P(-half, high), P(half, high)}, false);  // behind the wall
    if (high - thick > 1) poly(Pen::Hidden, {P(-half, high - thick), P(half, high - thick)}, false);
    name(P(-half + 200, high - thick / 2), "向こう側の底盤", true);
  }
  name(P(-half + 250, -thick / 2), "掘り下げた底盤", true);
  name(P(0, (o0 + o1) / 2), "人通口 幅 " + whole(p.width) + "×高さ " + whole(p.height), true);
  name(P(half - 150, high > 1 ? high / 2 : top / 2), "段差の壁", true);
  dim(P(-w, o0), P(w, o0), gp_Vec2d(0, -(o0 + thick + 200)));
  dim(P(half, o0), P(half, o1), gp_Vec2d(200, 0));
  dim(P(half, o1), P(half, top), gp_Vec2d(200, 0));
  if (p.sill > 0.5) dim(P(half, high), P(half, o0), gp_Vec2d(200, 0));
  if (high > 1) dim(P(half, 0), P(half, high), gp_Vec2d(200, 0));
  dim(P(half, 0), P(half, top), gp_Vec2d(500, 0));
  std::vector<std::string> open;
  if (rf.contains("bar") && rf.contains("extend")) {
    const std::string bar = rf.at("bar").get<std::string>();
    const auto rows = [&](const char* key, double edge, double way, double room, const char* words) {
      if (!rf.contains(key)) return open.push_back(std::string(words) + "の本数");
      const int n = rf.at(key).get<int>();
      for (int k = 0; k < n; ++k) {
        const double off = std::min(cover, room / 2) + (n > 1 ? k * std::min(100.0, std::max(0.0, room - 2 * cover) / (n - 1)) : 0.0);
        poly(Pen::Visible, {P(-w - extend, edge + way * off), P(w + extend, edge + way * off)}, false);
      }
      if (n) name(P(w + extend / 2, edge + way * std::min(cover, room / 2)), std::string(words) + " " + std::to_string(n) + "-" + bar + "（" + whole(extend) + "＋幅＋" + whole(extend) + "）", false);
    };
    rows("over", o1, 1, top - o1, "上の横筋");
    rows("under", o0, -1, std::max(o0, 0.0) + thick, "下の横筋");
  } else open.push_back("横筋（径・延ばし）");
  if (rf.contains("diagonal") && rf.contains("anchorage")) {
    // At each corner, 45°, as far as the concrete goes: the rest of the anchorage is told, not drawn out of the wall.
    const double a = anchorage / std::sqrt(2.0);
    bool shortOf = false;
    for (const double side : {-1.0, 1.0})
      for (const bool up : {true, false}) {
        const double s = up ? 1 : -1, edge = up ? o1 : o0, room = up ? top - o1 : o0 + thick;
        const double rise = std::min(a, std::max(0.0, room - 2 * cover));
        shortOf = shortOf || rise < a - 1;
        poly(Pen::Visible, {P(side * (w + a), edge + s * (cover - a)), P(side * (w - rise), edge + s * (cover + rise))}, false);
      }
    name(P(-w - a / 2, o0 - cover + a / 2),
         "斜め筋 " + (rf.contains("corner") ? "計 " + std::to_string(rf.at("corner").get<int>()) + "-" : std::string()) + rf.at("diagonal").get<std::string>() + "（定着 " + whole(anchorage) + "）", false);
    if (!rf.contains("corner")) open.push_back("斜め筋の本数");
    if (shortOf) view.calculationNotes.push_back("要確認：斜め筋の定着 " + whole(anchorage) + " mm は、開口の上か下に残るコンクリートの中に 45° のままでは入りません（入る所までを描いています。納まりは設計で決めます）。");
  } else open.push_back("斜め筋（径・定着）");
  if (rf.contains("side")) {
    const json& side = rf.at("side");
    if (side.contains("count")) {
      const int n = side.at("count").get<int>();
      for (int k = 0; k < n; ++k)
        for (const double s : {-1.0, 1.0}) poly(Pen::Visible, {P(s * (w + cover + 100.0 * k), std::max(0.0, o0 - 200)), P(s * (w + cover + 100.0 * k), std::min(top - cover, o1 + 200))}, false);
      if (n) name(P(-w - cover, (o0 + o1) / 2), "脇の縦筋 片側 " + std::to_string(n) + "-" + side.at("bar").get<std::string>(), false);
    } else open.push_back("脇の縦筋の本数");
  } else open.push_back("脇の縦筋");
  std::string words;
  for (const std::string& o : open) words += (words.empty() ? "" : "・") + o;
  view.calculationNotes.push_back("低い側から壁を見た図です。人通口 " + std::to_string(p.no) + "、" + p.places + "の間。破線は向こう側の底盤。");
  view.calculationNotes.push_back("通れるか：" + stepPassageWords(p) + "。");
  if (rf.empty()) view.calculationNotes.push_back("開口の補強筋は 未入力 です（描いていません。構造の設計で決めます）。");
  else {
    if (!words.empty()) view.calculationNotes.push_back("開口の補強で 未入力 の物：" + words + "。構造の設計で決めて入れます。");
    view.calculationNotes.push_back("鉄筋は入力から描いた目印です（かぶりは" + std::string(rebar.is_object() && rebar.contains("cover_stem") ? "入力の値" : "描くための目安 40 mm") + "）。本数と長さは表「基礎の段差の配筋表（鉄筋の拾い）」。");
  }
  if (made > 1) view.calculationNotes.push_back("段差の人通口は全部で " + std::to_string(made) + " か所です。ほかの所の寸法は「基礎の段差の人通口の表」によります。");
  view.calculationNotes.push_back(kStepPassageUnjudged);
  return view;
}
}  // namespace sbr::doc
