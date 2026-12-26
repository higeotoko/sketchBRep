// Lane rebarloft (docs/lanes/rebarloft.md): the rebar of a foundation plan and its 人通口. See FoundationRebar.h.
#include "sbr/doc/SiteFit.h"  // lane sitefix1
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/FoundationRebar.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <regex>
#include <set>
#include <stdexcept>
#include <tuple>

#include <gp_Pnt.hxx>

#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc {
namespace {
using nlohmann::json;

void need(bool yes, const std::string& why) {
  if (!yes) throw std::runtime_error(why);
}
std::string fmt(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%g", v);
  return b;
}
std::string mm(double v) { return fmt(v) + " mm"; }

// The words of the notice and of the order, as read (rebar-loft-source.md §1.1・§1.2, 2026-12-05).
constexpr const char* kTop = "第3項五号：径12 mm 以上の異形鉄筋、立上りの上端に 1 本以上";
constexpr const char* kBottom = "第3項五号：径12 mm 以上の異形鉄筋、下部の底盤に 1 本以上";
constexpr const char* kVertical = "第3項六号：径9 mm 以上を 30 cm 以下の間隔で縦に";
constexpr const char* kSlab = "第3項七号：径9 mm 以上を縦横に 30 cm 以下の間隔で";
constexpr const char* kFooting = "第4項三号：幅 24 cm 超の時、径9 mm 以上 @30 cm 以下、両端の径9 mm 以上と緊結";
constexpr const char* kVent = "第3項八号：換気口の周辺に径9 mm 以上の補強筋";
constexpr const char* kNoticeSource =
    "平成12年建設省告示第1347号 第一（令和7年国土交通省告示第215号による改正後。https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006441.pdf 、"
    "https://www.mlit.go.jp/jutakukentiku/build/content/001879919.pdf 、2026-12-05 確認。"
    "令和6年国土交通省告示第1005号 第四条（令和7年4月1日施行）で旧五号イ〜ニが五号〜八号になった：https://www.mlit.go.jp/jutakukentiku/build/content/001754982.pdf 5〜7頁、2026-12-22 確認）";
constexpr const char* kOrderSource =
    "建築基準法施行令（e-Gov 325CO0000000338、2026-11-01 施行の版、2026-12-05 確認）。第3章第6節（令73・74・79）が木造の家の基礎に"
    "審査の項目として掛かるかは令第71条の本文では決めきれないため、参考として並べます";

json bar(const json& j, const char* key, const std::string& what) {
  need(j.contains(key) && j.at(key).is_string(), what + "の鉄筋（bar：\"D13\" や \"φ9\"）を指定します");
  const auto b = parseRebarBar(j.at(key).get<std::string>());
  need(b.has_value(), what + "の鉄筋は \"D13\"（異形鉄筋）や \"φ9\"（丸鋼）の形で書きます: " + j.at(key).get<std::string>());
  return b->text;
}
double positive(const json& j, const char* key, const std::string& what, double low, double high) {
  need(j.at(key).is_number(), what + "は数値です");
  const double v = j.at(key).get<double>();
  need(std::isfinite(v) && v >= low && v <= high, what + "が範囲外です");
  return v;
}
void keys(const json& j, const std::set<std::string>& allowed, const std::string& what) {
  need(j.is_object(), what + "は {…} で指定します");
  for (const auto& [k, v] : j.items()) {
    (void)v;
    need(allowed.count(k) > 0, what + "の不明な項目: " + k);
  }
}

struct Plan {
  std::string name;
  json inputs;
  bool mat = false;
};
}  // namespace
json foundationPassageRows(const json& manifest, bool addedOnly) {
  json out = json::array();
  if (!manifest.is_object()) return out;
  const json in = manifest.value("inputs", json::object());
  int step = 0;  // the step 人通口's number, as in the record
  if (in.is_object() && in.contains("passages") && in.at("passages").is_array())
    for (const auto& p : in.at("passages"))
      if (p.is_object() && p.value("from", std::string()) == "step") {  // lane stepcrawl1: only those made; where they were made
        ++step;
        if (addedOnly) continue;
        for (const auto& s : manifest.value("step_passages", json::array()))
          if (s.value("no", 0) == step && s.value("status", std::string()) == "made") {
            json row = p;
            row["along"] = s.at("along"), row["at"] = s.at("at");
            out.push_back(std::move(row));
            break;
          }
      } else if (!addedOnly || (p.is_object() && p.value("auto", false))) out.push_back(p);
  if (manifest.contains("auto_passages") && manifest.at("auto_passages").is_array())
    for (const auto& p : manifest.at("auto_passages")) out.push_back(p);
  return out;
}
namespace {
std::vector<Plan> plansOf(const Document& document) {
  std::vector<Plan> out;
  for (const Object& root : document.objects()) {
    const auto stored = root.attributes.find("foundation_plan");
    if (stored == root.attributes.end()) continue;
    const json manifest = json::parse(stored->second, nullptr, false);
    if (!manifest.is_object() || !manifest.contains("inputs")) continue;
    const json& in = manifest.at("inputs");
    const std::string type = in.value("type", std::string("strip"));
    if (type == "pads") continue;
    json all = in;  // lane bugfix1 (review 1): with the added 人通口 (the plan's record)
    if (const json rows = foundationPassageRows(manifest); !rows.empty()) all["passages"] = rows;
    if (manifest.contains("passage_checks")) all["passage_checks"] = manifest.at("passage_checks");  // lane found2
    out.push_back({root.name.empty() ? std::string("基礎") : root.name, all, type == "mat"});
  }
  return out;
}
std::optional<RebarBar> barOf(const json& part) {
  if (!part.is_object() || !part.contains("bar") || !part.at("bar").is_string()) return std::nullopt;
  return parseRebarBar(part.at("bar").get<std::string>());
}
std::string judged(bool ok) { return ok ? "規定内" : "規定外"; }
// The bar as one line: "1-D13 SD295" / "D10@300（フック付き）".
std::string countText(const json& part, const std::string& grade) {
  return std::to_string(part.value("count", 1)) + "-" + part.value("bar", std::string()) + (grade.empty() ? "" : " " + grade);
}
std::string pitchText(const json& part, const std::string& grade) {
  std::string s = part.value("bar", std::string()) + "@" + fmt(part.value("pitch", 0.0)) + (grade.empty() ? "" : " " + grade);
  if (part.contains("hook")) s += part.at("hook").get<bool>() ? "（フック付き）" : "（フック無し）";
  return s;
}
// The stage 8 / table summary of one plan's rebar, as the examples' 仕様表 write it.
std::string summaryOf(const json& r, bool mat) {
  const std::string grade = r.value("grade", std::string());
  std::vector<std::string> parts;
  if (r.contains("top")) parts.push_back("上端主筋 " + countText(r.at("top"), ""));
  if (r.contains("bottom")) parts.push_back("下端主筋 " + countText(r.at("bottom"), ""));
  if (r.contains("vertical")) parts.push_back("縦筋 " + pitchText(r.at("vertical"), ""));
  if (r.contains("web")) parts.push_back("腹筋 " + countText(r.at("web"), ""));
  if (mat && r.contains("slab")) {
    const json& s = r.at("slab");
    parts.push_back("底盤 " + pitchText(s, "") + (s.value("both_ways", false) ? " 縦横" : " 一方向") +
                    (s.value("layers", 1) == 2 ? "・ダブル" : "・シングル"));
  }
  if (!mat && r.contains("footing")) parts.push_back("底盤 " + pitchText(r.at("footing"), ""));
  if (!mat && r.contains("footing_edge")) parts.push_back("底盤の両端 " + r.at("footing_edge").value("bar", std::string()));
  if (r.contains("vent")) parts.push_back("換気口の周辺 " + r.at("vent").value("bar", std::string()));
  std::string s;
  for (const auto& p : parts) s += (s.empty() ? "" : "、") + p;
  if (!grade.empty()) s += "（" + grade + "）";
  return s.empty() ? std::string("—") : s;
}
}  // namespace

