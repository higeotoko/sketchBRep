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
  const int maxTrials = std::max(1, a.value("max_trials", 6));
  const json quantity = parsed(checkWallQuantity(d));
  const json diagnosis = parsed(structuralDiagnostics(d, "{}"));
  json out = {{"revision", m.history().revision()},
              {"fails_before", diagnosis.value("verdict", json::object()).value("fail", 0)},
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

  // The drawn walls by storey and direction (plan box), the bays they offer.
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
  std::map<std::string, json> trials;         // a bay already tried (for another fail): its preview
  int ngNumber = 0, proposalNumber = 0;
  const auto addProposal = [&](json p, const std::string& ng) -> std::size_t {
    const std::string key = p.at("command").dump();
    if (const auto it = byArgs.find(key); it != byArgs.end()) {
      out["proposals"][it->second]["ngs"].push_back(ng);
      return it->second;
    }
    p["id"] = "f" + std::to_string(++proposalNumber);
    p["ngs"] = json::array({ng});
    out["proposals"].push_back(p);
    byArgs[key] = out["proposals"].size() - 1;
    return byArgs[key];
  };

  // Bearing walls for a short storey and direction (and side, for 四分割法).
  const auto wallProposals = [&](const std::string& ng, int storey, const std::string& direction, const json* rect) {
    struct Tried {
      json p;
      bool rowPasses;
      double have;
      int failsAfter;
    };
    std::vector<Tried> tried;
    int tried_ = 0;
    for (const std::string& kind : kinds) {
      for (const Drawn& w : drawn) {
        if (tried_ >= maxTrials) break;
        if (w.alongX != (direction == "X")) continue;
        if (rect) {
          const double rx0 = std::min((*rect)[0][0].get<double>(), (*rect)[1][0].get<double>()),
                       rx1 = std::max((*rect)[0][0].get<double>(), (*rect)[1][0].get<double>()),
                       ry0 = std::min((*rect)[0][1].get<double>(), (*rect)[1][1].get<double>()),
                       ry1 = std::max((*rect)[0][1].get<double>(), (*rect)[1][1].get<double>());
          if (w.x1 < rx0 - 1 || w.x0 > rx1 + 1 || w.y1 < ry0 - 1 || w.y0 > ry1 + 1) continue;
        }
        const json choices = bearingWallChoices(m, {w.id});
        for (const auto& iv : choices.value("intervals", json::array())) {
          if (tried_ >= maxTrials) break;
          if (iv.contains("blocked") || iv.value("storey", 0) != storey) continue;
          json args = iv.at("args");
          args["kind"] = kind;
          args["verified"] = true;
          args["preview"] = true;
          const std::string key = args.dump();
          json r;
          if (const auto seen = trials.find(key); seen != trials.end()) {
            r = seen->second;
          } else {
            ++tried_;
            try {
              r = addBearingWall(m, args);
            } catch (const std::exception& e) {
              r = {{"status", "error"}, {"error", e.what()}};
            }
            trials[key] = r;
          }
          if (r.value("status", std::string()) != "ok") continue;
          const json effect = r.value("effect", json::object());
          const json before = effect.value("wall_quantity_before", json::object()).value("row", json::object());
          const json after = effect.value("wall_quantity_after", json::object()).value("row", json::object());
          args.erase("preview");
          const double ratio = r.value("ratio", json(0.0)).is_number() ? r.at("ratio").get<double>() : 0.0;
          const std::string name = r.value("kind_name", kind);
          json p = {{"kind", "bearing_wall"},
                    {"title", std::to_string(storey) + "階 " + r.value("from", std::string()) + "〜" + r.value("to", std::string()) +
                                  " に「" + name + "」（倍率 " + metres(ratio) + "）の耐力壁を入れる"},
                    {"command", {{"command", "add_bearing_wall"}, {"args", args}}},
                    {"storey", storey},
                    {"direction", direction},
                    {"from", r.value("from", std::string())},
                    {"to", r.value("to", std::string())},
                    {"spec", {{"kind", kind}, {"name", name}, {"ratio", ratio}}},
                    {"effect", {{"row", {{"floor", before.value("floor", std::to_string(storey))}, {"direction", direction},
                                         {"required_m", before.value("required_m", json())}, {"existing_before_m", before.value("existing_m", json())},
                                         {"existing_after_m", after.value("existing_m", json())}, {"status_after", after.value("status", json())}}},
                                {"fails_before", effect.value("fails_before", 0)},
                                {"fails_after", effect.value("fails_after", 0)},
                                {"fails_fixed", effect.value("fails_fixed", json::array())},
                                {"hardware", effect.value("hardware", json())}}},
                    {"wall", r.value("wall", json::object())}};
          if (entries.contains(kind) && entries.at(kind).contains("conditions")) p["spec"]["conditions"] = entries.at(kind).at("conditions");
          const double have = after.value("existing_m", json(0.0)).is_number() ? after.at("existing_m").get<double>() : 0.0;
          tried.push_back({p, after.value("status", std::string()) == "pass", have, effect.value("fails_after", 0)});
        }
      }
    }
    std::stable_sort(tried.begin(), tried.end(), [](const Tried& p, const Tried& q) {
      if (p.failsAfter != q.failsAfter) return p.failsAfter < q.failsAfter;
      if (p.rowPasses != q.rowPasses) return p.rowPasses;
      return p.have > q.have;
    });
    int n = 0;
    for (const Tried& t : tried) {
      if (n++ >= maxPer) break;
      addProposal(t.p, ng);
    }
    return n;
  };

  // 壁量 (LAT-01).
  for (const auto& row : quantity.value("rows", json::array())) {
    if (row.value("status", std::string()) != "fail") continue;
    const std::string id = "ng" + std::to_string(++ngNumber);
    const std::string floor = row.value("floor", std::string("1")), direction = row.value("direction", std::string("X"));
    const double need = row.value("required_m", 0.0), have = row.value("existing_m", 0.0);
    out["ngs"].push_back({{"id", id}, {"rule", "LAT-01"}, {"floor", floor}, {"direction", direction}, {"need_m", need}, {"have_m", have},
                          {"text", row.value("name", floor + "階") + " " + direction + " 方向の壁量が足りません（存在 " + metres(have) +
                                       " m ＜ 必要 " + metres(need) + " m、告示1100号 第三）"}});
    if (wallProposals(id, std::atoi(floor.c_str()), direction, nullptr) == 0)
      out["not_proposed"].push_back({{"ng", id}, {"why", "耐力壁を入れられる区間が見つかりません（開口・筋かいのある区間、新しい NG が出る区間を除いた）"},
                                     {"fix", "壁を描き足すか、開口を動かしてから、もう一度案を出します"}});
  }
  // 四分割法 (LAT-02): the side whose ratio is under 1.
  for (const auto& row : quantity.value("quarter_balance", json::array())) {
    if (row.value("status", std::string()) != "fail") continue;
    const std::string floor = row.value("floor", std::string("1")), direction = row.value("direction", std::string("X"));
    for (const auto& strip : row.value("strips", json::array())) {
      const double ratio = strip.value("ratio", 1.0);
      if (!(ratio < 1.0)) continue;
      const std::string id = "ng" + std::to_string(++ngNumber);
      out["ngs"].push_back({{"id", id}, {"rule", "LAT-02"}, {"floor", floor}, {"direction", direction}, {"side", strip.value("side", std::string())},
                            {"need_m", strip.value("required_m", json())}, {"have_m", strip.value("existing_m", json())},
                            {"text", row.value("name", floor + "階") + " " + direction + " 方向の四分割法：" +
                                         (strip.value("side", std::string()) == "low" ? "下側" : "上側") + "の側端の壁量充足率 " +
                                         metres(ratio) + " ＜ 1（告示1100号 第四）"}});
      const json rect = strip.value("rect", json());
      if (wallProposals(id, std::atoi(floor.c_str()), direction, rect.is_array() && rect.size() == 2 ? &rect : nullptr) == 0)
        out["not_proposed"].push_back({{"ng", id}, {"why", "その側端に耐力壁を入れられる区間が見つかりません"},
                                       {"fix", "側端の壁を描き足すか、開口を動かしてから、もう一度案を出します"}});
    }
  }
  // check_frame's fails at a point: a column of the frame there.
  for (const auto& row : diagnosis.value("checks", json::array())) {
    if (row.value("status", std::string()) != "fail") continue;
    const std::string rule = row.value("rule", std::string());
    if (rule == "LAT-01" || rule == "LAT-02") continue;  // above, from the wall quantity's own rows
    const std::string id = "ng" + std::to_string(++ngNumber);
    out["ngs"].push_back({{"id", id}, {"rule", rule}, {"text", row.value("message", std::string())}, {"at", row.value("at", json::array())}});
    const bool columnFix = rule == "BRC-01" || rule == "TMB-01" ||
                           ((rule == "COM-02" || rule == "TMB-02") && row.value("reason_code", std::string()) == "bearing_not_found");
    int made = 0;
    if (columnFix)
      for (const auto& pt : row.value("at", json::array())) {
        if (!pt.is_array() || pt.size() < 2) continue;
        const double z = pt.size() >= 3 ? pt[2].get<double>() : 0.0;
        // under an upper column (TMB-01) or a member's end (COM-02 / TMB-02): the storey below that height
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
        addProposal({{"kind", "column"},
                     {"title", std::to_string(storey) + "階 " + r.value("at", std::string()) + " に柱を立てる（架構の柱と同じ断面）"},
                     {"command", {{"command", "add_frame_column"}, {"args", args}}},
                     {"storey", storey},
                     {"at", r.value("at", std::string())},
                     {"effect", {{"fails_before", effect.value("fails_before", 0)},
                                 {"fails_after", effect.value("fails_after", 0)},
                                 {"fails_fixed", effect.value("fails_fixed", json::array())}}}},
                    id);
        ++made;
      }
    if (made == 0)
      out["not_proposed"].push_back({{"ng", id},
                                     {"why", columnFix ? "その点に柱を立てられません（通り芯の交点でない・新しい NG が出る）" : "このアプリはこの NG の直し案をまだ作りません"},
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
