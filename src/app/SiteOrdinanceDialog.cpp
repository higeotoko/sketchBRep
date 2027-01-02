// docs/lanes/region2.md: 敷地の条例の条件 — what the person says about the site for the region's rules (the flag lot's
// passage, a cliff, the corner's cut, the height district's relief and minimum height), each part with the rule in
// plain words and the row it makes, as the permit workflow shows it. Every change is made at once (one undo step each)
// and the results below each part follow; the stage rows' buttons open this window at their part.
#include <cmath>

#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QScrollArea>
#include <QTimer>
#include <QVBoxLayout>

#include <nlohmann/json.hpp>

#include "NumberFields.h"  // lane persona1b (G-06)
#include "MainWindow.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Region.h"
#include "sbr/doc/RegionOrdinances.h"
#include "sbr/doc/RegionValues.h"  // lane region1
#include <QPushButton>
#include "sbr/doc/Schedules.h"

namespace sbr::app {
namespace {
QString q(const std::string& s) { return QString::fromStdString(s); }

QComboBox* choices(QWidget* parent, const char* name, std::initializer_list<std::pair<QString, QString>> items) {
  auto* box = new QComboBox(parent);
  box->setObjectName(QString::fromLatin1(name));
  for (const auto& [label, value] : items) box->addItem(label, value);
  return box;
}
QDoubleSpinBox* metresBox(QWidget* parent, const char* name, double max) {
  auto* box = new NumberSpinBox(NumberSpinBox::Kind::Plain, parent);
  box->setObjectName(QString::fromLatin1(name));
  box->setRange(0, max);
  box->setDecimals(2);
  box->setSingleStep(0.1);
  box->setSuffix(QStringLiteral(" m"));
  box->setSpecialValueText(QCoreApplication::translate("SiteOrdinance", "未入力"));
  box->setKeyboardTracking(false);
  return box;
}
QLabel* resultLabel(QWidget* parent, const char* name) {
  auto* label = new QLabel(parent);
  label->setObjectName(QString::fromLatin1(name));
  label->setWordWrap(true);
  label->setTextInteractionFlags(Qt::TextSelectableByMouse);
  label->setStyleSheet(QStringLiteral("QLabel { background: palette(alternate-base); padding: 4px; }"));
  return label;
}
void select(QComboBox* box, const std::string& value) {
  const int i = box->findData(q(value));
  box->setCurrentIndex(i < 0 ? 0 : i);
}
}  // namespace

void MainWindow::showSiteOrdinanceDialog(const QString& part) {
  if (!modeler_.document().settings().siteBoundary) {
    reportError(tr("先に敷地境界を指定します（線 L か矩形 R で敷地を描いて閉じ、選んでから 申請 › 敷地・配置図 › 選んだ輪郭を敷地境界にする）"));
    return;
  }
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("siteOrdinanceDialog"));
  const auto choice = doc::regionChoiceOf(modeler_.document());
  dialog.setWindowTitle(tr("敷地の条例の条件"));
  dialog.resize(720, 760);
  auto* outer = new QVBoxLayout(&dialog);
  auto* head = new QLabel(&dialog);
  head->setObjectName(QStringLiteral("siteOrdinanceRegion"));
  head->setWordWrap(true);
  head->setText(choice.region ? tr("地域：%1（%2）。この地域の条例の値で照らします。違う時は計画概要の「地域のデータ」で選び直します。")
                                    .arg(q(choice.region->fullName), q(choice.how))
                              : tr("地域のデータがありません（地名地番を入れるか、計画概要の「地域のデータ」で選びます）。入れた事は残り、地域が決まると照らします。"));
  // docs/lanes/ordinance2.md §7: the prefecture's ordinance where the town has no file, always with the caution.
  if (const auto p = doc::prefectureOrdinanceOf(modeler_.document()); p.region)
    head->setText(tr("地域：%1の条例だけ（%2）。%3").arg(q(p.region->name), p.municipality.empty() ? tr("市町村のデータはまだ無い") : tr("%1のデータはまだ無い").arg(q(p.municipality)), q(p.caution)));
  outer->addWidget(head);
  auto* scroll = new QScrollArea(&dialog);
  scroll->setWidgetResizable(true);
  auto* page = new QWidget;
  auto* layout = new QVBoxLayout(page);
  scroll->setWidget(page);
  outer->addWidget(scroll, 1);