std::optional<RebarBar> parseRebarBar(const std::string& text) {
  static const std::regex form(R"(^\s*(D|d|φ|Φ|ϕ|Ø|ø)\s*([0-9]+(?:\.[0-9]+)?)\s*$)");
  std::smatch m;
  if (!std::regex_match(text, m, form)) return std::nullopt;
  RebarBar b;
  b.deformed = m[1] == "D" || m[1] == "d";
  b.dia = std::stod(m[2]);
  if (!(b.dia >= 3 && b.dia <= 51)) return std::nullopt;
  b.text = (b.deformed ? std::string("D") : std::string("φ")) + fmt(b.dia);
  return b;
}

json normalizeFoundationRebar(const json& rebar, bool mat) {
  if (rebar.is_null()) return json();
  keys(rebar,
       {"top", "bottom", "vertical", "web", "slab", "footing", "footing_edge", "vent", "grade", "concrete_fc", "slump",
        "cover_stem", "cover_base", "lap", "anchorage", "source"},
       "配筋（rebar）");
  json out = json::object();
  const auto counted = [&](const char* key, const std::string& what) {
    if (!rebar.contains(key) || rebar.at(key).is_null()) return;
    const json& p = rebar.at(key);
    keys(p, {"bar", "count"}, what);
    json o = {{"bar", bar(p, "bar", what)}, {"count", 1}};
    if (p.contains("count")) {
      need(p.at("count").is_number_integer() && p.at("count").get<int>() >= 1 && p.at("count").get<int>() <= 20, what + "の本数は 1〜20 です");
      o["count"] = p.at("count").get<int>();
    }
    out[key] = o;
  };
  const auto pitched = [&](const char* key, const std::string& what, const std::set<std::string>& more) {
    if (!rebar.contains(key) || rebar.at(key).is_null()) return;
    const json& p = rebar.at(key);
    std::set<std::string> allowed{"bar", "pitch", "hook"};
    allowed.insert(more.begin(), more.end());
    keys(p, allowed, what);
    need(p.contains("pitch"), what + "の間隔（pitch mm）を指定します");
    json o = {{"bar", bar(p, "bar", what)}, {"pitch", positive(p, "pitch", what + "の間隔", 10, 2000)}};
    if (p.contains("hook")) {
      need(p.at("hook").is_boolean(), what + "のフック（hook）は true/false です");
      o["hook"] = p.at("hook").get<bool>();
    }
    if (more.count("both_ways")) {
      need(!p.contains("both_ways") || p.at("both_ways").is_boolean(), "底盤の縦横（both_ways）は true/false です");
      o["both_ways"] = p.value("both_ways", true);
      need(!p.contains("layers") || (p.at("layers").is_number_integer() && (p.at("layers") == 1 || p.at("layers") == 2)),
           "底盤の段（layers）は 1（シングル）か 2（ダブル）です");
      o["layers"] = p.value("layers", 1);
    }
    out[key] = o;
  };
  counted("top", "立上りの上端の主筋");
  counted("bottom", "立上りの下部の主筋");
  pitched("vertical", "立上りの縦の補強筋", {});
  counted("web", "腹筋");
  if (mat) {
    need(!rebar.contains("footing") && !rebar.contains("footing_edge"), "べた基礎には footing・footing_edge（布基礎の底盤）はありません。slab を使います");
    pitched("slab", "耐圧盤（底盤）の補強筋", {"both_ways", "layers"});
  } else {
    need(!rebar.contains("slab"), "布基礎には slab（べた基礎の底盤）はありません。footing・footing_edge を使います");
    pitched("footing", "底盤の補強筋", {});
    if (rebar.contains("footing_edge") && !rebar.at("footing_edge").is_null()) {
      keys(rebar.at("footing_edge"), {"bar"}, "底盤の両端の鉄筋");
      out["footing_edge"] = {{"bar", bar(rebar.at("footing_edge"), "bar", "底盤の両端の鉄筋")}};
    }
  }
  if (rebar.contains("vent") && !rebar.at("vent").is_null()) {
    keys(rebar.at("vent"), {"bar"}, "換気口の周辺の補強筋");
    out["vent"] = {{"bar", bar(rebar.at("vent"), "bar", "換気口の周辺の補強筋")}};
  }
  for (const char* key : {"grade", "source"})
    if (rebar.contains(key) && !rebar.at(key).is_null()) {
      need(rebar.at(key).is_string(), std::string(key) + "は文字列です");
      if (!rebar.at(key).get<std::string>().empty()) out[key] = rebar.at(key);
    }
  const auto value = [&](const char* key, const char* what, double low, double high) {
    if (rebar.contains(key) && !rebar.at(key).is_null()) out[key] = positive(rebar, key, what, low, high);
  };
  value("concrete_fc", "コンクリートの設計基準強度（N/mm²）", 1, 200);
  value("slump", "スランプ（cm）", 1, 30);
  value("cover_stem", "立上りのかぶり厚さ（mm）", 1, 300);
  value("cover_base", "底盤のかぶり厚さ（mm）", 1, 300);
  value("lap", "継手の重ね長さ（鉄筋の径の倍数）", 1, 200);
  value("anchorage", "定着の長さ（鉄筋の径の倍数）", 1, 200);
  return out;
}

json normalizePassageReinforcement(const json& r, bool step) {
  if (r.is_null()) return json();
  std::set<std::string> names{"bar", "extend", "diagonal", "anchorage"};
  if (step) names.insert({"over", "under", "corner", "side"});  // lane stepcrawl1
  keys(r, names, "人通口の補強（reinforcement）");
  json out = json::object();
  if (r.contains("bar")) out["bar"] = bar(r, "bar", "人通口の横筋");
  if (r.contains("extend")) out["extend"] = positive(r, "extend", "人通口の横筋の延ばし（mm）", 0, 5000);
  if (r.contains("diagonal")) out["diagonal"] = bar(r, "diagonal", "人通口の斜め筋");
  if (r.contains("anchorage")) out["anchorage"] = positive(r, "anchorage", "人通口の斜め筋の定着（mm）", 0, 5000);
  const auto number = [&](const json& from, const char* key, const char* what) {
    if (!from.contains(key) || from.at(key).is_null()) return json();
    need(from.at(key).is_number_integer() && from.at(key).get<int>() >= 0 && from.at(key).get<int>() <= 20, std::string(what) + "は 0〜20 の本数です");
    return json(from.at(key).get<int>());
  };
  for (const auto& [key, what] : {std::pair{"over", "人通口の上の横筋（over）"}, std::pair{"under", "人通口の下の横筋（under）"}, std::pair{"corner", "人通口の斜め筋の全部の本数（corner）"}})
    if (const json n = number(r, key, what); !n.is_null()) out[key] = n;
  if (r.contains("side") && !r.at("side").is_null()) {
    keys(r.at("side"), {"bar", "count"}, "人通口の脇の縦筋（side）");
    out["side"] = {{"bar", bar(r.at("side"), "bar", "人通口の脇の縦筋")}};
    if (const json n = number(r.at("side"), "count", "人通口の脇の縦筋の片側の本数（side.count）"); !n.is_null()) out["side"]["count"] = n;
  }
  return out;
}

