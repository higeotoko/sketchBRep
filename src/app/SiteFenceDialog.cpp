// docs/lanes/fence.md: the site's fences (塀) on the screen. Draw a line (or lines) on the site with the line tool, select
// them and open 申請 > 敷地・配置図 > 塀を描く (or the 塀 row of stage 1): each selected line becomes a new fence. Pick a fence in the list
// and choose its structure, status and heights (and, for a block fence, thickness, buttresses, bars and footing) below;
// the comparison with 令第62条の8 / 令第61条 shows as the values are typed. Kept with Modeler::setSiteFences (one undo
// step); the AI does the same with set_site_fences.
#include "NumberFields.h"  // lane persona1b (G-06)
#include "StatusGuide.h"  // lane uifix3: 「くわしく」
#include "MainWindow.h"
#include "TableColumns.h"

#include <cmath>
#include <memory>
#include <optional>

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
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QVBoxLayout>

#include <BRepTools_WireExplorer.hxx>
#include <BRep_Tool.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Edge.hxx>
#include <TopoDS_Vertex.hxx>
#include <TopoDS_Wire.hxx>
#include <nlohmann/json.hpp>

#include "sbr/doc/SiteFence.h"

namespace sbr::app {
namespace {
using json = nlohmann::json;

QString pointsText(const json& points) {
  QStringList parts;
  for (const auto& p : points)
    parts << QStringLiteral("%1,%2").arg(p[0].get<double>(), 0, 'f', 0).arg(p[1].get<double>(), 0, 'f', 0);
  return parts.join(QStringLiteral("; "));
}
// The list's cell (lane handfix): the length first, so a fence can be told apart without reading coordinates.
QString fenceListText(const json& points) {
  double length = 0.0;
  for (std::size_t i = 1; i < points.size(); ++i)
    length += std::hypot(points[i][0].get<double>() - points[i - 1][0].get<double>(), points[i][1].get<double>() - points[i - 1][1].get<double>());
  return QObject::tr("長さ %1 m（%2 点）  %3").arg(length / 1000.0, 0, 'f', 2).arg(points.size()).arg(pointsText(points));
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
  if (out.size() < 2) return std::nullopt;
  return out;
}
}  // namespace

void MainWindow::showSiteFenceDialog(const std::vector<std::vector<std::pair<double, double>>>& drawn) {
  const auto& doc = modeler_.document();
  const json given = json::parse(doc.settings().siteFences, nullptr, false);
  auto rows = std::make_shared<std::vector<json>>();
  for (const auto& f : given.value("fences", json::array())) rows->push_back(f);

  // The selected lines' points (world X, Y), one list per selected object, in the order of its edges. Lane smallfix6:
  // or the line just drawn with the 塀 tool (FenceTool.h), in place of the selection.
  std::vector<json> picked;
  for (const auto& line : drawn) {
    json points = json::array();
    for (const auto& [x, y] : line) points.push_back({std::round(x), std::round(y)});
    if (points.size() >= 2) picked.push_back(points);
  }
  for (const auto& id : drawn.empty() ? selection_ : decltype(selection_){}) {
    const auto* object = doc.find(id);
    if (!object || object->shape.IsNull()) continue;
    json points = json::array();
    const auto add = [&](const gp_Pnt& p) {
      if (!points.empty() && std::hypot(points.back()[0].get<double>() - p.X(), points.back()[1].get<double>() - p.Y()) < 1.0)
        return;
      points.push_back({std::round(p.X()), std::round(p.Y())});
    };
    const auto shape = doc.worldShape(*object);
    const auto edgeEnds = [&](const TopoDS_Edge& edge) {
      TopoDS_Vertex first, last;
      TopExp::Vertices(edge, first, last, Standard_True);
      if (!first.IsNull()) add(BRep_Tool::Pnt(first));
      if (!last.IsNull()) add(BRep_Tool::Pnt(last));
    };
    // lines only (a solid or a face is not a fence's line)
    if (TopExp_Explorer(shape, TopAbs_FACE).More()) continue;
    bool wire = false;
    for (TopExp_Explorer w(shape, TopAbs_WIRE); w.More() && !wire; w.Next()) {
      for (BRepTools_WireExplorer e(TopoDS::Wire(w.Current())); e.More(); e.Next()) edgeEnds(e.Current());
      wire = true;
    }
    if (!wire)
      for (TopExp_Explorer e(shape, TopAbs_EDGE); e.More(); e.Next()) edgeEnds(TopoDS::Edge(e.Current()));
    if (points.size() >= 2) picked.push_back(points);
  }
  const auto newFence = [](const json& points) {
    return json{{"points", points}, {"structure", "reinforced_cb"}, {"status", "new"}};
  };
  int fromSelection = 0;
  for (const auto& line : picked) {
    bool known = false;
    for (const auto& r : *rows) known = known || r.value("points", json()) == line;
    if (!known) {
      rows->push_back(newFence(line));
      ++fromSelection;
    }
  }

  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("siteFenceDialog"));
  dialog.setWindowTitle(tr("塀"));
  auto* layout = new QVBoxLayout(&dialog);
  layout->addWidget(new DetailNote(tr("照合は令第62条の8・令第61条の値との照らし合わせで、構造の安全の判定ではありません。"),
                             tr("「塀」の道具で敷地をクリックして描くか、線を描いて選び「選んだ線から足す」で塀にします。一覧で塀を選び、下で構造・高さなどを選びます。\n高さは塀の足元の低い側の地盤から（擁壁の上は擁壁の天端から）測ります。")));
  auto* list = new QTableWidget(0, 4);
  list->setObjectName(QStringLiteral("siteFenceList"));
  list->setHorizontalHeaderLabels({tr("長さ・位置（x,y; x,y …）"), tr("構造"), tr("状態"), tr("照合")});
  list->horizontalHeader()->setStretchLastSection(true);
  list->verticalHeader()->setVisible(false);
  list->setSelectionBehavior(QAbstractItemView::SelectRows);
  list->setSelectionMode(QAbstractItemView::SingleSelection);
  list->setEditTriggers(QAbstractItemView::NoEditTriggers);
  fitColumnsToContents(list);
  layout->addWidget(list);
  auto* listButtons = new QHBoxLayout;
  auto* fromLines = new QPushButton(tr("選んだ線から足す"));
  fromLines->setObjectName(QStringLiteral("siteFenceFromLines"));
  auto* removeRow = new QPushButton(tr("選んだ塀を消す"));
  removeRow->setObjectName(QStringLiteral("siteFenceRemove"));
  listButtons->addWidget(fromLines);
  listButtons->addWidget(removeRow);
  listButtons->addStretch();
  layout->addLayout(listButtons);

