// Lane structgui3 (docs/lanes/structurecalc.md): see StructuralSteps.h.
#include "sbr/doc/StructuralSteps.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <tuple>

#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"
#include "sbr/doc/StructuralChain.h"

namespace sbr::doc {
namespace {
using nlohmann::json;

struct Step {
  const char *id, *kind, *title, *how;
  std::vector<std::string> commands;
};
// In the order to give them: what the most chapters lean on first, as the chapters are worked out.
const std::vector<Step>& table() {
  static const std::vector<Step> all = {
      // Lane structux1: the parts of the house the chapters stand on come before the values.
      {"bearing_walls", "input", "耐力壁（筋かい・面材）", "骨組みの壁を選んで、筋かいか面材を入れます。X・Y の方向ごとに 2 通り以上要ります", {"list_wall_bays", "add_bearing_walls", "set_wall_calculation"}},
      {"foundation_shape", "input", "基礎の形", "べた基礎の窓が開きます。布基礎・独立基礎は ツール › 基礎 から", {"generate_foundation"}},
      {"site", "input", "敷地の地域の値（地震・風・雪）", "住所を入れると候補が出ます。確かめて確定します", {"set_project_outline", "set_site_boundary", "set_site_region"}},
      {"snow", "input", "多雪区域かどうかと積雪", "特定行政庁の規則で確かめます。同じ事を聞く窓が 2 つあります（重さと地震力、柱の軸力）", {"set_seismic_inputs", "set_column_post_check"}},
      {"roughness", "input", "地表面粗度区分（風）", "特定行政庁の規則で定める区域でなければ Ⅲ", {"set_wind_load"}},
      {"soil", "input", "地盤の種別と建物の高さ（地震）", "地盤調査の報告書から", {"set_seismic_inputs"}},
      {"loads", "input", "仕上げの重さ（天井・床・壁・屋根）", "令第84条の表の行を選ぶか、値と出典", {"set_load_inputs"}},
      {"other_loads", "input", "表に無い物の重さ（小屋組・断熱材・バルコニーなど）", "カタログなどの値と出典", {"set_seismic_inputs"}},
      {"beam_timber", "input", "梁の材（樹種・等級）", "特記仕様書の材と同じ行", {"set_beam_timber"}},
      {"column_timber", "input", "柱の材（樹種・等級）", "特記仕様書の材と同じ行", {"set_column_post_check", "set_wind_beam"}},
      {"sill_timber", "input", "土台の材（樹種・等級）", "特記仕様書の材と同じ行", {"set_sill_check"}},
      {"walls", "input", "耐力壁の硬さ（変形角・筋かいの低減）", "法令に無い値。設計で使う値と出典", {"set_wall_line_inputs"}},
      {"diaphragm", "input", "床・屋根の張り方とくぎ", "矩計図・特記仕様書の張り方と同じ行", {"set_floor_diaphragm"}},
      {"joint_marks", "input", "柱頭・柱脚に付けた金物の記号", "待っている柱を選んだ状態にします。プロパティでまとめて選べます", {"column_n_values", "set_column_joints"}},
      {"joint_strength", "input", "金物の耐力", "金物のカタログの値と出典", {"set_column_joint_check", "set_sill_check"}},
      {"post_details", "input", "柱脚のほぞ穴", "ほぞの寸法から。無ければ 0", {"set_column_post_check"}},
      {"beam_forces", "input", "風・地震が梁に入れる力", "無い時は 0 と入れます（空欄は未入力）", {"set_member_check"}},
      {"beam_details", "input", "梁の欠き取りと仕口", "プレカット図の寸法か、割合と出典", {"set_beam_detail"}},
      {"sag", "input", "風のたわみの限度と柱の硬さ（ヤング係数）", "限度は設計者が決めて根拠を添えます", {"set_wind_beam"}},
      {"eaves", "input", "軒先・垂木・屋根ふき材・耐風梁", "垂木の留め方と、ふき材の資料の値。吹抜けに接する外周の梁は、検定するかを選びます", {"set_eave_check"}},
      {"anchors", "input", "アンカーボルト（材・長さ・座金）", "基礎伏図と金物のカタログから", {"set_sill_check"}},
      {"ground", "input", "地盤の許容応力度", "地盤調査の報告書から。短期の値も", {"set_foundation_ground", "set_ground_stress", "set_foundation_pressure"}},
      {"foundation", "input", "基礎の材と配筋", "鉄筋の種類、コンクリートの重さ、人通口の補強", {"set_foundation_pressure", "set_foundation_beams"}},
      {"differs", "input", "前の計算と食い違う入力", "計算した値と、入れた値が違います。どちらかにそろえます", {"structural_steps"}},
      {"route", "input", "計算の前提（工法・階数）", "構造の確かめ方の窓で選びます", {"other_laws", "structural_route"}},
      {"others", "input", "そのほかの入力", "聞いている章の窓で入れます", {}},
      {"model", "model", "モデルの形を直す所", "入力では埋まりません。部材を 3D で見て、柱や壁の位置を直します", {"member_results"}},
      {"beyond", "beyond", "このアプリがまだ計算しない所", "別に計算します。入力しても「以内」にはなりません", {}},
      {"follows", "follows", "上が入ると自動で出る値", "ふつうは入れません。上の入力が全部入っても残る時だけ見ます", {}},
  };
  return all;
}

bool has(const std::string& text, std::initializer_list<const char*> any) {
  return std::any_of(any.begin(), any.end(), [&](const char* w) { return text.find(w) != std::string::npos; });
}

std::string twoDecimals(const std::optional<double>& v) { return v ? std::to_string(std::llround(*v * 100)) : std::string("-"); }
}  // namespace

std::string structuralStepOf(const std::string& t, const std::string& chapter) {
  // Lane structux1: a part the model has not got yet: the window that makes it, not the window of the chapter that asked.
  if (has(t, {"壁量の計算の入力がありません", "壁量計算に階と耐力壁の指定がありません", "耐力壁線が 2 本以上要ります"})) return "bearing_walls";
  if (has(t, {"「モデルの高さを入れる」"})) return "walls";  // lane structfig1
  if (has(t, {"基礎の立上りがモデルにありません"})) return "foundation_shape";
  if (has(t, {"危ない側に違います"})) return "differs";
  if (has(t, {"の入力の「耐風梁」で"})) return "eaves";  // lane structfig1: a choice of the person, not what the calculation has not got
  if (has(t, {"読めないので数えていません", "検定に入っていません", "長期の耐力（法令の本文に式も値も無く"})) return "beyond";
  if (has(t, {"風の力が無いので"})) return "follows";
  // What no input settles, before what names one.
  if (has(t, {"開放型の屋根ふき材は未評価", "帳壁のピーク風力係数"})) return "beyond";  // lane structfig1
  if (has(t, {"まだ計算していません", "未対応です", "見ていません（", "見ていません。", "別に計算します", "は、まだありません"})) return "beyond";
  if (has(t, {"柱がありません", "柱があるか確かめ", "支えが 2 つ以上", "柱が読めない", "出会う梁が読め", "ボルトの位置を確かめ", "この部材がありません", "この柱がありません", "の壁の柱の下に土台"})) return "model";
  if (has(t, {"負担せん断力 kN（", "速度圧 q（", "柱・梁の荷重が出せません", "載る荷重が 0 です", "が未評価です", "が未評価（", "による柱の力が未入力"})) return "follows";
  if (has(t, {"による梁の力が未入力"})) return "beam_forces";
  // The site.
  if (has(t, {"地震地域係数 Z", "基準風速 V0"})) return "site";
  if (has(t, {"多雪区域", "垂直積雪量", "積雪の単位荷重"})) return "snow";
  if (has(t, {"地表面粗度区分"})) return "roughness";
  if (has(t, {"地盤の種別（", "令第88条第2項の区域", "建築物の高さ"})) return "soil";
  if (has(t, {"屋根を押す風の軸力"})) return "model";  // lane structfig1: no roof is drawn
  // The weights.
  if (has(t, {"鉄筋コンクリートの単位の重さ"})) return "foundation";
  if (has(t, {"表に行が無", "表に行があり", "「建物の重さと地震力」", "（建物の重さと地震力の入力）"})) return "other_loads";
  if (has(t, {"令第84条", "固定荷重", "積載荷重"})) return "loads";
  // The timbers.
  if (has(t, {"梁の材", "梁のめり込みの基準強度"})) return "beam_timber";
  if (has(t, {"柱の材（基準強度"})) return "column_timber";
  if (has(t, {"土台の材", "土台のめり込みの基準強度"})) return "sill_timber";
  // The parts.
  if (has(t, {"接合方法（表三の記号）"})) return "joint_marks";
  if (has(t, {"柱脚接合部の短期許容引張耐力", "端の金物の短期許容引張耐力"})) return "joint_strength";
  if (has(t, {"ほぞ穴の面積"})) return "post_details";
  if (has(t, {"たわみの限度", "ヤング係数"})) return "sag";
  if (has(t, {"基礎のコンクリートの設計基準強度"})) return "foundation";
  if (has(t, {"アンカーボルト", "コーン状破壊", "座彫り", "座金", " の穴の幅"})) return "anchors";
  if (has(t, {"地盤の長期許容応力度", "地盤の短期許容応力度", "地盤の許容応力度", "地盤の値がありません", "液状化"})) return "ground";
  // Lane structfig1: what the wind's calculation gives; a text that names the input under it is gone to that input's step above.
  if (has(t, {"屋根の風の吹上げ", "1 階の下半分に当たる風の力", "階の風の検定比"})) return "follows";
  // By the chapter that asks.
  static const std::pair<const char*, const char*> byChapter[] = {{"wall_lines", "walls"}, {"diaphragm", "diaphragm"}, {"beam_details", "beam_details"}, {"eaves", "eaves"}, {"sill", "anchors"}, {"joints", "joint_strength"},
                                                                  {"foundation_beams", "foundation"}, {"ground", "ground"}, {"pressure", "foundation"}, {"route", "route"}, {"wind", "roughness"}};
  for (const auto& [id, step] : byChapter)
    if (chapter == id) return step;
  return "others";
}

const StructuralStep* StructuralSteps::next() const {
  for (const auto& s : steps)  // (the inputs come first)
    if (s.state == "todo") return &s;
  return nullptr;
}

StructuralSteps structuralSteps(const std::vector<MemberResults>& groups) {
  StructuralSteps out;
  for (const auto& s : table()) {
    StructuralStep one;
    one.id = s.id, one.kind = s.kind, one.title = s.title, one.how = s.how, one.commands = s.commands;
    out.steps.push_back(std::move(one));
  }
  std::map<std::string, std::set<std::string>> whose;  // step -> group/member
  for (const auto& g : groups) {
    out.within += g.within, out.over += g.over, out.open += g.open;
    std::map<std::string, std::set<std::string>> here;
    const auto add = [&](const std::string& text, const std::string& chapter, const std::vector<ObjectId>& members, const std::vector<ObjectId>& own) {
      const std::string id = structuralStepOf(text, chapter);
      auto& step = *std::find_if(out.steps.begin(), out.steps.end(), [&](const auto& s) { return s.id == id; });
      auto it = std::find_if(step.texts.begin(), step.texts.end(), [&](const auto& t) { return t.text == text; });
      if (it == step.texts.end()) it = step.texts.insert(step.texts.end(), StructuralStepText{text, chapter, {}, {}});
      for (const auto& m : own)
        if (std::find(it->own.begin(), it->own.end(), m) == it->own.end()) it->own.push_back(m);
      for (const auto& m : members) {
        if (std::find(it->members.begin(), it->members.end(), m) == it->members.end()) it->members.push_back(m);
        here[id].insert(m), whose[id].insert(g.group + "/" + m);
      }
    };
    for (const auto& n : g.needs) add(n.text, n.chapter, n.members, n.own);
    for (const auto& [id, members] : here)
      std::find_if(out.steps.begin(), out.steps.end(), [&](const auto& s) { return s.id == id; })->waiting[g.group] = static_cast<int>(members.size());
  }
  bool before = false;  // something before it is still to do: what is not asked for yet may be asked later
  for (auto& s : out.steps) {
    s.members = static_cast<int>(whose[s.id].size());
    s.state = !s.texts.empty() ? "todo" : before ? "quiet" : "done";
    before = before || s.state == "todo";
    out.todo += s.kind == "input" && s.state == "todo";
  }
  return out;
}

std::string structuralStepsJson(const StructuralSteps& r, bool brief) {
  const StructuralStep* next = r.next();
  json out = {{"notice", "参考値です（構造計算書ではありません）。「以内」は計算できた部材だけの事で、未評価が残る間は、全体を以内と言いません。"},
              {"status", r.over ? "over" : r.open || next || r.within == 0 ? "not_evaluated" : "within"},
              {"counts", {{"within", r.within}, {"over", r.over}, {"not_evaluated", r.open}}},
              {"todo", r.todo},
              {"next", next ? json(next->id) : json(nullptr)},
              {"steps", json::array()}};
  int n = 0;
  for (const auto& s : r.steps) {
    json one = {{"number", ++n}, {"id", s.id}, {"title", s.title}, {"how", s.how}, {"kind", s.kind}, {"state", s.state}, {"commands", s.commands}, {"members", s.members}, {"waiting", s.waiting}};
    if (!brief) {
      one["asks"] = json::array();
      for (const auto& t : s.texts) one["asks"].push_back({{"text", t.text}, {"chapter", t.chapter}, {"chapter_title", structuralChapterTitle(t.chapter)}, {"members", t.members.size()}});
    }
    out["steps"].push_back(std::move(one));
  }
  return out.dump();
}

// ---- before and after

std::string memberKey(const Document& d, const MemberResult& m) {
  if (m.group == "wall" || m.group == "foundation") return m.kind + "/" + m.storey + "/" + m.name + "/" + m.place;
  const Object* o = d.find(m.id);
  if (!o) return m.id;
  const auto k = o->attributes.find("frame_key");
  return k == o->attributes.end() ? m.id : k->second;  // (two frames may have one key: memberChanges takes them in their order)
}

std::vector<MemberState> memberStates(const Document& d, const MemberResults& r) {
  std::vector<MemberState> out;
  for (const auto& m : r.members) out.push_back({memberKey(d, m), m.group, m.name, m.storey, m.place, m.section, m.status, m.says, m.id, m.ratio});
  return out;
}

std::vector<MemberChange> memberChanges(const std::vector<MemberState>& before, const std::vector<MemberState>& after) {
  std::vector<MemberChange> out;
  std::map<std::pair<std::string, std::string>, std::vector<const MemberState*>> was;  // (the same key twice: in their order)
  for (const auto& m : before) was[{m.group, m.key}].push_back(&m);
  for (const auto& m : after) {
    auto& list = was[{m.group, m.key}];
    if (list.empty()) {
      out.push_back({"new", std::nullopt, m});
      continue;
    }
    const MemberState& b = *list.front();
    list.erase(list.begin());
    std::string kind;
    if (b.status != m.status) kind = m.status == "over" ? "broken" : b.status == "over" ? "mended" : m.status == "within" ? "evaluated" : "opened";
    else if (twoDecimals(b.ratio) != twoDecimals(m.ratio)) kind = m.ratio.value_or(1e9) < b.ratio.value_or(1e9) ? "better" : "worse";
    else if (b.section != m.section) kind = "section";
    // (over before, and now not known: not mended)
    if (kind == "mended" && m.status == "not_evaluated") kind = "opened";
    if (!kind.empty()) out.push_back({kind, b, m});
  }
  for (const auto& m : before) {
    auto& list = was[{m.group, m.key}];
    if (const auto it = std::find(list.begin(), list.end(), &m); it != list.end()) list.erase(it), out.push_back({"gone", m, std::nullopt});
  }
  const auto rank = [](const MemberChange& c) {
    static const std::vector<std::string> order = {"broken", "opened", "mended", "evaluated", "worse", "better", "section", "new", "gone"};
    return std::find(order.begin(), order.end(), c.kind) - order.begin();
  };
  const auto moved = [](const MemberChange& c) { return c.before && c.after && c.before->ratio && c.after->ratio ? std::abs(*c.after->ratio - *c.before->ratio) : 0.0; };
  std::stable_sort(out.begin(), out.end(), [&](const auto& l, const auto& r) { return rank(l) != rank(r) ? rank(l) < rank(r) : moved(l) > moved(r); });
  return out;
}

std::string memberChangeWord(const std::string& kind) {
  static const std::map<std::string, std::string> words = {{"broken", "新しく超えた"}, {"opened", "未評価に戻った"}, {"mended", "直った"}, {"evaluated", "評価できた"}, {"worse", "比が上がった"},
                                                           {"better", "比が下がった"}, {"section", "断面だけ変わった"}, {"new", "増えた"}, {"gone", "無くなった"}};
  const auto it = words.find(kind);
  return it == words.end() ? kind : it->second;
}

std::string memberChangesJson(const std::vector<MemberChange>& changes, std::size_t most) {
  json out = {{"changed", changes.size()}, {"counts", json::object()}, {"members", json::array()}};
  const auto number = [](const std::optional<MemberState>& s) { return s && s->ratio ? json(*s->ratio) : json(nullptr); };
  const auto word = [](const std::optional<MemberState>& s, std::string MemberState::*which) { return s ? json((*s).*which) : json(nullptr); };
  for (const auto& c : changes) {
    out["counts"][c.kind] = out["counts"].value(c.kind, 0) + 1;
    if (out["members"].size() >= most) continue;
    const MemberState& m = c.any();
    out["members"].push_back({{"kind", c.kind}, {"word", memberChangeWord(c.kind)}, {"id", m.id}, {"group", m.group}, {"name", m.name}, {"storey", m.storey}, {"place", m.place},
                              {"section_before", word(c.before, &MemberState::section)}, {"section_after", word(c.after, &MemberState::section)}, {"ratio_before", number(c.before)}, {"ratio_after", number(c.after)},
                              {"status_before", word(c.before, &MemberState::status)}, {"status_after", word(c.after, &MemberState::status)}});
  }
  if (changes.size() > most) out["not_listed"] = changes.size() - most;
  return out.dump();
}
}  // namespace sbr::doc
