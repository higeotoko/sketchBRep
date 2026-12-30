// docs/lanes/energy6.md §1: the 一次エネ's candidates from the equipment list and the devices. See EnergyHouseCandidates.h.
//
// The rules are the input guide's (エネルギー消費性能計算プログラム（住宅版）「入力の手引き」, house.lowenergy.mlit.go.jp/dictionary,
// read 2026-12-30): 暖房設備機器等の評価の優先順位, エネルギー消費効率の区分の評価の順位, 局所換気設備は選択しない, 複数の全般換気設備,
// 給湯機の評価の順位, ヘッダー分岐後の配管径, 複数の水栓, 調光・人感センサー（いずれか）.
#include "sbr/doc/EnergyHouseCandidates.h"

#include <algorithm>
#include <cstdlib>
#include <cmath>
#include <iterator>
#include <optional>
#include <set>
#include <tuple>

#include <nlohmann/json.hpp>

#include "EnergyWebText.h"
#include "sbr/doc/EnergyHouse.h"
#include "sbr/doc/EnvelopeInputs.h"
#include "sbr/doc/Fixtures.h"
#include "sbr/doc/Lighting.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"

namespace sbr::doc {

using json = nlohmann::json;

namespace {

using Words = std::vector<std::string>;

// Full-width ASCII to half, letters to capitals, spaces out: 「ＬＥＤ」「 Led」 → 「LED」, 「（い）」 → 「(い)」.
std::string plain(const std::string& s) {
  std::string out;
  for (std::size_t i = 0; i < s.size();) {
    const unsigned char a = static_cast<unsigned char>(s[i]);
    if (a == 0xEF && i + 2 < s.size()) {
      const unsigned char b = static_cast<unsigned char>(s[i + 1]), c = static_cast<unsigned char>(s[i + 2]);
      const unsigned code = ((a & 0x0Fu) << 12) | ((b & 0x3Fu) << 6) | (c & 0x3Fu);
      if (code >= 0xFF01 && code <= 0xFF5E) {
        out += static_cast<char>(code - 0xFEE0);
        i += 3;
        continue;
      }
    }
    if (s.compare(i, 3, "　") == 0) {
      i += 3;
      continue;
    }
    if (a != ' ' && a != '\t') out += static_cast<char>(a);
    ++i;
  }
  for (char& c : out)
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
  return out;
}

bool has(const std::string& s, const std::string& w) { return s.find(w) != std::string::npos; }
bool any(const std::string& s, const Words& words) {
  return std::any_of(words.begin(), words.end(), [&](const std::string& w) { return has(s, w); });
}

// The number right after a word (「モード熱効率 83.7%」 → 83.7): at most `gap` bytes of other words between, none of them
// a digit; `percent`: whether a % follows.
std::optional<double> after(const std::string& s, const std::string& word, bool* percent = nullptr, std::size_t gap = 24) {
  for (std::size_t at = s.find(word); at != std::string::npos; at = s.find(word, at + 1)) {
    std::size_t i = at + word.size();
    const std::size_t stop = std::min(s.size(), i + gap);
    while (i < stop && !(s[i] >= '0' && s[i] <= '9')) ++i;
    if (i >= stop) continue;
    char* end = nullptr;
    const double v = std::strtod(s.c_str() + i, &end);
    if (percent) *percent = end && *end == '%';
    return v;
  }
  return std::nullopt;
}
// The number right before a unit (「4.5kW」 → 4.5).
std::optional<double> before(const std::string& s, const std::string& unit) {
  for (std::size_t at = s.find(unit); at != std::string::npos; at = s.find(unit, at + 1)) {
    std::size_t i = at;
    while (i > 0 && ((s[i - 1] >= '0' && s[i - 1] <= '9') || s[i - 1] == '.')) --i;
    if (i < at) return std::strtod(s.substr(i, at - i).c_str(), nullptr);
  }
  return std::nullopt;
}
std::string number(double v) {
  std::string s = web_text::fixed(v, 3);
  while (s.back() == '0') s.pop_back();
  if (s.back() == '.') s.pop_back();
  return s;
}
std::string joined(const Words& words, const char* between) {
  std::string out;
  for (const std::string& w : words) out += (out.empty() ? "" : between) + w;
  return out;
}

// One thing read: a row of the equipment list or a device on the plan, with its words and the rooms it is in.
struct Thing {
  std::string kind;   // an equipment kind, or the device's
  std::string name;   // for the words
  std::string text;   // plain: every word of it
  std::string where;  // plain: its place only
  std::string control;  // plain: 制御方法 only
  std::string from;   // 機器表 2 行目「…」 / 平面図の …
  std::set<std::string> groups;  // main / other / non, from the place; empty: not known
};

struct Reader {
  const Document& document;
  const std::map<std::string, std::string> spec;
  const EnvelopeInputs in;
  HouseCandidates out;
  std::vector<Thing> things;

  explicit Reader(const Document& d) : document(d), spec(energyHouseSpec(d)), in(envelopeInputs(d)) {}

  std::string label(const std::string& field) const {
    const HouseField* f = houseField(field);
    return f ? f->section + "：" + f->label : field;
  }
  void take(const std::string& field, const std::string& value, const std::string& source, const std::string& why = {}) {
    const HouseField* f = houseField(field);
    if (!f || out.of(field)) return;
    HouseCandidate c;
    c.field = field;
    c.value = value;
    c.label = label(field);
    c.text = houseValueText(*f, value);
    c.source = source;
    c.why = why;
    if (const auto it = spec.find(field); it != spec.end()) c.now = it->second;
    // the same number written otherwise is the same value
    if (f->kind == "number" && !c.now.empty() && std::abs(std::atof(c.now.c_str()) - std::atof(value.c_str())) < 1e-9) c.now = value;
    c.asked = houseFieldApplies(field, spec);
    out.candidates.push_back(std::move(c));
  }
  // Said only while the field has no value: a person who has given it has settled it.
  void open(const std::string& field, const std::string& words, const std::string& source = {}) {
    if (spec.count(field) || out.of(field)) return;
    for (const HouseOpenPoint& o : out.open)
      if (o.field == field) return;
    out.open.push_back({field, label(field), words, source});
  }

  // The rooms a place names: the model's rooms by their names (and so their 主たる居室 etc.), else the words that can only be one.
  std::set<std::string> groupsOf(const std::string& where) const {
    std::set<std::string> found;
    if (where.empty()) return found;
    if (any(where, {"各居室", "全居室", "全室", "すべての居室", "全ての居室"})) return {"main", "other"};
    std::string rest = where;
    std::vector<std::pair<std::string, std::string>> names;
    for (const FloorAreaRoom& r : in.floors.rooms)
      if (r.name.size() > 3 && !r.group.empty()) names.push_back({plain(r.name), r.group});
    std::stable_sort(names.begin(), names.end(), [](const auto& a, const auto& b) { return a.first.size() > b.first.size(); });
    for (const auto& [name, group] : names)
      for (std::size_t at = rest.find(name); at != std::string::npos; at = rest.find(name)) {
        found.insert(group);
        rest.replace(at, name.size(), "/");
      }
    if (has(rest, "主たる居室")) found.insert("main");
    if (has(rest, "その他の居室")) found.insert("other");
    if (has(rest, "非居室")) found.insert("non");
    if (!found.empty()) return found;
    if (any(rest, {"LDK", "リビング", "居間", "ダイニング", "食堂", "キッチン", "台所"})) found.insert("main");
    if (any(rest, {"寝室", "子供室", "子ども室", "子供部屋", "子ども部屋"})) found.insert("other");
    if (any(rest, {"トイレ", "便所", "玄関", "廊下", "洗面", "脱衣", "浴室", "階段", "ホール", "納戸", "クローゼット", "WIC", "ポーチ"}))
      found.insert("non");
    return found;
  }

