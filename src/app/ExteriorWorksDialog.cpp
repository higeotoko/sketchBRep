// Lane exterior1 (docs/lanes/exterior1.md): the works outside the building (外構) on the screen. Draw their outlines and
// lines on the site with the ordinary tools, select them and open 敷地 > 外構を入れる: choose the kind and press
// 「選んだ線・輪郭から足す」; then its finish and sizes. Kept with Modeler::setExteriorWorks (one undo step); the AI does the
// same with set_exterior_works. 塀 and ます have windows of their own (their inputs are drawn on the 外構図 too).
#include "MainWindow.h"
#include "StatusGuide.h"  // lane uifix3: 「くわしく」
#include "NumberFields.h"
#include "ExteriorTool.h"  // lane exterior3
#include "LightTool.h"
#include "TableColumns.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QMenu>
#include <QToolBar>
#include <QToolButton>
#include <QTimer>
#include <QVBoxLayout>

#include <BRepTools.hxx>
#include <BRepTools_WireExplorer.hxx>
#include <BRep_Tool.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Edge.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Vertex.hxx>
#include <TopoDS_Wire.hxx>
#include <nlohmann/json.hpp>

#include "PropertiesPanel.h"
#include "sbr/doc/ExteriorDevices.h"
#include "sbr/doc/ExteriorWorks.h"