namespace {
const char* statusWord(const std::string& s) { return s == "ok" ? "合う" : s == "ng" ? "合わない" : "未判定"; }
}  // namespace
json foundationPassageCheck(const json& passage, std::optional<double> spanMm, std::optional<double> nearMm) {
  json items = json::array();
  std::string fix;
  const auto add = [&](const char* name, const std::string& status, const std::string& text) { items.push_back({{"item", name}, {"status", status}, {"text", text}}); };
  const auto addFix = [&](const std::string& f) { fix += (fix.empty() ? "" : "／") + f; };
  const double width = passage.value("width", 600.0);
  // 注4): width 600 or less
  if (width <= 600 + 1e-9) add("幅", "ok", "幅 " + fmt(width) + " mm ≦ 600 mm（図3-35 注4）");
  else {
    add("幅", "ng", "幅 " + fmt(width) + " mm ＞ 600 mm（図3-35 注4）");
    addFix("幅を 600 mm 以下にします（超える時は構造計算で補強を決めます）");
  }
  // 注4)・5): posts' spacing 1.82 m or less (over it: a calculation)
  if (!spanMm && nearMm) add("柱の間隔", "undecided", "人通口の片側にしか柱がありません（もう片側は立上りの端まで柱が無い）。柱の間隔が測れないので判定しません");  // lane sheetfix1
  else if (!spanMm) add("柱の間隔", "undecided", "人通口の上の土台を支える柱の位置が読めません（柱を入れると判定します）");
  else if (*spanMm <= 1820 + 1e-6) add("柱の間隔", "ok", "柱の間隔 " + fmt(std::round(*spanMm)) + " mm ≦ 1,820 mm（図3-35 注4）");
  else
    add("柱の間隔", "undecided",
        "柱の間隔 " + fmt(std::round(*spanMm)) + " mm ＞ 1,820 mm：構造計算を行い適切な補強にします（図3-35 注5）。この手引きの例では判定しません");
  // 注4): from a post to the nearer end 300 or less
  if (!nearMm) add("柱からの距離", "undecided", "人通口に近い柱の位置が読めません");
  else if (*nearMm <= 300 + 1e-6) add("柱からの距離", "ok", "柱の面から近い方の端まで " + fmt(std::round(*nearMm)) + " mm ≦ 300 mm（図3-35 注4）");
  else {
    add("柱からの距離", "ng", "柱の面から近い方の端まで " + fmt(std::round(*nearMm)) + " mm ＞ 300 mm（図3-35 注4）");
    addFix("人通口を柱の側へ " + fmt(std::ceil(*nearMm - 300)) + " mm 以上寄せます（柱から近い方の端まで 300 mm 以内）");
  }
  // 注1)〜3): D13 横筋 (550 + width + 550), D10 斜め筋 (anchorage 400)
  const json rf = passage.value("reinforcement", json());
  if (!rf.is_object() || rf.empty()) {
    add("補強", "undecided", "補強筋が入力されていません（横筋 D13 を両側 550 mm、斜め筋 D10 を定着 400 mm、が図3-35 の例）。人通口の入力に reinforcement を入れます");
  } else {
    std::string problems;
    const auto bar = rf.contains("bar") && rf.at("bar").is_string() ? parseRebarBar(rf.at("bar").get<std::string>()) : std::nullopt;
    const auto dia = rf.contains("diagonal") && rf.at("diagonal").is_string() ? parseRebarBar(rf.at("diagonal").get<std::string>()) : std::nullopt;
    std::string missing;
    if (!bar) missing += "横筋の径・";
    else if (bar->dia < 13 - 1e-9) problems += "横筋が " + bar->text + "（D13 以上）・";
    if (!rf.contains("extend")) missing += "横筋の延ばし・";
    else if (rf.value("extend", 0.0) < 550 - 1e-9) problems += "横筋の延ばしが片側 " + fmt(rf.value("extend", 0.0)) + " mm（550 mm 以上）・";
    if (!dia) missing += "斜め筋の径・";
    else if (dia->dia < 10 - 1e-9) problems += "斜め筋が " + dia->text + "（D10 以上）・";
    if (!rf.contains("anchorage")) missing += "斜め筋の定着・";
    else if (rf.value("anchorage", 0.0) < 400 - 1e-9) problems += "斜め筋の定着が " + fmt(rf.value("anchorage", 0.0)) + " mm（400 mm 以上）・";
    if (!problems.empty()) {
      problems.erase(problems.size() - std::string("・").size());
      add("補強", "ng", problems + "（図3-35 注1)〜3)）");
      addFix("補強を 横筋 D13（両側 550 mm 以上＝全長 550＋幅＋550 以上）・斜め筋 D10（定着 400 mm 以上、または通し筋）にします");
    } else if (!missing.empty()) {
      missing.erase(missing.size() - std::string("・").size());
      add("補強", "undecided", "補強の入力に足りない所：" + missing);
    } else {
      add("補強", "ok", "横筋 " + rf.value("bar", std::string()) + "（両側 " + fmt(rf.value("extend", 0.0)) + " mm、全長 " +
                            fmt(2 * rf.value("extend", 0.0) + width) + " mm）・斜め筋 " + rf.value("diagonal", std::string()) + "（定着 " +
                            fmt(rf.value("anchorage", 0.0)) + " mm）（図3-35 注1)〜3)）");
    }
  }
  std::string status = "ok";
  for (const auto& i : items) {
    if (i.at("status") == "ng") status = "ng";
    else if (i.at("status") == "undecided" && status == "ok") status = "undecided";
  }
  return {{"status", status}, {"items", items}, {"fix", fix}, {"basis", kPassageBasis}};
}

