// Lane f6 (docs/lanes/f6.md): the paper's layout finished by hand, on the screen (SheetLayoutDialog.h).
#include "SheetLayoutDialog.h"
#include "Messages.h"
#include "LeftJobs.h"
#include "WorkAside.h"  // lane guispeed2
#include "DialogButtons.h"
#include "StatusGuide.h"  // lane uifix3: 「くわしく」
#include "MeaningColors.h"

#include <QAction>
#include <QActionGroup>
#include <QCheckBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QIcon>
#include <QMessageBox>
#include <QProgressBar>
#include <QSettings>
#include <QToolButton>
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
#include <QScrollArea>
#include <QShortcut>
#include <QSignalBlocker>
#include <QTimer>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <functional>
#include <future>
#include <map>
#include <atomic>
#include <mutex>
#include <nlohmann/json.hpp>
#include <utility>
#include <vector>

#include "DrawingExport.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/DrawingStyle.h"
#include "sbr/doc/LabelEdits.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SheetScales.h"
#include "sbr/doc/StructuralFigures.h"  // lane structfig1
#include "sbr/doc/StructuralReport.h"  // lane report1
#include "sbr/doc/SubmissionControl.h"  // lane oneanswer1
#include "sbr/doc/SubmissionSet.h"  // lane drawreview5
#include "sbr/draw/SheetCheck.h"

namespace sbr::app {

namespace {

// Lane guispeed2: what does not fit (doesNotFitLine), kept with the model until anything changes.
const char* const kNotFitKept = "SheetLayoutDialog.notFit";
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

// Lane drawhub: one word the check points at (draw::checkSheet), with what it found on it (words on words, a line
// through it, off the paper / frame); `key`: the word's (to take it), `box`: where it is on the paper (mm).
struct IssueMark {
  std::string key, text;
  QStringList what;
  QPointF at;
  PaperBox box;
};

QString issueWhat(const draw::SheetFinding& f) {
  if (f.kind == "text_on_text") return QStringLiteral("「%1」と重なっています").arg(QString::fromStdString(f.other));
  if (f.kind == "line_through_text") return QStringLiteral("線（%1）が字を通っています").arg(QString::fromStdString(f.other));
  if (f.kind == "off_paper") return QStringLiteral("紙の外に出ています");
  if (f.kind == "leader_off_target") return QStringLiteral("引出線の先が、図の線や記号の上にありません");
  if (f.kind == "off_frame") return QStringLiteral("図面枠の外に出ています");
  return QString::fromStdString(f.kind);
}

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
  QString waiting;  // lane trialwalk2: said in the middle while there is no sheet yet
  std::string selected, hovered;
  bool marks = true;
  int projectAngle = 45;
  std::function<draw::LabelEdit(const std::string&)> editOf;
  std::function<void(const std::string&)> onSelect;
  std::function<void(const std::string&)> onHover;
  std::function<void(const std::string& key, QPointF offsetMm, QPointF byMm)> onMove;
  std::function<void(const std::string& key, int angle, int side)> onLeader;
  std::function<void(const std::string& key, const QPoint& global)> onMenu;
  // Lane drawhub: the check's marks on this sheet (red, numbered), the one taken, and what a click on one does.
  const std::vector<IssueMark>* issues = nullptr;
  int currentIssue = -1;
  bool showIssues = true;
  std::function<void(int)> onIssue;

  // Where mark i is drawn (widget pixels): at the top right corner of its words, so the words stay free to grab.
  QPointF issueAt(int i) const {
    const IssueMark& m = (*issues)[static_cast<std::size_t>(i)];
    if (m.box.empty()) return toWidget(m.at);
    return toWidget(QPointF(m.box.x1, m.box.y1)) + QPointF(7, -7);
  }
  int issueUnder(const QPointF& widget) const {
    if (!issues || !showIssues || !sheet) return -1;
    for (int i = static_cast<int>(issues->size()) - 1; i >= 0; --i)
      if (QLineF(issueAt(i), widget).length() <= 10.0) return i;
    return -1;
  }
  // The paper brought round a point (mm) and closer, if it was further.
  void focusOn(const QPointF& paper) {
    if (!sheet) return;
    zoom_ = std::max(zoom_, 3.0);
    pan_ += QPointF(width() / 2.0, height() / 2.0) - toWidget(paper);
    repaintSheet();
  }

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
    // Lane uilayout1: at the left, always: the panel that comes and goes at the right lies on the empty part first, and the
    // paper stays where it is.
    return QPointF(std::min(8.0, (width() - sheet->paperWidth * k()) / 2), (height() - sheet->paperHeight * k()) / 2) + pan_;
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
    // Lane draw3fix: the word chosen, when the pointer is on it, before any other word there (two words on one another:
    // the one taken by its mark or by a click is the one dragged, as a drawing program keeps its choice under the pointer;
    // before, the smaller of the two was taken: a closet's name under the living room's, since lane draw3 writes the
    // closets' names in their rooms).
    if (!selected.empty())
      for (const draw::Item* i : linesOf(selected)) {
        const PaperBox b = boxOf(*i, s);
        if (at.x() >= b.x0 && at.x() <= b.x1 && at.y() >= b.y0 && at.y() <= b.y1) return selected;
      }
    std::string best;
    double bestArea = 1e300, bestOff = 1e300;
    for (const draw::Item& i : sheet->items) {
      if (i.kind != draw::Item::Kind::Text || i.labelKey.empty() || i.points.empty() || i.text.empty()) continue;
      const PaperBox b = boxOf(i, s);
      if (at.x() < b.x0 - reach || at.x() > b.x1 + reach || at.y() < b.y0 - reach || at.y() > b.y1 + reach) continue;
      const double area = (b.x1 - b.x0) * (b.y1 - b.y0);
      // Lane drawhub: the word the pointer is on before one it is only near (lines set close at a small zoom); then the
      // smaller word of two on one another.
      const double off = std::hypot(std::max({b.x0 - at.x(), 0.0, at.x() - b.x1}), std::max({b.y0 - at.y(), 0.0, at.y() - b.y1}));
      if (off < bestOff - 1e-9 || (off <= bestOff + 1e-9 && area < bestArea)) best = i.labelKey, bestArea = area, bestOff = off;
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
    if (!sheet) {
      if (waiting.isEmpty()) return;
      QFont big = p.font();
      big.setPointSizeF(big.pointSizeF() * 1.5);
      p.setFont(big);
      p.setPen(Qt::white);
      p.drawText(rect().adjusted(20, 20, -20, -20), int(Qt::AlignCenter) | int(Qt::TextWordWrap), waiting);
      return;
    }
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
    // What is by hand: a small blue corner on the word (nothing to put right: a pointer, not a warning).
    if (marks) {
      p.setPen(Qt::NoPen);
      p.setBrush(meaningFill(Meaning::Guide));
      for (const draw::Item& i : sheet->items) {
        if (i.kind != draw::Item::Kind::Text || !i.byHand || i.labelKey.empty() || i.labelLine != 0 || i.text.empty()) continue;
        const QRectF r = toWidget(boxOf(i, s));
        const double e = std::clamp(r.height() * 0.6, 5.0, 10.0);
        const QPointF c = r.topLeft() + QPointF(-2, -2);
        p.drawPolygon(QPolygonF({c, c + QPointF(e, 0), c + QPointF(0, e)}));
      }
    }
    // Lane drawhub: the check's marks: the words framed in red, a red disc with its number at their corner (the one
    // taken larger, ringed).
    if (issues && showIssues) {
      QFont font = p.font();
      font.setBold(true);
      font.setPixelSize(10);
      p.setFont(font);
      for (int n = 0; n < static_cast<int>(issues->size()); ++n) {
        const IssueMark& m = (*issues)[static_cast<std::size_t>(n)];
        const bool taken = n == currentIssue;
        if (!m.box.empty()) {
          QColor red = meaningFill(Meaning::Bad);
          p.setPen(QPen(red, taken ? 2.0 : 1.2, taken ? Qt::SolidLine : Qt::DashLine));
          red.setAlpha(taken ? 36 : 18);
          p.setBrush(red);
          p.drawRect(toWidget(m.box).adjusted(-2, -2, 2, 2));
        }
        const QPointF c = issueAt(n);
        const double r = taken ? 10.0 : 8.0;
        if (taken) {
          p.setPen(QPen(QColor(0xff, 0xd4, 0x00), 3.0));
          p.setBrush(Qt::NoBrush);
          p.drawEllipse(c, r + 3, r + 3);
        }
        p.setPen(QPen(Qt::white, 1.5));
        p.setBrush(meaningFill(Meaning::Bad));
        p.drawEllipse(c, r, r);
        p.setPen(Qt::white);
        p.drawText(QRectF(c - QPointF(r, r), QSizeF(2 * r, 2 * r)), Qt::AlignCenter, QString::number(n + 1));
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
  void resizeEvent(QResizeEvent*) override {
    picture_ = QPixmap();
    if (onLayout) onLayout();
  }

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
    // Lane drawhub: a mark of the check: its word taken (then dragged as any word).
    if (const int n = issueUnder(e->position()); n >= 0) {
      if (onIssue) onIssue(n);
      return;
    }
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
      if (!dragging_ && std::hypot(dragBy_.x(), dragBy_.y()) * k() > 3.0) {
        dragging_ = true;
        if (onLayout) onLayout();  // the panel out of the way of the word carried
      }
      update();
      return;
    }
    const std::string key = wordAt(e->position());
    bool onKnee = false;
    if (!selected.empty()) {
      const Bent bent = bentOf(selected);
      onKnee = bent.has && QLineF(toWidget(bent.knee), e->position()).length() <= 7.0;
    }
    const bool onIssue = issueUnder(e->position()) >= 0;
    setCursor(onIssue ? Qt::PointingHandCursor : onKnee ? Qt::SizeHorCursor : key.empty() ? Qt::ArrowCursor : Qt::OpenHandCursor);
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
    const bool carried = std::exchange(dragging_, false);
    if (onLayout) onLayout();
    if (kneeDrag_) {
      kneeDrag_ = false;
      const Bent was = bentOf(key);
      // The nearer end is the automatic one: kept as "automatic" when that is what was chosen.
      const int nearer = was.point.x() < was.middle ? 1 : 2;
      if (onLeader) onLeader(key, dragAngle_ == projectAngle ? 0 : dragAngle_, dragSide_ == nearer ? 0 : dragSide_);
      update();
      return;
    }
    if (!carried) {
      update();
      return;
    }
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

 public:
  std::function<void()> onLayout;  // lane uilayout1: the size changed, a word began or ended to be carried
  bool holding() const { return !dragKey_.empty(); }
  bool carrying() const { return dragging_; }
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

 private:
  QPixmap picture_;
  double zoom_ = 1.0;
  QPointF pan_, panFrom_, dragFrom_, dragBy_;
  bool panning_ = false, dragging_ = false, kneeDrag_ = false;
  int dragAngle_ = 45, dragSide_ = 0;
  std::string dragKey_;
};

// Lane drawhub: what the other thread makes: the set and the check of each of its sheets.
struct Made {
  std::optional<doc::DrawingSet> set;
  std::string error;
  std::vector<std::vector<draw::SheetFinding>> findings;
  // Lane guispeed2: what does not fit (the application set alone), worked out here with the set, and the model all of it is of,
  // with what was kept of it: on the screen's thread it was all worked out again (2.3 s after the set, 2.8 s more at the PDF).
  std::string notFit;
  std::shared_ptr<const doc::Document> model;
};
// Lane perfdrawings2: the sheets the other thread has finished so far (DrawingSetSpec::onSheet), each with its check, for
// the window to put in place of the old ones while the rest is made.
struct Fresh {
  struct One {
    std::string number, name;
    draw::Sheet sheet;
    std::vector<draw::SheetFinding> findings;
  };
  std::mutex mutex;
  std::vector<One> sheets;
  std::atomic<bool> left{false};  // lane uifuzz1: the window was closed
  std::atomic<int> made{0};  // lane persona1b (U-19): sheets drawn so far, for the window to say how far it is
};

struct Left {};  // lane uifuzz1: thrown out of the making when the window is gone

// A sheet's fingerprint: its small picture is painted again only when this changes.
std::size_t fingerprint(const draw::Sheet& s) {
  std::size_t h = std::hash<std::string>{}(s.paper);
  const auto mix = [&h](std::size_t v) { h ^= v + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2); };
  mix(s.items.size());
  for (const draw::Item& i : s.items) {
    mix(static_cast<std::size_t>(i.kind));
    mix(i.points.size());
    if (!i.points.empty()) {
      mix(static_cast<std::size_t>(std::llround(i.points.front().X() * 10)));
      mix(static_cast<std::size_t>(std::llround(i.points.front().Y() * 10)));
    }
    if (i.kind == draw::Item::Kind::Text) mix(std::hash<std::string>{}(i.text));
  }
  return h;
}

// Lane perfdrawings: the check's findings of the sheets last made (by number and name, with the sheet's fingerprint), so
// the set kept from before is shown at once with its marks while it is made again (the marks are worked out again then).
std::map<std::string, std::pair<std::size_t, std::vector<draw::SheetFinding>>>& lastFindings() {
  static std::map<std::string, std::pair<std::size_t, std::vector<draw::SheetFinding>>> kept;
  return kept;
}

}  // namespace

struct SheetLayoutDialog::Impl {
  SheetLayoutDialog* q = nullptr;
  doc::Modeler& modeler;
  doc::DrawingSetSpec spec;
  std::optional<doc::DrawingSet> set;
  std::string currentNumber, currentName;
  std::future<Made> job;
  std::shared_ptr<Fresh> fresh;  // lane perfdrawings2
  int replaced = 0, replacedNow = 0;
  // Lane drawhub.
  DrawingSetHub hub;
  std::vector<std::vector<draw::SheetFinding>> findings;
  std::vector<std::vector<IssueMark>> issues;
  int firstTotal = -1, currentIssue = -1;
  bool lines = true;
  std::map<std::string, std::pair<std::size_t, QIcon>> thumbs;  // number|name -> fingerprint, picture
  std::vector<int> thumbsToPaint;
  QTimer* thumbTimer = nullptr;
  QComboBox* arrangementBox = nullptr;
  QComboBox* purposeBox = nullptr;  // lane submitset
  QCheckBox* stopUnfinished = nullptr;  // lane submitset (模擬審査 S-1)
  QLabel* pageLabel = nullptr;
  QPushButton* prevPage = nullptr;
  QPushButton* nextPage = nullptr;
  QLabel* issuesLabel = nullptr;
  QLabel* sheetIssues = nullptr;
  QLabel* issueText = nullptr;
  QProgressBar* progress = nullptr;
  QPushButton* prevIssue = nullptr;
  QPushButton* nextIssue = nullptr;
  QToolButton* settingsButton = nullptr;
  QToolButton* drawnButton = nullptr;
  QToolButton* singleButton = nullptr;
  QPushButton* barIssues = nullptr;
  // Lane uilayout1 (案 6): the panel lies on the canvas, only while it has something to do: a word taken, overlaps on this
  // paper, or asked for by the badge.
  QScrollArea* sideArea = nullptr;
  QWidget* wrapNote = nullptr;
  bool sidePinned = false;         // opened by the badge
  bool sideClosed = false;         // closed by hand: the overlaps of a paper do not open it again
  std::string sideClosedFor;       // the word it was closed at
  bool running = false, dirty = false, keepView = false;
  int shownMade = -1;  // lane persona1b (U-19)
  // Lane perfdrawings: the sheets shown are of the model as it was (shown while they are made again).
  bool stale = false;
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
  // Lane guispeed2: the model the set shown was made of (the job's own copy: read by nothing else now) and its state.
  std::shared_ptr<const doc::Document> madeFrom;
  std::optional<doc::KeptState> madeState;
  bool writing = false;  // the sheets are being read by the thread that writes them: nothing takes their place meanwhile

