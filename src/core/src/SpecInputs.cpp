// The 特記仕様書's own inputs. See SpecInputs.h.
#include "sbr/doc/SpecInputs.h"

#include <algorithm>
#include <set>

#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SpecSheet.h"

namespace sbr::doc {
namespace {
constexpr char kKey[] = "spec_inputs";

std::string trimmed(const std::string& s) {
  std::size_t a = 0, b = s.size();
  const auto space = [&](std::size_t i) { return s[i] == ' ' || s[i] == '\t'; };
  const auto wide = [&](std::size_t i) { return s.compare(i, 3, "　") == 0; };
  while (a < b && (space(a) || (a + 3 <= b && wide(a)))) a += space(a) ? 1 : 3;
  while (b > a && (space(b - 1) || (b >= a + 3 && wide(b - 3)))) b -= space(b - 1) ? 1 : 3;
  return s.substr(a, b - a);
}
bool tooLong(const std::string& s) {
  std::size_t letters = 0;
  for (const unsigned char c : s) letters += (c & 0xC0) != 0x80;
  return letters > 100;
}
bool oneLine(const std::string& s) { return s.find_first_of("\r\n") == std::string::npos && !tooLong(s); }
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }
bool isClause(const std::string& work, const std::string& item) {
  const auto& list = specClauses();
  return std::any_of(list.begin(), list.end(), [&](const SpecClause& c) { return c.work == work && c.item == item; });
}
}  // namespace

const std::vector<SpecInputField>& specInputFields() {
  static const std::vector<SpecInputField> fields = {
      {"standard", "一般", "適用する仕様書", "例：この図面に無い事をどの仕様書によるか（名前と版）", true},
      {"priority", "一般", "図面と仕様が違う時", "例：監理者に確かめてから進める", true},
      {"cleaning", "一般", "引渡し前の清掃", "例：内外とも清掃のうえ引渡し"},
      // Lane refcompare5: how the work goes on between the parties; written when given.
      {"approval", "一般", "承諾が要る変更", "例：材料・製品・納まりを図面から変える時は、先に監理者の承諾を受ける"},
      {"submittals", "一般", "提出物", "例：工程表、施工図、材料の見本、工事の写真"},
      {"inspections", "一般", "検査・立会い", "例：監理者が立ち会う工程（配筋・金物・防水など）と、知らせる時期"},
      {"separate_works", "一般", "別途工事", "例：この工事に入れない物（カーテン・家電・地盤補強など）"},
      {"temp_scaffold", "仮設工事", "足場", "例：くさび緊結式足場、メッシュシート張り", true},
      {"temp_protection", "仮設工事", "養生", "例：床・建具・設備の器具に養生材", true},
      {"temp_power", "仮設工事", "仮設の電気", "例：仮設の引込み（工事の間の料金は施工者）", true},
      {"temp_water", "仮設工事", "仮設の水", "例：敷地の水道を使う", true},
      {"temp_toilet", "仮設工事", "仮設トイレ", "例：1 か所、工事の間"},
      {"temp_fence", "仮設工事", "仮囲い・出入口", "例：道路の側に仮囲いと門扉"},
      {"temp_waste", "仮設工事", "残材の処分", "例：分けて、許可のある業者に頼む"},
      {"ground_base", "基礎工事", "地業（砕石など）", "例：砕石を敷いて転圧、厚 ○○（厚さを書くと基礎の断面に描きます）", true},
      {"ground_blinding", "基礎工事", "捨てコンクリート", "例：厚 ○○。敷かない時は「なし」", true},
      {"ground_damp", "基礎工事", "基礎の下・床下の防湿シート", "例：材料と厚さ、重ねの幅。敷かない時は「なし」", true},
      {"surplus_soil", "基礎工事", "残土の処分", "例：場外に処分"},
      {"joinery_timber", "木工事", "造作材", "例：窓枠・額縁の材と仕上げ"},
      {"sealing", "外装工事", "シーリング", "例：外壁の目地とサッシまわりの材"},
      {"waterproof", "外装工事", "防水（バルコニー・浴室）", "例：所ごとの防水の種類と立上り、保証。ユニットバスだけなら「浴室はユニットバス」"},
      {"paint", "内装工事", "塗装", "例：木部の塗料と回数"},
      {"tile", "内装工事", "タイル", "例：貼る所、目地の色、貼り方（製品と大きさは「仕上材の一覧」へ）"},
      {"furniture", "家具工事", "造作の家具", "例：下駄箱・収納の棚の材と仕上げ"},
      {"exterior", "外構工事", "外構", "例：駐車場の舗装・植栽（別途工事ならそう書く）"},
  };
  return fields;
}

