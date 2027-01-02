// docs/lanes/roofspec.md: the construction set's 特記仕様書. See SpecSheet.h.
#include "sbr/doc/SpecSheet.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>

#include <nlohmann/json.hpp>

#include "sbr/ConstructionRoofParts.h"  // lane roofux1fix
#include "sbr/doc/BuildUps.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/WoodJoints.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/EarthFloor.h"  // lane housefix2
#include "sbr/doc/EnergyDocuments.h"
#include "sbr/doc/EnvelopeDetails.h"
#include "sbr/doc/FireEnvelope.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/FoundationInsulation.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PileSheets.h"
#include "sbr/doc/Porch.h"
#include "sbr/doc/RoofParts.h"
#include "sbr/doc/Roofing.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/FinishMaterials.h"
#include "sbr/doc/SpecInputs.h"
#include "GroundWork.h"  // lane basestd1
#include "sbr/doc/SheetAgreement.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/doc/OtherColumns.h"  // lane housefix2
#include "sbr/doc/AtticVent.h"  // lane housefix2
#include "sbr/doc/SiteDrainage.h"

namespace sbr::doc {
namespace {
const std::string kOpen = "未入力";

// Words in the order they came, each once.
struct Words {
  std::vector<std::string> list;
  void add(const std::string& w) {
    if (!w.empty() && std::find(list.begin(), list.end(), w) == list.end()) list.push_back(w);
  }
  std::string joined(const char* between = "・") const {
    std::string out;
    for (const std::string& w : list) out += (out.empty() ? "" : between) + w;
    return out;
  }
};

std::string kindOf(const Object& o) {
  const auto k = o.attributes.find("kind");
  return k == o.attributes.end() ? std::string() : k->second;
}
bool starts(const std::string& s, const std::string& with) { return s.rfind(with, 0) == 0; }
std::string figure(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%.2f", v);
  std::string s = b;
  while (s.back() == '0') s.pop_back();
  if (s.back() == '.') s.pop_back();
  return s;
}

// A product without its size (「サーモスⅡ-H 06007」 -> 「サーモスⅡ-H」): the sizes are in the 建具表.
std::string seriesOf(const std::string& product) {
  const auto space = product.find_last_of(' ');
  if (space == std::string::npos || space + 4 > product.size()) return product;
  const bool size = std::all_of(product.begin() + static_cast<std::ptrdiff_t>(space) + 1, product.begin() + static_cast<std::ptrdiff_t>(space) + 4,
                                [](char c) { return c >= '0' && c <= '9'; });
  return size ? product.substr(0, space) : product;
}

struct Writer {
  draw::Table& t;
  const std::vector<std::string>& sheets;
  std::string work;

