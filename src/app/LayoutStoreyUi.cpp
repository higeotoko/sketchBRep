// Lane layout1 (docs/lanes/layout1.md): ツール › 壁（間取り・角の留め） › 間取りから壁・開口・室を作る... on the screen. A table of the storey's rooms
// (name, use, the four sides on grid line names or mm, openings in a few words: 「南 窓 1650、寝室へ 戸」), a plan
// picture of the walls worked out, then the same command as the AI's (layout_storey) as a proposal drawn in blue with
// 「適用」/「却下」 (one undo step), as 壁から架構を作る does. Walls of the storey that are not in the table are asked about
// here (残す / 消す), never taken away unasked.
#include <QAbstractItemDelegate>
#include <QApplication>
#include <QClipboard>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QScopedValueRollback>
#include <QTimer>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QRegularExpression>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include <gp_Pnt.hxx>
#include <gp_Trsf.hxx>
#include <gp_Vec.hxx>
#include <nlohmann/json.hpp>

#include "AiBridge.h"
#include "StatusGuide.h"  // lane uifix3: 「くわしく」
#include "MainWindow.h"
#include "Tools.h"
#include "Messages.h"
#include "sbr/doc/Schedules.h"

namespace sbr::app {
using json = nlohmann::json;

namespace {
// A line of the grid square to the axes: its name and where it is (mm).
struct PictureLine {
  QString name;
  double at = 0.0;
};
// A room's four sides as the table has them now (those that can be read).
struct PictureRoom {
  QString name;
  double x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};

// The plan of a preview: walls (outer thick, inner thin) and the rooms' names at their points.
// Lane trialwalk2: under them the grid lines and the table's rooms; a drag from one crossing to another writes a room's four
// sides (they were four cells to type, for each of fourteen rooms).
class LayoutPicture : public QWidget {
 public:
  json plan;
  std::vector<std::pair<QPointF, QPointF>> below;  // lane blankwalk4: the walls of the storey under it, faint
  std::vector<PictureLine> gridX, gridY;
  std::function<std::vector<PictureRoom>()> rooms;
  std::function<void(const PictureLine&, const PictureLine&, const PictureLine&, const PictureLine&)> dragged;  // west, south, east, north
  explicit LayoutPicture(QWidget* parent) : QWidget(parent) {
    setObjectName(QStringLiteral("layoutStoreyPicture"));
    setMinimumSize(320, 320);
  }
  bool canDrag() const { return gridX.size() > 1 && gridY.size() > 1; }
  // Where a place of the plan (mm) is in the picture.
  QPointF at(double x, double y) const { return QPointF(margin() + (x - x0_) * k_, height() - margin() - (y - y0_) * k_); }

