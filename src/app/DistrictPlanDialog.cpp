// Lane district (docs/406 その 13 の 2): 地区計画・建築協定 — whether the site is in a 地区計画 (and its ordinance's values,
// with the source) and in a 建築協定, on one screen reached from 申請 › 敷地・配置図 › 地区計画・建築協定… and from the permit rows' buttons.
// 「適用」 keeps both at once (one undo step, Modeler::setDistrictPlan); the rows they make show below at once. The AI does
// the same with set_district_plan / set_building_agreement.
#include <algorithm>
#include <functional>

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSpinBox>
#include <QTimer>
#include <QVBoxLayout>

#include <nlohmann/json.hpp>

#include "InputLinks.h"
#include "KeptAnswers.h"
#include "NumberFields.h"  // lane persona1b (G-06)
#include "MainWindow.h"
#include "sbr/doc/DistrictPlan.h"
#include "sbr/doc/Modeler.h"

namespace sbr::app {
namespace {
using json = nlohmann::json;
QString q(const std::string& s) { return QString::fromStdString(s); }
std::string s(const QString& t) { return t.trimmed().toStdString(); }

QComboBox* combo(QWidget* parent, const char* name, std::initializer_list<std::pair<QString, QString>> items) {
  auto* box = new QComboBox(parent);
  box->setObjectName(QString::fromLatin1(name));
  for (const auto& [label, value] : items) box->addItem(label, value);
  return box;
}
QDoubleSpinBox* spin(QWidget* parent, const char* name, double max, int decimals, const QString& suffix) {
  auto* box = new NumberSpinBox(NumberSpinBox::Kind::Plain, parent);
  box->setObjectName(QString::fromLatin1(name));
  box->setRange(0, max);
  box->setDecimals(decimals);
  box->setSuffix(suffix);
  box->setSpecialValueText(QCoreApplication::translate("DistrictPlan", "なし"));
  return box;
}
QLineEdit* line(QWidget* parent, const char* name, const QString& placeholder = {}) {
  auto* e = new QLineEdit(parent);
  e->setObjectName(QString::fromLatin1(name));
  e->setPlaceholderText(placeholder);
  return e;
}
void select(QComboBox* box, const std::string& value) {
  const int i = box->findData(q(value));
  box->setCurrentIndex(i < 0 ? 0 : i);
}
// The item's mode: "" 未入力 / "none" 定めなし / "set" 値あり.
QComboBox* modeBox(QWidget* parent, const char* name) {
  return combo(parent, name, {{QCoreApplication::translate("DistrictPlan", "未入力"), {}},
                              {QCoreApplication::translate("DistrictPlan", "定めなし"), QStringLiteral("none")},
                              {QCoreApplication::translate("DistrictPlan", "条例の値を入れる"), QStringLiteral("set")}});
}
std::string str(const json& o, const char* k) { return o.is_object() && o.contains(k) && o.at(k).is_string() ? o.at(k).get<std::string>() : std::string(); }
double dbl(const json& o, const char* k) { return o.is_object() && o.contains(k) && o.at(k).is_number() ? o.at(k).get<double>() : 0.0; }
}  // namespace

void MainWindow::showDistrictPlanDialog(const QString& part) {
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("districtPlanDialog"));
  dialog.setWindowTitle(tr("地区計画・建築協定"));
  dialog.resize(760, 820);
  auto* outer = new QVBoxLayout(&dialog);
  auto* head = new QLabel(tr("地区計画の区域内では、市町村が条例にした制限だけが確認の対象です（建築基準法 第68条の2）。値はこのアプリに持たず、"
                             "条例の別表から写して入れます。出典は必ず入れます。確かめていない間は「未入力」で、配置図は検討用のままです。"),
                          &dialog);
  head->setWordWrap(true);
  outer->addWidget(head);
  auto* scroll = new QScrollArea(&dialog);
  scroll->setWidgetResizable(true);
  auto* page = new QWidget;
  auto* layout = new QVBoxLayout(page);
  scroll->setWidget(page);
  outer->addWidget(scroll, 1);

