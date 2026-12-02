#include "sbr/RoofTypes.h"

#include <nlohmann/json.hpp>

namespace sbr::construction {
namespace {
// The layers under the roofing, as usual values to draw with (目安).
const WallLayer kUnderlay{"下葺き材（ルーフィング）", 1.0, "other"};
const WallLayer kSheathing{"野地板（構造用合板）", 12.0, "other"};
const WallLayer kRafters{"垂木（小屋組）", 60.0, "core"};

// 昭和46年建設省告示第109号 第1 第1号・第2号: every roofing (the text as read 2026-12-02, docs/lanes/rooflayers.md).
const std::string kAttach = "屋根ふき材は、荷重・外力で脱落・浮き上がりしないよう、垂木・梁・桁・野地板などの構造部材に取り付ける（告示109号 第1 第1号）";
const std::string kRust = "ふき材・緊結金物などが腐食・腐朽するおそれがある時は、有効なさび止め・防腐の措置をする（告示109号 第1 第2号）";
// Not a tile: the notice says no more than 第1号・第2号 (how many fixings, at what spacing, is not in it).
const std::string kMaker = "留め付け（吊子・くぎ・ねじの種類と間隔）は告示に数の定めが無い。ふき材の製造者の施工要領・仕様書で決め、図に書く";
}  // namespace

double RoofType::thickness() const {
  double sum = 0.0;
  for (const WallLayer& l : layers) sum += l.thickness;
  return sum;
}

const std::vector<RoofType>& roofTypes() {
  static const std::vector<RoofType> types = {
      {"metal_standing_seam", "屋根 金属板 立平葺き", "金属板（立平葺き）",
       {{"金属板（立平葺き）", 0.4, "finish"}, kUnderlay, kSheathing, kRafters},
       {kAttach, kRust, kMaker}},
      {"metal_horizontal", "屋根 金属板 横葺き", "金属板（横葺き）",
       {{"金属板（横葺き）", 0.4, "finish"}, kUnderlay, kSheathing, kRafters},
       {kAttach, kRust, kMaker}},
      {"metal_standing_seam_insulated", "屋根 金属板 立平葺き（屋根断熱・通気）", "金属板（立平葺き）",
       {{"金属板（立平葺き）", 0.4, "finish"}, kUnderlay, kSheathing, {"通気層（通気垂木）", 30.0, "other"},
        {"垂木・断熱材（垂木の間）", 105.0, "core"}},
       {kAttach, kRust, kMaker}},
      {"slate", "屋根 化粧スレート葺き", "化粧スレート",
       {{"化粧スレート", 6.0, "finish"}, kUnderlay, kSheathing, kRafters},
       {kAttach, kRust, kMaker}},
      {"clay_tile", "屋根 粘土瓦 桟瓦葺き", "粘土瓦（桟瓦）",
       {{"粘土瓦（桟瓦）", 20.0, "finish"}, {"瓦桟木", 15.0, "other"}, kUnderlay, kSheathing, kRafters},
       // 告示109号 第1 第3号 イ〜ニ (令和2年告示1435号の改正後、令和4年1月1日施行).
       {kAttach, kRust,
        "瓦は JIS A 5208（粘土がわら）-1996 に適合するもの又は同等以上の性能のもの（告示109号 第1 第3号、令和2年告示1435号で改正、令和4年1月1日施行）",
        "軒：J 形の軒瓦又は S 形・F 形の桟瓦を 3 本以上のくぎ（容易に抜け出ないよう加工したもの）又はねじで下地に緊結（同 第3号イ）",
        "けらば：袖瓦を 3 本以上のくぎ等で下地に緊結（同 第3号ロ）",
        "むね：下地に緊結した金物に芯材を取り付け、冠瓦をねじで芯材に緊結（同 第3号ハ）",
        "平部：桟瓦をくぎ等で下地に緊結。基準風速 V0 が 38 m/s 以上の区域、又は 32 m/s 以上で F 形を使う時（2 本以上のくぎ等で緊結する時を除く）は、"
        "隣の桟瓦とフックなどで構造耐力上有効に組み合わせる（同 第3号ニ）。V0（令第87条第2項）の区域はここでは照らしていない",
        "構造計算（平成12年建設省告示第1458号）で安全を確かめた時は、第3号イ〜ニによらなくてよい（同 第3号ただし書き）"}},
  };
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
                     {"fixing", t.fixing}});
  }
  return nlohmann::json{{"types", types}, {"basis", roofFixingBasis()}}.dump();
}
}  // namespace sbr::construction
