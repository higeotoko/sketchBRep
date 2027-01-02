// Lane uiwin5 (docs/lanes/uiwin5.md): see RowPlaces.h.
#include "RowPlaces.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <optional>

#include <QDialog>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QStyle>
#include <QTabBar>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBndLib.hxx>
#include <Bnd_Box.hxx>
#include <gp_Ax3.hxx>
#include <gp_Pln.hxx>
#include <nlohmann/json.hpp>

#include "DialogButtons.h"
#include "MainWindow.h"
#include "MeaningColors.h"
#include "OpeningGrips.h"
#include "Viewport.h"
#include "sbr/ConstructionWall.h"
#include "sbr/doc/EnvelopeInputs.h"
#include "sbr/doc/EnvelopePerformance.h"
#include "sbr/doc/RoofParts.h"
#include "sbr/doc/Schedules.h"

namespace sbr::app {
using json = nlohmann::json;
namespace {

std::string attribute(const doc::Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}

// As the 建具表 of the window: the openings a stair cuts are not in it.
std::vector<doc::OpeningRow> scheduleOpenings(const doc::Document& document) {
  std::vector<doc::OpeningRow> rows = doc::openingSchedule(document).rows;
  rows.erase(std::remove_if(rows.begin(), rows.end(), [](const doc::OpeningRow& r) { return r.forStair; }), rows.end());
  return rows;
}

RowPlace roomNamed(const doc::Document& document, const std::vector<std::string>& cells) {
  // The 仕上げ表 may have a line more for the 土間 of a room (「玄関（土間）」): by the name and the storey, not by the row.
  RowPlace out;
  if (cells.size() < 2) return out;
  const auto rooms = doc::roomSchedule(document).rows;
  for (const doc::RoomRow& r : rooms)
    if (r.name == cells[0] && r.level == cells[1]) out.things.push_back(r.id);
  if (!out.things.empty()) return out;
  for (const doc::RoomRow& r : rooms)
    if (!r.name.empty() && cells[0].compare(0, r.name.size(), r.name) == 0 && r.level == cells[1]) out.things.push_back(r.id);
  return out;
}

RowPlace daylightRow(const doc::Document& document, int row) {
  // The rows as scheduleTable(document, 6) writes them: a room's openings, its top lights, its sum.
  RowPlace out;
  const doc::RoomOpeningInputs in = doc::roomOpeningInputs(document);
  int at = 0;
  for (const auto& entry : in.rooms) {
    if (entry.room.daylightKind.empty() || entry.room.daylightKind == "none") continue;
    const int openings = static_cast<int>(entry.openingIndices.size());
    const auto lights = doc::skylightsOf(document, entry.room.id, entry.room.name);
    const int lines = std::max(1, openings + static_cast<int>(lights.size()));
    if (row < at + openings) {
      const doc::OpeningRow& o = in.openings[entry.openingIndices[static_cast<std::size_t>(row - at)]];
      out.openings.emplace_back(o.host, o.openingId);
      return out;
    }
    if (row <= at + lines) {  // a top light, 「（開口候補なし）」 or the sum: the room
      out.things.push_back(entry.room.id);
      return out;
    }
    at += lines + 1;
  }
  return out;
}

RowPlace bracingRow(const doc::Document& document, int row) {
  RowPlace out;
  const auto made = construction::checkWallQuantity(document);
  const json report = made ? json::parse(*made, nullptr, false) : json();
  if (!report.is_object()) return out;
  const json walls = report.value("walls", json::array());
  if (row >= static_cast<int>(walls.size())) return out;
  const json& w = walls.at(static_cast<std::size_t>(row));
  if (!w.contains("start") || !w.contains("end") || !w["start"].is_array() || !w["end"].is_array()) return out;
  std::optional<double> z;
  for (const auto& level : document.settings().levels)
    if (doc::levelNameOfFloor(level.name, w.value("floor", std::string())) && (!z || level.elevation < *z)) z = level.elevation;
  if (!z) return out;
  const double x = (w["start"][0].get<double>() + w["end"][0].get<double>()) / 2, y = (w["start"][1].get<double>() + w["end"][1].get<double>()) / 2;
  // The wall drawn there, else the posts at its two ends.
  double best = 1e30;
  for (const doc::Object& o : document.objects()) {
    if (attribute(o, "kind") != "wall" || o.shape.IsNull()) continue;
    const Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid()) continue;
    const gp_Pnt low = box.CornerMin(), high = box.CornerMax();
    if (x < low.X() - 60 || x > high.X() + 60 || y < low.Y() - 60 || y > high.Y() + 60 || *z + 1000 < low.Z() || *z + 1000 > high.Z()) continue;
    // Across it, not along it (at a corner both walls hold the point): the one whose length runs as the bracing does.
    const bool alongX = std::abs(w["end"][0].get<double>() - w["start"][0].get<double>()) >= std::abs(w["end"][1].get<double>() - w["start"][1].get<double>());
    const double off = alongX ? std::abs((low.Y() + high.Y()) / 2 - y) + (high.Y() - low.Y()) : std::abs((low.X() + high.X()) / 2 - x) + (high.X() - low.X());
    if (off < best) best = off, out.things = {o.id};
  }
  if (!out.empty()) return out;
  for (const doc::Object& o : document.objects()) {
    const std::string kind = attribute(o, "kind");
    if ((kind != "column" && kind != "through_column") || o.shape.IsNull()) continue;
    const Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid() || *z + 1000 < box.CornerMin().Z() || *z + 1000 > box.CornerMax().Z()) continue;
    const double cx = (box.CornerMin().X() + box.CornerMax().X()) / 2, cy = (box.CornerMin().Y() + box.CornerMax().Y()) / 2;
    for (const char* end : {"start", "end"})
      if (std::hypot(w[end][0].get<double>() - cx, w[end][1].get<double>() - cy) < 60) out.things.push_back(o.id);
  }
  return out;
}

