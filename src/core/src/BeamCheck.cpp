// Lane beamcheck: see sbr/doc/BeamCheck.h.
#include "sbr/doc/BeamCheck.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
#include <optional>
#include <set>

#include <Bnd_Box.hxx>
#include <nlohmann/json.hpp>

#include "sbr/ConstructionFoundation.h"
#include "sbr/ConstructionRoofFit.h"
#include "sbr/WallTypes.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/Modeler.h"

namespace sbr::doc {
namespace {
using nlohmann::json;

std::string attr(const Object& o, const Document& d, const char* key) {
  const auto it = o.attributes.find(key);
  if (it != o.attributes.end()) return it->second;
  const auto* ref = std::get_if<ComponentInstance>(&o.recipe.base);
  const auto* def = ref ? d.findDefinition(ref->definitionId) : nullptr;
  if (def && def->objects.size() == 1) {
    const auto value = def->objects[0].attributes.find(key);
    if (value != def->objects[0].attributes.end()) return value->second;
  }
  return {};
}
std::string num(double v, int decimals) {
  char text[64];
  std::snprintf(text, sizeof text, "%.*f", decimals, v);
  std::string s = text;
  const std::size_t dot = s.find('.');
  const std::size_t end = dot == std::string::npos ? s.size() : dot;
  const std::size_t start = !s.empty() && s[0] == '-' ? 1 : 0;
  for (std::size_t i = end; i > start + 3; i -= 3) s.insert(i - 3, ",");
  return s;
}
struct Box {
  double x0, y0, z0, x1, y1, z1;
  double cx() const { return (x0 + x1) / 2; }
  double cy() const { return (y0 + y1) / 2; }
};
std::optional<Box> boxOf(const Document& d, const Object& o) {
  if (o.shape.IsNull()) return std::nullopt;
  const Bnd_Box b = d.worldBounds(o);
  if (b.IsVoid()) return std::nullopt;
  Box out{};
  b.Get(out.x0, out.y0, out.z0, out.x1, out.y1, out.z1);
  return out;
}
bool beamRole(const std::string& kind) {
  return kind == "rim_beam" || kind == "floor_beam" || kind == "eave_beam" || kind == "roof_beam" || kind == "beam" || kind == "girder";
}
bool floorRole(const std::string& kind) { return kind == "rim_beam" || kind == "floor_beam" || kind == "beam" || kind == "girder"; }
bool inside(const construction::RoofFitLoop& loop, double x, double y) {
  bool in = false;
  for (std::size_t i = 0, j = loop.size() - 1; i < loop.size(); j = i++)
    if ((loop[i].y > y) != (loop[j].y > y) && x < (loop[j].x - loop[i].x) * (y - loop[i].y) / (loop[j].y - loop[i].y) + loop[i].x) in = !in;
  return in;
}

// A beam simply held at 0 and L under point loads (x mm, F N).
using Loads = std::vector<std::pair<double, double>>;
void uniform(Loads& out, double a, double b, double w, double L) {  // w N/mm from a to b, as short pieces
  if (b - a <= 1e-9 || w <= 0) return;
  const int n = std::max(1, static_cast<int>(std::ceil((b - a) / (L / 200))));
  const double step = (b - a) / n;
  for (int i = 0; i < n; ++i) out.emplace_back(a + (i + 0.5) * step, w * step);
}
struct Forces {
  double left = 0, right = 0, moment = 0;  // N, N, N mm
};
Forces forces(Loads loads, double L) {
  Forces f;
  std::sort(loads.begin(), loads.end());
  for (const auto& [x, F] : loads) {
    f.left += F * (L - x) / L;
    f.right += F * x / L;
  }
  for (const auto& [at, unused] : loads) {
    (void)unused;
    double m = f.left * at;
    for (const auto& [x, F] : loads) {
      if (x >= at) break;
      m -= F * (at - x);
    }
    f.moment = std::max(f.moment, m);
  }
  return f;
}
double deflection(const Loads& loads, double L, double EI) {  // the largest, mm
  double most = 0;
  for (int i = 1; i < 200; ++i) {
    const double x = L * i / 200;
    double d = 0;
    for (const auto& [a, F] : loads) {
      const double b = L - a;
      d += x <= a ? F * b * x * (L * L - b * b - x * x) / (6 * EI * L) : F * a * (L - x) * (L * L - a * a - (L - x) * (L - x)) / (6 * EI * L);
    }
    most = std::max(most, d);
  }
  return most;
}
}  // namespace

const std::vector<TimberStrengthRow>& timberStrengthRows() {
  // 平成12年建設省告示第1452号 (木材の基準強度Fc、Ft、Fb及びFsを定める件), the copy of 国土交通省 告示・通達データベース
  // (https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006531.pdf: amended up to 平成27年8月4日国土交通省告示第910号),
  // read on 2026-12-04. The amendment of 令和8年国土交通省告示第336号 (in force 2026-05-29) changes 第三号・第四号
  // (枠組壁工法) only, as 国住指第4367号 (令和8年3月3日) tells: the rows here (第一号・第二号・第五号) are not among them.
  // Fb and Fs (what the beam check uses), and Fc (lane colsize: the 柱の小径 by 告示1349号 第一第2項). 第二号's Fs: "樹種に応じ、前号の表の基準強度による".
  static const std::vector<TimberStrengthRow> rows = [] {
    std::vector<TimberStrengthRow> out;
    struct Species {
      const char* id;
      const char* name;
      double fs;
      double visual[6];  // 甲種構造材 一級・二級・三級, 乙種構造材 一級・二級・三級: Fb
      int group;         // 第二号's 樹種 group: 0, 1, 2
      double visualFc[6];  // lane colsize: the same rows' Fc (read on the same copy, 2026-12-08)
    };
    const Species species[] = {
        {"akamatsu", "あかまつ", 2.4, {33.6, 20.4, 14.4, 26.4, 16.8, 11.4}, 0, {27.0, 16.8, 11.4, 27.0, 16.8, 11.4}},
        {"beimatsu", "べいまつ", 2.4, {34.2, 22.8, 17.4, 27.0, 18.0, 13.8}, 0, {27.0, 18.0, 13.8, 27.0, 18.0, 13.8}},
        {"karamatsu", "からまつ", 2.1, {29.4, 25.8, 23.4, 23.4, 20.4, 17.4}, 1, {23.4, 20.4, 18.6, 23.4, 20.4, 18.6}},
        {"dahurica_karamatsu", "ダフリカからまつ", 2.1, {36.0, 31.2, 27.6, 28.8, 25.2, 22.2}, 0, {28.8, 25.2, 22.2, 28.8, 25.2, 22.2}},
        {"hiba", "ひば", 2.1, {34.8, 34.8, 29.4, 28.2, 27.6, 20.4}, 1, {28.2, 27.6, 23.4, 28.2, 27.6, 23.4}},
        {"hinoki", "ひのき", 2.1, {38.4, 34.2, 28.8, 30.6, 27.0, 23.4}, 1, {30.6, 27.0, 23.4, 30.6, 27.0, 23.4}},
        {"beitsuga", "べいつが", 2.1, {26.4, 26.4, 21.6, 21.0, 21.0, 17.4}, 0, {21.0, 21.0, 17.4, 21.0, 21.0, 17.4}},
        {"ezomatsu_todomatsu", "えぞまつ及びとどまつ", 1.8, {34.2, 28.2, 17.4, 27.0, 22.8, 9.0}, 0, {27.0, 22.8, 13.8, 27.0, 22.8, 13.8}},
        {"sugi", "すぎ", 1.8, {27.0, 25.8, 22.2, 21.6, 20.4, 18.0}, 2, {21.6, 20.4, 18.0, 21.6, 20.4, 18.0}},
    };
    const char* visualId[6] = {"ko1", "ko2", "ko3", "otsu1", "otsu2", "otsu3"};
    const char* visualName[6] = {"甲種構造材 一級", "甲種構造材 二級", "甲種構造材 三級", "乙種構造材 一級", "乙種構造材 二級", "乙種構造材 三級"};
    for (const auto& s : species)
      for (int i = 0; i < 6; ++i)
        out.push_back({std::string("visual/") + s.id + "/" + visualId[i], "目視等級区分", s.name, visualName[i], s.visual[i], s.fs, s.visualFc[i]});
    // 第二号: E50 … E150 (the first group has no E50).
    const char* grade[6] = {"E50", "E70", "E90", "E110", "E130", "E150"};
    const double machine[3][6] = {{0, 12.0, 21.0, 30.6, 39.6, 48.6}, {13.8, 22.2, 30.6, 38.4, 46.8, 55.2}, {24.0, 29.4, 34.8, 40.8, 46.2, 51.6}};
    // Lane colsize: 第二号's Fc.
    const double machineFc[3][6] = {{0, 9.6, 16.8, 24.6, 31.8, 39.0}, {11.4, 18.0, 24.6, 31.2, 37.8, 44.4}, {19.2, 23.4, 28.2, 32.4, 37.2, 41.4}};
    for (const auto& s : species)
      for (int i = 0; i < 6; ++i)
        if (machine[s.group][i] > 0)
          out.push_back({std::string("machine/") + s.id + "/" + grade[i], "機械等級区分", s.name, grade[i], machine[s.group][i], s.fs,
                         machineFc[s.group][i]});
    out.push_back({"ungraded/matsu", "無等級材", "あかまつ、くろまつ及びべいまつ", "", 28.2, 2.4, 22.2});
    out.push_back({"ungraded/hinoki", "無等級材", "からまつ、ひば、ひのき、べいひ及びべいひば", "", 26.7, 2.1, 20.7});
    out.push_back({"ungraded/tsuga", "無等級材", "つが及びべいつが", "", 25.2, 2.1, 19.2});
    out.push_back({"ungraded/sugi", "無等級材", "もみ、えぞまつ、とどまつ、べにまつ、すぎ、べいすぎ及びスプルース", "", 22.2, 1.8, 17.7});
    out.push_back({"ungraded/kashi", "無等級材", "かし", "", 38.4, 4.2, 27.0});
    out.push_back({"ungraded/kuri", "無等級材", "くり、なら、ぶな、けやき", "", 29.4, 3.0, 21.0});
    return out;
  }();
  return rows;
}

const TimberStrengthRow* timberStrengthRow(const std::string& id) {
  for (const auto& r : timberStrengthRows())
    if (r.id == id) return &r;
  return nullptr;
}

std::string timberStrengthBasis() {
  return "木材の基準強度：平成12年建設省告示第1452号 第一号（目視等級区分）・第二号（機械等級区分）・第五号（無等級材）"
         "（国土交通省 告示・通達データベースの本文、平成27年8月4日改正までの版、2026-12-04 に確認。令和8年告示第336号の改正は枠組壁工法の号だけ）。"
         "許容応力度：建築基準法施行令 第89条（長期 1.1F/3）。たわみ：平成12年建設省告示第1459号（木造のはり D/l＞1/12 は検証不要、"
         "それ以外はたわみ×変形増大係数 2 ÷ 有効長さ ≦ 1/250）。荷重：令第84条・第85条。集成材（平成13年国土交通省告示第1024号）の表は入っていません";
}

const std::vector<std::string>& beamTimberRoles() {
  static const std::vector<std::string> roles = {"default", "rim_beam", "floor_beam", "eave_beam", "roof_beam", "beam", "girder"};
  return roles;
}
// Lane uifix2 (docs/lanes/uifix2.md): every role its own words, as the properties panel names them (beam 梁, girder
// 大梁; both from the member tool or create_member, not the frame). Before, beam and girder were both 「梁」 and the
// 梁の材 tab showed two rows of the same name.
std::string beamRoleName(const std::string& role) {
  return role == "default" ? "ほかの梁（まとめて）" : role == "rim_beam" ? "胴差" : role == "floor_beam" ? "床梁" : role == "eave_beam" ? "桁"
       : role == "roof_beam" ? "小屋梁" : role == "girder" ? "大梁" : role == "beam" ? "梁（胴差・床梁などに分けていない梁）" : role;
}

std::vector<std::pair<std::string, BeamTimberChoice>> beamTimberOf(const Document& document) {
  std::vector<std::pair<std::string, BeamTimberChoice>> out;
  const json all = json::parse(document.settings().beamTimber, nullptr, false);
  if (!all.is_object()) return out;
  const json roles = all.value("roles", json::object());  // a named value: items() of a temporary dangles
  for (const auto& [role, j] : roles.items()) {
    if (!j.is_object()) continue;
    BeamTimberChoice c;
    c.row = j.value("row", std::string());
    if (j.contains("fb") && j.at("fb").is_number()) c.fb = j.at("fb").get<double>();
    if (j.contains("fs") && j.at("fs").is_number()) c.fs = j.at("fs").get<double>();
    c.source = j.value("source", std::string());
    if (j.contains("e") && j.at("e").is_number()) c.e = j.at("e").get<double>();
    c.eSource = j.value("e_source", std::string());
    out.emplace_back(role, c);
  }
  return out;
}

Result<std::string> beamTimberText(const std::vector<std::pair<std::string, BeamTimberChoice>>& choices) {
  using R = Result<std::string>;
  json roles = json::object();
  const auto oneLine = [](const std::string& s) { return s.size() <= 300 && s.find('\n') == std::string::npos; };
  for (const auto& [role, c] : choices) {
    const auto& known = beamTimberRoles();
    if (std::find(known.begin(), known.end(), role) == known.end())
      return R::failure("梁の役が分かりません: " + role + "（default・rim_beam 胴差・floor_beam 床梁・eave_beam 桁・roof_beam 小屋梁・beam・girder）");
    const std::string label = beamRoleName(role);
    if (roles.contains(role)) return R::failure(label + "：同じ役が2回あります");
    json j = json::object();
    if (!c.row.empty()) {
      if (!timberStrengthRow(c.row))
        return R::failure(label + "：告示第1452号の行 " + c.row + " がありません（beam_timber の table に、選べる行があります。例：machine/sugi/E70、ungraded/matsu）");
      if (c.fb >= 0 || c.fs >= 0) return R::failure(label + "：告示の行か、基準強度の値と出典か、どちらか一方を入れます");
      j["row"] = c.row;
    } else {
      if (!std::isfinite(c.fb) || !std::isfinite(c.fs) || c.fb <= 0 || c.fs <= 0 || c.fb > 200 || c.fs > 50)
        return R::failure(label + "：告示の行を選ぶか、曲げ Fb と せん断 Fs の基準強度（N/mm²。Fb は 200 以下、Fs は 50 以下）を両方入れます");
      if (c.source.empty()) return R::failure(label + "：基準強度の出典（告示の番号・材の規格の名前など）が要ります");
      if (!oneLine(c.source)) return R::failure(label + "：出典は1行、100 字までです");
      j["fb"] = c.fb;
      j["fs"] = c.fs;
      j["source"] = c.source;
    }
    if (c.e >= 0 || !c.eSource.empty()) {
      if (!std::isfinite(c.e) || c.e < 1000 || c.e > 30000)
        return R::failure(label + "：ヤング係数は N/mm² で、1,000 以上 30,000 以下で入れます（例：7,000）");
      if (c.eSource.empty()) return R::failure(label + "：ヤング係数の出典（材の規格・設計の規準の名前など）が要ります。令・告示第1452号には値がありません");
      if (!oneLine(c.eSource)) return R::failure(label + "：出典は1行、100 字までです");
      j["e"] = c.e;
      j["e_source"] = c.eSource;
    }
    roles[role] = j;
  }
  return roles.empty() ? std::string("{}") : json{{"roles", roles}}.dump();
}

namespace {
struct Timber {
  bool known = false;
  double fb = 0, fs = 0, e = -1;
  std::string text, eText, role;  // role: the choice that gave it
};
Timber timberFor(const std::vector<std::pair<std::string, BeamTimberChoice>>& given, const std::string& role) {
  Timber out;
  for (const std::string& key : {role, std::string("default")})
    for (const auto& [k, c] : given) {
      if (k != key || out.known) continue;
      out.role = key;
      if (const auto* row = c.row.empty() ? nullptr : timberStrengthRow(c.row)) {
        out.known = true;
        out.fb = row->fb;
        out.fs = row->fs;
        out.text = "告示第1452号 " + row->kind + " " + row->species + (row->grade.empty() ? "" : " " + row->grade) + "（Fb " + num(row->fb, 1) + "・Fs " +
                   num(row->fs, 1) + " N/mm²）";
      } else if (c.fb > 0 && c.fs > 0) {
        out.known = true;
        out.fb = c.fb;
        out.fs = c.fs;
        out.text = "入力の値 Fb " + num(c.fb, 1) + "・Fs " + num(c.fs, 1) + " N/mm²（出典：" + c.source + "）";
      }
      if (out.known && c.e > 0) {
        out.e = c.e;
        out.eText = "ヤング係数 " + num(c.e, 0) + " N/mm²（出典：" + c.eSource + "）";
      }
    }
  return out;
}
}  // namespace

std::string beamTimberReport(const Document& document) {
  const auto given = beamTimberOf(document);
  std::set<std::string> inModel;
  for (const auto& o : document.objects())
    if (const std::string kind = attr(o, document, "kind"); beamRole(kind)) inModel.insert(kind);
  json roles = json::array();
  for (const auto& role : beamTimberRoles()) {
    json choice = nullptr;
    for (const auto& [k, c] : given)
      if (k == role) {
        choice = !c.row.empty() ? json{{"row", c.row}} : json{{"fb", c.fb}, {"fs", c.fs}, {"source", c.source}};
        if (c.e > 0) {
          choice["e"] = c.e;
          choice["e_source"] = c.eSource;
        }
      }
    const Timber t = timberFor(given, role);
    roles.push_back({{"role", role},
                     {"label", beamRoleName(role)},
                     {"in_model", role == "default" ? !inModel.empty() : inModel.count(role) > 0},
                     {"choice", choice},
                     {"from", !t.known ? "none" : t.role == role ? "given" : "default"},
                     {"fb", t.known ? json(t.fb) : json(nullptr)},
                     {"fs", t.known ? json(t.fs) : json(nullptr)},
                     {"e", t.e > 0 ? json(t.e) : json(nullptr)},
                     {"text", t.known ? t.text + (t.e > 0 ? "、" + t.eText : "、ヤング係数は未入力（たわみは出しません）")
                                      : "未入力（告示第1452号の行か、基準強度の値と出典を入れます）"}});
  }
  json table = json::array();
  for (const auto& r : timberStrengthRows())
    table.push_back({{"id", r.id}, {"kind", r.kind}, {"species", r.species}, {"grade", r.grade}, {"fb", r.fb}, {"fs", r.fs}});
  return json{{"roles", roles}, {"table", table}, {"basis", timberStrengthBasis()}}.dump();
}

std::string upperColumnBeamChecks(const Document& document) {
  const std::string notice = "参考値です（構造計算書ではありません）。梁を両側の支えで単純に支えた形で、長期（固定荷重＋積載荷重）だけを見ています";
  json assumptions = json::array({
      "柱の荷重：その階の屋根を、いちばん近い柱が受けると見なしました（屋根面 × 屋根の行 ＋ もや ＋ 天井）。小屋梁・桁の重さ、積雪（多雪区域）、太陽光パネルなどは入れていません",
      "梁の上の壁：梁の線の上に立つ壁の全部の高さ（軸組 150 N/㎡ ＋ 両面の仕上げ）。開口の分は引いていません",
      "床：梁の両側の、同じ向きの隣の梁までの半分ずつを等分布で載せました（床 ＋ 下の天井 ＋ 床ばり ＋ 積載）。吹抜け・階段の所も床として数えます（多め）",
      "梁から梁へは、柱と壁の分の反力だけを渡しました（床は、それぞれの梁が自分の幅で受けると見なす）",
      "梁は支えの間で単純に支えた形（両端ピン）。連続梁の効き、仕口・継手の欠き込みによる断面の欠損、柱脚のめり込み、横座屈、短期（地震・風・積雪）は見ていません",
      "曲げ σ＝M/Z（Z＝bh²/6）、せん断 τ＝1.5Q/(bh)：長方形の断面の式（材料力学）で、告示・令に式はありません",
  });
  const auto finish = [&](json rows, std::map<std::string, int>& counts) {
    return json{{"beams", std::move(rows)},
                {"counts", {{"within", counts["within"]}, {"over", counts["over"]}, {"not_evaluated", counts["not_evaluated"]}}},
                {"assumptions", assumptions},
                {"basis", timberStrengthBasis()},
                {"notice", notice}}
        .dump();
  };
  std::map<std::string, int> counts;
  const auto supports = construction::foundationSupports(document);
  const json report = supports ? json::parse(*supports, nullptr, false) : json();
  const json supportRows = report.is_object() ? report.value("rows", json::array()) : json::array();

  // The members, once.
  struct Piece {
    std::string id, kind;
    Box box;
    bool alongX;
  };
  std::vector<Piece> beams, columns, walls;
  std::map<std::string, std::string> wallType, names;
  for (const auto& o : document.objects()) {
    const std::string kind = attr(o, document, "kind");
    const bool column = kind == "column" || kind == "through_column";
    if (!column && !beamRole(kind) && kind != "wall") continue;
    auto b = boxOf(document, o);
    if (!b) continue;
    if (kind == "wall" && o.attributes.count("sill_skirt"))  // lane sillwall: a wall is measured from its foot
      if (const auto foot = Modeler::wallFootZ(document, o)) b->z0 = std::max(b->z0, *foot);
    const Piece p{o.id, kind, *b, b->x1 - b->x0 >= b->y1 - b->y0};
    names[o.id] = o.name;
    if (column) columns.push_back(p);
    else if (kind == "wall") {
      if (std::min(b->x1 - b->x0, b->y1 - b->y0) > 400) continue;  // not along x or y
      walls.push_back(p);
      wallType[o.id] = attr(o, document, "wall_type");
    } else beams.push_back(p);
  }
  const auto pieceOf = [&](const std::vector<Piece>& list, const std::string& id) -> const Piece* {
    for (const auto& p : list)
      if (p.id == id) return &p;
    return nullptr;
  };

  // The spans, from the ways down of the columns carried by beams.
  struct OnIt {
    std::string id;
    double at;
  };
  struct Span {
    std::string key, role;
    std::vector<std::string> pieces;
    bool alongX = true;
    double line = 0, from = 0, to = 0, top = 0;
    std::vector<OnIt> columns;
    std::string leftKey, rightKey;  // the spans its ends land on ("" : a column that goes straight down)
    double leftAt = 0, rightAt = 0;
  };
  std::map<std::string, Span> spans;
  std::vector<std::string> order;
  std::function<std::string(const json&)> add = [&](const json& node) -> std::string {
    if (!node.is_object()) return {};
    char key[160];
    std::snprintf(key, sizeof key, "%s/%.0f/%.0f/%.0f/%.0f", node.value("axis", std::string("x")).c_str(), node.value("line_mm", 0.0),
                  node.value("from_mm", 0.0), node.value("to_mm", 0.0), node.value("top_mm", 0.0));
    if (!spans.count(key)) {
      Span s;
      s.key = key;
      s.role = node.value("role", std::string());
      const json pieces = node.value("beams", json::array());
      for (const auto& id : pieces) s.pieces.push_back(id.get<std::string>());
      s.alongX = node.value("axis", std::string("x")) == "x";
      s.line = node.value("line_mm", 0.0);
      s.from = node.value("from_mm", 0.0);
      s.to = node.value("to_mm", 0.0);
      s.top = node.value("top_mm", 0.0);
      spans[key] = s;
      order.push_back(key);
      const json left = node.value("left", json()), right = node.value("right", json());
      const std::string l = add(left), r = add(right);
      spans[key].leftKey = l;
      spans[key].rightKey = r;
      if (left.is_object()) spans[key].leftAt = left.value("at_mm", 0.0);
      if (right.is_object()) spans[key].rightAt = right.value("at_mm", 0.0);
    }
    return key;
  };
  std::vector<std::string> carried;  // the columns on beams
  for (const auto& row : supportRows) {
    if (row.value("status", std::string()) != "on_beam" || !row.contains("beam_span") || !row.at("beam_span").is_object()) continue;
    const json node = row.at("beam_span");
    const std::string key = add(node);
    const std::string id = row.value("id", std::string());
    // The first span is the one under the column's foot, unless the way went down a column first (then that column's).
    const Piece* column = pieceOf(columns, id);
    const double at = node.value("at_mm", 0.0);
    if (column && std::abs((spans[key].alongX ? column->box.cx() : column->box.cy()) - at) <= 60 &&
        column->box.z0 >= spans[key].top - 60 && column->box.z0 <= spans[key].top + 700) {  // on it, or on a beam lying on it
      spans[key].columns.push_back({id, at});
      carried.push_back(id);
    }
  }
  if (order.empty()) return finish(json::array(), counts);

  // The roof over each column: every cell of the roofs' plan goes to the nearest column that reaches that roof.
  struct Share {
    double surfaceM2 = 0, ceilingM2 = 0, n = 0;
    std::set<std::string> missing;
  };
  std::map<std::string, Share> shares;
  const LoadValue ceiling = loadValueFor(document, "ceiling");
  bool anyRoof = false;
  std::vector<std::string> purlinReadings;  // lane loads1
  for (const auto& roof : construction::roofsToFit(document, gp_Trsf())) {
    std::vector<const Piece*> under;
    for (const auto& c : columns)
      if (c.box.z1 >= roof.bearing - 600 && c.box.z0 < roof.bearing - 600) under.push_back(&c);
    if (under.empty()) continue;
    anyRoof = true;
    const Object* o = document.find(roof.id);
    const std::string key = "roof:" + (o ? attr(*o, document, "roof_type") : std::string());
    const LoadValue roofing = loadValueFor(document, key);
    const auto [purlins, widest] = roofPurlinSupports(document, roof);
    // Lane loads1: the table's purlin rows stop at 4 m. A longer span is READ as the last row (the 4 m row), told in the
    // assumptions (the purlin's own weight is the small part of a roof's load; the span itself is NOB-02's to judge).
    const LoadRow* purlin = purlins == 0 ? nullptr : loadTableRow(widest <= 2000 + 1 ? "purlin_2m" : "purlin_4m");
    if (purlins > 0 && widest > 4000 + 1)
      purlinReadings.push_back("屋根「" + roof.name + "」のもや：支点間が " + num(widest, 0) + " mm で、令第84条の表（4 m 以下まで）に行が無いので、4 m 以下の行（100 N/㎡）で読み替えました（要確認。支点間を 4 m 以下にするか、もやの重さを実況で入れます）");
    std::string lack;
    if (!roofing.known) lack = "屋根「" + roof.name + "」の重さ：" + loadPartLabel(key) + " に当たる令第84条の行が決まっていません";
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
    for (const auto& plane : roof.planes)
      for (const auto& face : plane.faces)
        for (const auto& loop : face)
          for (const auto& p : loop) {
            x0 = std::min(x0, p.x);
            x1 = std::max(x1, p.x);
            y0 = std::min(y0, p.y);
            y1 = std::max(y1, p.y);
          }
    const double cell = 100;
    for (double x = x0 + cell / 2; x < x1; x += cell)
      for (double y = y0 + cell / 2; y < y1; y += cell) {
        const int plane = roof.planeAt(x, y);
        if (plane < 0) continue;
        const Piece* nearest = nullptr;
        double best = 1e300;
        for (const auto* c : under) {
          const double d = (c->box.cx() - x) * (c->box.cx() - x) + (c->box.cy() - y) * (c->box.cy() - y);
          if (d < best) {
            best = d;
            nearest = c;
          }
        }
        Share& s = shares[nearest->id];
        const double slope = roof.planes[static_cast<std::size_t>(plane)].slope();
        const double surface = cell * cell / 1e6 * std::sqrt(1 + slope * slope);
        s.surfaceM2 += surface;
        if (!lack.empty()) s.missing.insert(lack);
        else s.n += surface * (roofing.value + (purlin ? purlin->value : 0));
        if (inside(roof.outline, x, y)) {
          s.ceilingM2 += cell * cell / 1e6;
          if (ceiling.known) s.n += cell * cell / 1e6 * ceiling.value;
          else s.missing.insert("天井の重さ：天井に当たる令第84条の行が決まっていません（せっこうボード張の行は表にありません）");
        }
      }
  }
  struct ColumnLoad {
    bool known = false;
    double n = 0;
    std::string text;
    std::vector<std::string> missing;
  };
  std::map<std::string, ColumnLoad> columnLoads;
  for (const auto& id : carried) {
    ColumnLoad load;
    const Piece* c = pieceOf(columns, id);
    bool storeyAbove = false;
    for (const auto& other : columns) storeyAbove = storeyAbove || other.box.z0 > c->box.z1 - 1;
    const auto it = shares.find(id);
    if (storeyAbove) load.missing.push_back("この柱の階の上に、さらに階があります（上の階の床の荷重の拾い方は未対応です）");
    else if (!anyRoof || it == shares.end())
      load.missing.push_back("この柱の上の屋根が読めません（屋根ツールで描いた屋根が、柱の頭の高さに見つかりません）");
    else if (!it->second.missing.empty()) load.missing.assign(it->second.missing.begin(), it->second.missing.end());
    else {
      load.known = true;
      load.n = it->second.n;
      load.text = "屋根面 " + num(it->second.surfaceM2, 2) + "㎡・天井 " + num(it->second.ceilingM2, 2) + "㎡ ＝ " + num(load.n / 1000, 2) + " kN";
    }
    columnLoads[id] = load;
  }

  // Each span's loads.
  const auto timber = beamTimberOf(document);
  const LoadValue floorGiven = loadValueFor(document, "floor"), live = loadValueFor(document, "floor_live");
  LoadValue floor = floorGiven;
  if (!floor.known) {
    const auto* row = loadTableRow("floor_tatami");
    floor.known = true;
    floor.value = row->value;
    floor.text = "令第84条 " + row->part + " " + row->name + " " + num(row->value, 0) + " N/㎡";
    assumptions.push_back("床の仕上げを選んでいないので、木造の床の行の大きい方（畳敷 340 N/㎡）で見ました（構造・材料の入力 › 荷重 の「1階の床」と同じ入力）");
  }
  // Lane loads1: the parts the table does not name (化粧スレート・サイディング・せっこうボード・天井) are READ as the nearest row
  // (Loads.cpp readingRow): told here, and in the result's "readings", so that nobody takes them for the table's own word.
  json readings = json::array();
  for (const auto& part : json::parse(loadInputsReport(document)).value("parts", json::array()))
    if (part.value("from", std::string()) == "reading") readings.push_back({{"key", part.value("key", std::string())}, {"label", part.value("label", std::string())}, {"text", part.value("text", std::string())}});
  for (const auto& t : purlinReadings) assumptions.push_back(t);
  if (!readings.empty()) {
    std::string list;
    for (const auto& r : readings) list += (list.empty() ? "" : "、") + r.at("label").get<std::string>();
    assumptions.push_back("表に行が無い物は、いちばん近い行で読み替えました（要確認。構造・材料の入力 › 荷重 で行を選ぶか、製品の値と出典を入れると置き換わります）：" + list);
  }
  // たわみ: 告示第1459号 第二 一 lets the live load be 令第85条の表 (は) (住宅の居室 600 N/㎡); a value of the person's own
  // (the real state) is used as it is.
  const double deflectionLive = live.from == "given" ? live.value : 600;
  assumptions.push_back(live.from == "given" ? "積載荷重は入力の値を、応力にもたわみにも使いました"
                                             : "積載荷重：応力は令第85条の表（一）（い）1,800 N/㎡（大ばりと読めば（ろ）1,300 N/㎡ を使える所を、多めに）、"
                                               "たわみは告示第1459号 第二 一 により（は）600 N/㎡");
  struct Worked {
    bool done = false, known = false;
    Loads carried, floorDead, live;  // positions from the span's start
    double columnsN = 0, wallsN = 0, passedN = 0, floorN = 0, liveN = 0, width = 0;
    std::vector<std::string> missing;
    json columnRows = json::array();
    std::string floorText;
    const LoadRow* beamRow = nullptr;
  };
  std::map<std::string, Worked> worked;
  std::set<std::string> visiting;
  std::function<Worked&(const std::string&)> work = [&](const std::string& key) -> Worked& {
    Worked& w = worked[key];
    if (w.done || visiting.count(key)) return w;
    visiting.insert(key);
    const Span& s = spans[key];
    const double L = s.to - s.from;
    for (const auto& on : s.columns) {
      const ColumnLoad& load = columnLoads[on.id];
      w.columnRows.push_back({{"id", on.id}, {"name", names[on.id]}, {"at_mm", on.at - s.from},
                              {"load_kn", load.known ? json(std::round(load.n) / 1000) : json(nullptr)}, {"text", load.text}});
      if (!load.known) {
        for (const auto& m : load.missing)
          if (std::find(w.missing.begin(), w.missing.end(), m) == w.missing.end()) w.missing.push_back(m);
        continue;
      }
      w.carried.emplace_back(on.at - s.from, load.n);
      w.columnsN += load.n;
    }
    // The walls standing on its line.
    for (const auto& wall : walls) {
      if (wall.alongX != s.alongX || std::abs((s.alongX ? wall.box.cy() : wall.box.cx()) - s.line) > 100 || wall.box.z0 < s.top - 300 || wall.box.z0 > s.top + 300)
        continue;
      const double a = std::max(s.from, s.alongX ? wall.box.x0 : wall.box.y0), b = std::min(s.to, s.alongX ? wall.box.x1 : wall.box.y1);
      if (b - a <= 1) continue;
      const std::string type = wallType[wall.id];
      const LoadValue out = loadValueFor(document, "wall_out:" + type), in = loadValueFor(document, "wall_in:" + type);
      for (const auto& [side, v] : {std::pair<std::string, const LoadValue*>{"wall_out:", &out}, {"wall_in:", &in}})
        if (!v->known) {
          const std::string m = "梁の上の壁の重さ：" + loadPartLabel(side + type) + " に当たる令第84条の行が決まっていません";
          if (std::find(w.missing.begin(), w.missing.end(), m) == w.missing.end()) w.missing.push_back(m);
        }
      if (!out.known || !in.known) continue;
      const double perMm = (150 + out.value + in.value) * (wall.box.z1 - wall.box.z0) / 1e6;  // N/mm
      uniform(w.carried, a - s.from, b - s.from, perMm, L);
      w.wallsN += perMm * (b - a);
    }
    // What the spans it carries hand down.
    for (const auto& otherKey : order) {
      const Span& other = spans[otherKey];
      for (const bool left : {true, false}) {
        if ((left ? other.leftKey : other.rightKey) != key) continue;
        const Worked& child = work(otherKey);
        if (!child.done || !child.known) {
          const std::string m = "この梁に載る梁の荷重が出せません";
          if (std::find(w.missing.begin(), w.missing.end(), m) == w.missing.end()) w.missing.push_back(m);
          continue;
        }
        const Forces f = forces(child.carried, other.to - other.from);
        const double reaction = left ? f.left : f.right, at = (left ? other.leftAt : other.rightAt) - s.from;
        if (reaction <= 0) continue;
        w.carried.emplace_back(std::clamp(at, 0.0, L), reaction);
        w.passedN += reaction;
      }
    }
    // The floor on both sides (a beam of the floor only).
    if (floorRole(s.role)) {
      // The lines of beams running the same way beside it (a line may be cut into pieces: their lengths beside the
      // span are summed): the nearest on each side that runs beside at least half the span.
      std::map<long long, double> beside;
      for (const auto& other : beams) {
        if (!floorRole(other.kind) || other.alongX != s.alongX || std::abs(other.box.z1 - s.top) > 200) continue;
        const double a = std::max(s.from, s.alongX ? other.box.x0 : other.box.y0), b = std::min(s.to, s.alongX ? other.box.x1 : other.box.y1);
        if (b - a > 1) beside[std::llround(s.alongX ? other.box.cy() : other.box.cx())] += b - a;
      }
      double below = -1e300, above = 1e300;
      for (const auto& [line, length] : beside) {
        const double c = static_cast<double>(line);
        if (length < L / 2) continue;
        if (c < s.line - 1) below = std::max(below, c);
        if (c > s.line + 1) above = std::min(above, c);
      }
      w.width = (below > -1e299 ? (s.line - below) / 2 : 0) + (above < 1e299 ? (above - s.line) / 2 : 0);
      w.beamRow = loadTableRow(L <= 4000 + 1 ? "floor_beam_4m" : L <= 6000 + 1 ? "floor_beam_6m" : L <= 8000 + 1 ? "floor_beam_8m" : "");
      if (!w.beamRow) w.missing.push_back("支えの間が " + num(L, 0) + " mm で、令第84条の床ばりの行（8 m 以下まで）にありません");
      if (!live.known) w.missing.push_back("床の積載荷重が未入力です");
      if (w.width > 0 && !ceiling.known) {
        const std::string m = "天井の重さ：天井に当たる令第84条の行が決まっていません（せっこうボード張の行は表にありません）";
        if (std::find(w.missing.begin(), w.missing.end(), m) == w.missing.end()) w.missing.push_back(m);
      }
      if (w.beamRow && live.known && (w.width <= 0 || ceiling.known)) {
        const double dead = floor.value + (w.width > 0 ? ceiling.value : 0) + w.beamRow->value;
        uniform(w.floorDead, 0, L, dead * w.width / 1e6, L);
        uniform(w.live, 0, L, 1.0 * w.width / 1e6, L);  // per 1 N/m2: scaled where used
        w.floorN = dead * w.width / 1e6 * L;
        w.liveN = live.value * w.width / 1e6 * L;
        w.floorText = w.width > 0 ? "床の幅 " + num(w.width, 0) + " mm ×（床 " + num(floor.value, 0) + " ＋ 天井 " + num(ceiling.value, 0) + " ＋ 床ばり " +
                                        num(w.beamRow->value, 0) + " ＋ 積載 " + num(live.value, 0) + " N/㎡）"
                                  : std::string("同じ向きの隣の梁が見つからないので、床は載せていません");
      }
    }
    w.known = w.missing.empty();
    w.done = true;
    visiting.erase(key);
    return w;
  };

  json rows = json::array();
  for (const auto& key : order) {
    const Span& s = spans[key];
    const Worked& w = work(key);
    const double L = s.to - s.from;
    const std::string name = beamRoleName(s.role);
    json row = {{"id", s.pieces.empty() ? std::string() : s.pieces.front()}, {"beams", s.pieces}, {"role", s.role}, {"name", name},
                {"status", "not_evaluated"}, {"reason", ""}, {"missing", json::array()}, {"span_mm", L}, {"section", nullptr},
                {"columns", w.columnRows}, {"loads", nullptr}, {"bending", nullptr}, {"shear", nullptr}, {"deflection", nullptr}, {"text", ""}};
    // The section: the smallest of the pieces.
    double width = 0, depth = 0;
    bool differ = false;
    for (const auto& id : s.pieces)
      if (const Piece* p = pieceOf(beams, id)) {
        // (the box has a hair of slack around the shape)
        const double b = std::round((s.alongX ? p->box.y1 - p->box.y0 : p->box.x1 - p->box.x0) * 100) / 100, h = std::round((p->box.z1 - p->box.z0) * 100) / 100;
        if (width > 0 && (std::abs(b - width) > 0.5 || std::abs(h - depth) > 0.5)) differ = true;
        if (width <= 0 || b * h * h < width * depth * depth) {
          width = b;
          depth = h;
        }
      }
    const std::string head = name + (width > 0 ? " " + num(width, 0) + "×" + num(depth, 0) : std::string()) + "（支えの間 " + num(L, 0) + " mm）";
    if (width > 0) row["section"] = {{"width_mm", width}, {"depth_mm", depth}, {"smallest_of_pieces", differ}};
    std::vector<std::string> missing = w.missing;
    if (width <= 0 || L <= 1) missing.push_back("梁の断面・支えの間が読めません");
    const Timber t = timberFor(timber, s.role);
    if (!t.known)
      missing.push_back("梁の材（樹種・等級）が入っていません。申請 › 構造・材料の入力 › 梁の材 で、告示第1452号の行か、基準強度の値と出典を入れます（AI では set_beam_timber）");
    if (!missing.empty()) {
      row["missing"] = missing;
      std::string why;
      for (const auto& m : missing) why += (why.empty() ? "" : "／") + m;
      row["reason"] = why;
      row["text"] = head + "：未評価（" + why + "）";
      ++counts["not_evaluated"];
      rows.push_back(row);
      continue;
    }
    Loads stress = w.carried, sag = w.carried;
    stress.insert(stress.end(), w.floorDead.begin(), w.floorDead.end());
    sag.insert(sag.end(), w.floorDead.begin(), w.floorDead.end());
    for (const auto& [x, perUnit] : w.live) {
      stress.emplace_back(x, perUnit * live.value);
      sag.emplace_back(x, perUnit * deflectionLive);
    }
    const Forces f = forces(stress, L);
    const double Z = width * depth * depth / 6, A = width * depth, I = width * depth * depth * depth / 12;
    const double sigma = f.moment / Z, tau = 1.5 * std::max(f.left, f.right) / A;
    const double fb = 1.1 * t.fb / 3, fs = 1.1 * t.fs / 3;
    row["loads"] = {{"columns_kn", std::round(w.columnsN) / 1000}, {"walls_kn", std::round(w.wallsN) / 1000},
                    {"from_beams_kn", std::round(w.passedN) / 1000}, {"floor_dead_kn", std::round(w.floorN) / 1000},
                    {"live_kn", std::round(w.liveN) / 1000}, {"floor_width_mm", w.width}, {"floor_text", w.floorText}};
    row["timber"] = t.text;
    row["bending"] = {{"m_knm", std::round(f.moment / 1e4) / 100}, {"stress", std::round(sigma * 100) / 100},
                      {"allowable", std::round(fb * 100) / 100}, {"ratio", std::round(sigma / fb * 100) / 100}};
    row["shear"] = {{"q_kn", std::round(std::max(f.left, f.right) / 10) / 100}, {"stress", std::round(tau * 100) / 100},
                    {"allowable", std::round(fs * 100) / 100}, {"ratio", std::round(tau / fs * 100) / 100}};
    const bool bendingOk = sigma <= fb + 1e-9, shearOk = tau <= fs + 1e-9;
    // たわみ (告示第1459号).
    json sagRow = {{"status", "not_applicable"}, {"text", "たわみ：告示第1459号の表は「床面に用いるはり」に限るので、" + name + "は対象外"}};
    bool sagOver = false, sagOpen = false;
    if (floorRole(s.role)) {
      if (depth / L > 1.0 / 12 + 1e-12) {
        sagRow = {{"status", "not_needed"}, {"d_over_l", depth / L},
                  {"text", "たわみ：D/l ＝ " + num(depth, 0) + "/" + num(L, 0) + " ＞ 1/12 なので、告示第1459号 第一 により検証は要りません"}};
      } else if (t.e <= 0) {
        sagOpen = true;
        sagRow = {{"status", "not_evaluated"}, {"d_over_l", depth / L},
                  {"text", "たわみ：未評価（D/l ＝ 1/" + num(L / depth, 1) + " ≦ 1/12 で検証が要りますが、ヤング係数が入っていません。令・告示第1452号に値は無いので、"
                           "構造・材料の入力 › 梁の材 に値と出典を入れます）"}};
      } else {
        const double delta = deflection(sag, L, t.e * I), ratio = delta * 2 / L;
        sagOver = ratio > 1.0 / 250 + 1e-12;
        sagRow = {{"status", sagOver ? "over" : "within"}, {"d_over_l", depth / L}, {"delta_mm", std::round(delta * 100) / 100},
                  {"ratio_denominator", ratio > 0 ? std::round(1 / ratio) : 0}, {"e_n_mm2", t.e},
                  {"text", "たわみ " + num(delta, 1) + " mm × 変形増大係数 2 ÷ " + num(L, 0) + " ＝ 1/" + (ratio > 0 ? num(1 / ratio, 0) : std::string("∞")) +
                           (sagOver ? " ＞ " : " ≦ ") + "1/250（" + t.eText + "）"}};
      }
    }
    row["deflection"] = sagRow;
    const bool over = !bendingOk || !shearOk || sagOver;
    const std::string status = over ? "over" : sagOpen ? "not_evaluated" : "within";
    row["status"] = status;
    if (!over && sagOpen) row["reason"] = "たわみ：ヤング係数が入っていません";
    std::string loadsText;
    const auto part = [&](const std::string& what, double n) {
      if (n > 0) loadsText += (loadsText.empty() ? "" : " ＋ ") + what + " " + num(n / 1000, 2);
    };
    part("柱 " + std::to_string(s.columns.size()) + " 本", w.columnsN);
    part("壁", w.wallsN);
    part("載る梁から", w.passedN);
    part("床", w.floorN);
    part("積載", w.liveN);
    row["text"] = head + "：" + (loadsText.empty() ? std::string("荷重 0") : loadsText + " kN") + "。曲げ " + num(sigma, 2) + (bendingOk ? " ≦ " : " ＞ ") + num(fb, 2) +
                  " N/mm²（" + num(sigma / fb * 100, 0) + "%）、せん断 " + num(tau, 2) + (shearOk ? " ≦ " : " ＞ ") + num(fs, 2) + " N/mm²（" +
                  num(tau / fs * 100, 0) + "%）、" + sagRow.at("text").get<std::string>() + "。材：" + t.text +
                  (differ ? "。断面の違う梁が続くので、小さい方で見ました" : "");
    // Lane loads1: an NG ends with a way out (never a bare 「over」): the depth that would carry it (a rectangle's formulas, the
    // same width), or a shorter span, or a stronger timber. The size is for the bending and the shear; the たわみ needs E.
    if (over) {
      const double needBend = std::sqrt(6 * f.moment / (width * fb)), needShear = 1.5 * std::max(f.left, f.right) / (width * fs);
      const double need = std::ceil(std::max(needBend, needShear) / 30.0) * 30.0;  // to the next 30 mm
      std::string fix;
      if (!bendingOk || !shearOk)
        fix = "直し方：せいを " + num(need, 0) + " mm 以上にする（幅 " + num(width, 0) + " mm のまま。いまは " + num(depth, 0) + " mm）、または支えの間 " +
              num(L, 0) + " mm の途中に柱・梁を足して短くする、または基準強度の高い材を梁の材で選ぶ";
      else
        fix = "直し方：せいを上げる、または支えの間を短くする、またはヤング係数の高い材を梁の材で選ぶ";
      row["fix"] = fix;
      row["text"] = row["text"].get<std::string>() + "。" + fix;
    }
    ++counts[status];
    rows.push_back(row);
  }
  return finish(std::move(rows), counts);
}

}  // namespace sbr::doc
