// Lane report1 (docs/lanes/structurecalc.md): see StructuralReport.h.
#include "sbr/doc/StructuralReport.h"
#include "sbr/doc/StructuralChain.h"
#include "sbr/doc/StructuralFigures.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

#include <nlohmann/json.hpp>

#include "sbr/ConstructionFoundation.h"
#include "sbr/ConstructionWall.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/FoundationRebar.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/MemberCheck.h"
#include "sbr/doc/OtherLaws.h"
#include "sbr/doc/ReportLayout.h"
#include "sbr/doc/SubmissionSet.h"

namespace sbr::doc {

const char* const kStructuralReportNotice =
    "参考値です。適合・合格の判定ではありません。確認申請に使う時は、建築士が中身を確かめ、足りない計算を足します。";
const char* const kStructuralReportCitation =
    "建築基準法施行規則 第1条の3 第1項 表三（四）項・備考（e-Gov 法令検索 325M50004000040_20261124_508M60000800088）、"
    "建築基準法施行令 第36条第3項・第81条第3項・第82条・第82条の4（同 325CO0000000338_20261124_508CO0000000355）、"
    "平成19年国土交通省告示第592号（改正 平成27年国土交通省告示第184号）。いずれも 2026-12-24 に本文を読んだ。";

namespace {
using nlohmann::json;

std::string fixed(double v, int decimals) {
  char out[64];
  std::snprintf(out, sizeof out, "%.*f", decimals, v);
  std::string s = out;
  if (!s.empty() && s[0] == '-' && s.find_first_not_of("-0.") == std::string::npos) s.erase(0, 1);
  return s;
}
std::string grouped(double v) {  // 12,345
  std::string s = fixed(std::abs(v), 0);
  for (int k = static_cast<int>(s.size()) - 3; k > 0; k -= 3) s.insert(static_cast<std::size_t>(k), ",");
  return (v < -0.5 ? "-" : "") + s;
}
std::string num(const json& j, const char* key, int decimals) {
  return j.is_object() && j.contains(key) && j.at(key).is_number() ? fixed(j.at(key).get<double>(), decimals) : "―";
}
std::string words(const json& j, const char* key) {
  return j.is_object() && j.contains(key) && j.at(key).is_string() ? j.at(key).get<std::string>() : std::string();
}
json part(const json& j, const char* key) { return j.is_object() && j.contains(key) ? j.at(key) : json(); }
json list(const json& j, const char* key) {
  const json v = part(j, key);
  return v.is_array() ? v : json::array();
}
void once(std::vector<std::string>& to, const std::string& text) {
  if (!text.empty() && std::find(to.begin(), to.end(), text) == to.end()) to.push_back(text);
}
json parsed(const Result<std::string>& made) { return made ? json::parse(*made, nullptr, false) : json(); }

struct Plan {
  const char *id, *title, *law, *intro;
};
// The chapters, in an order of our own (the loads, then from the walls down to the foundation); `law`: the 図書 of 表三（四）項 it answers and the articles.
const std::vector<Plan>& plans() {
  static const std::vector<Plan> p{
      {"outline", "建物の概要", "略伏図・略軸組図（構造図の番号との対応の章）", ""},
      {"policy", "設計方針", "構造計算チェックリスト、特別な調査又は研究の結果等説明書。令第36条第3項・第81条第3項・第82条、平成19年国交告第592号", ""},
      {"loads", "固定荷重・積載荷重・積雪荷重", "荷重・外力計算書。令第84条・第85条・第86条", ""},
      {"seismic", "地震力", "荷重・外力計算書（地震力）。令第88条", ""},
      {"wind", "風圧力", "荷重・外力計算書（風圧力）。令第87条", ""},
      {"materials", "使用構造材料と許容応力度", "使用構造材料一覧表、部材断面表。令第89条〜第94条、法第37条", ""},
      {"walls", "鉛直構面（耐力壁）", "応力計算書・断面計算書（耐力壁）。令第82条第一号〜第三号", ""},
      {"diaphragm", "水平構面（床・屋根）", "応力計算書・断面計算書（床・屋根の構面）。令第82条第一号〜第三号", ""},
      {"joints", "柱頭・柱脚と筋かい端部の接合", "断面計算書（接合部）。令第47条・第82条第一号〜第三号", ""},
      {"beams", "横架材", "応力計算書・断面計算書、使用上の支障に関する計算書。令第82条第一号〜第四号", ""},
      {"columns", "柱", "応力計算書・断面計算書。令第43条・第82条第一号〜第三号", ""},
      {"sill", "土台・アンカーボルト", "断面計算書（土台・接合部）。令第42条・第82条第一号〜第三号", ""},
      {"roofing", "屋根ふき材等・軒先", "令第82条の4 関係の使用構造材料一覧表・荷重・外力計算書・応力計算書・屋根ふき材等計算書", ""},
      {"ground", "地盤と基礎の接地圧", "基礎・地盤説明書、基礎ぐい等計算書。令第38条・第93条", ""},
      {"foundation", "基礎の部材（基礎ばり・底盤）", "基礎ぐい等計算書、断面計算書（基礎）。令第82条第一号〜第三号", ""},
  };
  return p;
}
// What a calculation not there yet would need, said in its chapter.
std::string needsOf(const std::string& slot) {
  static const std::map<std::string, std::string> n{
      {"route", "階数・高さ・延べ面積から見た構造計算の要否と、計算で外せる規定・残る規定の整理"},
      {"seismic", "階ごとの建物の重さ ΣWi、Z・Rt・Ai・C0 から求める地震層せん断力"},
      {"wind", "地表面粗度区分・基準風速 V0・建物の高さから求める速度圧と、階ごとの風圧力"},
      {"wall_lines", "階の地震力・風圧力、耐力壁線ごとの短期許容せん断耐力と剛性、偏心によるねじれの補正"},
      {"diaphragm", "床・屋根の構面の短期許容せん断耐力、耐力壁線の負担、外周の横架材の接合部の引張り"},
      {"joints", "耐力壁の短期許容せん断耐力から求める柱頭・柱脚の引抜き力、金物の短期許容引張耐力"},
      {"beams", "積雪時・暴風時・地震時を入れた組合せでの曲げ・せん断の検定"},
      {"beam_details", "横架材の継手・仕口、柱が載る所の集中荷重の検定"},
      {"wind_beams", "吹抜け・階段に面する梁の面外の風との 2 方向の曲げ、外周の柱の面外の風、水平構面・耐力壁から横架材に入る軸力の検定"},
      {"columns", "柱ごとの軸力と、長期・短期の組合せでの圧縮（座屈）・曲げの検定"},
      {"posts", "柱の軸力の集計、外壁の柱が受ける面外の風、柱脚のめり込みの検定"},
      {"sill", "引抜き力による土台の曲げ・せん断、アンカーボルトの引張り・せん断・めり込みの検定"},
      {"eaves", "屋根ふき材・外装材が受ける風圧力（令第82条の4）と、軒先・たる木・留め付けの検定"},
      {"ground", "地盤の長期・短期の許容応力度、鉄筋・コンクリートの許容応力度、平均の接地圧"},
      {"pressure", "区画ごとの長期の接地圧、地震時・暴風時の転倒と短期の接地圧"},
      {"foundation_beams", "接地圧から求める基礎ばり・底盤の曲げ・せん断と、配筋の検定"},
  };
  const auto it = n.find(slot);
  return it == n.end() ? std::string() : it->second;
}

ReportAnswer outlineAnswer(const Document& d, const StructureRouteState& route) {
  ReportAnswer a;
  a.source = "計画概要とモデル";
  a.command = "project_outline";
  const auto outline = projectOutline(d);
  const auto value = [&](const char* key) {
    const auto it = outline.find(key);
    return it == outline.end() ? std::string() : projectOutlineText(key, it->second);
  };
  draw::Table t;
  t.title = "建物の概要";
  t.headers = {"項目", "内容"};
  int open = 0;
  const auto row = [&](const std::string& label, const std::string& text) {
    if (text.empty()) ++open, a.missing.push_back("計画概要の「" + label + "」が未入力");
    t.rows.push_back({label, text.empty() ? "未入力" : text});
  };
  row("工事名", value("project_name"));
  row("地名地番", value("address"));
  row("主要用途", value("main_use"));
  row("工事種別", value("work_kind"));
  row("構造", value("structure"));
  row("構造の確かめ方", value("structural_method"));
  t.rows.push_back({"規模（モデルから）", route.measured.empty() ? "未評価" : route.measured});
  row("設計者", designerOnDrawings(d));
  a.tables.push_back(std::move(t));
  a.state = open ? kReportPartial : kReportCalculated;
  return a;
}

ReportAnswer policyAnswer(const Document& d, const StructureRouteState& route) {
  ReportAnswer a;
  a.source = "計算の方針";
  a.state = kReportCalculated;
  a.text =
      "この計算書は、木造住宅を令第82条各号と第82条の4 に定める方法（許容応力度計算）で確かめるための 1 冊です。荷重・外力から部材に生ずる力を求め、"
      "長期・短期の応力度を許容応力度と比べます。応力の求め方は平成19年国土交通省告示第592号 第一号イ（力と変形を、その建物の性状に応じて"
      "適切に計算できる方法）によります。各章に、使った仮定と根拠を書きます。";
  draw::Table c;
  c.title = "力の組合せ（令第82条第二号）";
  c.headers = {"種類", "状態", "一般の場合", "多雪区域の場合"};
  c.rows = {{"長期", "常時", "G＋P", "G＋P"},
            {"長期", "積雪時", "G＋P", "G＋P＋0.7S"},
            {"短期", "積雪時", "G＋P＋S", "G＋P＋S"},
            {"短期", "暴風時", "G＋P＋W", "G＋P＋W、G＋P＋0.35S＋W"},
            {"短期", "地震時", "G＋P＋K", "G＋P＋0.35S＋K"}};
  c.notes = {"G 固定荷重、P 積載荷重、S 積雪荷重、W 風圧力、K 地震力による力。",
             "建物の転倒や柱の引抜き等を検討する時の P は、建物の実況に応じて積載荷重を減らした数値による（同号の表の備考）。"};
  a.tables.push_back(std::move(c));
  draw::Table k;
  k.title = "計算の方法と使い方の条件";
  k.headers = {"事項", "この計算書"};
  k.rows = {{"構造計算プログラム", "SketchBRep。国土交通大臣の認定を受けたプログラムではありません"},
            {"モデル", "図面と同じ建物のモデルから、部材の位置・断面・荷重の面積を読みます"},
            {"数字の扱い", "画面と同じ計算の答えをそのまま載せます。端数は表の桁で四捨五入します"},
            {"足りない入力", "黙って埋めず、「未評価」「未計算」と書いて、要る物を章に並べます。大きい側の仮の値を使った所は、その章の「仮定・根拠」に書きます"},
            {"特別な調査・研究", "計算に使った物は入力されていません。使う時は、設計者が説明書を足します"},
            {"仕様規定の確かめ", "壁量・四分割・N 値・柱の小径などは「参考」と分けて載せます。許容応力度による検定の代わりにはしません"}};
  a.tables.push_back(std::move(k));
  if (const std::string s = route.sentence(); !s.empty()) a.notes.push_back(s);
  const auto outline = projectOutline(d);
  const auto it = outline.find("structural_method");
  if (it == outline.end() || it->second != "calculation")
    a.missing.push_back("計画概要の「構造の確かめ方」が「構造計算で安全性を確かめた」になっていません。この計算書を申請に付ける時は、そこを直します（提出用の図面の範囲も変わります）");
  if (!a.missing.empty()) a.state = kReportPartial;
  return a;
}

ReportAnswer loadsAnswer(const Document& d) {
  ReportAnswer a;
  a.source = "固定荷重・積載荷重の単位の値";
  a.command = "load_inputs";
  a.text = "建物の実況による値か、令第84条・第85条の表の値を部分ごとに選びます。横架材の計算と地震力の重さは、この値を使います。";
  const json j = json::parse(loadInputsReport(d), nullptr, false);
  draw::Table t;
  t.title = "部分ごとの荷重";
  t.headers = {"部分", "値 (N/m²)", "根拠"};
  int known = 0;
  for (const auto& p : list(j, "parts")) {
    const std::string label = words(p, "label");
    const bool has = p.contains("n_m2") && p.at("n_m2").is_number();
    t.rows.push_back({label, has ? grouped(p.at("n_m2").get<double>()) : "未入力", has ? words(p, "text") : "―"});
    if (has) ++known;
    else if (label.find("選ぶ時だけ") != std::string::npos) t.rows.back()[1] = "選んでいない";  // read from the span then
    else a.missing.push_back(label + "の荷重が未入力");
  }
  t.notes = {words(j, "basis")};
  a.state = known == 0 ? kReportNotCalculated : a.missing.empty() ? kReportCalculated : kReportPartial;  // the snow is said apart (below)
  if (!t.rows.empty()) a.tables.push_back(std::move(t));
  return a;
}

ReportAnswer materialsAnswer(const Document& d) {
  ReportAnswer a;
  a.source = "使用構造材料一覧表";
  a.command = "render_drawing_set";
  draw::Table t = structuralMaterialTable(d);
  if (t.rows.empty()) {
    a.missing.push_back("木造の架構がモデルにありません");
    return a;
  }
  a.state = kReportCalculated;
  bool open = false;
  for (const auto& r : t.rows)
    for (const auto& c : r) open |= c.find("未入力") != std::string::npos;
  if (open) a.missing.push_back("樹種・等級が未入力の部材があります（構造材料の入力）");
  a.tables.push_back(std::move(t));
  const json timber = json::parse(beamTimberReport(d), nullptr, false);
  if (const std::string text = words(timber, "text"); !text.empty()) a.notes.push_back("横架材の計算に使った材：" + text);
  a.notes.push_back(timberStrengthBasis());
  if (!a.missing.empty()) a.state = kReportPartial;
  return a;
}

std::string wallState(const std::string& s) { return s == "pass" ? "以内" : s == "fail" ? "超える" : "未評価"; }

ReportAnswer wallQuantityAnswer(const Document& d, const json& wall) {
  ReportAnswer a;
  a.source = "壁量計算（仕様規定）";
  a.command = "check_wall_quantity";
  a.reference = true;
  a.text = "必要な壁の量（地震・風の大きい方）と、耐力壁の量の比べです（令第46条第4項、昭和56年建設省告示第1100号）。";
  if (d.settings().wallCalculation == "{}" || !wall.is_object()) {
    a.missing.push_back("壁量の計算の入力がまだありません（ツール › 木造 › 木造の壁量...）");
    return a;
  }
  int closed = 0, open = 0;
  draw::Table t;
  t.title = "必要壁量と存在壁量";
  t.headers = {"階", "方向", "地震の必要壁量 (cm)", "風の必要壁量 (cm)", "必要壁量 (cm)", "存在壁量 (cm)", "必要／存在", "状態"};
  const auto cm = [](const json& r, const char* key) {
    return r.contains(key) && r.at(key).is_number() ? fixed(r.at(key).get<double>() * 100, 2) : std::string("―");
  };
  for (const auto& r : list(wall, "rows")) {
    if (words(r, "floor").empty()) continue;
    const std::string state = wallState(words(r, "status"));
    std::optional<double> ratio;
    if (state != "未評価" && r.at("required_m").is_number() && r.at("existing_m").is_number() && r.at("existing_m").get<double>() > 1e-9)
      ratio = r.at("required_m").get<double>() / r.at("existing_m").get<double>();
    const std::string name = r.contains("name") && r.at("name").is_string() ? words(r, "name") : words(r, "floor");
    t.rows.push_back({name, words(r, "direction"), cm(r, "earthquake_m"), cm(r, "wind_m"), cm(r, "required_m"), cm(r, "existing_m"),
                      ratio ? fixed(*ratio, 2) : "―", state});
    a.ratios.push_back({"壁量", name + " " + words(r, "direction") + " 方向", "必要壁量／存在壁量", "地震・風", ratio, state});
    ++(state == "未評価" ? open : closed);
    for (const auto& why : list(r, "reasons"))
      if (why.is_string()) once(state == "未評価" ? a.missing : t.notes, name + " " + words(r, "direction") + " 方向：" + why.get<std::string>());
    for (const auto& why : list(r, "input_differs"))
      if (why.is_string()) once(t.notes, "要確認：入力がモデルと違う：" + why.get<std::string>());
  }
  a.tables.push_back(std::move(t));
  if (draw::Table sums = scheduleTable(d, 13); !sums.rows.empty()) a.tables.push_back(std::move(sums));
  if (draw::Table kinds = scheduleTable(d, 12); !kinds.rows.empty()) a.tables.push_back(std::move(kinds));
  draw::Table q;
  q.title = "四分割（側端部分の壁の釣り合い）";
  q.headers = {"階", "方向", "側端", "面積 (m²)", "必要 (m)", "存在 (m)", "充足率", "壁率比", "状態"};
  for (const auto& r : list(wall, "quarter_balance")) {
    bool first = true;
    const std::string state = wallState(words(r, "status"));
    for (const auto& s : list(r, "strips")) {
      q.rows.push_back({first ? words(r, "name") : "", first ? words(r, "direction") : "", words(s, "side") == "low" ? "下側" : "上側", num(s, "area_m2", 2),
                        num(s, "required_m", 2), num(s, "existing_m", 2), num(s, "ratio", 2), first ? num(r, "wall_ratio", 2) : "", first ? state : ""});
      first = false;
    }
    if (first) q.rows.push_back({words(r, "name"), words(r, "direction"), "―", "―", "―", "―", "―", num(r, "wall_ratio", 2), state});
    a.ratios.push_back({"四分割", words(r, "name") + " " + words(r, "direction") + " 方向", "側端の充足率・壁率比", "地震", std::nullopt, state});
    ++(state == "未評価" ? open : closed);
    for (const auto& why : list(r, "reasons"))
      if (why.is_string() && state == "未評価") once(a.missing, "四分割 " + words(r, "name") + " " + words(r, "direction") + " 方向：" + why.get<std::string>());
  }
  if (!q.rows.empty()) {
    q.notes.push_back("側端の両方の充足率が 1 を超えるか、壁率比が 0.5 以上なら、つり合いのよい配置とみる（告示第1100号 第四）。");
    a.tables.push_back(std::move(q));
  }
  // The storeys' bracing plans, as the drawing set has them (Schedules.cpp).
  std::vector<double> floors;
  for (const FloorLevel& l : d.settings().levels)
    if (isFloorLevelName(l.name) && (floors.empty() || std::abs(floors.back() - l.elevation) > 1e-6)) floors.push_back(l.elevation);
  std::sort(floors.begin(), floors.end());
  std::size_t n = 0;
  for (const auto& f : list(part(wall, "inputs"), "floors")) {
    if (!f.is_object() || !f.contains("id")) continue;
    const std::string id = f.at("id").is_string() ? f.at("id").get<std::string>() : f.at("id").dump();
    draw::ViewSpec view = draw::planView((n < floors.size() ? floors[n] : 0.0) + 1100.0);
    view.depth = 1500.0;
    view.bracingFloor = id;
    view.quarterParts = true;  // lane plainframe1: the book's figure as before
    view.title = "耐力壁の配置（" + f.value("name", id) + "）";
    a.figures.push_back(std::move(view));
    ++n;
  }
  a.state = closed == 0 ? kReportNotCalculated : open ? kReportPartial : kReportCalculated;
  a.notes.push_back(words(wall, "notice"));
  if (!words(wall, "as_of").empty()) a.notes.push_back("壁量の係数・倍率の基準日：" + words(wall, "as_of"));
  return a;
}

ReportAnswer nValueAnswer(const Document& d) {
  ReportAnswer a;
  a.source = "柱頭・柱脚の N 値計算（仕様規定）";
  a.command = "column_n_values";
  a.reference = true;
  a.text = "平成12年建設省告示第1460号 第二号のただし書の、N 値による確かめです。\nN＝A1×B1×(H1/2.7)＋A2×B2×(H2/2.7)−L。";
  const json n = parsed(construction::columnNValues(d));
  const json columns = list(n, "columns");
  if (columns.empty()) {
    a.missing.push_back("N 値を出せる柱がありません（壁量の計算の入力と、その架構の柱が要ります）");
    for (const auto& why : list(n, "reasons"))
      if (why.is_string()) once(a.missing, why.get<std::string>());
    return a;
  }
  draw::Table t;
  t.title = "柱ごとの N 値と、要る仕口";
  t.headers = {"階", "柱", "出隅", "方向", "A1", "B1", "H1/2.7", "A2", "B2", "H2/2.7", "L", "N", "決まる N", "要る仕口 柱頭／柱脚", "付けた金物 柱頭／柱脚", "状態"};
  int closed = 0, open = 0;
  for (const auto& c : columns) {
    const bool ok = words(c, "status") == "evaluated";
    std::string state = "未評価";
    const std::string installed = words(c, "installed_status");
    const json put = part(c, "installed");
    const auto have = [&](const char* end) { return put.is_object() && put.contains(end) ? (put.at(end).is_string() ? put.at(end).get<std::string>() : "未入力") : std::string("―"); };
    if (ok) state = installed == "ok" ? "以内" : installed == "missing" || installed.empty() ? "金物が未入力" : "超える";
    const std::string number = c.contains("number") && c.at("number").is_number() ? std::to_string(c.at("number").get<int>()) : "?";
    bool first = true;
    const json dirs = part(c, "directions");
    for (const auto& [dir, v] : dirs.items()) {
      t.rows.push_back({first ? words(c, "floor") : "", first ? number : "", first ? (part(c, "corner").is_boolean() && c.at("corner").get<bool>() ? "出隅" : "") : "", dir,
                        num(v, "A1", 2), num(v, "B1", 1), num(v, "H1/2.7", 2), num(v, "A2", 2), num(v, "B2", 1), num(v, "H2/2.7", 2), num(v, "L", 1), num(v, "N", 2),
                        first ? (ok ? num(c, "N", 2) : "―") : "", first ? (ok ? words(c, "head") + "／" + words(c, "foot") : "―") : "",
                        first ? have("head") + "／" + have("foot") : "", first ? state : ""});
      first = false;
    }
    if (first) t.rows.push_back({words(c, "floor"), number, "", "―", "―", "―", "―", "―", "―", "―", "―", "―", "―", "―", have("head") + "／" + have("foot"), state});
    a.ratios.push_back({"柱頭・柱脚（N 値）", words(c, "floor") + " 柱 " + number, "要る仕口と付けた金物", "地震・風", std::nullopt, state == "金物が未入力" ? "未評価" : state});
    ++(ok ? closed : open);
    if (state == "金物が未入力") once(a.missing, "柱頭・柱脚に付ける金物が未入力の柱があります（要る仕口は表のとおり）");
    if (!ok)
      for (const auto& why : list(c, "reasons"))
        if (why.is_string()) once(a.missing, words(c, "floor") + " 柱 " + number + "：" + why.get<std::string>());
  }
  std::string marks;
  for (const auto& m : construction::jointMethods()) marks += (marks.empty() ? "" : "　") + m.mark + m.abbreviation;
  t.notes = {marks, "柱の番号は、下の柱頭・柱脚の図の番号です。"};
  a.tables.push_back(std::move(t));
  a.state = closed == 0 ? kReportNotCalculated : open || !a.missing.empty() ? kReportPartial : kReportCalculated;
  for (const char* key : {"basis", "table_basis"}) once(a.notes, words(n, key));
  for (const char* key : {"notes", "reasons"})
    for (const auto& x : list(n, key))
      if (x.is_string()) once(a.notes, x.get<std::string>());
  return a;
}

// The app's own check of the beams for G + P (令第82条第一号〜第四号, the long-term part only).
ReportAnswer beamsAnswer(const Document& d) {
  ReportAnswer a;
  a.source = "横架材の長期の検定（G＋P）";
  a.command = "check_beams";
  a.text = "単純梁とみて、長期（G＋P）の曲げ・せん断を許容応力度（令第89条）と、たわみを平成12年建設省告示第1459号の限度と比べます。"
           "積雪・風・地震の組合せは入っていません。";
  const json j = json::parse(allBeamChecks(d), nullptr, false);
  draw::Table t;
  t.title = "横架材の曲げ・せん断・たわみ（長期 G＋P）";
  t.headers = {"階", "部材", "断面\n(mm)", "所 (mm)", "支えの\n間 (mm)", "荷重\n(kN)", "曲げ σ／fb\n(N/mm²)", "比", "梁のせん断\nτ／fs\n(N/mm²)", "比", "たわみ\nの比", "状態"};
  std::map<std::string, std::pair<int, std::string>> open;  // reason -> how many, the first's place
  int closed = 0, lacking = 0;
  for (const auto& b : list(j, "beams")) {
    const json section = part(b, "section"), w = part(b, "worst_span");
    const std::string size = num(section, "width_mm", 0) + "×" + num(section, "depth_mm", 0);
    const bool x = words(b, "axis") == "x";
    const auto mm = [&](const char* key) { return b.contains(key) && b.at(key).is_number() ? grouped(b.at(key).get<double>()) : std::string("?"); };
    const std::string at = std::string(x ? "Y " : "X ") + mm("line_mm") + " の通り、" + (x ? "X " : "Y ") + mm("start_mm") + "〜" + mm("end_mm");
    // No load at all reached it (no roof or floor drawn over it): a ratio of 0 is not 「以内」.
    const bool unloaded = w.is_object() && w.contains("load_kn") && w.at("load_kn").is_number() && w.at("load_kn").get<double>() <= 1e-6;
    const std::string state = unloaded ? "未評価" : reportStateWord(words(b, "status")), place = words(b, "storey") + " " + words(b, "name") + " " + size + "（" + at + "）";
    if (w.is_object()) {
      const json bend = part(w, "bending"), shear = part(w, "shear");
      const std::string load = "長期 G＋P";
      t.rows.push_back({words(b, "storey"), words(b, "name"), size, at, w.contains("span_mm") ? grouped(w.at("span_mm").get<double>()) : "―", num(w, "load_kn", 2),
                        num(bend, "stress", 2) + "／" + num(bend, "allowable", 2), num(bend, "ratio", 2), num(shear, "stress", 2) + "／" + num(shear, "allowable", 2),
                        num(shear, "ratio", 2), num(w, "deflection_ratio", 2), state});
      for (const auto& [what, v] : {std::pair<const char*, json>{"曲げ", part(bend, "ratio")}, {"梁のせん断", part(shear, "ratio")}, {"たわみ", part(w, "deflection_ratio")}})
        if (v.is_number() && !unloaded) a.ratios.push_back({"横架材", place, what, load, v.get<double>(), v.get<double>() > 1.0 + 1e-9 ? "超える" : "以内"});
    }
    if (state == "未評価") {
      ++lacking;
      std::vector<std::string> why;  // each thing missing by itself: one input may be what many beams wait for
      for (const auto& m : list(b, "missing"))
        if (m.is_string()) once(why, m.get<std::string>());
      if (unloaded) once(why, "載る荷重が 0（上に屋根・床がモデルに無いか、荷重が未入力）");
      if (why.empty()) why.push_back(words(b, "reason").empty() ? "理由の記録なし" : words(b, "reason"));
      for (const auto& x : why)
        if (auto& o = open[x]; o.first++ == 0) o.second = place;
      if (!w.is_object() || unloaded) a.ratios.push_back({"横架材", place, "曲げ・せん断・たわみ", "長期 G＋P", std::nullopt, "未評価"});
    } else {
      ++closed;
    }
  }
  if (closed + lacking == 0) {
    a.missing.push_back("支えを読める横架材がモデルにありません");
    return a;
  }
  t.notes = {"一番比の大きい支えの間の値。比が 1.00 以下なら「以内」。たわみの比は、限度に対する割合。「―」は、支えの間が短くてたわみを見なくてよいか、ヤング係数が未入力。"};
  // One frame: its name before every storey says nothing.
  if (!t.rows.empty()) {
    const std::string frame = t.rows.front()[0].substr(0, t.rows.front()[0].rfind(' ') + 1);
    if (!frame.empty() && std::all_of(t.rows.begin(), t.rows.end(), [&](const auto& row) { return row[0].rfind(frame, 0) == 0; }))
      for (auto& row : t.rows) row[0].erase(0, frame.size());
    a.tables.push_back(std::move(t));
  }
  if (!open.empty()) {
    draw::Table u;
    u.title = "検定できていない横架材";
    u.headers = {"足りない物・理由", "本数", "例"};
    u.notes = {"足りない物が 2 つ以上ある梁は、それぞれの行に数えています。検定できていない梁は全部で " + std::to_string(lacking) + " 本。"};
    std::vector<std::pair<std::string, std::pair<int, std::string>>> sorted(open.begin(), open.end());
    std::stable_sort(sorted.begin(), sorted.end(), [](const auto& l, const auto& r) { return l.second.first > r.second.first; });
    for (const auto& [why, o] : sorted) {
      u.rows.push_back({why, std::to_string(o.first), o.second});
      a.missing.push_back("横架材 " + std::to_string(o.first) + " 本：" + why);
    }
    a.tables.push_back(std::move(u));
  }
  a.missing.push_back("積雪時・暴風時・地震時の組合せ（長期の G＋P だけを計算）");
  a.state = closed || std::any_of(a.ratios.begin(), a.ratios.end(), [](const auto& r) { return r.ratio.has_value(); }) ? kReportPartial : kReportNotCalculated;
  for (const auto& x : list(j, "assumptions"))
    if (x.is_string()) a.notes.push_back(x.get<std::string>());
  once(a.notes, words(j, "basis"));  // (its notice is the text above)
  return a;
}

ReportAnswer columnSizeAnswer(const Document& d) {
  ReportAnswer a;
  a.source = "柱の小径・有効細長比（仕様規定）";
  a.command = "permit_checks";
  a.reference = true;
  a.text = "柱の小径（令第43条第1項、平成12年建設省告示第1349号）と有効細長比（同条第6項、150 以下）です。";
  const auto rows = columnRows(d);
  if (rows.empty()) {
    a.missing.push_back("モデルに柱がありません");
    return a;
  }
  draw::Table t;
  t.title = "柱の小径と有効細長比";
  t.headers = {"階", "柱", "断面 (mm)", "本数", "横架材間 (mm)", "要る小径 (mm)", "小径の状態", "有効細長比", "細長比の状態"};
  int closed = 0, open = 0;
  for (const auto& r : rows) {
    const double least = std::min(r.widthMm, r.depthMm);
    const std::string size = r.requiredMm ? (least + 1e-6 >= *r.requiredMm ? "以内" : "超える") : "未評価";
    const std::string slender = r.slenderness > 0 ? (r.slenderness <= 150 + 1e-9 ? "以内" : "超える") : "未評価";
    const std::string storey = r.storey > 0 ? std::to_string(r.storey) + " 階" : "―";
    t.rows.push_back({storey, r.role, fixed(r.widthMm, 0) + "×" + fixed(r.depthMm, 0), std::to_string(r.count), grouped(r.distanceMm),
                      r.requiredMm ? fixed(*r.requiredMm, 1) : "―", size, fixed(r.slenderness, 1), slender});
    const std::string place = storey + " " + r.role + " " + fixed(r.widthMm, 0) + "×" + fixed(r.depthMm, 0) + "（" + std::to_string(r.count) + " 本）";
    a.ratios.push_back({"柱（仕様規定）", place, "小径", "―", r.requiredMm && least > 0 ? std::optional<double>(*r.requiredMm / least) : std::nullopt, size});
    a.ratios.push_back({"柱（仕様規定）", place, "有効細長比／150", "―", r.slenderness > 0 ? std::optional<double>(r.slenderness / 150) : std::nullopt, slender});
    for (const std::string& s : {size, slender}) ++(s == "未評価" ? open : closed);
    if (!r.requiredMm) once(a.missing, "柱の小径：階の重さ Wd が未入力（壁量の計算の入力）");
  }
  a.tables.push_back(std::move(t));
  a.state = closed == 0 ? kReportNotCalculated : open ? kReportPartial : kReportCalculated;
  for (const auto& n : columnTable(rows, columnSizeRouteOf(d)).notes) once(a.notes, n);
  return a;
}

ReportAnswer foundationAnswer(const Document& d) {
  ReportAnswer a;
  a.source = "基礎・地盤の照合（仕様規定）";
  a.command = "check_foundation";
  a.reference = true;
  a.text = "基礎の計画の寸法・配筋を、平成12年建設省告示第1347号の数値と比べます。地盤の値は、調査の結果の入力です。";
  const json j = parsed(construction::checkFoundation(d));
  const json plans = list(j, "plans");
  const auto study = foundationGroundStudy(d);
  if (plans.empty() && !study.hasFoundation) {
    a.missing.push_back("基礎の計画がモデルにありません（ツール › 木造 › 基礎）");
    return a;
  }
  draw::Table t;
  t.title = "基礎の計画";
  t.headers = {"基礎", "形式", "モデルとの関係", "コンクリート (m³)", "確かめていない事"};
  for (const auto& p : plans) {
    const std::string type = p.contains("inputs") ? p.at("inputs").value("type", std::string("strip")) : std::string("strip");
    const std::string status = words(p, "status");
    std::string left;
    for (const auto& u : list(p, "unassessed"))
      if (u.is_string()) left += (left.empty() ? "" : "、") + u.get<std::string>();
    t.rows.push_back({words(p, "name"), type == "mat" ? "べた基礎" : type == "pads" ? "独立基礎" : "布基礎",
                      status == "current" ? "土台・柱と合っている" : status == "modified" ? "手で直した形" : "作り直しが要る", num(p, "known_parts_volume_m3", 2), left});
    if (status != "current") {
      for (const auto& why : list(p, "reasons"))
        if (why.is_string()) once(a.missing, words(p, "name") + "：" + why.get<std::string>());
    }
  }
  if (!t.rows.empty()) a.tables.push_back(std::move(t));
  int closed = 0, open = 0;
  draw::Table g = foundationGroundTable(study);
  g.title = "基礎・地盤と告示第1347号の照合";
  for (const auto& r : study.rows) {
    if (r.result.empty() || r.result == "対象外" || r.result == "入力済み" || r.result == "注") continue;  // (nothing to compare, nothing to add)
    const std::string state = r.result == "規定内" || r.result == "参考（以上）" || r.result == "参考（40 倍以上）" || r.result == "参考（qa 以下）" ? "以内"
                              : r.result == "規定外" || r.result == "参考（下回る）" || r.result == "参考（qa 超）"                                    ? "超える"
                                                                                                                                                      : "未評価";
    const bool judged = state != "未評価";
    ++(judged ? closed : open);
    a.ratios.push_back({"基礎・地盤（仕様規定）", r.part, r.item, "―", std::nullopt, state});
    if (!judged) once(a.missing, r.part + "・" + r.item + "：" + r.result);
  }
  if (!g.rows.empty()) a.tables.push_back(std::move(g));
  a.state = closed == 0 ? kReportNotCalculated : open ? kReportPartial : kReportCalculated;
  return a;
}

ReportAnswer rebarAnswer(const Document& d) {
  ReportAnswer a;
  a.source = "基礎の配筋（入力と告示の数値の照合）";
  a.command = "check_foundation";
  a.reference = true;
  draw::Table t = foundationRebarTable(d);
  if (t.rows.empty()) {
    a.missing.push_back("基礎の配筋が未入力です");
    return a;
  }
  for (auto& r : t.rows)
    for (auto& text : r)
      if (text.empty()) text = "―";
  a.state = kReportCalculated;
  a.tables.push_back(std::move(t));
  return a;
}

// The timber's 許容応力度 (令第89条) by member, from the strengths the checks take.
ReportAnswer allowableAnswer(const Document& d, const json& posts) {
  ReportAnswer a;
  a.source = "木材の許容応力度（令第89条）";
  a.command = "beam_timber";
  a.text = "基準強度 F から、長期 1.1F/3・短期 2F/3、積雪時は長期を 1.3 倍・短期を 0.8 倍とする。常時湿潤の状態にある部材は、検定の章でさらに 0.7 倍としている。";
  draw::Table t;
  t.title = "部材ごとの許容応力度 (N/mm²)";
  t.headers = {"部材", "種類", "基準強度 F", "長期・常時", "長期・積雪時", "短期・積雪時", "短期・暴風時、地震時"};
  const auto row = [&](const std::string& member, const std::string& kind, double f) {
    t.rows.push_back({member, kind, fixed(f, 1), fixed(f * allowableFactor(false, false), 2), fixed(f * allowableFactor(false, true), 2), fixed(f * allowableFactor(true, true), 2),
                      fixed(f * allowableFactor(true, false), 2)});
  };
  for (const auto& r : list(json::parse(beamTimberReport(d), nullptr, false), "roles")) {
    if (!r.value("in_model", false) || words(r, "role") == "default") continue;
    bool first = true;
    for (const auto& [key, kind] : {std::pair<const char*, const char*>{"fb", "曲げ"}, {"fs", "せん断"}})
      if (part(r, key).is_number()) row(first ? words(r, "label") : "", kind, r.at(key).get<double>()), first = false;
    if (first) a.missing.push_back(words(r, "label") + "の材の基準強度（梁の材の入力）");
  }
  const json conditions = part(posts, "conditions");
  bool first = true;
  for (const auto& [key, kind] : {std::pair<const char*, const char*>{"timber_fc", "圧縮"}, {"timber_fb", "曲げ"}})
    if (part(conditions, key).is_number()) row(first ? "柱" : "", kind, conditions.at(key).get<double>()), first = false;
  if (first) a.missing.push_back("柱の材の基準強度（柱の材の入力）");
  t.notes = {"梁は断面のせいによる基準強度の低減、柱は座屈の低減を、検定の章で掛ける。めり込みは「柱」「土台・アンカーボルト」の章。",
             "鉄筋・コンクリート・地盤の許容応力度は「地盤と基礎の接地圧」の章。"};
  a.state = t.rows.empty() ? kReportNotCalculated : a.missing.empty() ? kReportCalculated : kReportPartial;
  if (!t.rows.empty()) a.tables.push_back(std::move(t));
  return a;
}

// The book's words: the hints for the AI's commands away (as on the drawing sheets), and a place told by the model's
// coordinates (「X 3640・Y 0〜5460」, 「Y=3790」, which no drawing has) by the names of the grid. Where in the menus a value goes is
// for the screen, not for the paper.
class BookWords {
 public:
  explicit BookWords(const Document& d) : d_(d) {}
  void operator()(std::string& s) {
    if (s.find("AI") != std::string::npos) s = withoutToolHints(std::move(s));
    withoutMenus(s);
    withoutKeys(s);
    saidTwice(s);
    std::string out;
    for (std::size_t i = 0; i < s.size();) {
      std::size_t end = 0;
      const bool begins = i == 0 || !std::isalnum(static_cast<unsigned char>(s[i - 1]));
      const auto first = begins && (s[i] == 'X' || s[i] == 'Y') && i + 1 < s.size() && (s[i + 1] == ' ' || s[i + 1] == '=') ? whole(s, i + 2, end) : std::nullopt;
      if (!first) {
        out += s[i++];
        continue;
      }
      const bool x = s[i] == 'X';
      out += place(x, *first);
      i = end;
      static const std::string kTo = "〜";
      if (s.compare(i, kTo.size(), kTo) == 0)
        if (const auto second = whole(s, i + kTo.size(), end)) out += kTo + place(x, *second), i = end;
    }
    s = std::move(out);
  }
  void operator()(std::vector<std::string>& list) {
    for (auto& s : list) (*this)(s);
  }
  void lines(std::vector<std::string>& list) {  // notes and what is missing: a line of the screen only is no line of the paper
    (*this)(list);
    list.erase(std::remove(list.begin(), list.end(), std::string()), list.end());
  }
  void operator()(ReportRatio& r) { (*this)(r.place), (*this)(r.what); }
  void operator()(ReportAnswer& a) {
    a.notes.erase(std::remove_if(a.notes.begin(), a.notes.end(), [](const std::string& n) { return n.rfind("足りない値の入れ場所", 0) == 0 || n.rfind("併用の壁の入れ方", 0) == 0; }), a.notes.end());
    (*this)(a.text), lines(a.missing), lines(a.notes);
    for (auto& t : a.tables) {
      (*this)(t.title), (*this)(t.notes);
      for (auto& r : t.rows) (*this)(r);
      sayOnce(t);
    }
    for (auto& r : a.ratios) (*this)(r);
  }