  // The chosen fence's properties.
  auto* properties = new QGroupBox(tr("選んだ塀"));
  auto* form = new QFormLayout(properties);
  auto* where = new QLineEdit;
  where->setObjectName(QStringLiteral("siteFencePoints"));
  auto* structure = new QComboBox;
  structure->setObjectName(QStringLiteral("siteFenceStructure"));
  for (const auto& [code, name] : std::vector<std::pair<const char*, QString>>{
           {"reinforced_cb", tr("補強コンクリートブロック造")}, {"masonry", tr("組積造（補強なしのブロック・れんが・石）")},
           {"fence", tr("フェンスだけ")}, {"cb_fence", tr("補強CB造＋フェンス")}})
    structure->addItem(name, QString::fromLatin1(code));
  auto* status = new QComboBox;
  status->setObjectName(QStringLiteral("siteFenceStatus"));
  for (const auto& [code, name] : std::vector<std::pair<const char*, QString>>{
           {"new", tr("新設")}, {"existing", tr("既存（照合しない）")}, {"remove", tr("撤去")}})
    status->addItem(name, QString::fromLatin1(code));
  auto* baseExisting = new QCheckBox(tr("CB の部分は既存（上のフェンスだけ新設）"));
  baseExisting->setObjectName(QStringLiteral("siteFenceBaseExisting"));
  const auto size = [](const char* name, double max) {
    auto* box = new NumberSpinBox(NumberSpinBox::Kind::Plain);
    box->setObjectName(QString::fromLatin1(name));
    box->setRange(0, max);
    box->setDecimals(0);
    box->setSingleStep(10);
    box->setSuffix(QStringLiteral(" mm"));
    box->setSpecialValueText(tr("未入力"));
    return box;
  };
  auto* wallHeight = size("siteFenceWallHeight", 10000);
  auto* fenceHeight = size("siteFenceFenceHeight", 10000);
  auto* thickness = size("siteFenceThickness", 2000);
  auto* noButtress = new QCheckBox(tr("控壁なし"));
  noButtress->setObjectName(QStringLiteral("siteFenceNoButtress"));
  auto* buttressSpacing = size("siteFenceButtressSpacing", 50000);
  auto* buttressProjection = size("siteFenceButtressProjection", 5000);
  auto* buttressHeight = size("siteFenceButtressHeight", 10000);
  auto* barDiameter = size("siteFenceBarDiameter", 100);
  barDiameter->setSingleStep(1);
  auto* barSpacing = size("siteFenceBarSpacing", 5000);
  auto* edgeBars = new QCheckBox(tr("壁頂・基礎の横筋、端部・隅角部の縦筋を入れる"));
  edgeBars->setObjectName(QStringLiteral("siteFenceEdgeBars"));
  auto* anchor = new QComboBox;
  anchor->setObjectName(QStringLiteral("siteFenceBarAnchor"));
  anchor->addItem(tr("未入力"), QString());
  anchor->addItem(tr("かぎ状に折り曲げてかぎ掛け"), QStringLiteral("hook"));
  anchor->addItem(tr("縦筋を径の 40 倍以上基礎に定着"), QStringLiteral("40d"));
  auto* footingWidth = size("siteFenceFootingWidth", 5000);
  auto* footing = size("siteFenceFootingDepth", 5000);
  auto* embedment = size("siteFenceEmbedment", 5000);
  auto* blockClass = new QComboBox;
  blockClass->setObjectName(QStringLiteral("siteFenceBlockClass"));
  blockClass->addItem(tr("未入力"), QString());
  for (const char* c : {"A", "B", "C"}) blockClass->addItem(tr("%1 種").arg(QLatin1String(c)), QString::fromLatin1(c));
  auto* calculated = new QCheckBox(tr("構造計算で確かめた（令第62条の8 ただし書）"));
  calculated->setObjectName(QStringLiteral("siteFenceCalculated"));
  auto* onWall = new QCheckBox(tr("擁壁の上（高さを擁壁の天端から測る）"));
  onWall->setObjectName(QStringLiteral("siteFenceOnRetainingWall"));
  auto* name = new QLineEdit;
  name->setObjectName(QStringLiteral("siteFenceName"));
  auto* note = new QLineEdit;
  note->setObjectName(QStringLiteral("siteFenceNote"));
  form->addRow(tr("位置"), where);
  form->addRow(tr("構造"), structure);
  form->addRow(tr("状態"), status);
  form->addRow(QString(), baseExisting);
  form->addRow(tr("塀（ブロック等）の高さ"), wallHeight);
  form->addRow(tr("フェンスの高さ"), fenceHeight);
  form->addRow(tr("壁の厚さ"), thickness);
  form->addRow(QString(), noButtress);
  form->addRow(tr("控壁の間隔"), buttressSpacing);
  form->addRow(tr("控壁の突出（基礎の部分）"), buttressProjection);
  form->addRow(tr("控壁の高さ"), buttressHeight);
  form->addRow(tr("鉄筋の径"), barDiameter);
  form->addRow(tr("壁内の鉄筋の間隔（縦横）"), barSpacing);
  form->addRow(QString(), edgeBars);
  form->addRow(tr("鉄筋の末端"), anchor);
  form->addRow(tr("基礎の幅"), footingWidth);
  form->addRow(tr("基礎の丈"), footing);
  form->addRow(tr("基礎の根入れの深さ"), embedment);
  form->addRow(tr("ブロックの種別"), blockClass);
  form->addRow(QString(), calculated);
  form->addRow(QString(), onWall);
  form->addRow(tr("名前"), name);
  form->addRow(tr("注記"), note);
  auto* scroll = new QScrollArea;
  scroll->setWidgetResizable(true);
  scroll->setWidget(properties);
  auto* middle = new QHBoxLayout;
  middle->addWidget(scroll, 3);
  auto* check = new QLabel;
  check->setObjectName(QStringLiteral("siteFenceCheck"));
  check->setWordWrap(true);
  check->setAlignment(Qt::AlignTop | Qt::AlignLeft);
  check->setTextInteractionFlags(Qt::TextSelectableByMouse);
  middle->addWidget(check, 2);
  layout->addLayout(middle, 1);

