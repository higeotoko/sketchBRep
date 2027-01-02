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
      {"Sill check", QStringLiteral("土台とアンカーボルトの検定の入力")},  // docs/lanes/structurecalc.md
      {"Wall line inputs", QStringLiteral("鉛直構面の検討の入力")},  // docs/lanes/structurecalc.md
      {"Foundation Pressure", QStringLiteral("べた基礎の接地圧の入力")},  // docs/lanes/structurecalc.md
      {"Foundation Beams", QStringLiteral("基礎梁と底盤の検定の入力")},  // docs/lanes/structurecalc.md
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
      {"Floor From Walls", QStringLiteral("外壁の内側に床を作る")}, {"Reverse Stair", QStringLiteral("階段の向きを反対にする")},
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
      // Lane decided1 (ownertrial2): these were shown in English; tests/check_step_names.py finds the next one.
      {"Activate Section", QStringLiteral("断面の切断を使う")},
      {"Attic storage", QStringLiteral("小屋裏物置")},
      {"Beam timber", QStringLiteral("梁の樹種・等級")},
      {"Clear Sections", QStringLiteral("断面の切断を解く")},
      {"Clear Site Ground", QStringLiteral("敷地の地盤の指定を解除")},
      {"Clear Site Road", QStringLiteral("道路の指定を解除")},
      {"Column joints", QStringLiteral("柱頭・柱脚の金物")},
      {"Construction Defaults", QStringLiteral("架構の初めの値")},
      {"Detail Drawings", QStringLiteral("部分詳細図の選び")},
      {"Detail Inputs", QStringLiteral("詳細図の入力")},
      {"District Plan", QStringLiteral("地区計画")},
      {"Divide Room", QStringLiteral("室を分ける")},
      {"Door To Floor", QStringLiteral("扉を床まで下げる")},
      {"Drawing Choices", QStringLiteral("図面の選び（出す範囲など）")},
      {"Energy House", QStringLiteral("省エネ計算の入力")},
      {"Energy House Result", QStringLiteral("省エネ計算の結果")},
      {"Energy Web Result", QStringLiteral("外皮計算の結果")},
      {"Equipment", QStringLiteral("設備の一覧")},
      {"Exterior Works", QStringLiteral("外構")},
      {"Fire construction", QStringLiteral("防火の構造")},
      {"Fixture Outlets", QStringLiteral("器具の給排水の位置")},
      {"Fixture Plumbing", QStringLiteral("器具の給排水")},
      {"Floor post product", QStringLiteral("鋼製束の製品")},
      {"Floor post products", QStringLiteral("鋼製束の製品")},
      {"Foundation ground", QStringLiteral("基礎・地盤の入力")},
      {"Frame joints", QStringLiteral("継手の形・緊結")},
      {"Ground stress", QStringLiteral("地盤・鉄筋・コンクリートの許容応力度")},
      {"Height study", QStringLiteral("高さの検討")},
      {"Insulation Exposure", QStringLiteral("断熱の部位の外気に接する区分")},
      {"Insulation Line Pen", QStringLiteral("断熱線のペン")},
      {"Interior materials", QStringLiteral("内装の材料")},
      {"Joint products", QStringLiteral("接合金物の製品")},
      {"Label Position", QStringLiteral("図の字の位置")},
      {"Label Positions", QStringLiteral("図の字の位置")},
      {"Leader Angle", QStringLiteral("引出線の角度")},
      {"Load inputs", QStringLiteral("建物の重さの入力")},
      {"Lower Floor", QStringLiteral("床を下げる")},
      {"Member check", QStringLiteral("部材の検定の入力")},
      {"Opening Smoke", QStringLiteral("開口の排煙")},
      {"Other Laws", QStringLiteral("その他の申請・届出の入力")},
      {"Pipe Routes", QStringLiteral("配管の道")},
      {"Place house devices", QStringLiteral("家全体の照明・電気の案")},
      {"Plumbing", QStringLiteral("給排水の仕様")},
      {"Preview", QStringLiteral("プレビュー")},
      {"Applied Preview", QStringLiteral("プレビューの内容の適用")},
      {"AI proposal", QStringLiteral("AI の提案の適用")},
      {"Project Outline", QStringLiteral("計画概要")},
      {"Region Values", QStringLiteral("地域の値")},
      {"Restore Floor", QStringLiteral("下げた床を戻す")},
      {"Room Name", QStringLiteral("室の名前")},
      {"Room Smoke", QStringLiteral("室の排煙")},
      {"Saved selection", QStringLiteral("保存した選択")},
      {"Section Fill Visibility", QStringLiteral("断面の塗りの表示")},
      {"Section Plane Visibility", QStringLiteral("切断面の表示")},
      {"Seismic inputs", QStringLiteral("地震力の入力")},
      {"Set Joinery Specification", QStringLiteral("建具の仕様")},
      {"Sheet scales", QStringLiteral("紙ごとの縮尺")},
      {"Site Boundary", QStringLiteral("敷地境界")},
      {"Site Drainage", QStringLiteral("敷地の排水・擁壁")},
      {"Site Fences", QStringLiteral("塀")},
      {"Site Ground", QStringLiteral("敷地の地盤")},
      {"Site Ground Zones", QStringLiteral("敷地の地盤の区域")},
      {"Site Markers", QStringLiteral("境界標")},
      {"Site North", QStringLiteral("真北")},
      {"Site Passages", QStringLiteral("敷地内の通路")},
      {"Site Road", QStringLiteral("道路")},
      {"Stairs Beside Timbers", QStringLiteral("階段の欠き")},
      {"Standard Specifications", QStringLiteral("標準の仕様")},
      {"Structural materials", QStringLiteral("使用構造材料")},
      {"Sun", QStringLiteral("太陽の位置")},
      {"Switchboard circuits", QStringLiteral("分電盤の回路")},
      {"Text Heights", QStringLiteral("図の字の高さ")},
      {"Try Lower Floor", QStringLiteral("床を下げる（試し）")},
      {"Vicinity Map", QStringLiteral("付近見取図")},
      {"Wall Quantity Inputs", QStringLiteral("壁量計算の入力")},
      {"layout", QStringLiteral("耐力壁の割り付け")},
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
      {"Section", QStringLiteral("断面の切断")}, {"Pipe Run", QStringLiteral("配管")}, {"site device", QStringLiteral("屋外の設備")},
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
