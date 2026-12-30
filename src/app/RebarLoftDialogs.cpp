// Lane rebarloft (docs/lanes/rebarloft.md, docs/428 「致命傷になりうる物」の 2・3): the screens of
// - 配筋・人通口（ツール › 基礎）: a strip or mat foundation plan's rebar and its 人通口 with their reinforcement, applied
//   with Modeler::generateFoundation (replace: the plan made again with its own inputs and these; one undo step). The
//   rows of the 基礎・地盤説明書 for the plan (告示1347号 第一 との照合) are shown under it and after each 適用;
// - 小屋裏物置（ツール › 木造）: the attic storages in a table (a rectangle or polygon drawn on the storage's floor and
//   selected gives a row's outline and floor height), applied with doc::setAtticStorages (one undo step); the checks
//   (住指発第682号、地域の取扱い、告示1100号 第三 第2項) shown under it.
// The AI does the same with generate_foundation (inputs.rebar / passages) and set_attic_storages.
#include "TableColumns.h"
#include "StatusGuide.h"  // lane uifix3: 「くわしく」
#include "NumberFields.h"  // lane persona1b (G-06)
#include "MainWindow.h"
#include "Messages.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QSpinBox>
#include <QTableWidget>
#include <QTabWidget>
#include <QTabBar>
#include <QTextBrowser>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <tuple>
#include <nlohmann/json.hpp>

#include "sbr/doc/FoundationStepPassage.h"
#include "sbr/doc/FoundationDeepWork.h"  // lane detailrest2
#include "sbr/doc/AtticStorage.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/FoundationRebar.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"  // lane bugfix5: isFloorLevelName