void addFoundationRebarRows(const Document& document, const json& in, const std::string& part, std::vector<FoundationRow>& rows) {
  const bool mat = in.value("type", std::string("strip")) == "mat";
  const json r = in.value("rebar", json());
  if (!r.is_object() || r.empty()) {
    rows.push_back({part, "配筋", "モデルに配筋の入力がありません",
                    mat ? std::string("第3項五号・六号・七号（・八号）") : std::string("第4項一号（第3項五号・六号・八号）・三号"), "未入力"});
  } else {
    const std::string grade = r.value("grade", std::string());
    // 五号: deformed, 12 mm or more, one or more, at the top and in the base under the stem.
    for (const auto& [key, item, rule] : {std::tuple{"top", "立上りの主筋（上端）", kTop}, std::tuple{"bottom", "立上りの主筋（下部の底盤）", kBottom}}) {
      if (!r.contains(key)) {
        rows.push_back({part, item, "未入力", rule, "未入力"});
        continue;
      }
      const auto b = barOf(r.at(key));
      const bool ok = b && b->deformed && b->dia >= 12.0 - 1e-9 && r.at(key).value("count", 1) >= 1;
      rows.push_back({part, item, countText(r.at(key), grade) + (b && !b->deformed ? "（丸鋼）" : ""), rule, judged(ok)});
    }
    if (!r.contains("vertical")) rows.push_back({part, "立上りの補強筋（縦）", "未入力", kVertical, "未入力"});
    else {
      const auto b = barOf(r.at("vertical"));
      const bool ok = b && b->dia >= 9.0 - 1e-9 && r.at("vertical").value("pitch", 1e9) <= 300.0 + 1e-9;
      rows.push_back({part, "立上りの補強筋（縦）", pitchText(r.at("vertical"), grade), kVertical, judged(ok)});
    }
    if (r.contains("web"))
      rows.push_back({part, "腹筋", countText(r.at("web"), grade), "告示に決まり無し（設計の選び）", ""});
    if (mat) {
      if (!r.contains("slab")) rows.push_back({part, "耐圧盤（底盤）の補強筋", "未入力", kSlab, "未入力"});
      else {
        const json& s = r.at("slab");
        const auto b = barOf(s);
        const bool ok = b && b->dia >= 9.0 - 1e-9 && s.value("pitch", 1e9) <= 300.0 + 1e-9 && s.value("both_ways", false);
        rows.push_back({part, "耐圧盤（底盤）の補強筋",
                        pitchText(s, grade) + (s.value("both_ways", false) ? " 縦横" : " 一方向") +
                            (s.value("layers", 1) == 2 ? "・ダブル（上下 2 段）" : "・シングル"),
                        kSlab, judged(ok)});
      }
    } else {
      const double width = in.value("footing_width", 450.0);
      if (width <= 240.0 + 1e-9) {
        rows.push_back({part, "底盤の補強筋", "底盤の幅 " + mm(width) + "（24 cm 以下）", kFooting, "対象外"});
      } else {
        const bool has = r.contains("footing"), edge = r.contains("footing_edge");
        std::string value = has ? pitchText(r.at("footing"), grade) : std::string("未入力");
        value += "／両端 " + (edge ? r.at("footing_edge").value("bar", std::string()) : std::string("未入力"));
        std::string result = "未入力";
        if (has && edge) {
          const auto b = barOf(r.at("footing")), e = barOf(r.at("footing_edge"));
          result = judged(b && e && b->dia >= 9.0 - 1e-9 && e->dia >= 9.0 - 1e-9 && r.at("footing").value("pitch", 1e9) <= 300.0 + 1e-9);
        }
        rows.push_back({part, "底盤の補強筋", value, kFooting, result});
      }
    }
    // 八号: the vents of the stems (令22条), from the structural specification's underfloor ventilation.
    const std::string vent = structuralSpecsOf(document).underfloorVent;
    if (r.contains("vent")) {
      const auto b = barOf(r.at("vent"));
      rows.push_back({part, "換気口の周辺の補強筋", r.at("vent").value("bar", std::string()), kVent,
                      vent == "packing" || vent == "airtight" ? std::string("対象外") : judged(b && b->dia >= 9.0 - 1e-9)});
    } else if (vent == "packing" || vent == "airtight") {
      rows.push_back({part, "換気口の周辺の補強筋", (vent == "airtight" ? "気密パッキン" : "基礎パッキン") + std::string("（立上りに換気口なし）"),
                      kVent, "対象外"});
    } else {
      rows.push_back({part, "換気口の周辺の補強筋",
                      vent == "vents" ? std::string("換気口あり・補強筋が未入力") : std::string("床下換気の方法が未入力（構造の入力 › 床下換気）"),
                      kVent, "未入力"});
    }
    // For reference: 令73・74・79 (the bars' ends, the laps, the concrete's strength, the cover).
    const auto ref = [](bool ok) { return std::string(ok ? "参考（以上）" : "参考（下回る）"); };
    if (r.contains("concrete_fc"))
      rows.push_back({part, "コンクリートの強度", "設計基準強度 " + fmt(r.at("concrete_fc").get<double>()) + " N/mm²" +
                                                    (r.contains("slump") ? "、スランプ " + fmt(r.at("slump").get<double>()) + " cm" : ""),
                      "令第74条1項：四週圧縮強度 12 N/mm² 以上（参考）", ref(r.at("concrete_fc").get<double>() >= 12.0 - 1e-9)});
    else
      rows.push_back({part, "コンクリートの強度", "未入力", "令第74条1項：四週圧縮強度 12 N/mm² 以上（参考）", "未入力"});
    rows.push_back({part, "鉄筋の種類", grade.empty() ? std::string("未入力") : grade, "法第37条（指定建築材料）",
                    grade.empty() ? "未入力" : ""});
    {
      std::string value, result;
      if (r.contains("cover_stem") || r.contains("cover_base")) {
        value = "立上り " + (r.contains("cover_stem") ? mm(r.at("cover_stem").get<double>()) : std::string("未入力")) + "、底盤 " +
                (r.contains("cover_base") ? mm(r.at("cover_base").get<double>()) : std::string("未入力"));
        const bool ok = r.contains("cover_stem") && r.contains("cover_base") && r.at("cover_stem").get<double>() >= 40.0 - 1e-9 &&
                        r.at("cover_base").get<double>() >= 60.0 - 1e-9;
        result = r.contains("cover_stem") && r.contains("cover_base") ? ref(ok) : "未入力";
      } else {
        value = "未入力";
        result = "未入力";
      }
      rows.push_back({part, "かぶり厚さ", value, "令第79条1項：布基礎の立上り 4 cm、基礎（立上りを除く）6 cm 以上（参考）", result});
    }
    if (r.contains("lap")) {
      const double lap = r.at("lap").get<double>();
      rows.push_back({part, "継手の重ね長さ", "鉄筋の径の " + fmt(lap) + " 倍",
                      "令第73条2項：引張力の最も小さい部分 25 倍・その他 40 倍以上（参考）",
                      lap >= 40.0 - 1e-9 ? "参考（40 倍以上）" : lap >= 25.0 - 1e-9 ? "参考（25 倍以上：引張力の最も小さい部分だけ）" : "参考（下回る）"});
    }
    if (r.contains("anchorage"))
      rows.push_back({part, "定着の長さ", "鉄筋の径の " + fmt(r.at("anchorage").get<double>()) + " 倍",
                      "令第73条3項：はりの引張鉄筋の定着 40 倍以上（基礎では目安。参考）",
                      ref(r.at("anchorage").get<double>() >= 40.0 - 1e-9)});
    {
      // 令73条1項: the ends hooked; a deformed bar need not be (but at the 出すみ of columns and beams other than 基礎ばり).
      std::vector<std::string> round;
      for (const char* key : {"top", "bottom", "vertical", "web", "slab", "footing", "footing_edge"})
        if (r.contains(key))
          if (const auto b = barOf(r.at(key)); b && !b->deformed && !r.at(key).value("hook", false)) round.push_back(b->text);
      rows.push_back({part, "鉄筋の末端",
                      round.empty() ? std::string("異形鉄筋") : "丸鋼でフックが無い物：" + round.front(),
                      "令第73条1項：末端はかぎ状に。異形鉄筋は出すみ部分を除き省略可（参考）",
                      round.empty() ? "参考（以上）" : "参考（下回る）"});
    }
    rows.push_back({part, "配筋のまとめ", summaryOf(r, mat), "仕様表・" + foundationDetailTitle(document) + "に書く行", ""});
  }
  // 人通口: the notice has no rule (告示1347号 第一: 第3項八号 asks bars of 9 mm or more round a 換気口 only); the
  // reinforcement as given, and (lane ownerans1) the one the added passages carry (the given one's, else the default).
  const json passages = in.value("passages", json::array());
  if (!passages.empty()) {
    int reinforced = 0, added = 0, byDefault = 0;
    std::string widths, bars;
    std::set<std::string> seen;  // each width once (11 passages of 600 are 「幅 600」)
    for (const auto& p : passages) {
      if (const std::string w = fmt(p.value("width", 600.0)); seen.insert(w).second) widths += (widths.empty() ? "" : "・") + w;
      added += p.value("auto", false);
      if (p.contains("reinforcement") && p.at("reinforcement").is_object() && !p.at("reinforcement").empty()) {
        ++reinforced;
        byDefault += p.value("reinforcement_from", std::string()) == "default";
        if (bars.empty()) {
          const json& rf = p.at("reinforcement");
          bars = "横筋 " + rf.value("bar", std::string("—")) + "（両側 " + fmt(rf.value("extend", 0.0)) + "）・斜め筋 " +
                 rf.value("diagonal", std::string("—")) + "（定着 " + fmt(rf.value("anchorage", 0.0)) + "）";
        }
      }
    }
    std::string text = std::to_string(passages.size()) + " か所（幅 " + widths + " mm" +
                       (added ? "、うち床下の区画をつなぐため足した物 " + std::to_string(added) : std::string()) + "）、補強 " +
                       std::to_string(reinforced) + " か所";
    if (!bars.empty()) text += "：" + bars;
    if (byDefault) text += "（" + std::to_string(byDefault) + " か所は既定の補強）";
    // Lane sheetfix1 (A-6): this row is on sheets that go to the 確認申請: what is made, not the guide's verdict (found2 wrote it
    // here): that is in the 人通口の照合表 (保存用), check_drawing_set and stage 8.
    rows.push_back({part, "人通口", text, "告示に値なし。目安：審査マニュアル 図3-35 の例（手引き・法令外）", ""});
  }
}

