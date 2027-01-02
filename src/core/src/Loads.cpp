// Lane loads: see sbr/doc/Loads.h.
#include "sbr/doc/Loads.h"
#include "sbr/FrameLine.h"  // lane outerface1: by the line a timber belongs to

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <optional>
#include <set>
#include <tuple>

#include <BRepAdaptor_Curve.hxx>
#include <Bnd_Box.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <nlohmann/json.hpp>

#include "sbr/ConstructionFrame.h"
#include "sbr/ConstructionRoofFit.h"
#include "sbr/RoofTypes.h"
#include "sbr/WallTypes.h"
#include "sbr/doc/BeamCheck.h"  // lane loadsets1
#include "sbr/doc/Modeler.h"
#include "sbr/geom/Measure.h"
#include "sbr/geom/Stair.h"
#include "sbr/doc/UndrawnWalls.h"  // lane gable2

namespace sbr::doc {
namespace {
using nlohmann::json;

std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
std::string num(double v, int decimals) {
  char text[64];
  std::snprintf(text, sizeof text, "%.*f", decimals, v);
  std::string s = text;
  // thousands separators in the whole part
  const std::size_t dot = s.find('.');
  std::size_t end = dot == std::string::npos ? s.size() : dot;
  const std::size_t start = !s.empty() && s[0] == '-' ? 1 : 0;
  for (std::size_t i = end; i > start + 3; i -= 3) s.insert(i - 3, ",");
  return s;
}
// The group of rows a key chooses from.
std::string groupOf(const std::string& key) {
  if (key.rfind("roof:", 0) == 0) return "roof";
  if (key.rfind("wall_out:", 0) == 0 || key.rfind("wall_in:", 0) == 0) return "wall_finish";
  if (key == "ceiling") return "ceiling";
  if (key == "floor" || key == "floor_upper") return "floor";  // lane lw1: floor_upper, the floors above the 1st
  if (key == "floor_live") return "live";
  if (key == "floor_live_seismic") return "live_seismic";  // lane lw1: 令第85条 (は) 地震力を計算する場合
  if (key == "purlin") return "purlin";                      // lane lw1: the もや, chosen instead of read by its spacing
  if (key == "floor_beam_upper") return "floor_beam";        // lane lw1: the 床ばり, chosen instead of read by the span
  return "";
}
// The row a part takes when the person has not chosen: only where the table's words name what the model has.
// - 粘土瓦 桟瓦葺き (瓦桟木, no ふき土): 瓦ぶき・ふき土がない場合.
// - 金属板 (立平葺き・横葺き): 薄鉄板ぶき, read as a steel sheet roofing (told in the text: another metal is the
//   person's to change).
// - ラスモルタル: 鉄網モルタル塗.
// - the floor's live load: 令第85条 (一)(い).
// Nothing else is taken for granted here. (化粧スレート, サイディング, せっこうボード and the ceiling have no row of their own: they stay
// 未評価, see readingRow() below.)
std::string defaultRow(const std::string& key) {
  if (key == "roof:clay_tile") return "roof_tile";
  if (key == "roof:metal_standing_seam" || key == "roof:metal_horizontal") return "roof_thin_steel";
  if (key == "wall_out:exterior_lath_mortar" || key == "wall_out:exterior_lath_mortar_direct") return "wall_lath_mortar";
  if (key == "floor_live") return "live_dwelling_floor";
  if (key == "floor_live_seismic") return "live_dwelling_seismic";  // lane lw1: a dwelling's rooms, (は)
  return "";
}
// Lane loads1 had READ a part whose material the table does not name by itself as the row whose words are nearest to it
// (the owner stopped it on 2026-12-21, see readingRow). What it had read, for the record:
// - 化粧スレート葺き: no row of its own; the table's 「厚形スレートぶき」 (the row with スレート in its name; thicker, so the
//   heavier reading).
// - 窯業系・金属サイディング（外壁の外側）、石膏ボード（壁の内側・内壁）: 「下見板張、羽目板張又は繊維板張」 (a board-like finish).
// - 天井（せっこうボード張など、板状の天井）: 「繊維板張、打上げ板張、合板張又は金属板張」. しっくい・モルタル塗りなどの時は行を選ぶ。
struct Reading {
  std::string row, note;
};
std::optional<Reading> readingRow(const std::string&) {
  // Owner 2026-12-21 (docs/406 その 13): 「読み替えはやめて未評価に戻して」. A part the table does not name by itself
  // (化粧スレート・サイディング・せっこうボード・板状の天井) is not read as another row: it stays 未評価 with the missing row named,
  // until a person picks a row or enters a value with its source. (Lane loads1 had read them as the nearest row.)
  return std::nullopt;
}
std::string defaultNote(const std::string& key) {
  if (key == "roof:metal_standing_seam" || key == "roof:metal_horizontal")
    return "金属板を鋼板（薄鉄板）と読みました。アルミ・銅などの時は値と出典を入れます";
  if (key.rfind("wall_out:exterior_lath_mortar", 0) == 0) return "ラスモルタルを鉄網モルタル塗と読みました";
  return "";
}
std::string labelOf(const std::string& key) {
  const auto name = [&](const std::string& prefix) { return key.substr(prefix.size()); };
  if (key.rfind("roof:", 0) == 0) {
    const std::string id = name("roof:");
    if (id.empty()) return "屋根（屋根の構成が入っていない屋根）";
    const auto* type = construction::roofType(id);
    return "屋根「" + (type ? type->name : id) + "」";
  }
  for (const auto& [prefix, side] : {std::pair<std::string, std::string>{"wall_out:", "外側の仕上げ"}, {"wall_in:", "内側の仕上げ"}})
    if (key.rfind(prefix, 0) == 0) {
      const std::string id = name(prefix);
      if (id.empty()) return "壁（壁の種類が入っていない壁）の" + side;
      const auto type = construction::wallType(id);
      const bool interior = type && !type->exterior;
      return "壁「" + (type ? type->name : id) + "」の" + (interior ? (prefix == "wall_out:" ? "片面の仕上げ" : "もう片面の仕上げ") : side);
    }
  if (key == "ceiling") return "天井";
  if (key == "floor") return "1階の床（木造の床）";
  if (key == "floor_upper") return "2階より上の床（木造の床）";
  if (key == "floor_live_seismic") return "床の積載荷重（地震力を計算する場合）";
  if (key == "purlin") return "木造のもや（選ぶ時だけ。選ばなければ支点間の距離で行を読む）";
  if (key == "floor_beam_upper") return "2階より上の床の床ばり（選ぶ時だけ。選ばなければ張り間で行を読む）";
  if (key == "floor_live") return "床の積載荷重";
  return key;
}
struct Value {
  bool known = false;
  double value = 0.0;  // N/m2
  std::string from;    // given | default | none
  std::string text;    // how it reads
  LoadChoice choice;
};
// `withReading`: false where a reading must not stand in for a value: the lean-to's weight goes into the 四分割の必要壁量 (a
// judgement of 昭和56年建設省告示第1100号), so it takes only the table's own rows, a default the table's words name, or the
// person's value (lane loads1: the readings are for the reference check of the beams, not for the wall quantity).
Value valueOf(const std::vector<std::pair<std::string, LoadChoice>>& given, const std::string& key, bool withReading = true) {
  Value out;
  out.from = "none";
  const auto rowText = [](const LoadRow& r) {
    if (!r.source.empty()) return r.name + " " + num(r.value, 0) + " N/㎡（選んだ荷重の組。出典：" + r.source + "）";  // lane loadsets1
    return (r.group == "live" || r.group == "live_seismic" ? "令第85条 " : "令第84条 ") + r.part + " " + r.name + " " + num(r.value, 0) + " N/㎡";
  };
  for (const auto& [k, c] : given)
    if (k == key) {
      out.choice = c;
      out.from = "given";
      if (!c.row.empty()) {
        if (const auto* r = loadTableRow(c.row)) {
          out.known = true;
          out.value = r->value;
          out.text = rowText(*r);
        }
      } else if (c.value >= 0) {
        out.known = true;
        out.value = c.value;
        out.text = num(c.value, 0) + " N/㎡（入力の値。出典：" + c.source + "）";
      }
      return out;
    }
  if (const std::string id = defaultRow(key); !id.empty()) {
    const auto* r = loadTableRow(id);
    out.known = true;
    out.value = r->value;
    out.from = "default";
    out.choice.row = id;
    out.text = rowText(*r);
    if (const std::string note = defaultNote(key); !note.empty()) out.text += "（" + note + "）";
    return out;
  }
  if (const auto reading = withReading ? readingRow(key) : std::nullopt) {
    const auto* r = loadTableRow(reading->row);
    out.known = true;
    out.value = r->value;
    out.from = "reading";
    out.choice.row = reading->row;
    out.text = rowText(*r) + "（読み替え・要確認：" + reading->note + "）";
  }
  return out;
}
struct Box {
  double x0, y0, z0, x1, y1, z1;
  double cx() const { return (x0 + x1) / 2; }
  double cy() const { return (y0 + y1) / 2; }
};
std::optional<Box> boxOf(const Document& d, const Object& o) {
  if (o.shape.IsNull()) return std::nullopt;
  const Bnd_Box b = construction::lineBounds(d, o);
  if (b.IsVoid()) return std::nullopt;
  Box out{};
  b.Get(out.x0, out.y0, out.z0, out.x1, out.y1, out.z1);
  return out;
}
// The area of a plan polygon inside a rectangle (the polygon cut by the rectangle's four sides in turn).
double areaInside(std::vector<std::pair<double, double>> p, const std::array<double, 4>& r) {
  const auto cut = [&](int axis, double at, bool keepGreater) {
    std::vector<std::pair<double, double>> out;
    for (std::size_t i = 0; i < p.size(); ++i) {
      const auto a = p[i], b = p[(i + 1) % p.size()];
      const double va = axis == 0 ? a.first : a.second, vb = axis == 0 ? b.first : b.second;
      const bool ina = keepGreater ? va >= at : va <= at, inb = keepGreater ? vb >= at : vb <= at;
      if (ina) out.push_back(a);
      if (ina != inb) {
        const double t = (at - va) / (vb - va);
        out.emplace_back(a.first + t * (b.first - a.first), a.second + t * (b.second - a.second));
      }
    }
    p = std::move(out);
  };
  cut(0, r[0], true);
  cut(0, r[1], false);
  cut(1, r[2], true);
  cut(1, r[3], false);
  double area = 0;
  for (std::size_t i = 0; i < p.size(); ++i) {
    const auto a = p[i], b = p[(i + 1) % p.size()];
    area += a.first * b.second - b.first * a.second;
  }
  return std::abs(area) / 2;
}
}  // namespace

LoadValue loadValueFor(const Document& document, const std::string& key) {
  const Value v = valueOf(loadInputsOf(document), key);
  return {v.known, v.value, v.from, v.text};
}
std::string loadPartLabel(const std::string& key) { return labelOf(key); }

std::pair<int, double> roofPurlinSupports(const Document& document, const construction::RoofFit& roof) {
  std::vector<Box> purlinBoxes, postBoxes;
  for (const auto& m : document.objects()) {
    const std::string kind = attr(m, "kind");
    // lane nobori7 (nobori5 §4 B'6): a column under it (棟持ち柱, raised to a 登り梁 zone's 棟木) is a support too, as
    // check_frame NOB-02 counts them
    const bool post = kind == "roof_post" || kind == "column" || kind == "through_column";
    if (kind != "purlin" && kind != "ridge" && !post) continue;  // (one put there by hand too: lane wronganswer1)
    if (const auto b = boxOf(document, m)) (post ? postBoxes : purlinBoxes).push_back(*b);
  }
  double widest = 0;
  int purlins = 0;
  for (const Box& box : purlinBoxes) {
    const Box* b = &box;
    if (roof.planeAt(b->cx(), b->cy()) < 0 || b->z1 < roof.bearing - 200) continue;
    ++purlins;
    const bool alongX = b->x1 - b->x0 >= b->y1 - b->y0;
    std::vector<double> at{alongX ? b->x0 : b->y0, alongX ? b->x1 : b->y1};
    for (const Box& post : postBoxes) {
      const Box* q = &post;
      if (q->cx() < b->x0 - 10 || q->cx() > b->x1 + 10 || q->cy() < b->y0 - 10 || q->cy() > b->y1 + 10) continue;
      if (q->z1 < b->z0 - 10 || q->z0 > b->z0 + 10) continue;  // its head under the member's underside (lane nobori7)
      at.push_back(alongX ? q->cx() : q->cy());
    }
    std::sort(at.begin(), at.end());
    for (std::size_t i = 1; i < at.size(); ++i) widest = std::max(widest, at[i] - at[i - 1]);
  }
  return {purlins, widest};
}

const std::vector<LoadRow>& loadTableRows() {
  // 建築基準法施行令 第84条の表 (the rows for timber buildings) and 第85条第1項の表 (一)(い). Read from the e-Gov
  // 法令 API (https://laws.e-gov.go.jp/api/2/law_data/325CO0000000338?elm=MainProvision-Article_84 and
  // .../api/1/articles;lawId=325CO0000000338;article=85), revision 325CO0000000338_20261101_508CO0000000284 (令和8年
  // 政令第284号, in force 2026-11-01), on 2026-12-04. The rows of コンクリート造 (floor and wall finishes) are left out.
  static const std::string tool = "大阪府内建築行政連絡協議会「壁量等手計算支援ツール（大連協版）」Ver.1.01（2026-09-03）荷重表 ", toolUrl = "https://www.cac-osaka.jp/information/2026/09/03-110154.html";
  static const std::string howtec = "日本住宅・木材技術センター「壁量等の基準（令和7年施行）に対応した表計算ツール」ver1.2 解説 ", howtecUrl = "https://www.howtec.or.jp/publics/index/411/";
  static const std::vector<LoadRow> rows = {
      {"roof_tile", "roof", "屋根", "瓦ぶき（ふき土がない場合）", 640, "屋根面", "下地及びたるきを含み、もやを含まない。"},
      {"roof_tile_earth", "roof", "屋根", "瓦ぶき（ふき土がある場合）", 980, "屋根面", "下地及びたるきを含み、もやを含まない。"},
      {"roof_corrugated", "roof", "屋根", "波形鉄板ぶき（もやに直接ふく場合）", 50, "屋根面", "もやを含まない。"},
      {"roof_thin_steel", "roof", "屋根", "薄鉄板ぶき", 200, "屋根面", "下地及びたるきを含み、もやを含まない。"},
      {"roof_glass", "roof", "屋根", "ガラス屋根", 290, "屋根面", "鉄製枠を含み、もやを含まない。"},
      {"roof_thick_slate", "roof", "屋根", "厚形スレートぶき", 440, "屋根面", "下地及びたるきを含み、もやを含まない。"},
      {"purlin_2m", "purlin", "木造のもや", "もやの支点間の距離が二メートル以下の場合", 50, "屋根面", ""},
      {"purlin_4m", "purlin", "木造のもや", "もやの支点間の距離が四メートル以下の場合", 100, "屋根面", ""},
      {"ceiling_saobuchi", "ceiling", "天井", "さお縁", 100, "天井面", "つり木、受木及びその他の下地を含む。"},
      {"ceiling_board", "ceiling", "天井", "繊維板張、打上げ板張、合板張又は金属板張", 150, "天井面", "つり木、受木及びその他の下地を含む。"},
      {"ceiling_wood_wool", "ceiling", "天井", "木毛セメント板張", 200, "天井面", "つり木、受木及びその他の下地を含む。"},
      {"ceiling_gobuchi", "ceiling", "天井", "格縁", 290, "天井面", "つり木、受木及びその他の下地を含む。"},
      {"ceiling_plaster", "ceiling", "天井", "しつくい塗", 390, "天井面", "つり木、受木及びその他の下地を含む。"},
      {"ceiling_mortar", "ceiling", "天井", "モルタル塗", 590, "天井面", "つり木、受木及びその他の下地を含む。"},
      {"floor_board", "floor", "床（木造の床）", "板張", 150, "床面", "根太を含む。"},
      {"floor_tatami", "floor", "床（木造の床）", "畳敷", 340, "床面", "床板及び根太を含む。"},
      {"floor_beam_4m", "floor_beam", "床（木造の床）", "床ばり（張り間が四メートル以下の場合）", 100, "床面", ""},
      {"floor_beam_6m", "floor_beam", "床（木造の床）", "床ばり（張り間が六メートル以下の場合）", 170, "床面", ""},
      {"floor_beam_8m", "floor_beam", "床（木造の床）", "床ばり（張り間が八メートル以下の場合）", 250, "床面", ""},
      {"wall_frame", "wall_frame", "壁", "木造の建築物の壁の軸組", 150, "壁面", "柱、間柱及び筋かいを含む。"},
      {"wall_board", "wall_finish", "壁（木造の建築物の壁の仕上げ）", "下見板張、羽目板張又は繊維板張", 100, "壁面", "下地を含み、軸組を含まない。"},
      {"wall_lath_plaster", "wall_finish", "壁（木造の建築物の壁の仕上げ）", "木ずりしつくい塗", 340, "壁面", "下地を含み、軸組を含まない。"},
      {"wall_lath_mortar", "wall_finish", "壁（木造の建築物の壁の仕上げ）", "鉄網モルタル塗", 640, "壁面", "下地を含み、軸組を含まない。"},
      {"wall_komai", "wall", "壁", "木造の建築物の小舞壁", 830, "壁面", "軸組を含む。"},
      {"live_dwelling_floor", "live", "（一）住宅の居室、住宅以外の建築物における寝室又は病室", "（い）床の構造計算をする場合", 1800, "床面", ""},
      // Lane lw1: 令第85条第1項の表 (一)(は), read again from https://laws.e-gov.go.jp/api/2/law_data/325CO0000000338?elm=MainProvision-Article_85
      // (revision 325CO0000000338_20261124_508CO0000000355) on 2026-12-21: 「地震力を計算する場合」 六〇〇.
      {"live_dwelling_seismic", "live_seismic", "（一）住宅の居室、住宅以外の建築物における寝室又は病室", "（は）地震力を計算する場合", 600, "床面", ""},
      // Lane loadsets1 (docs/lanes/loadsets1.md): what the order's table has no row for, from two public documents opened and read on
      // 2026-12-27. Each value is the document's own; a row of two parts says both in its name. Never chosen by itself.
      {"src_roof_slate", "roof", "屋根", "スレート屋根（スレートぶき）", 440, "屋根面", "", tool + "No.2" + "／" + howtec + "表1-3", toolUrl + "　" + howtecUrl, "下地、たるき", "もや、小屋組、天井、断熱材"},
      {"src_roof_frame", "purlin", "小屋組", "小屋組（もや・桁行つなぎ材を含む）", 200, "屋根面", "", tool + "No.1〜3" + "／" + howtec + "表1-3", toolUrl + "　" + howtecUrl, "もや、小屋組、桁行つなぎ材", "屋根の仕上げ・下地・たるき、天井"},
      {"src_ceiling_board_95", "ceiling", "天井", "せっこうボード 9.5 mm（天井吊り材 50 ＋ ボード 80）", 130, "天井面", "", tool + "No.1〜3", toolUrl, "天井吊り材、せっこうボード 1 枚", "断熱材、仕上げ材（クロスなど）"},
      {"src_ceiling_board_125", "ceiling", "天井", "せっこうボード 12.5 mm（天井吊り材 50 ＋ ボード 100）", 150, "天井面", "", tool + "No.1〜3（吊り材）・材料の表（ボード）", toolUrl, "天井吊り材、せっこうボード 1 枚", "断熱材、仕上げ材（クロスなど）"},
      {"src_ceiling_board_95x2", "ceiling", "天井", "せっこうボード 9.5 mm 2 枚（天井吊り材 50 ＋ ボード 160）", 210, "天井面", "", tool + "No.4〜6", toolUrl, "天井吊り材、せっこうボード 2 枚", "断熱材、仕上げ材（クロスなど）"},
      {"src_floor_ply24", "floor", "床（木造の床）", "構造用合板 24 mm（根太なし）150 ＋ フローリング 12 mm 90", 240, "床面", "", tool + "No.14", toolUrl, "構造用合板、フローリング", "床ばり、下の階の天井、断熱材"},
      {"src_wall_siding_ply9", "wall_finish", "壁（木造の建築物の壁の仕上げ）", "窯業系サイディング 350 ＋ 構造用合板 9 mm 70", 420, "壁面", "", tool + "No.33・36（サイディング）・材料の表（合板）", toolUrl, "サイディング、その下地、構造用合板", "軸組、内側のボード、断熱材"},
      {"src_wall_siding", "wall_finish", "壁（木造の建築物の壁の仕上げ）", "窯業系サイディング", 350, "壁面", "", tool + "No.33・36" + "／" + howtec + "表1-5", toolUrl + "　" + howtecUrl, "サイディング、その下地", "軸組、構造用合板、内側のボード、断熱材"},
      {"src_wall_metal", "wall_finish", "壁（木造の建築物の壁の仕上げ）", "金属板張", 250, "壁面", "", tool + "No.34" + "／" + howtec + "表1-5", toolUrl + "　" + howtecUrl, "金属板張（下地を含むかは資料に書いていない）", "軸組、内側のボード、断熱材"},
      {"src_wall_board_95", "wall_finish", "壁（木造の建築物の壁の仕上げ）", "せっこうボード 9.5 mm（片面）", 80, "壁面", "", tool + "材料の表", toolUrl, "せっこうボード 1 枚", "軸組、下地、仕上げ材（クロスなど）"},
      {"src_wall_board_125", "wall_finish", "壁（木造の建築物の壁の仕上げ）", "せっこうボード 12.5 mm（片面）", 100, "壁面", "", tool + "材料の表", toolUrl, "せっこうボード 1 枚", "軸組、下地、仕上げ材（クロスなど）"},
      {"src_wall_board_15", "wall_finish", "壁（木造の建築物の壁の仕上げ）", "せっこうボード 15 mm（片面）", 120, "壁面", "", tool + "材料の表", toolUrl, "せっこうボード 1 枚", "軸組、下地、仕上げ材（クロスなど）"},
  };
  return rows;
}

const LoadRow* loadTableRow(const std::string& id) {
  for (const auto& r : loadTableRows())
    if (r.id == id) return &r;
  return nullptr;
}

std::string loadTableBasis() {
  return "建築基準法施行令 第84条（固定荷重）・第85条（積載荷重）の表（e-Gov 法令検索、令和8年11月1日施行の版、2026-12-04 に確認）。"
         "表の値は「数値に面積を乗じて計算することができる」値で、実況に応じた値（製品の重さなど）を出典つきで入れても良い";
}

std::vector<std::pair<std::string, LoadChoice>> loadInputsOf(const Document& document) {
  std::vector<std::pair<std::string, LoadChoice>> out;
  const json all = json::parse(document.settings().loadInputs, nullptr, false);
  if (!all.is_object()) return out;
  const json parts = all.value("parts", json::object());  // a named value: items() of a temporary dangles
  for (const auto& [key, j] : parts.items()) {
    if (!j.is_object()) continue;
    LoadChoice c;
    c.row = j.value("row", std::string());
    if (j.contains("n_m2") && j.at("n_m2").is_number()) c.value = j.at("n_m2").get<double>();
    c.source = j.value("source", std::string());
    out.emplace_back(key, c);
  }
  return out;
}

Result<std::string> loadInputsText(const std::vector<std::pair<std::string, LoadChoice>>& choices) {
  using R = Result<std::string>;
  json parts = json::object();
  for (const auto& [key, c] : choices) {
    const std::string group = groupOf(key), label = labelOf(key);
    if (group.empty()) return R::failure("荷重の部位が分かりません: " + key + "（roof:<屋根の構成>・wall_out:<壁の種類>・wall_in:<壁の種類>・ceiling・floor・floor_upper・floor_live・floor_live_seismic・purlin・floor_beam_upper）");
    if (parts.contains(key)) return R::failure(label + "：同じ部位が2回あります");
    if (!c.row.empty()) {
      const auto* row = loadTableRow(c.row);
      if (!row || row->group != group) {
        std::string list;
        for (const auto& r : loadTableRows())
          if (r.group == group) list += (list.empty() ? "" : "、") + r.id + "（" + r.name + "）";
        return R::failure(label + "：選べる表の行は " + list + " です（表に無い物は、値 N/㎡ と出典を入れます）");
      }
      if (c.value >= 0) return R::failure(label + "：表の行か、値と出典か、どちらか一方を入れます");
      parts[key] = {{"row", c.row}};
    } else {
      if (!std::isfinite(c.value) || c.value < 0 || c.value > 100000) return R::failure(label + "：値（N/㎡）は 0 以上 100,000 以下で入れます");
      if (c.source.empty()) return R::failure(label + "：値の出典（製品の資料・カタログの名前など）が要ります");
      if (c.source.size() > 300 || c.source.find('\n') != std::string::npos) return R::failure(label + "：出典は1行、100 字までです");
      // Lane structaudit2: a value in kN/㎡ (0.64 for 640) was taken as N/㎡, and the house weighed next to nothing.
      if (c.value > 0 && c.value < 5) return R::failure(label + "：値は N/㎡ で入れます（" + json(c.value).dump() + " は小さすぎます。kN/㎡ の値なら 1,000 倍します）");
      if (group.rfind("live", 0) == 0 && c.value < 100) return R::failure(label + "：積載荷重は 100 N/㎡ 以上で入れます（令第85条第1項の表の単位は N/㎡）");
      parts[key] = {{"n_m2", c.value}, {"source", c.source}};
    }
  }
  return parts.empty() ? std::string("{}") : json{{"parts", parts}}.dump();
}

// Lane guidefix1 (docs/lanes/guidefix1.md, 不具合 4).
BuildUpLoads loadsForBuildUp(const Document& document, const std::vector<ObjectId>& ids, const std::string& type) {
  BuildUpLoads out;
  const auto given = loadInputsOf(document);
  std::vector<std::pair<std::string, LoadChoice>> next = given;
  const auto find = [](const std::vector<std::pair<std::string, LoadChoice>>& in, const std::string& key) -> const LoadChoice* {
    for (const auto& [k, c] : in)
      if (k == key) return &c;
    return nullptr;
  };
  std::set<std::pair<std::string, std::string>> moves;  // key before, key after
  for (const ObjectId& id : ids) {
    const Object* o = document.find(id);
    if (!o) continue;
    const std::string kind = attr(*o, "kind");
    if (kind == "roof" && attr(*o, "roof_type") != type) moves.insert({"roof:" + attr(*o, "roof_type"), "roof:" + type});
    if (kind == "wall" && attr(*o, "wall_type") != type)
      for (const char* side : {"wall_out:", "wall_in:"}) moves.insert({side + attr(*o, "wall_type"), side + type});
  }
  const auto say = [&](const std::string& text) { out.note += (out.note.empty() ? "" : "\n") + text; };
  const std::string how = "申請 › 構造・材料の入力 › 荷重 で確かめます（AI では set_load_inputs）";
  for (const auto& [from, to] : moves) {
    const LoadChoice* had = find(given, from);
    if (!had) continue;  // nothing of the person's to lose
    const std::string was = valueOf(given, from).text;
    if (find(given, to)) {
      say(labelOf(to) + "の荷重は、前に入れた " + valueOf(given, to).text + " を使います。" + how);
      continue;
    }
    const bool unnamed = from.back() == ':';  // entered before a build-up was chosen: of this very roof (wall)
    if (unnamed && defaultRow(to).empty()) {
      if (find(next, to)) continue;  // taken over already (from another key)
      LoadChoice kept = *had;
      const std::string mark = "（構成を選ぶ前に入れた値）";
      if (kept.row.empty() && kept.source.size() + mark.size() <= 300) kept.source += mark;
      next.emplace_back(to, kept);
      out.carried = true;
      say("入れてあった荷重 " + was + " を、" + labelOf(to) + "に引き継ぎました。選んだ構成と重さが違う時は直します。" + how);
      continue;
    }
    const Value now = valueOf(given, to);
    if (now.known)
      say(labelOf(to) + "の荷重は " + now.text + " になりました（前の " + was + " は使いません）。" + how);
    else
      say(labelOf(to) + "の荷重が未入力です。前の " + was + " は" + labelOf(from) +
          "の値なので使いません。入れるまで、荷重を使う計算（壁量・四分割・柱の小径・梁など）は「未評価」になります。" + how);
  }
  if (out.carried) {
    const auto text = loadInputsText(next);
    if (text) out.text = *text;
    else out.carried = false, out.note = text.error();
  }
  return out;
}

// Lane loadsets1 (docs/lanes/loadsets1.md).
LoadCandidates loadCandidates(const Document& document, const std::string& key) {
  LoadCandidates out;
  const auto has = [](const std::vector<construction::WallLayer>& layers, const std::string& word) {
    return std::any_of(layers.begin(), layers.end(), [&](const auto& l) { return l.name.find(word) != std::string::npos; });
  };
  if (key.rfind("roof:", 0) == 0) {
    const auto* type = construction::roofType(key.substr(5));
    if (type && has(type->layers, "化粧スレート"))
      out.rows.push_back({"src_roof_slate", "屋根の構成が化粧スレート葺き。2 つの資料とも、スレート屋根に令第84条の「厚形スレートぶき」の値を使っている（薄い製品には重め）"});
    return out;
  }
  const bool outer = key.rfind("wall_out:", 0) == 0;
  if (outer || key.rfind("wall_in:", 0) == 0) {
    const auto type = construction::wallType(key.substr(outer ? 9 : 8));
    if (!type || type->layers.empty()) return out;
    const construction::WallLayer& face = outer ? type->layers.front() : type->layers.back();
    const std::string layers = "壁の種類の層が" + face.name + " " + num(face.thickness, face.thickness == std::floor(face.thickness) ? 0 : 1) + " mm";
    if (face.name == "窯業系サイディング") {
      if (has(type->layers, "構造用合板")) out.rows.push_back({"src_wall_siding_ply9", layers + " で、構造用合板の層もある"});
      out.rows.push_back({"src_wall_siding", layers + "（構造用合板を入れない時）"});
    } else if (face.name == "金属サイディング") {
      out.note = "金属サイディングは、資料の値が「金属板張 250」と「金属系サイディングだけ 50」に分かれるので、候補を出しません。製品の資料の値と出典を入れるか、「金属板張」を選びます";
    } else if (face.name == "石膏ボード") {
      for (const auto& [thick, row] : {std::pair<double, const char*>{9.5, "src_wall_board_95"}, {12.5, "src_wall_board_125"}, {15.0, "src_wall_board_15"}})
        if (std::abs(face.thickness - thick) < 0.1) out.rows.push_back({row, layers});
    }
    return out;
  }
  if (key == "ceiling") {
    int cloth = 0, board = 0, rooms = 0;
    bool thin = true, twice = false;
    for (const auto& o : document.objects()) {
      if (attr(o, "kind") != "room") continue;
      const RoomFinish f = roomFinishOf(o);
      const std::string words = f.ceiling + " " + f.ceilingBase;
      if (f.noCeiling || words == " ") continue;
      ++rooms;
      const auto says = [&](const char* w) { return words.find(w) != std::string::npos; };
      if (says("石膏ボード") || says("せっこうボード") || says("石こうボード") || says("プラスターボード")) {
        ++board;
        thin = thin && says("9.5") && !says("12.5");
        twice = twice || says("2枚") || says("２枚") || says("2 枚") || says("二重");
      } else if (says("クロス")) {
        ++cloth;
      }
    }
    if (2 * (board + cloth) <= rooms || rooms == 0) return out;
    if (board > 0 && twice && thin) out.rows.push_back({"src_ceiling_board_95x2", "天井の下地が、せっこうボード 9.5 mm の 2 枚張り"});
    else if (board > 0 && twice) out.note = "せっこうボード 2 枚張りで 9.5 mm でない天井は、資料に値がありません。値と出典を入れます";
    else if (board > 0 && cloth == 0 && thin) out.rows.push_back({"src_ceiling_board_95", "天井の下地が、せっこうボード 9.5 mm"});
    else {
      const std::string why = "天井の仕上げの多くがクロスか、せっこうボード。下地の厚さがそろって入っていないので、";
      out.rows.push_back({"src_ceiling_board_125", why + "重い方の 12.5 mm を先に出す"});
      out.rows.push_back({"src_ceiling_board_95", why + "9.5 mm と分かっている時"});
    }
    return out;
  }
  if (key == "purlin") {
    double widest = 0;
    for (const auto& roof : construction::roofsToFit(document, gp_Trsf())) widest = std::max(widest, roofPurlinSupports(document, roof).second);
    if (widest > 4000 + 1)
      out.rows.push_back({"src_roof_frame", "もやの支点間の距離が " + num(widest, 0) + " mm で、令第84条のもやの行（4 m 以下）に当たらない。小屋組の全部の値なので、もやだけより重い"});
  }
  return out;
}

std::vector<std::string> chosenLoadSources(const Document& document) {
  std::vector<std::string> out;
  for (const auto& [key, c] : loadInputsOf(document))
    if (const auto* r = loadTableRow(c.row); r && !r->source.empty())
      out.push_back(labelOf(key).substr(0, labelOf(key).find("（選ぶ時だけ")) + "：" + r->name + " " + num(r->value, 0) + " N/㎡（含む物：" + r->includes + "。含まない物：" + r->excludes + "。出典：" + r->source + "）");
  return out;
}

std::string loadInputsTrial(const Document& document, const std::string& text) {
  Document then = document;
  then.settings().loadInputs = text;
  json out = json::object();
  std::map<std::string, int> lacks;
  const auto compare = [&](const char* name, std::string (*check)(const Document&), bool told) {
    const json before = json::parse(check(document)), after = json::parse(check(then));
    std::map<std::string, std::string> was;
    for (const auto& b : before.value("beams", json::array())) was[b.value("id", std::string())] = b.value("status", std::string());
    int settled = 0;
    for (const auto& b : after.value("beams", json::array())) {
      const bool open = b.value("status", std::string()) == "not_evaluated";
      if (!open && was[b.value("id", std::string())] == "not_evaluated") ++settled;
      if (open && told)
        for (const auto& m : b.value("missing", json::array())) ++lacks[m.get<std::string>()];
    }
    out[name] = {{"now", before.value("counts", json::object())}, {"then", after.value("counts", json::object())}, {"settled", settled}};
  };
  compare("beams", allBeamChecks, true);
  compare("upper_column_beams", upperColumnBeamChecks, false);
  std::vector<std::pair<std::string, int>> order(lacks.begin(), lacks.end());
  std::stable_sort(order.begin(), order.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
  json still = json::array();
  for (const auto& [m, n] : order) still.push_back({{"text", m}, {"beams", n}});
  out["still_missing"] = still;
  return out.dump();
}

std::string loadInputsReport(const Document& document) {
  const auto given = loadInputsOf(document);
  std::vector<std::string> keys;
  const auto add = [&](const std::string& key) {
    if (std::find(keys.begin(), keys.end(), key) == keys.end()) keys.push_back(key);
  };
  std::set<std::string> roofs, walls;
  for (const auto& o : document.objects()) {
    const std::string kind = attr(o, "kind");
    if (kind == "roof") roofs.insert(attr(o, "roof_type"));
    if (kind == "wall") walls.insert(attr(o, "wall_type"));
  }
  for (const auto& id : roofs) add("roof:" + id);
  for (const auto& id : walls) {
    add("wall_out:" + id);
    add("wall_in:" + id);
  }
  add("ceiling");
  add("floor");
  add("floor_upper");  // lane lw1
  add("floor_live");
  add("floor_live_seismic");
  add("purlin");
  add("floor_beam_upper");
  for (const auto& [key, c] : given) add(key);  // kept, though nothing in the model takes it now
  json parts = json::array();
  for (const auto& key : keys) {
    const Value v = valueOf(given, key);
    json rows = json::array();
    for (const auto& r : loadTableRows())
      if (r.group == groupOf(key)) rows.push_back(r.id);
    json choice = nullptr;
    if (v.from != "none")
      choice = !v.choice.row.empty() ? json{{"row", v.choice.row}} : json{{"n_m2", v.choice.value}, {"source", v.choice.source}};
    json fits = json::array();
    const LoadCandidates candidates = loadCandidates(document, key);
    for (const auto& c : candidates.rows) fits.push_back({{"row", c.row}, {"why", c.why}});
    if (const auto* r = loadTableRow(v.choice.row); r && !r->source.empty() && choice.is_object())
      choice["source"] = r->source, choice["url"] = r->url, choice["includes"] = r->includes, choice["excludes"] = r->excludes;
    parts.push_back({{"key", key},
                     {"candidates", fits},
                     {"candidates_note", candidates.note},
                     {"label", labelOf(key)},
                     {"group", groupOf(key)},
                     {"rows", rows},
                     {"choice", choice},
                     {"from", v.from},
                     {"n_m2", v.known ? json(v.value) : json(nullptr)},
                     {"text", v.known ? v.text : "未入力（表の行か、値 N/㎡ と出典を入れます）"}});
  }
  json table = json::array();
  for (const auto& r : loadTableRows()) {
    json row = {{"id", r.id}, {"group", r.group}, {"part", r.part}, {"name", r.name}, {"n_m2", r.value}, {"per", r.per}, {"note", r.note}};
    if (!r.source.empty()) row["source"] = r.source, row["url"] = r.url, row["includes"] = r.includes, row["excludes"] = r.excludes;  // lane loadsets1
    table.push_back(std::move(row));
  }
  return json{{"parts", parts}, {"table", table}, {"basis", loadTableBasis()}}.dump();
}

namespace {
const char* const kNoRoofTimber = "要確認：この屋根を支える小屋組の材がモデルに無いので、重さは 0 のままです（架構の小屋組を屋根に合わせて作ると数えます）";
// Lane gable2: the wall not drawn over `wall`, place by place along its line.
struct UndrawnOver {
  double t0 = 0, step = 0;
  std::vector<double> gap;  // mm
  std::string unreadRoof;
  double areaM2(double from, double to) const {
    double sum = 0;
    for (std::size_t k = 0; k < gap.size(); ++k) {
      const double a = t0 + static_cast<double>(k) * step;
      sum += gap[k] * std::max(0.0, std::min(to, a + step) - std::max(from, a));
    }
    return sum / 1e6;
  }
};
UndrawnOver undrawnOver(const UndrawnWalls& undrawn, const Object& wall, const WallFace& face) {
  UndrawnOver out;
  const double length = face.t1 - face.t0;
  if (length < 1) return out;
  const int cells = std::max(1, static_cast<int>(std::ceil(length / 50)));
  out.t0 = face.t0, out.step = length / cells;
  std::vector<UndrawnWalls::Place> places;
  for (int k = 0; k < cells; ++k) {
    const double t = face.t0 + (k + 0.5) * out.step;
    places.push_back({face.px + t * face.ux, face.py + t * face.uy, face.headAt(t)});
  }
  const auto up = undrawn.over(wall, places, face.z1, std::min(std::abs(face.ux), std::abs(face.uy)) < 1e-3, std::abs(face.ux) > std::abs(face.uy));
  for (const auto& [from, to] : up.gaps) out.gap.push_back(up.any ? std::max(0.0, to - from) : 0.0);
  out.unreadRoof = up.unreadRoof;
  return out;
}
std::string undrawnLacks(const std::string& roof) {
  return "要確認：屋根「" + roof + "」の下の面が読めないので、その下で終わる外壁の上の、描いていない壁の重さは入っていません";
}
json lacksPart(const std::string& text) {  // told among the parts, with no weight
  return {{"part", "壁（要確認）"}, {"name", text}, {"unit_n_m2", 0}, {"area_m2", 0}, {"kn", 0}, {"to_confirm", true}, {"basis", "屋根を屋根ツールで作り直すか、「その他の荷重 kN」に値と出典を入れます"}};
}
}  // namespace

std::string leanToLoad(const Document& document, const std::optional<std::array<double, 4>>& upperPlan, double leanAreaM2) {
  const auto given = loadInputsOf(document);
  json parts = json::array(), missing = json::array();
  double total = 0;  // N
  const auto part = [&](const std::string& what, const std::string& name, double unit, double areaM2, const std::string& basis) {
    total += unit * areaM2;
    parts.push_back({{"part", what}, {"name", name}, {"unit_n_m2", unit}, {"area_m2", std::round(areaM2 * 100) / 100},
                     {"kn", std::round(unit * areaM2) / 1000}, {"basis", basis}});
  };
  const std::string how = "申請 › 構造・材料の入力 › 荷重 で、表の行か、値 N/㎡ と出典を入れます（AI では set_load_inputs）";
  const std::string notIncluded = "入れていない物：桁・小屋梁などの横架材、建具（窓・戸）、断熱材、設備（太陽光パネルなど）、多雪区域の積雪荷重。"
                                  "開口の分は壁の面積から引いていません";
  if (!upperPlan) {
    missing.push_back("上の階の平面の範囲（plan）");
    return json{{"status", "not_evaluated"}, {"weight_kn", nullptr}, {"parts", parts}, {"missing", missing},
                {"not_included", notIncluded}, {"text", ""}, {"basis", loadTableBasis()}}.dump();
  }
  // The lean-to's roofs: those the roof tool made that do not stand over the upper floor's plan.
  std::vector<construction::RoofFit> roofs;
  std::set<std::string> read;
  for (auto& roof : construction::roofsToFit(document, gp_Trsf())) {
    read.insert(roof.id);
    std::vector<std::pair<double, double>> outline;
    for (const auto& p : roof.outline) outline.emplace_back(p.x, p.y);
    const double whole = areaInside(outline, {-1e12, 1e12, -1e12, 1e12});
    if (whole < 1 || areaInside(outline, *upperPlan) > whole * 0.02) continue;
    roofs.push_back(std::move(roof));
  }
  // A roof or a wall outside the upper floor's plan that cannot be read: named, not left out of the sum.
  for (const auto& o : document.objects()) {
    const std::string kind = attr(o, "kind");
    if (kind == "roof" ? read.count(o.id) > 0 : kind != "wall" || construction::wallReferenceLine(o, document)) continue;
    const auto b = boxOf(document, o);
    const auto& r = *upperPlan;
    if (b && (b->cx() < r[0] - 1 || b->cx() > r[1] + 1 || b->cy() < r[2] - 1 || b->cy() > r[3] + 1))
      missing.push_back((kind == "roof" ? "屋根「" : "壁「") + o.name + "」：形が手で変えられていて、面積が読めません");
  }
  if (roofs.empty()) missing.push_back("下屋の屋根（屋根ツールで描いた屋根が、上の階の外に見つかりません）");
  for (const auto& roof : roofs) {
    const Object* o = document.find(roof.id);
    const std::string key = "roof:" + (o ? attr(*o, "roof_type") : std::string());
    double slope = 0;
    for (const auto& p : roof.planes) slope += p.planArea() * std::sqrt(1 + p.slope() * p.slope());
    slope /= 1e6;
    const Value v = valueOf(given, key, false);
    if (!v.known)
      missing.push_back("屋根「" + roof.name + "」の重さ：" + labelOf(key) + " に当たる令第84条の行が決まっていません");
    else
      part("屋根", roof.name + "（" + labelOf(key) + "）", v.value, slope, v.text + " × 屋根面 " + num(slope, 2) + "㎡（軒の出を含む）");
    // もや: the purlins and ridges under this roof, by the largest spacing of their supports (posts, and their ends).
    const auto [purlins, widest] = roofPurlinSupports(document, roof);
    if (purlins == 0) {
      const RoofTimber timbers = roofTimberOf(document, roof.id);  // lane wronganswer1
      if (const std::string why = timbers.missing(roof.name); !why.empty()) missing.push_back(why);
      else if (timbers.m3 > 0) part("もや", roof.name + "（母屋なし。小屋組の材の体積で）", timbers.newtons() / slope, slope, timbers.text());
      else parts.push_back({{"part", "もや"}, {"name", roof.name}, {"unit_n_m2", 0}, {"area_m2", std::round(slope * 100) / 100}, {"kn", 0}, {"to_confirm", true},
                            {"basis", kNoRoofTimber}});
    } else if (widest > 4000 + 1) {
      missing.push_back("屋根「" + roof.name + "」のもや：支点間の距離が " + num(widest, 0) + " mm で、令第84条の表（4 m 以下まで）に行がありません");
    } else {
      const auto* row = loadTableRow(widest <= 2000 + 1 ? "purlin_2m" : "purlin_4m");
      part("もや", roof.name + "（母屋・棟木 " + std::to_string(purlins) + " 本、支点間 最大 " + num(widest, 0) + " mm）", row->value, slope,
           "令第84条 " + row->part + " " + row->name + " " + num(row->value, 0) + " N/㎡ × 屋根面 " + num(slope, 2) + "㎡");
    }
  }
  // 天井: the lean-to's floor area as its ceiling.
  if (leanAreaM2 > 0) {
    const Value v = valueOf(given, "ceiling", false);
    if (!v.known) missing.push_back("天井の重さ：天井に当たる令第84条の行が決まっていません（せっこうボード張の行は表にありません）");
    else part("天井", "下屋の天井", v.value, leanAreaM2, v.text + " × 天井面 " + num(leanAreaM2, 2) + "㎡（下屋の床面積）");
  } else {
    missing.push_back("下屋の床面積（天井の面積に使います）");
  }
  // 壁: the upper half of the walls under the lean-to's roofs, outside the upper floor's plan (the walls on its
  // outline are the two-storey part's).
  struct Sum {
    double areaM2 = 0;
    int walls = 0;
  };
  std::map<std::string, Sum> byType, notDrawn;
  std::set<std::string> lacks;
  const UndrawnWalls undrawnWalls(document);
  for (const auto& o : document.objects()) {
    if (attr(o, "kind") != "wall") continue;
    auto b = boxOf(document, o);
    const auto line = construction::wallReferenceLine(o, document);
    if (!b || !line) continue;
    if (o.attributes.count("sill_skirt")) b->z0 = std::max(b->z0, line->Location().Z());  // lane sillwall: from its foot
    const auto face = wallFace(document, o);
    const gp_Pnt p0 = line->Location();
    const gp_Dir dir = line->Direction();
    if (std::abs(dir.Z()) > 1e-6) continue;
    double t0 = 1e300, t1 = -1e300;
    for (const double x : {b->x0, b->x1})
      for (const double y : {b->y0, b->y1}) {
        const double t = (x - p0.X()) * dir.X() + (y - p0.Y()) * dir.Y();
        t0 = std::min(t0, t);
        t1 = std::max(t1, t);
      }
    // The stretches of the line outside the upper floor's plan (on its outline counts as inside).
    const auto& r = *upperPlan;
    double in0 = t0, in1 = t1;
    bool crosses = true;
    for (int axis = 0; axis < 2 && crosses; ++axis) {
      const double p = axis == 0 ? p0.X() : p0.Y(), d = axis == 0 ? dir.X() : dir.Y();
      const double lo = (axis == 0 ? r[0] : r[2]) - 1, hi = (axis == 0 ? r[1] : r[3]) + 1;
      if (std::abs(d) < 1e-9) crosses = p >= lo && p <= hi;
      else {
        in0 = std::max(in0, std::min((lo - p) / d, (hi - p) / d));
        in1 = std::min(in1, std::max((lo - p) / d, (hi - p) / d));
      }
    }
    std::vector<std::pair<double, double>> outside;
    if (!crosses || in1 <= in0) outside.emplace_back(t0, t1);
    else {
      if (in0 - t0 > 1) outside.emplace_back(t0, in0);
      if (t1 - in1 > 1) outside.emplace_back(in1, t1);
    }
    double length = 0, area = 0, added = 0;
    std::optional<UndrawnOver> above;
    for (const auto& [a, c] : outside) {
      const double mx = p0.X() + dir.X() * (a + c) / 2, my = p0.Y() + dir.Y() * (a + c) / 2;
      for (const auto& roof : roofs)
        if (roof.planeAt(mx, my) >= 0 && b->z0 < roof.bearing - 300) {
          length += c - a;
          if (const double middle = (b->z0 + std::clamp(roof.bearing, b->z0, b->z1)) / 2; face && !face->head.empty()) area += face->areaM2(a, c, middle, b->z1);  // lane structload1
          else area += (c - a) * (b->z1 - b->z0) / 2 / 1e6;
          if (face) {  // lane gable2
            if (!above) above = undrawnOver(undrawnWalls, o, *face);
            added += above->areaM2(a, c);
            if (!above->unreadRoof.empty()) lacks.insert(undrawnLacks(above->unreadRoof));
          }
          break;
        }
    }
    if (length <= 1) continue;
    auto& sum = byType[attr(o, "wall_type")];
    sum.areaM2 += area;
    ++sum.walls;
    if (added > 0) notDrawn[attr(o, "wall_type")].areaM2 += added, ++notDrawn[attr(o, "wall_type")].walls;
  }
  for (const auto& text : lacks) parts.push_back(lacksPart(text));
  const auto* frame = loadTableRow("wall_frame");
  for (const auto& [type, sum] : byType) {
    const Value out = valueOf(given, "wall_out:" + type, false), in = valueOf(given, "wall_in:" + type, false);
    if (!out.known) missing.push_back("壁の重さ：" + labelOf("wall_out:" + type) + " に当たる令第84条の行が決まっていません");
    if (!in.known) missing.push_back("壁の重さ：" + labelOf("wall_in:" + type) + " に当たる令第84条の行が決まっていません");
    if (!out.known || !in.known) continue;
    const double unit = frame->value + out.value + in.value;
    const auto preset = construction::wallType(type);
    const std::string wallName = type.empty() ? std::string("壁の種類が入っていない壁") : "壁「" + (preset ? preset->name : type) + "」";
    part("壁", wallName + "（" + std::to_string(sum.walls) + " 枚の上半分）", unit,
         sum.areaM2,
         "令第84条 壁 木造の建築物の壁の軸組 150 ＋ " + out.text + " ＋ " + in.text + " ＝ " + num(unit, 0) + " N/㎡ × 壁面 " + num(sum.areaM2, 2) +
             "㎡（下屋の屋根の下の壁の、高さの上半分）");
    if (const auto more = notDrawn.find(type); more != notDrawn.end())
      part("壁（描いていない妻の壁）", "描いていない妻の壁を足した：" + wallName + "と同じとみなす（" + std::to_string(more->second.walls) + " 枚の上）", unit, more->second.areaM2,
           num(unit, 0) + " N/㎡ × 壁面 " + num(more->second.areaM2, 2) + "㎡（壁の頭から屋根の下の面まで。屋根の形と外壁の線から）");
  }
  const bool ok = missing.empty();
  std::string text;
  if (ok) {
    for (const auto& p : parts)
      text += (text.empty() ? "" : " ＋ ") + p.at("part").get<std::string>() + " " + num(p.at("kn").get<double>(), 2);
    text += " ＝ " + num(total / 1000, 1) + " kN";
  }
  return json{{"status", ok ? "ok" : "not_evaluated"},
              {"weight_kn", ok ? json(std::round(total) / 1000) : json(nullptr)},
              {"parts", parts},
              {"missing", missing},
              {"how", how},
              {"not_included", notIncluded},
              {"text", text},
              {"basis", loadTableBasis()}}
      .dump();
}

std::string floorPostLoads(const Document& document) {
  const auto given = loadInputsOf(document);
  struct Line {
    Box box;
    bool alongX;
    std::string kind;
  };
  std::vector<Line> lines;  // 大引 and 土台: what carries the floor's joists / boards on a line
  std::vector<Box> posts, columns;
  for (const auto& o : document.objects()) {
    const std::string kind = attr(o, "kind");
    const auto b = boxOf(document, o);
    if (!b) continue;
    if (kind == "floor_girder" || kind == "sill") lines.push_back({*b, b->x1 - b->x0 >= b->y1 - b->y0, kind});
    else if (kind == "floor_post") posts.push_back(*b);
    else if (kind == "column" || kind == "through_column") columns.push_back(*b);
  }
  // The floor's loads (the same for every post: the model has one floor build-up).
  Value floor = valueOf(given, "floor");
  json assumptions = json::array();
  if (!floor.known) {
    const auto* row = loadTableRow("floor_tatami");
    floor.known = true;
    floor.value = row->value;
    floor.text = "令第84条 " + row->part + " " + row->name + " " + num(row->value, 0) + " N/㎡";
    assumptions.push_back("床の仕上げを選んでいないので、木造の床の行の大きい方（畳敷 340 N/㎡）で見ました。板張（150 N/㎡）や実況の値にする時は、"
                          "構造・材料の入力 › 荷重 の「1階の床」で選びます");
  }
  const Value live = valueOf(given, "floor_live");
  assumptions.push_back("大引の重さは、令第84条の「床ばり」の行（張り間は大引の支点間）を当てました");
  assumptions.push_back("負担面積は、大引の向きに両隣の支点（床束・大引の端）までの半分ずつ、直交の向きに両隣の大引・土台までの半分ずつ");
  assumptions.push_back("照らすのは束の耐力だけです。大引のたわみ・曲げ、束の下のコンクリート・束石・地盤、重い物（浴槽・ピアノ・書庫など）の実況の荷重は見ていません");
  json rows = json::array();
  std::map<std::string, int> counts;
  for (const auto& o : document.objects()) {
    if (!Modeler::isSteelFloorPost(document, o)) continue;
    const auto b = boxOf(document, o);
    json row = {{"id", o.id}, {"frame_key", attr(o, "frame_key")}, {"product", nullptr}, {"status", "not_evaluated"}, {"reason", ""},
                {"area_m2", nullptr}, {"load_kn", nullptr}, {"allowable_kn", nullptr}, {"text", ""}};
    const auto fail = [&](const std::string& why) {
      row["reason"] = why;
      ++counts["not_evaluated"];
      rows.push_back(row);
    };
    const auto product = Modeler::floorPostProductFor(document, o);
    if (product) {
      row["product"] = product->name;
      if (product->loadKn >= 0) row["allowable_kn"] = product->loadKn;
    }
    if (!b) { fail("鋼製束の目印の形がありません"); continue; }
    const double px = b->cx(), py = b->cy(), pz = (b->z0 + b->z1) / 2;
    // The 大引 over it.
    const Line* girder = nullptr;
    for (const auto& l : lines)
      if (l.kind == "floor_girder" && l.box.x0 <= px + 1 && l.box.x1 >= px - 1 && l.box.y0 <= py + 1 && l.box.y1 >= py - 1 && l.box.z0 > pz &&
          (!girder || l.box.z0 < girder->box.z0))
        girder = &l;
    if (!girder) { fail("鋼製束の上に大引が見つかりません"); continue; }
    const bool alongX = girder->alongX;
    const double at = alongX ? px : py, across = alongX ? py : px;
    // Along the 大引: the supports on both sides (other posts under it, its ends).
    double left = alongX ? girder->box.x0 : girder->box.y0, right = alongX ? girder->box.x1 : girder->box.y1;
    for (const auto& q : posts) {
      if (q.cx() < girder->box.x0 - 1 || q.cx() > girder->box.x1 + 1 || q.cy() < girder->box.y0 - 1 || q.cy() > girder->box.y1 + 1) continue;
      const double t = alongX ? q.cx() : q.cy();
      if (t < at - 1) left = std::max(left, t);
      if (t > at + 1) right = std::min(right, t);
    }
    // A 土台 crossing its line (an interior sill under a wall) holds it up there too.
    for (const auto& l : lines) {
      if (l.kind != "sill" || l.alongX == alongX || std::abs(l.box.z1 - girder->box.z1) > 200) continue;
      const double t = alongX ? l.box.cx() : l.box.cy(), lo = alongX ? l.box.y0 : l.box.x0, hi = alongX ? l.box.y1 : l.box.x1;
      if (across < lo - 1 || across > hi + 1 || t < (alongX ? girder->box.x0 : girder->box.y0) - 1 ||
          t > (alongX ? girder->box.x1 : girder->box.y1) + 1)
        continue;
      if (t < at - 1) left = std::max(left, t);
      if (t > at + 1) right = std::min(right, t);
    }
    // Across it: the nearest 大引 / 土台 on each side, running the same way past the post.
    double below = -1e300, above = 1e300;
    for (const auto& l : lines) {
      if (l.alongX != alongX || &l == girder || std::abs(l.box.z1 - girder->box.z1) > 200) continue;
      const double lo = alongX ? l.box.x0 : l.box.y0, hi = alongX ? l.box.x1 : l.box.y1;
      if (at < lo - 1 || at > hi + 1) continue;
      const double c = alongX ? l.box.cy() : l.box.cx();
      if (c < across - 1) below = std::max(below, c);
      if (c > across + 1) above = std::min(above, c);
    }
    if (below < -1e299 || above > 1e299) { fail("直交の向きで隣の大引・土台が見つからないので、負担面積が出せません"); continue; }
    const double span = std::max(at - left, right - at);
    const auto* beam = loadTableRow(span <= 4000 + 1 ? "floor_beam_4m" : span <= 6000 + 1 ? "floor_beam_6m" : span <= 8000 + 1 ? "floor_beam_8m" : "");
    if (!beam) { fail("大引の支点間が " + num(span, 0) + " mm で、令第84条の床ばりの行（8 m 以下まで）にありません"); continue; }
    if (!live.known) { fail("床の積載荷重が未入力です"); continue; }
    // A column standing on this 大引 between the post's neighbours (not one standing on a 土台 that crosses there):
    // the floor's load alone does not tell the post's.
    bool loaded = false;
    for (const auto& c : columns) {
      if (c.cx() < girder->box.x0 - 1 || c.cx() > girder->box.x1 + 1 || c.cy() < girder->box.y0 - 1 || c.cy() > girder->box.y1 + 1 ||
          std::abs(c.z0 - girder->box.z1) >= 60 || (alongX ? c.cx() : c.cy()) <= left + 1 || (alongX ? c.cx() : c.cy()) >= right - 1)
        continue;
      bool onSill = false;
      for (const auto& l : lines)
        onSill = onSill || (l.kind == "sill" && c.cx() >= l.box.x0 - 1 && c.cx() <= l.box.x1 + 1 && c.cy() >= l.box.y0 - 1 && c.cy() <= l.box.y1 + 1);
      loaded = loaded || !onSill;
    }
    const double lengthAlong = (at - left) / 2 + (right - at) / 2, lengthAcross = (across - below) / 2 + (above - across) / 2;
    const double area = lengthAlong * lengthAcross / 1e6, unit = floor.value + beam->value + live.value, load = unit * area / 1000;
    row["area_m2"] = std::round(area * 1000) / 1000;
    row["along_mm"] = {at - left, right - at};
    row["across_mm"] = {across - below, above - across};
    row["load_n_m2"] = unit;
    row["load_kn"] = std::round(load * 100) / 100;
    row["text"] = "負担 " + num(lengthAlong, 0) + "×" + num(lengthAcross, 0) + " mm ＝ " + num(area, 2) + "㎡ ×（床 " + num(floor.value, 0) + " ＋ 床ばり " +
                  num(beam->value, 0) + " ＋ 積載 " + num(live.value, 0) + " ＝ " + num(unit, 0) + " N/㎡）＝ " + num(load, 2) + " kN";
    if (loaded) { fail("大引の上に柱が載っています。床の荷重だけでは束の負担を照らせません"); continue; }
    if (!product) { fail("鋼製束の製品が未選定です"); continue; }
    if (product->loadKn < 0) {
      fail("製品の許容荷重が資料に無い（長期許容圧縮耐力が入っていません。最大圧縮荷重（測定値）は保証値ではないので使いません）");
      continue;
    }
    const bool within = load <= product->loadKn + 1e-9;
    row["status"] = within ? "within" : "over";
    row["text"] = row["text"].get<std::string>() + (within ? " ≦ " : " ＞ ") + "製品の長期許容圧縮耐力 " + num(product->loadKn, 2) + " kN";
    ++counts[within ? "within" : "over"];
    rows.push_back(row);
  }
  return json{{"posts", rows},
              {"counts", {{"within", counts["within"]}, {"over", counts["over"]}, {"not_evaluated", counts["not_evaluated"]}}},
              {"floor", {{"dead_n_m2", floor.value}, {"dead_text", floor.text}, {"live_n_m2", live.known ? json(live.value) : json(nullptr)}, {"live_text", live.text}}},
              {"assumptions", assumptions},
              {"basis", loadTableBasis()}}
      .dump();
}

void ceilingsByVoid(std::vector<SeismicStorey>& storeys, const std::vector<double>& voidM2) {
  for (std::size_t s = 0; s < storeys.size() && s < voidM2.size(); ++s)
    if (storeys[s].floorM2 > 0)
      storeys[s].ceilingM2 = std::max(0.0, storeys[s].floorM2 + voidM2[s] - (s + 1 < voidM2.size() ? voidM2[s + 1] : 0.0));
}

int seismicStoreyAt(const std::vector<SeismicStorey>& storeys, double z) {
  int at = -1;
  for (std::size_t s = 0; s < storeys.size(); ++s)
    if (z >= storeys[s].elevation - 100) at = static_cast<int>(s);
  return at;
}

namespace {
// The storey a wall is taken from, or -1: not the building's upper part (a fence, a foundation's wall). A wall drawn from under
// the 1st floor (from the foundation's top or the ground) up through the 1st storey is that storey's: it was left out whole. A lower
// one that still passes the floor (a 腰壁 in a 土間, a garage) is the storey's when it stands inside `built`, the plan of the others.
int wallStorey(const std::vector<SeismicStorey>& storeys, const Box& wall, const std::optional<Box>& built) {
  const int at = seismicStoreyAt(storeys, wall.z0);
  if (at >= 0 || storeys.empty()) return at;
  if (wall.z1 >= storeys.front().elevation + 1800) return 0;
  const bool inside = built && wall.cx() >= built->x0 && wall.cx() <= built->x1 && wall.cy() >= built->y0 && wall.cy() <= built->y1;
  return inside && wall.z1 > storeys.front().elevation + 300 ? 0 : -1;
}
// The plan the building's walls take up: those that stand on a storey, or are a storey high.
std::optional<Box> wallsPlan(const Document& document, const std::vector<SeismicStorey>& storeys) {
  std::optional<Box> out;
  for (const auto& o : document.objects()) {
    if (attr(o, "kind") != "wall") continue;
    const auto b = boxOf(document, o);
    if (!b || wallStorey(storeys, *b, std::nullopt) < 0) continue;
    if (!out) out = *b;
    else out->x0 = std::min(out->x0, b->x0), out->y0 = std::min(out->y0, b->y0), out->x1 = std::max(out->x1, b->x1), out->y1 = std::max(out->y1, b->y1);
  }
  return out;
}
}  // namespace

double WallFace::headAt(double t) const {
  if (head.empty()) return z1;
  const Piece* at = &head.front();
  for (const Piece& p : head)
    if (p.from <= t) at = &p;
  return at->high + at->slope * (std::clamp(t, at->from, at->to) - at->from);
}
double WallFace::lowestHead() const {
  double low = z1;
  for (const Piece& p : head) low = std::min({low, p.high, p.high + p.slope * (p.to - p.from)});
  return low;
}
double WallFace::areaM2(double from, double to, double low, double high) const {
  from = std::max(from, t0), to = std::min(to, t1), low = std::max(low, z0);
  if (to <= from || high <= low) return 0.0;
  if (head.empty()) return (to - from) * std::max(0.0, std::min(high, z1) - low) / 1e6;
  double sum = 0;
  for (const Piece& p : head) {
    const double a = std::max(from, &p == &head.front() ? t0 : p.from), b = std::min(to, &p == &head.back() ? t1 : p.to);
    if (b <= a) continue;
    std::vector<double> cuts{a, b};  // where the head passes `low` and `high`: straight between them
    if (std::abs(p.slope) > 1e-9)
      for (const double z : {low, high})
        if (const double t = p.from + (z - p.high) / p.slope; t > a && t < b) cuts.push_back(t);
    std::sort(cuts.begin(), cuts.end());
    const auto tall = [&](double t) { return std::max(0.0, std::min(high, p.high + p.slope * (t - p.from)) - low); };
    for (std::size_t i = 1; i < cuts.size(); ++i) sum += (cuts[i] - cuts[i - 1]) * tall((cuts[i] + cuts[i - 1]) / 2);
  }
  return sum / 1e6;
}

std::vector<WallGap> wallGaps(const Document& document, const Object& wall, const WallFace& face) {
  std::vector<WallGap> gaps;
  const auto made = Modeler::openingsIn(document, wall.id);
  if (!made.ok()) return gaps;
  for (const auto& o : made.value()) {
    const double t = face.along(o.center.X(), o.center.Y());
    const WallGap g{std::max(face.t0, t - o.width / 2), std::min(face.t1, t + o.width / 2), std::max(face.z0, o.bottom), std::min(face.z1, o.bottom + o.height)};
    if (g.t1 - g.t0 > 0.5 && g.z1 - g.z0 > 0.5) gaps.push_back(g);
  }
  return gaps;
}

std::optional<WallFace> wallFace(const Document& document, const Object& wall) {
  const auto b = boxOf(document, wall);
  const auto line = construction::wallReferenceLine(wall, document);
  if (!b || !line || std::abs(line->Direction().Z()) > 1e-6) return std::nullopt;
  WallFace f;
  f.px = line->Location().X(), f.py = line->Location().Y(), f.ux = line->Direction().X(), f.uy = line->Direction().Y();
  f.z0 = b->z0, f.z1 = b->z1;
  if (wall.attributes.count("sill_skirt"))
    if (const auto foot = Modeler::wallFootZ(document, wall)) f.z0 = std::max(f.z0, *foot);
  f.t0 = 1e300, f.t1 = -1e300;
  double c0 = 1e300, c1 = -1e300;
  const auto across = [&](double x, double y) { return (x - f.px) * f.uy - (y - f.py) * f.ux; };
  for (const double x : {b->x0, b->x1})
    for (const double y : {b->y0, b->y1}) {
      f.t0 = std::min(f.t0, f.along(x, y)), f.t1 = std::max(f.t1, f.along(x, y));
      c0 = std::min(c0, across(x, y)), c1 = std::max(c1, across(x, y));
    }
  if (std::min(std::abs(f.ux), std::abs(f.uy)) > 1e-3) return f;  // (its box is wider than it is: level, as before)
  // The edges of its two faces, seen along the thickness: the highest over each place is the head there.
  struct Edge {
    double t0, z0, t1, z1;
  };
  std::vector<Edge> edges[2];
  std::vector<double> cuts{f.t0, f.t1};
  const double middle = (c0 + c1) / 2;
  for (TopExp_Explorer e(document.worldShape(wall), TopAbs_EDGE); e.More(); e.Next()) {
    const BRepAdaptor_Curve c(TopoDS::Edge(e.Current()));
    const int steps = c.GetType() == GeomAbs_Line ? 1 : 12;
    gp_Pnt p = c.Value(c.FirstParameter());
    for (int k = 1; k <= steps; ++k) {
      const gp_Pnt q = c.Value(c.FirstParameter() + (c.LastParameter() - c.FirstParameter()) * k / steps);
      const double a = f.along(p.X(), p.Y()), d = f.along(q.X(), q.Y()), s = across(p.X(), p.Y()) - middle, u = across(q.X(), q.Y()) - middle;
      cuts.push_back(a), cuts.push_back(d);
      if (std::abs(a - d) > 0.5 && s * u > 0) edges[s > 0].push_back(a < d ? Edge{a, p.Z(), d, q.Z()} : Edge{d, q.Z(), a, p.Z()});
      p = q;
    }
  }
  std::sort(cuts.begin(), cuts.end());
  const auto highest = [&](double t) {
    double sum = 0;
    int n = 0;
    for (const auto& side : edges) {
      double z = -1e300;
      for (const Edge& e : side)
        if (t >= e.t0 && t <= e.t1) z = std::max(z, e.z0 + (e.z1 - e.z0) * (t - e.t0) / (e.t1 - e.t0));
      if (z > f.z0) sum += z, ++n;
    }
    return n ? std::optional<double>(sum / n) : std::nullopt;
  };
  double low = 1e300, high = -1e300;
  std::vector<bool> open;  // nothing over that place: an opening through the head
  for (std::size_t i = 1; i < cuts.size(); ++i) {
    const double a = cuts[i - 1], c = cuts[i];
    if (c - a < 0.5) continue;
    const auto za = highest(a + (c - a) / 4), zc = highest(c - (c - a) / 4);
    const double slope = za && zc ? (*zc - *za) / ((c - a) / 2) : 0.0, at = za && zc ? *za - slope * (c - a) / 4 : 0.0;
    f.head.push_back({a, c, at, slope});
    open.push_back(!za || !zc);
  }
  const auto level = [&] {
    low = 1e300, high = -1e300;
    for (std::size_t i = 0; i < f.head.size(); ++i)
      if (!open[i]) {
        const double other = f.head[i].high + f.head[i].slope * (f.head[i].to - f.head[i].from);
        low = std::min({low, f.head[i].high, other}), high = std::max({high, f.head[i].high, other});
      }
    return high - low < 1.0;
  };
  if (!level())
    if (const auto list = Modeler::openingsIn(document, wall.id); list.ok()) {
      for (const auto& o : list.value()) {
        const double t = f.along(o.center.X(), o.center.Y());
        for (std::size_t i = 0; i < f.head.size(); ++i) {
          const double m = (f.head[i].from + f.head[i].to) / 2;
          if (std::abs(m - t) < o.along / 2 && !open[i] && f.head[i].high + f.head[i].slope * (m - f.head[i].from) <= o.bottom + o.height + 1) open[i] = true;
        }
      }
      for (std::size_t i = 0; i < f.head.size(); ++i) {  // straight on over them
        if (!open[i]) continue;
        std::size_t to = i;
        while (to + 1 < f.head.size() && open[to + 1]) ++to;
        const bool before = i > 0, after = to + 1 < f.head.size();
        if (!before && !after) return f.head.clear(), f;
        const double last = before ? f.head[i - 1].high + f.head[i - 1].slope * (f.head[i - 1].to - f.head[i - 1].from) : f.head[to + 1].high;
        const double next = after ? f.head[to + 1].high : last, from = f.head[i].from, length = f.head[to].to - from;
        for (std::size_t k = i; k <= to; ++k)
          f.head[k].slope = (next - last) / length, f.head[k].high = last + f.head[k].slope * (f.head[k].from - from), open[k] = false;
      }
    }
  if (level()) f.head.clear();  // (an ordinary wall: its box, as before)
  return f;
}

bool StairPlan::holds(double x, double y) const {
  for (const auto& p : treads) {
    bool inside = false;
    for (std::size_t i = 0, j = p.size() - 1; i < p.size(); j = i++)
      if ((p[i].second > y) != (p[j].second > y) && x < (p[j].first - p[i].first) * (y - p[i].second) / (p[j].second - p[i].second) + p[i].first) inside = !inside;
    if (inside) return true;
  }
  return false;
}

std::vector<StairPlan> stairPlans(const Document& document) {
  std::vector<StairPlan> out;
  for (const auto& o : document.objects()) {
    if (attr(o, "kind") != "stair") continue;
    const auto spec = stairInWorld(document, o);
    if (!spec) continue;
    const auto made = geom::makeStair(*spec);
    if (!made) continue;
    StairPlan plan;
    plan.id = o.id, plan.z = spec->base + spec->rise;
    const auto outlines = Modeler::enclosedOutlines(document, plan.z);  // an outside stair is no floor of the house
    for (const auto& t : made->treads) {
      double x = 0, y = 0;
      std::vector<std::pair<double, double>> loop;
      for (const gp_Pnt& p : t.outline) loop.emplace_back(p.X(), p.Y()), x += p.X() / static_cast<double>(t.outline.size()), y += p.Y() / static_cast<double>(t.outline.size());
      const bool within = std::any_of(outlines.begin(), outlines.end(), [&](const auto& q) {
        bool in = false;
        for (std::size_t i = 0, j = q.size() - 1; i < q.size(); j = i++)
          if ((q[i].Y() > y) != (q[j].Y() > y) && x < (q[j].X() - q[i].X()) * (y - q[i].Y()) / (q[j].Y() - q[i].Y()) + q[i].X()) in = !in;
        return in;
      });
      if (loop.size() >= 3 && within) plan.treads.push_back(std::move(loop));
    }
    if (!plan.treads.empty()) out.push_back(std::move(plan));
  }
  return out;
}

std::vector<SeismicWallShare> seismicWallShares(const Document& document, const std::vector<SeismicStorey>& storeys) {
  std::vector<SeismicWallShare> out;
  const std::size_t n = storeys.size();
  const std::optional<Box> built = wallsPlan(document, storeys);
  const UndrawnWalls undrawnWalls(document);
  std::map<ObjectId, double> bearings;
  for (const auto& roof : construction::roofsToFit(document, gp_Trsf())) bearings[roof.id] = roof.bearing;
  for (const auto& o : document.objects()) {
    if (attr(o, "kind") != "wall") continue;
    auto b = boxOf(document, o);
    const auto face = b ? wallFace(document, o) : std::nullopt;
    if (!face) {
      if (const int s = b ? seismicStoreyAt(storeys, b->z0) : -1; s >= 0)
        out.push_back({o.id, static_cast<std::size_t>(s), false, 0.0, false, "要確認：壁「" + o.name + "」は線が読めないので、この壁の重さは入っていません"});
      continue;
    }
    b->z0 = face->z0;
    // A wall drawn through storeys (more than 300 mm past the floor above) is taken storey by storey, not as one tall
    // wall of its lowest one.
    // Lane structmerge1 (codereview1, structaudit1): a wall whose foot is under the lowest storey (a 土間, a garage) is weighed from
    // its foot; from much lower (a basement's wall drawn up through it) from the floor only.
    const int first = wallStorey(storeys, *b, built);
    double from = b->z0;
    if (first == 0 && from < storeys.front().elevation - 1000) from = storeys.front().elevation;
    for (int at = first; at >= 0 && from < b->z1 - 1; ++at) {
      const auto s = static_cast<std::size_t>(at);
      const bool through = s + 1 < n && b->z1 > storeys[s + 1].elevation + 300;
      const double to = through ? storeys[s + 1].elevation : b->z1;
      // Lane structload1: the storey's height goes up to the eaves; what a sloping head has over them (the 妻's triangle) is all the upper half's.
      double tall = to;
      if (!through && !face->head.empty()) {
        const auto roof = bearings.find(attr(o, "top_roof"));
        tall = std::clamp(roof != bearings.end() ? roof->second : face->lowestHead(), from, to);
      }
      const double middle = (from + tall) / 2, lower = face->areaM2(face->t0, face->t1, from, middle), upper = face->areaM2(face->t0, face->t1, middle, to);
      from = std::max(from, to);
      if (upper > 0) out.push_back({o.id, s, false, upper, false, {}});
      if (s >= 1 && lower > 0) out.push_back({o.id, s - 1, true, lower, false, {}});
      if (!through) {  // lane gable2: up to the roof, where it is not drawn so
        const UndrawnOver above = undrawnOver(undrawnWalls, o, *face);
        if (const double more = above.areaM2(face->t0, face->t1); more > 0) out.push_back({o.id, s, false, more, true, {}});
        if (!above.unreadRoof.empty()) out.push_back({o.id, s, false, 0.0, true, undrawnLacks(above.unreadRoof)});
        break;
      }
    }
  }
  return out;
}

std::vector<RoofSideWall> wallsUnderRoofs(const Document& document, const std::vector<SeismicStorey>& storeys) {
  std::vector<RoofSideWall> out;
  const UndrawnWalls undrawnWalls(document);
  const std::optional<Box> built = wallsPlan(document, storeys);
  for (const auto& o : document.objects()) {
    if (attr(o, "kind") != "wall") continue;
    const auto face = wallFace(document, o);
    auto b = face ? boxOf(document, o) : std::nullopt;
    if (!b) continue;
    b->z0 = face->z0;
    int s = wallStorey(storeys, *b, built);
    if (s < 0) continue;
    while (s + 1 < static_cast<int>(storeys.size()) && b->z1 > storeys[static_cast<std::size_t>(s) + 1].elevation + 300) ++s;
    const UndrawnOver above = undrawnOver(undrawnWalls, o, *face);
    for (std::size_t k = 0; k < above.gap.size(); ++k) {  // a piece per stretch
      if (above.gap[k] <= 0) continue;
      RoofSideWall r;
      r.wall = o.id, r.storey = static_cast<std::size_t>(s), r.head = 1e300;
      const double from = above.t0 + static_cast<double>(k) * above.step;
      r.x0 = face->px + from * face->ux, r.y0 = face->py + from * face->uy;
      for (; k < above.gap.size() && above.gap[k] > 0; ++k) {
        const double t = above.t0 + (static_cast<double>(k) + 0.5) * above.step, m2 = above.gap[k] * above.step / 1e6;
        r.parts.push_back({face->px + t * face->ux, face->py + t * face->uy, m2});
        r.areaM2 += m2, r.head = std::min(r.head, face->headAt(t));
      }
      const double to = above.t0 + static_cast<double>(k) * above.step;
      r.x1 = face->px + to * face->ux, r.y1 = face->py + to * face->uy;
      out.push_back(std::move(r));
    }
  }
  return out;
}

std::vector<double> unroofedAreas(const Document& document, const std::vector<SeismicStorey>& storeys, std::vector<double>* courts) {
  if (courts) courts->assign(storeys.size(), 0.0);
  using Plan = std::vector<std::vector<gp_Pnt>>;
  const std::size_t n = storeys.size();
  std::vector<double> out(n, 0.0);
  std::vector<Plan> plans;
  for (const SeismicStorey& s : storeys) plans.push_back(Modeler::enclosedOutlines(document, s.elevation));
  const auto in = [](const Plan& plan, double x, double y) {
    for (const auto& p : plan) {
      bool inside = false;
      for (std::size_t i = 0, j = p.size() - 1; i < p.size(); j = i++)
        if ((p[i].Y() > y) != (p[j].Y() > y) && x < (p[j].X() - p[i].X()) * (y - p[i].Y()) / (p[j].Y() - p[i].Y()) + p[i].X()) inside = !inside;
      if (inside) return true;
    }
    return false;
  };
  const auto within = [](const construction::RoofFitLoop& p, double x, double y) {
    bool inside = false;
    for (std::size_t i = 0, j = p.size() - 1; i < p.size(); j = i++)
      if ((p[i].y > y) != (p[j].y > y) && x < (p[j].x - p[i].x) * (y - p[i].y) / (p[j].y - p[i].y) + p[i].x) inside = !inside;
    return inside;
  };
  const auto roofs = construction::roofsToFit(document, gp_Trsf());
  std::vector<Box> decks;  // a roof balcony: its floor is a part of its own (seismicOtherParts)
  for (const auto& o : document.objects())
    if (attr(o, "kind") == "balcony")
      if (const auto b = boxOf(document, o)) decks.push_back(*b);
  for (std::size_t s = 0; s < n; ++s) {
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
    for (const auto& p : plans[s])
      for (const gp_Pnt& q : p) x0 = std::min(x0, q.X()), y0 = std::min(y0, q.Y()), x1 = std::max(x1, q.X()), y1 = std::max(y1, q.Y());
    if (x1 <= x0 || y1 <= y0) continue;
    const double cell = std::max(100.0, std::sqrt((x1 - x0) * (y1 - y0) / 2.0e5));
    const auto open = [&](double x, double y) {  // of this storey, under no other
      if (!in(plans[s], x, y)) return false;
      for (std::size_t t = s + 1; t < n; ++t)
        if (in(plans[t], x, y)) return false;
      return true;
    };
    // Lane topublic: a 中庭 is enclosed by walls too. As the frame reads it (leaveCourtsOut): the storey has rooms, none of them is there, and no inner
    // wall is round it. Anything less sure stays a place with no roof.
    std::vector<char> court(plans[s].size(), 0);
    const double floor = storeys[s].elevation;
    std::vector<gp_Pnt2d> rooms;
    for (const RoomInfo& r : Modeler::roomsIn(document))
      if (r.at.Z() > floor - 300 && r.at.Z() < floor + 1500) rooms.emplace_back(r.at.X(), r.at.Y());
    for (std::size_t k = 0; k < plans[s].size() && !rooms.empty(); ++k) {
      const auto& p = plans[s][k];
      const Plan one{p};
      court[k] = std::none_of(rooms.begin(), rooms.end(), [&](const gp_Pnt2d& r) { return in(one, r.X(), r.Y()); });
      for (const auto& o : document.objects()) {
        if (!court[k]) break;
        if (attr(o, "kind") != "wall" || attr(o, "wall_type").rfind("interior", 0) != 0) continue;
        const auto b = boxOf(document, o);
        if (!b || b->z1 < floor + 300 || b->z0 > floor + 1500) continue;
        for (std::size_t i = 0, j = p.size() - 1; i < p.size() && court[k]; j = i++) {  // along one of its sides, for 300 mm at least
          const double ax = std::min(p[i].X(), p[j].X()), bx = std::max(p[i].X(), p[j].X()), ay = std::min(p[i].Y(), p[j].Y()), by = std::max(p[i].Y(), p[j].Y());
          const double overX = std::min(bx, b->x1) - std::max(ax, b->x0), overY = std::min(by, b->y1) - std::max(ay, b->y0);
          if (overX > -50 && overY > -50 && std::max(overX, overY) > 300) court[k] = 0;
        }
      }
    }
    const auto inCourt = [&](double x, double y) {
      for (std::size_t k = 0; k < plans[s].size(); ++k)
        if (court[k] && in(Plan{plans[s][k]}, x, y)) return true;
      return false;
    };
    const bool anyCourt = std::any_of(court.begin(), court.end(), [](char c) { return c != 0; });
    int cells = 0, courtCells = 0;
    for (double y = y0 + cell / 2; y < y1; y += cell)
      for (double x = x0 + cell / 2; x < x1; x += cell) {
        if (!open(x, y)) continue;
        // 200 mm in from the edges: storeys drawn a little off one another leave slivers.
        if (!open(x - 200, y - 200) || !open(x + 200, y - 200) || !open(x - 200, y + 200) || !open(x + 200, y + 200)) continue;
        bool covered = false;
        for (const auto& r : roofs) {  // (the eaves of a roof that bears on a higher storey are no roof of this one)
          const int at = seismicStoreyAt(storeys, r.bearing - 300);
          if (at < static_cast<int>(s)) continue;
          if (at == static_cast<int>(s) ? r.planeAt(x, y) >= 0 : within(r.outline, x, y)) { covered = true; break; }
        }
        for (const Box& b : decks) covered = covered || (b.z1 > storeys[s].elevation + 1500 && x > b.x0 && x < b.x1 && y > b.y0 && y < b.y1);
        if (!covered) ++(anyCourt && inCourt(x, y) ? courtCells : cells);
      }
    out[s] = cells * cell * cell / 1e6;
    if (courts) (*courts)[s] = courtCells * cell * cell / 1e6;
  }
  return out;
}

namespace {
// A part made a component keeps its kind inside the definition: no measure here reads it.
std::string kindInside(const Document& document, const Object& o) {
  const auto* instance = std::get_if<ComponentInstance>(&o.recipe.base);
  const ComponentDefinition* definition = instance ? document.findDefinition(instance->definitionId) : nullptr;
  if (!definition || !attr(o, "kind").empty()) return "";
  std::string found;
  for (const Object& part : definition->objects)
    if (const std::string kind = attr(part, "kind"); kind == "roof" || (kind == "wall" && found.empty())) found = kind;
  return found;
}
}  // namespace

std::string seismicStoreyLoads(const Document& document, const std::vector<SeismicStorey>& storeys, bool timbersApart) {
  const auto given = loadInputsOf(document);
  const std::size_t n = storeys.size();
  std::vector<json> parts(n, json::array()), missing(n, json::array());
  std::vector<double> total(n, 0.0);  // N
  const auto add = [&](std::size_t s, const std::string& what, const std::string& name, double unit, double areaM2, const std::string& basis) {
    total[s] += unit * areaM2;
    parts[s].push_back({{"part", what}, {"name", name}, {"unit_n_m2", unit}, {"area_m2", std::round(areaM2 * 100) / 100},
                        {"kn", std::round(unit * areaM2) / 1000}, {"basis", basis}});
  };
  const auto miss = [&](std::size_t s, const std::string& text) {
    for (const auto& m : missing[s])
      if (m == text) return;
    missing[s].push_back(text);
  };
  // The storey a height is in: the highest whose floor is at or below it (100 mm allowed), or -1 under the 1st.
  const auto storeyAt = [&](double z) { return seismicStoreyAt(storeys, z); };
  // 屋根・もや: each roof the roof tool made, to the storey it bears on.
  std::set<std::string> read;
  bool topRoofed = false, allRead = true;
  for (auto& roof : construction::roofsToFit(document, gp_Trsf())) {
    read.insert(roof.id);
    const int s = storeyAt(roof.bearing - 300);
    if (s < 0) continue;
    topRoofed = topRoofed || s + 1 == static_cast<int>(n);
    const Object* o = document.find(roof.id);
    const std::string key = "roof:" + (o ? attr(*o, "roof_type") : std::string());
    double slope = 0;
    for (const auto& p : roof.planes) slope += p.planArea() * std::sqrt(1 + p.slope() * p.slope());
    slope /= 1e6;
    const auto u = static_cast<std::size_t>(s);
    const Value v = valueOf(given, key, false);
    if (!v.known) miss(u, "屋根「" + roof.name + "」の重さ：" + labelOf(key) + " に当たる令第84条の行か、値と出典が入っていません");
    else add(u, "屋根", roof.name + "（" + labelOf(key) + "）", v.value, slope, v.text + " × 屋根面 " + num(slope, 2) + "㎡（軒の出を含む）");
    const auto [purlins, widest] = roofPurlinSupports(document, roof);
    if (const Value chosen = valueOf(given, "purlin", false); chosen.from == "given" && chosen.known) {
      add(u, "もや", roof.name + "（選んだ行・値）", chosen.value, slope, chosen.text + " × 屋根面 " + num(slope, 2) + "㎡");
    } else if (purlins == 0) {
      const RoofTimber timbers = timbersApart ? RoofTimber{} : roofTimberOf(document, roof.id);  // lane wronganswer1
      if (const std::string why = timbers.missing(roof.name); !why.empty()) miss(u, why);
      else if (timbers.m3 > 0) add(u, "もや", roof.name + "（母屋なし。小屋組の材の体積で）", timbers.newtons() / slope, slope, timbers.text());
      else parts[u].push_back({{"part", "もや"}, {"name", roof.name}, {"unit_n_m2", 0}, {"area_m2", std::round(slope * 100) / 100}, {"kn", 0}, {"to_confirm", !timbersApart},
                               {"basis", timbersApart ? "この屋根の下に母屋・棟木がありません（小屋組の材は「小屋組の横架材」の行で数えます）" : kNoRoofTimber}});
    } else if (widest > 4000 + 1) {
      miss(u, "屋根「" + roof.name + "」のもや：支点間の距離が " + num(widest, 0) + " mm で、令第84条の表（4 m 以下まで）に行がありません（荷重の「木造のもや」に値と出典を入れます）");
    } else {
      const auto* row = loadTableRow(widest <= 2000 + 1 ? "purlin_2m" : "purlin_4m");
      add(u, "もや", roof.name + "（母屋・棟木 " + std::to_string(purlins) + " 本、支点間 最大 " + num(widest, 0) + " mm）", row->value, slope,
          "令第84条 " + row->part + " " + row->name + " " + num(row->value, 0) + " N/㎡ × 屋根面 " + num(slope, 2) + "㎡");
    }
  }
  for (const auto& o : document.objects())
    if (attr(o, "kind") == "roof" && !read.count(o.id) && n > 0) {
      topRoofed = true;  // named here
      allRead = false;
      miss(n - 1, "屋根「" + o.name + "」：形が手で変えられていて、屋根面の面積と載る階が読めません");
    }
  const std::optional<Box> built = wallsPlan(document, storeys);
  for (const auto& o : document.objects()) {  // lane structaudit2: a wall or a roof made a component was left out in silence
    const std::string inside = n > 0 ? kindInside(document, o) : std::string();
    const auto b = inside.empty() ? std::nullopt : boxOf(document, o);
    if (!b) continue;
    const int s = inside == "roof" ? std::max(0, storeyAt(b->z0 - 300)) : wallStorey(storeys, *b, built);
    if (s < 0) continue;  // a fence
    if (inside == "roof") topRoofed = topRoofed || s + 1 == static_cast<int>(n), allRead = false;
    miss(static_cast<std::size_t>(s), (inside == "roof" ? "屋根「" : "壁「") + o.name + "」：部品（コンポーネント）になっていて、重さを数えられません（部品をほどくと数えます）");
  }
  // Lane codereview1: a top storey under no roof is not a storey without a roof's weight.
  // Lane structmerge1: 「no_roof」 is that same text, for the checks where その他の荷重 can stand for the roof (its source says 「屋根」).
  const std::string noRoof = n > 0 && !topRoofed ? storeys[n - 1].name + "に載る屋根がモデルにありません（屋根の重さを数えていません。陸屋根などを別の形で描いた時も）。" +
                                                      "屋根をモデルに作るか、階の「その他の荷重」に屋根の重さ kN を入れて、出典に「屋根」と書きます"
                                                 : std::string();
  if (!noRoof.empty()) miss(n - 1, noRoof);
  // Lane structaudit2: every storey, not the top one only: a 下屋 with no roof over it was 「計算済み」 without that roof's weight.
  std::vector<std::string> roofless(n);
  if (n > 0) roofless[n - 1] = noRoof;
  if (allRead && n > 0) {
    std::vector<double> courts;
    const std::vector<double> bare = unroofedAreas(document, storeys, &courts);
    for (std::size_t s = 0; s < n; ++s) {
      if (courts[s] > 0.5)
        parts[s].push_back({{"part", "中庭"}, {"name", "中庭と読んだ所"}, {"unit_n_m2", 0}, {"area_m2", std::round(courts[s] * 100) / 100}, {"kn", 0}, {"to_confirm", true},
                            {"basis", "室も屋根も無く、外壁に囲まれた所なので、中庭と読みました（床と屋根の重さはありません。室なら室の印を置き、屋根を作ります）"}});
      if (!(bare[s] > 0.5) || !roofless[s].empty()) continue;
      roofless[s] = storeys[s].name + "の、上に階の無い所の約 " + num(bare[s], 1) + " ㎡ に載る屋根がモデルにありません（下屋の屋根など。屋根の重さを数えていません。陸屋根などを別の形で描いた時も）。"
                                      "屋根をモデルに作るか、階の「その他の荷重」に屋根の重さ kN を入れて、出典に「屋根」と書きます";
      miss(s, roofless[s]);
    }
  }
  // 天井: each storey's floor area as its ceiling.
  const Value ceiling = valueOf(given, "ceiling", false);
  for (std::size_t s = 0; s < n; ++s) {
    if (storeys[s].floorM2 <= 0) {
      miss(s, storeys[s].name + "の床面積（天井の面積に使います）");
      continue;
    }
    // Lane seismic1: the ceiling's own area where the caller gives it (吹抜け: the upper storey's ceiling covers it).
    const bool own = storeys[s].ceilingM2 >= 0 && std::abs(storeys[s].ceilingM2 - storeys[s].floorM2) > 0.005;
    const double area = own ? storeys[s].ceilingM2 : storeys[s].floorM2;
    if (!ceiling.known) miss(s, "天井の重さ：天井に当たる令第84条の行か、値と出典が入っていません");
    else add(s, "天井", storeys[s].name + "の天井", ceiling.value, area, ceiling.text + " × 天井面 " + num(area, 2) + "㎡（" + storeys[s].name + "の床面積" + (own ? "を吹抜けの分だけ直した面積" : "") + "）");
  }
  // 床・床ばり・積載 of the 2nd storey and up, to the storey below.
  // The floor beams' spans: each beam (胴差・床梁・梁・大梁) cut at the posts under it or through it (a beam crossing it is not
  // taken as a support: the span read is the longer, the row the heavier).
  // Lane wallsfirst3: over 8 m that way (no row in the table, and the storeys' weights and the wall quantity stopped there): the
  // spans with the crossing beams that stand on posts of their own on both sides as supports too. The heaviest row (8 m 以下) is
  // then taken, and said: never a lighter one than the posts alone would give.
  struct Beam {
    double z, span, held = 0;
  };
  std::vector<Beam> beams;
  std::vector<Box> posts;
  std::vector<Box> beamBoxes;
  std::map<std::string, Box> hung;
  for (const auto& o : document.objects()) {
    const std::string kind = attr(o, "kind");
    const auto b = boxOf(document, o);
    if (!b) continue;
    if (kind == "column" || kind == "through_column") posts.push_back(*b);
    if (kind != "rim_beam" && kind != "floor_beam" && kind != "beam" && kind != "girder") continue;
    // Lane frameends1: the parts of a beam cut at the one over an opening (hung on its sides) are read as the one they were: a beam it
    // meets is no support here, whether it lies under it or takes it at its side.
    if (const std::string key = attr(o, "frame_key"); !attr(o, "hung_on").empty()) {
      const auto [it, made] = hung.emplace(attr(o, "frame_id") + "|" + key.substr(0, key.find("/part/")), *b);
      if (!made) {
        Box& all = it->second;
        all.x0 = std::min(all.x0, b->x0), all.y0 = std::min(all.y0, b->y0), all.z0 = std::min(all.z0, b->z0);
        all.x1 = std::max(all.x1, b->x1), all.y1 = std::max(all.y1, b->y1), all.z1 = std::max(all.z1, b->z1);
      }
      continue;
    }
    beamBoxes.push_back(*b);
  }
  for (const auto& [key, b] : hung) beamBoxes.push_back(b);
  // where posts hold a beam up, along it (under it, or through it)
  const auto heldAt = [&](const Box& b) {
    const bool alongX = b.x1 - b.x0 >= b.y1 - b.y0;
    std::vector<double> at;
    for (const auto& c : posts) {
      if (c.z1 < b.z0 - 50 || c.z0 > b.z0 + 1) continue;  // under the beam, or through it
      const double across = alongX ? (c.y0 + c.y1) / 2 : (c.x0 + c.x1) / 2, mid = alongX ? (b.y0 + b.y1) / 2 : (b.x0 + b.x1) / 2;
      const double half = alongX ? (b.y1 - b.y0) / 2 + (c.y1 - c.y0) / 2 : (b.x1 - b.x0) / 2 + (c.x1 - c.x0) / 2;
      if (std::abs(across - mid) <= half) at.push_back(alongX ? (c.x0 + c.x1) / 2 : (c.y0 + c.y1) / 2);
    }
    return at;
  };
  const auto widest = [](std::vector<double> at, double lo, double hi) {
    at.erase(std::remove_if(at.begin(), at.end(), [&](double v) { return v <= lo + 1 || v >= hi - 1; }), at.end());
    at.push_back(lo), at.push_back(hi);
    std::sort(at.begin(), at.end());
    double span = 0;
    for (std::size_t k = 1; k < at.size(); ++k) span = std::max(span, at[k] - at[k - 1]);
    return span;
  };
  for (const auto& b : beamBoxes) {
    const bool alongX = b.x1 - b.x0 >= b.y1 - b.y0;
    const double lo = alongX ? b.x0 : b.y0, hi = alongX ? b.x1 : b.y1;
    std::vector<double> at = heldAt(b);
    Beam read{b.z1, widest(at, lo, hi)};
    read.held = read.span;
    if (read.span > 8001) {
      const double line = alongX ? (b.y0 + b.y1) / 2 : (b.x0 + b.x1) / 2;
      for (const auto& q : beamBoxes) {
        const bool qAlongX = q.x1 - q.x0 >= q.y1 - q.y0;
        // across this one: at its level and not hung on its side (it runs on past it, or this one ends at it), or a 受け梁 it
        // rests on (over a wide door: its top at this one's underside)
        if (qAlongX == alongX || q.z1 < b.z0 - 1 || q.z0 > b.z1 - 1) continue;
        const double from = alongX ? q.y0 : q.x0, to = alongX ? q.y1 : q.x1, where = alongX ? (q.x0 + q.x1) / 2 : (q.y0 + q.y1) / 2;
        const double past = q.z1 <= b.z0 + 1 ? -60 : 100;  // (on a 受け梁's end, over its post, too)
        if (from > line - past || to < line + past) continue;
        const auto own = heldAt(q);
        if (std::any_of(own.begin(), own.end(), [&](double v) { return v < line + 1; }) && std::any_of(own.begin(), own.end(), [&](double v) { return v > line - 1; }))
          at.push_back(where);
      }
      read.held = widest(at, lo, hi);
    }
    beams.push_back(read);
  }
  const Value upper = valueOf(given, "floor_upper", false), live = valueOf(given, "floor_live_seismic", false);
  for (std::size_t s = 1; s < n; ++s) {
    const double area = storeys[s].floorM2;
    if (area <= 0) continue;  // named above
    const std::size_t below = s - 1;
    // Lane structaudit2: a floor drawn over a part of the storey only makes the rest a 吹抜け; the frame's own floor boards tell otherwise.
    double boards = 0;
    for (const auto& o : document.objects())
      if (attr(o, "kind") == "floor_sheathing")
        if (const auto b = boxOf(document, o); b && b->z1 - b->z0 > 1 && b->z1 - b->z0 < 100 && std::abs(b->z1 - storeys[s].elevation) <= 300)
          boards += geom::volume(document.worldShape(o)) / (b->z1 - b->z0) / 1e6;
    // Under half of them: no 吹抜け is that large. Otherwise the drawn floor stands, and the difference is told.
    if (area < boards / 2)
      miss(below, storeys[s].name + "の床：床面積 " + num(area, 2) + " ㎡ より、架構の床板 " + num(boards, 2) + " ㎡ が広く、床の重さと積載荷重が抜けます"
                                    "（床の道具の床が半分に満たない時。残りは吹抜けと読みます。床の形か、架構の床の開口を直します）");
    const std::string open = area >= boards / 2 && boards > area * 1.1 + 2 ? "。架構の床板は " + num(boards, 2) + " ㎡ あり、差は吹抜けと読んで床と積載荷重を数えていません（確かめる）" : std::string();
    if (!upper.known) miss(below, labelOf("floor_upper") + "の重さ：令第84条の床の行（板張・畳敷）か、値と出典が入っていません");
    else add(below, "床", storeys[s].name + "の床", upper.value, area, upper.text + " × 床面 " + num(area, 2) + "㎡（" + storeys[s].name + "の床面積）" + open);
    // 床ばり: by the longest floor beam (胴差・床梁・梁・大梁) at this floor (its whole length: at least the span between its supports).
    double longest = 0, heldLongest = 0;
    const Value chosenBeam = valueOf(given, "floor_beam_upper", false);
    for (const auto& b : beams)
      if (std::abs(b.z - storeys[s].elevation) <= 400) longest = std::max(longest, b.span), heldLongest = std::max(heldLongest, b.held);
    if (chosenBeam.from == "given" && chosenBeam.known) {
      add(below, "床ばり", storeys[s].name + "の床ばり（選んだ行・値）", chosenBeam.value, area, chosenBeam.text + " × 床面 " + num(area, 2) + "㎡");
    } else if (longest <= 0) {
      miss(below, storeys[s].name + "の床ばり：この床の高さに架構の床梁が無く、令第84条の床ばりの行（張り間 4・6・8 m 以下）が選べません（架構を作るか、床の値に入れます）");
    } else {
      const auto* row = loadTableRow(longest <= 4000 + 1 ? "floor_beam_4m" : longest <= 6000 + 1 ? "floor_beam_6m" : longest <= 8000 + 1 || heldLongest <= 8000 + 1 ? "floor_beam_8m" : "");
      if (!row) miss(below, storeys[s].name + "の床ばり：いちばん長い張り間（柱の間）が " + num(longest, 0) + " mm で、令第84条の床ばりの行（8 m 以下まで）にありません（荷重の「床ばり」に値と出典を入れます。AI は set_load_inputs の parts.floor_beam_upper。値と出典は人に聞く）");
      else if (longest > 8000 + 1)
        add(below, "床ばり", storeys[s].name + "の床ばり（床梁は柱の間で " + num(longest, 0) + " mm。柱に載る交わる梁も支えに数えると いちばん長い張り間 " + num(heldLongest, 0) +
                                 " mm なので、表のいちばん重い行（8 m 以下）で数えた。梁の支えは要確認）", row->value, area,
            "令第84条 " + row->part + " " + row->name + " " + num(row->value, 0) + " N/㎡ × 床面 " + num(area, 2) + "㎡");
      else add(below, "床ばり", storeys[s].name + "の床ばり（床梁のいちばん長い張り間 " + num(longest, 0) + " mm。柱の間で読み、交わる梁は支えに数えない）", row->value, area,
               "令第84条 " + row->part + " " + row->name + " " + num(row->value, 0) + " N/㎡ × 床面 " + num(area, 2) + "㎡");
    }
    if (!live.known) miss(below, "床の積載荷重（地震力を計算する場合）が入っていません");
    else add(below, "積載", storeys[s].name + "の床の積載荷重", live.value, area, live.text + " × 床面 " + num(area, 2) + "㎡");
  }
  // 壁: the upper half of each wall to its storey, the lower half to the storey below.
  enum class Whose { Upper, FromAbove, Undrawn };
  std::map<std::tuple<std::size_t, std::string, Whose>, std::pair<double, int>> byType;  // (storey, type, which) -> (m2, halves)
  std::set<std::pair<std::size_t, std::string>> lacks;
  for (const SeismicWallShare& share : seismicWallShares(document, storeys)) {
    if (!share.lacks.empty()) {
      if (lacks.insert({share.storey, share.lacks}).second) parts[share.storey].push_back(lacksPart(share.lacks));
      continue;
    }
    const Object* o = document.find(share.id);
    auto& sum = byType[{share.storey, o ? attr(*o, "wall_type") : std::string(), share.undrawn ? Whose::Undrawn : share.fromAbove ? Whose::FromAbove : Whose::Upper}];
    sum.first += share.areaM2;
    ++sum.second;
  }
  for (const auto& o : document.objects()) {  // a wall seismicWallShares cannot measure is named, not left out
    if (attr(o, "kind") != "wall" || construction::wallReferenceLine(o, document)) continue;
    const auto b = boxOf(document, o);
    if (const int s = b ? wallStorey(storeys, *b, built) : -1; s >= 0)
      miss(static_cast<std::size_t>(s), "壁「" + o.name + "」：形が手で変えられていて（曲がった壁も）、壁の面積が読めません");
  }
  const auto* frame = loadTableRow("wall_frame");
  for (const auto& [at, sum] : byType) {
    const auto& [storey, type, which] = at;
    const bool fromAbove = which == Whose::FromAbove;
    const Value out = valueOf(given, "wall_out:" + type, false), in = valueOf(given, "wall_in:" + type, false);
    if (!out.known) miss(storey, "壁の重さ：" + labelOf("wall_out:" + type) + " に当たる令第84条の行か、値と出典が入っていません");
    if (!in.known) miss(storey, "壁の重さ：" + labelOf("wall_in:" + type) + " に当たる令第84条の行か、値と出典が入っていません");
    if (!out.known || !in.known) continue;
    const double unit = frame->value + out.value + in.value;
    const auto preset = construction::wallType(type);
    const std::string wallName = type.empty() ? std::string("壁の種類が入っていない壁") : "壁「" + (preset ? preset->name : type) + "」";
    if (which == Whose::Undrawn) {
      add(storey, "壁（描いていない妻の壁）", "描いていない妻の壁を足した：" + storeys[storey].name + "の" + wallName + "と同じとみなす（" + std::to_string(sum.second) + " 枚の上）", unit, sum.first,
          num(unit, 0) + " N/㎡ × 壁面 " + num(sum.first, 2) + "㎡（壁の頭から屋根の下の面まで。屋根の形と外壁の線から）");
      continue;
    }
    const std::string whose = fromAbove ? storeys[storey + 1].name + "の壁の下半分" : storeys[storey].name + "の壁の上半分";
    add(storey, "壁", wallName + "（" + whose + "、" + std::to_string(sum.second) + " 枚）", unit, sum.first,
        "令第84条 壁 木造の建築物の壁の軸組 150 ＋ " + out.text + " ＋ " + in.text + " ＝ " + num(unit, 0) + " N/㎡ × 壁面 " + num(sum.first, 2) + "㎡");
  }
  json list = json::array();
  for (std::size_t s = 0; s < n; ++s) {
    const bool ok = missing[s].empty();
    list.push_back({{"floor", storeys[s].id},
                    {"name", storeys[s].name},
                    {"status", ok ? "ok" : "not_evaluated"},
                    {"w_kn", ok ? json(std::round(total[s]) / 1000) : json(nullptr)},
                    {"parts", parts[s]},
                    {"parts_kn", std::round(total[s]) / 1000},
                    {"no_roof", roofless[s]},
                    {"missing", missing[s]}});
  }
  return json{{"storeys", list},
              {"how", "申請 › 構造・材料の入力 › 荷重 で、表の行か、値 N/㎡ と出典を入れます（AI では set_load_inputs）"},
              {"not_included", "入れていない物：桁・小屋梁・小屋束などの小屋組の横架材（屋根の行は「下地及びたるき」まで、もやは別の行）、軒裏（軒天井）の仕上げ、建具（窓・戸）、断熱材、"
                               "設備（太陽光パネルなど）、バルコニー・ポーチ、1階の床（基礎が負担）。入れる時は 壁量 の窓の「その他の荷重 kN」に値と出典を入れます"},
              {"reading", "階への分け方：屋根はその屋根が載る階、天井はその階、2階より上の床（床ばり・積載）は下の階、壁は高さの上半分をその階・下半分を下の階"
                          "（屋根まで斜めに上がる壁は、壁の形のとおりの面積で、軒の高さまでを半分で分け、その上の三角はその階。外壁が軒で終わり屋根まで描かれていない所（妻の三角・片流れの高い側）は、同じ壁が屋根まであると見てその階に足した。1階の下半分は基礎。階をまたぐ壁は階ごとに切って分ける）。開口は壁の面積から引いていません（多め）"},
              {"basis", loadTableBasis()}}
      .dump();
}

}  // namespace sbr::doc