namespace sbr::app {
using json = nlohmann::json;

namespace {
// A bar's name in an editable list (empty: not given).
QComboBox* barBox(QWidget* parent, const QString& name) {
  auto* box = new QComboBox(parent);
  box->setObjectName(name);
  box->setEditable(true);
  box->addItems({QString(), QStringLiteral("D10"), QStringLiteral("D13"), QStringLiteral("D16"), QStringLiteral("D19")});
  box->setToolTip(QObject::tr("鉄筋の名前：D13（異形鉄筋）、φ9（丸鋼）。空にすると未入力"));
  return box;
}
QDoubleSpinBox* numberBox(QWidget* parent, const QString& name, double value, double low, double high, const QString& suffix,
                          int decimals = 0) {
  auto* spin = new NumberSpinBox(NumberSpinBox::Kind::Plain, parent);
  spin->setObjectName(name);
  spin->setRange(low, high);
  spin->setDecimals(decimals);
  spin->setValue(value);
  if (!suffix.isEmpty()) spin->setSuffix(suffix);
  return spin;
}
QString text(const json& j, const char* key) { return j.contains(key) && j.at(key).is_string() ? QString::fromStdString(j.at(key).get<std::string>()) : QString(); }
}  // namespace

void MainWindow::showFoundationRebarDialog(const doc::ObjectId& chosen, bool dug) {
  // The strip and mat plans (pads have no rebar here).
  std::vector<std::pair<doc::ObjectId, std::string>> plans;
  for (const doc::Object& o : modeler_.document().objects()) {
    const auto stored = o.attributes.find("foundation_plan");
    if (stored == o.attributes.end()) continue;
    const json manifest = json::parse(stored->second, nullptr, false);
    if (!manifest.is_object() || !manifest.contains("inputs") || manifest.at("inputs").value("type", std::string("strip")) == "pads") continue;
    plans.emplace_back(o.id, o.name);
  }
  if (plans.empty()) {
    reportError(tr("布基礎・べた基礎の計画がありません。先に ツール › 基礎 で基礎を作ります"));
    return;
  }
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("foundationRebarDialog"));
  dialog.setWindowTitle(tr("基礎の配筋・人通口（告示1347号 第一）"));
  dialog.resize(900, 820);
  auto* layout = new QVBoxLayout(&dialog);
  auto* notice = new QLabel(tr("基礎の鉄筋と人通口を入れます。値は図面・設計者の値を入れます（推測では埋めません）。\n"
                               "照合は告示1347号 第一の数値との比較だけで、基礎の構造計算ではありません。令73・74・79条は参考として並べます。\n"
                               "人通口の補強は告示に決まりが無く、設計の選びとして描くだけです。"),
                            &dialog);
  notice->setWordWrap(true);
  layout->addWidget(notice);
  auto* form = new QFormLayout;
  auto* planBox = new QComboBox(&dialog);
  planBox->setObjectName(QStringLiteral("rebarPlan"));
  for (const auto& [id, name] : plans) planBox->addItem(QString::fromStdString(name), QString::fromStdString(id));
  for (int i = 0; i < planBox->count(); ++i)
    if (planBox->itemData(i).toString().toStdString() == chosen || (chosen.empty() && selection_.size() == 1 && planBox->itemData(i).toString().toStdString() == selection_[0]))
      planBox->setCurrentIndex(i);
  auto* planRow = new QFormLayout;
  planRow->addRow(tr("基礎計画"), planBox);
  layout->addLayout(planRow);
  // Lane detailrest2: the places dug down have a page of their own, there only while the plan has one.
  auto* pages = new QTabWidget(&dialog);
  pages->setObjectName(QStringLiteral("rebarPages"));
  auto* usualPage = new QWidget(pages);
  auto* usualLayout = new QVBoxLayout(usualPage);
  auto* deepPage = new QWidget(&dialog);
  deepPage->setObjectName(QStringLiteral("rebarDeepPage"));
  deepPage->hide();
  pages->addTab(usualPage, tr("配筋・人通口"));
  layout->addWidget(pages);
  // 立上り
  auto* top = barBox(&dialog, QStringLiteral("rebarTopBar"));
  auto* topCount = new QSpinBox(&dialog);
  topCount->setObjectName(QStringLiteral("rebarTopCount"));
  topCount->setRange(1, 20);
  auto* bottom = barBox(&dialog, QStringLiteral("rebarBottomBar"));
  auto* bottomCount = new QSpinBox(&dialog);
  bottomCount->setObjectName(QStringLiteral("rebarBottomCount"));
  bottomCount->setRange(1, 20);
  auto* vertical = barBox(&dialog, QStringLiteral("rebarVerticalBar"));
  auto* verticalPitch = numberBox(&dialog, QStringLiteral("rebarVerticalPitch"), 300, 10, 2000, tr(" mm 間隔"));
  auto* verticalHook = new QCheckBox(tr("フック付き"), &dialog);
  verticalHook->setObjectName(QStringLiteral("rebarVerticalHook"));
  auto* web = barBox(&dialog, QStringLiteral("rebarWebBar"));
  const auto row = [&](std::initializer_list<QWidget*> widgets) {
    auto* h = new QHBoxLayout;
    for (QWidget* w : widgets) h->addWidget(w);
    h->addStretch(1);
    return h;
  };
  form->addRow(tr("立上りの上端の主筋（本数）"), row({top, topCount}));
  form->addRow(tr("立上りの下部の主筋（本数）"), row({bottom, bottomCount}));
  form->addRow(tr("立上りの縦の補強筋"), row({vertical, verticalPitch, verticalHook}));
  form->addRow(tr("腹筋（任意）"), web);
  // 底盤
  auto* slabLabel = new QLabel(tr("底盤の補強筋"), &dialog);
  auto* slab = barBox(&dialog, QStringLiteral("rebarSlabBar"));
  auto* slabPitch = numberBox(&dialog, QStringLiteral("rebarSlabPitch"), 300, 10, 2000, tr(" mm 間隔"));
  auto* slabBoth = new QCheckBox(tr("縦横"), &dialog);
  slabBoth->setObjectName(QStringLiteral("rebarSlabBothWays"));
  slabBoth->setChecked(true);
  auto* slabLayers = new QComboBox(&dialog);
  slabLayers->setObjectName(QStringLiteral("rebarSlabLayers"));
  slabLayers->addItem(tr("シングル"), 1);
  slabLayers->addItem(tr("ダブル（上下 2 段）"), 2);
  form->addRow(slabLabel, row({slab, slabPitch, slabBoth, slabLayers}));
  auto* edgeLabel = new QLabel(tr("底盤の両端の鉄筋（布基礎）"), &dialog);
  auto* edge = barBox(&dialog, QStringLiteral("rebarFootingEdgeBar"));
  form->addRow(edgeLabel, edge);
  auto* vent = barBox(&dialog, QStringLiteral("rebarVentBar"));
  form->addRow(tr("換気口の周辺の補強筋"), vent);
  // 材料・かぶり
  auto* grade = new QLineEdit(&dialog);
  grade->setObjectName(QStringLiteral("rebarGrade"));
  grade->setPlaceholderText(tr("例：SD295"));
  auto* fc = numberBox(&dialog, QStringLiteral("rebarConcreteFc"), 0, 0, 200, tr(" N/mm²"), 1);
  fc->setSpecialValueText(tr("未入力"));
  auto* slump = numberBox(&dialog, QStringLiteral("rebarSlump"), 0, 0, 30, tr(" cm"), 1);
  slump->setSpecialValueText(tr("未入力"));
  auto* coverStem = numberBox(&dialog, QStringLiteral("rebarCoverStem"), 0, 0, 300, tr(" mm"));
  coverStem->setSpecialValueText(tr("未入力"));
  auto* coverBase = numberBox(&dialog, QStringLiteral("rebarCoverBase"), 0, 0, 300, tr(" mm"));
  coverBase->setSpecialValueText(tr("未入力"));
  auto* lap = numberBox(&dialog, QStringLiteral("rebarLap"), 0, 0, 200, tr(" 倍（径の）"), 1);
  lap->setSpecialValueText(tr("未入力"));
  auto* source = new QLineEdit(&dialog);
  source->setObjectName(QStringLiteral("rebarSource"));
  source->setPlaceholderText(tr("例：基礎伏図・構造詳細図（設計者）"));
  form->addRow(tr("鉄筋の種類"), grade);
  form->addRow(tr("コンクリートの設計基準強度・スランプ"), row({fc, slump}));
  form->addRow(tr("かぶり厚さ（立上り・底盤）"), row({coverStem, coverBase}));
  form->addRow(tr("継手の重ね長さ"), lap);
  form->addRow(tr("配筋の出典"), source);
  usualLayout->addLayout(form);
  // 人通口
  auto* passageBox = new QGroupBox(tr("人通口（立上りを切る所。位置は内部の立上りの上の点）"), &dialog);
  auto* passageLayout = new QVBoxLayout(passageBox);
  auto* passages = new QTableWidget(0, 13, passageBox);
  passages->setObjectName(QStringLiteral("rebarPassages"));
  passages->setHorizontalHeaderLabels({tr("X mm"), tr("Y mm"), tr("幅"), tr("高さ"), tr("切る向き（上/下/段差）"), tr("横筋"), tr("延ばし mm"),
                                       tr("斜め筋"), tr("定着 mm"), tr("段差：下端 mm"), tr("段差：横筋の本数（上/下）"), tr("段差：斜め筋の本数"),
                                       tr("段差：脇の縦筋（例 D13×2）")});
  // Lane stepcrawl1: a 人通口 in the wall between two underfloors of different depths.
  passages->setToolTip(tr("掘り下げた所の段差の壁に開ける時は、切る向きを「段差」にします。\n"
                          "下端は高い側の底盤の上端から上へ測ります（空なら 0）。幅・高さ・位置に決まった値は無いので、人が決めて入れます。\n"
                          "脇の縦筋は片側の本数です。空の欄は「未入力」のままにします"));
  fitColumnsToContents(passages);  // lane uxwalk1: equal shares cut 「切る向き（上/下）」
  passageLayout->addWidget(passages);
  auto* addPassage = new QPushButton(tr("人通口を足す"), passageBox);
  addPassage->setObjectName(QStringLiteral("rebarAddPassage"));
  auto* removePassage = new QPushButton(tr("選んだ行を消す"), passageBox);
  removePassage->setObjectName(QStringLiteral("rebarRemovePassage"));
  auto* examplePassage = new QPushButton(tr("補強に作成例の値（D13 550・D10 400）"), passageBox);
  examplePassage->setObjectName(QStringLiteral("rebarExamplePassage"));
  examplePassage->setToolTip(tr("国交省 審査マニュアル 図3-35 の補強の例の値です（法の値ではありません）。空の補強の欄に入れます"));
  passageLayout->addLayout(row({addPassage, removePassage, examplePassage}));
  usualLayout->addWidget(passageBox);
  auto* example = new QPushButton(tr("配筋に作成例の値を入れる（熊本県の作成例・審査マニュアル。法の値ではありません）"), &dialog);
  example->setObjectName(QStringLiteral("rebarExample"));
  usualLayout->addWidget(example);
  // Lane rebarcorner1: 隅・重ね・土間, what the details beside the sections are drawn from; a field left empty is 未入力 there.
  auto* jointPage = new QWidget(pages);
  pages->addTab(jointPage, tr("隅・重ね・土間"));
  auto* jointLayout = new QVBoxLayout(jointPage);
  auto* jointHead = new QLabel(tr("実施図の構造詳細図（立上りの隅・底盤の隅・スリーブ・土間）に使う値です。空の欄は「未入力」と書き、長さは出しません。\n"
                                  "決まった値はここでは出しません。設計者が決めた値を入れます。"), jointPage);
  jointHead->setWordWrap(true);
  jointLayout->addWidget(jointHead);
  auto* jointForm = new QFormLayout;
  const auto unset = [&](const char* name, double most, const QString& unit, int decimals = 0) {
    auto* box = numberBox(jointPage, QString::fromLatin1(name), 0, 0, most, unit, decimals);
    box->setSpecialValueText(tr("未入力"));
    return box;
  };
  auto* anchorage = unset("rebarAnchorage", 200, tr(" 倍（径の）"), 1);
  auto* bend = unset("rebarBend", 50, tr(" 倍（径の）"), 1);
  auto* tail = unset("rebarHookTail", 50, tr(" 倍（径の）"), 1);
  auto* corner = barBox(jointPage, QStringLiteral("rebarCornerBar"));
  auto* cornerCount = new QSpinBox(jointPage);
  cornerCount->setObjectName(QStringLiteral("rebarCornerCount"));
  cornerCount->setRange(1, 20);
  cornerCount->setSuffix(tr(" 本"));
  auto* cornerLeg = unset("rebarCornerLeg", 5000, tr(" mm（片足）"));
  auto* lapShift = unset("rebarLapShift", 5000, tr(" mm"));
  auto* lapPlace = new QLineEdit(jointPage);
  lapPlace->setObjectName(QStringLiteral("rebarLapPlace"));
  lapPlace->setPlaceholderText(tr("言葉で書きます（構造図の決めた所）"));
  auto* floorBar = barBox(jointPage, QStringLiteral("rebarEarthFloorBar"));
  auto* floorPitch = numberBox(jointPage, QStringLiteral("rebarEarthFloorPitch"), 200, 10, 2000, tr(" mm 間隔"));
  auto* floorCover = unset("rebarEarthFloorCover", 300, tr(" mm（上端のかぶり）"));
  auto* dowelBar = barBox(jointPage, QStringLiteral("rebarEarthDowelBar"));
  auto* dowelPitch = numberBox(jointPage, QStringLiteral("rebarEarthDowelPitch"), 300, 10, 2000, tr(" mm 間隔"));
  auto* porchBar = barBox(jointPage, QStringLiteral("rebarPorchFloorBar"));
  auto* porchPitch = numberBox(jointPage, QStringLiteral("rebarPorchFloorPitch"), 200, 10, 2000, tr(" mm 間隔"));
  auto* porchCover = unset("rebarPorchFloorCover", 300, tr(" mm（上端のかぶり）"));
  jointForm->addRow(tr("定着の長さ"), row({anchorage}));
  jointForm->addRow(tr("曲げの内側の直径"), row({bend}));
  jointForm->addRow(tr("フックの先のまっすぐな所（余長）"), row({tail}));
  jointForm->addRow(tr("隅の補強筋（1 か所の本数）"), row({corner, cornerCount, cornerLeg}));
  jointForm->addRow(tr("隣の重ねとのずらし"), row({lapShift}));
  jointForm->addRow(tr("重ねの位置"), lapPlace);
  jointForm->addRow(tr("土間の鉄筋（縦横）"), row({floorBar, floorPitch, floorCover}));
  jointForm->addRow(tr("立上りから土間への差し筋"), row({dowelBar, dowelPitch}));
  jointForm->addRow(tr("ポーチの鉄筋（縦横）"), row({porchBar, porchPitch, porchCover}));
  jointLayout->addLayout(jointForm);
  jointLayout->addStretch(1);
  // 掘り下げた所 (inputs.deep_work): an empty field is 未入力, never a usual value; 0 is a value.
  auto* deepLayout = new QVBoxLayout(deepPage);
  auto* deepHead = new QLabel(tr("掘り下げた所の段差の壁の鉄筋と、土を掘る形です。空の欄は「未入力」のままにします。\n"
                                 "壁が土の圧力に足りるか、掘り方が安全かは見ていません（未評価）。"), deepPage);
  deepHead->setWordWrap(true);
  deepLayout->addWidget(deepHead);
  auto* deepForm = new QFormLayout;
  const auto field = [&](const QString& name, const QString& hint, const QString& tip) {
    auto* line = new QLineEdit(deepPage);
    line->setObjectName(name);
    line->setPlaceholderText(hint);
    line->setToolTip(tip);
    line->setMaximumWidth(220);
    return line;
  };
  auto* wallUp = barBox(deepPage, QStringLiteral("deepVerticalBar"));
  auto* wallUpPitch = field(QStringLiteral("deepVerticalPitch"), tr("間隔 mm"), tr("縦筋の間隔（mm）"));
  auto* wallAsStem = new QCheckBox(tr("立上りの縦の補強筋と同じ"), deepPage);
  wallAsStem->setObjectName(QStringLiteral("deepVerticalAsStem"));
  auto* wallAcross = barBox(deepPage, QStringLiteral("deepHorizontalBar"));
  auto* wallBy = new QComboBox(deepPage);
  wallBy->setObjectName(QStringLiteral("deepHorizontalBy"));
  wallBy->addItem(tr("間隔 mm"), QStringLiteral("pitch"));
  wallBy->addItem(tr("段数"), QStringLiteral("count"));
  auto* wallAcrossPitch = field(QStringLiteral("deepHorizontalPitch"), tr("数"), tr("横筋の間隔（mm）か段数。左で選びます"));
  auto* wallLayers = new QComboBox(deepPage);
  wallLayers->setObjectName(QStringLiteral("deepLayers"));
  wallLayers->addItem(tr("未入力"), 0);
  wallLayers->addItem(tr("シングル"), 1);
  wallLayers->addItem(tr("ダブル"), 2);
  auto* slopeBar = barBox(deepPage, QStringLiteral("deepHaunchBar"));
  auto* slopePitch = field(QStringLiteral("deepHaunchPitch"), tr("間隔 mm"), tr("斜めの打ち増しに沿う鉄筋の間隔（mm）"));
  auto* hold = field(QStringLiteral("deepAnchorage"), tr("例：径の何倍か"), tr("段差の壁と斜めの鉄筋の定着の長さ（鉄筋の径の何倍か）"));
  auto* deepSource = new QLineEdit(deepPage);
  deepSource->setObjectName(QStringLiteral("deepSource"));
  deepSource->setPlaceholderText(tr("例：構造詳細図（設計者）"));
  auto* workSpace = field(QStringLiteral("deepWorkSpace"), tr("未入力"), tr("コンクリートの一番下の外から、掘る底の端までの幅（mm）。0 も入れられます"));
  auto* bank = field(QStringLiteral("deepBank"), tr("未入力"), tr("高さ 1 に対して水平に広がる長さ。垂直に掘るなら 0、45 度なら 1"));
  deepForm->addRow(tr("段差の壁の縦筋"), row({wallUp, wallUpPitch, wallAsStem}));
  deepForm->addRow(tr("段差の壁の横筋"), row({wallAcross, wallBy, wallAcrossPitch}));
  deepForm->addRow(tr("段差の壁の配筋の列"), row({wallLayers}));
  auto* slopeLabel = new QLabel(tr("斜めの打ち増しの斜め筋"), deepPage);
  auto* slopeRow = new QWidget(deepPage);
  slopeRow->setLayout(row({slopeBar, slopePitch}));
  slopeRow->layout()->setContentsMargins(0, 0, 0, 0);
  deepForm->addRow(slopeLabel, slopeRow);
  deepForm->addRow(tr("定着の長さ（径の倍数）"), row({hold}));
  deepForm->addRow(tr("値の出どころ"), deepSource);
  deepForm->addRow(tr("余掘りの幅（mm）"), row({workSpace}));
  deepForm->addRow(tr("法（のり）の勾配　1："), row({bank}));
  deepLayout->addLayout(deepForm);
  auto* earth = new QLabel(deepPage);
  earth->setObjectName(QStringLiteral("deepEarth"));
  earth->setWordWrap(true);
  earth->setTextFormat(Qt::PlainText);
  earth->setTextInteractionFlags(Qt::TextSelectableByMouse);
  deepLayout->addWidget(earth);
  deepLayout->addStretch(1);
  auto* report = new QTextBrowser(&dialog);
  report->setObjectName(QStringLiteral("rebarReport"));
  layout->addWidget(report, 1);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
  buttons->button(QDialogButtonBox::Close)->setText(tr("閉じる"));
  auto* apply = buttons->addButton(tr("適用"), QDialogButtonBox::ApplyRole);
  apply->setDefault(true);  // lane uiwin5: Enter in a field added a 人通口
  apply->setObjectName(QStringLiteral("rebarApply"));
  layout->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

