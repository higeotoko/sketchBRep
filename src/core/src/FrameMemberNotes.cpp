// Lane gui2 (docs/453 §2.3): the notes a member of a timber frame was made with, and the staleness of a frame made
// from walls, for the properties panel and the AI (FrameMemberNotes.h).
#include "sbr/FrameMemberNotes.h"

#include <map>
#include <string>

#include "sbr/WallFrame.h"
#include "sbr/doc/Modeler.h"

namespace sbr::construction {
using json = nlohmann::json;
using doc::Document;
using doc::Object;

namespace {
std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
const doc::GroupNode* frameGroup(const Object& o) {
  const auto* g = std::get_if<doc::GroupNode>(&o.recipe.base);
  return g && !g->constructionFrame.empty() ? g : nullptr;
}
std::string mm(const json& v) {
  if (!v.is_number()) return std::string();
  return std::to_string(static_cast<long long>(v.get<double>() + 0.5));
}
}  // namespace

doc::ObjectId frameRootOf(const Document& d, const doc::ObjectId& id) {
  for (const Object* o = d.find(id); o; o = o->parent.empty() ? nullptr : d.find(o->parent))
    if (frameGroup(*o)) return o->id;
  return {};
}

json frameMemberNotes(const Document& d, const std::vector<doc::ObjectId>& selection) {
  json out = json::array();
  for (const auto& id : selection) {
    const Object* o = d.find(id);
    if (!o) continue;
    const doc::ObjectId frame = frameRootOf(d, id);
    const std::string key = attr(*o, "frame_key"), bearing = attr(*o, "bearing_wall");
    if (frame.empty() && bearing.empty()) continue;
    json row = {{"id", id}, {"notes", json::array()}};
    if (!frame.empty()) row["frame"] = frame;
    if (!key.empty()) row["key"] = key;
    if (!bearing.empty()) row["bearing_wall"] = bearing;
    if (!frame.empty() && !key.empty()) {
      const json manifest = json::parse(frameGroup(*d.find(frame))->constructionFrame, nullptr, false);
      if (manifest.is_object()) {
        // what generate_frame kept for this member (no_head, ...)
        // (a member cut round an opening is several pieces: key/0, key/1 - the note is the stud's, key)
        const json kept = manifest.value("member_notes", json::object());
        const auto cut = key.rfind('/');
        const std::string whole = cut == std::string::npos ? key : key.substr(0, cut);
        for (const std::string& k : {key, whole})
          if (kept.is_object() && kept.contains(k)) {
            for (const auto& n : kept.at(k)) row["notes"].push_back(n);
            break;
          }
        // a frame made from walls: the beams sized for a second storey's column or wall over a room
        const json inputs = manifest.value("inputs", json::object());
        const json walls = inputs.is_object() ? inputs.value("from_walls", json::object()) : json::object();
        for (const auto& b : walls.is_object() ? walls.value("beams", json::array()) : json::array()) {
          bool mine = false;
          for (const auto& k : b.value("beams", json::array())) mine = mine || (k.is_string() && k.get<std::string>() == key);
          if (!mine) continue;
          const std::string status = b.value("status", std::string());
          std::string text;
          const json s = b.value("section", json::object());
          const std::string size = s.is_object() && s.contains("width_mm") ? mm(s.at("width_mm")) + "×" + mm(s.at("depth_mm")) : std::string();
          if (status == "要確認")
            // (lane blankwalk5: kept from when the frame was made; loads and timber given since are not in it)
            text = "2 階の柱・壁を受ける梁の断面は要確認です。今の荷重・梁の材での結果は、申請の工程 8「上の階の柱を受ける梁」に出ます。架構を作った時の判定：" + b.value("why", std::string());
          else
            text = "2 階の柱・壁を受ける梁" + (size.empty() ? std::string() : "（" + size + "）") + "：" +
                   b.value("why", std::string("表の断面から選びました"));
          if (b.contains("span_mm") && b.at("span_mm").is_number()) text += "（支点間 " + mm(b.at("span_mm")) + " mm）";
          if (b.contains("missing")) text += "。足りない情報：" + b.at("missing").dump();
          row["notes"].push_back({{"code", "upper_beam"}, {"status", status == "要確認" ? "要確認" : "参考"}, {"text", text}});
        }
      }
    }
    if (!bearing.empty())
      row["notes"].push_back({{"code", "bearing_wall"},
                              {"status", "情報"},
                              {"text", "耐力壁 " + bearing + " のために入れた部材です（外すと、この耐力壁の筋かい・面材・端の柱・土台をまとめて外します）"}});
    if (row["notes"].empty()) continue;
    out.push_back(row);
  }
  return out;
}

std::string frameInputPartName(const std::string& key) {
  static const std::map<std::string, std::string> names = {
      {"grid", "通り芯"},         {"x_bays", "通り芯"},          {"y_bays", "通り芯"},
      {"module", "モジュール"},   {"storeys", "階数"},           {"first_floor", "1 階の範囲"},
      {"second_floor", "2 階の範囲"}, {"columns", "柱"},         {"interior_sills", "内部の土台"},
      {"openings", "開口"},       {"interior_studs", "内部の間柱"}, {"no_first_storey_columns", "梁に立つ柱"},
      {"braces", "筋かい"},       {"secondary_axes", "柱を立てない通り芯"},
      {"panels", "面材の耐力壁"},  {"through_columns", "通し柱"},  {"upper_wall_beams", "2 階の壁の下の梁"},  // lane sameid1
      {"floor_openings", "床の抜き"}, {"floor_zones", "床組の区域"}, {"low_floors", "下げた床"},
      {"earth_floors", "土間"},    {"bath_floors", "浴室の床"}};
  const auto it = names.find(key);
  return it == names.end() ? key : it->second;
}

json wallFramesStale(const doc::Modeler& m) {
  const Document& d = m.document();
  bool any = false;
  for (const auto& o : d.objects())
    if (const auto* g = frameGroup(o); g && g->constructionFrame.find("\"from_walls\"") != std::string::npos) any = true;
  if (!any) return json{{"frames", json::array()}};
  return d.kept<json>("gui2:frame_from_walls_stale", [&] {
    json frames = json::array();
    for (const auto& f : frameFromWalls(m).value("frames", json::array())) {
      json row = {{"frame", f.value("frame", std::string())}, {"name", f.value("name", std::string())},
                  {"stale", f.value("stale", false)}};
      if (f.contains("changed")) row["changed"] = f.at("changed");
      if (f.contains("text")) row["text"] = f.at("text");
      frames.push_back(row);
    }
    return json{{"frames", frames}};
  });
}
}  // namespace sbr::construction
