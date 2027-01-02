// Lane fix1 (docs/lanes/fix1.md), lane fix2 (docs/lanes/fix2.md): proposals for the structural fails, previewed, applied by
// ids (see StructureFixes.h).
//
// Lane fix2: the proposals are worked out from the wall calculation's rows (each wall's effective length = the ratio per
// metre of the walls of that kind already counted on that storey, else the table row's ratio, times its length), with no
// frame made again; the frame is made again ONCE, to check the chosen ones together, at apply (and its preview).
#include "sbr/doc/HouseWords.h"  // lane housefix2
#include "sbr/FrameLine.h"  // lane outerface1: by the line a timber belongs to
#include "sbr/StructureFixes.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

#include <Bnd_Box.hxx>

#include "sbr/BearingWall.h"
#include "sbr/ConstructionDiagnostics.h"
#include "sbr/ConstructionWall.h"
#include "sbr/MemberFixes.h"
#include "sbr/WallPlan.h"
#include "sbr/WallTypes.h"
#include "sbr/doc/Modeler.h"

namespace sbr::construction {
namespace {
using json = nlohmann::json;

std::string attr(const doc::Object& o, const std::string& key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
std::string metres(double v) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "%.2f", v);
  return buf;
}
json parsed(const Result<std::string>& r) { return r ? json::parse(*r) : json::object(); }

// The fails of check_structure (the NG count), as the verdict counts them.
int failCount(const doc::Document& d) {
  const json r = parsed(structuralDiagnostics(d, "{}"));
  return r.value("verdict", json::object()).value("fail", 0);
}

// The last proposals, per model: applied by id only while the model is as it was.
struct Kept {
  const doc::Modeler* m = nullptr;
  long long revision = -1;
  std::uint64_t stamp = 0;  // Document::modelStamp() (lane fuzz2)
  json proposals = json::array();
};
Kept& kept() {
  static Kept k;
  return k;
}

// The storey of a point's height: above the 2FL level (when there is one) the second.
int storeyAt(const doc::Document& d, double z) {
  for (const auto& l : d.settings().levels)
    if (l.name.find("2FL") != std::string::npos && z >= l.elevation - 1.0) return 2;
  return 1;
}
int rankOf(const std::string& mark) {
  const auto& methods = jointMethods();
  for (std::size_t k = 0; k < methods.size(); ++k)
    if (methods[k].mark == mark) return static_cast<int>(k);
  return -1;
}
}  // namespace