  void read() {
    int row = 0;
    for (const Modeler::EquipmentItem& e : Modeler::equipmentOf(document)) {
      ++row;
      Thing t;
      t.kind = e.kind;
      t.name = e.name;
      t.text = plain(e.name + "／" + e.model + "／" + e.value + "／" + e.location + "／" + e.control);
      t.where = plain(e.location);
      t.control = plain(e.control);
      t.from = "機器表 " + std::to_string(row) + " 行目「" + e.name + "」";
      t.groups = groupsOf(t.where);
      if (t.groups.empty()) t.groups = groupsOf(plain(e.name));  // 「LDK エアコン」
      things.push_back(std::move(t));
    }
  }

  // What several rows say of one thing, joined for the words.
  static std::string sources(const std::vector<const Thing*>& of) {
    Words names;
    for (const Thing* t : of)
      if (std::find(names.begin(), names.end(), t->from) == names.end()) names.push_back(t->from);
    return joined(names, "、");
  }

  // ---- 暖房・冷房
  // 評価の優先順位 (1 first), the guide's table (a pellet stove among others is taken); 0: none of them.
  static int heatingRank(const std::string& kind) {
    static const std::vector<std::string> order = {"pellet", "electric_storage", "electric_floor", "fan_convector", "floor_rac",
                                                   "hotwater_floor", "ff", "panel", "room_ac"};
    const auto it = std::find(order.begin(), order.end(), kind);
    return it == order.end() ? 0 : static_cast<int>(it - order.begin()) + 1;
  }
  static bool isRoomAc(const Thing& t) {
    return any(t.text, {"エアコン", "エアーコンディショナー", "エアコンディショナー"}) &&
           !any(t.text, {"マルチ", "全館", "ダクト", "セントラル", "床暖房"});
  }
  // The kinds a row can be, for heating ("": not one the words settle).
  static std::string heatingKind(const Thing& t) {
    if (isRoomAc(t)) return has(t.text, "冷房専用") ? "" : "room_ac";
    if (has(t.text, "ペレットストーブ")) return "pellet";
    if (has(t.text, "ファンコンベクター")) return "fan_convector";
    if (any(t.text, {"パネルラジエーター", "パネルヒーター", "温水パネル"})) return any(t.text, {"電気パネル", "電気式"}) ? "" : "panel";
    if (has(t.text, "床暖房") && has(t.text, "エアコンディショナー付")) return "floor_rac";
    if (has(t.text, "温水") && has(t.text, "床暖房")) return "hotwater_floor";
    if (any(t.text, {"FF暖房", "FF式", "FFヒーター", "FFストーブ"})) return "ff";
    if (has(t.text, "蓄熱暖房")) return has(t.text, "電気") || !any(t.text, {"温水", "ガス"}) ? "electric_storage" : "";
    if (has(t.text, "床暖房") && any(t.text, {"電気", "ヒーター式", "PTC"}) && !has(t.text, "温水")) return "electric_floor";
    return {};
  }

  void roomAcs(const std::string& use, const std::string& zone, const std::vector<const Thing*>& acs) {
    const std::string p = use + "." + zone + ".";
    // 区分: the worst of them (は, ろ, い); one without its words leaves it open.
    static const std::vector<std::pair<std::string, std::string>> classes = {{"HA", "(は)"}, {"RO", "(ろ)"}, {"I", "(い)"}};
    std::string worst, worstFrom;
    bool all = true;
    for (const Thing* t : acs) {
      std::string own;
      for (const auto& [code, mark] : classes)
        if (own.empty() && has(t->text, "区分" + mark)) own = code;
      if (own.empty() && has(t->text, "区分")) {
        for (const auto& [code, mark] : classes)
          if (has(t->text, "区分" + mark.substr(1, mark.size() - 2)) || has(t->text, "区分「" + mark.substr(1, mark.size() - 2) + "」")) own = code;
      }
      if (own.empty()) all = false;
      else if (worst.empty() || (own == "HA") || (own == "RO" && worst == "I")) worst = own, worstFrom = t->from + "の性能値";
    }
    if (all && !worst.empty())
      take(p + "rac_efficiency", worst, worstFrom, acs.size() > 1 ? "2 台以上なら、は・ろ・い の順で先の区分を選ぶ（入力の手引き）" : "");
    else
      open(p + "rac_efficiency", "カタログの「エネルギー消費効率の区分（い・ろ・は）」。機器表の性能値に「区分（い）」のように書くと候補になる。空のままなら（は）で計算される",
           sources(acs));
    bool every = true, none = false;
    for (const Thing* t : acs) {
      const std::size_t at = t->text.find("小能力時高効率");
      const bool words = at != std::string::npos;
      const bool without = words && any(t->text.substr(at, 90), {"搭載しない", "搭載なし", "搭載無し", "非搭載", "コンプレッサーなし", "コンプレッサー無し"});
      if (without) none = true;
      if (!words || without) every = false;
    }
    if (every && !acs.empty()) take(p + "compressor", "Variable", sources(acs), "その居室のすべてのエアコンが搭載（入力の手引き）");
    else if (none) take(p + "compressor", "Single", sources(acs));
    else
      open(p + "compressor", "カタログに「小能力時高効率型コンプレッサー」搭載とあるか。確かめられない時は「搭載しない」を選ぶ（入力の手引き）", sources(acs));
  }

