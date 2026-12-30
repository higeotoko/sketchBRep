// Lane gui3 (hands-on report 2026-12-17: 「元に戻す: Move Edge」): the names of the undo steps in Japanese on the menu.
// The core names its steps in English (they are also what the AI reads in get_changes); the screen says them in the
// words of the screen. A name made of a verb and a thing ("Move Edge", "Change wall") is said thing-first; a name
// not known is shown as it is.
#include "StepNames.h"

#include <map>
#include <string>

namespace sbr::app {

namespace {

const std::map<std::string, QString>& wholeNames() {
  static const std::map<std::string, QString> names = {
      {"AI batch", QStringLiteral("AI のまとめた操作")},
      {"Push/Pull", QStringLiteral("プッシュ/プル")},
      {"Push/Pull (join)", QStringLiteral("プッシュ/プル（つなぐ）")},
      {"Follow Me", QStringLiteral("フォローミー")},
      {"Face from selected edges", QStringLiteral("選んだ辺から面")},
      {"Move (SketchUp)", QStringLiteral("移動（SketchUp から）")},
      {"Replace From SketchUp", QStringLiteral("SketchUp から置き換え")},
      {"Update from SketchUp", QStringLiteral("SketchUp から更新")},
      {"Opening Size", QStringLiteral("開口の大きさ")},
      {"Opening Top", QStringLiteral("開口の上の辺の傾き")},  // docs/lanes/slopewin1.md
      {"Members on Grid", QStringLiteral("通り芯に柱・梁を配置")},
      {"Place on grid", QStringLiteral("通り芯に配置")},
      {"Light switches", QStringLiteral("照明とスイッチのつなぎ")},  // lane light1
      {"Pin To Grid", QStringLiteral("通り芯に付ける")},
      {"Unpin From Grid", QStringLiteral("通り芯から外す")},
      {"Guide to Level", QStringLiteral("ガイドをレベルに")},
      {"Mark Basement Dwellings", QStringLiteral("地階の住戸の印")},
      {"Square Wall Corners", QStringLiteral("壁の角を直角に納める")},
      {"Opening Without Fitting", QStringLiteral("建具の無い開口")},
      {"Home Fire Alarm Exemption", QStringLiteral("住宅用火災警報器の免除")},
      {"Cut Roof By Upper Storey", QStringLiteral("上の階で屋根を切る")},
      {"Open Floor For Stair", QStringLiteral("階段の床の穴をあける")},
      {"Close Floor For Stair", QStringLiteral("階段の床の穴を閉じる")},
      {"Open Floor For Earth Floor", QStringLiteral("土間の床をあける")},
      {"Fit Walls To Roof", QStringLiteral("壁を屋根に合わせる")},
      {"Fit Walls To Sill", QStringLiteral("壁を土台に合わせる")},
      {"Release Walls From Roof", QStringLiteral("壁を屋根から外す")},
      {"Release Walls From Sill", QStringLiteral("壁を土台から外す")},
      {"Unhide All", QStringLiteral("全部を表示")},
      {"Show Hidden Edges", QStringLiteral("隠れた辺を表示")},
      {"Specification Inputs", QStringLiteral("特記仕様書の入力")},  // lane finishspec1
      {"Finish Materials", QStringLiteral("仕上材の製品")},
      {"Beam Holes", QStringLiteral("梁の孔の決まり")},
      {"Draw Typed", QStringLiteral("数値で描く")},
  };
  return names;
}

// Verbs: said after the thing ("辺の移動").
const std::map<std::string, QString>& verbs() {
  static const std::map<std::string, QString> words = {
      {"Move", QStringLiteral("移動")},       {"Rotate", QStringLiteral("回転")},
      {"Scale", QStringLiteral("尺度")},      {"Copy", QStringLiteral("コピー")},
      {"Delete", QStringLiteral("削除")},     {"Remove", QStringLiteral("削除")},
      {"Change", QStringLiteral("変更")},     {"Edit", QStringLiteral("編集")},
      {"Set", QStringLiteral("設定")},        {"Add", QStringLiteral("追加")},
      {"New", QStringLiteral("新規")},        {"Define", QStringLiteral("定義")},
      {"Duplicate", QStringLiteral("複製")},  {"Paint", QStringLiteral("塗装")},
      {"Join", QStringLiteral("結合")},       {"Split", QStringLiteral("分割")},
      {"Erase", QStringLiteral("消去")},      {"Reverse", QStringLiteral("反転")},
      {"Make", QStringLiteral("作成")},       {"Assign", QStringLiteral("割り当て")},
      {"Attach", QStringLiteral("取り付け")}, {"Release", QStringLiteral("解除")},
      {"Fill", QStringLiteral("埋める")},     {"Rename", QStringLiteral("名前の変更")},
      {"Inherit", QStringLiteral("引き継ぎ")}, {"Intersect", QStringLiteral("交差")},
      {"Place", QStringLiteral("配置")},      {"Unsoften", QStringLiteral("柔らかさを戻す")},
      {"Show", QStringLiteral("表示")},       {"Stop", QStringLiteral("終了")},
      {"Flash", QStringLiteral("水切り")},    {"Mark", QStringLiteral("印")},
      {"Hide", QStringLiteral("非表示")},     {"Unlock", QStringLiteral("ロック解除")},
  };
  return words;
}

// Things (and names that are a thing alone).
const std::map<std::string, QString>& things() {
  static const std::map<std::string, QString> words = {
      {"Edge", QStringLiteral("辺")},          {"Edges", QStringLiteral("辺")},
      {"Corner", QStringLiteral("角の点")},    {"Vertex", QStringLiteral("点")},
      {"Face", QStringLiteral("面")},          {"Faces", QStringLiteral("面")},
      {"Line", QStringLiteral("線")},          {"Lines", QStringLiteral("線")},
      {"Arc", QStringLiteral("円弧")},         {"Box", QStringLiteral("箱")},
      {"Curve", QStringLiteral("曲線")},       {"Text", QStringLiteral("文字")},
      {"Hole", QStringLiteral("穴")},          {"Holes", QStringLiteral("穴")},
      {"Opening", QStringLiteral("開口")},     {"Openings", QStringLiteral("開口")},
      {"Wall", QStringLiteral("壁")},          {"wall", QStringLiteral("壁")},
      {"Walls", QStringLiteral("壁")},         {"Slab", QStringLiteral("床")},
      {"slab", QStringLiteral("床")},          {"Roof", QStringLiteral("屋根")},
      {"Roofs", QStringLiteral("屋根")},       {"Stair", QStringLiteral("階段")},
      {"Member", QStringLiteral("部材")},      {"Canopy", QStringLiteral("庇")},
      {"Balcony", QStringLiteral("バルコニー")}, {"Porch", QStringLiteral("ポーチ")},
      {"Bay Window", QStringLiteral("出窓")},  {"Ceiling", QStringLiteral("天井")},
      {"Ceilings", QStringLiteral("天井")},    {"Material", QStringLiteral("マテリアル")},
      {"Component", QStringLiteral("コンポーネント")}, {"Component Axes", QStringLiteral("コンポーネントの軸")},
      {"Group", QStringLiteral("グループ化")}, {"Ungroup", QStringLiteral("グループ解除")},
      {"Explode", QStringLiteral("分解")},     {"Grid", QStringLiteral("通り芯")},
      {"Grid Lines", QStringLiteral("通り芯")}, {"Type", QStringLiteral("型")},
      {"Type Name", QStringLiteral("型の名前")}, {"Fitting Type", QStringLiteral("建具の型")},
      {"Opening Type", QStringLiteral("開口の型")}, {"Opening Mark", QStringLiteral("開口の符号")},
      {"Opening Daylight", QStringLiteral("開口の採光")}, {"Room Daylight", QStringLiteral("室の採光")},
      {"Attribute", QStringLiteral("属性")},   {"Position", QStringLiteral("位置")},
      {"Storey", QStringLiteral("階")},        {"Levels", QStringLiteral("レベル")},
      {"To Levels", QStringLiteral("レベル")}, {"Unique", QStringLiteral("固有にする")},
      {"device", QStringLiteral("設備")},      {"device mount", QStringLiteral("設備の取付")},
      {"light device", QStringLiteral("照明・電気")}, {"room devices", QStringLiteral("室の照明・電気")},  // lane light1
      {"device row", QStringLiteral("照明・電気")},
      {"device ventilation", QStringLiteral("設備の換気")}, {"fixture", QStringLiteral("水回り")},
      {"Furnishing", QStringLiteral("造作を置く")}, {"Furnishings", QStringLiteral("造作を置く")},  // lane furniture1
      {"furnishings", QStringLiteral("造作")}, {"Change Furnishing", QStringLiteral("造作を直す")},
      {"each", QStringLiteral("それぞれ")},    {"Roof Flashing", QStringLiteral("屋根の水切り")},
      {"Roof Part", QStringLiteral("屋根の部品を置く")}, {"Roof Parts", QStringLiteral("屋根の部品を置く")},  // docs/lanes/roofparts1.md
      {"Change Roof Part", QStringLiteral("屋根の部品を直す")},
      {"Roof Members", QStringLiteral("野地板・鼻隠しなどの材料・厚さを替える")},  // docs/lanes/roofmat1.md
      {"Roof Joins", QStringLiteral("屋根のつながり")}, {"Earth Floor", QStringLiteral("土間")},
      {"Fitting Type", QStringLiteral("建具の型")}, {"Edges", QStringLiteral("辺")},
      {"Align", QStringLiteral("整列")},       {"Array", QStringLiteral("配列")},
      {"Mirror", QStringLiteral("鏡像")},      {"Offset", QStringLiteral("オフセット")},
      {"Extrude", QStringLiteral("押し出し")}, {"Revolve", QStringLiteral("回転体")},
      {"Shell", QStringLiteral("シェル")},     {"Fillet", QStringLiteral("フィレット")},
      {"Fillet Lines", QStringLiteral("線のフィレット")}, {"Tidy", QStringLiteral("整理")},
      {"Paste", QStringLiteral("貼り付け")},   {"Follow", QStringLiteral("追随")},
      {"Following", QStringLiteral("追随")},   {"Insulation", QStringLiteral("断熱")},
      {"Room Finish", QStringLiteral("室の仕上げ")}, {"Room Ventilation", QStringLiteral("室の換気")},
      {"Roof Tiles", QStringLiteral("屋根の葺き材")}, {"Roof Type", QStringLiteral("屋根の種類")},
      {"Rafter Layer", QStringLiteral("垂木の層")}, {"Wall Type", QStringLiteral("壁の種類")},
      {"Work Grid", QStringLiteral("作業グリッド")}, {"Site Zone", QStringLiteral("用途地域")},
      {"Sash Product", QStringLiteral("サッシの製品")}, {"Sash", QStringLiteral("サッシ")},
      {"Daylight Factors", QStringLiteral("採光補正係数")}, {"Energy Route", QStringLiteral("省エネの経路")},
      {"Opening Performance", QStringLiteral("開口の性能")}, {"Opening Fire Equipment", QStringLiteral("開口の防火設備")},
      {"Opening Veranda", QStringLiteral("開口のバルコニー")}, {"Fire Spread Conditions", QStringLiteral("延焼の条件")},
      {"Site Height Conditions", QStringLiteral("敷地の高さの条件")}, {"Member Section", QStringLiteral("部材の断面")},
      {"Balconies Follow", QStringLiteral("バルコニーの追随")}, {"Canopies Follow", QStringLiteral("庇の追随")},
      {"Solid", QStringLiteral("ソリッド")},   {"Union", QStringLiteral("結合")},
      {"Subtract", QStringLiteral("差")},      {"Intersection", QStringLiteral("共通部分")},
  };
  return words;
}

}  // namespace

QString stepName(const std::string& name) {
  if (name.empty()) return {};
  if (const auto it = wholeNames().find(name); it != wholeNames().end()) return it->second;
  if (const auto it = things().find(name); it != things().end()) return it->second;
  // "<Verb> <thing>": the thing, then the verb.
  const auto space = name.find(' ');
  if (space != std::string::npos) {
    const std::string verb = name.substr(0, space), rest = name.substr(space + 1);
    if (const auto v = verbs().find(verb); v != verbs().end()) {
      if (const auto t = things().find(rest); t != things().end()) return t->second + QStringLiteral("の") + v->second;
      return QString::fromStdString(rest) + QStringLiteral("の") + v->second;
    }
    if (const auto t = things().find(verb); t != things().end())  // "Solid union" and the like
      if (const auto r = things().find(rest); r != things().end()) return t->second + QStringLiteral("の") + r->second;
  } else if (const auto v = verbs().find(name); v != verbs().end()) {
    return v->second;
  }
  return QString::fromStdString(name);
}

}  // namespace sbr::app