RowPlace jointRow(const doc::Document& document, int row) {
  // A line for each direction of each column.
  RowPlace out;
  const auto made = construction::columnNValues(document);
  const json n = made ? json::parse(*made, nullptr, false) : json();
  if (!n.is_object()) return out;
  const json columns = n.value("columns", json::array());
  int at = 0;
  for (const auto& c : columns) {
    at += static_cast<int>(c.value("directions", json::object()).size());
    if (row >= at) continue;
    const std::string column = c.value("column", std::string());
    const std::string key = column.substr(0, column.find("（"));
    double best = 1e30;
    for (const doc::Object& o : document.objects()) {
      const std::string kind = attribute(o, "kind");
      if ((kind != "column" && kind != "through_column") || attribute(o, "frame_key") != key || o.shape.IsNull()) continue;
      const Bnd_Box box = document.worldBounds(o);
      if (box.IsVoid()) continue;
      const double off = std::hypot((box.CornerMin().X() + box.CornerMax().X()) / 2 - c.at("at").at(0).get<double>(),
                                    (box.CornerMin().Y() + box.CornerMax().Y()) / 2 - c.at("at").at(1).get<double>());
      if (off < best) best = off, out.things = {o.id};  // two frames may have the same key
    }
    return out;
  }
  return out;
}

RowPlace envelopeRow(const doc::EnvelopePart& part) {
  RowPlace out;
  if (part.id.empty()) return out;
  if (part.openingId.empty()) out.things = {part.id};
  else out.openings.emplace_back(part.id, part.openingId);
  return out;
}

template <class Rows>
const typename Rows::value_type* rowAt(const Rows& rows, int row) {
  return row >= 0 && row < static_cast<int>(rows.size()) ? &rows[static_cast<std::size_t>(row)] : nullptr;
}

// Words under a table: as tall as they are, up to a share of the page; the rest by its scroll bar.
class NoteBox : public QScrollArea {
 public:
  NoteBox(QLabel* words, QWidget* page) : QScrollArea(page), words_(words) {
    setWidgetResizable(true);
    setFrameShape(QFrame::NoFrame);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    words->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    setWidget(words);
    fit();
  }

 protected:
  void resizeEvent(QResizeEvent* event) override {
    QScrollArea::resizeEvent(event);
    fit();
  }