  // 路地状敷地
  auto* flagGroup = new QGroupBox(tr("路地状敷地（旗竿地）"), page);
  flagGroup->setObjectName(QStringLiteral("siteOrdinanceFlagGroup"));
  auto* flagForm = new QFormLayout(flagGroup);
  auto* flag = choices(flagGroup, "siteOrdinanceFlagLot", {{tr("未入力"), {}}, {tr("路地状部分だけで道路に接する"), QStringLiteral("yes")},
                                                          {tr("路地状敷地ではない"), QStringLiteral("no")}});
  auto* flagLength = metresBox(flagGroup, "siteOrdinanceFlagLength", 500);
  auto* flagWidth = metresBox(flagGroup, "siteOrdinanceFlagWidth", 50);
  auto* flagResult = resultLabel(flagGroup, "siteOrdinanceFlagResult");
  flagForm->addRow(tr("敷地の形"), flag);
  flagForm->addRow(tr("路地状部分の長さ"), flagLength);
  flagForm->addRow(tr("いちばん狭い所の幅員"), flagWidth);
  flagForm->addRow(flagResult);
  layout->addWidget(flagGroup);

  // がけ
  auto* cliffGroup = new QGroupBox(tr("がけ"), page);
  cliffGroup->setObjectName(QStringLiteral("siteOrdinanceCliffGroup"));
  auto* cliffForm = new QFormLayout(cliffGroup);
  auto* cliff = choices(cliffGroup, "siteOrdinanceCliff", {{tr("未入力"), {}}, {tr("がけ（急な斜面・段差）がある"), QStringLiteral("yes")},
                                                          {tr("がけは無い"), QStringLiteral("no")}});
  auto* cliffHeight = metresBox(cliffGroup, "siteOrdinanceCliffHeight", 100);
  auto* cliffDistance = metresBox(cliffGroup, "siteOrdinanceCliffDistance", 500);
  auto* cliffSide = choices(cliffGroup, "siteOrdinanceCliffSide", {{tr("未入力"), {}}, {tr("建物はがけの上"), QStringLiteral("above")},
                                                                  {tr("建物はがけの下"), QStringLiteral("below")}});
  auto* cliffMeasure = choices(cliffGroup, "siteOrdinanceCliffMeasure",
                               {{tr("未入力"), {}}, {tr("擁壁を設ける"), QStringLiteral("retaining_wall")},
                                {tr("除く場合に当たる（資料あり）"), QStringLiteral("exempt")}, {tr("何もしない"), QStringLiteral("none")}});
  auto* cliffPlace = new QLineEdit(cliffGroup);  // lane tablefix 9
  cliffPlace->setObjectName(QStringLiteral("siteOrdinanceCliffPlace"));
  cliffPlace->setPlaceholderText(tr("例：南の隣地との境（配置図・断面図の注に出ます）"));
  auto* cliffResult = resultLabel(cliffGroup, "siteOrdinanceCliffResult");
  // docs/lanes/regionhiro.md: the region's heights by the building's side (広島県: above over 2 m, below 5 m or more).
  auto* cliffRule = new QLabel(cliffGroup);
  cliffRule->setObjectName(QStringLiteral("siteOrdinanceCliffRule"));
  cliffRule->setWordWrap(true);
  cliffForm->addRow(cliffRule);
  cliffForm->addRow(tr("がけ"), cliff);
  cliffForm->addRow(tr("がけの高さ"), cliffHeight);
  cliffForm->addRow(tr("がけの下端から建物まで"), cliffDistance);
  cliffForm->addRow(tr("建物の位置"), cliffSide);
  cliffForm->addRow(tr("擁壁など"), cliffMeasure);
  cliffForm->addRow(tr("がけの位置"), cliffPlace);
  cliffForm->addRow(cliffResult);
  layout->addWidget(cliffGroup);

  // 角敷地
  auto* cornerGroup = new QGroupBox(tr("角敷地の隅切り"), page);
  cornerGroup->setObjectName(QStringLiteral("siteOrdinanceCornerGroup"));
  auto* cornerForm = new QFormLayout(cornerGroup);
  auto* cornerNote = new QLabel(tr("道路の交わる角は、敷地境界と「道路・接道」の道路（2 本目からも）から探します。"), cornerGroup);
  cornerNote->setWordWrap(true);
  auto* cornerCut = choices(cornerGroup, "siteOrdinanceCornerCut", {{tr("未入力"), {}}, {tr("隅切りを道路状にする"), QStringLiteral("yes")},
                                                                   {tr("隅切りを設けない"), QStringLiteral("no")}});
  auto* cornerResult = resultLabel(cornerGroup, "siteOrdinanceCornerResult");
  cornerForm->addRow(cornerNote);
  cornerForm->addRow(tr("隅切り"), cornerCut);
  cornerForm->addRow(cornerResult);
  layout->addWidget(cornerGroup);