nlohmann::json structureFixCandidates(doc::Modeler& m, const nlohmann::json& a, const Progress& progress) {
  const auto step = [&](int percent, const std::string& what) {
    if (progress) progress(percent, what);
  };
  const doc::Document& d = m.document();
  const int maxPer = std::max(1, a.value("max_per_ng", 3));
  step(5, "壁量・四分割法を読んでいます");
  const json quantity = parsed(checkWallQuantity(d));
  step(25, "架構の確かめ（check_structure）を読んでいます");
  const json diagnosis = parsed(structuralDiagnostics(d, "{}"));
  step(55, "N値と付けた金物を読んでいます");
  const json nvalues = parsed(columnNValues(d));
  const int failsBefore = diagnosis.value("verdict", json::object()).value("fail", 0);
  // Lane fix3: the column (object id) of an N値 row of check_structure (its target: a column end's 金物 object) and the
  // end's key (column_n_values' head_key / foot_key).
  std::map<std::string, std::string> postByFrameKey;
  for (const doc::Object& o : d.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind != o.attributes.end() && (kind->second == "column" || kind->second == "through_column") && o.attributes.count("frame_key"))
      postByFrameKey[o.attributes.at("frame_key")] = o.id;
  }
  const auto nValuePost = [&](const json& row) -> std::pair<std::string, std::string> {
    const json targets = row.value("targets", json::array());
    const std::string target = targets.empty() || !targets.at(0).is_string() ? std::string() : targets.at(0).get<std::string>();
    if (target.empty()) return {};
    for (const auto& c : nvalues.value("columns", json::array()))
      for (const char* end : {"head", "foot"})
        if (c.value(std::string(end) + "_hardware", std::string()) == target) {
          const std::string column = c.value("column", std::string());
          const auto it = postByFrameKey.find(column.substr(0, column.find("（")));
          if (it != postByFrameKey.end()) return {it->second, c.value(std::string(end) + "_key", std::string())};
        }
    return {};
  };
  json out = {{"revision", m.history().revision()},
              {"fails_before", failsBefore},
              {"ngs", json::array()},
              {"proposals", json::array()},
              {"not_proposed", json::array()},
              {"basis", {{"walls", "耐力壁の種類と倍率は壁量の表の行（昭56建告1100号 別表第一・第二。add_bearing_wall の kind）"},
                         {"joints", "柱頭・柱脚の接合方法は N値計算（平12建告1460号 第二号 表三）。金物の製品は選ばない（人が金物の記号ごとに選んだ物だけを言う）"},
                         {"counted", "案の壁量は壁量の計算の行から数えた値（架構は作り直さない）。端の柱・新しい NG は「効果を確かめる」・適用の時に架構を 1 回作り直して確かめる"},
                         {"never", "柱・梁を太くする案は出さない（壁・柱・接合の案だけ）。適用するまで何も変えない"}}}};
  // The wall kinds to try: given, else the one the project's walls use most (a row of the table), else 筋かい45×90.
  std::vector<std::string> kinds;
  if (a.contains("kinds"))
    for (const auto& k : a.at("kinds")) kinds.push_back(k.get<std::string>());
  if (kinds.empty()) {
    std::map<std::string, int> used;
    for (const auto& w : quantity.value("walls", json::array()))
      if (w.contains("spec") && bearingWallKinds().at("kinds").contains(w.at("spec").get<std::string>())) ++used[w.at("spec")];
    std::string best = "brace_45x90";
    int n = 0;
    for (const auto& [k, c] : used)
      if (c > n) best = k, n = c;
    kinds.push_back(best);
  }
  // A kind's effective length per metre on a storey: from the walls of that kind already counted there (their height
  // reduction included), else the table row's ratio.
  const auto perMetre = [&](const std::string& kind, const std::string& floor) -> std::pair<double, std::string> {
    double sum = 0, len = 0;
    for (const auto& w : quantity.value("walls", json::array()))
      if (w.value("spec", std::string()) == kind && w.value("floor", std::string()) == floor && w.value("status", std::string()) == "evaluated" &&
          w.value("kind", std::string()) != "semi" &&  // the 準耐力壁 part a row may carry is not the bearing wall's
          w.value("effective_m", json()).is_number() && w.value("length_mm", 0.0) > 0)
        sum += w.at("effective_m").get<double>(), len += w.at("length_mm").get<double>() / 1000.0;
    if (len > 0) return {sum / len, "その階の同じ種類の壁の値（高さの低減を含む）"};
    const json row = bearingWallKindRow(d, kind);
    const double ratio = row.is_object() && row.value("ratio", json()).is_number() ? row.at("ratio").get<double>() : 0.0;
    return {ratio, "表の行の倍率（高さの低減は適用の時に確かめる）"};
  };
  // The grid lines by name (X.. give x, Y.. give y), to place a bay "X2/Y1"〜"X3/Y1" on the plan.
  std::map<std::string, double> lineAt;
  for (const auto& o : d.objects()) {
    if (o.kind() != doc::ObjectKind::Guide || o.name.empty()) continue;
    const auto* g = std::get_if<doc::GuideLine>(&o.recipe.base);
    if (!g) continue;
    const gp_Pnt p = g->point.Transformed(d.worldTransform(o));
    if (o.name[0] == 'X') lineAt.emplace(o.name, p.X());
    if (o.name[0] == 'Y') lineAt.emplace(o.name, p.Y());
  }
  const auto crossing = [&](const std::string& name) -> std::optional<std::pair<double, double>> {
    const auto slash = name.find('/');
    if (slash == std::string::npos) return std::nullopt;
    const auto x = lineAt.find(name.substr(0, slash)), y = lineAt.find(name.substr(slash + 1));
    if (x == lineAt.end() || y == lineAt.end()) return std::nullopt;
    return std::make_pair(x->second, y->second);
  };

  // The fails first (so each proposal can say every fail it puts right).
  struct Ng {
    std::string id, rule, floor, direction;
    double need = 0, have = 0;
    std::optional<std::array<double, 4>> rect;  // LAT-02: the side's strip (x0, y0, x1, y1)
    json row;                                   // check_structure's row
  };
  std::vector<Ng> ngs;
  int ngNumber = 0;
  for (const auto& row : quantity.value("rows", json::array())) {
    const bool byModel = wallRowModelShort(row) && row.contains("existing_m") && row.at("existing_m").is_number();  // lane oneanswer1
    if (row.value("status", std::string()) != "fail" && !byModel) continue;
    Ng n{"ng" + std::to_string(++ngNumber), "LAT-01", row.value("floor", std::string("1")), row.value("direction", std::string("X")),
         wallRowNeeded(row).value_or(0.0), row.value("existing_m", 0.0)};
    if (byModel && n.have >= n.need) continue;  // (not told how much is missing)
    out["ngs"].push_back({{"id", n.id}, {"rule", n.rule}, {"floor", n.floor}, {"direction", n.direction}, {"need_m", n.need}, {"have_m", n.have},
                          {"text", row.value("name", n.floor + "階") + " " + n.direction + " 方向の壁量が足りません（" + (byModel ? "入力をモデルの値にした時。" : "") + "存在 " + metres(n.have) +
                                       " m ＜ 必要 " + metres(n.need) + " m、告示1100号 第三）"}});
    ngs.push_back(n);
  }
  for (const auto& row : quantity.value("quarter_balance", json::array())) {
    if (row.value("status", std::string()) != "fail") continue;
    for (const auto& strip : row.value("strips", json::array())) {
      const double ratio = strip.value("ratio", 1.0);
      if (!(ratio < 1.0)) continue;
      Ng n{"ng" + std::to_string(++ngNumber), "LAT-02", row.value("floor", std::string("1")), row.value("direction", std::string("X")),
           strip.value("required_m", 0.0), strip.value("existing_m", 0.0)};
      const json r = strip.value("rect", json());
      if (r.is_array() && r.size() == 2)
        n.rect = std::array<double, 4>{std::min(r[0][0].get<double>(), r[1][0].get<double>()), std::min(r[0][1].get<double>(), r[1][1].get<double>()),
                                       std::max(r[0][0].get<double>(), r[1][0].get<double>()), std::max(r[0][1].get<double>(), r[1][1].get<double>())};
      out["ngs"].push_back({{"id", n.id}, {"rule", n.rule}, {"floor", n.floor}, {"direction", n.direction}, {"side", strip.value("side", std::string())},
                            {"need_m", n.need}, {"have_m", n.have},
                            {"text", row.value("name", n.floor + "階") + " " + n.direction + " 方向の四分割法：" +
                                         stripSideWord(d, n.direction, strip.value("side", std::string())) + "の側端の壁量充足率 " +
                                         metres(ratio) + " ＜ 1（告示1100号 第四）"}});
      ngs.push_back(n);
    }
  }
  for (const auto& row : diagnosis.value("checks", json::array())) {
    if (row.value("status", std::string()) != "fail") continue;
    const std::string rule = row.value("rule", std::string());
    if (rule == "LAT-01" || rule == "LAT-02") continue;  // from the wall quantity's own rows, above
    Ng n{"ng" + std::to_string(++ngNumber), rule};
    n.row = row;
    json entry = {{"id", n.id}, {"rule", rule}, {"text", row.value("message", std::string())}, {"at", row.value("at", json::array())}};
    // Lane fix3 (docs/lanes/fix3.md): an N値 row names its column (the object), so the window can select it and show it.
    if (rule == "N-VALUE")
      if (const auto post = nValuePost(row); !post.first.empty()) entry["column"] = post.first, entry["key"] = post.second;
    out["ngs"].push_back(entry);
    ngs.push_back(n);
  }
  const int ngTotal = static_cast<int>(ngs.size());

  // The drawn walls (plan box), outer walls first.
  struct Drawn {
    std::string id;
    bool alongX = true, exterior = false;
    double x0, y0, x1, y1;
  };
  std::vector<Drawn> drawn;
  for (const auto& o : d.objects()) {
    if (attr(o, "kind") != "wall") continue;
    const Bnd_Box b = construction::lineBounds(d, o);
    if (b.IsVoid()) continue;
    double x0, y0, z0, x1, y1, z1;
    b.Get(x0, y0, z0, x1, y1, z1);
    const auto type = construction::wallType(attr(o, "wall_type"));
    drawn.push_back({o.id, (x1 - x0) >= (y1 - y0), type && type->exterior, x0, y0, x1, y1});
  }
  std::stable_sort(drawn.begin(), drawn.end(), [](const Drawn& p, const Drawn& q) { return p.exterior > q.exterior; });
  // The free bays of each drawn wall (asked once: bearingWallChoices reads the frame and the openings).
  step(65, "耐力壁を入れられる区間を探しています");
  std::map<std::string, json> bays;
  const auto baysOf = [&](const std::string& wall) -> const json& {
    auto it = bays.find(wall);
    if (it == bays.end()) it = bays.emplace(wall, bearingWallChoices(m, {wall}).value("intervals", json::array())).first;
    return it->second;
  };

  std::map<std::string, std::size_t> byArgs;  // a proposal already made (same command): its index
  int proposalNumber = 0;
  const auto addProposal = [&](json p, const std::string& ng) {
    const std::string key = p.at("command").dump();
    if (const auto it = byArgs.find(key); it != byArgs.end()) {
      out["proposals"][it->second]["ngs"].push_back(ng);
      return;
    }
    p["id"] = "f" + std::to_string(++proposalNumber);
    p["ngs"] = json::array({ng});
    out["proposals"].push_back(p);
    byArgs[key] = out["proposals"].size() - 1;
  };
  const auto inRect = [](const std::array<double, 4>& r, const std::pair<double, double>& p) {
    return p.first >= r[0] - 1 && p.first <= r[2] + 1 && p.second >= r[1] - 1 && p.second <= r[3] + 1;
  };
  // Which fails a set of walls on one storey and direction puts right, from the rows' numbers.
  struct Bay {
    json args;
    std::string from, to;
    double length = 0, effective = 0;
    std::optional<std::pair<double, double>> mid;
    std::string replaces, kind;  // lane blankwalk6: the bearing wall taken out for it (a 片筋かい made たすき掛け), and its kind; else ""
  };
  // Lane wallsfirst2: the storey of a floor of the wall calculation by its place in the floors (an id like "F1" was read as storey 0).
  const auto storeyOfFloor = [&](const std::string& floor) {
    std::vector<std::string> order;
    for (const auto& r : quantity.value("rows", json::array()))
      if (const std::string id = r.value("floor", std::string()); std::find(order.begin(), order.end(), id) == order.end()) order.push_back(id);
    const auto it = std::find(order.begin(), order.end(), floor);
    return it == order.end() ? 0 : static_cast<int>(it - order.begin()) + 1;
  };
  const auto fixesOf = [&](int storey, const std::string& direction, const std::vector<const Bay*>& set) {
    json fixes = json::array();
    for (const Ng& n : ngs) {
      if (storeyOfFloor(n.floor) != storey || n.direction != direction || n.need <= 0) continue;
      double add = 0;
      for (const Bay* b : set)
        if (n.rule == "LAT-01" || (n.rect && b->mid && inRect(*n.rect, *b->mid))) add += b->effective;
      if ((n.rule == "LAT-01" || n.rule == "LAT-02") && n.have + add >= n.need - 1e-9) fixes.push_back(n.id);
    }
    return fixes;
  };
  const auto rowOf = [&](const std::string& floor, const std::string& direction) {
    for (const auto& r : quantity.value("rows", json::array()))
      if (r.value("floor", std::string()) == floor && r.value("direction", std::string()) == direction) return r;
    return json::object();
  };

  step(75, "直し案を数えています");
  for (const Ng& ng : ngs) {
    if (ng.rule == "LAT-01" || ng.rule == "LAT-02") {
      const int storey = storeyOfFloor(ng.floor);
      const json row = rowOf(ng.floor, ng.direction);
      const double rowHave = row.value("existing_m", 0.0), rowNeed = wallRowNeeded(row).value_or(0.0);
      std::vector<Bay> spare;  // the free bays found, for the last resort below
      for (const std::string& kind : kinds) {
        const auto [per, perBasis] = perMetre(kind, ng.floor);
        if (per <= 0) continue;
        const json kindRow = bearingWallKindRow(d, kind);
        const std::string name = kindRow.is_object() ? kindRow.value("name", kind) : kind;
        // The free bays on this storey and direction (on the short side for 四分割法), longest effect first.
        std::vector<Bay> found;
        std::set<std::string> seen;
        for (const Drawn& w : drawn) {
          if (w.alongX != (ng.direction == "X")) continue;
          if (ng.rect) {
            const auto& r = *ng.rect;
            if (w.x1 < r[0] - 1 || w.x0 > r[2] + 1 || w.y1 < r[1] - 1 || w.y0 > r[3] + 1) continue;
          }
          for (const auto& iv : baysOf(w.id)) {
            if (iv.contains("blocked") || iv.value("storey", 0) != storey) continue;
            Bay b;
            b.from = iv.value("from", std::string()), b.to = iv.value("to", std::string());
            if (!seen.insert(b.from + "|" + b.to).second) continue;
            const auto s = crossing(b.from), e = crossing(b.to);
            if (s && e) b.mid = std::make_pair((s->first + e->first) / 2, (s->second + e->second) / 2);
            if (ng.rect && b.mid && !inRect(*ng.rect, *b.mid)) continue;
            b.length = iv.value("length_mm", 0.0);
            b.effective = per * b.length / 1000.0;
            b.args = iv.at("args");
            b.args["kind"] = kind;
            b.args["verified"] = true;
            found.push_back(b);
          }
        }
        std::stable_sort(found.begin(), found.end(), [](const Bay& p, const Bay& q) { return p.effective > q.effective; });
        if (spare.empty()) spare = found;
        const auto proposal = [&](const std::vector<const Bay*>& set) {
          const json fixes = fixesOf(storey, ng.direction, set);
          double add = 0;
          std::string names;
          json commands = json::array();
          for (const Bay* b : set) {
            add += b->effective;
            names += (names.empty() ? "" : "・") + b->from + "〜" + b->to;
            commands.push_back({{"command", "add_bearing_wall"}, {"args", b->args}});
          }
          json p = {{"kind", set.size() == 1 ? "bearing_wall" : "set"},
                    {"title", set.size() == 1 ? std::to_string(storey) + "階 " + names + " に「" + name + "」の耐力壁を入れる"
                                              : std::to_string(storey) + "階 " + ng.direction + " 方向に「" + name + "」の耐力壁を " +
                                                    std::to_string(set.size()) + " 枚（" + names + "）"},
                    {"command", set.size() == 1 ? commands.at(0) : json{{"command", "set"}, {"args", {{"parts", commands}}}}},
                    {"storey", storey},
                    {"direction", ng.direction},
                    {"spec", {{"kind", kind}, {"name", name}, {"per_m", per}, {"per_m_basis", perBasis}}},
                    {"effect", {{"row", {{"floor", ng.floor}, {"direction", ng.direction}, {"required_m", rowNeed}, {"existing_before_m", rowHave},
                                         {"existing_after_m", rowHave + add}, {"status_after", rowHave + add >= rowNeed - 1e-9 ? "pass" : "fail"}}},
                                {"effective_m", add},
                                {"fixes", fixes},
                                {"ng_before", ngTotal},
                                {"ng_after", ngTotal - static_cast<int>(fixes.size())},
                                {"counted", "壁量の計算の行から数えた値（架構は作り直していない）"}}}};
          if (set.size() > 1) p["commands"] = commands;
          if (set.size() == 1) p["from"] = set.front()->from, p["to"] = set.front()->to;
          if (kindRow.is_object() && kindRow.contains("conditions")) p["spec"]["conditions"] = kindRow.at("conditions");
          return p;
        };
        int n = 0;
        for (const Bay& b : found) {
          if (n >= maxPer) break;
          addProposal(proposal({&b}), ng.id);
          ++n;
        }
        // No one wall puts it right: a set, the fewest of the free bays (longest effect first) reaching what is needed.
        const double need = ng.need, have = ng.have;
        if (!found.empty() && have + found.front().effective < need - 1e-9) {
          std::vector<const Bay*> set;
          double sum = have;
          for (const Bay& b : found) {
            if (sum >= need - 1e-9 || set.size() >= 6) break;
            set.push_back(&b);
            sum += b.effective;
          }
          if (sum >= need - 1e-9) addProposal(proposal(set), ng.id), ++n;
        }
        if (n > 0) break;  // the first kind with proposals
      }
      // Lane blankwalk6: what the free bays do not reach (none left, or too few): the 片筋かい there made たすき掛け, the fewest of them,
      // and the free bays' walls with them when that is not enough either.
      const auto reached = [&] {
        for (const auto& p : out["proposals"])
          for (const auto& id : p.at("effect").value("fixes", json::array()))
            if (id == ng.id) return true;
        return false;
      };
      if (!reached()) {
        std::vector<Bay> stronger;
        const json saved = json::parse(d.settings().wallCalculation, nullptr, false);
        for (const auto& w : saved.is_object() ? saved.value("walls", json::array()) : json::array()) {
          if (!w.is_object() || !w.contains("bearing_wall") || w.contains("spec2") || w.contains("panel")) continue;
          if (w.value("floor", std::string()) != ng.floor || w.value("direction", std::string()) != ng.direction) continue;
          const std::string spec = w.value("spec", std::string()), id = w.value("id", std::string());
          if (spec.rfind("brace_", 0) != 0 || spec.rfind("brace_cross_", 0) == 0) continue;
          const std::string cross = "brace_cross_" + spec.substr(6);
          const json now = bearingWallKindRow(d, spec), then = bearingWallKindRow(d, cross);
          if (!now.is_object() || !then.is_object() || !now.value("ratio", json()).is_number() || !then.value("ratio", json()).is_number()) continue;
          const double times = then.at("ratio").get<double>() / now.at("ratio").get<double>() - 1.0;
          const json& at = w.at("bearing_wall");
          Bay b;
          b.from = at.value("from", std::string()), b.to = at.value("to", std::string());
          for (const auto& q : quantity.value("walls", json::array()))
            if (q.value("id", std::string()) == id && q.value("status", std::string()) == "evaluated" && q.value("effective_m", json()).is_number())
              b.effective = q.at("effective_m").get<double>() * times, b.length = q.value("length_mm", 0.0);
          if (b.from.empty() || b.to.empty() || b.effective <= 1e-9) continue;
          const auto s = crossing(b.from), e = crossing(b.to);
          if (s && e) b.mid = std::make_pair((s->first + e->first) / 2, (s->second + e->second) / 2);
          if (ng.rect && (!b.mid || !inRect(*ng.rect, *b.mid))) continue;
          b.replaces = id, b.kind = cross;
          b.args = {{"from", b.from}, {"to", b.to}, {"storey", at.value("storey", storey)}, {"kind", cross}, {"verified", true}};
          if (const std::string host = at.value("host", std::string()); !host.empty() && d.find(host)) b.args["wall"] = host;
          stronger.push_back(b);
        }
        std::stable_sort(stronger.begin(), stronger.end(), [](const Bay& p, const Bay& q) { return p.effective > q.effective; });
        std::vector<const Bay*> set;
        double sum = ng.have;
        std::size_t crossed = 0;
        for (const std::vector<Bay>* from : {&stronger, &spare})
          for (const Bay& b : *from) {
            if (sum >= ng.need - 1e-9 || set.size() >= 12) break;
            set.push_back(&b);
            crossed += !b.replaces.empty();
            sum += b.effective;
          }
        if (crossed > 0 && sum >= ng.need - 1e-9) {
          std::string names, added;
          json commands = json::array();
          for (const Bay* b : set) {
            std::string& to = b->replaces.empty() ? added : names;
            to += (to.empty() ? "" : "・") + b->from + "〜" + b->to;
            if (!b->replaces.empty()) commands.push_back({{"command", "remove_bearing_wall"}, {"args", {{"id", b->replaces}}}});
          }
          for (const Bay* b : set) commands.push_back({{"command", "add_bearing_wall"}, {"args", b->args}});
          const json fixes = fixesOf(storey, ng.direction, set);
          const double add = sum - ng.have;
          const json kindRow = bearingWallKindRow(d, set.front()->kind);
          json p = {{"kind", "stronger"},
                    {"title", std::to_string(storey) + "階 " + ng.direction + " 方向の片掛けの筋かい " + std::to_string(crossed) + " か所（" + names +
                                  "）を、同じ所でたすき掛けに替える" + (added.empty() ? "" : "。空いた区間（" + added + "）にも耐力壁を入れる")},
                    {"command", {{"command", "set"}, {"args", {{"parts", commands}}}}},
                    {"commands", commands},
                    {"storey", storey},
                    {"direction", ng.direction},
                    {"spec", {{"kind", set.front()->kind}, {"name", kindRow.value("name", set.front()->kind)}}},
                    {"effect", {{"row", {{"floor", ng.floor}, {"direction", ng.direction}, {"required_m", rowNeed}, {"existing_before_m", rowHave},
                                         {"existing_after_m", rowHave + add}, {"status_after", rowHave + add >= rowNeed - 1e-9 ? "pass" : "fail"}}},
                                {"effective_m", add},
                                {"fixes", fixes},
                                {"ng_before", ngTotal},
                                {"ng_after", ngTotal - static_cast<int>(fixes.size())},
                                {"counted", "壁量の計算の行から数えた値（架構は作り直していない）。端の柱の接合方法（N値）は上がるので、「効果を確かめる」で見ます"}}}};
          if (kindRow.contains("conditions")) p["spec"]["conditions"] = kindRow.at("conditions");
          addProposal(p, ng.id);
        }
      }
      bool any = false;
      for (const auto& p : out["proposals"])
        for (const auto& id : p.at("ngs")) any = any || id == ng.id;
      if (!any)
        out["not_proposed"].push_back({{"ng", ng.id},
                                       {"why", ng.rule == "LAT-02" ? "その側端に耐力壁を入れられる区間が見つかりません（開口・筋かいのある区間を除いた）"
                                                                   : "耐力壁を入れられる区間が見つかりません（開口・筋かいのある区間を除いた）"},
                                       {"fix", "壁を描き足すか、開口を動かしてから、もう一度案を出します"}});
      continue;
    }
    const json& row = ng.row;
    const std::string& rule = ng.rule;
    // N値: the 金物 put at a column end lower than the method needed: raise it to that method (a mark of 表三).
    if (rule == "N-VALUE" && row.value("reason_code", std::string()) == "installed_joint_short") {
      const std::string target = row.value("targets", json::array()).empty() ? std::string() : row.at("targets").at(0).get<std::string>();
      std::string key, need, part, have;
      for (const auto& c : nvalues.value("columns", json::array()))
        for (const char* end : {"head", "foot"})
          if (!target.empty() && c.value(std::string(end) + "_hardware", std::string()) == target) {
            key = c.value(std::string(end) + "_key", std::string());
            need = c.value(end, std::string());
            part = std::string(end) == "head" ? "柱頭" : "柱脚";
            const json put = c.value("installed", json::object());
            have = put.contains(end) && put.at(end).is_string() ? put.at(end).get<std::string>() : std::string();
          }
      if (!key.empty() && rankOf(need) >= 0) {
        std::string product;
        for (const auto& jp : doc::Modeler::jointProductsOf(d))
          if (jp.mark == need) product = jp.product;
        std::string name;
        for (const auto& jm : jointMethods())
          if (jm.mark == need) name = jm.name;
        const std::string message = row.value("message", std::string());
        json p = {{"kind", "joint"},
                  {"title", message.substr(0, message.find("：")) + " の金物を " + have + " から " + need + "（" + name + "）に上げる" +
                                (product.empty() ? "（製品は未選定）" : "（製品：" + product + "）")},
                  {"command", {{"command", "set_column_joints"}, {"args", {{"items", json::array({{{"key", key}, {"mark", need}}})}}}}},
                  {"key", key},
                  {"part", part},
                  {"from_mark", have},
                  {"to_mark", need},
                  {"effect", {{"fixes", json::array({ng.id})}, {"ng_before", ngTotal}, {"ng_after", ngTotal - 1}}}};
        if (!product.empty()) p["product"] = product;
        if (const auto post = nValuePost(row); !post.first.empty()) p["column"] = post.first;  // lane fix3
        addProposal(p, ng.id);
        continue;
      }
    }
    // check_frame's fails at a point: a column of the frame there (checked with the frame made again at apply).
    const bool columnFix = rule == "BRC-01" || rule == "TMB-01" ||
                           ((rule == "COM-02" || rule == "TMB-02") && row.value("reason_code", std::string()) == "bearing_not_found");
    int made = 0;
    if (columnFix)
      for (const auto& pt : row.value("at", json::array())) {
        if (!pt.is_array() || pt.size() < 2) continue;
        const double z = pt.size() >= 3 ? pt[2].get<double>() : 0.0;
        const int storey = rule == "BRC-01" ? storeyAt(d, z + 1.0) : storeyAt(d, z - 50.0);
        const json c = frameColumnCandidate(m, json::array({pt[0], pt[1]}), storey);
        if (c.value("status", std::string()) != "ok") continue;
        addProposal({{"kind", "column"},
                     {"title", std::to_string(storey) + "階 " + c.value("at", std::string()) + " に柱を立てる（架構の柱と同じ断面）"},
                     {"command", {{"command", "add_frame_column"}, {"args", {{"at", {pt[0], pt[1]}}, {"storey", storey}, {"on_modified", "preserve"}}}}},
                     {"storey", storey},
                     {"at", c.value("at", std::string())},
                     {"effect", {{"fixes", json::array({ng.id})}, {"ng_before", ngTotal}, {"ng_after", ngTotal - 1},
                                 {"counted", "柱が立った後の確かめは適用の時（架構を作り直す）"}}}},
                    ng.id);
        ++made;
      }
    if (made == 0)
      out["not_proposed"].push_back({{"ng", ng.id},
                                     {"why", columnFix ? "その点に柱を立てられません（通り芯の交点でない・柱がもうある）"
                                                       : "このアプリはこの NG の直し案をまだ作りません"},
                                     {"fix", row.value("fix", std::string())}});
  }
  // N値 with no 金物 put: not evaluated, the input named (no NG, no proposal).
  int missing = 0, columns = 0;
  for (const auto& c : nvalues.value("columns", json::array())) {
    if (c.value("status", std::string()) != "evaluated") continue;
    ++columns;
    if (c.value("installed_status", std::string("missing")) == "missing") ++missing;
  }
  out["notes"] = json::array();
  if (missing > 0)
    out["notes"].push_back("N値：付けた金物の接合方法が未入力の柱 " + std::to_string(missing) + " / " + std::to_string(columns) +
                           " 本は照合していません（未評価。柱の端ごとに付けた金物の記号を入れると照合します：set_column_joints）");
  out["notes"].push_back("耐力壁の案の端の柱の接合方法（N値）・高さの低減・新しい NG は、「効果を確かめる」・適用の時に架構を 1 回作り直して出します");
  step(100, "終わりました");
  return out;
}