 private:
  void fit() {
    const int line = words_->fontMetrics().lineSpacing();
    const int bar = style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, this);
    const int need = words_->heightForWidth(std::max(100, width() - bar)) + 2;
    const int most = std::max(line * 5, parentWidget() ? parentWidget()->height() * 28 / 100 : 0) + line / 2;  // the half line: more below
    if (const int h = std::min(need, most); h != height() || h != minimumHeight()) setFixedHeight(h);
  }
  QLabel* words_;
};

}  // namespace

bool canPlace(const QString& table) {
  static const QStringList kTables{QStringLiteral("openingTypesTable"), QStringLiteral("openingRowsTable"), QStringLiteral("roomScheduleTable"),
                                   QStringLiteral("roomsTable"), QStringLiteral("finishTable"), QStringLiteral("typeTable"), QStringLiteral("daylightTable"),
                                   QStringLiteral("bracingWallTable"), QStringLiteral("airPathTable"), QStringLiteral("columnJointTable"),
                                   QStringLiteral("envelopeInputTable"), QStringLiteral("floorAreaClassTable"), QStringLiteral("envelopePerformanceTable")};
  return kTables.contains(table);
}

RowPlace placeOfRow(const doc::Document& document, const QString& table, int row) {
  RowPlace out;
  if (row < 0) return out;
  if (table == QLatin1String("openingRowsTable")) {
    const auto rows = scheduleOpenings(document);
    if (const auto* r = rowAt(rows, row)) out.openings.emplace_back(r->host, r->openingId);
  } else if (table == QLatin1String("openingTypesTable")) {
    const auto types = doc::openingSchedule(document).types;
    if (const auto* t = rowAt(types, row))
      for (const doc::OpeningRow& r : scheduleOpenings(document))
        if (r.mark == t->mark) out.openings.emplace_back(r.host, r.openingId);
  } else if (table == QLatin1String("roomScheduleTable")) {
    const auto rooms = doc::roomSchedule(document).rows;
    if (const auto* r = rowAt(rooms, row)) out.things = {r->id};
  } else if (table == QLatin1String("finishTable")) {
    const auto rows = doc::scheduleTable(document, 3).rows;
    if (const auto* r = rowAt(rows, row)) return roomNamed(document, *r);
  } else if (table == QLatin1String("typeTable")) {
    const auto rows = doc::scheduleTable(document, 4).rows;
    if (const auto* r = rowAt(rows, row); r && r->size() > 1)
      for (const doc::Object& o : document.objects())
        if (attribute(o, "type_name") == (*r)[0] && attribute(o, "kind") == ((*r)[1] == "屋根" ? "roof" : "slab")) out.things.push_back(o.id);
  } else if (table == QLatin1String("daylightTable")) {
    return daylightRow(document, row);
  } else if (table == QLatin1String("bracingWallTable")) {
    return bracingRow(document, row);
  } else if (table == QLatin1String("columnJointTable")) {
    return jointRow(document, row);
  } else if (table == QLatin1String("airPathTable")) {
    const auto rows = doc::ventilationPaths(document);
    if (const auto* r = rowAt(rows, row)) out.things = {r->room};
  } else if (table == QLatin1String("envelopeInputTable")) {
    const auto parts = doc::envelopeInputs(document).parts;
    if (const auto* p = rowAt(parts, row)) return envelopeRow(*p);
  } else if (table == QLatin1String("envelopePerformanceTable")) {
    const auto rows = doc::envelopePerformance(document).rows;  // after the UA・ηAC・ηAH rows
    if (const auto* r = rowAt(rows, row - 3)) return envelopeRow(r->part);
  } else if (table == QLatin1String("floorAreaClassTable")) {
    const auto ids = doc::envelopeTableTargets(document, 18);
    if (const auto* id = rowAt(ids, row); id && !id->empty()) out.things = {*id};
  }
  return out;
}

