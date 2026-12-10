// Lane f6 (docs/lanes/f6.md): the paper's layout finished by hand, on the screen (SheetLayoutDialog.h).
#include "SheetLayoutDialog.h"

#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QCursor>
#include <QDialogButtonBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QImage>
#include <QLabel>
#include <QLineF>
#include <QListWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPolygonF>
#include <QPushButton>
#include <QResizeEvent>
#include <QShortcut>
#include <QSignalBlocker>
#include <QTimer>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <future>
#include <map>
#include <nlohmann/json.hpp>
#include <utility>
#include <vector>

#include "DrawingExport.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/DrawingStyle.h"
#include "sbr/doc/LabelEdits.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SheetScales.h"

namespace sbr::app {

namespace {

constexpr double kPi = 3.14159265358979323846;

// A box on the paper (mm from its lower left, y up).
struct PaperBox {
  double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
  bool empty() const { return x0 > x1; }
  void add(double x, double y) {
    x0 = std::min(x0, x), y0 = std::min(y0, y);
    x1 = std::max(x1, x), y1 = std::max(y1, y);
  }
  void add(const PaperBox& b) {
    if (b.empty()) return;
    add(b.x0, b.y0), add(b.x1, b.y1);
  }
  QPointF centre() const { return QPointF((x0 + x1) / 2, (y0 + y1) / 2); }
};

// The words' box as the sheet's own estimate (a full-width character its height wide, others 0.6), turned by its angle.
PaperBox boxOf(const draw::Item& item, double s) {
  PaperBox box;
  if (item.points.empty()) return box;
  double n = 0;
  for (std::size_t i = 0; i < item.text.size(); ++i) {
    const unsigned char c = static_cast<unsigned char>(item.text[i]);
    if ((c & 0xC0) == 0x80) continue;
    n += c >= 0xE0 ? 1.0 : 0.6;
  }
  const double w = n * item.height, h = item.height;
  const double lx = -w * item.hAlign / 2.0, ly = item.vAlign == 1 ? -h / 2 : item.vAlign == 2 ? -h : 0.0;
  const double ca = std::cos(item.angle), sa = std::sin(item.angle);
  const double px = item.points.front().X() / s, py = item.points.front().Y() / s;
  for (const auto& [x, y] : {std::pair{lx, ly}, std::pair{lx + w, ly}, std::pair{lx + w, ly + h}, std::pair{lx, ly + h}})
    box.add(px + x * ca - y * sa, py + x * sa + y * ca);
  return box;
}

QString kindName(const std::string& kind) {
  static const std::map<std::string, QString> names{
      {"member", QStringLiteral("部材の符号")}, {"mark", QStringLiteral("印・注記")},     {"room", QStringLiteral("室名")},
      {"opening", QStringLiteral("開口の符号")}, {"grid", QStringLiteral("通り芯の記号")}, {"level", QStringLiteral("レベル")},
      {"dimension", QStringLiteral("寸法の値")}, {"table", QStringLiteral("表（題名をつかむと表ごと動く）")},
      {"airflow", QStringLiteral("空気の流れ")}, {"text", QStringLiteral("図の字")},       {"note", QStringLiteral("紙の注記")},
      {"cell", QStringLiteral("表・枠の字")},    {"view", QStringLiteral("図（図の名前をつかむと図ごと動く）")}};
  const auto it = names.find(kind);
  return it == names.end() ? QString::fromStdString(kind) : it->second;
}

// The bent leader of a word as the sheet draws it (DrawingSheet.cpp bentLeader), on the paper (mm).
struct Bent {
  bool has = false;
  QPointF point, knee, start;
  int angle = 45, side = 0;
  double middle = 0;  // the words' middle across
};

// The paper, large: the sheet painted once into a picture, the marks of the pointer over it.
class Canvas : public QWidget {
 public:
  explicit Canvas(QWidget* parent = nullptr) : QWidget(parent) {
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setMinimumSize(520, 380);
    setObjectName(QStringLiteral("sheetLayoutCanvas"));
  }

  const draw::Sheet* sheet = nullptr;
  std::string selected, hovered;
  bool marks = true;
  int projectAngle = 45;
  std::function<draw::LabelEdit(const std::string&)> editOf;
  std::function<void(const std::string&)> onSelect;
  std::function<void(const std::string&)> onHover;
  std::function<void(const std::string& key, QPointF offsetMm, QPointF byMm)> onMove;
  std::function<void(const std::string& key, int angle, int side)> onLeader;
  std::function<void(const std::string& key, const QPoint& global)> onMenu;

  void setSheet(const draw::Sheet* s, bool keepView) {
    sheet = s;
    if (!keepView) zoom_ = 1.0, pan_ = QPointF();
    picture_ = QPixmap();
    update();
  }
  void repaintSheet() {
    picture_ = QPixmap();
    update();
  }
  void fit() {
    zoom_ = 1.0;
    pan_ = QPointF();
    repaintSheet();
  }

  double scaleOfSheet() const { return sheet && sheet->scale > 0 ? sheet->scale : 1.0; }
  // Paper mm (y up) <-> the widget's pixels.
  double k() const {
    if (!sheet) return 1.0;
    return std::min((width() - 16.0) / sheet->paperWidth, (height() - 16.0) / sheet->paperHeight) * zoom_;
  }
  QPointF origin() const {
    if (!sheet) return QPointF();
    return QPointF((width() - sheet->paperWidth * k()) / 2, (height() - sheet->paperHeight * k()) / 2) + pan_;
  }
  QPointF toWidget(const QPointF& paper) const {
    const QPointF o = origin();
    return QPointF(o.x() + paper.x() * k(), o.y() + (sheet->paperHeight - paper.y()) * k());
  }
  QPointF toPaper(const QPointF& widget) const {
    const QPointF o = origin();
    return QPointF((widget.x() - o.x()) / k(), sheet->paperHeight - (widget.y() - o.y()) / k());
  }
  QRectF toWidget(const PaperBox& b) const { return QRectF(toWidget(QPointF(b.x0, b.y1)), toWidget(QPointF(b.x1, b.y0))); }