  // Of the sheets named, those the set has.
  std::string at(const std::vector<std::string>& names) const {
    Words w;
    for (const std::string& n : names)
      if (const auto it = std::find_if(sheets.begin(), sheets.end(), [&](const std::string& s) { return starts(s, n); }); it != sheets.end()) {
        // Lane drawpolish3: by the sheet's own name (「電気設備」 alone is no sheet), without its last bracket.
        const auto open = it->rfind("（");
        const std::string whole = open != std::string::npos && open > 0 ? it->substr(0, open) : *it;
        w.add(whole.find("・") == std::string::npos && std::find(sheets.begin(), sheets.end(), n) == sheets.end() ? whole : n);
      }
    return w.joined();
  }
  void row(const std::string& item, const std::string& words, const std::vector<std::string>& names = {}) {
    t.rows.push_back({work, item, words.empty() ? kOpen : words, at(names)});
  }
  // Only when given: what not every house has.
  void given(const std::string& item, const std::string& words, const std::vector<std::string>& names = {}) {
    if (!words.empty()) row(item, words, names);
  }
};
// "R=2.4", or that it is not given: as the 断熱仕様表 says it.
std::string insulationValue(const Object& o) {
  const auto it = o.attributes.find("insulation");
  const nlohmann::json j = nlohmann::json::parse(it == o.attributes.end() ? std::string() : it->second, nullptr, false);
  double r = -1;
  if (j.is_object()) {
    r = j.value("resistance", 0.0);
    if (const double k = j.value("conductivity", 0.0); r <= 0 && k > 0) r = j.value("thickness_mm", 0.0) / 1000 / k;
  }
  return r > 0 ? "R=" + figure(r) + " m2K/W" : "性能値 " + kOpen;
}
}  // namespace

draw::Table specSheetTable(const Document& document, const std::vector<std::string>& sheets) {
  draw::Table t;
  t.title = kSpecSheetTitle;
  t.headers = {"工事", "項目", "仕様", "詳しくは"};
  t.keyColumns = 2;

  bool roof = false, wall = false, balcony = false;
  for (const Object& o : document.objects()) {
    const std::string k = kindOf(o);
    roof |= k == "roof";
    wall |= k == "wall";
    balcony |= k == "balcony";
  }
  const FoundationGroundStudy ground = foundationGroundStudy(document);
  const RoomSchedule rooms = roomSchedule(document);
  if (!roof && !wall && !ground.hasFoundation && rooms.rows.empty()) return t;

  const auto outline = projectOutline(document);
  const auto outlineOf = [&](const char* key) {
    const auto it = outline.find(key);
    return it == outline.end() ? std::string() : projectOutlineText(key, it->second);
  };
  const StructuralSpecs specs = structuralSpecsOf(document);
  const BuildUps ups = buildUps(document);
  // The build-ups of these parts by their symbols alone: what they are made of is in the 部位の構成表.
  const std::vector<std::string> table = {"部位の構成表"};
  const auto symbols = [&](const std::string& part) {
    Words w;
    for (const BuildUp& b : ups.list)
      if (b.part == part) w.add(b.code);
    return w.joined();
  };
  Writer w{t, sheets, {}};
  // Lane interior1: what the sheet's own window keeps (SpecInputs.h), at the end of its work; the works that have no
  // rows otherwise come last.
  const SpecInputs own = specInputsOf(document);
  const std::vector<LaidLayer> under = laidLayers(document);
  std::vector<std::string> ended;
  const auto ownRows = [&](const std::string& work) {
    if (std::find(ended.begin(), ended.end(), work) != ended.end()) return;
    ended.push_back(work);
    w.work = work;
    for (const SpecInputField& f : specInputFields()) {
      if (f.work != work) continue;
      const auto it = own.items.find(f.key);
      const std::string words = it == own.items.end() ? std::string() : it->second;
      // Lane basestd1: what is laid under the foundation is the usual one where nothing is given, as the drawings have it.
      if (const auto laid = std::find_if(under.begin(), under.end(), [&](const LaidLayer& l) { return l.key == f.key; }); laid != under.end() && ground.hasFoundation) {
        w.row(f.item, !laid->standard ? laid->value() : laid->key == "ground_base" ? laid->text() : laid->key == "ground_damp" ? std::string("敷く（標準）") : laid->value());
        continue;
      }
      if (f.always || !words.empty()) w.row(f.item, words);
    }
    // Lane finishspec1: the usual items, by the sentences chosen (SpecClauses.h). None chosen, and none of the person's own: 未入力.
    for (const SpecClause& c : specClauses()) {
      if (c.work != work || (work == "基礎工事" && !ground.hasFoundation)) continue;
      bool said = std::any_of(own.rows.begin(), own.rows.end(), [&](const SpecInputRow& r) { return r.work == work && r.item == c.item; });
      for (const SpecSentence& s : c.sentences)
        if (const auto it = own.clauses.find(s.key); it != own.clauses.end()) w.row(c.item, specSentenceWords(s, it->second)), said = true;
      if (!said) w.row(c.item, "");
    }
    for (const SpecInputRow& r : own.rows)
      if (r.work == work) w.row(r.item, r.words);
  };
  const auto parts = [&](const std::string& item, const std::string& part, const std::string& bare) {
    const std::string codes = symbols(part);
    Words without;
    for (const std::string& b : ups.bare)
      if (!bare.empty() && starts(b, bare)) without.add(b);
    std::string words = codes.empty() ? std::string() : "記号 " + codes;
    if (!codes.empty() && !without.list.empty()) words += "。構成が未入力：" + without.joined();
    w.row(item, words, table);
  };

  // ---- the work as a whole
  w.work = "一般";
  w.row("工事の種別・構造", [&] {
    Words s;
    s.add(outlineOf("work_kind"));
    s.add(outlineOf("structure"));
    return s.joined("、");
  }(), {"計画概要"});
  const std::string begin = outlineOf("start_date"), end = outlineOf("finish_date");
  w.row("工期（予定）", begin.empty() && end.empty() ? "" : (begin.empty() ? kOpen : begin) + " 〜 " + (end.empty() ? kOpen : end), {"計画概要"});

  ownRows("一般");
  ownRows("仮設工事");

  // ---- foundation
  w.work = "基礎工事";
  const FoundationGround& g = ground.ground;
  w.row("地盤の調査", g.surveyMethod.empty() ? "" : g.surveyMethod + (g.surveyDate.empty() ? "" : "（" + g.surveyDate + "）"), {"基礎・地盤説明書"});
  w.row("地盤の長期許容応力度", g.allowableKNm2 ? figure(*g.allowableKNm2) + " kN/m²" + (g.basis.empty() ? "" : "（" + g.basis + "）") : "", {"基礎・地盤説明書"});
  w.row("地盤の改良", g.improvement, {"基礎・地盤説明書"});
  for (const auto& r : pileSpecTable(document).rows)
    if (r.size() >= 2) w.row("杭　" + r[0], r[1], {"杭の仕様表"});
  if (!ground.hasFoundation) w.row("基礎", "");
  static const std::vector<std::pair<const char*, const char*>> figures = {
      {"種類", "種類"}, {"立上りの厚さ", "立上りの厚さ"}, {"底盤の厚さ", "底盤の厚さ"}, {"底盤の幅", "底盤の幅"},
      {"根入れの深さ", "根入れの深さ"}, {"配筋のまとめ", "配筋"}, {"配筋", "配筋"}, {"コンクリートの強度", "コンクリートの強度"},
      {"かぶり厚さ", "かぶり厚さ"}, {"人通口", "人通口"}};
  Words foundationParts;
  for (const FoundationRow& r : ground.rows)
    if (r.part != "地盤" && r.part.find("基礎ぐい") == std::string::npos) foundationParts.add(r.part);
  for (const std::string& part : foundationParts.list)
    for (const auto& [item, words] : figures)
      for (const FoundationRow& r : ground.rows)
        if (r.part == part && r.item == item)
          w.row((foundationParts.list.size() > 1 ? part + "　" : std::string()) + words, r.item == "配筋" ? kOpen : r.value,
                {"基礎・地盤説明書", "基礎断面詳細図", "基礎の配筋表"});
  w.row("床下の換気", underfloorVentText(specs), {"仕様表"});

  ownRows("基礎工事");

  // ---- timber
  w.work = "木工事";
  {
    // A row per member of the 使用構造材料一覧表: its sections, and the materials given.
    const draw::Table materials = structuralMaterialTable(document);
    struct Member {
      Words sections, made;
    };
    std::vector<std::pair<std::string, Member>> members;
    for (const auto& r : materials.rows) {
      if (r.size() < 5 || r[0] == "野地板") continue;  // (below, in the drawings' words)
      auto it = std::find_if(members.begin(), members.end(), [&](const auto& m) { return m.first == r[0]; });
      if (it == members.end()) it = members.insert(members.end(), {r[0], {}});
      it->second.sections.add(r[1]);
      it->second.made.add(r[3] == kOpen ? kOpen : r[3] + (r[4] == kOpen || r[4].empty() ? "" : "　" + r[4]));
    }
    if (members.empty()) w.row("構造の部材", "");
    for (const auto& [name, m] : members)
      w.row(name, (m.made.joined("、") == kOpen ? "樹種・等級 " + kOpen : m.made.joined("、")) + "　" + m.sections.joined("・") + " mm", {"使用構造材料一覧表"});
  }
  for (const auto& line : construction::roofPartLines(document))  // lane roofux1fix
    if (construction::materialWithPart(line.role)) w.row(line.name, line.words, {"小屋伏図", "矩計図"});
  w.row("軸組の構造方法", specs.frameMethod, {"耐力壁仕様一覧", "仕様表"});
  const std::string jointWords = jointFormWords(document).content;
  w.row("継手・仕口", jointWords == "未入力" ? std::string() : jointWords, {"使用金物一覧", "仕様表"});
  // Lane drawreview7: with no words given, the model's ties as the 仕様表 and the 接合金物の一覧 say them.
  if (const auto ties = rafterTieRows(document); specs.rafterTie.empty() && !ties.empty())
    w.row("垂木と軒桁の留め付け", ties[0][1] + " " + ties[0][2] + "（" + ties[0][3] + "）", {"接合金物の一覧"});
  else
    w.row("垂木と軒桁の留め付け", specs.rafterTie, {"接合金物の一覧"});
  if (const OtherColumnJoints others = otherColumnJoints(document); !others.columns.empty())  // lane housefix2
    w.row("耐力壁の付かない柱の柱頭・柱脚", others.given.empty() && others.known() ? std::string("柱の端ごとの入力のとおり") : others.given, {"接合金物の一覧"});
  w.row("床下地合板のくぎと間隔", specs.floorNailing, {});
  w.row("外壁の軸組の下地（腐りやすい部分）", specs.wallBase, {"仕様表"});
  w.row("防腐・防蟻", specs.decay, {"仕様表"});
  if (!symbols("床の構造").empty()) parts("床の構造", "床の構造", "");

  ownRows("木工事");

  // ---- roof
  const std::vector<std::string> finishes = {"外部仕上表"};
  if (roof) {
    w.work = "屋根工事";
    parts("屋根の構成", "屋根", "屋根");
    const RoofingText roofing = roofingText(document, {});
    // The kind is the build-up's when that is the only place it is given: not said twice.
    if (!specs.roofing.empty() || symbols("屋根").empty()) w.row("屋根ふき材", roofing.text, {"屋根伏図"});
    if (const auto attic = atticVentOf(document)) w.row("小屋裏換気", attic->words, {"矩計図", "仕様表"});  // lane housefix2
    w.row("軒天", [&] {  // lane drawpolish3: else the 軒裏's fire construction chosen, as the 外部仕上表 says it
      std::string words = outlineOf("ext_soffit");
      return words.empty() ? eaveFireWords(document) : words;
    }(), finishes);
    w.row("破風・鼻隠し", [&] {  // lane roofmat1: else the 鼻隠し's own 仕上げ, as the 外部仕上表 says it
      const std::string words = outlineOf("ext_fascia");
      return words.empty() ? construction::fasciaFinishWords(document) : words;
    }(), finishes);
    w.row("雨樋", outlineOf("ext_gutter"), finishes);
    int pipes = 0;
    Words notes;
    for (const DrainagePoint& p : siteDrainageOf(document).points)
      if (p.kind == "downspout") ++pipes, notes.add(p.note);
    // The parts on the roofs (docs/lanes/roofparts1.md): each kind's words once, with how many or how long.
    for (const char* kind : {"roof_gutter", "snow_guard", "skylight", "ridge_vent"}) {
      std::vector<std::pair<std::string, std::pair<int, double>>> said;
      for (const PlacedRoofPart& p : roofParts(document)) {
        if (p.spec.kind != kind || !p.lost.empty()) continue;
        PlacedRoofPart same = p;
        same.lost = "-";  // (its words without its own length: the lengths are added up)
        const std::string text = same.words();
        auto at = std::find_if(said.begin(), said.end(), [&](const auto& s) { return s.first == text; });
        if (at == said.end()) at = said.insert(said.end(), {text, {0, 0.0}});
        ++at->second.first;
        at->second.second += p.length;
      }
      std::string text;
      for (const auto& [words, sum] : said) {
        char amount[48];
        if (std::string(kind) == "skylight") std::snprintf(amount, sizeof amount, "%d か所", sum.first);
        else std::snprintf(amount, sizeof amount, "延べ %.1f m", sum.second / 1000.0);
        text += (text.empty() ? "" : "／") + words + (words.empty() ? "" : "　") + amount;
      }
      if (!text.empty()) w.row(roofPartWord(kind), text, {"屋根伏図"});
    }
    if (pipes) w.row("竪樋", std::to_string(pipes) + " か所" + (notes.list.empty() ? "" : "　" + notes.joined()), {"屋根伏図", "配置図"});
    ownRows("屋根工事");
  }

  // ---- outside
  if (wall) {
    w.work = "外装工事";
    parts("外壁の構成", "外壁", "壁");
    w.row("基礎の仕上げ", outlineOf("ext_foundation"), finishes);
    w.given("雨戸・シャッター", outlineOf("ext_shutter"), finishes);
    if (std::any_of(document.objects().begin(), document.objects().end(), [](const Object& o) {
          const auto k = o.attributes.find("kind");
          return k != o.attributes.end() && k->second == "canopy";
        }))
      w.row("庇", outlineOf("ext_canopy"), finishes);  // lane reviewfix1
    else
      w.given("庇", outlineOf("ext_canopy"), finishes);
    if (!porchesIn(document).empty())
      w.row("ポーチ", outlineOf("ext_porch").empty() ? porchFinishWords(document) : outlineOf("ext_porch"), finishes);
    else
      w.given("ポーチ", outlineOf("ext_porch"), finishes);
    if (balcony) w.row("ベランダ・バルコニー", balconyFinishWords(document), finishes);  // lane drawreview7
    else w.given("ベランダ・バルコニー", outlineOf("ext_balcony"), finishes);
    ownRows("外装工事");
  }

  // ---- insulation: by the symbol where the part has one, with its R; in words where it has none
  w.work = "断熱工事";
  {
    struct Kind {
      const char* kind;
      const char* words;
      std::vector<std::pair<std::string, Words>> made;  // the words -> the symbols that have them
    };
    std::vector<Kind> kinds = {{"roof", "屋根", {}}, {"ceiling", "天井", {}}, {"wall", "壁", {}}, {"slab", "床", {}}};
    bool any = false;
    for (Kind& k : kinds) {
      for (const Object& o : document.objects()) {
        if (kindOf(o) != k.kind || !document.isVisible(o.id)) continue;
        const std::string text = Modeler::insulationText(o);
        if (text.empty()) continue;
        any = true;
        const std::string r = insulationValue(o);
        const auto code = ups.ofObject.find(o.id);
        const std::string words = code == ups.ofObject.end() ? text + "　" + r : r;
        auto it = std::find_if(k.made.begin(), k.made.end(), [&](const auto& m) { return m.first == words; });
        if (it == k.made.end()) it = k.made.insert(k.made.end(), {words, {}});
        if (code != ups.ofObject.end()) it->second.add(code->second);
      }
      for (const auto& [words, codes] : k.made)
        w.row(k.words, codes.list.empty() ? words : "記号 " + codes.joined() + "　" + words, codes.list.empty() ? std::vector<std::string>{"断熱仕様表"} : std::vector<std::string>{"部位の構成表", "断熱仕様表"});
    }
    for (const auto& r : foundationInsulationRows(document))
      if (r.size() >= 4 && !r[2].empty()) {
        any = true;
        w.row(r[0], r[1] + " " + r[2] + " mm　" + (r[3] == kOpen ? "性能値 " + kOpen : r[3]), {"断熱仕様表"});
      }
    if (!any) w.row("断熱材", "");
    ownRows("断熱工事");
  }

  // ---- doors and windows: the marks that share a fitting, a glass and a U
  const OpeningSchedule openings = openingSchedule(document);
  if (!openings.rows.empty()) {
    w.work = "建具工事";
    std::map<std::pair<int, std::string>, Words> marks;  // (outer window, outer door, inner), the words
    for (const OpeningRow& o : openings.rows) {
      if (o.noFitting || (o.kind != "window" && o.kind != "door")) continue;
      Words s;
      s.add(o.fitting.empty() ? "種類 " + kOpen : o.fitting);
      s.add(seriesOf(o.product));
      if (!o.inner) {
        s.add(o.glass.empty() ? (o.kind == "window" ? "ガラス " + kOpen : std::string()) : o.glass);
        s.add(o.uValue < 0 ? "U " + kOpen : "U=" + figure(o.uValue));
      }
      s.add(o.fireSpec);
      marks[{o.inner ? 2 : o.kind == "window" ? 0 : 1, s.joined("　")}].add(o.mark);
    }
    static const char* const kinds[] = {"外部の窓", "外部のドア", "内部の建具"};
    for (auto& [key, m] : marks) {
      std::sort(m.list.begin(), m.list.end(), [](const std::string& a, const std::string& b) { return a.size() != b.size() ? a.size() < b.size() : a < b; });
      w.row(kinds[key.first], m.joined() + "：" + key.second, key.first == 2 ? std::vector<std::string>{"建具表"} : std::vector<std::string>{"建具表", "開口部仕様表"});
    }
    ownRows("建具工事");
  }

  // ---- inside
  if (!rooms.rows.empty() || !symbols("内壁").empty()) {
    w.work = "内装工事";
    if (!symbols("内壁").empty()) parts("内壁の構成", "内壁", wall && symbols("外壁").empty() ? "壁" : "");
    // A finish with the rooms that have it; then the rooms without one.
    const auto finish = [&](const std::string& item, const std::string& part, const std::map<ObjectId, std::string>* codes,
                            const std::function<std::string(const RoomRow&)>& words) {
      std::vector<std::pair<std::string, Words>> by;
      Words without;
      for (const RoomRow& r : rooms.rows) {
        if (codes ? codes->count(r.id) > 0 : !words(r).empty()) {
          if (codes) continue;
          const std::string key = words(r);
          auto it = std::find_if(by.begin(), by.end(), [&](const auto& b) { return b.first == key; });
          if (it == by.end()) it = by.insert(by.end(), {key, {}});
          it->second.add(r.name);
        } else if (!(item == "天井" && r.noCeiling) && !(item == "床" && isVoidRoom(r.name, r.use)) &&  // lane drawreview7: no floor there
                   !(item == "巾木" && (finishIsUnit(r.floor) || isVoidRoom(r.name, r.use)))) {
          without.add(r.name);
        }
      }
      const std::vector<std::string> where = codes ? table : std::vector<std::string>{"仕上げ表"};
      if (codes && !symbols(part).empty()) w.row(item, "記号 " + symbols(part), where);
      for (const auto& [key, names] : by) w.row(item, key + "（" + names.joined() + "）", where);
      if (!without.list.empty()) w.row(item, kOpen + "：" + without.joined(), where);
    };
    finish("床", "床の仕上げ", &ups.floorOf, {});
    for (const EarthFloorShape& e : earthFloorsIn(document)) {  // lane housefix2: a part's own finish (the whole room's is the room's)
      if (e.whole) continue;
      char step[32];
      std::snprintf(step, sizeof step, "%+lld", std::llround(e.floorOffset));
      w.row("土間の床", (e.finish.empty() ? kOpen : e.finish) + "＋下地 土間コンクリート " + figure(e.thickness) + "、巾木 " +
                            (e.skirting.empty() ? kOpen : e.skirting) + "（" + e.name + "、FL" + step + "）", {"仕上げ表"});
    }
    finish("壁", "壁の仕上げ", &ups.wallOf, {});  // lane detailrest2: by its symbol, as the floors and the ceilings
    finish("天井", "天井", &ups.ceilingOf, {});
    finish("巾木", "", nullptr, [](const RoomRow& r) { return r.skirting; });
    if (const FinishCount products = finishCount(document); products.all > 0)  // lane finishspec1
      w.row(kFinishProductsItem, products.open == 0 ? "仕上材の一覧による" : kOpen + "のある材：" + std::to_string(products.open) + "（全 " + std::to_string(products.all) + "）",
            {kFinishMaterialsTitle});
    ownRows("内装工事");
  }

  // ---- services
  w.work = "設備工事";
  const auto items = Modeler::equipmentOf(document);
  for (const auto& [key, label] : Modeler::equipmentKinds()) {
    bool found = false;
    for (const auto& e : items) {
      if (e.kind != key) continue;
      found = true;
      w.row(label, e.name + (e.model.empty() ? "（型番 " + kOpen + "）" : "　型番 " + e.model) + "　" + equipmentCountWords(document, e.kind, e.count, true) +
                       (e.value.empty() ? "" : "　" + e.value), {"機器表"});
    }
    if (!found && (key == "ventilation" || key == "hot_water" || key == "heating_cooling" || key == "lighting")) w.row(label, "", {"機器表"});
  }
  const PlumbingData plumbing = plumbingOf(document);
  for (const auto& [key, label] : pipeSystems()) {
    Words made;
    for (const PipeMaterial& p : plumbing.materials)
      if (p.system == key)
        made.add((p.place.empty() ? "" : p.place + "：") + p.material + (p.diameter.empty() ? "" : " " + p.diameter) + (p.measure.empty() ? "" : "（" + p.measure + "）"));
    // The outline's one line where no material is given.
    if (made.list.empty() && (key == "water" || key == "hot_water")) made.add(specs.supplyPipe);
    if (made.list.empty() && key == "drain") made.add(specs.drainPipe);
    if (!made.list.empty() || key == "water" || key == "hot_water" || key == "drain") w.row(label, made.joined("、"), {"配管設備の使用材料表"});
  }
  for (const auto& [item, key] : std::vector<std::pair<const char*, const char*>>{
           {"給水の方法", "supply_water"}, {"給湯の方法", "supply_hot_water"}, {"排水の方法", "supply_drainage"}, {"ガス", "supply_gas"}})
    w.row(item, outlineOf(key), {"計画概要"});
  w.row("給湯設備の転倒防止", specs.waterHeater, {"仕様表"});
  w.row("電気の引込み", [&] {
    Words s;
    s.add(plumbing.electrical.supply);
    s.add(plumbing.electrical.service);
    s.add(plumbing.electrical.note);
    return s.joined("、");
  }(), {"電気設備"});
  int measures = 0;
  for (const PlumbingSpecItem& i : plumbingSpecItems()) measures += plumbing.spec.count(i.key) > 0;
  w.row("配管の腐食・逆流・凍結などの措置",
        measures ? std::to_string(plumbingSpecItems().size()) + " 項目のうち " + std::to_string(measures) + " 項目が入力済み" : "", {"配管設備の仕様書"});
  ownRows("設備工事");
  for (const SpecInputField& f : specInputFields()) ownRows(f.work);
  for (const SpecInputRow& r : own.rows) ownRows(r.work);

  std::size_t open = 0;
  for (const auto& r : t.rows) open += r[2].find(kOpen) != std::string::npos;
  t.notes = {"モデルと設定に入っている値を、工事の種別ごとに集めた表です。値は元の所で直すと、ここも変わります。",
             "記号（R 屋根・W 壁・FS 床の構造・FF 床の仕上げ・WF 室の壁の仕上げ・C 天井）の中身は部位の構成表にあります。"};
  if (open)
    t.notes.push_back("未入力のある行：" + std::to_string(open) + "。工事の前に決めて入れます。入れる所は「特記仕様書の入力」の窓に、行ごとに出ます。");
  if (ground.hasFoundation && std::any_of(under.begin(), under.end(), [](const LaidLayer& l) { return l.standard || l.usualThickness; }))
    t.notes.push_back("「（標準）」の砕石・捨てコンクリート・防湿シートは、入力が無いので " + laidLayersSource() + " の値です。変える時は「特記仕様書の入力」に入れます。");
  t.notes.push_back("この表に無い施工の方法・品質の基準は、書いていません。");
  return t;
}
}  // namespace sbr::doc