  explicit Impl(doc::Modeler& m, doc::DrawingSetSpec s) : modeler(m), spec(std::move(s)) {
    // The views kept while only the papers' hand work changes: a word moved is drawn again in a moment.
    // Lane perfdrawings: the app's one cache (the set written from the File menu, the AI's commands).
    if (!spec.cache) spec.cache = doc::sharedDrawingSetCache();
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
    if (running && stale && replacedNow > 0)
      lines << QStringLiteral("【古い図】描き直しています…（描き直した図から順に入れ替えています：%1 枚。その間も続けて動かせます）").arg(replacedNow);
    else if (running && stale)
      lines << QStringLiteral("【古い図】いま出ているのは前に作った図です。描き直しています…（描き終わると入れ替わります。その間も続けて動かせます）");
    else if (running) {
      // Lane persona1b (U-19): how far it is (a minute and more with an empty list said nothing).
      const int made = fresh ? fresh->made.load() : 0;
      lines << (made > 0 ? QStringLiteral("図面を描いています…（%1 枚 描けました。その間も続けて動かせます）").arg(made)
                         : QStringLiteral("図面を描いています…（その間も続けて動かせます）"));
      if (progress && !set) {
        progress->setRange(0, 0);  // the count of sheets is not known before they are made: a busy bar
        progress->setFormat(QStringLiteral("描いています（%1 枚）").arg(made));
      }
    }
    // Lane trialwalk2: a minute of an empty grey page, with only the small words at the lower left.
    if (canvas) {
      const QString wait = running && !set && !lines.isEmpty() ? lines.front() : QString();
      if (wait != canvas->waiting) canvas->waiting = wait, canvas->update();
    }
    if (!message.isEmpty()) lines << message;
    if (const draw::Sheet* s = sheet()) {
      lines << QStringLiteral("%1 %2・1:%3　手で仕上げた字：%4").arg(QString::fromStdString(s->paper), s->paperHeight > s->paperWidth ? QStringLiteral("縦") : QStringLiteral("横")).arg(s->scale).arg(byHand(*s));
      for (const std::string& n : s->notes) lines << sheetNote(n);
    }
    status->setText(lines.join(QStringLiteral("\n")));
    if (failed || (running && stale)) showMeaning(status, failed ? Meaning::Bad : Meaning::Attention);
    else showNoMeaning(status);
    const QString title = QStringLiteral("図面一式（プレビュー・重なりの手直し・書き出し）");
    q->setWindowTitle(running && stale ? title + QStringLiteral("　― 古い図（描き直し中）") : title);
  }
  // Lane perfdrawings: on opening, the set the app made last with this spec shown at once (marked old while it is not
  // the model's as it is now and is made again).
  void showKept() {
    if (set) return;
    const auto kept = doc::keptDrawingSet(spec.cache, modeler.document(), spec);
    if (!kept.set) return;
    set = *kept.set;
    findings.assign(set->sheets.size(), {});
    for (std::size_t i = 0; i < set->sheets.size(); ++i) {
      const auto it = lastFindings().find(set->numbers[i] + "|" + set->names[i]);
      if (it != lastFindings().end() && it->second.first == fingerprint(set->sheets[i])) findings[i] = it->second.second;
    }
    stale = !kept.current;
    buildIssues();
    fillList();
    showCurrent(false);
    keepView = true;
  }

