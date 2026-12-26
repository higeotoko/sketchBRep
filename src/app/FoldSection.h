#pragma once
// Lane uilayout1 (docs/lanes/uilayout1.md, 案 2): rows folded under one line that says what is set in them now
// (「▸ 断熱・外皮　　　なし」). Open or folded is kept for the next time by the section's key.
#include <QWidget>

class QFormLayout;
class QToolButton;

namespace sbr::app {

class ElidedLabel;

class FoldSection : public QWidget {
  Q_OBJECT
 public:
  FoldSection(const QString& key, const QString& title, QWidget* parent = nullptr);

  QFormLayout* rows() const { return rows_; }
  // The value of now, at the right of the title.
  void setValue(const QString& text);
  QString value() const;
  bool isOpen() const;
  void setOpen(bool open);
  // The sections a widget is folded in are opened (the AI's ui_* commands and the guides find a widget by its name).
  static void reveal(QWidget* widget);

 protected:
  void mousePressEvent(QMouseEvent* event) override;

 private:
  QString key_;
  QToolButton* head_;
  ElidedLabel* value_;
  QWidget* body_;
  QFormLayout* rows_;
};

}  // namespace sbr::app
