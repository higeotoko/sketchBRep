// Lane joint1 (docs/lanes/structurecalc.md): see JointCheck.h.
#include "sbr/doc/JointCheck.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <nlohmann/json.hpp>
#include <set>

#include "sbr/ConstructionWall.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"
#include "PublicSources.h"
#include "sbr/doc/PostCheck.h"

namespace sbr::doc {
namespace {
using json = nlohmann::json;
constexpr const char* kKey = "joint_check";
constexpr const char* kHow = "ツール › 木造 › 接合部の引抜き力（柱頭・柱脚と筋かい）...（AI は set_column_joint_check）";
// 告示1100号 第三 第1項第一号: Lw (cm/㎡) = Ai·C0·Σwi / (0.0196·Afi): 1 cm of a wall of 壁倍率 1 is taken as 0.0196 kN.
constexpr double kUnitShear = 1.96;
constexpr const char* kUnitBasis =
    "壁倍率 1 あたり 1.96 kN/m（昭56建告1100号 第三第1項第一号 Lw＝Ai·C0·Σwi/(0.0196·Afi) の 0.0196 kN/cm から）";
// the ± of a 筋かい between pressed and pulled (審査マニュアル 表3-14 柱の片側のみ), and its 壁倍率 (告示1100号 別表第一), by
// columnJointParts' brace class
constexpr double kSwing[4] = {0.0, 0.5, 0.5, 2.0};
constexpr double kBraceRatio[4] = {1.0, 1.5, 2.0, 3.0};
constexpr const char* kClassKey[4] = {"15x90", "30x90", "45x90", "90x90"};
constexpr const char* kClassName[4] = {"15×90以上（鉄筋φ9を含む）", "30×90以上", "45×90以上", "90×90以上"};
constexpr const char* kClassItem[4] = {"第一号ロ（鉄筋はイ）", "第一号ハ", "第一号ニ", "第一号ホ"};

std::string f2(double v) {
  char b[48];
  std::snprintf(b, sizeof b, "%.2f", std::abs(v) < 5e-10 ? 0.0 : v);
  return b;
}
bool isMark(const std::string& mark) {
  for (const auto& j : construction::jointMethods())
    if (j.mark == mark) return true;
  return false;
}
const char* dirName(int d) { return d == 0 ? "X" : "Y"; }
void once(json& list, const std::string& text) {
  if (std::find(list.begin(), list.end(), json(text)) == list.end()) list.push_back(text);
}
json inputOf(const Document& d) {
  const json all = json::parse(d.settings().projectOutline, nullptr, false);
  return all.is_object() && all.contains(kKey) && all.at(kKey).is_object() ? all.at(kKey) : json::object();
}
}  // namespace

// ---- the arithmetic
PullPaths pullPaths(const std::vector<PullColumn>& c) { return pullPaths(c, PullStands(c.size())); }
PullPaths pullPaths(const std::vector<PullColumn>& c, const PullStands& stands) {
  PullPaths out;
  int top = 0;
  for (const auto& one : c) top = std::max(top, one.storey);
  for (int d = 0; d < 2; ++d) {
    auto& above = out.above[d];
    above.resize(c.size());
    for (int storey = top; storey > 1; --storey)
      for (std::size_t u = 0; u < c.size(); ++u) {
        if (c[u].storey != storey) continue;
        // everything this column brings down: its own walls and what stands on it
        std::vector<PullShare> load = above[u];
        if (c[u].dir[d]) load.push_back({u, 1.0});
        if (load.empty()) continue;
        const auto pass = [&](std::size_t to, double beta) {
          for (const PullShare& s : load) {
            const auto same = std::find_if(above[to].begin(), above[to].end(), [&](const PullShare& o) { return o.column == s.column; });
            if (same != above[to].end()) same->beta += s.beta * beta;
            else above[to].push_back({s.column, s.beta * beta});
          }
        };
        std::optional<std::size_t> under, one;
        // along the wall first (the beam under it), then across
        bool shared = false;
        for (std::size_t k = 0; k < c.size() && !under; ++k)
          if (c[k].storey == storey - 1 && std::hypot(c[k].x - c[u].x, c[k].y - c[u].y) < 1.0) under = k;
        if (under) {
          pass(*under, 1.0);
          continue;
        }
        if (!stands[u].empty()) {
          for (const auto& [to, share] : stands[u]) pass(to, share);
          continue;
        }
        for (const int along : {d, 1 - d}) {
          std::optional<std::size_t> low, high;
          double a = 0, b = 0;
          for (std::size_t k = 0; k < c.size(); ++k) {
            if (c[k].storey != storey - 1) continue;
            const double off = along == 0 ? c[k].y - c[u].y : c[k].x - c[u].x, t = along == 0 ? c[k].x - c[u].x : c[k].y - c[u].y;
            if (std::abs(off) >= 1.0) continue;
            if (t < 0 && (!low || -t < a)) low = k, a = -t;
            if (t > 0 && (!high || t < b)) high = k, b = t;
          }
          if (low && high) {
            pass(*low, b / (a + b));
            pass(*high, a / (a + b));
            shared = true;
            break;
          }
          if (!one) one = low ? low : high;
        }
        if (!shared) out.lost.push_back({u, d, one});
      }
  }
  return out;
}

namespace {
double difference(const PullDirection& p, bool positive) { return positive ? p.right.plus - p.left.plus : p.left.minus - p.right.minus; }
}  // namespace

std::vector<PullCase> pullCases(const std::vector<PullColumn>& columns, const PullPaths& paths, std::size_t index, const PullFactors& f,
                                const std::map<int, double> (&alpha)[2]) {
  std::vector<PullCase> out;
  const PullColumn& me = columns.at(index);
  for (int d = 0; d < 2; ++d) {
    const auto& above = paths.above[d].at(index);
    if (!me.dir[d] && above.empty()) continue;
    for (const bool positive : {true, false}) {
      PullCase c;
      c.direction = d;
      c.positive = positive;
      c.bFoot = me.corner ? f.bCorner : f.b;
      c.bHead = me.corner ? f.bCornerHead : f.b;
      if (me.dir[d]) {
        c.dq = difference(*me.dir[d], positive);
        c.heightM = me.dir[d]->heightM;
      }
      std::map<int, double> byStorey;
      for (const PullShare& s : above) {
        const PullColumn& u = columns.at(s.column);
        PullUpper one;
        one.column = s.column;
        one.beta = s.beta;
        one.dq = difference(*u.dir[d], positive);
        one.heightM = u.dir[d]->heightM;
        one.b = u.corner ? f.bCorner : f.b;
        if (const auto a = alpha[d].find(u.storey); a != alpha[d].end()) one.alpha = a->second;
        one.kn = one.dq * one.heightM * one.b * one.beta * one.alpha.value_or(1.0);
        byStorey[u.storey] += one.kn;
        c.upper.push_back(one);
      }
      for (const auto& [storey, kn] : byStorey) {
        const bool known = alpha[d].count(storey) > 0;
        c.upperKn += known ? kn : std::max(0.0, kn);
        c.upperLeastKn += known ? kn : std::min(0.0, kn);
      }
      c.headKn = c.dq * c.heightM * c.bHead + c.upperKn;
      c.footKn = c.dq * c.heightM * c.bFoot + c.upperKn;
      out.push_back(std::move(c));
    }
  }
  return out;
}

std::vector<PullCase> stormCases(const std::vector<PullColumn>& columns, const PullPaths& paths, std::size_t index, const PullFactors& f,
                                 const std::map<int, double> (&ratio)[2], const std::array<double, 4>& liftKn, std::set<int>* lacks) {
  // The upper storeys with their own share in α's place, this storey's with its own.
  const auto walls = pullCases(columns, paths, index, f, ratio);
  std::vector<PullCase> out;
  for (int way = 0; way < 4; ++way) {
    PullCase c;
    c.direction = way / 2, c.positive = way % 2 == 0;
    for (const auto& w : walls)
      if (w.direction == c.direction && w.positive == c.positive) c = w;
    bool known = true;
    const auto needs = [&](int storey) {
      known = false;
      if (lacks) lacks->insert(storey);
    };
    const int storey = columns.at(index).storey;
    const auto mine = ratio[c.direction].find(storey);
    if (mine != ratio[c.direction].end()) c.share = mine->second;
    else if (std::abs(c.dq) > 1e-9) needs(storey);
    for (const auto& u : c.upper)
      if (!u.alpha && std::abs(u.dq) > 1e-9) needs(columns.at(u.column).storey);
    if (!known) continue;
    c.storm = true, c.liftKn = liftKn[static_cast<std::size_t>(way)];
    c.headKn = c.dq * c.heightM * c.bHead * c.share + c.upperKn + c.liftKn;
    c.footKn = c.dq * c.heightM * c.bFoot * c.share + c.upperKn + c.liftKn;
    out.push_back(std::move(c));
  }
  return out;
}

double braceFrictionFactor(double heightMm, double widthMm, double mu) { return widthMm > 0 ? std::max(0.0, 1.0 - mu * heightMm / widthMm) : 1.0; }
double jointInteraction(double q, double cMu, double qa, double t, double ta, double n) {
  return std::pow(q * cMu / qa, n) + std::pow(t / ta, n);
}

// ---- the inputs
Result<std::string> jointCheckText(const Document& document, const std::string& edit) {
  using R = Result<std::string>;
  const json change = json::parse(edit, nullptr, false);
  if (!change.is_object()) return R::failure("接合部の検定の入力が読めません");
  json all = inputOf(document);
  static const std::set<std::string> singles{"unit_shear", "corner_head_b", "friction"}, maps{"storey_ratio", "axial", "capacity", "brace_joint"};
  for (const auto& [key, value] : change.items()) {
    if (!singles.count(key) && !maps.count(key)) return R::failure("知らない入力です：" + key);
    if (value.is_null()) {
      all.erase(key);
      continue;
    }
    if (!value.is_object()) return R::failure(key + " は { } で入れます");
    if (singles.count(key)) {
      all[key] = value;
      continue;
    }
    json& mine = all[key];
    if (!mine.is_object()) mine = json::object();
    for (const auto& [k, v] : value.items())
      if (v.is_null()) mine.erase(k);
      else mine[k] = v;
    if (mine.empty()) all.erase(key);
  }
  std::string error;
  const auto fail = [&](const std::string& why) {
    if (error.empty()) error = why;
  };
  // the row's keys, its numbers (between least and most) and its source
  const auto check = [&](const std::string& name, const json& row, const std::map<std::string, std::pair<double, double>>& numbers,
                         const std::set<std::string>& needed, const std::set<std::string>& words, bool source) {
    if (!row.is_object()) return fail(name + "：{ } で入れます");
    for (const auto& [k, v] : row.items()) {
      if (k == "source" || words.count(k)) {
        if (!v.is_string() || v.get<std::string>().size() > 300) fail(name + "：" + k + " は 1 行の文字で入れます");
        continue;
      }
      const auto range = numbers.find(k);
      if (range == numbers.end()) return fail(name + "：知らない項目です（" + k + "）");
      if (!v.is_number() || !std::isfinite(v.get<double>()) || v.get<double>() < range->second.first || v.get<double>() > range->second.second)
        return fail(name + "：" + k + " の値が範囲の外です");
    }
    for (const auto& k : needed)
      if (!row.contains(k)) return fail(name + "：" + k + " がありません");
    const std::string from = row.contains("source") && row.at("source").is_string() ? row.at("source").get<std::string>() : std::string();
    if (source && from.find_first_not_of(" \t\r\n") == std::string::npos)
      fail(name + "：出典（カタログ・証明書・どの計算か）がありません");
  };
  if (all.contains("unit_shear")) check("壁倍率 1 あたりのせん断耐力", all.at("unit_shear"), {{"kn_m", {1, 10}}}, {"kn_m"}, {}, true);
  if (all.contains("corner_head_b")) check("出隅の柱頭の B", all.at("corner_head_b"), {{"value", {0.01, 1}}}, {"value"}, {}, true);
  if (all.contains("friction")) check("摩擦係数 μ", all.at("friction"), {{"mu", {0, 1}}}, {"mu"}, {}, true);
  const json ratioRows = all.value("storey_ratio", json::object());  // (named: items() of a temporary dangles)
  for (const auto& [k, v] : ratioRows.items()) {
    check("階 " + k + " の検定比", v, {{"X", {1e-6, 10}}, {"Y", {1e-6, 10}}}, {}, {}, true);
    if (v.is_object() && !v.contains("X") && !v.contains("Y")) fail("階 " + k + " の検定比：X か Y がありません");
  }
  const json axialRows = all.value("axial", json::object());  // (named: items() of a temporary dangles)
  for (const auto& [k, v] : axialRows.items()) {
    const std::string bare = k.substr(0, k.rfind('@'));
    if (k.rfind("member:", 0) != 0 && bare != "role:column" && bare != "role:through_column")
      fail("柱の軸力のキーは member:<柱> か role:column・role:through_column（後ろに @階）です：" + k);
    check("柱の軸力 " + k, v, {{"n_kn", {0, 500}}, {"lift_kn", {0, 500}}}, {"n_kn"}, {}, true);
  }
  const json capacityRows = all.value("capacity", json::object());  // (named: items() of a temporary dangles)
  for (const auto& [k, v] : capacityRows.items()) {
    if (!isMark(k)) fail("告示1460号 表三の記号（(い)〜(ぬ)）でありません：" + k);
    check("金物 " + k, v, {{"ta_kn", {0, 1000}}, {"ta_long_kn", {0, 1000}}, {"qa_kn", {1e-6, 1000}}, {"n", {1, 2}}}, {"ta_kn"}, {}, true);
    if (error.empty() && v.contains("ta_long_kn") && v.at("ta_long_kn").get<double>() > v.at("ta_kn").get<double>() + 1e-9)
      fail("金物 " + k + "：長期の許容引張耐力（ta_long_kn）が短期（ta_kn）より大きくなっています");
    if (error.empty() && v.contains("n") && v.at("n") != 1 && v.at("n") != 2) fail("金物 " + k + "：n は 1 か 2 です");
  }
  const json braceRows = all.value("brace_joint", json::object());  // (named: items() of a temporary dangles)
  for (const auto& [k, v] : braceRows.items()) {
    if (std::none_of(std::begin(kClassKey), std::end(kClassKey), [&](const char* c) { return k == c; }))
      fail("筋かいの区分は 15x90・30x90・45x90・90x90 です：" + k);
    check("筋かいの端の金物 " + k, v, {{"tension_kn", {1e-6, 1000}}}, {}, {"fastened"}, true);
    if (error.empty() && v.contains("fastened") && v.at("fastened") != "beam" && v.at("fastened") != "column")
      fail("筋かいの端の金物 " + k + "：fastened は beam（柱と横架材に留める）か column（柱だけに留める）です");
  }
  if (!error.empty()) return R::failure(error);
  return R(all.dump());
}

Status setJointCheck(Modeler& modeler, const std::string& text) {
  const json next = json::parse(text, nullptr, false);
  if (!next.is_object()) return Status::failure("接合部の検定の入力が読めません");
  if (next == inputOf(modeler.document())) return Status::success();
  return modeler.setProjectOutlineData(kKey, next.dump(), "", "", "Joint check");
}

// ---- on the model
std::string columnJointChecks(const Document& document, const JointCheckSources& sources) {
  const json in = inputOf(document);
  json out{{"notice", "参考値です。構造計算書でも、適合の判定でもありません。"},
           {"input", in},
           {"missing", json::array()},
           {"storeys", json::array()},
           {"columns", json::array()},
           {"columns_without_wall", json::array()},
           {"braces", json::array()}};
  const auto unitRow = in.value("unit_shear", json::object());
  const double unit = unitRow.value("kn_m", kUnitShear);
  out["unit_shear"] = {{"kn_m", unit}, {"basis", unitRow.contains("kn_m") ? "人の入力：" + unitRow.value("source", std::string()) : std::string(kUnitBasis)}};
  PullFactors factors;
  if (in.contains("corner_head_b")) factors.bCornerHead = in.at("corner_head_b").at("value").get<double>();
  out["assumptions"] = json::array(
      {"T ＝ ΔQa×H×B ＋ Σ（上の階の ΔQa×H×B×β×α） − Nw。力の向き（＋・−）ごとに計算し、大きい方で比べる。負の値は柱が押される側。",
       "ΔQa は柱の両側の壁の単位長さあたりの短期許容せん断耐力の差（建物に生じる力ではなく、壁が耐力に達する時の力。壁に余裕があっても小さくならない）。準耐力壁等も壁倍率のまま入れる。",
       "筋かいは、押される時に強く引かれる時に弱い：倍率に審査マニュアル 表3-14 の補正値（15×90 0、30×90・45×90 0.5、90×90 2.0）を足し引き。たすき掛けは表の倍率のまま。",
       "B（床・梁の押さえの効果）は出隅 0.8・その他 0.5（審査マニュアル p.101 の B1・B2）。" +
           (in.contains("corner_head_b") ? "出隅の柱頭は人の入力 " + f2(factors.bCornerHead) + "（" + in.at("corner_head_b").value("source", std::string()) + "）。"
                                         : std::string("出隅の柱頭も 0.8 のまま（大きめ）。")),
       "H は壁量の計算の壁の横架材の上端間の高さ（N値計算のように 2.7 m に読み替えない）。",
       "真下に柱が無い上の階の柱の引抜きは、同じ通りの両側の柱へ、距離の逆の割合 β で分ける（まず壁の向き、無ければ直交の向き）。",
       "α＝上の階の検定比÷この階の検定比（1 まで）。検定比が無い時は 1 とし、上の階が押さえる側の時は 0 とする（どちらも引抜きが大きくなる側）。",
       "α は地震と風を別々に出し（上の階の地震の比 ÷ この階の地震の比、風も同じ）、T が大きくなる方を使う。階の検定比を人が入れた時は、その値の比。",
       "「暴風時」は、壁が耐力に達する時ではなく、実際の風の時（令第82条 G＋P＋W）：T ＝ Σ（ΔQa×H×B×β×その階の風の検定比） ＋ 屋根の吹上げ − Nw。吹上げは、屋根面の風力係数"
       "（平12建告1454号 第三 表二・表三、内圧は閉鎖型なら 0、開放型なら表五の値）と軒下の 0.8kz を、屋根の重さと同じ道（母屋・桁 → 梁 → 柱）で流した値。壁の付かない柱も、吹上げが固定荷重を超える時は並べる。",
       "Nw（長期の柱の軸力）が無い時は 0（引抜きが大きくなる側）。0 でも金物の耐力以下なら参考値内、超える時は未評価。",
       "壁の力の無い時（長期・積雪時）に鉛直の荷重だけで引き上げられる柱は、その力を金物の長期の許容引張耐力（人の入力）と比べる。短期の値からは換算しない。"
       "積雪時も長期の値と比べ（厳しい側）、それを超えて短期の値以下の時は、積雪時の耐力が分からないので未評価。"});
  out["basis"] = {std::string("平12建告1460号 第二号：柱頭又は柱脚に必要とされる引張力が、当該部分の引張耐力を超えないこと。第一号：筋かいの端部の接合方法（同等以上の引張耐力）。"
                              "https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006504.pdf 、令6国交告447号 https://www.mlit.go.jp/common/001746169.pdf （2026-12-24 に読んだ）"),
                  std::string(kUnitBasis),
                  std::string("B と筋かいの補正値：国交省 審査マニュアル（2024年11月 第3版）p.101〜102（法令の本文ではない）"),
                  std::string("T の式（壁の耐力の差 × 高さ × 押さえの係数、上の階の分 × 検定比の割合 α、軸力を引く）：法令の本文に無い式で、公の計算例 6.5 と同じ形。β は、柱の無い所で梁が両どなりの柱へ渡す割合（力の釣り合い）。") + kSchoolCalc2,
                  std::string("金物の許容引張耐力（短期・長期）・許容せん断耐力、摩擦係数、柱頭の B の低減は法令の本文に無いので、人の入力（出典つき）。")};
  json counts{{"ends", {{"within", 0}, {"over", 0}, {"not_evaluated", 0}}}, {"braces", {{"within", 0}, {"over", 0}, {"not_evaluated", 0}}}};
  const auto stop = [&](const std::string& why) {
    once(out["missing"], why);
    out["status"] = "not_evaluated";
    out["counts"] = counts;
    return out.dump();
  };
  const auto made = construction::columnJointParts(document);
  if (!made) return stop(made.error());
  const json parts = json::parse(*made);
  if (parts.value("status", std::string()) != "ok") {
    for (const auto& why : parts.value("reasons", json::array())) once(out["missing"], why.get<std::string>());
    out["status"] = "not_evaluated";
    out["counts"] = counts;
    return out.dump();
  }
  out["storeys"] = parts.at("floors");
  std::map<int, std::string> floorId;
  for (const auto& f : parts.at("floors")) floorId[f.at("index").get<int>()] = f.at("id").get<std::string>();

  // a brace's ratio pressed / pulled; one of a たすき掛け is half of it (not under one 筋かい's when pulled)
  const auto braceRatio = [](double wallRatio, bool cross, int cls, bool pressed) {
    const double c = cls >= 0 ? kSwing[cls] : 0.0, r = cross ? wallRatio / 2 : wallRatio;
    if (pressed) return r + c;
    return std::max(0.0, cross && cls >= 0 ? std::max(r, kBraceRatio[cls]) - c : r - c);
  };
  // Lane structaudit2: a wall's 筋かい bay by bay. たすき掛け: two over each other. A wall with single ones that lean both ways (ハ の字)
  // has their mean from the chapter before; each bay has its own, pressed on one side while the other is pulled.
  const auto crossed = [&](const json& b) {
    if (!b.contains("wall")) return false;
    const int d = b.at("direction") == "X" ? 0 : 1;  // along the wall: a pair may be side by side across it
    const auto over = [d](const json& p, const json& q) { return std::abs(p[d].get<double>() - q[d].get<double>()) < 200.0; };
    for (const auto& o : parts.at("braces"))
      if (o.at("id") != b.at("id") && o.contains("wall") && o.at("wall") == b.at("wall") && over(o.at("low"), b.at("high")) && over(o.at("high"), b.at("low"))) return true;
    return false;
  };
  std::set<std::string> bothWays;
  {
    std::map<std::string, std::set<bool>> leans;
    for (const auto& b : parts.at("braces")) {
      if (!b.contains("wall") || crossed(b)) continue;
      const int d = b.at("direction") == "X" ? 0 : 1;
      auto& mine = leans[b.at("wall").get<std::string>()];
      mine.insert(b.at("high")[d].get<double>() > b.at("low")[d].get<double>());
      if (mine.size() > 1) bothWays.insert(b.at("wall").get<std::string>());
    }
  }
  // ---- the columns as plain numbers
  const json& rows = parts.at("columns");
  std::vector<PullColumn> columns;
  std::vector<json> blocked(rows.size(), json::array());  // why a column's pull is not known
  std::vector<char> standIn(rows.size(), 0);              // lane link1: a wall's shear by its 倍率 only
  std::set<std::string> fromPort;
  const auto because = [](const std::string& why) { return why.empty() ? std::string() : "：" + why; };
  const bool ownUnit = unitRow.contains("kn_m");  // the person's value goes before another calculation's
  const auto portWall = [&](const std::string& id) { return ownUnit ? sources.walls.end() : sources.walls.find(id); };
  for (std::size_t i = 0; i < rows.size(); ++i) {
    const json& r = rows[i];
    PullColumn c;
    c.storey = r.at("floor_index").get<int>();
    c.x = r.at("at")[0].get<double>();
    c.y = r.at("at")[1].get<double>();
    c.corner = r.at("corner").is_boolean() && r.at("corner").get<bool>();
    if (!r.at("corner").is_boolean()) once(blocked[i], "出隅かどうかを決める階の平面の範囲（plan）がありません");
    for (int d = 0; d < 2; ++d) {
      if (!r.at("directions").contains(dirName(d))) continue;
      const json& j = r.at("directions").at(dirName(d));
      PullDirection p;
      p.heightM = j.at("height_mm").get<double>() / 1000.0;
      if (const std::string why = j.value("why", std::string()); !why.empty()) once(blocked[i], std::string(dirName(d)) + "方向：" + why);
      if (p.heightM <= 0) once(blocked[i], std::string(dirName(d)) + "方向：壁の横架材の上端間の高さ（height_mm）がありません");
      for (const bool left : {true, false}) {
        const json& s = j.at("sides").at(left ? "left" : "right");
        PullSide& to = left ? p.left : p.right;
        const std::string kind = s.at("brace").get<std::string>();
        const int cls = s.at("brace_class").get<int>();
        for (const auto& w : s.at("walls")) {
          const std::string id = w.at("id").get<std::string>();
          const auto given = portWall(id);
          const bool worked = given != sources.walls.end();
          const bool ownBay = bothWays.count(id) > 0 && (kind == "head" || kind == "foot");  // the ± of 表3-14, not the wall's mean
          if (worked && !ownBay) {
            to.plus += given->second.plus;
            to.minus += given->second.minus;
            fromPort.insert(id);
            continue;
          }
          if (worked) fromPort.insert(id);
          else standIn[i] = standIn[i] || (sources.linked && !ownUnit);
          const double brace = w.at("brace_ratio").get<double>(), other = w.at("other_ratio").get<double>();
          double plus = brace, minus = brace;
          // the top end toward + ("/"): pulled by the load toward +
          if (brace > 0 && (kind == "head" || kind == "foot")) {
            const bool topToPlus = left == (kind == "head");
            plus = braceRatio(brace, false, cls, !topToPlus);
            minus = braceRatio(brace, false, cls, topToPlus);
          }
          to.plus += plus * unit + (worked ? given->second.plus - given->second.bracePlus : other * unit);
          to.minus += minus * unit + (worked ? given->second.minus - given->second.braceMinus : other * unit);
        }
      }
      c.dir[d] = p;
    }
    // a wall the calculation left out, at this column
    for (const auto& w : parts.at("open_walls")) {
      if (!w.contains("start") || !w.contains("end") || !w.at("start").is_array() || !w.at("end").is_array()) continue;
      int of = 0;  // at this column's storey, or over it (its pull would come down)
      for (const auto& [storey, id] : floorId)
        if (id == w.value("floor", std::string())) of = storey;
      if (of < c.storey) continue;
      const double ax = w.at("start")[0].get<double>(), ay = w.at("start")[1].get<double>(), bx = w.at("end")[0].get<double>(), by = w.at("end")[1].get<double>();
      const bool x = std::abs(bx - ax) >= std::abs(by - ay);
      const double off = x ? c.y - ay : c.x - ax, t = x ? c.x : c.y, lo = x ? std::min(ax, bx) : std::min(ay, by), hi = x ? std::max(ax, bx) : std::max(ay, by);
      if (std::abs(off) < 1.0 && t > lo - 1.0 && t < hi + 1.0) once(blocked[i], "壁量の計算で未評価の壁が付いています（" + w.value("id", std::string()) + "）");
    }
    columns.push_back(c);
  }
  for (const auto& w : parts.at("open_walls"))
    once(out["missing"], "壁量の計算で未評価の壁：" + w.value("id", std::string()) + "（この壁の付く柱は未評価）");
  if (!fromPort.empty()) out["wall_shear_source"] = sources.source;
  // Lane structaudit2: a wall's end with no column: its pull is in none of them. The nearest ones, there and below, are not known.
  for (const auto& l : parts.value("loose_ends", json::array())) {
    const std::string why = l.at("text").get<std::string>();
    once(out["missing"], why);
    for (const auto& c : l.at("columns"))
      for (std::size_t i = 0; i < columns.size(); ++i)
        if (columns[i].storey == c.at("floor_index").get<int>() && std::hypot(columns[i].x - c.at("at")[0].get<double>(), columns[i].y - c.at("at")[1].get<double>()) < 1.0)
          once(blocked[i], why);
  }

  // Lane structverify3: an upper column with none under it: by the beams it stands on (a 跳ね出し's end: more than all of it to the column the beam
  // goes on over, and the other way at the next one; a beam on cross beams: to their columns).
  PullStands stands(columns.size());
  const auto columnAt = [&](int storey, double x, double y) -> std::optional<std::size_t> {
    for (std::size_t k = 0; k < columns.size(); ++k)
      if (columns[k].storey == storey && std::hypot(columns[k].x - x, columns[k].y - y) <= 62) return k;
    return std::nullopt;
  };
  for (const ColumnStand& s : columnAxials(document).stands) {
    const auto upper = columnAt(s.storey, s.x, s.y);
    if (!upper || s.guessed || columns[*upper].storey < 2) continue;
    std::vector<std::pair<std::size_t, double>> to;
    bool all = !s.on.empty();
    for (const auto& one : s.on) {
      const auto lower = columnAt(columns[*upper].storey - 1, one.x, one.y);
      if (lower) to.emplace_back(*lower, one.share);
      all = all && lower.has_value();
    }
    if (all) stands[*upper] = std::move(to);
  }
  const PullPaths paths = pullPaths(columns, stands);
  const auto place = [&](std::size_t i) { return rows[i].value("floor", std::string()) + "の柱 " + std::to_string(rows[i].at("number").get<int>()); };
  for (const auto& lost : paths.lost) {
    const std::string why = place(lost.column) + " の引抜きを受ける下の階の柱が、同じ通りの両側にありません（" + dirName(lost.direction) + "方向）";
    once(out["missing"], why);
    if (lost.nearest) once(blocked[*lost.nearest], why);
  }
  // an unknown column over another makes that one unknown too
  for (int d = 0; d < 2; ++d)
    for (std::size_t i = 0; i < columns.size(); ++i)
      for (const auto& s : paths.above[d][i])
        if (!blocked[s.column].empty()) {
          const std::string why = blocked[s.column].front().get<std::string>();  // (with what to do about it)
          once(blocked[i], "上の " + place(s.column) + " が未評価です" + (why.rfind("上の ", 0) == 0 ? "" : "：" + why));
        }

  // ---- α by storey
  const json ratios = in.value("storey_ratio", json::object());
  const auto storeyRatio = [&](int storey, int d) -> std::optional<double> {
    const std::string id = floorId.count(storey) ? floorId.at(storey) : std::string();
    if (ratios.contains(id) && ratios.at(id).contains(dirName(d))) return ratios.at(id).at(dirName(d)).get<double>();
    if (const auto it = sources.storeyRatio.find(id + "/" + dirName(d)); it != sources.storeyRatio.end() && it->second > 0) return it->second;
    return std::nullopt;
  };
  // ---- Nw by the nearest key
  const json axial = in.value("axial", json::object());
  // Lane structaudit3: the person's own lift of the wind on the roof ("lift_kn" beside n_kn), for every way of the wind.
  const auto liftGiven = [&](const json& r) -> std::optional<std::array<double, 4>> {
    const std::string storey = "@" + std::to_string(r.at("floor_index").get<int>()), member = "member:" + r.value("member", std::string()),
                      role = r.value("through", false) ? "role:through_column" : "role:column";
    for (const std::string& key : {member + storey, member, role + storey, role})
      if (axial.contains(key) && axial.at(key).contains("lift_kn")) {
        const double kn = axial.at(key).at("lift_kn").get<double>();
        return std::array<double, 4>{kn, kn, kn, kn};
      }
    return std::nullopt;
  };
  const auto axialOf = [&](const json& r) -> std::pair<std::optional<double>, std::string> {
    const std::string storey = "@" + std::to_string(r.at("floor_index").get<int>()), member = "member:" + r.value("member", std::string()),
                      role = r.value("through", false) ? "role:through_column" : "role:column";
    for (const std::string& key : {member + storey, member})
      if (axial.contains(key)) return {axial.at(key).at("n_kn").get<double>(), axial.at(key).value("source", std::string())};
    for (const std::string& key : {role + storey, role})  // the person's, whatever key it is under, before another calculation's
      if (axial.contains(key)) return {axial.at(key).at("n_kn").get<double>(), axial.at(key).value("source", std::string())};
    for (const std::string& key : {member + storey, member, role + storey, role})
      if (const auto it = sources.axialKn.find(key); it != sources.axialKn.end()) return {it->second, sources.axialSource.empty() ? sources.source : sources.axialSource};
    return {std::nullopt, std::string()};
  };
  // ---- lane structfig1: what the vertical loads alone lift it by. A 通し柱 has one row there, by its foot's storey.
  const auto liftsOf = [&](const json& r) -> const std::vector<VerticalPull>* {
    const std::string member = "member:" + r.value("member", std::string()) + "@";
    if (const auto it = sources.lifts.find(member + std::to_string(r.at("floor_index").get<int>())); it != sources.lifts.end()) return &it->second;
    if (r.value("through", false))
      if (const auto it = sources.lifts.lower_bound(member); it != sources.lifts.end() && it->first.rfind(member, 0) == 0) return &it->second;
    return nullptr;
  };
  const json capacity = in.value("capacity", json::object()), braceJoint = in.value("brace_joint", json::object());
  const auto& methods = construction::jointMethods();
  // the first of 表三's joints whose allowable tension given is enough
  const auto neededMark = [&](double pull) -> std::string {
    std::string best;
    double least = 0;
    for (const auto& j : methods)
      if (capacity.contains(j.mark)) {
        const double ta = capacity.at(j.mark).at("ta_kn").get<double>();
        if (ta >= pull - 1e-9 && (best.empty() || ta < least)) best = j.mark, least = ta;
      }
    return best;
  };
  // the N value beside it
  std::map<std::pair<std::string, int>, json> nValues;
  if (const auto n = construction::columnNValues(document))
    for (const auto& c : json::parse(*n).value("columns", json::array())) nValues[{c.value("floor_id", std::string()), c.at("number").get<int>()}] = c;

  // Lane structaudit3: one load's 検定比 of a storey (none where the person gave the storey's), and the share of the walls' strength the wind asks
  // (the person's word stands for it too: of the greater load, so not less).
  const auto givenRatio = [&](int storey, int d) {
    const std::string id = floorId.count(storey) ? floorId.at(storey) : std::string();
    return ratios.contains(id) && ratios.at(id).contains(dirName(d));
  };
  const auto loadRatio = [&](const std::map<std::string, double>& of, int storey, int d) -> std::optional<double> {
    const auto it = of.find((floorId.count(storey) ? floorId.at(storey) : std::string()) + "/" + dirName(d));
    return givenRatio(storey, d) || it == of.end() || it->second <= 0 ? std::nullopt : std::optional<double>(it->second);
  };
  const auto windShare = [&](int storey, int d) { return givenRatio(storey, d) ? storeyRatio(storey, d) : loadRatio(sources.windRatio, storey, d); };
  const auto liftOf = [&](const json& r) -> const std::array<double, 4>* {
    const auto it = sources.liftKn.find("member:" + r.value("member", std::string()) + "@" + std::to_string(r.at("floor_index").get<int>()));
    return it == sources.liftKn.end() ? nullptr : &it->second;
  };
  bool lacksAlpha = false, lacksAxial = false, lacksLift = false, open = false;
  for (std::size_t i = 0; i < columns.size(); ++i) {
    const json& r = rows[i];
    bool lifted = false;
    // Lane structaudit3: α of the earthquake and of the wind by themselves: the storeys' greatest may be of different loads.
    std::map<int, double> alpha[2], alphaQuake[2], alphaWind[2], share[2];
    for (int d = 0; d < 2; ++d) {
      const auto mine = storeyRatio(columns[i].storey, d);
      const auto mineK = loadRatio(sources.quakeRatio, columns[i].storey, d), mineW = loadRatio(sources.windRatio, columns[i].storey, d);
      for (const auto& f : floorId) {
        if (const auto w = windShare(f.first, d)) share[d][f.first] = *w;
        if (f.first <= columns[i].storey) continue;
        const auto up = storeyRatio(f.first, d);
        if (up && mine) alpha[d][f.first] = std::min(1.0, *up / *mine);
        const auto upK = loadRatio(sources.quakeRatio, f.first, d), upW = loadRatio(sources.windRatio, f.first, d);
        const bool both = mineK && mineW && upK && upW;
        if (both) alphaQuake[d][f.first] = std::min(1.0, *upK / *mineK), alphaWind[d][f.first] = std::min(1.0, *upW / *mineW);
        else if (up && mine) alphaQuake[d][f.first] = alphaWind[d][f.first] = alpha[d][f.first];
      }
    }
    auto cases = pullCases(columns, paths, i, factors, alphaQuake);
    std::vector<double> presses;  // the lesser of the two: what presses the column more
    {
      const auto byWind = pullCases(columns, paths, i, factors, alphaWind);
      for (std::size_t k = 0; k < cases.size(); ++k) {
        presses.push_back(std::min(cases[k].upperKn, byWind[k].upperKn));
        if (byWind[k].upperKn > cases[k].upperKn) cases[k] = byWind[k];
      }
    }
    const auto [nw, nwSource] = axialOf(r);
    const auto ownLift = liftGiven(r);
    const std::array<double, 4>* lift = ownLift ? &*ownLift : liftOf(r);
    std::set<int> noShare;
    std::vector<PullCase> storm;
    if (lift) storm = stormCases(columns, paths, i, factors, share, *lift, &noShare);
    else if (sources.linked) lacksLift = true;
    if (cases.empty() && (blocked[i].empty() || (!r.at("corner").is_boolean() && blocked[i].size() == 1))) {  // no wall at it or over it
      const double held = nw.value_or(0.0);
      storm.erase(std::remove_if(storm.begin(), storm.end(), [held](const PullCase& c) { return c.liftKn - held <= 1e-3; }), storm.end());  // lane structaudit3: the roof lifts it past its fixed load
      if ((!nw || *nw > -1e-3) && storm.empty() && !liftsOf(r)) {
        out["columns_without_wall"].push_back({{"storey", columns[i].storey}, {"column", r.at("member")}});
        continue;
      }
      // Lane structfig1: no wall pulls it, but the vertical loads do (a beam's lever): T is that alone, whichever way the push is.
      blocked[i] = json::array();
      if ((nw && *nw < -1e-3) || liftsOf(r)) cases.emplace_back(), lifted = true;
    }
    cases.insert(cases.end(), storm.begin(), storm.end());
    json row{{"storey", columns[i].storey}, {"floor", r.at("floor")}, {"floor_id", r.at("floor_id")}, {"number", r.at("number")}, {"at", r.at("at")},
             {"column", r.at("member")}, {"through", r.value("through", false)}, {"corner", r.at("corner")}, {"nw_kn", nw ? json(*nw) : json(nullptr)},
             {"nw_source", nwSource}, {"cases", json::array()}, {"ends", json::object()}};
    if (const auto it = nValues.find({r.value("floor_id", std::string()), r.at("number").get<int>()}); it != nValues.end()) {
      if (it->second.contains("N")) row["n_value"] = it->second.at("N");
      if (it->second.contains("joint")) row["n_joint"] = it->second.at("joint");
    }
    for (std::size_t at = 0; at < cases.size(); ++at) {
      const PullCase& c = cases[at];
      json upper = json::array();
      const std::string part = c.storm ? "×比" : "×α";
      std::string words = lifted && !c.storm ? std::string("0（この柱に付く壁なし）") : c.heightM > 0 ? f2(c.dq) + "×" + f2(c.heightM) + "×" + f2(c.bFoot) + (c.storm ? "×比" + f2(c.share) : std::string()) : std::string("0（この階は壁なし）");
      for (const auto& u : c.upper) {
        upper.push_back({{"storey", columns[u.column].storey}, {"number", rows[u.column].at("number")}, {"dq", u.dq}, {"height_m", u.heightM}, {"b", u.b},
                         {"beta", u.beta}, {"alpha", u.alpha ? json(*u.alpha) : json(nullptr)}, {"kn", u.kn}});
        words += " ＋ " + f2(u.dq) + "×" + f2(u.heightM) + "×" + f2(u.b) + "×β" + f2(u.beta) + part + (u.alpha ? f2(*u.alpha) : std::string("（1.00）"));
      }
      double plain = 0;
      for (const auto& u : c.upper) plain += u.kn;
      if (std::abs(plain - c.upperKn) > 1e-9) words += "（上の階の押さえは検定比が無いので 0）";
      if (c.storm) words += " ＋ 吹上げ " + f2(c.liftKn);
      words += !nw ? std::string(" − 0（軸力なし）") : *nw < 0 ? " ＋ " + f2(-*nw) + "（梁のてこで引き上げる力）" : " − " + f2(*nw);
      const double head = c.headKn - nw.value_or(0.0), foot = c.footKn - nw.value_or(0.0);
      row["cases"].push_back({{"direction", dirName(c.direction)}, {"load", c.positive ? "+" : "-"}, {"dq", c.dq}, {"height_m", c.heightM}, {"b_head", c.bHead},
                              {"b_foot", c.bFoot}, {"own_head_kn", c.headKn - c.upperKn - c.liftKn}, {"own_foot_kn", c.footKn - c.upperKn - c.liftKn}, {"upper", upper},
                              {"upper_press_kn", at < presses.size() ? presses[at] : c.upperKn}, {"storm", c.storm}, {"wall_share", c.share}, {"lift_kn", c.liftKn},
                              {"upper_kn", c.upperKn}, {"nw_kn", nw.value_or(0.0)}, {"head_kn", head}, {"foot_kn", foot},
                              {"text", std::string(dirName(c.direction)) + (c.positive ? "＋" : "−") + (c.storm ? "（暴風時）" : "") + "：柱脚 T ＝ " + words + " ＝ " + f2(foot) + " kN" +
                                           (std::abs(head - foot) > 1e-9 ? "、柱頭（B " + f2(c.bHead) + "）" + f2(head) + " kN" : std::string())}});
    }
    // Lane link1: what a chapter before this one has not given, and nobody else
    std::vector<std::string> open1;
    bool canHold = true;  // lane structaudit3: something not given could still make the pull smaller (the wind not given only adds to it)
    bool shearKnown = blocked[i].empty();
    if (sources.linked) {
      bool freeAlpha = false, upperStandIn = false;
      for (const auto& c : cases)
        for (const auto& u : c.upper) freeAlpha = freeAlpha || (!u.alpha && std::abs(u.dq) > 1e-9), upperStandIn = upperStandIn || standIn[u.column];
      if (standIn[i] || upperStandIn) open1.push_back("壁の短期許容せん断耐力（鉛直構面）" + because(sources.wallsWhy));
      if (freeAlpha) open1.push_back("階の検定比（鉛直構面）" + because(sources.wallsWhy));
      shearKnown = shearKnown && open1.empty();
      if (!nw) open1.push_back("柱の長期の軸力 Nw" + because(sources.axialWhy));
      canHold = !open1.empty();
      if (!lift) open1.push_back("屋根の風の吹上げ" + because(sources.liftWhy));
      if (!noShare.empty()) open1.push_back("階の風の検定比（暴風時の引抜き）" + because(sources.wallsWhy));
    }
    row["shear_known"] = shearKnown;
    row["pull_known"] = shearKnown && nw.has_value();
    const bool through = r.value("through", false);
    const int top = floorId.empty() ? 1 : floorId.rbegin()->first;
    for (const bool isHead : {true, false}) {
      const char* end = isHead ? "head" : "foot";
      json e{{"missing", json::array()}, {"combined", nullptr}, {"mark", nullptr}, {"ta_kn", nullptr}, {"ratio", nullptr}, {"pull_kn", nullptr}};
      if (through && ((isHead && columns[i].storey < top) || (!isHead && columns[i].storey > 1))) {
        e["status"] = "none";
        e["text"] = "通し柱（接合なし）";
        row["ends"][end] = e;
        continue;
      }
      const std::string markKey = std::string(end) + "_mark";
      if (r.contains(std::string(end) + "_key")) e["key"] = r.at(std::string(end) + "_key");
      if (r.contains(markKey)) e["mark"] = r.at(markKey);
      double pull = -1e300;
      const PullCase* worst = nullptr;
      for (const auto& c : cases)
        if (const double t = (isHead ? c.headKn : c.footKn) - nw.value_or(0.0); t > pull) pull = t, worst = &c;
      std::string status;
      if (!blocked[i].empty() || !worst) {
        for (const auto& why : blocked[i]) once(e["missing"], why.get<std::string>());
        status = "not_evaluated";
        e["text"] = "引抜き力が決まりません";
      } else {
        e["pull_kn"] = pull;
        e["case"] = lifted && !worst->storm ? std::string("壁の力なし") : std::string(dirName(worst->direction)) + (worst->positive ? "＋" : "−") + (worst->storm ? "・暴風時" : "");
        if (worst->storm) e["storm"] = true, e["lift_kn"] = worst->liftKn;
        const double n = std::max(0.0, pull) / (unit * 2.7);  // N = A·B·H/2.7: 1 is the unit shear x 2.7 m
        e["equivalent_n"] = n;
        for (const auto& j : methods)
          if (n <= j.upTo + 1e-9) {
            e["equivalent_mark"] = j.mark;
            break;
          }
        if (const std::string need = neededMark(pull); !need.empty()) e["needed_mark"] = need;
        // the inputs that could only make it smaller
        json lighter = json::array();
        if (!nw) once(lighter, "柱の長期の軸力 Nw（無いので 0 とした）");
        bool freeAlpha = false;
        for (const auto& c : cases)
          for (const auto& u : c.upper) freeAlpha = freeAlpha || (!u.alpha && std::abs(u.kn) > 1e-9);
        if (freeAlpha) once(lighter, "階の検定比（無いので α を大きめの側とした）");
        // over whatever they are?
        double least = -1e300;
        for (const auto& c : cases) least = std::max(least, (isHead ? c.headKn : c.footKn) - c.upperKn + c.upperLeastKn - nw.value_or(0.0));
        const std::string mark = r.value(markKey, std::string());
        std::string text = "T " + f2(pull) + " kN（" + e["case"].get<std::string>() + "）";
        bool sure = true;
        if (mark.empty()) {
          once(e["missing"], "付けた金物の接合方法（表三の記号）");
          status = "not_evaluated";
        } else if (!capacity.contains(mark)) {
          once(e["missing"], "金物 " + mark + " の短期許容引張耐力（出典つき）");
          status = "not_evaluated";
        } else {
          const double ta = capacity.at(mark).at("ta_kn").get<double>();
          e["ta_kn"] = ta;
          if (ta > 0) e["ratio"] = std::max(0.0, pull) / ta;
          else if (pull <= 1e-9) e["ratio"] = 0.0;
          text += " ／ " + mark + " " + f2(ta) + " kN" + (e["ratio"].is_number() ? " ＝ " + f2(e["ratio"].get<double>()) : std::string());
          status = pull <= ta + 1e-9 ? "within" : "over";
          if (status == "over" && !lighter.empty() && (!nw || least <= ta + 1e-9)) sure = false;
          // the 筋かい that pushes or pulls this joint sideways: under the load toward + the one on the right, toward − the left
          double most = -1;
          for (const auto& c : cases) {
            const double t = (isHead ? c.headKn : c.footKn) - nw.value_or(0.0);
            if (t <= 0 || !r.at("directions").contains(dirName(c.direction))) continue;
            const json& s = r.at("directions").at(dirName(c.direction)).at("sides").at(c.positive ? "right" : "left");
            const std::string kind = s.at("brace").get<std::string>();
            if (kind != "cross" && kind != (isHead ? "head" : "foot")) continue;
            const int cls = s.at("brace_class").get<int>();
            const json joint = cls >= 0 && braceJoint.contains(kClassKey[cls]) ? braceJoint.at(kClassKey[cls]) : json::object();
            const std::string fastened = joint.value("fastened", std::string());
            if (fastened == "beam") continue;
            if (fastened.empty()) {
              once(e["missing"], "筋かい" + std::string(cls >= 0 ? kClassName[cls] : "") + "の金物の留め方（柱と横架材か、柱だけか）");
              if (status == "within") status = "not_evaluated";
              continue;
            }
            if (!capacity.at(mark).contains("qa_kn")) {
              once(e["missing"], "金物 " + mark + " の短期許容せん断耐力（筋かいの金物を柱だけに留める時）");
              if (status == "within") status = "not_evaluated";
              continue;
            }
            double q = 0, cMu = 1, qC = 0;
            for (const auto& w : s.at("walls")) {
              const double ratio = w.at("brace_ratio").get<double>(), width = w.at("width_mm").get<double>();
              double perM = braceRatio(ratio, kind == "cross", cls, isHead) * unit;
              if (const auto given = portWall(w.at("id").get<std::string>()); given != sources.walls.end() && !bothWays.count(w.at("id").get<std::string>()))
                perM = (c.positive ? given->second.bracePlus : given->second.braceMinus) / (kind == "cross" ? 2 : 1);
              if (perM <= 0 || width <= 0 || ratio <= 0) continue;
              const double one = perM * width / 1000.0 * c.share;
              cMu = isHead && in.contains("friction") ? braceFrictionFactor(w.at("height_mm").get<double>(), width, in.at("friction").at("mu").get<double>()) : 1.0;
              q += one;
              qC += one * cMu;
            }
            if (q <= 0) continue;
            const double qa = capacity.at(mark).at("qa_kn").get<double>(), power = capacity.at(mark).value("n", 1.0);
            if (ta <= 0) continue;  // over by the pull alone
            const double value = jointInteraction(q, qC / q, qa, t, ta, power);
            if (value > most) {
              most = value;
              e["combined"] = {{"case", std::string(dirName(c.direction)) + (c.positive ? "＋" : "−")}, {"q_kn", q}, {"c_mu", qC / q}, {"qa_kn", qa}, {"t_kn", t},
                               {"ta_kn", ta}, {"n", power}, {"value", value},
                               {"text", "(" + f2(q) + "×" + f2(qC / q) + "/" + f2(qa) + ")^" + f2(power) + " ＋ (" + f2(t) + "/" + f2(ta) + ")^" + f2(power) + " ＝ " + f2(value)}};
            }
          }
          if (most > 1 + 1e-9 && status != "over") {
            status = "over";
            if (!lighter.empty() || (isHead && !in.contains("friction"))) {
              sure = false;
              if (isHead && !in.contains("friction")) once(lighter, "摩擦係数 μ（無いので低減なし）");
            }
          }
        }
        if (!sure) {  // it does not hold with the larger pull, and what is missing could make it hold
          status = "not_evaluated";
          for (const auto& why : lighter) once(e["missing"], why.get<std::string>());
        }
        if (!open1.empty()) {
          if (status != "over" || canHold) status = "not_evaluated";
          for (const auto& why : open1) once(e["missing"], why);
        }
        e["assumed"] = lighter;
        lacksAxial = lacksAxial || !nw;
        lacksAlpha = lacksAlpha || freeAlpha;
        if (status == "not_evaluated") {
          text += "。未評価：";
          bool first = true;
          for (const auto& why : e["missing"]) text += (first ? "" : "、") + why.get<std::string>(), first = false;
        }
        e["text"] = text;
      }
      if (const auto* lifts = liftsOf(r)) {
        e["short_status"] = status;
        e["vertical"] = json::array();
        const std::string mark = r.value(markKey, std::string());
        const json given = capacity.value(mark, json::object());
        for (const auto& l : *lifts) {
          json v{{"id", l.id}, {"label", l.label}, {"pull_kn", l.kn}, {"ta_long_kn", nullptr}, {"ratio", nullptr}, {"missing", json::array()}};
          std::string is = "not_evaluated", told = l.label + "：引き上げる力 " + f2(l.kn) + " kN";
          if (through && isHead) {  // the storeys between hand their loads in below it: the foot's pull is not the head's
            once(v["missing"], "通し柱の柱頭を引き上げる力（途中の階の荷重を分けていないので、柱脚の値しかありません）");
          } else if (mark.empty()) {
            once(v["missing"], "付けた金物の接合方法（表三の記号）");
          } else {
            const bool known = given.contains("ta_long_kn");
            // Over the short-term capacity it is over the long-term one, and that of a snow, too.
            const bool beyond = given.contains("ta_kn") && l.kn > given.at("ta_kn").get<double>() + 1e-9;
            if (known) {
              const double ta = given.at("ta_long_kn").get<double>();
              v["ta_long_kn"] = ta;
              if (ta > 0) v["ratio"] = l.kn / ta;
              told += " ／ " + mark + " 長期 " + f2(ta) + " kN" + (ta > 0 ? " ＝ " + f2(l.kn / ta) : std::string());
              if (l.kn <= ta + 1e-9) is = "within";
              else if (!l.snowTime) is = "over";
            }
            if (beyond) is = "over", told += "（短期の許容 " + f2(given.at("ta_kn").get<double>()) + " kN も超える）";
            else if (!known) once(v["missing"], "金物 " + mark + " の長期の許容引張耐力（ta_long_kn、出典つき。法令の本文に値が無い物）");
            else if (is == "not_evaluated") once(v["missing"], "金物 " + mark + " の積雪時の許容引張耐力（長期の値を超え、短期の値以下。積雪時の値の入れ所はありません）");
          }
          for (const auto& why : v["missing"]) once(e["missing"], why.get<std::string>()), told += "。未評価：" + why.get<std::string>();
          v["status"] = is, v["text"] = told;
          e["text"] = e["text"].get<std::string>() + "。" + told;
          e["vertical"].push_back(v);
          if (is == "over" || (is == "not_evaluated" && status == "within")) status = is;
        }
      }
      e["status"] = status;
      open = open || status == "not_evaluated";
      counts["ends"][status] = counts["ends"][status].get<int>() + 1;
      row["ends"][end] = e;
    }
    row["blocked"] = blocked[i];
    out["columns"].push_back(row);
  }
  if (lacksAxial) once(out["missing"], "柱の長期の軸力 Nw（無い柱は 0 として、引抜きを大きめに出しています）");
  if (lacksLift) once(out["missing"], "屋根の風の吹上げ" + because(sources.liftWhy) + "（引抜きに入っていません。壁の付かない柱も、吹き上げられるかどうか分かりません）"), open = true;
  if (lacksAlpha) once(out["missing"], "階ごとの検定比（鉛直構面の検定。無いので α を大きめの側にしています）");

  // ---- the 筋かい's ends
  for (const auto& b : parts.at("braces")) {
    const int cls = b.at("class").get<int>(), storey = b.at("floor_index").get<int>();
    json row{{"storey", storey}, {"id", b.at("id")}, {"missing", json::array()}, {"capacity_kn", nullptr}, {"ratio", nullptr}, {"direction", b.at("direction")}};
    for (const auto& f : parts.at("floors"))
      if (f.at("index") == storey) row["floor"] = f.at("name");
    const auto lo = b.at("low"), hi = b.at("high");
    const double w = std::hypot(hi[0].get<double>() - lo[0].get<double>(), hi[1].get<double>() - lo[1].get<double>()) / 1000.0,
                 h = (hi[2].get<double>() - lo[2].get<double>()) / 1000.0, length = std::hypot(w, h);
    row["at"] = {lo[0], lo[1], hi[0], hi[1]};
    row["width_m"] = w;
    row["length_m"] = length;
    std::string status = "not_evaluated", text;
    if (cls < 0) once(row["missing"], "筋かいの断面が告示1460号 第一号の区分（15×90・30×90・45×90・90×90 以上）に当たりません");
    else row["class"] = kClassKey[cls], row["class_name"] = kClassName[cls], row["spec"] = std::string("告示1460号 ") + kClassItem[cls];
    if (!b.contains("wall")) once(row["missing"], "壁量の計算の壁に入っていない筋かいです");
    else row["wall"] = b.at("wall");
    if (cls >= 0 && b.contains("wall") && w > 0) {
      const std::string id = b.at("wall").get<std::string>();
      const bool cross = crossed(b);  // (two 筋かい of one wall in two bays are not: each takes its whole bay)
      const double ratio = b.at("wall_brace_ratio").get<double>();
      double pulled = braceRatio(ratio, cross, cls, false) * unit, pressed = braceRatio(ratio, cross, cls, true) * unit;
      const auto given = portWall(id);
      if (sources.linked && !ownUnit && given == sources.walls.end()) once(row["missing"], "壁 " + id + " の短期許容せん断耐力（鉛直構面）" + because(sources.wallsWhy));
      if (given != sources.walls.end() && !bothWays.count(id)) {
        const int d = b.at("direction") == "X" ? 0 : 1;
        const bool topToPlus = hi[d].get<double>() > lo[d].get<double>();
        const double half = cross ? 0.5 : 1.0;
        pulled = half * (topToPlus ? given->second.bracePlus : given->second.braceMinus);
        pressed = half * (topToPlus ? given->second.braceMinus : given->second.bracePlus);
      }
      // the shear of its bay, q·W, along the 筋かい: q·W / cosθ = q·length
      row["cross"] = cross;
      row["tension_kn_m"] = pulled;
      row["compression_kn_m"] = pressed;
      row["tension_kn"] = pulled * length;
      row["compression_kn"] = pressed * length;
      text = "引張り " + f2(pulled) + " kN/m × 筋かいの長さ " + f2(length) + " m ＝ " + f2(pulled * length) + " kN";
      const json joint = braceJoint.contains(kClassKey[cls]) ? braceJoint.at(kClassKey[cls]) : json::object();
      if (joint.contains("tension_kn")) {
        const double cap = joint.at("tension_kn").get<double>();
        row["capacity_kn"] = cap;
        row["ratio"] = pulled * length / cap;
        status = !row["missing"].empty() ? "not_evaluated" : pulled * length <= cap + 1e-9 ? "within" : "over";
        text += " ／ " + f2(cap) + " kN ＝ " + f2(pulled * length / cap);
      } else {
        once(row["missing"], std::string("筋かい ") + kClassName[cls] + " の端の金物の短期許容引張耐力（出典つき）");
      }
    }
    if (status == "not_evaluated") {
      open = true;
      for (const auto& why : row["missing"]) text += (text.empty() ? "未評価：" : "。未評価：") + why.get<std::string>();
    }
    row["status"] = status;
    row["text"] = text;
    counts["braces"][status] = counts["braces"][status].get<int>() + 1;
    out["braces"].push_back(row);
  }
  out["counts"] = counts;
  if (out["columns"].empty() && out["braces"].empty()) return stop("耐力壁の付く柱がありません");
  out["status"] = open || !parts.at("open_walls").empty() || !parts.value("loose_ends", json::array()).empty() || !paths.lost.empty() ? "partial" : "ok";
  if (open) out["how"] = std::string("足りない物は ") + kHow + "。付けた金物は柱のプロパティの「柱頭・柱脚の金物」（AI は set_column_joints）";
  return out.dump();
}

}  // namespace sbr::doc