  // 地区計画
  auto* areaGroup = new QGroupBox(tr("地区計画の区域"), page);
  auto* areaForm = new QFormLayout(areaGroup);
  auto* status = combo(areaGroup, "districtStatus", {{tr("確かめていない"), QStringLiteral("unchecked")}, {tr("区域外"), QStringLiteral("outside")},
                                                      {tr("区域内（地区整備計画なし）"), QStringLiteral("inside_no_rules")},
                                                      {tr("区域内"), QStringLiteral("inside")}});
  auto* name = line(areaGroup, "districtName", tr("例：○○地区地区計画"));
  auto* subarea = line(areaGroup, "districtSubarea", tr("例：A地区"));
  auto* ordinance = line(areaGroup, "districtOrdinance", tr("例：○○市地区計画の区域内における建築物等の制限に関する条例"));
  auto* srcTitle = line(areaGroup, "districtSourceTitle", tr("条例の別表・計画図・iマッピーなど（必須）"));
  auto* srcVersion = line(areaGroup, "districtSourceVersion", tr("例：2026.10.01 内容現在"));
  auto* srcUrl = line(areaGroup, "districtSourceUrl");
  auto* srcDate = line(areaGroup, "districtSourceDate", tr("YYYY-MM-DD"));
  auto* srcNote = line(areaGroup, "districtSourceNote", tr("例：例題のために借りた値。実在の区域ではない"));
  areaForm->addRow(tr("区域"), status);
  areaForm->addRow(tr("地区計画の名前"), name);
  areaForm->addRow(tr("地区"), subarea);
  areaForm->addRow(tr("条例"), ordinance);
  areaForm->addRow(tr("出典"), srcTitle);
  areaForm->addRow(tr("出典の版"), srcVersion);
  areaForm->addRow(tr("出典の URL"), srcUrl);
  areaForm->addRow(tr("確かめた日"), srcDate);
  areaForm->addRow(tr("出典の注"), srcNote);
  layout->addWidget(areaGroup);