draw::Table foundationRebarTable(const Document& document) {
  draw::Table t;
  t.title = "基礎の配筋表";
  t.headers = {"部位", "鉄筋", "告示1347号 第一", "照合"};
  const auto plans = plansOf(document);
  if (plans.empty()) return t;
  const Plan& p = plans.front();
  const json r = p.inputs.value("rebar", json());
  if (!r.is_object() || r.empty()) return t;
  std::vector<FoundationRow> rows;
  addFoundationRebarRows(document, p.inputs, p.name, rows);
  for (const FoundationRow& row : rows) {
    if (row.item == "配筋のまとめ") continue;
    t.rows.push_back({row.item, row.value, row.rule, row.result});
  }
  t.notes = {std::string("告示の本文：") + kNoticeSource + "。",
             std::string("令第73・74・79条の行は参考：") + kOrderSource + "。",
             "鉄筋の名前の数字（D13 → 13）を径として告示の値と比べています。公称直径（JIS G 3112）は別に確かめます。",
             "照合は告示の数値との比較だけです。基礎の構造計算・地盤の安全を確かめたものではありません。"};
  if (r.contains("source")) t.notes.push_back("配筋の出典：" + r.at("source").get<std::string>());
  return t;
}

bool drawFoundationRebar(draw::View& view, const json& in, double top, double base) {
  using draw::Item;
  using draw::Pen;
  const json r = in.value("rebar", json());
  if (!r.is_object() || r.empty()) return false;
  const bool mat = in.value("type", std::string("strip")) == "mat";
  const double sw = in.value("stem_width", 150.0);
  const double cs = r.value("cover_stem", 40.0), cb = r.value("cover_base", 60.0);
  const double inside = 900.0;
  const auto dia = [&](const char* key) {
    const auto b = r.contains(key) ? barOf(r.at(key)) : std::nullopt;
    return b ? b->dia : 10.0;
  };
  const auto dot = [&](double u, double v, double d) {
    Item c;
    c.kind = Item::Kind::Fill;
    c.pen = Pen::Visible;
    const double radius = std::max(d / 2, 8.0);
    for (int k = 0; k < 12; ++k) c.points.push_back(gp_Pnt2d(u + radius * std::cos(k * M_PI / 6), v + radius * std::sin(k * M_PI / 6)));
    view.items.push_back(std::move(c));
  };
  const auto poly = [&](std::vector<gp_Pnt2d> points) {
    Item l;
    l.kind = Item::Kind::Polyline;
    l.pen = Pen::Visible;
    l.points = std::move(points);
    view.items.push_back(std::move(l));
  };
  const auto label = [&](double u, double v, const std::string& text) {
    view.bracingMarks.push_back({gp_Pnt2d(u, v), text, 2.5});  // lane structdraw (C-6): 2.5 mm as the other words
  };
  const std::string grade;
  // The base under the stem: the slab's (mat, its edge footing when deeper) or the footing's bottom.
  const double slab = mat ? in.value("slab_thickness", 150.0) : in.value("footing_thickness", 150.0);
  const double edgeDepth = mat ? in.value("edge_depth", 150.0) : 0.0;
  const double under = base - slab - std::max(0.0, edgeDepth);
  const double vTop = top - cs - dia("top") / 2, vBottom = under + cb + dia("bottom") / 2;
  if (r.contains("top")) {
    dot(0, vTop, dia("top"));
    label(0, vTop, "上端主筋 " + countText(r.at("top"), grade));
  }
  if (r.contains("bottom")) {
    dot(0, vBottom, dia("bottom"));
    label(0, vBottom, "下端主筋 " + countText(r.at("bottom"), grade));
  }
  if (r.contains("web")) {
    dot(0, (top + base) / 2, dia("web"));
    label(0, (top + base) / 2, "腹筋 " + countText(r.at("web"), grade));
  }
  if (r.contains("vertical")) {
    // Beside the main bars, from the lower one up to the upper one, a hook round the upper one when it has one.
    const double d = dia("vertical"), o = std::max(dia("top"), dia("bottom")) / 2 + d / 2;
    const double v0 = r.contains("bottom") ? vBottom : under + cb, v1 = r.contains("top") ? vTop : top - cs;
    std::vector<gp_Pnt2d> pts{gp_Pnt2d(-o, v0), gp_Pnt2d(-o, v1)};
    if (r.at("vertical").value("hook", false)) {
      for (int k = 1; k <= 6; ++k) pts.push_back(gp_Pnt2d(-o * std::cos(k * M_PI / 6), v1 + o * std::sin(k * M_PI / 6)));
      pts.push_back(gp_Pnt2d(o, v1 - 4 * d));
    }
    poly(pts);
    // Lane drawpolish3: led out to the left over the footing (straight down it lay on the bar itself and the other words).
    // (lane drawpolish4: to the right, level with the bar, where nothing else is written, its line drawn with it: looked for
    // a place, the words went up beside the 土台 and their leader down through it)
    const double at = r.contains("web") ? (top + base) / 2 + 45.0 : std::max(top - 270.0, v0 + (v1 - v0) * 0.4);
    const double from = sw / 2 + 110.0;
    Item lead;
    lead.kind = Item::Kind::Line;
    lead.pen = Pen::Text;
    lead.points = {gp_Pnt2d(-o, at), gp_Pnt2d(from - 20.0, at)};
    view.items.push_back(std::move(lead));
    Item words;
    words.kind = Item::Kind::Text;
    words.pen = Pen::Text;
    words.points = {gp_Pnt2d(from, at)};
    words.text = "縦筋 " + pitchText(r.at("vertical"), grade);
    words.height = 2.5;
    words.hAlign = 0;
    words.vAlign = 1;
    if (const auto hook = words.text.find("（"); !mat && hook != std::string::npos) {  // (a footing's height is dimensioned nearer)
      Item second = words;
      second.points = {gp_Pnt2d(from - 25.0, at - 80.0)};
      second.text = words.text.substr(hook);
      words.text.erase(hook);
      view.items.push_back(std::move(second));
    }
    view.items.push_back(std::move(words));
  }
  if (mat && r.contains("slab")) {
    const json& s = r.at("slab");
    const double d = dia("slab"), pitch = s.value("pitch", 300.0);
    const int layers = s.value("layers", 1);
    for (int layer = 0; layer < layers; ++layer) {
      const double v = layer == 0 ? base - slab + cb + d / 2 : base - cs - d / 2;
      for (double u = sw / 2 + pitch / 2; u < inside - d; u += pitch) dot(u, v, d);  // the bars across the section
      if (s.value("both_ways", false))
        // Lane sheeteyes2 (例題K): in the slab, which ends at the stem's outer face: the edge footing's wider base is below it.
        poly({gp_Pnt2d(-sw / 2 + cs, v + d), gp_Pnt2d(inside, v + d)});  // along it
    }
    label(sw / 2 + pitch / 2, base - slab + cb + d / 2,
          "底盤筋 " + pitchText(s, grade) + (s.value("both_ways", false) ? " 縦横" : "") + (layers == 2 ? " ダブル" : " シングル"));
  }
  if (!mat && (r.contains("footing") || r.contains("footing_edge"))) {
    const double fw = in.value("footing_width", 450.0);
    const double d = dia("footing"), v = base - slab + cb + d / 2;
    if (r.contains("footing")) {
      poly({gp_Pnt2d(-fw / 2 + cb, v), gp_Pnt2d(fw / 2 - cb, v)});
      label(fw / 4, v, "底盤筋 " + pitchText(r.at("footing"), grade));
    }
    if (r.contains("footing_edge")) {
      const double e = dia("footing_edge");
      dot(-fw / 2 + cb + e / 2, v + d / 2 + e / 2, e);
      dot(fw / 2 - cb - e / 2, v + d / 2 + e / 2, e);
      label(fw / 2 - cb, v + d, "両端の筋 " + r.at("footing_edge").value("bar", std::string()));
    }
  }
  const auto coverDim = [&](gp_Pnt2d a, gp_Pnt2d b, gp_Vec2d offset) {
    char text[32];
    std::snprintf(text, sizeof text, "%.0f", a.Distance(b));
    view.dimensions.push_back({a, b, offset, text});
  };
  if (r.contains("cover_stem") && r.contains("top")) coverDim(gp_Pnt2d(-sw / 2, top), gp_Pnt2d(-sw / 2, top - cs), gp_Vec2d(-250, 0));
  view.calculationNotes.push_back(
      "配筋は基礎計画の入力（AI は generate_foundation の rebar）から描いています。鉄筋の位置はかぶり厚さの入力" +
      std::string(r.contains("cover_stem") && r.contains("cover_base") ? "" : "（無い所は描くための目安：立上り 40・底盤 60 mm）") +
      "によります。継手・定着の位置は描いていません。");
  return true;
}

