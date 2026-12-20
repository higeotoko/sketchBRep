// Lane fix1 (docs/lanes/fix1.md): proposals for the structural fails, previewed, applied by ids (see StructureFixes.h).
#include "sbr/StructureFixes.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include <array>
#include <variant>

#include <Bnd_Box.hxx>

#include "sbr/BearingWall.h"
#include "sbr/ConstructionDiagnostics.h"
#include "sbr/ConstructionWall.h"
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
  std::uint64_t sequence = 0;
  json proposals = json::array();
};
Kept& kept() {
  static Kept k;
  return k;
}

json runProposal(doc::Modeler& target, const json& p) {
  if (p.contains("commands")) {  // a set: its walls one after another
    json last;
    for (const json& c : p.at("commands")) last = runProposal(target, json{{"command", c}});
    return last;
  }
  json args = p.at("command").at("args");
  args["preview"] = false;
  const std::string command = p.at("command").at("command");
  if (command == "add_bearing_wall") return addBearingWall(target, args);
  if (command == "add_frame_column") return addFrameColumn(target, args);
  throw std::runtime_error("unknown proposal command " + command);
}

// The storey of a point's height: above the 2FL level (when there is one) the second.
int storeyAt(const doc::Document& d, double z) {
  for (const auto& l : d.settings().levels)
    if (l.name.find("2FL") != std::string::npos && z >= l.elevation - 1.0) return 2;
  return 1;
}
}  // namespace