  // 高度地区の緩和・最低限度
  auto* heightGroup = new QGroupBox(tr("高度地区の緩和・高さの最低限度"), page);
  heightGroup->setObjectName(QStringLiteral("siteOrdinanceHeightGroup"));
  auto* heightForm = new QFormLayout(heightGroup);
  auto* water = metresBox(heightGroup, "siteOrdinanceNorthWater", 500);
  auto* higher = metresBox(heightGroup, "siteOrdinanceNorthHigher", 50);
  auto* minimum = choices(heightGroup, "siteOrdinanceMinimumArea", {{tr("未入力"), {}}, {tr("最低限度の区域にある"), QStringLiteral("yes")},
                                                                   {tr("区域ではない"), QStringLiteral("no")}});
  auto* heightResult = resultLabel(heightGroup, "siteOrdinanceHeightResult");
  heightForm->addRow(tr("北側の水面・線路敷などの幅"), water);
  heightForm->addRow(tr("北側の隣地の地盤が敷地より高い量"), higher);
  heightForm->addRow(tr("高さの最低限度の区域"), minimum);
  heightForm->addRow(heightResult);
  layout->addWidget(heightGroup);

  // docs/lanes/kanto2.md: the part of the city (相模原市・さいたま市: V0 and 垂直積雪量 by the former towns / cities).
  const doc::RegionSubAreas parts = doc::regionSubAreas(choice.region);
  auto* areaGroup = new QGroupBox(parts.areas.empty() ? tr("市の中の区域") : tr("市の中の区域（%1）").arg(q(parts.label)), page);
  areaGroup->setObjectName(QStringLiteral("siteOrdinanceAreaGroup"));
  auto* areaForm = new QFormLayout(areaGroup);
  auto* area = new QComboBox(areaGroup);
  area->setObjectName(QStringLiteral("siteOrdinanceArea"));
  area->addItem(tr("未入力"), QString());
  for (const auto& a : parts.areas) area->addItem(q(a.name), q(a.id));
  auto* areaResult = resultLabel(areaGroup, "siteOrdinanceAreaResult");
  if (!parts.question.empty()) {
    auto* question = new QLabel(q(parts.question), areaGroup);
    question->setWordWrap(true);
    areaForm->addRow(question);
  }
  areaForm->addRow(tr("敷地の区域"), area);
  areaForm->addRow(areaResult);
  areaGroup->setVisible(!parts.areas.empty());  // only where the city's values differ by its parts
  layout->addWidget(areaGroup);

  // docs/lanes/regionhiro.md: the region's 省エネ 地域の区分 and 垂直積雪量 (a formula of the site's height above sea
  // level: the height is asked here), shown where the region's data has them.
  bool hasZone = false, hasSnow = false;
  for (const auto& c : doc::siteOrdinanceChecks(modeler_.document())) {
    hasZone = hasZone || c.item == doc::kEnergyZoneItem;
    hasSnow = hasSnow || c.item == doc::kSnowItem;
  }
  auto* valuesGroup = new QGroupBox(tr("地域の値（省エネの地域の区分・垂直積雪量）"), page);
  valuesGroup->setObjectName(QStringLiteral("siteOrdinanceValuesGroup"));
  auto* valuesForm = new QFormLayout(valuesGroup);
  auto* elevation = new NumberSpinBox(NumberSpinBox::Kind::Plain, valuesGroup);
  elevation->setObjectName(QStringLiteral("siteOrdinanceElevation"));
  // Lane mcpgap1: land below the sea (−0.5 m) is a height, not 未入力: the lowest end alone is.
  constexpr double kNoElevation = -20;
  elevation->setRange(kNoElevation, 4000);
  elevation->setDecimals(1);
  elevation->setSingleStep(1);
  elevation->setSuffix(QStringLiteral(" m"));
  elevation->setSpecialValueText(tr("未入力"));
  elevation->setKeyboardTracking(false);
  auto* zoneResult = resultLabel(valuesGroup, "siteOrdinanceEnergyZoneResult");
  auto* snowResult = resultLabel(valuesGroup, "siteOrdinanceSnowResult");
  valuesForm->addRow(tr("省エネの地域の区分"), zoneResult);
  valuesForm->addRow(tr("敷地の標高（海抜）"), elevation);
  valuesForm->addRow(tr("垂直積雪量"), snowResult);
  zoneResult->setVisible(hasZone);
  valuesForm->labelForField(zoneResult)->setVisible(hasZone);
  valuesGroup->setVisible(hasZone || hasSnow);
  layout->addWidget(valuesGroup);