  // The lines of a word (the items that share its key).
  std::vector<const draw::Item*> linesOf(const std::string& key) const {
    std::vector<const draw::Item*> out;
    if (!sheet || key.empty()) return out;
    for (const draw::Item& i : sheet->items)
      if (i.kind == draw::Item::Kind::Text && i.labelKey == key && !i.points.empty()) out.push_back(&i);
    return out;
  }
  PaperBox wordBox(const std::string& key) const {
    PaperBox box;
    for (const draw::Item* i : linesOf(key)) box.add(boxOf(*i, scaleOfSheet()));
    return box;
  }
  std::string wordAt(const QPointF& widget) const {
    if (!sheet) return {};
    const QPointF at = toPaper(widget);
    const double s = scaleOfSheet(), reach = std::max(0.6, 4.0 / k());  // 4 pixels round the words at least
    std::string best;
    double bestArea = 1e300;
    for (const draw::Item& i : sheet->items) {
      if (i.kind != draw::Item::Kind::Text || i.labelKey.empty() || i.points.empty() || i.text.empty()) continue;
      const PaperBox b = boxOf(i, s);
      if (at.x() < b.x0 - reach || at.x() > b.x1 + reach || at.y() < b.y0 - reach || at.y() > b.y1 + reach) continue;
      const double area = (b.x1 - b.x0) * (b.y1 - b.y0);
      if (area < bestArea) best = i.labelKey, bestArea = area;  // the smaller word of two on one another
    }
    return best;
  }
  // The word's bent leader, when the sheet drew one from the point it names; as it would be with `angle` and `side`.
  Bent bentOf(const std::string& key, int angle = -1, int side = -1) const {
    Bent b;
    const auto lines = linesOf(key);
    if (lines.empty()) return b;
    const double s = scaleOfSheet();
    const draw::Item& first = *lines.front();
    b.point = QPointF(first.labelAnchor.X() / s, first.labelAnchor.Y() / s);
    // The first line's anchor is the point named; a later line's is as far from it as that line is from the first.
    for (const draw::Item* l : lines)
      if (l->labelLine == 0) b.point = QPointF(l->labelAnchor.X() / s, l->labelAnchor.Y() / s);
    for (const draw::Item& i : sheet->items) {
      if (i.kind != draw::Item::Kind::Line || i.pen != draw::Pen::Text || i.points.size() != 2) continue;
      for (const gp_Pnt2d& p : i.points)
        if (std::hypot(p.X() / s - b.point.x(), p.Y() / s - b.point.y()) < 0.6) b.has = true;
    }
    const draw::LabelEdit edit = editOf ? editOf(key) : draw::LabelEdit{};
    b.angle = angle >= 0 ? angle : edit.angle ? edit.angle : projectAngle;
    b.side = side >= 0 ? side : edit.side;
    const PaperBox box = wordBox(key);
    b.middle = (box.x0 + box.x1) / 2;
    const double y = (box.y0 + box.y1) / 2;
    const bool nearerLeft = b.point.x() < b.middle;
    const bool left = b.side == 1 || (b.side != 2 && nearerLeft);
    b.start = QPointF(left ? box.x0 - 1.0 : box.x1 + 1.0, y);
    const double dy = std::abs(y - b.point.y());
    std::vector<int> order{b.angle};
    for (const int g : doc::leaderAngles())
      if (g > b.angle) order.push_back(g);
    for (auto it = doc::leaderAngles().rbegin(); it != doc::leaderAngles().rend(); ++it)
      if (*it < b.angle) order.push_back(*it);
    b.knee = QPointF(b.point.x(), y);
    if (left != nearerLeft) {  // out of the end away from the point: the knee beyond that end (as bentLeader)
      b.knee.setX(b.start.x() + (left ? -1.5 : 1.5));
      for (const int g : order) {
        const double run = dy / std::tan(g * kPi / 180.0);
        const double x = b.point.x() + (left ? -run : run);
        if ((left && x <= b.start.x() - 1.5) || (!left && x >= b.start.x() + 1.5)) {
          b.knee.setX(x);
          break;
        }
      }
      return b;
    }
    for (const int g : order) {
      const double run = dy / std::tan(g * kPi / 180.0);
      const double x = b.point.x() + (left ? run : -run);
      if ((left && b.start.x() - x >= 1.5) || (!left && x - b.start.x() >= 1.5)) {
        b.knee.setX(x);
        break;
      }
    }
    return b;
  }