std::optional<draw::View> foundationPassageDetailView(const Document& document) {
  using draw::Item;
  using draw::Pen;
  for (const Plan& plan : plansOf(document)) {
    for (const auto& p : plan.inputs.value("passages", json::array())) {
      const json rf = p.value("reinforcement", json());
      if (!rf.is_object() || rf.empty() || p.value("from", std::string()) == "step") continue;  // (a step's: its own sheet, lane stepcrawl1)
      const double w = p.value("width", 600.0), h = p.value("height", 330.0);
      const double sh = plan.inputs.value("stem_height", plan.mat ? 400.0 : 600.0);
      const bool fromTop = p.value("from", std::string(plan.mat ? "bottom" : "top")) == "top";
      const double extend = rf.value("extend", 550.0), anchorage = rf.value("anchorage", 400.0);
      draw::View view;
      view.spec.kind = draw::ViewKind::Elevation;
      view.spec.title = "構造詳細図（人通口まわりの補強）";
      const double half = w / 2 + extend + 300;
      const double o0 = fromTop ? sh - h : 0, o1 = fromTop ? sh : h;  // the opening's bottom and top on the stem
      const auto P = [](double u, double v) { return gp_Pnt2d(u, v); };
      // The stem as seen from the side, the opening cut through it, ended with break lines.
      Item stem;
      stem.kind = Item::Kind::Polyline;
      stem.pen = Pen::Cut;
      stem.closed = true;
      if (fromTop)
        stem.points = {P(-half, 0), P(half, 0), P(half, sh), P(w / 2, sh), P(w / 2, o0), P(-w / 2, o0), P(-w / 2, sh), P(-half, sh)};
      else
        stem.points = {P(-half, 0), P(-w / 2, 0), P(-w / 2, o1), P(w / 2, o1), P(w / 2, 0), P(half, 0), P(half, sh), P(-half, sh)};
      view.items.push_back(stem);
      const auto line = [&](Pen pen, gp_Pnt2d a, gp_Pnt2d b) {
        Item l;
        l.kind = Item::Kind::Line;
        l.pen = pen;
        l.points = {a, b};
        view.items.push_back(std::move(l));
      };
      const auto dim = [&](gp_Pnt2d a, gp_Pnt2d b, gp_Vec2d offset) {
        char text[32];
        std::snprintf(text, sizeof text, "%.0f", a.Distance(b));
        view.dimensions.push_back({a, b, offset, text});
      };
      // The horizontal bars over and under the opening (where there is concrete), w + 2 × extend long.
      const double cover = 60;
      if (rf.contains("bar")) {
        // Lane drawpolish3 (例題I): in the concrete left, also when it is less than the cover twice.
        const double v = fromTop ? o0 - std::min(cover, o0 / 2) : o1 + std::min(cover, (sh - o1) / 2);
        line(Pen::Visible, P(-w / 2 - extend, v), P(w / 2 + extend, v));
        dim(P(-w / 2 - extend, v), P(-w / 2, v), gp_Vec2d(0, fromTop ? -180 : 180));
        dim(P(w / 2, v), P(w / 2 + extend, v), gp_Vec2d(0, fromTop ? -180 : 180));
        view.bracingMarks.push_back({P(w / 2 + extend / 2, v), "横筋 " + rf.value("bar", std::string()) + "（" + fmt(extend) + "＋幅＋" + fmt(extend) + "）", 2.5});  // lane drawcheck: 2.5 mm (was 2.0)
      }
      if (rf.contains("diagonal")) {
        // At the opening's corners in the concrete, at 45°, `anchorage` each way from the corner.
        const double a = anchorage / std::sqrt(2.0);
        const double vc = fromTop ? o0 : o1;
        const double s = fromTop ? -1 : 1;  // into the concrete
        // Lane houses2 (例題J・K, all four readers): with less concrete left than the anchorage at 45° asks, the bars ran out of
        // the stem (120 mm over its top): bent level at the cover there, the rest of the anchorage along it, and told.
        const double left = fromTop ? o0 : sh - o1;  // the concrete over (under) the opening
        const double rise = std::min(a, std::max(0.0, left - 2 * cover)), rest = (a - rise) * std::sqrt(2.0);
        for (const double side : {-1.0, 1.0}) {
          const auto Q = [&](double in, double v) { return P(side * (w / 2 - in), vc + s * v); };
          line(Pen::Visible, Q(-a, cover - a), Q(rise, cover + rise));
          if (rest > 1.0) line(Pen::Visible, Q(rise, cover + rise), Q(rise + rest, cover + rise));
        }
        if (rest > 1.0)
          view.calculationNotes.push_back("要確認：開口の" + std::string(fromTop ? "下" : "上") + "に残るコンクリートは " + fmt(std::round(left)) +
                                          " mm で、斜め筋の定着 " + fmt(anchorage) + " mm は 45° のまま入りません。かぶりの所で水平に折って描いています（納まりは設計で決めます）。");
        view.bracingMarks.push_back({P(-w / 2 - a / 2, vc + s * (cover - a / 2)), "斜め筋 " + rf.value("diagonal", std::string()) + "（定着 " + fmt(anchorage) + "）", 2.5});  // lane drawcheck: 2.5 mm (was 2.0)
      }
      dim(P(-w / 2, fromTop ? sh : 0), P(w / 2, fromTop ? sh : 0), gp_Vec2d(0, fromTop ? 250 : -250));
      dim(P(w / 2, o0), P(w / 2, o1), gp_Vec2d(250, 0));
      dim(P(half, 0), P(half, sh), gp_Vec2d(250, 0));
      line(Pen::Text, P(-half - 40, sh / 2 - 60), P(-half + 40, sh / 2 + 60));  // break marks
      line(Pen::Text, P(half - 40, sh / 2 - 60), P(half + 40, sh / 2 + 60));
      view.bracingMarks.push_back({P(0, fromTop ? (o0 + 0.0) / 2 : (o1 + sh) / 2), "人通口 幅 " + fmt(w), 2.5});
      view.bracingMarks.back().area = true;  // lane drawpolish1: the opening
      view.calculationNotes.push_back("人通口の補強は設計の選びとして入れた値です。" + std::string(kPassageGuideWords) + "。");
      view.calculationNotes.push_back("立上りを横から見た図です（" + plan.name + "）。かぶりは描くための目安です。");
      return view;
    }
  }
  return std::nullopt;
}