  void heatingCooling() {
    std::vector<const Thing*> rows, nowhere;
    for (const Thing& t : things)
      if (t.kind == "heating_cooling") {
        rows.push_back(&t);
        if (!t.groups.count("main") && !t.groups.count("other")) nowhere.push_back(&t);
      }
    // The indoor units a person has put on the plan (not the ones still 案).
    std::vector<Thing> placed;
    {
      const LightModel model = lightModel(document);
      std::map<ObjectId, const FloorAreaRoom*> rooms;
      for (const FloorAreaRoom& r : in.floors.rooms) rooms[r.id] = &r;
      for (const LightDevice& d : lightDevicesIn(document)) {
        if (d.kind != "ac_indoor" || d.proposed) continue;
        const LightRoom* room = model.roomOf(d);
        const auto at = room ? rooms.find(room->id) : rooms.end();
        if (at == rooms.end() || at->second->group.empty()) continue;
        Thing t;
        t.kind = "heating_cooling";
        t.name = "エアコン（室内機）";
        t.text = plain("エアコン／" + d.product + "／" + d.note);
        t.from = "平面図の「" + at->second->name + "」のエアコン（室内機）";
        t.groups = {at->second->group};
        placed.push_back(std::move(t));
      }
    }
    // A row that is only the hot water heating's heat source (温水暖房専用の熱源機): not a zone's device.
    const auto isSource = [](const Thing& t) { return any(t.text, {"温水暖房機", "温水暖房用熱源機", "温水暖房専用", "床暖房専用熱源機"}); };
    // The central air conditioner for the whole dwelling
    std::vector<const Thing*> centrals, sourceRows;
    for (const Thing* t : rows) {
      if (any(t->text, {"全館空調", "全館冷暖房", "ダクト式セントラル", "セントラル空調"})) centrals.push_back(t);
      else if (isSource(*t)) sourceRows.push_back(t);
    }
    if (!centrals.empty())
      for (const std::string use : {"heating", "cooling"}) {
        if (any(centrals.front()->text, {use == "heating" ? "冷房専用" : "暖房専用"})) continue;
        const std::string& s = centrals.front()->text;
        if (has(s, "ヒートポンプ") && has(s, "ダクト") && !has(s, "マルチ")) take(use + ".method", "Central", sources(centrals), "ヒートポンプ式でダクト式、室内機が 1 台の物（入力の手引き）");
        else
          open(use + ".method", "ヒートポンプ式のダクト式セントラル空調機か（室外機 1 台に室内機 2 台以上のマルチや、ヒートポンプ式でない物は「居室のみ」の「その他」になる＝入力の手引き）",
               sources(centrals));
      }
    if (!sourceRows.empty()) {
      const std::string& s = sourceRows.front()->text;
      const bool gas = any(s, {"ガス", "LPG", "エコジョーズ"}), oil = any(s, {"石油", "灯油", "エコフィール"});
      const bool latent = any(s, {"潜熱回収", "エコジョーズ", "エコフィール"}), classic = has(s, "従来型");
      if (sourceRows.size() == 1 && has(s, "地中熱")) take("heating.source.type", "GeothermalHeatPump", sources(sourceRows));
      else if (sourceRows.size() == 1 && has(s, "ヒートポンプ") && !gas) take("heating.source.type", "ElectricHeatPump", sources(sourceRows));
      else if (sourceRows.size() == 1 && gas != oil && latent != classic)
        take("heating.source.type", std::string(gas ? "Gas" : "Oil") + (latent ? "LatentHeatRecovery" : "Classic"), sources(sourceRows));
      else open("heating.source.type", "熱源機の燃料（ガス・石油・電気ヒートポンプ・地中熱）と、潜熱回収型か従来型か", sources(sourceRows));
    }
    for (const std::string use : {"heating", "cooling"}) {
      if (!centrals.empty()) continue;
      const bool heating = use == "heating";
      for (const auto& [zone, group] : {std::pair<std::string, std::string>{"ldk", "main"}, {"other", "other"}}) {
        const std::string p = use + "." + zone + ".";
        std::map<std::string, std::vector<const Thing*>> kinds;
        std::vector<const Thing*> unknown;
        const auto look = [&](const Thing& t) {
          if (!t.groups.count(group) || isSource(t)) return;
          std::string kind = heating ? heatingKind(t) : (isRoomAc(t) && !has(t.text, "暖房専用") ? "room_ac" : "");
          if (!kind.empty()) kinds[kind].push_back(&t);
          else if (heating ? !has(t.text, "冷房専用") : heatingKind(t).empty() && !any(t.text, {"暖房", "ストーブ", "パネルラジエーター"})) unknown.push_back(&t);
        };
        for (const Thing* t : rows) look(*t);
        // A unit on the plan counts when the list has none for the zone (the list and the plan are matched elsewhere).
        if (kinds.empty() && unknown.empty())
          for (const Thing& t : placed) look(t);
        if (!unknown.empty()) {
          open(p + "kind", "この機器が Web プログラムのどの機器に当たるか（名前だけでは決まらない）", sources(unknown));
          continue;
        }
        if (kinds.empty()) {
          if (!nowhere.empty())
            open(p + "kind", "機器をどの居室に置くか（機器表の「位置」に室の名前を書く。例：LDK 壁付け）", sources(nowhere));
          else if (!rows.empty())
            open(p + "kind", "この居室の機器が機器表に無い。置かないなら「設置しない」を選ぶ");
          continue;
        }
        std::string best;
        for (const auto& [kind, of] : kinds)
          if (best.empty() || heatingRank(kind) < heatingRank(best)) best = kind;
        const auto& of = kinds.at(best);
        take(p + "kind", best, sources(of), kinds.size() > 1 ? "違う機器が複数ある時は、評価の優先順位が先の機器を選ぶ（入力の手引き）" : "");
        if (heating && (best == "panel" || best == "hotwater_floor" || best == "fan_convector"))
          open("heating.source.type", "温水をつくる熱源機がどれか（温水暖房専用・給湯との一体型・コージェネレーション）", sources(of));
        if (best == "hotwater_floor" || best == "floor_rac" || best == "electric_floor")
          open(p + "upward_rate", "床の断熱から求める上面放熱率（国の「床暖房の上面放熱率の簡易計算ツール」）", sources(of));
        if (best == "room_ac") roomAcs(use, zone, of);
        if (best == "ff") {
          std::optional<double> worst;
          for (const Thing* t : of)
            for (const char* word : {"熱効率", "消費効率", "効率"})
              if (const auto v = after(t->text, word)) {
                if (*v >= 30 && *v <= 100 && (!worst || *v < *worst)) worst = v;
                break;
              }
          if (worst) take(p + "ff_efficiency", number(*worst), sources(of) + "の性能値");
          else open(p + "ff_efficiency", "カタログの定格能力におけるエネルギー消費効率（%）。空のままなら入力しない", sources(of));
        }
      }
    }
  }

  // ---- 換気（24 時間換気だけ。局所換気は選ばない＝入力の手引き）
  static std::string ventType(const std::string& s, std::string* lacking) {
    const bool first = any(s, {"第1種", "第一種", "1種換気", "一種換気"});
    const bool other = any(s, {"第2種", "第二種", "第3種", "第三種", "2種換気", "二種換気", "3種換気", "三種換気"});
    if (first == other) {
      *lacking = "第一種・第二種・第三種のどれか（給気と排気のどちらを機械でするか）";
      return {};
    }
    const bool ductless = any(s, {"非ダクト", "ダクトレス"});
    const bool wall = ductless || any(s, {"壁付", "壁掛", "パイプファン", "パイプ用ファン"});
    const bool duct = !ductless && has(s, "ダクト");
    if (wall == duct) {
      *lacking = "ダクト式か壁付け式か";
      return {};
    }
    return first ? (duct ? "DuctVentilation1" : "WallMount1") : (duct ? "DuctVentilation2or3" : "WallMount2or3");
  }