  // Lane bugfix2 (コードレビュー 9): the set the project chose (drawing_set_purpose) is the window's: after 元に戻す / やり直す
  // (or the AI choosing another) the choice and the set follow the model, not what the window had.
  void followTheModelsPurpose() {
    if (doc::structureBookPurpose(spec.purpose)) return;  // lane report1: a book beside the drawings, not the project's choice
    const std::string p = doc::drawingChoices(modeler.document()).drawingSetPurpose;
    if (p == spec.purpose) return;
    spec.purpose = p;
    firstTotal = -1;
    currentIssue = -1;
    if (purposeBox) {
      const QSignalBlocker block(purposeBox);
      purposeBox->setCurrentIndex(std::max(0, purposeBox->findData(QString::fromStdString(p))));
    }
  }
  void start() {
    if (running || writing) {
      dirty = true;
      return;
    }
    followTheModelsPurpose();
    const bool shown = set.has_value();
    showKept();
    if (shown) stale = true;  // what is shown is made again: old until the new one comes
    auto snapshot = std::make_shared<const doc::Document>(modeler.document());
    madeFrom.reset();
    madeState = modeler.document().keptState(true);
    const auto knownNotFit = modeler.document().keptAlready<std::string>(kNotFitKept, true);
    fresh = std::make_shared<Fresh>();
    replacedNow = 0;
    // Lane uifuzz1: the job's own copy of what the spec only points to (it may go on after the window is closed).
    auto evidence = spec.heightEvidence ? std::make_shared<const doc::HeightLimitEvidence>(*spec.heightEvidence) : nullptr;
    job = std::async(std::launch::async, [snapshot, spec = spec, fresh = fresh, evidence, knownNotFit] {
      Made made;
      // Lane memgrow1: left, it ends at the next result asked for, not only at the next sheet (the first one takes long: closed and
      // opened again and again, they were all at work side by side, each with its copy of the model).
      const doc::KeptStopScope scope(&fresh->left);
      made.model = snapshot;
      // Lane perfdrawings2: each sheet as it is finished, checked, for the window to show in place of the old one.
      std::map<std::string, std::vector<draw::SheetFinding>> checked;
      doc::DrawingSetSpec making = spec;
      making.heightEvidence = evidence.get();
      making.onSheet = [&](const std::string& number, const std::string& name, const draw::Sheet& sheet) {
        if (fresh->left) throw Left{};
        std::vector<draw::SheetFinding> found = draw::checkSheet(sheet, 500);
        checked[number + "|" + name] = found;
        std::lock_guard<std::mutex> lock(fresh->mutex);
        fresh->sheets.push_back({number, name, sheet, std::move(found)});
        ++fresh->made;
      };
      try {
        auto s = doc::drawingSet(*snapshot, making);
        if (!s) {
          made.error = s.error();
          return made;
        }
        made.set = std::move(s.value());
        if (fresh->left) return made;
        for (std::size_t i = 0; i < made.set->sheets.size(); ++i) {  // lane drawhub
          const auto before = checked.find(made.set->numbers[i] + "|" + made.set->names[i]);
          made.findings.push_back(before != checked.end() ? std::move(before->second) : draw::checkSheet(made.set->sheets[i], 500));
        }
        if (spec.purpose == "submit") made.notFit = knownNotFit ? *knownNotFit : doc::doesNotFitLine(doc::doesNotFit(*snapshot));
      } catch (const Left&) {  // nobody waits for it
      } catch (const doc::KeptStopped&) {
      }
      return made;
    });
    running = true;
    timer->start();
    showStatus();
  }
  // Lane perfdrawings2: the sheets made again so far put in place of the old ones shown (the same number and name; a
  // sheet that came out as it was stays). `show`: the list and the paper shown again.
  void takeFresh(bool show) {
    if (!fresh) return;
    std::vector<Fresh::One> got;
    {
      std::lock_guard<std::mutex> lock(fresh->mutex);
      got.swap(fresh->sheets);
    }
    if (!set || got.empty()) return;
    const int shown = index();
    bool any = false, current = false;
    for (Fresh::One& one : got)
      for (std::size_t i = 0; i < set->sheets.size(); ++i) {
        if (set->numbers[i] != one.number || set->names[i] != one.name) continue;
        if (fingerprint(set->sheets[i]) != fingerprint(one.sheet)) {
          set->sheets[i] = std::move(one.sheet);
          if (findings.size() < set->sheets.size()) findings.resize(set->sheets.size());
          findings[i] = std::move(one.findings);
          ++replaced, ++replacedNow;
          any = true;
          current = current || static_cast<int>(i) == shown;
        }
        break;
      }
    if (!any || !show) return;
    buildIssues();
    fillList();
    if (current) showCurrent(true);
    else showStatus();
  }
  void poll(bool wait) {
    if (!running || writing) return;
    if (!wait && job.wait_for(std::chrono::milliseconds(0)) != std::future_status::ready) {
      takeFresh(true);
      if (fresh && fresh->made.load() != shownMade) {  // lane persona1b (U-19)
        shownMade = fresh->made.load();
        showStatus();
      }
      return;
    }
    auto made = job.get();
    running = false;
    takeFresh(false);  // counted; the whole set comes below
    if (dirty) {  // changed again meanwhile: what was made is already old
      dirty = false;
      start();
      if (wait) poll(true);
      return;
    }
    timer->stop();
    stale = false;
    if (!made.set) {
      say(QStringLiteral("図面一式を作れませんでした：%1").arg(QString::fromStdString(made.error)), true);
      return;
    }
    set = std::move(*made.set);
    madeFrom = std::move(made.model);
    if (spec.purpose == "submit" && madeState && *madeState == modeler.document().keptState(true))  // the window opened again has it
      modeler.document().kept<std::string>(kNotFitKept, [&] { return made.notFit; }, true);
    // Lane submitset (模擬審査 S-1): the application set with words still to decide says so.
    // Lane wronganswer1 (docs/406 その 46, G): and what does not fit when built as drawn, before it is written out.
    const QString notFit = spec.purpose == "submit" ? QString::fromStdString(made.notFit) : QString();
    if (spec.purpose == "submit" && set->unfinished == 0 && !notFit.isEmpty()) say(notFit, true);
    if (spec.purpose == "submit" && set->unfinished > 0)
      say((notFit.isEmpty() ? QString() : notFit + QLatin1Char('\n')) +
              QStringLiteral("提出用ですが%1が %2 か所（%3 枚）残っています。表紙と図面リストに「未完」と出ます。最初の紙：%4")
              .arg(QString::fromStdString(doc::unfinishedKinds(set->outside > 0)))  // lane drawreview5
              .arg(set->unfinished)
              .arg(static_cast<int>(set->unfinishedSheets.size()))
              .arg(QString::fromStdString(set->unfinishedSheets.front())),
          true);
    findings = std::move(made.findings);
    lastFindings().clear();
    for (std::size_t i = 0; i < set->sheets.size() && i < findings.size(); ++i)
      lastFindings()[set->numbers[i] + "|" + set->names[i]] = {fingerprint(set->sheets[i]), findings[i]};
    buildIssues();
    if (firstTotal < 0) firstTotal = total();
    fillList();
    showCurrent(keepView);
    keepView = true;
  }

  // Lane drawhub: the check's findings as marks on the words (one mark per word, with all that was found on it).
  void buildIssues() {
    issues.assign(set ? set->sheets.size() : 0, {});
    if (!set) return;
    for (std::size_t i = 0; i < set->sheets.size() && i < findings.size(); ++i) {
      const draw::Sheet& sheet = set->sheets[i];
      const double s = sheet.scale > 0 ? sheet.scale : 1.0;
      std::map<std::string, std::size_t> seen;
      for (const draw::SheetFinding& f : findings[i]) {
        if (f.kind != "text_on_text" && f.kind != "off_paper" && f.kind != "off_frame" &&
            !(lines && f.kind == "line_through_text"))
          continue;
        const QPointF at(f.at.X(), f.at.Y());
        const draw::Item* word = nullptr;
        double best = 1.0;  // mm
        for (const draw::Item& item : sheet.items) {
          if (item.kind != draw::Item::Kind::Text || item.points.empty() || item.text != f.text) continue;
          const double d = std::hypot(item.points.front().X() / s - at.x(), item.points.front().Y() / s - at.y());
          if (d < best) best = d, word = &item;
        }
        const std::string key = word ? word->labelKey : std::string();
        const std::string id = !key.empty() ? key : f.text + "@" + std::to_string(std::lround(at.x() * 10)) + "," +
                                                       std::to_string(std::lround(at.y() * 10));
        const QString what = issueWhat(f);
        auto it = seen.find(id);
        if (it != seen.end()) {
          IssueMark& m = issues[i][it->second];
          if (!m.what.contains(what)) m.what << what;
          continue;
        }
        IssueMark m;
        m.key = key;
        m.text = f.text;
        m.at = at;
        m.what << what;
        if (!key.empty())
          for (const draw::Item& item : sheet.items)
            if (item.kind == draw::Item::Kind::Text && item.labelKey == key && !item.points.empty()) m.box.add(boxOf(item, s));
        if (m.box.empty() && word) m.box = boxOf(*word, s);
        seen[id] = issues[i].size();
        issues[i].push_back(std::move(m));
      }
    }
  }
  int total() const {
    int n = 0;
    for (const auto& marks : issues) n += static_cast<int>(marks.size());
    return n;
  }
  const std::vector<IssueMark>* marksHere() const {
    const int i = index();
    return i < 0 || static_cast<std::size_t>(i) >= issues.size() ? nullptr : &issues[static_cast<std::size_t>(i)];
  }
  int issuesHere() const {
    const auto* m = marksHere();
    return m ? static_cast<int>(m->size()) : 0;
  }