std::vector<PermitCheck> foundationRebarChecks(const Document& document) {
  std::vector<PermitCheck> out;
  for (const Plan& plan : plansOf(document)) {
    std::vector<FoundationRow> rows;
    addFoundationRebarRows(document, plan.inputs, plan.name, rows);
    std::string notice, reference, passage;
    bool missing = false, outside = false, given = false, referenceMissing = false;
    for (const FoundationRow& r : rows) {
      const bool isReference = r.rule.rfind("令第", 0) == 0 || r.rule.rfind("法第", 0) == 0;
      const std::string line = "\n" + r.item + "：" + r.value + (r.result.empty() ? "" : "（" + r.result + "）");
      if (r.item == "人通口") passage = r.value + "\n" + r.rule;
      else if (r.item == "配筋のまとめ") continue;
      else if (isReference) {
        reference += line;
        referenceMissing |= r.result == "未入力";  // lane sectab: the paper says 「未入力」 there; the stage says it too
      }
      else {
        notice += line;
        missing |= r.result == "未入力";
        outside |= r.result == "規定外";
        given |= r.item != "配筋";
      }
    }
    const std::string how = "\nすること：基礎の画面（ツール › 基礎 › 配筋・人通口）で入れます（AI は generate_foundation の inputs.rebar）。";
    out.push_back({plan.name + " 配筋（告示1347号 第一）", outside ? "要確認" : missing ? "未入力" : "入力済み",
                   (given ? "告示の数値と比べました（構造計算ではありません）。" : std::string("配筋の入力がありません。")) + notice +
                       (outside || missing ? how : std::string()),
                   {}, outside || missing});
    // Lane sectab (例題H の 2 回目の比べ E): a value the paper writes 「未入力」 (かぶり厚さ, 令第79条) is 未入力 here too, with what
    // to do, not 参考 (it was in the 仕様表 and the foundation's section only).
    if (!reference.empty())
      out.push_back({plan.name + " 配筋（令73・74・79条、参考）", referenceMissing ? "未入力" : "参考",
                     std::string(kOrderSource) + "。" + reference + (referenceMissing ? how : std::string()), {}, referenceMissing});
    if (!passage.empty()) {
      // Lane found2: the 審査マニュアル 図3-35's conditions (guidance, not a law); ng / undecided are said with their fix.
      int ng = 0, undecided = 0;
      std::string lines;
      for (const auto& c : plan.inputs.value("passage_checks", json::array())) {
        const std::string st = c.value("status", std::string());
        ng += st == "ng";
        undecided += st == "undecided";
        if (st == "ok") continue;
        const json at = c.value("at", json::array({0, 0}));
        lines += "\n・人通口 (" + fmt(std::round(at.at(0).get<double>())) + ", " + fmt(std::round(at.at(1).get<double>())) + ") " + statusWord(st) + "：";
        for (const auto& i : c.value("items", json::array()))
          if (i.value("status", std::string()) != "ok") lines += i.value("text", std::string()) + "。";
        if (!c.value("fix", std::string()).empty()) lines += "直し方：" + c.value("fix", std::string());
      }
      out.push_back({plan.name + " 人通口", ng ? "要確認" : undecided ? "未判定" : "入力済み",
                     passage + "\n" + std::string(kPassageBasis) + lines +
                         "\n人通口の上の土台は、人通口をまたぐ物として「土台・柱の支え」で支えに数えます（土台の断面・継手の位置は図書で確かめます）。",
                     {}, ng > 0 || undecided > 0});
    }
  }
  return out;
}

std::vector<draw::Item> foundationPassageMarks(const Document& document, const draw::ViewSpec& spec, const gp_Trsf& toLocal,
                                               std::vector<std::string>* notes) {
  std::vector<draw::Item> out;
  // Lane structdraw (A-9): the reinforcements of all the passages drawn (said once when they are alike).
  std::set<std::string> reinforcements;
  int steps = 0;  // lane stepcrawl1
  std::vector<std::pair<std::size_t, std::string>> words;  // the text items and their reinforcement's words
  if (spec.kind != draw::ViewKind::Plan || spec.framingPreset != "foundation") return out;
  std::vector<SiteFit> wrong;
  if (spec.forWork)
    for (SiteFit& f : siteFits(document))
      if (f.kind == "column_in_passage" || f.kind == "bolt_in_passage" || f.kind == "bolt_beside_passage") wrong.push_back(std::move(f));
  const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0;
  for (const Object& root : document.objects()) {
    const auto stored = root.attributes.find("foundation_plan");
    if (stored == root.attributes.end() || !document.isVisible(root.id)) continue;
    if (!spec.within.empty() && root.id != spec.within && !document.isAncestor(spec.within, root.id)) continue;
    const json manifest = json::parse(stored->second, nullptr, false);
    if (!manifest.is_object() || !manifest.contains("inputs")) continue;
    const json& in = manifest.at("inputs");
    const double sw = in.value("stem_width", 150.0), z = manifest.value("top_z", 0.0);
    for (const auto& p : foundationPassageRows(manifest)) {  // lane bugfix1: the added ones too
      if (!p.contains("at") || !p.at("at").is_array() || p.at("at").size() != 2 || !p.contains("along")) continue;
      const double x = p.at("at")[0].get<double>(), y = p.at("at")[1].get<double>(), w = p.value("width", 600.0);
      const json& d = p.at("along");
      const gp_Vec along(d[0].get<double>(), d[1].get<double>(), 0), across(-d[1].get<double>(), d[0].get<double>(), 0);
      const auto uv = [&](const gp_Pnt& q) {
        const gp_Pnt l = q.Transformed(toLocal);
        return gp_Pnt2d(l.X(), l.Y());
      };
      for (double s : {-1.0, 1.0}) {
        const gp_Pnt c(x + along.X() * s * w / 2, y + along.Y() * s * w / 2, z);
        draw::Item l;
        l.kind = draw::Item::Kind::Line;
        l.pen = draw::Pen::Visible;
        l.points = {uv(c.Translated(across * (sw / 2 + 0.6 * sp))), uv(c.Translated(-across * (sw / 2 + 0.6 * sp)))};
        out.push_back(std::move(l));
      }
      draw::Item t;
      t.kind = draw::Item::Kind::Text;
      t.pen = draw::Pen::Text;
      // Lane hdraw (例題H の最後の比べ #14): 2.5 mm as the other words, and written away from the stem, its near end by the
      // stem's face (centred 2.5 mm off, a wall up the sheet ran through 「W600」).
      t.height = 2.5;
      const gp_Pnt2d at = uv(gp_Pnt(x, y, z).Translated(across * (sw / 2 + 1.2 * sp)));
      const gp_Pnt2d further = uv(gp_Pnt(x, y, z).Translated(across * (sw / 2 + 2.2 * sp)));
      const double ax = further.X() - at.X(), ay = further.Y() - at.Y();
      if (std::abs(ax) >= std::abs(ay)) {
        t.hAlign = ax > 0 ? 0 : 2;
        t.vAlign = 1;
      } else {
        t.hAlign = 1;
        t.vAlign = ay > 0 ? 0 : 2;
      }
      t.text = "人通口 W" + fmt(w);
      if (p.value("from", std::string()) == "step") {  // lane stepcrawl1
        t.text = "段差の人通口 W" + fmt(w) + "×H" + fmt(p.value("height", 0.0));
        steps += 1;
      }
      if (std::any_of(wrong.begin(), wrong.end(), [&](const SiteFit& f) { return std::hypot(f.at.X() - x, f.at.Y() - y) < 1.0; }))
        t.text += "（要確認）";  // lane sitefix1 (review8 A-2): the note says what stands in it
      // Lane ownerans1: its reinforcement read on the plan (the added ones carry one too), the bars in the 構造詳細図.
      std::string rfWords;
      if (const json rf = p.value("reinforcement", json()); rf.is_object() && !rf.empty())
        rfWords = rf.contains("bar") ? "補強 " + rf.at("bar").get<std::string>() : std::string("補強");
      if (p.value("from", std::string()) == "step") {  // its bars are on its own sheet
        t.points = {uv(gp_Pnt(x, y, z))};
        words.emplace_back(out.size(), std::string());
        out.push_back(std::move(t));
        continue;
      }
      reinforcements.insert(rfWords);
      // Lane structdraw (A-9): the words' point on the opening (the stem's gap): placed clear on the sheet, their leader
      // ends there, not in the bay beside the stem.
      (void)at;
      t.points = {uv(gp_Pnt(x, y, z))};
      words.emplace_back(out.size(), rfWords);
      out.push_back(std::move(t));
    }
  }
  // One reinforcement for all (or none): said once; else each passage says its own.
  const bool alike = reinforcements.size() <= 1 && notes;
  for (const auto& [k, rf] : words)
    if (!alike && !rf.empty()) out[k].text += "（" + rf + "）";
  if (alike && !reinforcements.empty() && !reinforcements.begin()->empty())
    notes->push_back("人通口の補強：" + *reinforcements.begin() + "（各人通口。配筋は構造詳細図「人通口まわりの補強」）。");
  // Lane sheetfix1 (A-6): the guide's example the passages are made after, in the words of every sheet; the verdicts are in the
  // 人通口の照合表 (保存用).
  if (notes && words.size() > static_cast<std::size_t>(steps)) notes->push_back("人通口：" + std::string(kPassageGuideWords) + "。");
  return out;
}

