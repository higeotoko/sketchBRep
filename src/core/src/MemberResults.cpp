// Lane structview1 (docs/lanes/structurecalc.md): see MemberResults.h. This is the only file that knows how each chapter writes its answer.
#include "sbr/doc/MemberResults.h"

#include "sbr/FrameLine.h"

#include <Bnd_Box.hxx>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <tuple>
#include <utility>

#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/StructuralChain.h"

namespace sbr::doc {
namespace {
using nlohmann::json;

std::string wordsIn(const json& j, const char* key) {
  return j.is_object() && j.contains(key) && j.at(key).is_string() ? j.at(key).get<std::string>() : std::string();
}
const json& partIn(const json& j, const char* key) {
  static const json none;
  return j.is_object() && j.contains(key) ? j.at(key) : none;
}
const json& listIn(const json& j, const char* key) {
  static const json none = json::array();
  const json& v = partIn(j, key);
  return v.is_array() ? v : none;
}
std::optional<double> numberIn(const json& j, const char* key) {
  const json& v = partIn(j, key);
  return v.is_number() ? std::optional<double>(v.get<double>()) : std::nullopt;
}
void once(std::vector<std::string>& to, const std::string& text) {
  if (!text.empty() && std::find(to.begin(), to.end(), text) == to.end()) to.push_back(text);
}
std::vector<std::string> linesIn(const json& j, const char* key) {
  std::vector<std::string> out;
  for (const auto& m : listIn(j, key)) once(out, m.is_string() ? m.get<std::string>() : wordsIn(m, "text"));
  return out;
}
// A status a chapter writes that is none of the three is not known here: 未評価, never 以内.
std::string statusOf(const std::string& word) { return word == "within" || word == "over" ? word : "not_evaluated"; }
std::string sizeWords(const json& section) {
  if (section.is_string()) return section.get<std::string>();
  const auto w = numberIn(section, "width_mm"), d = numberIn(section, "depth_mm");
  if (!w || !d) return {};
  char buf[48];
  std::snprintf(buf, sizeof buf, "%.0f×%.0f", *w, *d);
  return buf;
}
std::string ratioWords(double ratio, bool over) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "%.2f", ratio);
  if (over && ratio < 1.005) return "1.00 をわずかに超える";
  if (!over && ratio > 0.995 && ratio <= 1.0 + 1e-6) return "1.00";
  return buf;
}

// The members as they are read, chapter by chapter: the rows of two chapters that share an object are one member.
class Gather {
 public:
  explicit Gather(std::string group) : group_(std::move(group)) {}
  void chapter(const std::string& id) { chapter_ = id, title_ = structuralChapterTitle(id); }
  const std::string& chapterId() const { return chapter_; }

  MemberResult& member(const json& row) {
    std::vector<ObjectId> ids;
    for (const auto& id : listIn(row, "ids"))
      if (id.is_string()) once(ids, id.get<std::string>());
    if (ids.empty()) once(ids, wordsIn(row, "id"));
    for (auto& m : all)
      if (std::any_of(ids.begin(), ids.end(), [&](const auto& id) { return std::find(m.ids.begin(), m.ids.end(), id) != m.ids.end(); })) {
        for (const auto& id : ids) once(m.ids, id);
        return m;
      }
    MemberResult m;
    m.group = group_;
    m.ids = ids;
    m.id = ids.empty() ? ObjectId() : ids.front();
    m.kind = wordsIn(row, "kind"), m.name = wordsIn(row, "name"), m.storey = wordsIn(row, "storey"), m.place = wordsIn(row, "place"), m.section = sizeWords(partIn(row, "section"));
    all.push_back(std::move(m));
    return all.back();
  }
  // Lane structview2: a chapter that tells of a member by a name of its own (a column's key at a storey) and not by its object.
  void name(const std::string& called, const MemberResult& m) { names_[called] = static_cast<std::size_t>(&m - all.data()); }
  MemberResult* named(const std::string& called) {
    const auto it = names_.find(called);
    return it == names_.end() ? nullptr : &all[it->second];
  }
  bool told(const MemberResult& m) const { return told(m, chapter_); }
  static bool told(const MemberResult& m, const std::string& chapter) {
    return std::any_of(m.findings.begin(), m.findings.end(), [&](const auto& f) { return f.chapter == chapter; });
  }
  void find(MemberResult& m, const std::string& what, const std::string& load, const std::string& where, const std::optional<double>& ratio, const std::string& status, const std::string& why = "") {
    std::string is = statusOf(status);
    if (is == "within" && !ratio) is = "not_evaluated";  // nothing was compared
    m.findings.push_back({chapter_, title_, what, load, where, ratio, is, why, part});
  }
  // Lane structfig1: what is read from here on is of this part of the member ("": of the whole again).
  void partOf(MemberResult& m, const std::string& name) {
    part = -1;
    if (name.empty()) return;
    const auto at = std::find_if(m.parts.begin(), m.parts.end(), [&](const auto& p) { return p.name == name; });
    part = static_cast<int>(at - m.parts.begin());
    if (at == m.parts.end()) m.parts.emplace_back().name = name;
  }
  // `whose` waits for `text`; nullptr: every member the chapter is about does (a chapter that could not be begun).
  void lacks(MemberResult* whose, const std::string& text) {
    if (text.empty()) return;
    if (whose) once(whose->missing, text), once(part >= 0 ? whose->parts[static_cast<std::size_t>(part)].missing : whole_[whose->id], text), direct_[whose->id].insert({chapter_, text});
    else if (const std::pair<std::string, std::string> one{about, text}; std::find(everyone_.begin(), everyone_.end(), one) == everyone_.end()) everyone_.push_back(one);
    if (!from_.count(text)) from_[text] = chapter_;
  }

  // Lane structfig1: what a chapter lacks at its top, where it says whose it is ("missing_of"): theirs; else everyone's.
  void lacksAtTop(const json& answer, const std::string& text) {
    const json& whose = listIn(partIn(answer, "missing_of"), text.c_str());
    if (whose.empty()) return lacks(nullptr, text);
    for (auto& m : all)
      if (std::any_of(whose.begin(), whose.end(), [&](const json& id) { return id.is_string() && std::find(m.ids.begin(), m.ids.end(), id.get<std::string>()) != m.ids.end(); })) lacks(&m, text);
  }

  std::vector<MemberResult> all;
  std::map<ObjectId, std::set<std::pair<std::string, std::string>>> direct_;  // lane structfig1: {chapter, text} said of this member itself
  std::map<std::string, std::string> from_;  // a missing text -> the chapter that asked first
  std::vector<std::pair<std::string, std::string>> everyone_;  // {the kinds that wait, the text}
  std::string about = "*";                                     // the kinds the chapter being read is about
  int part = -1;                                               // partOf()
  std::map<ObjectId, std::vector<std::string>> whole_;         // what a member lacks of no one part
  json walls;                                                  // 鉛直構面と偏心's answer, for the ends of the walls
  json model;                                                  // what the document shows (readModel): "" for a caller that gives the chapters alone

 private:
  std::string group_, chapter_, title_;
  std::map<std::string, std::size_t> names_;
};

// Lane structview2: several ratios a chapter tells under one status: over by the ones that are over (its own word decides where it rounds), the
// others are not; nothing compared at all: the row's own word, without a ratio.
void split(Gather& to, MemberResult& m, const std::vector<std::pair<std::string, std::optional<double>>>& parts, const std::string& load, const std::string& where, const std::string& word,
           const std::string& whole) {
  if (word == "not_needed" || word == "none") return;
  const std::string status = statusOf(word);
  double greatest = -1;
  for (const auto& part : parts) greatest = std::max(greatest, part.second.value_or(-1));
  if (greatest < 0) {
    to.find(m, whole, load, where, std::nullopt, status);
    return;
  }
  for (const auto& [what, ratio] : parts)
    if (ratio) to.find(m, what, load, where, ratio, status != "over" ? status : *ratio > 1 + 1e-9 || *ratio >= greatest ? "over" : "within");
}
bool begins(const std::string& text, const std::string& head) { return text.rfind(head, 0) == 0; }
int countIn(const json& j, const char* key) { return static_cast<int>(numberIn(j, key).value_or(0)); }
// 1, "1" and "1階" are one storey.
std::string storeyWords(const json& row) {
  if (const auto n = numberIn(row, "storey")) return std::to_string(static_cast<int>(*n)) + "階";
  const std::string s = wordsIn(row, "storey");
  return !s.empty() && s.find_first_not_of("0123456789") == std::string::npos ? s + "階" : s;
}
// What the chapter lacks that none of its rows said: everyone's.
void lacksOfNobody(const json& j, const std::vector<std::string>& told, Gather& to) {
  for (const auto& t : linesIn(j, "missing"))
    if (std::find(told.begin(), told.end(), t) == told.end()) to.lacksAtTop(j, t);
}