  void ventilation() {
    std::vector<const Thing*> whole;
    bool anyRow = false;
    Words left;
    for (const Thing& t : things) {
      if (t.kind != "ventilation") continue;
      anyRow = true;
      const bool general = any(t.text, {"24時間", "24H", "24換気", "常時", "全般換気", "第1種", "第一種", "第2種", "第二種", "第3種", "第三種"});
      if (!general || any(t.text, {"局所", "レンジフード"})) left.push_back(t.name);
      else whole.push_back(&t);
    }
    if (whole.empty()) {
      if (anyRow)
        open("vent.type", "24 時間換気に使う機器がどれか（制御方法に「24時間連続運転」、名前に「第3種」など）。局所換気（" + joined(left, "・") + "）は選ばない");
      return;
    }
    // several systems: the one with the largest 比消費電力 of the guide's table
    const auto rank = [](const std::string& type, bool exchanger) {
      if (type == "DuctVentilation1") return exchanger ? 0.700 : 0.500;
      if (type == "WallMount1") return exchanger ? 0.6999 : 0.3999;
      return type == "DuctVentilation2or3" ? 0.400 : 0.300;
    };
    std::string best;
    double most = 0;
    std::set<std::string> types;
    for (const Thing* t : whole) {
      std::string lacking;
      const std::string type = ventType(t->text, &lacking);
      if (type.empty()) {
        open("vent.type", lacking, t->from);
        types.clear();
        best.clear();
        break;
      }
      types.insert(type);
      const double r = rank(type, any(t->text, {"熱交換", "全熱", "顕熱"}));
      if (r > most) most = r, best = type;
    }
    if (!best.empty())
      take("vent.type", best, sources(whole), types.size() > 1 ? "方式が複数ある時は、比消費電力が最も大きい方式を選ぶ（入力の手引き）" : "");
    // 比消費電力: as written; of several only the same one (else the sums of W and m³/h are needed)
    std::set<double> sfps;
    bool each = true;
    for (const Thing* t : whole)
      if (const auto v = after(t->text, "比消費電力"); v && *v > 0 && *v <= 5) sfps.insert(*v);
      else each = false;
    if (each && sfps.size() == 1) take("vent.sfp", number(*sfps.begin()), sources(whole) + "の性能値");
    else
      open("vent.sfp", each ? std::string("比消費電力の違う機器が複数ある。消費電力の合計 ÷ 設計風量の合計を入れる（入力の手引き）")
                            : std::string("比消費電力（W/(m³/h)）＝ 全般換気の消費電力 ÷ 設計風量。空のままなら決まった値で計算される"),
           sources(whole));
    // 換気回数
    std::set<std::string> times;
    for (const Thing* t : whole)
      for (const auto& [mark, code] : {std::pair<std::string, std::string>{"0.5回", "HalfPerHour"}, {"0.7回", "ZeroPointSavenPerHour"}})
        if (has(t->text, mark)) times.insert(code);
    if (times.size() == 1) take("vent.frequency", *times.begin(), sources(whole));
    else open("vent.frequency", "換気回数。0.7 回/h 以上の居室が無い住宅は 0.5 回/h（令第20条の7。入力の手引き）。機器表に「0.5 回/h」と書くと候補になる", sources(whole));
    // 熱交換型
    bool exchanger = false, said = false, firstKind = false;
    for (const Thing* t : whole) {
      const bool words = any(t->text, {"熱交換", "全熱", "顕熱"});
      const bool without = any(t->text, {"熱交換なし", "熱交換無し", "熱交換しない", "熱交換型でない"});
      if (words) said = true;
      if (words && !without) exchanger = true;
      if (any(t->text, {"第1種", "第一種"})) firstKind = true;
    }
    if (exchanger) {
      take("vent.heat_exchanger", "HeatExchanger", sources(whole));
      // Lane codereview16: of several only the same one, as the 比消費電力: the first (90 % before 65 %) is not the house's.
      std::set<double> given;
      bool all = true;
      for (const Thing* t : whole) {
        std::optional<double> own;
        for (const char* word : {"温度交換効率", "顕熱交換効率"})
          if (const auto n = after(t->text, word); n && !own) own = *n <= 1.0 ? *n * 100.0 : *n;
        if (own) given.insert(*own);
        else all = false;
      }
      const std::optional<double> v = all && given.size() == 1 ? std::optional<double>(*given.begin()) : std::nullopt;
      if (given.size() > 1 || (!all && !given.empty()))
        open("vent.hx_efficiency", "24 時間換気の機器が複数あり、温度交換効率が違うか、書いていない機器がある。家として入れる値を決める", sources(whole));
      else if (v && *v >= 1 && *v <= 100) take("vent.hx_efficiency", number(std::floor(*v + 1e-9)), sources(whole) + "の性能値", "小数は切り捨て（欄は整数の %）");
      else open("vent.hx_efficiency", "カタログの温度交換効率（%）。全熱（エンタルピー）交換効率とは別の値", sources(whole));
    } else if (said || !firstKind) {
      take("vent.heat_exchanger", "None", sources(whole), said ? "" : "給気と排気の片方だけを機械でする方式なので、熱交換型ではない");
    } else {
      open("vent.heat_exchanger", "熱交換型かどうか（機器表に「熱交換型」か「熱交換なし」）", sources(whole));
    }
    if (firstKind) {
      std::set<double> given;
      bool all = true;
      for (const Thing* t : whole)
        if (const auto v = after(t->text, "有効換気量率"); v && *v > 0) given.insert(*v > 1.5 ? *v / 100.0 : *v);
        else all = false;
      if (all && given.size() == 1) take("vent.efficiency", number(*given.begin()), sources(whole) + "の性能値");
      else if (!given.empty()) open("vent.efficiency", "24 時間換気の機器が複数あり、有効換気量率が違うか、書いていない機器がある。家として入れる値を決める（空なら入力しない）", sources(whole));
    }
  }

  // ---- 給湯
  static std::string waterHeater(const std::string& s, std::string* lacking) {
    const bool gas = any(s, {"ガス", "LPG", "プロパン", "エコジョーズ"}), oil = any(s, {"石油", "灯油", "エコフィール"});
    const bool heats = any(s, {"温水暖房", "給湯暖房", "暖房給湯", "一体型"});
    if (any(s, {"コージェネ", "コジェネ", "エネファーム", "燃料電池"})) return "Cogeneration";
    if (any(s, {"ハイブリッド", "併用型"})) {
      if (any(s, {"給湯専用", "給湯のみ"})) return "Hybrid";
      *lacking = "ハイブリッド（ヒートポンプ・ガス併用）が給湯専用か温水暖房と一体か。一体なら、暖房と給湯のそれぞれを何で沸かすか（カタログの区分）";
      return {};
    }
    if (any(s, {"エコキュート", "ヒートポンプ"})) return "ElectricHeatPump";
    if (any(s, {"電気温水器", "電気ヒーター"})) return "ElectricHeater";
    const bool latent = any(s, {"潜熱回収", "エコジョーズ", "エコフィール"}), classic = has(s, "従来型");
    if (gas == oil) {
      *lacking = latent ? "燃料（ガスか石油か）。機器表の名前か性能値に書く" : "熱源（ガス・石油・電気ヒートポンプなど）";
      return {};
    }
    if (latent == classic) {
      *lacking = "潜熱回収型（エコジョーズなど）か従来型か";
      return {};
    }
    if (heats) return gas ? (latent ? "IntegratedGasLatentHeatRecovery" : "IntegratedGasClassic") : (latent ? "IntegratedOilLatentHeatRecovery" : "IntegratedOil");
    return std::string(gas ? "Gas" : "Oil") + (latent ? "LatentHeatRecovery" : "Classic");
  }
  static int waterHeaterRank(const std::string& type) {  // 給湯機の評価の順位
    // cogeneration first, then what heats the rooms too (its own table), then the water heaters
    static const std::vector<std::string> order = {"Cogeneration", "IntegratedOil", "IntegratedGasClassic", "IntegratedOilLatentHeatRecovery",
                                                   "IntegratedGasLatentHeatRecovery", "ElectricHeater", "GasClassic", "OilClassic", "GasLatentHeatRecovery", "OilLatentHeatRecovery", "ElectricHeatPump"};
    return static_cast<int>(std::find(order.begin(), order.end(), type) - order.begin());
  }

