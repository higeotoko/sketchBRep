#pragma once
// Lane uifix3 (docs/lanes/uifix3.md): the status bar's guidance, 「キー：動き」 in one line. What follows a line break in the
// words given is not shown in the line but behind 「もっと ▸」; a line cut for want of room is behind 「全文 ▸」. A cut line that
// holds a caution says 「! 注意 ▸」 instead: it is never lost without a word.
#include <QLabel>
#include <QPointer>
#include <QToolButton>
#include <QWidget>

#include "ElidedLabel.h"

namespace sbr::app {

class StatusGuide : public QWidget {
  Q_OBJECT
 public:
  explicit StatusGuide(QWidget* parent = nullptr);
  void setText(const QString& text);
  QString text() const { return text_; }  // all of it, the line and what is behind it
  void setDetail(const QString& detail);  // the tooltip's further words (an AI command's own message)
  ElidedLabel* line() const { return line_; }
  QToolButton* more() const { return more_; }
  void showWhole();
  void closeWhole();

 protected:
  void resizeEvent(QResizeEvent* event) override;
  void changeEvent(QEvent* event) override;

 private:
  void arrange();
  QString text_, detail_;
  ElidedLabel* line_;
  QToolButton* more_;
  QPointer<QLabel> whole_;
};

// Window heads (the same lane): one line, and 「くわしく ▸」 that opens the rest under it. The cautions of the law, a value's
// source and what will be deleted do not belong in the rest: they stay in the line or in a label of their own.
class DetailNote : public QWidget {
  Q_OBJECT
 public:
  DetailNote(const QString& line, const QString& rest, QWidget* parent = nullptr);
  void setNote(const QString& line, const QString& rest);
  bool isOpen() const { return open_; }
  void setOpen(bool open);
  QLabel* line() const { return line_; }
  QLabel* rest() const { return rest_; }
  QToolButton* more() const { return more_; }

 private:
  bool open_ = false;
  QLabel* line_;
  QLabel* rest_;
  QToolButton* more_;
};

}  // namespace sbr::app