void markStates(QTableWidget* table) {
  constexpr int kWidest = 360;
  const auto meaningOfCell = [](const QString& words) -> std::optional<Meaning> {
    if (words.startsWith(QLatin1String("NG"))) return Meaning::Bad;
    if (words == QLatin1String("OK")) return Meaning::Good;
    // 「採光 足りる・換気 足りない」: the worst of its parts.
    std::optional<Meaning> worst = meaningOfState(words);
    for (const QString& part : words.split(QStringLiteral("・")))
      if (const auto m = meaningOfState(part.section(QLatin1Char(' '), -1)); m && (!worst || *m < *worst)) worst = m;
    return worst;
  };
  table->setWordWrap(false);  // one line a row: the cut end says 「…」
  for (int r = 0; r < table->rowCount(); ++r)
    for (int c = 0; c < table->columnCount(); ++c)
      if (auto* item = table->item(r, c); item && !item->text().isEmpty())
        if (const auto meaning = meaningOfCell(item->text())) showMeaning(item, *meaning);
  table->resizeColumnsToContents();
  for (int c = 0; c < table->columnCount(); ++c) {
    if (table->columnWidth(c) <= kWidest) continue;
    table->setColumnWidth(c, kWidest);
    for (int r = 0; r < table->rowCount(); ++r)
      if (auto* item = table->item(r, c); item && item->toolTip().isEmpty() && table->fontMetrics().horizontalAdvance(item->text()) + 8 > kWidest)
        item->setToolTip(item->text());
  }
}

void arrangeSchedules(QDialog* dialog, QTabWidget* tabs) {
  // The tables' order is their numbers' (the CSV and the drawings take them): the list groups them as they are used.
  static const std::pair<const char*, std::vector<int>> kGroups[] = {
      {QT_TRANSLATE_NOOP("sbr::app::MainWindow", "建具・室・面積"), {0, 1, 2, 3, 10}},
      {QT_TRANSLATE_NOOP("sbr::app::MainWindow", "採光・換気"), {6, 14, 16}},
      {QT_TRANSLATE_NOOP("sbr::app::MainWindow", "壁量・金物"), {7, 8, 12, 13, 9, 15}},
      {QT_TRANSLATE_NOOP("sbr::app::MainWindow", "省エネ"), {11, 17, 18, 19}},
      {QT_TRANSLATE_NOOP("sbr::app::MainWindow", "床・壁・屋根の作り"), {4, 5}}};
  auto* list = new QListWidget(dialog);
  list->setObjectName(QStringLiteral("schedulesList"));
  list->setAccessibleName(MainWindow::tr("表の名前"));
  list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  std::map<int, QListWidgetItem*> items;
  const auto add = [&](int index) {
    if (index >= tabs->count() || items.count(index)) return;
    int rows = 0;
    for (const auto* t : tabs->widget(index)->findChildren<QTableWidget*>()) rows += t->rowCount();
    auto* item = new QListWidgetItem(QStringLiteral("　") + tabs->tabText(index) + (rows ? QString() : MainWindow::tr("（まだ無い）")), list);
    item->setData(Qt::UserRole, index);
    if (!rows) item->setForeground(meaningText(Meaning::Aside));
    items[index] = item;
  };
  for (const auto& [name, indices] : kGroups) {
    auto* head = new QListWidgetItem(MainWindow::tr(name), list);
    head->setFlags(Qt::NoItemFlags);
    head->setData(Qt::UserRole, -1);
    head->setForeground(list->palette().text());
    QFont bold = list->font();
    bold.setBold(true);
    head->setFont(bold);
    for (const int index : indices) add(index);
  }
  for (int i = 0; i < tabs->count(); ++i) add(i);  // a table added later is never lost
  list->setFixedWidth(list->sizeHintForColumn(0) + list->style()->pixelMetric(QStyle::PM_ScrollBarExtent) + 2 * list->frameWidth() + 6);
  tabs->tabBar()->hide();
  const auto follow = [list, items](int index) {
    if (const auto it = items.find(index); it != items.end() && list->currentItem() != it->second) list->setCurrentItem(it->second);
  };
  QObject::connect(tabs, &QTabWidget::currentChanged, list, follow);
  QObject::connect(list, &QListWidget::currentItemChanged, tabs, [tabs](QListWidgetItem* item) {
    if (item && item->data(Qt::UserRole).toInt() >= 0) tabs->setCurrentIndex(item->data(Qt::UserRole).toInt());
  });
  follow(tabs->currentIndex());
  auto* all = qobject_cast<QVBoxLayout*>(dialog->layout());
  const int at = all->indexOf(tabs);
  all->removeWidget(tabs);
  auto* side = new QHBoxLayout;
  side->addWidget(list);
  side->addWidget(tabs, 1);
  all->insertLayout(at, side, 1);
  for (int i = 0; i < tabs->count(); ++i) {
    QWidget* page = tabs->widget(i);
    for (auto* table : page->findChildren<QTableWidget*>()) markStates(table);
    auto* box = qobject_cast<QVBoxLayout*>(page->layout());
    for (auto* words : page->findChildren<QLabel*>(QString(), Qt::FindDirectChildrenOnly)) {
      if (!box || (!words->objectName().endsWith(QLatin1String("Note")) && !words->objectName().endsWith(QLatin1String("Total")))) continue;
      const int k = box->indexOf(words);
      box->removeWidget(words);
      box->insertWidget(k, new NoteBox(words, page));
    }
  }
  dialog->resize(1040, 680);
}