  auto* none = new QCheckBox(tr("塀なし（確認した）"));
  none->setObjectName(QStringLiteral("siteFenceNone"));
  none->setChecked(given.value("none", false));
  auto* source = new QLineEdit(QString::fromStdString(given.value("source", std::string())));
  source->setObjectName(QStringLiteral("siteFenceSource"));
  source->setPlaceholderText(tr("現況測量図・既存の図面など（任意）"));
  auto* bottom = new QFormLayout;
  bottom->addRow(QString(), none);
  bottom->addRow(tr("確認資料"), source);
  layout->addLayout(bottom);
  auto* message = new QLabel;
  message->setObjectName(QStringLiteral("siteFenceMessage"));
  message->setWordWrap(true);
  layout->addWidget(message);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("塀を決める"));
  layout->addWidget(buttons);

  const auto structureName = [](const json& r) { return QString::fromStdString(doc::fenceStructureName(r.value("structure", std::string()))); };
  const auto checkOf = [](const json& r) {
    const auto fences = doc::siteFencesFromJson(json{{"fences", json::array({r})}}.dump());
    return fences.fences.empty() ? std::optional<doc::FenceCheck>() : std::optional(doc::fenceCheck(fences.fences.front()));
  };
  const auto fillList = [=](int select) {
    QSignalBlocker block(list);
    list->setRowCount(0);
    for (const auto& r : *rows) {
      const int at = list->rowCount();
      list->insertRow(at);
      list->setItem(at, 0, new QTableWidgetItem(fenceListText(r.value("points", json::array()))));
      list->setItem(at, 1, new QTableWidgetItem(structureName(r)));
      list->setItem(at, 2, new QTableWidgetItem(QString::fromStdString(doc::fenceStatusName(r.value("status", std::string("new"))))));
      const auto c = checkOf(r);
      list->setItem(at, 3, new QTableWidgetItem(c ? QString::fromStdString(c->state) : tr("位置を確かめる")));
    }
    if (select >= 0 && select < list->rowCount()) list->setCurrentCell(select, 0);
  };
  auto loading = std::make_shared<bool>(false);
  const auto showCheck = [=](int at) {
    if (at < 0 || at >= static_cast<int>(rows->size())) {
      check->setText(tr("一覧で塀を選ぶと、ここに令の値との照合が出ます。"));
      return;
    }
    const auto c = checkOf((*rows)[static_cast<std::size_t>(at)]);
    if (!c) {
      check->setText(tr("位置は 2 点以上の x,y; x,y …（mm）で入れます。"));
      return;
    }
    QString text = QStringLiteral("<b>%1</b><br>%2").arg(QString::fromStdString(c->state).toHtmlEscaped(),
                                                          QString::fromStdString(c->summary).toHtmlEscaped());
    for (const auto& l : c->lines) text += QStringLiteral("<br>") + QString::fromStdString(l).toHtmlEscaped();
    check->setText(text);
  };
  // the fields that mean something for the structure chosen
  const auto enableFields = [=] {
    const QString s = structure->currentData().toString();
    const bool wall = s != QLatin1String("fence"), block = s == QLatin1String("reinforced_cb") || s == QLatin1String("cb_fence");
    for (QWidget* w : std::vector<QWidget*>{wallHeight, thickness, noButtress}) w->setEnabled(wall);
    // Lane detailrest3: a fence's own footing too, for the 塀・門の断面図 and the 外構表 (nothing of the 令 compares it).
    embedment->setEnabled(true), footingWidth->setEnabled(true), footing->setEnabled(block || !wall);
    for (QWidget* w : std::vector<QWidget*>{barDiameter, barSpacing, edgeBars, anchor, blockClass, calculated}) w->setEnabled(block);
    fenceHeight->setEnabled(s == QLatin1String("fence") || s == QLatin1String("cb_fence"));
    baseExisting->setEnabled(s == QLatin1String("cb_fence"));
    buttressSpacing->setEnabled(wall && !noButtress->isChecked());
    buttressProjection->setEnabled(wall && !noButtress->isChecked());
    buttressHeight->setEnabled(wall && !noButtress->isChecked());
  };
  const auto load = [=](int at) {
    *loading = true;
    const bool has = at >= 0 && at < static_cast<int>(rows->size());
    properties->setEnabled(has);
    const json r = has ? (*rows)[static_cast<std::size_t>(at)] : json::object();
    where->setText(pointsText(r.value("points", json::array())));
    structure->setCurrentIndex(std::max(0, structure->findData(QString::fromStdString(r.value("structure", std::string("reinforced_cb"))))));
    status->setCurrentIndex(std::max(0, status->findData(QString::fromStdString(r.value("status", std::string("new"))))));
    baseExisting->setChecked(r.value("base_existing", false));
    wallHeight->setValue(r.value("wall_height_mm", 0.0));
    fenceHeight->setValue(r.value("fence_height_mm", 0.0));
    thickness->setValue(r.value("thickness_mm", 0.0));
    noButtress->setChecked(r.value("no_buttress", false));
    buttressSpacing->setValue(r.value("buttress_spacing_mm", 0.0));
    buttressProjection->setValue(r.value("buttress_projection_mm", 0.0));
    buttressHeight->setValue(r.value("buttress_height_mm", 0.0));
    footingWidth->setValue(r.value("footing_width_mm", 0.0));
    barDiameter->setValue(r.value("bar_diameter_mm", 0.0));
    barSpacing->setValue(r.value("bar_spacing_mm", 0.0));
    edgeBars->setChecked(r.value("edge_bars", false));
    anchor->setCurrentIndex(std::max(0, anchor->findData(QString::fromStdString(r.value("bar_anchor", std::string())))));
    footing->setValue(r.value("footing_depth_mm", 0.0));
    embedment->setValue(r.value("embedment_mm", 0.0));
    blockClass->setCurrentIndex(std::max(0, blockClass->findData(QString::fromStdString(r.value("block_class", std::string())))));
    calculated->setChecked(r.value("calculated", false));
    onWall->setChecked(r.value("on_retaining_wall", false));
    name->setText(QString::fromStdString(r.value("name", std::string())));
    note->setText(QString::fromStdString(r.value("note", std::string())));
    enableFields();
    showCheck(at);
    *loading = false;
  };
  // the form back into the chosen row: only what the structure takes (the rest dropped, so the row stays valid)
  const auto store = [=] {
    if (*loading) return;
    enableFields();
    const int at = list->currentRow();
    if (at < 0 || at >= static_cast<int>(rows->size())) return;
    json r = json::object();
    const auto line = parsePoints(where->text());
    r["points"] = line ? *line : (*rows)[static_cast<std::size_t>(at)].value("points", json::array());
    const QString s = structure->currentData().toString();
    r["structure"] = s.toStdString();
    r["status"] = status->currentData().toString().toStdString();
    const auto put = [&](const char* key, QDoubleSpinBox* box) {
      if (box->isEnabled() && box->value() > 0) r[key] = box->value();
    };
    const auto flag = [&](const char* key, QCheckBox* box) {
      if (box->isEnabled() && box->isChecked()) r[key] = true;
    };
    flag("base_existing", baseExisting);
    put("wall_height_mm", wallHeight);
    put("fence_height_mm", fenceHeight);
    put("thickness_mm", thickness);
    flag("no_buttress", noButtress);
    put("buttress_spacing_mm", buttressSpacing);
    put("buttress_projection_mm", buttressProjection);
    put("buttress_height_mm", buttressHeight);
    put("footing_width_mm", footingWidth);
    put("bar_diameter_mm", barDiameter);
    put("bar_spacing_mm", barSpacing);
    flag("edge_bars", edgeBars);
    if (anchor->isEnabled() && !anchor->currentData().toString().isEmpty()) r["bar_anchor"] = anchor->currentData().toString().toStdString();
    put("footing_depth_mm", footing);
    put("embedment_mm", embedment);
    if (blockClass->isEnabled() && !blockClass->currentData().toString().isEmpty())
      r["block_class"] = blockClass->currentData().toString().toStdString();
    flag("calculated", calculated);
    flag("on_retaining_wall", onWall);
    if (!name->text().trimmed().isEmpty()) r["name"] = name->text().trimmed().toStdString();
    if (!note->text().trimmed().isEmpty()) r["note"] = note->text().trimmed().toStdString();
    (*rows)[static_cast<std::size_t>(at)] = r;
    // the list's row in place (not rebuilt: the selection stays)
    list->item(at, 0)->setText(fenceListText(r["points"]));
    list->item(at, 1)->setText(structureName(r));
    list->item(at, 2)->setText(QString::fromStdString(doc::fenceStatusName(r.value("status", std::string("new")))));
    const auto c = checkOf(r);
    list->item(at, 3)->setText(c ? QString::fromStdString(c->state) : tr("位置を確かめる"));
    showCheck(at);
  };
  connect(list, &QTableWidget::currentCellChanged, &dialog, [=](int row) { load(row); });
  connect(where, &QLineEdit::textEdited, &dialog, store);
  for (QComboBox* box : {structure, status, anchor, blockClass})
    connect(box, qOverload<int>(&QComboBox::currentIndexChanged), &dialog, store);
  for (QCheckBox* box : {baseExisting, noButtress, edgeBars, calculated, onWall}) connect(box, &QCheckBox::toggled, &dialog, store);
  for (QDoubleSpinBox* box : {wallHeight, fenceHeight, thickness, buttressSpacing, buttressProjection, barDiameter, barSpacing,
                              footing, embedment, footingWidth, buttressHeight})
    connect(box, qOverload<double>(&QDoubleSpinBox::valueChanged), &dialog, store);
  connect(name, &QLineEdit::textEdited, &dialog, store);
  connect(note, &QLineEdit::textEdited, &dialog, store);
  connect(fromLines, &QPushButton::clicked, &dialog, [=, &picked] {
    const int first = static_cast<int>(rows->size());
    for (const auto& line : picked) {
      bool known = false;
      for (const auto& r : *rows) known = known || r.value("points", json()) == line;
      if (!known) rows->push_back(newFence(line));
    }
    if (picked.empty()) message->setText(tr("先に敷地に線を描いて選んでから開きます（今は線が選ばれていません）。「塀」の道具なら敷地をクリックして直接描けます。"));
    fillList(first < static_cast<int>(rows->size()) ? first : list->currentRow());
    load(list->currentRow());
  });
  connect(removeRow, &QPushButton::clicked, &dialog, [=] {
    const int at = list->currentRow();
    if (at < 0 || at >= static_cast<int>(rows->size())) return;
    rows->erase(rows->begin() + at);
    fillList(std::min(at, static_cast<int>(rows->size()) - 1));
    load(list->currentRow());
  });
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
    json out = json::object();
    for (std::size_t i = 0; i < rows->size(); ++i) {
      if (!(*rows)[i].contains("points") || (*rows)[i]["points"].size() < 2) {
        message->setText(tr("塀 %1 の位置を x,y; x,y の形で入れます").arg(i + 1));
        return;
      }
      out["fences"].push_back((*rows)[i]);
    }
    if (none->isChecked()) out["none"] = true;
    if (!source->text().trimmed().isEmpty()) out["source"] = source->text().trimmed().toStdString();
    const auto done = modeler_.setSiteFences(out.dump());
    if (!done) {
      message->setText(QString::fromStdString(done.message()));
      return;
    }
    dialog.accept();
  });

  fillList(fromSelection > 0 ? static_cast<int>(rows->size()) - fromSelection : (rows->empty() ? -1 : 0));
  load(list->currentRow());
  if (fromSelection > 0)
    message->setText(drawn.empty() ? tr("選んだ線 %1 本を新設の塀にしました。構造・高さを選びます。").arg(fromSelection)
                                   : tr("描いた線を新設の塀にしました。構造・高さを選びます。"));
  dialog.resize(900, 760);
  if (dialog.exec() == QDialog::Accepted) setStatus(tr("塀を入れました（Ctrl+Z で戻せます）"));
  else setStatus(tr("塀の画面を閉じました（塀は変えていません）"));  // lane handfix: not the drawing tool's old words
}

}  // namespace sbr::app