namespace sbr::app {
namespace {
using json = nlohmann::json;

QString pointsText(const json& points) {
  QStringList parts;
  for (const auto& p : points)
    parts << QStringLiteral("%1,%2").arg(p[0].get<double>(), 0, 'f', 0).arg(p[1].get<double>(), 0, 'f', 0);
  return parts.join(QStringLiteral("; "));
}
std::optional<json> parsePoints(const QString& text) {
  json out = json::array();
  for (const auto& part : text.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
    const auto xy = part.split(QLatin1Char(','));
    if (xy.size() != 2) return std::nullopt;
    bool okX = false, okY = false;
    const double x = xy[0].trimmed().toDouble(&okX), y = xy[1].trimmed().toDouble(&okY);
    if (!okX || !okY) return std::nullopt;
    out.push_back({x, y});
  }
  if (out.empty()) return std::nullopt;
  return out;
}
QString text(const std::string& s) { return QString::fromStdString(s); }
}  // namespace

void MainWindow::showExteriorWorksDialog() {
  const auto& doc = modeler_.document();
  const json given = json::parse(doc.settings().exteriorWorks, nullptr, false);
  auto rows = std::make_shared<std::vector<json>>();
  for (const auto& w : given.value("works", json::array())) rows->push_back(w);

  // The selected lines and outlines (world X, Y); an outline comes back to its first point. A flat face gives its outline.
  std::vector<json> picked;
  for (const auto& id : selection_) {
    const auto* object = doc.find(id);
    if (!object || object->shape.IsNull()) continue;
    const auto shape = doc.worldShape(*object);
    if (TopExp_Explorer(shape, TopAbs_SOLID).More()) continue;
    json points = json::array();
    const auto add = [&](const gp_Pnt& p) {
      if (!points.empty() && std::hypot(points.back()[0].get<double>() - p.X(), points.back()[1].get<double>() - p.Y()) < 1.0) return;
      points.push_back({std::round(p.X()), std::round(p.Y())});
    };
    const auto ends = [&](const TopoDS_Edge& edge) {
      TopoDS_Vertex first, last;
      TopExp::Vertices(edge, first, last, Standard_True);
      if (!first.IsNull()) add(BRep_Tool::Pnt(first));
      if (!last.IsNull()) add(BRep_Tool::Pnt(last));
    };
    TopoDS_Wire wire;
    if (TopExp_Explorer f(shape, TopAbs_FACE); f.More()) wire = BRepTools::OuterWire(TopoDS::Face(f.Current()));
    else if (TopExp_Explorer w(shape, TopAbs_WIRE); w.More()) wire = TopoDS::Wire(w.Current());
    if (!wire.IsNull())
      for (BRepTools_WireExplorer e(wire); e.More(); e.Next()) ends(e.Current());
    else
      for (TopExp_Explorer e(shape, TopAbs_EDGE); e.More(); e.Next()) ends(TopoDS::Edge(e.Current()));
    if (points.size() >= 2) picked.push_back(points);
  }

  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("exteriorWorksDialog"));
  dialog.setWindowTitle(tr("外構"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* lead = new DetailNote(tr("実施図の「外構図」「外構表」に出る物です。確認申請の図面は変わりません。"),
                             tr("上のツールバー「外構」の道具なら、敷地の上で直に置けます。ここでは、線や輪郭を描いて選んでから開いて足すことも、仕上げ・厚さをくわしく入れることもできます。\n塀・ます・擁壁・ポーチは、それぞれの入力から外構図に出ます（ここには入れません）。"));
  layout->addWidget(lead);
  auto* list = new QTableWidget(0, 5);
  list->setObjectName(QStringLiteral("exteriorList"));
  list->setHorizontalHeaderLabels({tr("符号"), tr("種類"), tr("状態"), tr("大きさ"), tr("仕上げ")});
  list->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
  list->horizontalHeader()->setStretchLastSection(true);
  list->verticalHeader()->setVisible(false);
  list->setSelectionBehavior(QAbstractItemView::SelectRows);
  list->setSelectionMode(QAbstractItemView::SingleSelection);
  list->setEditTriggers(QAbstractItemView::NoEditTriggers);
  fitColumnsToContents(list);
  layout->addWidget(list, 1);
  auto* listButtons = new QHBoxLayout;
  auto* addKind = new QComboBox;
  addKind->setObjectName(QStringLiteral("exteriorAddKind"));
  auto* fromLines = new QPushButton(tr("選んだ線・輪郭から足す"));
  fromLines->setObjectName(QStringLiteral("exteriorFromLines"));
  auto* removeRow = new QPushButton(tr("選んだ行を消す"));
  removeRow->setObjectName(QStringLiteral("exteriorRemove"));
  listButtons->addWidget(addKind);
  listButtons->addWidget(fromLines);
  listButtons->addWidget(removeRow);
  listButtons->addStretch();
  layout->addLayout(listButtons);

  auto* properties = new QGroupBox(tr("選んだ物"));
  auto* form = new QFormLayout(properties);
  const auto edit = [](const char* name) {
    auto* e = new QLineEdit;
    e->setObjectName(QString::fromLatin1(name));
    return e;
  };
  const auto size = [](const char* name, double max, const QString& unit) {
    auto* box = new NumberSpinBox(NumberSpinBox::Kind::Plain);
    box->setObjectName(QString::fromLatin1(name));
    box->setRange(0, max);
    box->setDecimals(0);
    box->setSingleStep(unit == QLatin1String(" mm") ? 10 : 1);
    box->setSuffix(unit);
    box->setSpecialValueText(tr("未入力"));
    return box;
  };
  auto* where = edit("exteriorPoints");
  auto* kind = new QComboBox;
  kind->setObjectName(QStringLiteral("exteriorKind"));
  for (const auto& [code, name] : doc::exteriorKinds()) {
    kind->addItem(text(name), text(code));
    addKind->addItem(text(name), text(code));
  }
  addKind->setCurrentIndex(addKind->findData(QStringLiteral("parking")));
  auto* status = new QComboBox;
  status->setObjectName(QStringLiteral("exteriorStatus"));
  for (const auto& [code, name] : std::vector<std::pair<const char*, QString>>{{"new", tr("新設")}, {"existing", tr("既存")}, {"remove", tr("撤去")}})
    status->addItem(name, QString::fromLatin1(code));
  auto* finish = edit("exteriorFinish");
  finish->setPlaceholderText(tr("例：土間コンクリート 刷毛引き、洗い出し平板、樹種"));
  auto* height = size("exteriorHeight", 30000, QStringLiteral(" mm"));
  auto* thickness = size("exteriorThickness", 2000, QStringLiteral(" mm"));
  // Lane detailrest2: a 門柱's footing and bars, for the 塀・門の断面図.
  const std::vector<std::tuple<const char*, NumberSpinBox*, QString>> postSizes{
      {"footing_width_mm", size("exteriorFootingWidth", 5000, QStringLiteral(" mm")), tr("基礎の幅")},
      {"footing_depth_mm", size("exteriorFootingDepth", 5000, QStringLiteral(" mm")), tr("基礎の丈")},
      {"embedment_mm", size("exteriorEmbedment", 5000, QStringLiteral(" mm")), tr("基礎の根入れの深さ")},
      {"bar_diameter_mm", size("exteriorBarDiameter", 100, QStringLiteral(" mm")), tr("鉄筋の径")},
      {"bar_spacing_mm", size("exteriorBarSpacing", 5000, QStringLiteral(" mm")), tr("鉄筋の間隔")}};
  // Lane exterior3: a paved surface's layers, its edge and joints, for the 舗装の断面図; an 犬走り along its line.
  const std::vector<std::tuple<const char*, QLineEdit*, QString>> layerWords{
      {"bed", edit("exteriorBed"), tr("下地（敷砂・モルタルなど）")}, {"base", edit("exteriorBase"), tr("砕石")},
      {"curb", edit("exteriorCurb"), tr("縁石")}, {"joint", edit("exteriorJoint"), tr("目地")}};
  const std::vector<std::tuple<const char*, NumberSpinBox*, QString>> layerSizes{
      {"bed_mm", size("exteriorBedThickness", 2000, QStringLiteral(" mm")), tr("下地の厚さ")},
      {"base_mm", size("exteriorBaseThickness", 2000, QStringLiteral(" mm")), tr("砕石の厚さ")},
      {"curb_width_mm", size("exteriorCurbWidth", 1000, QStringLiteral(" mm")), tr("縁石の幅")},
      {"curb_height_mm", size("exteriorCurbHeight", 1000, QStringLiteral(" mm")), tr("縁石の丈")},
      {"joint_width_mm", size("exteriorJointWidth", 500, QStringLiteral(" mm")), tr("目地の幅")},
      {"joint_spacing_mm", size("exteriorJointSpacing", 30000, QStringLiteral(" mm")), tr("目地の間隔")}};
  auto* spread = size("exteriorSpread", 30000, QStringLiteral(" mm"));
  auto* cars = size("exteriorCars", 100, tr(" 台"));
  auto* slope = edit("exteriorSlope");
  slope->setPlaceholderText(tr("例：2%、1/50"));
  auto* fall = edit("exteriorFall");
  fall->setPlaceholderText(tr("高い側 x,y; 低い側 x,y"));
  auto* fallFromLine = new QPushButton(tr("選んだ線から"));
  fallFromLine->setObjectName(QStringLiteral("exteriorFallFromLine"));
  auto* fallRow = new QHBoxLayout;
  fallRow->addWidget(fall, 1);
  fallRow->addWidget(fallFromLine);
  auto* name = edit("exteriorName");
  auto* note = edit("exteriorNote");
  form->addRow(tr("種類"), kind);
  form->addRow(tr("状態"), status);
  form->addRow(tr("位置（x,y; x,y …）"), where);
  form->addRow(tr("仕上げ・材料・樹種"), finish);
  form->addRow(tr("高さ"), height);
  form->addRow(tr("厚さ（舗装は表層）"), thickness);
  for (const auto& [key, box, label] : layerWords) form->addRow(label, box);
  for (const auto& [key, box, label] : layerSizes) form->addRow(label, box);
  for (const auto& [key, box, label] : postSizes) form->addRow(label, box);
  form->addRow(tr("葉張り（枝の広がりの径）"), spread);
  form->addRow(tr("台数"), cars);
  form->addRow(tr("勾配"), slope);
  form->addRow(tr("水の流れる向き"), fallRow);
  form->addRow(tr("名前"), name);
  form->addRow(tr("備考"), note);
  auto* scroll = new QScrollArea;
  scroll->setWidgetResizable(true);
  scroll->setWidget(properties);

  // The planned heights.
  auto* heightsBox = new QGroupBox(tr("高さ（図面の ±0 から）"));
  auto* heightsLayout = new QVBoxLayout(heightsBox);
  auto* heights = new QTableWidget(0, 5);
  heights->setObjectName(QStringLiteral("exteriorHeights"));
  heights->setHorizontalHeaderLabels({tr("X (mm)"), tr("Y (mm)"), tr("高さ (mm)"), tr("現況"), tr("名前")});
  heights->verticalHeader()->setVisible(false);
  heights->horizontalHeader()->setStretchLastSection(true);
  fitColumnsToContents(heights);
  heightsLayout->addWidget(heights);
  auto* heightButtons = new QHBoxLayout;
  auto* heightAdd = new QPushButton(tr("行を足す"));
  heightAdd->setObjectName(QStringLiteral("exteriorHeightAdd"));
  auto* heightFromLines = new QPushButton(tr("選んだ線の点から足す"));
  heightFromLines->setObjectName(QStringLiteral("exteriorHeightFromLines"));
  auto* heightRemove = new QPushButton(tr("行を消す"));
  heightRemove->setObjectName(QStringLiteral("exteriorHeightRemove"));
  for (QPushButton* b : {heightAdd, heightFromLines, heightRemove}) heightButtons->addWidget(b);
  // Lane exterior3: the fall between two of them (each with its nearest is on the drawing's table anyhow).
  auto slopes = std::make_shared<json>(given.value("slopes", json::array()));
  auto* slopeAdd = new QPushButton(tr("選んだ 2 行の勾配を表に"));
  slopeAdd->setObjectName(QStringLiteral("exteriorSlopeAdd"));
  slopeAdd->setToolTip(tr("近い点どうしの勾配は、入れなくても表に出ます。離れた 2 点の勾配も出したい時に、2 行を選んで押します"));
  heightButtons->addWidget(slopeAdd);
  heightButtons->addStretch();
  heightsLayout->addLayout(heightButtons);
  const auto addHeight = [=](double x, double y, const QString& h, bool existing, const QString& words) {
    const int at = heights->rowCount();
    heights->insertRow(at);
    heights->setItem(at, 0, new QTableWidgetItem(QString::number(x, 'f', 0)));
    heights->setItem(at, 1, new QTableWidgetItem(QString::number(y, 'f', 0)));
    heights->setItem(at, 2, new QTableWidgetItem(h));
    auto* check = new QTableWidgetItem;
    check->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    check->setCheckState(existing ? Qt::Checked : Qt::Unchecked);
    heights->setItem(at, 3, check);
    heights->setItem(at, 4, new QTableWidgetItem(words));
  };
  for (const auto& h : given.value("heights", json::array()))
    addHeight(h["at"][0].get<double>(), h["at"][1].get<double>(), QString::number(h["height_mm"].get<double>()), h.value("existing", false),
              text(h.value("name", std::string())));
  auto* middle = new QHBoxLayout;
  middle->addWidget(scroll, 3);
  middle->addWidget(heightsBox, 2);
  layout->addLayout(middle, 2);

  auto* noneBox = new QGroupBox(tr("無いと確かめた物（外構図に「なし」と出ます。入れず、ここも選ばない物は「未入力」と出ます）"));
  auto* noneLayout = new QHBoxLayout(noneBox);
  std::vector<std::pair<std::string, QCheckBox*>> none;
  const json noneGiven = given.value("none", json::array());
  for (const auto& [code, label] : doc::exteriorKinds()) {
    if (doc::exteriorKindOnlyWhenPlanned(code)) continue;  // lane exterior3: not asked for
    auto* box = new QCheckBox(text(label));
    box->setObjectName(QStringLiteral("exteriorNone_") + text(code));
    box->setChecked(std::find(noneGiven.begin(), noneGiven.end(), json(code)) != noneGiven.end());
    noneLayout->addWidget(box);
    none.push_back({code, box});
  }
  layout->addWidget(noneBox);
  auto* source = edit("exteriorSource");
  source->setText(text(given.value("source", std::string())));
  source->setPlaceholderText(tr("外構の打合せ図など（任意）"));
  auto* bottom = new QFormLayout;
  bottom->addRow(tr("確認資料"), source);
  layout->addLayout(bottom);
  auto* message = new QLabel;
  message->setObjectName(QStringLiteral("exteriorMessage"));
  message->setWordWrap(true);
  layout->addWidget(message);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("外構を決める"));
  layout->addWidget(buttons);

  // The list, by the marks the drawing gives; a row that is not right yet says what is wrong in place of its size.
  const auto refresh = [=] {
    std::string all = json{{"works", *rows}}.dump();
    const auto marks = doc::exteriorMarks(doc::exteriorWorksFromJson(all));
    for (int at = 0; at < list->rowCount() && at < static_cast<int>(rows->size()); ++at) {
      const json& r = (*rows)[static_cast<std::size_t>(at)];
      const auto one = doc::normalizeExteriorWorks(json{{"works", json::array({r})}}.dump());
      QString size;
      if (one) {
        size = text(doc::exteriorSizeText(doc::exteriorWorksFromJson(*one).works.front()));
      } else {
        size = text(one.error());
        if (const auto colon = size.indexOf(QStringLiteral("：")); colon >= 0) size = size.mid(colon + 1);  // the row is this one
      }
      const std::string s = r.value("status", std::string("new"));
      const QStringList cells{static_cast<std::size_t>(at) < marks.size() ? text(marks[static_cast<std::size_t>(at)]) : QString::number(at + 1),
                              text(doc::exteriorKindName(r.value("kind", std::string()))),
                              s == "existing" ? tr("既存") : s == "remove" ? tr("撤去") : tr("新設"), size,
                              r.contains("finish") ? text(r["finish"].get<std::string>()) : tr("未入力")};
      for (int c = 0; c < cells.size(); ++c) {
        if (!list->item(at, c)) list->setItem(at, c, new QTableWidgetItem);
        list->item(at, c)->setText(cells[c]);
      }
    }
  };
  const auto fillList = [=](int select) {
    QSignalBlocker block(list);
    list->setRowCount(0);
    list->setRowCount(static_cast<int>(rows->size()));
    refresh();
    if (select >= 0 && select < list->rowCount()) list->setCurrentCell(select, 0);
  };
  auto loading = std::make_shared<bool>(false);
  const auto enableFields = [=] {
    const std::string k = kind->currentData().toString().toStdString();
    const bool area = doc::exteriorKindIsArea(k);
    const bool stands = doc::exteriorKindIsStructure(k), paved = doc::exteriorKindIsPaved(k);  // lane exterior3
    height->setEnabled(!area || stands);
    thickness->setEnabled(k == "gate_post" || paved);
    for (const auto& [key, box, label] : layerWords) form->setRowVisible(box, paved), box->setEnabled(paved);
    for (const auto& [key, box, label] : layerSizes) form->setRowVisible(box, paved), box->setEnabled(paved);
    spread->setEnabled(k == "tree");
    for (const auto& [key, box, label] : postSizes) form->setRowVisible(box, k == "gate_post"), box->setEnabled(k == "gate_post");
    cars->setEnabled(k == "parking" || k == "carport");
    for (QWidget* w : std::vector<QWidget*>{slope, fall, fallFromLine}) w->setEnabled(area && !stands);
  };
  const auto load = [=](int at) {
    *loading = true;
    const bool has = at >= 0 && at < static_cast<int>(rows->size());
    properties->setEnabled(has);
    const json r = has ? (*rows)[static_cast<std::size_t>(at)] : json::object();
    const auto words = [&](const char* key) { return text(r.value(key, std::string())); };
    kind->setCurrentIndex(std::max(0, kind->findData(words("kind"))));
    status->setCurrentIndex(std::max(0, status->findData(words("status"))));
    where->setText(pointsText(r.value("points", json::array())));
    finish->setText(words("finish"));
    height->setValue(r.value("height_mm", 0.0));
    thickness->setValue(r.value("thickness_mm", 0.0));
    spread->setValue(r.value("spread_mm", 0.0));
    for (const auto& [key, box, label] : postSizes) box->setValue(r.value(key, 0.0));
    for (const auto& [key, box, label] : layerSizes) box->setValue(r.value(key, 0.0));
    for (const auto& [key, box, label] : layerWords) box->setText(words(key));
    cars->setValue(r.value("cars", 0.0));
    slope->setText(words("slope"));
    fall->setText(pointsText(r.value("fall", json::array())));
    name->setText(words("name"));
    note->setText(words("note"));
    enableFields();
    *loading = false;
  };
  const auto store = [=] {
    if (*loading) return;
    enableFields();
    const int at = list->currentRow();
    if (at < 0 || at >= static_cast<int>(rows->size())) return;
    json& kept = (*rows)[static_cast<std::size_t>(at)];
    json r{{"kind", kind->currentData().toString().toStdString()}, {"status", status->currentData().toString().toStdString()}};
    const auto points = parsePoints(where->text());
    r["points"] = points ? *points : kept.value("points", json::array());
    for (const auto& [key, box] : std::vector<std::pair<const char*, QDoubleSpinBox*>>{
             {"height_mm", height}, {"thickness_mm", thickness}, {"spread_mm", spread}, {"cars", cars}})
      if (box->isEnabled() && box->value() > 0) r[key] = box->value();
    for (const auto& [key, box, label] : postSizes)
      if (box->isEnabled() && box->value() > 0) r[key] = box->value();
    for (const auto& [key, box, label] : layerSizes)
      if (box->isEnabled() && box->value() > 0) r[key] = box->value();
    for (const auto& [key, box, label] : layerWords)
      if (box->isEnabled() && !box->text().trimmed().isEmpty()) r[key] = box->text().trimmed().toStdString();
    for (const auto& [key, field] : std::vector<std::pair<const char*, QLineEdit*>>{{"finish", finish}, {"slope", slope}, {"name", name}, {"note", note}})
      if (field->isEnabled() && !field->text().trimmed().isEmpty()) r[key] = field->text().trimmed().toStdString();
    if (fall->isEnabled())
      if (const auto f = parsePoints(fall->text())) r["fall"] = *f;
    kept = r;
    refresh();
  };
  connect(list, &QTableWidget::currentCellChanged, &dialog, [=](int row) { load(row); });
  for (QLineEdit* e : {where, finish, slope, fall, name, note}) connect(e, &QLineEdit::textEdited, &dialog, store);
  for (QComboBox* box : {kind, status}) connect(box, qOverload<int>(&QComboBox::currentIndexChanged), &dialog, store);
  for (QDoubleSpinBox* box : std::vector<QDoubleSpinBox*>{height, thickness, spread, cars})
    connect(box, qOverload<double>(&QDoubleSpinBox::valueChanged), &dialog, store);
  for (const auto& [key, box, label] : postSizes) connect(box, qOverload<double>(&QDoubleSpinBox::valueChanged), &dialog, store);
  for (const auto& [key, box, label] : layerSizes) connect(box, qOverload<double>(&QDoubleSpinBox::valueChanged), &dialog, store);
  for (const auto& [key, box, label] : layerWords) connect(box, &QLineEdit::textEdited, &dialog, store);
  const QString noLines = tr("先に敷地に線や輪郭を描き、選んでから開きます（今は選ばれていません）。");
  connect(fromLines, &QPushButton::clicked, &dialog, [=, &picked] {
    if (picked.empty()) {
      message->setText(noLines);
      return;
    }
    const std::string k = addKind->currentData().toString().toStdString();
    const auto first = rows->size();
    for (const json& line : picked) {
      json points = line;
      // An outline's last point is its first again: kept only where a line may be an outline too (門柱).
      if (points.size() > 3 && points.front() == points.back() && k != "gate_post") points.erase(points.size() - 1);
      const bool known = std::any_of(rows->begin(), rows->end(), [&](const json& r) { return r.value("points", json()) == points && r.value("kind", std::string()) == k; });
      if (!known) rows->push_back({{"kind", k}, {"status", "new"}, {"points", points}});
    }
    fillList(first < rows->size() ? static_cast<int>(first) : list->currentRow());
    load(list->currentRow());
    message->setText(first < rows->size() ? tr("%1 を %2 つ足しました。仕上げと大きさを入れます。").arg(addKind->currentText()).arg(rows->size() - first)
                                          : tr("同じ物がもう入っています。"));
  });
  connect(fallFromLine, &QPushButton::clicked, &dialog, [=, &picked] {
    for (const json& line : picked)
      if (line.size() == 2) {
        fall->setText(pointsText(line));
        store();
        return;
      }
    message->setText(tr("水の流れる向きは、高い側から低い側へ 2 点の線を描き、選んでから開きます。"));
  });
  connect(removeRow, &QPushButton::clicked, &dialog, [=] {
    const int at = list->currentRow();
    if (at < 0 || at >= static_cast<int>(rows->size())) return;
    rows->erase(rows->begin() + at);
    fillList(std::min(at, static_cast<int>(rows->size()) - 1));
    load(list->currentRow());
  });
  connect(heightAdd, &QPushButton::clicked, &dialog, [=] { addHeight(0, 0, QString(), false, QString()); });
  connect(heightFromLines, &QPushButton::clicked, &dialog, [=, &picked] {
    if (picked.empty()) message->setText(noLines);
    for (const json& line : picked)
      for (std::size_t i = 0; i < line.size(); ++i)
        if (i == 0 || line[i] != line[0]) addHeight(line[i][0].get<double>(), line[i][1].get<double>(), QString(), false, QString());
  });
  connect(slopeAdd, &QPushButton::clicked, &dialog, [=] {  // lane exterior3
    std::vector<int> at;
    for (const auto& range : heights->selectedRanges())
      for (int r = range.topRow(); r <= range.bottomRow(); ++r)
        if (std::find(at.begin(), at.end(), r) == at.end()) at.push_back(r);
    if (at.size() != 2) return message->setText(tr("高さの表で 2 行を選んでから押します（Ctrl を押しながらクリック）。"));
    const auto place = [&](int r) { return json{heights->item(r, 0)->text().toDouble(), heights->item(r, 1)->text().toDouble()}; };
    slopes->push_back({{"from", place(at[0])}, {"to", place(at[1])}});
    message->setText(tr("%1 行目と %2 行目の間の勾配を、地面の高さと勾配の表に出します。").arg(at[0] + 1).arg(at[1] + 1));
  });
  connect(heightRemove, &QPushButton::clicked, &dialog, [=] {
    if (heights->currentRow() >= 0) heights->removeRow(heights->currentRow());
  });
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
    json out = json::object();
    if (!rows->empty()) out["works"] = *rows;
    for (int i = 0; i < heights->rowCount(); ++i) {
      bool okX = false, okY = false, okH = false;
      const double x = heights->item(i, 0)->text().toDouble(&okX), y = heights->item(i, 1)->text().toDouble(&okY),
                   h = heights->item(i, 2)->text().toDouble(&okH);
      if (!okX || !okY || !okH) {
        message->setText(tr("高さの %1 行目の X・Y・高さを数で入れます（使わない行は消します）。").arg(i + 1));
        return;
      }
      json row{{"at", {x, y}}, {"height_mm", h}};
      if (heights->item(i, 3)->checkState() == Qt::Checked) row["existing"] = true;
      if (!heights->item(i, 4)->text().trimmed().isEmpty()) row["name"] = heights->item(i, 4)->text().trimmed().toStdString();
      out["heights"].push_back(std::move(row));
    }
    for (const json& s : *slopes) {  // lane exterior3: kept while both its heights are
      const auto there = [&](const json& p) {
        for (const json& h : out.value("heights", json::array()))
          if (std::hypot(h["at"][0].get<double>() - p[0].get<double>(), h["at"][1].get<double>() - p[1].get<double>()) <= 10.0) return true;
        return false;
      };
      if (there(s["from"]) && there(s["to"])) out["slopes"].push_back(s);
    }
    for (const auto& [code, box] : none)
      if (box->isChecked()) out["none"].push_back(code);
    for (const json& code : noneGiven) {  // lane codereview16: checked by the AI's command, no box here: kept while there is none
      if (!doc::exteriorKindOnlyWhenPlanned(code.get<std::string>())) continue;
      const json works = out.value("works", json::array());
      if (std::none_of(works.begin(), works.end(), [&](const json& w) { return w.value("kind", std::string()) == code; })) out["none"].push_back(code);
    }
    if (!source->text().trimmed().isEmpty()) out["source"] = source->text().trimmed().toStdString();
    if (const auto done = modeler_.setExteriorWorks(out.dump()); !done) {
      message->setText(text(done.message()));
      return;
    }
    dialog.accept();
  });

  fillList(rows->empty() ? -1 : 0);
  load(list->currentRow());
  // Lane uxreview2: opened with nothing selected, the way in is said at once, with a button that goes there.
  bool draw = false;
  if (picked.empty()) {
    auto* toDraw = new QPushButton(tr("閉じて、敷地に線を描く"));
    toDraw->setObjectName(QStringLiteral("exteriorDraw"));
    toDraw->setAutoDefault(false);
    toDraw->setToolTip(tr("ここまでの入力を入れて閉じ、線の道具にします。描いた線を選んでもう一度開くと「選んだ線・輪郭から足す」で入ります"));
    listButtons->insertWidget(2, toDraw);
    connect(toDraw, &QPushButton::clicked, &dialog, [&] {
      draw = true;
      buttons->button(QDialogButtonBox::Ok)->click();
      if (dialog.isVisible()) draw = false;  // refused: said on the window
    });
    message->setText(noLines);
  }
  if (!picked.empty()) message->setText(tr("選んだ線・輪郭 %1 本：種類を選んで「選んだ線・輪郭から足す」を押します。").arg(picked.size()));
  dialog.resize(980, 780);
  const int answer = dialog.exec();
  if (draw) {
    activateTool(ToolId::Line);
    setStatus(tr("敷地に外構の線か閉じた輪郭を描き、選んでから 申請 › 敷地・配置図 › 外構を入れる を開きます"));
    return;
  }
  if (answer == QDialog::Accepted) setStatus(tr("外構を入れました（Ctrl+Z で戻せます）。実施図の外構図に出ます"));
  else setStatus(tr("外構の画面を閉じました（外構は変えていません）"));
}