namespace {
json passageRecord(const json& manifest, const json& passage) {
  for (const auto& c : manifest.value("passage_checks", json::array()))
    if (c.contains("at") && std::abs(c["at"][0].get<double>() - passage["at"][0].get<double>()) < 1 && std::abs(c["at"][1].get<double>() - passage["at"][1].get<double>()) < 1) return c;
  return json();
}
// Every 人通口 of the plans in the model, with its plan's name and record.
template <class Fn> void eachPassage(const Document& document, const Fn& fn) {
  for (const Object& root : document.objects()) {
    const auto stored = root.attributes.find("foundation_plan");
    if (stored == root.attributes.end()) continue;
    const json manifest = json::parse(stored->second, nullptr, false);
    if (!manifest.is_object() || !manifest.contains("inputs")) continue;
    const json rows = foundationPassageRows(manifest);
    for (const auto& p : rows)
      if (p.is_object() && p.contains("at") && p.at("at").is_array() && p.at("at").size() == 2 && p.contains("along"))
        fn(root.name.empty() ? std::string("基礎") : root.name, manifest, p);
  }
}
}  // namespace

std::vector<PassageBolts> passageBoltClashes(const Document& document) {
  struct Bolt {
    ObjectId id;
    double x, y, z;
  };
  std::vector<Bolt> bolts;
  for (const Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "anchor_bolt") continue;
    const Bnd_Box b = document.worldBounds(o);
    if (b.IsVoid()) continue;
    bolts.push_back({o.id, (b.CornerMin().X() + b.CornerMax().X()) / 2, (b.CornerMin().Y() + b.CornerMax().Y()) / 2, (b.CornerMin().Z() + b.CornerMax().Z()) / 2});
  }
  std::vector<PassageBolts> out;
  eachPassage(document, [&](const std::string& plan, const json& manifest, const json& p) {
    const double x = p["at"][0], y = p["at"][1], ax = p["along"][0], ay = p["along"][1], w = p.value("width", 600.0);
    const double stem = manifest.at("inputs").value("stem_width", 150.0), top = manifest.value("top_z", 0.0);
    PassageBolts row{plan, x, y, w, p.value("auto", false), {}, p.value("bolts_unavoidable", false)};
    if (const json j = p.value("sill_joint", json()); j.is_object() && j.contains("passage") && j.at("passage").is_array() && j.at("passage").size() == 2)
      row.jointInTheWay = true, row.freeX = j.at("passage")[0].get<double>(), row.freeY = j.at("passage")[1].get<double>();
    double low = 1e300, high = -1e300;
    for (const Bolt& b : bolts) {
      const double s = (b.x - x) * ax + (b.y - y) * ay, t = -(b.x - x) * ay + (b.y - y) * ax;
      if (std::abs(t) > stem / 2 || std::abs(s) >= w / 2 - 1e-6 || std::abs(b.z - top) > 1000) continue;
      row.bolts.push_back(b.id);
      low = std::min(low, s), high = std::max(high, s);
    }
    if (row.bolts.empty()) return;
    const double forward = high + w / 2 + 50, back = w / 2 + 50 - low;  // 50: the concrete between
    row.moveMm = std::ceil(std::min(forward, back));
    out.push_back(row);
  });
  return out;
}

PassageGuideReport passageGuideReport(const Document& document) {
  PassageGuideReport r;
  std::string lines;
  eachPassage(document, [&](const std::string&, const json& manifest, const json& p) {
    const json c = passageRecord(manifest, p);
    ++r.total;
    const std::string st = c.is_object() ? c.value("status", std::string()) : std::string("undecided");
    if (st == "ok") return;
    ++(st == "ng" ? r.ng : r.undecided);
    json row = c.is_object() ? c : json{{"at", p.at("at")}, {"width", p.value("width", 600.0)}, {"status", "undecided"}};
    row["auto"] = p.value("auto", false);
    r.passages.push_back(row);
    if (st != "ng") return;
    lines += "（" + fmt(std::round(p["at"][0].get<double>())) + ", " + fmt(std::round(p["at"][1].get<double>())) + "）" + (p.value("auto", false) ? "足した物。" : "") + c.value("fix", std::string());
    if (!c.value("why_here", std::string()).empty()) lines += "。" + c.value("why_here", std::string());
  });
  if (r.ng + r.undecided > 0)
    r.text = "人通口 " + std::to_string(r.total) + " か所のうち、審査マニュアル 図3-35 の例に合わない " + std::to_string(r.ng) + "・未判定 " + std::to_string(r.undecided) +
             "（手引きで、法令の規定ではありません。所ごとの理由は保存用の「人通口の照合表」）。" + (lines.empty() ? "" : "合わない所：" + lines);
  return r;
}

draw::Table foundationPassageTable(const Document& document) {
  draw::Table t;
  t.title = "人通口の照合表";
  t.headers = {"基礎", "位置 (mm)", "入れ方", "幅", "柱の間隔", "柱から", "補強", "中のボルト", "照合", "理由・直し方"};
  const auto clashes = passageBoltClashes(document);
  std::vector<std::string> reasons;  // each once in the notes, by its number in the cells
  eachPassage(document, [&](const std::string& plan, const json& manifest, const json& p) {
    const json c = passageRecord(manifest, p);
    const double x = p["at"][0], y = p["at"][1];
    const auto part = [&](const char* name) {
      for (const auto& i : c.is_object() ? c.value("items", json::array()) : json::array())
        if (i.value("item", std::string()) == name) return i;
      return json::object();
    };
    std::string why;
    const auto say = [&](const std::string& s) {
      if (s.empty()) return;
      auto it = std::find(reasons.begin(), reasons.end(), s);
      if (it == reasons.end()) it = reasons.insert(reasons.end(), s);
      why += (why.empty() ? "※" : "・※") + std::to_string(it - reasons.begin() + 1);
    };
    if (!c.is_object()) say("照合の記録がありません（基礎を作り直すと照合します）");
    else {
      for (const char* name : {"幅", "柱の間隔", "柱からの距離", "補強", "段差の壁"})
        if (const json i = part(name); i.value("status", std::string("ok")) != "ok") say(i.value("text", std::string()));
      say(c.value("why_here", std::string()));
      if (!c.value("fix", std::string()).empty()) say("直し方：" + c.value("fix", std::string()));
    }
    std::size_t inside = 0;
    for (const auto& b : clashes)
      if (std::abs(b.x - x) < 1 && std::abs(b.y - y) < 1) {
        inside = b.bolts.size();
        say("アンカーボルトが開口の中に " + std::to_string(inside) + " 本あります" + (b.unavoidable ? std::string() : "（" + fmt(b.moveMm) + " mm ずらすと外れます）"));
      }
    const std::string st = c.is_object() ? c.value("status", std::string()) : std::string();
    t.rows.push_back({plan, fmt(std::round(x)) + ", " + fmt(std::round(y)), p.value("auto", false) ? "足した物" : "入力", fmt(p.value("width", 600.0)),
                      c.is_object() && c.contains("span_mm") ? fmt(c.at("span_mm").get<double>()) : "―", c.is_object() && c.contains("near_mm") ? fmt(c.at("near_mm").get<double>()) : "―",
                      part("補強").value("status", std::string()) == "ok" ? "合う" : part("補強").value("status", std::string()) == "ng" ? "合わない" : "未判定",
                      std::to_string(inside) + " 本", st == "ok" ? (inside > 0 ? "要確認" : "合う") : st == "ng" ? "合わない" : "未判定", why});
  });
  if (t.rows.empty()) return t;
  for (std::size_t i = 0; i < reasons.size(); ++i) t.notes.push_back("※" + std::to_string(i + 1) + " " + reasons[i]);
  for (const std::string& s : {std::string(kPassageBasis) + "。", std::string("柱の間隔は柱の中心の間、柱からは柱の面から近い方の開口の端まで。照合は基礎を作った時の柱の位置、ボルトは今のモデルの位置です。")}) t.notes.push_back(s);
  return t;
}

}  // namespace sbr::doc
