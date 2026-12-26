#include "sbr/RoofTypes.h"

#include <algorithm>
#include <nlohmann/json.hpp>

namespace sbr::construction {
namespace {
// The layers under the roofing, as usual values to draw with (目安).
const WallLayer kUnderlay{"下葺き材（ルーフィング）", 1.0, "other"};
const WallLayer kSheathing{"野地板（構造用合板）", 12.0, "other"};
const WallLayer kRafters{"垂木（小屋組）", 60.0, "core"};

// 昭和46年建設省告示第109号 第1 第1号・第2号: every roofing (the text as read 2026-12-02, docs/lanes/rooflayers.md). Short:
// a table's cell is one line; the conditions in full go to the notes (wrapped).
const std::string kAttach = "垂木・梁・桁・野地板などの構造部材に取り付ける（告示109号 第1 第1号）";
const std::string kRust = "ふき材・緊結金物のさび止め・防腐の措置（同 第2号）";
// Not a tile: the notice says no more than 第1号・第2号 (how many fixings, at what spacing, is not in it).
const std::string kMaker = "留め付けの種類・間隔は製造者の施工要領で決める（告示に数の定め無し）";
const std::vector<std::string> kAttachNotes = {
    "屋根ふき材の取付け（告示109号 第1）：第1号 屋根ふき材は、荷重・外力で脱落・浮き上がりを起こさないよう、たるき・梁・けた・"
    "野地板などの構造部材に取り付ける。第2号 ふき材・緊結金物などが腐食・腐朽するおそれがある時は、有効なさび止め・防腐の措置をする。"};
const std::vector<std::string> kMakerNotes = {
    "金属板・化粧スレートの留め付け（吊子・くぎ・ねじの種類と間隔）は告示109号に数の定めが無い（第1号・第2号だけ。第3号は瓦）。"
    "ふき材の製造者の施工要領・仕様書で決め、図に書く。第3号の屋根瓦に金属屋根・スレート屋根等は含まれない（国住指第3120号 令和2年"
    "12月7日 技術的助言 第1 の 2。国土交通省の PDF 001376861 を 2026-12-21 に読んだ）。"};
}  // namespace

double RoofType::thickness() const {
  double sum = 0.0;
  for (const WallLayer& l : layers) sum += l.thickness;
  return sum;
}

const std::vector<RoofType>& roofTypes() {
  static const std::vector<RoofType> types = [] {
  std::vector<RoofType> base = {
      {"metal_standing_seam", "屋根 金属板 立平葺き", "金属板（立平葺き）",
       {{"金属板（立平葺き）", 0.4, "finish"}, kUnderlay, kSheathing, kRafters},
       {kAttach, kRust, kMaker},
       {kAttachNotes[0], kMakerNotes[0]}},
      {"metal_horizontal", "屋根 金属板 横葺き", "金属板（横葺き）",
       {{"金属板（横葺き）", 0.4, "finish"}, kUnderlay, kSheathing, kRafters},
       {kAttach, kRust, kMaker},
       {kAttachNotes[0], kMakerNotes[0]}},
      {"metal_standing_seam_insulated", "屋根 金属板 立平葺き（屋根断熱・通気）", "金属板（立平葺き）",
       {{"金属板（立平葺き）", 0.4, "finish"}, kUnderlay, kSheathing, {"通気層（通気垂木）", 30.0, "other"},
        {"垂木・断熱材（垂木の間）", 105.0, "core"}},
       {kAttach, kRust, kMaker},
       {kAttachNotes[0], kMakerNotes[0]}},
      {"slate", "屋根 化粧スレート葺き", "化粧スレート",
       {{"化粧スレート", 6.0, "finish"}, kUnderlay, kSheathing, kRafters},
       {kAttach, kRust, kMaker},
       {kAttachNotes[0], kMakerNotes[0]}},
      {"clay_tile", "屋根 粘土瓦 桟瓦葺き", "粘土瓦（桟瓦）",
       {{"粘土瓦（桟瓦）", 20.0, "finish"}, {"瓦桟木", 15.0, "other"}, kUnderlay, kSheathing, kRafters},
       // 告示109号 第1 第3号 イ〜ニ (令和2年告示1435号の改正後、令和4年1月1日施行).
       {kAttach, kRust, "瓦：JIS A 5208（粘土がわら）適合又は同等以上（同 第3号）",
        "軒：軒瓦・桟瓦を 3 本以上のくぎ等で下地に緊結（同 第3号イ）",
        "けらば：袖瓦を 3 本以上のくぎ等で下地に緊結（同 第3号ロ）",
        "むね：冠瓦をねじで芯材に緊結（同 第3号ハ）",
        "平部：桟瓦をくぎ等で緊結、V0 により組み合わせ（同 第3号ニ）"},
       {kAttachNotes[0],
        "瓦（告示109号 第1 第3号、令和2年国土交通省告示第1435号で改正、令和4年1月1日施行）：瓦は JIS A 5208（粘土がわら）-1996 に"
        "適合するもの又は同等以上の性能のもの。くぎ等＝容易に抜け出ないよう加工したくぎ又はねじ。イ 軒：J 形の軒瓦又は S 形・F 形の桟瓦を"
        " 3 本以上のくぎ等で下地に緊結。ロ けらば：袖瓦を 3 本以上のくぎ等で緊結。ハ むね：下地に緊結した金物に芯材を取り付け、冠瓦をねじで"
        "芯材に緊結。ニ 平部：桟瓦をくぎ等で下地に緊結し、基準風速 V0（令第87条第2項）が 38 m/s 以上の区域、又は 32 m/s 以上で F 形を"
        "使う時（2 本以上のくぎ等で緊結する時を除く）は、隣の桟瓦をフックなどで構造耐力上有効に組み合わせる。V0 は敷地の地域のデータの値"
        "（告示1454号 第2）で照らす（申請の工程の屋根の行。地域のデータに無い時は要確認）。平成12年建設省告示第1458号の構造計算で安全を確かめた時は、イ〜ニによらなくてよい。"}},
  };
  // Lane nobori4 (docs/406 その 22): each build-up on 垂木 also as 登り梁＋野地直張り: the 野地板 laid on the 登り梁, no 垂木
  // layer (the roof's underside is then the 野地板's, and the 登り梁's top is there).
  std::vector<RoofType> all = base;
  for (const RoofType& t : base) {
    const auto rafters = std::find_if(t.layers.begin(), t.layers.end(), [](const WallLayer& l) { return l.name == kRafters.name; });
    if (rafters == t.layers.end()) continue;
    RoofType nobori = t;
    nobori.id += "_nobori";
    // the name as short as a registered type's name may be (40 letters): 「登り梁 化粧スレート葺き」
    nobori.name = "登り梁 " + (t.name.rfind("屋根 ", 0) == 0 ? t.name.substr(std::string("屋根 ").size()) : t.name);
    nobori.layers.erase(nobori.layers.begin() + (rafters - t.layers.begin()));
    all.push_back(std::move(nobori));
  }
  return all;
  }();
  return types;
}

const RoofType* roofType(const std::string& id) {
  for (const RoofType& t : roofTypes())
    if (t.id == id) return &t;
  return nullptr;
}

std::string roofFixingBasis() {
  return "屋根ふき材の取付け：令第39条第2項・昭和46年建設省告示第109号 第1（令和2年国土交通省告示第1435号の改正後、令和4年1月1日"
         "施行）。告示の本文は国土交通省の告示の PDF で 2026-12-02 に読んだ。層の厚さは描くための目安（製品・仕様書で確かめ、種類の"
         "登録で直す）。";
}
std::string roofTypesJson() {
  nlohmann::json types = nlohmann::json::array();
  for (const RoofType& t : roofTypes()) {
    nlohmann::json layers = nlohmann::json::array();
    for (const WallLayer& l : t.layers) layers.push_back({{"name", l.name}, {"thickness", l.thickness}, {"role", l.role}});
    types.push_back({{"id", t.id}, {"name", t.name}, {"roofing", t.roofing}, {"thickness", t.thickness()}, {"layers", layers},
                     {"fixing", t.fixing}, {"fixing_notes", t.notes}});
  }
  return nlohmann::json{{"types", types}, {"basis", roofFixingBasis()}}.dump();
}
}  // namespace sbr::construction