 protected:
  void paintEvent(QPaintEvent*) override {
    QPainter p(this);
    p.fillRect(rect(), QColor(0x8a, 0x8f, 0x96));
    if (!sheet) return;
    const qreal ratio = devicePixelRatioF();
    if (picture_.isNull() || picture_.size() != size() * ratio) {
      QImage image(size() * ratio, QImage::Format_RGB32);
      image.setDevicePixelRatio(ratio);
      image.fill(QColor(0x8a, 0x8f, 0x96));
      QPainter q(&image);
      const QPointF o = origin();
      renderSheet(q, *sheet, QRectF(o, QSizeF(sheet->paperWidth * k(), sheet->paperHeight * k())));
      q.end();
      picture_ = QPixmap::fromImage(image);
    }
    p.drawPixmap(0, 0, picture_);
    p.setRenderHint(QPainter::Antialiasing);
    const double s = scaleOfSheet();
    // What is by hand: a small orange corner on the word.
    if (marks) {
      p.setPen(Qt::NoPen);
      p.setBrush(QColor(0xf2, 0x8c, 0x1e));
      for (const draw::Item& i : sheet->items) {
        if (i.kind != draw::Item::Kind::Text || !i.byHand || i.labelKey.empty() || i.labelLine != 0 || i.text.empty()) continue;
        const QRectF r = toWidget(boxOf(i, s));
        const double e = std::clamp(r.height() * 0.6, 5.0, 10.0);
        const QPointF c = r.topLeft() + QPointF(-2, -2);
        p.drawPolygon(QPolygonF({c, c + QPointF(e, 0), c + QPointF(0, e)}));
      }
    }
    const auto frame = [&](const std::string& key, const QColor& line, const QColor& fill, double width) {
      p.setPen(QPen(line, width));
      p.setBrush(fill);
      for (const draw::Item* i : linesOf(key)) p.drawRect(toWidget(boxOf(*i, s)).adjusted(-2, -2, 2, 2));
    };
    // Under the pointer: lit (a word that can be grabbed).
    if (!hovered.empty() && hovered != selected && dragKey_.empty()) frame(hovered, QColor(0, 120, 215), QColor(0, 120, 215, 40), 1.0);
    // Chosen: framed, the point it names marked, the knee of its leader as a handle.
    if (!selected.empty() && !linesOf(selected).empty()) {
      frame(selected, QColor(0, 96, 200), QColor(0, 120, 215, 28), 2.0);
      const std::string kind = doc::labelKeyKind(selected);
      const Bent bent = kneeDrag_ ? bentOf(selected, dragAngle_, dragSide_) : bentOf(selected);
      const bool named = kind == "member" || kind == "mark" || kind == "room" || kind == "opening" || kind == "dimension" || bent.has;
      if (named) {
        p.setPen(QPen(QColor(0, 96, 200), 1.0));
        p.setBrush(Qt::white);
        p.drawEllipse(toWidget(bent.point), 3.5, 3.5);
      }
      if (bent.has || kneeDrag_) {
        if (kneeDrag_) {
          p.setPen(QPen(QColor(0, 96, 200), 1.5, Qt::DashLine));
          p.drawPolyline(QPolygonF({toWidget(bent.point), toWidget(bent.knee), toWidget(bent.start)}));
          p.setPen(QColor(0, 60, 140));
          p.drawText(toWidget(bent.knee) + QPointF(8, -8), QStringLiteral("%1°").arg(bent.angle));
        }
        p.setPen(QPen(QColor(0, 96, 200), 1.0));
        p.setBrush(QColor(255, 255, 255));
        const QPointF kneeAt = toWidget(bent.knee);
        p.drawRect(QRectF(kneeAt - QPointF(4, 4), QSizeF(8, 8)));
      }
    }
    // Dragged: where the words would go.
    if (!dragKey_.empty() && !kneeDrag_ && dragging_) {
      p.setPen(QPen(QColor(0, 120, 215), 1.5, Qt::DashLine));
      p.setBrush(Qt::NoBrush);
      const QPointF by(dragBy_.x() * k(), -dragBy_.y() * k());
      for (const draw::Item* i : linesOf(dragKey_)) p.drawRect(toWidget(boxOf(*i, s)).adjusted(-2, -2, 2, 2).translated(by));
      if (doc::labelKeyKind(dragKey_) == "view") {
        p.setPen(QColor(0, 60, 140));
        p.drawText(toWidget(wordBox(dragKey_)).translated(by).bottomLeft() + QPointF(0, 16), QStringLiteral("図ごと動きます"));
      }
    }
  }
  void resizeEvent(QResizeEvent*) override { picture_ = QPixmap(); }

