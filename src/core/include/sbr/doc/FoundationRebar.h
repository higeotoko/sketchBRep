#pragma once

// Lane rebarloft (docs/428 「致命傷になりうる物」の 2, docs/lanes/rebarloft.md): the rebar (配筋) of a strip or mat
// foundation plan and its 人通口, as the person gives them (generate_foundation inputs.rebar and inputs.passages[].
// reinforcement), compared with 平成12年建設省告示第1347号 第一 (as amended by 令和7年国土交通省告示第215号) and, for
// reference only, with 建築基準法施行令 第73条・第74条・第79条 (第3章第6節: whether it is a review item for a timber
// house's foundation is not settled by the text: 令第71条).
//
// The notice's figures (read on 2026-12-05, research note rebar-loft-source.md §1.1):
//   (令和6年国土交通省告示第1005号 第四条, in force 2025-04-01, made 五号イ・ロ・ハ・ニ into 五号・六号・七号・八号: lane wood2)
//   第3項五号: 立上りの主筋 径12 mm 以上の異形鉄筋を、立上りの上端と立上りの下部の底盤にそれぞれ 1 本以上
//   第3項六号: 立上りの補強筋 径9 mm 以上を 30 cm 以下の間隔で縦に
//   第3項七号: べた基礎の底盤の補強筋 径9 mm 以上を縦横に 30 cm 以下の間隔で
//   第3項八号: 換気口を設ける時は、その周辺に径9 mm 以上の補強筋
//   第4項一号: 布基礎は第3項の各号（七号を除く）による
//   第4項三号: 布基礎の底盤の幅が 24 cm を超える時、底盤に径9 mm 以上を 30 cm 以下の間隔で、底盤の両端の径9 mm 以上と緊結
// The notice has nothing on a 人通口: its reinforcement is the designer's choice, shown as given and never compared.
//
// A bar is written as its name: "D13" (異形鉄筋, the number its 呼び名) or "φ9" (丸鋼, the diameter). The comparison
// takes the number of the name as the diameter; the bar's nominal diameter (JIS G 3112) is not read here (見る事).

#include <optional>
#include <string>
#include <vector>

#include <gp_Trsf.hxx>
#include <nlohmann/json.hpp>

#include "sbr/doc/FoundationGround.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;
struct Object;
struct PermitCheck;

struct RebarBar {
  bool deformed = true;
  double dia = 0;     // the number of the name (mm)
  std::string text;   // as written back: "D13" / "φ9"
};
std::optional<RebarBar> parseRebarBar(const std::string& text);

// inputs.rebar checked and written back in one form; throws std::runtime_error with the words for the person.
// Keys (all optional; {} or null takes it away):
//   top {bar, count}, bottom {bar, count}           立上りの主筋（上端・下部の底盤）
//   vertical {bar, pitch, hook}                     立上りの補強筋（縦）
//   web {bar, count}                                腹筋（告示に決まり無し）
//   slab {bar, pitch, both_ways, layers 1|2, hook}  べた基礎の底盤
//   footing {bar, pitch}, footing_edge {bar}        布基礎の底盤（第4項三号）
//   vent {bar}                                      換気口の周辺（八号）
//   grade, concrete_fc (N/mm2), slump (cm), cover_stem / cover_base (mm), lap (×径), anchorage (×径), source
nlohmann::json normalizeFoundationRebar(const nlohmann::json& rebar, bool mat);
// Lane bugfix1 (review 1): a strip or mat plan's 人通口 rows from its record (manifest): the given ones (inputs.passages)
// and the ones added so every underfloor compartment is reached (manifest auto_passages; a plan saved before kept them
// among inputs.passages, "auto": true). addedOnly: the added ones only.
nlohmann::json foundationPassageRows(const nlohmann::json& manifest, bool addedOnly = false);
// inputs.passages[].reinforcement: {bar, extend (mm each side), diagonal, anchorage (mm)} (designer's choice).
// Lane stepcrawl1, `step` (a 人通口 in the wall of a step): also the numbers of bars, over / under (横筋 over and under the opening),
// corner (斜め筋, all of them), side {bar, count: on each side}: without them no number is made up.
nlohmann::json normalizePassageReinforcement(const nlohmann::json& reinforcement, bool step = false);
// Lane stdspec2: is a part of the foundation not as it was made (generate_foundation then asks before it makes it again)?
bool foundationChangedByHand(const Document& document, const Object& root);