 protected:
  double margin() const { return canDrag() ? 30.0 : 20.0; }
  static const PictureLine& nearest(const std::vector<PictureLine>& lines, double v) {
    return *std::min_element(lines.begin(), lines.end(), [v](const PictureLine& a, const PictureLine& b) { return std::abs(a.at - v) < std::abs(b.at - v); });
  }
  std::pair<PictureLine, PictureLine> crossing(const QPointF& p) const {
    return {nearest(gridX, (p.x() - margin()) / k_ + x0_), nearest(gridY, (height() - margin() - p.y()) / k_ + y0_)};
  }
  void mousePressEvent(QMouseEvent* e) override {
    if (e->button() != Qt::LeftButton || !canDrag()) return;
    from_ = to_ = crossing(e->position());
    dragging_ = true;
    update();
  }
  void mouseMoveEvent(QMouseEvent* e) override {
    if (!dragging_) return;
    to_ = crossing(e->position());
    update();
  }
  void mouseReleaseEvent(QMouseEvent* e) override {
    if (!dragging_ || e->button() != Qt::LeftButton) return;
    to_ = crossing(e->position());
    dragging_ = false;
    update();
    if (from_.first.at == to_.first.at || from_.second.at == to_.second.at || !dragged) return;
    const bool east = from_.first.at < to_.first.at, north = from_.second.at < to_.second.at;
    dragged(east ? from_.first : to_.first, north ? from_.second : to_.second, east ? to_.first : from_.first, north ? to_.second : from_.second);
  }
  void paintEvent(QPaintEvent*) override {
    QPainter p(this);
    p.fillRect(rect(), Qt::white);
    const bool planned = plan.is_object() && plan.contains("walls");
    const std::vector<PictureRoom> table = rooms ? rooms() : std::vector<PictureRoom>();
    if (!planned && !canDrag() && table.empty() && below.empty()) {
      p.setPen(Qt::gray);
      p.drawText(rect(), Qt::AlignCenter, tr("「間取りを確かめる」で壁の線をここに描きます"));
      return;
    }
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
    if (canDrag())
      for (const PictureLine& l : gridX) x0 = std::min(x0, l.at), x1 = std::max(x1, l.at);
    if (canDrag())
      for (const PictureLine& l : gridY) y0 = std::min(y0, l.at), y1 = std::max(y1, l.at);
    for (const PictureRoom& r : table)
      x0 = std::min(x0, r.x0), x1 = std::max(x1, r.x1), y0 = std::min(y0, r.y0), y1 = std::max(y1, r.y1);
    const auto grow = [&](const json& pt) {
      x0 = std::min(x0, pt[0].get<double>()), x1 = std::max(x1, pt[0].get<double>());
      y0 = std::min(y0, pt[1].get<double>()), y1 = std::max(y1, pt[1].get<double>());
    };
    for (const auto& [a, b] : below)
      for (const QPointF& pt : {a, b}) x0 = std::min(x0, pt.x()), x1 = std::max(x1, pt.x()), y0 = std::min(y0, pt.y()), y1 = std::max(y1, pt.y());
    if (planned) {
      for (const json& w : plan.at("walls"))
        for (const json& pt : w.at("points")) grow(pt);
      for (const json& r : plan.value("rooms", json::array())) grow(r.at("at"));
    }
    if (x0 > x1 || y0 > y1) return;
    x0_ = x0, y0_ = y0;
    k_ = std::min((width() - 2 * margin()) / std::max(1.0, x1 - x0), (height() - 2 * margin()) / std::max(1.0, y1 - y0));
    const auto at = [this](const json& pt) { return this->at(pt[0].get<double>(), pt[1].get<double>()); };
    p.setRenderHint(QPainter::Antialiasing);
    for (const PictureRoom& r : table) p.fillRect(QRectF(this->at(r.x0, r.y1), this->at(r.x1, r.y0)), QColor(210, 228, 250));
    if (canDrag()) {
      p.setPen(QPen(QColor(190, 190, 200), 1, Qt::DashDotLine));
      for (const PictureLine& l : gridX) p.drawLine(this->at(l.at, gridY.front().at), this->at(l.at, gridY.back().at));
      for (const PictureLine& l : gridY) p.drawLine(this->at(gridX.front().at, l.at), this->at(gridX.back().at, l.at));
      p.setPen(QColor(110, 110, 120));
      for (const PictureLine& l : gridX) p.drawText(QRectF(this->at(l.at, gridY.front().at) + QPointF(-20, 4), QSizeF(40, 18)), Qt::AlignCenter, l.name);
      for (const PictureLine& l : gridY) p.drawText(QRectF(this->at(gridX.front().at, l.at) + QPointF(-30, -9), QSizeF(26, 18)), Qt::AlignCenter, l.name);
    }
    if (!below.empty()) {
      p.setPen(QPen(QColor(225, 170, 120), 3));
      for (const auto& [a, b] : below) p.drawLine(this->at(a.x(), a.y()), this->at(b.x(), b.y()));
      p.setPen(QColor(190, 120, 60));
      p.drawText(QRectF(4, 2, width() - 8, 18), Qt::AlignRight | Qt::AlignVCenter, tr("うすい茶の線：下の階の壁"));
    }
    if (!planned) {
      p.setPen(Qt::black);
      for (const PictureRoom& r : table) p.drawText(QRectF(this->at(r.x0, r.y1), this->at(r.x1, r.y0)), Qt::AlignCenter, r.name);
      if (table.empty()) p.drawText(rect(), Qt::AlignCenter, tr("ここをドラッグすると、室の四角が表に入ります"));
    }
    if (dragging_) {
      p.setPen(QPen(QColor(0, 90, 200), 2));
      p.setBrush(QColor(0, 90, 200, 50));
      p.drawRect(QRectF(this->at(from_.first.at, from_.second.at), this->at(to_.first.at, to_.second.at)).normalized());
      p.setBrush(Qt::NoBrush);
    }
    if (!planned) return;
    for (const json& w : plan.at("walls")) {
      p.setPen(QPen(w.value("exterior", false) ? QColor(30, 30, 30) : QColor(90, 90, 90), w.value("exterior", false) ? 4 : 2));
      const json& pts = w.at("points");
      for (std::size_t i = 0; i + 1 < pts.size(); ++i) p.drawLine(at(pts[i]), at(pts[i + 1]));
    }
    p.setPen(QColor(0, 70, 160));
    for (const json& o : plan.value("openings", json::array())) {
      const QPointF c = at(o.at("at"));
      p.drawEllipse(c, 4, 4);
    }
    p.setPen(Qt::black);
    for (const json& r : plan.value("rooms", json::array())) {
      const QString name = QString::fromStdString(r.value("name", std::string()));
      const QPointF c = at(r.at("at"));
      p.drawText(QRectF(c.x() - 60, c.y() - 10, 120, 20), Qt::AlignCenter, name);
    }
  }

