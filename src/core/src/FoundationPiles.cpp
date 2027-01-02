// Lane pile1 (docs/lanes/pile1.md): the piles' inputs and the rows to compare them with the law. See FoundationPiles.h.
#include "sbr/FoundationPiles.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <set>
#include <sstream>
#include <stdexcept>

namespace sbr::construction::piles {
namespace {
using json = nlohmann::json;
void need(bool yes, const std::string& why) {
  if (!yes) throw std::runtime_error(why);
}
std::string mm(double v) {
  std::ostringstream s;
  s.precision(6);
  s << std::noshowpoint << v;
  return s.str();
}
std::string label(const std::string& key) {
  for (const auto& f : specFields())
    if (key == f.key) return f.label;
  return key;
}
std::string choice(const std::string& key, const std::string& code) {
  for (const auto& f : specFields())
    if (key == f.key)
      for (const auto& [c, l] : f.choices)
        if (c == code) return l;
  return code;
}
bool given(const json& spec, const char* key) { return spec.contains(key) && !spec.at(key).is_null(); }
std::string text(const json& spec, const char* key) {
  if (!given(spec, key)) return {};
  const json& v = spec.at(key);
  if (v.is_string()) return v.get<std::string>();
  if (v.is_number()) return mm(v.get<double>());
  return v.dump();
}
// The projected outline's own inputs, read raw: building_class / architect_designed are lane smallfix7's keys (計画概要),
// read here without its code so this lane does not depend on it (empty when not given).
std::string outlineValue(const doc::Document& document, const char* key) {
  const json j = json::parse(document.settings().projectOutline, nullptr, false);
  if (!j.is_object() || !j.contains(key) || !j.at(key).is_string()) return {};
  return j.at(key).get<std::string>();
}
// Citations (sources()).
constexpr const char* kOrder = "建築基準法施行令 第38条";
constexpr const char* kRule = "建築基準法施行規則 第1条の3";
}  // namespace

const std::vector<SpecField>& specFields() {
  static const std::vector<SpecField> fields = {
      {"kind", "杭の種類", "enum", {{"steel_pipe", "鋼管杭"}}},
      {"method", "工法名", "text", {}},
      {"install",
       "施工方法",
       "enum",
       {{"rotary", "回転貫入（回転圧入）"},
        {"driven", "打撃（打込み）"},
        {"pressed", "圧入"},
        {"vibrated", "振動"},
        {"bored", "埋込み"},
        {"other", "その他"}}},
      {"approval",
       "評価の種類",
       "enum",
       {{"minister", "大臣認定"}, {"certified", "性能証明"}, {"technical", "技術審査証明"}, {"none", "なし"}}},
      {"approval_no", "認定・証明の番号", "text", {}},
      {"approval_by", "認定・証明の機関", "text", {}},
      {"pipe_d", "鋼管の径", "mm", {}},
      {"pipe_t", "鋼管の肉厚", "mm", {}},
      {"steel", "鋼管の材質", "text", {}},
      {"wing_d", "羽根の径", "mm", {}},
      {"wing_t", "羽根の厚さ", "mm", {}},
      {"length", "杭の長さ", "mm", {}},
      {"unit_length", "定尺", "mm", {}},
      {"joints", "継ぎの数", "int", {}},
      {"joint_method", "継ぎの方法", "text", {}},
      {"tip_depth_gl", "杭先端の深さ（GL−）", "mm", {}},
      {"bearing_layer", "支持層", "text", {}},
      {"allowable_kn", "長期許容支持力（kN/本）", "kn", {}},
      {"allowable_basis", "許容支持力の算出方法", "text", {}},
      {"count_spec", "図書の本数", "int", {}},
      {"embed_mm", "杭頭の埋込み長さ", "mm", {}},
      {"head_detail", "杭頭の納まり", "text", {}},
      {"source", "出典", "text", {}},
  };
  return fields;
}

json normalize(const json& piles) {
  if (piles.is_null()) return nullptr;
  need(piles.is_object(), "pilesは{spec, at}のobjectです");
  for (const auto& [key, unused] : piles.items()) {
    (void)unused;
    need(key == "spec" || key == "at", "pilesの不明な項目: " + key);
  }
  json spec = json::object();
  if (piles.contains("spec") && !piles.at("spec").is_null()) {
    need(piles.at("spec").is_object(), "pilesのspecはobjectです");
    for (const auto& [key, value] : piles.at("spec").items()) {
      const SpecField* field = nullptr;
      for (const auto& f : specFields())
        if (key == f.key) field = &f;
      need(field, "杭の仕様の不明な項目: " + key);
      if (value.is_null()) continue;  // null: not given (a merge-patch takes it away)
      const std::string type = field->type;
      if (type == "text" || type == "enum") {
        need(value.is_string(), std::string(field->label) + "（" + key + "）は文字です");
        std::string s = value.get<std::string>();
        need(s.size() <= 400, std::string(field->label) + "が長すぎます");
        if (s.empty()) continue;
        if (type == "enum") {
          bool known = false;
          std::string codes;
          for (const auto& [code, l] : field->choices) {
            known = known || code == s;
            codes += (codes.empty() ? "" : " / ") + code + "（" + l + "）";
          }
          need(known, std::string(field->label) + "（" + key + "）は " + codes + " です");
        }
        spec[key] = s;
      } else {
        need(value.is_number(), std::string(field->label) + "（" + key + "）は数値です");
        const double v = value.get<double>();
        need(std::isfinite(v) && std::abs(v) <= 1e6, std::string(field->label) + "が範囲外です");
        if (type == "int") {
          need(v >= 0 && std::abs(v - std::round(v)) < 1e-9, std::string(field->label) + "は0以上の整数です");
          spec[key] = static_cast<long long>(std::llround(v));
        } else {
          need(key == "embed_mm" || key == "tip_depth_gl" ? v >= 0 : v > 0, std::string(field->label) + "が範囲外です");
          spec[key] = v;
        }
      }
    }
  }
  // A value given needs where it came from (as set_foundation_ground's source).
  bool any = false;
  for (const auto& [key, unused] : spec.items()) {
    (void)unused;
    any = any || key != "source";
  }
  need(!any || given(spec, "source"),
       "杭の仕様を入れる時は出典（spec.source：図面の番号・工法の資料・地盤調査の報告書など）を入れます");
  if (given(spec, "pipe_d") && given(spec, "pipe_t"))
    need(spec["pipe_t"].get<double>() * 2 < spec["pipe_d"].get<double>(), "鋼管の肉厚は径の半分未満です");
  if (given(spec, "pipe_d") && given(spec, "wing_d"))
    need(spec["wing_d"].get<double>() >= spec["pipe_d"].get<double>(), "羽根の径は鋼管の径以上です");

  json at = json::array();
  if (piles.contains("at") && !piles.at("at").is_null()) {
    need(piles.at("at").is_array() && piles.at("at").size() <= 300, "pilesのatは300個までの配列です");
    std::vector<std::array<double, 2>> seen;
    for (const auto& p : piles.at("at")) {
      json point = p;
      json row;
      double length = 0;
      if (p.is_object()) {
        for (const auto& [key, unused] : p.items()) {
          (void)unused;
          need(key == "at" || key == "length", "杭の位置の不明な項目: " + key);
        }
        need(p.contains("at"), "杭の位置は[x,y]か{at:[x,y],length}です");
        point = p.at("at");
        if (p.contains("length") && !p.at("length").is_null()) {
          need(p.at("length").is_number(), "杭の長さ（length）は数値です");
          length = p.at("length").get<double>();
          need(std::isfinite(length) && length > 0 && length <= 1e6, "杭の長さが範囲外です");
        }
      }
      need(point.is_array() && point.size() == 2 && point[0].is_number() && point[1].is_number(), "杭の位置は平面の点[x,y]（mm）です");
      const double x = point[0].get<double>(), y = point[1].get<double>();
      need(std::isfinite(x) && std::isfinite(y) && std::abs(x) < 1e9 && std::abs(y) < 1e9, "杭の位置が範囲外です");
      for (std::size_t i = 0; i < seen.size(); ++i) {
        const double gap = std::hypot(seen[i][0] - x, seen[i][1] - y);
        need(gap >= 1.0, "杭 P" + std::to_string(seen.size() + 1) + " が杭 P" + std::to_string(i + 1) + " と同じ位置です");
        double reach = 0;
        if (given(spec, "pipe_d")) reach = spec["pipe_d"].get<double>();
        if (given(spec, "wing_d")) reach = std::max(reach, spec["wing_d"].get<double>());
        need(gap + 1e-6 >= reach, "杭 P" + std::to_string(seen.size() + 1) + " と杭 P" + std::to_string(i + 1) +
                                      " が重なります（中心の間 " + mm(std::round(gap)) + " mm）");
      }
      seen.push_back({x, y});
      if (length > 0)
        row = {{"at", {x, y}}, {"length", length}};
      else
        row = json::array({x, y});
      at.push_back(row);
    }
  }
  return json{{"spec", spec}, {"at", at}};
}

json sources() {
  return json::array({
      {{"name", "建築基準法施行令（昭和25年政令第338号）第38条・第93条"},
       {"version", "325CO0000000338_20261124_508CO0000000355（令和8年政令第355号による改正、2026-11-24 施行）"},
       {"url", "https://laws.e-gov.go.jp/law/325CO0000000338"},
       {"checked", "2026-12-08"}},
      {{"name", "建築基準法施行規則（昭和25年建設省令第40号）第1条の3"},
       {"version", "325M50004000040_20261101_508M60000800085（令和8年国土交通省令第85号による改正、2026-11-01 施行）"},
       {"url", "https://laws.e-gov.go.jp/law/325M50004000040"},
       {"checked", "2026-12-08"}},
      {{"name", "建築基準法（昭和25年法律第201号）第6条の4"},
       {"version", "325AC0000000201_20261124_508AC0000000023（令和8年法律第23号による改正、2026-11-24 施行）"},
       {"url", "https://laws.e-gov.go.jp/law/325AC0000000201"},
       {"checked", "2026-12-08"}},
      {{"name", "平成12年建設省告示第1347号 第1第2項（基礎ぐいを用いた構造）"},
       {"version",
        "制定時（平成12年）の本文。令和7年国土交通省告示第215号の新旧対照表（https://www.mlit.go.jp/jutakukentiku/build/content/001879919.pdf）では"
        "第1第2項は「略」でその改正では変わっていない。その前の改正（令和6年国土交通省告示第1005号、https://www.mlit.go.jp/jutakukentiku/build/content/001754982.pdf 、2026-12-24 確認）は"
        "二号の「一体の鉄筋コンクリート造」を「一体の鉄筋コンクリート」（部材を組み合わせて緊結した物を含む）にしただけで、一号・三号と数値は変わっていない"},
       {"url", "https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006441.pdf"},
       {"checked", "2026-12-08"}},
      {{"name", "平成13年国土交通省告示第1113号 第2〜第6（地盤の許容応力度・基礎ぐいの許容支持力を定める方法）"},
       {"version",
        "告示本文は mlit.go.jp で見つからず未読。条の構成は平成17年改正案の新旧対照表の前文で確かめた。"
        "令和6年の改正（国住指第276号の第6、https://www.mlit.go.jp/common/001877517.pdf の別紙）は第1・第2 の調査方法の名前"},
       {"url", "https://www.mlit.go.jp/pubcom/05/pubcom20/01.pdf"},
       {"checked", "2026-12-08"}},
  });
}

json checks(const doc::Document& document, const json& plan, const std::vector<std::string>& others) {
  json rows = json::array();
  const json spec = plan.value("spec", json::object());
  const json list = plan.value("piles", json::array());
  const auto row = [&](const std::string& item, const std::string& value, const std::string& state, const std::string& basis,
                       const std::string& note) {
    rows.push_back({{"item", item}, {"value", value}, {"state", state}, {"basis", basis}, {"note", note}});
  };
  const std::string type = plan.value("type", std::string("strip"));
  const std::string foundation = type == "mat" ? "べた基礎" : type == "pads" ? "独立基礎" : "布基礎";

  // 基礎の種類
  row("基礎の種類", foundation + "＋基礎ぐい（" + choice("kind", spec.value("kind", std::string("steel_pipe"))) + "）", "入力済み",
      std::string(kOrder) + "第3項・平成12年建設省告示第1347号 第1",
      "地盤の許容応力度との照合（基礎ぐいを用いた構造か）は基礎・地盤説明書の種類の行で見ます。");

  // 杭の本数
  {
    const std::size_t model = list.size();
    if (!given(spec, "count_spec"))
      row("杭の本数", "モデル " + std::to_string(model) + " 本／図書 未入力", "未入力", "",
          "図書（杭の仕様の表）の本数を spec.count_spec に入れると、モデルの本数と比べます。");
    else {
      const long long count = spec["count_spec"].get<long long>();
      row("杭の本数", "モデル " + std::to_string(model) + " 本／図書 " + std::to_string(count) + " 本",
          static_cast<long long>(model) == count ? "一致" : "要確認", "",
          static_cast<long long>(model) == count ? "" : "モデルの杭の本数と図書の本数が合いません。どちらが正しいかを確かめます。");
    }
  }

  // 杭の仕様（入力の有無）
  {
    std::string missing;
    for (const char* key : {"method", "install", "pipe_d", "pipe_t", "steel", "wing_d", "wing_t", "length", "joints"}) {
      if (std::string(key) == "length") {
        bool all = given(spec, "length");
        if (!all) {
          all = !list.empty();
          for (const auto& p : list) all = all && p.contains("length") && p["length"].is_number();
        }
        if (all) continue;
      } else if (given(spec, key))
        continue;
      missing += (missing.empty() ? "" : "・") + label(key);
    }
    std::string value;
    for (const char* key : {"method", "install", "pipe_d", "pipe_t", "steel", "wing_d", "wing_t", "length", "unit_length", "joints"})
      if (given(spec, key))
        value += (value.empty() ? "" : "、") + label(key) + " " +
                 (std::string(key) == "install" ? choice(key, text(spec, key)) : text(spec, key));
    row("杭の仕様", value.empty() ? "未入力" : value, missing.empty() ? "入力済み" : "未入力", "",
        missing.empty() ? "" : "未入力：" + missing + "。原図や資料に無い値は空けたままにします（推測で埋めません）。");
  }

  // 告示1347号 第1第2項第二号：土台の下の一体の鉄筋コンクリート造の基礎ばり
  if (type == "pads")
    row("基礎ばり", "独立基礎（土台の下の立上り無し）", "要確認", "平成12年建設省告示第1347号 第1第2項第二号",
        "木造の土台の下には一体の鉄筋コンクリート造の基礎ばりを設けます（平家建てで延べ 50 m² 以下は除く）。");
  else
    row("基礎ばり", foundation + "の立上り（土台の下）", "未評価", "平成12年建設省告示第1347号 第1第2項第二号",
        "立上りを基礎ばりとして杭と一体にするか（杭頭との接合・配筋）は確かめていません。");

  // 告示1347号 第1第2項第三号ニ：鋼管ぐいの肉厚 6 mm 以上、かつ、くいの直径の 1/100 以上
  {
    const std::string basis = "平成12年建設省告示第1347号 第1第2項第三号ニ";
    if (!given(spec, "pipe_t") || !given(spec, "pipe_d"))
      row("鋼管ぐいの肉厚", "未入力", "未入力", basis, "鋼管の径と肉厚を入れると、告示の数値（肉厚 6 mm 以上、かつ、直径の 1/100 以上）と比べます。");
    else {
      const double t = spec["pipe_t"].get<double>(), d = spec["pipe_d"].get<double>();
      const double least = std::max(6.0, d / 100.0);
      const bool enough = t + 1e-9 >= least;
      row("鋼管ぐいの肉厚", "肉厚 " + mm(t) + " mm（径 " + mm(d) + " mm）／告示 " + mm(std::round(least * 100) / 100) + " mm 以上",
          enough ? "入力済み" : "要確認", basis,
          enough ? "告示の数値以上です（肉厚だけの照合。支持力・材質は見ていません）。"
                 : "告示の数値（第三号ニ）を下回ります。同等以上の支持力を持つ物（第三号の柱書）とする根拠"
                   "（工法の大臣認定・性能証明、令第38条第4項の構造計算など）を確かめます。");
    }
  }

  // 認定・証明
  {
    const std::string kind = text(spec, "approval");
    if (kind.empty())
      row("認定・証明", "未入力", "未評価", "", "工法の大臣認定・性能証明などの種類と番号（spec.approval・approval_no）。値はアプリが持ちません。");
    else if (kind == "none")
      row("認定・証明", "なし", "入力済み", "", "");
    else {
      const std::string no = text(spec, "approval_no"), by = text(spec, "approval_by");
      row("認定・証明", choice("approval", kind) + (no.empty() ? "" : "　" + no) + (by.empty() ? "" : "（" + by + "）"),
          no.empty() ? "未評価" : "入力済み", "",
          no.empty() ? "番号が未入力です。認定書・証明書の番号と機関を入れます。" : "入力の値と出典を写すだけです。認定・証明の中身はアプリが確かめていません。");
    }
  }

  // 杭先端の位置・支持層
  row("基礎ぐいの先端の位置", given(spec, "tip_depth_gl") ? "GL−" + text(spec, "tip_depth_gl") + " mm" : "未入力",
      given(spec, "tip_depth_gl") ? "入力済み" : "未入力", std::string(kRule) + " 第1項 表二（基礎・地盤説明書）",
      "地盤調査の結果から決める値です。比べる数値はアプリにありません。");
  row("支持層", given(spec, "bearing_layer") ? text(spec, "bearing_layer") : "未入力", given(spec, "bearing_layer") ? "入力済み" : "未入力",
      std::string(kRule) + " 第1項 表二（基礎・地盤説明書）", "");

  // 許容支持力
  {
    const bool value = given(spec, "allowable_kn"), basis = given(spec, "allowable_basis");
    row("基礎ぐいの許容支持力",
        value ? "長期 " + text(spec, "allowable_kn") + " kN/本" + (basis ? "（" + text(spec, "allowable_basis") + "）" : "") : "未入力",
        value && basis ? "入力済み" : "未評価", "建築基準法施行令 第93条・平成13年国土交通省告示第1113号",
        std::string(value && !basis ? "算出方法（spec.allowable_basis）が未入力です。" : "") +
            "地盤調査の結果から定める値で、アプリは計算しません。杭の本数×許容支持力と建物の荷重は比べていません（未評価）。");
  }

  // 杭の位置
  {
    int off = 0, stem = 0;
    std::string offs;
    for (const auto& p : list) {
      if (p.value("off_foundation", false)) {
        ++off;
        offs += (offs.empty() ? "" : "・") + p.value("n", std::string());
      }
      for (const auto& k : p.value("under", json::array()))
        if (k == "foundation_stem") {
          ++stem;
          break;
        }
    }
    row("杭の位置", std::to_string(list.size()) + " 本（立上りの下 " + std::to_string(stem) + " 本）", off ? "要確認" : "入力済み", "",
        off ? "基礎のコンクリートの下に無い杭があります：" + offs + "。基礎が変わった時は杭の位置を直します。"
            : "形の診断だけです（基礎のコンクリートの下にあるか）。荷重の伝わりは見ていません。");
  }

  // 杭頭の納まり
  {
    const std::string value = (given(spec, "embed_mm") ? "埋込み " + text(spec, "embed_mm") + " mm" : std::string()) +
                              (given(spec, "head_detail") ? std::string(given(spec, "embed_mm") ? "、" : "") + text(spec, "head_detail") : "");
    row("杭頭の納まり", value.empty() ? "未入力" : value, value.empty() ? "未入力" : "入力済み", "",
        value.empty() ? "杭頭の納まりは工法の仕様によります（別途）。杭は基礎のコンクリートの下面で止めて描いています。" : "");
  }

  // 打撃・圧力・振動で設ける基礎ぐい（令第38条第5項）
  {
    const std::string install = text(spec, "install");
    std::string state, note;
    if (install.empty()) {
      state = "未入力";
      note = "施工方法（spec.install）を入れると、令第38条第5項に当たるかを出します。";
    } else if (install == "driven" || install == "pressed" || install == "vibrated") {
      state = "該当";
      note = "打撃・圧力・振動で設ける基礎ぐいは、設ける時の打撃力その他の外力に対して安全である事（第5項）。"
             "新2号の仕様規定の木造では、施工方法等計画書にその措置を書きます（規則第1条の3 表二）。";
    } else if (install == "rotary") {
      state = "要確認";
      note = "回転貫入（回転圧入）が第5項の「圧力」に当たるかは、条文に工法の名前が無く決まりません。申請先に確かめます。";
    } else {
      state = "要確認";
      note = "第5項の打撃・圧力・振動に当たるかを確かめます。";
    }
    row("打込み等の外力に対する安全", install.empty() ? "未入力" : choice("install", install), state, std::string(kOrder) + "第5項", note);
  }

  // 併用（令第38条第2項）
  if (others.empty())
    row("異なる構造方法の基礎の併用", "杭の無い基礎の計画なし", "対象外", std::string(kOrder) + "第2項", "");
  else {
    std::string names;
    for (const auto& n : others) names += (names.empty() ? "" : "・") + n;
    row("異なる構造方法の基礎の併用", "杭の無い基礎の計画：" + names, "要確認", std::string(kOrder) + "第2項",
        "建物の中に杭の無い基礎があります。異なる構造方法の基礎の併用にならないか（同じ建物の一部か、別の構造か）を確かめます。");
  }

  // 新3号の扱い（lane smallfix7 の計画概要 building_class・architect_designed を読む）
  {
    const std::string cls = outlineValue(document, "building_class"), architect = outlineValue(document, "architect_designed");
    const std::string basis = "建築基準法 第6条の4 第1項第3号・" + std::string(kRule) + " 第5項第2号";
    if (cls.empty())
      row("確認申請に添える杭の図書", "建物の区分 未入力", "未入力", basis,
          "計画概要の建物の区分（法第6条第1項の号）を入れると、杭の図書を添えるかを出します。");
    else if (cls == "3" && architect == "yes")
      row("確認申請に添える杭の図書", "新3号・建築士の設計", "注", basis,
          "杭の図書（杭位置図・基礎伏図・構造詳細図・基礎・地盤説明書・施工方法等計画書）は添付を要しません。令第38条に合わせる義務は残ります（審査されないだけ）。");
    else if (cls == "3")
      row("確認申請に添える杭の図書", "新3号（建築士の設計：" + std::string(architect.empty() ? "未入力" : architect == "no" ? "いいえ" : architect) + "）",
          "要確認", basis, "建築士の設計でない時は添付の省略はありません。");
    else
      row("確認申請に添える杭の図書", "第" + cls + "号", "該当", std::string(kRule) + " 第1項 表二",
          "仕様規定の木造（新2号）では、仕様表（基礎の構造方法）・基礎・地盤説明書（基礎ぐいの先端の位置）・"
          "施工方法等計画書（打撃・圧力・振動で設ける基礎ぐい）に杭の事項を書きます。基礎伏図は第1項第1号イ(2)で除かれます。");
  }
  return rows;
}

}  // namespace sbr::construction::piles
