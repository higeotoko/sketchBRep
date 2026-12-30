#include "sbr/ConstructionGuide.h"
#include "sbr/ConstructionWall.h"

#include <cmath>
#include <deque>
#include <memory>
#include <mutex>
#include <set>
#include <sstream>
#include <stdexcept>
#include <nlohmann/json.hpp>

namespace sbr::embedded {
extern const char* const kTimber_sections[];
extern const unsigned kTimber_sections_parts;
extern const char* const kTimber_roles[];
extern const unsigned kTimber_roles_parts;
extern const char* const kTimber_presets[];
extern const unsigned kTimber_presets_parts;
extern const char* const kTimber_recipes[];
extern const unsigned kTimber_recipes_parts;
extern const char* const kTimber_outputs[];
extern const unsigned kTimber_outputs_parts;
extern const char* const kTimber_checks[];
extern const unsigned kTimber_checks_parts;
extern const char* const kTimber_hardware[];
extern const unsigned kTimber_hardware_parts;
}

namespace sbr::construction {
namespace {
using json = nlohmann::json;
constexpr const char* kNotice =
    "意匠・概略の検討用。構造の安全、法令への適合、施工できることを判定・保証しません。"
    "標準寸法は市場の流通寸法の目安で、法令の値ではありません。"
    "梁せいは形を作るための仮の値です。スパンから自動で決めません。"
    "樹種・等級は属性のみ。生成は概略形です。診断は形と配置の確認です。"
    "壁量は指定した耐力壁と入力荷重による比較です。四分割法とN値（柱頭・柱脚の接合方法）は別の計算で、金物の実物との照合は未評価です。";

json read(const char* const* parts, unsigned count) {
  std::string text;
  for (unsigned i = 0; i < count; ++i) text += parts[i];
  return json::parse(text);
}

const json& builtin(const std::string& system) {
  if (system != "timber") throw std::runtime_error("Construction guide not implemented for system '" + system + "'");
  static const json data = {{"schema_version", 1},
                            {"system", "timber"},
                            {"title", "木造の手引き"},
                            {"notice", kNotice},
                            {"sections", read(embedded::kTimber_sections, embedded::kTimber_sections_parts)},
                            {"roles", read(embedded::kTimber_roles, embedded::kTimber_roles_parts)},
                            {"presets", read(embedded::kTimber_presets, embedded::kTimber_presets_parts)},
                            {"recipes", read(embedded::kTimber_recipes, embedded::kTimber_recipes_parts)},
                            {"hardware", read(embedded::kTimber_hardware, embedded::kTimber_hardware_parts)},
                            {"checks", read(embedded::kTimber_checks, embedded::kTimber_checks_parts)},
                            {"outputs", read(embedded::kTimber_outputs, embedded::kTimber_outputs_parts)},
                            {"wall_tables", json::parse(wallTables())}};
  return data;
}

void require(bool condition, const std::string& why) {
  if (!condition) throw std::runtime_error("Construction guide: " + why);
}
void metadata(const json& table) {
  require(table.is_object() && table.contains("source") && table.at("source").is_object(), "source is required");
  const auto& source = table.at("source");
  for (const char* key : {"name", "version", "date", "url"}) {
    require(source.contains(key) && source.at(key).is_string() && !source.at(key).get<std::string>().empty(),
            std::string("source.") + key + " is required");
  }
  const std::string normative = table.value("normative", std::string());
  require(normative == "market_practice" || normative == "specification" || normative == "law" || normative == "user",
          "normative must be market_practice, specification, law or user");
}
void positive(const json& value, const std::string& key) {
  require(value.is_number() && std::isfinite(value.get<double>()) && value.get<double>() >= tolerance::kMinDimension,
          key + " must be a finite positive number");
}

geom::Section asSection(const std::string& id, const json& entry) {
  require(entry.at("kind") == "rectangle", "'" + id + "' has no linear section (sheet or product unselected)");
  geom::Section s;
  s.width = entry.at("width").get<double>();
  s.depth = entry.at("depth").get<double>();
  s.catalog = id;
  s.label = entry.at("name").get<std::string>();
  return s;
}

void validate(const json& data) {
  for (const char* key : {"sections", "roles", "presets"}) {
    const auto& table = data.at(key);
    metadata(table);
    require(table.at("entries").is_object() && !table.at("entries").empty(), std::string(key) + ": entries required");
    for (const auto& [id, entry] : table.at("entries").items()) {
      require(!id.empty() && entry.is_object() && entry.at("name").is_string() && !entry.at("name").get<std::string>().empty(),
              "entries need ids and names");
    }
  }
  const auto& sections = data.at("sections").at("entries");
  for (const auto& [id, entry] : sections.items()) {
    const std::string kind = entry.at("kind").get<std::string>();
    require(kind == "rectangle" || kind == "sheet" || kind == "unselected", "unknown section kind");
    const std::string material = entry.at("material_class").get<std::string>();
    require(material == "timber" || material == "steel" || material == "rc", "unknown material_class");
    if (kind == "rectangle") {
      require(id.rfind("TIMBER-", 0) == 0 && material == "timber", "timber rectangles need a TIMBER- id and timber material");
      positive(entry.at("width"), id + ".width");
      positive(entry.at("depth"), id + ".depth");
      require(geom::validateSection(asSection(id, entry)).ok(), "invalid section '" + id + "'");
    }
    if (kind == "sheet") positive(entry.at("thickness"), id + ".thickness");
    // Lane smallfix10 (frameinputs 聞く事 3): an entry's own normative over the table's (specification: a size a
    // drawing specifies / ordered from a sawmill, not found in the stock of the market).
    if (entry.contains("normative")) {
      const auto& n = entry.at("normative");
      require(n.is_string() && (n == "market_practice" || n == "specification" || n == "law" || n == "user"),
              id + ".normative must be market_practice, specification, law or user");
    }
  }
  for (const auto& [id, role] : data.at("roles").at("entries").items()) {
    const std::string def = role.at("default_section").get<std::string>();
    require(role.at("sections").is_array() && !role.at("sections").empty(), id + ": section choices required");
    bool found = false;
    for (const auto& s : role.at("sections")) {
      require(s.is_string() && sections.contains(s.get<std::string>()), id + ": unknown section");
      if (s == def) found = true;
    }
    require(found, id + ": default_section must be in section choices");
    require(role.at("note").is_string(), id + ": note must be text");
    require(!role.contains("jointless") || role.at("jointless").is_boolean(), id + ": jointless must be true or false");
    require(!role.contains("joint_at") || role.at("joint_at") == "stock" || role.at("joint_at") == "support" ||
                role.at("joint_at") == "past_support",
            id + ": joint_at must be stock, support or past_support");
    require(!role.contains("joint_avoid_loaded_bays") || role.at("joint_avoid_loaded_bays").is_boolean(),
            id + ": joint_avoid_loaded_bays must be true or false");
    require(!role.contains("joint_avoid_braced_bays") || role.at("joint_avoid_braced_bays").is_boolean(),
            id + ": joint_avoid_braced_bays must be true or false");
    // Lane nobori2: a role's own stock length (登り梁 6000), over the preset and the frame's stock_length.
    require(!role.contains("stock_length") || (role.at("stock_length").is_number() && role.at("stock_length").get<double>() >= 100),
            id + ": stock_length must be a number of at least 100 (mm)");
    require(!role.contains("stock_note") || role.at("stock_note").is_string(), id + ": stock_note must be text");
    // Lane nobori1 (docs/406 その 22-1): the letters a role's marks start with (登り梁 G01…), chosen per drawing set
    // with set_construction_overrides ({"roles":{"entries":{"sloped_beam":{"mark_prefix":"T"}}}}).
    for (const char* field : {"mark_prefix", "secondary_mark_prefix"}) {  // lane ownerans1: and a 小梁's (B)
      if (!role.contains(field)) continue;
      const auto& m = role.at(field);
      bool letters = m.is_string() && !m.get<std::string>().empty() && m.get<std::string>().size() <= 3;
      if (letters)
        for (const char c : m.get<std::string>()) letters = letters && c >= 'A' && c <= 'Z';
      require(letters, id + ": mark_prefix must be 1 to 3 capital letters (A-Z)");
    }
  }
  // Lane frame238: the role pairs whose overlap COM-01 reads as a 納まり (checks.json clash_allowances), each with its
  // kind (what shape decides the allowed range) and its basis. Only these kinds; a pair not in the table stays a clash.
  if (data.contains("checks") && data.at("checks").contains("clash_allowances")) {
    const auto& allowances = data.at("checks").at("clash_allowances");
    require(allowances.contains("entries") && allowances.at("entries").is_array(), "clash_allowances: entries must be a list");
    const auto& roles = data.at("roles").at("entries");
    // Lane frame238b: roles a member may carry that roles.json does not list (a 梁 not split into 胴差・床梁…), each
    // with what it is.
    const json extra = allowances.value("extra_roles", json::object());
    require(extra.is_object(), "clash_allowances: extra_roles must be an object");
    for (const auto& [name, what] : extra.items())
      require(what.is_string() && what.get<std::string>().size(), "clash_allowances: extra role " + name + " needs what it is");
    std::set<std::string> ids;
    for (const auto& e : allowances.at("entries")) {
      require(e.is_object() && e.value("id", std::string()).size() && e.value("name", std::string()).size(),
              "clash_allowances: entries need id and name");
      require(ids.insert(e.at("id").get<std::string>()).second, e.at("id").get<std::string>() + ": the same id twice");
      const std::string id = e.at("id");
      require(e.contains("roles") && e.at("roles").is_array() && e.at("roles").size() == 2, id + ": roles must be two");
      for (const auto& side : e.at("roles")) {
        const json names = side.is_array() ? side : json::array({side});
        require(!names.empty(), id + ": roles must name roles");
        for (const auto& r : names)
          require(r.is_string() && (roles.contains(r.get<std::string>()) || extra.contains(r.get<std::string>())),
                  id + ": unknown role");
      }
      const std::string kind = e.value("kind", std::string()), status = e.value("status", std::string());
      require(kind == "end_in_member" || kind == "notch_crossing" || kind == "coplanar_crossing" || kind == "seat_on_support" ||
                  kind == "sheet_notch",
              id + ": kind must be end_in_member, notch_crossing, coplanar_crossing, seat_on_support or sheet_notch");
      require(!e.contains("either_end") || (e.at("either_end").is_boolean() && kind == "end_in_member"),
              id + ": either_end is a yes/no of an end_in_member entry");
      require(status == "end_connection" || status == "cut" || status == "not_evaluated",
              id + ": status must be end_connection, cut or not_evaluated");
      require(status != "not_evaluated" || (e.value("reason", std::string()).size() && e.value("message", std::string()).size()),
              id + ": a not_evaluated entry needs reason and message");
      require(e.value("range", std::string()).size(), id + ": range must say what the shape allows");
      require(e.contains("basis") && e.at("basis").is_object() && e.at("basis").value("text", std::string()).size() &&
                  e.at("basis").value("type", std::string()).size(),
              id + ": basis needs type and text");
      require(!e.contains("exclude_attributes") || e.at("exclude_attributes").is_array(), id + ": exclude_attributes must be a list");
      require(!e.contains("resolved_by") || e.at("resolved_by") == "cross_brace", id + ": resolved_by must be cross_brace");
    }
  }
  // Lane frame238 (B): the joints' form and fastening and the cross braces' reinforcement one may choose (checks.json
  // joint_specs), each row with its basis; COM-03 and COM-01 read the choice through it.
  if (data.contains("checks") && data.at("checks").contains("joint_specs")) {
    const auto& specs = data.at("checks").at("joint_specs");
    require(specs.contains("entries") && specs.at("entries").is_array(), "joint_specs: entries must be a list");
    const auto& roles = data.at("roles").at("entries");
    std::set<std::string> ids;
    for (const auto& e : specs.at("entries")) {
      require(e.is_object() && e.value("id", std::string()).size() && e.value("name", std::string()).size(),
              "joint_specs: entries need id and name");
      const std::string id = e.at("id");
      require(ids.insert(id).second, id + ": the same id twice");
      const std::string use = e.value("use", std::string()), status = e.value("status", std::string());
      require(use == "splice" || use == "cross_brace" || use == "beam_seat", id + ": use must be splice, cross_brace or beam_seat");
      require(e.contains("roles") && e.at("roles").is_array() && !e.at("roles").empty(), id + ": roles must name roles");
      for (const auto& r : e.at("roles")) require(r.is_string() && roles.contains(r.get<std::string>()), id + ": unknown role");
      require(status == "pass" || status == "not_evaluated", id + ": status must be pass or not_evaluated");
      require(status != "not_evaluated" || (e.value("reason", std::string()).size() && e.value("message", std::string()).size()),
              id + ": a not_evaluated entry needs reason and message");
      require(!e.contains("needs") || e.at("needs").is_array(), id + ": needs must be a list");
      for (const auto& n : e.value("needs", json::array())) require(n == "product" || n == "source" || n == "capacity_kn", id + ": needs product, source or capacity_kn");
      require(e.contains("basis") && e.at("basis").is_object() && e.at("basis").value("text", std::string()).size() &&
                  e.at("basis").value("type", std::string()).size(),
              id + ": basis needs type and text");
      // A notice not on e-Gov is read from MLIT's PDF: its name, where and when (lane frame238, owner's rule).
      const auto& b = e.at("basis");
      require(!(b.contains("notice") || b.contains("notice_url") || b.contains("notice_read")) ||
                  (b.value("notice", std::string()).size() && b.value("notice_url", std::string()).size() &&
                   b.value("notice_read", std::string()).size()),
              id + ": a notice needs notice, notice_url and notice_read");
    }
  }
  for (const auto& [id, p] : data.at("presets").at("entries").items()) {
    const auto& value = p.at("value");
    require(value.is_number() || value.is_string(), id + ": value must be a number or text");
    const auto& original = builtin("timber").at("presets").at("entries");
    if (original.contains(id)) {
      require(value.is_number() == original.at(id).at("value").is_number(), id + ": cannot change preset value type");
    }
    if (value.is_number()) {
      require(std::isfinite(value.get<double>()), id + ": value must be finite");
      if (p.contains("minimum")) {
        require(p.at("minimum").is_number() && value.get<double>() >= p.at("minimum").get<double>(), id + ": value is below minimum");
      }
    }
    require(p.at("unit").is_string() && p.at("note").is_string(), id + ": unit and note must be text");
    if (p.contains("choices")) {
      require(p.at("choices").is_array(), id + ": choices must be an array");
      for (const auto& choice : p.at("choices")) {
        require(choice.is_number() || choice.is_string(), id + ": invalid choice");
        if (choice.is_number()) require(std::isfinite(choice.get<double>()), id + ": choice must be finite");
      }
    }
  }
}

json effective(const std::string& system, const std::string& overrides) {
  json data = builtin(system);
  const json patch = json::parse(overrides);
  require(patch.is_object(), "overrides must be an object");
  if (!patch.empty()) {
    metadata(patch);
    for (const auto& [key, value] : patch.items()) {
      require(key == "source" || key == "normative" || key == "sections" || key == "roles" || key == "presets",
              "unknown override key '" + key + "'");
      if (key == "source" || key == "normative") continue;
      require(value.is_object(), key + " override must be an object");
      for (const auto& [field, unused] : value.items()) {
        (void)unused;
        require(field == "entries", "override only entries; provenance is recorded separately");
      }
      require(value.contains("entries") && value.at("entries").is_object(), key + ": entries must be an object");
      data[key].merge_patch(value);
    }
    // Keep original sources and user provenance separately. The guide and
    // list_sections return both, rather than attributing a user size to a source.
    data["overrides"] = patch;
  }
  validate(data);
  return data;
}

std::string display(const json& v) { return v.is_string() ? v.get<std::string>() : v.dump(); }
std::string cell(const std::string& text) {
  std::string out;
  for (char c : text) {
    if (c == '|') out += "\\|";
    else if (c == '\n' || c == '\r') out += ' ';
    else out += c;
  }
  return out;
}
void sourceText(std::ostream& out, const json& table) {
  const auto& s = table.at("source");
  out << "出典: " << cell(s.at("name")) << " / 版 " << cell(s.at("version")) << " / " << cell(s.at("date"))
      << " / " << cell(s.at("url")) << " / " << cell(table.at("normative")) << "\n\n";
}
}  // namespace

std::string guideData(const std::string& system, const std::string& overrides) { return effective(system, overrides).dump(); }
std::string sectionNormative(const nlohmann::json& sections, const std::string& id) {
  if (sections.contains("entries") && sections.at("entries").contains(id) && sections.at("entries").at(id).contains("normative"))
    return sections.at("entries").at(id).at("normative").get<std::string>();
  return sections.value("normative", std::string());
}
std::string sectionLabel(const nlohmann::json& sections, const std::string& id) {
  const auto& entries = sections.at("entries");
  std::string name = entries.contains(id) ? entries.at(id).value("name", id) : id;
  if (sectionNormative(sections, id) == "specification") name += "（図面の指定・注文寸法：量販で未確認）";
  return name;
}
void validateOverrides(const std::string& system, const std::string& overrides) { (void)effective(system, overrides); }

namespace {
// Lane perf4: the guide with a project's overrides, checked and merged once for each text of overrides (a frame asks for
// its members' sections one by one). It is made of the built-in guide and that text alone, so it cannot go stale; the last
// few texts are kept (an edit of the overrides is another text; two documents may have two). A bad text throws every time.
std::shared_ptr<const json> effectiveKept(const std::string& overrides) {
  static std::mutex lock;
  static std::deque<std::pair<std::string, std::shared_ptr<const json>>> kept;
  {
    std::lock_guard<std::mutex> l(lock);
    for (const auto& [text, data] : kept)
      if (text == overrides) return data;
  }
  auto made = std::make_shared<const json>(effective("timber", overrides));
  std::lock_guard<std::mutex> l(lock);
  kept.emplace_front(overrides, made);
  if (kept.size() > 8) kept.pop_back();
  return made;
}
}  // namespace

geom::Section section(const std::string& id, const std::string& overrides) {
  const auto kept = effectiveKept(overrides);
  const json& data = *kept;
  const auto& entries = data.at("sections").at("entries");
  require(entries.contains(id), "unknown section '" + id + "'");
  return asSection(id, entries.at(id));
}

const geom::CatalogSection* findSection(const std::string& id) {
  static const std::vector<geom::CatalogSection> catalog = [] {
    std::vector<geom::CatalogSection> out;
    const auto data = effective("timber", "{}");
    for (const auto& [key, e] : data.at("sections").at("entries").items()) {
      if (e.at("kind") != "rectangle") continue;
      geom::CatalogSection c;
      c.id = key; c.name = e.at("name"); c.family = "TIMBER";
      c.standard = "market_practice"; c.material = e.at("material_class");
      c.section = asSection(key, e);
      c.dimensions = {{"B", c.section.width}, {"H", c.section.depth}};
      out.push_back(std::move(c));
    }
    return out;
  }();
  for (const auto& e : catalog) if (e.id == id) return &e;
  return nullptr;
}

std::string guideMarkdown(const std::string& system, const std::string& overrides) {
  const json data = effective(system, overrides);
  std::ostringstream out;
  out << "# " << display(data.at("title")) << "\n\n" << display(data.at("notice")) << "\n\n";
  if (data.contains("overrides")) {
    out << "## 利用者の上書き（このプロジェクト）\n\n";
    sourceText(out, data.at("overrides"));
    out << "以下は上書き後の値です。元の表は変更していません。\n\n";
  }
  out << "## 役割と既定の断面（目安・mm）\n\n";
  sourceText(out, data.at("roles"));
  out << "| kind | 役割 | 既定 | 選べる断面 | 備考 |\n|---|---|---|---|---|\n";
  const auto& entries = data.at("sections").at("entries");
  for (const auto& [id, r] : data.at("roles").at("entries").items()) {
    const auto& def = entries.at(r.at("default_section").get<std::string>());
    out << "| " << cell(id) << " | " << cell(r.at("name")) << " | " << cell(def.at("name"));
    if (def.at("kind") == "rectangle") out << " (" << display(def.at("width")) << "×" << display(def.at("depth")) << ")";
    if (def.at("kind") == "sheet") out << " (厚" << display(def.at("thickness")) << ")";
    out << " | ";
    for (const auto& s : r.at("sections")) out << cell(s.get<std::string>()) << " ";
    out << "| " << cell(r.at("note")) << " |\n";
  }
  out << "\n## 断面カタログ（目安・mm）\n\n";
  sourceText(out, data.at("sections"));
  out << "| ID | 名称 | 種類 | 幅 | せい | 厚み | 材料 |\n|---|---|---|---|---|---|---|\n";
  for (const auto& [id, s] : entries.items()) {
    out << "| " << cell(id) << " | " << cell(s.at("name")) << " | " << cell(s.at("kind")) << " | "
        << display(s.value("width", json("—"))) << " | " << display(s.value("depth", json("—"))) << " | "
        << display(s.value("thickness", json("—"))) << " | " << cell(s.at("material_class")) << " |\n";
  }
  out << "\n## プリセット\n\n";
  sourceText(out, data.at("presets"));
  out << "| ID | 項目 | 初期値 | 単位 | 候補 | 備考 |\n|---|---|---|---|---|---|\n";
  for (const auto& [id, p] : data.at("presets").at("entries").items()) {
    out << "| " << cell(id) << " | " << cell(p.at("name")) << " | " << cell(display(p.at("value")))
        << " | " << cell(p.at("unit")) << " | " << cell(p.value("choices", json::array()).dump())
        << " | " << cell(p.at("note")) << " |\n";
  }
  for (const char* key : {"recipes", "hardware"}) {
    out << "\n## " << (std::string(key) == "recipes" ? "木造レシピ" : "金物の簡略表示") << "\n\n";
    sourceText(out, data.at(key));
    for (const auto& [id, e] : data.at(key).at("entries").items()) {
      out << "- " << cell(e.at("name")) << " (`" << cell(id) << "`)";
      if (e.contains("defaults")) out << "：" << e.at("defaults").dump(-1, ' ', false);
      out << "\n";
      if (e.contains("notes")) for (const auto& note : e.at("notes")) out << "  - " << cell(note) << "\n";
    }
  }
  out << "\n## 架構チェック\n\n";
  sourceText(out, data.at("checks"));
  for (const auto& [id, rule] : data.at("checks").at("entries").items())
    out << "- `" << id << "` " << cell(rule.at("name")) << "：" << cell(rule.at("scope")) << "\n";
  // Lane frame238: the table COM-01 reads (the only overlaps it takes as a 納まり).
  if (data.at("checks").contains("clash_allowances")) {
    out << "\nCOM-01 で納まりとみなす重なり（表に無い組はぶつかり）：\n";
    for (const auto& e : data.at("checks").at("clash_allowances").at("entries"))
      out << "- `" << cell(e.at("id")) << "` " << cell(e.at("name")) << "（" << cell(e.at("status")) << "）："
          << cell(e.at("range")) << "。根拠：" << cell(e.at("basis").at("text")) << "\n";
  }
  // Lane frame238 (B): the joints and reinforcements one may choose (set_frame_joints; the properties panel).
  if (data.at("checks").contains("joint_specs")) {
    out << "\n継手の形・緊結、たすき掛けの補強、柱の頭の受け金物の表（set_frame_joints で部材か役割ごとに選ぶ。COM-03・COM-01・check_beams が読む）：\n";
    for (const auto& e : data.at("checks").at("joint_specs").at("entries"))
      out << "- `" << cell(e.at("id")) << "` " << cell(e.at("name")) << "（" << cell(e.at("use")) << "・" << cell(e.at("status"))
          << "）。根拠：" << cell(e.at("basis").at("text")) << "\n";
  }
  out << "\ncheck_frame {system: timber, rules: [\"MOD-01\",\"TMB-01\"]} はモデルを変えません。"
         "判定は 満たす（pass）・満たさない（fail）・未評価・対象外。画面の架構チェックは編集後に自動更新します。"
         "接触は支えの形の確認だけで、接合耐力・構造の安全を評価しません。\n";
  out << "\n## 拾い出し・伏図\n\n";
  sourceText(out, data.at("outputs"));
  for (const auto& note : data.at("outputs").at("quantity_notes")) out << "- " << cell(note) << "\n";
  for (const auto& [id, preset] : data.at("outputs").at("framing_presets").items())
    out << "- `" << id << "` " << cell(preset.at("name")) << "：タグ " << cell(preset.at("tag")) << "\n";
  out << "\ntake_off {system: timber, within?, tags?, visible_only?} で読み取り、include_csv:true "
         "でCSVも受け取れます。"
         "export_drawing {kind:framing, preset:foundation|first_floor|second_floor|roof, within?, path} "
         "で伏図を出力します。"
         "図面内の符号は、同じ対象条件の拾い出しと対応します。\n";
  out << "\ngenerate_frame {system: timber, recipe: post_beam_2storey, inputs, preview: true} で試し、"
         "返されたrevisionをexpected_revisionにして preview: false で確定します。"
         "画面では木造架構メニューからプレビューし、適用・却下を選べます。\n";
  // Lane frame-roof (C2-5).
  out << "\n小屋組は、モデルにある屋根（create_roof：切妻・寄棟・片流れ、L 字の谷、上の階で切った下屋）の形に合わせます"
         "（inputs.roof_fit: auto が既定、off で切る）。屋根を描いてから架構を作り直すと、垂木・母屋・棟木・隅木"
         "（hip_rafter）・谷木（valley_rafter）・小屋束が屋根の面に合います。屋根が無い所は入力の形（切妻・片流れ、"
         "下屋は区域ごとの片流れの概略形）です。結果の roof_fit が、どの屋根に合わせたか・合わせられなかった所を返します。\n";
  // Lane roofparts1.
  out << "\n屋根まわりの部材（野地板 roof_sheathing・鼻隠し fascia・けらばの腕木 verge_arm）は、inputs.roof_parts で選んだ家だけに作ります"
         "（選ばない時は作らない。null で消える）。例：{\"roof_parts\": {\"sheathing\": {\"thickness\": 12}, \"fascia\": {\"thickness\": 24, \"depth\": 180}, "
         "\"verge_arms\": {\"section\": \"TIMBER-45x105\", \"spacing\": 455}}}（数は書き方の例で、すすめる値ではない）。"
         "作った後に材料・厚さ・仕上げ・留め方を屋根ごとに（または全部そろえて）入れるのは set_roof_members、今の値は roof_members。"
         "寸法・材料・釘は人に聞いて入れます：公共建築木造工事標準仕様書 令和7年版 5.7.9・6.7.9（屋根野地）・10.4.1（鼻隠）は「特記による」で、決まった値はありません。"
         "野地板の厚さは、屋根の構成（set_roof_type）に野地板の層があれば省けます。鼻隠しの継手は垂木・登り梁の芯に置きます（同 10.4.1(1)）。"
         "けらばの腕木は登り梁の屋根だけで、選ぶと、選ばない時の「出し桁＋けらばの登り梁」の代わりになります（慣行・要確認）。"
         "強さ・吹き上げ・留め付け・水平構面は未評価です。形は check_frame の NOB-08 で確かめます。\n";
  out << "\n## 壁量計算\n\n";
  const auto& wall = data.at("wall_tables");
  sourceText(out, wall);
  out << "根拠: " << cell(wall.at("basis")) << "／施行: " << cell(wall.at("effective_from"))
      << "／表の確認日: " << cell(wall.at("checked_on")) << "／正誤表: " << cell(wall.at("errata")) << "\n\n";
  for (const auto& note : wall.at("notes")) out << "- " << cell(note) << "\n";
  for (const auto& [id, spec] : wall.at("entries").items())
    out << "- `" << id << "` " << cell(spec.at("name")) << "／壁倍率 " << cell(display(spec.at("ratio")))
        << "／条件: " << cell(spec.at("conditions")) << "\n";
  out << "\nset_wall_calculation {inputs} で入力・係数表の写しを保存しUndoできます。"
         "check_wall_quantity {include_csv:true} は読み取り専用。"
         "floorsは下階から順に、area_m2は算定用床面積、weight_knは上階を含めた累積荷重（地震用。床の積載は令第85条の表の（は）。柱の小径のWdは（ろ）に直して出す）、"
         "wind_x_m2/wind_y_m2は床上1.35m以下を控除した見付面積です。"
         "height_m、co_designated（C0指定区域か）、wind_coefficient_cm_m2、input_basisを明示します。"
         "wallsはid、floor、direction、spec、start/endのXY座標mm、筋かいのheight_mm、verifiedを持ちます。高さ3200mm超の筋かいは柱間隔bay_mmも必要です（無ければ未評価）。"
         "gridとstart_axes/end_axesの[X通りID,Y通りID]でも指定できます。"
         "仕様・施工・接合の確認後にverified:true、入力した階の壁が揃ったらwalls_complete:trueにします。"
         "table_snapshotを省略すると同梱表の写し、nullなら表なし、出典付きの表で利用者登録も可能です。"
         "既存入力を修正する時は保存済みの表を保ち、明示的な版切替だけで表を更新します。\n";
  out << "\n役割は既存属性 kind、材料は material_class を使います。"
         "AI は list_sections {system: timber, role: column} で断面を選び、"
         "create_member の section に返された ID、role に役割を渡します。"
         "section オブジェクトを使う場合は material_class も明示します。\n\n"
         "上書きは set_construction_overrides で登録し、.sbr と一緒に保存・共有します。"
         "get_construction_guide の markdown は文書として保存できます。\n";
  return out.str();
}
}  // namespace sbr::construction
