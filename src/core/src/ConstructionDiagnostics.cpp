#include "sbr/ConstructionDiagnostics.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <stdexcept>

#include <nlohmann/json.hpp>

#include "sbr/ConstructionCheck.h"
#include "sbr/ConstructionFoundation.h"
#include "sbr/ConstructionWall.h"
#include "sbr/doc/OtherLaws.h"  // lane otherlaw2: the structure route
#include "sbr/doc/Schedules.h"  // lane bugfix5: levelNameOfFloor
#include "sbr/geom/Measure.h"  // lane wallsfirst3: exactBounds

namespace sbr::construction {
namespace {
using json = nlohmann::json;
constexpr const char* kVersion = "structural-diagnostics-1";

// The storey of a wall designation ("1", "2", ...) drawn at the lowest level whose name
// ends with the word "<n>FL" (the timber recipe names them "<frame> 1FL"). Without one the wall is drawn at Z=0
// and the result says so; it is a display position, not a structural input.
std::pair<double, bool> storeyElevation(const doc::Document& d, const std::string& floor) {
  bool found = false;
  double z = 0;
  for (const auto& level : d.settings().levels) {
    if (!doc::levelNameOfFloor(level.name, floor)) continue;  // lane bugfix5: 「1階」「1F」 too
    if (!found || level.elevation < z) z = level.elevation;
    found = true;
  }
  return {z, found};
}
json point(double x, double y, double z) { return json::array({x, y, z}); }
std::string supportMessage(const std::string& status, const std::string& reason) {
  if (!reason.empty()) return reason;
  if (status == "missing") return "下に支持する面が見つかりません";
  if (status == "gap") return "支持面との間に隙間があります";
  if (status == "interference") return "支持面に食い込んでいます";
  if (status == "partial") return "下面の一部だけが支持面に載っています";
  if (status == "ambiguous") return "支持の候補が複数あります";
  return "支持経路を評価していません";
}
// Lane framecheck (docs/lanes/framecheck.md, framerules §5.5.3 M-4): "成り立っているか" in one call. Every check the
// app works out, as rows of one shape {item, rule, status pass|fail|not_evaluated, message, fix, targets, at, count},
// the fails first (each one, with where and how to put it right), then the not evaluated (grouped by rule and
// reason), then the passes (one row per rule with its count, or each one with include_pass). Missing information is
// not_evaluated, never a pass; the N value chooses a joint and is never a pass by itself.
struct ItemOf {
  const char* item;
  int order;
};
ItemOf itemOf(const std::string& rule) {
  if (rule == "BRC-01") return {"筋かいの端の柱と横架材", 0};
  if (rule == "BRC-02") return {"筋かいの端の高さ", 1};
  if (rule == "PNL-01" || rule == "PNL-02" || rule == "PNL-03") return {"面材の継ぎ目と周りの受け", 1};  // lane facepanel (M-7)
  if (rule == "COM-02" || rule == "TMB-02") return {"横架材・柱の受け（梁・まぐさ・窓台・柱脚）", 2};
  if (rule == "TMB-01") return {"上の階の柱の下の支え", 3};
  if (rule == "BRC-03") return {"上の階の耐力壁の下の耐力壁・梁", 3};  // lane posts (D-5)
  if (rule == "TMB-03") return {"通し柱", 4};
  if (rule == "LAT-01") return {"壁量", 5};
  if (rule == "LAT-02") return {"釣り合い（四分割法）", 6};
  if (rule == "N-VALUE") return {"柱頭・柱脚の接合（N値）", 7};
  if (rule == "SUPPORT") return {"柱→土台→基礎の支え", 8};
  if (rule.rfind("NOB-", 0) == 0) return {"登り梁", 9};
  if (rule == "COM-01") return {"部材のぶつかり", 10};
  return {"架構のそのほか", 11};
}
// The "直し方：" part of a message, else a fix by the reason.
std::string fixOf(const std::string& message, const std::string& reason) {
  const std::string mark = "直し方：";
  if (const auto at = message.find(mark); at != std::string::npos) return message.substr(at + mark.size());
  if (reason == "bearing_not_found") return "端の下に柱・受け材（まぐさ・窓台は開口の脇の柱か間柱）を入れるか、部材を受けまで伸ばします";
  if (reason == "no_lower_bearing") return "その柱の真下に下の階の柱を立てるか、受ける梁を入れます";
  if (reason == "solid_intersection") return "部材が重なっています。位置か仕口を確かめます";
  // lane frame238: the たすき掛け crossings have their own row (令45条4項 ただし書)
  if (reason == "cross_brace_reinforcement_missing")
    return "筋かいを選んで、属性パネルの「たすき掛けの補強」で補強（金物の製品と資料）を選びます（AI は set_frame_joints）";
  // lane frame238 (A, B): the joints' form and fastening (令47条1項)
  if (reason == "joint_specification_missing")
    return "部材か継手の目印を選んで、属性パネルの「継手の形・緊結」で表の行を選びます（同じ役割の全部にも。AI は set_frame_joints）";
  if (reason == "joint_specification_mismatch" || reason == "reinforcement_specification_mismatch")
    return "選んだ行がこの部材に合いません。属性パネルで選び直します（frame_joints で選べる行が読めます）";
  if (reason == "joint_fastening_unverified")
    return "この継手の緊結は、法・告示（平12建告1460号 第三号）の字では決められない行です。表の他の行（ボルト締・かすがい打・込み栓打・金物の製品）を選びます";
  if (reason == "model_values_short")  // lane oneanswer1
    return "壁量の計算に手で入れた値（見付面積・床面積・高さ・重さなど）を、今のモデルに合わせて入れ直します（AI は structure_assist の suggested_wall_floors を見て "
           "set_wall_calculation）。それで足りない時は耐力壁を足します（AI は layout_bearing_walls {}）";
  if (reason == "walls_left_out") return "数えていない壁の訳を直すと決まります。足りない時は、数えられる耐力壁を足しても決まります";  // lane wallpart1
  // Lane wallsfirst2: rows that said what is wrong and not what to do.
  if (reason == "wall_quantity_comparison" || reason == "quarter_balance_comparison")
    return "耐力壁を足します。AI は layout_bearing_walls {}（空いている壁の区間から、壁量と四分割法が足りる配置をまとめて考えて、まず見せる）。1 か所ずつなら add_bearing_walls";
  if (reason == "joint_required" || reason == "long_member_required")
    return "継ぐ所（支えの上）が定尺の中にありません。架構の入力 stock_length を手に入る長さにして作り直す（generate_frame {replace, inputs: {stock_length}}。今の定尺より長い材。売られている長さは人に確かめます）か、"
           "その梁の下に柱・受け梁を入れます。バルコニーの跳ね出し梁なら、受け柱を立てると短く済みます（change_balcony の posts。架構はその後に作り直す）";
  if (reason == "cantilever_one_support") return "桁を持ち出しの先まで 1 本の材にするか、続く材との継手（曲げの伝わる物）を決めます";
  if (reason == "long_cantilever") return "持ち出しの先の下に柱・受け梁を入れるか、断面を計算で確かめます（AI は set_beam_timber で材を入れて check_beams）";
  if (reason == "side_joint_specification_missing") return "仕口の形・緊結（令47条1項）を選びます（AI は frame_joints で選べる行を読み、set_frame_joints）";
  if (reason == "end_connection_specification_missing") return "端部の接合の仕様（金物・仕口）を、設計者が決めて図面の表に入れます";
  if (reason == "column_on_beam_over_opening") return "受ける梁の断面を検討します（AI は set_beam_timber で材を入れて check_beams）。開口をずらせば、通し柱に戻せます";
  if (reason == "bearing_wall_on_beam") return "1 階の同じ通りに耐力壁を足すか（AI は add_bearing_walls）、受ける梁の断面を検討します（set_beam_timber → check_beams）";
  if (reason == "on_cantilever") return "跳ね出し梁の材を入れて check_beams で見ます（AI は set_beam_timber）。足りない時はせいを上げるか、跳ね出しの先の下に柱を立てます";
  if (reason == "on_beam") return "受ける梁の断面を検討します（AI は set_beam_timber で材を入れて check_beams）";
  if (reason == "floor_post_product_missing" || message.find("鋼製束の製品が未選定") != std::string::npos) return "鋼製束の製品を選びます（AI は set_floor_post_products）";
  if (reason == "sway_show_on_drawing") return "架構の入力 roof_sway で小屋貫か桁行筋かいを入れて作り直します（generate_frame {replace, inputs: {roof_sway: {members: \"nuki\"}}}）";
  if (reason == "joint_match_not_implemented") return "column_n_values の接合方法を、図面の金物表と人が照らします";
  if (reason == "insufficient_design_information") return "足りない情報を入れると評価できます";
  return "";
}
json atOf(const json& measured) {
  json at = json::array();
  if (!measured.is_object()) return at;
  if (measured.contains("at") && measured.at("at").is_array()) at.push_back(measured.at("at"));
  if (measured.contains("ends") && measured.at("ends").is_array())
    for (const auto& e : measured.at("ends"))
      if (e.contains("at")) at.push_back(e.at("at"));
  return at;
}
json standingChecks(const doc::Document& d, const json& frame, const json& supports, bool includePass) {
  json fails = json::array(), open = json::array(), passes = json::array();
  std::map<std::pair<std::string, std::string>, json> openGroups;  // (rule, reason) -> row
  std::map<std::string, json> passGroups;                          // rule -> row
  int withoutSome = 0;  // lane wallpart1: 壁量 rows enough with a wall left out
  const auto add = [&](const std::string& rule, const std::string& status, const std::string& reason, const std::string& message,
                       const json& targets, const json& at) {
    const auto item = itemOf(rule);
    json row = {{"item", item.item}, {"order", item.order}, {"rule", rule},      {"status", status},
                {"reason_code", reason}, {"message", message}, {"targets", targets}, {"at", at}, {"count", 1}};
    if (status == "fail") {
      row["fix"] = fixOf(message, reason);
      // Lane wallsfirst3 (F9): which members, and where: a row said "two timbers overlap" with ids alone.
      json members = json::array();
      for (const auto& t : targets) {
        const doc::Object* o = t.is_string() && members.size() < 4 ? d.find(t.get<std::string>()) : nullptr;
        if (!o) continue;
        members.push_back(doc::shownName(o->name));
        if (!row["at"].empty()) continue;
        if (const Bnd_Box box = geom::exactBounds(d.worldShape(*o)); !box.IsVoid()) {
          const gp_Pnt lo = box.CornerMin(), hi = box.CornerMax();
          row["at"].push_back({std::round((lo.X() + hi.X()) / 2), std::round((lo.Y() + hi.Y()) / 2), std::round(lo.Z())});
        }
      }
      if (!members.empty()) row["members"] = members;
      fails.push_back(std::move(row));
    } else if (status == "not_evaluated") {
      auto [it, fresh] = openGroups.try_emplace({rule, reason == "model_values_short" ? reason + message : reason}, row);  // (oneanswer1: each by itself)
      if (!fresh) {
        it->second["count"] = it->second["count"].get<int>() + 1;
        for (const auto& t : targets)
          if (it->second["targets"].size() < 50) it->second["targets"].push_back(t);
      }
      it->second["fix"] = fixOf(message, reason);
    } else if (status == "pass") {
      if (rule == "LAT-01" && message.find("数えていない壁") != std::string::npos) ++withoutSome;  // lane wallpart1
      if (includePass) {
        passes.push_back(std::move(row));
        return;
      }
      auto [it, fresh] = passGroups.try_emplace(rule, row);
      if (!fresh) it->second["count"] = it->second["count"].get<int>() + 1;
      it->second["message"] = std::string(item.item) + "：" + std::to_string(it->second["count"].get<int>()) + " 件 満たす（形・入力した範囲の確かめ）" +
                              (rule == "LAT-01" && withoutSome > 0 ? "。うち " + std::to_string(withoutSome) + " 件は、数えていない壁を除いて足りる（壁の名前と訳は壁量の行）" : "");
      it->second["targets"] = json::array();
      it->second["at"] = json::array();
    }
  };
  if (frame.is_object() && frame.contains("results"))
    for (const auto& r : frame.at("results")) {
      // Lane wallsfirst2: the wall quantity's notice is said once, by the wall quantity itself: not again in each of its rows.
      const auto messageOf = [&] {
        std::string message = r.value("message", std::string());
        const std::string notice = r.value("notice", std::string());
        if (!notice.empty() && message.size() > notice.size() && message.compare(message.size() - notice.size(), notice.size(), notice) == 0) {
          message.resize(message.size() - notice.size());
          while (!message.empty() && message.back() == ' ') message.pop_back();
        }
        return message;
      };
      const std::string status = r.value("status", std::string());
      if (status != "pass" && status != "fail" && status != "not_evaluated") continue;
      add(r.value("rule", std::string()), status, r.value("reason_code", std::string()), messageOf(),
          r.value("targets", json::array()), atOf(r.value("measured", json::object())));
    }
  // N value: it chooses each column's joint (告示1460号 表三); matching it with the frame's hardware is not done, so the
  // row stays not_evaluated with what was worked out.
  // Lane fix2 (docs/lanes/fix2.md): each end's 金物 put (set_column_joints) against the method needed: lower fails, none
  // given stays not evaluated with the input named; with none given anywhere, one row as before.
  if (const auto n = columnNValues(d)) {
    const json report = json::parse(*n);
    const int done = report.value("evaluated", 0), left = report.value("not_evaluated", 0);
    bool anyPut = false;
    for (const auto& c : report.value("columns", json::array())) {
      const json put = c.value("installed", json::object());  // kept: items() of a temporary dangles
      for (const auto& [end, mark] : put.items()) anyPut = anyPut || mark.is_string();
    }
    const auto where = [](const json& c) {
      const json at = c.value("at", json::array());
      std::string text = c.value("floor", std::string()) + " 柱 " + std::to_string(c.value("number", 0));
      if (at.is_array() && at.size() >= 2)
        text += "（" + std::to_string(std::llround(at[0].get<double>())) + ", " + std::to_string(std::llround(at[1].get<double>())) + "）";
      return text;
    };
    if (!anyPut) {
      std::string message = "N値で柱頭・柱脚の接合方法を選んだ柱 " + std::to_string(done) + " 本、未評価 " + std::to_string(left) +
                            " 本。付けた金物の接合方法が未入力なので照合していません（満たすという判定ではない）。直し方：柱の端ごとに付けた金物の"
                            "接合方法（告示1460号 表三の記号）を入れます（AI は set_column_joints）";
      for (const auto& why : report.value("reasons", json::array())) message += "／" + why.get<std::string>();
      add("N-VALUE", "not_evaluated", "installed_joint_missing", message, json::array(), json::array());
    } else {
      for (const auto& c : report.value("columns", json::array())) {
        const json put = c.value("installed", json::object());
        for (const char* end : {"head", "foot"}) {
          if (!put.contains(end)) continue;
          const std::string need = c.value(end, std::string()), part = std::string(end) == "head" ? "柱頭" : "柱脚";
          const json target = json::array({c.value(std::string(end) + "_hardware", std::string())});
          const json at = c.contains("at") ? json::array({c.at("at")}) : json::array();
          if (put.at(end).is_null()) {
            add("N-VALUE", "not_evaluated", "installed_joint_missing",
                where(c) + " の" + part + "：付けた金物の接合方法が未入力（要る接合方法 " + need + "）。直し方：付けた金物の接合方法を入れます（AI は set_column_joints）",
                target, at);
            continue;
          }
          const std::string have = put.at(end).get<std::string>();
          const auto& methods = jointMethods();
          const auto rank = [&](const std::string& mk) {
            for (std::size_t k = 0; k < methods.size(); ++k)
              if (methods[k].mark == mk) return static_cast<int>(k);
            return -1;
          };
          if (rank(have) < rank(need))
            add("N-VALUE", "fail", "installed_joint_short",
                where(c) + " の" + part + "：付けた金物 " + have + " は、N値で要る接合方法 " + need + " に足りません（平12建告1460号 表三）。直し方：金物を " +
                    need + " 以上の接合方法の物にします（AI は set_column_joints）",
                target, at);
          else
            add("N-VALUE", "pass", "installed_joint_ok", where(c) + " の" + part + "：付けた金物 " + have + " ≧ 要る " + need, target, at);
        }
      }
      if (left > 0)
        add("N-VALUE", "not_evaluated", "n_value_not_evaluated", "N値を求められない柱 " + std::to_string(left) + " 本（柱頭柱脚金物算定表の理由）",
            json::array(), json::array());
    }
  }
  if (supports.is_object() && supports.contains("rows"))
    for (const auto& r : supports.at("rows")) {
      const std::string status = r.value("status", std::string());
      const std::string mapped = status == "detected" ? "pass" : status == "missing" ? "fail" : "not_evaluated";
      std::string message = supportMessage(status, r.value("reason", std::string()));
      // Lane wallsfirst3: an upper storey's column has no sill to be put under it, and stands out past the storey below on a
      // 跳ね出し梁 (a row of its own: what is not looked at is not what a beam between two supports leaves open).
      const bool upper = r.value("upper", false), out = status == "on_beam" && r.value("cantilever", false);
      if (mapped == "fail")
        message += upper ? "。直し方：その柱の真下に下の階の柱を立てるか、基礎まで届く支えの間に受ける梁を渡します"
                         : "。直し方：その下に土台・基礎（床束は束石）を入れます";
      if (out) message = "上の階の柱を、跳ね出し梁の支えの外の所で受けています。" + r.value("cantilever_open", std::string());
      add("SUPPORT", mapped, out ? "on_cantilever" : status, message, json::array({r.value("id", std::string())}), json::array());
    }
  for (auto& [key, row] : openGroups) open.push_back(row);
  for (auto& [key, row] : passGroups) passes.push_back(row);
  const auto byItem = [](const json& a, const json& b) { return a.at("order").get<int>() < b.at("order").get<int>(); };
  std::stable_sort(fails.begin(), fails.end(), byItem);
  std::stable_sort(open.begin(), open.end(), byItem);
  std::stable_sort(passes.begin(), passes.end(), byItem);
  json all = json::array();
  for (auto* part : {&fails, &open, &passes})
    for (auto& row : *part) {
      row.erase("order");
      all.push_back(std::move(row));
    }
  return all;
}
json verdictOf(const json& checks) {
  int fail = 0, open = 0, pass = 0;
  std::map<std::string, int> failItems;
  for (const auto& r : checks) {
    const std::string s = r.at("status");
    const int n = r.value("count", 1);
    if (s == "fail") fail += n, failItems[r.at("item").get<std::string>()] += n;
    else if (s == "not_evaluated") open += n;
    else pass += n;
  }
  std::string text = fail > 0  ? "成り立っていない所があります（満たさない " + std::to_string(fail) + " 件）。上から直します"
                     : open > 0 ? "満たさない所はありませんが、未評価が " + std::to_string(open) + " 件あります（満たすとは言えません）"
                                : "計算した項目は満たしています（建物全体の安全・法適合の判定ではありません）";
  json items = json::object();
  for (const auto& [k, v] : failItems) items[k] = v;
  return {{"status", fail > 0 ? "fail" : open > 0 ? "not_evaluated" : "pass"},
          {"fail", fail},
          {"not_evaluated", open},
          {"pass", pass},
          {"fail_items", items},
          {"text", text}};
}
}  // namespace

Result<std::string> structuralDiagnostics(const doc::Document& d, const std::string& options) {
  try {
    const json opt = json::parse(options);
    if (!opt.is_object()) throw std::runtime_error("options must be an object");
    for (const auto& [key, unused] : opt.items())
      if (key != "frame_rules" && key != "include_pass") throw std::runtime_error("unknown option: " + key);
    const bool includePass = opt.value("include_pass", false);
    json out = {{"version", kVersion},
                {"sequence", d.sequence()},
                {"verified", false},
                {"notice", "診断の表示です。モデルは変えません。「満たす」は計算した項目だけの結果で、"
                           "建物全体の安全・法令への適合・施工できることの判定ではありません。"},
                {"wall_quantity", json::object()},
                {"walls", json::array()},
                {"markers", json::array()},
                {"counts", json::object()}};

    // 1. Wall quantity: rows and the designated walls with a drawing position.
    bool entered = false;
    if (!d.settings().wallCalculation.empty()) {
      const json stored = json::parse(d.settings().wallCalculation, nullptr, false);
      entered = stored.is_object() && (!stored.value("floors", json::array()).empty() || !stored.value("walls", json::array()).empty());
    }
    json wall = {{"entered", entered}, {"rows", json::array()}};
    if (entered) {
      const auto report = checkWallQuantity(d);
      if (!report) {
        wall["error"] = report.error();
      } else {
        const auto r = json::parse(*report);
        wall["rows"] = r.at("rows");
        wall["notice"] = r.at("notice");
        wall["as_of"] = r.at("as_of");
        wall["stale_table"] = r.at("stale_table");
        wall["unassessed"] = r.at("unassessed");
        wall["quarter_basis"] = r.at("quarter_balance_basis");
        if (r.contains("walls_off")) wall["walls_off"] = r.at("walls_off");  // lane wallmove1
        wall["panel_contact_notices"] = r.at("panel_contact_notices");  // lane outerface1
        wall["brace_notices"] = r.at("brace_notices");  // lane gable1: told, no part of the verdict
        // 四分割法 rows with each side part as a band at its storey's level (display position).
        json quarter = json::array();
        for (auto row : r.at("quarter_balance")) {
          const auto [z, placed] = storeyElevation(d, row.value("floor", std::string()));
          for (auto& strip : row["strips"]) {
            strip["z"] = z;
            strip["elevation_from_level"] = placed;
          }
          quarter.push_back(std::move(row));
        }
        wall["quarter"] = quarter;
        std::map<std::pair<std::string, std::string>, std::string> rowStatus;
        for (const auto& row : r.at("rows"))
          rowStatus[{row.value("floor", std::string()), row.value("direction", std::string())}] =
              row.value("status", std::string("not_evaluated"));
        std::set<std::string> unplaced;
        for (const auto& w : r.at("walls")) {
          if (!w.contains("start") || !w.contains("end") || !w["start"].is_array() || !w["end"].is_array()) continue;
          const std::string floor = w.value("floor", std::string()), direction = w.value("direction", std::string());
          const auto [z, placed] = storeyElevation(d, floor);
          if (!placed) unplaced.insert(floor);
          const auto it = rowStatus.find({floor, direction});
          out["walls"].push_back({{"id", w.value("id", std::string())},
                                  {"floor", floor},
                                  {"direction", direction},
                                  {"wall_status", w.value("status", std::string("not_evaluated"))},
                                  {"row_status", it == rowStatus.end() ? std::string("not_evaluated") : it->second},
                                  {"start", point(w["start"][0].get<double>(), w["start"][1].get<double>(), z)},
                                  {"end", point(w["end"][0].get<double>(), w["end"][1].get<double>(), z)},
                                  {"elevation_from_level", placed}});
        }
        if (!unplaced.empty())
          wall["display_note"] = "階のレベル（nFL）が見つからない壁は Z=0 に表示しています";
      }
    }
    out["wall_quantity"] = wall;

    // 2. Frame check: fail / not evaluated rows become markers on their targets.
    json frameOptions = json::object();
    if (opt.contains("frame_rules")) frameOptions["rules"] = opt.at("frame_rules");
    int frameFail = 0, frameOpen = 0;
    json frameReport;  // lane framecheck: kept for the checks below
    if (const auto frame = checkFrame(d, frameOptions.dump())) {
      // Keep the parsed report alive for the loop (a temporary's member would dangle).
      frameReport = json::parse(*frame);
      const json& report = frameReport;
      for (const auto& row : report.at("results")) {
        const std::string status = row.value("status", std::string());
        if (status != "fail" && status != "not_evaluated") continue;
        (status == "fail" ? frameFail : frameOpen)++;
        out["markers"].push_back({{"source", "frame_check"},
                                  {"status", status},
                                  {"rule", row.value("rule", std::string())},
                                  {"targets", row.value("targets", json::array())},
                                  {"message", row.value("message", std::string())}});
      }
    } else {
      out["frame_check_error"] = frame.error();
    }

    // 3. Support paths: members without a detected support below.
    int supportOpen = 0;
    json supportReport;  // lane framecheck
    if (const auto supports = foundationSupports(d)) {
      supportReport = json::parse(*supports);
      const json& report = supportReport;
      for (const auto& row : report.at("rows")) {
        const std::string status = row.value("status", std::string());
        if (status == "detected") continue;
        ++supportOpen;
        out["markers"].push_back({{"source", "foundation_supports"},
                                  {"status", status},
                                  {"rule", row.value("role", std::string())},
                                  {"targets", json::array({row.value("id", std::string())})},
                                  {"message", supportMessage(status, row.value("reason", std::string()))}});
      }
    } else {
      out["foundation_supports_error"] = supports.error();
    }
    out["checks"] = standingChecks(d, frameReport, supportReport, includePass);
    out["verdict"] = verdictOf(out["checks"]);
    out["counts"] = {{"frame_fail", frameFail}, {"frame_not_evaluated", frameOpen}, {"support_issues", supportOpen},
                     {"walls", out["walls"].size()}};
    // Checks this app does not compute yet: shown as unassessed, never as passing.
    out["unassessed"] = {"四分割法の下屋・一部だけ上階が載る側端部分", "N値で選んだ柱頭・柱脚の接合方法と金物の実物の照合", "柱の小径・直下率",
                         "横架材の断面", "地盤・基礎の構造計算", "筋かい・面材の金物と仕口の耐力"};
    // Lane otherlaw2: off the 壁量の道 (StructureRoute) every pass / fail says 参考 ("reference", the app's own kept as
    // app_status) and the verdict is the route's sentence: never OK or NG.
    const doc::StructureRouteState route = doc::structureRoute(d);
    out["structure_route"] = {{"route", route.routeKey()}, {"needs_calculation", route.needsCalculation},
                              {"clause", route.clause}, {"reasons", route.reasons}, {"measured", route.measured},
                              {"state", route.rowState()}, {"text", route.sentence()}};
    if (route.reference()) {
      const auto asReference = [](json& rows, const char* key) {
        for (auto& row : rows)
          if (row.contains(key) && row.at(key).is_string() && (row.at(key) == "pass" || row.at(key) == "fail")) {
            row["app_status"] = row.at(key);
            row[key] = "reference";
          }
      };
      asReference(out["checks"], "status");
      if (out["wall_quantity"].contains("rows")) asReference(out["wall_quantity"]["rows"], "status");
      if (out["wall_quantity"].contains("quarter")) asReference(out["wall_quantity"]["quarter"], "status");
      asReference(out["walls"], "row_status");
      out["verdict"] = {{"status", "reference"}, {"text", route.sentence()}, {"app", out["verdict"]}};
    }
    return out.dump();
  } catch (const std::exception& e) {
    return Result<std::string>::failure(e.what());
  }
}
}  // namespace sbr::construction