// 柱・梁の断面 (MemberCheck.h): one row per beam, a case per combination.
void readBeamSections(const json& j, Gather& to) {
  for (const auto& row : listIn(j, "members")) {
    if (wordsIn(row, "group") != "beam") continue;
    MemberResult& m = to.member(row);
    double most = 0;
    for (const auto& c : listIn(row, "cases")) {
      const std::string status = statusOf(wordsIn(c, "status")), label = wordsIn(c, "label");
      const auto bending = numberIn(partIn(c, "bending"), "ratio"), shear = numberIn(partIn(c, "shear"), "ratio");
      const double here = std::max(bending.value_or(0), shear.value_or(0));
      most = std::max(most, here);
      for (const auto& [what, ratio] : {std::pair<const char*, std::optional<double>>{"曲げ", bending}, {"梁のせん断", shear}})
        // (a case is over by one of the two: the other is not)
        to.find(m, what, label, "", ratio, status != "over" || !ratio ? status : *ratio > 1 + 1e-9 || *ratio >= here ? "over" : "within");
      for (const auto& t : linesIn(c, "missing")) to.lacks(&m, t);
    }
    const json& sag = partIn(row, "deflection");
    if (const std::string status = wordsIn(sag, "status"); !status.empty() && status != "not_needed") to.find(m, "たわみ", "長期・常時", "", numberIn(sag, "ratio"), status);
    if (most <= 0) to.lacks(&m, "載る荷重が 0 です（上の屋根・床がモデルに無いか、荷重が未入力）");
    for (const auto& t : linesIn(row, "missing")) to.lacks(&m, t);
    if (statusOf(wordsIn(row, "status")) == "not_evaluated" && m.missing.empty()) to.lacks(&m, wordsIn(row, "reason").empty() ? "「柱・梁の断面」が未評価です" : wordsIn(row, "reason"));
  }
}
// 梁の欠き取り・仕口・たわみ (BeamDetailCheck.h): span by span.
void readBeamDetails(const json& j, Gather& to) {
  for (const auto& row : listIn(j, "beams")) {
    MemberResult& m = to.member(row);
    const bool several = listIn(row, "spans").size() > 1;
    bool told = false;
    for (const auto& span : listIn(row, "spans")) {
      const std::string at = several ? std::to_string(static_cast<int>(numberIn(span, "index").value_or(0))) + " 番目の間" : "";
      // Lane structbase2: what a joint takes and the beam's own shear (with the walls on it) are two forces: two names.
      for (const auto& [kind, name, own] : {std::tuple<const char*, const char*, bool>{"bending", "曲げ（欠き取り・壁）", false}, {"shear", "仕口が受ける力", false}, {"shear", "梁のせん断（壁が載る時）", true}, {"deflection", "たわみ", false}}) {
        const json* worst = nullptr;
        for (const auto& c : listIn(span, "checks"))
          if (wordsIn(c, "what") == kind && (wordsIn(c, "name") == "梁のせん断") == own && numberIn(c, "ratio") && (!worst || *numberIn(c, "ratio") > *numberIn(*worst, "ratio") || (*numberIn(c, "ratio") == *numberIn(*worst, "ratio") && wordsIn(c, "status") == "over"))) worst = &c;
        if (worst) to.find(m, name, wordsIn(*worst, "label"), at, numberIn(*worst, "ratio"), wordsIn(*worst, "status"), wordsIn(*worst, "why")), told = true;
      }
      for (const auto& t : linesIn(span, "missing")) to.lacks(&m, t), told = true;
    }
    if (!told || (statusOf(wordsIn(row, "status")) == "not_evaluated" && linesIn(row, "missing").empty() && m.missing.empty())) to.lacks(&m, "「梁の欠き取り・仕口・たわみ」が未評価です");
    for (const auto& t : linesIn(row, "missing")) to.lacks(&m, t);
  }
}
// 耐風梁と横架材の軸力 (WindBeamCheck.h): only the beams the wind or a 構面 pushes have a row; what it could not tell of the others is everyone's.
void readBeamWind(const json& j, Gather& to) {
  std::vector<std::string> told;
  for (const auto& [key, of] : {std::pair<const char*, const char*>{"beams", "面外の風："}, {"axial", ""}, {"columns", nullptr}})
    for (const auto& row : listIn(j, key)) {
      for (const auto& t : linesIn(row, "missing")) once(told, t);
      if (!of) continue;  // (the columns': only what they lack is not the beams')
      MemberResult& m = to.member(row);
      for (const auto& c : listIn(row, "checks"))
        if (!(partIn(c, "reference").is_boolean() && partIn(c, "reference").get<bool>())) to.find(m, of + wordsIn(c, "label"), "短期", wordsIn(c, "where"), numberIn(c, "ratio"), wordsIn(c, "status"));
      for (const auto& t : linesIn(row, "missing")) to.lacks(&m, t);
      if (statusOf(wordsIn(row, "status")) == "not_evaluated" && linesIn(row, "missing").empty()) to.lacks(&m, "「耐風梁・外周の柱・梁の軸力」が未評価です");
    }
  for (const auto& t : linesIn(j, "missing"))
    if (std::find(told.begin(), told.end(), t) == told.end()) to.lacksAtTop(j, t);
}

// ---- 柱 (lane structview2)