 private:
  double x0_ = 0, y0_ = 0, k_ = 1;
  std::pair<PictureLine, PictureLine> from_, to_;
  bool dragging_ = false;
};

}  // namespace

// Lane trialwalk2: the use a room's name says by itself; empty when it does not (和室 may be a bedroom or a living room).
QString useOfRoomName(const QString& name) {
  static const std::vector<std::pair<QString, QString>> words = {
      {QStringLiteral("LDK"), QStringLiteral("居間・食事室・台所")}, {QStringLiteral("DK"), QStringLiteral("食事室・台所")},
      {QStringLiteral("玄関・ホール"), QStringLiteral("玄関・廊下")}, {QStringLiteral("ホール・階段"), QStringLiteral("廊下・階段")},
      {QStringLiteral("トイレ"), QStringLiteral("便所")}, {QStringLiteral("便所"), QStringLiteral("便所")},
      {QStringLiteral("浴室"), QStringLiteral("浴室")}, {QStringLiteral("洗面"), QStringLiteral("洗面所")},
      {QStringLiteral("寝室"), QStringLiteral("寝室")}, {QStringLiteral("洋室"), QStringLiteral("寝室")},
      {QStringLiteral("子供室"), QStringLiteral("寝室")}, {QStringLiteral("居間"), QStringLiteral("居間")},
      {QStringLiteral("リビング"), QStringLiteral("居間")}, {QStringLiteral("台所"), QStringLiteral("台所")},
      {QStringLiteral("キッチン"), QStringLiteral("台所")}, {QStringLiteral("玄関"), QStringLiteral("玄関")},
      {QStringLiteral("廊下"), QStringLiteral("廊下")}, {QStringLiteral("納戸"), QStringLiteral("納戸")},
      {QStringLiteral("収納"), QStringLiteral("収納")}, {QStringLiteral("押入"), QStringLiteral("収納")},
      // Lane blankwalk4: last, for 階段下収納 and 玄関ホール are said above.
      {QStringLiteral("ホール"), QStringLiteral("廊下")}, {QStringLiteral("階段"), QStringLiteral("階段")}};
  for (const auto& [word, use] : words)
    if (name.contains(word)) return use;
  return {};
}

namespace {

// Lane trialwalk2: rows copied from a table (a web page's, a spreadsheet's: tabs; the guide's own text: |), its headings and
// rules left out. Empty when the words are no table.
std::vector<QStringList> rowsOfTable(const QString& text) {
  std::vector<QStringList> out;
  // base499: one column of a spreadsheet has no tab in it: more than one line is its cells, an empty one between them too.
  if (!text.contains(QLatin1Char('\t')) && !text.contains(QLatin1Char('|'))) {
    QStringList lines = QString(text).remove(QLatin1Char('\r')).split(QLatin1Char('\n'));
    while (!lines.isEmpty() && lines.back().trimmed().isEmpty()) lines.removeLast();
    if (lines.size() < 2) return {};
    if (lines.front().trimmed() == QStringLiteral("室名")) lines.removeFirst();
    for (const QString& line : lines) out.push_back({line.trimmed()});
    return out;
  }
  static const QRegularExpression rule(QStringLiteral("^[|:\\-\\s]+$"));
  for (QString line : text.split(QLatin1Char('\n'))) {
    line.remove(QLatin1Char('\r'));
    if (line.trimmed().isEmpty() || rule.match(line).hasMatch()) continue;
    QStringList cells;
    if (line.contains(QLatin1Char('\t'))) {
      cells = line.split(QLatin1Char('\t'));
    } else if (line.trimmed().startsWith(QLatin1Char('|'))) {
      line = line.trimmed().mid(1);
      if (line.endsWith(QLatin1Char('|'))) line.chop(1);
      cells = line.split(QLatin1Char('|'));
    } else {
      return {};
    }
    for (QString& c : cells) c = c.remove(QLatin1Char('`')).trimmed();  // (the guide's cells are quoted with them)
    if (cells.front() == QStringLiteral("室名")) continue;
    out.push_back(cells);
  }
  return out;
}

// Lane dpi175: also from a cell being written in (double-clicked, or after a drag on the picture): its editor took the whole
// table into the one cell. A text that is no table still goes into the cell as usual.
class PasteRows : public QObject {
 public:
  PasteRows(QObject* parent, QTableWidget* table, std::function<bool(const QString&)> paste)
      : QObject(parent), table_(table), paste_(std::move(paste)) {
    table_->installEventFilter(this);
    table_->viewport()->installEventFilter(this);  // the editors are its children
  }
  bool eventFilter(QObject* of, QEvent* event) override {
    if (of == table_->viewport()) {
      if (event->type() == QEvent::ChildAdded)
        if (QObject* child = static_cast<QChildEvent*>(event)->child(); child->isWidgetType()) child->installEventFilter(this);
      return false;
    }
    if (event->type() != QEvent::KeyPress || !static_cast<QKeyEvent*>(event)->matches(QKeySequence::Paste)) return false;
    const QString text = QApplication::clipboard()->text();
    if (rowsOfTable(text).empty()) return false;
    if (of != table_) {  // the editor goes first, or its words would be written over the pasted ones
      QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
      QApplication::sendEvent(of, &escape);
    }
    return paste_(text);
  }

