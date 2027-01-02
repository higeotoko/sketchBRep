// docs/358: 柱頭・柱脚の接合方法の N 値計算法 (令第47条第1項, 平12建告第1460号), as the MLIT manual
// 「改正建築基準法 ２階建ての木造一戸建て住宅（軸組構法）等の確認申請・審査マニュアル」(2024年11月 第3版) gives
// it on pp.100-102 (図3-19, 表3-14), with its 正誤表 (2024-11-27: the formulas on p.101).
#include "sbr/ConstructionWall.h"
#include "sbr/FrameLine.h"  // lane outerface1: by the line a timber belongs to
#include "sbr/ConstructionFrame.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include <Bnd_Box.hxx>

namespace sbr::construction {
namespace {
using json = nlohmann::json;

// 表3-14 (manual p.102), by brace class: 0 木材15×90以上又は鉄筋φ9以上, 1 木材30×90以上, 2 木材45×90以上,
// 3 木材90×90以上.
constexpr double kOneHead[4] = {0, 0.5, 0.5, 2.0};    // 柱の片側のみ, the brace's top end on this column
constexpr double kOneFoot[4] = {0, -0.5, -0.5, -2.0};  // 柱の片側のみ, its bottom end on this column
// 柱の両側, both braces' top ends on this column (rows and columns: the two braces' classes).
constexpr double kBothHead[4][4] = {{0, 0.5, 0.5, 2.0}, {0.5, 1.0, 1.0, 2.5}, {0.5, 1.0, 1.0, 2.5}, {2.0, 2.5, 2.5, 4.0}};
// 柱の両側, one brace's top end and the other's bottom end on this column (rows: the one at the head; columns:
// the one at the foot), as printed.
constexpr double kHeadFoot[4][4] = {{0, -0.5, -0.5, 2}, {0.5, 0.5, 0, 1.5}, {0.5, 0.5, 0.5, 1.5}, {2.0, 1.5, 1.5, 2.0}};
// 柱の両側, たすきがけ on one side and a brace whose top end is on this column on the other (by that brace's class;
// the same for every たすきがけ).
constexpr double kCrossHead[4] = {0, 0.5, 0.5, 2.0};
// Both bottom ends on the column, たすきがけ with a bottom end, たすきがけ on both sides, たすきがけ on one side only: 0.

// 告示1460号 表三 (い)～(ぬ) by the N value, as the manual's 使用金物一覧 gives them.
struct Joint {
  double upTo;
  const char* mark;
  const char* name;
};
constexpr Joint kJoints[] = {
    {0.0, "(い)", "短ほぞ差し及びかすがい打ち"},
    {0.65, "(ろ)", "長ほぞ差し込み栓又はかど金物 CP-L"},
    {1.0, "(は)", "山形プレート VP 又はかど金物 CP-T"},
    {1.4, "(に)", "羽子板ボルト又は短冊金物（スクリュー釘なし）"},
    {1.6, "(ほ)", "羽子板ボルト又は短冊金物（スクリュー釘あり）"},
    {1.8, "(へ)", "10kN 引き寄せ金物"},
    {2.8, "(と)", "15kN 引き寄せ金物"},
    {3.7, "(ち)", "20kN 引き寄せ金物"},
    {4.7, "(り)", "25kN 引き寄せ金物"},
    {5.6, "(ぬ)", "15kN 引き寄せ金物×2"},
};

}  // namespace

const std::vector<JointMethod>& jointMethods() {
  // docs/382: the abbreviations as the manual's sample 使用金物一覧 (10-11) writes them.
  static const char* abbreviations[] = {"カスガイ", "CP-L", "VP", "SB-F2", "SB-F", "HD-B10", "HD-B15", "HD-B20", "HD-B25", "HD-B15×2"};
  static const std::vector<JointMethod> all = [] {
    std::vector<JointMethod> out;
    std::size_t i = 0;
    for (const Joint& j : kJoints) out.push_back({j.upTo, j.mark, j.name, abbreviations[i++]});
    return out;
  }();
  return all;
}

namespace {

int braceClass(const geom::Section& s) {
  const double t = std::min(s.width, s.depth), b = std::max(s.width, s.depth);
  constexpr double e = 1e-6;  // lane ruleedge1: the sections are 「以上」: 29.6 is not a 30
  if (b < 90 - e) return -1;
  if (t >= 90 - e) return 3;
  if (t >= 45 - e) return 2;
  if (t >= 30 - e) return 1;
  if (t >= 15 - e) return 0;
  return -1;
}

struct Brace {
  int floor = 0;
  gp_Pnt low, high;  // its ends, world
  int cls = -1;
  std::string id;    // lane joint1
};
struct WallPart {
  int floor = 0;
  std::string direction;
  double line = 0, a = 0, b = 0;  // along: a < b
  double ratio = 0;               // 壁倍率 used for N: braceRatio + otherRatio
  // docs/lanes/smallrules.md (A1-5): the 筋かい's part (after the reduction for height) and the rest (面材・木ずり・準耐力壁等),
  // as they are (not capped at 7, 国住指第147号).
  double braceRatio = 0, otherRatio = 0;
  double heightMm = 0;
  bool brace = false;
  bool semi = false;
  std::string specName, jointTable;  // the specification's name and its `joint_table` (A1-3)
  double specRatio = 0;              // the specification's ratio in the table (docs/lanes/rules-struct)
  std::string table2Item;            // its 告示1100号 別表第二 item, when given
  std::string id;                    // lane joint1: the wall's id in the calculation
  double rawOther = 0;               // lane joint1: otherRatio with every 準耐力壁等 as it is
};
struct Side {
  enum Kind { None, Head, Foot, Cross } kind = None;
  int cls = -1;
};
const char* sideName(Side::Kind k) {
  switch (k) {
    case Side::Head: return "柱頭に筋かい";
    case Side::Foot: return "柱脚に筋かい";
    case Side::Cross: return "たすき掛け";
    default: return "筋かいなし";
  }
}

std::optional<double> correction(const Side& l, const Side& r, std::string& why) {
  const auto need = [&](const Side& s) {
    if (s.cls < 0) why = "筋かいの断面が表3-14の区分（15×90・30×90・45×90・90×90以上）に当たりません";
    return s.cls >= 0;
  };
  if (l.kind == Side::None && r.kind == Side::None) return 0.0;
  if (l.kind == Side::None || r.kind == Side::None) {
    const Side& s = l.kind == Side::None ? r : l;
    if (s.kind == Side::Cross) return 0.0;
    if (!need(s)) return std::nullopt;
    return s.kind == Side::Head ? kOneHead[s.cls] : kOneFoot[s.cls];
  }
  if (l.kind == Side::Cross || r.kind == Side::Cross) {
    const Side& other = l.kind == Side::Cross ? r : l;
    if (other.kind != Side::Head) return 0.0;
    if (!need(other)) return std::nullopt;
    return kCrossHead[other.cls];
  }
  if (l.kind == Side::Foot && r.kind == Side::Foot) return 0.0;
  if (!need(l) || !need(r)) return std::nullopt;
  if (l.kind == Side::Head && r.kind == Side::Head) return kBothHead[l.cls][r.cls];
  const Side& head = l.kind == Side::Head ? l : r;
  const Side& foot = l.kind == Side::Head ? r : l;
  return kHeadFoot[head.cls][foot.cls];
}

double heightFactor(double mm) { return (mm <= 3200 + 1e-6 ? 2700.0 : mm) / 2700.0; }
}  // namespace

// `parts` (lane joint1): instead of the N values, what they are read from: every column of the frame with the walls and
// 筋かい on its sides (columnJointParts).
static Result<std::string> columnNValuesMade(const doc::Document& d, bool parts = false) {
  using R = Result<std::string>;
  try {
    json out{{"basis",
              "柱頭・柱脚の接合方法：N値計算法（令第47条第1項、平12建告第1460号）。式・係数・補正値は国土交通省「改正建築基準法 "
              "２階建ての木造一戸建て住宅（軸組構法）等の確認申請・審査マニュアル」2024年11月 第3版 pp.100-102（図3-19、表3-14）"
              "と同正誤表（2024年11月27日）、接合方法は同マニュアル（経過措置対応版）の使用金物一覧（告示1460号 表三）による。"},
             {"columns", json::array()},
             {"others", json::array()},  // lane housefix2: the columns with no bearing wall
             {"reasons", json::array()}};
    const auto fail = [&](const std::string& why) {
      out["status"] = "not_evaluated";
      out["reasons"].push_back(why);
      return R(out.dump());
    };
    if (d.settings().wallCalculation.empty() || d.settings().wallCalculation == "{}")
      return fail("壁量の計算の入力がありません（N値は耐力壁の倍率と配置から求めます）");
    const json in = json::parse(normalizeWallInputs(d.settings().wallCalculation));
    const auto checked = checkWallQuantity(d);
    if (!checked) return fail("壁量の計算を読めません：" + checked.error());
    const json report = json::parse(*checked);
    const json floors = in.value("floors", json::array());
    if (floors.empty() || floors.size() > 2) return fail("階が1〜2の壁量の計算に限ります");
    if (!wallFloorsInOrder(floors)) return fail("階の順が下から上になっていません（1 階を先に入れます）");  // lane lawsafe1
    std::map<std::string, int> floorIndex;  // id -> 1, 2 (in the order given, the lowest first)
    std::map<int, std::array<double, 4>> plan;  // x0, x1, y0, y1
    std::map<int, std::string> floorName, floorId;
    for (std::size_t k = 0; k < floors.size(); ++k) {
      const int f = static_cast<int>(k) + 1;
      floorIndex[floors[k].at("id").get<std::string>()] = f;
      floorName[f] = floors[k].value("name", floors[k].at("id").get<std::string>());
      floorId[f] = floors[k].at("id").get<std::string>();
      if (floors[k].contains("plan")) {
        const auto& p = floors[k].at("plan");
        plan[f] = {p.at("x").at(0).get<double>(), p.at("x").at(1).get<double>(), p.at("y").at(0).get<double>(),
                   p.at("y").at(1).get<double>()};
      }
    }
    const int storeys = static_cast<int>(floors.size());
    // The walls: their intervals and 壁倍率 (準耐力壁等 at 0 unless over 1.5, manual p.101 ※).
    std::map<std::string, double> heights;
    std::map<std::string, bool> braced;
    std::map<std::string, std::pair<std::string, std::string>> specOf;  // wall id -> spec name, joint_table
    std::map<std::string, std::pair<double, std::string>> specMore;     // wall id -> spec ratio, table2_item
    const json tableEntries = in.at("table_snapshot").is_object() ? in.at("table_snapshot").value("entries", json::object()) : json::object();
    for (const auto& w : in.value("walls", json::array())) {
      if (w.contains("height_mm") && w.at("height_mm").is_number()) heights[w.at("id")] = w.at("height_mm").get<double>();
      std::string spec = w.value("spec", std::string());
      // docs/lanes/smallfix3.md: a wall of 筋かい and 面材等 together (spec + spec2) is a braced wall; the 筋かい's entry tells
      // its frame (the 面材等's part comes in through other_ratio).
      if (const std::string second = w.value("spec2", std::string());
          !second.empty() && tableEntries.contains(second) && tableEntries.at(second).value("brace", false))
        spec = second;
      braced[w.at("id")] = tableEntries.contains(spec) && tableEntries.at(spec).value("brace", false);
      if (tableEntries.contains(spec)) {
        const json& e = tableEntries.at(spec);
        specOf[w.at("id")] = {e.value("name", spec), e.value("joint_table", std::string())};
        // docs/lanes/rules-struct (A1-3): the entry's own ratio and its 告示1100号 別表第二 item tell the 構造用合板等 row.
        specMore[w.at("id")] = {e.contains("ratio") && e.at("ratio").is_number() ? e.at("ratio").get<double>() : 0.0,
                                e.contains("table2_item") && e.at("table2_item").is_string() ? e.at("table2_item").get<std::string>()
                                                                                              : std::string()};
      }
      // Lane refbuild1: 面材 on both faces is no row of 告示1460号's tables (they are for one specification): the N value only.
      if (const std::string second = w.value("spec2", std::string());
          !second.empty() && !braced[w.at("id")] && tableEntries.contains(second) && tableEntries.contains(spec)) {
        const json &e1 = tableEntries.at(spec), &e2 = tableEntries.at(second);
        specOf[w.at("id")] = {second == spec ? e1.value("name", spec) + "（両面）" : e1.value("name", spec) + " ＋ " + e2.value("name", second),
                              std::string()};
        specMore[w.at("id")] = {e1.value("ratio", 0.0) + e2.value("ratio", 0.0), std::string()};
      }
    }
    // Lane bugfix1: 準耐力壁等 count 0 in the 柱頭・柱脚 check only when, on every storey both ways, the 準耐力壁等 counted
    // in the 存在壁量 are 1/2 of the 必要壁量 or less (国住指第147号 第4 3、p.7〜8、read 2026-12-17: 「各階・各方向いずれも
    // ２分の１以下である場合は…壁倍率は０とすることが選択できる」; over it: 「存在壁量に算入した全ての準耐力壁等を含めて」).
    // The 必要壁量 is the 告示1100号 第三第一号's (the earthquake's), as the 1/2 rule of the wall quantity reads it.
    bool semiAsZero = true;
    for (const auto& r : report.value("rows", json::array())) {
      const json semiM = r.value("semi_m", json()), need = r.value("earthquake_m", json());
      if (semiM.is_number() && need.is_number() && semiM.get<double>() > need.get<double>() / 2 + 1e-10) semiAsZero = false;
    }
    out["semi_walls_as_zero"] = semiAsZero;  // lane bugfix1
    std::vector<WallPart> walls;
    // Lane auditfix1 (審査 A-4): the walls not counted for a brace through an opening. Their columns are 未評価: left out, the
    // N values there came out smaller than with the brace, as if settled. Lane wallpart1 (docs/406 その 33): every wall left out of
    // the wall quantity, whatever the reason: the columns at it are never told to be enough.
    std::vector<WallPart> through;
    std::vector<std::string> throughWhy;
    int unevaluated = 0;
    json openWalls = json::array();  // lane joint1: the walls left out, where they are
    for (const auto& w : report.value("walls", json::array())) {
      if (w.value("status", std::string()) != "evaluated" || !w.contains("start") || !w.contains("end")) {
        ++unevaluated;
        if (parts) openWalls.push_back(w);
        if (w.contains("start") && w.contains("end")) {
          WallPart p;
          p.floor = floorIndex.count(w.at("floor").get<std::string>()) ? floorIndex.at(w.at("floor").get<std::string>()) : 0;
          p.direction = w.at("direction");
          const int along = p.direction == "X" ? 0 : 1;
          const double s = w.at("start").at(along).get<double>(), e = w.at("end").at(along).get<double>();
          p.line = w.at("start").at(1 - along).get<double>();
          p.a = std::min(s, e), p.b = std::max(s, e);
          through.push_back(p);
          throughWhy.push_back(w.contains("through_opening") ? std::string("付く耐力壁の筋かいが開口の中を通っています（壁が未評価）")
                                                             : "付く耐力壁 " + w.at("id").get<std::string>() + " を壁量に数えていないので、要確認です（訳は壁量の内訳）");
        }
        continue;
      }
      WallPart p;
      p.floor = floorIndex.count(w.at("floor").get<std::string>()) ? floorIndex.at(w.at("floor").get<std::string>()) : 0;
      p.direction = w.at("direction");
      const double ax = w.at("start").at(0).get<double>(), ay = w.at("start").at(1).get<double>(),
                   bx = w.at("end").at(0).get<double>(), by = w.at("end").at(1).get<double>();
      const bool x = p.direction == "X";
      p.line = x ? ay : ax;
      p.a = std::min(x ? ax : ay, x ? bx : by);
      p.b = std::max(x ? ax : ay, x ? bx : by);
      const double ratio = w.value("ratio", 0.0);
      const bool semi = w.value("kind", std::string()) == "semi";
      // docs/lanes/smallrules.md (A1-5): the ratios after the reduction for height (αh, 筋かい only: 「必要な壁量等の基準に関する
      // 補足資料」: N値計算法等においても低減後の壁倍率), not capped at 7 (国住指第147号).
      if (semi) p.otherRatio = !semiAsZero || ratio > 1.5 + 1e-9 ? ratio : 0.0;
      else if (w.contains("brace_ratio") || w.contains("other_ratio")) {
        p.braceRatio = w.value("brace_ratio", 0.0);
        p.otherRatio = w.value("other_ratio", 0.0);
      } else p.otherRatio = ratio;
      p.ratio = p.braceRatio + p.otherRatio;
      p.id = w.at("id").get<std::string>();
      p.rawOther = semi ? ratio : p.otherRatio;
      p.heightMm = heights.count(w.at("id")) ? heights.at(w.at("id")) : 0;
      p.brace = braced.count(w.at("id")) && braced.at(w.at("id"));
      p.semi = semi;
      if (specOf.count(w.at("id"))) std::tie(p.specName, p.jointTable) = specOf.at(w.at("id"));
      if (specMore.count(w.at("id"))) std::tie(p.specRatio, p.table2Item) = specMore.at(w.at("id"));
      walls.push_back(p);
    }
    if (unevaluated > 0)
      out["reasons"].push_back("壁量の計算で未評価の壁が " + std::to_string(unevaluated) + " 枚あります（N値には入れていません）");
    // The storeys: the frame's stage of each member (1階軸組 / 2階軸組); a through column (通し柱, made with the first
    // storey) stands in both.
    const auto floorOfLayer = [](const std::string& layer) { return layer == "2階軸組" ? 2 : layer == "1階軸組" ? 1 : 0; };
    // The frame's columns (plan points per storey) and braces.
    std::map<int, std::vector<std::pair<gp_Pnt2d, std::string>>> columns;
    std::vector<Brace> braces;
    bool secondFrame = false;  // lane lawsafe1: the frame has a second storey, in the inputs or not
    // docs/360: the frame's column joints (column_connection) by their frame keys: a first-storey column column/i/j/1
    // has column/i/j/foot and column/i/j/head (a through column's head at the eaves), a second-storey one
    // column/i/j/2/foot and column/i/j/2/head (ConstructionFrame verticals()).
    std::map<std::string, std::string> hardware;  // frame key -> object id
    const std::map<std::string, std::string> installed = doc::Modeler::columnJointsOf(d);  // lane fix2: the 金物 put
    for (const doc::Object& o : d.objects()) {
      const auto kind = o.attributes.find("kind");
      if (kind != o.attributes.end() && kind->second == "column_connection" && o.attributes.count("frame_key"))
        hardware[o.attributes.at("frame_key")] = o.id;
      if (kind == o.attributes.end() || o.shape.IsNull()) continue;
      if (floorOfLayer(o.layer) == 2) secondFrame = true;
      if (kind->second == "column" || kind->second == "through_column") {
        const Bnd_Box b = construction::lineBounds(d, o);
        if (b.IsVoid()) continue;
        double x0, y0, z0, x1, y1, z1;
        b.Get(x0, y0, z0, x1, y1, z1);
        const gp_Pnt2d p((x0 + x1) / 2, (y0 + y1) / 2);
        const std::string key = o.attributes.count("frame_key") ? o.attributes.at("frame_key") : o.name;
        const bool through = kind->second == "through_column";
        const int f = floorOfLayer(o.layer);
        if (f == 0) continue;  // not a frame column
        columns[f].push_back({p, key + (through ? "（通し柱）" : "")});
        if (through && storeys == 2) columns[2].push_back({p, key + "（通し柱）"});
      } else if (kind->second == "brace") {
        const auto member = frameMemberObject(d, o);
        const doc::Object& part = member ? *member : o;
        const auto* linear = std::get_if<doc::LinearMember>(&part.recipe.base);
        if (!linear) continue;
        const gp_Trsf w = d.worldTransform(part);
        gp_Pnt a = linear->start.Transformed(w), c = linear->end.Transformed(w);
        if (a.Z() > c.Z()) std::swap(a, c);
        const int f = floorOfLayer(o.layer);
        if (f == 0) continue;
        braces.push_back({f, a, c, braceClass(linear->section), o.id});
      }
    }
    if (columns.empty()) return fail("架構の柱がありません（generate_frame）");
    // Lane structaudit2: a wall is read at the columns it touches (1 mm): with no column at one of its ends, or its line off them, its
    // pull there is in no column's value. The columns that could have it, of each storey it comes down through, are 未評価: the nearest one, and (lane
    // structfig1) the nearest on either side along the wall's line, for the beam over an end between two columns gives each a share. Not the column at
    // the wall's other end: what comes to it is against its own pull.
    struct Loose {
      std::string id, text;
      gp_Pnt2d at;
      int floor = 0;
      double ratio = 0, raw = 0;                // as the N value / as the pull counts it
      std::map<int, std::vector<gp_Pnt2d>> nearest;  // storey -> those columns
    };
    std::vector<Loose> loose;
    for (const WallPart& w : walls)
      for (const double end : {w.a, w.b}) {
        Loose l;
        l.at = w.direction == "X" ? gp_Pnt2d(end, w.line) : gp_Pnt2d(w.line, end);
        const auto near1 = [&](const auto& c) { return std::abs(c.first.X() - l.at.X()) <= 1.0 && std::abs(c.first.Y() - l.at.Y()) <= 1.0; };
        if (std::any_of(columns[w.floor].begin(), columns[w.floor].end(), near1)) continue;
        l.id = w.id, l.floor = w.floor, l.ratio = w.ratio, l.raw = w.braceRatio + w.rawOther;
        if (l.raw <= 0) continue;
        double off = 0;
        for (int f = w.floor; f >= 1; --f) {
          double least = 1e300;
          const bool x = w.direction == "X";
          std::optional<gp_Pnt2d> nearest, before, after;
          const double here = x ? l.at.X() : l.at.Y();
          for (const auto& c : columns[f]) {
            if (const double far1 = c.first.Distance(l.at); far1 < least) least = far1, nearest = c.first;
            const double along = x ? c.first.X() : c.first.Y(), off1 = (x ? c.first.Y() : c.first.X()) - w.line;
            if (std::abs(off1) > 60) continue;
            auto& side = along < here ? before : after;
            if (!side || std::abs(along - here) < std::abs((x ? side->X() : side->Y()) - here)) side = c.first;
          }
          // Lane structverify3: no column on one side of it on that line: the beam there is held by beams across it (the nearest column on each side of
          // the line), or goes on past its last column (the next one in feels the lever too).
          std::vector<gp_Pnt2d> far;
          if (!before || !after) {
            std::optional<gp_Pnt2d> low, high, next;
            const auto last = before ? before : after;
            for (const auto& c : columns[f]) {
              const double off1 = (x ? c.first.Y() : c.first.X()) - w.line;
              if (std::abs(off1) > 60) {
                auto& side = off1 < 0 ? low : high;  // (of the beam across at that end before any other)
                const auto across = [&](const gp_Pnt2d& p) { return std::pair(std::abs((x ? p.X() : p.Y()) - here) > 60, p.Distance(l.at)); };
                if (!side || across(c.first) < across(*side)) side = c.first;
              } else if (last && c.first.Distance(*last) > 1.0 && (!next || c.first.Distance(*last) < next->Distance(*last))) next = c.first;
            }
            for (const auto& c : {low, high, next})
              if (c) far.push_back(*c);
          }
          const gp_Pnt2d other = x ? gp_Pnt2d(end == w.a ? w.b : w.a, w.line) : gp_Pnt2d(w.line, end == w.a ? w.b : w.a);
          for (auto* side : {&before, &after})
            if (*side && (*side)->Distance(other) <= 1.0) side->reset();
          for (const auto& c : {nearest, before, after})
            if (c && std::none_of(l.nearest[f].begin(), l.nearest[f].end(), [&](const gp_Pnt2d& p) { return p.Distance(*c) < 1.0; })) l.nearest[f].push_back(*c);
          for (const gp_Pnt2d& c : far)
            if (c.Distance(other) > 1.0 && std::none_of(l.nearest[f].begin(), l.nearest[f].end(), [&](const gp_Pnt2d& p) { return p.Distance(c) < 1.0; })) l.nearest[f].push_back(c);
          if (f == w.floor) off = least;
        }
        l.text = "壁「" + w.id + "」の端（X " + std::to_string(std::lround(l.at.X())) + "・Y " + std::to_string(std::lround(l.at.Y())) + "）に柱がありません" +
                 (off < 1e299 ? "（いちばん近い柱まで " + std::to_string(std::lround(off)) + " mm）" : std::string()) + "。壁の座標を柱の芯に合わせるか、柱を立てます" +
                 (w.semi ? "（準耐力壁等なので、壁の計算から外しても構いません。壁の耐力はその分小さくなります）" : "");
        loose.push_back(std::move(l));
      }
    // Per storey, per column, per direction: the difference of the wall ratios on its two sides and its brace
    // correction.
    struct Dir {
      bool walls = false;
      double left = 0, right = 0, corr = 0, a = 0, heightMm = 0;
      double braceLeft = 0, braceRight = 0;  // docs/lanes/smallrules.md: the 筋かい's parts of left / right
      Side l, r;
      std::string why;
    };
    const auto evaluate = [&](int f, const gp_Pnt2d& p, const std::string& dir) {
      Dir r;
      const bool x = dir == "X";
      const double t = x ? p.X() : p.Y(), line = x ? p.Y() : p.X();
      bool braceWallLeft = false, braceWallRight = false;
      for (const WallPart& w : walls) {
        if (w.floor != f || w.direction != dir || std::abs(w.line - line) > 1.0 || t < w.a - 1.0 || t > w.b + 1.0) continue;
        r.walls = true;
        r.heightMm = std::max(r.heightMm, w.heightMm);
        if (w.a < t - 1.0) r.left += w.ratio, r.braceLeft += w.braceRatio, braceWallLeft = braceWallLeft || w.brace;
        if (w.b > t + 1.0) r.right += w.ratio, r.braceRight += w.braceRatio, braceWallRight = braceWallRight || w.brace;
      }
      if (!r.walls) return r;
      for (const Brace& b : braces) {
        if (b.floor != f) continue;
        const double la = x ? b.low.Y() : b.low.X(), lb = x ? b.high.Y() : b.high.X();
        if (std::abs(la - line) > 1.0 || std::abs(lb - line) > 1.0) continue;
        const double ta = x ? b.low.X() : b.low.Y(), tb = x ? b.high.X() : b.high.Y();
        const bool footHere = std::abs(ta - t) < 1.0, headHere = std::abs(tb - t) < 1.0;
        if (!footHere && !headHere) continue;
        const double other = footHere ? tb : ta;
        Side& s = other < t ? r.l : r.r;
        const Side::Kind k = headHere ? Side::Head : Side::Foot;
        if (s.kind == Side::None) s.kind = k, s.cls = b.cls;
        else if (s.kind != k) s.kind = Side::Cross, s.cls = std::min(s.cls, b.cls);
      }
      if ((braceWallLeft && r.l.kind == Side::None) || (braceWallRight && r.r.kind == Side::None))
        r.why = "壁量の計算の筋かいの壁に、架構の筋かいが見つかりません（補正値を決められません）";
      else if ((r.l.kind != Side::None && r.left <= 0) || (r.r.kind != Side::None && r.right <= 0))
        r.why = "架構の筋かいが、壁量の計算の壁に入っていません";
      else if (r.heightMm <= 0)
        r.why = "壁の横架材の上端間の高さ（height_mm）がありません";
      else if (const auto c = correction(r.l, r.r, r.why)) {
        r.corr = *c;
        // docs/lanes/smallrules.md (A1-5): A = (the 筋かい's difference + the correction) + the 面材's difference, the
        // differences taken the same way round (the side with more 筋かい first), then its size: the way the joint
        // makers' material works it out for 面材 and 筋かい together (告示1460号 and the manual say nothing of it). The same
        // A with left and right swapped. With the 筋かい alike on both sides (no way round): the larger of the two.
        const double braceDiff = r.braceLeft - r.braceRight;
        const double otherDiff = (r.left - r.braceLeft) - (r.right - r.braceRight);
        if (std::abs(braceDiff) > 1e-9) r.a = std::abs(std::abs(braceDiff) + r.corr + (braceDiff > 0 ? otherDiff : -otherDiff));
        else r.a = std::abs(r.corr) + std::abs(otherDiff);
        // Lane wallsafe1: 筋かい and 面材 together, by the way of the push. The size of one sum let a 筋かい on one side and a 面材 on
        // the other cancel out, though one of them is there whichever way the push is: with the push to one side the 筋かい is
        // pressed (its 倍率 and 表3-14's ±), to the other pulled (its 倍率 less it), and the 面材 is the same both ways.
        // The pull on the column is the side's behind less the other's; the larger of the two ways, never less than before.
        if (std::abs(otherDiff) > 1e-9 && (r.l.kind != Side::None || r.r.kind != Side::None)) {
          const auto strength = [](const Side& s, bool left, double brace, double all, bool toPlus) {
            const double swing = (s.kind == Side::Head || s.kind == Side::Foot) && s.cls >= 0 ? kOneHead[s.cls] : 0.0;
            const bool pulled = (left == (s.kind == Side::Head)) == toPlus;
            return all - brace + std::max(0.0, brace + (pulled ? -swing : swing));
          };
          for (const bool toPlus : {true, false}) {
            const double left = strength(r.l, true, r.braceLeft, r.left, toPlus), right = strength(r.r, false, r.braceRight, r.right, toPlus);
            r.a = std::max(r.a, toPlus ? right - left : left - right);
          }
        }
      }
      return r;
    };
    // docs/368 (A1-4): 出隅 from the walls of the storey (any plan, L-shaped too): looking a little (300 mm) into the four
    // diagonal quarters round the column, a column with only one of them inside what the walls enclose is on an 出隅
    // (two: on a side; three: an 入隅; four: inside). Where the walls enclose nothing round it, the plan's rectangle
    // (the wall quantity's range) as before.
    std::map<int, std::vector<std::vector<gp_Pnt>>> enclosed;
    {
      std::vector<double> fl;  // lane lawsafe1: one level per storey (a second 1FL was read as the 2nd storey), no 地階
      for (const doc::FloorLevel& l : doc::storeysAboveGround(d)) fl.push_back(l.elevation);
      for (int f = 1; f <= static_cast<int>(fl.size()); ++f)
        enclosed[f] = doc::Modeler::enclosedOutlines(d, fl[static_cast<std::size_t>(f - 1)]);
    }
    const auto insideWalls = [&](int f, double x, double y) {
      const auto it = enclosed.find(f);
      if (it == enclosed.end()) return false;
      for (const auto& poly : it->second) {
        bool in = false;
        for (std::size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++)
          if ((poly[i].Y() > y) != (poly[j].Y() > y) &&
              x < (poly[j].X() - poly[i].X()) * (y - poly[i].Y()) / (poly[j].Y() - poly[i].Y()) + poly[i].X())
            in = !in;
        if (in) return true;
      }
      return false;
    };
    // Lane lshape: with no walls round it, a first-floor column is read against a generated frame's L-shaped plan
    // (its group's first_floor_outline, world mm) the same way, before the rectangle.
    std::vector<std::vector<gp_Pnt>> framePlans;
    for (const auto& o : d.objects()) {
      const auto it = o.attributes.find("first_floor_outline");
      if (it == o.attributes.end()) continue;
      const json points = json::parse(it->second, nullptr, false);
      if (!points.is_array() || points.size() < 4) continue;
      std::vector<gp_Pnt> poly;
      for (const auto& q : points)
        if (q.is_array() && q.size() == 2 && q[0].is_number() && q[1].is_number())
          poly.emplace_back(q[0].get<double>(), q[1].get<double>(), 0);
      if (poly.size() == points.size()) framePlans.push_back(std::move(poly));
    }
    const auto insideFrame = [&](double x, double y) {
      for (const auto& poly : framePlans) {
        bool in = false;
        for (std::size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++)
          if ((poly[i].Y() > y) != (poly[j].Y() > y) &&
              x < (poly[j].X() - poly[i].X()) * (y - poly[i].Y()) / (poly[j].Y() - poly[i].Y()) + poly[i].X())
            in = !in;
        if (in) return true;
      }
      return false;
    };
    const auto corner = [&](int f, const gp_Pnt2d& p) -> std::optional<bool> {
      int quarters = 0;
      for (const double sx : {-300.0, 300.0})
        for (const double sy : {-300.0, 300.0}) quarters += insideWalls(f, p.X() + sx, p.Y() + sy);
      if (quarters > 0) return quarters == 1;
      if (f == 1)
        for (const double sx : {-300.0, 300.0})
          for (const double sy : {-300.0, 300.0}) quarters += insideFrame(p.X() + sx, p.Y() + sy);
      if (quarters > 0) return quarters == 1;
      if (!plan.count(f)) return std::nullopt;
      const auto& q = plan.at(f);
      const bool onX = std::abs(p.X() - q[0]) < 1.0 || std::abs(p.X() - q[1]) < 1.0;
      const bool onY = std::abs(p.Y() - q[2]) < 1.0 || std::abs(p.Y() - q[3]) < 1.0;
      return onX && onY;
    };
    const auto inside = [&](int f, const gp_Pnt2d& p) {
      if (!plan.count(f)) return false;
      const auto& q = plan.at(f);
      return p.X() > q[0] - 1.0 && p.X() < q[1] + 1.0 && p.Y() > q[2] - 1.0 && p.Y() < q[3] + 1.0;
    };
    // Lane wallsafe1: whether a second storey stands over a first-storey column. The plan's rectangle took the notch of an L for a
    // storey (L 1.6 in place of 0.6: N too small), and without a plan the answer was no (A2 left out without a word). In this
    // order: a second-storey bearing wall over it; what the second storey's walls enclose; the plan's rectangle; a
    // second-storey column of the frame over it. None of them: not known.
    const auto secondOver = [&](const gp_Pnt2d& p) -> std::optional<bool> {
      for (const auto* list : {&walls, &through})
        for (const WallPart& w : *list) {
          const double t = w.direction == "X" ? p.X() : p.Y(), line = w.direction == "X" ? p.Y() : p.X();
          if (w.floor == 2 && std::abs(w.line - line) <= 1.0 && t >= w.a - 1.0 && t <= w.b + 1.0) return true;
        }
      if (const auto it = enclosed.find(2); it != enclosed.end() && !it->second.empty()) {
        for (const double sx : {-300.0, 300.0})
          for (const double sy : {-300.0, 300.0})
            if (insideWalls(2, p.X() + sx, p.Y() + sy)) return true;
        return false;
      }
      if (plan.count(2)) return inside(2, p);
      for (const auto& c : columns[2])
        if (c.first.Distance(p) < 1.0) return true;
      return std::nullopt;
    };
    // Lane within1 (decided 2027-01-02): a second-storey column at the tip of an overhang: no first-storey column under it, outside the first storey, nor
    // between two of its columns on one beam's line. Its pull goes down through the beam's lever, in no column's N: it waits, and the first-storey
    // columns the beam would hand it to (the nearest on its lines; none there: the nearest on each side) wait with it.
    const auto overhangTip = [&](const gp_Pnt2d& p) -> std::optional<std::vector<gp_Pnt2d>> {
      std::optional<gp_Pnt2d> line[2][2], side[2][2];  // [along X, along Y][before, after]
      const auto nearer = [&](std::optional<gp_Pnt2d>& best, const gp_Pnt2d& c) {
        if (!best || c.Distance(p) < best->Distance(p)) best = c;
      };
      for (const auto& c : columns[1]) {
        const double dx = c.first.X() - p.X(), dy = c.first.Y() - p.Y();
        if (std::hypot(dx, dy) <= 60) return std::nullopt;
        for (const int k : {0, 1}) {
          const double along = k == 0 ? dx : dy, off = k == 0 ? dy : dx;
          nearer(side[k][along > 0], c.first);
          if (std::abs(off) <= 60) nearer(line[k][along > 0], c.first);
        }
      }
      bool known = false, in = false;
      for (const double sx : {-100.0, 100.0})
        for (const double sy : {-100.0, 100.0}) in = in || insideWalls(1, p.X() + sx, p.Y() + sy) || insideFrame(p.X() + sx, p.Y() + sy);
      if (const auto it = enclosed.find(1); it != enclosed.end()) known = !it->second.empty();
      known = known || !framePlans.empty();
      if (!known && plan.count(1)) in = inside(1, p);
      if (in) return std::nullopt;
      std::vector<gp_Pnt2d> to;
      const auto add = [&](const std::optional<gp_Pnt2d>& c) {
        if (c && std::none_of(to.begin(), to.end(), [&](const gp_Pnt2d& q) { return q.Distance(*c) < 1.0; })) to.push_back(*c);
      };
      for (const int k : {0, 1}) {
        if (line[k][0] && line[k][1] && line[k][0]->Distance(*line[k][1]) <= 6000) return std::nullopt;  // a beam's span between two columns
        add(line[k][0]), add(line[k][1]);
      }
      if (to.empty())
        for (const int k : {0, 1}) add(side[k][0]), add(side[k][1]);
      return to;
    };
    struct Tip {
      gp_Pnt2d at;
      std::vector<gp_Pnt2d> to;
    };
    std::vector<Tip> tips;  // those with a pull (the second storey is gone through first)
    const auto jointOf = [](double n) -> std::optional<Joint> {
      for (const Joint& j : kJoints)
        if (n <= j.upTo + 1e-9) return j;
      return std::nullopt;
    };
    // docs/lanes/struct2 (A1-3): the 表一・表二 way (告示1460号 第二号ただし書きイ) beside the N value: from the 軸組の種類
    // of the bearing walls at the column (each side, each direction; 準耐力壁等 are not 耐力壁 and left out) and whether the
    // column (and the one above it) is on an 出隅, the strictest 表三 mark; only while the walls' 横架材の上端間 is 3.2 m or less.
    const auto tableWay = [&](int f, const gp_Pnt2d& p, const std::optional<bool>& isCorner, const std::optional<bool>& upperCorner,
                              bool upper) {
      json t{{"table", upper ? "表二" : "表一"}, {"frames", json::array()}, {"reasons", json::array()}};
      const auto reason = [&](const std::string& why) {
        if (std::find(t["reasons"].begin(), t["reasons"].end(), json(why)) == t["reasons"].end()) t["reasons"].push_back(why);
      };
      const auto frame = [&](const std::string& name) {
        if (std::find(t["frames"].begin(), t["frames"].end(), json(name)) == t["frames"].end()) t["frames"].push_back(name);
      };
      int best = -1;
      double height = 0;
      bool missingHeight = false, anyWall = false;
      std::vector<std::string> outsideWhy, notes;
      for (const std::string dir : {"X", "Y"}) {
        const Dir one = evaluate(f, p, dir);
        if (!one.walls) continue;
        anyWall = true;
        const bool x = dir == "X";
        const double at = x ? p.X() : p.Y(), line = x ? p.Y() : p.X();
        for (int side = 0; side < 2; ++side)
          for (const WallPart& w : walls) {
            if (w.floor != f || w.direction != dir || std::abs(w.line - line) > 1.0 || at < w.a - 1.0 || at > w.b + 1.0) continue;
            if (!(side == 0 ? w.a < at - 1.0 : w.b > at + 1.0) || w.semi || w.ratio <= 0) continue;
            if (w.heightMm <= 0) missingHeight = true;
            height = std::max(height, w.heightMm);
            JointTableFrame fr;
            if (w.brace) {
              const Side& s = side == 0 ? one.l : one.r;
              if (s.kind == Side::None || s.cls < 0) {
                reason(dir + "方向：筋かいの壁に、区分の分かる架構の筋かいが見つかりません");
                continue;
              }
              fr.kind = s.kind == Side::Cross ? JointTableFrame::Cross : JointTableFrame::Brace;
              fr.braceClass = s.cls;
              fr.footHere = s.kind == Side::Foot;
              static const char* sizes[] = {"15×90", "30×90", "45×90", "90×90"};
              frame(std::string("筋かい") + sizes[s.cls] + (fr.kind == JointTableFrame::Cross ? "たすき掛け" : fr.footHere ? "（下部が取り付く）" : ""));
            } else {
              const JointTableSpec js = jointTableSpec(w.specName, w.jointTable, w.specRatio, w.table2Item);
              if (js.outside) {  // docs/lanes/rules-struct: a 面材 with no row in 表一・表二 (said below as not_applicable)
                outsideWhy.push_back(js.why);
                continue;
              }
              if (!js.kind) {
                reason(js.why);
                continue;
              }
              if (*js.kind == JointTableFrame::Other) {
                reason("壁の仕様「" + w.specName + "」は表一・表二に無い軸組です");
                continue;
              }
              fr.kind = *js.kind;
              frame(*js.kind == JointTableFrame::Lath ? std::string("木ずり等")
                    : js.item == "4"                  ? std::string("構造用合板等（告示1100号 別表第二(四)項）")
                    : js.item == "5"                  ? std::string("構造用合板等（告示1100号 別表第二(五)項）")
                                                      : std::string("構造用合板等"));
              if (!js.why.empty()) notes.push_back(js.why);
            }
            if (!isCorner || (upper && !upperCorner)) continue;  // said once below
            std::string why;
            if (const auto i = jointTableIndex(fr, !upper, *isCorner, upper && *upperCorner, why)) best = std::max(best, *i);
            else reason(why);
          }
      }
      t["height_mm"] = height;
      if (!anyWall) {  // e.g. a first-storey column under the second storey's walls only: the table asks nothing of it
        t["status"] = "no_wall";
        t["reasons"] = json::array({"この階のこの柱に耐力壁が無い（表の道ではこの柱の仕口は決まらない）"});
        return t;
      }
      if (height > 3200 + 1e-6) {
        t["status"] = "not_applicable";
        t["reasons"] = json::array({"横架材の上端の相互間の垂直距離 " + std::to_string(std::lround(height)) +
                                    " mm が 3.2 m を超えるので、表の道は使えません（N値計算等で確かめる）"});
        return t;
      }
      if (!outsideWhy.empty()) {
        t["status"] = "not_applicable";
        t["not_applicable_by"] = "spec";
        json why = json::array();
        for (const auto& s : outsideWhy)
          if (std::find(why.begin(), why.end(), json(s)) == why.end()) why.push_back(s);
        t["reasons"] = why;
        return t;
      }
      if (!notes.empty()) t["notes"] = notes;
      if (!isCorner || (upper && !upperCorner)) reason("出隅かどうかを決める階の平面の範囲（plan）がありません");
      if (missingHeight) reason("壁の横架材の上端間の高さ（height_mm）がありません");
      if (!t["reasons"].empty()) t["status"] = "not_evaluated";
      else if (best < 0) {
        t["status"] = "not_evaluated";
        reason("表一・表二に当たる耐力壁がありません");
      } else {
        t["status"] = "evaluated";
        t["mark"] = jointTableMark(best);
        t["index"] = best;
      }
      return t;
    };
    std::map<std::string, int> counts, tableCounts;
    int tableNotApplicable = 0, tableNotApplicableSpec = 0, tableNotEvaluated = 0;
    int evaluatedColumns = 0, notEvaluated = 0;
    for (int f = storeys; f >= 1; --f) {
      // docs/359: the columns numbered as the bracing plan of the storey numbers them (docs/333: from the top row down,
      // left to right in each row), so the table and the plan name a column alike (the manual's 10-2).
      std::vector<std::pair<gp_Pnt2d, std::string>> unique;
      {
        std::set<std::pair<long long, long long>> seen;
        for (const auto& c : columns[f])
          if (seen.insert({std::llround(c.first.X()), std::llround(c.first.Y())}).second) unique.push_back(c);
      }
      std::sort(unique.begin(), unique.end(), [](const auto& l, const auto& r) {
        const long long ly = std::llround(l.first.Y()), ry = std::llround(r.first.Y());
        return ly != ry ? ly > ry : l.first.X() < r.first.X();
      });
      for (std::size_t index = 0; index < unique.size(); ++index) {
        const gp_Pnt2d& p = unique[index].first;
        const std::string& key = unique[index].second;
        json row{{"floor", floorName[f]}, {"floor_id", floorId[f]}, {"storey", f}, {"number", index + 1}, {"at", {p.X(), p.Y()}},
                 {"column", key}, {"directions", json::object()}, {"reasons", json::array()}};
        {
          // docs/360: the joints' hardware of this column, by the frame keys; a through column has its foot on the
          // first storey and its head on the second (its continuous ends have none).
          const bool through = key.find("通し柱") != std::string::npos;
          const std::string member = key.substr(0, key.find("（"));
          const std::string base = member.rfind('/') == std::string::npos ? member : member.substr(0, member.rfind('/'));
          const auto find = [&](const std::string& k) -> std::optional<std::string> {
            const auto it = hardware.find(k);
            return it == hardware.end() ? std::nullopt : std::optional<std::string>(it->second);
          };
          std::optional<std::string> foot, head;
          std::string footKey, headKey;
          // Lane structfig1: a column beside an opening (opening/10/post/0) has its joints under its own name.
          if (hardware.count(member + "/foot") || hardware.count(member + "/head")) {
            if (!through || f == 1) foot = find(footKey = member + "/foot");
            if (!through || f == storeys) head = find(headKey = member + "/head");
          } else if (through) {
            if (f == 1) foot = find(footKey = base + "/foot");
            if (f == storeys) head = find(headKey = base + "/head");
          } else if (f == 1) {
            foot = find(footKey = base + "/foot");
            head = find(headKey = base + "/head");
          } else {
            foot = find(footKey = base + "/2/foot");
            head = find(headKey = base + "/2/head");
          }
          if (foot) row["foot_hardware"] = *foot, row["foot_key"] = footKey;
          if (head) row["head_hardware"] = *head, row["head_key"] = headKey;
        }
        // Lane lawsafe1: a second storey the frame has and the inputs do not: whether it is over the column is not known.
        const std::optional<bool> above = f != 1 ? std::optional<bool>(false) : storeys == 2 ? secondOver(p) : secondFrame ? std::nullopt : std::optional<bool>(false);
        const bool upper = above.value_or(false);
        const std::string aboveWhy =
            storeys == 1 ? "架構に 2 階がありますが、壁量の計算の入力に 2 階がありません（木造の壁量の階の表に 2 階を足します）"
                         : "この柱の上に 2 階があるか分かりません（2 階の壁の囲いも、壁量の計算の 2 階の平面の範囲（plan）もありません）";
        if (!above) row["reasons"].push_back(aboveWhy);
        const auto isCorner = corner(f, p);
        if (parts) {  // lane joint1: the column as it stands, no N value
          row["floor_index"] = f;
          row["member"] = key.substr(0, key.find("（"));
          row["through"] = key.find("通し柱") != std::string::npos;
          row["corner"] = isCorner ? json(*isCorner) : json(nullptr);
          for (const char* end : {"head", "foot"})
            if (const std::string k = std::string(end) + "_key"; row.contains(k))
              if (const auto it = installed.find(row.at(k).get<std::string>()); it != installed.end()) row[std::string(end) + "_mark"] = it->second;
          for (const std::string dir : {"X", "Y"}) {
            const Dir one = evaluate(f, p, dir);
            if (!one.walls) continue;
            const bool x = dir == "X";
            const double t = x ? p.X() : p.Y(), line = x ? p.Y() : p.X();
            json sides = json::object();
            for (int side = 0; side < 2; ++side) {
              const Side& s = side == 0 ? one.l : one.r;
              json list = json::array();
              for (const WallPart& w : walls) {
                if (w.floor != f || w.direction != dir || std::abs(w.line - line) > 1.0 || t < w.a - 1.0 || t > w.b + 1.0) continue;
                if (!(side == 0 ? w.a < t - 1.0 : w.b > t + 1.0)) continue;
                list.push_back({{"id", w.id}, {"brace_ratio", w.braceRatio}, {"other_ratio", w.rawOther}, {"semi", w.semi},
                                {"height_mm", w.heightMm}, {"width_mm", w.b - w.a}, {"through", w.a < t - 1.0 && w.b > t + 1.0}});
              }
              static const char* kinds[] = {"none", "head", "foot", "cross"};
              sides[side == 0 ? "left" : "right"] = {{"walls", list}, {"brace", kinds[s.kind]}, {"brace_class", s.cls}};
            }
            row["directions"][dir] = {{"height_mm", one.heightMm}, {"sides", sides}, {"why", one.why}};
          }
          out["columns"].push_back(row);
          continue;
        }
        const auto upperCorner = upper ? corner(2, p) : std::optional<bool>(false);
        if (!isCorner || !upperCorner) row["reasons"].push_back("出隅かどうかを決める階の平面の範囲（plan）がありません");
        bool any = false;
        double best = -1e300;
        bool leftOutHere = false;  // lane wallpart1: one of this storey, for the 表一・表二 way
        for (std::size_t k = 0; k < through.size(); ++k) {  // lane auditfix1
          const WallPart& w = through[k];
          const double t = w.direction == "X" ? p.X() : p.Y(), line = w.direction == "X" ? p.Y() : p.X();
          // 60 mm: as the frame's braces are matched to a wall's line; a wall a little off its columns is still theirs
          if ((w.floor != f && !(upper && w.floor == 2)) || std::abs(w.line - line) > 60.0 || t < w.a - 60.0 || t > w.b + 60.0) continue;
          any = true;
          leftOutHere = leftOutHere || w.floor == f;
          row["reasons"].push_back(w.direction + "方向：" + throughWhy[k]);
        }
        for (const Loose& l : loose) {  // lane structaudit2
          const auto it = l.nearest.find(f);
          if (l.ratio <= 0 || it == l.nearest.end() || std::none_of(it->second.begin(), it->second.end(), [&](const gp_Pnt2d& at) { return at.Distance(p) <= 1.0; })) continue;
          any = true;
          row["reasons"].push_back(l.text);
        }
        // Lane gridframe (docs/lanes/gridframe.md): a first-storey column under the middle of a second-storey braced bay
        // longer than one grid bay (1,820: no second-storey column stands over it, and the bay's wall passes over it
        // without ending there) has no 「当該柱に連続する2階柱」 (manual p.101, 図3-19: A2 is that column's difference):
        // A2 = 0 for it, said in the row. Where a second-storey wall ends over the column, A2 is read from the walls as
        // before, a column standing there or not.
        bool upperColumnHere = false;
        if (upper)
          for (const auto& c : columns[2]) upperColumnHere = upperColumnHere || c.first.Distance(p) < 1.0;
        const auto underMidBay = [&](const std::string& dir) {
          if (!upper || upperColumnHere) return false;
          const bool x = dir == "X";
          const double t = x ? p.X() : p.Y(), line = x ? p.Y() : p.X();
          bool inside = false;
          for (const WallPart& w : walls) {
            if (w.floor != 2 || w.direction != dir || std::abs(w.line - line) > 1.0 || t < w.a - 1.0 || t > w.b + 1.0) continue;
            if (t < w.a + 1.0 || t > w.b - 1.0) return false;  // a wall ends over the column
            inside = true;
          }
          return inside;
        };
        for (const std::string dir : {"X", "Y"}) {
          const Dir one = evaluate(f, p, dir);
          const bool midBay = underMidBay(dir);
          const Dir two = upper && !midBay ? evaluate(2, p, dir) : Dir{};
          if (midBay)
            row["upper_bay_note"] = "この柱の上は 2 階の耐力壁の柱間の途中で、連続する 2 階の柱がありません（A2＝0 として計算。審査マニュアル p.101 の A2 は「当該柱に連続する2階柱」の値）";
          if (!one.walls && !two.walls) continue;
          any = true;
          json dj{{"wall_left", one.left}, {"wall_right", one.right}, {"brace_left", sideName(one.l.kind)},
                  {"brace_right", sideName(one.r.kind)}, {"correction", one.corr}, {"A1", one.a},
                  {"brace_ratio_left", one.braceLeft}, {"brace_ratio_right", one.braceRight}};  // docs/lanes/smallrules.md
          std::string why = one.why.empty() ? two.why : one.why;
          if (!why.empty()) {
            row["reasons"].push_back(dir + "方向：" + why);
            row["directions"][dir] = dj;
            continue;
          }
          if (!isCorner || !upperCorner) {
            row["directions"][dir] = dj;
            continue;
          }
          const double b1 = *isCorner ? 0.8 : 0.5, h1 = heightFactor(one.walls ? one.heightMm : two.heightMm);
          double n = 0, l = 0;
          if (upper) {
            const double b2 = *upperCorner ? 0.8 : 0.5, h2 = two.walls ? heightFactor(two.heightMm) : 1.0;
            l = *isCorner ? 1.0 : 1.6;
            n = (one.a * b1) * h1 + (two.a * b2) * h2 - l;
            dj["A2"] = two.a;
            dj["B2"] = b2;
            dj["H2/2.7"] = h2;
          } else {
            l = *isCorner ? 0.4 : 0.6;
            n = (one.a * b1) * h1 - l;
          }
          dj["B1"] = b1;
          dj["H1/2.7"] = h1;
          dj["L"] = l;
          dj["N"] = n;
          row["directions"][dir] = dj;
          best = std::max(best, n);
        }
        // Lane within1: at the tip of an overhang, or the column such a one's pull comes to.
        std::string tipWhy;
        if (f == 2 && any && (best > 0 || !row["reasons"].empty()))
          if (const auto to = overhangTip(p)) {
            tips.push_back({p, *to});
            tipWhy = "跳ね出しの先に立つ 2 階の柱で、真下に 1 階の柱がありません。この柱の引抜きは梁のてこで 1 階の柱へ行きますが、N値計算の式（真上に続く 2 階の柱だけを足す）には入りません。許容応力度計算の引抜きで確かめます";
          }
        if (f == 1)
          for (const Tip& t : tips)
            if (tipWhy.empty() && std::any_of(t.to.begin(), t.to.end(), [&](const gp_Pnt2d& c) { return c.Distance(p) < 1.0; }))
              tipWhy = "跳ね出しの先に立つ 2 階の柱（X " + std::to_string(std::lround(t.at.X())) + "・Y " + std::to_string(std::lround(t.at.Y())) +
                       "）の引抜きが、梁のてこでこの柱に加わりますが、N値計算の式には入りません。許容応力度計算の引抜きで確かめます";
        if (!tipWhy.empty()) any = true, row["reasons"].push_back(tipWhy);
        if (!any) {  // no bearing wall at this column: not one the N value is asked of
          // Lane housefix2: told apart, with what is put at its ends (OtherColumns.h): its joint is under 令第47条.
          json other{{"floor", row["floor"]}, {"floor_id", row["floor_id"]}, {"storey", f}, {"number", row["number"]}, {"at", row["at"]}, {"column", key}};
          json put = json::object();
          const bool passes = key.find("通し柱") != std::string::npos;
          for (const char* end : {"head", "foot"}) {
            const std::string keyName = std::string(end) + "_key";
            if (passes && (std::string(end) == "head" ? f < storeys : f > 1)) continue;  // it goes on: no joint there
            if (!row.contains(keyName)) {
              put[end] = nullptr;
              continue;
            }
            const std::string at = row.at(keyName).get<std::string>();
            const auto it = installed.find(at);
            put[end] = it == installed.end() ? json(nullptr) : json(it->second);
            other[keyName] = at;
          }
          other["installed"] = put;
          out["others"].push_back(std::move(other));
          continue;
        }
        {
          json t = tableWay(f, p, isCorner, upperCorner, upper);
          if (!above && t.value("status", std::string()) == "evaluated") {  // 表一 or 表二: not known
            t["status"] = "not_evaluated";
            t["reasons"] = json::array({aboveWhy});
            t.erase("mark");
            t.erase("index");
          }
          if (const std::string was = t.value("status", std::string()); leftOutHere && (was == "evaluated" || was == "no_wall")) {  // lane wallpart1
            t["status"] = "not_evaluated";
            t["reasons"] = json::array({"この柱に付く、壁量に数えていない耐力壁があるので、要確認です"});
            t.erase("mark");
            t.erase("index");
          }
          if (const std::string was = t.value("status", std::string()); !tipWhy.empty() && (was == "evaluated" || was == "no_wall")) {  // lane within1
            t["status"] = "not_evaluated";
            t["reasons"] = json::array({tipWhy});
            t.erase("mark");
            t.erase("index");
          }
          const std::string ts = t.value("status", std::string());
          if (ts == "evaluated") ++tableCounts[t.value("mark", std::string())];
          else if (ts == "not_applicable") {
            ++tableNotApplicable;
            if (t.value("not_applicable_by", std::string()) == "spec") ++tableNotApplicableSpec;
          }
          else if (ts != "no_wall") ++tableNotEvaluated;
          row["table_way"] = std::move(t);
        }
        row["corner"] = isCorner ? json(*isCorner) : json(nullptr);
        row["second_floor_above"] = above ? json(*above) : json(nullptr);
        if (!row["reasons"].empty() || best < -1e299) {
          row["status"] = "not_evaluated";
          ++notEvaluated;
        } else if (const auto j = jointOf(best)) {
          row["status"] = "evaluated";
          row["N"] = best;
          row["joint"] = j->mark;
          row["joint_name"] = j->name;
          const bool through = key.find("通し柱") != std::string::npos;
          row["head"] = through && f == 1 && storeys == 2 ? "通し柱（接合なし）" : j->mark;
          row["foot"] = through && f == 2 ? "通し柱（接合なし）" : j->mark;
          // Lane fix2 (docs/lanes/fix2.md): the 金物 put at each end (its 表三 mark, set_column_joints) against the method
          // needed: lower is short (a fail of check_structure), none given is missing (not evaluated, the input named).
          const auto rank = [](const std::string& mark) {
            const auto& methods = jointMethods();
            for (std::size_t k = 0; k < methods.size(); ++k)
              if (methods[k].mark == mark) return static_cast<int>(k);
            return -1;
          };
          json put = json::object();
          std::string state = "ok";
          for (const char* end : {"head", "foot"}) {
            const std::string need = row.value(end, std::string()), keyName = std::string(end) + "_key";
            if (rank(need) < 0 || !row.contains(keyName)) continue;
            const auto it = installed.find(row.at(keyName).get<std::string>());
            if (it == installed.end()) {
              put[end] = nullptr;
              if (state == "ok") state = "missing";
            } else {
              put[end] = it->second;
              if (rank(it->second) < rank(need)) state = "short";
            }
          }
          if (!put.empty()) row["installed"] = put, row["installed_status"] = state;
          // Lane structaudit1: the manual's A2 is only of the second-storey column that goes on in the first: the pull of one with no
          // column under it is in no first-storey column's N, and that must be told.
          if (f == 2 && best > 0 && std::none_of(columns[1].begin(), columns[1].end(), [&](const auto& c) { return c.first.Distance(p) < 1.0; }))
            row["upper_only_note"] = "この柱の真下に 1 階の柱がありません。この柱の引抜きは、1 階のどの柱の N 値にも足していません（審査マニュアル p.101 の式の外）。受ける梁と、その両側の 1 階の柱は、引抜き力の計算（柱頭・柱脚の検定）で確かめます";
          ++counts[j->mark];
          ++evaluatedColumns;
        } else {
          row["status"] = "not_evaluated";
          row["N"] = best;
          row["reasons"].push_back("N値が5.6を超えます（告示1460号 表三の範囲外。構造計算等で確かめます）");
          ++notEvaluated;
        }
        out["columns"].push_back(row);
      }
    }
    if (parts) {  // lane joint1
      json list = json::array(), names = json::array();
      for (const Brace& b : braces) {
        json one{{"id", b.id}, {"floor_index", b.floor}, {"class", b.cls}, {"low", {b.low.X(), b.low.Y(), b.low.Z()}}, {"high", {b.high.X(), b.high.Y(), b.high.Z()}}};
        const bool x = std::abs(b.high.X() - b.low.X()) >= std::abs(b.high.Y() - b.low.Y());
        const double line = x ? b.low.Y() : b.low.X(), a = x ? std::min(b.low.X(), b.high.X()) : std::min(b.low.Y(), b.high.Y()),
                     c = x ? std::max(b.low.X(), b.high.X()) : std::max(b.low.Y(), b.high.Y());
        one["direction"] = x ? "X" : "Y";
        for (const WallPart& w : walls)
          if (w.floor == b.floor && w.direction == (x ? "X" : "Y") && w.brace && std::abs(w.line - line) < 1.0 && w.a < a + 1.0 && w.b > c - 1.0) {
            one["wall"] = w.id;
            one["wall_brace_ratio"] = w.braceRatio;
          }
        list.push_back(one);
      }
      for (int f = 1; f <= storeys; ++f) names.push_back({{"index", f}, {"id", floorId[f]}, {"name", floorName[f]}});
      out["braces"] = list;
      out["floors"] = names;
      out["open_walls"] = openWalls;
      json ends = json::array();  // lane structaudit2
      for (const Loose& l : loose) {
        json at = json::array();
        for (const auto& [f, list] : l.nearest)
          for (const auto& c : list) at.push_back({{"floor_index", f}, {"at", {c.X(), c.Y()}}});
        ends.push_back({{"wall", l.id}, {"floor_index", l.floor}, {"text", l.text}, {"columns", at}});
      }
      out["loose_ends"] = ends;
      out["status"] = "ok";
      return R(out.dump());
    }
    // Lane lawsafe1: an end of a 耐力壁 with no column of the frame there (a wall counted a few mm off the columns' line): the
    // column there has no row, and nothing said so. A 準耐力壁等 may end at a 間柱: not asked.
    int looseEnds = 0;
    for (const WallPart& w : walls) {
      if (w.ratio <= 0 || w.semi) continue;
      for (const double end : {w.a, w.b}) {
        const double x = w.direction == "X" ? end : w.line, y = w.direction == "X" ? w.line : end;
        const auto& list = columns[w.floor];
        if (std::none_of(list.begin(), list.end(), [&](const auto& c) { return std::abs(c.first.X() - x) <= 1.0 && std::abs(c.first.Y() - y) <= 1.0; }))
          ++looseEnds;
      }
    }
    if (looseEnds > 0)
      out["reasons"].push_back("耐力壁の端 " + std::to_string(looseEnds) +
                               " か所に架構の柱がありません（その柱の N値は出していません。壁の端を柱の芯に合わせるか、柱を入れます）");
    out["status"] = notEvaluated == 0 && evaluatedColumns > 0 ? "evaluated" : evaluatedColumns > 0 ? "partial" : "not_evaluated";
    // Lane framecheck: a wall the wall quantity left out (e.g. a brace wall the frame does not have, docs/lanes/framecheck.md)
    // is missing from the columns at it: not all evaluated.
    if ((unevaluated > 0 || looseEnds > 0) && out["status"] == "evaluated") out["status"] = "partial";
    out["evaluated"] = evaluatedColumns;
    out["not_evaluated"] = notEvaluated;
    out["joints"] = counts;
    out["table_joints"] = tableCounts;
    out["table_not_applicable"] = tableNotApplicable;
    out["table_not_applicable_spec"] = tableNotApplicableSpec;
    out["table_not_evaluated"] = tableNotEvaluated;
    out["table_basis"] =
        "表の道：告示1460号 第二号ただし書きイ（令和6年告示447号で改正、令和7年4月施行。447号 p.38 で確認）。横架材の上端の相互間の"
        "垂直距離が 3.2 m 以下の時、軸組の種類と柱の配置に応じて、平家部分又は最上階の柱は表一、その他の柱は表二の表三の仕口とする。"
        "表一・表二は改正なし（同「（略）」）。表の値は平成12年告示1460号の全文（国交省 告示データベース 2017）pp.2-3 を頁の絵で確かめた"
        "（2026-12-01）。柱のまわりの耐力壁（準耐力壁等を除く）の軸組の種類ごとの記号のうち、いちばん強い物。構造用合板等の行は告示の"
        "「昭和56年告示1100号 別表第一(四)項又は(五)項」（平成30年告示490号 附則で (一)(二) から改めた）で、令和6年告示447号で別表第一が"
        "別表第二に名前を変えたので、今の告示1100号 別表第二 (四)項・(五)項（N50／NZ50・15 cm 以下・倍率 2.5）にあたる（490号 pp.54-55・"
        "447号 pp.14-15 で 2026-12-02 確認）。壁倍率の表の仕様に入れた別表第二の項で決め、無ければ名前（構造用合板・パーティクル"
        "ボード・構造用パネル・構造用MDF）と倍率 2.5 で決める。別表第二 (一)〜(三)項などの倍率 2.5 でない面材は表一・表二に行が無いので"
        "使えない（N値計算による）。";
    out["notes"] = {"一つの柱で X・Y 両方向の N値を求め、大きい方で接合方法を選ぶ（マニュアル図3-19）。",
                    "壁倍率は壁量の計算の仕様の倍率で、筋かいには高さによる低減（αh）を掛けた後の値（国交省「必要な壁量等の基準に関する"
                    "補足資料」：N値計算法等においても低減後の壁倍率）。準耐力壁等は、存在壁量に入れた準耐力壁等が各階・各方向とも必要壁量（地震）の 1/2 以下の時だけ倍率 1.5 以下を 0 とし（同 p.101 ※・国住指第147号 第4 3）、"
                    "どこかで 1/2 を超える時は全部の準耐力壁等を入れる（国住指第147号 第4 3）。",
                    "面材と筋かいの併用の壁（壁に 2 つの仕様を入れた壁）は、筋かいの差に補正値を足し、面材の差を足して A とした（告示1460号・"
                    "審査マニュアルに併用の一文は無い。金物製造者の技術資料の計算例と同じ形）。倍率は 7 を超えても実態の値（国住指第147号）。"
                    "筋かいの倍率が柱の両側で同じ時は、面材の差の向きを決められないので、大きい方（|補正値|＋|面材の差|）。"
                    "筋かいと面材がある柱では、力の向きごとに、筋かいを圧縮の時（倍率＋表3-14の片側の補正値の大きさ）と引張の時（倍率−同）に分けた"
                    "左右の差も求め、上の A と比べて大きい方（筋かいと反対側の面材を打ち消し合わせない）。",
                    "1階の柱の上に 2階があるかは、2階の耐力壁、2階の壁で囲まれた範囲、壁量の計算の 2階の平面の範囲、2階の柱の順に見る"
                    "（L 字の 2階の欠けた所は「上に 2階なし」）。どれも無い柱は未評価。",
                    "併用の壁の入れ方：木造 › 木造の壁量... の耐力壁の行で、「仕様」に筋かい（または面材）、「併用の仕様（2つ目）」に面材"
                    "（または筋かい）を選ぶ（AI は set_wall_calculation の壁の spec と spec2）。",
                    "H は壁量の計算の壁の横架材の上端間の高さ（3.2 m 以下は 2.7 m）。",
                    "出隅は各階の壁で囲まれた範囲から判定（柱のまわり4方向のうち内側が1方向だけの柱。L字などの平面も）。壁で囲まれていない所は壁量の計算の平面の範囲（長方形）の角。",
                    "金物の製品は選んでいない。告示1460号 表三の接合方法と同等以上の金物（Zマーク金物・同等認定金物等）を使う。"};
    if (const std::string off = panelContactNote(report, "", "", true); !off.empty()) {  // lane outerface1: the 面材 whose ratios are taken above
      out["notes"].insert(out["notes"].begin(), off);
      out["panel_contact_notices"] = report.at("panel_contact_notices");
    }
    return R(out.dump());
  } catch (const std::exception& e) {
    return R::failure(std::string("N値計算：") + e.what());
  }
}
// Lane bwspeed: worked out once while the document stays the same (Document::kept: its changes counted, its settings and
// the day the table's age is read on), as check_structure, check_frame's LAT rows, the N values and add_bearing_wall ask
// it again of the same state.
Result<std::string> columnNValues(const doc::Document& d) {
  return d.keptButDevices<Result<std::string>>("column_n_values", [&] { return columnNValuesMade(d); });
}
Result<std::string> columnJointParts(const doc::Document& d) {
  return d.kept<Result<std::string>>("column_joint_parts", [&] { return columnNValuesMade(d, true); });
}
}  // namespace sbr::construction