  void hotWater() {
    std::vector<Thing> rows;
    for (const Thing& t : things)
      if (t.kind == "hot_water" && !any(t.text, {"床暖房専用", "温水暖房専用"})) rows.push_back(t);
    if (rows.empty())
      for (const Modeler::DeviceInfo& d : Modeler::devicesIn(document))
        if (d.kind == "water_heater" && !d.note.empty()) {
          Thing t;
          t.kind = "hot_water";
          t.name = "給湯器";
          t.text = plain(d.note);
          t.from = "平面図の給湯器「" + d.note + "」";
          rows.push_back(std::move(t));
        }
    std::string type;
    const Thing* heater = nullptr;
    bool several = false;
    for (const Thing& t : rows) {
      std::string lacking;
      const std::string own = waterHeater(t.text, &lacking);
      if (own.empty()) {
        open("hw.type", lacking, t.from);
        type.clear();
        heater = nullptr;
        break;
      }
      if (heater && own != type) several = true;
      if (!heater || waterHeaterRank(own) < waterHeaterRank(type)) type = own, heater = &t;
    }
    if (heater) {
      take("hw.type", type, heater->from, several ? "違う給湯機が複数ある時は、評価の順位が先の機器を選ぶ（入力の手引き）" : "");
      const bool one = type.rfind("Integrated", 0) == 0;
      const bool radiators = [&] {
        for (const char* key : {"heating.ldk.kind", "heating.other.kind"}) {
          const HouseCandidate* c = out.of(key);
          const auto it = spec.find(key);
          const std::string v = it != spec.end() ? it->second : c ? c->value : std::string();
          if (v == "panel" || v == "hotwater_floor" || v == "fan_convector") return true;
        }
        return false;
      }();
      if (one && radiators) {
        take("heating.source.type", "Integrated", heater->from, "給湯と温水暖房が 1 台の熱源機");
        out.open.erase(std::remove_if(out.open.begin(), out.open.end(), [](const HouseOpenPoint& o) { return o.field == "heating.source.type"; }), out.open.end());
      }
      if (one) open("hw.heating_efficiency", "カタログの暖房部の熱効率（%）", heater->from);
      if (type == "Cogeneration") {
        take("cg.use", "yes", heater->from);
        if (any(heater->text, {"PEFC", "固体高分子"})) take("cg.unit", "PEFC", heater->from);
        else if (any(heater->text, {"SOFC", "固体酸化物"})) take("cg.unit", "SOFC", heater->from);
        else open("cg.unit", "燃料電池の種類（PEFC か SOFC）。カタログで確かめる", heater->from);
      }
      if (one || type.rfind("Gas", 0) == 0 || type.rfind("Oil", 0) == 0) {
        bool percent = false;
        std::optional<double> v = after(heater->text, "モード熱効率", &percent);
        std::string how = v ? "Mode" : "";
        if (!v)
          for (const char* word : {"エネルギー消費効率", "JIS効率", "熱効率"})
            if (!v && (v = after(heater->text, word, &percent))) how = "Other";
        const bool ratio = v && !percent && *v <= 1.5;  // 「0.92」: written as a ratio
        if (ratio) v = *v * 100.0;
        if (v && *v >= 30 && *v <= 200) {
          take("hw.efficiency_type", how, heater->from + "の性能値");
          take("hw.jis_efficiency", number(*v), heater->from + "の性能値", ratio ? "割合で書かれた値を % に直した" : "");
        } else {
          open("hw.efficiency_type", "カタログの効率がどれか（モード熱効率・熱効率・エネルギー消費効率）。機器表の性能値に「モード熱効率 92.5%」のように書くと候補になる", heater->from);
          open("hw.jis_efficiency", "カタログの給湯の効率（%）", heater->from);
        }
      } else if (type == "ElectricHeatPump") {
        // the plain value, not 寒冷地's nor the one with ふろ熱回収 (the guide)
        std::string s = heater->text;
        for (const char* skip : {"寒冷地年間給湯保温効率", "寒冷地年間給湯効率", "風呂熱回収あり", "ふろ熱回収あり"})
          for (std::size_t at = s.find(skip); at != std::string::npos; at = s.find(skip)) {
            std::size_t end = at + std::string(skip).size();
            while (end < s.size() && !(s[end] >= '0' && s[end] <= '9')) ++end;
            while (end < s.size() && ((s[end] >= '0' && s[end] <= '9') || s[end] == '.')) ++end;
            s.erase(at, end - at);
          }
        std::optional<double> v;
        for (const char* word : {"風呂熱回収なし", "ふろ熱回収なし", "年間給湯保温効率", "年間給湯効率", "JIS効率"})
          if (!v) v = after(s, word);
        if (v && *v >= 1 && *v <= 10) take("hw.jis_efficiency", number(*v), heater->from + "の性能値", "JIS C 9220 の年間給湯保温効率（年間給湯効率）");
        else open("hw.jis_efficiency", "カタログの年間給湯保温効率（JIS C 9220。寒冷地の値とふろ熱回収ありの値は使わない）", heater->from);
        open("hw.daytime_heating", "昼間沸上げ形（JRA 4085 に該当する機種）として評価するか。違えば「評価しない」", heater->from);
      }
      const std::string& s = heater->text;
      if (any(s, {"追い焚きなし", "追焚なし", "追焚きなし", "追いだきなし"})) take("hw.bath_function", "BathNoReheating", heater->from);
      else if (any(s, {"追い焚き", "追焚", "追いだき", "追だき"})) take("hw.bath_function", "BathReheating", heater->from);
      else if (any(s, {"給湯単機能", "給湯専用"})) take("hw.bath_function", "SingleFunction", heater->from);
      else open("hw.bath_function", "ふろ機能（給湯単機能・追い焚きなし・追い焚きあり）。機器表の性能値に「追い焚きあり」のように書くと候補になる", heater->from);
    }
    // 浴室等: a bath on the plan
    const std::vector<FixtureInfo> fixtures = fixturesIn(document);
    const auto bath = std::find_if(fixtures.begin(), fixtures.end(), [](const FixtureInfo& f) { return f.kind == "unit_bath"; });
    const auto bathRoom = std::find_if(in.floors.rooms.begin(), in.floors.rooms.end(),
                                       [](const FloorAreaRoom& r) { return r.kind == "bath" || has(r.name, "浴室"); });
    if (bath != fixtures.end()) take("hw.install", "TapAndBath", "平面図のユニットバス");
    else if (bathRoom != in.floors.rooms.end()) take("hw.install", "TapAndBath", "室「" + bathRoom->name + "」");
    else if (heater) open("hw.install", "浴室があるか（室かユニットバスを平面図に置くと候補になる）");
    // 高断熱浴槽: said in the list
    for (const Thing& t : things)
      if (has(t.text, "高断熱浴槽")) take("hw.bath_insulation", "HighInsulation", t.from);
    if (heater && bath != fixtures.end())
      open("hw.bath_insulation", "浴槽が JIS A 5532 の「高断熱浴槽」か（カタログ）。機器表の節湯器具に「高断熱浴槽」と書くと候補になる", "平面図のユニットバス");
    pipes(heater != nullptr);
    taps(fixtures, heater != nullptr);
  }

  void pipes(bool heater) {
    std::vector<std::pair<std::string, std::string>> rows;  // plain words, from
    std::vector<std::pair<std::string, std::string>> sizes;
    int row = 0;
    for (const PipeMaterial& m : plumbingOf(document).materials) {
      ++row;
      if (m.system != "hot_water") continue;
      const std::string from = "配管の使用材料表 " + std::to_string(row) + " 行目（給湯管 " + m.material + "）";
      rows.push_back({plain(m.place + "／" + m.material + "／" + m.measure + "／" + m.source), from});
      sizes.push_back({plain(m.diameter), from});
    }
    for (const Thing& t : things)
      if ((t.kind == "hot_water" || t.kind == "water_saving") && any(t.text, {"ヘッダー", "先分岐"})) rows.push_back({t.text, t.from});
    std::string header, branch;
    for (const auto& [s, from] : rows) {
      if (has(s, "ヘッダー") && header.empty()) header = from;
      if (has(s, "先分岐") && branch.empty()) branch = from;
    }
    if (!header.empty() && branch.empty()) {
      // the sizes past the header: a row that says it runs up to the header is not one
      double largest = 0;
      std::string largestFrom;
      bool known = !sizes.empty();
      for (std::size_t i = 0; i < sizes.size(); ++i) {
        if (any(rows[i].first, {"ヘッダーまで", "主管"})) continue;
        const std::string& d = sizes[i].first;
        bool found = false;
        for (std::size_t at = 0; at < d.size();) {
          if (!(d[at] >= '0' && d[at] <= '9')) {
            ++at;
            continue;
          }
          char* end = nullptr;
          const double v = std::strtod(d.c_str() + at, &end);
          at = static_cast<std::size_t>(end - d.c_str());
          if (at < d.size() && d[at] == 'A') {  // 呼び径 only: 「φ」 is the outside
            found = true;
            if (v > largest) largest = v, largestFrom = sizes[i].second;
          }
        }
        if (!found) known = false;
      }
      if (largest > 13.0) {
        take("hw.pipe", "Branch", largestFrom, "ヘッダー方式でも、分岐後に 13A より大きい管があれば「先分岐方式」を選ぶ（入力の手引き）");
      } else {
        take("hw.pipe", "Header", header);
        if (known && largest > 0) take("hw.pipe_saving", "Saving", largestFrom, "分岐後の管がすべて 13A 以下");
        else open("hw.pipe_saving", "ヘッダーから先の管の呼び径（使用材料表の径に「10A・13A」のように書くと候補になる）", header);
      }
    } else if (!branch.empty() && header.empty()) {
      take("hw.pipe", "Branch", branch);
    } else if (heater) {
      open("hw.pipe", header.empty() ? "給湯の配管がヘッダー方式か先分岐方式か（使用材料表の場所か材料に「さや管ヘッダー」のように書くと候補になる）"
                                     : "ヘッダー方式と先分岐方式の両方の言葉がある。どちらか");
    }
  }

