// docs/lanes/fire.md (A7-1・A8-7). See FireEnvelope.h.
#include "sbr/doc/FireEnvelope.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>
#include <optional>
#include <set>

#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepExtrema_DistShapeShape.hxx>
#include <IntCurvesFace_ShapeIntersector.hxx>
#include <gp_Lin.hxx>
#include <gp_Vec.hxx>
#include <BRep_Builder.hxx>
#include <BRep_Tool.hxx>
#include <TopoDS_Compound.hxx>
#include <Bnd_Box.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Edge.hxx>
#include <TopoDS_Vertex.hxx>
#include <nlohmann/json.hpp>

#include "sbr/ConstructionRoofParts.h"  // lane roofmat1
#include "sbr/Types.h"
#include "sbr/WallTypes.h"
#include "sbr/doc/AtticStorage.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/FireSpread.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"  // lane bugfix5: isFloorLevelName
#include "sbr/doc/Zoning.h"  // lane twozones1

namespace sbr::doc {
namespace {

std::string attr(const Object& object, const char* name) {
  const auto at = object.attributes.find(name);
  return at == object.attributes.end() ? std::string() : at->second;
}

std::string mm(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%.0f", v);
  return b;
}

// The notices as read (the record docs/lanes/fire.md): the dates of the versions.
constexpr const char* kNoticeNote =
    "根拠：建築基準法・同施行令（e-Gov 法令検索、2026-12-02 に読んだ現行の版）、平成12年建設省告示第1359号（防火構造、"
    "令和3年国交省告示第513号の改正後）・第1362号（準防火構造、令和6年国交省告示第221号の改正後）・第1365号・第1361号（屋根）"
    "（国交省 告示データベース、2026-12-02 確認）。選んだ仕様の中身（材料・厚さ・取合いの当て木など）は図と仕様書で確かめます。";

// Severity for joining the rooms' states (the worst first).
int severity(const std::string& state) {
  if (state == "規定外") return 4;
  if (state == "未入力") return 3;
  if (state == "要確認") return 2;
  if (state == "参考値内") return 1;
  return 0;
}

// The storeys' floor levels ("1FL", "2FL" ...), low to high (lane drawcheck §12: a frame's own 「木造架構 1 1FL」 is the same storey;
// lane lawaudit1: the one count of every article, buildingStoreys).
std::vector<FloorLevel> storeys(const Document& document) { return buildingStoreys(document); }

// Lane lawaudit1: 令第136条の2 counts 「階数」 in a 防火地域 (地階も) and 「地階を除く階数」 in a 準防火地域. A basement: a level
// named as one (B1FL・地下1階) or said to be one (FloorLevel::basement).
struct StoreyCount {
  int above = 0, below = 0;
  int all() const { return above + below; }
  std::string text() const {
    return "地上 " + std::to_string(above) + " 階" + (below > 0 ? "・地下 " + std::to_string(below) + " 階" : std::string());
  }
};
StoreyCount storeyCount(const Document& document) {
  StoreyCount n;
  for (const FloorLevel& l : storeys(document)) ++(levelIsBasement(document, l) ? n.below : n.above);
  return n;
}

// Lane lawaudit1: why a 耐火構造 outer wall is a 準耐火構造・防火構造・準防火構造 one: each notice names the next.
constexpr const char* kFireproofWallBasis =
    "耐火構造の外壁は、告示1362号 第1（防火構造とすること）→ 1359号 第1（準耐火構造とすること）→ 1358号 第1（1時間準耐火基準に適合する"
    "構造とすること）→ 令和元年国交省告示195号 第1第3号イ（耐火構造とすること）の順に、それぞれの構造方法に入ります";

}  // namespace

const std::vector<FireSpecOption>& fireSpecOptions() {
  // 告示1359号 第1（外壁）・第2（軒裏）（令和3年513号の改正後）、1362号 第1（準防火構造）、1365号 第1（屋根）.
  // Lane sheets3 (模擬審査 S-8): each option says its 屋内 side (it read 「屋内 同上」, the option above it, on the papers).
  static const std::vector<FireSpecOption> options{
      {"w_qfr", "wall", "fire", "準耐火構造", "告示1359号 第1第1号イ"},
      {"w_ro1", "wall", "fire", "木材の間柱・下地：GW50（0.01以上）又はRW（0.024以上）充填＋せっこうボード12以上／鉄網軽量モルタル15以上",
       "告示1359号 第1第1号ロ(1)"},
      {"w_ro2", "wall", "fire", "木材の間柱・下地：GW50又はRW55（0.03以上）充填＋せっこうボード9以上／窯業系サイディング15以上",
       "告示1359号 第1第1号ロ(2)"},
      {"w_ho_mortar", "wall", "fire",
       "屋内 せっこうボード9.5以上 又は GW・RW75＋合板等4以上／屋外 鉄網モルタル・木ずりしっくい 塗厚20以上",
       "告示1359号 第1第1号ホ(3)(i)(ロ)・(ii)(ロ)"},
      {"w_ho_board", "wall", "fire", "屋内 せっこうボード9.5以上 又は GW・RW75＋合板等4以上／屋外 木毛セメント板・せっこうボード＋モルタル・しっくい15以上",
       "告示1359号 第1第1号ホ(3)(i)(ロ)・(ii)(ハ)"},
      {"w_ho_cement", "wall", "fire", "屋内 せっこうボード9.5以上 又は GW・RW75＋合板等4以上／屋外 硬質木片セメント板12以上", "告示1359号 第1第1号ホ(3)(i)(ロ)・(ii)(ヘ)"},
      {"w_ho_siding", "wall", "fire", "屋内 せっこうボード9.5以上 又は GW・RW75＋合板等4以上／屋外 窯業系サイディング15以上（中空部ありは18以上・中空部を除き7以上）",
       "告示1359号 第1第1号ホ(3)(i)(ロ)・(ii)(ト)"},
      {"w_ho_earth", "wall", "fire", "屋内 せっこうボード9.5以上 又は GW・RW75＋合板等4以上／屋外 土塗壁 塗厚20以上（下見板を張ったものを含む）",
       "告示1359号 第1第1号ホ(3)(i)(ロ)・(ii)(ニ)"},
      {"w_cert_fire", "wall", "fire", "防火構造の大臣認定", "法2条8号の認定", true},
      {"w_1362", "wall", "quasi",
       "準防火構造：屋内 せっこうボード9.5以上 又は GW・RW75＋合板等4以上／屋外 土塗壁・準不燃下地に亜鉛鉄板・準不燃のせっこうボード等（防水）・アルミ板張りペーパーハニカム芯パネル",
       "告示1362号 第1第3号"},
      {"w_cert_quasi", "wall", "quasi", "準防火構造の大臣認定", "法23条の認定", true},
      // Lane firezone2: the 耐火構造 outer wall (法第2条第7号). Its methods are 告示1399号 第1 (令和5年207号で号を付け直した後：
      // 耐力壁の外壁 第5号 2 時間・第6号 1.5 時間・第7号 1 時間、非耐力壁の外壁 第8号 延焼のおそれのある部分・第9号 それ以外).
      // It is also one of the 防火構造・準防火構造・準耐火構造 methods (kFireproofWallBasis, lane lawaudit1).
      {"w_fr", "wall", "fr",
       "耐火構造（耐力壁の外壁 1 時間：最上階から数えた階数が 4 以内の階、非耐力壁の外壁 延焼のおそれのある部分 1 時間・それ以外 30 分）",
       "告示1399号 第1第7号・第8号・第9号"},
      {"e_shielded", "eave", "shielded", "外壁で小屋裏・天井裏と防火上有効に遮る（軒裏の規定は掛からない）", "告示1359号 第2 柱書き"},
      {"e_qfr", "eave", "fire", "準耐火構造", "告示1359号 第2第1号"},
      {"e_mortar", "eave", "fire", "鉄網モルタル・木ずりしっくい 塗厚20以上", "告示1359号 第2第3号（第1第1号ホ(3)(ii)(ロ)）"},
      {"e_board", "eave", "fire", "木毛セメント板・せっこうボード＋モルタル・しっくい15以上", "告示1359号 第2第3号（ホ(3)(ii)(ハ)）"},
      {"e_earth", "eave", "fire", "土塗壁 塗厚20以上", "告示1359号 第2第3号（ホ(3)(ii)(ニ)）"},
      {"e_tile", "eave", "fire", "モルタル＋タイル 合計25以上", "告示1359号 第2第3号（第1第1号ニ(2)(v)）"},
      {"e_cement", "eave", "fire", "セメント板・瓦＋モルタル 合計25以上", "告示1359号 第2第3号（ニ(2)(vi)）"},
      {"e_gb_metal", "eave", "fire", "せっこうボード12以上＋金属板", "告示1359号 第2第3号（ニ(2)(vii)）"},
      {"e_rw_metal", "eave", "fire", "ロックウール保温板25以上＋金属板", "告示1359号 第2第3号（ニ(2)(viii)）"},
      {"e_cert", "eave", "fire", "防火構造（軒裏）の大臣認定", "法2条8号の認定", true},
      {"r_noncomb", "roof", "roof", "不燃材料で造るか、ふく（瓦・金属板・繊維強化セメント板など）", "告示1365号 第1第1号"},
      {"r_qfr", "roof", "roof", "準耐火構造（屋外に面する部分を準不燃材料で造ったもの）", "告示1365号 第1第2号"},
      {"r_cert", "roof", "roof", "屋根の大臣認定（飛び火）", "法62条・法22条の認定", true},
      // Lane drawcheck §12 (ペルソナ 2 G-03): the building by 令第136条の2 (e-Gov の本文で読んだ号の言葉のまま).
      // Lane firezone2: the times of 令第107条 (its table for 第一号 非損傷性; 第二号 遮熱性; 第三号 遮炎性) and 告示1399号.
      {"b_107", "building", "fr",
       "特定主要構造部が令第107条各号（耐火性能：最上階から数えた階数が 4 以内の階の耐力壁・柱・床・はり 1 時間（5 以上の階は同条の表で "
       "1.5〜3 時間）、屋根・階段 30 分、壁・床の遮熱と外壁の遮炎 1 時間（延焼のおそれのある部分以外の非耐力の外壁 30 分、屋根の遮炎 30 分））"
       "＝耐火構造（構造方法 平成12年建設省告示第1399号）、外壁開口部設備が令第109条の2（遮炎性能）の基準",
       "令第136条の2第一号イ・平12建告1399号"},
      {"b_108_4", "building", "fr",
       "特定主要構造部が令第108条の4第1項第1号イ・ロの基準（イ：屋内で発生が予測される火災の火熱で非損傷・遮熱・遮炎、時間は耐火性能"
       "検証法で確かめる。ロ：外壁は周囲の火災 1 時間（延焼のおそれのある部分以外 30 分）で非損傷・遮熱）、外壁開口部設備が令第109条の2 の基準",
       "令第136条の2第一号イ・令第108条の4第1項第一号"},
      // Lane firezone: the times of 令第107条の2 (its table and 第二号・第三号) and the notice of the construction methods.
      {"b_107_2", "building", "qfr",
       "主要構造部が令第107条の2各号（準耐火性能：耐力壁・柱・床・はり 45 分、屋根・階段 30 分、外壁・軒裏の遮熱 45 分（延焼の"
       "おそれのある部分以外の非耐力の外壁・軒裏 30 分））＝準耐火構造（構造方法 平成12年建設省告示第1358号）、外壁開口部設備が"
       "令第109条の2 の基準",
       "令第136条の2第二号イ・平12建告1358号"},
      {"b_109_3_1", "building", "qfr",
       "主要構造部が令第109条の3第一号の基準（外壁が耐火構造、屋根が法第22条第1項の構造、屋根の延焼のおそれのある部分は屋内の火災"
       "で 20 分間 屋外に火炎を出さない：構造方法 平成12年建設省告示第1367号）、外壁開口部設備が令第109条の2 の基準",
       "令第136条の2第二号イ・令第109条の3第一号"},
      {"b_109_3_2", "building", "qfr",
       "主要構造部が令第109条の3第二号の基準（柱・はりが不燃材料、その他の主要構造部が準不燃材料、外壁の延焼のおそれのある部分が"
       "防火構造、屋根が法第22条第1項の構造、床が準不燃材料（3 階以上の床・その直下の天井は 30 分：平成12年建設省告示第1368号））、"
       "外壁開口部設備が令第109条の2 の基準",
       "令第136条の2第二号イ・令第109条の3第二号"},
      {"b_109_3", "building", "qfr", "主要構造部が令第109条の3第一号・第二号の基準、外壁開口部設備が令第109条の2 の基準",
       "令第136条の2第二号イ", false, true},
      {"b_time", "building", "time", "延焼防止時間で確かめる（イに適合すると仮定した時の延焼防止時間以上）", "令第136条の2 各号ロ"},
  };
  return options;
}

std::string fireSpecStructureName(const FireSpecOption& o) {
  if (o.label.rfind("準耐火構造", 0) == 0) return "準耐火構造";
  if (o.label.rfind("耐火構造", 0) == 0) return "耐火構造";
  if (o.part == "building")
    return o.level == "fr" ? "耐火（令第136条の2第一号イ）" : o.level == "qfr" ? "準耐火（令第136条の2第二号イ）" : "延焼防止時間（各号ロ）";
  return o.level == "fire" ? "防火構造" : o.level == "quasi" ? "準防火構造" : o.level == "shielded" ? "小屋裏と遮る" : "告示の仕様";
}

std::string fireSpecBasisWritten(const FireEnvelope& e, const FireSpecOption& o) {
  if (e.building == "b_107_2") {
    if (o.code == "w_qfr") return "告示1358号 第1第3号（耐力壁）・第4号（非耐力壁）";
    if (o.code == "e_qfr") return "告示1358号 第5第2号";
    if (o.code == "e_shielded") return "告示1358号 第5第2号 括弧書き";  // 「外壁によつて小屋裏又は天井裏と防火上有効に遮られているものを除く」
  }
  return o.basis;
}
namespace {
// The 軒裏 shielded by the outer wall (no 防火被覆 asked of it): the notice it is excluded by, as the building is.
std::string shieldedEaveClause(const FireEnvelope& e) {
  return e.building == "b_107_2" ? "告示1358号 第5第2号 の除外" : "告示1359号 第2 の除外";
}
}  // namespace

std::string fireSpecChoiceName(const FireSpecOption& o) {
  if (o.label.rfind("準耐火構造", 0) == 0) return o.label + "（防火構造の構造方法の一つ：" + o.basis + "）";
  if (o.label.rfind("耐火構造", 0) == 0) return o.label + "（" + o.basis + "）";
  if (o.part == "building") return fireSpecStructureName(o) + "｜" + o.label;
  const std::string level = o.level == "fire" ? "防火構造" : o.level == "quasi" ? "準防火構造" : "";
  return (level.empty() ? std::string() : level + "｜") + o.label;
}

// Lane firezone: the parts each 準耐火 option asks for. Times: 令第107条の2 (its table for 第一号 非損傷性; 第二号 遮熱性
// of 壁・床・軒裏; 第三号 遮炎性 of 外壁・屋根). The construction methods: 告示1358号 第1（壁：第1号 耐力の間仕切壁・第2号
// 非耐力の間仕切壁・第3号 耐力の外壁・第4号 非耐力の外壁の延焼のおそれのある部分・第5号 それ以外）・第2（柱）・第3（床）・
// 第4（はり）・第5（第1号 屋根・第2号 軒裏）・第6（階段）. 令第109条の3: its 第一号 and 第二号 as written; 第二号ハ's
// notice 1368号 第1. The person's choices are compared only by what they are (準耐火構造・防火構造・屋根の選択).
std::vector<FireDemand> fireBuildingDemands(const std::string& code) {
  // Lane firezone2: 耐火 by 令第107条 (its table: 最上階及び最上階から数えた階数が 2 以上で 4 以内の階 1 時間・5〜9 1.5 時間・
  // 10〜14 2 時間・15〜19 2 時間（柱・はり 2.5 時間）・20 以上 2 時間（柱・はり 3 時間）、屋根・階段 30 分; 第二号 遮熱 壁・床 1 時間
  // （非耐力壁の外壁の延焼のおそれのある部分以外 30 分）; 第三号 遮炎 外壁 1 時間（同 30 分）・屋根 30 分) and 告示1399号
  // （令和6年国交告231号の改正まで。号は令和5年国交告207号で付け直した後）.
  if (code == "b_107")
    return {
        {"外壁（耐力壁）",
         "非損傷 1 時間（最上階から数えた階数が 4 以内の階。5〜9 は 1.5 時間、10 以上は 2 時間：令第107条第一号の表）・遮熱 1 時間（第二号）・"
         "遮炎 1 時間（第三号）",
         "告示1399号 第1第7号（1 時間。1.5 時間は第6号、2 時間は第5号）", "wall", "fr"},
        {"外壁（非耐力壁）", "延焼のおそれのある部分 遮熱・遮炎 1 時間、それ以外 30 分（令第107条第二号・第三号）",
         "告示1399号 第1第8号・第9号", "wall", "fr"},
        {"屋根", "非損傷 30 分（令第107条第一号の表）・遮炎 30 分（第三号）", "告示1399号 第5", "", ""},
        {"間仕切壁", "耐力壁 非損傷・遮熱 1 時間（4 以内の階。5 以上の階は同条の表）、非耐力壁 遮熱 1 時間（令第107条第一号・第二号）",
         "告示1399号 第1第3号（耐力壁 1 時間。1.5 時間は第2号、2 時間は第1号）・第4号（非耐力壁）", "", ""},
        {"柱", "非損傷 1 時間（4 以内の階。5〜9 は 1.5 時間、10〜14 は 2 時間、15〜19 は 2.5 時間、20 以上は 3 時間：令第107条第一号の表）",
         "告示1399号 第2第4号（1 時間。1.5 時間は第3号、2 時間は第2号、3 時間は第1号）", "", ""},
        {"床", "非損傷 1 時間（4 以内の階。5 以上の階は同条の表）・遮熱 1 時間（令第107条第一号・第二号）",
         "告示1399号 第3第3号（1 時間。1.5 時間は第2号、2 時間は第1号）", "", ""},
        {"はり", "非損傷 1 時間（4 以内の階。5 以上の階は柱と同じ表の時間）（令第107条第一号の表）",
         "告示1399号 第4第4号（1 時間。1.5 時間は第3号、2 時間は第2号、3 時間は第1号）", "", ""},
        {"階段", "非損傷 30 分（令第107条第一号の表）", "告示1399号 第6", "", ""},
    };
  if (code == "b_107_2")
    return {
        {"外壁（耐力壁）", "非損傷 45 分（令第107条の2第一号の表）・遮熱 45 分（第二号）・遮炎 45 分（第三号）", "告示1358号 第1第3号",
         "wall", "qfr"},
        {"外壁（非耐力壁）", "延焼のおそれのある部分 遮熱・遮炎 45 分、それ以外 30 分（令第107条の2第二号・第三号）",
         "告示1358号 第1第4号・第5号", "wall", "qfr"},
        {"軒裏（外壁で小屋裏・天井裏と防火上有効に遮るものを除く）",
         "遮熱 45 分（延焼のおそれのある部分以外は 30 分）（令第107条の2第二号）", "告示1358号 第5第2号", "eave", "qfr"},
        {"屋根（軒裏を除く）", "非損傷 30 分（令第107条の2第一号の表）・遮炎 30 分（第三号）", "告示1358号 第5第1号", "roof", "qfr"},
        {"間仕切壁", "耐力壁 非損傷・遮熱 45 分、非耐力壁 遮熱 45 分（令第107条の2第一号・第二号）", "告示1358号 第1第1号・第2号", "",
         ""},
        {"柱", "非損傷 45 分（令第107条の2第一号の表）", "告示1358号 第2", "", ""},
        {"床", "非損傷 45 分（令第107条の2第一号の表）・遮熱 45 分（第二号）", "告示1358号 第3", "", ""},
        {"はり", "非損傷 45 分（令第107条の2第一号の表）", "告示1358号 第4", "", ""},
        {"階段", "非損傷 30 分（令第107条の2第一号の表）", "告示1358号 第6", "", ""},
    };
  if (code == "b_109_3_1")
    return {
        {"外壁", "耐火構造（令第109条の3第一号）", "耐火構造（法第2条第7号）", "wall", "fr"},
        {"屋根", "法第22条第1項に規定する構造（令第109条の3第一号）", "法第22条第1項", "roof", "roof"},
        {"屋根の延焼のおそれのある部分", "屋内の火災で加熱開始後 20 分間 屋外に火炎を出す原因となるき裂その他の損傷を生じない（令第109条の3第一号）",
         "告示1367号 第1（第一号 準耐火構造、第二号 イ 瓦又は厚さ 4 mm 以上の繊維強化版（スレート波板・スレートボード）でふく・"
         "ロ 木毛セメント板の上に金属板・ハ 金属板。イ・ロは野地板とたるきが準不燃材料か軒裏が防火構造の時、ハは金属板に接する"
         "たるき（無い時はもや）が不燃材料の時）",
         "", ""},
    };
  if (code == "b_109_3_2")
    return {
        {"外壁（延焼のおそれのある部分）", "防火構造（令第109条の3第二号イ）", "防火構造（法第2条第8号）", "wall", "fire"},
        {"屋根", "法第22条第1項に規定する構造（令第109条の3第二号ロ）", "法第22条第1項", "roof", "roof"},
        {"柱・はり（主要構造部）", "不燃材料（令第109条の3第二号）", "", "", ""},
        {"その他の主要構造部", "準不燃材料（令第109条の3第二号）", "", "", ""},
        {"床", "準不燃材料。3 階以上の階の床又はその直下の天井は、屋内の火災で 30 分間 非損傷・遮熱（令第109条の3第二号ハ）",
         "告示1368号 第1", "", ""},
    };
  return {};
}

const FireSpecOption* fireSpecOption(const std::string& code) {
  for (const auto& o : fireSpecOptions())
    if (o.code == code) return &o;
  return nullptr;
}

std::string interiorFireClassName(const std::string& fire) {
  if (fire == "noncombustible") return "不燃材料";
  if (fire == "quasi_noncombustible") return "準不燃材料";
  if (fire == "fire_retardant") return "難燃材料";
  if (fire == "none") return "難燃材料でない";
  return {};
}

bool validInteriorFireClass(const std::string& fire) {
  return fire.empty() || fire == "noncombustible" || fire == "quasi_noncombustible" || fire == "fire_retardant" || fire == "none";
}

std::string kitchenMethodCode(const std::string& method) { return method == "notice251_4" ? std::string("notice251_5") : method; }

std::string shieldedEavesNote(const Document& document) {
  const FireSpecOption* eave = fireSpecOption(fireEnvelopeOf(document).eave);
  if (!eave || eave->level != "shielded") return {};
  return "要確認：軒裏は「外壁で小屋裏・天井裏と防火上有効に遮る」の仕様です。図の外壁の上端は垂木の下までで、垂木の間を野地板までふさぐ材"
         "（面戸など）と軒天はモデルに無く、描いていません。遮る材と納まりを設計者が書き加えます。";
}

FireEnvelope fireEnvelopeOf(const Document& document) {
  FireEnvelope e;
  const auto all = nlohmann::json::parse(document.settings().structuralSpecs, nullptr, false);
  if (!all.is_object() || !all.contains("fire") || !all.at("fire").is_object()) return e;
  const auto& j = all.at("fire");
  const auto text = [&](const char* key) { return j.contains(key) && j.at(key).is_string() ? j.at(key).get<std::string>() : std::string(); };
  e.wall = text("wall");
  e.wallCert = text("wall_cert");
  e.eave = text("eave");
  e.eaveCert = text("eave_cert");
  e.roof = text("roof");
  e.roofCert = text("roof_cert");
  e.source = text("source");
  e.building = text("building");
  if (j.contains("kitchens") && j.at("kitchens").is_object())
    for (const auto& [room, k] : j.at("kitchens").items())
      if (k.is_object()) e.kitchens[room] = {kitchenMethodCode(k.value("method", std::string())), k.value("stove_zone", std::string())};
  return e;
}

std::string fireEnvelopeProblem(const FireEnvelope& e) {
  const auto oneLine = [](const std::string& t) { return t.size() <= 300 && t.find_first_of("\r\n") == std::string::npos; };
  const std::pair<const std::string*, const char*> parts[] = {{&e.wall, "wall"}, {&e.eave, "eave"}, {&e.roof, "roof"}};
  const std::string* certs[] = {&e.wallCert, &e.eaveCert, &e.roofCert};
  const char* names[] = {"外壁", "軒裏", "屋根"};
  for (int i = 0; i < 3; ++i) {
    const std::string& code = *parts[i].first;
    if (!oneLine(*certs[i])) return std::string(names[i]) + "の認定番号は1行、100 字までです";
    if (code.empty()) {
      if (!certs[i]->empty()) return std::string(names[i]) + "の認定番号は、仕様に大臣認定を選んだ時だけ入れます";
      continue;
    }
    const FireSpecOption* o = fireSpecOption(code);
    if (!o || o->part != parts[i].second) return std::string(names[i]) + "の仕様「" + code + "」は選択肢にありません";
    if (o->certified && certs[i]->empty()) return std::string(names[i]) + "は大臣認定を選んだので、認定番号が要ります";
    if (!o->certified && !certs[i]->empty()) return std::string(names[i]) + "の認定番号は、仕様に大臣認定を選んだ時だけ入れます";
  }
  if (!e.building.empty()) {
    const FireSpecOption* o = fireSpecOption(e.building);
    if (!o || o->part != "building") return "建築物の防火上の構造「" + e.building + "」は選択肢にありません";
  }
  if (!oneLine(e.source)) return "資料は1行、100 字までです";
  if ((!e.wall.empty() || !e.eave.empty() || !e.roof.empty() || !e.building.empty()) && e.source.empty())
    return "防火の仕様の資料（仕様書・認定書の名前など）が要ります";
  for (const auto& [room, k] : e.kitchens) {
    if (room.empty()) return "台所の内装：室の id が要ります";
    if (!k.method.empty() && k.method != "standard" && k.method != "notice225" && k.method != "notice251_5")
      return "台所の内装の方法は standard（準不燃材料）・notice225（告示225号）・notice251_5（告示251号 第五号）のどれかです";
    if (!oneLine(k.stoveZone)) return "こんろまわりの仕上げは1行、100 字までです";
    if (k.method != "notice225" && !k.stoveZone.empty()) return "こんろまわりの仕上げは、告示225号を選んだ時だけ入れます";
    // docs/lanes/rules-fire.md: 告示251号 第五号 (旧第四号) rests on equipment the model does not hold: its papers are needed.
    if (k.method == "notice251_5" && e.source.empty())
      return "告示251号 第五号を選んだので、資料（スプリンクラー設備等と排煙設備の図・仕様書など）が要ります";
  }
  return {};
}

std::string fireEnvelopeJson(const FireEnvelope& e) {
  nlohmann::json j = nlohmann::json::object();
  const auto put = [&](const char* key, const std::string& v) {
    if (!v.empty()) j[key] = v;
  };
  put("wall", e.wall);
  put("wall_cert", e.wallCert);
  put("eave", e.eave);
  put("eave_cert", e.eaveCert);
  put("roof", e.roof);
  put("roof_cert", e.roofCert);
  put("source", e.source);
  put("building", e.building);
  nlohmann::json kitchens = nlohmann::json::object();
  for (const auto& [room, k] : e.kitchens) {
    if (k.method.empty() && k.stoveZone.empty()) continue;
    nlohmann::json one = nlohmann::json::object();
    if (!k.method.empty()) one["method"] = k.method;
    if (!k.stoveZone.empty()) one["stove_zone"] = k.stoveZone;
    kitchens[room] = one;
  }
  if (!kitchens.empty()) j["kitchens"] = kitchens;
  return j.dump();
}

// ---------------------------------------------------------------------------------------------------------------
// A7-1: 令128条の4第4項・第128条の5第6項 (read on e-Gov 2026-12-02), 告示225号 (令和2年告示第1593号・令和4年告示第599号の
// 改正後: docs/research/notices_round2.md §2. Since 令和2年 it is not only for a 一戸建ての住宅).

std::string electricKitchensNote(const Document& document) {
  const auto floors = storeys(document);
  const auto outline = projectOutline(document);
  if (floors.size() < 2 || !outline.count("main_use") || outline.at("main_use").find("住宅") == std::string::npos) return {};
  std::string list;
  for (const VentilationPathRow& v : ventilationPaths(document))
    if (v.cooking && v.cookingElectric && v.level != floors.back().name) list += (list.empty() ? "" : "、") + v.level + " " + v.name;
  if (list.empty()) return {};
  return "電気のこんろ等だけの室：" + list + "（火を使用する設備器具として数えない。令・告示の本文ではなく実務の扱いなので、申請先に確かめる）。";
}

std::vector<ObjectId> roomsThroughDoorlessOpenings(const Document& document, const ObjectId& room) {
  std::vector<ObjectId> out;
  const RoomOpeningInputs inputs = roomOpeningsAlone(document);
  const auto from = std::find_if(inputs.rooms.begin(), inputs.rooms.end(), [&](const RoomOpeningInput& r) { return r.room.id == room; });
  if (from == inputs.rooms.end()) return out;
  for (const RoomOpeningInput& to : inputs.rooms) {
    if (to.room.id == room) continue;
    if (std::any_of(from->innerIndices.begin(), from->innerIndices.end(), [&](std::size_t i) {
          return inputs.openings[i].kind == "opening" && std::count(to.innerIndices.begin(), to.innerIndices.end(), i) > 0;
        }))
      out.push_back(to.room.id);
  }
  return out;
}

static PermitCheck kitchenFireCheck(const Document& document) {
  const std::string item = "内装制限（火を使用する室）";
  const auto floors = storeys(document);
  const auto outline = projectOutline(document);
  const std::string use = outline.count("main_use") ? outline.at("main_use") : std::string();
  const bool house = use.find("住宅") != std::string::npos;
  if (!house)
    return {item, "未評価", "主要用途が住宅でない時は、令第128条の4第1〜4項の用途・規模で決まります。ここでは住宅だけを照らします。", {}, true};
  // Lane lawsafe1: no floor level at all is not one storey.
  if (floors.empty())
    return {item, "未評価", "階のレベル（1FL など）が無いので、階数が決められません。階のレベルを登録します（令第128条の4第4項は階数が2以上の住宅）。", {}, true};
  if (floors.size() < 2) return {item, "対象外", "階数が1の住宅は、令第128条の4第4項の対象になりません。", {}};
  const std::string top = floors.back().name;
  const auto rooms = roomSchedule(document).rows;
  const auto given = Modeler::interiorMaterialsOf(document);
  const FireEnvelope envelope = fireEnvelopeOf(document);
  const auto classOf = [&](const std::string& name) {
    for (const auto& g : given)
      if (g.name == name) return g.fire;
    return std::string();
  };
  std::vector<ObjectId> ids;
  std::string list;
  std::string worst = "参考値内";
  bool used225 = false, used251 = false;
  const auto raise = [&](const std::string& state) {
    if (severity(state) > severity(worst)) worst = state;
  };
  for (const VentilationPathRow& v : ventilationPaths(document)) {
    if (!v.cooking || v.level == top) continue;
    // Lane housefix2: a kitchen with electric appliances only (IH) has no fire used in it, as the 火気使用室 row and the
    // sheets' ventilation notes have it: the same house said 「準不燃」 on one paper and 「火を使用しない」 on another.
    if (v.cookingElectric) continue;
    ids.push_back(v.room);
    const RoomRow* room = nullptr;
    for (const RoomRow& r : rooms)
      if (r.id == v.room) room = &r;
    const auto k = envelope.kitchens.find(v.room);
    const bool notice225 = k != envelope.kitchens.end() && k->second.method == "notice225";
    used225 = used225 || notice225;
    // 告示251号 第五号 (旧第四号, 令和6年告示第221号で移った): the walls and ceiling are out of 令128条の5 (第7項); whether the sprinklers and the 排煙設備
    // meet it the model cannot tell, so never a pass (要確認).
    if (k != envelope.kitchens.end() && k->second.method == "notice251_5") {
      used251 = true;
      list += "\n・" + v.level + " " + v.name +
              "（告示251号 第五号）：壁・天井の内装の制限は掛かりません。スプリンクラー設備等と令第126条の3の排煙設備を、図と仕様で確かめる"
              "　→ 要確認";
      raise("要確認");
      continue;
    }
    std::string line = "\n・" + v.level + " " + v.name + (notice225 ? "（告示225号の組合せ）" : "（準不燃材料以上）") + "：";
    std::string state = "参考値内";
    const auto part = [&](const char* what, const std::string& finish) {
      line += std::string(what) + " ";
      if (finish.empty()) {
        line += "仕上げ未入力";
        if (severity("要確認") > severity(state)) state = "要確認";  // what is missing is named in the line
        return;
      }
      const std::string fire = classOf(finish);
      line += finish + "（" + (fire.empty() ? std::string("防火の性能 未入力") : interiorFireClassName(fire)) + "）";
      std::string s = "参考値内";
      if (fire.empty()) s = "要確認";
      else if (!notice225) s = fire == "noncombustible" || fire == "quasi_noncombustible" ? "参考値内" : "規定外";
      else if (fire == "none") s = "要確認";  // 木材等（木材・合板・構造用パネル・パーティクルボード・繊維板。告示1439号）なら可
      if (severity(s) > severity(state)) state = s;
    };
    part("壁", room ? room->wall : std::string());
    line += "／";
    part("天井", room ? room->ceiling : std::string());
    if (notice225) {
      const std::string zone = k->second.stoveZone;
      const std::string fire = zone.empty() ? std::string() : classOf(zone);
      line += "／こんろまわり " + (zone.empty() ? std::string("未入力") : zone + "（" +
                                    (fire.empty() ? std::string("防火の性能 未入力") : interiorFireClassName(fire)) + "）");
      const std::string s = zone.empty() || fire.empty() ? "要確認" : fire == "noncombustible" ? "参考値内" : "規定外";
      if (severity(s) > severity(state)) state = s;
      // 令和2年告示第1593号から、告示225号は用途にかかわらず「内装の制限を受ける調理室等」に使える（令第128条の5
      // 第1〜5項で準不燃が要る室と、ホテル・旅館・飲食店等の厨房を除く）。一戸建て・長屋はこの理由で外さない。
      // ほかの用途（共同住宅など）は、第1〜5項の室でないかをモデルから決められないので要確認。
      if (use.find("一戸建") == std::string::npos && use.find("長屋") == std::string::npos) {
        line += "／令第128条の5第1〜5項で準不燃が要る室でないか確かめる（その室には告示225号は使えない）";
        if (severity("要確認") > severity(state)) state = "要確認";
      }
    }
    // Lane refbuild2: a room only a room_line parts from it is the same room: its walls and ceiling are asked too. Whether
    // something hangs between them the model cannot tell: what is short there is 要確認, never a pass.
    for (const RoomInfo& info : Modeler::roomsIn(document)) {
      if (info.id != v.room) continue;
      for (const auto& to : info.openTo) {
        ids.push_back(to.id);
        const RoomRow* beside = nullptr;
        for (const RoomRow& r : rooms)
          if (r.id == to.id) beside = &r;
        line += "／壁の無い線で分けた「" + to.name + "」も一つの室として：";
        const std::string own = state;
        state = "参考値内";
        part("壁", beside ? beside->wall : std::string());
        line += "・";
        part("天井", beside ? beside->ceiling : std::string());
        const bool short_ = severity(state) > severity("参考値内");
        if (short_) line += "（間に垂れ壁などの仕切りがある時の扱いは、審査で確認）";
        state = short_ && severity("要確認") > severity(own) ? "要確認" : own;
      }
      if (info.openUnnamed) {
        line += "／壁の無い線の向こうに、室の印が無い所があります";
        if (severity("要確認") > severity(state)) state = "要確認";
      }
      // Lane permitreview2 (例題H: キッチン 「準不燃」, 食堂・居間 「対象外」, two openings without doors between them): the law's words
      // do not say when such a pair is one room, so that room's finishes are written here too; short there: 要確認. Not a target
      // (its own cell stays, with the 仕上げ表's note).
      for (const ObjectId& id : roomsThroughDoorlessOpenings(document, v.room)) {
        if (std::any_of(info.openTo.begin(), info.openTo.end(), [&](const auto& to) { return to.id == id; })) continue;
        const auto beside = std::find_if(rooms.begin(), rooms.end(), [&](const RoomRow& r) { return r.id == id; });
        if (beside == rooms.end()) continue;
        line += "／戸の無い開口でつながる「" + beside->name + "」も一つの室と見る扱いなら：";
        const std::string own = state;
        state = "参考値内";
        part("壁", beside->wall);
        line += "・";
        part("天井", beside->ceiling);
        const bool short_ = severity(state) > severity("参考値内");
        if (short_) line += "（別の室とする扱いを、申請先に確かめる）";
        state = short_ && severity("要確認") > severity(own) ? "要確認" : own;
      }
    }
    line += "　→ " + state;
    list += line;
    raise(state);
  }
  // Lane lawsafe1: a stove under the top storey that stands in no closed room (its walls are open, or no room was made there)
  // was not looked at, and the row said there was none.
  const std::vector<Modeler::DeviceInfo> devices = Modeler::devicesIn(document);
  for (const FireRoomRow& r : fireRoomVentilation(document)) {
    if (!r.level.empty() || r.name != "（閉じた室の外）") continue;
    for (const Modeler::DeviceInfo& d : devices) {
      if (d.kind != "cooking_appliance" || d.position.Z() >= floors.back().elevation - 1.0) continue;
      if (std::find(r.devices.begin(), r.devices.end(), d.id) == r.devices.end()) continue;
      ids.push_back(d.id);
      list += "\n・閉じた室の外にあるこんろ等：どの室の物か決められません。壁を閉じて、室を置きます　→ 要確認";
      raise("要確認");
    }
  }
  const std::string electric = electricKitchensNote(document);
  if (ids.empty())  // lane housemerge1: with electric ones only, whether it is under the clause is the authority's to say: not 対象外
    return {item, electric.empty() ? "対象外" : "要確認",
            "最上階以外の階に、こんろ等（火を使用する設備器具）を置いた室がありません（令第128条の4第4項）。" +
                (electric.empty() ? std::string() : "\n" + electric),
            {}, !electric.empty()};
  if (!electric.empty()) raise("要確認");
  std::string details = "階数が2以上の住宅の最上階以外の階にある、火を使用する室：" + list +
                        "\n壁・天井の室内に面する部分を準不燃材料（不燃材料を含む）でします（令第128条の5第6項・第1項第2号イ）。"
                        "材料の防火の性能は「内装材」の表に入れた物で照らしています（認定番号・告示の区分は製品の資料で確かめる）。";
  if (!electric.empty()) details += "\n" + electric;
  if (used225)
    details += "\n告示225号（平成21年国交省告示第225号、令和2年告示第1593号・令和4年告示第599号の改正後）：内装の制限を受ける調理室等"
               "（令第128条の5第1〜5項で準不燃が要る室と、ホテル・旅館・飲食店等の厨房を除く。用途は一戸建ての住宅に限らない）で、"
               "こんろは一口 4.2 kW 以下。同じ室に告示の条件に合わない火を使う設備もある時は準不燃材料にします（国住指第3311号）。"
               "加熱部の中心から水平 25 cm・上 80 cm の範囲は特定不燃材料（平成12年告示第1400号 第1〜8・10・12・13・15〜18号の材料。"
               "アルミニウム・ガラス・壁土と大臣認定の不燃材料は不可。この号の並びは二次資料で読んだ物で、令和4年告示第599号 附則第2条の"
               "官報の本文は未確認）で、"
               "その範囲に壁・天井が入る時は間柱・下地も特定不燃材料。水平 80 cm・上 235 cm の範囲は特定不燃材料（間柱・下地が特定不燃材料でない時は"
               "せっこうボード12.5以上などの仕上げ）、それ以外は難燃材料等。範囲と機器の発熱量は図と機器の資料で確かめます。";
  details += "\n特定主要構造部を耐火構造とした建築物の除外は見ていません。"
             "\n令第128条の5第7項（令和2年国交省告示第251号、令和6年第221号・令和7年第998号で改正）：内装の制限を受ける調理室等は、"
             "同告示の第一号〜第四号では外れません。第五号（スプリンクラー設備等又は消火上有効な措置と、令第126条の3の排煙設備を設けた"
             "部分。令和6年告示第221号で旧第四号から移った）だけが外れます。第五号は、室ごとに「告示251号 第五号」を選んだ時だけ扱い、"
             "要確認にします（設備はモデルから分かりません）。";
  if (used251) details += "\n資料：" + envelope.source;
  details += "\n根拠：告示251号（令和2年3月6日公布・4月1日施行、国交省の条文 PDF https://www.mlit.go.jp/common/001339925.pdf、"
             "2026-12-02 に読んだ。令和6年3月25日第221号・令和7年10月31日第998号で改正：国交省の新旧対照表 "
             "https://www.mlit.go.jp/jutakukentiku/build/content/001733885.pdf ほか、2026-12-02 に読んだ）、"
             "令第128条の4・第128条の5（e-Gov、2026-12-02）。";
  return {item, worst, details, ids, worst != "参考値内"};
}

// Lane houses6b (D-4): 令第128条の4第1項第二号 (自動車車庫) has no size or storey in it, and 第128条の5第2項 asks the walls and the
// ceiling of the garage and of the way out from it: a house with a garage in it was told 「対象外」 alone.
PermitCheck interiorFireCheck(const Document& document) {
  PermitCheck out = kitchenFireCheck(document);
  const auto given = Modeler::interiorMaterialsOf(document);
  const auto finishOf = [&](const std::string& finish) {
    if (finish.empty()) return std::string("仕上げ未入力");
    for (const auto& g : given)
      if (g.name == finish && !g.fire.empty()) return finish + "（" + interiorFireClassName(g.fire) + "）";
    return finish + "（防火の性能 未入力）";
  };
  std::string garages;
  for (const RoomRow& r : roomSchedule(document).rows)
    if (r.ratioPart == "garage" || r.name.find("車庫") == 0 || r.name.find("ガレージ") == 0 || r.name.find("インナーガレージ") == 0)
      garages += "\n・" + r.level + " 「" + r.name + "」：壁 " + finishOf(r.wall) + "／天井 " + finishOf(r.ceiling);
  if (garages.empty()) return out;
  out.details += (out.details.empty() ? "" : "\n") + std::string("建物の中の車庫：") + garages +
                 "\n自動車車庫の用途に供する特殊建築物は、階数・面積によらず内装の制限の対象です（令第128条の4第1項第二号）。その部分と、そこから地上へ通ずる主たる通路の"
                 "壁・天井の室内に面する部分は、準不燃材料（不燃材料を含む）などの仕上げにします（令第128条の5第2項・第1項第二号）。"
                 "住宅に付いた車庫をこれに当てるかの扱いは、申請先に確かめます（e-Gov、2026-12-26 に読んだ）。";
  if (out.state == "対象外" || out.state == "参考値内") out.state = "要確認";
  out.attention = true;
  return out;
}

// ---------------------------------------------------------------------------------------------------------------
// A8-7: the outer walls in the 延焼のおそれのある部分.

// Lane lawsafe1: the sides of the site that are no fire line (forgotten, or out by 法2条六号 ただし書).
static std::string unregisteredSides(int sides) {
  return "延焼ラインに登録していない敷地の辺が " + std::to_string(sides) +
         " 辺あり、その側の外壁は見ていません。隣地境界線なら登録します（公園・川などに面して外れる辺は、法第2条第六号ただし書を確かめる）。";
}

static FireSpreadWalls fireSpreadWallsMade(const Document& document) {
  FireSpreadWalls out;
  const FireSpreadStudy study = fireSpreadStudy(document, false, false);
  out.configured = study.configured && !study.changed && !study.bases.empty() && !study.floors.empty();
  if (!out.configured) return out;
  out.unregistered = study.unregistered;
  for (const Object& o : document.objects()) {
    if (attr(o, "kind") != "wall") continue;
    const auto type = construction::wallType(attr(o, "wall_type"));
    if (!type || !type->exterior) continue;
    TopoDS_Shape shape = document.worldShape(o);
    const Bnd_Box box = document.worldBounds(o);
    if (shape.IsNull() || box.IsVoid()) continue;
    // Lane lawsafe1: the highest storey the wall stands in (法2条六号: 5 m for its part from 2階 up), by its heights as
    // fireSpreadAreas: a wall through two storeys was measured by 1階's 3 m only, one off the levels not at all.
    const double wallFoot = Modeler::wallFootZ(document, o).value_or(box.CornerMin().Z());
    auto floor = study.floors.begin();
    for (auto f = study.floors.begin(); f != study.floors.end(); ++f) {
      const auto next = std::next(f);
      const bool last = next == study.floors.end();
      if (!last && next->metres == f->metres && next->z - f->z < 1000.0) continue;  // a frame's own level of the same storey
      // Lane drawreview6 (例題G A-62: the 下屋's walls counted in 2FL, by its 5 m): a wall of the storey below that goes on past this floor
      // to a lower roof is that storey's, as fireSpreadAreas has it.
      if (f != study.floors.begin() && wallFoot < f->z - 300.0 && box.CornerMax().Z() < f->z + 2000.0) continue;
      if (std::min(box.CornerMax().Z(), last ? std::numeric_limits<double>::infinity() : next->z) - std::max(wallFoot, f->z) >= 1.0) floor = f;
    }
    // Of two levels of that storey, the wall's own names it.
    const auto own = std::find_if(study.floors.begin(), study.floors.end(), [&](const auto& f) { return attr(o, "base_level") == f.id; });
    if (own != study.floors.end() && own->metres == floor->metres && std::abs(own->z - floor->z) < 1000.0) floor = own;
    double z = box.CornerMin().Z() + 1.0;
    // Lane sillwall: a wall with its skirt past the sill is measured as the wall drawn from its foot (the skirt and
    // the 水切り, 20 beyond the outer face, are not the wall's face for the distance): its faces above its foot.
    if (o.attributes.count("sill_skirt"))
      if (const auto foot = Modeler::wallFootZ(document, o)) {
        BRep_Builder builder;
        TopoDS_Compound above;
        builder.MakeCompound(above);
        bool any = false;
        for (TopExp_Explorer f(shape, TopAbs_FACE); f.More(); f.Next()) {
          double top = -1e300;
          for (TopExp_Explorer v(f.Current(), TopAbs_VERTEX); v.More(); v.Next()) top = std::max(top, BRep_Tool::Pnt(TopoDS::Vertex(v.Current())).Z());
          if (top > *foot + tolerance::kLinear) {
            builder.Add(above, f.Current());
            any = true;
          }
        }
        if (any) {
          // (a wall's end face runs down over the skirt and the 水切り as one face: the line is put at the wall's
          // middle height, where the nearest of the wall is its outer face, not the 水切り's corner below)
          shape = above;
          z = *foot + std::min(1200.0, std::max(1.0, (box.CornerMax().Z() - *foot) / 2));
        }
      }
    double nearest = std::numeric_limits<double>::infinity();
    for (const auto& b : study.bases) {
      const gp_Pnt a(b.line[0].X(), b.line[0].Y(), z), c(b.line[1].X(), b.line[1].Y(), z);
      if (a.Distance(c) < tolerance::kLinear) continue;
      BRepExtrema_DistShapeShape measure(shape, BRepBuilderAPI_MakeEdge(a, c).Edge());
      if (measure.IsDone() && measure.Value() < nearest) nearest = measure.Value();
    }
    if (!std::isfinite(nearest) || nearest > floor->metres * 1000.0 + tolerance::kLinear) continue;
    out.walls.push_back({o.id, floor->name, nearest, floor->metres});
  }
  return out;
}

FireDistrictClause fireDistrictClause(const Document& document) {
  FireDistrictClause c;
  const auto outline = projectOutline(document);
  const auto value = [&](const char* key) { return outline.count(key) ? outline.at(key) : std::string(); };
  c.zone = strictFireZone(document);
  const std::string structure = value("structure");
  const bool wood = structure.find("木") != std::string::npos;
  const StoreyCount count = storeyCount(document);
  const int floors = c.zone == "fire" ? count.all() : count.above;  // 階数 / 地階を除く階数
  const AreaTable areas = areaTable(document);
  const bool areaKnown = areas.legalTotal > 0 && legalFloorKnown(areas);  // lane codereview3: not a part of the storeys as the whole
  const double total = areaKnown ? permitTotalFloorArea(document, areas) : areas.legalTotal / 1e6;
  char area[48];
  std::snprintf(area, sizeof area, "%.2f", total);
  c.scale = count.text() + "・延べ " + (areaKnown ? std::string(area) + " m²" : std::string("未算定")) + "・構造 " +
            (structure.empty() ? "未入力" : structure);
  // 令第136条の2 (e-Gov の本文): 第一号 防火地域 階数 3 以上 又は 延べ 100 m² 超 / 準防火地域 地階を除く階数 4 以上 又は
  // 1,500 m² 超; 第二号 防火地域 階数 2 以下で 100 m² 以下 / 準防火地域 地階を除く階数 3 で 1,500 m² 以下 若しくは 2 以下で
  // 500 m² 超 1,500 m² 以下; 第三号 準防火地域 2 以下で 500 m² 以下の木造建築物等; 第四号 同じで木造建築物等以外.
  // Lane bugfix3 (review 27): with no 延べ面積 (no floor, no room: 0) 「100 m² 以下」 was true, and the 号 became 第二号 (準防火:
  // 第三号 or 第四号) without a word. Where the storeys alone do not say it, no 号 is chosen and the reason is written.
  if (!areaKnown && c.zone == "fire" && floors < 3) {
    c.why = "防火地域：延べ面積が出せない（床のスラブ・室が無い）ので、令第136条の2の第一号（100 m² 超）か第二号（100 m² 以下）かを決められません。";
    return c;
  }
  if (!areaKnown && c.zone == "quasi_fire" && floors < 4) {
    c.why = "準防火地域：延べ面積が出せない（床のスラブ・室が無い）ので、令第136条の2のどの号かを決められません。";
    return c;
  }
  if (c.zone == "fire") c.clause = floors >= 3 || total > 100.0 ? 1 : 2;
  else if (c.zone == "quasi_fire") {
    if (floors >= 4 || total > 1500.0) c.clause = 1;
    else if (floors == 3 || total > 500.0) c.clause = 2;
    else if (structure.empty()) c.why = "準防火地域：構造（計画概要）が未入力で、令第136条の2のどの号かを決められません。";
    else c.clause = wood ? 3 : 4;
  }
  return c;
}

static std::vector<PermitCheck> fireEnvelopeChecksMade(const Document& document) {
  std::vector<PermitCheck> out;
  const auto outline = projectOutline(document);
  const auto value = [&](const char* key) { return outline.count(key) ? outline.at(key) : std::string(); };
  const std::string zone = strictFireZone(document), structure = value("structure");
  const bool woodKnown = !structure.empty();
  const bool wood = structure.find("木") != std::string::npos;
  const StoreyCount count = storeyCount(document);
  // Lane hlast (例題H の 3 回目の比べ 見12): the 延べ面積 as the outline writes it (the storeys as written, added).
  const AreaTable areas = areaTable(document);
  const double total = areas.legalTotal / 1e6;
  const FireEnvelope e = fireEnvelopeOf(document);
  char area[48];
  std::snprintf(area, sizeof area, "%.2f", areas.legalTotal > 0 ? permitTotalFloorArea(document, areas) : total);
  const std::string scale = count.text() + "・延べ " + (areas.legalTotal > 0 ? std::string(area) + " m²" : std::string("未算定")) +
                            "・構造 " + (structure.empty() ? "未入力" : structure);

  // What the walls and eaves must be ("" nothing; "fire" 防火構造; "quasi" 準防火構造; "open" not evaluated here).
  std::string wallNeed, eaveNeed, roofLaw, basis, why;
  if (zone.empty()) {
    why = "防火の指定（防火地域・準防火地域・法22条区域・指定なし）が未入力です（計画概要）。";
  } else if (zone == "fire") {
    wallNeed = eaveNeed = "open";
    roofLaw = "法62条（令136条の2の2）";
    // Lane drawcheck §12 (ペルソナ 2 G-03・G-21): the 号 by the storeys and the 延べ面積, and the row that compares it.
    if (const FireDistrictClause clause = fireDistrictClause(document); clause.clause == 0) {
      why = "防火地域・" + scale + "：" + clause.why;  // lane bugfix3: no 号 is chosen without the 延べ面積
    } else {
      why = "防火地域・" + scale + "：令第136条の2第" + std::string(clause.clause == 1 ? "一" : "二") +
            "号（外壁・軒裏はその号の主要構造部の構造による）。行「建築物の防火上の構造（令第136条の2）」で照らします。";
    }
  } else if (zone == "quasi_fire") {
    roofLaw = "法62条（令136条の2の2）";
    const FireDistrictClause clause = fireDistrictClause(document);  // lane lawsafe1: its 号, not worked out again from a part of the floors
    if (!woodKnown) {
      wallNeed = eaveNeed = "unknown";
      why = "準防火地域：構造（計画概要）が未入力で、令第136条の2のどの号かを決められません。";
    } else if (clause.clause == 0) {
      wallNeed = eaveNeed = "open";  // lane bugfix3 (review 27): no 延べ面積, no 号 (and no 第三号・第四号 by 500 m² or less)
      why = "準防火地域・" + clause.scale + "：" + clause.why;
    } else if (clause.clause == 1) {
      wallNeed = eaveNeed = "open";
      why = "準防火地域・" + scale + "：令第136条の2第一号（外壁・軒裏はその号の主要構造部の構造による）。行「建築物の防火上の構造（令第136条の2）」で照らします。";
    } else if (clause.clause == 2) {
      wallNeed = eaveNeed = "open";
      why = "準防火地域・" + scale + "：令第136条の2第二号（外壁・軒裏はその号の主要構造部の構造による）。行「建築物の防火上の構造（令第136条の2）」で照らします。";
    } else if (wood) {
      wallNeed = eaveNeed = "fire";
      basis = "法第61条・令第136条の2第三号イ（外壁・軒裏で延焼のおそれのある部分が令第108条＝防火構造の性能）";
      why = "準防火地域・" + scale + "。";
    } else {
      why = "準防火地域・" + scale + "：木造建築物等でないので令第136条の2第四号（外壁開口部設備だけ）。";
    }
  } else if (zone == "article22") {
    roofLaw = "法22条（令109条の9）";
    if (!woodKnown) {
      wallNeed = "unknown";
      why = "法22条区域：構造（計画概要）が未入力で、法第23条が掛かるかを決められません。";
    } else if (wood) {
      wallNeed = "quasi";
      basis = "法第23条（木造建築物等の外壁で延焼のおそれのある部分が令第109条の10＝準防火構造の性能）";
      why = "法22条区域・" + scale + "。";
    } else {
      why = "法22条区域・" + scale + "：木造建築物等でないので法第23条は掛かりません。";
    }
  } else {
    why = "防火の指定なし（法22条区域でもない）。";
  }
  // 法25条: 木造建築物等 over 1,000 m² (any zone but 防火・準防火 handled above).
  if ((zone == "none" || zone == "article22") && wood && total > 1000) {
    wallNeed = eaveNeed = "fire";
    roofLaw = "法25条・法22条1項の構造";
    basis = "法第25条（延べ面積 1,000 m² を超える木造建築物等の外壁・軒裏で延焼のおそれのある部分は防火構造）";
  } else if ((zone == "none" || zone == "article22") && wood && !value("form_building_other").empty() && value("form_building_other") != "0") {
    // Lane lawaudit1: 法第25条 adds the 木造建築物等 of one site together; the model has this building only.
    why += "同じ敷地に他の建築物があります：木造建築物等の延べ面積の合計が 1,000 m² を超える時は、法第25条で外壁・軒裏の延焼のおそれのある"
           "部分を防火構造にします（合計は確かめていません）。";
  }
  if ((zone == "none" || zone == "article22") && wood && total <= 1000 && areas.legalTotal > 0 && !legalFloorKnown(areas))  // lane lawsafe1
    why += "床面積の出ない階があるので、延べ面積が 1,000 m² を超えるか（法第25条：外壁・軒裏の延焼のおそれのある部分を防火構造）は要確認です。"
           "壁を閉じて床面積を出します。";

  const FireSpreadWalls spread = fireSpreadWalls(document);
  std::vector<ObjectId> wallIds;
  std::string wallList;
  for (const auto& w : spread.walls) {
    wallIds.push_back(w.wall);
    const Object* o = document.find(w.wall);
    wallList += "\n・" + w.level + " " + (o ? o->name : w.wall) + "（基準線から " + mm(w.distance) + " mm、" +
                std::to_string(w.metres) + " m 以内）";
  }

  const auto row = [&](const std::string& item, const std::string& need, const std::string& code, const std::string& cert,
                       const char* part) -> PermitCheck {
    if (need.empty())
      return {item, zone.empty() ? "未入力" : "対象外", why + (zone.empty() ? "" : std::string("この部分の構造の規定は掛かりません。")), {},
              zone.empty()};
    if (need == "open") return {item, "未評価", why, {}, true};
    if (need == "unknown") return {item, "未入力", why, {}, true};
    const FireSpecOption* o = fireSpecOption(code);
    std::string chosen = o ? o->label + "（" + fireSpecBasisWritten(e, *o) + (o->certified ? "　認定 " + cert : std::string()) + "）" : "未入力";
    std::string details = why + basis + "\n選んだ仕様：" + chosen;
    std::string state;
    const bool enough = o && (o->level == need || o->level == "fire" || o->level == "fr" || (std::string(part) == "eave" && o->level == "shielded"));
    const bool fireproof = o && o->level == "fr";
    if (!o) state = "未入力";
    else if (!enough) state = "規定外";
    else if (!spread.configured) state = "要確認";
    else if (spread.walls.empty()) state = spread.unregistered > 0 ? "要確認" : "対象外";  // lane lawsafe1
    else state = "参考値内";
    if (!spread.configured)
      details += "\n延焼ライン（隣地境界線・道路中心線の登録）が無いか条件が変わったので、延焼のおそれのある部分に掛かる外壁を決められません。";
    else if (spread.walls.empty())
      details += "\n延焼のおそれのある部分（1階 3 m・2階以上 5 m）に掛かる外壁はありません。";
    else
      details += "\n延焼のおそれのある部分に掛かる外壁 " + std::to_string(spread.walls.size()) + " 枚（掛かる部分を図で確かめる）：" + wallList;
    if (spread.configured && spread.unregistered > 0) details += "\n" + unregisteredSides(spread.unregistered);
    if (std::string(part) == "eave" && o && o->level == "shielded")
      details += "\n軒裏は外壁で小屋裏・天井裏と防火上有効に遮られている（" + shieldedEaveClause(e) + "）として、軒裏の防火被覆を求めていません。";
    if (state == "規定外")
      details += need == "fire" ? "\n防火構造が要ります（準防火構造では足りません）。" : "\n準防火構造以上が要ります。";
    if (fireproof)
      details += std::string("\n") + kFireproofWallBasis + "。";
    // Lane roofmat1: the one clause of a 軒裏 that asks something of the 野地板, beside what the 野地板 entered are. The state is not touched.
    if (std::string(part) == "eave" && code == "e_qfr")
      if (const auto boards = construction::eaveBoardsFireLines(document); !boards.empty()) {
        details += "\n告示1358号 第5第2号ニ（野地板とたるきで受ける軒裏）の条件：野地板（厚さ 30 mm 以上）とたるきを木材で造る・外壁（軒桁を含む）とのすき間に"
                   "厚さ 45 mm 以上の木材の面戸板・たるきと軒桁の取合い等にたるき欠き等で炎の侵入を防ぐ構造。イ（一時間準耐火基準）・ロ（大臣認定）・ハ（防火被覆）の"
                   "どれかによる時は、野地板の条件はありません。";
        for (const std::string& line : boards) details += "\n・" + line;
      }
    details += std::string("\n") + kNoticeNote;
    return {item, state, details, state == "参考値内" || state == "対象外" ? std::vector<ObjectId>() : wallIds,
            state != "参考値内" && state != "対象外"};
  };
  if (!wallNeed.empty() && wallNeed != "open" && wallNeed != "unknown")
    why += "延焼のおそれのある部分は、延焼ラインから 1階 3 m・2階以上 5 m（法2条6号 本文）。告示197号（令和2年、法2条6号ロ）の"
           "外壁面と隣地境界線等の角度による緩和は使っていません（国住指第3958号 第1の3：従前の距離のままでも可）。";
  // Lane drawcheck §12 (ペルソナ 2 G-03): in a 防火地域 / 準防火地域 under 令第136条の2第一号・第二号, the building's own
  // construction (the person's choice, set_fire_envelope building) against the 号: never guessed from the walls.
  if (const FireDistrictClause clause = fireDistrictClause(document); clause.clause == 1 || clause.clause == 2) {
    const char* number = clause.clause == 1 ? "一" : "二";
    const std::string item = "建築物の防火上の構造（令第136条の2）";
    std::string details = std::string(zone == "fire" ? "防火地域" : "準防火地域") + "・" + clause.scale + "：法第61条・令第136条の2第" +
                          number + "号。";
    details += clause.clause == 1
                   ? "イ：特定主要構造部が令第107条各号（耐火性能）又は令第108条の4第1項第1号イ・ロの基準、外壁開口部設備が令第109条の2"
                     "（遮炎性能）の基準。ロ：延焼防止時間がイに適合すると仮定した時以上。"
                   : "イ：主要構造部が令第107条の2各号（準耐火性能）又は令第109条の3第一号・第二号の基準、外壁開口部設備が第一号イの基準"
                     "（令第109条の2）。ロ：延焼防止時間がイに適合すると仮定した時以上。";
    const FireSpecOption* o = fireSpecOption(e.building);
    std::string state;
    if (!o) {
      state = "未入力";
      details += "\n選んだ構造：未入力（構造・材料の入力 › 防火の仕様 の「建築物の防火上の構造」）。";
    } else {
      details += "\n選んだ構造：" + fireSpecStructureName(*o) + "　" + o->label + "（" + o->basis + "）";
      if (o->level == "time") {
        state = "要確認";
        details += "\n延焼防止時間の計算はこのアプリでは確かめていません（計算書で確かめる）。";
      } else if (clause.clause == 1) {
        state = o->level == "fr" ? "参考値内" : "規定外";
        if (state == "規定外") details += "\n第一号には、特定主要構造部が耐火の基準（令第107条各号・令第108条の4第1項第1号イ・ロ）か、ロの延焼防止時間が要ります。";
      } else {
        state = o->level == "qfr" ? "参考値内" : "要確認";
        if (state == "要確認")
          details += "\n第二号イの本文は令第107条の2・令第109条の3 の基準を挙げています。第一号イの基準（耐火）で第二号に代えることは本文に"
                     "書かれていないので、審査機関に確かめます。";
        if (o->legacy) {
          state = "要確認";
          details += "\n令第109条の3 の第一号か第二号かが選ばれていません（前の版の選択肢）。どちらかを選び直すと、部位ごとの要求と照らします。";
        }
      }
      // Lane firezone: the parts the chosen construction asks for, against the fire construction chosen for the outer
      // walls, the eaves and the roof (only what the choice is: the construction itself is the person's).
      if (const auto demands = fireBuildingDemands(o->code); !demands.empty() && state == "参考値内") {
        bool missing = false, short_ = false, ask = false;
        details += "\n部位ごとの要求（時間・構造方法）と入力の照合：";
        for (const FireDemand& d : demands) {
          details += "\n・" + d.part + "：" + d.need + (d.method.empty() ? std::string() : "　構造方法：" + d.method);
          if (d.input.empty()) {
            details += "　→ 入力の項目なし（構造詳細図・仕様書で確かめる）";
            continue;
          }
          const std::string& code = d.input == "wall" ? e.wall : d.input == "eave" ? e.eave : e.roof;
          const FireSpecOption* c = fireSpecOption(code);
          const char* where = d.input == "wall" ? "外壁" : d.input == "eave" ? "軒裏" : "屋根";
          if (!c) {
            missing = true;
            details += std::string("　→ ") + where + "の防火の仕様が未入力";
            continue;
          }
          const std::string name = fireSpecStructureName(*c);
          bool meets = false, unsure = false;
          if (d.accepts == "qfr") meets = name == "準耐火構造" || c->level == "fr" || (d.input == "eave" && c->level == "shielded");
          else if (d.accepts == "fire") meets = c->level == "fire" || c->level == "fr";
          else if (d.accepts == "roof") meets = true;
          else if (d.accepts == "fr") meets = name == "耐火構造";
          // A 大臣認定: what it certifies is on its paper. Lane bugfix3 (review 14): but one certified as a lower class than the
          // demand (準防火構造 for a wall that must be 防火構造 or 準耐火構造; 防火構造 for 準耐火構造) is short, not 「要確認」.
          if (!meets && !unsure && c->certified) {
            const auto rank = [](const std::string& level) { return level == "quasi" ? 1 : level == "fire" ? 2 : level == "qfr" ? 3 : 0; };
            const int asked = d.accepts == "qfr" ? 3 : d.accepts == "fire" ? 2 : 0;
            if (asked == 0 || rank(c->level) == 0 || rank(c->level) >= asked) unsure = true;
          }
          details += "　→ 入力：" + c->label + "（" + fireSpecBasisWritten(e, *c) + "）";
          if (meets) details += c->level == "fr" && d.accepts != "fr" && d.accepts != "roof" ? "：足りる（" + std::string(kFireproofWallBasis) + "）" : "：足りる";
          else if (unsure) {
            ask = true;
            details += "：認定の内容で確かめる";
          } else {
            short_ = true;
            details += d.accepts == "qfr" ? "：準耐火構造ではない" : d.accepts == "fr" ? "：耐火構造ではない" : "：防火構造ではない";
          }
        }
        state = short_ ? "規定外" : missing ? "未入力" : ask ? "要確認" : "参考値内";
        details += "\n照らすのは選んだ仕様の区分（準耐火構造・防火構造など）と要求の突き合わせまで。構造の仕様そのもの（材料・厚さ・取合い）の"
                   "適否は構造詳細図・仕様書で人が確かめます。";
      }
      if (state == "参考値内") details += "\n選んだ構造による（各部の構造は構造詳細図・仕様書で確かめる）。";
    }
    details += "\n外壁の開口部で延焼のおそれのある部分には防火設備（法第61条）：行「延焼ライン・外壁開口部」と表「外壁・軒裏・開口部の延焼確認」。";
    details += std::string("\n根拠：建築基準法 第2条第7号の2・第61条、同施行令 第107条の2・第109条の3・第136条の2（e-Gov 法令検索、") +
               "2026-12-17 取得の本文）・第107条・第108条の4、平成12年建設省告示第1358号（準耐火構造：国交省 告示データの平成29年203号"
               "までの版と、その後の改正 平成30年473号・令和元年200号・令和3年514号・令和6年221号・令和7年771号の新旧対照表で号の番号が"
               "変わっていないことを確かめた）・第1367号（屋根 20 分、平成17年568号の改正までの版＝今の版）・第1368号（平成16年1176号の改正"
               "までの版＝今の版）・第1399号（耐火構造：平成29年201号までの版と、平成30年472号・令和3年546号・令和5年207号（号の付け直し）・"
               "令和6年231号の新旧対照表）（国交省 告示データ・告示の制定改正のページ、日本法令索引の沿革、2026-12-20 確認）。";
    out.push_back({item, state, details, {}, state != "参考値内"});
  }
  out.push_back(row("外壁の防火（延焼のおそれのある部分）", wallNeed, e.wall, e.wallCert, "wall"));
  out.push_back(row("軒裏の防火（延焼のおそれのある部分）", eaveNeed, e.eave, e.eaveCert, "eave"));
  // The roof: the whole roof in 防火・準防火地域 and 法22条区域 (not only the part in the 延焼のおそれのある部分).
  {
    const std::string item = "屋根の構造（法22条・法62条）";
    if (roofLaw.empty()) {
      out.push_back({item, zone.empty() ? "未入力" : "対象外",
                     zone.empty() ? why : why + "屋根の構造の規定（法22条・法62条）は掛かりません。", {}, zone.empty()});
    } else {
      const FireSpecOption* o = fireSpecOption(e.roof);
      std::string details = (zone == "article22" ? "法22条区域：" : zone == "fire" ? "防火地域：" : zone == "quasi_fire" ? "準防火地域：" : "") +
                            roofLaw + "。屋根の全体に掛かります（法22条区域の告示1361号は、法62条の屋根の構造＝告示1365号 第1 を指す）。\n選んだ仕様：" +
                            (o ? o->label + "（" + o->basis + (o->certified ? "　認定 " + e.roofCert : std::string()) + "）" : std::string("未入力"));
      details += "\n屋根ふき材が不燃材料か（平成12年告示第1400号）は、ふき材の製品の資料で確かめます。";
      details += std::string("\n") + kNoticeNote;
      out.push_back({item, o ? "参考値内" : "未入力", details, {}, !o});
    }
  }
  out.push_back(fireLayerCheck(document));  // docs/lanes/firedraw.md (A8-6)
  return out;
}

namespace {

// Lane drawpolish1: the eaves' underside before a wall (`at` a place on it, `top` its box's top), at the eaves' edge
// as far as they come out towards the viewer; none when no roof stands out over it. The box's top of a wall cut under a sloped
// roof is the wall's highest point, not its top at the middle: the words' leader ended in the air over the roof (例題I).
// Lane drawreview5: the point itself and the roof it is of (it was the height only).
std::optional<FireElevationLabel::Place> eaveUnderside(const Document& document, const gp_Pnt& at, double top, const gp_Dir& toViewer) {
  std::optional<FireElevationLabel::Place> edge;
  for (const Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "roof" || o.shape.IsNull() || !document.isVisible(o.id)) continue;
    const Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid() || box.CornerMax().Z() < at.Z() || box.CornerMin().Z() > top + 1500.0) continue;
    IntCurvesFace_ShapeIntersector cut;
    cut.Load(document.worldShape(o), 1e-6);
    for (double out = 200.0; out <= 6000.0; out += 100.0) {
      const gp_Pnt from(at.X() + toViewer.X() * out, at.Y() + toViewer.Y() * out, at.Z());
      cut.Perform(gp_Lin(from, gp_Dir(0, 0, 1)), 0.0, top + 1500.0 - at.Z());
      if (!cut.IsDone() || cut.NbPnt() == 0) break;
      double low = cut.Pnt(1).Z();
      for (int i = 2; i <= cut.NbPnt(); ++i) low = std::min(low, cut.Pnt(i).Z());
      edge = FireElevationLabel::Place{gp_Pnt(from.X(), from.Y(), low), o.id};
    }
    if (edge) break;
  }
  return edge;
}

}  // namespace