  const auto cell = [&](int r, int c) {
    const auto* item = passages->item(r, c);
    return item ? item->text().trimmed() : QString();
  };
  const auto setCell = [&](int r, int c, const QString& value) { passages->setItem(r, c, new QTableWidgetItem(value)); };
  const auto inputsOf = [&]() -> json {
    const auto* root = modeler_.document().find(planBox->currentData().toString().toStdString());
    if (!root || !root->attributes.count("foundation_plan")) return json();
    return json::parse(root->attributes.at("foundation_plan"), nullptr, false).value("inputs", json());
  };
  const auto isMat = [&] { return inputsOf().value("type", std::string("strip")) == "mat"; };
  // Lane detailrest2: what the page of the places dug down says. Every key is named (null: taken away). `wrong`: what cannot be read.
  const auto deepOf = [&](QString& wrong) {
    json work = {{"wall", nullptr}, {"haunch", nullptr}, {"work_space_mm", nullptr}, {"bank", nullptr}, {"anchorage", nullptr}, {"source", nullptr}};
    const auto number = [&](QLineEdit* line, const QString& what) -> json {
      const QString s = line->text().trimmed();
      if (s.isEmpty()) return nullptr;
      const auto read = numberFromText(s);  // (lane codereview14: full-width digits too, as every other field)
      const bool good = read.has_value();
      const double v = read.value_or(0);
      if (!good && wrong.isEmpty()) wrong = tr("%1 は数値で入れます").arg(what);
      return good ? json(v) : json();
    };
    const auto barred = [&](QComboBox* bar, QLineEdit* by, const char* key, const QString& what) -> json {
      const std::string name = bar->currentText().trimmed().toStdString();
      json value = number(by, what);
      if (name.empty() && value.is_null()) return nullptr;
      if ((name.empty() || value.is_null()) && wrong.isEmpty()) wrong = tr("%1 は、鉄筋と数の両方を入れます").arg(what);
      if (key == std::string("count") && value.is_number()) {
        if (value.get<double>() != std::floor(value.get<double>()) && wrong.isEmpty()) wrong = tr("%1 の段数は整数で入れます").arg(what);
        value = static_cast<int>(std::clamp(value.get<double>(), -1.0, 1000.0));
      }
      return {{"bar", name}, {key, value}};
    };
    json wall = {{"vertical", wallAsStem->isChecked() ? json("stem") : barred(wallUp, wallUpPitch, "pitch", tr("段差の壁の縦筋"))}, {"horizontal", nullptr}, {"layers", nullptr}};
    const bool byCount = wallBy->currentData().toString() == QStringLiteral("count");
    wall["horizontal"] = barred(wallAcross, wallAcrossPitch, byCount ? "count" : "pitch", tr("段差の壁の横筋"));
    if (wall["horizontal"].is_object()) wall["horizontal"][byCount ? "pitch" : "count"] = nullptr;
    if (wallLayers->currentData().toInt() > 0) wall["layers"] = wallLayers->currentData().toInt();
    work["wall"] = wall;
    if (isMat()) work["haunch"] = barred(slopeBar, slopePitch, "pitch", tr("斜め筋"));
    work["anchorage"] = number(hold, tr("定着の長さ"));
    if (!deepSource->text().trimmed().isEmpty()) work["source"] = deepSource->text().trimmed().toStdString();
    work["work_space_mm"] = number(workSpace, tr("余掘りの幅"));
    work["bank"] = number(bank, tr("法の勾配"));
    return work;
  };
  const auto showEarth = [&] {
    if (pages->count() < 2) return;
    json only = json::object();  // the two the earth is counted from; what the rebar's fields hold is no matter here
    QString words;
    for (const auto& [line, key, most, what] : {std::tuple{workSpace, "work_space_mm", 3000.0, tr("余掘りの幅")}, std::tuple{bank, "bank", 5.0, tr("法の勾配")}}) {
      const QString s = line->text().trimmed();
      if (s.isEmpty()) continue;
      const auto read = numberFromText(s);  // (lane codereview14: full-width digits too, as every other field)
      const bool good = read.has_value();
      const double v = read.value_or(0);
      if (good && v >= 0 && v <= most) only[key] = v;
      else words += tr("%1 は 0〜%2 の数で入れます。").arg(what).arg(most);
    }
    if (words.isEmpty()) {
      const doc::DeepEarth e = doc::deepEarthWith(modeler_.document(), planBox->currentData().toString().toStdString(), only);
      words = tr("この入力での土の量（ふだんの基礎より増える分）：\n%1").arg(QString::fromStdString(doc::deepEarthLine(e)));
      if (e.digM3 && e.reachMm > 0) words += tr("\n掘る端は、地面で基礎のコンクリートから %1 mm 外まで広がります。").arg(e.reachMm, 0, 'f', 0);
    }
    earth->setText(words);
  };
  const auto refreshReport = [&] {
    const std::string name = planBox->currentText().toStdString();
    QStringList lines;
    for (const doc::FoundationRow& r : doc::foundationGroundStudy(modeler_.document()).rows) {
      if (r.part != name) continue;
      lines << QStringLiteral("%1：%2　［%3］%4").arg(QString::fromStdString(r.item), QString::fromStdString(r.value),
                                                     QString::fromStdString(r.result.empty() ? std::string("—") : r.result),
                                                     r.rule.empty() ? QString() : QStringLiteral("\n　") + QString::fromStdString(r.rule));
    }
    const doc::ObjectId plan = planBox->currentData().toString().toStdString();  // lane stepcrawl1
    for (const doc::StepPassage& p : doc::stepPassages(modeler_.document(), plan))
      lines << tr("段差の人通口 %1：%2").arg(p.no).arg(QString::fromStdString(doc::stepPassageWords(p)));
    if (!doc::stepPassages(modeler_.document(), plan).empty()) lines << QString::fromUtf8(doc::kStepPassageUnjudged);
    for (const doc::DeepBar& b : doc::deepBars(modeler_.document(), plan))  // lane detailrest2: the taking-off of what is given
      if (b.given) lines << tr("%1 %2：%3 %4 本、延べ %5 m").arg(QString::fromStdString(b.place), QString::fromStdString(b.part), QString::fromStdString(b.bar)).arg(b.count).arg(b.totalM, 0, 'f', 1);
    report->setPlainText(lines.join(QStringLiteral("\n")));
  };
  const auto load = [&] {
    const json in = inputsOf();
    const bool mat = in.value("type", std::string("strip")) == "mat";
    slabLabel->setText(mat ? tr("耐圧盤（底盤）の補強筋") : tr("底盤の補強筋（布基礎、幅 240 mm を超える時）"));
    slabBoth->setVisible(mat);
    slabLayers->setVisible(mat);
    edgeLabel->setVisible(!mat);
    edge->setVisible(!mat);
    const json r = in.value("rebar", json::object());
    const json s = mat ? r.value("slab", json::object()) : r.value("footing", json::object());
    top->setCurrentText(text(r.value("top", json::object()), "bar"));
    topCount->setValue(r.value("top", json::object()).value("count", 1));
    bottom->setCurrentText(text(r.value("bottom", json::object()), "bar"));
    bottomCount->setValue(r.value("bottom", json::object()).value("count", 1));
    vertical->setCurrentText(text(r.value("vertical", json::object()), "bar"));
    verticalPitch->setValue(r.value("vertical", json::object()).value("pitch", 300.0));
    verticalHook->setChecked(r.value("vertical", json::object()).value("hook", false));
    web->setCurrentText(text(r.value("web", json::object()), "bar"));
    slab->setCurrentText(text(s, "bar"));
    slabPitch->setValue(s.value("pitch", 300.0));
    slabBoth->setChecked(s.value("both_ways", true));
    slabLayers->setCurrentIndex(s.value("layers", 1) == 2 ? 1 : 0);
    edge->setCurrentText(text(r.value("footing_edge", json::object()), "bar"));
    vent->setCurrentText(text(r.value("vent", json::object()), "bar"));
    grade->setText(text(r, "grade"));
    fc->setValue(r.value("concrete_fc", 0.0));
    slump->setValue(r.value("slump", 0.0));
    coverStem->setValue(r.value("cover_stem", 0.0));
    coverBase->setValue(r.value("cover_base", 0.0));
    lap->setValue(r.value("lap", 0.0));
    source->setText(text(r, "source"));
    {  // lane rebarcorner1
      const auto part = [&](const char* key) { return r.value(key, json::object()); };
      for (const auto& [key, box] : {std::pair{"anchorage", anchorage}, std::pair{"bend", bend}, std::pair{"hook_tail", tail}, std::pair{"lap_shift", lapShift}})
        box->setValue(r.value(key, 0.0));
      lapPlace->setText(text(r, "lap_place"));
      corner->setCurrentText(text(part("corner"), "bar")), cornerCount->setValue(part("corner").value("count", 1)), cornerLeg->setValue(part("corner").value("leg", 0.0));
      floorBar->setCurrentText(text(part("earth_floor"), "bar")), floorPitch->setValue(part("earth_floor").value("pitch", 200.0)), floorCover->setValue(part("earth_floor").value("cover", 0.0));
      dowelBar->setCurrentText(text(part("earth_dowel"), "bar")), dowelPitch->setValue(part("earth_dowel").value("pitch", 300.0));
      porchBar->setCurrentText(text(part("porch_floor"), "bar")), porchPitch->setValue(part("porch_floor").value("pitch", 200.0)), porchCover->setValue(part("porch_floor").value("cover", 0.0));
    }
    // Lane detailrest2: the page of the places dug down, with what is kept.
    const doc::ObjectId plan = planBox->currentData().toString().toStdString();
    const auto places = doc::deepFoundations(modeler_.document());
    const bool any = std::any_of(places.begin(), places.end(), [&](const doc::DeepFoundation& d) { return d.plan == plan; });
    if (any && pages->indexOf(deepPage) < 0) pages->addTab(deepPage, tr("掘り下げた所"));
    if (!any && pages->indexOf(deepPage) >= 0) pages->removeTab(pages->indexOf(deepPage)), deepPage->hide();
    if (any && dug) pages->setCurrentWidget(deepPage);
    dug = false;
    {
      const json work = in.value("deep_work", json::object()), wall = work.value("wall", json::object());
      const auto figure = [](const json& j, const char* key) { return j.is_object() && j.contains(key) && j.at(key).is_number() ? QString::number(j.at(key).get<double>(), 'g', 8) : QString(); };
      const json up = wall.value("vertical", json()), across = wall.value("horizontal", json::object()), slope = work.value("haunch", json::object());
      wallAsStem->setChecked(up.is_string());
      wallUp->setCurrentText(up.is_object() ? text(up, "bar") : QString());
      wallUpPitch->setText(figure(up, "pitch"));
      wallUp->setEnabled(!up.is_string()), wallUpPitch->setEnabled(!up.is_string());
      wallAcross->setCurrentText(text(across, "bar"));
      wallBy->setCurrentIndex(across.contains("count") ? 1 : 0);
      wallAcrossPitch->setText(figure(across, across.contains("count") ? "count" : "pitch"));
      wallLayers->setCurrentIndex(wall.value("layers", 0));
      slopeBar->setCurrentText(text(slope, "bar"));
      slopePitch->setText(figure(slope, "pitch"));
      deepForm->setRowVisible(slopeRow, mat);
      hold->setText(figure(work, "anchorage"));
      deepSource->setText(text(work, "source"));
      workSpace->setText(figure(work, "work_space_mm"));
      bank->setText(figure(work, "bank"));
    }
    showEarth();
    passages->setRowCount(0);
    for (const auto& p : in.value("passages", json::array())) {
      if (p.value("auto", false)) continue;  // lane bugfix1: an added one (a plan saved before kept it here) is not given
      const int k = passages->rowCount();
      passages->insertRow(k);
      setCell(k, 0, QString::number(p.at("at")[0].get<double>()));
      setCell(k, 1, QString::number(p.at("at")[1].get<double>()));
      setCell(k, 2, QString::number(p.value("width", 600.0)));
      setCell(k, 3, QString::number(p.value("height", 330.0)));
      setCell(k, 4, p.value("from", std::string(mat ? "bottom" : "top")) == "top" ? tr("上") : p.value("from", std::string()) == "step" ? tr("段差") : tr("下"));
      const json rf = p.value("reinforcement", json::object());
      setCell(k, 5, text(rf, "bar"));
      setCell(k, 6, rf.contains("extend") ? QString::number(rf.at("extend").get<double>()) : QString());
      setCell(k, 7, text(rf, "diagonal"));
      setCell(k, 8, rf.contains("anchorage") ? QString::number(rf.at("anchorage").get<double>()) : QString());
      if (p.value("from", std::string()) != "step") continue;  // lane stepcrawl1
      const auto count = [&](const char* key) { return rf.contains(key) ? QString::number(rf.at(key).get<int>()) : QString(); };
      setCell(k, 9, QString::number(p.value("sill", 0.0)));
      setCell(k, 10, rf.contains("over") || rf.contains("under") ? count("over") + QStringLiteral("/") + count("under") : QString());
      setCell(k, 11, count("corner"));
      const json side = rf.value("side", json::object());
      setCell(k, 12, text(side, "bar") + (side.contains("count") ? QStringLiteral("×%1").arg(side.at("count").get<int>()) : QString()));
    }
    refreshReport();
  };
  connect(planBox, qOverload<int>(&QComboBox::currentIndexChanged), &dialog, [&] { load(); });
  connect(wallAsStem, &QCheckBox::toggled, &dialog, [&](bool on) { wallUp->setEnabled(!on), wallUpPitch->setEnabled(!on); });
  auto* later = new QTimer(&dialog);  // counted once the typing rests: the ground is cut out of solids
  later->setSingleShot(true);
  later->setInterval(250);
  connect(later, &QTimer::timeout, &dialog, showEarth);
  for (QLineEdit* line : {workSpace, bank}) connect(line, &QLineEdit::textEdited, &dialog, [later] { later->start(); });
  connect(addPassage, &QPushButton::clicked, &dialog, [&] {
    const int k = passages->rowCount();
    passages->insertRow(k);
    setCell(k, 2, QStringLiteral("600"));
    setCell(k, 3, QStringLiteral("330"));
    setCell(k, 4, isMat() ? tr("下") : tr("上"));
  });
  connect(removePassage, &QPushButton::clicked, &dialog, [&] {
    if (passages->currentRow() >= 0) passages->removeRow(passages->currentRow());
  });
  connect(examplePassage, &QPushButton::clicked, &dialog, [&] {
    for (int k = 0; k < passages->rowCount(); ++k) {
      if (cell(k, 4) == tr("段差")) continue;  // lane stepcrawl1: the example is of a stem without a step
      if (cell(k, 5).isEmpty()) setCell(k, 5, QStringLiteral("D13"));
      if (cell(k, 6).isEmpty()) setCell(k, 6, QStringLiteral("550"));
      if (cell(k, 7).isEmpty()) setCell(k, 7, QStringLiteral("D10"));
      if (cell(k, 8).isEmpty()) setCell(k, 8, QStringLiteral("400"));
    }
  });
  connect(example, &QPushButton::clicked, &dialog, [&] {
    // 熊本県の作成例・審査マニュアル PDF 34・48頁の値 (rebar-loft-source.md §1.4): a design choice, not the law's.
    top->setCurrentText(QStringLiteral("D13"));
    topCount->setValue(1);
    bottom->setCurrentText(QStringLiteral("D13"));
    bottomCount->setValue(1);
    vertical->setCurrentText(QStringLiteral("D10"));
    verticalPitch->setValue(300);
    verticalHook->setChecked(true);
    slab->setCurrentText(isMat() ? QStringLiteral("D13") : QStringLiteral("D10"));
    slabPitch->setValue(300);
    slabBoth->setChecked(true);
    edge->setCurrentText(QStringLiteral("D10"));
    grade->setText(QStringLiteral("SD295"));
    fc->setValue(24);
    slump->setValue(18);
    if (source->text().isEmpty()) source->setText(tr("作成例の値（熊本県の作成例・国交省 審査マニュアル）。設計者が確かめる"));
  });
  connect(apply, &QPushButton::clicked, &dialog, [&] {
    const bool mat = isMat();
    // Every key named (null: taken away: generate_foundation merges the inputs, so a field emptied must say so).
    json r = json::object();
    for (const char* key : {"top", "bottom", "vertical", "web", "slab", "footing", "footing_edge", "vent", "grade", "source", "concrete_fc",
                            "slump", "cover_stem", "cover_base", "lap", "anchorage", "bend", "hook_tail", "corner", "lap_shift", "lap_place",
                            "earth_floor", "earth_dowel", "porch_floor"})
      r[key] = nullptr;
    const auto put = [&](const char* key, QComboBox* bar, json more) {
      if (bar->currentText().trimmed().isEmpty()) return;
      more["bar"] = bar->currentText().trimmed().toStdString();
      r[key] = more;
    };
    put("top", top, {{"count", topCount->value()}});
    put("bottom", bottom, {{"count", bottomCount->value()}});
    put("vertical", vertical, {{"pitch", verticalPitch->value()}, {"hook", verticalHook->isChecked()}});
    put("web", web, json::object());
    if (mat) r.erase("footing"), r.erase("footing_edge");
    else r.erase("slab");
    if (mat) put("slab", slab, {{"pitch", slabPitch->value()}, {"both_ways", slabBoth->isChecked()}, {"layers", slabLayers->currentData().toInt()}});
    else {
      put("footing", slab, {{"pitch", slabPitch->value()}});
      put("footing_edge", edge, json::object());
    }
    put("vent", vent, json::object());
    {  // lane rebarcorner1: a length left empty is not given
      const auto with = [](json j, const char* key, const QDoubleSpinBox* box) {
        if (box->value() > 0) j[key] = box->value();
        return j;
      };
      put("corner", corner, with({{"count", cornerCount->value()}}, "leg", cornerLeg));
      put("earth_floor", floorBar, with({{"pitch", floorPitch->value()}}, "cover", floorCover));
      put("earth_dowel", dowelBar, {{"pitch", dowelPitch->value()}});
      put("porch_floor", porchBar, with({{"pitch", porchPitch->value()}}, "cover", porchCover));
      if (!lapPlace->text().trimmed().isEmpty()) r["lap_place"] = lapPlace->text().trimmed().toStdString();
    }
    if (!grade->text().trimmed().isEmpty()) r["grade"] = grade->text().trimmed().toStdString();
    if (!source->text().trimmed().isEmpty()) r["source"] = source->text().trimmed().toStdString();
    for (const auto& [key, spin] : {std::pair{"concrete_fc", fc}, std::pair{"slump", slump}, std::pair{"cover_stem", coverStem},
                                    std::pair{"cover_base", coverBase}, std::pair{"lap", lap}, std::pair{"anchorage", anchorage}, std::pair{"bend", bend},
                                    std::pair{"hook_tail", tail}, std::pair{"lap_shift", lapShift}})
      if (spin->value() > 0) r[key] = spin->value();
    json list = json::array();
    for (int k = 0; k < passages->rowCount(); ++k) {
      bool okX = false, okY = false;
      const double x = cell(k, 0).toDouble(&okX), y = cell(k, 1).toDouble(&okY);
      if (!okX || !okY) {
        reportError(tr("人通口 %1 行目の位置（X・Y mm）を数値で入れます").arg(k + 1));
        return;
      }
      json p = {{"at", {x, y}}, {"width", cell(k, 2).toDouble()}, {"height", cell(k, 3).toDouble()},
                {"from", cell(k, 4) == tr("上") ? "top" : "bottom"}};
      json rf = json::object();
      if (!cell(k, 5).isEmpty()) rf["bar"] = cell(k, 5).toStdString();
      if (!cell(k, 6).isEmpty()) rf["extend"] = cell(k, 6).toDouble();
      if (!cell(k, 7).isEmpty()) rf["diagonal"] = cell(k, 7).toStdString();
      if (!cell(k, 8).isEmpty()) rf["anchorage"] = cell(k, 8).toDouble();
      if (cell(k, 4) == tr("段差")) {  // lane stepcrawl1
        p["from"] = "step";
        const auto bad = [&](const QString& what) { reportError(tr("人通口 %1 行目：%2").arg(k + 1).arg(what)); };
        bool ok = true;
        if (!cell(k, 9).isEmpty()) p["sill"] = cell(k, 9).toDouble(&ok);
        if (!ok) return bad(tr("段差の下端は数値（mm）で入れます"));
        const auto count = [&](const QString& s, json& to, const char* key) {
          if (s.trimmed().isEmpty()) return true;
          bool number = false;
          to[key] = s.trimmed().toInt(&number);
          return number;
        };
        const QStringList rows = cell(k, 10).split(QLatin1Char('/'));
        if (rows.size() > 2 || (rows.size() == 1 && !rows[0].isEmpty()) || !count(rows.value(0), rf, "over") || !count(rows.value(1), rf, "under"))
          return bad(tr("段差の横筋の本数は「上/下」の形で入れます（例：1/2）"));
        if (!count(cell(k, 11), rf, "corner")) return bad(tr("段差の斜め筋の本数は整数で入れます"));
        if (!cell(k, 12).isEmpty()) {
          const QStringList side = cell(k, 12).split(QRegularExpression(QStringLiteral("[×xX*]")));
          json s = {{"bar", side.value(0).trimmed().toStdString()}};
          if (side.size() > 2 || !count(side.value(1), s, "count")) return bad(tr("段差の脇の縦筋は「D13×2」の形（鉄筋×片側の本数）で入れます"));
          rf["side"] = s;
        }
      } else if (!cell(k, 9).isEmpty() || !cell(k, 10).isEmpty() || !cell(k, 11).isEmpty() || !cell(k, 12).isEmpty()) {
        reportError(tr("人通口 %1 行目：「段差：」の欄は、切る向きが「段差」の時だけ使います").arg(k + 1));
        return;
      }
      if (!rf.empty()) p["reinforcement"] = rf;
      list.push_back(p);
    }
    // The plan made again with its own inputs, these replacing its rebar and passages (one undo step).
    bool any = false;
    for (const auto& [k, v] : r.items()) any |= !v.is_null();
    json in = {{"rebar", any ? r : json()}, {"passages", list.empty() ? json() : list}};
    if (pages->count() > 1) {  // lane detailrest2
      QString wrong;
      in["deep_work"] = deepOf(wrong);
      if (!wrong.isEmpty()) {
        pages->setCurrentWidget(deepPage);
        reportError(tr("掘り下げた所：%1").arg(wrong));
        return;
      }
    }
    const json args = {{"replace", planBox->currentData().toString().toStdString()}, {"inputs", in}};
    const auto made = modeler_.generateFoundation(args.dump());
    if (!made) {
      reportError(tr("配筋・人通口を入れられません: %1").arg(userMessage(QString::fromStdString(made.error()))));
      return;
    }
    setStatus(tr("配筋・人通口を入れました（告示1347号 第一と照合。Ctrl+Z で戻せます）"));
    refreshPanels();
    load();
  });
  load();
  dialog.exec();
}