// "member:column/0/8/1@1" -> "column/0/8/1", as the 土台's chapter names it.
std::string frameKeyOf(std::string key) {
  if (begins(key, "member:")) key.erase(0, 7);
  return key.substr(0, key.find('@'));
}
// 柱の軸力と座屈 (PostCheck.h): a row per column and storey (a 通し柱: one object, several rows), and what is under its foot.
void readPostColumns(const json& j, Gather& to) {
  std::vector<std::string> told;
  std::map<std::string, std::set<std::string>> storeys;  // by the object: a 通し柱 is in more than one
  for (const auto& row : listIn(j, "columns")) storeys[wordsIn(row, "id")].insert(storeyWords(row));
  const auto cases = [&](MemberResult& m, const json& row, bool foot) {
    const std::string at = storeys[wordsIn(row, "id")].size() > 1 ? storeyWords(row) : "";
    for (const auto& c : listIn(row, "cases")) {
      const std::string kind = wordsIn(c, "case");
      if (wordsIn(c, "status") == "not_needed") continue;  // lane structfig1: pulled there, and the 引抜き's chapters look at it
      const bool pulled = wordsIn(c, "kind") == "tension";
      to.find(m, foot ? "柱脚のめり込み" : pulled ? (begins(kind, "face_wind") ? "引張り＋面外の風の曲げ" : "引張り（圧縮の検定は無し）") : begins(kind, "face_wind") ? "圧縮＋面外の風の曲げ" : kind == "slenderness" ? "有効細長比" : "圧縮（座屈）", kind == "slenderness" ? "" : wordsIn(c, "label"), at,
              numberIn(c, "ratio"), wordsIn(c, "status"));
      for (const auto& t : linesIn(c, "missing")) to.lacks(&m, t), once(told, t);
    }
    for (const auto& t : linesIn(row, "missing")) to.lacks(&m, t), once(told, t);
    if (listIn(row, "cases").empty()) to.lacks(&m, "「柱の軸力と座屈」が未評価です");
  };
  for (const auto& row : listIn(j, "columns")) {
    MemberResult& m = to.member(row);
    const auto& in = storeys[wordsIn(row, "id")];
    m.storey = in.size() < 2 ? *in.begin() : *in.begin() + "〜" + *in.rbegin();
    // 「1 階 通し柱（X 0・Y 0）」: the storey and the name are told beside it
    const std::string open = "（", shut = "）";
    if (const auto at = m.place.find(open); at != std::string::npos && m.place.size() > at + open.size() + shut.size() && m.place.compare(m.place.size() - shut.size(), shut.size(), shut) == 0)
      m.place = m.place.substr(at + open.size(), m.place.size() - shut.size() - at - open.size());
    to.name(wordsIn(row, "key"), m), to.name(frameKeyOf(wordsIn(row, "key")), m);
    cases(m, row, false);
  }
  for (const auto& row : listIn(j, "bearings"))
    if (MemberResult* m = to.named(wordsIn(row, "key"))) cases(*m, row, true);
  lacksOfNobody(j, told, to);
}
// 柱・梁の断面 (MemberCheck.h) looks at the same forces again. Two things it says of itself that nobody can type, because another chapter works them
// out: 圧縮 with 曲げ together (「柱の軸力と座屈」, with the wind on its face) and a column that is pulled (「柱頭・柱脚と筋かい端部」); the 計算書
// too has this chapter as a second look only (StructuralReportLanes.cpp). Not left out where the person typed forces here that are not that chapter's.
void readColumnSections(const json& j, Gather& to) {
  int given = 0;
  for (const auto& l : listIn(j, "links")) given += countIn(l, "given");
  const auto elsewhere = [&](const std::string& t) { return given == 0 && (begins(t, "圧縮と曲げが同時に働く時") || begins(t, "柱に引張（引抜き")); };
  std::vector<std::string> told;
  for (const auto& row : listIn(j, "members")) {
    for (const auto& t : linesIn(row, "missing")) once(told, t);
    if (wordsIn(row, "group") != "column") continue;
    MemberResult& m = to.member(row);
    if (m.storey.size() < 2) m.storey = storeyWords(row);
    if (m.section.empty()) m.section = sizeWords(partIn(row, "section"));
    bool over = false;
    for (const auto& c : listIn(row, "cases")) {
      bool open = false;
      for (const auto& t : linesIn(c, "missing"))
        if (!elsewhere(t)) to.lacks(&m, t), open = true;
      const std::string word = wordsIn(c, "status");
      std::vector<std::pair<std::string, std::optional<double>>> parts;
      for (const auto& [key, what] : {std::pair<const char*, const char*>{"compression", "圧縮（座屈）"}, {"bending", "曲げ"}, {"shear", "せん断"}}) parts.push_back({what, numberIn(partIn(c, key), "ratio")});
      const bool worked = word == "not_evaluated" && !open && !linesIn(c, "missing").empty() && std::all_of(parts.begin(), parts.end(), [](const auto& p) { return p.second.has_value(); });
      split(to, m, parts, wordsIn(c, "label"), "", worked ? "within" : word, "断面");
      over = over || word == "over";
    }
    if (wordsIn(row, "status") == "over" && !over) to.find(m, "有効細長比（150 以下）", "", "", std::nullopt, "over");
    if (listIn(row, "cases").empty()) to.lacks(&m, wordsIn(row, "reason").empty() ? "「柱・梁の断面」が未評価です" : wordsIn(row, "reason"));
  }
}
// 外周の柱 (WindBeamCheck.h): the wind on the wall: the shear and the たわみ. What this chapter lacks of its beams is not the columns'.
void readColumnWind(const json& j, Gather& to) {
  for (const auto& row : listIn(j, "columns")) {
    MemberResult& m = to.member(row);
    for (const auto& c : listIn(row, "checks"))
      if (!(partIn(c, "reference").is_boolean() && partIn(c, "reference").get<bool>())) to.find(m, "面外の風：" + wordsIn(c, "label"), "短期", wordsIn(c, "where"), numberIn(c, "ratio"), wordsIn(c, "status"));
    for (const auto& t : linesIn(row, "missing")) to.lacks(&m, t);
    if (statusOf(wordsIn(row, "status")) == "not_evaluated" && linesIn(row, "missing").empty()) to.lacks(&m, "「耐風梁・外周の柱・梁の軸力」が未評価です");
  }
  for (const auto& t : linesIn(j, "missing"))  // lane structfig1: a beam nobody said the wind is on or not, and the 通し柱 it would lean on
    if (!listIn(partIn(j, "missing_of"), t.c_str()).empty()) to.lacksAtTop(j, t);
}
// One column's 柱頭・柱脚 (JointCheck.h), put on `m`.
void readEnds(const json& column, MemberResult& m, const std::string& where, Gather& to) {
  for (const auto& [end, what] : {std::pair<const char*, const char*>{"head", "柱頭の引抜き"}, {"foot", "柱脚の引抜き"}}) {
    const json& e = partIn(partIn(column, "ends"), end);
    const std::string status = wordsIn(e, "status");
    if (status == "none") continue;  // a 通し柱 has no joint there
    auto ratio = numberIn(e, "ratio");
    if (const auto both = numberIn(partIn(e, "combined"), "value")) ratio = std::max(ratio.value_or(0), *both);  // with the 筋かい's push sideways
    // lane structfig1: with the walls' push and, apart, the vertical loads that lift the column by themselves
    to.find(m, what, "短期", where, ratio, wordsIn(e, "short_status").empty() ? status : wordsIn(e, "short_status"));
    for (const auto& v : listIn(e, "vertical")) to.find(m, what, wordsIn(v, "label"), where, numberIn(v, "ratio"), wordsIn(v, "status"));
    for (const auto& t : linesIn(e, "missing")) {  // (lane structcalc1: what to give, and what the calculation asks of it)
      const std::string need = wordsIn(e, "needed_mark");
      to.lacks(&m, t + (t.find("記号") != std::string::npos && !need.empty() ? "：計算では " + need + " より上が要ります" : ""));
    }
    if (statusOf(status) == "not_evaluated" && linesIn(e, "missing").empty()) to.lacks(&m, "「柱頭・柱脚と筋かい端部」が未評価です");
  }
  for (const auto& t : linesIn(column, "blocked")) to.lacks(&m, t);
}
std::string columnKey(const json& row) { return "member:" + wordsIn(row, "column") + "@" + std::to_string(countIn(row, "storey")); }
void readColumnJoints(const json& j, Gather& to) {
  if (!j.contains("columns") || !j.contains("columns_without_wall")) return;  // (not begun: what it lacks is everyone's)
  std::set<const MemberResult*> seen;
  for (const auto& row : listIn(j, "columns"))
    if (MemberResult* m = to.named(columnKey(row))) readEnds(row, *m, m->storey.find("〜") == std::string::npos ? "" : storeyWords(row), to), seen.insert(m);
  if (listIn(j, "columns").empty()) return;
  for (const auto& row : listIn(j, "columns_without_wall"))
    if (const MemberResult* m = to.named(columnKey(row))) seen.insert(m);  // no wall at it or over it: nothing pulls it
  for (auto& m : to.all)
    if (!seen.count(&m)) to.lacks(&m, "「" + structuralChapterTitle("joints") + "」に、この柱がありません");
}
// 土台とアンカーボルト (SillCheck.h, lane structcalc1): what holds a pulled 柱脚 down. A column is not 以内 while that is open.
void readColumnAnchors(const json& j, Gather& to) {
  for (const auto& [list, column, name] : {std::tuple<const char*, const char*, const char*>{"columns", "key", "柱の下の土台"}, {"anchors", "column", "アンカーボルト"}})
    for (const auto& row : listIn(j, list)) {
      const std::string status = wordsIn(row, "status");
      MemberResult* m = to.named(frameKeyOf(wordsIn(row, column)));
      if (status == "not_needed" || !m) continue;
      std::optional<double> most = numberIn(row, "ratio");
      for (const char* part : {"bending", "shear", "washer", "tension"})
        if (const auto v = numberIn(partIn(row, part), "ratio")) most = std::max(most.value_or(0), *v);
      // lane structfig1: with the walls' push and, apart, the vertical loads that lift the column by themselves
      const std::string pushed = wordsIn(row, "short_status").empty() ? status : wordsIn(row, "short_status");
      if (pushed != "not_needed") to.find(*m, name, "短期", wordsIn(row, "size"), most, pushed);
      for (const auto& v : listIn(row, "vertical")) to.find(*m, name, wordsIn(v, "label"), wordsIn(row, "size"), numberIn(v, "ratio"), wordsIn(v, "status"));
      for (const auto& t : linesIn(row, "missing")) to.lacks(m, t);
      if (linesIn(row, "missing").empty() && statusOf(status) == "not_evaluated") to.lacks(m, "「土台とアンカーボルト」が未評価です");
    }
}

// ---- 壁 (lane structview2)

