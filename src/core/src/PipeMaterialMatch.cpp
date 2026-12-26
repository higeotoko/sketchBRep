// Lane tablefix (docs/lanes/tablefix.md 8): the pipes' materials are written in two inputs, the 構造の仕様 (給水・給湯管 and
// 排水管, on the 仕様表) and the 配管設備の使用材料表 (its rows, also the 設備図's legend). Whether they name the same kinds
// is compared here; which one is right is the person's to say (nothing is written over).
#include "sbr/doc/Mep.h"

#include <algorithm>
#include <set>

#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/Document.h"

namespace sbr::doc {
namespace {

// A kind's code: a longer one says more than its beginning ("pvc" 塩化ビニル, "pvc-vp" VP), and the two do not disagree.
const std::vector<std::pair<std::string, std::string>>& kinds() {
  static const std::vector<std::pair<std::string, std::string>> k = {
      {"sus", "ステンレス管"}, {"pvc", "塩化ビニル管"}, {"pvc-hi", "耐衝撃性硬質塩化ビニル管（HIVP）"}, {"pvc-ht", "耐熱性硬質塩化ビニル管（HTVP）"},
      {"pvc-vp", "硬質塩化ビニル管（VP）"}, {"pvc-vu", "硬質塩化ビニル管（VU）"}, {"pe", "ポリエチレン管"}, {"pe-x", "架橋ポリエチレン管"},
      {"pb", "ポリブテン管"}, {"cu", "銅管"}, {"lined", "ライニング鋼管"}, {"steel", "鋼管"}, {"iron", "鋳鉄管"}, {"lead", "鉛管"}};
  return k;
}
std::string kindName(const std::string& code) {
  for (const auto& [c, name] : kinds())
    if (c == code) return name;
  return code;
}
bool has(const std::string& text, const char* word) { return text.find(word) != std::string::npos; }

// The words cut at 「、」「・」 and the like, not inside brackets (「硬質塩化ビニル管（VP・VU）」 is one).
std::vector<std::string> pieces(const std::string& text) {
  static const std::vector<std::string> cuts = {"、", "，", "。", "・", "／", "/", ",", ";", "；", "\n"};
  std::vector<std::string> out(1);
  int depth = 0;
  for (std::size_t i = 0; i < text.size();) {
    const auto at = [&](const std::string& w) { return text.compare(i, w.size(), w) == 0; };
    if (at("（") || at("(")) ++depth;
    if (at("）") || at(")")) depth = std::max(0, depth - 1);
    if (depth == 0) {
      const auto cut = std::find_if(cuts.begin(), cuts.end(), at);
      if (cut != cuts.end()) {
        out.emplace_back();
        i += cut->size();
        continue;
      }
    }
    out.back() += text[i++];
  }
  return out;
}

void addKinds(const std::string& text, std::set<std::string>& out) {
  for (const std::string& p : pieces(text)) {
    if (has(p, "桝") || has(p, "ます") || has(p, "マス")) continue;  // 排水桝, not a pipe
    if (has(p, "ステンレス") || has(p, "SUS")) out.insert("sus");
    else if (has(p, "ライニング")) out.insert("lined");
    else if (has(p, "鋳鉄")) out.insert("iron");
    else if (has(p, "鋼管")) out.insert("steel");
    if (has(p, "銅管") || has(p, "被覆銅")) out.insert("cu");
    if (has(p, "鉛管")) out.insert("lead");
    if (has(p, "ポリブテン")) out.insert("pb");
    if (has(p, "架橋ポリエチレン")) out.insert("pe-x");
    else if (has(p, "ポリエチレン")) out.insert("pe");
    if (has(p, "ライニング")) continue;  // 塩化ビニルライニング鋼管: the steel pipe's lining
    bool named = false;
    const auto pvc = [&](const char* code) { out.insert(code), named = true; };
    if (has(p, "耐衝撃") || has(p, "HIVP")) pvc("pvc-hi");
    else if (has(p, "耐熱") || has(p, "HTVP")) pvc("pvc-ht");
    else if (has(p, "VP")) pvc("pvc-vp");
    if (has(p, "VU")) pvc("pvc-vu");
    if (!named && (has(p, "塩化ビニル") || has(p, "塩ビ"))) out.insert("pvc");
  }
}

bool agree(const std::string& a, const std::string& b) {
  const std::string &s = a.size() < b.size() ? a : b, &l = a.size() < b.size() ? b : a;
  return l == s || (l.size() > s.size() && l.compare(0, s.size(), s) == 0 && l[s.size()] == '-');
}
std::string onlyIn(const std::set<std::string>& these, const std::set<std::string>& those) {
  std::string out;
  for (const std::string& a : these)
    if (std::none_of(those.begin(), those.end(), [&](const std::string& b) { return agree(a, b); }))
      out += (out.empty() ? "" : "・") + kindName(a);
  return out;
}

PipeMaterialMatch match(const char* what, const std::string& spec, const PlumbingData& data, const std::set<std::string>& systems) {
  PipeMaterialMatch m;
  m.what = what;
  std::set<std::string> written, listed;
  bool rows = false, unread = false;
  for (const PipeMaterial& r : data.materials) {
    if (!systems.count(r.system) || r.material.empty()) continue;
    rows = true;
    const std::size_t before = listed.size();
    std::set<std::string> one;
    addKinds(r.material, one);
    listed.insert(one.begin(), one.end());
    unread = unread || (one.empty() && before == listed.size());
  }
  if (spec.empty() || !rows) return m;  // one of the two not given: nothing to compare (each is 未入力 where it is asked)
  addKinds(spec, written);
  if (written.empty() || unread) {
    m.state = "未評価";
    m.text = std::string(what) + "の材料の言葉を読み分けられないので、構造の仕様（仕様表）と配管設備の使用材料表が同じかは比べていません";
    return m;
  }
  m.onlySpecs = onlyIn(written, listed);
  m.onlyTable = onlyIn(listed, written);
  m.state = m.onlySpecs.empty() && m.onlyTable.empty() ? "一致" : "食い違い";
  if (m.state == "食い違い")
    m.text = std::string(what) + "の材料が、構造の仕様（仕様表）と配管設備の使用材料表（設備図の凡例）で違います：" +
             (m.onlySpecs.empty() ? std::string() : "仕様表だけにある " + m.onlySpecs) + (m.onlySpecs.empty() || m.onlyTable.empty() ? "" : "／") +
             (m.onlyTable.empty() ? std::string() : "使用材料表だけにある " + m.onlyTable);
  return m;
}
}  // namespace

std::vector<PipeMaterialMatch> pipeMaterialMatches(const Document& document) {
  const StructuralSpecs specs = structuralSpecsOf(document);
  const PlumbingData data = plumbingOf(document);
  std::vector<PipeMaterialMatch> out;
  for (PipeMaterialMatch m : {match("給水・給湯管", specs.supplyPipe, data, {"service", "water", "hot_water"}),
                              match("排水管", specs.drainPipe, data, {"drain"})})
    if (!m.state.empty()) out.push_back(std::move(m));
  return out;
}

}  // namespace sbr::doc