SpecInputs specInputsOf(const Document& document) {
  SpecInputs out;
  const nlohmann::json all = nlohmann::json::parse(document.settings().projectOutline, nullptr, false);
  if (!all.is_object() || !all.contains(kKey) || !all.at(kKey).is_object()) return out;
  const nlohmann::json& j = all.at(kKey);
  if (j.contains("items") && j.at("items").is_object())
    for (const SpecInputField& f : specInputFields())
      if (j.at("items").contains(f.key) && j.at("items").at(f.key).is_string()) out.items[f.key] = j.at("items").at(f.key).get<std::string>();
  if (j.contains("rows") && j.at("rows").is_array())
    for (const auto& r : j.at("rows")) {
      const auto text = [&](const char* key) { return r.is_object() && r.contains(key) && r.at(key).is_string() ? r.at(key).get<std::string>() : std::string(); };
      SpecInputRow row{text("work"), text("item"), text("words")};
      if (!row.work.empty() && !row.item.empty() && !row.words.empty()) out.rows.push_back(std::move(row));
    }
  if (j.contains("clauses") && j.at("clauses").is_object())
    for (const auto& [key, values] : j.at("clauses").items()) {
      const SpecSentence* s = specSentence(key);
      if (!s || !values.is_object()) continue;
      auto& kept = out.clauses[key];
      for (const SpecBlank& b : s->blanks)
        if (values.contains(b.key) && values.at(b.key).is_string()) kept[b.key] = values.at(b.key).get<std::string>();
    }
  return out;
}

SpecPlace specPlaceOf(const std::string& work, const std::string& item) {
  static const SpecPlace own{"特記仕様書の入力", "spec_inputs", "set_spec_inputs"}, outline{"計画概要の項目", "outline", "set_project_outline"},
      timber{"構造・材料の入力 › 使用構造材料", "structure:0", "set_structural_materials"}, ground{"構造・材料の入力 › 基礎・地盤", "structure:2", "set_foundation_ground"},
      specs{"構造・材料の入力 › 構造の仕様", "structure:3", "set_structural_specs"}, equipment{"設備の機器", "equipment", "set_equipment"},
      pipes{"配管設備の使用材料表・仕様書・電源の種類", "plumbing", "set_pipe_materials"}, layers{"床・屋根の種類（登録・層）", "types", "define_type"},
      insulation{"選んだ壁・床・屋根の断熱", "insulation", "set_insulation"}, rooms{"室の一覧と面積", "rooms", "set_room_finish"},
      schedules{"表（建具表・室の表・面積の表）", "schedules", "set_opening_fittings"}, walls{"壁を選んでプロパティの種類", "", "set_wall_type"},
      roofParts{"屋根の部材（野地板・鼻隠し）", "roof_members", "set_roof_members"},  // lane roofux1fix, roofmat1
      foundation{"基礎の計画（布基礎・べた基礎）", "", "generate_foundation"}, piles{"杭（基礎ぐい）を置く・仕様", "", "set_foundation_piles"};
  for (const SpecInputField& f : specInputFields())
    if (f.work == work && f.item == item) return own;
  if (isClause(work, item)) return own;
  if (work == "内装工事" && item == kFinishProductsItem) return {"仕上材の一覧", "finish_materials", "set_finish_materials"};
  if (work == "一般") return outline;
  if (work == "基礎工事")
    return has(item, "地盤") ? ground : has(item, "杭") ? piles : item == "床下の換気" ? specs : item == "基礎" ? foundation : ground;
  if (work == "木工事") {
    static const std::set<std::string> ways = {"軸組の構造方法", "継手・仕口", "垂木と軒桁の留め付け", "床下地合板のくぎと間隔", "外壁の軸組の下地（腐りやすい部分）", "防腐・防蟻"};
    return ways.count(item) ? specs : item == "床の構造" ? layers : item == "野地板" || item == "鼻隠し" ? roofParts : timber;
  }
  if (work == "屋根工事") return item == "屋根の構成" ? layers : item == "屋根ふき材" ? specs : item == "竪樋" ? SpecPlace{"配置図の排水・擁壁", "drainage", "set_site_drainage"} : outline;
  if (work == "外装工事") return item == "外壁の構成" ? walls : outline;
  if (work == "断熱工事") return insulation;
  if (work == "建具工事") return schedules;
  if (work == "内装工事") return item == "内壁の構成" ? walls : rooms;
  if (work == "設備工事") {
    for (const auto& [key, label] : Modeler::equipmentKinds())
      if (label == item) return equipment;
    if (item == "給水の方法" || item == "給湯の方法" || item == "排水の方法" || item == "ガス") return outline;
    if (item == "給湯設備の転倒防止") return specs;
    if (item == "電気の引込み") return {pipes.window, pipes.screen, "set_electrical_service"};
    if (has(item, "措置")) return {pipes.window, pipes.screen, "set_plumbing_spec"};
    return pipes;
  }
  return own;
}