// Which objects there are, as this file made them (modelJson): the wall and the foundation have no chapter that tells of an object.
void readModel(const json& j, Gather& to) { to.model = j; }
bool among(const std::string& kinds, const std::string& kind) { return kinds == "*" || kinds.find("," + kind + ",") != std::string::npos; }
// Parts of the frame that make one 耐力壁: its own 筋かい and 面材 (attribute bearing_wall); none of its own, the 筋かい, the panels and the 間柱 that
// stand on its line between its ends; none of those, the columns at its ends.
std::vector<ObjectId> partsOfWall(const json& wall, const json& model) {
  const std::string id = wordsIn(wall, "id"), floor = wordsIn(wall, "floor");
  const bool x = wordsIn(wall, "direction") == "X";
  const double line = numberIn(wall, "line_mm").value_or(0), from = numberIn(wall, "from_mm").value_or(0), to = numberIn(wall, "to_mm").value_or(0);
  std::vector<ObjectId> own, inside, ends;
  // The storey's height range: from its floor to the next floor above.
  const int storey = floorLevelStorey(floor + "FL");
  double low = -1e9, high = 1e9;
  bool known = false;
  for (const auto& l : listIn(model, "levels"))
    if (storey != 0 && countIn(l, "storey") == storey && (!known || *numberIn(l, "z") < low)) low = *numberIn(l, "z"), known = true;
  for (const auto& l : listIn(model, "levels"))
    if (known && countIn(l, "storey") > storey && *numberIn(l, "z") > low + 1) high = std::min(high, *numberIn(l, "z"));
  for (const auto& p : listIn(model, "parts")) {
    const std::string kind = wordsIn(p, "kind");
    if (!wordsIn(p, "wall").empty()) {
      if (wordsIn(p, "wall") == id) once(own, wordsIn(p, "id"));
      continue;
    }
    const auto box = listIn(p, "box");
    if (!known || box.size() != 6) continue;
    const auto mid = [&](int axis) { return (box[static_cast<std::size_t>(axis)].get<double>() + box[static_cast<std::size_t>(axis + 3)].get<double>()) / 2; };
    if (std::abs(mid(x ? 1 : 0) - line) > 60) continue;
    const double along = mid(x ? 0 : 1);
    if (kind == "column" || kind == "through_column") {
      // (a 通し柱 goes on above: it is at the end of the walls of both storeys)
      if (box[2].get<double>() < high - 100 && box[5].get<double>() > low + 1000 && (std::abs(along - from) <= 60 || std::abs(along - to) <= 60)) once(ends, wordsIn(p, "id"));
    } else if (mid(2) > low && mid(2) < high && along > from + 1 && along < to - 1) {
      once(inside, wordsIn(p, "id"));
    }
  }
  return !own.empty() ? own : !inside.empty() ? inside : ends;
}
// 鉛直構面と偏心 (WallLineCheck.h): the line a wall is on is what is compared, for the earthquake and for the wind; the 偏心率 of its direction.
void readWallLines(const json& j, Gather& to) {
  std::map<std::string, std::string> storeys;  // floor id -> its name
  for (const auto& s : listIn(j, "storeys")) storeys[wordsIn(s, "floor")] = wordsIn(s, "name");
  std::set<ObjectId> taken;
  to.walls = j;
  for (const auto& row : listIn(j, "walls")) {
    const std::string id = wordsIn(row, "id"), floor = wordsIn(row, "floor");
    const auto ratio = listIn(row, "ratio");
    char along[64], times[32] = "";
    std::snprintf(along, sizeof along, "%s %.0f〜%.0f", wordsIn(row, "direction") == "X" ? "X" : "Y", numberIn(row, "from_mm").value_or(0), numberIn(row, "to_mm").value_or(0));
    double most = 0;
    for (const auto& v : ratio)
      if (v.is_number()) most = std::max(most, v.get<double>());
    if (most > 0) std::snprintf(times, sizeof times, "倍率 %.2g", most);
    std::vector<ObjectId> parts = partsOfWall(row, to.model), ids;
    const bool found = !parts.empty();
    for (const auto& p : parts)
      if (taken.insert(p).second) ids.push_back(p);
    // (two walls on one another, or side by side with nothing but the column between them: the objects are the first's, the name its own)
    json as = {{"id", ids.empty() ? "wall:" + floor + "/" + id : ids.front()}, {"kind", "bearing_wall"}, {"name", (partIn(row, "semi") == json(true) ? "準耐力壁等 " : "耐力壁 ") + id},
               {"storey", storeys.count(floor) ? storeys[floor] : floor + "階"}, {"place", along}, {"section", times}};
    MemberResult& m = to.member(as);
    m.ids = ids.empty() ? parts : ids;
    to.name(floor + "/" + id, m);
    if (!found) to.lacks(&m, "モデルに、耐力壁 " + id + "（" + m.storey + "）の部材（筋かい・面材・間柱・両端の柱）が見つかりません");
    for (const auto& t : listIn(row, "reasons"))
      if (t.is_string()) to.find(m, "壁の耐力", "", t.get<std::string>(), std::nullopt, "not_evaluated");
  }
  for (const auto& s : listIn(j, "storeys"))
    for (const auto& dir : listIn(s, "directions"))
      for (const auto& line : listIn(dir, "lines"))
        for (const auto& w : listIn(line, "walls")) {
          MemberResult* m = w.is_string() ? to.named(wordsIn(s, "floor") + "/" + w.get<std::string>()) : nullptr;
          if (!m) continue;
          const std::string at = wordsIn(line, "name") + " 通り";
          if (!begins(m->place, wordsIn(line, "name") + " ")) m->place = at + "・" + m->place;
          for (const auto& [key, load] : {std::pair<const char*, const char*>{"earthquake_ratio", "短期・地震時"}, {"wind_ratio", "短期・暴風時"}}) {
            const auto v = numberIn(line, key);
            to.find(*m, "通りの壁のせん断", load, at, v, !v ? "not_evaluated" : *v > 1 + 1e-9 ? "over" : "within");
          }
          const std::string turn = wordsIn(dir, "eccentricity_status");
          const auto re = numberIn(dir, "eccentricity");
          // Lane structcalc1: over the chapter's limit, so that a storey over it is not hidden behind its lines' smaller ratios.
          char where[48] = "";
          if (re) std::snprintf(where, sizeof where, "%s 方向 %.2f", wordsIn(dir, "direction").c_str(), *re);
          to.find(*m, "階の偏心率（0.3 まで）", "", where, re ? std::optional<double>(*re / 0.3) : std::nullopt, turn == "within_with_torsion" ? "within" : turn.empty() ? "not_evaluated" : turn);
        }
  // 「1階 …」 is the walls' of that storey, the rest everyone's.
  for (const auto& t : linesIn(j, "missing")) {
    const auto at = std::find_if(storeys.begin(), storeys.end(), [&](const auto& s) { return !s.second.empty() && begins(t, s.second); });
    if (at == storeys.end()) {
      to.lacks(nullptr, t);
      continue;
    }
    MemberResult* only = nullptr;  // 「1階 の壁 S1：」
    for (auto& m : to.all)
      if (m.storey == at->second && begins(t, at->second + " の壁 " + m.name.substr(m.name.find(' ') + 1) + "：")) only = &m;
    for (auto& m : to.all)
      if (only ? &m == only : m.storey == at->second) to.lacks(&m, t);
  }
}
// 柱頭・柱脚と筋かい端部 (JointCheck.h): the columns at the two ends of a wall, and its own 筋かい.
void readWallJoints(const json& j, Gather& to) {
  if (!j.contains("columns") || !j.contains("storeys")) return;  // (not begun: what it lacks is everyone's)
  std::map<std::string, int> index;
  for (const auto& s : listIn(j, "storeys")) index[wordsIn(s, "id")] = countIn(s, "index");
  for (const auto& wall : listIn(to.walls, "walls")) {
    const std::string id = wordsIn(wall, "id"), floor = wordsIn(wall, "floor");
    MemberResult* m = to.named(floor + "/" + id);
    if (!m || !index.count(floor)) continue;
    const bool x = wordsIn(wall, "direction") == "X";
    const double line = numberIn(wall, "line_mm").value_or(0);
    for (const char* end : {"from_mm", "to_mm"}) {
      const double at = numberIn(wall, end).value_or(0);
      const json* there = nullptr;
      for (const auto& c : listIn(j, "columns")) {
        const auto p = listIn(c, "at");
        if (countIn(c, "storey") == index[floor] && p.size() == 2 && std::abs(p[x ? 0 : 1].get<double>() - at) <= 60 && std::abs(p[x ? 1 : 0].get<double>() - line) <= 60) there = &c;
      }
      char where[48];
      std::snprintf(where, sizeof where, "%s %.0f の柱", x ? "X" : "Y", at);
      if (there) readEnds(*there, *m, where, to);
      else to.lacks(m, m->storey + " の壁 " + id + "：端（" + where + "）の柱頭・柱脚の引抜きがありません（架構に柱があるか確かめます）");
    }
    for (const auto& b : listIn(j, "braces")) {
      if (wordsIn(b, "wall") != id || countIn(b, "storey") != index[floor]) continue;
      to.find(*m, "筋かい端部の引張り", "短期", "", numberIn(b, "ratio"), wordsIn(b, "status"));
      for (const auto& t : linesIn(b, "missing")) to.lacks(m, t);
    }
    // (a 通し柱 at both ends of an upper wall has no foot, and a wall of one storey a head: something is compared at least)
    if (!to.told(*m)) to.lacks(m, "「柱頭・柱脚と筋かい端部」に、" + m->storey + " の壁 " + id + " の両端の柱の結果がありません");
  }
}

// ---- 基礎 (lane structview2)

constexpr const char* kSlabs = ",foundation_slab,foundation_footing,";
constexpr const char* kConcrete = ",foundation_beam,foundation_slab,foundation_footing,";

// One 基礎 of the model is few objects: the 立上り one, the 底盤 one. So the 基礎梁 of a plan are one member (the finding says which of them), and
// the 底盤 one; the 土台 are a member each.
void readFoundation(const json& j, Gather& to) {
  to.model = j;
  if (listIn(j, "plans").empty()) to.lacks(nullptr, "モデルに基礎がありません（基礎を作ると、ここに結果が出ます）");
  const auto objects = [&](const std::string& plan, const std::string& kinds) {
    json ids = json::array();
    for (const auto& p : listIn(j, "parts"))
      if (wordsIn(p, "owner") == plan && among(kinds, wordsIn(p, "kind"))) ids.push_back(p.at("id"));
    return ids;
  };
  for (const auto& plan : listIn(j, "plans")) {
    const std::string id = wordsIn(plan, "id"), name = wordsIn(plan, "name");
    for (const auto& [kind, called, kinds] : {std::tuple<const char*, const char*, const char*>{"foundation_beam", "基礎梁（立上り）", ",foundation_stem,foundation_ground_beam,"},
                                              {"foundation_slab", "底盤", ",foundation_slab,foundation_edge_footing,"},
                                              {"foundation_footing", "布基礎の底盤", ",foundation_footing,"},
                                              {"foundation_pad", "独立基礎", ",foundation_pad,"},
                                              {"foundation_pile", "杭", ",foundation_pile,"}}) {
      const json ids = objects(id, kinds);
      if (ids.empty()) continue;
      MemberResult& m = to.member({{"ids", ids}, {"kind", kind}, {"name", called}, {"storey", "基礎"}, {"place", name}});
      to.name(std::string(kind) + "@" + id, m), to.name(std::string(kind) + "@" + name, m);
      if (std::string(kind) == "foundation_pad" || std::string(kind) == "foundation_pile") to.lacks(&m, std::string(called) + "の検定は、まだありません（べた基礎と布基礎だけを計算しています）");
    }
  }
}
MemberResult* ofPlan(const char* kind, const json& row, Gather& to) {
  MemberResult* m = to.named(std::string(kind) + "@" + wordsIn(row, "foundation"));
  return m ? m : to.named(std::string(kind) + "@" + wordsIn(row, "plan"));
}
// 地盤と材料の許容応力度 (FoundationGround.h): the mean pressure under the whole.
void readGround(const json& j, Gather& to) {
  const json& contact = partIn(j, "contact");
  for (auto& m : to.all) {
    if (!among(kSlabs, m.kind)) continue;
    for (const auto& [key, load] : {std::pair<const char*, const char*>{"long", "長期"}, {"short", "短期"}}) {
      const auto ratio = numberIn(partIn(contact, key), "ratio");
      to.find(m, "平均の接地圧", load, "", ratio, !ratio ? "not_evaluated" : *ratio > 1 + 1e-9 ? "over" : "within");
    }
  }
  for (const auto& t : linesIn(j, "missing")) to.lacks(nullptr, t);
}
// ---- lane structfig1: where the spans and the 区画 are, as the chapters tell them