 private:
  QTableWidget* table_;
  std::function<bool(const QString&)> paste_;
};

json cellValue(const QTableWidgetItem* item) {
  const QString t = item ? item->text().trimmed() : QString();
  bool number = false;
  const double v = t.toDouble(&number);
  if (number) return v;
  return t.toStdString();
}
// 「南 窓 1650、寝室へ 戸、東 掃出し」: a side (南・北・東・西) or a room (…へ), what (窓・戸・引戸・掃出し・開口＝戸なし), a width
// (×height), and where its middle is: @X3 (a grid line) or @2730 (mm); lane guidefix1 (docs/lanes/guide2.md 不具合 10).
std::optional<json> layoutOpeningsFromWords(const QString& words, QString* error) {
  json out = json::array();
  static const QRegularExpression split(QStringLiteral("[、,;；，]"));
  static const QRegularExpression one(QStringLiteral("^\\s*(?:(南|北|東|西)|(.+?)へ)\\s*(窓|玄関ドア|玄関戸|ドア|戸なし|戸|引戸|掃出し|掃き出し|開口)?\\s*"
                                                    "(?:(\\d+)(?:\\s*[x×X]\\s*(\\d+))?)?\\s*(?:[@＠]\\s*([^\\s@＠]+))?\\s*$"));
  for (const QString& part : words.split(split, Qt::SkipEmptyParts)) {
    if (part.trimmed().isEmpty()) continue;
    const auto m = one.match(part);
    if (!m.hasMatch()) {
      if (error) *error = QObject::tr("開口「%1」が読めません（例：南 窓 1650、南 窓 780×900 @X3、寝室へ 戸、廊下へ 開口 780）").arg(part.trimmed());
      return std::nullopt;
    }
    json o = json::object();
    static const std::map<QString, std::string> sides = {{QStringLiteral("南"), "south"}, {QStringLiteral("北"), "north"},
                                                         {QStringLiteral("東"), "east"}, {QStringLiteral("西"), "west"}};
    if (!m.captured(1).isEmpty()) o["side"] = sides.at(m.captured(1));
    else o["to"] = m.captured(2).trimmed().toStdString();
    const QString what = m.captured(3);
    if (what == QStringLiteral("窓")) o["kind"] = "window";
    else if (what == QStringLiteral("戸") || what == QStringLiteral("玄関ドア") || what == QStringLiteral("玄関戸") || what == QStringLiteral("ドア")) o["kind"] = "door";  // lane blankwalk4: as they are said
    else if (what == QStringLiteral("引戸")) o["kind"] = "door", o["fitting"] = {{"type", "sliding_single"}};
    else if (what == QStringLiteral("開口") || what == QStringLiteral("戸なし")) o["kind"] = "door", o["no_fitting"] = true;
    else if (what.startsWith(QStringLiteral("掃"))) o["kind"] = "window", o["sill"] = 0, o["height"] = 1800, o["width"] = 1690;
    if (!m.captured(4).isEmpty()) o["width"] = m.captured(4).toDouble();
    if (!m.captured(5).isEmpty()) o["height"] = m.captured(5).toDouble();
    if (const QString at = m.captured(6); !at.isEmpty()) {
      bool number = false;
      const double mm = at.toDouble(&number);
      // Lane codereview2: as written when it has a letter that is not X / Y's (「Aa」, 例題I); 「x3」 is X3 as before.
      static const QRegularExpression usual(QStringLiteral("^[xy][0-9]+$"));
      o["at"] = number ? json(mm) : json((usual.match(at).hasMatch() ? at.toUpper() : at).toStdString());
    }
    out.push_back(std::move(o));
  }
  return out;
}
}  // namespace

void MainWindow::showLayoutStoreyDialog() {
  if (auto* open = findChild<QDialog*>(QStringLiteral("layoutStoreyDialog")); open && open->isVisible()) {  // lane guidefix1: one window
    open->raise();
    open->activateWindow();
    return;
  }
  auto* dialog = new QDialog(this);
  dialog->setObjectName(QStringLiteral("layoutStoreyDialog"));
  dialog->setAttribute(Qt::WA_DeleteOnClose);
  dialog->setWindowTitle(tr("間取りから壁・開口・室を作る"));
  auto* layout = new QVBoxLayout(dialog);
  auto* intro = new DetailNote(tr("室を 1 行ずつ書くと、壁・開口・室をまとめて作ります。例：「南 窓 1650、寝室へ 戸、東 掃出し」"),
                             tr("外周に外壁、2 つの室が接する線に内壁を 1 枚、開口と室（用途）まで 1 回で作ります。辺は通り芯の名前（X1 など）か mm。\n同じ辺に 2 つ以上なら、真ん中の位置を @ で：「南 窓 1650 @X3、南 窓 780×900 @5005」。戸の無い開口は「廊下へ 開口 780」。\nL 形の室は、足りない四角を次の行に「〃」で続けます（「室の続き（L 形）」）。\n右の図をドラッグすると四辺が入ります。ほかの表をコピーして、表の行を押し Ctrl+V でもまとめて入ります。"), dialog);
  layout->addWidget(intro);
  auto* top = new QHBoxLayout;
  auto* level = new QComboBox(dialog);
  level->setObjectName(QStringLiteral("layoutStoreyLevel"));
  for (const doc::FloorLevel& l : modeler_.levels())
    level->addItem(QStringLiteral("%1（%2）").arg(QString::fromStdString(l.name)).arg(l.elevation), QString::fromStdString(l.id));
  // Lane uxwalk1: it opened at the lowest level, GL, and the ground floor was made on the ground. It opens at the lowest storey
  // (1FL, 2FL...) with no room yet: 1FL first, then 2FL for the next.
  {
    std::set<std::string> withRooms;
    for (const doc::RoomRow& r : doc::roomSchedule(modeler_.document()).rows) withRooms.insert(r.level);
    int first = -1, empty = -1;
    for (int i = 0; i < static_cast<int>(modeler_.levels().size()); ++i) {
      const std::string& name = modeler_.levels()[static_cast<std::size_t>(i)].name;
      if (!doc::isFloorLevelName(name)) continue;
      if (first < 0) first = i;
      if (empty < 0 && !withRooms.count(name)) empty = i;
    }
    if (first >= 0) level->setCurrentIndex(empty >= 0 ? empty : first);
  }
  if (level->count() == 0) level->addItem(tr("Z=0（レベルなし）"), QString());
  auto* height = new QSpinBox(dialog);
  height->setObjectName(QStringLiteral("layoutStoreyHeight"));
  height->setRange(0, 10000);
  height->setSingleStep(10);
  height->setSpecialValueText(tr("次のレベルまで"));
  height->setSuffix(tr(" mm"));
  height->setValue(level->count() > 0 && !modeler_.levels().empty() ? 0 : 2800);
  top->addWidget(new QLabel(tr("階"), dialog));
  top->addWidget(level, 1);
  top->addWidget(new QLabel(tr("壁の高さ"), dialog));
  top->addWidget(height);
  // Lane blankwalk4: a storey with no level over it has no height of its own to take: refused only once the whole table was
  // written. It starts at the height the storey below has (2800 with none), which is seen and can be changed.
  const auto startHeight = [this, level, height] {
    const auto& levels = modeler_.levels();
    const int at = level->currentIndex();
    if (at < 0 || at >= static_cast<int>(levels.size())) return;
    const double z = levels[static_cast<std::size_t>(at)].elevation;
    double over = 1e300, below = 1e300;
    for (const doc::FloorLevel& l : levels) {
      if (l.elevation > z + 1.0) over = std::min(over, l.elevation - z);
      if (l.elevation < z - 1.0 && doc::floorLevelStorey(l.name) != 0) below = std::min(below, z - l.elevation);
    }
    height->setValue(over < 1e300 ? 0 : below < 1e300 ? static_cast<int>(std::lround(below)) : 2800);
  };
  startHeight();
  // Lane blankwalk4: the ceiling's height of every room of the table, given once (each room was selected for it in stage 4).
  auto* ceiling = new QSpinBox(dialog);
  ceiling->setObjectName(QStringLiteral("layoutStoreyCeiling"));
  ceiling->setRange(0, 10000);
  ceiling->setSingleStep(50);
  ceiling->setSpecialValueText(tr("後で室ごとに"));
  ceiling->setSuffix(tr(" mm"));
  ceiling->setValue(2400);
  ceiling->setToolTip(tr("この表の室に入れる天井の高さ（床から天井まで）。違う室は、後で室を選んで属性で直します"));
  top->addWidget(new QLabel(tr("天井の高さ"), dialog));
  top->addWidget(ceiling);
  layout->addLayout(top);
  auto* body = new QHBoxLayout;
  auto* table = new QTableWidget(0, 7, dialog);
  table->setObjectName(QStringLiteral("layoutStoreyRooms"));
  table->setHorizontalHeaderLabels({tr("室名"), tr("用途"), tr("西"), tr("南"), tr("東"), tr("北"), tr("開口")});
  table->horizontalHeader()->setSectionResizeMode(6, QHeaderView::Stretch);
  // Lane uxwalk1: seven columns of 100 left 30 px for the openings, the longest words of the row.
  table->setColumnWidth(0, 110);
  table->setColumnWidth(1, 110);
  for (int c = 2; c < 6; ++c) table->setColumnWidth(c, 52);
  const auto addRow = [table] {
    table->insertRow(table->rowCount());
    for (int c = 0; c < table->columnCount(); ++c) table->setItem(table->rowCount() - 1, c, new QTableWidgetItem);
  };
  addRow();
  const auto words = [table](int r, int c) { return table->item(r, c) ? table->item(r, c)->text().trimmed() : QString(); };
  const auto blankRow = [words](int r) {
    for (int c = 0; c < 7; ++c)
      if (!words(r, c).isEmpty()) return false;
    return true;
  };
  const auto write = [table](int r, int c, const QString& text) {
    if (!table->item(r, c)) table->setItem(r, c, new QTableWidgetItem);
    table->item(r, c)->setText(text);
  };
  // Lane trialwalk2: a row always waits under the last one written by hand, and a name that says its use fills it in (it can be
  // written over; one emptied by the person stays empty).
  connect(table->itemDelegate(), &QAbstractItemDelegate::commitData, dialog, [=](QWidget* editor) {
    // The cell written, not the current one: a drag on the picture has already gone on to the next row by now.
    // (A little inside its corner: a frame may stand a pixel over the cell's edge.)
    QModelIndex cell = table->indexAt(editor->pos() + QPoint(4, 4));
    if (!cell.isValid()) cell = table->currentIndex();
    const int row = cell.row(), column = cell.column();
    QTimer::singleShot(0, dialog, [=] {
      if (column == 0 && row >= 0 && row < table->rowCount() && words(row, 1).isEmpty())
        if (const QString use = useOfRoomName(words(row, 0)); !use.isEmpty()) write(row, 1, use);
      if (table->rowCount() == 0 || !blankRow(table->rowCount() - 1)) addRow();
    });
  });
  // Ctrl+V on the table: rows copied from another table, from the row chosen on.
  new PasteRows(dialog, table, [=](const QString& text) {
    const auto rows = rowsOfTable(text);
    if (rows.empty()) return false;
    int at = std::max(0, table->currentRow());
    const int left = rows.front().size() >= 6 ? 0 : std::max(0, table->currentColumn());
    for (const QStringList& cells : rows) {
      while (table->rowCount() <= at) addRow();
      for (int c = 0; c < cells.size() && left + c < table->columnCount(); ++c) write(at, left + c, cells[c]);
      ++at;
    }
    if (!blankRow(table->rowCount() - 1)) addRow();
    return true;
  });
  auto* picture = new LayoutPicture(dialog);
  for (const doc::Object& o : modeler_.document().objects()) {  // the grid, when it stands square to the axes
    const doc::GridSpec* grid = modeler_.gridSpec(o.id);
    if (!grid) continue;
    const gp_Trsf world = modeler_.document().worldTransform(o);
    const gp_Vec east = gp_Vec(1, 0, 0).Transformed(world), north = gp_Vec(0, 1, 0).Transformed(world);
    if (std::abs(east.X() - 1) > 1e-6 || std::abs(north.Y() - 1) > 1e-6) continue;
    for (const doc::GridAxis& a : grid->x) picture->gridX.push_back({QString::fromStdString(a.name), gp_Pnt(a.offset, 0, 0).Transformed(world).X()});
    for (const doc::GridAxis& a : grid->y) picture->gridY.push_back({QString::fromStdString(a.name), gp_Pnt(0, a.offset, 0).Transformed(world).Y()});
    break;
  }
  for (auto* lines : {&picture->gridX, &picture->gridY})
    std::sort(lines->begin(), lines->end(), [](const PictureLine& a, const PictureLine& b) { return a.at < b.at; });
  const auto lowerWalls = [this, level, picture] {
    picture->below.clear();
    const auto& levels = modeler_.levels();
    const int at = level->currentIndex();
    std::optional<double> z;
    for (const doc::FloorLevel& l : levels)
      if (at >= 0 && at < static_cast<int>(levels.size()) && doc::floorLevelStorey(l.name) != 0 && l.elevation < levels[static_cast<std::size_t>(at)].elevation - 1.0 && (!z || l.elevation > *z))
        z = l.elevation;
    if (z)
      for (const doc::Object& o : modeler_.document().objects()) {
        const auto line = doc::Modeler::wallReferenceLine(modeler_.document(), o);
        if (line && std::abs(modeler_.document().worldBounds(o).CornerMin().Z() - *z) < 300.0)
          picture->below.push_back({QPointF(line->first.X(), line->first.Y()), QPointF(line->second.X(), line->second.Y())});
      }
    picture->update();
  };
  lowerWalls();
  connect(level, qOverload<int>(&QComboBox::currentIndexChanged), dialog, [startHeight, lowerWalls] {
    startHeight();
    lowerWalls();
  });
  picture->rooms = [=] {
    std::vector<PictureRoom> out;
    const auto side = [&](int r, int c) -> std::optional<double> {
      const QString t = words(r, c);
      bool number = false;
      if (const double v = t.toDouble(&number); number) return v;
      for (const PictureLine& l : c % 2 == 0 ? picture->gridX : picture->gridY)  // 2 west, 3 south, 4 east, 5 north
        if (l.name.compare(t, Qt::CaseInsensitive) == 0) return l.at;
      return std::nullopt;
    };
    for (int r = 0; r < table->rowCount(); ++r) {
      const auto w = side(r, 2), s = side(r, 3), e = side(r, 4), n = side(r, 5);
      if (w && s && e && n) out.push_back({words(r, 0), std::min(*w, *e), std::min(*s, *n), std::max(*w, *e), std::max(*s, *n)});
    }
    return out;
  };
  // A drag: the four sides of the row chosen when it has none yet, else of the first row without any; then its name is typed.
  picture->dragged = [=](const PictureLine& west, const PictureLine& south, const PictureLine& east, const PictureLine& north) {
    const auto open = [&](int r) {
      for (int c = 2; c < 6; ++c)
        if (!words(r, c).isEmpty()) return false;
      return true;
    };
    int row = table->currentRow();
    if (row < 0 || row >= table->rowCount() || !open(row)) {
      row = 0;
      while (row < table->rowCount() && !open(row)) ++row;
      if (row == table->rowCount()) addRow();
    }
    write(row, 2, west.name), write(row, 3, south.name), write(row, 4, east.name), write(row, 5, north.name);
    table->setCurrentCell(row, 0);
    table->setFocus();
    if (words(row, 0).isEmpty()) table->editItem(table->item(row, 0));
  };
  connect(table, &QTableWidget::itemChanged, dialog, [=](QTableWidgetItem* item) {  // lane blankwalk4: a name pasted or set says its use too
    if (item->column() == 0 && words(item->row(), 1).isEmpty())
      if (const QString use = useOfRoomName(item->text().trimmed()); !use.isEmpty()) write(item->row(), 1, use);
  });
  connect(table, &QTableWidget::itemChanged, picture, [picture] {
    picture->plan = json();  // the walls worked out were of the table before
    picture->update();
  });
  body->addWidget(table, 3);
  body->addWidget(picture, 2);
  layout->addLayout(body, 1);
  auto* rows = new QHBoxLayout;
  auto* add = new QPushButton(tr("室を足す"), dialog);
  add->setObjectName(QStringLiteral("layoutStoreyAddRow"));
  auto* more = new QPushButton(tr("室の続き（L 形）"), dialog);  // lane guidefix1 (不具合 10)
  more->setObjectName(QStringLiteral("layoutStoreyAddPart"));
  more->setToolTip(tr("すぐ上の行の室に、もう 1 つ四角を足します（L 形・凸形の室。2 つの四角は辺で接するように書きます）"));
  auto* remove = new QPushButton(tr("選んだ室を外す"), dialog);
  remove->setObjectName(QStringLiteral("layoutStoreyRemoveRow"));
  auto* check = new QPushButton(tr("間取りを確かめる"), dialog);
  check->setObjectName(QStringLiteral("layoutStoreyPreview"));
  auto* others = new QComboBox(dialog);
  others->setObjectName(QStringLiteral("layoutStoreyOthers"));
  others->addItem(tr("間取りに無い壁：（確かめると出ます）"), QString());
  others->addItem(tr("間取りに無い壁は残す"), QStringLiteral("keep"));
  others->addItem(tr("間取りに無い壁は消す"), QStringLiteral("remove"));
  others->setEnabled(false);
  rows->addWidget(add);
  rows->addWidget(more);
  rows->addWidget(remove);
  rows->addStretch(1);
  rows->addWidget(others);
  rows->addWidget(check);
  layout->addLayout(rows);
  auto* message = new QLabel(dialog);
  message->setObjectName(QStringLiteral("layoutStoreyMessage"));
  message->setWordWrap(true);
  layout->addWidget(message);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, dialog);
  auto* make = buttons->addButton(tr("作る（青いプレビュー）"), QDialogButtonBox::AcceptRole);
  make->setObjectName(QStringLiteral("layoutStoreyMake"));
  layout->addWidget(buttons);
  connect(add, &QPushButton::clicked, dialog, [=] {
    const int last = table->rowCount() - 1;
    if (last < 0 || !blankRow(last)) addRow();  // the one waiting is the new one
    table->setCurrentCell(table->rowCount() - 1, 0);
  });
  connect(more, &QPushButton::clicked, dialog, [table] {  // under the chosen row (its room, and what already goes on with it)
    int at = table->currentRow() < 0 ? table->rowCount() : table->currentRow() + 1;
    while (at > 1 && (!table->item(at - 1, 0) || table->item(at - 1, 0)->text().trimmed().isEmpty())) --at;  // not under the row that waits
    while (at < table->rowCount() && table->item(at, 0) && table->item(at, 0)->text().trimmed() == QStringLiteral("〃")) ++at;
    table->insertRow(at);
    for (int c = 0; c < table->columnCount(); ++c) table->setItem(at, c, new QTableWidgetItem(c == 0 ? QStringLiteral("〃") : QString()));
    table->setCurrentCell(at, 2);
  });
  connect(remove, &QPushButton::clicked, dialog, [table] {
    if (table->currentRow() >= 0) table->removeRow(table->currentRow());
  });