std::string soffitWords(const Document& document) {
  const auto outline = projectOutline(document);
  const auto it = outline.find("ext_soffit");
  return it == outline.end() ? std::string() : it->second;
}

std::string fireElevationNote(const std::string& text) { return text + "（この面では範囲の中に見える所が無く、引出線なし）"; }

std::vector<FireElevationLabel> fireElevationLabels(const Document& document, const gp_Dir& toViewer) {
  std::vector<FireElevationLabel> out;
  const FireEnvelope e = fireEnvelopeOf(document);
  const FireSpecOption* wall = fireSpecOption(e.wall);
  const FireSpecOption* eave = fireSpecOption(e.eave);
  const FireSpreadWalls spread = fireSpreadWalls(document);
  // Lane drawcheck (模擬審査 S-5): the 軒裏 over the walls in the 延焼のおそれのある部分 is written whatever the zone asks of it
  // (施行規則 第1条の3 表一（ろ）二面以上の立面図「延焼のおそれのある部分の外壁及び軒裏の構造」, e-Gov 2026-12-18), 未入力 when
  // none is chosen (法22条区域 too: 法第23条 asks the 外壁 only, the 立面図 still states the 軒裏). Before: nothing.
  if (!wall && !eave && spread.walls.empty()) return out;
  struct Seen {
    const Object* o;
    Bnd_Box box;
    gp_Dir normal;
  };
  std::vector<Seen> facing;
  for (const auto& w : spread.walls) {
    const Object* o = document.find(w.wall);
    if (!o) continue;
    const auto normal = Modeler::exteriorWallNormal(document, *o);
    if (!normal || normal->Dot(toViewer) < 0.5) continue;
    facing.push_back({o, document.worldBounds(*o), *normal});
  }
  double highest = -std::numeric_limits<double>::infinity();
  for (const auto& f : facing) highest = std::max(highest, f.box.CornerMax().Z());
  const auto name = [&](const FireSpecOption& o, const std::string& cert) {
    // Short on the drawing: the notice's clause (the materials are on the 構造詳細図 and in the specification).
    return o.certified ? o.label + " " + cert : "（" + fireSpecBasisWritten(e, o) + "）";
  };
  // Lane hdraw (例題H の最後の比べ #19): each words once on the elevation (a wall each wrote the same twice and more).
  if (facing.empty()) return out;
  // Lane drawreview5 (例題F・I・N の立面図: the leaders at the walls' and the eaves' middles, out of the range drawn): the places
  // are in the range's own parts (fireSpreadAreas), the largest first.
  struct Part {
    const Seen* of;
    FireSpreadArea area;
    gp_Pnt at(double t, double tz) const {
      const gp_Pnt &a = area.corners[0], &b = area.corners[1];
      return gp_Pnt(a.X() + (b.X() - a.X()) * t, a.Y() + (b.Y() - a.Y()) * t, a.Z() + (top() - a.Z()) * tz);
    }
    double top() const {  // lane houses3: the range's top follows a 妻 wall's slope
      double z = area.corners[0].Z();
      for (const gp_Pnt& c : area.corners) z = std::max(z, c.Z());
      return z;
    }
    double size() const { return area.corners[0].Distance(area.corners[1]) * (top() - area.corners[0].Z()); }
  };
  std::vector<Part> parts;
  for (const FireSpreadArea& area : fireSpreadAreas(document, toViewer))
    if (const auto f = std::find_if(facing.begin(), facing.end(), [&](const Seen& s) { return s.o->id == area.wall; }); f != facing.end())
      parts.push_back({&*f, area});
  std::stable_sort(parts.begin(), parts.end(), [](const Part& l, const Part& r) { return l.size() > r.size(); });
  FireElevationLabel ofWall, ofEave;
  ofWall.text = wall ? "延焼のおそれのある部分の外壁：" + fireSpecStructureName(*wall) + " " + name(*wall, e.wallCert)
                     : std::string("延焼のおそれのある部分の外壁の構造：未入力");  // lane drawcheck (S-5): as the 軒裏
  ofEave.text = !eave && !soffitWords(document).empty() ? std::string("延焼のおそれのある部分の軒裏：外部仕上げの軒天のとおり")
                : !eave                     ? std::string("延焼のおそれのある部分の軒裏の構造：未入力")
                : eave->level == "shielded" ? "軒裏：外壁で小屋裏と遮る（" + shieldedEaveClause(e) + "）"
                                            : "延焼のおそれのある部分の軒裏：" + fireSpecStructureName(*eave) + " " + name(*eave, e.eaveCert);
  for (const Part& part : parts) {
    // On the wall itself: the range is a rectangle, the wall under a sloped roof is not, and its openings are holes.
    IntCurvesFace_ShapeIntersector body;
    body.Load(document.worldShape(*part.of->o), 1e-6);
    const auto onWall = [&](const gp_Pnt& p) {
      body.Perform(gp_Lin(p.Translated(gp_Vec(part.of->normal) * 300.0), part.of->normal.Reversed()), 0.0, 360.0);
      return body.IsDone() && body.NbPnt() > 0;
    };
    for (const double tz : {0.5, 0.25, 0.75})
      for (const double t : {0.5, 0.35, 0.65, 0.2, 0.8, 0.06, 0.94})
        if (const gp_Pnt p = part.at(t, tz); onWall(p)) ofWall.places.push_back({p, part.of->o->id});
    // The eaves over the highest walls, where the range goes up to the wall's top.
    const double top = part.of->box.CornerMax().Z();
    if (top < highest - 1.0 || part.top() < top - 1.0) continue;
    const double middle = (part.of->box.CornerMin().Z() + top) / 2;
    for (const double t : {0.5, 0.2, 0.8, 0.06, 0.94}) {
      const gp_Pnt p = part.at(t, 0.5);
      if (const auto under = eaveUnderside(document, gp_Pnt(p.X(), p.Y(), middle), top, toViewer)) ofEave.places.push_back(*under);
    }
  }
  out.push_back(std::move(ofWall));
  out.push_back(std::move(ofEave));
  return out;
}