using Loop = std::vector<std::array<double, 2>>;
// The top and the foot of what a member is made of: the objects' own boxes.
std::optional<std::pair<double, double>> heightsOf(const Gather& to, const MemberResult& m, const std::string& kinds) {
  std::optional<std::pair<double, double>> out;
  for (const auto& p : listIn(to.model, "parts"))
    if (const json& b = partIn(p, "box"); b.is_array() && b.size() == 6 && among(kinds, wordsIn(p, "kind")) && std::find(m.ids.begin(), m.ids.end(), wordsIn(p, "id")) != m.ids.end()) {
      const double low = b[2].get<double>(), high = b[5].get<double>();
      out = out ? std::pair<double, double>{std::min(out->first, low), std::max(out->second, high)} : std::pair<double, double>{low, high};
    }
  return out;
}
std::optional<std::array<double, 2>> pointIn(const json& j, const char* key) {
  const json& p = partIn(j, key);
  if (!p.is_array() || p.size() != 2 || !p[0].is_number() || !p[1].is_number()) return std::nullopt;
  return std::array<double, 2>{p[0].get<double>(), p[1].get<double>()};
}
// `wide` across the line from a to b, between two places along it (mm).
Loop strip(const std::array<double, 2>& a, const std::array<double, 2>& b, double from, double to, double wide) {
  const double l = std::hypot(b[0] - a[0], b[1] - a[1]), ux = (b[0] - a[0]) / l, uy = (b[1] - a[1]) / l, h = wide / 2;
  const auto at = [&](double along, double across) { return std::array<double, 2>{a[0] + ux * along - uy * across, a[1] + uy * along + ux * across}; };
  return {at(from, -h), at(to, -h), at(to, h), at(from, h)};
}
// The loop drawn in by `by`, so that two 区画 beside each other are told apart. As it is where that would turn it inside out.
Loop drawnIn(Loop in, double by) {
  const auto area = [](const Loop& l) {
    double twice = 0;
    for (std::size_t k = 0; k < l.size(); ++k) twice += l[k][0] * l[(k + 1) % l.size()][1] - l[(k + 1) % l.size()][0] * l[k][1];
    return twice / 2;
  };
  for (std::size_t k = 0; k < in.size() && in.size() > 3;) {  // (a point on a straight side has no corner to move)
    const auto &p = in[(k + in.size() - 1) % in.size()], &q = in[k], &r = in[(k + 1) % in.size()];
    const double cross = (q[0] - p[0]) * (r[1] - q[1]) - (q[1] - p[1]) * (r[0] - q[0]);
    if (std::abs(cross) < 1e-6 * (std::hypot(q[0] - p[0], q[1] - p[1]) * std::hypot(r[0] - q[0], r[1] - q[1]) + 1)) in.erase(in.begin() + static_cast<std::ptrdiff_t>(k)), k = 0;
    else ++k;
  }
  if (in.size() < 3) return in;
  const double turn = area(in) > 0 ? 1 : -1;
  Loop out;
  for (std::size_t k = 0; k < in.size(); ++k) {
    const auto &p = in[(k + in.size() - 1) % in.size()], &q = in[k], &r = in[(k + 1) % in.size()];
    const double l1 = std::hypot(q[0] - p[0], q[1] - p[1]), l2 = std::hypot(r[0] - q[0], r[1] - q[1]);
    const double ax = (q[0] - p[0]) / l1, ay = (q[1] - p[1]) / l1, bx = (r[0] - q[0]) / l2, by2 = (r[1] - q[1]) / l2, cross = ax * by2 - ay * bx;
    // both sides moved in along their normals: where they meet
    const double d = by * turn / cross;
    out.push_back({q[0] + (bx - ax) * d, q[1] + (by2 - ay) * d});
  }
  return area(out) * turn > 0.2 * std::abs(area(in)) ? out : in;
}
// A 基礎梁 between two crossings: as high and as wide as its section, lower at its 人通口.
std::vector<MemberPart::Prism> beamPrisms(const json& row, double top) {
  const auto a = pointIn(row, "start"), b = pointIn(row, "end");
  const auto wide = numberIn(partIn(row, "section"), "b_mm"), deep = numberIn(partIn(row, "section"), "depth_mm");
  std::vector<MemberPart::Prism> out;
  if (!a || !b || !wide || !deep) return out;
  const double l = std::hypot((*b)[0] - (*a)[0], (*b)[1] - (*a)[1]);
  if (l < 1) return out;
  const double in = l > 2 * *wide ? *wide / 2 : 0;  // up to the crossing one's side
  std::vector<std::array<double, 3>> low;            // from, to, what is left of the depth
  for (const auto& o : listIn(row, "openings"))
    if (const auto from = numberIn(o, "from_m"), to = numberIn(o, "to_m"), left = numberIn(o, "depth_mm"); from && to && left) low.push_back({std::clamp(*from * 1000, in, l - in), std::clamp(*to * 1000, in, l - in), std::min(*left, *deep)});
  std::sort(low.begin(), low.end());
  double at = in;
  const auto put = [&](double from, double to, double depth) {
    if (to - from > 1 && depth > 1) out.push_back({{strip(*a, *b, from, to, *wide)}, top - *deep, top - *deep + depth});
  };
  for (const auto& [from, to, left] : low) put(at, from, *deep), put(std::max(at, from), to, left), at = std::max(at, to);
  put(at, l - in, *deep);
  return out;
}
constexpr const char* kStems = ",foundation_stem,foundation_ground_beam,";