 private:
  static void all(std::string& s, const std::string& from, const std::string& to) {
    for (std::size_t p = 0; (p = s.find(from, p)) != std::string::npos; p += to.size()) s.replace(p, from.size(), to);
  }
  // Where in the menus a value goes (「（申請 › 敷地 …）」, 「。ツール › 木造 › 風圧力...」): the bracket, or the sentence, away.
  static void withoutMenus(std::string& s) {
    static const std::string kOpen = "（", kClose = "）", kStop = "。";
    for (const std::string menu : {"ツール ›", "申請 ›", "建築 ›", "構造・材料の入力 ›"})
      for (std::size_t p = 0; (p = s.find(menu, p)) != std::string::npos;) {
        const std::size_t stop = p ? s.rfind(kStop, p - 1) : std::string::npos;
        const std::size_t open = p ? s.rfind(kOpen, p - 1) : std::string::npos;
        const bool bracket = open != std::string::npos && open + kOpen.size() == p;
        const std::size_t from = bracket ? p : stop == std::string::npos ? 0 : stop + kStop.size();
        // A sentence which tells more than the place stays as it is.
        if (from != p && s.substr(from, p - from).find("入れ場所") == std::string::npos) {
          p += menu.size();
          continue;
        }
        std::size_t to = p;
        for (int depth = 0; to < s.size(); ++to) {
          if (s.compare(to, kOpen.size(), kOpen) == 0) ++depth;
          else if (s.compare(to, kClose.size(), kClose) == 0 && depth-- == 0) break;
          else if (!bracket && depth == 0 && s.compare(to, kStop.size(), kStop) == 0) {
            to += kStop.size();
            break;
          }
        }
        if (bracket && to < s.size()) s.erase(open, to + kClose.size() - open), p = open;
        else s.erase(from, to - from), p = from;
      }
    all(s, kStop + kClose, kClose);
  }
  // 「未評価：A。未評価：A」 (a calculation handing on the reason of another beside its own, the same one).
  static void saidTwice(std::string& s) {
    static const std::string kMark = "未評価：", kAgain = "。" + kMark;
    const std::size_t first = s.find(kMark);
    if (first == std::string::npos) return;
    const std::size_t from = first + kMark.size();
    for (std::size_t p = from; (p = s.find(kAgain, p)) != std::string::npos; p += kAgain.size())
      if (s.compare(p + kAgain.size(), std::string::npos, s, from, p - from) == 0) {
        s.erase(p);
        return;
      }
  }
  // The commands' own keys, which the calculations tell for the AI (「（drift の board_brace。法令には無く…」, 「（brace_plate）」), and the
  // full stops an empty sentence leaves.
  static void withoutKeys(std::string& s) {
    static const std::string kOpen = "（", kClose = "）", kOf = " の ", kStop = "。", kColon = "：";
    all(s, "。pressure の all か基礎梁のキー", "");
    all(s, "風を受ける幅 wind_width_mm を", "風を受ける幅を");
    all(s, "gp_kn で入れます", "柱ごとの軸力で入れます");
    all(s, " qe_kn。", "。");
    all(s, "（foundation_piles の照合の行）", "");
    const auto key = [&](std::size_t& i) {  // small letters with _ . and digits
      const std::size_t from = i;
      if (i < s.size() && s[i] >= 'a' && s[i] <= 'z')
        while (i < s.size() && ((s[i] >= 'a' && s[i] <= 'z') || (s[i] >= '0' && s[i] <= '9') || s[i] == '_' || s[i] == '.')) ++i;
      return i - from >= 4;
    };
    for (std::size_t p = 0; (p = s.find(kOpen, p)) != std::string::npos;) {
      const std::size_t from = p + kOpen.size();
      std::size_t i = from;
      p = from;
      if (!key(i)) continue;
      if (std::size_t k = i + kOf.size(); s.compare(i, kOf.size(), kOf) == 0 && key(k)) i = k;
      if (s.compare(i, kClose.size(), kClose) == 0) s.erase(from - kOpen.size(), i + kClose.size() - from + kOpen.size()), p = from - kOpen.size();
      else if (s.compare(i, kStop.size(), kStop) == 0) s.erase(from, i + kStop.size() - from);
      else if (s.compare(i, kColon.size(), kColon) == 0) s.erase(from, i + kColon.size() - from);
    }
    all(s, "。。", "。");
    if (s.rfind(kStop, 0) == 0) s.erase(0, kStop.size());
  }
  // The same long reason in row after row (a house whose inputs are still to come) is told once, under the table.
  static void sayOnce(draw::Table& t) {
    constexpr std::size_t kLong = 90, kRows = 3;  // bytes: about 30 characters
    int told = 0;
    for (const auto& [mark, keep] : {std::pair<std::string, bool>{"未評価：", true}, {"足りない物：", true}, {"前の章「", false}}) {
      const auto tailAt = [&, &mark = mark, &keep = keep](const std::string& s) -> std::size_t {
        const std::size_t p = s.find(mark);
        if (p == std::string::npos) return p;
        const std::size_t from = p + (keep ? mark.size() : 0);
        return s.size() - from >= kLong && s.find('\n', from) == std::string::npos ? from : std::string::npos;
      };
      std::map<std::string, std::size_t> times;
      for (const auto& r : t.rows)
        for (const auto& s : r)
          if (const auto from = tailAt(s); from != std::string::npos) ++times[s.substr(from)];
      std::map<std::string, std::string> name;
      for (auto& r : t.rows)
        for (auto& s : r) {
          const auto from = tailAt(s);
          if (from == std::string::npos) continue;
          const std::string tail = s.substr(from);
          if (times[tail] < kRows) continue;
          auto [it, fresh] = name.try_emplace(tail);
          if (fresh) it->second = "注 " + std::to_string(++told), t.notes.push_back(it->second + "：" + tail);
          s.replace(from, std::string::npos, it->second);
        }
    }
  }
  // A whole number of mm at `i` (not 「1.25」, not an amount with a unit after it).
  static std::optional<double> whole(const std::string& s, std::size_t i, std::size_t& end) {
    std::size_t k = i + (i < s.size() && s[i] == '-' ? 1 : 0);
    const std::size_t digits = k;
    while (k < s.size() && std::isdigit(static_cast<unsigned char>(s[k]))) ++k;
    if (k == digits || k - digits > 7) return std::nullopt;
    if (k < s.size() && (s[k] == '.' || std::isalnum(static_cast<unsigned char>(s[k])))) return std::nullopt;
    if (k + 1 < s.size() && s[k] == ' ' && std::isalpha(static_cast<unsigned char>(s[k + 1]))) return std::nullopt;
    end = k;
    return std::stod(s.substr(i, k - i));
  }
  const std::string& place(bool x, double at) {
    auto [it, made] = known_.try_emplace({x, at});
    if (made) it->second = placeOnGrid(d_, x, at);
    return it->second;
  }
  const Document& d_;
  std::map<std::pair<bool, double>, std::string> known_;
};

void take(std::vector<ReportAnswer>& to, ReportAnswer a) { to.push_back(std::move(a)); }

int rankOf(const std::string& state) { return state == "超える" ? 0 : state == "以内" ? 1 : 2; }
void sortRatios(std::vector<ReportRatio>& r) {
  std::stable_sort(r.begin(), r.end(), [](const ReportRatio& l, const ReportRatio& o) {
    if (l.ratio.has_value() != o.ratio.has_value()) return l.ratio.has_value();
    if (l.ratio && std::abs(*l.ratio - *o.ratio) > 1e-12) return *l.ratio > *o.ratio;
    return rankOf(l.state) < rankOf(o.state);
  });
}

struct PartSum {
  std::string part;
  int within = 0, over = 0, open = 0;
  const ReportRatio* worst = nullptr;
};
std::vector<PartSum> byPart(const std::vector<ReportRatio>& ratios) {
  std::vector<PartSum> out;
  for (const auto& r : ratios) {
    auto it = std::find_if(out.begin(), out.end(), [&](const PartSum& s) { return s.part == r.part; });
    if (it == out.end()) it = out.insert(out.end(), PartSum{r.part});
    if (r.state == "対象外") continue;
    ++(r.state == "以内" ? it->within : r.state == "超える" ? it->over : it->open);
    if (r.ratio && (!it->worst || *r.ratio > *it->worst->ratio || (*r.ratio == *it->worst->ratio && r.state == "超える"))) it->worst = &r;
  }
  return out;
}

}  // namespace

StructuralReport structuralReport(const Document& document, const std::vector<std::pair<std::string, std::string>>& given, StructuralChain* chain) {
  StructuralReport report;
  std::optional<StructuralChain> own;
  if (!chain) chain = &own.emplace(document);
  const auto outline = projectOutline(document);
  if (const auto it = outline.find("project_name"); it != outline.end()) report.project = it->second;
  report.designer = designerOnDrawings(document);
  const StructureRouteState route = structureRoute(document);
  report.route = route.sentence();
  // The lanes' answers (the chain works each calculation out once).
  std::map<std::string, std::string> texts;
  for (const auto& slot : reportSlots()) {
    const auto g = std::find_if(given.begin(), given.end(), [&](const auto& p) { return p.first == slot.id; });
    if (g != given.end()) texts[slot.id] = g->second;
    else if (slot.read) texts[slot.id] = slot.read(*chain);
  }
  const json wall = document.settings().wallCalculation == "{}" ? json() : parsed(construction::checkWallQuantity(document));
  for (const Plan& plan : plans()) {
    ReportChapter c;
    c.id = plan.id;
    c.title = plan.title;
    c.law = plan.law;
    c.intro = plan.intro;
    std::vector<ReportAnswer> lanes;
    bool absent = false;
    for (const auto& slot : reportSlots()) {
      if (slot.chapter != c.id) continue;
      if (texts.count(slot.id)) {
        lanes.push_back(reportAnswerOf(slot, texts.at(slot.id)));
      } else {
        absent = true;
        ReportAnswer none;
        none.source = slot.title;
        none.command = slot.command;
        none.missing = {"「" + slot.title + "」の計算がまだありません。要る物：" + needsOf(slot.id)};
        lanes.push_back(std::move(none));
      }
    }
    if (c.id == "outline") take(c.answers, outlineAnswer(document, route));
    if (c.id == "policy") take(c.answers, policyAnswer(document, route));
    if (c.id == "loads") {
      take(c.answers, loadsAnswer(document));
      ReportAnswer snow;
      snow.source = "積雪荷重（令第86条）";
      const json members = texts.count("beams") ? json::parse(texts.at("beams"), nullptr, false) : json();
      const json s = part(members, "snow");
      if (part(s, "n_per_m2").is_number()) {
        snow.state = kReportCalculated;
        snow.command = "member_checks";
        snow.text = words(s, "text");
      } else {
        snow.missing = {"積雪荷重（令第86条）の計算。要る物：垂直積雪量、積雪の単位荷重、多雪区域かどうか、屋根の勾配"};
      }
      take(c.answers, std::move(snow));
    }
    if (c.id == "materials") {
      ReportAnswer m = materialsAnswer(document);
      take(c.answers, std::move(m));
      take(c.answers, allowableAnswer(document, texts.count("posts") ? json::parse(texts.at("posts"), nullptr, false) : json()));
    }
    // The app's own G + P check of the beams, unless lane member1's (which has the same numbers and more) answered.
    if (c.id == "beams" && std::none_of(lanes.begin(), lanes.end(), [](const auto& a) { return !a.tables.empty(); })) take(c.answers, beamsAnswer(document));
    // What the first look at the columns could not (an axial force of the wind) is worked out by the second: not told as missing.
    if (lanes.size() == 2 && c.id == "columns" && lanes[0].reference && lanes[1].state == kReportCalculated && !lanes[0].missing.empty()) {
      lanes[0].missing.clear();
      lanes[0].notes.insert(lanes[0].notes.begin(), "「未評価」の組合せ（引張が出る柱、曲げを受ける柱など）は、次の「" + lanes[1].source + "」で確かめています");
    }
    for (auto& a : lanes) take(c.answers, std::move(a));
    if (c.id == "walls") take(c.answers, wallQuantityAnswer(document, wall));
    if (c.id == "joints") {
      ReportAnswer n = nValueAnswer(document);
      if (!n.tables.empty())
        for (auto& f : wallQuantityAnswer(document, wall).figures) {
          f.columnJoints = true;
          f.quarterParts = false;
          f.title = "柱頭・柱脚の番号と仕口（" + f.title.substr(f.title.find("（") + std::string("（").size());
          n.figures.push_back(std::move(f));
        }
      take(c.answers, std::move(n));
    }
    if (c.id == "columns") take(c.answers, columnSizeAnswer(document));
    if (c.id == "ground") take(c.answers, foundationAnswer(document));
    if (c.id == "foundation") take(c.answers, rebarAnswer(document));
    // The chapter's state: of what is not a reference.
    int full = 0, some = 0, none = 0;
    for (const auto& a : c.answers) {
      for (const auto& m : a.missing) once(c.missing, m);
      if (a.reference) continue;
      ++(a.state == kReportCalculated ? full : a.state == kReportPartial ? some : none);
      for (const auto& r : a.ratios) report.ratios.push_back(r);
    }
    c.state = some == 0 && none == 0 && !absent && full > 0 ? kReportCalculated : full + some > 0 ? kReportPartial : kReportNotCalculated;
    ++(c.state == kReportCalculated ? report.calculated : c.state == kReportPartial ? report.partial : report.notCalculated);
    report.chapters.push_back(std::move(c));
  }
  BookWords inBook(document);
  for (auto& c : report.chapters) {
    inBook.lines(c.missing);
    for (auto& a : c.answers) inBook(a);
  }
  for (auto& r : report.ratios) inBook(r);
  sortRatios(report.ratios);
  report.agreement = structuralAgreement(*chain);
  return report;
}

std::function<std::string(std::string)> bookWords(const Document& document) {
  return [inBook = BookWords(document)](std::string s) mutable {
    inBook(s);
    return s;
  };
}
bool structureBookPurpose(const std::string& purpose) { return purpose == kStructurePurpose || purpose == kStructureFiguresPurpose; }

std::string structuralReportJson(const Document& document) {
  const StructuralReport r = structuralReport(document);
  const auto ratioJson = [](const ReportRatio& x) {
    return json{{"part", x.part}, {"place", x.place}, {"what", x.what}, {"load", x.load}, {"ratio", x.ratio ? json(*x.ratio) : json(nullptr)}, {"state", x.state}};
  };
  json chapters = json::array(), reference = json::array();
  int number = 0;
  for (const auto& c : r.chapters) {
    json answers = json::array();
    for (const auto& a : c.answers) {
      json counts = {{"以内", 0}, {"超える", 0}, {"未評価", 0}};
      for (const auto& x : a.ratios)
        if (counts.contains(x.state)) counts[x.state] = counts[x.state].get<int>() + 1;
      json tables = json::array();
      for (const auto& t : a.tables) tables.push_back({{"title", t.title}, {"rows", t.rows.size()}});
      answers.push_back({{"source", a.source}, {"command", a.command}, {"kind", a.reference ? "reference" : "allowable_stress"}, {"state", a.state},
                         {"missing", a.missing}, {"tables", tables}, {"counts", counts}});
      if (a.reference)
        for (const auto& s : byPart(a.ratios))
          reference.push_back({{"part", s.part}, {"以内", s.within}, {"超える", s.over}, {"未評価", s.open}, {"worst", s.worst ? ratioJson(*s.worst) : json(nullptr)}});
    }
    chapters.push_back({{"number", ++number}, {"id", c.id}, {"title", c.title}, {"law", c.law}, {"state", c.state}, {"missing", c.missing}, {"answers", answers}});
  }
  json parts = json::array(), over = json::array(), slots = json::array();
  for (const auto& s : byPart(r.ratios))
    parts.push_back({{"part", s.part}, {"以内", s.within}, {"超える", s.over}, {"未評価", s.open}, {"worst", s.worst ? ratioJson(*s.worst) : json(nullptr)}});
  for (const auto& x : r.ratios)
    if (x.state == "超える") over.push_back(ratioJson(x));
  for (const auto& s : reportSlots())
    slots.push_back({{"id", s.id}, {"chapter", s.chapter}, {"title", s.title}, {"command", s.command.empty() ? json(nullptr) : json(s.command)}, {"built_in", bool(s.read)}});
  return json{{"notice", kStructuralReportNotice},
              {"status", r.notCalculated + r.partial == 0 ? "calculated" : r.calculated + r.partial == 0 ? "not_calculated" : "partial"},
              {"counts", {{"計算済み", r.calculated}, {"一部だけ計算", r.partial}, {"未計算", r.notCalculated}}},
              {"chapters", chapters},
              {"ratios", {{"by_part", parts}, {"over", over}, {"reference_by_part", reference}}},
              {"slots", slots},
              {"book", "render_drawing_set {\"purpose\": \"structure\"} (PDF) / export_drawing_set {\"purpose\": \"structure\"} (DXF, JWW)"},
              {"basis", kStructuralReportCitation}}
      .dump();
}

// ---- the book

namespace {

void answerPages(ReportPaper& paper, const Document& d, const ReportAnswer& a, std::vector<std::string>& notes) {
  paper.section(a.source + (a.reference ? "［参考］" : "") + "　" + a.state);
  paper.paragraph(a.text);
  constexpr double kReduce = 0.8;
  for (const auto& t : a.tables) paper.table(t);
  for (const auto& f : a.figures) {
    draw::ViewSpec view = f;
    bool drawn = false;
    std::string why;
    // The largest scale the page holds: at each, the drawing as it is, then drawn larger and reduced with its words (as an A3
    // drawing is to A4: words of 2.5 mm are 2.0 mm then), each upright, then turned a quarter along the page.
    std::vector<std::pair<double, double>> ways;
    for (const double scale : {50.0, 75.0, 100.0, 125.0, 150.0, 200.0, 250.0, 300.0}) ways.push_back({scale, 1.0}), ways.push_back({scale, kReduce});
    for (const auto& [scale, reduce] : ways) {
      view.paperScale = scale * reduce;
      const auto made = draw::makeView(d, view);
      if (!made) {
        why = made.error();
        break;
      }
      draw::SheetSpec s;
      s.scale = scale * reduce;
      s.paper = "auto";
      s.frame = false;
      s.compactDiagram = true;
      s.forSubmission = true;
      draw::View bare = *made;
      bare.calculationNotes.clear();
      const auto laid = draw::layoutSheet(bare, s);
      if (!laid) {
        why = laid.error();
        break;
      }
      const std::string caption = "縮尺 1:" + fixed(scale, 0);
      if (paper.figure(*laid, caption, reduce) || paper.figure(*laid, caption, reduce, true)) {
        drawn = true;
        break;
      }
      why = "A4 に入りません";
    }
    if (!drawn) {
      paper.paragraph("図「" + f.title + "」を載せられませんでした（" + why + "）。");
      notes.push_back("計算書の図「" + f.title + "」：" + why);
    }
  }
  if (!a.notes.empty()) {
    paper.section("仮定・根拠（" + a.source + "）");
    paper.bullets(a.notes);
  }
}

void missingList(ReportPaper& paper, const std::vector<std::string>& missing) {
  if (missing.empty()) return;
  paper.section("この章に足りない物");
  constexpr std::size_t kMost = 40;
  std::vector<std::string> shown(missing.begin(), missing.begin() + static_cast<std::ptrdiff_t>(std::min(missing.size(), kMost)));
  if (missing.size() > kMost) shown.push_back("ほか " + std::to_string(missing.size() - kMost) + " 件（全部は、もとの計算の画面にあります）");
  paper.bullets(shown);
}

draw::Table sumTable(const std::string& title, const std::vector<PartSum>& sums) {
  draw::Table t;
  t.title = title;
  t.headers = {"部位", "以内", "超える", "未評価", "一番大きい比", "その所", "見た力・荷重"};
  for (const auto& s : sums)
    t.rows.push_back({s.part, std::to_string(s.within), std::to_string(s.over), std::to_string(s.open), s.worst ? reportRatioText(*s.worst->ratio, s.worst->state == "超える") + (s.worst->state == "未評価" ? "（足りない力がある：未評価）" : "") : "―",
                      s.worst ? s.worst->place : "―", s.worst ? s.worst->what + (s.worst->load == "―" || s.worst->load.empty() ? "" : "、" + s.worst->load) : "―"});
  return t;
}

void summaryPages(ReportPaper& paper, const StructuralReport& r) {
  paper.section("許容応力度による検定");
  if (r.ratios.empty()) {
    paper.paragraph("検定した部材がまだありません。");
  } else {
    draw::Table t = sumTable("部位ごとの検定比", byPart(r.ratios));
    t.notes = {"数は、力の種類・荷重ごとの検定の数です。", "検定比＝生ずる力（応力度）÷許容耐力（許容応力度）。1.00 以下が「以内」。未評価の所があるうちは、全体が「以内」とは言えません。"};
    paper.table(t);
    draw::Table over;
    over.title = "1.00 を超えた所";
    over.headers = {"部位", "所", "見た力", "荷重", "比"};
    for (const auto& x : r.ratios)
      if (x.state == "超える") over.rows.push_back({x.part, x.place, x.what, x.load, x.ratio ? reportRatioText(*x.ratio, true) : "―"});
    if (std::none_of(r.ratios.begin(), r.ratios.end(), [](const auto& x) { return x.state == "以内" || x.state == "超える"; })) paper.paragraph("検定できた所がまだありません（どの所も未評価です）。");
    else if (over.rows.empty()) paper.paragraph("計算した範囲で、1.00 を超えた所はありません。");
    else paper.table(over);
  }
  // Lane struct1: the same thing in several chapters.
  paper.section("章どうしの照合");
  draw::Table match;
  match.title = "同じ力・材料・寸法が、章ごとに同じ値か";
  match.headers = {"物", "単位", "結果", "章ごとの値"};
  for (const auto& a : json::parse(r.agreement))
    if (words(a, "state") != "one") match.rows.push_back({words(a, "what"), words(a, "unit").empty() ? "―" : words(a, "unit"), words(a, "state_name"), words(a, "text")});
  if (match.rows.empty()) paper.paragraph("2 つ以上の章で使った同じ物が、まだありません。");
  else {
    match.notes = {"「違う」は、どちらかの章だけに人が値を入れた時などに出ます。そろえるまで、全体は参考値内になりません。高さは、5 cm までの差を同じと見ています（入力は四捨五入した値のことがあるため）。"};
    paper.table(match);
  }
  std::vector<ReportRatio> reference;
  for (const auto& c : r.chapters)
    for (const auto& a : c.answers)
      if (a.reference) reference.insert(reference.end(), a.ratios.begin(), a.ratios.end());
  paper.section("仕様規定の確かめ［参考］");
  if (reference.empty()) {
    paper.paragraph("仕様規定の確かめがまだありません。");
  } else {
    draw::Table t = sumTable("仕様規定の確かめ（数）", byPart(reference));
    t.notes = {"許容応力度による検定の代わりではありません。中身は各章の［参考］の節にあります。"};
    paper.table(t);
  }
}

struct DrawingKind {
  const char* title;
  std::vector<const char*> names;     // in the sheet's name
  std::vector<const char*> chapters;  // ids
};
void drawingPages(ReportPaper& paper, const Document& d, const DrawingSetSpec& given, const StructuralReport& r, std::vector<std::string>& notes) {
  static const std::vector<DrawingKind> kinds{
      {"基礎伏図", {"基礎伏図", "基礎・土台伏図", "杭位置図"}, {"ground", "foundation", "sill"}},
      {"床伏図", {"床伏図"}, {"beams", "diaphragm"}},
      {"小屋伏図・下屋伏図", {"小屋伏図", "下屋伏図"}, {"beams", "diaphragm", "roofing"}},
      {"軸組図", {"軸組図"}, {"walls", "columns", "beams"}},
      {"構造詳細図・仕様表", {"構造詳細図", "仕様表"}, {"joints", "materials", "foundation"}},
      {"矩計図", {"矩計図"}, {"roofing", "loads"}},
      {"耐力壁の図", {"耐力壁配置図", "耐力壁図", "耐力壁の一覧"}, {"walls"}},
      {"柱頭・柱脚の図と表", {"柱頭柱脚金物", "使用金物一覧", "接合金物"}, {"joints"}},
  };
  static const std::vector<const char*> others{"断熱仕様", "開口部仕様", "電気設備"};  // details and tables not of the structure
  std::map<std::string, std::string> numbers;
  int n = 0;
  for (const auto& c : r.chapters) numbers[c.id] = std::to_string(++n);
  DrawingSetSpec spec = given;
  spec.purpose = "submit";
  spec.onSheet = nullptr;
  spec.prefix = DrawingSetSpec{}.prefix;
  const auto set = drawingSet(d, spec);
  paper.paragraph("この計算書の章と、確認申請の提出用の図面一式の番号の対応です。略伏図・略軸組図の代わりに、同じモデルから作ったこれらの図面を見ます"
                  "（施行規則 第1条の3 表三の備考）。");
  draw::Table t;
  t.title = "構造図の番号";
  t.headers = {"図面の種類", "番号と名前（提出用の一式）", "この計算書の章"};
  bool absent = false;
  for (const auto& k : kinds) {
    std::string found, chapters;
    if (set)
      for (std::size_t i = 0; i < set->names.size(); ++i)
        if (std::none_of(others.begin(), others.end(), [&](const char* name) { return set->names[i].find(name) != std::string::npos; }) &&
            std::any_of(k.names.begin(), k.names.end(), [&](const char* name) { return set->names[i].find(name) != std::string::npos; }))
          found += (found.empty() ? "" : "\n") + set->numbers[i] + " " + set->names[i];
    for (const char* id : k.chapters) chapters += (chapters.empty() ? "" : "、") + numbers[id] + "章";
    absent |= found.empty();
    t.rows.push_back({k.title, found.empty() ? "提出用の一式に入っていない" : found, chapters});
  }
  if (!set) {
    t.notes.push_back("図面一式を作れませんでした：" + set.error());
    notes.push_back("構造図の番号：図面一式を作れませんでした（" + set.error() + "）");
  } else if (absent) {
    const auto timber = specificTimberReading(d);
    if (timber.applies())
      t.notes.push_back("計画概要の「構造の確かめ方」が仕様規定なので、伏図・軸組図は提出用から外れています（施行規則 第1条の3 第1項第1号イ(2)）。構造計算で確かめる建物では「構造計算で安全性を確かめた」にすると入ります。");
    else
      t.notes.push_back("入っていない図面は、モデルに元になる部材や入力がまだ無い物です。");
  }
  paper.table(t);
}

// 表三（四）項's documents and where the book has them.
void lawPages(ReportPaper& paper, const StructuralReport& r) {
  struct Row {
    const char *group, *document, *what;
    std::vector<const char*> chapters;
    const char* other = "";
  };
  static const std::vector<Row> rows{
      {"共通事項", "構造計算チェックリスト", "プログラムの使用条件に合うかの確かめ", {"policy"}, "認定プログラムではないので、条件と方針だけ"},
      {"共通事項", "使用構造材料一覧表", "材料の種別と使う部位、許容応力度と基準強度、認定品", {"materials"}, ""},
      {"共通事項", "特別な調査又は研究の結果等説明書", "認定・特別な調査や研究・解析の仮定", {"policy"}, "使った時に設計者が足す"},
      {"令第82条各号", "基礎・地盤説明書", "地盤の調査、支持地盤、基礎の工法、地盤の許容応力度", {"ground"}, ""},
      {"令第82条各号", "略伏図・略軸組図", "部材の配置と符号", {}, "構造図の番号との対応の章（図面で代える）"},
      {"令第82条各号", "部材断面表", "部材の断面と材料", {"materials", "beams", "columns"}, ""},
      {"令第82条各号", "荷重・外力計算書", "固定・積載・積雪荷重、風圧力、地震力など", {"loads", "seismic", "wind"}, ""},
      {"令第82条各号", "応力計算書", "部材に生ずる力、耐力壁の負担、基礎の反力", {"walls", "diaphragm", "beams", "columns", "ground"}, "応力図は鉛直荷重時と水平荷重時（10 章）、基礎反力図（14 章）。どちらも参考の図"},
      {"令第82条各号", "断面計算書", "部材と接合部の応力度・許容応力度・その比", {"walls", "diaphragm", "joints", "beams", "columns", "sill", "foundation"}, "断面検定比図は 16 章（参考の図）"},
      {"令第82条各号", "基礎ぐい等計算書", "基礎ぐい・床版・小ばり等の計算", {"ground", "foundation"}, ""},
      {"令第82条各号", "使用上の支障に関する計算書", "たわみなど（令第82条第四号）", {"beams"}, ""},
      {"令第82条の4", "使用構造材料一覧表", "屋根ふき材・外装材などの材料", {"roofing"}, ""},
      {"令第82条の4", "荷重・外力計算書、応力計算書", "屋根ふき材等の風圧力と応力", {"roofing"}, ""},
      {"令第82条の4", "屋根ふき材等計算書", "屋根ふき材等と留め付けの検定", {"roofing"}, ""},
  };
  std::map<std::string, std::pair<int, const ReportChapter*>> by;
  int n = 0;
  for (const auto& c : r.chapters) by[c.id] = {++n, &c};
  paper.paragraph("規則が構造計算書に求める図書（表三（四）項）を、この計算書のどの章が受けるかの表です。");
  draw::Table t;
  t.title = "求められる図書と章の対応";
  t.headers = {"区分", "図書", "中身（要約）", "章と状態", "備考"};
  for (const auto& row : rows) {
    std::string where;
    for (const char* id : row.chapters) {
      const auto& [number, c] = by.at(id);
      where += (where.empty() ? "" : "\n") + std::to_string(number) + "章 " + c->state;
    }
    t.rows.push_back({row.group, row.document, row.what, where.empty() ? "―" : where, *row.other ? row.other : "―"});
  }
  t.notes = {std::string("応力図・基礎反力図・断面検定比図の様式：") + kStructuralFiguresBasis + "様式は別の記載の方法も認め、その時は考え方の説明を求めています。考え方は各図の節にあります。認定プログラムの出力ではなく、参考の図です。",
             "構造設計一級建築士などが構造計算で安全性を確かめた時の証明書（建築士法第20条第2項）の写しは、別に付けます。"};
  paper.table(t);
}

}  // namespace

Result<DrawingSet> structuralReportSet(const Document& document, const DrawingSetSpec& spec) {
  StructuralChain chain(document);
  const StructuralFigures figures = structuralFigures(chain);
  const bool alone = spec.purpose == kStructureFiguresPurpose;  // lane structfig1: the drawings, without the book
  StructuralReport r;
  if (alone) {
    const auto outline = projectOutline(document);
    if (const auto it = outline.find("project_name"); it != outline.end()) r.project = it->second;
  } else {
    r = structuralReport(document, {}, &chain);
  }
  if (r.project.empty()) r.project = spec.title.project;
  if (r.designer.empty()) r.designer = spec.title.author;
  r.date = spec.title.date;
  DrawingSet set;
  set.purpose = alone ? kStructureFiguresPurpose : kStructurePurpose;
  ReportPaper body;
  struct Entry {
    std::string title, state;
    int page;
  };
  std::vector<Entry> entries;
  int number = 0;
  const auto begin = [&](const std::string& title, const std::string& state) {
    const std::string whole = std::to_string(++number) + "　" + title;
    body.chapter(whole);
    entries.push_back({whole, state, body.page()});
  };
  for (const auto& c : r.chapters) {
    begin(c.title, c.state);
    body.paragraph("受ける図書と根拠：" + c.law, 2.5);
    body.paragraph("状態：" + c.state, 3.2);
    // What has something to show first; what is only missing is said together at the chapter's end.
    for (const auto& a : c.answers)
      if (!a.tables.empty() || a.state != kReportNotCalculated) answerPages(body, document, a, set.notes);
    for (const auto& a : c.answers)
      if (a.tables.empty() && a.state == kReportNotCalculated) body.section(a.source + (a.reference ? "［参考］" : "") + "　" + kReportNotCalculated), body.bullets(a.missing);
    std::vector<std::string> rest;  // of the answers shown
    for (const auto& a : c.answers)
      if (!a.tables.empty() || a.state != kReportNotCalculated)
        for (const auto& m : a.missing) once(rest, m);
    if (c.id == "beams") structuralFigurePages(body, figures, FigurePart::Stress, set.notes);
    if (c.id == "ground") structuralFigurePages(body, figures, FigurePart::Reaction, set.notes);
    missingList(body, rest);
  }
  if (alone) {
    const auto chapter = [&](const char* title, FigurePart part) {
      body.chapter(title);
      body.paragraph(std::string(kStructuralReportNotice), 2.5);
      structuralFigurePages(body, figures, part, set.notes);
    };
    chapter("断面検定比図", FigurePart::Ratio);
    chapter("応力図", FigurePart::Stress);
    chapter("基礎反力図", FigurePart::Reaction);
  } else {
    begin("検定比のまとめ", "");
    summaryPages(body, r);
    structuralFigurePages(body, figures, FigurePart::Ratio, set.notes);
    begin("構造図の番号との対応", "");
    drawingPages(body, document, spec, r, set.notes);
    begin("規則が求める図書との対応", "");
    lawPages(body, r);
  }

  // The cover and the contents, whose page numbers count themselves.
  std::vector<ReportPaper::Page> pages;
  for (int front = 2, tries = 0; !alone && tries < 4; ++tries) {
    ReportPaper f;
    f.chapter("");
    f.pages().back().items.clear();
    const double mid = ReportPaper::kWidth / 2 + 5;
    double y = 232;
    for (const auto& l : reportLines(r.project.empty() ? "工事名 未入力" : r.project, 150, 7.0)) f.words(mid, y, l, 7.0, 1), y -= 11;
    y -= 8;
    f.words(mid, y, "構造計算書", 11.0, 1);
    f.rule(mid - 45, y - 11, mid + 45, y - 11, 0.5);
    f.words(mid, y - 19, "許容応力度計算（令第82条各号・第82条の4）", 4.0, 1);
    y = 158;
    const auto line = [&](const std::string& label, const std::string& text) {
      f.words(52, y, label, 3.4);
      for (const auto& l : reportLines(text.empty() ? "未入力" : text, 104, 3.4)) f.words(82, y, l, 3.4), y -= 5.6;
      y -= 2.6;
    };
    const auto outline = projectOutline(document);
    const auto address = outline.find("address");
    line("地名地番", address == outline.end() ? "" : address->second);
    line("設計者", r.designer);
    line("作成日", r.date);
    line("計算の状態", "計算済み " + std::to_string(r.calculated) + " 章、一部だけ計算 " + std::to_string(r.partial) + " 章、未計算 " + std::to_string(r.notCalculated) + " 章");
    y -= 6;
    const auto notice = reportLines(std::string(kStructuralReportNotice), 128, 3.2);
    const double top = y + 5, bottom = y - 5.4 * static_cast<double>(notice.size()) - 1;
    for (const auto& l : notice) f.words(46, y, l, 3.2), y -= 5.4;
    f.rule(41, top, 179, top, 0.25), f.rule(41, bottom, 179, bottom, 0.25), f.rule(41, top, 41, bottom, 0.25), f.rule(179, top, 179, bottom, 0.25);
    f.words(mid, 36, "SketchBRep", 3.0, 1);
    f.chapter("目次");
    draw::Table t;
    t.headers = {"章", "状態", "頁"};
    for (const auto& e : entries) t.rows.push_back({e.title, e.state.empty() ? "―" : e.state, std::to_string(e.page + front)});
    t.notes = {"状態は、許容応力度による検定（荷重・材料の章は、その章の計算）がどこまであるかです。仕様規定の確かめは［参考］として、状態に数えません。",
               "未計算：答えがまだ無い章。要る物を章の中に書いています。一部だけ計算：検定した所と、していない所があります。"};
    f.table(t);
    f.section("この計算書の根拠");
    f.paragraph(kStructuralReportCitation, 2.6);
    f.pages().front().chapter = "表紙";
    pages = f.pages();
    if (f.page() == front) break;
    front = f.page();
  }
  pages.insert(pages.end(), body.pages().begin(), body.pages().end());
  set.sheets = reportSheets(pages, r.project.empty() ? "工事名 未入力" : r.project, alone ? "構造計算の図（参考値）" : "構造計算書（参考値）");
  std::map<std::string, int> parts;
  for (const auto& p : pages) ++parts[p.chapter];
  const int digits = pages.size() >= 100 ? 3 : 2;
  for (std::size_t i = 0; i < pages.size(); ++i) {
    std::string n = std::to_string(i + 1);
    n.insert(0, n.size() < static_cast<std::size_t>(digits) ? static_cast<std::size_t>(digits) - n.size() : 0, '0');
    set.numbers.push_back("P-" + n);
    set.names.push_back(pages[i].chapter + (parts[pages[i].chapter] > 1 ? "（" + std::to_string(pages[i].part) + "/" + std::to_string(parts[pages[i].chapter]) + "）" : "") +
                        (pages[i].shows.empty() ? "" : "　" + pages[i].shows));
    set.sheets[i].title = set.names.back();
    if (spec.onSheet) spec.onSheet(set.numbers.back(), set.names.back(), set.sheets[i]);
  }
  return set;
}

}  // namespace sbr::doc