// ---------------------------------------------------------------------------------------------------------------
// docs/lanes/firedraw.md (A8-7): the 延焼のおそれのある部分 drawn on the elevations.

namespace {

// Distance in plan from (x, y) to the segment a-b.
double planDistance(double x, double y, const gp_Pnt& a, const gp_Pnt& b) {
  const double dx = b.X() - a.X(), dy = b.Y() - a.Y();
  const double len2 = dx * dx + dy * dy;
  double t = len2 > 0 ? ((x - a.X()) * dx + (y - a.Y()) * dy) / len2 : 0.0;
  t = std::clamp(t, 0.0, 1.0);
  return std::hypot(x - (a.X() + t * dx), y - (a.Y() + t * dy));
}

}  // namespace

std::vector<FireSpreadArea> fireSpreadAreas(const Document& document, const gp_Dir& toViewer) {
  std::vector<FireSpreadArea> out;
  const FireSpreadStudy study = fireSpreadStudy(document, false, false);
  if (!study.configured || study.changed || study.bases.empty() || study.floors.empty()) return out;
  auto floors = study.floors;
  std::sort(floors.begin(), floors.end(), [](const auto& a, const auto& b) { return a.z < b.z; });
  // Lane drawsmall4 (例題E・N: the 1階 3 m range on the 北立面図 was missing at the corner): where one outer wall stops at the
  // inner side of the other (a butt corner), the front goes on over that other's end to the building's corner.
  struct End {
    ObjectId id;
    double nx, ny;
    std::vector<gp_Pnt> corners;
  };
  std::vector<End> ends;
  for (const Object& o : document.objects()) {
    if (attr(o, "kind") != "wall" || !document.isVisible(o.id)) continue;
    const auto type = construction::wallType(attr(o, "wall_type"));
    if (!type || !type->exterior) continue;
    const auto normal = Modeler::exteriorWallNormal(document, o);
    const TopoDS_Shape shape = normal ? document.worldShape(o) : TopoDS_Shape();
    const double nl = normal ? std::hypot(normal->X(), normal->Y()) : 0.0;
    if (shape.IsNull() || nl < 1e-6) continue;
    End e{o.id, normal->X() / nl, normal->Y() / nl, {}};
    for (TopExp_Explorer v(shape, TopAbs_VERTEX); v.More(); v.Next()) e.corners.push_back(BRep_Tool::Pnt(TopoDS::Vertex(v.Current())));
    ends.push_back(std::move(e));
  }
  for (const Object& o : document.objects()) {
    if (attr(o, "kind") != "wall" || !document.isVisible(o.id)) continue;
    const auto type = construction::wallType(attr(o, "wall_type"));
    if (!type || !type->exterior) continue;
    const auto normal = Modeler::exteriorWallNormal(document, o);
    if (!normal) continue;
    const double nl = std::hypot(normal->X(), normal->Y());
    if (nl < 1e-6) continue;
    const double nx = normal->X() / nl, ny = normal->Y() / nl;
    if (nx * toViewer.X() + ny * toViewer.Y() < 0.5) continue;  // only the walls facing the viewer
    const double ax = -ny, ay = nx;                                 // along the wall, in plan
    const TopoDS_Shape shape = document.worldShape(o);
    if (shape.IsNull()) continue;
    double outer = -std::numeric_limits<double>::infinity(), s0 = std::numeric_limits<double>::infinity(), s1 = -s0;
    double z0 = s0, z1 = -s0;
    std::vector<std::pair<double, double>> tops;  // lane houses3: (along, height) of the wall's corners
    for (TopExp_Explorer v(shape, TopAbs_VERTEX); v.More(); v.Next()) {
      const gp_Pnt p = BRep_Tool::Pnt(TopoDS::Vertex(v.Current()));
      tops.emplace_back(p.X() * ax + p.Y() * ay, p.Z());
      outer = std::max(outer, p.X() * nx + p.Y() * ny);
      s0 = std::min(s0, p.X() * ax + p.Y() * ay);
      s1 = std::max(s1, p.X() * ax + p.Y() * ay);
      z0 = std::min(z0, p.Z());
      z1 = std::max(z1, p.Z());
    }
    if (!std::isfinite(outer) || s1 - s0 < 1.0 || z1 - z0 < 1.0) continue;
    // Lane houses3 (家 A-8): the wall's top along it: the upper side of its corners' hull (a 妻 wall's slope; level: one line).
    // The range was the wall's box, standing in the air over a 片流れ's side.
    std::sort(tops.begin(), tops.end());
    std::vector<std::pair<double, double>> upper;
    for (const auto& t : tops) {
      while (!upper.empty() && t.first - upper.back().first < 1.0 && t.second >= upper.back().second) upper.pop_back();
      if (!upper.empty() && t.first - upper.back().first < 1.0) continue;  // under the corner before it
      while (upper.size() >= 2) {
        const auto &a = upper[upper.size() - 2], &b = upper.back();
        if ((b.first - a.first) * (t.second - a.second) - (b.second - a.second) * (t.first - a.first) < 0) break;
        upper.pop_back();
      }
      upper.push_back(t);
    }
    // Lane shapes3: a wall under two stepped roofs (or cut lower in its middle) is no hull: the range crossed the air from the higher
    // roof's top to the lower one's eaves. There the top is read from the wall's edges, on both sides of each corner.
    {
      std::vector<std::array<double, 4>> edges;
      for (TopExp_Explorer e(shape, TopAbs_EDGE); e.More(); e.Next()) {
        TopoDS_Vertex va, vb;
        TopExp::Vertices(TopoDS::Edge(e.Current()), va, vb);
        if (va.IsNull() || vb.IsNull()) continue;
        const gp_Pnt a = BRep_Tool::Pnt(va), b = BRep_Tool::Pnt(vb);
        const double sa = a.X() * ax + a.Y() * ay, sb = b.X() * ax + b.Y() * ay;
        if (std::abs(sa - sb) > 0.01) edges.push_back({std::min(sa, sb), sa < sb ? a.Z() : b.Z(), std::max(sa, sb), sa < sb ? b.Z() : a.Z()});
      }
      const auto seen = [&](double s) {
        double z = -1e300;
        for (const auto& e : edges)
          if (s >= e[0] && s <= e[2]) z = std::max(z, e[1] + (e[3] - e[1]) * (s - e[0]) / (e[2] - e[0]));
        return z;
      };
      const auto hull = [&](double s) {
        for (std::size_t i = 1; i < upper.size(); ++i)
          if (s <= upper[i].first)
            return upper[i - 1].second + (upper[i].second - upper[i - 1].second) * (s - upper[i - 1].first) / (upper[i].first - upper[i - 1].first);
        return upper.empty() ? -1e300 : upper.back().second;
      };
      std::vector<std::pair<double, double>> own;
      bool lower = false;
      for (const auto& t : tops)
        for (const double s : {t.first - 0.5, t.first + 0.5}) {
          if (s < s0 || s > s1 || (!own.empty() && s - own.back().first < 0.4)) continue;
          const double z = seen(s);
          if (z < -1e299) continue;
          own.emplace_back(s, z);
          lower = lower || z < hull(s) - 200.0;  // (less: the end of a wall mitred or notched for a post)
        }
      if (lower && own.size() >= 2) upper = std::move(own);
    }
    const auto topAt = [&](double s) {
      if (upper.empty()) return z1;
      if (s <= upper.front().first) return upper.front().second;
      for (std::size_t i = 1; i < upper.size(); ++i)
        if (s <= upper[i].first)
          return upper[i - 1].second + (upper[i].second - upper[i - 1].second) * (s - upper[i - 1].first) / (upper[i].first - upper[i - 1].first);
      return upper.back().second;
    };
    const auto at = [&](double s, double z) { return gp_Pnt(nx * outer + ax * s, ny * outer + ay * s, z); };
    const double own0 = s0, own1 = s1;
    for (const End& e : ends) {
      if (e.id == o.id || std::abs(e.nx * nx + e.ny * ny) > 0.02) continue;  // square to this one
      double os0 = 1e300, os1 = -1e300, reach = -1e300, oz0 = 1e300, oz1 = -1e300;
      for (const gp_Pnt& p : e.corners) {
        const double s = p.X() * ax + p.Y() * ay;
        os0 = std::min(os0, s), os1 = std::max(os1, s), reach = std::max(reach, p.X() * nx + p.Y() * ny);
        oz0 = std::min(oz0, p.Z()), oz1 = std::max(oz1, p.Z());
      }
      if (std::abs(reach - outer) > 10.0 || oz0 > z0 + 600.0) continue;  // its end is in this front, as low as it
      if (std::abs(os0 - own1) < 10.0 && oz1 > topAt(own1) - 600.0) s1 = std::max(s1, os1);
      if (std::abs(os1 - own0) < 10.0 && oz1 > topAt(own0) - 600.0) s0 = std::min(s0, os0);
    }
    for (std::size_t f = 0; f < floors.size(); ++f) {
      // The storey's band of heights: from its floor (the lowest from below everything) to the next floor.
      const double lo = std::max(z0, f == 0 ? -std::numeric_limits<double>::infinity() : floors[f].z);
      double hi = std::min(z1, f + 1 < floors.size() ? floors[f + 1].z : std::numeric_limits<double>::infinity());
      // Lane sheeteyes2 (例題F・K・N): a wall of the storey below that goes on past this floor to a lower roof (under 2 m of it) is
      // that storey's to its top: the 5 m range stood on the roof of a part with no 2階.
      const auto below = [&](std::size_t k) { return k > 0 && z0 < floors[k].z - 300.0 && z1 < floors[k].z + 2000.0; };
      if (below(f)) continue;
      if (f + 1 < floors.size() && below(f + 1)) hi = z1;
      if (hi - lo < 1.0) continue;
      const double r = floors[f].metres * 1000.0 + tolerance::kLinear;
      std::vector<std::pair<double, double>> stretches;
      for (const auto& b : study.bases) {
        if (b.line[0].Distance(b.line[1]) < tolerance::kLinear) continue;
        const auto d = [&](double s) { return planDistance(nx * outer + ax * s, ny * outer + ay * s, b.line[0], b.line[1]); };
        // The distance along the wall is convex: its nearest point, then where it crosses r on either side.
        double a = s0, c = s1;
        for (int i = 0; i < 100; ++i) {
          const double m1 = a + (c - a) / 3, m2 = c - (c - a) / 3;
          if (d(m1) <= d(m2)) c = m2;
          else a = m1;
        }
        const double best = (a + c) / 2;
        if (d(best) > r) continue;
        const auto edge = [&](double inside, double outside) {
          if (d(outside) <= r) return outside;
          for (int i = 0; i < 60; ++i) {
            const double m = (inside + outside) / 2;
            (d(m) <= r ? inside : outside) = m;
          }
          return inside;
        };
        stretches.push_back({edge(best, s0), edge(best, s1)});
      }
      std::sort(stretches.begin(), stretches.end());
      std::vector<std::pair<double, double>> joined;
      for (const auto& st : stretches) {
        if (!joined.empty() && st.first <= joined.back().second + 1.0) joined.back().second = std::max(joined.back().second, st.second);
        else joined.push_back(st);
      }
      for (const auto& [a, c] : joined) {
        if (c - a < 1.0) continue;
        // the top from the right to the left: the wall's own, cut at the band's top
        std::vector<double> turns{a, c};
        for (std::size_t i = 0; i < upper.size(); ++i) {
          turns.push_back(upper[i].first);
          if (i && (upper[i - 1].second - hi) * (upper[i].second - hi) < 0)
            turns.push_back(upper[i - 1].first + (upper[i].first - upper[i - 1].first) * (hi - upper[i - 1].second) / (upper[i].second - upper[i - 1].second));
        }
        std::sort(turns.rbegin(), turns.rend());
        std::vector<gp_Pnt> top;
        double tall = 0, before = std::numeric_limits<double>::infinity();
        for (const double s : turns) {
          if (s < a || s > c || before - s < 0.5) continue;
          before = s;
          const double z = std::clamp(topAt(s), lo, hi);
          tall = std::max(tall, z - lo);
          // (a corner on the straight between its neighbours is left out below: a level top is two points)
          top.push_back(at(s, z));
        }
        if (tall < 1.0 || top.size() < 2) continue;
        for (std::size_t i = 1; i + 1 < top.size();) {
          const gp_Vec u(top[i - 1], top[i]), v(top[i], top[i + 1]);
          if (u.Crossed(v).Magnitude() < 1.0 * (u.Magnitude() + v.Magnitude())) top.erase(top.begin() + static_cast<std::ptrdiff_t>(i));
          else ++i;
        }
        std::vector<gp_Pnt> corners{at(a, lo), at(c, lo)};
        corners.insert(corners.end(), top.begin(), top.end());
        out.push_back({o.id, floors[f].name, floors[f].metres, std::move(corners)});
      }
    }
  }
  return out;
}