nlohmann::json proposeStructureFixes(doc::Modeler& m, const nlohmann::json& a) {
  const doc::Document& d = m.document();
  const int maxPer = std::max(1, a.value("max_per_ng", 3));
  const int maxTrials = std::max(1, a.value("max_trials", 4));
  const json quantity = parsed(checkWallQuantity(d));
  const json diagnosis = parsed(structuralDiagnostics(d, "{}"));
  const int failsBefore = diagnosis.value("verdict", json::object()).value("fail", 0);
  json out = {{"revision", m.history().revision()},
              {"fails_before", failsBefore},
              {"ngs", json::array()},
              {"proposals", json::array()},
              {"not_proposed", json::array()},
              {"basis", {{"walls", "耐力壁の種類と倍率は壁量の表の行（昭56建告1100号 別表第一・第二。add_bearing_wall の kind）"},
                         {"joints", "柱頭・柱脚の接合方法は N値計算（平12建告1460号 第二号 表三）。金物の製品は選ばない"},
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
  json entries = json::object();
  if (const json t = quantity.value("table_snapshot", json()); t.is_object() && t.contains("entries") && t.at("entries").is_object())
    entries = t.at("entries");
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
    json row;                                   // check_frame's row
  };
  std::vector<Ng> ngs;
  int ngNumber = 0;
  for (const auto& row : quantity.value("rows", json::array())) {
    if (row.value("status", std::string()) != "fail") continue;
    Ng n{"ng" + std::to_string(++ngNumber), "LAT-01", row.value("floor", std::string("1")), row.value("direction", std::string("X")),
         row.value("required_m", 0.0), row.value("existing_m", 0.0)};
    out["ngs"].push_back({{"id", n.id}, {"rule", n.rule}, {"floor", n.floor}, {"direction", n.direction}, {"need_m", n.need}, {"have_m", n.have},
                          {"text", row.value("name", n.floor + "階") + " " + n.direction + " 方向の壁量が足りません（存在 " + metres(n.have) +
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
                                         (strip.value("side", std::string()) == "low" ? "下側" : "上側") + "の側端の壁量充足率 " +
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
    out["ngs"].push_back({{"id", n.id}, {"rule", rule}, {"text", row.value("message", std::string())}, {"at", row.value("at", json::array())}});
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
    const Bnd_Box b = d.worldBounds(o);
    if (b.IsVoid()) continue;
    double x0, y0, z0, x1, y1, z1;
    b.Get(x0, y0, z0, x1, y1, z1);
    const auto type = construction::wallType(attr(o, "wall_type"));
    drawn.push_back({o.id, (x1 - x0) >= (y1 - y0), type && type->exterior, x0, y0, x1, y1});
  }
  std::stable_sort(drawn.begin(), drawn.end(), [](const Drawn& p, const Drawn& q) { return p.exterior > q.exterior; });

  std::map<std::string, std::size_t> byArgs;  // a proposal already made (same command): its index
  std::map<std::string, json> trials;         // a bay already tried (for another fail): its proposal (or null)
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
  // Which fails a bearing wall puts right, from the numbers tried: its storey and direction's row passing (LAT-01), its
  // side's ratio at 1 or more with the wall's effective length in the strip (LAT-02).
  const auto wallFixes = [&](int storey, const std::string& direction, const json& after, double effective,
                             const std::optional<std::pair<double, double>>& mid) {
    json fixes = json::array();
    for (const Ng& n : ngs) {
      if (std::atoi(n.floor.c_str()) != storey || n.direction != direction) continue;
      if (n.rule == "LAT-01" && after.value("status", std::string()) == "pass") fixes.push_back(n.id);
      if (n.rule == "LAT-02" && n.rect && mid && n.need > 0) {
        const auto& r = *n.rect;
        const bool in = mid->first >= r[0] - 1 && mid->first <= r[2] + 1 && mid->second >= r[1] - 1 && mid->second <= r[3] + 1;
        if (in && (n.have + effective) / n.need >= 1.0) fixes.push_back(n.id);
      }
    }
    return fixes;
  };

  for (const Ng& ng : ngs) {
    if (ng.rule == "LAT-01" || ng.rule == "LAT-02") {
      const int storey = std::atoi(ng.floor.c_str());
      struct Tried {
        json p;
        bool fixesThis;
        std::size_t fixes;
        double have;
      };
      std::vector<Tried> tried;
      int tries = 0;
      for (const std::string& kind : kinds)
        for (const Drawn& w : drawn) {
          if (tries >= maxTrials) break;
          if (w.alongX != (ng.direction == "X")) continue;
          if (ng.rect) {
            const auto& r = *ng.rect;
            if (w.x1 < r[0] - 1 || w.x0 > r[2] + 1 || w.y1 < r[1] - 1 || w.y0 > r[3] + 1) continue;
          }
          const json choices = bearingWallChoices(m, {w.id});
          for (const auto& iv : choices.value("intervals", json::array())) {
            if (tries >= maxTrials) break;
            if (iv.contains("blocked") || iv.value("storey", 0) != storey) continue;
            const auto s = crossing(iv.value("from", std::string())), e = crossing(iv.value("to", std::string()));
            std::optional<std::pair<double, double>> mid;
            if (s && e) mid = std::make_pair((s->first + e->first) / 2, (s->second + e->second) / 2);
            if (ng.rect && mid) {  // the bay itself on the short side
              const auto& r = *ng.rect;
              if (mid->first < r[0] - 1 || mid->first > r[2] + 1 || mid->second < r[1] - 1 || mid->second > r[3] + 1) continue;
            }
            json args = iv.at("args");
            args["kind"] = kind;
            args["verified"] = true;
            const std::string key = args.dump();
            json p;
            if (const auto seen = trials.find(key); seen != trials.end()) {
              p = seen->second;
            } else {
              ++tries;
              json r;
              args["preview"] = true;
              try {
                r = addBearingWall(m, args);
              } catch (const std::exception&) {
                r = json::object();
              }
              args.erase("preview");
              if (r.value("status", std::string()) == "ok") {
                const json effect = r.value("effect", json::object());
                const json before = effect.value("wall_quantity_before", json::object()).value("row", json::object());
                const json after = effect.value("wall_quantity_after", json::object()).value("row", json::object());
                const json wall = effect.value("wall_quantity_after", json::object()).value("wall", json::object());
                const double effective = wall.value("effective_m", json(0.0)).is_number() ? wall.at("effective_m").get<double>() : 0.0;
                const double ratio = r.value("ratio", json(0.0)).is_number() ? r.at("ratio").get<double>() : 0.0;
                const std::string name = r.value("kind_name", kind);
                const json fixes = wallFixes(storey, ng.direction, after, effective, mid);
                p = {{"kind", "bearing_wall"},
                     {"title", std::to_string(storey) + "階 " + r.value("from", std::string()) + "〜" + r.value("to", std::string()) +
                                   " に「" + name + "」（倍率 " + metres(ratio) + "）の耐力壁を入れる"},
                     {"command", {{"command", "add_bearing_wall"}, {"args", args}}},
                     {"storey", storey},
                     {"direction", ng.direction},
                     {"from", r.value("from", std::string())},
                     {"to", r.value("to", std::string())},
                     {"spec", {{"kind", kind}, {"name", name}, {"ratio", ratio}}},
                     {"effect", {{"row", {{"floor", before.value("floor", std::to_string(storey))}, {"direction", ng.direction},
                                          {"required_m", before.value("required_m", json())}, {"existing_before_m", before.value("existing_m", json())},
                                          {"existing_after_m", after.value("existing_m", json())}, {"status_after", after.value("status", json())}}},
                                 {"effective_m", effective},
                                 {"fixes", fixes},
                                 {"ng_before", ngTotal},
                                 {"ng_after", ngTotal - static_cast<int>(fixes.size())},
                                 {"hardware", effect.value("hardware", json())}}}};
                if (entries.contains(kind) && entries.at(kind).contains("conditions")) p["spec"]["conditions"] = entries.at(kind).at("conditions");
              }
              trials[key] = p;
            }
            if (p.is_null() || p.empty()) continue;
            const json& fixes = p.at("effect").at("fixes");
            const bool mine = std::find(fixes.begin(), fixes.end(), json(ng.id)) != fixes.end();
            const json& row = p.at("effect").at("row");
            tried.push_back({p, mine, fixes.size(), row.value("existing_after_m", json(0.0)).is_number() ? row.at("existing_after_m").get<double>() : 0.0});
          }
        }
      std::stable_sort(tried.begin(), tried.end(), [](const Tried& p, const Tried& q) {
        if (p.fixesThis != q.fixesThis) return p.fixesThis;
        if (p.fixes != q.fixes) return p.fixes > q.fixes;
        return p.have > q.have;
      });
      int n = 0;
      for (const Tried& t : tried) {
        if (n >= maxPer) break;
        addProposal(t.p, ng.id);
        ++n;
      }
      // No one wall puts it right: a set, the fewest of the walls tried (longest effect first) whose lengths reach what
      // is needed (the storey's row, or the side's strip), tried together on a copy: its NG count is the copy's, not an
      // estimate.
      if (!tried.empty() && !tried.front().fixesThis) {
        std::vector<const Tried*> order;
        for (const Tried& t : tried) order.push_back(&t);
        std::stable_sort(order.begin(), order.end(), [](const Tried* p, const Tried* q) {
          return p->p.at("effect").value("effective_m", 0.0) > q->p.at("effect").value("effective_m", 0.0);
        });
        double sum = ng.have;
        json commands = json::array(), titles = json::array(), parts = json::array();
        for (const Tried* t : order) {
          if (sum >= ng.need - 1e-9 || commands.size() >= 4) break;
          sum += t->p.at("effect").value("effective_m", 0.0);
          commands.push_back(t->p.at("command"));
          titles.push_back(t->p.value("from", std::string()) + "〜" + t->p.value("to", std::string()));
          parts.push_back(t->p);
        }
        if (sum >= ng.need - 1e-9 && commands.size() >= 2) {
          doc::Modeler copy;
          copy.copyFrom(m);
          bool stood = true;
          const int ngsBefore = ngTotal;
          try {
            copy.history().beginGroup("set");
            for (const json& c : commands) runProposal(copy, json{{"command", c}});
            copy.history().endGroup();
          } catch (const std::exception&) {
            stood = false;
          }
          if (stood) {
            const json q = parsed(checkWallQuantity(copy.document()));
            int left = 0;  // the fails of the copy counted as the NGs are (rows, sides, frame rows)
            for (const auto& r : q.value("rows", json::array())) left += r.value("status", std::string()) == "fail";
            for (const auto& r : q.value("quarter_balance", json::array()))
              if (r.value("status", std::string()) == "fail")
                for (const auto& st : r.value("strips", json::array())) left += st.value("ratio", 1.0) < 1.0;
            const json dg = parsed(structuralDiagnostics(copy.document(), "{}"));
            for (const auto& r : dg.value("checks", json::array()))
              if (r.value("status", std::string()) == "fail" && r.value("rule", std::string()) != "LAT-01" && r.value("rule", std::string()) != "LAT-02")
                left += r.value("count", 1);
            std::string names;
            for (const auto& t : titles) names += (names.empty() ? "" : "・") + t.get<std::string>();
            const json& first = parts.at(0);
            json row = first.at("effect").at("row");
            for (const auto& r : q.value("rows", json::array()))
              if (r.value("floor", std::string()) == ng.floor && r.value("direction", std::string()) == ng.direction)
                row["existing_after_m"] = r.value("existing_m", json()), row["status_after"] = r.value("status", json());
            addProposal({{"kind", "set"},
                         {"title", std::to_string(storey) + "階 " + ng.direction + " 方向に「" + first.at("spec").value("name", std::string()) + "」の耐力壁を " +
                                       std::to_string(commands.size()) + " 枚（" + names + "）"},
                         {"commands", commands},
                         {"command", {{"command", "set"}, {"args", {{"parts", commands}}}}},
                         {"storey", storey},
                         {"direction", ng.direction},
                         {"spec", first.at("spec")},
                         {"parts", parts},
                         {"effect", {{"ng_before", ngsBefore}, {"ng_after", left}, {"tried_together", true},
                                     {"row", row}, {"side_after_m", sum}, {"side_need_m", ng.need}}}},
                        ng.id);
          }
        }
      }
      if (n == 0)
        out["not_proposed"].push_back({{"ng", ng.id},
                                       {"why", ng.rule == "LAT-02" ? "その側端に耐力壁を入れられる区間が見つかりません（開口・筋かいのある区間、新しい NG が出る区間を除いた）"
                                                                   : "耐力壁を入れられる区間が見つかりません（開口・筋かいのある区間、新しい NG が出る区間を除いた）"},
                                       {"fix", "壁を描き足すか、開口を動かしてから、もう一度案を出します"}});
      continue;
    }
    // check_frame's fails at a point: a column of the frame there.
    const json& row = ng.row;
    const std::string& rule = ng.rule;
    const bool columnFix = rule == "BRC-01" || rule == "TMB-01" ||
                           ((rule == "COM-02" || rule == "TMB-02") && row.value("reason_code", std::string()) == "bearing_not_found");
    int made = 0;
    if (columnFix)
      for (const auto& pt : row.value("at", json::array())) {
        if (!pt.is_array() || pt.size() < 2) continue;
        const double z = pt.size() >= 3 ? pt[2].get<double>() : 0.0;
        // a brace's storey is where it is; under an upper column (TMB-01) or a member's end (COM-02 / TMB-02): the storey below
        const int storey = rule == "BRC-01" ? storeyAt(d, z + 1.0) : storeyAt(d, z - 50.0);
        json args = {{"at", {pt[0], pt[1]}}, {"storey", storey}, {"preview", true}, {"on_modified", "preserve"}};
        json r;
        try {
          r = addFrameColumn(m, args);
        } catch (const std::exception&) {
          continue;
        }
        if (r.value("status", std::string()) != "ok") continue;
        args.erase("preview");
        const json effect = r.value("effect", json::object());
        bool fixed = false;
        for (const auto& f : effect.value("fails_fixed", json::array())) fixed = fixed || f.value("rule", std::string()) == rule;
        addProposal({{"kind", "column"},
                     {"title", std::to_string(storey) + "階 " + r.value("at", std::string()) + " に柱を立てる（架構の柱と同じ断面）"},
                     {"command", {{"command", "add_frame_column"}, {"args", args}}},
                     {"storey", storey},
                     {"at", r.value("at", std::string())},
                     {"effect", {{"fixes", fixed ? json::array({ng.id}) : json::array()},
                                 {"ng_before", ngTotal},
                                 {"ng_after", ngTotal - (fixed ? 1 : 0)},
                                 {"fails_fixed", effect.value("fails_fixed", json::array())}}}},
                    ng.id);
        ++made;
      }
    if (made == 0)
      out["not_proposed"].push_back({{"ng", ng.id},
                                     {"why", columnFix ? "その点に柱を立てられません（通り芯の交点でない・新しい NG が出る・下に受けが無い）"
                                                       : "このアプリはこの NG の直し案をまだ作りません"},
                                     {"fix", row.value("fix", std::string())}});
  }
  // The N value: it chooses each column's 接合方法 (never a fail); said once.
  out["notes"] = json::array(
      {"N値（告示1460号）は柱ごとに接合方法（い）〜（ぬ）を選ぶ物で、NG にはなりません。耐力壁の案には、端の柱の接合方法（effect.hardware）を付けています。金物の製品は選びません"});
  kept() = {&m, m.history().revision(), m.document().sequence(), out.at("proposals")};
  return out;
}

nlohmann::json applyStructureFixes(doc::Modeler& m, const nlohmann::json& a) {
  const Kept& k = kept();
  if (k.m != &m || k.revision != m.history().revision() || k.sequence != m.document().sequence())
    throw std::runtime_error("直し案を出した後にモデルが変わりました。propose_structure_fixes でもう一度案を出します（何も変えていません）");
  if (!a.contains("ids") || !a.at("ids").is_array() || a.at("ids").empty())
    throw std::runtime_error("ids に入れる案の id（f1, f2...）を渡します");
  std::vector<json> chosen;
  for (const auto& id : a.at("ids")) {
    const auto it = std::find_if(k.proposals.begin(), k.proposals.end(), [&](const json& p) { return p.at("id") == id; });
    if (it == k.proposals.end()) throw std::runtime_error("案 " + id.dump() + " はありません（propose_structure_fixes の id）");
    chosen.push_back(*it);
  }
  const bool preview = a.value("preview", false);
  doc::Modeler scratch;
  if (preview) scratch.copyFrom(m);
  doc::Modeler& target = preview ? scratch : m;
  const int before = failCount(target.document());
  json applied = json::array();
  const bool nested = target.history().inGroup();
  target.history().beginGroup("直し案を入れる");
  try {
    for (const json& p : chosen) {
      try {
        runProposal(target, p);
      } catch (const std::exception& e) {
        throw std::runtime_error("案 " + p.at("id").get<std::string>() + "（" + p.value("title", std::string()) + "）を入れられません：" + e.what() +
                                 "（全部取り消しました。ほかの案と一緒だと成り立たない時は、1 つずつ入れます）");
      }
      applied.push_back(p.at("id"));
    }
  } catch (...) {
    if (!nested) target.history().abortGroup();
    throw;
  }
  target.history().endGroup();
  const int after = failCount(target.document());
  json rows = json::array();
  const json q = parsed(checkWallQuantity(target.document()));
  for (const auto& r : q.value("rows", json::array()))
    rows.push_back({{"floor", r.value("floor", json())}, {"direction", r.value("direction", json())}, {"required_m", r.value("required_m", json())},
                    {"existing_m", r.value("existing_m", json())}, {"status", r.value("status", json())}});
  json quarter = json::array();
  for (const auto& r : q.value("quarter_balance", json::array()))
    quarter.push_back({{"floor", r.value("floor", json())}, {"direction", r.value("direction", json())}, {"status", r.value("status", json())}});
  if (!preview) kept() = Kept{};
  return {{"preview", preview}, {"applied", applied}, {"fails_before", before}, {"fails_after", after},
          {"wall_quantity", rows}, {"quarter_balance", quarter}, {"revision", m.history().revision()}};
}
}  // namespace sbr::construction