  void fillList() {
    const QSignalBlocker block(list);
    const int was = index();
    list->clear();
    thumbsToPaint.clear();
    if (!set) return;
    for (std::size_t i = 0; i < set->sheets.size(); ++i) {
      const int n = byHand(set->sheets[i]);
      const int k = i < issues.size() ? static_cast<int>(issues[i].size()) : 0;
      QString marks;
      if (k) marks += QStringLiteral("　⚠%1").arg(k);
      if (n) marks += QStringLiteral("　✎%1").arg(n);
      auto* item = new QListWidgetItem(QStringLiteral("%1　%2%3")
                                           .arg(QString::fromStdString(set->numbers[i]), QString::fromStdString(set->names[i]), marks));
      if (k) item->setForeground(meaningText(Meaning::Bad));
      else if (n) item->setForeground(meaningText(Meaning::Guide));
      QStringList tip;
      if (k) tip << QStringLiteral("字の重なりなど %1 件（赤い丸の所）").arg(k);
      if (n) tip << QStringLiteral("手で仕上げた字が %1 つあります").arg(n);
      item->setToolTip(tip.join(QStringLiteral("\n")));
      const std::string id = set->numbers[i] + "|" + set->names[i];
      const auto t = thumbs.find(id);
      if (t != thumbs.end()) item->setIcon(t->second.second);
      if (t == thumbs.end() || t->second.first != fingerprint(set->sheets[i])) thumbsToPaint.push_back(static_cast<int>(i));
      list->addItem(item);
    }
    if (was >= 0) list->setCurrentRow(was);
    if (!thumbsToPaint.empty()) thumbTimer->start();
  }
  // A few small pictures at a time (the window stays usable while a large set is painted).
  void paintThumbs() {
    if (!set) {
      thumbTimer->stop();
      return;
    }
    const QSize size = list->iconSize();
    const qreal ratio = list->devicePixelRatioF();
    for (int n = 0; n < 3 && !thumbsToPaint.empty(); ++n) {
      const int i = thumbsToPaint.front();
      thumbsToPaint.erase(thumbsToPaint.begin());
      if (i < 0 || static_cast<std::size_t>(i) >= set->sheets.size()) continue;
      const draw::Sheet& sheet = set->sheets[static_cast<std::size_t>(i)];
      QImage image(size * ratio, QImage::Format_RGB32);
      image.setDevicePixelRatio(ratio);
      image.fill(list->palette().base().color());
      QPainter painter(&image);
      const double fit = std::min(size.width() / sheet.paperWidth, size.height() / sheet.paperHeight);
      const QSizeF paper(sheet.paperWidth * fit, sheet.paperHeight * fit);
      renderSheet(painter, sheet, QRectF(QPointF((size.width() - paper.width()) / 2, (size.height() - paper.height()) / 2), paper));
      painter.setPen(QColor(0x9a, 0xa0, 0xa6));
      painter.setBrush(Qt::NoBrush);
      painter.drawRect(QRectF(QPointF((size.width() - paper.width()) / 2, (size.height() - paper.height()) / 2), paper));
      painter.end();
      const QIcon icon(QPixmap::fromImage(image));
      thumbs[set->numbers[static_cast<std::size_t>(i)] + "|" + set->names[static_cast<std::size_t>(i)]] = {fingerprint(sheet), icon};
      if (QListWidgetItem* item = list->item(i)) item->setIcon(icon);
    }
    if (thumbsToPaint.empty()) thumbTimer->stop();
  }

  // The panel of the check: how many are left (and how many were cleared since the window opened), this sheet's, the
  // mark taken.
  bool sideWanted() const {
    const std::string& key = canvas->selected;
    if (!key.empty() && !canvas->linesOf(key).empty() && key != sideClosedFor) return true;
    return sidePinned || (!sideClosed && issuesHere() > 0);
  }
  void placeSide() {
    if (!sideArea) return;
    const bool on = sideWanted() && !canvas->carrying() && (sideArea->isVisibleTo(canvas) || !canvas->holding());
    if (on) {
      const int w = sideArea->width(), h = canvas->height();
      int x = canvas->width() - w;
      // Never on the word taken: at the other end then.
      if (const PaperBox box = canvas->wordBox(canvas->selected); !canvas->selected.empty() && !box.empty()) {
        const int at = canvas->toWidget(box.centre()).toPoint().x();
        if (at > x && at > w) x = 0;
      }
      sideArea->setGeometry(x, 0, w, h);
      sideArea->raise();
    }
    sideArea->setVisible(on);
    if (barIssues) barIssues->setChecked(sideWanted());
  }
  void toggleSide() {
    if (sideWanted()) {
      sidePinned = false;
      sideClosed = true;
      sideClosedFor = canvas->selected;
    } else {
      sidePinned = true;
      sideClosed = false;
      sideClosedFor.clear();
    }
    placeSide();
  }
  void showIssues() {
    const int left = total(), here = issuesHere();
    canvas->issues = marksHere();
    canvas->currentIssue = currentIssue;
    if (left == 0) {
      issuesLabel->setText(QStringLiteral("重なりは残っていません ✓"));
      showMeaning(issuesLabel, Meaning::Good, QStringLiteral("font-weight: bold; font-size: 15px;"));
    } else {
      issuesLabel->setText(QStringLiteral("⚠ 残り %1 件").arg(left));
      showMeaning(issuesLabel, Meaning::Bad, QStringLiteral("font-weight: bold; font-size: 15px;"));
    }
    if (barIssues) {
      barIssues->show();
      barIssues->setText(left == 0 ? QStringLiteral("✓ 重なりなし") : QStringLiteral("⚠ 重なり %1 件").arg(left));
      barIssues->setAccessibleName(QStringLiteral("字の重なり・この紙の縮尺の欄を出す・しまう"));
      barIssues->setStyleSheet(QStringLiteral("color: %1; font-weight: bold;").arg(meaningText(left == 0 ? Meaning::Good : Meaning::Bad).name()));
      barIssues->setToolTip(left == 0 ? QStringLiteral("点検で見つかった字の重なりは、全部直っています。押すと、点検・この紙の縮尺の欄を出します")
                                      : QStringLiteral("書き出す前に、紙の上の赤い丸の所を直せます。押すと、「次の重なり」の欄を出す・しまう"));
    }
    const int first = std::max(firstTotal, left);
    progress->setRange(0, std::max(1, first));
    progress->setValue(first - left);
    progress->setFormat(first > 0 ? QStringLiteral("はじめ %1 件のうち %2 件 直しました").arg(first).arg(first - left)
                                  : QStringLiteral("はじめから重なりはありません"));
    sheetIssues->setText(QStringLiteral("この紙：%1 件").arg(here));
    prevIssue->setEnabled(left > 0);
    nextIssue->setEnabled(left > 0);
    prevIssue->setVisible(left > 0);  // nothing to go to: not a grey pair
    nextIssue->setVisible(left > 0);
    issueText->setVisible(here > 0);
    const auto* marks = marksHere();
    if (marks && currentIssue >= 0 && currentIssue < static_cast<int>(marks->size())) {
      const IssueMark& m = (*marks)[static_cast<std::size_t>(currentIssue)];
      issueText->setText(QStringLiteral("%1.「%2」：%3\n%4")
                             .arg(currentIssue + 1)
                             .arg(QString::fromStdString(m.text), m.what.join(QStringLiteral("・")),
                                  m.key.empty() ? QStringLiteral("この字は動かせません（図の作りで直します）")
                                                : QStringLiteral("字をつかんで、空いている所へ動かします。")));
    } else {
      issueText->setText(here ? QStringLiteral("紙の上の赤い丸を押すと、その字をつかみます。") : QString());
    }
    canvas->update();
    placeSide();
  }
  // Mark n of this sheet taken: its word selected, the paper brought to it.
  void takeIssue(int n) {
    const auto* marks = marksHere();
    if (!marks || n < 0 || n >= static_cast<int>(marks->size())) return;
    currentIssue = n;
    const IssueMark& m = (*marks)[static_cast<std::size_t>(n)];
    canvas->select(m.key);
    canvas->focusOn(m.box.empty() ? m.at : m.box.centre());
    showPanel();
    showIssues();
    message = QStringLiteral("%1 件目：「%2」%3").arg(n + 1).arg(QString::fromStdString(m.text), m.what.join(QStringLiteral("・")));
    failed = false;
    showStatus();
  }
  // The next (or previous) mark, through the set from the sheet shown.
  bool goToIssue(bool next) {
    if (!set || total() == 0) return false;
    const int count = static_cast<int>(set->sheets.size());
    int sheetAt = std::max(0, index());
    int at = currentIssue;
    for (int step = 0; step <= count; ++step) {
      const int k = static_cast<int>(issues[static_cast<std::size_t>(sheetAt)].size());
      const int want = next ? at + 1 : (at < 0 ? k - 1 : at - 1);
      if (want >= 0 && want < k) {
        if (sheetAt != index()) {
          currentNumber = set->numbers[static_cast<std::size_t>(sheetAt)];
          currentName = set->names[static_cast<std::size_t>(sheetAt)];
          canvas->selected.clear();
          currentIssue = -1;
          showCurrent(false);
        }
        takeIssue(want);
        return true;
      }
      sheetAt = (sheetAt + (next ? 1 : count - 1)) % count;
      at = -1;
    }
    return false;
  }
  void showPage() {
    const int i = index(), n = set ? static_cast<int>(set->sheets.size()) : 0;
    pageLabel->setText(i < 0 ? QString() : QStringLiteral("%1 / %2 枚").arg(i + 1).arg(n));
    prevPage->setEnabled(i > 0);
    nextPage->setEnabled(i >= 0 && i + 1 < n);
  }
  bool goToPage(int i) {
    if (!set || i < 0 || static_cast<std::size_t>(i) >= set->sheets.size()) return false;
    currentNumber = set->numbers[static_cast<std::size_t>(i)];
    currentName = set->names[static_cast<std::size_t>(i)];
    canvas->selected.clear();
    currentIssue = -1;
    message.clear();
    showCurrent(false);
    return true;
  }

  // Lane guispeed2: the model the set was made of, with what was worked out of it, while it is still the model as it is; else a
  // new copy. For one other thread at a time, while this one waits.
  std::shared_ptr<const doc::Document> modelAside() {
    if (!madeFrom || !madeState || !(*madeState == modeler.document().keptState(true))) {
      madeFrom = std::make_shared<const doc::Document>(modeler.document());
      madeState = modeler.document().keptState(true);
    }
    return madeFrom;
  }
  // The set being made waited for, with the window alive; false: 中止.
  bool waitForSet() {
    if (!running) return true;
    Aside state;
    waitAside(q, QStringLiteral("drawingSetWait"), QStringLiteral("図面一式"), QStringLiteral("図面一式を作っています…"), state,
              [&] { return !running || state.stop; });
    return !running;
  }
  // The sheets written by `work` on another thread; what came to be changed meanwhile (the AI) is made afterwards.
  Status write(const std::function<Status(Aside&)>& work) {
    writing = true;
    struct Over {
      Impl& d;
      ~Over() {
        d.writing = false;
        if (std::exchange(d.dirty, false)) d.start();
      }
    } over{*this};
    return workAside<Status>(q, QStringLiteral("drawingSetWriting"), QStringLiteral("図面一式"), QStringLiteral("図面一式を書き出しています…"), [&](Aside& state) {
      const doc::KeptStopScope scope(&state.stop);
      try {
        return work(state);
      } catch (const doc::KeptStopped&) {
        return stoppedByHand();
      }
    });
  }
  static Status stoppedByHand() { return Status::failure("中止しました（何も書いていません）"); }