  // 条例の値（区域内）
  auto* itemsGroup = new QGroupBox(tr("条例の値（区域内の時。条例に無い項目は「定めなし」）"), page);
  itemsGroup->setObjectName(QStringLiteral("districtItemsGroup"));
  auto* itemsForm = new QFormLayout(itemsGroup);
  auto* useMode = modeBox(itemsGroup, "districtUseMode");
  auto* useText = new QPlainTextEdit(itemsGroup);
  useText->setObjectName(QStringLiteral("districtUseText"));
  useText->setPlaceholderText(tr("条例の字（建築してはならない建築物・建てられる建築物）"));
  useText->setFixedHeight(60);
  auto* useVerdict = combo(itemsGroup, "districtUseVerdict", {{tr("人の判定：未入力"), {}}, {tr("当たる（建てられる）"), QStringLiteral("ok")},
                                                              {tr("当たらない"), QStringLiteral("ng")}});
  itemsForm->addRow(tr("用途の制限"), useMode);
  itemsForm->addRow(QString(), useText);
  itemsForm->addRow(QString(), useVerdict);
  auto* siteMode = modeBox(itemsGroup, "districtSiteMode");
  auto* siteM2 = spin(itemsGroup, "districtSiteM2", 100000, 2, QStringLiteral(" ㎡"));
  auto* sitePerUnit = spin(itemsGroup, "districtSitePerUnit", 10000, 2, tr(" ㎡/戸"));
  auto* siteUnits = new QSpinBox(itemsGroup);
  siteUnits->setObjectName(QStringLiteral("districtSiteUnits"));
  siteUnits->setRange(0, 1000);
  siteUnits->setSpecialValueText(tr("入力なし（1 として計算）"));
  {
    auto* row = new QHBoxLayout;
    row->addWidget(siteMode);
    row->addWidget(siteM2);
    row->addWidget(new QLabel(tr("かつ"), itemsGroup));
    row->addWidget(sitePerUnit);
    row->addWidget(new QLabel(tr("× 住戸"), itemsGroup));
    row->addWidget(siteUnits);
    itemsForm->addRow(tr("敷地面積の最低限度"), row);
  }
  auto* wallMode = modeBox(itemsGroup, "districtWallMode");
  auto* wallRoad = spin(itemsGroup, "districtWallRoad", 20, 2, QStringLiteral(" m"));
  auto* wallNeighbor = spin(itemsGroup, "districtWallNeighbor", 20, 2, QStringLiteral(" m"));
  auto* exCentre = new QCheckBox(tr("中心線の長さ 3 m 以下を除く"), itemsGroup);
  exCentre->setObjectName(QStringLiteral("districtWallExCentre"));
  auto* exStorage = new QCheckBox(tr("物置等（軒 2.3 m・5 ㎡）を除く"), itemsGroup);
  exStorage->setObjectName(QStringLiteral("districtWallExStorage"));
  auto* exCarport = new QCheckBox(tr("車庫（軒 2.3 m）を除く"), itemsGroup);
  exCarport->setObjectName(QStringLiteral("districtWallExCarport"));
  {
    auto* row = new QHBoxLayout;
    row->addWidget(wallMode);
    row->addWidget(new QLabel(tr("道路側"), itemsGroup));
    row->addWidget(wallRoad);
    row->addWidget(new QLabel(tr("隣地側"), itemsGroup));
    row->addWidget(wallNeighbor);
    itemsForm->addRow(tr("壁面の位置"), row);
    auto* ex = new QHBoxLayout;
    ex->addWidget(exCentre);
    ex->addWidget(exStorage);
    ex->addWidget(exCarport);
    itemsForm->addRow(QString(), ex);
  }
  auto* heightMode = modeBox(itemsGroup, "districtHeightMode");
  auto* heightAbs = spin(itemsGroup, "districtHeightAbs", 300, 2, QStringLiteral(" m"));
  {
    auto* row = new QHBoxLayout;
    row->addWidget(heightMode);
    row->addWidget(new QLabel(tr("高さ"), itemsGroup));
    row->addWidget(heightAbs);
    itemsForm->addRow(tr("高さの最高限度"), row);
  }
  struct NorthRow {
    QComboBox* when;
    QDoubleSpinBox *eave, *a, *b;
  };
  std::vector<NorthRow> norths;
  for (int i = 0; i < 2; ++i) {
    NorthRow r;
    const std::string n = std::to_string(i + 1);
    r.when = combo(itemsGroup, ("districtNorthWhen" + n).c_str(), {{tr("真北の斜線なし"), {}}, {tr("いつも"), QStringLiteral("always")},
                                                                  {tr("軒の高さ ≦"), QStringLiteral("eave_max")},
                                                                  {tr("軒の高さ ＞"), QStringLiteral("eave_over")}});
    r.eave = spin(itemsGroup, ("districtNorthEave" + n).c_str(), 100, 2, QStringLiteral(" m"));
    r.a = spin(itemsGroup, ("districtNorthA" + n).c_str(), 10, 2, QString());
    r.b = spin(itemsGroup, ("districtNorthB" + n).c_str(), 100, 2, QStringLiteral(" m"));
    auto* row = new QHBoxLayout;
    row->addWidget(r.when);
    row->addWidget(r.eave);
    row->addWidget(new QLabel(tr("の時 距離 ×"), itemsGroup));
    row->addWidget(r.a);
    row->addWidget(new QLabel(tr("＋"), itemsGroup));
    row->addWidget(r.b);
    itemsForm->addRow(i == 0 ? tr("真北方向の限度") : QString(), row);
    norths.push_back(r);
  }
  auto* relief = new QCheckBox(tr("北側の地盤が 1 m 以上高い時の緩和（(差−1 m)/2）が条例にある"), itemsGroup);
  relief->setObjectName(QStringLiteral("districtHeightRelief"));
  itemsForm->addRow(QString(), relief);
  auto* covMode = modeBox(itemsGroup, "districtCoverageMode");
  auto* cov = spin(itemsGroup, "districtCoverage", 100, 1, QStringLiteral(" %"));
  auto* farMode = modeBox(itemsGroup, "districtFarMode");
  auto* farBox = spin(itemsGroup, "districtFar", 2000, 1, QStringLiteral(" %"));
  {
    auto* row = new QHBoxLayout;
    row->addWidget(covMode);
    row->addWidget(cov);
    itemsForm->addRow(tr("建蔽率の最高限度"), row);
    auto* row2 = new QHBoxLayout;
    row2->addWidget(farMode);
    row2->addWidget(farBox);
    itemsForm->addRow(tr("容積率の最高限度"), row2);
  }
  auto* fenceMode = modeBox(itemsGroup, "districtFenceMode");
  auto* fenceRoadOnly = new QCheckBox(tr("道路に面する物だけ"), itemsGroup);
  fenceRoadOnly->setObjectName(QStringLiteral("districtFenceRoadOnly"));
  auto* fenceText = line(itemsGroup, "districtFenceText", tr("例：生け垣、フェンスその他これらに類する開放性のあるもの"));
  {
    auto* row = new QHBoxLayout;
    row->addWidget(fenceMode);
    row->addWidget(fenceRoadOnly);
    itemsForm->addRow(tr("垣又はさくの構造"), row);
    itemsForm->addRow(QString(), fenceText);
  }
  // Lane mcpaudit2: two of the ordinance's items only MCP could give.
  auto* greening = new QDoubleSpinBox(itemsGroup);
  greening->setObjectName(QStringLiteral("districtGreening"));
  greening->setRange(0, 100);
  greening->setDecimals(1);
  greening->setSuffix(QStringLiteral(" %"));
  greening->setSpecialValueText(tr("未入力"));
  auto* design = line(itemsGroup, "districtDesign", tr("条例の字のまま（例：屋根・外壁の色は落ち着いた色とする）"));
  bool greeningNone = false, designNone = false;  // 「定めなし」, given through MCP: stays until a value is given
  itemsForm->addRow(tr("緑化率の最低限度"), greening);
  itemsForm->addRow(tr("形態又は意匠"), design);
  auto* notices = new QPlainTextEdit(itemsGroup);
  notices->setObjectName(QStringLiteral("districtNotificationOnly"));
  notices->setPlaceholderText(tr("計画書にあって条例に無い項目（届出で確認）。1 行に「項目｜字」"));
  notices->setFixedHeight(60);
  itemsForm->addRow(tr("届出だけの項目"), notices);
  auto* notification = combo(itemsGroup, "districtNotification", {{tr("未入力"), {}}, {tr("届出済"), QStringLiteral("done")},
                                                                  {tr("届出予定"), QStringLiteral("planned")}, {tr("不要"), QStringLiteral("not_required")}});
  auto* notificationMonth = line(itemsGroup, "districtNotificationMonth", tr("例：2027年1月"));
  {
    auto* row = new QHBoxLayout;
    row->addWidget(notification);
    row->addWidget(notificationMonth);
    itemsForm->addRow(tr("行為の届出（都市計画法58条の2）"), row);
  }
  // Lane district2 (条例第11条): the site across the district's edge or two subareas, and the line to draw on the site plan.
  auto* straddle = combo(itemsGroup, "districtStraddle", {{tr("またがらない（敷地の全部がこの地区）"), {}},
                                                          {tr("またがる・敷地の過半がこの地区"), QStringLiteral("this")},
                                                          {tr("またがる・敷地の過半がもう一方"), QStringLiteral("other")}});
  auto* straddleOther = line(itemsGroup, "districtStraddleOther", tr("もう一方：区域外なら空のまま、別の地区ならその名前"));
  auto* straddleLine = line(itemsGroup, "districtStraddleLine", tr("境界線の点（mm、配置図に描く）：x,y; x,y …"));
  itemsForm->addRow(tr("区域・地区にまたがる敷地"), straddle);
  itemsForm->addRow(QString(), straddleOther);
  itemsForm->addRow(QString(), straddleLine);
  layout->addWidget(itemsGroup);