// 接地圧と転倒 (FoundationPressure.h).
void readPressure(const json& j, Gather& to) {
  for (const auto& r : listIn(j, "regions"))
    if (MemberResult* m = ofPlan("foundation_slab", r, to) ? ofPlan("foundation_slab", r, to) : ofPlan("foundation_footing", r, to)) {
      const std::string where = "区画 " + wordsIn(r, "name");
      to.partOf(*m, where);
      auto& part = m->parts[static_cast<std::size_t>(to.part)];
      part.wide = m->kind == "foundation_footing";  // (its 底盤 are along the beams)
      if (const auto z = heightsOf(to, *m, kSlabs)) {
        MemberPart::Prism plate;
        for (const auto& loop : listIn(r, "outline")) {
          Loop points;
          for (const auto& p : loop)
            if (p.is_array() && p.size() == 2) points.push_back({p[0].get<double>(), p[1].get<double>()});
          if (points.size() > 2) plate.loops.push_back(plate.loops.empty() ? drawnIn(points, 90) : points);
        }
        plate.high = z->second, plate.low = z->second - std::min(numberIn(r, "slab_mm").value_or(150), z->second - z->first);
        if (!plate.loops.empty() && plate.high > plate.low + 1) part.prisms.push_back(std::move(plate));
      }
      to.find(*m, "長期の接地圧", "長期", where, numberIn(r, "ratio"), wordsIn(r, "status"));
      to.partOf(*m, "");
    }
  for (auto& m : to.all) {
    if (!among(kSlabs, m.kind) || listIn(j, "regions").empty()) continue;
    if (const json& snow = partIn(j, "snow"); snow.is_object()) {  // lane structfig1: G + P + S
      to.find(m, "積雪時の接地圧（いちばん大きい区画）", "短期・積雪時", "", numberIn(snow, "ratio"), wordsIn(snow, "status"));
      if (const json& tilt = partIn(snow, "whole"); tilt.is_object()) to.find(m, "底盤全体の接地圧（重心のずれ）", "短期・積雪時", "", numberIn(tilt, "ratio"), wordsIn(tilt, "status"));
    }
    if (const json& whole = partIn(j, "whole_long"); whole.is_object()) to.find(m, "底盤全体の接地圧（重心のずれ）", "長期", "", numberIn(whole, "ratio"), wordsIn(whole, "status"));
    for (const auto& o : listIn(j, "overturning"))
      to.find(m, partIn(o, "turns") == json(true) ? "転倒（重さだけでは止められない）" : "端の接地圧と転倒", wordsIn(o, "cause") == "wind" ? "短期・暴風時" : "短期・地震時", wordsIn(o, "direction") + " 方向", numberIn(o, partIn(o, "turns") == json(true) ? "turn_ratio" : "ratio"),
              wordsIn(o, "status"));
  }
  for (const auto& t : linesIn(j, "missing")) to.lacks(nullptr, t);
}
// 基礎梁と底盤 (FoundationBeam.h).
void readFoundationBeams(const json& j, Gather& to) {
  std::vector<std::string> told;
  std::string premise;  // lane structfig1: the reading a beam's ratios stand on
  const auto checks = [&](MemberResult& m, const json& row, const std::string& where) {
    for (const auto& c : listIn(row, "checks")) {
      // 「長期 曲げ（上端主筋）」: the load comes first in its name
      std::string what = wordsIn(c, "name"), load = "長期";
      for (const char* head : {"長期 ", "短期 "})
        if (begins(what, head)) load = std::string(head).substr(0, std::string(head).size() - 1), what = what.substr(std::string(head).size());
      to.find(m, what, load, where, numberIn(c, "ratio"), wordsIn(c, "status"), premise);
      for (const auto& t : linesIn(c, "missing")) to.lacks(&m, t), once(told, t);
    }
    for (const auto& t : linesIn(row, "missing")) to.lacks(&m, t), once(told, t);
    if (listIn(row, "checks").empty() || (statusOf(wordsIn(row, "status")) == "not_evaluated" && m.missing.empty())) to.lacks(&m, where + "：「基礎梁と底盤」が未評価です");
  };
  for (const auto& row : listIn(j, "beams"))
    if (MemberResult* m = ofPlan("foundation_beam", row, to)) {
      const std::string where = wordsIn(row, "name");
      premise = wordsIn(row, "premise");
      to.partOf(*m, where);
      if (const auto z = heightsOf(to, *m, kStems)) {
        auto& prisms = m->parts[static_cast<std::size_t>(to.part)].prisms;
        for (auto& p : beamPrisms(row, z->second)) prisms.push_back(std::move(p));
      }
      checks(*m, row, where);
      for (const auto& o : listIn(row, "openings")) checks(*m, o, where + " の" + wordsIn(o, "name"));
      to.partOf(*m, "");
    }
  premise.clear();
  for (const auto& [key, kind] : {std::pair<const char*, const char*>{"slabs", "foundation_slab"}, {"footings", "foundation_footing"}})
    for (const auto& row : listIn(j, key))
      if (MemberResult* m = ofPlan(kind, row, to)) {
        const std::string where = (std::string(key) == "slabs" ? "区画 " : "") + wordsIn(row, "name");
        to.partOf(*m, where);
        if (std::string(key) == "footings")  // along its beam
          for (const auto& b : listIn(j, "beams"))
            if (partIn(b, "number") == partIn(row, "beam") && wordsIn(b, "plan") == wordsIn(row, "plan"))
              if (const auto a = pointIn(b, "start"), e = pointIn(b, "end"); a && e && *a != *e)
                if (const auto z = heightsOf(to, *m, kSlabs), wide = std::optional<std::pair<double, double>>({numberIn(row, "width_mm").value_or(0), numberIn(row, "thickness_mm").value_or(0)}); z && wide->first > 1)
                  m->parts[static_cast<std::size_t>(to.part)].prisms.push_back({{strip(*a, *e, 0, std::hypot((*e)[0] - (*a)[0], (*e)[1] - (*a)[1]), wide->first)}, z->first, z->first + (wide->second > 1 ? std::min(wide->second, z->second - z->first) : z->second - z->first)});
        checks(*m, row, where);
        to.partOf(*m, "");
      }
  for (const auto& t : linesIn(j, "missing")) {
    if (std::find(told.begin(), told.end(), t) != told.end()) continue;
    if (t.find("底盤") == std::string::npos || !begins(t, "区画 ")) to.lacks(nullptr, t);
    else
      for (auto& m : to.all)
        if (m.kind == "foundation_slab") {
          for (const auto& p : m.parts)
            if (begins(t, p.name)) to.part = static_cast<int>(&p - m.parts.data());  // (said of one 区画)
          to.lacks(&m, t);
          to.part = -1;
        }
  }
}
// 土台: the member of an object of the model.
MemberResult* sillOf(const std::string& id, Gather& to) {
  for (const auto& p : listIn(to.model, "parts"))
    if (wordsIn(p, "id") == id && wordsIn(p, "kind") == "sill") {
      MemberResult& m = to.member({{"id", id}, {"kind", "sill"}, {"name", "土台"}, {"storey", "基礎"}, {"place", wordsIn(p, "place")}});
      return &m;
    }
  return nullptr;
}
// 柱の軸力と座屈's めり込み under a column's foot (PostCheck.h): on the 土台 it stands on.
void readSillBearings(const json& j, Gather& to) {
  for (const auto& row : listIn(j, "bearings")) {
    if (wordsIn(row, "on") != "sill") continue;
    MemberResult* m = sillOf(wordsIn(row, "on_id"), to);
    if (!m) continue;
    for (const auto& c : listIn(row, "cases")) {
      to.find(*m, "柱の下のめり込み", wordsIn(c, "label"), wordsIn(row, "place"), numberIn(c, "ratio"), wordsIn(c, "status"));
      for (const auto& t : linesIn(c, "missing")) to.lacks(m, t);
    }
    for (const auto& t : linesIn(row, "missing")) to.lacks(m, t);
    if (listIn(row, "cases").empty()) to.lacks(m, "「柱の軸力と座屈」が未評価です");
  }
}
// 土台とアンカーボルト (SillCheck.h).
void readSills(const json& j, Gather& to) {
  std::vector<std::string> told;
  std::map<std::string, std::string> under;  // column key -> its 土台
  const auto waits = [&](MemberResult& m, const json& row) {
    for (const auto& t : linesIn(row, "missing")) to.lacks(&m, t), once(told, t);
    if (statusOf(wordsIn(row, "status")) == "not_evaluated" && wordsIn(row, "status") != "not_needed" && linesIn(row, "missing").empty()) to.lacks(&m, "「土台とアンカーボルト」が未評価です");
  };
  for (const auto& row : listIn(j, "columns")) {
    under[wordsIn(row, "key")] = wordsIn(row, "sill");
    if (wordsIn(row, "status") == "not_needed") continue;
    if (MemberResult* m = sillOf(wordsIn(row, "sill"), to)) {
      split(to, *m, {{"土台の曲げ", numberIn(partIn(row, "bending"), "ratio")}, {"土台のせん断", numberIn(partIn(row, "shear"), "ratio")}}, "短期", "柱 " + wordsIn(row, "place"), wordsIn(row, "status"), "柱の引抜きを受ける土台");
      waits(*m, row);
    }
  }
  for (const auto& row : listIn(j, "anchors")) {
    const std::string status = wordsIn(row, "status"), bolt = wordsIn(row, "id"), at = wordsIn(row, "size") + " " + wordsIn(row, "place");
    if (status == "not_needed") continue;
    const auto put = [&](MemberResult& m) {
      split(to, m, {{"アンカーボルトの引抜き", numberIn(row, "ratio")}, {"座金のめり込み", numberIn(partIn(row, "washer"), "ratio")}}, "短期", at, status, "アンカーボルト");
      waits(m, row);
    };
    // A bolt of the model is a member of its own; the 引き寄せ金物's, which the model does not have, is told on the 土台 under its column.
    if (!bolt.empty()) put(to.member({{"id", bolt}, {"kind", "anchor_bolt"}, {"name", "アンカーボルト"}, {"storey", "基礎"}, {"place", wordsIn(row, "place")}, {"section", wordsIn(row, "size")}}));
    if (MemberResult* m = sillOf(under[wordsIn(row, "column")], to)) put(*m);
  }
  for (const auto& row : listIn(j, "lines"))
    for (const auto& p : listIn(to.model, "parts")) {
      const auto box = listIn(p, "box");
      if (wordsIn(p, "kind") != "sill" || box.size() != 6 || wordsIn(row, "status") == "not_needed") continue;
      const bool x = wordsIn(row, "direction") == "X";
      const auto of = [&](std::size_t i) { return box[i].get<double>(); };
      if ((of(3) - of(0) > of(4) - of(1)) != x || std::abs((x ? of(1) + of(4) : of(0) + of(3)) / 2 - numberIn(row, "offset_mm").value_or(1e12)) > 60) continue;
      if (MemberResult* m = sillOf(wordsIn(p, "id"), to)) {
        to.find(*m, "アンカーボルトのせん断", "短期", wordsIn(row, "name"), numberIn(row, "ratio"), wordsIn(row, "status"));
        waits(*m, row);
      }
    }
  lacksOfNobody(j, told, to);
}

struct Reader {
  const char* chapter;
  void (*read)(const json&, Gather&);
  const char* kinds = "*";  // the members that must be told of by it (their kinds, one after another; "*": every one, "": none): else 未評価
  const char* about = "*";  // the members that wait when it could not be begun
};
const char* const kModel = "model";  // not a chapter: which objects stand where (modelJson below)
struct GroupReaders {
  const char* id;
  const char* title;
  std::vector<Reader> readers;
  const char* without = "";  // what its 以内 does not speak of
};
const std::vector<GroupReaders>& groups() {
  static const std::vector<GroupReaders> all = {
      {"beam", "梁", {{"members", readBeamSections}, {"beam_details", readBeamDetails}, {"wind_beams", readBeamWind, ""}}},
      {"column", "柱", {{"posts", readPostColumns}, {"joints", readColumnJoints, ""}, {"members", readColumnSections}, {"sill", readColumnAnchors, ""}, {"wind_beams", readColumnWind, ""}}},
      {"wall", "壁（耐力壁）", {{kModel, readModel, "", ""}, {"wall_lines", readWallLines}, {"joints", readWallJoints}},
       "通りのアンカーボルトのせん断（章「土台とアンカーボルト」）と水平構面は、ここの答えに入っていません"},
      {"foundation", "基礎", {{kModel, readFoundation, "", ""}, {"ground", readGround, kSlabs, kSlabs}, {"pressure", readPressure, kSlabs, kSlabs},
                             {"foundation_beams", readFoundationBeams, kConcrete, kConcrete}, {"posts", readSillBearings, "", ",sill,"}, {"sill", readSills, "", ",sill,anchor_bolt,"}}},
  };
  return all;
}

const char* kNotice = "参考値です（構造計算書ではありません。建築基準法への適合・建物の安全の判定ではありません）。「未評価」は、入力が足りず、まだ言えない所です。";

int rankOf(const std::string& status) { return status == "over" ? 0 : status == "not_evaluated" ? 1 : 2; }

std::string placeOf(const MemberFinding& f) {
  std::string out = f.load;
  if (!f.where.empty()) out += (out.empty() ? "" : "・") + f.where;
  return f.what + (out.empty() ? "" : "（" + out + "）");
}

