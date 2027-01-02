// Lane precut1 (docs/lanes/precut1.md): see PrecutTables.h.
#include "PrecutTables.h"
#include "sbr/FrameLine.h"  // lane outerface1: by the line a timber belongs to

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <optional>

#include <Bnd_Box.hxx>
#include <gp_Vec.hxx>
#include <nlohmann/json.hpp>

#include "DrawingInternal.h"
#include "sbr/doc/Counted.h"  // lane lowerfix2
#include "sbr/ConstructionQuantity.h"
#include "sbr/ConstructionWall.h"
#include "sbr/doc/Document.h"

namespace sbr::doc {
namespace {
using nlohmann::json;

std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
std::optional<gp_Pnt> middleOf(const Document& document, const Object& o) {
  if (o.shape.IsNull()) return std::nullopt;
  const Bnd_Box b = construction::lineBounds(document, o);
  if (b.IsVoid()) return std::nullopt;
  return gp_Pnt((b.CornerMin().XYZ() + b.CornerMax().XYZ()) / 2);
}
std::string joined(const std::vector<std::string>& words, const char* between = "・") {
  std::string s;
  for (const std::string& w : words) s += (s.empty() ? "" : between) + w;
  return s;
}
json wholeTakeOff(const Document& document) {
  const auto made = construction::takeOff(document, json{{"visible_only", true}}.dump());
  json report = made ? json::parse(*made, nullptr, false) : json();
  return report.is_object() ? report : json::object();
}
gp_Pnt pointFrom(const json& p) { return gp_Pnt(p.at(0).get<double>(), p.at(1).get<double>(), p.at(2).get<double>()); }
const GroupNode* gridNode(const Document& document, gp_Trsf& toWorld) {
  for (const Object& o : document.objects()) {
    const auto* node = std::get_if<GroupNode>(&o.recipe.base);
    if (!node || !node->grid || !document.isVisible(o.id) || (node->grid->x.size() < 2 && node->grid->y.size() < 2)) continue;
    toWorld = document.worldTransform(o);
    return node;
  }
  return nullptr;
}
}  // namespace

std::string gridPlace(const Document& document, double x, double y) {
  gp_Trsf toWorld;
  const GroupNode* node = gridNode(document, toWorld);
  if (!node) return std::to_string(std::llround(x)) + "・" + std::to_string(std::llround(y));
  const gp_Pnt p = gp_Pnt(x, y, 0).Transformed(toWorld.Inverted());
  const auto name = [](const std::vector<GridAxis>& axes, double at) {
    if (axes.empty()) return std::to_string(std::llround(at));
    const auto it = std::min_element(axes.begin(), axes.end(),
                                     [&](const GridAxis& a, const GridAxis& b) { return std::abs(a.offset - at) < std::abs(b.offset - at); });
    const long long d = std::llround(at - it->offset);
    return std::llabs(d) < 5 ? it->name : it->name + (d > 0 ? "+" : "−") + std::to_string(std::llabs(d));
  };
  return name(node->grid->x, p.X()) + "・" + name(node->grid->y, p.Y());
}

std::map<std::string, std::vector<gp_Pnt>> jointsInMembers(const Document& document) {
  std::map<std::string, std::vector<gp_Pnt>> out;
  for (const auto& [id, marks] : jointMarksInMembers(document))
    for (const JointMark& m : marks) out[id].push_back(m.at);
  return out;
}
std::map<std::string, std::vector<JointMark>> jointMarksInMembers(const Document& document) {
  std::map<std::string, const Object*> members;  // frame key -> member
  for (const Object& o : document.objects())
    if (const std::string key = attr(o, "frame_key"); !key.empty() && attr(o, "kind") != "joint" && attr(o, "display_only") != "true" && !o.shape.IsNull())
      members[key] = &o;
  const auto holds = [&](const Object& o, const gp_Pnt& p) {
    Bnd_Box b = construction::lineBounds(document, o);
    if (b.IsVoid()) return false;
    b.Enlarge(30.0);  // the mark is a small cube on the member's top
    return !b.IsOut(p);
  };
  std::map<std::string, std::vector<JointMark>> out;
  for (const Object& o : document.objects()) {
    if (attr(o, "kind") != "joint" || !counted(document, o)) continue;
    const std::string key = attr(o, "frame_key");
    const auto at = key.find("/joint/");
    const auto p = middleOf(document, o);
    if (at == std::string::npos || !p) continue;
    const std::string owner = key.substr(0, at);
    // the member itself, or the piece of it (its key goes on from the member's: cut by an opening in the floor) it is in
    const Object* member = nullptr;
    if (const auto it = members.find(owner); it != members.end()) member = it->second;
    for (auto it = members.lower_bound(owner + "/"); !member && it != members.end() && it->first.rfind(owner + "/", 0) == 0; ++it)
      if (holds(*it->second, *p)) member = it->second;
    if (member) out[member->id].push_back({o.id, *p});
  }
  return out;
}

namespace {
// The take-off's marks: how many, and the lengths between the joints of each.
struct Mark {
  std::string name, section;
  int count = 0;
  std::map<long long, std::map<std::string, int>> lengths;  // length -> its pieces' words -> members
  bool measured = true;
};
std::map<std::string, Mark> marksOf(const Document& document) {
  std::map<std::string, Mark> marks;
  const auto joints = jointsInMembers(document);
  const json report = wholeTakeOff(document);
  for (const json& part : report.value("parts", json::array())) {
    Mark& m = marks[part.value("mark", std::string())];
    m.name = part.value("role_name", std::string());
    m.section = part.value("section", std::string());
    ++m.count;
    if (!part.contains("length_mm") || !part.at("length_mm").is_number()) {
      m.measured = false;
      continue;
    }
    const double length = part.at("length_mm").get<double>();
    std::string words;
    if (const auto it = joints.find(part.value("id", std::string())); it != joints.end() && part.contains("axis_start") && part.contains("axis_end")) {
      const gp_Pnt a = pointFrom(part.at("axis_start")), b = pointFrom(part.at("axis_end"));
      const gp_Vec along(a, b);
      std::vector<double> cuts;
      if (along.Magnitude() > 1.0)
        for (const gp_Pnt& p : it->second) {
          const double t = gp_Vec(a, p).Dot(along.Normalized());
          if (t > 5.0 && t < length - 5.0) cuts.push_back(t);
        }
      std::sort(cuts.begin(), cuts.end());
      cuts.push_back(length);
      double from = 0;
      // The larger first: the same two pieces the other way round are the same pieces.
      std::vector<long long> each;
      for (const double t : cuts) each.push_back(std::llround(t - from)), from = t;
      std::sort(each.rbegin(), each.rend());
      if (each.size() > 1)
        for (const long long e : each) words += (words.empty() ? "" : "＋") + std::to_string(e);
    }
    ++m.lengths[std::llround(length)][words];
  }
  return marks;
}
}  // namespace

void completeMemberMarks(const Document& document, draw::Table& table, bool whole) {
  enum { kMark, kName, kSection, kLength, kCount, kMaterial, kGrade, kPitch, kColumns };
  if (table.rows.empty() || table.headers.size() != kColumns) return;
  // Lane housefix1: each framing drawing of a set asks for them.
  const auto marks = document.kept<std::map<std::string, Mark>>("member_mark_rows", [&document] { return marksOf(document); });
  const auto lengthWords = [](const Mark& m) {
    std::vector<std::string> all;
    for (const auto& [length, ways] : m.lengths) {
      int pieces = 0;
      for (const auto& way : ways) pieces += way.second;
      std::string s = std::to_string(length) + (m.lengths.size() > 1 ? "×" + std::to_string(pieces) + "本" : std::string());  // lane plainframe1
      if (ways.size() == 1) {
        if (!ways.begin()->first.empty()) s += "（" + ways.begin()->first + "）";
      } else {
        std::vector<std::string> each;
        for (const auto& [words, n] : ways) each.push_back((words.empty() ? std::string("継手なし") : words) + "：" + std::to_string(n) + " 本");
        s += "（" + joined(each, "、") + "）";
      }
      all.push_back(s);
    }
    return joined(all);
  };
  const std::string kOthers = "ほか";
  std::set<std::string> have;
  std::map<std::string, std::pair<std::string, std::string>> named;  // name -> its material and grade
  bool others = false;
  std::set<std::string> gathered;  // the names with a 「ほか」 row
  for (auto& row : table.rows) {
    if (row.size() != kColumns) continue;
    named.try_emplace(row[kName], row[kMaterial], row[kGrade]);
    if (row[kMark].size() > kOthers.size() && row[kMark].compare(row[kMark].size() - kOthers.size(), kOthers.size(), kOthers) == 0) {
      row[kLength] = "符号ごとの行";
      row[kCount].clear();
      others = true;
      gathered.insert(row[kName]);
      continue;
    }
    const auto it = marks.find(row[kMark]);
    if (it == marks.end() || it->second.section != row[kSection]) continue;
    have.insert(row[kMark]);
    row[kCount] = std::to_string(it->second.count);
    if (it->second.measured) row[kLength] = lengthWords(it->second);
  }
  for (const auto& [mark, m] : marks) {
    const auto like = named.find(m.name);
    if (mark.empty() || have.count(mark) || like == named.end() || (!whole && !gathered.count(m.name))) continue;
    table.rows.push_back({mark, m.name, m.section, m.measured ? lengthWords(m) : std::string(), std::to_string(m.count), like->second.first, like->second.second, ""});
  }
  for (std::string& n : table.notes)
    if (n.rfind("伏図・軸組図に符号を書いた材だけの表", 0) == 0)
      n = "本数は建物の全部の数です（図に符号を書いていない同じ名称の材も入る）。図に描かない面材は入らない（使用構造材料一覧表）。";
  const auto tell = [&](std::string words) {  // once: a drawing's table is joined into the set's
    if (std::find(table.notes.begin(), table.notes.end(), words) == table.notes.end()) table.notes.push_back(std::move(words));
  };
  // Lane handcheck3: how the lengths are counted. 公共建築数量積算基準（令和5年改定）第4編第5章 adds them to the clear length: 仕口 0.05 m an
  // end, 継手 0.15 m each (https://www.mlit.go.jp/common/001178206.pdf; for buildings that are no dwellings).
  if (std::any_of(table.rows.begin(), table.rows.end(), [](const auto& r) { return r.size() == kColumns && !r[kLength].empty(); }))
    tell("長さの数え方：架構の部材の長さです（梁・桁・母屋・大引・根太・まぐさ・窓台はおもに芯々、柱・束・間柱・土台は相手の材の面まで、垂木は勾配なり）。継手・仕口・ほぞの分は足していません。");
  const bool pieces = std::any_of(table.rows.begin(), table.rows.end(), [](const auto& r) { return r.size() == kColumns && r[kLength].find("＋") != std::string::npos; });
  if (pieces)
    tell("長さの（＋）は、継手の印で分けた 1 本ずつの長さ（長い順）です（印の位置まで。継手・仕口の重ねとほぞの長さは 未入力で、入っていません）。本数は継ぐ前の通しの数。");
  // Lane housefix1 (houses2.md §6 12): a post shorter than it is wide is a packing piece, not a post with its joints.
  std::string low, lowSills;
  for (const auto& row : table.rows)
    if (const auto it = marks.find(row[kMark]); row.size() == kColumns && (row[kName] == "小屋束" || row[kName] == "土台") && it != marks.end() && !it->second.lengths.empty() &&
                                                it->second.lengths.begin()->first < std::atoll(row[kSection].c_str()))
      if (std::string& words = row[kName] == "土台" ? lowSills : low; true) words += (words.empty() ? "" : "・") + row[kMark] + "（" + std::to_string(it->second.lengths.begin()->first) + " mm）";
  if (!low.empty()) tell("要確認：小屋束 " + low + " は材の幅より短く、束として仕口が作れません（飼木にするか、梁・母屋の高さを見直す）。");
  if (!lowSills.empty()) tell("要確認：土台 " + lowSills + " は材の幅より短く、1 本の材として作れません（開口の位置か幅を見直すか、柱の下の納まりを決める）。");
  if (others) tell("「R01ほか」：長さの違う垂木が並ぶ所を、図では 1 つの符号で書いています。1 本ずつの長さと本数は、それぞれの符号の行です。");
}

void hardwareForWork(const Document& document, draw::Table& table, bool construction) {
  if (table.rows.empty() || table.headers.size() != 5) return;
  const auto swap = [](std::string& s, const std::string& from, const std::string& to) {
    if (const auto at = s.find(from); at != std::string::npos) s.replace(at, from.size(), to);
  };
  for (auto& row : table.rows) {
    if (row[1] == "アンカーボルト") {
      row[1] = "アンカーボルト M12（土台緊結用）";
      swap(row[4], "基礎伏図の●", "基礎伏図の○");
      swap(row[4], "伏図の印（凡例のアンカーボルト）", "伏図の○（凡例のアンカーボルト M12）");  // (M16 has a mark of its own)
    }
    if (row[1].find(kHoldDownBoltRow) != std::string::npos) swap(row[4], kHoldDownBoltPlace, "基礎伏図の△の柱");
    if (row[1] == "継手") {
      if (row[0] == "根太" || row[0] == "垂木" || row[0] == "隅木" || row[0] == "谷木" || row[0] == "登り梁")
        swap(row[4], "伏図に印は描いていない", construction ? "伏図に印は描いていない（位置は伏図の注）" : "伏図に印は描いていない（位置は実施図の伏図の注）");
    }
  }
}

std::set<std::pair<int, std::size_t>> linesNotShown(const Document& document, const std::vector<double>& x, const std::vector<double>& y,
                                                    const gp_Trsf& toWorld, double half, const std::set<std::pair<int, std::size_t>>& has) {
  static const std::set<std::string> kinds{"column", "through_column", "lintel", "window_sill", "brace"};
  const gp_Trsf toGrid = toWorld.Inverted();
  std::vector<std::set<std::pair<int, std::size_t>>> left;  // each member not shown: the lines it is on
  for (const Object& o : document.objects()) {
    if (!kinds.count(attr(o, "kind")) || attr(o, "frame_key").empty() || attr(o, "display_only") == "true" || o.shape.IsNull() || !document.isVisible(o.id)) continue;
    const Bnd_Box world = construction::lineBounds(document, o);
    if (world.IsVoid()) continue;
    const Bnd_Box b = world.Transformed(toGrid);
    const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax();
    const double w = hi.X() - lo.X(), d = hi.Y() - lo.Y();
    std::set<std::pair<int, std::size_t>> on;
    // an X line's 軸組図 shows what runs along Y, a Y line's what runs along X; a post is on either
    if (d > w - 1.0 || std::max(w, d) < 300.0)
      for (std::size_t k = 0; k < x.size(); ++k)
        if (std::abs((lo.X() + hi.X()) / 2 - x[k]) <= half) on.insert({0, k});
    if (w > d - 1.0 || std::max(w, d) < 300.0)
      for (std::size_t k = 0; k < y.size(); ++k)
        if (std::abs((lo.Y() + hi.Y()) / 2 - y[k]) <= half) on.insert({1, k});
    if (on.empty() || std::any_of(on.begin(), on.end(), [&](const auto& l) { return has.count(l) > 0; })) continue;
    left.push_back(std::move(on));
  }
  std::set<std::pair<int, std::size_t>> out;
  while (!left.empty()) {
    std::map<std::pair<int, std::size_t>, int> votes;
    for (const auto& on : left)
      for (const auto& l : on) ++votes[l];
    const auto best = std::max_element(votes.begin(), votes.end(), [](const auto& a, const auto& b) { return a.second < b.second; })->first;
    out.insert(best);
    left.erase(std::remove_if(left.begin(), left.end(), [&](const auto& on) { return on.count(best) > 0; }), left.end());
  }
  return out;
}
}  // namespace sbr::doc