// ---------------------------------------------------------------------------------------------------------------
// docs/lanes/firedraw.md (A8-6): the outer walls' layers against the chosen fire construction. 告示1359号 第1第1号ロ(1)・(2)
// and ホ(3)(i)(ロ)・(ii)(ト) read again on 2026-12-02 in 令和3年告示第513号の新旧対照表; ホ(3)(ii)(ロ)(ハ)(ヘ)(ニ) as
// the record docs/lanes/fire.md read them in the full text.

namespace {

struct LayerNeed {
  const char* code;
  std::vector<std::string> outsideWords;  // the outside finish: any of these in a layer's name
  const char* outsideName;
  double outsideMin;
  double boardMin;    // the inside board (せっこうボード): least thickness
  bool boardOrFill;   // ホ(3)(i)(ロ): or GW・RW 75 + 合板等 4 (then 要確認: not told by the layers)
  double glassWool;   // ロ: fill of グラスウール at least this (0: not asked)
  double rockWool;    // ロ: fill of ロックウール at least this
  const char* note;
};

const std::vector<LayerNeed>& layerNeeds() {
  static const std::vector<LayerNeed> needs{
      {"w_ro1", {"モルタル"}, "鉄網軽量モルタル", 15, 12, false, 50, 50,
       "モルタルは鉄網軽量モルタル（有機物 8% 以下）、グラスウールはかさ比重 0.01 以上・ロックウールは 0.024 以上か、資料で確かめます。"},
      {"w_ro2", {"窯業系サイディング"}, "窯業系サイディング", 15, 9, false, 50, 55,
       "中空部のあるサイディングは 18 以上（中空部を除き 7 以上）。ロックウールはかさ比重 0.03 以上か、資料で確かめます。"},
      {"w_ho_mortar", {"モルタル", "しっくい", "漆喰"}, "鉄網モルタル・木ずりしっくい", 20, 9.5, true, 0, 0, ""},
      {"w_ho_board", {"モルタル", "しっくい", "漆喰"}, "（木毛セメント板・せっこうボードの上の）モルタル・しっくい", 15, 9.5, true, 0, 0,
       "下地の木毛セメント板・せっこうボードは図で確かめます。"},
      {"w_ho_cement", {"木片セメント板"}, "硬質木片セメント板", 12, 9.5, true, 0, 0, ""},
      {"w_ho_siding", {"窯業系サイディング"}, "窯業系サイディング", 15, 9.5, true, 0, 0,
       "中空部のあるサイディングは 18 以上（中空部を除き 7 以上）。"},
      {"w_ho_earth", {"土塗"}, "土塗壁", 20, 9.5, true, 0, 0, ""},
  };
  return needs;
}

std::string mm1(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%g", std::round(v * 10) / 10);
  return b;
}

bool hasAny(const std::string& name, const std::vector<std::string>& words) {
  for (const auto& w : words)
    if (name.find(w) != std::string::npos) return true;
  return false;
}

}  // namespace