// Lane exterior3: the 外構 menu of the toolbar: what is put on the site with the ExteriorTool, the lights and the devices.
void MainWindow::addExteriorToolbarButton(QToolBar* bar) {
  auto* button = new QToolButton(bar);
  button->setObjectName(QStringLiteral("architectureExterior"));
  button->setText(tr("外構"));
  button->setToolButtonStyle(Qt::ToolButtonTextOnly);
  button->setPopupMode(QToolButton::InstantPopup);
  button->setToolTip(tr("外構：駐車場・アプローチ・門・木・門灯・ポスト・地面の高さなどを、敷地の上で直に置きます（実施図の外構図に出ます。申請図には機器・カーポートなどは出ません）"));
  auto* menu = new QMenu(button);
  menu->setObjectName(QStringLiteral("exteriorMenu"));
  const auto own = [this, menu](const std::string& item, const QString& label) {
    menu->addAction(label, this, [this, item] {
      exteriorTool_->setItem(item);
      activateTool(ToolId::Exterior);
    })->setObjectName(QStringLiteral("exteriorItem_") + QString::fromStdString(item));
  };
  menu->addSection(tr("地面・舗装（ドラッグ）"));
  for (const char* kind : {"parking", "approach", "paving", "apron", "planting"}) own(kind, text(doc::exteriorKindName(kind)));
  own("height", tr("地面の高さ（クリックして数字）"));
  menu->addSection(tr("門・木・建つ物"));
  for (const char* kind : {"gate", "gate_post", "tree", "carport", "cycle_shed", "shed"}) own(kind, text(doc::exteriorKindName(kind)));
  menu->addSection(tr("外の設備（クリック）"));
  for (const doc::SiteDeviceKind& k : doc::siteDeviceKinds()) own(k.key, text(k.label));
  menu->addAction(tr("屋外水栓"), this, [this] { chooseDevice("outdoor_tap"); })->setObjectName(QStringLiteral("exteriorItem_outdoor_tap"));
  const auto light = [this, menu](const std::string& kind, const QString& label) {
    menu->addAction(label, this, [this, kind] {
      lightTool_->setKind(kind);
      activateTool(ToolId::Light);
    })->setObjectName(QStringLiteral("exteriorItem_") + QString::fromStdString(kind));
  };
  for (const doc::LightDeviceKind& k : doc::lightDeviceKinds())
    if (k.place == "site" || k.key == "intercom_door") light(k.key, text(k.label));
  menu->addSeparator();
  menu->addAction(tr("一覧・くわしく（仕上げ・厚さ・勾配）..."), this, &MainWindow::showExteriorWorksDialog)->setObjectName(QStringLiteral("exteriorListAction"));
  button->setMenu(menu);
  bar->addWidget(button);
  connect(panel_, &PropertiesPanel::siteDeviceProductEdited, this, [this](const doc::ObjectId& id, const QString& product) {
    QTimer::singleShot(0, this, [this, id, product] {
      doc::SiteDeviceInput in;
      in.product = product.toStdString();
      if (const Status s = doc::changeSiteDevice(modeler_, id, in); !s) reportError(tr("変えられません: %1").arg(text(s.message())));
      else setStatus(tr("品番を変えました（Ctrl+Z で戻せます）"));
      refreshPanels();
    });
  });
}

}  // namespace sbr::app