  void mousePressEvent(QMouseEvent* e) override {
    setFocus();
    if (!sheet) return;
    if (e->button() == Qt::MiddleButton || (e->button() == Qt::RightButton && wordAt(e->position()).empty())) {
      panFrom_ = e->position();
      panning_ = true;
      setCursor(Qt::ClosedHandCursor);
      return;
    }
    if (e->button() == Qt::RightButton) {
      const std::string key = wordAt(e->position());
      select(key);
      if (onMenu) onMenu(key, e->globalPosition().toPoint());
      return;
    }
    if (e->button() != Qt::LeftButton) return;
    // The knee's handle of the word chosen first.
    if (!selected.empty()) {
      const Bent bent = bentOf(selected);
      if (bent.has && QLineF(toWidget(bent.knee), e->position()).length() <= 7.0) {
        kneeDrag_ = true;
        dragKey_ = selected;
        dragAngle_ = bent.angle;
        dragSide_ = bent.side;
        setCursor(Qt::SizeHorCursor);
        return;
      }
    }
    const std::string key = wordAt(e->position());
    select(key);
    if (key.empty()) return;
    dragKey_ = key;
    dragFrom_ = toPaper(e->position());
    dragBy_ = QPointF();
    dragging_ = false;
    setCursor(Qt::ClosedHandCursor);
  }
  void mouseMoveEvent(QMouseEvent* e) override {
    if (!sheet) return;
    if (panning_) {
      pan_ += e->position() - panFrom_;
      panFrom_ = e->position();
      repaintSheet();
      return;
    }
    if (kneeDrag_) {
      // Along the words' height: the angle the slant would have from the point to the pointer, the nearest on offer; the
      // end of the words it comes out of: the side of their middle the pointer is on.
      const Bent now = bentOf(dragKey_);
      const QPointF at = toPaper(e->position());
      const double dy = std::abs(now.start.y() - now.point.y()), run = std::abs(at.x() - now.point.x());
      const double degrees = std::atan2(dy, std::max(run, 1e-6)) * 180.0 / kPi;
      int best = now.angle;
      double bestBy = 1e300;
      for (const int g : doc::leaderAngles())
        if (std::abs(g - degrees) < bestBy) best = g, bestBy = std::abs(g - degrees);
      dragAngle_ = best;
      dragSide_ = at.x() < now.middle ? 1 : 2;
      update();
      return;
    }
    if (!dragKey_.empty()) {
      dragBy_ = toPaper(e->position()) - dragFrom_;
      dragging_ = dragging_ || std::hypot(dragBy_.x(), dragBy_.y()) * k() > 3.0;
      update();
      return;
    }
    const std::string key = wordAt(e->position());
    bool onKnee = false;
    if (!selected.empty()) {
      const Bent bent = bentOf(selected);
      onKnee = bent.has && QLineF(toWidget(bent.knee), e->position()).length() <= 7.0;
    }
    setCursor(onKnee ? Qt::SizeHorCursor : key.empty() ? Qt::ArrowCursor : Qt::OpenHandCursor);
    if (key != hovered) {
      hovered = key;
      if (onHover) onHover(key);
      update();
    }
  }
  void mouseReleaseEvent(QMouseEvent* e) override {
    if (panning_) {
      panning_ = false;
      setCursor(Qt::ArrowCursor);
      return;
    }
    if (e->button() != Qt::LeftButton || dragKey_.empty()) return;
    const std::string key = std::exchange(dragKey_, std::string());
    setCursor(Qt::OpenHandCursor);
    if (kneeDrag_) {
      kneeDrag_ = false;
      const Bent was = bentOf(key);
      // The nearer end is the automatic one: kept as "automatic" when that is what was chosen.
      const int nearer = was.point.x() < was.middle ? 1 : 2;
      if (onLeader) onLeader(key, dragAngle_ == projectAngle ? 0 : dragAngle_, dragSide_ == nearer ? 0 : dragSide_);
      update();
      return;
    }
    if (!dragging_) {
      update();
      return;
    }
    dragging_ = false;
    moveBy(key, dragBy_);
  }
  void mouseDoubleClickEvent(QMouseEvent* e) override {
    if (wordAt(e->position()).empty()) fit();
  }
  void wheelEvent(QWheelEvent* e) override {
    if (!sheet) return;
    const QPointF at = e->position(), paper = toPaper(at);
    zoom_ = std::clamp(zoom_ * std::pow(1.0015, e->angleDelta().y()), 1.0, 24.0);
    if (zoom_ <= 1.0001) pan_ = QPointF();
    else pan_ += at - toWidget(paper);  // the point under the pointer stays under it
    repaintSheet();
  }
  void keyPressEvent(QKeyEvent* e) override {
    // The arrows nudge the word chosen (0.5 mm; with Shift 5 mm).
    if (selected.empty() || linesOf(selected).empty()) return QWidget::keyPressEvent(e);
    const double step = e->modifiers() & Qt::ShiftModifier ? 5.0 : 0.5;
    QPointF by;
    switch (e->key()) {
      case Qt::Key_Left: by = QPointF(-step, 0); break;
      case Qt::Key_Right: by = QPointF(step, 0); break;
      case Qt::Key_Up: by = QPointF(0, step); break;
      case Qt::Key_Down: by = QPointF(0, -step); break;
      default: return QWidget::keyPressEvent(e);
    }
    moveBy(selected, by);
  }
  void leaveEvent(QEvent*) override {
    if (hovered.empty()) return;
    hovered.clear();
    if (onHover) onHover({});
    update();
  }

 private:
  void select(const std::string& key) {
    if (key == selected) return;
    selected = key;
    if (onSelect) onSelect(key);
    update();
  }
  void moveBy(const std::string& key, const QPointF& by) {
    const auto lines = linesOf(key);
    if (lines.empty() || !onMove) return;
    const draw::Item* first = lines.front();
    for (const draw::Item* l : lines)
      if (l->labelLine == 0) first = l;
    const double s = scaleOfSheet();
    const QPointF offset((first->points.front().X() - first->labelAnchor.X()) / s + by.x(),
                         (first->points.front().Y() - first->labelAnchor.Y()) / s + by.y());
    onMove(key, offset, by);
  }

  QPixmap picture_;
  double zoom_ = 1.0;
  QPointF pan_, panFrom_, dragFrom_, dragBy_;
  bool panning_ = false, dragging_ = false, kneeDrag_ = false;
  int dragAngle_ = 45, dragSide_ = 0;
  std::string dragKey_;
};

}  // namespace

struct SheetLayoutDialog::Impl {
  SheetLayoutDialog* q = nullptr;
  doc::Modeler& modeler;
  doc::DrawingSetSpec spec;
  std::optional<doc::DrawingSet> set;
  std::string currentNumber, currentName;
  std::future<Result<doc::DrawingSet>> job;
  bool running = false, dirty = false, keepView = false;
  QTimer* timer = nullptr;
  QListWidget* list = nullptr;
  Canvas* canvas = nullptr;
  QLabel* status = nullptr;
  QLabel* word = nullptr;
  QPlainTextEdit* text = nullptr;
  QPushButton* applyText = nullptr;
  QComboBox* angle = nullptr;
  QComboBox* side = nullptr;
  QComboBox* leader = nullptr;
  QPushButton* automatic = nullptr;
  QPushButton* allAutomatic = nullptr;
  QComboBox* scale = nullptr;
  QGroupBox* wordBox = nullptr;
  QString message;
  bool failed = false;

  explicit Impl(doc::Modeler& m, doc::DrawingSetSpec s) : modeler(m), spec(std::move(s)) {
    // The views kept while only the papers' hand work changes: a word moved is drawn again in a moment.
    if (!spec.cache) spec.cache = doc::newDrawingSetCache();
  }

  int index() const {
    if (!set) return -1;
    for (std::size_t i = 0; i < set->sheets.size(); ++i)
      if (set->numbers[i] == currentNumber && set->names[i] == currentName) return static_cast<int>(i);
    for (std::size_t i = 0; i < set->sheets.size(); ++i)
      if (set->names[i] == currentName) return static_cast<int>(i);
    for (std::size_t i = 0; i < set->sheets.size(); ++i)
      if (set->numbers[i] == currentNumber) return static_cast<int>(i);
    return set->sheets.empty() ? -1 : 0;
  }
  const draw::Sheet* sheet() const {
    const int i = index();
    return i < 0 ? nullptr : &set->sheets[static_cast<std::size_t>(i)];
  }
  static int byHand(const draw::Sheet& sheet) {
    int n = 0;
    for (const draw::Item& i : sheet.items)
      if (i.kind == draw::Item::Kind::Text && i.byHand && !i.labelKey.empty() && i.labelLine == 0 && !i.text.empty()) ++n;
    return n;
  }