static FireLayerReview fireLayerReviewMade(const Document& document) {
  FireLayerReview out;
  const FireEnvelope e = fireEnvelopeOf(document);
  const FireSpecOption* option = fireSpecOption(e.wall);
  if (!option) return out;
  const LayerNeed* need = nullptr;
  for (const auto& n : layerNeeds())
    if (e.wall == n.code) need = &n;
  if (!need) {
    out.state = "対象外";
    out.compared = option->label + "（" + option->basis + "）は、層の名前では照らしません（仕様書・認定書で確かめる）。";
    return out;
  }
  out.compared = "屋外側 " + std::string(need->outsideName) + " " + mm1(need->outsideMin) + " 以上・屋内側 せっこうボード " +
                 mm1(need->boardMin) + " 以上" + (need->boardOrFill ? "（又は GW・RW 75＋合板等 4 以上）" : "") +
                 (need->glassWool > 0 ? "・充填 グラスウール " + mm1(need->glassWool) + " 以上 又は ロックウール " + mm1(need->rockWool) + " 以上"
                                      : std::string());
  // The walls to compare: those in the 延焼のおそれのある部分 when the fire lines are registered, else every outer wall.
  const FireSpreadWalls spread = fireSpreadWalls(document);
  std::vector<const Object*> walls;
  if (spread.configured) {
    for (const auto& w : spread.walls)
      if (const Object* o = document.find(w.wall)) walls.push_back(o);
  } else {
    for (const Object& o : document.objects()) {
      if (attr(o, "kind") != "wall") continue;
      const auto type = construction::wallType(attr(o, "wall_type"));
      if (type && type->exterior) walls.push_back(&o);
    }
  }
  out.walls = static_cast<int>(walls.size());
  for (const Object* o : walls) {
    std::vector<std::string> problems;
    const auto usage = Modeler::layerUsage(document, *o);
    if (!usage || usage->layers.empty()) {
      problems.push_back("層の入力なし（種類で層を決めると照らせます）");
    } else {
      const auto& layers = usage->layers;
      // The core: the layer named as the posts (柱), else the thickest; outside before it, inside after it.
      std::size_t core = 0;
      bool named = false;
      for (std::size_t i = 0; i < layers.size(); ++i)
        if (layers[i].name.find("柱") != std::string::npos) {
          core = i;
          named = true;
          break;
        }
      if (!named)
        for (std::size_t i = 0; i < layers.size(); ++i)
          if (layers[i].thickness > layers[core].thickness) core = i;
      // Outside finish.
      const Modeler::TypeLayer* finish = nullptr;
      for (std::size_t i = 0; i < core; ++i)
        if (hasAny(layers[i].name, need->outsideWords) && (!finish || layers[i].thickness > finish->thickness)) finish = &layers[i];
      if (!finish)
        problems.push_back("屋外側に「" + std::string(need->outsideName) + "」の層が無い（今は " +
                           (core > 0 ? layers[0].name + " " + mm1(layers[0].thickness) + " mm" : std::string("屋外側の層なし")) + "）");
      else if (finish->thickness + 1e-6 < need->outsideMin)
        problems.push_back("屋外側 " + finish->name + " " + mm1(finish->thickness) + " mm（" + mm1(need->outsideMin) + " 以上）");
      // Inside board.
      const Modeler::TypeLayer* board = nullptr;
      for (std::size_t i = core + 1; i < layers.size(); ++i)
        if ((layers[i].name.find("せっこうボード") != std::string::npos || layers[i].name.find("石膏ボード") != std::string::npos) &&
            (!board || layers[i].thickness > board->thickness))
          board = &layers[i];
      if (!board)
        problems.push_back("屋内側にせっこうボードの層が無い" +
                           std::string(need->boardOrFill ? "（GW・RW 75＋合板等 4 の時は図で確かめる）" : ""));
      else if (board->thickness + 1e-6 < need->boardMin)
        problems.push_back("屋内側 " + board->name + " " + mm1(board->thickness) + " mm（" + mm1(need->boardMin) + " 以上）");
    }
    if (need->glassWool > 0) {
      const auto it = o->attributes.find("insulation");
      const auto j = it == o->attributes.end() ? nlohmann::json() : nlohmann::json::parse(it->second, nullptr, false);
      const std::string material = j.is_object() ? j.value("material", std::string()) : std::string();
      const double thickness = j.is_object() ? j.value("thickness_mm", 0.0) : 0.0;
      const bool fill = j.is_object() && j.value("placement", std::string()) == "fill";
      const bool glass = material.find("グラスウール") != std::string::npos;
      const bool rock = material.find("ロックウール") != std::string::npos;
      if (!glass && !rock)
        problems.push_back(material.empty() ? std::string("充填の断熱材の入力なし（グラスウール・ロックウール）")
                                            : "断熱材が " + material + "（グラスウール・ロックウールの充填）");
      else if (!fill)
        problems.push_back(material + " が充填でない");
      else if (thickness + 1e-6 < (glass ? need->glassWool : need->rockWool))
        problems.push_back(material + " " + mm1(thickness) + " mm（" + mm1(glass ? need->glassWool : need->rockWool) + " 以上）");
    }
    if (problems.empty()) continue;
    std::string text;
    for (const auto& p : problems) text += (text.empty() ? "" : "、") + p;
    out.issues.push_back({o->id, text});
  }
  out.state = out.walls == 0 ? "対象外" : out.issues.empty() ? "参考値内" : "要確認";
  if (!std::string(need->note).empty()) out.compared += "。" + std::string(need->note);
  return out;
}