// The opening itself: its hole picked (its grips, its own rows in the properties), its area lit through the walls.
void MainWindow::showRowPlace(const RowPlace& place) {
  if (place.openings.empty()) {
    showThings(place.things, true);
    return;
  }
  const auto rows = doc::openingSchedule(modeler_.document()).rows;
  std::vector<std::pair<TopoDS_Shape, Quantity_Color>> shapes;
  std::vector<doc::ObjectId> hosts;
  Bnd_Box around;
  for (const auto& [host, opening] : place.openings) {
    if (std::find(hosts.begin(), hosts.end(), host) == hosts.end()) hosts.push_back(host);
    for (const doc::OpeningRow& r : rows) {
      if (r.host != host || r.openingId != opening || r.width <= 0 || r.height <= 0) continue;
      const bool upright = std::abs(r.normal.Z()) < 0.9;
      const gp_Dir along = upright ? gp_Dir(gp_Vec(0, 0, 1).Crossed(gp_Vec(r.normal))) : gp_Dir(1, 0, 0);
      const gp_Ax3 frame = upright ? gp_Ax3(r.center, r.normal, along) : gp_Ax3(r.center, r.normal);
      BRepBuilderAPI_MakeFace face(gp_Pln(frame), -r.width / 2, r.width / 2, -r.height / 2, r.height / 2);
      if (!face.IsDone()) continue;
      shapes.emplace_back(face.Face(), meaningShape(Meaning::Guide));
      around.Add(r.center.Translated(gp_Vec(along) * (r.width / 2) + gp_Vec(0, 0, r.height / 2)));
      around.Add(r.center.Translated(gp_Vec(along) * (-r.width / 2) + gp_Vec(0, 0, -r.height / 2)));
    }
  }
  if (shapes.empty()) {
    showThings(hosts, true);
    return;
  }
  setSelection(hosts);
  if (selection_.empty()) return;
  const QString left = bringBoxIntoView(around, true);
  if (place.openings.size() == 1) {
    viewport_->syncNow();
    const auto indices = modeler_.openingIndices(hosts.front(), {place.openings.front().second});
    const auto hole = indices && !indices->empty() ? openingHoleFaces(*this, hosts.front(), indices->front()) : std::vector<ElementRef>();
    if (!hole.empty()) {
      activateTool(ToolId::Select);  // its grips and its drag are the select tool's
      setElementSelection(hole);
    }
  }
  lightShapes(shapes);
  setStatus(left + (place.openings.size() == 1 ? tr("開口を選びました：色の付いた所です（属性の「開口」で直せます）")
                                               : tr("同じ符号の開口 %1 か所に色を付けました（その壁を選んでいます）").arg(place.openings.size())));
}

void MainWindow::showMarkedRow(const doc::ObjectId& host, const TopoDS_Shape& marker) {
  Bnd_Box box;
  if (!marker.IsNull()) BRepBndLib::Add(marker, box);
  const QString left = box.IsVoid() ? bringIntoView({host}, false) : bringBoxIntoView(box, false);
  if (!left.isEmpty()) setStatus(left);
}