  // Lane region1 (docs/lanes/region1.md): the site's region values from its municipality (the national table), each a
  // candidate with its source; the former municipality where the notice divides the town; one button confirms them.
  auto* candGroup = new QGroupBox(tr("地域の値の候補（市区町村から・出典つき）"), page);
  candGroup->setObjectName(QStringLiteral("siteRegionValuesGroup"));
  auto* candForm = new QFormLayout(candGroup);
  auto* candHead = new QLabel(candGroup);
  candHead->setObjectName(QStringLiteral("siteRegionValuesMunicipality"));
  candHead->setWordWrap(true);
  candForm->addRow(candHead);
  struct CandidateRow {
    std::string key;
    QLabel* text = nullptr;
    QComboBox* former = nullptr;
  };
  std::vector<CandidateRow> candRows;
  for (const auto& [key, label] : doc::regionValueKeys()) {
    CandidateRow row{key, resultLabel(candGroup, ("siteRegionValue_" + key).c_str()), new QComboBox(candGroup)};
    row.former->setObjectName(q("siteRegionValueFormer_" + key));
    auto* box = new QWidget(candGroup);
    auto* v = new QVBoxLayout(box);
    v->setContentsMargins(0, 0, 0, 0);
    v->addWidget(row.former);
    v->addWidget(row.text);
    candForm->addRow(q(label), box);
    candRows.push_back(row);
  }
  auto* acceptAll = new QPushButton(tr("候補を確定する（確定できる物を全部）"), candGroup);
  acceptAll->setObjectName(QStringLiteral("siteRegionValuesAccept"));
  acceptAll->setToolTip(tr("手で入れた値（省エネの地域の区分・凍結深度）はそのまま。未確認・旧市町村や区域が要る・入力が要る物は確定しません。Ctrl+Z 1 回で戻せます"));
  candForm->addRow(acceptAll);
  layout->addWidget(candGroup);

  auto* sourceForm = new QFormLayout;
  auto* source = new QLineEdit(page);
  source->setObjectName(QStringLiteral("siteOrdinanceSource"));
  source->setPlaceholderText(tr("現況測量図・都市計画図など"));
  sourceForm->addRow(tr("確認資料"), source);
  layout->addLayout(sourceForm);
  layout->addStretch(1);
  outer->addWidget(new QLabel(tr("変えるとすぐ照らします（1 回ずつ Ctrl+Z で戻せます）。照合の行は確認申請図の工程 1・10 に出ます。"), &dialog));
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  outer->addWidget(buttons);

