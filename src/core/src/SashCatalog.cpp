// docs/lanes/sash.md. See SashCatalog.h.
#include "sbr/InputGuard.h"  // lane importfuzz1
#include "sbr/doc/SashCatalog.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <future>
#include <iterator>
#include <limits>
#include <optional>
#include <sstream>
#include <regex>
#include <set>
#include <thread>

#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"
#include "sbr/doc/OpeningSwing.h"  // lane housefix2
#include "sbr/doc/Modeler.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif


namespace sbr::doc {
namespace {

using json = nlohmann::ordered_json;  // keeps the sheets' column order (付属部材無し first)
constexpr const char* kAttribute = "opening_sash";

std::string str(const json& j, const char* key) {
  return j.is_object() && j.contains(key) && j.at(key).is_string() ? j.at(key).get<std::string>() : std::string();
}
double num(const json& j, const char* key, double none = -1) {
  return j.is_object() && j.contains(key) && j.at(key).is_number() ? j.at(key).get<double>() : none;
}
// A part of a record, or an empty one, without a copy of it.
const json& arrayAt(const json& j, const char* key) {
  static const json none = json::array();
  const auto it = j.find(key);
  return it != j.end() && it->is_array() ? *it : none;
}
const json& objectAt(const json& j, const char* key) {
  static const json none = json::object();
  const auto it = j.find(key);
  return it != j.end() && it->is_object() ? *it : none;
}
std::string docAt(const std::vector<std::string>& docs, const json& j, const char* key) {
  if (!j.is_object() || !j.contains(key) || !j.at(key).is_number_integer()) return {};
  const int i = j.at(key).get<int>();
  return i >= 0 && i < static_cast<int>(docs.size()) ? docs[static_cast<std::size_t>(i)] : std::string();
}
// At most `max` bytes, cut at a UTF-8 character's start, with 「…」 when cut.
std::string clip(const std::string& s, std::size_t max) {
  if (s.size() <= max) return s;
  std::size_t at = max - 3;
  while (at > 0 && (static_cast<unsigned char>(s[at]) & 0xC0) == 0x80) --at;
  return s.substr(0, at) + "…";
}

SashFamily parseFamily(const json& j) {
  SashFamily f;
  f.id = str(j, "family");
  f.maker = str(j, "maker");
  f.series = str(j, "series");
  f.kind = str(j, "kind");
  f.construction = str(j, "construction");
  f.mounting = str(j, "mounting");
  const json from = j.value("from", json::object());
  f.library = str(from, "library");
  f.libraryCommit = str(from, "commit");
  f.exportPath = str(from, "export");
  f.catalogPath = str(from, "catalog");
  for (const auto& n : j.value("notes", json::array()))
    if (n.is_string()) f.notes.push_back(n.get<std::string>());
  f.handConfirmed = j.value("hand_confirmed", false);
  const bool interior = j.value("interior", false);
  std::vector<std::string> docs;
  for (const auto& d : j.value("documents", json::array())) docs.push_back(d.is_string() ? d.get<std::string>() : std::string());
  const json& frames = objectAt(j, "frames");
  for (const auto& [frame, rows] : frames.items()) {
    int row = 0;
    for (const auto& o : rows) {
      SashGlass g;
      g.frame = frame;
      g.row = row++;
      g.glass = str(o, "glass");
      g.gas = str(o, "gas");
      g.lowE = str(o, "low_e");
      g.type = str(o, "type");
      g.use = str(o, "use");
      g.spec = str(o, "spec");
      g.u = num(o, "U");
      const json& by = objectAt(o, "U_by_accessory");
      for (const auto& [column, value] : by.items()) {
        if (!value.is_number()) continue;
        // 「ガラス中央部の熱貫流率（以下）」 is the glass's centre U, not a condition of the window: not the opening's U.
        if (column.find("ガラス中央部") != std::string::npos) {
          g.glassCentreU = value.get<double>();
          continue;
        }
        g.uByAccessory.emplace_back(column, value.get<double>());
      }
      g.eta = num(o, "eta");
      g.etaLattice = num(o, "eta_lattice");
      g.etaGlass = num(o, "eta_glass");
      g.document = docAt(docs, o, "doc");
      g.fireGrade = str(o, "fire_grade");
      f.frames[frame].push_back(std::move(g));
    }
  }
  std::vector<SashFireSpec> fireSpecs;
  for (const auto& e : arrayAt(j, "fire_specs")) {
    SashFireSpec s;
    s.spec = str(e, "spec");
    s.certification = str(e, "certification");
    s.source = docAt(docs, e, "source");
    s.name = str(e, "name");
    const json& glass = objectAt(e, "glass");
    for (const auto& [k, v] : glass.items())
      if (v.is_string()) s.glass[k] = v.get<std::string>();
    fireSpecs.push_back(std::move(s));
  }
  for (const auto& p : arrayAt(j, "products")) {
    SashProduct q;
    q.id = str(p, "id");
    q.label = str(p, "label");
    q.product = str(p, "product");
    q.use = str(p, "use");
    q.nominal = str(p, "nominal");
    q.panels = static_cast<int>(num(p, "panels", 0));
    q.W = num(p, "W", 0);
    q.H = num(p, "H", 0);
    q.w = num(p, "w", 0);
    q.h = num(p, "h", 0);
    // Lane frameinputs (例題I 抜-5): the catalog's way of opening ("opening", not a fitting field) as the fitting's kind:
    // 縦・横すべり出し are すべり出し窓 (projected); FIX and 上げ下げ stay windows.
    json fitting = p.value("fitting", json::object());
    if (fitting.is_object() && fitting.contains("opening")) {
      const std::string way = fitting.at("opening").is_string() ? fitting.at("opening").get<std::string>() : std::string();
      q.openingWay = way;  // lane smoke2
      fitting.erase("opening");
      if (way == "縦すべり出し") fitting.update({{"type", "projected"}, {"pivot", "vertical"}});
      if (way == "横すべり出し") fitting.update({{"type", "projected"}, {"pivot", "horizontal"}});
    }
    q.fitting = fitting.dump();
    q.productNo = str(p, "product_no");
    q.scheduleKind = str(p, "schedule_kind");
    q.spec = str(p, "spec");
    q.category = str(p, "category");
    for (const auto& h : p.value("hands", json::array()))
      if (h.is_string()) q.hands.push_back(h.get<std::string>());
    q.handSource = str(p, "hand_source");
    q.effectiveWidth = num(p, "effective_width");
    if (interior) {
      // 室内建具: no glass rows
    } else if (p.contains("frames") && p.at("frames").is_array()) {
      for (const auto& fr : p.at("frames"))
        if (fr.is_string()) q.frames.push_back(fr.get<std::string>());
    } else {
      for (const auto& [frame, rows] : f.frames) q.frames.push_back(frame);
    }
    q.shown = p.value("shown", true);
    q.hiddenReason = str(p, "hidden_reason");
    const json& fire = objectAt(p, "fire");
    for (const auto& [grade, index] : fire.items())
      if (index.is_number_integer() && index.get<int>() >= 0 && index.get<int>() < static_cast<int>(fireSpecs.size())) {
        SashFireSpec s = fireSpecs[static_cast<std::size_t>(index.get<int>())];
        s.grade = grade;
        q.fire.push_back(std::move(s));
      }
    for (const auto& n : p.value("not_certified", json::array()))
      if (n.is_string()) q.notCertified.push_back(n.get<std::string>());
    if (const json v = p.value("ventilation", json()); v.is_object()) {
      q.ventilationM2 = num(v, "m2");
      q.ventilationRatio = num(v, "ratio");
      q.ventilationBasis = str(v, "basis");
      q.ventilationNote = docAt(docs, v, "note");
      q.ventilationSource = docAt(docs, v, "source");
    }
    q.ventilationMissing = str(p, "ventilation_missing");
    f.products.push_back(std::move(q));
  }
  return f;
}

// 'Low-E 3・4・5' → {3, 4, 5} (a "30mil" interlayer is not a pane).
std::set<double> numbers(const std::string& text) {
  std::set<double> out;
  const std::string cleaned = std::regex_replace(text, std::regex(R"(\d+mil)"), "");
  static const std::regex n(R"((\d+(?:\.\d+)?))");
  for (auto it = std::sregex_iterator(cleaned.begin(), cleaned.end(), n); it != std::sregex_iterator(); ++it)
    out.insert(std::stod((*it)[1].str()));
  return out;
}
std::optional<double> pane(const std::string& text) {
  static const std::regex n(R"((\d+(?:\.\d+)?))");
  std::smatch m;
  if (std::regex_search(text, m, n)) return std::stod(m[1].str());
  return std::nullopt;
}
bool has(const std::string& s, const char* w) { return s.find(w) != std::string::npos; }
std::string plain(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%g", v);
  return b;
}

}  // namespace

std::string SashGlass::text() const {
  std::string out = glass;
  if (!lowE.empty()) out += " " + lowE;
  if (!gas.empty()) out += "（" + gas + "）";
  return out;
}

namespace {
namespace fs = std::filesystem;
// docs/lanes/sash.md (owner 2026-12-04: 人に配る時に外せるよう、カタログを実行ファイルと別のデータファイルに): the
// catalog is read from a folder, the first that has *.json of: SBR_SASH_DIR, the program's own folder's sash\ (the
// distribution ZIP), the source tree's assets/sash (a developer build, the tests).
std::vector<fs::path> sashFolders() {
  std::vector<fs::path> out;
  if (const char* env = std::getenv("SBR_SASH_DIR"); env && *env) out.push_back(fs::u8path(env));
#ifdef _WIN32
  std::wstring exe(32768, L'\0');
  const DWORD n = GetModuleFileNameW(nullptr, exe.data(), static_cast<DWORD>(exe.size()));
  if (n > 0 && n < exe.size()) {
    exe.resize(n);
    out.push_back(fs::path(exe).parent_path() / "sash");
  }
#else
  std::error_code ec;
  const fs::path exe = fs::read_symlink("/proc/self/exe", ec);
  if (!ec) out.push_back(exe.parent_path() / "sash");
#endif
#ifdef SBR_SASH_SOURCE_DIR
  out.push_back(fs::u8path(SBR_SASH_SOURCE_DIR));
#endif
  return out;
}
struct Loaded {
  std::vector<SashFamily> families;
  std::vector<std::string> unread;
  std::string folder;
};
const Loaded& loaded() {
  static const Loaded all = [] {
    Loaded out;
    for (const fs::path& folder : sashFolders()) {
      std::error_code ec;
      if (!fs::is_directory(folder, ec)) continue;
      std::vector<fs::path> files;
      for (const auto& e : fs::directory_iterator(folder, ec))
        if (e.is_regular_file() && e.path().extension() == ".json") files.push_back(e.path());
      if (files.empty()) continue;
      std::sort(files.begin(), files.end());
      // Lane sashmodel1: a hundred files, read side by side (0.7 s of opening a house, one after another); kept in the files' order.
      std::vector<std::optional<SashFamily>> read(files.size());
      std::vector<char> broken(files.size(), 0);
      std::atomic<std::size_t> next{0};
      const auto work = [&] {
        for (std::size_t i = next++; i < files.size(); i = next++) {
          // Lane importfuzz1: one that cannot be read is said (sashCatalogUnread), and does not take the others with it.
          try {
            const auto text = wholeJson(files[i].u8string());
            const json j = text ? json::parse(*text, nullptr, false) : json();
            if (!text || j.is_discarded()) broken[i] = 1;
            if (j.is_object() && j.contains("family")) read[i] = parseFamily(j);
          } catch (const std::exception&) {
            broken[i] = 1;
          }
        }
      };
      std::vector<std::future<void>> others;
      const std::size_t hands = std::min<std::size_t>({8, files.size(), std::max(1u, std::thread::hardware_concurrency())});
      for (std::size_t k = 1; k < hands; ++k) others.push_back(std::async(std::launch::async, work));
      work();
      for (auto& o : others) o.get();
      for (auto& f : read)
        if (f) out.families.push_back(std::move(*f));
      for (std::size_t i = 0; i < files.size(); ++i)
        if (broken[i]) out.unread.push_back(files[i].filename().u8string());
      out.folder = folder.u8string();
      break;
    }
    return out;
  }();
  return all;
}
}  // namespace

const std::vector<SashFamily>& sashCatalog() { return loaded().families; }
std::string sashCatalogFolder() { return loaded().folder; }
const std::vector<std::string>& sashCatalogUnread() { return loaded().unread; }

const SashProduct* sashProduct(const std::string& id, const SashFamily** family) {
  for (const SashFamily& f : sashCatalog())
    for (const SashProduct& p : f.products)
      if (p.id == id) {
        if (family) *family = &f;
        return &p;
      }
  return nullptr;
}

std::string sashGlassRefusal(const SashProduct& product, const SashFireSpec& fire, const SashGlass& option) {
  (void)product;
  const std::string& grade = fire.grade;
  // A door's design group goes with its own certificate only (docs/lanes/sash.md (3)).
  if (!option.fireGrade.empty())
    return option.fireGrade == grade ? std::string() : "「" + option.glass + "」は " + option.fireGrade + " の認定";
  const std::string& kind = option.type;
  // The panes of the row: "網6.8+12+3" (outside, gap, inside) or "4+10+耐熱5+10+4" (triple).
  std::vector<std::string> parts;
  for (std::size_t at = 0;;) {
    const auto plus = option.glass.find('+', at);
    parts.push_back(option.glass.substr(at, plus == std::string::npos ? std::string::npos : plus - at));
    if (plus == std::string::npos) break;
    at = plus + 1;
  }
  const std::string outside = parts.empty() ? std::string() : parts.front();
  const std::string inside = parts.size() >= 3 ? parts.back() : std::string();
  if (grade.rfind("シャッター", 0) == 0) return {};  // the shutter is the fire barrier
  if (grade == "網入り" && (!has(kind, "網") || has(kind, "中間膜"))) return kind + " は網入り複層ガラスではない";
  if (grade == "安全合わせ" && !has(kind, "中間膜")) return kind + " は安全合わせではない";
  if (grade == "耐熱強化" && !has(kind, "耐熱") && !has(outside, "耐熱")) return kind + " は耐熱強化ではない";
  if (grade == "トリプル" && !has(option.frame, "トリプル")) return option.frame + " はトリプルガラス仕様ではない";
  if (grade == "複層" && has(option.frame, "トリプル")) return option.frame + " は複層ガラス仕様ではない";
  if (grade == "複層" && !has(kind, "網") && !has(outside, "網")) return kind + " は網入りではない（複層仕様の認定は網入6.8）";
  // The pane thicknesses the certificate lists (a safety glass "Low-E 3・30mil・FL3" is not checked by number).
  const auto in = fire.glass.find("室内");
  if (in != fire.glass.end() && !has(in->second, "30mil")) {
    const std::set<double> allowed = numbers(in->second);
    if (const auto p = pane(inside); !allowed.empty() && p && !allowed.count(*p))
      return "室内側 " + plain(*p) + " mm は認定（" + in->second + "）に無い";
  }
  if (const auto out = fire.glass.find("室外"); out != fire.glass.end() && has(out->second, "耐熱強化")) {
    const std::set<double> want = numbers(out->second);
    if (const auto p = pane(outside); !want.empty() && p && !want.count(*p))
      return "室外側 耐熱強化 " + plain(*p) + " mm は認定（" + out->second + "）に無い";
  }
  return {};
}

bool sashHandConfirmed(const SashFamily& family, const SashProduct& product) {
  return family.handConfirmed || !product.handSource.empty();
}

SashResolved resolveSash(const SashChoice& c) {
  SashResolved r;
  const SashFamily* family = nullptr;
  const SashProduct* p = sashProduct(c.product, &family);
  if (!p) {
    r.refused = "カタログに製品 " + c.product + " がありません";
    return r;
  }
  r.family = family;
  r.product = p;
  // The maker's hand: one the product is sold in; it goes on the opening only where the maker's 左右 is checked.
  if (!c.hand.empty()) {
    if (c.hand != "L" && c.hand != "R") {
      r.refused = "勝手は L（左）か R（右）です";
      return r;
    }
    const bool confirmed = sashHandConfirmed(*family, *p);
    if (p->hands.empty() || !confirmed) {
      r.refused = confirmed
                      ? "この製品には勝手の選びがありません（開き方は開口のまま、開き勝手の道具で）"
                      : "この製品の勝手（左右）がどちらから見た左右かを資料で確かめていないので、勝手は開口のまま（開き勝手の道具で）";
      return r;
    }
  }
  // A door's design group names its certificate (docs/lanes/sash.md (3)): the grade from the glass row.
  std::string grade = c.grade;
  if (grade.empty() && p->fireRated() && c.glass >= 0) {
    const std::string fr = c.frame.empty() && p->frames.size() == 1 ? p->frames.front() : c.frame;
    if (family->frames.count(fr) && c.glass < static_cast<int>(family->frames.at(fr).size()))
      grade = family->frames.at(fr)[static_cast<std::size_t>(c.glass)].fireGrade;
  }
  // The 防火設備's grade: the only one (a manual shutter before the electric ones).
  if (p->fireRated()) {
    std::vector<const SashFireSpec*> grades;
    for (const SashFireSpec& s : p->fire)
      if (grade.empty() ? true : s.grade == grade) grades.push_back(&s);
    if (grade.empty()) {
      std::vector<const SashFireSpec*> manual;
      bool allShutter = true;
      for (const SashFireSpec* s : grades) {
        if (s->grade == "シャッター") manual.push_back(s);
        allShutter = allShutter && s->grade.rfind("シャッター", 0) == 0;
      }
      if (!manual.empty() && allShutter) grades = manual;
    }
    if (grades.size() != 1) {
      std::string names;
      for (const SashFireSpec& s : p->fire) names += (names.empty() ? "" : "・") + s.grade;
      r.refused = grade.empty() ? "防火設備：ガラスの種類（認定）を選びます（" + names + "）"
                                : "防火設備：" + grade + " はこの製品に無い（" + names + "）";
      return r;
    }
    r.fire = grades.front();
    if (r.fire->certification.empty()) {
      r.refused = "防火設備：このサイズ（" + p->nominal + "）は " + r.fire->grade + " の大臣認定がありません";
      return r;
    }
  } else if (!c.grade.empty()) {
    r.refused = "この製品は防火設備ではありません（防火戸の製品を選びます）";
    return r;
  }
  // 室内建具 (docs/lanes/sash.md (3)): the size and the kind only.
  if (p->interior()) {
    if (!c.frame.empty() || c.glass >= 0 || !c.accessory.empty() || c.lattice) {
      r.refused = "室内建具にはガラス・枠・U の列はありません（U・η・防火設備の無い建具）";
      return r;
    }
    r.width = c.size == "outer" ? p->W : p->w;
    r.height = c.size == "outer" ? p->H : p->h;
    if (!(r.width > 0) || !(r.height > 0)) r.refused = "この製品の寸法がカタログにありません";
    return r;
  }
  // The frame and the glass row.
  std::string frame = c.frame;
  if (frame.empty()) {
    if (p->frames.size() != 1) {
      std::string names;
      for (const auto& f : p->frames) names += (names.empty() ? "" : "・") + f;
      r.refused = "枠（性能の区分）を選びます（" + names + "）";
      return r;
    }
    frame = p->frames.front();
  }
  if (std::find(p->frames.begin(), p->frames.end(), frame) == p->frames.end() || !family->frames.count(frame)) {
    r.refused = "枠 " + frame + " はこの製品にありません";
    return r;
  }
  const auto& rows = family->frames.at(frame);
  int row = c.glass;
  if (row < 0) {
    if (rows.size() != 1) {
      r.refused = "ガラスを選びます（" + std::to_string(rows.size()) + " 通り）";
      return r;
    }
    row = 0;
  }
  if (row >= static_cast<int>(rows.size())) {
    r.refused = "ガラスの行 " + std::to_string(row) + " はありません（0〜" + std::to_string(rows.size() - 1) + "）";
    return r;
  }
  r.glass = &rows[static_cast<std::size_t>(row)];
  if (r.fire)
    if (const std::string why = sashGlassRefusal(*p, *r.fire, *r.glass); !why.empty()) {
      r.refused = "防火設備 " + r.fire->grade + "（" + r.fire->certification + "）に合わない：" + why;
      r.glass = nullptr;
      return r;
    }
  // The U column.
  if (r.glass->uByAccessory.empty()) {
    r.accessory = c.accessory;
    r.u = r.glass->u;
  } else {
    const auto col = c.accessory.empty() ? r.glass->uByAccessory.begin()
                                          : std::find_if(r.glass->uByAccessory.begin(), r.glass->uByAccessory.end(),
                                                         [&](const auto& kv) { return kv.first == c.accessory; });
    if (col == r.glass->uByAccessory.end()) {
      std::string names;
      for (const auto& [k, v] : r.glass->uByAccessory) names += (names.empty() ? "" : "・") + k;
      r.refused = "U の列 " + c.accessory + " はありません（" + names + "）";
      r.glass = nullptr;
      return r;
    }
    r.accessory = col->first;
    r.u = col->second;
  }
  if (c.lattice && r.glass->etaLattice < 0) {
    r.refused = "格子入りの η はこの資料にありません";
    r.glass = nullptr;
    return r;
  }
  r.eta = c.lattice ? r.glass->etaLattice : r.glass->eta;
  if (c.size != "inner" && c.size != "outer") {
    r.refused = "大きさは inner（内法基準寸法 w×h）か outer（枠外形 W×H）です";
    r.glass = nullptr;
    return r;
  }
  r.width = c.size == "outer" ? p->W : p->w;
  r.height = c.size == "outer" ? p->H : p->h;
  if (!(r.width > 0) || !(r.height > 0)) {
    r.refused = "この製品の寸法がカタログにありません";
    r.glass = nullptr;
  }
  return r;
}

namespace {
nlohmann::json attributeJson(const Object& host, const char* key) {
  const auto it = host.attributes.find(key);
  if (it == host.attributes.end()) return nlohmann::json::object();
  nlohmann::json j = nlohmann::json::parse(it->second, nullptr, false);
  return j.is_object() ? j : nlohmann::json::object();
}
}  // namespace

std::string sashHandFitting(const std::string& type, const std::string& hand) {
  if (hand != "L" && hand != "R") return {};
  // LIXIL's 左吊元（L）: the hinge on the left seen from the side the door opens to (the catalog's plan: the knuckle on
  // the viewer's side, the elevation showing the hinges), as SketchBRep's "hinge". Its 片引戸 左勝手（L）: the leaf's
  // closing edge on the left, opening by sliding to the right, as SketchBRep's "slide" (the way it opens).
  if (type == "swing_single" || type == "swing_unequal") return hand == "L" ? R"({"hinge":"left"})" : R"({"hinge":"right"})";
  if (type == "sliding_single") return hand == "L" ? R"({"slide":"right"})" : R"({"slide":"left"})";
  return {};
}

std::string sashHandOf(const std::string& fitting) {
  const nlohmann::json f = nlohmann::json::parse(fitting, nullptr, false);
  if (!f.is_object()) return {};
  const std::string type = f.value("type", std::string());
  if (type == "swing_single" || type == "swing_unequal") return f.value("hinge", std::string("left")) == "right" ? "R" : "L";
  if (type == "sliding_single") return f.value("slide", std::string("left")) == "right" ? "L" : "R";
  return {};
}

namespace {
std::string wayText(const nlohmann::json& f, bool roomAtFace) {  // lane housefix2: seen from its room, as the 建具表
  const std::string type = f.value("type", std::string());
  if (type == "swing_single" || type == "swing_unequal")
    return std::string(f.value("hinge", std::string("left")) == "right" ? "右吊元" : "左吊元") + "・" +
           ((f.value("swing", std::string("in")) == "out") != roomAtFace ? "外開き" : "内開き");
  if (type == "sliding_single") return f.value("slide", std::string("left")) == "right" ? "右へ引く" : "左へ引く";
  return {};
}
}  // namespace

Status applySash(Modeler& modeler, const ObjectId& host, std::size_t index, const SashChoice& choice, std::string* said) {
  const SashResolved r = resolveSash(choice);
  if (!r.refused.empty()) return Status::failure(r.refused);
  const Object* object = modeler.document().find(host);
  if (!object) return Status::failure("Object not found");
  if (object->locked) return Status::failure("The object is locked");
  const auto list = modeler.openings(host);
  if (!list) return list.status();
  const auto it = std::find_if(list->begin(), list->end(), [&](const Modeler::OpeningInfo& o) { return o.index == index; });
  if (it == list->end()) return Status::failure("No opening " + std::to_string(index));
  const std::string key = it->id.empty() ? std::to_string(index) : it->id;
  // The opening's own hands and mark stay. smallfix5: a product that opens one way only (an outside door: "swing":
  // "out") keeps its own way; the hinge side stays the opening's.
  nlohmann::json fitting = nlohmann::json::parse(r.product->fitting, nullptr, false);
  if (!fitting.is_object()) fitting = nlohmann::json::object();
  const std::string productSwing = fitting.value("swing", std::string());
  nlohmann::json before = nlohmann::json::object();
  if (const nlohmann::json old = attributeJson(*object, "opening_fittings"); old.contains(key) && old.at(key).is_object()) {
    before = old.at(key);
    for (const char* hand : {"hinge", "swing", "slide", "fold"})
      if (before.contains(hand) && !(productSwing.size() && std::string(hand) == "swing")) fitting[hand] = before.at(hand);
  }
  // docs/lanes/sash.md (3): the hand ordered goes on the opening (said when it changes the way it opened); without one,
  // the opening's own way stays (said when the maker's 左右 is not checked for this product).
  std::string note;
  const std::string type = fitting.value("type", std::string());
  const bool atFace = fitting.contains("swing") && OpeningSwing(modeler.document()).roomAtFace(*object, *it);
  if (!choice.hand.empty()) {
    const std::string was = wayText(before.value("type", std::string()) == type ? before : fitting, atFace);
    fitting.update(nlohmann::json::parse(sashHandFitting(type, choice.hand)));
    const std::string now = wayText(fitting, atFace);
    note = "勝手 " + std::string(choice.hand == "L" ? "左（L）" : "右（R）") + "：" + now +
           (was != now && before.value("type", std::string()) == type ? "（開口は " + was + " だったので変えました）" : "");
  } else if (!r.product->hands.empty() || type.rfind("swing", 0) == 0) {
    const std::string now = wayText(fitting, atFace);
    if (!now.empty())
      note = sashHandConfirmed(*r.family, *r.product)
                 ? "勝手は開口のまま：" + now + "（" + (sashHandOf(fitting.dump()) == "L" ? "左（L）" : "右（R）") + "）"
                 : "勝手は開口のまま：" + now + "（この製品の勝手の左右がどちらから見た左右か資料で確かめていないので、注文の時に確かめる）";
    if (!now.empty() && !productSwing.empty() && before.value("type", std::string()) == type &&
        before.value("swing", std::string("in")) != productSwing)
      note += std::string("。この製品は") + ((productSwing == "out") != atFace ? "外開き" : "内開き") + "なので、開口の" +
              ((productSwing == "out") != atFace ? "内開き" : "外開き") + "を変えました";
  }
  if (said) *said = note;

  if (it->shape().raked())  // lane slopewin1: the catalog's sizes are rectangles; not said whether one is made to this shape
    return Status::failure("開口 " + std::to_string(index) + " は上の辺が傾いています（" + it->shape().heightWords() +
                           "）。このカタログの寸法は四角の窓の物なので、当てていません。この形の製品があるかは、メーカーの資料で確かめて、品番を手で入れます（未評価）");
  CommandStack& history = modeler.history();
  history.beginGroup("Sash Product");
  const auto fail = [&](const Status& s) {
    history.abortGroup();
    return s;
  };
  if (std::abs(it->width - r.width) > 0.5 || std::abs(it->height - r.height) > 0.5)
    if (const Status s = modeler.setOpeningSize(host, {index}, r.width, r.height); !s) return fail(s);
  if (const auto s = modeler.defineFittingType(clip(r.product->label, 120), fitting.dump(), host, index); !s)
    return fail(Status::failure(s.error()));
  const std::string productNo =
      r.product->productNo + (choice.hand.empty() ? std::string() : choice.hand == "L" ? "（L）" : "（R）");
  if (const Status s = modeler.setOpeningMarks(host, {index}, std::nullopt, clip(productNo, 120)); !s) return fail(s);
  const nlohmann::json fireNow = attributeJson(*object, "opening_fire");
  if (!r.glass) {  // 室内建具 (docs/lanes/sash.md (3)): no U, η, ventilation or 防火設備; an old fire record goes
    if (fireNow.contains(key))
      if (const Status s = modeler.setOpeningFireEquipment(host, {index}, "", "", ""); !s) return fail(s);
  } else {
  const SashGlass& g = *r.glass;
  const std::string source = clip(g.document + "・" + g.frame + (r.accessory.empty() ? std::string() : "・" + r.accessory), 300);
  const std::string shading = has(r.accessory, "障子") ? "shoji" : std::string();
  if (const Status s = modeler.setOpeningPerformance(host, {index}, r.u, clip(g.text(), 180), source, r.eta,
                                                     g.etaGlass >= 0 ? g.etaGlass : -1.0, shading);
      !s)
    return fail(s);
  // Lane lawsafe1: another product whose area is not in the catalog (below 0: taken away) does not keep the former window's.
  const nlohmann::json chosen = attributeJson(*object, kAttribute);
  const bool same = chosen.contains(key) && chosen.at(key).is_object() && chosen.at(key).value("product", std::string()) == r.product->id;
  if (r.product->ventilationM2 >= 0 || !same)
    if (const Status s = modeler.setOpeningDaylight(host, {index}, std::numeric_limits<double>::quiet_NaN(), "",
                                                      r.product->ventilationM2 >= 0 ? r.product->ventilationM2 : -1.0);
        !s)
      return fail(s);
  if (r.fire) {
    if (const Status s = modeler.setOpeningFireEquipment(host, {index}, clip(r.fire->spec, 180), clip(r.fire->certification, 120),
                                                         clip(r.fire->source, 300));
        !s)
      return fail(s);
  } else if (fireNow.contains(key)) {
    // Not a 防火設備: a record of another product's certification would be wrong for this one.
    if (const Status s = modeler.setOpeningFireEquipment(host, {index}, "", "", ""); !s) return fail(s);
  }
  }
  // The choice, so the screen and the AI show where the values came from.
  const Object* now = modeler.document().find(host);
  nlohmann::json all = now ? attributeJson(*now, kAttribute) : nlohmann::json::object();
  nlohmann::json one = {{"product", r.product->id}, {"size", choice.size}, {"library", r.family->library},
                        {"commit", r.family->libraryCommit}};
  if (r.glass) {
    one["frame"] = r.glass->frame;
    one["glass"] = r.glass->row;
    one["accessory"] = r.accessory;
    one["lattice"] = choice.lattice;
  }
  if (!choice.hand.empty()) one["hand"] = choice.hand;
  if (r.fire) one["grade"] = r.fire->grade;
  all[key] = one;
  if (const Status s = modeler.setAttribute({host}, kAttribute, all.dump()); !s) return fail(s);
  history.endGroup();
  return Status::success();
}

Status clearSash(Modeler& modeler, const ObjectId& host, std::size_t index) {
  const Object* object = modeler.document().find(host);
  if (!object) return Status::failure("Object not found");
  const auto list = modeler.openings(host);
  if (!list) return list.status();
  const auto it = std::find_if(list->begin(), list->end(), [&](const Modeler::OpeningInfo& o) { return o.index == index; });
  if (it == list->end()) return Status::failure("No opening " + std::to_string(index));
  nlohmann::json all = attributeJson(*object, kAttribute);
  all.erase(it->id.empty() ? std::to_string(index) : it->id);
  return modeler.setAttribute({host}, kAttribute, all.empty() ? std::string() : all.dump());
}

std::vector<OpeningSash> openingSashes(const Document& document, const ObjectId& host) {
  std::vector<OpeningSash> out;
  const Object* object = document.find(host);
  if (!object) return out;
  const nlohmann::json all = attributeJson(*object, kAttribute);
  if (all.empty()) return out;
  const auto list = Modeler::openingsIn(document, host);
  if (!list) return out;
  for (const auto& o : *list) {
    const std::string key = o.id.empty() ? std::to_string(o.index) : o.id;
    if (!all.contains(key) || !all.at(key).is_object()) continue;
    const nlohmann::json& one = all.at(key);
    OpeningSash s;
    s.index = o.index;
    s.openingId = o.id;
    s.choice.product = one.value("product", std::string());
    s.choice.frame = one.value("frame", std::string());
    s.choice.glass = one.value("glass", -1);
    s.choice.grade = one.value("grade", std::string());
    s.choice.accessory = one.value("accessory", std::string());
    s.choice.lattice = one.value("lattice", false);
    s.choice.size = one.value("size", std::string("inner"));
    s.choice.hand = one.value("hand", std::string());
    s.library = one.value("library", std::string()) + " " + one.value("commit", std::string());
    const SashResolved r = resolveSash(s.choice);
    // (Lane slopewin1: or the opening's top edge was sloped since: the rectangle's product is not read for that shape.)
    if (o.shape().raked() || !r.refused.empty() || (!r.glass && !(r.product && r.product->interior()))) {
      s.stale = true;
      s.label = s.choice.product;
    } else {
      s.label = r.product->label;
      s.series = r.family->series;
      s.kind = r.family->kind;
      s.productNo = r.product->productNo;
      s.interior = r.product->interior();
      s.effectiveWidth = r.product->effectiveWidth;
      if (r.glass) {
        s.glassText = r.glass->text();
        s.noGlass = r.glass->noGlass();
        s.document = r.glass->document;
        s.u = r.u;
        s.eta = r.eta;
      }
      s.certification = r.fire ? r.fire->certification : std::string();
      s.ventilationM2 = r.product->ventilationM2;
      if (sashHandConfirmed(*r.family, *r.product)) {
        const nlohmann::json fittings = attributeJson(*object, "opening_fittings");
        if (fittings.contains(key)) s.hand = sashHandOf(fittings.at(key).dump());
      }
    }
    out.push_back(std::move(s));
  }
  return out;
}

namespace {
std::string sizeText(double w, double h) { return std::to_string(std::llround(w)) + "×" + std::to_string(std::llround(h)); }
std::string typeLabel(const SashProduct& p) { return clip(p.label, 120); }  // the name applySash registers the type under
// The catalog's one product a type is named after (nullptr: none, or more than one).
const SashProduct* productOfType(const std::string& type) {
  const SashProduct* found = nullptr;
  for (const SashFamily& f : sashCatalog())
    for (const SashProduct& p : f.products)
      if (typeLabel(p) == type) {
        if (found) return nullptr;
        found = &p;
      }
  return found;
}
std::string typeOf(const Object& host, const std::string& key) {
  const nlohmann::json all = attributeJson(host, "opening_fittings");
  if (!all.contains(key) || !all.at(key).is_object()) return {};
  const auto name = all.at(key).find("type_name");
  return name != all.at(key).end() && name->is_string() ? name->get<std::string>() : std::string();
}
std::string misfitText(const Object& host, const Modeler::OpeningInfo& o, const OpeningSash* sash) {
  if (o.shape().raked()) return {};
  const std::string key = o.id.empty() ? std::to_string(o.index) : o.id, type = typeOf(host, key);
  const std::string at = "「" + host.name + "」の開口 " + std::to_string(o.index);
  const auto off = [&](double w, double h) { return std::abs(o.width - w) > 0.5 || std::abs(o.height - h) > 0.5; };
  if (sash && !sash->stale) {
    const SashResolved r = resolveSash(sash->choice);
    if (!r.product) return {};
    std::string text;
    if (!type.empty() && type != typeLabel(*r.product)) text = "型は「" + type + "」、製品は「" + r.product->label + "」";
    if (off(r.width, r.height))
      text += (text.empty() ? "製品は「" + r.product->label + "」" : std::string()) + "。寸法は " + sizeText(o.width, o.height) + "、製品の寸法は " +
              sizeText(r.width, r.height);
    return text.empty() ? text : at + "：" + text;
  }
  if (sash || type.empty()) return {};
  const SashProduct* p = productOfType(type);
  if (!p || !(p->w > 0) || !(p->h > 0) || !off(p->w, p->h) || !(p->W > 0 && p->H > 0 && off(p->W, p->H))) return {};
  return at + "：型は製品「" + p->label + "」の名前で、寸法は " + sizeText(o.width, o.height) + "、製品の寸法は " + sizeText(p->w, p->h) + "（製品は選ばれていない）";
}
}  // namespace

std::vector<OpeningProductMisfit> openingProductMisfits(const Document& document) {
  std::vector<OpeningProductMisfit> out;
  for (const Object& o : document.objects()) {
    if (!o.attributes.count("opening_fittings") && !o.attributes.count(kAttribute)) continue;
    const auto list = Modeler::openingsIn(document, o.id);
    if (!list) continue;
    const auto sashes = openingSashes(document, o.id);
    for (const auto& op : *list) {
      const auto sash = std::find_if(sashes.begin(), sashes.end(), [&](const OpeningSash& s) { return s.index == op.index; });
      if (std::string text = misfitText(o, op, sash == sashes.end() ? nullptr : &*sash); !text.empty()) out.push_back({o.id, op.id, std::move(text)});
    }
  }
  return out;
}

Status applyFittingType(Modeler& modeler, const std::vector<std::pair<ObjectId, std::string>>& targets, const std::string& type,
                        const FittingTypeGiven& given, std::string* said) {
  if (targets.empty()) return Status::failure("開口を選びます");
  if (!modeler.fittingTypes().count(type)) return Status::failure("建具の型「" + type + "」は登録されていません（型の一覧は list_fitting_types）");
  for (const std::optional<double>& d : {given.width, given.height})
    if (d && !(*d > 0)) return Status::failure("An opening's width and height must be positive");
  nlohmann::json hands = nlohmann::json::object();
  if (!given.hands.empty()) {
    hands = nlohmann::json::parse(given.hands, nullptr, false);
    if (!hands.is_object()) return Status::failure("A fitting is a JSON object, e.g. {\"type\":\"window\"}");
    hands.erase("type_name");
  }
  // The product as chosen for another opening of the model.
  std::optional<SashChoice> elsewhere;
  for (const Object& o : modeler.document().objects()) {
    if (elsewhere || !o.attributes.count(kAttribute)) continue;
    for (const OpeningSash& s : openingSashes(modeler.document(), o.id))
      if (const SashProduct* p = s.stale ? nullptr : sashProduct(s.choice.product); p && typeLabel(*p) == type) {
        elsewhere = s.choice;
        break;
      }
  }
  const SashProduct* product = elsewhere ? sashProduct(elsewhere->product) : productOfType(type);
  const SashFamily* family = nullptr;
  if (product) sashProduct(product->id, &family);
  std::string words;
  CommandStack& history = modeler.history();
  history.beginGroup("Change Opening Type");
  const auto fail = [&](const Status& s) {
    history.abortGroup();
    return s;
  };
  for (const auto& [host, id] : targets) {
    const Object* object = modeler.document().find(host);
    if (!object) return fail(Status::failure("Object not found"));
    if (object->locked) return fail(Status::failure("'" + object->name + "' is locked"));
    const auto list = modeler.openings(host);
    if (!list) return fail(list.status());
    const auto it = std::find_if(list->begin(), list->end(), [&, wanted = id](const Modeler::OpeningInfo& o) { return o.id == wanted; });
    if (it == list->end()) return fail(Status::failure("No opening '" + id + "' in this object"));
    const Modeler::OpeningInfo was = *it;
    const std::string formerType = typeOf(*object, was.id);
    std::optional<OpeningSash> former;
    for (const OpeningSash& s : openingSashes(modeler.document(), host))
      if (s.index == was.index) former = s;
    // The size the opening had been given with its former product or type: another one now was typed by hand.
    std::optional<std::pair<double, double>> usual;
    if (const SashResolved r = former && !former->stale ? resolveSash(former->choice) : SashResolved{}; r.product) usual = {r.width, r.height};
    else if (const auto size = formerType.empty() ? std::nullopt : modeler.fittingOpeningSize(formerType)) usual = {size->width, size->height};

    nlohmann::json own = hands;
    own["type_name"] = type;
    if (const nlohmann::json all = attributeJson(*object, "opening_fittings"); all.contains(was.id) && all.at(was.id).is_object())
      for (const char* hand : {"hinge", "swing", "slide", "fold", "cover_side"})
        if (all.at(was.id).contains(hand) && !own.contains(hand)) own[hand] = all.at(was.id).at(hand);
    std::string how, more;
    if (product) {
      // Lane codereview14: the hands given go on the opening first: applySash keeps the opening's own (a product that opens one way
      // only still wins), and dropped those given without a word.
      if (nlohmann::json asked = attributeJson(*object, "opening_fittings").value(was.id, nlohmann::json::object()); asked.is_object() && !hands.empty()) {
        if (!asked.contains("type")) asked = nlohmann::json::parse(product->fitting, nullptr, false);
        if (asked.is_object() && asked.contains("type")) {
          asked.erase("type_name");
          asked.update(hands);
          if (const Status s = modeler.setOpeningFittings(host, {was.index}, asked.dump()); !s) return fail(s);
        }
      }
      std::vector<std::pair<SashChoice, std::string>> tries;
      if (former && !former->stale) {
        const SashFamily* its = nullptr;
        sashProduct(former->choice.product, &its);
        if (its == family) {
          SashChoice c = former->choice;
          c.product = product->id;
          tries.emplace_back(c, former->choice.product == product->id ? "" : "前の製品のガラスのまま");
        }
      }
      if (elsewhere) tries.emplace_back(*elsewhere, "ガラスは、この製品を使っているほかの開口と同じ");
      SashChoice bare;
      bare.product = product->id;
      tries.emplace_back(bare, "");
      bool whole = false;
      for (auto& [choice, glass] : tries) {
        choice.hand.clear();
        if (!resolveSash(choice).refused.empty()) continue;
        std::string way;
        if (const Status s = applySash(modeler, host, was.index, choice, &way); !s) return fail(s);
        how = "製品「" + product->label + "」の寸法・品番・性能";
        more = glass + (glass.empty() || way.empty() ? "" : "。") + way;
        whole = true;
        break;
      }
      if (!whole) {
        if (was.shape().raked()) return fail(Status::failure("開口 " + std::to_string(was.index) + " は上の辺が傾いています。このカタログの寸法は四角の窓の物なので、当てていません"));
        const bool outer = former && former->choice.size == "outer";
        const double w = outer ? product->W : product->w, h = outer ? product->H : product->h;
        if (!(w > 0) || !(h > 0)) return fail(Status::failure("この製品の寸法がカタログにありません"));
        if (std::abs(was.width - w) > 0.5 || std::abs(was.height - h) > 0.5)
          if (const Status s = modeler.setOpeningSize(host, {was.index}, w, h); !s) return fail(s);
        // The former product's values are not this one's.
        if (former)
          if (const Status s = clearSash(modeler, host, was.index); !s) return fail(s);
        if (const Status s = modeler.setOpeningMarks(host, {was.index}, std::nullopt, clip(product->productNo, 120)); !s) return fail(s);
        const Object* now = modeler.document().find(host);
        if (now && attributeJson(*now, "opening_performance").contains(was.id))
          if (const Status s = modeler.setOpeningPerformance(host, {was.index}, -1.0, "", "", -1.0, -1.0, ""); !s) return fail(s);
        now = modeler.document().find(host);
        if (now && attributeJson(*now, "opening_fire").contains(was.id))
          if (const Status s = modeler.setOpeningFireEquipment(host, {was.index}, "", "", ""); !s) return fail(s);
        if (const Status s = modeler.setOpeningFittings(host, {was.index}, own.dump()); !s) return fail(s);
        how = "製品「" + product->label + "」の寸法・品番";
        more = "ガラスと枠が決まっていないので、性能・防火設備は未入力です。「サッシ...」（set_opening_sash）で選びます";
      }
    } else {
      const auto size = modeler.fittingOpeningSize(type);
      if (size && !was.shape().raked()) {
        if (std::abs(was.width - size->width) > 0.5 || std::abs(was.height - size->height) > 0.5)
          if (const Status s = modeler.setOpeningSize(host, {was.index}, size->width, size->height); !s) return fail(s);
        how = "型に登録した寸法";
      } else {
        more = was.shape().raked() ? "上の辺が傾いているので、寸法は変えていません" : "この型には寸法が登録されていないので、寸法は変えていません";
      }
      if (const Status s = modeler.setOpeningFittings(host, {was.index}, own.dump()); !s) return fail(s);
    }
    if (given.width || given.height)
      if (const Status s = modeler.setOpeningSize(host, {was.index}, given.width, given.height); !s) return fail(s);
    if (given.product)
      if (const Status s = modeler.setOpeningMarks(host, {was.index}, std::nullopt, *given.product); !s) return fail(s);

    const auto after = modeler.openings(host);
    if (!after) return fail(after.status());
    const auto now = std::find_if(after->begin(), after->end(), [&](const Modeler::OpeningInfo& o) { return o.id == was.id; });
    if (now == after->end()) return fail(Status::failure("No opening " + std::to_string(was.index)));
    std::string line = "開口 " + std::to_string(was.index) + " を型「" + type + "」にしました";
    if (std::abs(now->width - was.width) > 0.5 || std::abs(now->height - was.height) > 0.5) {
      line += "：幅×高さ " + sizeText(was.width, was.height) + " → " + sizeText(now->width, now->height) + "（" +
              (given.width || given.height ? std::string("指定の寸法") : how) + "。中心と、床からの高さ " + std::to_string(std::llround(was.sill)) + " はそのまま）";
      if (usual && (std::abs(usual->first - was.width) > 0.5 || std::abs(usual->second - was.height) > 0.5))
        line += "。前の寸法 " + sizeText(was.width, was.height) + " は手で変えてあった物（前の型・製品は " + sizeText(usual->first, usual->second) +
                "）で、残していません。戻す時は取り消し（Ctrl+Z）か、幅・高さを入れ直します";
    } else if (!how.empty()) {
      line += "（" + how + "。寸法は " + sizeText(now->width, now->height) + " のまま）";
    }
    if (!more.empty()) line += "。" + more;
    const Object* hostNow = modeler.document().find(host);
    std::optional<OpeningSash> sash;
    for (const OpeningSash& s : openingSashes(modeler.document(), host))
      if (s.index == now->index) sash = s;
    if (hostNow)
      if (const std::string off = misfitText(*hostNow, *now, sash ? &*sash : nullptr); !off.empty())
        line += "。要確認：製品と合っていません（" + off + "）。「サッシ...」（set_opening_sash）で選び直すか外します";
    if (targets.size() <= 4 || words.empty()) words += (words.empty() ? "" : "\n") + line;
  }
  history.endGroup();
  if (targets.size() > 4) words += "\nほか " + std::to_string(targets.size() - 1) + " か所も同じ型にしました";
  if (said) *said = words;
  return Status::success();
}

std::string sashCatalogJson(const std::string& family, const std::string& product, bool all) {
  nlohmann::json out = nlohmann::json::object();
  if (!product.empty()) {
    const SashFamily* f = nullptr;
    const SashProduct* p = sashProduct(product, &f);
    if (!p) return nlohmann::json{{"error", "no product " + product}}.dump();
    nlohmann::json grades = nlohmann::json::array();
    for (const SashFireSpec& s : p->fire)
      grades.push_back({{"grade", s.grade}, {"spec", s.spec}, {"certification", s.certification}, {"source", s.source},
                        {"glass", s.glass}});
    nlohmann::json frames = nlohmann::json::object();
    for (const std::string& frame : p->frames) {
      nlohmann::json rows = nlohmann::json::array();
      if (f->frames.count(frame))
        for (const SashGlass& g : f->frames.at(frame)) {
          nlohmann::json u = nlohmann::json::array();
          for (const auto& [k, v] : g.uByAccessory) u.push_back({{"accessory", k}, {"U", v}});
          nlohmann::json row = {{"glass", g.row}, {"text", g.text()}, {"type", g.type}, {"U", g.u}, {"U_by_accessory", u},
                                {"eta", g.eta >= 0 ? nlohmann::json(g.eta) : nlohmann::json(nullptr)},
                                {"eta_lattice", g.etaLattice >= 0 ? nlohmann::json(g.etaLattice) : nlohmann::json(nullptr)},
                                {"document", g.document}};
          if (p->fireRated()) {
            nlohmann::json refused = nlohmann::json::object();
            for (const SashFireSpec& s : p->fire) {
              const std::string why = s.certification.empty() ? "このサイズは大臣認定が無い" : sashGlassRefusal(*p, s, g);
              refused[s.grade] = why.empty() ? nlohmann::json(nullptr) : nlohmann::json(why);
            }
            row["refused_by_grade"] = refused;
          }
          if (!g.fireGrade.empty()) row["fire_grade"] = g.fireGrade;
          rows.push_back(row);
        }
      frames[frame] = rows;
    }
    out = {{"id", p->id}, {"label", p->label}, {"family", f->id}, {"series", f->series}, {"kind", f->kind},
           {"use", p->use}, {"nominal", p->nominal}, {"panels", p->panels},
           {"size_mm", {{"W", p->W}, {"H", p->H}, {"w", p->w}, {"h", p->h}}}, {"fitting", nlohmann::json::parse(p->fitting)},
           {"product_no", p->productNo}, {"frames", frames}, {"fire_grades", grades},
           {"category", p->category}, {"interior", p->interior()}, {"hands", p->hands},
           {"hand_confirmed", sashHandConfirmed(*f, *p)}, {"hand_source", p->handSource},
           {"effective_width", p->effectiveWidth >= 0 ? nlohmann::json(p->effectiveWidth) : nlohmann::json(nullptr)},
           {"ventilation", p->ventilationM2 >= 0
                               ? nlohmann::json{{"m2", p->ventilationM2}, {"basis", p->ventilationBasis},
                                                {"note", p->ventilationNote}, {"source", p->ventilationSource}}
                               : nlohmann::json{{"missing", p->ventilationMissing}}},
           {"notes", f->notes}, {"library", f->library + " " + f->libraryCommit}};
    return out.dump();
  }
  nlohmann::json families = nlohmann::json::array();
  for (const SashFamily& f : sashCatalog()) {
    if (!family.empty() && f.id != family) continue;
    nlohmann::json entry = {{"family", f.id}, {"maker", f.maker}, {"series", f.series}, {"kind", f.kind},
                            {"construction", f.construction}, {"mounting", f.mounting}};
    int shown = 0;
    bool fire = false;
    for (const SashProduct& p : f.products) {
      shown += p.shown ? 1 : 0;
      fire = fire || p.fireRated();
    }
    entry["products"] = shown;
    entry["fire_rated"] = fire;
    if (!f.products.empty() && f.products.front().interior()) entry["interior"] = true;
    if (!family.empty()) {
      nlohmann::json products = nlohmann::json::array();
      for (const SashProduct& p : f.products) {
        if (!p.shown && !all) continue;
        products.push_back({{"id", p.id}, {"label", p.label}, {"use", p.use}, {"nominal", p.nominal}, {"panels", p.panels},
                            {"W", p.W}, {"H", p.H}, {"w", p.w}, {"h", p.h}});
      }
      entry["products"] = products;
      entry["notes"] = f.notes;
    }
    families.push_back(entry);
  }
  out["families"] = families;
  if (!sashCatalogUnread().empty()) out["unread_files"] = sashCatalogUnread();
  out["library"] = sashCatalog().empty() ? std::string() : sashCatalog().front().library + " " + sashCatalog().front().libraryCommit;
  return out.dump();
}

std::string openingSashesJson(const Document& document, const ObjectId& host) {
  nlohmann::json rows = nlohmann::json::array();
  for (const OpeningSash& s : openingSashes(document, host)) {
    nlohmann::json row = {{"index", s.index}, {"opening_id", s.openingId}, {"product", s.choice.product}, {"label", s.label},
                          {"frame", s.choice.frame}, {"glass", s.choice.glass}, {"accessory", s.choice.accessory},
                          {"lattice", s.choice.lattice}, {"size", s.choice.size}, {"stale", s.stale}};
    if (!s.choice.grade.empty()) row["grade"] = s.choice.grade;
    if (!s.choice.hand.empty()) row["hand_ordered"] = s.choice.hand;
    if (!s.hand.empty()) row["hand"] = s.hand;
    if (s.interior) {
      row["interior"] = true;
      row["no_performance"] = "室内建具：U・η・防火設備は無い";
      if (s.effectiveWidth >= 0) row["effective_width"] = s.effectiveWidth;
    }
    if (!s.stale) {
      row["series"] = s.series;
      row["kind"] = s.kind;
      row["product_no"] = s.productNo;
      row["glass_text"] = s.glassText;
      row["U"] = s.u;
      row["eta"] = s.eta >= 0 ? nlohmann::json(s.eta) : nlohmann::json(nullptr);
      row["ventilation_m2"] = s.ventilationM2 >= 0 ? nlohmann::json(s.ventilationM2) : nlohmann::json(nullptr);
      row["certification"] = s.certification;
      row["document"] = s.document;
    }
    row["library"] = s.library;
    rows.push_back(row);
  }
  return nlohmann::json{{"host", host}, {"openings", rows}}.dump();
}


// docs/lanes/sash.md: the usual windows of a wood house, offered first when placing an opening (the person adds and
// takes away their own on the screen). The products and glass rows (the first the certificate takes) are the catalog's; the sill is a layout default
// only (the heads line up at 2000 above the floor, as the usual 16511 腰窓 at 900), changed as any opening's.
const std::vector<SashCommon>& sashCommonChoices() {
  static const std::vector<SashCommon> list = [] {
    struct Row {
      const char *label, *product, *frame, *grade;
      double sill;
    };
    const Row rows[] = {
        {"腰窓 引違い 16511", "lixil-thermos2h-sliding-zairai-mado-16511", "ブリッジ枠", "", 900},
        {"腰窓 引違い 11909", "lixil-thermos2h-sliding-zairai-mado-11909", "ブリッジ枠", "", 1100},
        {"小窓 引違い 07407", "lixil-thermos2h-sliding-zairai-mado-07407", "ブリッジ枠", "", 1300},
        {"掃き出し 引違い 16520", "lixil-thermos2h-sliding-zairai-terrace-16520", "ブリッジ枠", "", 0},
        {"縦すべり出し 03611", "lixil-thermos2h-vertical-casement-zairai-operator-03611", "21年11月発売品", "", 900},
        {"高窓 FIX 16505", "lixil-thermos2h-fix-zairai-inner_bead-16505", "内押縁タイプ", "", 1500},
        {"防火 腰窓 引違い 16511", "lixil-fgh-sliding-zairai-mado-16511", "ブリッジ枠", "網入り", 900},
        {"防火 小窓 引違い 07407", "lixil-fgh-sliding-zairai-mado-07407", "ブリッジ枠", "網入り", 1300},
        {"防火 掃き出し 引違い 16520", "lixil-fgh-sliding-zairai-terrace-16520", "ブリッジ枠", "網入り", 0},
        {"防火 縦すべり出し 03611", "lixil-fgh-vertical-casement-zairai-operator-03611", "網入り", "網入り", 900},
        // docs/lanes/sash.md (3): the entrance door (a 防火戸 in 防火・準防火地域) and the usual interior door.
        {"玄関ドア 防火 ジエスタ2 k2 採光なし", "lixil-giesta2-fire-k2-katabiraki-9242330", "k2仕様", "", 0},
        {"玄関ドア ジエスタ2 k2 採光なし", "lixil-giesta2-k2-katabiraki-9242330", "k2仕様", "", 0},
        {"室内ドア ラシッサ 標準ドア 077", "lixil-interior-rashissa-door-standard-hata-07720", "", "", 0},
        // smallfix5 (まとめ役の決め 2): the back door, and the 防火設備 one (防火戸FG-H 採風勝手口ドアFS, the only
        // certified LIXIL back door).
        {"勝手口ドア 全面ガラス 07420", "lixil-thermos2h-doors-zairai-back_door-07420", "全面ガラス", "", 0},
        {"勝手口ドア 中桟付 07420", "lixil-thermos2h-doors-zairai-back_door_mid_rail-07420", "中桟腰パネル付", "", 0},
        {"防火 採風勝手口ドア 07420", "lixil-fgh-saifu-door-zairai-standard-07420", "採風勝手口ドアFS", "網入り", 0},
    };
    std::vector<SashCommon> out;
    for (const Row& r : rows) {
      SashCommon c;
      c.label = r.label;
      c.choice.product = r.product;
      c.choice.frame = r.frame;
      c.choice.grade = r.grade;
      c.sill = r.sill;
      // The first glass row the product's certificate takes (the 16520 terrace's EB-2719-1 wants a 4 or 5 mm inner pane);
      // none for a 室内建具.
      const SashProduct* product = sashProduct(c.choice.product);
      if (product && product->interior()) {
        c.choice.glass = -1;
      } else {
        for (c.choice.glass = 0; c.choice.glass < 40; ++c.choice.glass)
          if (resolveSash(c.choice).refused.empty()) break;
        if (c.choice.glass >= 40) c.choice.glass = 0;  // refused: sash_catalog common says why
      }
      out.push_back(c);
    }
    return out;
  }();
  return list;
}

std::string sashChoiceJson(const SashChoice& c) {
  nlohmann::json j = {{"product", c.product}, {"frame", c.frame}, {"glass", c.glass}, {"accessory", c.accessory},
                      {"lattice", c.lattice}, {"size", c.size}};
  if (!c.grade.empty()) j["grade"] = c.grade;
  if (!c.hand.empty()) j["hand"] = c.hand;
  return j.dump();
}

std::optional<SashChoice> sashChoiceFromJson(const std::string& text) {
  const nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
  if (!j.is_object() || !j.contains("product") || !j.at("product").is_string()) return std::nullopt;
  SashChoice c;
  c.product = j.at("product").get<std::string>();
  c.frame = j.value("frame", std::string());
  c.glass = j.value("glass", -1);
  c.grade = j.value("grade", std::string());
  c.accessory = j.value("accessory", std::string());
  c.lattice = j.value("lattice", false);
  c.size = j.value("size", std::string("inner"));
  c.hand = j.value("hand", std::string());
  return c;
}

std::string sashCommonJson() {
  nlohmann::json list = nlohmann::json::array();
  for (const SashCommon& c : sashCommonChoices()) {
    const SashResolved r = resolveSash(c.choice);
    nlohmann::json one = {{"label", c.label}, {"sash", nlohmann::json::parse(sashChoiceJson(c.choice))}, {"sill", c.sill}};
    if (r.refused.empty()) {
      one["width"] = r.width;
      one["height"] = r.height;
      one["U"] = r.u;
      one["product_label"] = r.product->label;
      one["fire_rated"] = r.fire != nullptr;
      if (r.fire) one["certification"] = r.fire->certification;
    } else {
      one["refused"] = r.refused;
    }
    list.push_back(one);
  }
  return nlohmann::json{{"common", list}}.dump();
}

}  // namespace sbr::doc