PermitCheck fireLayerCheck(const Document& document) {
  const std::string item = "外壁の層と防火の仕様";
  const FireLayerReview review = fireLayerReview(document);
  if (review.state.empty())
    return {item, "対象外", "外壁の防火の仕様が選ばれていないので、外壁の層とは照らしていません（構造・材料の入力 › 防火の仕様）。", {}};
  const FireSpreadWalls spread = fireSpreadWalls(document);
  const bool sides = spread.configured && spread.unregistered > 0;  // lane lawsafe1
  if (sides && review.state == "対象外" && review.walls == 0 && review.compared.find("照らしません") == std::string::npos)
    return {item, "要確認", "登録した延焼ラインに掛かる外壁はありません。" + unregisteredSides(spread.unregistered), {}, true};
  if (review.state == "対象外")
    return {item, "対象外",
            review.walls == 0 && review.compared.find("照らしません") == std::string::npos
                ? "照らす外壁がありません（延焼のおそれのある部分に掛かる外壁が無いか、外壁の種類の壁が無い）。"
                : review.compared,
            {}};
  std::string details = "選んだ外壁の防火の仕様が層に求める物：" + review.compared +
                        "\n照らした外壁 " + std::to_string(review.walls) + " 枚（延焼ラインがあれば延焼のおそれのある部分に掛かる物、"
                        "無ければ外壁の全部）。層は壁の種類の層の名前と厚さで照らしています（名前に材料の言葉が無いと食い違いに出ます）。";
  std::vector<ObjectId> ids;
  for (const auto& i : review.issues) {
    const Object* o = document.find(i.wall);
    details += "\n・" + (o ? o->name : i.wall) + "：" + i.text;
    ids.push_back(i.wall);
  }
  if (!ids.empty())
    details += "\n層を直す時は壁を選んで種類（層）を、仕様を直す時は「外壁の防火」の行から防火の仕様を直します。";
  if (sides) details += "\n" + unregisteredSides(spread.unregistered);
  const std::string state = sides && review.state == "参考値内" ? std::string("要確認") : review.state;
  return {item, state, details, ids, state == "要確認"};
}

