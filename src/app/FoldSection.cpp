#include "FoldSection.h"

#include <QFormLayout>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QSettings>
#include <QToolButton>
#include <QVBoxLayout>

#include "ElidedLabel.h"

namespace sbr::app {

FoldSection::FoldSection(const QString& key, const QString& title, QWidget* parent) : QWidget(parent), key_(key) {
  setObjectName(QStringLiteral("fold_") + key);
  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(2);
  auto* line = new QHBoxLayout;  // (a layout, not a widget's: the panel turns wide rows of fields into flowing ones)
  line->setContentsMargins(0, 0, 0, 0);
  head_ = new QToolButton;
  head_->setObjectName(QStringLiteral("foldHead_") + key);
  head_->setText(title);
  head_->setCheckable(true);
  head_->setAutoRaise(true);
  head_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
  head_->setToolTip(tr("押すと開く・畳む。右は今の値。開いた所は次も開いて出ます"));
  value_ = new ElidedLabel;
  value_->setObjectName(QStringLiteral("foldValue_") + key);
  value_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
  value_->setMinimumWidth(30);
  line->addWidget(head_);
  line->addWidget(value_, 1);
  layout->addLayout(line);
  body_ = new QWidget;
  rows_ = new QFormLayout(body_);
  rows_->setContentsMargins(12, 0, 0, 6);
  layout->addWidget(body_);
  const bool open = QSettings().value(QStringLiteral("attributes/open/") + key, false).toBool();
  head_->setChecked(open);
  head_->setArrowType(open ? Qt::DownArrow : Qt::RightArrow);
  body_->setVisible(open);
  connect(head_, &QToolButton::toggled, this, [this](bool on) {
    head_->setArrowType(on ? Qt::DownArrow : Qt::RightArrow);
    body_->setVisible(on);
  });
  // Kept when a person opens it, not when a guide or the AI does.
  connect(head_, &QToolButton::clicked, this, [this](bool on) { QSettings().setValue(QStringLiteral("attributes/open/") + key_, on); });
}

void FoldSection::setValue(const QString& text) {
  // At the right end when it all fits, from its start when it is cut.
  value_->setText(text);
  value_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
}

QString FoldSection::value() const { return value_->text(); }
bool FoldSection::isOpen() const { return head_->isChecked(); }
void FoldSection::setOpen(bool open) { head_->setChecked(open); }

void FoldSection::reveal(QWidget* widget) {
  for (QWidget* w = widget; w; w = w->parentWidget())
    if (auto* fold = qobject_cast<FoldSection*>(w); fold && fold->body_->isAncestorOf(widget)) fold->setOpen(true);
}

void FoldSection::mousePressEvent(QMouseEvent* event) {
  // The value and the rest of the line do as the title.
  if (event->button() == Qt::LeftButton && event->pos().y() <= head_->geometry().bottom()) head_->click();
  else QWidget::mousePressEvent(event);
}

}  // namespace sbr::app