nlohmann::json proposeStructureFixes(doc::Modeler& m, const nlohmann::json& a, const Progress& progress) {
  if (a.contains("member")) {  // lane structview1: the 検定's, for one member
    json one = memberFixes(m, a.at("member").get<std::string>(), std::max(1, a.value("max_per_ng", 3)), progress, nullptr, a.value("group", std::string()), a.value("section", std::string()));
    int n = 0;
    for (auto& p : one["proposals"]) p["id"] = "f" + std::to_string(++n);
    one["revision"] = m.history().revision();
    kept() = {&m, m.history().revision(), m.document().modelStamp(), one.at("proposals")};
    return one;
  }
  if (a.value("plan", std::string()) == "walls") {  // lane structfig1: every wall line that is over, at once
    json all = wallPlan(m, a, progress);
    int n = 0;
    for (auto& p : all["proposals"]) p["id"] = "f" + std::to_string(++n);
    all["revision"] = m.history().revision();
    kept() = {&m, m.history().revision(), m.document().modelStamp(), all.at("proposals")};
    return all;
  }
  json out = structureFixCandidates(m, a, progress);
  kept() = {&m, m.history().revision(), m.document().modelStamp(), out.at("proposals")};
  return out;
}

nlohmann::json applyStructureFixes(doc::Modeler& m, const nlohmann::json& a, const Progress& progress) {
  const auto step = [&](int percent, const std::string& what) {
    if (progress) progress(percent, what);
  };
  const Kept& k = kept();
  if (k.m != &m || k.revision != m.history().revision() || k.stamp != m.document().modelStamp())
    throw std::runtime_error("直し案を出した後にモデルが変わりました。propose_structure_fixes でもう一度案を出します（何も変えていません）");
  if (!a.contains("ids") || !a.at("ids").is_array() || a.at("ids").empty())
    throw std::runtime_error("ids に入れる案の id（f1, f2...）を渡します");
  std::vector<json> chosen;
  for (const auto& id : a.at("ids")) {
    const auto it = std::find_if(k.proposals.begin(), k.proposals.end(), [&](const json& p) { return p.at("id") == id; });
    if (it == k.proposals.end()) throw std::runtime_error("案 " + id.dump() + " はありません（propose_structure_fixes の id）");
    chosen.push_back(*it);
  }
  // The commands: every bearing wall together (one frame made again), the columns, the 金物.
  json walls = json::array(), columns = json::array();
  std::map<std::string, std::string> joints;
  std::set<std::string> wallKeys, takenOut;  // lane blankwalk6: the walls a stronger one comes in the place of
  std::vector<json> members;  // lane structview1: a member's own, as its proposal has them
  for (const json& p : chosen) {
    if (p.contains("member")) {
      for (const json& c : p.at("commands")) members.push_back(c);
      continue;
    }
    const json parts = p.contains("commands") ? p.at("commands") : json::array({p.at("command")});
    for (const json& c : parts) {
      const std::string command = c.at("command");
      if (command == "add_bearing_wall") {
        if (wallKeys.insert(c.at("args").dump()).second) walls.push_back(c.at("args"));
      } else if (command == "remove_bearing_wall") {
        takenOut.insert(c.at("args").at("id").get<std::string>());
      } else if (command == "add_frame_column") {
        columns.push_back(c.at("args"));
      } else if (command == "set_column_joints") {
        for (const auto& it : c.at("args").at("items")) joints[it.at("key").get<std::string>()] = it.at("mark").get<std::string>();
      }
    }
  }
  const bool preview = a.value("preview", false);
  doc::Modeler scratch;
  if (preview) {
    step(5, "写しのモデルを作っています");
    scratch.copyFrom(m);
  }
  doc::Modeler& target = preview ? scratch : m;
  step(10, "今の NG を数えています");
  const int before = failCount(target.document());
  json applied = json::array(), hardware = json::array(), effects = json::array();
  for (const json& p : chosen)  // lane structgui3: what each did to the 検定比 when it was tried alone on this very model
    if (p.contains("member")) effects.push_back({{"id", p.at("id")}, {"member", p.at("member")}, {"effect", p.at("effect")}});
  const int outer = target.history().groupDepth();
  target.history().beginGroup("直し案を入れる");
  try {
    for (const std::string& id : takenOut) {
      step(20, "替える筋かいを外しています");
      removeBearingWall(target, {{"id", id}, {"preview", false}, {"on_modified", "preserve"}});
    }
    if (!walls.empty()) {
      const json r = addBearingWalls(target, {{"walls", walls}, {"preview", false}, {"on_modified", "preserve"}},
                                     [&](const std::string& what) { step(40, what); });
      hardware = r.value("effect", json::object()).value("hardware", json::array());
    }
    for (const json& c : columns) {
      step(70, "架構に柱を立てています");
      json args = c;
      args["preview"] = false;
      addFrameColumn(target, args);
    }
    if (!joints.empty()) {
      step(80, "金物の接合方法を入れています");
      if (const auto done = target.setColumnJoints(joints); !done) throw std::runtime_error(done.message());
    }
    for (const json& c : members) {
      step(80, "部材を直しています");
      runMemberFix(target, c);
    }
    for (const json& p : chosen) applied.push_back(p.at("id"));
  } catch (const std::exception& e) {
    target.history().abortTo(outer);
    throw std::runtime_error(std::string("選んだ案を入れられません（全部取り消しました）：") + e.what());
  }
  target.history().endGroup();
  step(90, "NG を数え直しています");
  const int after = failCount(target.document());
  json rows = json::array();
  const json q = parsed(checkWallQuantity(target.document()));
  for (const auto& r : q.value("rows", json::array()))
    rows.push_back({{"floor", r.value("floor", json())}, {"direction", r.value("direction", json())}, {"required_m", r.value("required_m", json())},
                    {"existing_m", r.value("existing_m", json())}, {"status", r.value("status", json())}}), carryLeftOut(r, rows.back());
  json quarter = json::array();
  for (const auto& r : q.value("quarter_balance", json::array()))
    quarter.push_back({{"floor", r.value("floor", json())}, {"direction", r.value("direction", json())}, {"status", r.value("status", json())}}), carryLeftOut(r, quarter.back());
  if (!preview) kept() = Kept{};
  step(100, "終わりました");
  return {{"preview", preview}, {"applied", applied}, {"fails_before", before}, {"fails_after", after}, {"wall_quantity", rows},
          {"quarter_balance", quarter}, {"hardware", hardware}, {"effects", effects}, {"revision", m.history().revision()}};
}
}  // namespace sbr::construction