  // Lane drawhub: the set written out as it is shown.
  // Lane submitset (模擬審査 S-1): written as shown unless the person chose to stop while 未入力・要確認 are left.
  std::optional<std::string> stopped() const {
    if (!set || spec.purpose != "submit" || set->unfinished == 0 || !stopUnfinished || !stopUnfinished->isChecked()) return std::nullopt;
    return doc::unfinishedKinds(set->outside > 0) + "が " + std::to_string(set->unfinished) + " か所残っているので書き出しません（何も書いていません）";
  }
  // Lane oneanswer1 (SubmissionControl.h): what the app did not check, in files of its own beside the application set.
  QString controlSaid;  // the line after writing ("" : not the application set)
  // Worked out before anything is written (lane guispeed2): 中止 while it is counted leaves no file behind.
  std::optional<Result<doc::SubmissionControl>> controlOf(const doc::Document& model) const {
    if (spec.purpose != "submit") return std::nullopt;
    return doc::submissionControl(model, *set, spec);
  }
  // (on the writing thread; what is to be said comes back in `said`)
  static Status writeControl(const std::optional<Result<doc::SubmissionControl>>& control, const QString& folder, const QString& base,
                             const QString& format, bool replace, QString& said) {
    if (!control) return Status::success();
    if (!*control) return Status::failure(control->error());
    const auto& sheets = (*control)->sheets;
    const QString name = base + QString::fromUtf8(doc::kSubmissionControlTitle);
    const std::size_t files = format == QLatin1String("pdf") ? 1 : sheets.size();
    std::vector<QString> paths;
    for (std::size_t i = 0; i < files; ++i) {
      paths.push_back(QDir(folder).filePath(QStringLiteral("控え-%1_%2.%3").arg(i + 1).arg(name, format)));
      if (!replace && QFileInfo::exists(paths.back())) return Status::failure("「" + QFileInfo(paths.back()).fileName().toStdString() + "」がもうあります");
    }
    if (format == QLatin1String("pdf")) {
      if (const Status s = writePdfPages(sheets, paths.front()); !s) return s;
    } else {
      for (std::size_t i = 0; i < files; ++i)
        if (const Status s = writeSheet(sheets[i], paths[i].toStdString(), format); !s) return s;
    }
    said = QString::fromStdString(doc::submissionControlLine(**control, QFileInfo(paths.front()).fileName().toStdString()));
    return Status::success();
  }
  // One sheet as a file: dxf, jww, or a picture of the paper as it prints (200 dots an inch, on white).
  static Status writeSheet(const draw::Sheet& sheet, const std::string& path, const QString& format) {
    if (format != QLatin1String("png")) return format == QLatin1String("jww") ? draw::writeJww(sheet, path) : draw::writeDxf(sheet, path);
    const double dots = 200.0 / 25.4;
    QImage image(std::max(1, static_cast<int>(std::lround(sheet.paperWidth * dots))),
                 std::max(1, static_cast<int>(std::lround(sheet.paperHeight * dots))), QImage::Format_RGB32);
    image.fill(Qt::white);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    renderSheet(painter, sheet, QRectF(0, 0, image.width(), image.height()));
    painter.end();
    image.setDotsPerMeterX(static_cast<int>(std::lround(200.0 / 0.0254)));
    image.setDotsPerMeterY(static_cast<int>(std::lround(200.0 / 0.0254)));
    return image.save(QString::fromStdString(path), "PNG") ? Status::success() : Status::failure("画像を保存できません：" + path);
  }
  // Lane guispeed2: on another thread, the window alive, with 中止 (nothing is written then).
  Result<int> writePdf(const QString& path) {
    controlSaid.clear();
    if (!waitForSet()) return Result<int>::failure(stoppedByHand().message());
    if (!set) return Result<int>::failure("図面一式がまだできていません");
    if (const auto why = stopped()) return Result<int>::failure(*why);
    const auto model = modelAside();
    QString said;
    const Status s = write([&](Aside& state) -> Status {
      const auto control = controlOf(*model);
      state.all = static_cast<int>(set->sheets.size());
      const Status pages = writePdfPages(set->sheets, path, [&](std::size_t i) {
        state.done = static_cast<int>(i);
        return !state.stop;
      });
      if (!pages) return pages;
      // (the same name replaced, as the set's own: the person was asked about it)
      return writeControl(control, QFileInfo(path).absolutePath(), QFileInfo(path).completeBaseName() + QStringLiteral("_"), QStringLiteral("pdf"), true, said);
    });
    if (!s) return Result<int>::failure(s.message());
    controlSaid = said;
    return static_cast<int>(set->sheets.size());
  }
  Result<int> writeFiles(const QString& folder, const QString& format) {
    if (format != QLatin1String("dxf") && format != QLatin1String("jww") && format != QLatin1String("png"))
      return Result<int>::failure("dxf・jww・png のどれかを選びます");
    controlSaid.clear();
    if (!waitForSet()) return Result<int>::failure(stoppedByHand().message());
    if (!set) return Result<int>::failure("図面一式がまだできていません");
    if (const auto why = stopped()) return Result<int>::failure(*why);
    const std::filesystem::path dir = std::filesystem::u8path(folder.toStdString());
    std::error_code error;
    if (!std::filesystem::is_directory(dir, error)) return Result<int>::failure("フォルダがありません");
    std::vector<std::filesystem::path> paths;
    for (std::size_t i = 0; i < set->sheets.size(); ++i) {
      std::string name = set->numbers[i] + "_" + set->names[i] + "." + format.toStdString();
      for (char& c : name)
        if (std::string("\\/:*?\"<>|").find(c) != std::string::npos) c = '_';
      paths.push_back(dir / std::filesystem::u8path(name));
      if (std::filesystem::exists(paths.back(), error))
        return Result<int>::failure("「" + paths.back().filename().u8string() + "」がもうあります（何も書いていません）");
    }
    const auto model = modelAside();
    QString said;
    const Status s = write([&](Aside& state) -> Status {
      const auto control = controlOf(*model);
      state.all = static_cast<int>(set->sheets.size());
      for (std::size_t i = 0; i < set->sheets.size(); ++i) {
        if (state.stop) {  // what was written so far is this writing's own (none of the names was there before): taken away again
          std::error_code gone;
          for (std::size_t k = 0; k < i; ++k) std::filesystem::remove(paths[k], gone);
          return stoppedByHand();
        }
        if (const Status one = writeSheet(set->sheets[i], paths[i].u8string(), format); !one) return one;
        state.done = static_cast<int>(i + 1);
      }
      return writeControl(control, folder, QString::fromStdString(spec.prefix), format, false, said);
    });
    if (!s) return Result<int>::failure(s.message());
    controlSaid = said;
    return static_cast<int>(set->sheets.size());
  }
  // Before writing: what is left of the check, said once more.
  bool goAhead(const QString& title) {
    return total() == 0 ||
           QMessageBox::question(q, title,
                                 QStringLiteral("字の重なりなどが %1 件残っています（紙の上の赤い丸）。このまま書き出しますか？").arg(total())) ==
               QMessageBox::Yes;
  }
  void askPdf() {
    if (!goAhead(QStringLiteral("PDF で書き出す"))) return;
    const QString path = QFileDialog::getSaveFileName(q, QStringLiteral("図面一式を PDF で書き出す"),
                                                      spec.purpose == doc::kStructurePurpose ? QStringLiteral("構造計算書.pdf") : doc::structureBookPurpose(spec.purpose) ? QStringLiteral("構造計算の図.pdf") : QStringLiteral("図面一式.pdf"),
                                                      QStringLiteral("PDF (*.pdf)"));
    if (path.isEmpty()) return;
    const auto done = writePdf(path);
    if (!done) say(QStringLiteral("PDF を書き出せませんでした：%1").arg(QString::fromStdString(done.error())), true);
    else say(QStringLiteral("図面一式（%1 枚）を PDF に書き出しました：%2").arg(*done).arg(QDir::toNativeSeparators(path))+ (controlSaid.isEmpty() ? QString() : QStringLiteral("\n") + controlSaid));
  }
  // Lane dxffix1: a character a DXF / JWW cannot hold (a rare kanji of a name) is told, not only written 「〓」.
  QString notWritten(const QString& format) const {
    if (!set || (format != QLatin1String("dxf") && format != QLatin1String("jww"))) return {};
    std::string missing;
    for (const std::string& c : draw::charactersNotWritten(set->sheets)) missing += c;
    return missing.empty() ? QString() : QStringLiteral("。字の符号が無く「〓」と書いた字：%1").arg(QString::fromStdString(missing));
  }
  void askFiles(const QString& format) {
    if (!goAhead(QStringLiteral("%1 で書き出す").arg(format.toUpper()))) return;
    const QString folder = QFileDialog::getExistingDirectory(q, QStringLiteral("図面一式を %1 で書き出すフォルダ").arg(format.toUpper()));
    if (folder.isEmpty()) return;
    const auto done = writeFiles(folder, format);
    if (!done) say(QStringLiteral("%1 を書き出せませんでした：%2").arg(format.toUpper(), QString::fromStdString(done.error())), true);
    else say(QStringLiteral("図面一式（%1 枚）を %2 で書き出しました（紙ごとに 1 ファイル）：%3")
                 .arg(*done).arg(format.toUpper(), QDir::toNativeSeparators(folder)) + notWritten(format) + (controlSaid.isEmpty() ? QString() : QStringLiteral("\n") + controlSaid));
  }
  // A window of the main one (a setting of the set): afterwards the set made again.
  void openAndRemake(const std::function<void()>& open) {
    if (!open) return;
    open();
    showPanel();
    start();
  }
  void setArrangement(int a) {
    spec.tablesWithPlan = a == 1;
    spec.combineViews = a == 2;
    firstTotal = -1;
    currentIssue = -1;
    start();
  }
  int arrangement() const { return spec.combineViews ? 2 : spec.tablesWithPlan ? 1 : 0; }
  // Lane submitset: which sheets (all / submit / keep), made again.
  void setPurpose(const std::string& p) {
    spec.purpose = p;
    firstTotal = -1;
    currentIssue = -1;
    start();
  }
  void showCurrent(bool keep) {
    const int i = index();
    if (i < 0) {
      canvas->issues = nullptr;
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
    // Lane drawhub: the mark taken stays taken while its word is still pointed at (else it was cleared).
    currentIssue = -1;
    if (const auto* marks = marksHere(); marks && !canvas->selected.empty())
      for (std::size_t n = 0; n < marks->size(); ++n)
        if ((*marks)[n].key == canvas->selected) currentIssue = static_cast<int>(n);
    showPanel();
    showIssues();
    showPage();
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
    if (key != sideClosedFor) sideClosedFor.clear();
    wordBox->setEnabled(any);
    wordBox->setVisible(any);
    // The word's box first; under the check while there are overlaps to go through (「次の重なり」 stays under the pointer).
    if (auto* column = qobject_cast<QVBoxLayout*>(wordBox->parentWidget()->layout()))
      if (const int place = total() > 0 ? 2 : 1; column->indexOf(wordBox) != place) {
        column->removeWidget(wordBox);
        column->insertWidget(place, wordBox);
      }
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
      for (QWidget* w : {static_cast<QWidget*>(text), static_cast<QWidget*>(applyText), wrapNote}) w->setVisible(breakable);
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
    placeSide();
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
  setWindowTitle(QStringLiteral("図面一式（プレビュー・重なりの手直し・書き出し）"));
  auto* all = new QVBoxLayout(this);

  // Lane drawhub: the one row of what is done with the set: how it is put together, write it out, its paper and
  // scales, how it is drawn, the single drawings.
  auto* bar = new QHBoxLayout;
  bar->setObjectName(QStringLiteral("drawingSetHubBar"));
  all->addLayout(bar);
  bar->addWidget(new QLabel(QStringLiteral("まとめ方")));
  d->arrangementBox = new QComboBox;
  d->arrangementBox->setObjectName(QStringLiteral("sheetLayoutArrangement"));
  d->arrangementBox->addItem(QStringLiteral("1 枚に 1 つの図（図番つき）"), 0);
  d->arrangementBox->addItem(QStringLiteral("表を 1 階の平面図に並べる"), 1);
  d->arrangementBox->addItem(QStringLiteral("平面図・立面図と断面図をそれぞれ 1 枚にまとめる"), 2);
  d->arrangementBox->setMinimumWidth(d->arrangementBox->fontMetrics().horizontalAdvance(d->arrangementBox->itemText(0)) + 40);  // lane uxwalk1: its 1st choice was cut
  d->arrangementBox->setToolTip(QStringLiteral("書き出す時も、このまとめ方で書き出します"));
  bar->addWidget(d->arrangementBox);
  // Lane submitset (docs/lanes/submitset.md): the application's sheets or the office's.
  bar->addWidget(new QLabel(QStringLiteral("出す範囲")));
  d->purposeBox = new QComboBox;
  d->purposeBox->setObjectName(QStringLiteral("sheetLayoutPurpose"));
  // docs/lanes/uxreview1.md: as wide as their longest choice, these two pushed the window past the screen's right edge once
  // the count of overlaps came up. Their list opens at its whole width.
  for (auto* box : {d->arrangementBox, d->purposeBox}) {
    box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    box->setMinimumContentsLength(14);
  }
  d->purposeBox->addItem(QStringLiteral("全部"), QStringLiteral("all"));
  d->purposeBox->addItem(QStringLiteral("提出用（確認申請に添付する図面）"), QStringLiteral("submit"));
  d->purposeBox->addItem(QStringLiteral("保存用（全部。提出か保存のみかを図面リストに）"), QStringLiteral("keep"));
  d->purposeBox->addItem(QStringLiteral("実施図（工事に使う図面の一式）"), QStringLiteral("construction"));  // lane ceiling1
  d->purposeBox->addItem(QStringLiteral("構造計算書（A4 縦の 1 冊）"), QString::fromLatin1(doc::kStructurePurpose));  // lane report1
  d->purposeBox->addItem(QStringLiteral("構造計算の図だけ（検定比図・応力図・基礎反力図）"), QString::fromLatin1(doc::kStructureFiguresPurpose));  // lane structfig1
  d->purposeBox->setCurrentIndex(std::max(0, d->purposeBox->findData(QString::fromStdString(d->spec.purpose))));
  d->purposeBox->setToolTip(QStringLiteral(
      "提出用：構造計算をしない木造（特定木造建築物）は、基礎伏図・床伏図・小屋伏図・軸組図を外して図番を振り直します"
      "（施行規則 第1条の3 第1項第1号イ(2)）。構造計算をしたかどうかは、計画概要の「構造の確かめ方」で入れます。\n"
      "保存用：作った図面の全部。建築士事務所は設計図書を15年間保存します（建築士法 第24条の4）。\n"
      "実施図：工事に使う図面。天井伏図が加わり、申請だけに要る書類・計算・求積図は外れます（外した紙は図面リストに出ます）。"
      "図番は意匠 A-・構造 S-・設備 M-。\n"
      "構造計算書：図面ではなく、許容応力度計算の計算書です。章ごとに計算の答えを集め、まだ無い章は「未計算」と足りない物を書きます"
      "（参考値。適合の判定ではありません）。この選びはプロジェクトには残りません。\n"
      "構造計算の図だけ：計算書の中の図（部材ごとの検定比、鉛直荷重時の応力、基礎の接地圧）だけを出します。"));
  bar->addWidget(d->purposeBox);
  // Lane structfig1: from the book to its drawings, and back, with one press.
  auto* figures = new QPushButton(this);
  figures->setObjectName(QStringLiteral("sheetLayoutStructureFigures"));
  figures->setAutoDefault(false);
  const auto follow = [this, figures] {
    figures->setVisible(doc::structureBookPurpose(d->spec.purpose));
    figures->setText(d->spec.purpose == doc::kStructurePurpose ? QStringLiteral("図だけを見る") : QStringLiteral("計算書の全部を見る"));
    figures->setToolTip(QStringLiteral("構造計算書の全部と、図だけ（検定比図・応力図・基礎反力図）を切り替えます"));
  };
  follow();
  connect(figures, &QPushButton::clicked, this, [this] { setPurpose(d->spec.purpose == doc::kStructurePurpose ? doc::kStructureFiguresPurpose : doc::kStructurePurpose); });
  connect(d->purposeBox, &QComboBox::currentIndexChanged, figures, follow, Qt::QueuedConnection);
  bar->addWidget(figures);
  d->stopUnfinished = new QCheckBox(QStringLiteral("未入力が残る時は書き出さない"));
  d->stopUnfinished->setObjectName(QStringLiteral("sheetLayoutStopUnfinished"));
  d->stopUnfinished->setToolTip(QStringLiteral("提出用で「未入力」「要確認」が残る時に、PDF・DXF などを書き出しません（入れない時は、表紙と図面リストに「未完」と出して書き出します）"));
  bar->addWidget(d->stopUnfinished);
  auto* pdf = new QPushButton(QStringLiteral("PDF で書き出す..."));
  pdf->setObjectName(QStringLiteral("sheetLayoutPdf"));
  pdf->setToolTip(QStringLiteral("いま見ている図面一式を、1 つの PDF に書き出します（手直しも入ります）"));
  pdf->setAutoDefault(false);
  pdf->setStyleSheet(QStringLiteral("QPushButton { font-weight: bold; padding: 4px 12px; }"));
  auto* files = new QToolButton;
  files->setObjectName(QStringLiteral("sheetLayoutFiles"));
  files->setText(QStringLiteral("ほかの形式で書き出す"));
  files->setPopupMode(QToolButton::InstantPopup);
  files->setToolButtonStyle(Qt::ToolButtonTextOnly);
  auto* filesMenu = new QMenu(files);
  filesMenu->addAction(QStringLiteral("DXF で書き出す（紙ごとに 1 ファイル）..."), this, [this] { d->askFiles(QStringLiteral("dxf")); })
      ->setObjectName(QStringLiteral("sheetLayoutDxf"));
  filesMenu->addAction(QStringLiteral("JWW で書き出す（紙ごとに 1 ファイル）..."), this, [this] { d->askFiles(QStringLiteral("jww")); })
      ->setObjectName(QStringLiteral("sheetLayoutJww"));
  filesMenu->addAction(QStringLiteral("画像（PNG、200 dpi）で書き出す（紙ごとに 1 ファイル）..."), this, [this] { d->askFiles(QStringLiteral("png")); })
      ->setObjectName(QStringLiteral("sheetLayoutPng"));
  files->setMenu(filesMenu);
  // The paper (A3 / A2 / each sheet its own) and the sheets' scales.
  d->settingsButton = new QToolButton;
  d->settingsButton->setObjectName(QStringLiteral("sheetLayoutPaperMenu"));
  d->settingsButton->setText(QStringLiteral("紙と縮尺"));
  d->settingsButton->setPopupMode(QToolButton::InstantPopup);
  auto* paperMenu = new QMenu(d->settingsButton);
  auto* paperGroup = new QActionGroup(paperMenu);
  for (const auto& [key, label] : {std::pair{QStringLiteral("A3"), QStringLiteral("用紙 A3（申請図書の標準）")},
                                   std::pair{QStringLiteral("A2"), QStringLiteral("用紙 A2")},
                                   std::pair{QStringLiteral("auto"), QStringLiteral("用紙 自動（紙ごとに入る一番小さい紙）")}}) {
    QAction* a = paperMenu->addAction(label);
    a->setObjectName(QStringLiteral("sheetLayoutPaper_") + key);
    a->setCheckable(true);
    a->setChecked(QString::fromStdString(d->spec.paper) == key);
    paperGroup->addAction(a);
    connect(a, &QAction::triggered, this, [this, key = key] {
      QSettings().setValue(QStringLiteral("drawing/paper"), key);  // the same choice as ファイル › 図面一式 › 紙と縮尺
      d->spec.paper = key.toStdString();
      d->firstTotal = -1;
      d->say(QStringLiteral("用紙を %1 にしました。描き直しています").arg(key == QStringLiteral("auto") ? QStringLiteral("自動") : key));
      d->start();
    });
  }
  paperMenu->addSeparator();
  QAction* scales = paperMenu->addAction(QStringLiteral("紙ごとの縮尺..."), this, [this] { d->openAndRemake(d->hub.sheetScales); });
  scales->setObjectName(QStringLiteral("sheetLayoutScales"));
  d->settingsButton->setMenu(paperMenu);
  bar->addWidget(d->settingsButton);
  // How the drawings are drawn.
  d->drawnButton = new QToolButton;
  d->drawnButton->setObjectName(QStringLiteral("sheetLayoutDrawnMenu"));
  d->drawnButton->setText(QStringLiteral("描き方"));
  d->drawnButton->setPopupMode(QToolButton::InstantPopup);
  auto* drawnMenu = new QMenu(d->drawnButton);
  drawnMenu->addAction(QStringLiteral("図面のペン（字の高さ・引出線の角度・断熱ライン）..."), this, [this] { d->openAndRemake(d->hub.pen); })
      ->setObjectName(QStringLiteral("sheetLayoutPen"));
  drawnMenu->addAction(QStringLiteral("図面一式に出す断面..."), this, [this] { d->openAndRemake(d->hub.sections); })
      ->setObjectName(QStringLiteral("sheetLayoutSections"));
  drawnMenu->addAction(QStringLiteral("矩計図・展開図の設定..."), this, [this] { d->openAndRemake(d->hub.detail); })
      ->setObjectName(QStringLiteral("sheetLayoutDetail"));
  drawnMenu->addAction(QStringLiteral("特記仕様書の入力（実施図の仮設工事など）..."), this, [this] { d->openAndRemake(d->hub.specInputs); })
      ->setObjectName(QStringLiteral("sheetLayoutSpecInputs"));
  drawnMenu->addAction(QStringLiteral("仕上材の一覧（実施図のメーカー・品番・色）..."), this, [this] { d->openAndRemake(d->hub.finishMaterials); })
      ->setObjectName(QStringLiteral("sheetLayoutFinishMaterials"));
  drawnMenu->addAction(QStringLiteral("未入力と標準の仕様（まとめて入れる）..."), this, [this] { d->openAndRemake(d->hub.standardSpecs); })
      ->setObjectName(QStringLiteral("sheetLayoutStandardSpecs"));  // lane stdspec1
  d->drawnButton->setMenu(drawnMenu);
  bar->addWidget(d->drawnButton);
  // The drawings one by one (not the set).
  d->singleButton = new QToolButton;
  d->singleButton->setObjectName(QStringLiteral("sheetLayoutSingleMenu"));
  d->singleButton->setText(QStringLiteral("1 枚ずつの図面"));
  d->singleButton->setPopupMode(QToolButton::InstantPopup);
  auto* singleMenu = new QMenu(d->singleButton);
  singleMenu->addAction(QStringLiteral("平面・断面・立面・伏図を 1 枚ずつ（縮尺・切る位置を選ぶ）..."), this,
                        [this] { d->openAndRemake(d->hub.singleDrawing); })
      ->setObjectName(QStringLiteral("sheetLayoutSingle"));
  singleMenu->addAction(QStringLiteral("配置図だけ..."), this, [this] { d->openAndRemake(d->hub.sitePlan); })
      ->setObjectName(QStringLiteral("sheetLayoutSitePlan"));
  singleMenu->addAction(QStringLiteral("床面積・建築面積の求積図..."), this, [this] { d->openAndRemake(d->hub.areaEvidence); })
      ->setObjectName(QStringLiteral("sheetLayoutAreaEvidence"));
  d->singleButton->setMenu(singleMenu);
  bar->addWidget(d->singleButton);
  // What is left of the check at the right end; it opens the panel. (Lane uilayout1: the writing out is at the foot of the
  // window, as in every window.)
  bar->addStretch(1);
  d->barIssues = new QPushButton;
  d->barIssues->setObjectName(QStringLiteral("sheetLayoutBarIssues"));
  d->barIssues->setCheckable(true);
  d->barIssues->setAutoDefault(false);
  bar->addWidget(d->barIssues);
  d->barIssues->hide();  // lane guide2: an empty button until the sheets are checked
  connect(d->barIssues, &QPushButton::clicked, this, [this] { d->toggleSide(); });

  auto* hint = new DetailNote(
      QStringLiteral("赤い丸＝字の重なり。字をつかんで空いている所へ動かすと消えます。直したら、右下のボタンで書き出します。"),
      QStringLiteral("赤い丸を押すと、その字をつかみます。どの字も、青く光る所をつかめば動かせます（矢印キーで 0.5 mm、Shift で 5 mm）。\n"
                     "図の名前をつかむと図ごと、表の題名で表ごと。\n"
                     "ホイールで拡大、右ボタンのドラッグで紙を動かし、何も無い所のダブルクリックで全体に戻ります。"));
  hint->setObjectName(QStringLiteral("sheetLayoutHint"));
  all->addWidget(hint);
  auto* row = new QHBoxLayout;
  all->addLayout(row, 1);

  d->list = new QListWidget;
  d->list->setObjectName(QStringLiteral("sheetLayoutSheets"));
  d->list->setFixedWidth(280);
  d->list->setIconSize(QSize(96, 68));
  d->list->setWordWrap(true);
  d->list->setSpacing(1);
  d->list->setToolTip(QStringLiteral("全部の紙。⚠ は字の重なりなどの数、✎ は手で仕上げた字の数"));
  row->addWidget(d->list);

  auto* middle = new QVBoxLayout;
  row->addLayout(middle, 1);
  auto* pages = new QHBoxLayout;
  middle->addLayout(pages);
  d->prevPage = new QPushButton(QStringLiteral("◀ 前の紙"));
  d->prevPage->setObjectName(QStringLiteral("sheetLayoutPrevPage"));
  d->prevPage->setAutoDefault(false);
  d->nextPage = new QPushButton(QStringLiteral("次の紙 ▶"));
  d->nextPage->setObjectName(QStringLiteral("sheetLayoutNextPage"));
  d->nextPage->setAutoDefault(false);
  d->prevPage->setEnabled(false);  // lane guide2: no sheet yet
  d->nextPage->setEnabled(false);
  d->pageLabel = new QLabel;
  d->pageLabel->setObjectName(QStringLiteral("sheetLayoutPage"));
  d->pageLabel->setAlignment(Qt::AlignCenter);
  d->pageLabel->setMinimumWidth(90);
  pages->addStretch(1);
  pages->addWidget(d->prevPage);
  pages->addWidget(d->pageLabel);
  pages->addWidget(d->nextPage);
  pages->addStretch(1);

  d->canvas = new Canvas;
  middle->addWidget(d->canvas, 1);

  // Lane drawhub: the column beside the paper scrolls when the window is low (the check, the word, the paper).
  auto* sideArea = new QScrollArea(d->canvas);
  d->sideArea = sideArea;
  sideArea->setAutoFillBackground(true);
  sideArea->hide();
  d->canvas->onLayout = [this] { d->placeSide(); };
  sideArea->setObjectName(QStringLiteral("sheetLayoutSide"));
  sideArea->setWidgetResizable(true);
  sideArea->setFrameShape(QFrame::StyledPanel);
  sideArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  sideArea->setFixedWidth(302);
  auto* sideWidget = new QWidget;
  auto* side = new QVBoxLayout(sideWidget);
  side->setContentsMargins(4, 4, 6, 4);
  sideArea->setWidget(sideWidget);
  auto* put = new QPushButton(QStringLiteral("この欄をしまう ✕"));
  put->setObjectName(QStringLiteral("sheetLayoutSideClose"));
  put->setAutoDefault(false);
  put->setFlat(true);
  put->setToolTip(QStringLiteral("紙を広く見ます。右上の「重なり」を押すか、字をつかむと、また出ます"));
  side->addWidget(put, 0, Qt::AlignRight);
  connect(put, &QPushButton::clicked, this, [this] { d->toggleSide(); });
  // Lane drawhub: the check, counted down.
  auto* checkBox = new QGroupBox(QStringLiteral("字の重なり（図面の点検）"));
  checkBox->setObjectName(QStringLiteral("sheetLayoutCheck"));
  checkBox->setFixedWidth(270);
  auto* check = new QVBoxLayout(checkBox);
  d->issuesLabel = new QLabel;
  d->issuesLabel->setObjectName(QStringLiteral("sheetLayoutIssues"));
  check->addWidget(d->issuesLabel);
  d->progress = new QProgressBar;
  d->progress->setObjectName(QStringLiteral("sheetLayoutProgress"));
  d->progress->setTextVisible(true);
  check->addWidget(d->progress);
  d->sheetIssues = new QLabel;
  d->sheetIssues->setObjectName(QStringLiteral("sheetLayoutSheetIssues"));
  check->addWidget(d->sheetIssues);
  auto* goRow = new QHBoxLayout;
  d->prevIssue = new QPushButton(QStringLiteral("◀ 前の重なり"));
  d->prevIssue->setObjectName(QStringLiteral("sheetLayoutPrevIssue"));
  d->prevIssue->setAutoDefault(false);
  d->nextIssue = new QPushButton(QStringLiteral("次の重なり ▶"));
  d->nextIssue->setObjectName(QStringLiteral("sheetLayoutNextIssue"));
  d->nextIssue->setAutoDefault(false);
  goRow->addWidget(d->prevIssue);
  goRow->addWidget(d->nextIssue);
  check->addLayout(goRow);
  d->issueText = new QLabel;
  d->issueText->setObjectName(QStringLiteral("sheetLayoutIssueText"));
  d->issueText->setWordWrap(true);
  d->issueText->setTextFormat(Qt::PlainText);
  d->issueText->setAlignment(Qt::AlignLeft | Qt::AlignTop);
  d->issueText->setMinimumHeight(d->issueText->fontMetrics().lineSpacing() * 4 + 4);
  check->addWidget(d->issueText);
  auto* showMarks = new QCheckBox(QStringLiteral("赤い丸を出す"));
  showMarks->setObjectName(QStringLiteral("sheetLayoutShowIssues"));
  showMarks->setChecked(true);
  check->addWidget(showMarks);
  auto* withLines = new QCheckBox(QStringLiteral("線が字を通る物も数える"));
  withLines->setObjectName(QStringLiteral("sheetLayoutIssueLines"));
  withLines->setChecked(true);
  check->addWidget(withLines);
  side->addWidget(checkBox);
  connect(showMarks, &QCheckBox::toggled, this, [this](bool on) {
    d->canvas->showIssues = on;
    d->canvas->update();
  });
  connect(withLines, &QCheckBox::toggled, this, [this](bool on) {
    d->lines = on;
    d->buildIssues();
    d->firstTotal = d->total();
    d->currentIssue = -1;
    d->fillList();
    d->showCurrent(true);
  });
  d->wordBox = new QGroupBox(QStringLiteral("選んだ字"));
  d->wordBox->setFixedWidth(270);
  auto* panel = new QVBoxLayout(d->wordBox);
  d->word = new QLabel;
  d->word->setObjectName(QStringLiteral("sheetLayoutWord"));
  d->word->setWordWrap(true);
  panel->addWidget(d->word);
  auto* wrapNote = new QLabel(QStringLiteral("改行（切りたい所で Enter。字は変えられません）"));
  wrapNote->setWordWrap(true);  // lane uxwalk1: 「…変えられませ」 was cut
  d->wrapNote = wrapNote;
  panel->addWidget(wrapNote);
  d->text = new QPlainTextEdit;
  d->text->setObjectName(QStringLiteral("sheetLayoutText"));
  d->text->setFixedHeight(64);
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
  buttons->addButton(files, QDialogButtonBox::ActionRole);
  buttons->addButton(pdf, QDialogButtonBox::ActionRole);
  markOther(undo), markOther(redo), markOther(files);
  markMain(pdf);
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
  // Lane drawhub.
  d->thumbTimer = new QTimer(this);
  d->thumbTimer->setInterval(15);
  connect(d->thumbTimer, &QTimer::timeout, this, [this] { d->paintThumbs(); });
  connect(pdf, &QPushButton::clicked, this, [this] { d->askPdf(); });
  connect(d->purposeBox, &QComboBox::currentIndexChanged, this, [this](int) {
    const std::string chosen = d->purposeBox->currentData().toString().toStdString();
    // Lane submitset (F-20): kept with the project (one undo step), so the AI's commands give the same set.
    if (!doc::structureBookPurpose(chosen) && doc::drawingChoices(d->modeler.document()).drawingSetPurpose != chosen)
      if (const Status kept = d->modeler.setDrawingChoices({{"drawing_set_purpose", chosen}}); !kept)
        d->say(QString::fromStdString(kept.message()), true);
    d->setPurpose(chosen);
    d->say(d->spec.purpose == "submit" ? QStringLiteral("提出用の図面一式にします（添付しない図面を外して、図番を振り直します）")
           : d->spec.purpose == "keep" ? QStringLiteral("保存用の図面一式にします（全部の図面。図面リストに提出か保存のみか）")
           : d->spec.purpose == doc::kStructurePurpose
               ? QStringLiteral("構造計算書にします（章ごとに計算の答えを集め、構造図の番号を引きます）")
           : doc::structureBookPurpose(d->spec.purpose) ? QStringLiteral("構造計算書の図だけにします（検定比図・応力図・基礎反力図）")
           : d->spec.purpose == "construction"
               ? QStringLiteral("実施図の一式にします（天井伏図を加え、申請だけに要る紙を外して、図番を振り直します）")
                                       : QStringLiteral("全部の図面を出します"));
  });
  connect(d->arrangementBox, &QComboBox::currentIndexChanged, this, [this](int) {
    d->setArrangement(d->arrangementBox->currentData().toInt());
    d->say(QStringLiteral("まとめ方を変えました。描き直しています"));
  });
  connect(d->prevPage, &QPushButton::clicked, this, [this] { d->goToPage(d->index() - 1); });
  connect(d->nextPage, &QPushButton::clicked, this, [this] { d->goToPage(d->index() + 1); });
  connect(new QShortcut(QKeySequence(Qt::Key_PageUp), this), &QShortcut::activated, this, [this] { d->goToPage(d->index() - 1); });
  connect(new QShortcut(QKeySequence(Qt::Key_PageDown), this), &QShortcut::activated, this, [this] { d->goToPage(d->index() + 1); });
  connect(d->prevIssue, &QPushButton::clicked, this, [this] { d->goToIssue(false); });
  connect(d->nextIssue, &QPushButton::clicked, this, [this] { d->goToIssue(true); });
  connect(new QShortcut(QKeySequence(Qt::Key_F8), this), &QShortcut::activated, this, [this] { d->goToIssue(true); });
  connect(new QShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F8), this), &QShortcut::activated, this, [this] { d->goToIssue(false); });
  d->canvas->onIssue = [this](int n) { d->takeIssue(n); };