  // The command from the table (nullopt: told why in the message).
  const auto args = [this, table, level, height, ceiling, others, message]() -> std::optional<json> {
    json a = json::object();
    if (!level->currentData().toString().isEmpty()) a["level"] = level->currentData().toString().toStdString();
    else a["base"] = 0;
    if (height->value() > 0) a["height"] = height->value();
    json rooms = json::array();
    for (int r = 0; r < table->rowCount(); ++r) {
      const QString name = table->item(r, 0) ? table->item(r, 0)->text().trimmed() : QString();
      if (name.isEmpty()) {
        for (int c = 1; c < table->columnCount(); ++c)  // lane guidefix1: a row written but for its name was left out in silence
          if (table->item(r, c) && !table->item(r, c)->text().trimmed().isEmpty()) {
            message->setText(tr("%1 行目に室名がありません（上の室の続きなら「〃」）").arg(r + 1));
            return std::nullopt;
          }
        continue;
      }
      const json rect = {cellValue(table->item(r, 2)), cellValue(table->item(r, 3)), cellValue(table->item(r, 4)), cellValue(table->item(r, 5))};
      if (name == QStringLiteral("〃")) {  // the room above goes on
        if (rooms.empty()) {
          message->setText(tr("%1 行目の「〃」の上に、続ける室がありません").arg(r + 1));
          return std::nullopt;
        }
        json& room = rooms.back();
        if (room.contains("rect")) room["rects"] = json::array({room.at("rect")}), room.erase("rect");
        room["rects"].push_back(rect);
        QString why;
        const auto openings = layoutOpeningsFromWords(table->item(r, 6) ? table->item(r, 6)->text() : QString(), &why);
        if (!openings) {
          message->setText(tr("%1：%2").arg(QString::fromStdString(room.value("name", std::string())), why));
          return std::nullopt;
        }
        if (!room.contains("openings") && !openings->empty()) room["openings"] = json::array();
        for (const json& o : *openings) room["openings"].push_back(o);
        continue;
      }
      json room = {{"name", name.toStdString()}, {"rect", rect}};
      if (const QString use = table->item(r, 1) ? table->item(r, 1)->text().trimmed() : QString(); !use.isEmpty()) room["use"] = use.toStdString();
      QString why;
      const auto openings = layoutOpeningsFromWords(table->item(r, 6) ? table->item(r, 6)->text() : QString(), &why);
      if (!openings) {
        message->setText(tr("%1：%2").arg(name, why));
        return std::nullopt;
      }
      if (!openings->empty()) room["openings"] = *openings;
      if (ceiling->value() > 0) room["finish"] = {{"ceiling_height", ceiling->value()}};
      rooms.push_back(std::move(room));
    }
    if (rooms.empty()) {
      message->setText(tr("室を 1 つ以上書きます（室名と、西・南・東・北の辺）"));
      return std::nullopt;
    }
    a["rooms"] = rooms;
    if (others->isEnabled() && !others->currentData().toString().isEmpty()) a["others"] = others->currentData().toString().toStdString();
    return a;
  };
  connect(check, &QPushButton::clicked, dialog, [this, args, picture, message, others] {
    auto a = args();
    if (!a) return;
    (*a)["preview"] = true;
    const json r = json::parse(aiBridge_->executeForPerson(json{{"command", "layout_storey"}, {"args", *a}}.dump()));
    if (!r.value("ok", false)) {
      message->setText(userMessage(QString::fromStdString(r.value("error", std::string("間取りを読めません")))));
      picture->plan = json();
      picture->update();
      return;
    }
    const json& plan = r.at("result");
    picture->plan = plan;
    picture->update();
    int outer = 0, inner = 0;
    for (const json& w : plan.at("walls")) ++(w.value("exterior", false) ? outer : inner);
    // Lane uxwalk1: the types by the names of the wall's list, not by their codes (exterior_siding).
    const auto* types = findChild<QComboBox*>(QStringLiteral("architectureWallType"));
    const auto typeName = [&](const char* key) {
      const QString code = QString::fromStdString(plan.at("wall_types").value(key, std::string()));
      const int at = types ? types->findData(code) : -1;
      return at >= 0 ? types->itemText(at) : code;
    };
    QString text = tr("外壁 %1 本・内壁 %2 本（%3・%4）、開口 %5、室 %6。")
                       .arg(outer)
                       .arg(inner)
                       .arg(typeName("exterior"))
                       .arg(typeName("interior"))
                       .arg(plan.at("openings").size())
                       .arg(plan.at("rooms").size());
    if (!plan.at("kept_walls").empty()) text += tr("今ある壁 %1 枚はそのまま使います。").arg(plan.at("kept_walls").size());
    const bool asked = !plan.at("not_in_plan").empty();
    others->setEnabled(asked);
    if (asked) {
      QStringList names;
      for (const json& w : plan.at("not_in_plan")) names << QString::fromStdString(w.value("name", std::string()));
      text += tr("間取りに無い壁が %1 枚あります（%2）：残すか消すかを選んでから作ります。").arg(names.size()).arg(names.join(QStringLiteral("・")));
      if (others->currentData().toString().isEmpty()) others->setCurrentIndex(1);
    } else {
      others->setCurrentIndex(0);
    }
    message->setText(text);
  });
  connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
  connect(make, &QPushButton::clicked, dialog, [this, dialog, args, check, message, others, level] {
    check->click();  // the plan as it is now (and the question about walls not in it)
    auto a = args();
    if (!a) return;
    if (others->isEnabled() && others->currentData().toString().isEmpty()) {
      message->setText(tr("間取りに無い壁を残すか消すかを選びます"));
      return;
    }
    json probe = *a;
    probe["preview"] = true;
    const json tried = json::parse(aiBridge_->executeForPerson(json{{"command", "layout_storey"}, {"args", probe}}.dump()));
    if (!tried.value("ok", false)) return;  // told by the check
    const json request = {{"command", "propose"},
                          {"args", {{"commands", json::array({json{{"command", "layout_storey"}, {"args", *a}}})},
                                    {"description", "間取りから壁・開口・室を作るプレビュー"}}}};
    const QScopedValueRollback<bool> person(personAsks_, true);  // docs/lanes/uxreview1.md: not 「AI の提案」
    const json response = json::parse(aiBridge_->executeForPerson(request.dump()));
    if (!response.value("ok", false)) {
      message->setText(QString::fromStdString(response.value("error", std::string("プレビューできません"))));
      return;
    }
    // Lane trialwalk1: 2FL's walls previewed in the plan of 1FL are above its cut: nothing blue was seen. The plan goes to the
    // storey previewed (3D stays as it is).
    if (viewport_->planCut())
      for (const doc::FloorLevel& l : modeler_.levels())
        if (QString::fromStdString(l.id) == level->currentData().toString() && std::abs(*viewport_->planCut() - (l.elevation + 1100)) > 1) {
          showPlanAt(l.elevation, QString::fromStdString(l.name));
          break;
        }
    const json& plan = tried.at("result");
    proposalLabel_->setText(tr("間取りから壁 %1 本・開口 %2・室 %3 を作るプレビュー — 「適用」で確定（Ctrl+Z で 1 回で戻せます）、「却下」で取り消し")
                                .arg(plan.at("walls").size())
                                .arg(plan.at("openings").size())
                                .arg(plan.at("rooms").size()));
    setStatus(tr("間取りから作る壁・開口・室を青色でプレビューしています。確かめて「適用」を押します"));
    dialog->accept();
  });
  dialog->resize(1100, 560);
  dialog->show();
}
}  // namespace sbr::app