  void taps(const std::vector<FixtureInfo>& fixtures, bool heater) {
    struct Use {
      const char *field, *fixture;
      Words places, codes;
    };
    static const std::vector<Use> uses = {{"hw.tap.bath_shower", "unit_bath", {"浴室", "シャワー", "ユニットバス"}, {"SavingA", "SavingB"}},
                                          {"hw.tap.kitchen", "kitchen", {"台所", "キッチン"}, {"SavingA", "SavingC"}},
                                          {"hw.tap.wash_bowl", "washbasin", {"洗面"}, {"SavingC"}}};
    static const std::map<std::string, Words> words = {{"SavingA", {"手元止水", "節湯A1"}}, {"SavingB", {"小流量吐水", "節湯B1"}}, {"SavingC", {"水優先吐水", "節湯C1"}}};
    for (const Use& use : uses) {
      std::vector<std::set<std::string>> has1;
      std::vector<const Thing*> of;
      bool twoValve = false;
      std::vector<Thing> own;
      own.reserve(fixtures.size());
      const auto look = [&](const Thing& t) {
        std::set<std::string> found;
        for (const std::string& code : use.codes)
          if (any(t.text, words.at(code))) found.insert(code);
        const bool two = any(t.text, {"2バルブ", "二バルブ", "ツーバルブ", "2ハンドル"});
        if (found.empty() && !two) return;
        twoValve = twoValve || two;
        has1.push_back(found);
        of.push_back(&t);
      };
      for (const Thing& t : things)
        if (t.kind == "water_saving" && any(t.text, use.places)) look(t);
      if (of.empty())
        for (const FixtureInfo& f : fixtures) {
          if (f.kind != use.fixture) continue;
          const FixtureDetails d = fixtureDetails(document, f);
          Thing t;
          t.text = plain(d.accessories);
          t.from = "平面図の" + fixtureKindLabel(f.kind) + "の付属品「" + d.accessories + "」";
          own.push_back(std::move(t));
          look(own.back());
        }
      if (of.empty()) {
        if (heater) open(use.field, "水栓の節湯の機能（手元止水・小流量吐水・水優先吐水）。どれも無ければ「2 バルブ水栓・節湯の機能なし」（同じ評価。入力の手引き）。機器表の節湯器具に書くと候補になる");
        continue;
      }
      if (twoValve) {
        take(use.field, "TwoValve", sources(of), "1 か所でも 2 バルブ水栓があればこれを選ぶ（入力の手引き）");
        continue;
      }
      std::set<std::string> every = has1.front();
      for (const auto& s : has1) {
        std::set<std::string> both;
        std::set_intersection(every.begin(), every.end(), s.begin(), s.end(), std::inserter(both, both.begin()));
        every = both;
      }
      if (every.empty()) {
        open(use.field, "同じ用途の水栓で機能が違う。すべての水栓が持つ機能だけを選ぶ（入力の手引き）", sources(of));
        continue;
      }
      Words codes(every.begin(), every.end());
      take(use.field, joined(codes, ","), sources(of), has1.size() > 1 ? "すべての水栓が持つ機能だけ（入力の手引き）" : "");
    }
  }

  // ---- 照明
  void lighting() {
    const LightModel model = lightModel(document);
    std::map<ObjectId, const FloorAreaRoom*> rooms;
    for (const FloorAreaRoom& r : in.floors.rooms) rooms[r.id] = &r;
    struct Zone {
      const char *name, *group;
    };
    std::vector<const Thing*> rows;
    for (const Thing& t : things)
      if (t.kind == "lighting") rows.push_back(&t);
    std::map<std::string, std::vector<std::pair<const FloorAreaRoom*, LightDevice>>> lights, motions, dimmers;
    for (const LightDevice& d : lightDevicesIn(document)) {
      if (d.proposed) continue;
      const LightDeviceKind* kind = lightDeviceKind(d.kind);
      const LightRoom* room = model.roomOf(d);
      const auto at = room ? rooms.find(room->id) : rooms.end();
      if (!kind || at == rooms.end() || at->second->group.empty()) continue;
      if (kind->group == "light") lights[at->second->group].push_back({at->second, d});
      if (d.kind == "switch_motion") motions[at->second->group].push_back({at->second, d});
      if (d.kind == "switch_dimmer") dimmers[at->second->group].push_back({at->second, d});
    }
    for (const Zone& z : {Zone{"main", "main"}, Zone{"other", "other"}, Zone{"non", "non"}}) {
      const std::string p = std::string("light.") + z.name + ".";
      // the list: 「全室 LED」「非居室すべて LED」, or a row with its place that says すべて
      const Thing* led = nullptr;
      const Thing* some = nullptr;
      bool lamp = false;
      for (const Thing* t : rows) {
        const std::string& s = t->text;
        const bool every = any(s, {"全てLED", "すべてLED", "全室LED", "全室すべてLED", "全館LED", "全灯LED", "住宅全体LED", "全LED"});
        const bool nonOnly = any(s, {"非居室すべてLED", "非居室全てLED", "非居室LED"});
        const bool roomsOnly = !nonOnly && any(s, {"居室すべてLED", "居室全てLED"});
        std::set<std::string> covers;
        if (nonOnly) covers = {"non"};
        else if (roomsOnly) covers = {"main", "other"};
        else if (every) covers = t->groups.empty() || any(s, {"全室", "全館", "住宅全体"}) ? std::set<std::string>{"main", "other", "non"} : t->groups;
        if (covers.count(z.group)) led = t;
        else if (has(s, "LED") && (t->groups.empty() || t->groups.count(z.group))) some = t;
        if ((t->groups.empty() || t->groups.count(z.group)) && any(s, {"白熱灯あり", "白熱電球", "ハロゲン"})) lamp = true, some = t;
      }
      std::vector<std::string> notLed;
      const auto placed = lights.find(z.group);
      const bool fromPlan = placed != lights.end() && !placed->second.empty();
      if (fromPlan)
        for (const auto& [room, d] : placed->second)
          if (!has(plain(d.product + "／" + d.note), "LED")) notLed.push_back(room->name);
      if (lamp) take(p + "kind", "LowEfficiency", some->from);
      else if (led) take(p + "kind", "LED", led->from);
      else if (fromPlan && notLed.empty())
        take(p + "kind", "LED", "平面図の照明 " + std::to_string(placed->second.size()) + " 個（製品名がすべて LED）");
      else if (some || !rows.empty() || fromPlan)
        open(p + "kind", "ここの照明が「すべて」LED か。機器表の性能値に「全室すべて LED」のように書くと候補になる", some ? some->from : std::string());
      const bool known = out.of(p + "kind") != nullptr || spec.count(p + "kind");
      // 調光・人感センサー: いずれかが持てば採用する (the guide)
      if (std::string(z.name) != "non") {
        std::string from;
        for (const Thing* t : rows)
          if (from.empty() && has(t->text, "調光") && !any(t->text, {"調光なし", "調光しない"}) && t->groups.count(z.group)) from = t->from;
        if (const auto it = dimmers.find(z.group); from.empty() && it != dimmers.end())
          from = "平面図の「" + it->second.front().first->name + "」の調光スイッチ";
        if (!from.empty()) take(p + "dimming", "Dimming", from, "いずれかの照明が調光できれば「採用する」（入力の手引き）");
        else if (known) open(p + "dimming", "調光できる照明があるか（機器表の制御方法に「LDK 調光」、または平面図に調光スイッチ）。無ければ「採用しない」");
      } else {
        std::string from;
        for (const Thing* t : rows)
          if (from.empty() && has(t->text, "人感") && !any(t->text, {"人感センサーなし", "人感なし"})) {
            const auto where = groupsOf(t->control);
            if (where.count("non") || (where.empty() && t->groups == std::set<std::string>{"non"})) from = t->from + "の制御方法";
          }
        if (const auto it = motions.find("non"); from.empty() && it != motions.end())
          from = "平面図の「" + it->second.front().first->name + "」の人感スイッチ";
        if (!from.empty()) take(p + "sensor", "Sensor", from, "いずれかの照明に人感センサーがあれば「採用する」（入力の手引き）");
        else if (known) open(p + "sensor", "非居室に人感センサーの照明があるか（機器表の制御方法に「トイレは人感センサー」のように）。無ければ「採用しない」");
      }
      if (std::string(z.name) == "main" && known)
        open(p + "multi", "照明の消費電力の合計が、決まった値を超えない事を確かめたか（入力の手引き・第六章）。確かめていなければ「採用しない」");
    }
  }