// 「前の章「…」が未評価（足りない物：…）」 is typed in the chapter it names.
std::string typedIn(const std::string& text, const std::string& chapter) {
  std::size_t first = std::string::npos;
  std::string out = chapter;
  if (text.find("前の章「") == std::string::npos) return out;  // (「1階：地震力…。前の章「重さと地震力」が未評価」 too)
  for (const auto& id : structuralChapters())
    if (const auto at = text.find("「" + structuralChapterTitle(id) + "」"); at < first) first = at, out = id;
  return out;
}
// Lane structview2: what a chapter asks for in its own words though a chapter before it works it out: that chapter, when it is the one that could
// not (its link gives none). "" : a person types it.
std::string workedIn(const std::string& text, const std::string& chapter, const std::function<std::string(const std::string&)>& answer) {
  static const struct {
    const char *chapter, *says, *from;
  } known[] = {{"posts", "時に壁が柱へ入れる圧縮（", "joints"}, {"posts", "速度圧 q（", "wind"}, {"members", "による柱の力が未入力です", "posts"}, {"wind_beams", "速度圧 q（", "wind"},
               {"joints", "柱の長期の軸力 Nw（", "posts"}, {"joints", "階ごとの検定比（", "wall_lines"}, {"pressure", "の地震の層せん断力", "seismic"}, {"pressure", "の風の層せん断力", "wind"}, {"pressure", "地盤の許容応力度（地盤と材料", "ground"},
               {"foundation_beams", " の接地圧", "pressure"}, {"foundation_beams", "短期の端の接地圧（", "pressure"}, {"sill", "柱脚の引抜き力（", "joints"}, {"sill", "通りの鉛直構面の短期許容せん断耐力", "wall_lines"}};
  for (const auto& k : known) {
    if (chapter != k.chapter || text.find(k.says) == std::string::npos) continue;
    const json j = json::parse(answer(chapter), nullptr, false);
    for (const auto& l : listIn(j, "links"))
      if (wordsIn(l, "from") == k.from && countIn(l, "none") > 0) return k.from;
  }
  return {};
}
// kModel: the objects a wall or a foundation is shown by, with their boxes (mm).
std::string modelJson(const Document& d) {
  json levels = json::array(), parts = json::array(), plans = json::array();
  const auto of = [](const Object& o, const char* key) {
    const auto it = o.attributes.find(key);
    return it == o.attributes.end() ? std::string() : it->second;
  };
  for (const auto& l : d.settings().levels)
    if (const int storey = floorLevelStorey(l.name)) levels.push_back({{"name", l.name}, {"storey", storey}, {"z", l.elevation}});
  static const std::set<std::string> frame{"brace", "wall_panel", "stud", "column", "through_column", "sill"};
  for (const auto& o : d.objects()) {
    const std::string kind = of(o, "kind"), owner = of(o, "foundation_owner"), wall = of(o, "bearing_wall");
    if (kind == "foundation_plan") plans.push_back({{"id", o.id}, {"name", o.name}});
    if (owner.empty() && wall.empty() && !frame.count(kind)) continue;
    json p = {{"id", o.id}, {"kind", kind}, {"owner", owner}, {"wall", wall}};
    if (const Bnd_Box b = construction::lineBounds(d, o); !b.IsVoid()) {  // (the line it belongs to, not where its face was set to)
      const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax();
      p["box"] = {lo.X(), lo.Y(), lo.Z(), hi.X(), hi.Y(), hi.Z()};
      if (kind == "sill") {
        const bool x = hi.X() - lo.X() > hi.Y() - lo.Y();
        char along[64];
        std::snprintf(along, sizeof along, " 通り・%s %.0f〜%.0f", x ? "X" : "Y", x ? lo.X() : lo.Y(), x ? hi.X() : hi.Y());
        p["place"] = placeOnGrid(d, !x, x ? (lo.Y() + hi.Y()) / 2 : (lo.X() + hi.X()) / 2) + along;
      }
    }
    parts.push_back(std::move(p));
  }
  return json{{"levels", levels}, {"parts", parts}, {"plans", plans}}.dump();
}
}  // namespace

const MemberResult* MemberResults::find(const ObjectId& object) const {
  for (const auto& m : members)
    if (m.id == object) return &m;
  for (const auto& m : members)
    if (std::find(m.ids.begin(), m.ids.end(), object) != m.ids.end()) return &m;
  return nullptr;
}

const MemberResult* memberOf(const Document& d, const MemberResults& results, const ObjectId& object) {
  if (const MemberResult* own = results.find(object)) return own;
  const Object* o = results.group == "wall" ? d.find(object) : nullptr;
  if (!o) return nullptr;
  const auto kind = o->attributes.find("kind");
  if (kind == o->attributes.end() || kind->second != "wall") return nullptr;
  Bnd_Box whole = d.worldBounds(*o);
  if (whole.IsVoid()) return nullptr;
  whole.Enlarge(60);
  for (const auto& m : results.members)
    for (const auto& id : m.ids) {
      const Object* part = d.find(id);
      const Bnd_Box b = part ? d.worldBounds(*part) : Bnd_Box();
      if (b.IsVoid()) continue;
      const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax();
      if (!whole.IsOut(gp_Pnt((lo.X() + hi.X()) / 2, (lo.Y() + hi.Y()) / 2, (lo.Z() + hi.Z()) / 2))) return &m;
    }
  return nullptr;
}

const std::vector<MemberGroup>& memberResultGroups() {
  static const std::vector<MemberGroup> all = [] {
    std::vector<MemberGroup> out;
    for (const auto& g : groups()) {
      out.push_back({g.id, g.title, {}});
      for (const auto& r : g.readers)
        if (r.chapter != kModel) out.back().chapters.push_back(r.chapter);
    }
    return out;
  }();
  return all;
}

std::string memberStatusWord(const std::string& status) { return status == "over" ? "超える" : status == "within" ? "以内" : "未評価"; }
std::string memberStatusMark(const std::string& status) { return status == "over" ? "×" : status == "within" ? "○" : "？"; }