// Lane found2 (docs/lanes/found2.md): a 人通口 against 国土交通省住宅局「申請・審査マニュアル」（2024年11月 第3版）第3章 p.118
// 図3-35 注1)〜6): 横筋 D13 (長さ 550＋幅＋550 以上)・斜め筋 D10 (定着 400 以上)、幅 600 以下、柱間隔 1.82 m 以下の下部で柱から近い方の
// 端まで 300 以内、柱間隔が 1.82 m を超える下部は構造計算。審査の手引きで法令の規定ではない。
// passage: {width, reinforcement?{bar, extend, diagonal, anchorage}}; spanMm: the posts' spacing either side of it (centre to
// centre), nearMm: the clear distance from a post's face to its nearer end; nullopt: not read. Returns {status: ok | ng |
// undecided, items: [{item, status, text}], fix, basis}.
nlohmann::json foundationPassageCheck(const nlohmann::json& passage, std::optional<double> spanMm, std::optional<double> nearMm);
// Lane codereview16: a plan's 人通口 against it with the columns as they stand now (a column goes along with a window, or is moved,
// long after the foundation was made: the record of that day went on saying 「合う」). The rows of the plan's record (manifest
// passage_checks) in their order, read once per state of the document; what cannot be read any more is undecided. No record: null.
nlohmann::json foundationPassageChecks(const Document& document, const Object& foundation);
inline constexpr char kPassageBasis[] =
    "申請・審査マニュアル（国土交通省住宅局、2024年11月 第3版）第3章 図3-35 人通口まわりの補強例 注1)〜6)（p.118）。"
    "審査の手引きの例で、法令の規定ではない（平12建告1347号に人通口の値は無い）";

// Lane sheetfix1 (A-6): what the sheets say of the guide: the example the passages are made after, not a verdict.
inline constexpr char kPassageGuideWords[] =
    "告示第1347号に人通口の決まりは無く、国交省 審査マニュアル 図3-35 の例（幅 600 以下、柱間 1.82 m 以下、柱から 300 以内、横筋 550＋幅＋550、斜め筋の定着 400。"
    "手引きで、法令の規定ではない）を目安にする";
// Lane sheetfix1 (A-6): 人通口の照合表 (保存用 only): each 人通口 against the guide's example and the anchor bolts, with the reason and
// the fix. No rows without a 人通口.
draw::Table foundationPassageTable(const Document& document);
// Lane sheetfix1 (A-5): the 人通口 with anchor bolts standing in them, on the model as it is now.
struct PassageBolts {
  std::string plan;
  double x = 0, y = 0, width = 0;
  bool added = false;            // one the app added
  std::vector<std::string> bolts;  // ids
  bool unavoidable = false;      // an added one with no place clear of the bolts in its stretch of stem
  bool jointInTheWay = false;    // lane examplefix2: only a sill's joint keeps it from the free place (freeX, freeY)
  double freeX = 0, freeY = 0;
  double moveMm = 0;             // along the stem to have none in it (the nearer way)
};
std::vector<PassageBolts> passageBoltClashes(const Document& document);
// The 人通口 that do not fit the guide (or could not be judged), one text; empty: none.
struct PassageGuideReport {
  int total = 0, ng = 0, undecided = 0;
  nlohmann::json passages = nlohmann::json::array();  // the ng and undecided ones' records
  std::string text;
};
PassageGuideReport passageGuideReport(const Document& document);

// The rows of one strip or mat plan (its inputs and name) for the 基礎・地盤説明書 (FoundationGround.cpp).
void addFoundationRebarRows(const Document& document, const nlohmann::json& inputs, const std::string& part,
                            std::vector<FoundationRow>& rows);

// 基礎の配筋表 beside the section detail (rows only when the first strip or mat plan has rebar).
draw::Table foundationRebarTable(const Document& document);
// 構造詳細図（人通口まわりの補強）: the stem in elevation at the first 人通口 given a reinforcement, at its view's
// spec.paperScale (1:10 where it goes on A3: lane rebardraw1).
std::optional<draw::View> foundationPassageDetailView(const Document& document);
struct BarDetail;  // FoundationSections.h: with the bars it is drawn from
std::optional<BarDetail> foundationPassageDetail(const Document& document);

// Stage 8 (基礎): per strip or mat plan, its rebar against the notice, 令73・74・79 for reference, the 人通口.
std::vector<PermitCheck> foundationRebarChecks(const Document& document);

// The 基礎・土台伏図: each 人通口 (two short lines across the stem at its ends, 人通口 and its width).
// Lane structdraw (A-9): the words' point is the opening's middle on the stem (a leader then ends on the opening); the
// reinforcement is said once in `notes` when every 人通口 has the same, else with each.
std::vector<draw::Item> foundationPassageMarks(const Document& document, const draw::ViewSpec& spec, const gp_Trsf& toLocal,
                                               std::vector<std::string>* notes = nullptr);

}  // namespace sbr::doc