  void say(const QString& words, bool error = false) {
    message = words;
    failed = error;
    showStatus();
  }
  void showStatus() {
    QStringList lines;
    if (running) lines << QStringLiteral("図面を描き直しています…（その間も続けて動かせます）");
    if (!message.isEmpty()) lines << message;
    if (const draw::Sheet* s = sheet()) {
      lines << QStringLiteral("%1 横・1:%2　手で仕上げた字：%3").arg(QString::fromStdString(s->paper)).arg(s->scale).arg(byHand(*s));
      for (const std::string& n : s->notes) lines << QString::fromStdString(n);
    }
    status->setText(lines.join(QStringLiteral("\n")));
    status->setStyleSheet(failed ? QStringLiteral("color: #b00020;") : QString());
  }

  void start() {
    if (running) {
      dirty = true;
      return;
    }
    auto snapshot = std::make_shared<const doc::Document>(modeler.document());
    job = std::async(std::launch::async, [snapshot, spec = spec] { return doc::drawingSet(*snapshot, spec); });
    running = true;
    timer->start();
    showStatus();
  }
  void poll(bool wait) {
    if (!running) return;
    if (!wait && job.wait_for(std::chrono::milliseconds(0)) != std::future_status::ready) return;
    auto made = job.get();
    running = false;
    if (dirty) {  // changed again meanwhile: what was made is already old
      dirty = false;
      start();
      if (wait) poll(true);
      return;
    }
    timer->stop();
    if (!made) {
      say(QStringLiteral("図面一式を作れませんでした：%1").arg(QString::fromStdString(made.error())), true);
      return;
    }
    set = std::move(*made);
    fillList();
    showCurrent(keepView);
    keepView = true;
  }
  void fillList() {
    const QSignalBlocker block(list);
    const int was = index();
    list->clear();
    if (!set) return;
    for (std::size_t i = 0; i < set->sheets.size(); ++i) {
      const int n = byHand(set->sheets[i]);
      auto* item = new QListWidgetItem(QStringLiteral("%1　%2%3")
                                           .arg(QString::fromStdString(set->numbers[i]), QString::fromStdString(set->names[i]),
                                                n ? QStringLiteral("　✎%1").arg(n) : QString()));
      if (n) item->setForeground(QColor(0xc2, 0x5e, 0x00));
      item->setToolTip(n ? QStringLiteral("手で仕上げた字が %1 つあります").arg(n) : QString());
      list->addItem(item);
    }
    if (was >= 0) list->setCurrentRow(was);
  }
  void showCurrent(bool keep) {
    const int i = index();
    if (i < 0) {
      canvas->setSheet(nullptr, false);
      return;
    }
    currentNumber = set->numbers[static_cast<std::size_t>(i)];
    currentName = set->names[static_cast<std::size_t>(i)];
    {
      const QSignalBlocker block(list);
      list->setCurrentRow(i);
    }
    canvas->projectAngle = doc::leaderAngle(modeler.document());
    canvas->setSheet(sheet(), keep);
    if (!canvas->selected.empty() && canvas->linesOf(canvas->selected).empty()) canvas->selected.clear();
    showPanel();
    showStatus();
  }

  // The panel beside the paper: the word chosen.
  void showPanel() {
    const std::string key = canvas->selected;
    const bool any = !key.empty() && sheet() && !canvas->linesOf(key).empty();
    const std::string kind = any ? doc::labelKeyKind(key) : std::string();
    const auto edits = doc::labelEditsOf(modeler.document());
    const auto e = edits.find(key);
    const draw::LabelEdit edit = e == edits.end() ? draw::LabelEdit{} : e->second;
    const QSignalBlocker b1(text), b2(angle), b3(side), b4(leader), b5(scale);
    wordBox->setEnabled(any);
    if (!any) {
      word->setText(QStringLiteral("字をクリックして選びます。\nつかんで動かすと、そこに置けます。"));
      text->setPlainText(QString());
    } else {
      const std::string words = doc::labelKeyWords(key);
      const auto lines = canvas->linesOf(key);
      word->setText(QStringLiteral("%1\n「%2」").arg(kindName(kind), QString::fromStdString(words.empty() ? lines.front()->text : words)));
      text->setPlainText(QString::fromStdString(edit.text.empty() ? words : edit.text));
      const bool breakable = !words.empty() && kind != "view" && kind != "airflow" && kind != "table";
      text->setEnabled(breakable);
      applyText->setEnabled(breakable);
    }
    angle->setCurrentIndex(std::max(0, angle->findData(edit.angle)));
    side->setCurrentIndex(std::max(0, side->findData(edit.side)));
    leader->setCurrentIndex(std::max(0, leader->findData(edit.leader)));
    const bool hand = any && (doc::labelPlacementsOf(modeler.document()).count(key) || edits.count(key));
    automatic->setEnabled(hand);
    allAutomatic->setEnabled(sheet() && byHand(*sheet()) > 0);
    // The sheet's scale: for a paper that carries a drawing.
    bool drawing = false;
    if (const draw::Sheet* s = sheet())
      for (const draw::Item& i : s->items) drawing = drawing || doc::labelKeyKind(i.labelKey) == "view";
    scale->setEnabled(drawing);
    const auto chosen = doc::sheetScalesOf(modeler.document());
    const auto it = chosen.find(currentName);
    scale->setCurrentIndex(it == chosen.end() ? 0 : std::max(0, scale->findData(it->second)));
  }