MemberResults memberResultsFrom(const std::string& group, const std::function<std::string(const std::string&)>& answer) {
  MemberResults out;
  out.group = group, out.notice = kNotice;
  const auto known = std::find_if(groups().begin(), groups().end(), [&](const auto& g) { return group == g.id; });
  if (known == groups().end()) {
    std::string names;
    for (const auto& g : groups()) names += (names.empty() ? "" : "・") + std::string(g.title) + " " + g.id;
    out.notice = "「" + group + "」の結果はありません（" + names + "のどれかです）";
    return out;
  }
  out.title = known->title;
  out.without = known->without;
  Gather to(group);
  for (const auto& reader : known->readers) {
    to.chapter(reader.chapter);
    to.about = reader.about;
    const json j = json::parse(answer(reader.chapter), nullptr, false);
    if (!j.is_object()) {
      if (reader.chapter == kModel) continue;  // (the objects are not known: each reader says so of its members)
      to.lacks(nullptr, "「" + structuralChapterTitle(reader.chapter) + "」の答えを読めませんでした");
      continue;
    }
    const std::size_t before = to.all.size();
    reader.read(j, to);
    // A chapter that tells of no member but says what it lacks could not be begun: nobody is 以内.
    if (to.all.size() == before && std::none_of(to.all.begin(), to.all.end(), [&](const auto& m) { return std::any_of(m.findings.begin(), m.findings.end(), [&](const auto& f) { return f.chapter == reader.chapter; }); }))
      for (const auto& t : linesIn(j, "missing"))
        if (!to.from_.count(t)) to.lacks(nullptr, t);
    // A value typed that parts from the chapter before on the unsafe side: two values, not one house (StructuralChain.cpp).
    for (const auto& d : listIn(j, "differs")) {
      const std::string place = wordsIn(d, "place"), unit = wordsIn(d, "unit").empty() ? "" : " " + wordsIn(d, "unit");
      const auto value = [&](const char* key) {
        char text[40];
        std::snprintf(text, sizeof text, "%.2f", d.at(key).get<double>());
        return text + unit;
      };
      std::string both = place;  // lane structux1: where, and the two values (an empty 「（）」 told neither)
      if (d.contains("before") && d.contains("theirs") && d.at("before").is_number() && d.at("theirs").is_number()) both += (place.empty() ? "" : "。") + ("計算 " + value("before")) + "、入力 " + value("theirs");
      to.lacks(nullptr, "「" + wordsIn(d, "what") + "」の入力が、前の章の計算より危ない側に違います" + (both.empty() ? "" : "（" + both + "）") + "。どちらかにそろえます");
    }
  }
  // 「前の章「…」が未評価」 is nothing a person can type: what that chapter itself lacks is, however many chapters back.
  std::map<std::string, std::vector<std::string>> roots;
  const std::function<std::vector<std::string>(const std::string&, std::vector<std::string>&)> rootsOf = [&](const std::string& t, std::vector<std::string>& seen) {
    std::vector<std::string> found;
    std::string chapter = typedIn(t, "");
    if (chapter.empty()) chapter = workedIn(t, to.from_.count(t) ? to.from_.at(t) : "", answer);
    if (chapter.empty()) return std::vector<std::string>{t};
    if (std::find(seen.begin(), seen.end(), chapter) != seen.end()) return found;
    seen.push_back(chapter);
    const std::string text = answer(chapter);
    const json j = json::parse(text, nullptr, false);
    std::vector<std::string> lacks = linesIn(j, "missing");
    if (lacks.empty()) lacks = missingWithin(text);
    for (const auto& l : lacks) {
      if (!to.from_.count(l)) to.from_[l] = chapter;
      for (const auto& r : rootsOf(l, seen)) once(found, r);
    }
    return found;
  };
  // The chapter before that has to be worked out for it ("": a person types it).
  std::map<std::string, std::string> hops;
  const auto hop = [&](const std::string& t) -> const std::string& {
    if (const auto it = hops.find(t); it != hops.end()) return it->second;
    const std::string before = typedIn(t, "");
    return hops[t] = before.empty() ? workedIn(t, to.from_.count(t) ? to.from_.at(t) : "", answer) : before;
  };
  const auto typed = [&](const std::vector<std::string>& lines, const MemberResult* whose = nullptr) {
    std::vector<std::string> out2;
    for (const auto& t : lines) {
      // Lane structfig1: that chapter says itself what it lacks of this very member: that, not what it lacks of all the others.
      if (whose)
        if (const std::string before = hop(t); !before.empty() && std::any_of(to.direct_[whose->id].begin(), to.direct_[whose->id].end(), [&](const auto& own) {
              return own.first == before && std::find(lines.begin(), lines.end(), own.second) != lines.end() && hop(own.second).empty();
            }))
          continue;
      auto it = roots.find(t);
      if (it == roots.end()) {
        std::vector<std::string> seen;
        it = roots.emplace(t, rootsOf(t, seen)).first;
        if (it->second.empty()) it->second = {t};
      }
      for (const auto& r : it->second) once(out2, r);
    }
    return out2;
  };
  if (to.all.empty()) {
    std::vector<std::string> lines;
    for (const auto& one : to.everyone_) once(lines, one.second);
    out.missing = typed(lines);
  }
  // One line of what was found and what is waited for.
  const auto lineOf = [](const std::vector<MemberFinding>& findings, const std::string& status, std::size_t waits) {
    const MemberFinding* worst = findings.empty() || !findings.front().ratio ? nullptr : &findings.front();
    const std::string wait = waits == 0 ? "" : "あと " + std::to_string(waits) + " 個の入力待ち";
    // (over with nothing to divide by: no anchor bolt at all, a weight that falls outside the base)
    if (status == "over") return placeOf(findings.front()) + "が足りません" + (worst ? "：検定比 " + ratioWords(*worst->ratio, true) : std::string()) + (wait.empty() ? "" : "。ほかに" + wait);
    if (status == "within") return placeOf(*worst) + "がいちばん大きく、検定比 " + ratioWords(*worst->ratio, false) + " です";
    return (wait.empty() ? std::string("まだ計算していない所があります") : wait) + (worst ? "。分かった所では " + ratioWords(*worst->ratio, false) + "：" + placeOf(*worst) : "");
  };
  std::map<std::string, std::vector<ObjectId>> own;  // a text -> the members it was said of, before what they wait for is followed back
  for (auto& m : to.all) {
    for (const auto& t : m.missing) once(own[t], m.id);
    auto& ofAll = to.whole_[m.id];  // lane structfig1: what every part of it waits for
    for (const auto& [kinds, t] : to.everyone_)
      if (among(kinds, m.kind)) once(m.missing, t), once(ofAll, t);
    m.missing = typed(m.missing, &m);
    bool over = false, open = !m.missing.empty() || m.findings.empty();
    for (const auto& reader : known->readers)  // the chapters every such member is in: one that does not tell of it leaves it open
      if (among(reader.kinds, m.kind) && !Gather::told(m, reader.chapter) && m.missing.empty()) {
        const std::string t = "「" + structuralChapterTitle(reader.chapter) + "」に、この部材がありません";
        m.missing.push_back(t), open = true, once(ofAll, t);
        if (!to.from_.count(t)) to.from_[t] = reader.chapter;
      }
    for (const auto& f : m.findings) {
      over = over || f.status == "over", open = open || f.status == "not_evaluated";
      if (f.ratio && (!m.ratio || *f.ratio > *m.ratio)) m.ratio = f.ratio;
    }
    m.status = over ? "over" : open ? "not_evaluated" : "within";
    std::stable_sort(m.findings.begin(), m.findings.end(), [](const auto& l, const auto& r) {
      return l.status == "over" && r.status != "over" ? true : r.status == "over" && l.status != "over" ? false : l.ratio.value_or(-1) > r.ratio.value_or(-1);
    });
    const MemberFinding* worst = m.findings.empty() || !m.findings.front().ratio ? nullptr : &m.findings.front();
    m.says = lineOf(m.findings, m.status, m.missing.size());
    if (worst && !worst->why.empty()) m.says += "（" + worst->why + "）";
    ++(over ? out.over : m.status == "within" ? out.within : out.open);
    if (m.parts.empty()) continue;
    // Lane structfig1: each part by itself, and what was looked at of the whole as one more.
    if (std::any_of(m.findings.begin(), m.findings.end(), [](const auto& f) { return f.part < 0; })) {
      const int whole = static_cast<int>(m.parts.size());
      m.parts.emplace_back().name = "全体", m.parts.back().wide = true;
      for (auto& f : m.findings)
        if (f.part < 0) f.part = whole;
    }
    // (what is not worked out of the whole is not worked out for any part of it)
    const bool openWhole = std::any_of(m.findings.begin(), m.findings.end(), [&](const auto& f) { return m.parts[static_cast<std::size_t>(f.part)].name == "全体" && f.status == "not_evaluated"; });
    std::vector<std::size_t> order(m.parts.size());
    for (std::size_t k = 0; k < order.size(); ++k) {
      order[k] = k;
      auto& p = m.parts[k];
      p.missing = typed([&] {
        auto lines = p.missing;
        for (const auto& t : ofAll) once(lines, t);
        return lines;
      }());
      std::vector<MemberFinding> mine;
      for (const auto& f : m.findings)
        if (f.part == static_cast<int>(k)) {
          mine.push_back(f);
          if (begins(f.where, p.name)) mine.back().where = f.where.size() > p.name.size() ? f.where.substr(p.name.size() + 4) : "";  // (「… の人通口」: 「 の」 is four bytes)
          if (f.ratio && (!p.ratio || *f.ratio > *p.ratio)) p.ratio = f.ratio;
        }
      const auto any = [&](const char* status) { return std::any_of(mine.begin(), mine.end(), [&](const auto& f) { return f.status == status; }); };
      p.status = any("over") ? "over" : mine.empty() || openWhole || !p.missing.empty() || any("not_evaluated") ? "not_evaluated" : "within";
      p.says = lineOf(mine, p.status, p.missing.size());
    }
    std::stable_sort(order.begin(), order.end(), [&](std::size_t l, std::size_t r) {
      const auto &a = m.parts[l], &b = m.parts[r];
      return rankOf(a.status) != rankOf(b.status) ? rankOf(a.status) < rankOf(b.status) : a.ratio.value_or(-1) > b.ratio.value_or(-1);
    });
    std::vector<MemberPart> sorted;
    std::vector<int> now(order.size());
    for (std::size_t k = 0; k < order.size(); ++k) now[order[k]] = static_cast<int>(k), sorted.push_back(std::move(m.parts[order[k]]));
    for (auto& f : m.findings) f.part = now[static_cast<std::size_t>(f.part)];
    m.parts = std::move(sorted);
  }
  out.members = std::move(to.all);
  std::stable_sort(out.members.begin(), out.members.end(), [](const auto& l, const auto& r) {
    return rankOf(l.status) != rankOf(r.status) ? rankOf(l.status) < rankOf(r.status) : l.ratio.value_or(-1) > r.ratio.value_or(-1);
  });
  for (const auto& m : out.members)
    for (const auto& t : m.missing) {
      auto it = std::find_if(out.needs.begin(), out.needs.end(), [&](const auto& n) { return n.text == t; });
      if (it == out.needs.end()) {
        const std::string chapter = typedIn(t, to.from_.count(t) ? to.from_.at(t) : known->readers.front().chapter);
        it = out.needs.insert(out.needs.end(), MemberNeed{t, chapter, structuralChapterTitle(chapter), {}, own.count(t) ? own.at(t) : std::vector<ObjectId>()});
      }
      it->members.push_back(m.id);
    }
  // What the most members wait for comes first; of the same, the chapter that is worked out first.
  const auto order = [](const std::string& id) {
    const auto& all = structuralChapters();
    return std::find(all.begin(), all.end(), id) - all.begin();
  };
  std::stable_sort(out.needs.begin(), out.needs.end(), [&](const auto& l, const auto& r) {
    return l.members.size() != r.members.size() ? l.members.size() > r.members.size() : order(l.chapter) < order(r.chapter);
  });
  return out;
}

MemberResults memberResults(StructuralChain& chain, const std::string& group) {
  return memberResultsFrom(group, [&](const std::string& chapter) { return chapter == kModel ? modelJson(chain.document()) : chain.answer(chapter); });
}
MemberResults memberResults(const Document& document, const std::string& group) {
  StructuralChain chain(document);
  return memberResults(chain, group);
}

std::string memberResultsJson(const MemberResults& r) {
  const auto number = [](const std::optional<double>& v) { return v ? json(*v) : json(nullptr); };
  json out = {{"group", r.group}, {"title", r.title}, {"notice", r.notice}, {"counts", {{"within", r.within}, {"over", r.over}, {"not_evaluated", r.open}}}, {"members", json::array()}, {"needs", json::array()}};
  if (!r.missing.empty()) out["missing"] = r.missing;
  if (!r.without.empty()) out["not_included"] = r.without;
  for (const auto& m : r.members) {
    json one = {{"id", m.id}, {"ids", m.ids}, {"group", m.group}, {"kind", m.kind}, {"name", m.name}, {"storey", m.storey}, {"place", m.place}, {"section", m.section}, {"status", m.status},
                {"ratio", number(m.ratio)}, {"says", m.says}, {"findings", json::array()}, {"missing", m.missing}};
    for (const auto& f : m.findings)
      one["findings"].push_back({{"chapter", f.chapter}, {"chapter_title", f.chapterTitle}, {"what", f.what}, {"load", f.load}, {"where", f.where}, {"ratio", number(f.ratio)}, {"status", f.status}});
    for (std::size_t i = 0; i < m.findings.size(); ++i)
      if (!m.findings[i].why.empty()) one["findings"][i]["why"] = m.findings[i].why;
    if (!m.parts.empty()) {  // lane structfig1
      json parts = json::array();
      for (const auto& p : m.parts) {
        json at = nullptr;  // the middle of its box
        std::array<double, 6> box{1e300, 1e300, 1e300, -1e300, -1e300, -1e300};
        for (const auto& prism : p.prisms)
          for (const auto& q : prism.loops.front())
            for (const double z : {prism.low, prism.high}) box = {std::min(box[0], q[0]), std::min(box[1], q[1]), std::min(box[2], z), std::max(box[3], q[0]), std::max(box[4], q[1]), std::max(box[5], z)};
        if (!p.prisms.empty()) at = {(box[0] + box[3]) / 2, (box[1] + box[4]) / 2, (box[2] + box[5]) / 2};
        parts.push_back({{"name", p.name}, {"status", p.status}, {"ratio", number(p.ratio)}, {"says", p.says}, {"missing", p.missing}, {"at_mm", at}});
      }
      one["parts"] = std::move(parts);
    }
    out["members"].push_back(std::move(one));
  }
  for (const auto& n : r.needs)
    out["needs"].push_back({{"text", n.text}, {"chapter", n.chapter}, {"chapter_title", n.chapterTitle}, {"count", n.members.size()}, {"members", n.members}, {"own", n.own}});
  return out.dump();
}
}  // namespace sbr::doc