  // 建築協定
  auto* agreementGroup = new QGroupBox(tr("建築協定（確認の対象外。状況と知らせだけ）"), page);
  auto* agreementForm = new QFormLayout(agreementGroup);
  auto* aStatus = combo(agreementGroup, "agreementStatus", {{tr("確かめていない"), QStringLiteral("unchecked")}, {tr("区域外"), QStringLiteral("outside")},
                                                            {tr("区域内"), QStringLiteral("inside")}});
  auto* aName = line(agreementGroup, "agreementName", tr("協定名"));
  auto* aConsulted = combo(agreementGroup, "agreementConsulted", {{tr("未入力"), {}}, {tr("協議済"), QStringLiteral("done")},
                                                                  {tr("協議中"), QStringLiteral("in_progress")}});
  auto* aSource = line(agreementGroup, "agreementSource", tr("協定の区域図・運営委員会など"));
  agreementForm->addRow(tr("区域"), aStatus);
  agreementForm->addRow(tr("協定名"), aName);
  agreementForm->addRow(tr("協議の状況"), aConsulted);
  agreementForm->addRow(tr("出典"), aSource);
  layout->addWidget(agreementGroup);

  auto* result = new QLabel(page);
  result->setObjectName(QStringLiteral("districtResult"));
  result->setWordWrap(true);
  result->setTextInteractionFlags(Qt::TextSelectableByMouse);
  result->setStyleSheet(QStringLiteral("QLabel { background: palette(alternate-base); padding: 4px; }"));
  layout->addWidget(result);
  layout->addStretch(1);

  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Apply | QDialogButtonBox::Close, &dialog);
  buttons->button(QDialogButtonBox::Apply)->setText(tr("適用"));
  buttons->button(QDialogButtonBox::Apply)->setObjectName(QStringLiteral("districtApply"));
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  outer->addWidget(new QLabel(tr("「適用」で地区計画と建築協定をまとめて残します（Ctrl+Z で戻せます）。照合の行は確認申請図の工程 1・10 に出ます。"), &dialog));
  outer->addWidget(buttons);

  const auto showRows = [&] {
    QString t;
    const json all = json::parse(doc::districtPlanJson(modeler_.document()));
    for (const char* key : {"stage1_rows", "stage10_rows"})
      for (const json& r : all.at(key))
        t += (t.isEmpty() ? QString() : QStringLiteral("\n\n")) + q("【" + r.value("state", std::string()) + "】" + r.value("item", std::string()) +
                                                                     "\n" + r.value("details", std::string()));
    result->setText(withoutAiWords(t));
  };
  const auto enable = [&] {
    const bool inside = status->currentData().toString() == QLatin1String("inside");
    itemsGroup->setEnabled(inside);
    const bool any = status->currentData().toString() != QLatin1String("unchecked");
    for (QWidget* w : std::initializer_list<QWidget*>{name, subarea, ordinance, srcTitle, srcVersion, srcUrl, srcDate, srcNote}) w->setEnabled(any);
    const bool aIn = aStatus->currentData().toString() == QLatin1String("inside");
    aName->setEnabled(aIn);
    aConsulted->setEnabled(aIn);
    aSource->setEnabled(aStatus->currentData().toString() != QLatin1String("unchecked"));
    // Lane blankwalk5: 「区域外」 left some forty grey fields to look through: only those the answer asks for are shown.
    itemsGroup->setVisible(inside);
    const bool within = any && status->currentData().toString() != QLatin1String("outside");
    for (QWidget* w : std::initializer_list<QWidget*>{name, subarea, ordinance}) areaForm->setRowVisible(w, within);
    for (QWidget* w : std::initializer_list<QWidget*>{srcTitle, srcVersion, srcUrl, srcDate, srcNote}) areaForm->setRowVisible(w, any);
    for (QWidget* w : std::initializer_list<QWidget*>{aName, aConsulted}) agreementForm->setRowVisible(w, aIn);
    agreementForm->setRowVisible(aSource, aSource->isEnabled());
  };
  const auto load = [&] {
    const json all = json::parse(doc::districtPlanJson(modeler_.document()));
    const json d = all.value("district", json::object());
    select(status, d.value("status", std::string("unchecked")));
    name->setText(q(str(d, "name")));
    subarea->setText(q(str(d, "subarea")));
    ordinance->setText(q(str(d, "ordinance")));
    const json src = d.value("source", json::object());
    srcTitle->setText(q(str(src, "title")));
    srcVersion->setText(q(str(src, "version")));
    srcUrl->setText(q(str(src, "url")));
    srcDate->setText(q(str(src, "checked_on")));
    srcNote->setText(q(str(src, "note")));
    const json items = d.value("items", json::object());
    const auto mode = [&](QComboBox* box, const char* key) {
      if (!items.contains(key)) select(box, "");
      else if (items.at(key).is_string() && items.at(key) == "none") select(box, "none");
      else select(box, "set");
      return items.contains(key) && !items.at(key).is_string() ? items.at(key) : json();
    };
    const json use = mode(useMode, "use");
    useText->setPlainText(q(str(use, "text")));
    select(useVerdict, str(use, "verdict"));
    const json site = mode(siteMode, "min_site_area");
    siteM2->setValue(dbl(site, "m2"));
    sitePerUnit->setValue(dbl(site, "per_unit_m2"));
    siteUnits->setValue(static_cast<int>(dbl(site, "units")));
    const json wall = mode(wallMode, "wall_position");
    wallRoad->setValue(dbl(wall, "road_m"));
    wallNeighbor->setValue(dbl(wall, "neighbor_m"));
    const json ex = wall.is_object() ? wall.value("exceptions", json::array()) : json::array();
    const auto has = [&](const char* e) { return std::find(ex.begin(), ex.end(), json(e)) != ex.end(); };
    exCentre->setChecked(has("centerline_3m"));
    exStorage->setChecked(has("storage_2_3m_5m2"));
    exCarport->setChecked(has("carport_2_3m"));
    const json h = mode(heightMode, "max_height");
    heightAbs->setValue(dbl(h, "abs_m"));
    const json north = h.is_object() ? h.value("north", json::array()) : json::array();
    for (std::size_t i = 0; i < norths.size(); ++i) {
      const json n = i < north.size() ? north.at(i) : json();
      select(norths[i].when, n.is_null() ? "" : n.contains("eave_max_m") ? "eave_max" : n.contains("eave_over_m") ? "eave_over" : "always");
      norths[i].eave->setValue(n.is_null() ? 0 : dbl(n, n.contains("eave_max_m") ? "eave_max_m" : "eave_over_m"));
      norths[i].a->setValue(dbl(n, "a"));
      norths[i].b->setValue(dbl(n, "b_m"));
    }
    relief->setChecked(h.is_object() && h.value("north_ground_relief", false));
    mode(covMode, "max_coverage_pct");
    cov->setValue(items.contains("max_coverage_pct") && items.at("max_coverage_pct").is_number() ? items.at("max_coverage_pct").get<double>() : 0);
    mode(farMode, "max_far_pct");
    farBox->setValue(items.contains("max_far_pct") && items.at("max_far_pct").is_number() ? items.at("max_far_pct").get<double>() : 0);
    const json fence = mode(fenceMode, "fence");
    fenceRoadOnly->setChecked(fence.is_object() && fence.value("road_only", false));
    fenceText->setText(q(str(fence, "text")));
    greeningNone = items.contains("greening_min_pct") && items.at("greening_min_pct").is_string();
    greening->setValue(items.contains("greening_min_pct") && items.at("greening_min_pct").is_number() ? items.at("greening_min_pct").get<double>() : 0);
    designNone = items.contains("design_text") && items.at("design_text") == "none";
    design->setText(designNone ? QString() : q(str(items, "design_text")));
    QString lines;
    for (const json& n : d.value("notification_only", json::array()))
      lines += (lines.isEmpty() ? QString() : QStringLiteral("\n")) + q(str(n, "item") + "｜" + str(n, "text"));
    notices->setPlainText(lines);
    const json p = d.value("procedures", json::object());
    select(notification, str(p, "notification"));
    notificationMonth->setText(q(str(p, "notification_month")));
    {
      const json st = d.value("straddle", json::object());
      select(straddle, str(st, "majority"));
      const std::string other = str(st, "other");
      straddleOther->setText(other == "outside" ? QString() : q(other));
      QStringList points;
      for (const json& pt : st.value("line", json::array()))
        points << QStringLiteral("%1,%2").arg(pt[0].get<double>(), 0, 'g', 12).arg(pt[1].get<double>(), 0, 'g', 12);  // lane mcpaudit2: 6 digits moved it
      straddleLine->setText(points.join(QStringLiteral("; ")));
    }
    const json a = all.value("agreement", json::object());
    select(aStatus, a.value("status", std::string("unchecked")));
    aName->setText(q(str(a, "name")));
    select(aConsulted, str(a, "consulted"));
    aSource->setText(q(str(a.value("source", json::object()), "title")));
    enable();
    showRows();
  };
  const auto saved = [&] { return json::parse(doc::districtPlanJson(modeler_.document())); };
  const auto savedItem = [&](const char* key) {
    const json items = saved().value("district", json::object()).value("items", json::object());
    return items.contains(key) ? items.at(key) : json();
  };
  const auto gather = [&]() -> json {
    json d{{"status", s(status->currentData().toString())}};
    if (d["status"] != "unchecked") {
      for (const auto& [key, edit] : std::initializer_list<std::pair<const char*, QLineEdit*>>{{"name", name}, {"subarea", subarea}, {"ordinance", ordinance}})
        if (!edit->text().trimmed().isEmpty()) d[key] = s(edit->text());
      json src = json::object();
      for (const auto& [key, edit] : std::initializer_list<std::pair<const char*, QLineEdit*>>{
               {"title", srcTitle}, {"version", srcVersion}, {"url", srcUrl}, {"checked_on", srcDate}, {"note", srcNote}})
        if (!edit->text().trimmed().isEmpty()) src[key] = s(edit->text());
      if (!src.empty()) d["source"] = src;
    }
    if (d["status"] == "inside") {
      json items = json::object();
      const auto put = [&](QComboBox* box, const char* key, const std::function<json()>& value) {
        const QString m = box->currentData().toString();
        if (m == QLatin1String("none")) items[key] = "none";
        else if (m == QLatin1String("set")) items[key] = value();
      };
      put(useMode, "use", [&] { return json{{"text", s(useText->toPlainText())}, {"verdict", s(useVerdict->currentData().toString())}}; });
      put(siteMode, "min_site_area", [&] {
        json o{{"m2", siteM2->value()}};
        if (sitePerUnit->value() > 0) o["per_unit_m2"] = sitePerUnit->value();
        if (siteUnits->value() > 0) o["units"] = siteUnits->value();
        return o;
      });
      put(wallMode, "wall_position", [&] {
        json ex = json::array();
        if (exCentre->isChecked()) ex.push_back("centerline_3m");
        if (exStorage->isChecked()) ex.push_back("storage_2_3m_5m2");
        if (exCarport->isChecked()) ex.push_back("carport_2_3m");
        return json{{"road_m", wallRoad->value()}, {"neighbor_m", wallNeighbor->value()}, {"exceptions", ex}};
      });
      put(heightMode, "max_height", [&] {
        json o = json::object();
        if (heightAbs->value() > 0) o["abs_m"] = heightAbs->value();
        json north = json::array();
        for (const NorthRow& r : norths) {
          const QString w = r.when->currentData().toString();
          if (w.isEmpty()) continue;
          json n{{"a", r.a->value()}, {"b_m", r.b->value()}};
          if (w == QLatin1String("eave_max")) n["eave_max_m"] = r.eave->value();
          if (w == QLatin1String("eave_over")) n["eave_over_m"] = r.eave->value();
          north.push_back(n);
        }
        o["north"] = north;
        o["north_ground_relief"] = relief->isChecked();
        return o;
      });
      put(covMode, "max_coverage_pct", [&] { return json(cov->value()); });
      put(farMode, "max_far_pct", [&] { return json(farBox->value()); });
      put(fenceMode, "fence", [&] {
        json o{{"road_only", fenceRoadOnly->isChecked()}};
        const json was = savedItem("fence");  // lane mcpaudit2: false given through MCP stays
        o["open_required"] = was.is_object() ? was.value("open_required", true) : true;
        if (!fenceText->text().trimmed().isEmpty()) o["text"] = s(fenceText->text());
        return o;
      });
      if (greening->value() > 0) items["greening_min_pct"] = greening->value();  // lane mcpaudit2
      else if (greeningNone) items["greening_min_pct"] = "none";
      if (!design->text().trimmed().isEmpty()) items["design_text"] = s(design->text());
      else if (designNone) items["design_text"] = "none";
      d["items"] = items;
      json list = json::array();
      for (const QString& l : notices->toPlainText().split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        const int bar = l.indexOf(QStringLiteral("｜"));
        list.push_back({{"item", s(bar < 0 ? l : l.left(bar))}, {"text", s(bar < 0 ? QString() : l.mid(bar + 1))}});
      }
      if (!list.empty()) d["notification_only"] = list;
      json p{{"notification", s(notification->currentData().toString())}};
      if (!notificationMonth->text().trimmed().isEmpty()) p["notification_month"] = s(notificationMonth->text());
      d["procedures"] = p;
      if (!straddle->currentData().toString().isEmpty()) {
        json st{{"majority", s(straddle->currentData().toString())},
                {"other", straddleOther->text().trimmed().isEmpty() ? std::string("outside") : s(straddleOther->text())}};
        json points = json::array();
        for (const QString& pair : straddleLine->text().split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
          const QStringList xy = pair.split(QLatin1Char(','));
          bool okX = false, okY = false;
          const double x = xy.size() == 2 ? xy[0].trimmed().toDouble(&okX) : 0, y = xy.size() == 2 ? xy[1].trimmed().toDouble(&okY) : 0;
          if (!okX || !okY) throw std::runtime_error(tr("境界線の点「%1」が読めません。x,y の数を ; で区切って入れます（mm）").arg(pair.trimmed()).toStdString());  // lane mcpaudit2
          points.push_back({x, y});
        }
        if (points.size() == 1) throw std::runtime_error(tr("境界線は 2 点から引けます（x,y; x,y）").toStdString());
        if (points.size() >= 2) st["line"] = points;
        d["straddle"] = st;
      }
    }
    json a{{"status", s(aStatus->currentData().toString())}};
    if (a["status"] == "inside") {
      if (!aName->text().trimmed().isEmpty()) a["name"] = s(aName->text());
      a["consulted"] = s(aConsulted->currentData().toString());
    }
    if (a["status"] != "unchecked" && !aSource->text().trimmed().isEmpty()) a["source"] = {{"title", s(aSource->text())}};
    return kept::districtPlan(json{{"district", d}, {"agreement", a}}, saved(), norths.size());  // lane mcpaudit2: what has no field stays
  };
  connect(status, &QComboBox::currentIndexChanged, &dialog, [&] { enable(); });
  connect(aStatus, &QComboBox::currentIndexChanged, &dialog, [&] { enable(); });
  connect(buttons->button(QDialogButtonBox::Apply), &QPushButton::clicked, &dialog, [&] {
    json written;
    try {
      written = gather();
    } catch (const std::exception& e) {
      reportError(QString::fromUtf8(e.what()));
      return;
    }
    if (report(modeler_.setDistrictPlan(written.dump()))) {
      refreshPanels();
      setStatus(tr("地区計画・建築協定を残しました（Ctrl+Z で戻せます）"));
    }
    showRows();
  });
  load();

  QWidget* focus = part == QLatin1String("agreement") ? static_cast<QWidget*>(aStatus)
                   : part == QLatin1String("items")   ? static_cast<QWidget*>(useMode)
                                                      : static_cast<QWidget*>(status);
  QTimer::singleShot(0, &dialog, [scroll, focus] {
    scroll->ensureWidgetVisible(focus);
    focus->setFocus();
  });
  // Lane uxwalk1: 760 was less than the rows need, and the window opened scrolled to the side with 「の区域」 for 「地区計画の区域」.
  if (const int need = page->minimumSizeHint().width() + scroll->verticalScrollBar()->sizeHint().width() + 40; need > dialog.width())
    dialog.resize(need, dialog.height());
  QTimer::singleShot(0, &dialog, [scroll] { scroll->horizontalScrollBar()->setValue(0); });
  dialog.exec();
}

}  // namespace sbr::app
