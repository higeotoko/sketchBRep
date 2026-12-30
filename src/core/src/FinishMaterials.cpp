// See FinishMaterials.h.
#include "sbr/doc/FinishMaterials.h"

#include <algorithm>
#include <map>
#include <regex>
#include <set>

#include <nlohmann/json.hpp>

#include "GroundWork.h"
#include "ThicknessText.h"
#include "sbr/doc/BuildUps.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/EarthFloor.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"

namespace sbr::doc {
namespace {
using nlohmann::json;
constexpr char kKey[] = "finish_materials";
const std::string kOpen = "未入力";

std::string trimmed(const std::string& s) {
  std::size_t a = 0, b = s.size();
  const auto space = [&](std::size_t i) { return s[i] == ' ' || s[i] == '\t'; };
  const auto wide = [&](std::size_t i) { return s.compare(i, 3, "　") == 0; };
  while (a < b && (space(a) || (a + 3 <= b && wide(a)))) a += space(a) ? 1 : 3;
  while (b > a && (space(b - 1) || (b >= a + 3 && wide(b - 3)))) b -= space(b - 1) ? 1 : 3;
  return s.substr(a, b - a);
}
bool fits(const std::string& s) {
  return s.find_first_of("\r\n\t") == std::string::npos &&
         std::count_if(s.begin(), s.end(), [](unsigned char c) { return (c & 0xC0) != 0x80; }) <= 100;
}
template <class T>
void once(std::vector<T>& list, const T& word) {
  if (std::find(list.begin(), list.end(), word) == list.end()) list.push_back(word);
}
std::string joined(const std::vector<std::string>& list) {
  std::string out;
  for (const std::string& s : list) out += (out.empty() ? "" : "・") + s;
  return out;
}
// Lane workset3: rooms by 「、」 (a room's own name has 「・」 in it: 「食堂・居間」).
std::string placesOf(const std::vector<std::string>& list) {
  std::string out;
  for (const std::string& s : list) out += (out.empty() ? "" : "、") + s;
  return out;
}
bool says(const std::string& words, std::initializer_list<const char*> any) {
  return std::any_of(any.begin(), any.end(), [&](const char* w) { return words.find(w) != std::string::npos; });
}
// Lane workset3: 「軒樋 塩ビ製 120角、縦樋 塩ビ製 φ50」, 「せっこうボード 厚12.5mm＋ガルバリウム鋼板張り」: the things the words name, one by one.
std::vector<std::string> partsOf(const std::string& words) {
  std::vector<std::string> out{std::string()};
  for (std::size_t i = 0; i < words.size();) {
    if (words.compare(i, 3, "、") == 0 || words.compare(i, 3, "＋") == 0) out.emplace_back(), i += 3;
    else out.back() += words[i++];
  }
  out.erase(std::remove_if(out.begin(), out.end(), [](const std::string& s) { return trimmed(s).empty(); }), out.end());
  return out;
}
std::vector<std::string> sizesOf(const std::string& words);
// The thickness one of them has: 「厚 12」, 「t16」, 「24mm」, and the figure a layer's name ends with (「スタイロ畳 55」).
double thicknessOf(const std::string& given) {
  const std::string words = trimmed(given);
  if (says(words, {"厚", "t"}) || (says(words, {"mm"}) && sizesOf(words).empty()))  // (「H60mm」 is not a thickness)
    if (const auto v = thicknessIn(words); v && *v <= 100.0) return *v;
  std::size_t digits = words.size();
  while (digits > 0 && ((words[digits - 1] >= '0' && words[digits - 1] <= '9') || words[digits - 1] == '.')) --digits;
  if (digits == 0 || digits == words.size() || words[digits - 1] != ' ' || says(words, {"タイル", "φ", "×", "幅", "高"})) return 0.0;
  const double v = std::strtod(words.c_str() + digits, nullptr);
  return v > 0.0 && v <= 100.0 ? v : 0.0;
}
// The sizes they have: 「H60」, 「W90」, 「300角」, 「φ50」, 「150×1818」.
std::vector<std::string> sizesOf(const std::string& words) {
  static const std::regex size("(^|[^A-Za-z0-9])([HW] ?[0-9][0-9,.]*|φ ?[0-9][0-9.]*|[0-9][0-9.]* ?(角|(×|x|X) ?[0-9][0-9.]*( ?(×|x|X) ?[0-9][0-9.]*)?))");
  std::vector<std::string> out;
  for (std::sregex_iterator it(words.begin(), words.end(), size), end; it != end; ++it) once(out, (*it)[2].str());
  return out;
}
// Words that say there is nothing to order, or a product with a row of its own elsewhere (the 衛生器具表's unit bath).
bool nothingToOrder(const std::string& words) {
  static const std::set<std::string> none = {"", "なし", "無し", "―", "－", "-", "ー", "—", kOpen};
  return none.count(words) > 0 || finishIsUnit(words);
}
// The foundation's own concrete, with nothing put on it.
bool bareConcrete(const std::string& words) {
  if (words.find("コンクリート") == std::string::npos) return false;
  for (const char* on : {"塗", "モルタル", "張", "貼", "タイル", "シート", "はけ引", "刷毛引"})
    if (words.find(on) != std::string::npos) return false;
  return true;
}
std::string textOf(const json& j, const char* key) {
  return j.is_object() && j.contains(key) && j.at(key).is_string() ? j.at(key).get<std::string>() : std::string();
}

struct Used {
  std::string name;
  std::vector<FinishUse> uses;
  std::map<std::string, std::vector<double>> thickness;  // by the use's key
};
std::vector<Used> materialsIn(const Document& document) {
  std::vector<Used> out;
  const auto use = [&](const std::string& words, const std::string& part, const std::string& on, const std::string& code,
                       const std::vector<std::string>& places, double thickness = 0.0) {
    const std::string name = trimmed(words);
    if (nothingToOrder(name)) return;
    auto m = std::find_if(out.begin(), out.end(), [&](const Used& x) { return x.name == name; });
    if (m == out.end()) m = out.insert(out.end(), {name, {}, {}});
    const std::string key = part + "|" + on;
    auto u = std::find_if(m->uses.begin(), m->uses.end(), [&](const FinishUse& x) { return x.key == key; });
    if (u == m->uses.end()) u = m->uses.insert(m->uses.end(), {key, part, {}, {}});
    if (!code.empty()) once(u->codes, code);
    for (const std::string& p : places)
      if (!p.empty()) once(u->places, p);
    if (thickness > 0.0) once(m->thickness[key], thickness);
  };
  // The parts with a symbol, as every sheet has it: the outside first, then the rooms' floors, walls and ceilings.
  for (const BuildUp& b : buildUps(document).list)
    if (!b.finish.empty())
      use(b.finish, b.part, b.base, b.code, b.places, (b.part == "屋根" || b.part == "外壁") && !b.cut.empty() ? b.cut.front().thickness : 0.0);
  // The rooms' 巾木・廻り縁 and the earth floors that are a part of a room: finishes with no symbol.
  const auto names = roomPlaceNames(document);  // lane workset3: as the build-ups' places
  const auto named = [&](const ObjectId& id, const std::string& name) {
    const auto it = names.find(id);
    return it == names.end() ? name : it->second;
  };
  for (const RoomRow& r : roomSchedule(document).rows) {
    if (!isVoidRoom(r.name, r.use) && !finishIsUnit(r.floor)) use(r.skirting, "巾木", "", "", {named(r.id, r.name)});
    if (!r.noCeiling) use(r.cornice, "廻り縁", "", "", {named(r.id, r.name)});
  }
  for (const EarthFloorShape& e : earthFloorsIn(document)) {
    if (e.whole) continue;
    use(e.finish, "土間の床", "", "", {named(e.room, e.name)});
    use(e.skirting, "巾木", "", "", {named(e.room, e.name)});
  }
  // The outside's other parts in the 外部仕上表's own words; the windows, doors and shutters are ordered by the 建具表.
  for (const auto& row : exteriorFinishTable(document).rows)
    if (row.size() >= 2 && row[0] != "屋根" && row[0] != "外壁" && row[0].rfind("開口部", 0) != 0 && row[0].rfind("雨戸", 0) != 0 &&
        !(row[0] == "基礎" && bareConcrete(row[1])))
      use(row[1], row[0], "", "", {});
  return out;
}
}  // namespace

const std::vector<FinishField>& finishFields() {
  static const std::vector<FinishField> fields = {{"maker", "メーカー", &FinishProduct::maker},    {"product", "品番", &FinishProduct::product},
                                                  {"color", "色", &FinishProduct::color},          {"size", "大きさ・厚さ", &FinishProduct::size},
                                                  {"coat", "塗装・艶", &FinishProduct::coat},      {"note", "備考", &FinishProduct::note}};
  return fields;
}

bool finishAsks(const std::string& material, const FinishField& field) {
  if (field.of == &FinishProduct::note) return false;
  if (field.of != &FinishProduct::coat && field.of != &FinishProduct::size) return true;
  const auto parts = partsOf(material);
  return parts.empty() || std::any_of(parts.begin(), parts.end(), [&](const std::string& p) {
    const bool cloth = says(p, {"クロス", "壁紙"});
    if (field.of == &FinishProduct::size) return !cloth;
    if (says(p, {"塗装", "ペンキ", "塗料", "艶", "つや", "トップコート", "畳寄せ"})) return true;  // (畳寄せ: a wooden trim)
    // Made with its face, or (a plaster) its own face: nothing is painted on it.
    return !(cloth || says(p, {"畳", "タイル", "クッションフロア", "塩ビ", "ビニル", "長尺シート", "カーペット", "カーペツト", "リノリウム", "化粧スレート", "バスパネル", "樹脂製",
                               "ソフト巾木", "珪藻土", "漆喰", "しっくい", "じゅらく", "聚楽", "京壁"}));
  });
}

std::string FinishUse::label() const { return codes.empty() ? part : joined(codes) + "（" + part + "）"; }

std::string FinishRow::codes() const {
  std::vector<std::string> all;
  for (const FinishUse& u : uses)
    for (const std::string& c : u.codes) once(all, c);
  return all.empty() ? "―" : joined(all);
}
std::string FinishRow::places() const {
  // The parts used in the same rooms together: 「壁の仕上げ・天井（居間・寝室）」.
  std::vector<std::pair<std::vector<std::string>, std::vector<std::string>>> by;  // the places, the parts
  std::vector<std::pair<std::string, std::vector<std::string>>> parts;
  for (const FinishUse& u : uses) {
    auto it = std::find_if(parts.begin(), parts.end(), [&](const auto& p) { return p.first == u.part; });
    if (it == parts.end()) it = parts.insert(parts.end(), {u.part, {}});
    for (const std::string& p : u.places) once(it->second, p);
  }
  for (const auto& [part, places] : parts) {
    auto it = std::find_if(by.begin(), by.end(), [&, &its = places](const auto& b) { return b.first == its; });
    if (it == by.end()) it = by.insert(by.end(), {places, {}});
    it->second.push_back(part);
  }
  std::string out;
  for (const auto& [places, names] : by) out += (out.empty() ? "" : "、") + joined(names) + (places.empty() ? "" : "（" + placesOf(places) + "）");
  return out;
}
std::string FinishRow::size() const {
  if (!product.size.empty() && says(product.size, {"厚", "t"})) return product.size;  // lane workset3: said there
  std::string layer;
  for (const double t : thickness) layer += (layer.empty() ? "厚 " : "・") + thicknessText(t);
  // Lane workset3: what the person gave, else what the material's own words say (「H60」).
  const std::string own = product.size.empty() ? named : product.size;
  return layer.empty() ? own : own.empty() ? layer : layer + "、" + own;
}
bool FinishRow::open(const FinishField& f) const {
  if (!finishAsks(material, f)) return false;
  if (f.of == &FinishProduct::size) return size().empty() || (thicknessOpen && product.size.empty());
  return (product.*(f.of)).empty();
}
std::string FinishRow::cell(const FinishField& f) const {
  const std::string words = f.of == &FinishProduct::size ? size() : product.*(f.of);
  if (words.empty()) return finishAsks(material, f) ? kOpen : "―";
  return open(f) ? words + (thickness.empty() ? "、厚さ " : "、ほかの厚さ ") + kOpen : words;
}

std::vector<FinishEntry> finishEntriesOf(const Document& document) {
  std::vector<FinishEntry> out;
  const json all = json::parse(document.settings().projectOutline, nullptr, false);
  if (!all.is_object() || !all.contains(kKey) || !all.at(kKey).is_object() || !all.at(kKey).contains("materials") || !all.at(kKey).at("materials").is_array())
    return out;
  for (const json& j : all.at(kKey).at("materials")) {
    FinishEntry e{textOf(j, "material"), textOf(j, "use"), {}};
    for (const FinishField& f : finishFields()) e.product.*(f.of) = textOf(j, f.key);
    if (!e.material.empty()) out.push_back(std::move(e));
  }
  return out;
}

FinishList finishList(const Document& document) { return finishList(document, finishEntriesOf(document)); }
FinishList finishList(const Document& document, const std::vector<FinishEntry>& given) {
  FinishList out;
  std::vector<bool> used(given.size(), false);
  const auto entry = [&](const std::string& material, const std::string& use) -> const FinishEntry* {
    for (std::size_t i = 0; i < given.size(); ++i)
      if (given[i].material == material && given[i].use == use) return used[i] = true, &given[i];
    return nullptr;
  };
  const auto classes = Modeler::interiorMaterialsOf(document);
  for (const Used& m : materialsIn(document)) {
    std::string cls;
    for (const auto& c : classes)
      if (c.name == m.name) {
        cls = !c.mark.empty() ? c.mark : c.cls == "exempt" ? "規制対象外" : c.cls == "third" ? "第三種" : c.cls == "second" ? "第二種" : c.cls == "first" ? "第一種" : "";
        const std::string fire = c.fire == "noncombustible" ? "不燃材料" : c.fire == "quasi_noncombustible" ? "準不燃材料" : c.fire == "fire_retardant" ? "難燃材料" : "";
        cls += (cls.empty() || fire.empty() ? "" : "・") + fire;
      }
    const auto row = [&](const std::string& use, const std::vector<FinishUse>& uses, const FinishEntry* e) {
      FinishRow r;
      r.material = m.name, r.use = use, r.uses = uses, r.classes = cls;
      if (e) r.product = e->product;
      for (const FinishUse& u : uses)
        if (const auto t = m.thickness.find(u.key); t != m.thickness.end())
          for (const double v : t->second) once(r.thickness, v);
      // Lane workset3 (例題H: 「スタイロ畳 55」 with its thickness 未入力): what the words say, each of the things they name.
      if (static const FinishField& size = *std::find_if(finishFields().begin(), finishFields().end(), [](const FinishField& f) { return f.of == &FinishProduct::size; });
          finishAsks(m.name, size)) {
        const bool layer = !r.thickness.empty();
        for (const std::string& p : partsOf(m.name)) {
          const double t = thicknessOf(p);
          if (!layer && t > 0.0) once(r.thickness, t);
          const auto sizes = sizesOf(p);
          for (const std::string& s : sizes) r.named += (r.named.empty() ? "" : "・") + s;
          // (a gutter's 120角 is the whole of its size)
          if (!layer && t <= 0.0 && finishAsks(p, size) && !(says(p, {"樋"}) && !sizes.empty())) r.thicknessOpen = true;
        }
      }
      out.rows.push_back(std::move(r));
    };
    std::vector<FinishUse> rest, apart;
    for (const FinishUse& u : m.uses) (entry(m.name, u.key) ? apart : rest).push_back(u);
    const FinishEntry* whole = entry(m.name, "");
    if (!rest.empty()) row("", rest, whole);
    for (const FinishUse& u : apart) row(u.key, {u}, entry(m.name, u.key));
  }
  for (std::size_t i = 0; i < given.size(); ++i)
    if (!used[i]) out.unused.push_back(given[i]);
  return out;
}

Status setFinishEntries(Modeler& modeler, const std::vector<FinishEntry>& entries) {
  if (entries.size() > 500) return Status::failure("仕上材は 500 件までです");
  json list = json::array();
  std::set<std::pair<std::string, std::string>> seen;
  for (const FinishEntry& given : entries) {
    const std::string material = trimmed(given.material);
    if (material.empty()) return Status::failure("材の名前（室の仕上げや層の名前と同じ書き方）が要ります");
    if (!seen.insert({material, given.use}).second)
      return Status::failure("「" + material + "」が 2 回あります。同じ材は 1 か所で入れます（記号ごとに違う時は、その記号だけ分けます）");
    json j{{"material", material}};
    if (!given.use.empty()) j["use"] = given.use;
    bool any = false;
    for (const FinishField& f : finishFields()) {
      const std::string words = trimmed(given.product.*(f.of));
      if (!fits(words)) return Status::failure("「" + material + "」の" + f.words + "は 1 行、100 字までです");
      if (!words.empty()) j[f.key] = words, any = true;
    }
    if (any || !given.use.empty()) list.push_back(std::move(j));
  }
  json all = json::object();
  if (!list.empty()) all["materials"] = std::move(list);
  return modeler.setProjectOutlineData(kKey, all.dump(), "", "", "Finish Materials");
}

draw::Table finishMaterialTable(const Document& document) {
  draw::Table t;
  t.title = kFinishMaterialsTitle;
  t.headers = {"記号", "使う所", "材の名前"};
  t.keyColumns = 3;
  const FinishList all = finishList(document);
  const bool classes = std::any_of(all.rows.begin(), all.rows.end(), [](const FinishRow& r) { return !r.classes.empty(); });
  for (const FinishField& f : finishFields()) {
    if (classes && f.of == &FinishProduct::note) t.headers.push_back("ホルムアルデヒド・防火");
    t.headers.push_back(f.words);
  }
  for (const FinishRow& r : all.rows) {
    std::vector<std::string> row{r.codes(), r.places(), r.material};
    for (const FinishField& f : finishFields())
      if (f.of != &FinishProduct::note) row.push_back(r.cell(f));
    if (classes) row.push_back(r.classes.empty() ? "―" : r.classes);
    row.push_back(r.product.note.empty() ? "―" : r.product.note);
    t.rows.push_back(std::move(row));
  }
  if (t.rows.empty()) return t;
  t.notes = {"記号は部位の構成表・仕上げ表・展開図・平面詳細図と同じです（FF 床・WF 壁・C 天井・W 外壁・R 屋根）。同じ材は 1 行にまとめ、記号の「―」は記号の無い部位です。",
             "下地・断熱・防水と構造の材は部位の構成表と使用構造材料一覧表、窓・ドア・雨戸は建具表、ユニットバスなどの設備は衛生器具表です。"};
  if (std::any_of(all.rows.begin(), all.rows.end(), [](const FinishRow& r) { return !r.thickness.empty(); }))
    t.notes.push_back("「厚」の数字は、部位の構成の層の厚さか、材の名前にある厚さ (mm) です。");
  if (std::any_of(all.rows.begin(), all.rows.end(), [](const FinishRow& r) {  // lane workset3
        return std::any_of(finishFields().begin(), finishFields().end(), [&](const FinishField& f) { return f.of != &FinishProduct::note && r.cell(f) == "―"; });
      }))
    t.notes.push_back("「大きさ・厚さ」「塗装・艶」の「―」は、その材では選ばない欄です（クロスの大きさ、畳・タイル・塩ビ・左官の塗装など）。");
  if (classes) t.notes.push_back("「ホルムアルデヒド・防火」は、使用建築材料の入力から引いています。");
  // What was given for one symbol alone and has lost it: the row then says the common product, so it is told here.
  std::string lost;
  std::set<std::string> here;
  for (const FinishRow& r : all.rows) here.insert(r.material);
  for (const FinishEntry& e : all.unused)
    if (!e.use.empty() && here.count(e.material) && !e.product.empty()) lost += (lost.empty() ? "" : "・") + e.material + "（" + e.use.substr(0, e.use.find('|')) + "）";
  if (!lost.empty()) t.notes.push_back("要確認：記号を分けて入れた製品の、使う所が変わって見つからない物があります：" + lost + "。");
  return t;
}

FinishCount finishCount(const Document& document) {
  FinishCount out;
  for (const FinishRow& r : finishList(document).rows) {
    ++out.all;
    out.open += r.product.maker.empty() || r.product.product.empty() || r.product.color.empty();
  }
  return out;
}
}  // namespace sbr::doc