  // ---- 太陽熱（液体集熱の給湯・空気集熱）
  void solarHeat() {
    for (const Thing& t : things) {
      if (has(t.text, "空気集熱")) {
        take("air.use", "yes", t.from);
        continue;
      }
      if (t.kind != "solar_hot_water") continue;
      take("shw.use", "yes", t.from);
      if (any(t.text, {"ソーラーシステム", "強制循環"})) take("shw.type", "SolarSystem", t.from);
      else if (any(t.text, {"密閉形", "密閉型", "直圧式"})) take("shw.type", "EnclosedSolarWaterHeater", t.from);
      else if (any(t.text, {"開放形", "開放型", "落とし込み"})) take("shw.type", "OpenSolarWaterHeater", t.from);
      else open("shw.type", "太陽熱温水器の種類（開放形・密閉形（直圧式）・ソーラーシステム）", t.from);
      std::optional<double> area = before(t.text, "M2");
      if (!area) area = before(t.text, "㎡");
      if (!area) area = before(t.text, "M²");
      if (area && *area > 0) take("shw.area", number(*area), t.from + "の性能値");
      else open("shw.area", "集熱面積（m²）", t.from);
      if (const auto litres = before(t.text, "L"); litres && *litres >= 1 && *litres <= 1000) take("shw.tank", number(std::round(*litres)), t.from + "の性能値");
      else open("shw.tank", "貯湯タンクの容量（L）", t.from);
      open("shw.direction", "集熱器の向き（屋根の流れの方位）。機器表の文字からは決めない", t.from);
      open("shw.angle", "集熱器の傾き。機器表の文字からは決めない", t.from);
      open("pv.solar_level", "年間の日射地域区分（A1〜A5。市町村ごとの表）", t.from);
    }
  }

  // ---- 太陽光
  void photovoltaic() {
    std::vector<const Thing*> rows;
    for (const Thing& t : things)
      if (t.kind == "solar" && !any(t.text, {"太陽熱"})) rows.push_back(&t);
    if (rows.empty()) return;
    take("pv.use", "yes", sources(rows));
    if (rows.size() > 1) {
      open("pv.1.capacity", "太陽光の行が複数ある。向きと傾きごとにパネル 1〜4 へ入れる", sources(rows));
      return;
    }
    const Thing& t = *rows.front();
    std::optional<double> kw = after(t.text, "容量");
    if (!kw || *kw <= 0) kw = before(t.text, "KW");
    if (kw && *kw > 0 && *kw <= 1000) take("pv.1.capacity", number(*kw), t.from + "の性能値");
    else open("pv.1.capacity", "太陽電池のシステム容量（kW）", t.from);
    if (any(t.text, {"結晶系以外", "薄膜", "CIS", "アモルファス"})) take("pv.1.cell", "Other", t.from);
    else if (any(t.text, {"単結晶", "多結晶", "結晶系", "結晶シリコン"})) take("pv.1.cell", "Silicon", t.from);
    else open("pv.1.cell", "太陽電池の種類（結晶系かそれ以外か）", t.from);
    if (any(t.text, {"屋根置き"})) take("pv.1.setup", "RoofMount", t.from);
    else if (any(t.text, {"架台"})) take("pv.1.setup", "Frame", t.from);
    else open("pv.1.setup", "設置方式（架台設置形・屋根置き形・その他）", t.from);
    for (const char* word : {"パワーコンディショナ", "パワコン", "変換効率"})
      if (const auto v = after(t.text, word, nullptr, 60); v && *v >= 80 && *v <= 100) take("pv.pcs_efficiency", number(*v), t.from + "の性能値");
    open("pv.1.direction", "パネルの向き（屋根の流れの方位）。機器表の文字からは決めない", t.from);
    open("pv.1.angle", "パネルの傾き（屋根の勾配。4 寸なら約 22 度→ 20 度）。機器表の文字からは決めない", t.from);
    open("pv.solar_level", "年間の日射地域区分（A1〜A5。市町村ごとの表）", t.from);
  }