draw::Table fireSpreadSheetTable(const Document& document, const FireSpreadStudy& study) {
  draw::Table table = fireSpreadTable(study);
  // Lane sheets3 (製図レビュー3 S-8, 模擬審査 S-8): the articles by the zone, as e-Gov's text of 建築基準法 reads them
  // (325AC0000000201_20261124_508AC0000000023, read 2026-12-20): 第2条第6号 defines the 延焼のおそれのある部分 (the 3 m / 5 m);
  // 第61条 is of the buildings in a 防火地域・準防火地域 (its openings' 防火設備); in a 法第22条 区域 第23条 is of the 外壁 of a
  // 木造建築物等 (準防火性能). The note named 第61条 for every zone (例題G・H are 法22条区域).
  {
    const auto outline = projectOutline(document);
    const std::string zone = strictFireZone(document);
    const std::string head = "延焼のおそれのある部分：建築基準法 第2条第6号（隣地境界線・道路中心線等から 1階 3 m、2階以上 5 m）。"
                             "距離は開口の外壁面全幅からの水平最短距離。";
    std::string rule;
    if (zone == "fire" || zone == "quasi_fire")
      rule = std::string(zone == "fire" ? "防火地域" : "準防火地域") + "：外壁の開口部で延焼のおそれのある部分に防火設備（法第61条）。";
    else if (zone == "article22")
      rule = "法第22条区域：外壁で延焼のおそれのある部分は準防火性能（法第23条。木造建築物等）。開口部の防火設備の定めは無い。";
    if (!table.notes.empty() && table.notes.front().rfind("建築基準法 第2条第6号", 0) == 0) table.notes.front() = head + rule;
  }
  const std::vector<PermitCheck> checks = fireEnvelopeChecks(document);
  const auto stateOf = [&](const std::string& item) -> const PermitCheck* {
    for (const PermitCheck& c : checks)
      if (c.item == item) return &c;
    return nullptr;
  };
  const PermitCheck* wallRow = stateOf("外壁の防火（延焼のおそれのある部分）");
  const PermitCheck* eaveRow = stateOf("軒裏の防火（延焼のおそれのある部分）");
  const auto compared = [](const PermitCheck* c) { return c && c->state != "対象外"; };
  const FireSpreadWalls spread = fireSpreadWalls(document);
  if (!spread.configured || spread.walls.empty() || (!compared(wallRow) && !compared(eaveRow))) return table;
  const FireEnvelope e = fireEnvelopeOf(document);
  // The cells short, so the table stays one sheet wide (the openings' 確認事項 is the widest column): what the choice
  // is (防火構造 / 準防火構造 / 認定 and its number) in 仕様・品番, the notice's item in 確認事項; the option's words once in
  // the notes under it.
  const auto spec = [](const std::string& code, const std::string& cert) {
    const FireSpecOption* o = fireSpecOption(code);
    if (!o) return std::string("未入力");
    if (o->certified) return "大臣認定 " + cert;
    return fireSpecStructureName(*o);  // lane drawcheck §12 (G-04): 準耐火構造 as it is, not 「防火構造」
  };
  // What to look at, short (the whole of it is stage 10's row).
  const auto what = [&](const PermitCheck& c, const std::string& code) {
    const FireSpecOption* o = fireSpecOption(code);
    if (c.state == "規定外")
      return std::string(c.details.find("防火構造が要ります") != std::string::npos ? "防火構造が要る（準防火構造では足りない）"
                                                                                : "準防火構造以上が要る");
    if (!o) return std::string("構造の仕様（防火）で選ぶ");
    // lane drawcheck §12 (G-21): the 号 named (it read 「令第136条の2 の号の性能」)
    if (c.state == "未評価")
      return std::string(c.details.find("第136条の2第一号") != std::string::npos   ? "令第136条の2第一号の構造による"
                         : c.details.find("第136条の2第二号") != std::string::npos ? "令第136条の2第二号の構造による"
                                                                                   : "令第136条の2 の号の構造による");
    if (o->level == "shielded") return shieldedEaveClause(e) + "（軒裏の防火被覆なし）";
    return o->certified ? std::string("認定書で照合") : fireSpecBasisWritten(e, *o);
  };
  std::vector<std::vector<std::string>> rows;
  // One row per storey (the walls in it counted, the nearest distance): the openings' rows stay on the same sheet; the
  // walls themselves are selected from stage 10's 外壁 row.
  if (compared(wallRow)) {
    std::vector<std::string> levels;
    for (const FireSpreadWall& w : spread.walls)
      if (std::find(levels.begin(), levels.end(), w.level) == levels.end()) levels.push_back(w.level);
    for (const std::string& level : levels) {
      int count = 0, metres = 0;
      double nearest = std::numeric_limits<double>::max();
      std::string name;
      for (const FireSpreadWall& w : spread.walls)
        if (w.level == level) {
          ++count;
          metres = w.metres;
          if (w.distance < nearest) {
            nearest = w.distance;
            const Object* o = document.find(w.wall);
            name = o && !isAppDefaultName(o->name) ? o->name : std::string();  // lane sectab: not 「Wall 27」 on the paper
          }
        }
      char distance[32];
      std::snprintf(distance, sizeof distance, "%.3f", nearest / 1000);
      rows.push_back({"外壁", level, count == 1 ? (name.empty() ? std::string("1 枚") : name)
                                                : std::to_string(count) + " 枚" + (name.empty() ? std::string() : "（一番近い " + name + "）"),
                      spec(e.wall, e.wallCert), distance, std::to_string(metres) + " m 以内", wallRow->state, what(*wallRow, e.wall)});
    }
  }
  if (compared(eaveRow))
    rows.push_back({"軒裏", "", "延焼のおそれのある部分の軒裏", spec(e.eave, e.eaveCert), "", "", eaveRow->state,
                    what(*eaveRow, e.eave)});
  else if (eaveRow)
    // Lane drawcheck (模擬審査 S-5): no rule of the zone for the 軒裏 here (法22条区域: 法第23条 is of the 外壁), but the walls
    // in the 延焼のおそれのある部分 have eaves whose 構造 the 立面図 states (施行規則 第1条の3 表一（ろ）): the row stays, 未入力
    // when none is chosen. The table's title says 軒裏 (it had no row for it).
    // Lane auditfix2 (審査の目 B-5): the 軒天's words when no fire construction is chosen (例題I: its 認定 is written there).
    rows.push_back({"軒裏", "", "延焼のおそれのある部分の軒裏",
                    fireSpecOption(e.eave) || soffitWords(document).empty() ? spec(e.eave, e.eaveCert) : std::string("外部仕上げの軒天"), "", "",
                    fireSpecOption(e.eave) ? eaveRow->state : soffitWords(document).empty() ? std::string("未入力") : std::string("入力済み"),
                    fireSpecOption(e.eave) ? what(*eaveRow, e.eave)
                    : !soffitWords(document).empty() ? soffitWords(document)
                                           // lane sheeteyes1: that no rule asks for it, as the 外壁・屋根の構成 says
                                           : std::string(eaveRow->state == "対象外" ? "軒裏の防火の規定は対象外。立面図に書く構造を" : "") +
                                                 "構造の仕様（防火）で選ぶ（立面図に明示：施行規則 第1条の3 表一（ろ））"});
  table.rows.insert(table.rows.begin(), rows.begin(), rows.end());
  table.title = "外壁・軒裏・開口部の延焼確認";
  table.headers = {"部位・符号", "階", "壁", "仕様・品番", "距離 (m)", "基準線", "状態", "確認事項"};
  std::vector<std::string> notes;
  const auto words = [](const char* part, const std::string& code) {
    const FireSpecOption* o = fireSpecOption(code);
    return o ? std::string(part) + "の仕様　" + o->label : std::string();
  };
  if (compared(wallRow) && !words("外壁", e.wall).empty()) notes.push_back(words("外壁", e.wall));
  if (eaveRow && !words("軒裏", e.eave).empty()) notes.push_back(words("軒裏", e.eave));
  notes.push_back("外壁・軒裏は構造の仕様（防火）で選んだ仕様。");
  notes.push_back("外壁は階ごと（掛かる枚数・一番近い外壁の距離）。");
  // Lane siteplan1: said on the 配置図 before.
  notes.push_back("防火上有効な公園・広場・川その他の空地・水面、耐火構造の壁、建物の角度による除外（法2条6号ただし書）は使っていない。");
  table.notes.insert(table.notes.begin(), notes.begin(), notes.end());
  return table;
}

// Lane permitspeed (docs/lanes/permitspeed.md): stage 10 of the permit workflow asks for these again and again (the walls
// 5 times): kept with the document while it is the same (Document::kept).
FireSpreadWalls fireSpreadWalls(const Document& document) {
  return document.keptButDevices<FireSpreadWalls>("fire_spread_walls", [&] { return fireSpreadWallsMade(document); });
}
std::vector<PermitCheck> fireEnvelopeChecks(const Document& document) {
  return document.kept<std::vector<PermitCheck>>("fire_envelope_checks", [&] { return fireEnvelopeChecksMade(document); });
}
FireLayerReview fireLayerReview(const Document& document) {
  return document.keptButDevices<FireLayerReview>("fire_layer_review", [&] { return fireLayerReviewMade(document); });
}

}  // namespace sbr::doc