void MainWindow::showAtticStorageDialog() {
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("atticStorageDialog"));
  dialog.setWindowTitle(tr("小屋裏物置（ロフト）"));
  dialog.resize(1000, 720);
  auto* layout = new QVBoxLayout(&dialog);
  auto* notice = new DetailNote(tr("小屋裏物置を置きます。内法高さは、屋根を変えたら入れ直します。\n照らす事：住指発第682号（1.4 m・1/2）、地域の取扱い、告示1100号 第三 第2項（壁量に小屋裏面積を足す）"),
                             tr("範囲は、物置の床の高さに長方形（多角形）を描いて選び、「選んだ形を範囲に」で取れます。\n内法高さ（最高・平均）は屋根・天井の形から測って入れます。\n住指発第682号：1.4 m・1/2 で階にしない。\n地域の取扱い：横浜市は神奈川県の取扱基準（床面積・窓 1/20・固定階段）。\n告示1100号 第三 第2項：小屋裏面積は、下の階の壁量にも足します。"), &dialog);
  layout->addWidget(notice);
  auto* table = new QTableWidget(0, 9, &dialog);
  table->setObjectName(QStringLiteral("atticTable"));
  table->setHorizontalHeaderLabels({tr("名前"), tr("利用する階"), tr("範囲（X,Y; …）"), tr("床の高さ Z mm"), tr("最高の内法高さ mm"),
                                    tr("平均の内法高さ mm"), tr("出入り"), tr("固定階段の面積 m²"), tr("窓の面積 m²")});
  table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  layout->addWidget(table, 1);
  QStringList levels;
  for (const doc::FloorLevel& l : modeler_.document().settings().levels) levels << QString::fromStdString(l.name);
  const auto setCell = [&](int r, int c, const QString& v) { table->setItem(r, c, new QTableWidgetItem(v)); };
  const auto addRow = [&](const doc::AtticStorage* s) {
    const int k = table->rowCount();
    table->insertRow(k);
    auto* level = new QComboBox(table);
    level->addItems(levels);
    auto* access = new QComboBox(table);
    access->addItem(tr("はしご等"), QStringLiteral("ladder"));
    access->addItem(tr("固定階段"), QStringLiteral("fixed_stair"));
    table->setCellWidget(k, 1, level);
    table->setCellWidget(k, 6, access);
    if (!s) {
      // The highest storey with a floor by default (a loft is usually over the top storey).
      for (int i = levels.size() - 1; i >= 0; --i)
        if (doc::isFloorLevelName(levels[i].toStdString())) {  // lane bugfix5: 「2階」 too
          level->setCurrentIndex(i);
          break;
        }
      setCell(k, 0, tr("小屋裏物置%1").arg(k + 1));
      setCell(k, 8, QStringLiteral("0"));
      return;
    }
    setCell(k, 0, QString::fromStdString(s->name));
    table->item(k, 0)->setData(Qt::UserRole, QString::fromStdString(s->wallFloor));  // lane mcpaudit2: no column of its own
    level->setCurrentText(QString::fromStdString(s->level));
    QStringList pts;
    for (const gp_Pnt& p : s->outline) pts << QStringLiteral("%1,%2").arg(p.X()).arg(p.Y());
    setCell(k, 2, pts.join(QStringLiteral("; ")));
    setCell(k, 3, QString::number(s->floorZ));
    setCell(k, 4, QString::number(s->hMax));
    setCell(k, 5, QString::number(s->hAvg));
    access->setCurrentIndex(s->access == "fixed_stair" ? 1 : 0);
    setCell(k, 7, s->access == "fixed_stair" ? QString::number(s->stairAreaM2) : QString());
    setCell(k, 8, QString::number(s->windowAreaM2));
  };
  const doc::AtticStorages given = doc::atticStoragesOf(modeler_.document());
  for (const auto& s : given.items) addRow(&s);
  auto* add = new QPushButton(tr("物置を足す"), &dialog);
  add->setObjectName(QStringLiteral("atticAdd"));
  auto* remove = new QPushButton(tr("選んだ行を消す"), &dialog);
  remove->setObjectName(QStringLiteral("atticRemove"));
  auto* fromShape = new QPushButton(tr("選んだ形を範囲に（長方形・多角形）"), &dialog);
  fromShape->setObjectName(QStringLiteral("atticFromSelection"));
  fromShape->setToolTip(tr("物置の床の高さに描いて選んだ長方形・多角形の角を、選んでいる行（無ければ新しい行）の範囲と床の高さにします"));
  auto* buttonsRow = new QHBoxLayout;
  buttonsRow->addWidget(add);
  buttonsRow->addWidget(remove);
  buttonsRow->addWidget(fromShape);
  buttonsRow->addStretch(1);
  layout->addLayout(buttonsRow);
  auto* form = new QFormLayout;
  auto* eighth = new QCheckBox(tr("床面積の 1/8 以下なら小屋裏面積を 0 にする（告示「零とすることができる」）"), &dialog);
  eighth->setObjectName(QStringLiteral("atticEighthZero"));
  eighth->setChecked(given.eighthZero);
  auto* source = new QLineEdit(QString::fromStdString(given.source), &dialog);
  source->setObjectName(QStringLiteral("atticSource"));
  source->setPlaceholderText(tr("例：矩計図・断面図（内法高さの測り方）"));
  // 告示1100号 第四 一号の読み：既定は側端部分に掛かる分だけ（オーナーの決定 2026-12-05）。
  auto* wholeSides = new QCheckBox(tr("四分割法の側端部分に、階全体の小屋裏面積 a を足す（告示の字のままの読み・安全側）"), &dialog);
  wholeSides->setObjectName(QStringLiteral("atticWholeSideParts"));
  wholeSides->setToolTip(tr("外すと（既定）、側端部分には、その側端部分に掛かる物置の分だけ a を足します（オーナーの決定 2026-12-05）"));
  wholeSides->setChecked(given.sideParts == "whole");
  form->addRow(eighth);
  form->addRow(wholeSides);
  form->addRow(tr("資料"), source);
  layout->addLayout(form);
  auto* report = new QTextBrowser(&dialog);
  report->setObjectName(QStringLiteral("atticReport"));
  layout->addWidget(report, 1);
  const auto refreshReport = [&] {
    const json j = json::parse(doc::atticStoragesJson(modeler_.document()));
    QStringList lines;
    for (const auto& i : j.at("items")) {
      lines << QString::fromStdString(i.value("name", std::string()));
      for (const auto& l : i.value("lines", json::array())) lines << QStringLiteral("　") + QString::fromStdString(l.get<std::string>());
      if (i.contains("wall")) lines << QStringLiteral("　壁量：") + QString::fromStdString(i.at("wall").value("basis", std::string()));
      for (const auto& l : i.value("to_check", json::array())) lines << QStringLiteral("　見る事：") + QString::fromStdString(l.get<std::string>());
    }
    if (lines.isEmpty()) lines << tr("小屋裏物置はまだありません。");
    report->setPlainText(lines.join(QStringLiteral("\n")));
  };
  connect(add, &QPushButton::clicked, &dialog, [&] { addRow(nullptr); });
  connect(remove, &QPushButton::clicked, &dialog, [&] {
    if (table->currentRow() >= 0) table->removeRow(table->currentRow());
  });
  connect(fromShape, &QPushButton::clicked, &dialog, [&] {
    std::vector<gp_Pnt> pts;
    for (const doc::ObjectId& id : selection_) {
      const doc::Object* o = modeler_.document().find(id);
      if (!o) continue;
      const gp_Trsf w = modeler_.document().worldTransform(*o);
      if (const auto* r = std::get_if<doc::RectangleProfile>(&o->recipe.base)) {
        const gp_Vec x(r->plane.xDir), y(r->plane.normal.Crossed(r->plane.xDir));
        const gp_Pnt a = r->plane.origin;
        pts = {a, a.Translated(x * r->width), a.Translated(x * r->width + y * r->height), a.Translated(y * r->height)};
      } else if (const auto* p = std::get_if<doc::PolygonProfile>(&o->recipe.base)) {
        pts = p->points;
      }
      for (gp_Pnt& p : pts) p.Transform(w);
      if (!pts.empty()) break;
    }
    if (pts.size() < 3) {
      reportError(tr("物置の床に描いた長方形・多角形を選んでから押します"));
      return;
    }
    if (table->currentRow() < 0) addRow(nullptr);
    const int k = table->currentRow() >= 0 ? table->currentRow() : table->rowCount() - 1;
    QStringList list;
    for (const gp_Pnt& p : pts) list << QStringLiteral("%1,%2").arg(std::round(p.X())).arg(std::round(p.Y()));
    setCell(k, 2, list.join(QStringLiteral("; ")));
    setCell(k, 3, QString::number(std::round(pts.front().Z())));
  });
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("適用"));
  buttons->button(QDialogButtonBox::Cancel)->setText(tr("閉じる"));
  layout->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
    json items = json::array();
    for (int k = 0; k < table->rowCount(); ++k) {
      const auto cell = [&](int c) {
        const auto* i = table->item(k, c);
        return i ? i->text().trimmed() : QString();
      };
      json o = {{"name", cell(0).toStdString()}};
      if (auto* level = qobject_cast<QComboBox*>(table->cellWidget(k, 1))) o["level"] = level->currentText().toStdString();
      json outline = json::array();
      for (const QString& p : cell(2).split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
        const auto xy = p.split(QRegularExpression(QStringLiteral("[,\\s]+")), Qt::SkipEmptyParts);
        bool okX = false, okY = false;
        const double x = xy.value(0).toDouble(&okX), y = xy.value(1).toDouble(&okY);
        if (xy.size() != 2 || !okX || !okY) {
          reportError(tr("%1 行目の範囲は「X,Y」をセミコロンで区切って入れます: %2").arg(k + 1).arg(p.trimmed()));
          return;
        }
        outline.push_back({x, y});
      }
      o["outline"] = outline;
      if (const QString floor = table->item(k, 0) ? table->item(k, 0)->data(Qt::UserRole).toString() : QString(); !floor.isEmpty())
        o["wall_floor"] = floor.toStdString();
      bool ok = false;
      for (const auto& [key, c] : {std::pair{"floor_z", 3}, std::pair{"h_max", 4}, std::pair{"h_avg", 5}, std::pair{"window_area_m2", 8}}) {
        const double v = cell(c).toDouble(&ok);
        if (ok) o[key] = v;
      }
      if (auto* access = qobject_cast<QComboBox*>(table->cellWidget(k, 6))) o["access"] = access->currentData().toString().toStdString();
      if (o.value("access", std::string()) == "fixed_stair") {
        const double v = cell(7).toDouble(&ok);
        if (ok) o["stair_area_m2"] = v;
      }
      items.push_back(o);
    }
    json in = {{"items", items}, {"eighth_zero", eighth->isChecked()}, {"side_parts", wholeSides->isChecked() ? "whole" : "covered"}};
    if (!source->text().trimmed().isEmpty()) in["source"] = source->text().trimmed().toStdString();
    const auto done = doc::setAtticStorages(modeler_, in.dump());
    if (!done.ok()) {
      reportError(tr("小屋裏物置を入れられません: %1").arg(userMessage(QString::fromStdString(done.message()))));
      return;
    }
    setStatus(tr("小屋裏物置を入れました（Ctrl+Z で戻せます）"));
    refreshPanels();
    refreshReport();
    dialog.accept();
  });
  refreshReport();
  dialog.exec();
}

}  // namespace sbr::app