  // ---- 逆向き: what the fields say and the equipment list does not
  void listLacks() {
    const auto value = [&](const std::string& key) {
      const auto it = spec.find(key);
      return it == spec.end() ? std::string() : it->second;
    };
    const auto rowsOf = [&](const std::string& kind) {
      std::vector<const Thing*> of;
      for (const Thing& t : things)
        if (t.kind == kind) of.push_back(&t);
      return of;
    };
    const auto lack = [&](const std::string& kind, const std::string& words) { out.lacks.push_back({kind, words}); };
    const auto hc = rowsOf("heating_cooling");
    for (const auto& [zone, group, words] : {std::tuple<std::string, std::string, std::string>{"ldk", "main", "主たる居室"}, {"other", "other", "その他の居室"}}) {
      std::string device;
      for (const char* use : {"heating.", "cooling."})
        if (const std::string v = value(use + zone + ".kind"); device.empty() && !v.empty() && v != "none") device = houseValueText(*houseField(use + zone + ".kind"), v);
      if (device.empty()) continue;
      const bool found = std::any_of(hc.begin(), hc.end(), [&, g = group](const Thing* t) { return t->groups.count(g) || t->groups.empty(); });
      if (!found) lack("heating_cooling", words + "の「" + device + "」の行が無い");
      for (const char* use : {"heating.", "cooling."})
        if (found && !value(use + zone + ".rac_efficiency").empty() &&
            std::none_of(hc.begin(), hc.end(), [](const Thing* t) { return has(t->text, "区分"); })) {
          lack("heating_cooling", "エアコンの行の性能値に、エネルギー消費効率の区分が無い（一次エネの欄には入っている）");
          break;
        }
    }
    if (!value("vent.type").empty()) {
      const auto rows = rowsOf("ventilation");
      if (rows.empty()) lack("ventilation", "24 時間換気「" + houseValueText(*houseField("vent.type"), value("vent.type")) + "」の行が無い");
      else if (!value("vent.sfp").empty() && std::none_of(rows.begin(), rows.end(), [](const Thing* t) { return has(t->text, "比消費電力"); }))
        lack("ventilation", "換気の行の性能値に、比消費電力が無い（一次エネの欄には " + value("vent.sfp") + "）");
    }
    if (const std::string v = value("hw.type"); !v.empty() && v != "none") {
      const auto rows = rowsOf("hot_water");
      if (rows.empty()) lack("hot_water", "給湯熱源機「" + houseValueText(*houseField("hw.type"), v) + "」の行が無い");
      else if (!value("hw.jis_efficiency").empty() && std::none_of(rows.begin(), rows.end(), [](const Thing* t) { return has(t->text, "効率"); }))
        lack("hot_water", "給湯の行の性能値に、効率が無い（一次エネの欄には " + value("hw.jis_efficiency") + "）");
      const auto savers = rowsOf("water_saving");
      Words taps;
      for (const char* key : {"hw.tap.bath_shower", "hw.tap.kitchen", "hw.tap.wash_bowl"})
        if (has(value(key), "Saving")) taps.push_back(houseField(key)->label);
      if (!taps.empty() && savers.empty()) lack("water_saving", "節湯器具の行が無い（一次エネの欄では " + joined(taps, "・") + "に節湯の機能がある）");
    }
    Words lit;
    for (const char* key : {"light.main.kind", "light.other.kind", "light.non.kind"})
      if (const std::string v = value(key); !v.empty() && v != "none") lit.push_back(key);
    if (const auto rows = rowsOf("lighting"); !lit.empty()) {
      if (rows.empty()) lack("lighting", "照明の行が無い");
      else {
        if (value("light.non.sensor") == "Sensor" && std::none_of(rows.begin(), rows.end(), [](const Thing* t) { return has(t->text, "人感"); }))
          lack("lighting", "照明の行の制御方法に、人感センサーが無い（一次エネの欄では「採用する」）");
        if ((value("light.main.dimming") == "Dimming" || value("light.other.dimming") == "Dimming") &&
            std::none_of(rows.begin(), rows.end(), [](const Thing* t) { return has(t->text, "調光"); }))
          lack("lighting", "照明の行の制御方法に、調光が無い（一次エネの欄では「採用する」）");
      }
    }
    if (value("shw.use") == "yes" && rowsOf("solar_hot_water").empty()) lack("solar_hot_water", "太陽熱給湯の行が無い");
    for (const auto& [key, word] : {std::pair<std::string, std::string>{"cg.use", "コージェネレーション"}, {"air.use", "空気集熱"}})
      if (value(key) == "yes" &&
          std::none_of(things.begin(), things.end(), [&, w = word](const Thing& t) { return has(t.text, w) || (w != "空気集熱" && any(t.text, {"エネファーム", "燃料電池", "コジェネ"})); }))
        lack("other", word + "の行が無い");
    for (const char* use : {"heating", "cooling"})
      if (value(std::string(use) + ".method") == "Central" &&
          std::none_of(hc.begin(), hc.end(), [](const Thing* t) { return any(t->text, {"全館", "セントラル"}); })) {
        lack("heating_cooling", "ダクト式セントラル空調機の行が無い");
        break;
      }
    if (value("pv.use") == "yes" && rowsOf("solar").empty()) lack("solar", "太陽光発電の行が無い");
  }

  HouseCandidates run() {
    read();
    heatingCooling();
    ventilation();
    hotWater();
    lighting();
    solarHeat();
    photovoltaic();
    listLacks();
    std::map<std::string, std::size_t> order;
    for (const HouseField& f : houseFields()) order.emplace(f.key, order.size());
    std::stable_sort(out.candidates.begin(), out.candidates.end(),
                     [&](const HouseCandidate& a, const HouseCandidate& b) { return order.at(a.field) < order.at(b.field); });
    std::stable_sort(out.open.begin(), out.open.end(),
                     [&](const HouseOpenPoint& a, const HouseOpenPoint& b) { return order.at(a.field) < order.at(b.field); });
    return std::move(out);
  }
};

}  // namespace

const HouseCandidate* HouseCandidates::of(const std::string& field) const {
  for (const HouseCandidate& c : candidates)
    if (c.field == field) return &c;
  return nullptr;
}

int HouseCandidates::differing() const {
  return static_cast<int>(std::count_if(candidates.begin(), candidates.end(), [](const HouseCandidate& c) { return c.differs(); }));
}

int HouseCandidates::fresh() const {
  return static_cast<int>(std::count_if(candidates.begin(), candidates.end(), [](const HouseCandidate& c) { return c.isNew(); }));
}

HouseCandidates houseCandidates(const Document& document) { return Reader(document).run(); }

Status takeHouseCandidates(Modeler& modeler, const std::vector<std::string>& fields, std::vector<std::string>* taken) {
  const HouseCandidates all = houseCandidates(modeler.document());
  std::map<std::string, std::string> items;
  if (fields.empty()) {
    for (const HouseCandidate& c : all.candidates)
      if (c.isNew()) items[c.field] = c.value;
    if (items.empty())
      return Status::failure(all.candidates.empty() ? "機器表から決まる候補がありません（何が分かれば決まるかは「決め切れない物」に出ます）"
                                                    : "空いている欄に入る候補はありません（今の値と違う候補は、欄を選んで入れます）");
  } else {
    for (const std::string& field : fields) {
      const HouseCandidate* c = all.of(field);
      if (!c) return Status::failure("欄 " + field + " の候補はありません");
      if (c->now != c->value) items[field] = c->value;
    }
    if (items.empty()) return Status::failure("選んだ欄は、もう候補と同じ値です");
  }
  if (const Status s = setEnergyHouseSpec(modeler, items); !s) return s;
  if (taken) {
    taken->clear();
    for (const auto& [key, value] : items) taken->push_back(key);
  }
  return Status::success();
}

std::string houseCandidatesJson(const Document& document) {
  const HouseCandidates all = houseCandidates(document);
  json candidates = json::array(), open = json::array(), lacks = json::array();
  for (const HouseCandidate& c : all.candidates) {
    json j = {{"field", c.field}, {"label", c.label}, {"value", c.value}, {"text", c.text}, {"source", c.source},
              {"state", c.isNew() ? "new" : c.differs() ? "differs" : "same"}};
    if (!c.why.empty()) j["why"] = c.why;
    if (!c.now.empty()) j["now"] = c.now;
    candidates.push_back(std::move(j));
  }
  for (const HouseOpenPoint& o : all.open) {
    json j = {{"field", o.field}, {"label", o.label}, {"needs", o.words}};
    if (!o.source.empty()) j["source"] = o.source;
    open.push_back(std::move(j));
  }
  for (const HouseListLack& l : all.lacks) lacks.push_back({{"equipment_kind", l.kind}, {"words", l.words}});
  return json{{"candidates", candidates},
              {"new", all.fresh()},
              {"differs", all.differing()},
              {"undecided", open},
              {"equipment_list_lacks", lacks},
              {"how", "Nothing is put in by itself. take_energy_house_candidates: no 'fields' takes every candidate whose field is "
                      "empty (state new), 'fields' the ones named (also over another value, state differs). Undecided ones: "
                      "set_energy_house after asking the person. The equipment list is never changed from here (set_equipment)."}}
      .dump();
}

}  // namespace sbr::doc