std::vector<SpecOpenRow> specOpenRows(const Document& document) {
  std::vector<SpecOpenRow> out;
  for (const auto& r : specSheetTable(document, {}).rows)
    if (r.size() >= 3 && has(r[2], "未入力")) out.push_back({r[0], r[1], r[2], specPlaceOf(r[0], r[1])});
  return out;
}

Status setSpecInputs(Modeler& modeler, const SpecInputs& inputs) {
  const auto& fields = specInputFields();
  nlohmann::json items = nlohmann::json::object(), rows = nlohmann::json::array();
  for (const auto& [key, given] : inputs.items) {
    const auto f = std::find_if(fields.begin(), fields.end(), [&, k = key](const SpecInputField& x) { return x.key == k; });
    if (f == fields.end()) return Status::failure("特記仕様書の入力に " + key + " はありません");
    const std::string words = trimmed(given);
    if (!oneLine(words)) return Status::failure(f->work + "の「" + f->item + "」は 1 行、100 字までです");
    if (!words.empty()) items[key] = words;
  }
  const auto chosen = checkedSpecChoices(inputs.clauses);
  if (!chosen) return chosen.status();
  if (inputs.rows.size() > 100) return Status::failure("足す行は 100 行までです");
  // What the sheet has from elsewhere: that is where it is changed.
  std::set<std::pair<std::string, std::string>> elsewhere, seen;
  {
    const SpecInputs now = specInputsOf(modeler.document());
    for (const auto& r : specSheetTable(modeler.document(), {}).rows) {
      if (r.size() < 3 || isClause(r[0], r[1])) continue;  // those may be said in the person's own words too
      if (std::none_of(now.rows.begin(), now.rows.end(), [&](const SpecInputRow& o) { return o.work == r[0] && o.item == r[1] && o.words == r[2]; }))
        elsewhere.insert({r[0], r[1]});
    }
    for (const SpecInputField& f : fields) elsewhere.insert({f.work, f.item});
  }
  for (const SpecInputRow& given : inputs.rows) {
    const SpecInputRow r{trimmed(given.work), trimmed(given.item), trimmed(given.words)};
    if (r.work.empty() || r.item.empty() || r.words.empty()) return Status::failure("足す行には 工事・項目・仕様 の 3 つを入れます");
    if (!oneLine(r.work) || !oneLine(r.item) || !oneLine(r.words)) return Status::failure("「" + r.item.substr(0, 60) + "」の行は、どの欄も 1 行、100 字までです");
    if (elsewhere.count({r.work, r.item}))
      return Status::failure(r.work + "の「" + r.item + "」は、もう置き場所があります：" + specPlaceOf(r.work, r.item).window + "（" + specPlaceOf(r.work, r.item).command + "）で入れます");
    if (!seen.insert({r.work, r.item}).second) return Status::failure(r.work + "の「" + r.item + "」が 2 行あります。1 行にまとめます");
    rows.push_back({{"work", r.work}, {"item", r.item}, {"words", r.words}});
  }
  nlohmann::json all = nlohmann::json::object();
  if (!items.empty()) all["items"] = std::move(items);
  if (!rows.empty()) all["rows"] = std::move(rows);
  for (const auto& [key, values] : *chosen) all["clauses"][key] = nlohmann::json(values);
  return modeler.setProjectOutlineData(kKey, all.dump(), "", "", "Specification Inputs");
}
}  // namespace sbr::doc