  d->canvas->editOf = [this](const std::string& key) {
    const auto edits = doc::labelEditsOf(d->modeler.document());
    const auto it = edits.find(key);
    return it == edits.end() ? draw::LabelEdit{} : it->second;
  };
  d->canvas->onSelect = [this](const std::string& key) {
    // Lane drawhub: a word with a mark chosen by hand takes its mark too.
    d->currentIssue = -1;
    if (const auto* marks = d->marksHere(); marks && !key.empty())
      for (std::size_t n = 0; n < marks->size(); ++n)
        if ((*marks)[n].key == key) d->currentIssue = static_cast<int>(n);
    d->showPanel();
    d->showIssues();
  };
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
    d->currentIssue = -1;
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
  if (!d->running || !d->job.valid()) return;
  if (d->fresh) d->fresh->left = true;  // lane uifuzz1: no further than the sheet being made
  leaveJob(std::move(d->job));
}

bool SheetLayoutDialog::computing() const { return d->running; }
bool SheetLayoutDialog::showingOld() const { return d->running && d->stale; }
int SheetLayoutDialog::sheetsReplacedWhileMaking() const { return d->replaced; }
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
      d->currentIssue = -1;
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

// Lane drawhub.
void SheetLayoutDialog::setHub(DrawingSetHub hub) {
  d->hub = std::move(hub);
  const auto offer = [this](const char* name, bool on) {
    if (auto* a = findChild<QAction*>(QString::fromLatin1(name))) a->setEnabled(on);
  };
  offer("sheetLayoutScales", bool(d->hub.sheetScales));
  offer("sheetLayoutPen", bool(d->hub.pen));
  offer("sheetLayoutSections", bool(d->hub.sections));
  offer("sheetLayoutDetail", bool(d->hub.detail));
  offer("sheetLayoutSpecInputs", bool(d->hub.specInputs));
  offer("sheetLayoutFinishMaterials", bool(d->hub.finishMaterials));
  offer("sheetLayoutStandardSpecs", bool(d->hub.standardSpecs));
  offer("sheetLayoutSingle", bool(d->hub.singleDrawing));
  offer("sheetLayoutSitePlan", bool(d->hub.sitePlan));
  offer("sheetLayoutAreaEvidence", bool(d->hub.areaEvidence));
}
void SheetLayoutDialog::setArrangement(int arrangement) {
  const int row = d->arrangementBox->findData(arrangement);
  if (row < 0) return;
  if (row == d->arrangementBox->currentIndex()) return;
  d->arrangementBox->setCurrentIndex(row);  // made again
}
int SheetLayoutDialog::arrangement() const { return d->arrangement(); }
void SheetLayoutDialog::setPurpose(const std::string& purpose) {
  const int row = d->purposeBox->findData(QString::fromStdString(purpose));
  if (row < 0 || row == d->purposeBox->currentIndex()) return;
  d->purposeBox->setCurrentIndex(row);  // made again
}
std::string SheetLayoutDialog::purpose() const { return d->spec.purpose; }
QString SheetLayoutDialog::controlSheetSaid() const { return d->controlSaid; }
Result<int> SheetLayoutDialog::exportPdf(const QString& path) { return d->writePdf(path); }
Result<int> SheetLayoutDialog::exportFiles(const QString& folder, const QString& format) { return d->writeFiles(folder, format); }
int SheetLayoutDialog::issuesOnSheet() const { return d->issuesHere(); }
int SheetLayoutDialog::issuesInAll() const { return d->total(); }
int SheetLayoutDialog::issuesAtFirst() const { return d->firstTotal; }
int SheetLayoutDialog::currentIssue() const { return d->currentIssue; }
std::optional<QPoint> SheetLayoutDialog::issueOnCanvas(int index) const {
  const auto* marks = d->marksHere();
  if (!marks || index < 0 || index >= static_cast<int>(marks->size()) || !d->canvas->sheet) return std::nullopt;
  return d->canvas->issueAt(index).toPoint();
}
bool SheetLayoutDialog::goToIssue(bool next) { return d->goToIssue(next); }
bool SheetLayoutDialog::showPage(int index) { return d->goToPage(index); }
int SheetLayoutDialog::page() const { return d->index(); }
int SheetLayoutDialog::pages() const { return d->set ? static_cast<int>(d->set->sheets.size()) : 0; }

}  // namespace sbr::app
