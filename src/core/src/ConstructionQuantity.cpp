#include "sbr/ConstructionQuantity.h"

#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <algorithm>
#include <cmath>
#include <functional>
#include <iomanip>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <sstream>

#include "CheckMemo.h"  // lane calcspeed1
#include "sbr/ConstructionFrame.h"
#include "sbr/ConstructionGuide.h"
#include "sbr/ConstructionRoofParts.h"
#include "sbr/KernelError.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/geom/Measure.h"

namespace sbr::construction {
namespace {
using namespace doc;
using json = nlohmann::json;
std::string attr(const Object& o, const std::string& key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? "" : it->second;
}
double rounded(double v) { return std::round(v * 1000) / 1000; }
json xyz(const gp_Pnt& p) { return {p.X(), p.Y(), p.Z()}; }
// Lane ownerans1 (the owner's answer 2026-12-16: 符号の頭文字は「慣習的なわかりやすいものを」): one rule, roles.json
// mark_prefix (the same letters here when a project's table has none): the letters every structural drawing reads the
// same (RC・S 造の構造図の凡例の字, used in timber structural drawings too): C 柱, G 梁 (大梁: 床梁・小屋梁・登り梁), B 小梁
// (the 2 階床の小梁, floor_beam_grade 小梁: roles.json secondary_mark_prefix); the members a timber frame has of its own,
// which have no such letters, by their names' romaji (DD 土台 ...: two letters, so 「DO」 is not read 「D0」), and the
// small members' one letters as before (J 根太・R 垂木・S 間柱・D 筋かい・P 合板・K 転び止め). The drawings say every
// letter's name (「部材符号の頭の字」, the 部材符号表's 名称).
std::string prefix(const std::string& role, const json& roles, bool secondary = false) {
  if (roles.contains(role)) {
    const auto& r = roles.at(role);
    if (secondary && r.contains("secondary_mark_prefix")) return r.at("secondary_mark_prefix").get<std::string>();
    if (r.contains("mark_prefix")) return r.at("mark_prefix").get<std::string>();
  }
  static const std::map<std::string, std::string> letters = {
      {"column", "C"},       {"through_column", "TC"}, {"floor_beam", "G"},       {"roof_beam", "G"},
      {"sloped_beam", "G"},  {"sill", "DD"},          {"floor_girder", "OB"},    {"floor_post", "YT"},
      {"rim_beam", "DS"},    {"eave_beam", "KG"},     {"roof_post", "KT"},       {"purlin", "MY"},
      {"ridge", "MN"},       {"hip_rafter", "SG"},    {"valley_rafter", "TG"},   {"rafter_hanger", "TK"},
      {"horizontal_brace", "HU"}, {"lintel", "MG"},   {"window_sill", "MD"},     {"wall_panel", "PN"},
      {"panel_blocking", "DT"}, {"joist", "J"},       {"rafter", "R"},           {"floor_sheathing", "P"},
      {"stud", "S"},         {"brace", "D"},          {"blocking", "K"},      {"eave_arm", "UN"},
      {"verge_arm", "UK"},   {"fascia", "HK"},        {"roof_sheathing", "NJ"}};  // lane roofparts1
  if (secondary && role == "floor_beam") return "B";
  const auto it = letters.find(role);
  return it == letters.end() ? "B" : it->second;  // the other beams
}
std::string csv(const std::string& s) {
  std::string out = "\"";
  for (char c : s) {
    out += c;
    if (c == '"') out += '"';
  }
  return out + '"';
}
}  // namespace
// Lane perfdrawings2 (docs/lanes/perfdrawings2.md): one drawing set asks for the same take-off again and again (every
// 軸組図 for its members' marks, the tables of materials, joints and hardware: 21 times on 例題H, 0.6 s each): kept with
// the document while it is the same, per options (Document::kept, as foundationSupports).
static Result<std::string> takeOffMade(const doc::Document& d, const std::string& text);
Result<std::string> takeOff(const doc::Document& d, const std::string& text) {
  return d.kept<Result<std::string>>("take_off:" + text, [&] { return takeOffMade(d, text); });
}
static Result<std::string> takeOffMade(const doc::Document& d, const std::string& text) {
  const checkmemo::Pass pass;  // lane calcspeed1
  try {
    const auto options = json::parse(text);
    if (!options.is_object()) throw std::runtime_error("take_off options must be an object");
    if (options.value("system", std::string("timber")) != "timber")
      throw std::runtime_error("Only timber take-off is implemented");
    const auto patch = d.settings().constructionOverrides.find("timber");
    const auto data = json::parse(
        guideData("timber", patch == d.settings().constructionOverrides.end() ? "{}" : patch->second));
    const auto& roles = data.at("roles").at("entries");
    const std::string within = options.value("within", std::string());
    if (!within.empty() && (!d.find(within) || !d.find(within)->isContainer()))
      throw std::runtime_error("within must name a group");
    std::set<std::string> tags;
    if (options.contains("tags")) {
      if (!options.at("tags").is_array()) throw std::runtime_error("tags must be an array");
      for (const auto& t : options.at("tags")) tags.insert(t.get<std::string>());
    }
    if (options.contains("stock_length")) {
      const double value = options.at("stock_length").get<double>();
      if (!std::isfinite(value) || value <= 0)
        throw std::runtime_error("stock_length must be finite and positive");
    }
    const bool visibleOnly = options.value("visible_only", false);
    json parts = json::array(), excluded = json::array();
    std::map<std::string, json> grouped;
    std::map<std::string, double> stockByFrame;
    for (const auto& o : d.objects()) {
      const auto* g = std::get_if<GroupNode>(&o.recipe.base);
      if (!g || g->constructionFrame.empty()) continue;
      const auto manifest = json::parse(g->constructionFrame, nullptr, false);
      if (manifest.is_object() && manifest.contains("inputs") &&
          manifest.at("inputs").contains("stock_length"))
        stockByFrame[o.id] = manifest.at("inputs").at("stock_length").get<double>();
    }
    int count = 0, unmeasured = 0;
    double designTotal = 0, netTotal = 0;
    for (const auto& o : d.objects()) {
      if (o.isContainer() || (!within.empty() && !d.isAncestor(within, o.id)) ||
          (!tags.empty() && !tags.count(o.layer)) || (visibleOnly && !d.isVisible(o.id)))
        continue;
      Object semantic = o;
      bool assembly = false;
      if (const auto* ref = std::get_if<ComponentInstance>(&o.recipe.base)) {
        const auto* definition = d.findDefinition(ref->definitionId);
        if (definition) {
          if (definition->objects.size() == 1 &&
              std::holds_alternative<LinearMember>(definition->objects[0].recipe.base)) {
            for (const auto* key : {"kind", "material_class", "display_only"})
              if (!semantic.attributes.count(key) && definition->objects[0].attributes.count(key))
                semantic.attributes[key] = definition->objects[0].attributes.at(key);
          } else {
            const bool containsTimber =
                std::any_of(definition->objects.begin(), definition->objects.end(),
                            [](const Object& child) { return attr(child, "material_class") == "timber"; });
            assembly = containsTimber || attr(o, "material_class") == "timber";
            if (assembly) {
              semantic.attributes["material_class"] = "timber";
              semantic.attributes["kind"] = "unclassified";
            }
          }
        }
      }
      if (attr(semantic, "display_only") == "true") {
        excluded.push_back({{"id", o.id}, {"reason_code", "display_only"}, {"role", attr(o, "kind")}});
        continue;
      }
      if (attr(semantic, "material_class") != "timber") continue;
      ++count;
      auto own = frameMemberObject(d, semantic);
      // A mirrored simple placement still has the same dimensions. Express
      // its design axis in that placement's reflected coordinates.
      gp_Trsf mirror;
      if (const auto* ref = std::get_if<ComponentInstance>(&o.recipe.base);
          ref && ref->mirrored && ref->stretches.empty()) {
        Object plain = semantic;
        std::get<ComponentInstance>(plain.recipe.base).mirrored = false;
        own = frameMemberObject(d, plain);
        mirror = componentMirror();
      }
      const Object& expanded = own ? *own : semantic;
      const auto* member = std::get_if<LinearMember>(&expanded.recipe.base);
      const bool measured = member && expanded.recipe.modifiers.empty();
      const std::string role = attr(semantic, "kind").empty() ? "unclassified" : attr(semantic, "kind");
      // Lane ownerans1: a 2 階床の小梁 (floor_beam_grade 小梁, lane floorfound) is marked B, its name 床小梁.
      const bool secondary = role == "floor_beam" && attr(semantic, "floor_beam_grade") == "小梁";
      const std::string roleName = secondary && roles.contains(role) && roles.at(role).contains("secondary_name")
                                       ? roles.at(role).at("secondary_name").get<std::string>()
                                   : roles.contains(role) ? roles.at(role).at("name").get<std::string>()
                                   : role == "unclassified"
                                       ? (assembly ? "複合部品・内訳未評価" : "用途未分類")
                                       : role;
      double stock = data.at("presets").at("entries").at("stock_length").at("value");
      std::string stockBasis = "project_preset";
      for (auto parent = o.parent; !parent.empty();) {
        if (stockByFrame.count(parent)) {
          stock = stockByFrame.at(parent);
          stockBasis = "frame_input";
          break;
        }
        const auto* p = d.find(parent);
        if (!p) break;
        parent = p->parent;
      }
      // Lane nobori2: a role's own stock length (roles.json "stock_length", the 登り梁's 6 m piece).
      if (roles.contains(role) && roles.at(role).contains("stock_length")) {
        stock = roles.at(role).at("stock_length").get<double>();
        stockBasis = "role_stock";
      }
      if (options.contains("stock_length")) {
        stock = options.at("stock_length").get<double>();
        stockBasis = "take_off_input";
      }
      if (!std::isfinite(stock) || stock <= 0)
        throw std::runtime_error("stock_length must be finite and positive");
      json part = {{"id", o.id},
                   {"role", role},
                   {"secondary", secondary},
                   {"role_name", roleName},
                   {"tag", o.layer},
                   {"count", 1},
                   {"status", measured ? "measured" : "not_evaluated"},
                   {"length_mm", nullptr},
                   {"width_mm", nullptr},
                   {"depth_mm", nullptr},
                   {"design_volume_m3", nullptr},
                   {"net_volume_m3", nullptr},
                   {"stock_length_mm", nullptr},
                   {"stock_basis", stockBasis},
                   {"section", "未評価"},
                   {"unit", assembly || role == "unclassified" ? "個"
                            : role == "floor_sheathing"        ? "枚"
                            : role == "roof_sheathing"         ? "面"  // lane roofparts1: a roof plane's boards, by its area
                                                               : "本"}};
      const auto world = d.worldTransform(o);
      gp_Pnt at = gp::Origin();
      const auto bounds = d.worldBounds(o);
      if (!bounds.IsVoid()) {
        double x, y, z, X, Y, Z;
        bounds.Get(x, y, z, X, Y, Z);
        at = gp_Pnt((x + X) / 2, (y + Y) / 2, (z + Z) / 2);
      }
      if (!assembly && TopExp_Explorer(o.shape, TopAbs_SOLID).More()) {
        TopTools_IndexedMapOfShape solids;
        TopExp::MapShapes(d.worldShape(o), TopAbs_SOLID, solids);
        double volume = 0;
        for (int i = 1; i <= solids.Extent(); ++i) {
          // Lane calcspeed1: kept by the solid's content and placement (CheckMemo.h): after an edit only what changed is measured.
          const TopoDS_Shape& solid = solids(i);
          volume += std::abs(checkmemo::remember("volume", checkmemo::shapeKey(solid), std::function<double()>([&] { return geom::volume(solid); }))) / 1e9;
        }
        if (std::isfinite(volume) && volume > 0) {
          part["net_volume_m3"] = volume;
          netTotal += volume;
        }
      }
      json given = json::object();  // lane roofparts1, roofmat1: the 材料・仕上げ・留め方 given with a 野地板 or a 鼻隠し
      for (const char* key : {"part_material", "part_finish", "part_fixing"})
        if (o.attributes.count(key)) part[key] = given[key] = o.attributes.at(key);
      std::string key = role + "/unknown/" + o.id;
      if (measured) {
        gp_Trsf pose = d.parentTransform(o) * expanded.transform;
        if (const auto* ref = std::get_if<ComponentInstance>(&o.recipe.base); ref && ref->mirrored)
          pose = world * mirror * o.transform.Inverted() * expanded.transform;
        const auto a = member->start.Transformed(pose), b = member->end.Transformed(pose);
        at = gp_Pnt((a.X() + b.X()) / 2, (a.Y() + b.Y()) / 2, (a.Z() + b.Z()) / 2);
        const double scale = std::abs(pose.ScaleFactor());
        const double length = a.Distance(b), width = member->section.width * scale,
                     depth = member->section.depth * scale;
        const auto face = geom::makeSectionFace(member->section, gp_Ax3());
        if (!face) throw std::runtime_error(face.error());
        const double volume = geom::area(*face) * scale * scale * length / 1e9;
        part["length_mm"] = length;
        part["width_mm"] = width;
        part["depth_mm"] = depth;
        part["design_volume_m3"] = volume;
        designTotal += volume;
        part["axis_start"] = xyz(a);
        part["axis_end"] = xyz(b);
        std::ostringstream section;
        section << std::setprecision(10) << width << "×" << depth;
        part["section"] = section.str();
        part["catalog"] = member->section.catalog;
        // A1-15: a one-piece role (通し柱 etc., roles.json "jointless") longer than the stock is one long
        // piece of its own length, not stock pieces joined.
        const bool longPiece = roles.contains(role) && roles.at(role).value("jointless", false) &&
                               length > stock + tolerance::kLinear;
        if (longPiece) {
          stock = rounded(length);
          part["stock_basis"] = "jointless_long_member";
        }
        if (role != "floor_sheathing" && role != "roof_sheathing") part["stock_length_mm"] = stock;
        auto sectionKey = json::parse(doc::objectStateJson(expanded)).at("recipe").at("base").at("section");
        sectionKey["width"] = rounded(width);
        sectionKey["depth"] = rounded(depth);
        for (const auto* field : {"web", "flange", "radius"})
          if (sectionKey.contains(field))
            sectionKey[field] = rounded(sectionKey.at(field).get<double>() * scale);
        if (sectionKey.contains("loops"))
          for (auto& loop : sectionKey["loops"])
            for (auto& at : loop) {
              at[0] = rounded(at[0].get<double>() * scale);
              at[1] = rounded(at[1].get<double>() * scale);
            }
        sectionKey.erase("label");
        if (member->section.kind != geom::Section::Kind::Rectangle)
          part["section"] = geom::sectionName(member->section) + " (" + section.str() + ")";
        key = json{{"section_shape", sectionKey},
                   {"role", role},
                   {"secondary", secondary},
                   {"kind", geom::toString(member->section.kind)},
                   {"catalog", member->section.catalog},
                   {"width", rounded(width)},
                   {"depth", rounded(depth)},
                   {"length", rounded(length)},
                   {"stock", role == "floor_sheathing" ? json(nullptr) : json(stock)}}
                  .dump();
        // Lane roofparts1: a roof plane's 野地板 (its outline pushed out by its thickness): one row per thickness, with its area.
        if (role == "roof_sheathing") {
          std::ostringstream thick;
          thick << std::setprecision(10) << rounded(length);
          part["section"] = "厚" + thick.str();
          part["thickness_mm"] = rounded(length);
          part["area_m2"] = volume * 1000 / length;
          for (const char* none : {"length_mm", "width_mm", "depth_mm"}) part[none] = nullptr;
          key = json{{"role", role}, {"thickness", rounded(length)}, {"material", part.value("part_material", std::string())}}.dump();
        }
        // Lane roofmat1: roofs with values of their own are rows of their own (one row said the first one's 材料 for all).
        if (materialWithPart(role) && !given.empty()) key += given.dump();
      } else {
        ++unmeasured;
        part["reason_code"] =
            assembly ? "component_member_breakdown_unavailable" : "member_dimensions_unavailable_or_edited";
      }
      if (part["net_volume_m3"].is_null()) {
        part["net_reason_code"] = "closed_solid_unavailable";
      }
      part["position"] = xyz(at);
      part["group_key"] = key;
      auto& row = grouped[key];
      if (row.is_null()) {
        row = part;
        row["count"] = 0;
        row["ids"] = json::array();
        row["tags"] = json::array();
        row["total_length_mm"] = measured && !part["length_mm"].is_null() ? json(0.0) : json(nullptr);
        if (part.contains("area_m2")) row["area_m2"] = 0.0;
        row["net_volume_m3"] = 0.0;
        row["net_volume_complete"] = true;
        row["design_volume_m3"] = measured ? json(0.0) : json(nullptr);
      }
      row["count"] = row.at("count").get<int>() + 1;
      row["ids"].push_back(o.id);
      if (std::find(row["tags"].begin(), row["tags"].end(), o.layer) == row["tags"].end())
        row["tags"].push_back(o.layer);
      if (part.contains("area_m2")) row["area_m2"] = row.at("area_m2").get<double>() + part.at("area_m2").get<double>();
      if (measured && !part["length_mm"].is_null())
        row["total_length_mm"] = row.at("total_length_mm").get<double>() + part.at("length_mm").get<double>();
      if (measured)
        row["design_volume_m3"] =
            row.at("design_volume_m3").get<double>() + part.at("design_volume_m3").get<double>();
      if (!part["net_volume_m3"].is_null())
        row["net_volume_m3"] = row.at("net_volume_m3").get<double>() + part.at("net_volume_m3").get<double>();
      else
        row["net_volume_complete"] = false;
      parts.push_back(std::move(part));
    }
    json rows = json::array();
    std::map<std::string, int> counters;
    std::map<std::string, std::string> marks;
    // Lane drawmarks (M-8, B-05「どこから見ても同じ物」): the marks are numbered over the whole model, so a member has
    // the same mark on every drawing and table whatever each one shows (a 伏図 takes one tag, a 軸組図 six: before,
    // each numbered its own members from 01, and a beam was B03 on one and B07 on the other). A take-off of a part
    // of the model takes its members' marks from the whole one (with the same stock length).
    std::map<std::string, std::string> wholeMarks;  // id -> mark
    std::map<std::string, std::string> kindMarks;   // lane plainframe1: a role's section and material -> mark
    if (!tags.empty() || !within.empty() || visibleOnly) {
      json whole = json::object();
      if (options.contains("stock_length")) whole["stock_length"] = options.at("stock_length");
      if (const auto made = takeOff(d, whole.dump())) {
        const auto report = json::parse(*made);
        for (const auto& part : report.at("parts"))
          wholeMarks[part.at("id").get<std::string>()] = part.at("mark").get<std::string>();
      }
    }
    for (auto& [key, row] : grouped) {
      const auto code = prefix(row.at("role"), roles, row.value("secondary", false));
      // Lane plainframe1: a mark per section, material and grade of a role, not per length too (the rows stay per length: the
      // take-off's and the cutting's): one 符号 for what is one timber to the reader of the drawing.
      const std::string kind = code + "|" + row.value("section", std::string()) + "|" + (row.contains("part_material") ? row.at("part_material").dump() : std::string()) +
                               (row.contains("section") ? std::string() : "|" + key);
      const auto had = kindMarks.find(kind);
      std::ostringstream mark;
      if (had != kindMarks.end()) mark << had->second;
      else mark << code << std::setfill('0') << std::setw(2) << ++counters[code];
      kindMarks.emplace(kind, mark.str());
      if (!wholeMarks.empty() && !row.at("ids").empty())
        if (const auto it = wholeMarks.find(row.at("ids").front().get<std::string>()); it != wholeMarks.end()) {
          mark.str(it->second);
        }
      row["mark"] = mark.str();
      marks[key] = mark.str();
      row["stock_equivalent"] = nullptr;
      row["stock_lower_bound"] = nullptr;
      if (!row["stock_length_mm"].is_null()) {
        const double equivalent =
            row.at("total_length_mm").get<double>() / row.at("stock_length_mm").get<double>();
        row["stock_equivalent"] = equivalent;
        row["stock_lower_bound"] = std::ceil(equivalent - 1e-9);
        row["joint_required"] =
            row.at("length_mm").get<double>() > row.at("stock_length_mm").get<double>() + tolerance::kLinear;
        if (row.at("stock_basis") == "jointless_long_member") {  // one long piece each
          row["stock_equivalent"] = row.at("count");
          row["stock_lower_bound"] = row.at("count");
          row["joint_required"] = false;
        }
      }
      if (!row.at("net_volume_complete").get<bool>()) row["net_volume_m3"] = nullptr;
      row.erase("position");
      row.erase("axis_start");
      row.erase("axis_end");
      row.erase("id");
      row.erase("tag");
      row.erase("group_key");
      rows.push_back(row);
    }
    for (auto& part : parts) {
      part["mark"] = marks.at(part.at("group_key"));
      part.erase("group_key");
    }
    json stale = json::array();  // lane roofux1fix: the frames counted whose roofs changed since
    for (const auto& off : framesOffTheirRoofs(d))
      if (within.empty() || within == off.frame || d.isAncestor(within, off.frame) || d.isAncestor(off.frame, within))
        stale.push_back({{"frame", off.frame}, {"name", off.name}, {"text", off.text}});
    return json{{"system", "timber"},
                {"stale_frames", stale},
                {"version", "take-off-1"},
                {"rows", rows},
                {"parts", parts},
                {"excluded", excluded},
                {"totals",
                 {{"count", count},
                  {"measured_count", count - unmeasured},
                  {"not_evaluated_count", unmeasured},
                  {"known_design_volume_m3", designTotal},
                  {"known_net_volume_m3", netTotal}}},
                {"complete", unmeasured == 0 && std::all_of(rows.begin(), rows.end(),
                                                            [](const json& r) {
                                                              return r.at("net_volume_complete").get<bool>();
                                                            })},
                {"scope",
                 {{"name", within.empty() ? "全体" : d.find(within)->name},
                  {"within", within},
                  {"tags", tags},
                  {"visible_only", visibleOnly}}},
                {"options", options},
                {"source", data.at("outputs").at("source")},
                {"normative", data.at("outputs").at("normative")},
                {"notice", data.at("notice")},
                {"quantity_notes", data.at("outputs").at("quantity_notes")}}
        .dump();
  } catch (const Standard_Failure& e) {
    return Result<std::string>::failure(kernelMessage(e));
  } catch (const std::exception& e) {
    return Result<std::string>::failure(e.what());
  }
}
std::string takeOffRoleWords(const std::string& text) {
  const auto row = json::parse(text);
  std::string words;
  for (const auto& [key, name] : {std::pair<const char*, const char*>{"part_material", "材料 "}, {"part_finish", "仕上げ "}, {"part_fixing", "留め方 "}})
    if (row.contains(key)) words += (words.empty() ? "" : "、") + std::string(name) + row.at(key).get<std::string>();
  return row.value("role_name", std::string()) + (words.empty() ? "" : "（" + words + "）");
}

std::string takeOffCsv(const std::string& text) {
  const auto data = json::parse(text);
  std::ostringstream out;
  out << "\xef\xbb\xbf"
      << "符号,役割,断面,長さ(mm),数量,単位,材積(断面×長さ "
         "m3),実形状体積(m3),定尺(mm),定尺換算,切上げ参考本数,継手要確認,評価,タグ,対象条件,出典,版,"
         "但し書き\r\n";
  for (const auto& row : data.at("rows")) {
    std::vector<std::string> values;
    for (const auto* key :
         {"mark", "role_name", "section", "length_mm", "count", "unit", "design_volume_m3", "net_volume_m3",
          "stock_length_mm", "stock_equivalent", "stock_lower_bound", "joint_required", "status", "tags"}) {
      const auto v = std::string(key) == "role_name" ? json(takeOffRoleWords(row.dump())) : row.value(key, json(nullptr));
      values.push_back(v.is_null() ? "" : v.is_string() ? v.get<std::string>() : v.dump());
    }
    values.push_back(data.at("scope").dump());
    values.push_back(data.at("source").dump());
    values.push_back(data.at("version"));
    std::string stale;
    for (const auto& f : data.value("stale_frames", json::array())) stale += "要確認：" + f.value("text", std::string()) + " ";
    values.push_back(stale + data.at("notice").get<std::string>() + " " + data.at("quantity_notes").dump());
    for (std::size_t i = 0; i < values.size(); ++i) {
      if (i) out << ',';
      out << csv(values[i]);
    }
    out << "\r\n";
  }
  return out.str();
}
}  // namespace sbr::construction
