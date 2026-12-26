#include "StatusGuide.h"

#include <algorithm>

#include <QApplication>
#include <QHBoxLayout>
#include <QScreen>
#include <QVBoxLayout>

#include "MeaningColors.h"

namespace sbr::app {

namespace {
// The whole guidance, over the status bar: a press anywhere or Esc closes it (Qt::Popup), and so does the next guidance.
class WholeText : public QLabel {
 public:
  explicit WholeText(QWidget* parent) : QLabel(parent, Qt::Popup) {}

 protected:
  void mousePressEvent(QMouseEvent*) override { close(); }
};
}  // namespace

StatusGuide::StatusGuide(QWidget* parent) : QWidget(parent), line_(new ElidedLabel(this)), more_(new QToolButton(this)) {
  line_->setTextFormat(Qt::PlainText);
  more_->setObjectName(QStringLiteral("statusMore"));
  more_->setAutoRaise(true);
  more_->setFocusPolicy(Qt::NoFocus);  // the tool's keys stay with the 3D
  more_->hide();
  connect(more_, &QToolButton::clicked, this, &StatusGuide::showWhole);
  // Never wider for longer words: the 3D above must not move while a tool talks.
  setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
  setMinimumWidth(200);
  setMinimumHeight(std::max(line_->sizeHint().height(), more_->fontMetrics().height() + 4));
}

void StatusGuide::setText(const QString& text) {
  if (text == text_) return;
  closeWhole();
  text_ = text;
  line_->setText(text.section(QLatin1Char('\n'), 0, 0));
  arrange();
}

void StatusGuide::setDetail(const QString& detail) {
  detail_ = detail;
  arrange();
}

void StatusGuide::resizeEvent(QResizeEvent* event) {
  QWidget::resizeEvent(event);
  arrange();
}

void StatusGuide::changeEvent(QEvent* event) {
  QWidget::changeEvent(event);
  if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange) arrange();
}

void StatusGuide::arrange() {
  const QString shown = line_->text();
  const bool rest = text_.contains(QLatin1Char('\n'));
  const int wanted = line_->fontMetrics().horizontalAdvance(shown) + 2;
  const auto widthOf = [this](const QString& words) {
    more_->setText(words);
    return more_->sizeHint().width();
  };
  int button = rest ? widthOf(tr("もっと ▸")) : 0;
  const bool cut = wanted + button > width();
  if (cut) {
    // The caution in what is not seen is told in the button itself.
    const bool caution = text_.contains(tr("注意："));
    button = widthOf(caution ? tr("! 注意 ▸") : tr("全文 ▸"));
    more_->setStyleSheet(caution ? QStringLiteral("QToolButton { color: %1; font-weight: bold; }").arg(meaningText(Meaning::Attention).name())
                                 : QString());
  } else if (!more_->styleSheet().isEmpty()) {
    more_->setStyleSheet(QString());
  }
  const int line = std::max(0, std::min(wanted, width() - button));
  line_->setGeometry(0, 0, line, height());
  more_->setGeometry(line, 0, button, height());
  more_->setVisible(button > 0);
  QString all = cut || rest ? text_ : QString();
  if (!detail_.isEmpty()) all += (all.isEmpty() ? QString() : QStringLiteral("\n")) + detail_;
  more_->setToolTip(all);
  // The line's own tooltip already begins with the line when it is cut (ElidedLabel).
  QString behind = rest ? text_.section(QLatin1Char('\n'), 1) : QString();
  if (!detail_.isEmpty()) behind += (behind.isEmpty() ? QString() : QStringLiteral("\n")) + detail_;
  line_->setToolTip(behind);
}

void StatusGuide::showWhole() {
  closeWhole();
  auto* whole = new WholeText(this);
  whole->setObjectName(QStringLiteral("statusWhole"));
  whole->setAttribute(Qt::WA_DeleteOnClose);
  whole->setTextFormat(Qt::PlainText);
  whole->setWordWrap(true);
  whole->setMargin(10);
  whole->setFrameShape(QFrame::StyledPanel);
  whole->setText(detail_.isEmpty() ? text_ : text_ + QLatin1Char('\n') + detail_);
  int widest = 0;
  for (const QString& l : whole->text().split(QLatin1Char('\n'))) widest = std::max(widest, whole->fontMetrics().horizontalAdvance(l));
  const QRect area = screen() ? screen()->availableGeometry() : QRect(0, 0, 1280, 720);
  const int w = std::min({widest + 2 * whole->margin() + 8, 720, area.width() - 20});
  whole->resize(w, whole->heightForWidth(w));
  const QPoint at = mapToGlobal(QPoint(0, 0));
  whole->move(std::clamp(at.x(), area.left(), std::max(area.left(), area.right() - w)), at.y() - whole->height() - 4);
  whole_ = whole;
  whole->show();
}

void StatusGuide::closeWhole() {
  if (whole_) whole_->close();
}

DetailNote::DetailNote(const QString& line, const QString& rest, QWidget* parent)
    : QWidget(parent), line_(new TallLabel(QString())), rest_(new TallLabel(QString())), more_(new QToolButton) {
  auto* all = new QVBoxLayout(this);
  all->setContentsMargins(0, 0, 0, 0);
  all->setSpacing(2);
  auto* head = new QHBoxLayout;
  head->setContentsMargins(0, 0, 0, 0);
  head->addWidget(line_, 1);
  head->addWidget(more_, 0, Qt::AlignTop);
  all->addLayout(head);
  all->addWidget(rest_);
  line_->setObjectName(QStringLiteral("detailNoteLine"));
  rest_->setObjectName(QStringLiteral("detailNoteRest"));
  rest_->setTextInteractionFlags(Qt::TextSelectableByMouse);
  more_->setObjectName(QStringLiteral("detailNoteMore"));
  more_->setAutoRaise(true);
  setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
  connect(more_, &QToolButton::clicked, this, [this] { setOpen(!open_); });
  setNote(line, rest);
}

void DetailNote::setNote(const QString& line, const QString& rest) {
  line_->setText(line);
  rest_->setText(rest);
  more_->setToolTip(rest);
  more_->setVisible(!rest.isEmpty());
  setOpen(open_);
}

void DetailNote::setOpen(bool open) {
  open_ = open;
  more_->setText(open ? tr("閉じる ▾") : tr("くわしく ▸"));
  rest_->setVisible(open && !rest_->text().isEmpty());
}

}  // namespace sbr::app