  bool loading = false;
  const auto rowText = [](const sbr::doc::PermitCheck& c) { return q("【" + c.state + "】" + c.details); };
  const auto refresh = [&] {
    loading = true;
    const doc::Document& document = modeler_.document();
    const doc::SiteOrdinanceInputs in = doc::siteOrdinanceInputs(document);
    select(flag, in.flagLot);
    flagLength->setValue(in.flagLengthMm / 1000);
    flagWidth->setValue(in.flagWidthMm / 1000);
    select(cliff, in.cliff);
    cliffHeight->setValue(in.cliffHeightMm / 1000);
    cliffDistance->setValue(in.cliffDistanceMm / 1000);
    select(cliffSide, in.cliffSide);
    select(cliffMeasure, in.cliffMeasure);
    if (!cliffPlace->hasFocus()) cliffPlace->setText(q(in.cliffPlace));
    select(cornerCut, in.cornerCut);
    water->setValue(in.northWaterMm / 1000);
    higher->setValue(in.northGroundHigherMm / 1000);
    select(minimum, in.minimumHeightArea);
    if (!source->hasFocus()) source->setText(q(in.source));
    for (QWidget* w : std::initializer_list<QWidget*>{flagLength, flagWidth}) w->setEnabled(in.flagLot != "no");
    for (QWidget* w : std::initializer_list<QWidget*>{cliffHeight, cliffDistance, cliffSide, cliffMeasure, cliffPlace}) w->setEnabled(in.cliff != "no");
    // docs/lanes/regionhiro.md: where the distance is measured from, and the heights by side.
    const doc::CliffRule rule = doc::siteCliffRule(document);
    if (auto* distanceLabel = qobject_cast<QLabel*>(cliffForm->labelForField(cliffDistance)))
      distanceLabel->setText(rule.belowFromTop && in.cliffSide == "below" ? tr("がけの上端から建物まで")
                             : rule.belowFromTop && in.cliffSide.empty()  ? tr("がけから建物まで（上は下端・下は上端から）")
                                                                          : tr("がけの下端から建物まで"));
    cliffRule->setText(rule.known && rule.sidesDiffer()
                           ? tr("この地域の決まり：建物ががけの上なら高さ %1がけ、下なら高さ %2がけに掛かります。建物の位置を入れます。")
                                 .arg(q(rule.above.text()), q(rule.below.text()))
                           : QString());
    cliffRule->setVisible(!cliffRule->text().isEmpty());
    elevation->setValue(in.siteElevationM ? *in.siteElevationM : kNoElevation);
    for (const auto& c : doc::siteOrdinanceChecks(document)) {
      if (c.item == doc::kFlagLotItem) flagResult->setText(rowText(c));
      else if (c.item == doc::kCliffItem) cliffResult->setText(rowText(c));
      else if (c.item == doc::kCornerItem) cornerResult->setText(rowText(c));
    }
    std::vector<doc::PermitCheck> minimumRows;
    doc::addMinimumHeightCheck(document, minimumRows);
    QString heightText = q(doc::heightDistrictReliefText(document));
    for (const auto& c : minimumRows) heightText += (heightText.isEmpty() ? QString() : QStringLiteral("\n")) + rowText(c);
    if (heightText.isEmpty())
      heightText = tr("この敷地の高度地区（高さ制限の条件）には、地域のデータに緩和・最低限度がありません。");
    heightResult->setText(heightText);
    select(area, in.area);
    for (const auto& c : doc::siteOrdinanceChecks(document)) {
      if (c.item == doc::kSubAreaItem) areaResult->setText(rowText(c));
      else if (c.item == doc::kEnergyZoneItem) zoneResult->setText(rowText(c));  // docs/lanes/regionhiro.md
      else if (c.item == doc::kSnowItem) snowResult->setText(rowText(c));
    }
    // lane region1: the candidates
    const doc::SiteRegionValues values = doc::siteRegionValues(document);
    candHead->setText(values.municipality
                          ? tr("市区町村：%1%2（%3、コード %4）。値は候補：確定するまで照合に使いません。手で入れた値が優先です。")
                                .arg(q(values.municipality->prefecture), q(values.municipality->name), q(values.how),
                                     q(values.municipality->code))
                          : tr("市区町村が分かりません：計画概要の地名地番に都道府県から入れます。"));
    bool any = false;
    for (std::size_t i = 0; i < candRows.size() && i < values.items.size(); ++i) {
      const doc::RegionCandidate& c = values.items[i];
      CandidateRow& row = candRows[i];
      row.text->setText(q("【" + c.state + "】" + c.text + (c.source.empty() ? std::string() : "\n出典：" + c.source) +
                          (c.verification.empty() ? std::string() : "\n確かめ方：" + c.verification)));
      row.former->clear();
      row.former->addItem(row.key == "snow" ? tr("敷地の区域を選ぶ") : tr("旧市町村を選ぶ"), QString());
      for (const auto& [former, value] : c.parts) row.former->addItem(q(former), q(former));
      const int at = row.former->findData(q(c.former));
      row.former->setCurrentIndex(at < 0 ? 0 : at);
      row.former->setVisible(!c.parts.empty());
      // (a value already in, by hand or by this button, is nothing left to confirm: lane region2)
      any = any || (c.confirmable && (c.state == "候補" || c.state == "定め無し"));
    }
    acceptAll->setEnabled(any);
    loading = false;
  };
  const auto apply = [&](const nlohmann::json& patch) {
    if (loading) return;
    if (report(doc::setSiteOrdinance(modeler_, patch.dump()))) refreshPanels();
    QTimer::singleShot(0, &dialog, [&] { refresh(); });
  };
  const auto data = [](QComboBox* box) { return box->currentData().toString().toStdString(); };
  const auto mm = [](QDoubleSpinBox* box) { return std::round(box->value() * 1000); };
  connect(flag, &QComboBox::currentIndexChanged, &dialog, [&] { apply({{"flag_lot", {{"is", data(flag)}}}}); });
  connect(flagLength, &QDoubleSpinBox::valueChanged, &dialog, [&] { apply({{"flag_lot", {{"length_mm", mm(flagLength)}}}}); });
  connect(flagWidth, &QDoubleSpinBox::valueChanged, &dialog, [&] { apply({{"flag_lot", {{"width_mm", mm(flagWidth)}}}}); });
  connect(cliff, &QComboBox::currentIndexChanged, &dialog, [&] { apply({{"cliff", {{"is", data(cliff)}}}}); });
  connect(cliffHeight, &QDoubleSpinBox::valueChanged, &dialog, [&] { apply({{"cliff", {{"height_mm", mm(cliffHeight)}}}}); });
  connect(cliffDistance, &QDoubleSpinBox::valueChanged, &dialog, [&] { apply({{"cliff", {{"distance_mm", mm(cliffDistance)}}}}); });
  connect(cliffSide, &QComboBox::currentIndexChanged, &dialog, [&] { apply({{"cliff", {{"side", data(cliffSide)}}}}); });
  connect(cliffMeasure, &QComboBox::currentIndexChanged, &dialog, [&] { apply({{"cliff", {{"measure", data(cliffMeasure)}}}}); });
  connect(cliffPlace, &QLineEdit::editingFinished, &dialog, [&] { apply({{"cliff", {{"place", cliffPlace->text().trimmed().toStdString()}}}}); });
  connect(cornerCut, &QComboBox::currentIndexChanged, &dialog, [&] { apply({{"corner", {{"cut", data(cornerCut)}}}}); });
  connect(water, &QDoubleSpinBox::valueChanged, &dialog, [&] { apply({{"height", {{"north_water_mm", mm(water)}}}}); });
  connect(higher, &QDoubleSpinBox::valueChanged, &dialog, [&] { apply({{"height", {{"north_ground_higher_mm", mm(higher)}}}}); });
  connect(minimum, &QComboBox::currentIndexChanged, &dialog, [&] { apply({{"height", {{"minimum_area", data(minimum)}}}}); });
  connect(area, &QComboBox::currentIndexChanged, &dialog, [&] { apply({{"area", {{"id", data(area)}}}}); });
  connect(elevation, &QDoubleSpinBox::valueChanged, &dialog, [&] {  // docs/lanes/regionhiro.md
    apply({{"snow", {{"site_elevation_m", elevation->value() <= kNoElevation ? nlohmann::json(nullptr) : nlohmann::json(elevation->value())}}}});
  });
  connect(source, &QLineEdit::editingFinished, &dialog, [&] { apply({{"source", source->text().trimmed().toStdString()}}); });
  // lane region1: the person's word on the candidates
  const auto editValues = [&](const doc::RegionValuesEdit& edit) {
    if (loading) return;
    if (report(modeler_.setRegionValues(edit))) refreshPanels();
    QTimer::singleShot(0, &dialog, [&] { refresh(); });
  };
  for (const CandidateRow& row : candRows) {
    const std::string key = row.key;
    QComboBox* box = row.former;
    connect(box, &QComboBox::currentIndexChanged, &dialog, [&, key, box] {
      doc::RegionValuesEdit edit;
      edit.formers[key] = box->currentData().toString().toStdString();
      editValues(edit);
    });
  }
  connect(acceptAll, &QPushButton::clicked, &dialog, [&] {
    doc::RegionValuesEdit edit;
    edit.accept = {"all"};
    editValues(edit);
  });
  refresh();

  // The part the row asked for: in view and with the focus.
  QWidget* focus = part == QLatin1String("cliff")    ? static_cast<QWidget*>(cliff)
                   : part == QLatin1String("corner") ? static_cast<QWidget*>(cornerCut)
                   : part == QLatin1String("height") ? static_cast<QWidget*>(water)
                   : part == QLatin1String("area")   ? static_cast<QWidget*>(area)
                   : part == QLatin1String("snow")   ? static_cast<QWidget*>(elevation)  // docs/lanes/regionhiro.md
                   : part == QLatin1String("values") ? static_cast<QWidget*>(acceptAll)  // lane region1
                                                     : static_cast<QWidget*>(flag);
  QTimer::singleShot(0, &dialog, [scroll, focus] {
    scroll->ensureWidgetVisible(focus);
    focus->setFocus();
  });
  dialog.exec();
}

}  // namespace sbr::app