QPushButton* MainWindow::addShowPlace(QDialog* dialog, QDialogButtonBox* buttons, QTabWidget* tabs) {
  auto* show = buttons->addButton(tr("この場所を見る"), QDialogButtonBox::ActionRole);
  show->setObjectName(QStringLiteral("rowShowPlace"));
  markMain(show);
  show->setDefault(true);  // Enter on a row goes there (it asked for a CSV file)
  const auto page = [dialog, tabs]() -> QWidget* { return tabs ? tabs->currentWidget() : dialog; };
  // Of a page's tables the one with a row picked last (建具表 has two).
  const auto table = [page]() -> QTableWidget* {
    QTableWidget* found = nullptr;
    for (auto* t : page()->findChildren<QTableWidget*>()) {
      if (!canPlace(t->objectName())) continue;
      if (!found || (t->currentRow() >= 0 && (found->currentRow() < 0 || t->hasFocus()))) found = t;
    }
    return found;
  };
  const auto refresh = [show, table] {
    const auto* t = table();
    show->setEnabled(t && t->currentRow() >= 0);
    show->setToolTip(!t                        ? MainWindow::tr("この表の行は、モデルの 1 か所を指す物ではありません")
                     : t->currentRow() < 0 ? MainWindow::tr("表の行を選ぶと押せます")
                                               : MainWindow::tr("窓を閉じて、選んだ行の物をモデルで選び、寄って色を付けます。同じ窓をもう一度開くと、同じ行に戻ります"));
  };
  for (auto* t : dialog->findChildren<QTableWidget*>())
    if (canPlace(t->objectName())) {
      connect(t, &QTableWidget::itemSelectionChanged, show, [t, refresh, page] {
        // One row of the page at a time: what the button goes to is what is seen picked.
        if (t->selectionModel()->hasSelection())
          for (auto* other : page()->findChildren<QTableWidget*>())
            if (other != t && canPlace(other->objectName()) && other->currentRow() >= 0 && !other->hasFocus()) {
              other->clearSelection();
              other->setCurrentItem(nullptr);
            }
        refresh();
      });
    }
  if (tabs) connect(tabs, &QTabWidget::currentChanged, show, refresh);
  connect(show, &QPushButton::clicked, dialog, [this, dialog, tabs, table] {
    auto* t = table();
    if (!t || t->currentRow() < 0) return;
    const int row = t->currentRow();
    RowPlace place;
    if (t->objectName() == QLatin1String("roomsTable")) {
      const auto rooms = modeler_.rooms();
      if (row < static_cast<int>(rooms.size())) place.things = {rooms[static_cast<std::size_t>(row)].id};
    } else {
      place = placeOfRow(modeler_.document(), t->objectName(), row);
    }
    if (place.empty()) {
      auto* why = dialog->findChild<QLabel*>(QStringLiteral("rowShowPlaceWhy"));
      if (why) why->setText(tr("この行には、モデルの場所がありません（合計の行など）。別の行を選びます。")), why->show();
      return;
    }
    rowShown_ = {t->objectName(), row};
    if (tabs) scheduleTab_ = tabs->currentIndex();
    dialog->done(QDialog::Accepted);
    QTimer::singleShot(0, this, [this, place] { showRowPlace(place); });
  });
  auto* why = new QLabel(dialog);
  why->setObjectName(QStringLiteral("rowShowPlaceWhy"));
  why->setWordWrap(true);
  showMeaning(why, Meaning::Attention);
  why->hide();
  if (auto* all = qobject_cast<QVBoxLayout*>(dialog->layout())) all->insertWidget(std::max(0, all->indexOf(buttons)), why);
  // Back from the model: on the row it was left at.
  for (auto* t : dialog->findChildren<QTableWidget*>())
    if (t->objectName() == rowShown_.first && rowShown_.second < t->rowCount() && (!tabs || tabs->currentWidget()->isAncestorOf(t))) {
      t->selectRow(rowShown_.second);
      t->scrollToItem(t->item(rowShown_.second, 0), QAbstractItemView::PositionAtCenter);
    }
  rowShown_ = {};
  refresh();
  return show;
}

}  // namespace sbr::app
