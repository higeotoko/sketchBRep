#pragma once
// docs/lanes/uxreview1.md: a one-line label that says it is cut (「…」) and shows its whole text in the tooltip, for the
// status bar's guidance: it ended in the middle of a word with nothing to tell there was more.
#include <QEvent>
#include <QHelpEvent>
#include <QLabel>
#include <QPaintEvent>
#include <QPainter>
#include <QResizeEvent>
#include <QStyle>
#include <QToolTip>

namespace sbr::app {

// Lane uxwalk3: words on several lines in a form's narrow column, never cut: as tall as they are at the width given. (The form asks
// for the height at the width it would like, and gives a narrower one.)
class TallLabel : public QLabel {
 public:
  explicit TallLabel(const QString& text, QWidget* parent = nullptr) : QLabel(text, parent) { setWordWrap(true); }

 protected:
  void resizeEvent(QResizeEvent* event) override {
    QLabel::resizeEvent(event);
    if (const int need = heightForWidth(width()); need > 0 && need != minimumHeight()) setMinimumHeight(need);
  }
};

class ElidedLabel : public QLabel {
 public:
  using QLabel::QLabel;
  // What is painted: the text, or its start and 「…」.
  QString shownText() const { return fontMetrics().elidedText(text(), Qt::ElideRight, contentsRect().width()); }
  bool isCut() const { return shownText() != text(); }
  // The whole text when it is cut, and the detail given with it.
  QString wholeText() const {
    if (!isCut()) return toolTip();
    return toolTip().isEmpty() ? text() : text() + QLatin1Char('\n') + toolTip();
  }

 protected:
  bool event(QEvent* event) override {
    if (event->type() == QEvent::ToolTip) {
      QToolTip::showText(static_cast<QHelpEvent*>(event)->globalPos(), wholeText(), this);
      return true;
    }
    return QLabel::event(event);
  }
  void paintEvent(QPaintEvent* event) override {
    if (!isCut() || text().contains(QLatin1Char('\n')) || Qt::mightBeRichText(text())) return QLabel::paintEvent(event);
    QPainter painter(this);
    style()->drawItemText(&painter, contentsRect(), Qt::AlignLeft | Qt::AlignVCenter, palette(), isEnabled(), shownText(), foregroundRole());
  }
};

}  // namespace sbr::app