  // A change: one undo step; the drawings made again behind.
  void change(const Status& done, const QString& said) {
    if (!done) {
      say(QString::fromStdString(done.message()), true);
      showPanel();
      return;
    }
    say(said + QStringLiteral("（Ctrl+Z で戻せます）"));
    showPanel();
    start();
  }
  void patch(const std::string& key, const doc::LabelEditPatch& p, const QString& said) {
    if (key.empty()) return;
    change(doc::setLabelEdit(modeler, key, p), said);
  }
  void moved(const std::string& key, const QPointF& offset, const QPointF& by) {
    doc::LabelEditPatch p;
    p.offset = std::optional<std::pair<double, double>>(std::make_pair(offset.x(), offset.y()));
    const Status done = doc::setLabelEdit(modeler, key, p);
    if (done && set && doc::labelKeyKind(key) != "view") {
      // Shown where it was put at once (the drawings are made again behind, with the leaders and the lines that stop at it).
      const int i = index();
      if (i >= 0) {
        draw::Sheet& s = set->sheets[static_cast<std::size_t>(i)];
        const double k = s.scale > 0 ? s.scale : 1.0;
        for (draw::Item& item : s.items)
          if (item.labelKey == key && item.kind == draw::Item::Kind::Text && !item.points.empty()) {
            item.points.front().SetCoord(item.points.front().X() + by.x() * k, item.points.front().Y() + by.y() * k);
            item.byHand = true;
          }
        canvas->repaintSheet();
      }
    }
    change(done, doc::labelKeyKind(key) == "view" ? QStringLiteral("図を動かしました") : QStringLiteral("字を動かしました"));
  }
  void undo(bool redo) {
    if (redo ? !modeler.redo() : !modeler.undo()) {
      say(redo ? QStringLiteral("やり直す物がありません") : QStringLiteral("元に戻す物がありません"));
      return;
    }
    say(redo ? QStringLiteral("やり直しました") : QStringLiteral("元に戻しました"));
    showPanel();
    start();
  }
  void menu(const std::string& key, const QPoint& at) {
    if (key.empty()) return;
    QMenu m(q);
    const auto edits = doc::labelEditsOf(modeler.document());
    const bool hand = doc::labelPlacementsOf(modeler.document()).count(key) || edits.count(key);
    QAction* back = m.addAction(QStringLiteral("自動の位置に戻す"));
    back->setEnabled(hand);
    QObject::connect(back, &QAction::triggered, q, [this, key] {
      doc::LabelEditPatch p;
      p.automatic = true;
      patch(key, p, QStringLiteral("自動の位置に戻しました"));
    });
    const std::string kind = doc::labelKeyKind(key);
    if (kind != "view" && kind != "table" && kind != "airflow") {
      QMenu* a = m.addMenu(QStringLiteral("引出線の角度"));
      const auto add = [&](const QString& name, int value) {
        QObject::connect(a->addAction(name), &QAction::triggered, q, [this, key, value] {
          doc::LabelEditPatch p;
          p.angle = value;
          patch(key, p, QStringLiteral("引出線の角度を変えました"));
        });
      };
      add(QStringLiteral("自動（プロジェクトの角度）"), 0);
      for (const int g : doc::leaderAngles()) add(QStringLiteral("%1°").arg(g), g);
      QMenu* s = m.addMenu(QStringLiteral("引出線の出る側"));
      for (const auto& [name, value] : {std::pair{QStringLiteral("自動（指す点に近い端）"), std::string()},
                                        std::pair{QStringLiteral("字の左の端から"), std::string("left")},
                                        std::pair{QStringLiteral("字の右の端から"), std::string("right")}})
        QObject::connect(s->addAction(name), &QAction::triggered, q, [this, key, value = value] {
          doc::LabelEditPatch p;
          p.side = value;
          patch(key, p, QStringLiteral("引出線の出る側を変えました"));
        });
      QMenu* l = m.addMenu(QStringLiteral("引出線を引く・引かない"));
      for (const auto& [name, value] : {std::pair{QStringLiteral("図のとおり"), std::string()},
                                        std::pair{QStringLiteral("引く"), std::string("on")},
                                        std::pair{QStringLiteral("引かない"), std::string("off")}})
        QObject::connect(l->addAction(name), &QAction::triggered, q, [this, key, value = value] {
          doc::LabelEditPatch p;
          p.leader = value;
          patch(key, p, QStringLiteral("引出線を変えました"));
        });
    }
    m.exec(at);
  }
};

SheetLayoutDialog::SheetLayoutDialog(doc::Modeler& modeler, doc::DrawingSetSpec spec, QWidget* parent)
    : QDialog(parent), d(std::make_unique<Impl>(modeler, std::move(spec))) {
  d->q = this;
  setObjectName(QStringLiteral("sheetLayoutDialog"));
  setWindowTitle(QStringLiteral("紙のレイアウトを仕上げる"));
  auto* all = new QVBoxLayout(this);
  auto* hint = new QLabel(QStringLiteral(
      "字の上に来ると青く光ります。つかんで動かすと、そこに置けます（矢印キーで 0.5 mm、Shift で 5 mm）。図の名前（図の下の字）を"
      "つかむと図ごと、表の題名をつかむと表ごと動きます。選んだ字の引出線は、折れ点の □ を横に動かすと角度と出る側が変わります。"
      "ホイールで拡大、右ボタン（または中ボタン）のドラッグで紙を動かし、何も無い所のダブルクリックで全体に戻ります。"
      "手で仕上げた字にはオレンジの印が付きます（印は画面だけで、紙には出ません）。"));
  hint->setWordWrap(true);
  all->addWidget(hint);
  auto* row = new QHBoxLayout;
  all->addLayout(row, 1);

  d->list = new QListWidget;
  d->list->setObjectName(QStringLiteral("sheetLayoutSheets"));
  d->list->setFixedWidth(250);
  row->addWidget(d->list);

  d->canvas = new Canvas;
  row->addWidget(d->canvas, 1);

  auto* side = new QVBoxLayout;
  row->addLayout(side);
  d->wordBox = new QGroupBox(QStringLiteral("選んだ字"));
  d->wordBox->setFixedWidth(270);
  auto* panel = new QVBoxLayout(d->wordBox);
  d->word = new QLabel;
  d->word->setObjectName(QStringLiteral("sheetLayoutWord"));
  d->word->setWordWrap(true);
  panel->addWidget(d->word);
  panel->addWidget(new QLabel(QStringLiteral("改行（切りたい所で Enter。字は変えられません）")));
  d->text = new QPlainTextEdit;
  d->text->setObjectName(QStringLiteral("sheetLayoutText"));
  d->text->setFixedHeight(90);
  panel->addWidget(d->text);
  d->applyText = new QPushButton(QStringLiteral("この改行で描く"));
  d->applyText->setObjectName(QStringLiteral("sheetLayoutApplyText"));
  panel->addWidget(d->applyText);
  panel->addWidget(new QLabel(QStringLiteral("引出線（￣＼）の角度")));
  d->angle = new QComboBox;
  d->angle->setObjectName(QStringLiteral("sheetLayoutAngle"));
  d->angle->addItem(QStringLiteral("自動（プロジェクトの角度）"), 0);
  for (const int g : doc::leaderAngles()) d->angle->addItem(QStringLiteral("%1°").arg(g), g);
  panel->addWidget(d->angle);
  panel->addWidget(new QLabel(QStringLiteral("引出線の出る側")));
  d->side = new QComboBox;
  d->side->setObjectName(QStringLiteral("sheetLayoutSide"));
  d->side->addItem(QStringLiteral("自動（指す点に近い端）"), 0);
  d->side->addItem(QStringLiteral("字の左の端から"), 1);
  d->side->addItem(QStringLiteral("字の右の端から"), 2);
  panel->addWidget(d->side);
  panel->addWidget(new QLabel(QStringLiteral("引出線を引く・引かない")));
  d->leader = new QComboBox;
  d->leader->setObjectName(QStringLiteral("sheetLayoutLeader"));
  d->leader->addItem(QStringLiteral("図のとおり"), 0);
  d->leader->addItem(QStringLiteral("引く（動かした字から元の所へ）"), 1);
  d->leader->addItem(QStringLiteral("引かない"), 2);
  panel->addWidget(d->leader);
  d->automatic = new QPushButton(QStringLiteral("この字を自動の位置に戻す"));
  d->automatic->setObjectName(QStringLiteral("sheetLayoutAutomatic"));
  panel->addWidget(d->automatic);
  side->addWidget(d->wordBox);

  auto* paperBox = new QGroupBox(QStringLiteral("この紙"));
  paperBox->setFixedWidth(270);
  auto* paper = new QVBoxLayout(paperBox);
  paper->addWidget(new QLabel(QStringLiteral("図の縮尺（収まらない時は次に小さい縮尺）")));
  d->scale = new QComboBox;
  d->scale->setObjectName(QStringLiteral("sheetLayoutScale"));
  d->scale->addItem(QStringLiteral("自動（図の種類の縮尺）"), 0.0);
  for (const double c : doc::sheetScaleChoices()) d->scale->addItem(QStringLiteral("1:%1").arg(c), c);
  paper->addWidget(d->scale);
  auto* marks = new QCheckBox(QStringLiteral("手で仕上げた字に印を付ける"));
  marks->setObjectName(QStringLiteral("sheetLayoutMarks"));
  marks->setChecked(true);
  paper->addWidget(marks);
  d->allAutomatic = new QPushButton(QStringLiteral("この紙の手直しを全部、自動に戻す"));
  d->allAutomatic->setObjectName(QStringLiteral("sheetLayoutAllAutomatic"));
  paper->addWidget(d->allAutomatic);
  side->addWidget(paperBox);
  side->addStretch(1);

  d->status = new QLabel;
  d->status->setObjectName(QStringLiteral("sheetLayoutStatus"));
  d->status->setWordWrap(true);
  d->status->setTextFormat(Qt::PlainText);
  d->status->setAlignment(Qt::AlignLeft | Qt::AlignTop);
  d->status->setMinimumHeight(d->status->fontMetrics().lineSpacing() * 3 + 4);  // three lines: what was done, the paper, its note
  all->addWidget(d->status);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
  auto* undo = buttons->addButton(QStringLiteral("元に戻す（Ctrl+Z）"), QDialogButtonBox::ActionRole);
  undo->setObjectName(QStringLiteral("sheetLayoutUndo"));
  auto* redo = buttons->addButton(QStringLiteral("やり直す（Ctrl+Y）"), QDialogButtonBox::ActionRole);
  redo->setObjectName(QStringLiteral("sheetLayoutRedo"));
  buttons->button(QDialogButtonBox::Close)->setText(QStringLiteral("閉じる"));
  buttons->button(QDialogButtonBox::Close)->setAutoDefault(false);
  undo->setAutoDefault(false);
  redo->setAutoDefault(false);
  all->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
  connect(undo, &QPushButton::clicked, this, [this] { d->undo(false); });
  connect(redo, &QPushButton::clicked, this, [this] { d->undo(true); });
  connect(new QShortcut(QKeySequence::Undo, this), &QShortcut::activated, this, [this] { d->undo(false); });
  connect(new QShortcut(QKeySequence::Redo, this), &QShortcut::activated, this, [this] { d->undo(true); });

  d->timer = new QTimer(this);
  d->timer->setInterval(60);
  connect(d->timer, &QTimer::timeout, this, [this] { d->poll(false); });

  d->canvas->editOf = [this](const std::string& key) {
    const auto edits = doc::labelEditsOf(d->modeler.document());
    const auto it = edits.find(key);
    return it == edits.end() ? draw::LabelEdit{} : it->second;
  };
  d->canvas->onSelect = [this](const std::string&) { d->showPanel(); };
  d->canvas->onHover = [this](const std::string& key) {
    if (key.empty() || d->running) return;
    const std::string words = doc::labelKeyWords(key);
    d->say(QStringLiteral("%1「%2」：つかんで動かせます").arg(kindName(doc::labelKeyKind(key)), QString::fromStdString(words)));
  };
  d->canvas->onMove = [this](const std::string& key, QPointF offset, QPointF by) { d->moved(key, offset, by); };
  d->canvas->onLeader = [this](const std::string& key, int angle, int side) {
    doc::LabelEditPatch p;
    p.angle = angle;
    p.side = side == 1 ? std::string("left") : side == 2 ? std::string("right") : std::string();
    d->patch(key, p, QStringLiteral("引出線の折れ点を変えました"));
  };
  d->canvas->onMenu = [this](const std::string& key, const QPoint& at) { d->menu(key, at); };

  connect(d->list, &QListWidget::currentRowChanged, this, [this](int row) {
    if (!d->set || row < 0 || static_cast<std::size_t>(row) >= d->set->sheets.size()) return;
    d->currentNumber = d->set->numbers[static_cast<std::size_t>(row)];
    d->currentName = d->set->names[static_cast<std::size_t>(row)];
    d->canvas->selected.clear();
    d->message.clear();
    d->showCurrent(false);
  });
  connect(d->applyText, &QPushButton::clicked, this, [this] {
    doc::LabelEditPatch p;
    QString words = d->text->toPlainText();
    while (words.endsWith(QLatin1Char('\n'))) words.chop(1);
    p.text = words.toStdString();
    d->patch(d->canvas->selected, p, QStringLiteral("改行を変えました"));
  });
  connect(d->angle, &QComboBox::currentIndexChanged, this, [this](int) {
    doc::LabelEditPatch p;
    p.angle = d->angle->currentData().toInt();
    d->patch(d->canvas->selected, p, QStringLiteral("引出線の角度を変えました"));
  });
  connect(d->side, &QComboBox::currentIndexChanged, this, [this](int) {
    doc::LabelEditPatch p;
    const int v = d->side->currentData().toInt();
    p.side = v == 1 ? std::string("left") : v == 2 ? std::string("right") : std::string();
    d->patch(d->canvas->selected, p, QStringLiteral("引出線の出る側を変えました"));
  });
  connect(d->leader, &QComboBox::currentIndexChanged, this, [this](int) {
    doc::LabelEditPatch p;
    const int v = d->leader->currentData().toInt();
    p.leader = v == 1 ? std::string("on") : v == 2 ? std::string("off") : std::string();
    d->patch(d->canvas->selected, p, QStringLiteral("引出線を変えました"));
  });
  connect(d->automatic, &QPushButton::clicked, this, [this] {
    doc::LabelEditPatch p;
    p.automatic = true;
    d->patch(d->canvas->selected, p, QStringLiteral("自動の位置に戻しました"));
  });
  connect(d->allAutomatic, &QPushButton::clicked, this, [this] {
    const draw::Sheet* s = d->sheet();
    if (!s) return;
    std::vector<std::string> keys;
    for (const draw::Item& i : s->items)
      if (i.kind == draw::Item::Kind::Text && i.byHand && !i.labelKey.empty()) keys.push_back(i.labelKey);
    d->change(doc::clearLabelEdits(d->modeler, keys), QStringLiteral("この紙の手直しを全部、自動に戻しました"));
  });
  connect(d->scale, &QComboBox::currentIndexChanged, this, [this](int) {
    if (d->currentName.empty()) return;
    const double value = d->scale->currentData().toDouble();
    nlohmann::json scales = nlohmann::json::object();
    if (value > 0) scales[d->currentName] = value;
    else scales[d->currentName] = nullptr;
    d->change(doc::setSheetScales(d->modeler, nlohmann::json{{"scales", scales}}.dump()), QStringLiteral("この紙の縮尺を変えました"));
  });
  connect(marks, &QCheckBox::toggled, this, [this](bool on) {
    d->canvas->marks = on;
    d->canvas->update();
  });

  d->showPanel();
  d->start();
}

SheetLayoutDialog::~SheetLayoutDialog() {
  if (d->running && d->job.valid()) d->job.wait();
}

bool SheetLayoutDialog::computing() const { return d->running; }
void SheetLayoutDialog::refreshNow() { d->poll(true); }
const draw::Sheet* SheetLayoutDialog::sheet() const { return d->sheet(); }
QWidget* SheetLayoutDialog::canvas() const { return d->canvas; }
std::string SheetLayoutDialog::selectedKey() const { return d->canvas->selected; }
std::string SheetLayoutDialog::hoveredKey() const { return d->canvas->hovered; }
QString SheetLayoutDialog::statusText() const { return d->status->text(); }

bool SheetLayoutDialog::showSheet(const QString& numberOrName) {
  if (!d->set) return false;
  const std::string wanted = numberOrName.toStdString();
  for (std::size_t i = 0; i < d->set->sheets.size(); ++i)
    if (d->set->numbers[i] == wanted || d->set->names[i] == wanted) {
      d->currentNumber = d->set->numbers[i];
      d->currentName = d->set->names[i];
      d->canvas->selected.clear();
      d->showCurrent(false);
      return true;
    }
  return false;
}

std::optional<QPoint> SheetLayoutDialog::wordOnCanvas(const std::string& key) const {
  const PaperBox box = d->canvas->wordBox(key);
  if (box.empty()) return std::nullopt;
  return d->canvas->toWidget(box.centre()).toPoint();
}

std::optional<QPoint> SheetLayoutDialog::kneeOnCanvas(const std::string& key) const {
  if (d->canvas->linesOf(key).empty()) return std::nullopt;
  const Bent bent = d->canvas->bentOf(key);
  if (!bent.has) return std::nullopt;
  return d->canvas->toWidget(bent.knee).toPoint();
}

}  // namespace sbr::app
