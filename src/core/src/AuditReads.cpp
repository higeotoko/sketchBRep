// Lane mcpaudit2 (docs/lanes/mcpaudit2.md): see AuditReads.h.
#include "AuditReads.h"

#include <algorithm>
#include <stdexcept>

#include "sbr/doc/Document.h"
#include "sbr/doc/PermitApplication.h"
#include "sbr/doc/Schedules.h"

namespace sbr::api::reads {

using json = nlohmann::json;

json combinedHeight(const doc::Document& document, const json& a) {
  const auto study = doc::savedHeightStudy(document);
  if (!study) {
    const auto status = doc::heightStudyStatus(document);
    throw std::runtime_error(status.stale() ? status.issue
                                            : "高さの検討がまだありません。set_height_study で、道路斜線（road）・隣地斜線（neighbor）・北側斜線（north_rise_m）・"
                                              "高度地区（district）のうち、敷地に掛かる物を入れてから照合します");
  }
  std::vector<doc::ObjectId> parts;
  if (a.contains("ids")) {
    parts = a.at("ids").get<std::vector<doc::ObjectId>>();
    for (const auto& id : parts)
      if (!document.find(id)) throw std::runtime_error("Object not found: " + id);
  } else {
    parts = doc::combinedHeightParts(document);
  }
  const bool all = !a.contains("ids");
  const std::string hiddenNote = all ? doc::hiddenHeightNote(document) : std::string();  // docs/lanes/codereview18.md
  if (parts.empty())
    throw std::runtime_error(hiddenNote.empty() ? "照合する部材がありません。壁・屋根などを作ってから呼ぶか、ids で部材を渡します"
                                                : "照合する部材がありません。" + hiddenNote);
  const auto done = doc::compareCombinedHeight(document, *study, parts);
  if (!done) throw std::runtime_error(done.error());
  static const char* sources[] = {"road", "neighbor", "north", "district"};
  json rows = json::array();
  int over = 0, review = 0;
  for (const auto& r : done->rows) {
    over += r.excessMm && *r.excessMm > 0.01;
    review += r.needsReview;
    rows.push_back({{"id", r.id}, {"name", r.name}, {"state", r.state}, {"excess_mm", r.excessMm ? json(*r.excessMm) : json(nullptr)},
                    {"limit", r.controllingSource ? json(sources[static_cast<std::size_t>(*r.controllingSource)]) : json(nullptr)},
                    {"needs_review", r.needsReview}});
  }
  // The ones over first, as the screen's table.
  std::stable_sort(rows.begin(), rows.end(), [](const json& p, const json& q) {
    const auto value = [](const json& r) { return r.at("excess_mm").is_null() ? -1e300 : r.at("excess_mm").get<double>(); };
    return value(p) > value(q);
  });
  json out{{"parts", rows.size()}, {"over", over}, {"needs_review", review}, {"approximate", done->approximate},
           {"unconfirmed_area_m2", done->preview.unconfirmedAreaMm2 / 1e6}, {"rows", rows},
           {"about", "excess_mm は合成した制限面との鉛直の差（正は超過、負は余裕）。適合は未評価です"}};
  if (!done->zones.empty()) out["zones"] = done->zones;  // lane twozones1
  if (!hiddenNote.empty()) out["hidden"] = doc::hiddenHeightParts(document), out["hidden_note"] = hiddenNote;
  if (a.value("include_csv", false)) out["csv"] = doc::combinedHeightCsv(document, *study, *done);
  return out;
}

std::string frameCheckCsv(const json& result) {
  const auto quoted = [](const json& v) {
    const std::string s = v.is_string() ? v.get<std::string>() : v.is_null() ? std::string() : v.dump();
    std::string out = "\"";
    for (const char c : s) out += c == '"' ? "\"\"" : std::string(1, c);
    return out + "\"";
  };
  static const char* fields[] = {"rule", "status", "targets", "reason_code", "message", "measured", "required", "source", "checker_version"};
  std::string text = "\xEF\xBB\xBFrule,status,targets,reason_code,message,measured,required,source,checker_version,revision,notice\r\n";
  for (const auto& r : result.at("results")) {
    for (const char* key : fields) text += quoted(r.value(key, json())) + ",";
    text += quoted(result.value("revision", json())) + "," + quoted(r.value("notice", result.value("notice", json()))) + "\r\n";
  }
  return text;
}

json permitForm(const doc::Document& document, const json& a) {
  if (const std::string form = a.value("form", std::string("application")); form != "application" && form != "summary")
    throw std::runtime_error("'form' は application（確認申請書）か summary（建築計画概要書）です");
  const auto t = doc::permitFormTransfer(document, a.value("transfer_areas", false));
  const bool summary = a.value("form", std::string("application")) == "summary";
  const std::string wanted = a.value("state", std::string());
  json rows = json::array(), states = json::object();
  for (const auto& r : t.rows) {
    if (summary && r.applicationOnly) continue;
    states[r.state] = states.value(r.state, 0) + 1;
    if (!wanted.empty() && r.state.find(wanted) == std::string::npos) continue;
    json row{{"item", r.label}, {"value", r.value}, {"from", r.source}, {"state", r.state}};
    if (!r.outlineKey.empty()) row["confirm"] = {{"command", "set_project_outline"}, {"args", {{"items", {{r.outlineKey, r.outlineValue}}}}}};
    rows.push_back(std::move(row));
  }
  return json{{"form", summary ? "summary" : "application"}, {"new_single_building", t.newBuilding}, {"states", states}, {"rows", rows}};
}

}  // namespace sbr::api::reads
