// Lane trialwalk2 (docs/lanes/trialwalk2.md): see SourceMemory.h.
#include "SourceMemory.h"

#include <QApplication>
#include <QCompleter>
#include <QEvent>
#include <QLineEdit>
#include <QPointer>
#include <QRegularExpression>
#include <QTimer>

namespace sbr::app {
SourceMemory::SourceMemory(QWidget* owner) : QObject(owner), owner_(owner) { qApp->installEventFilter(this); }

bool SourceMemory::ours(const QLineEdit* line) const {
  static const QRegularExpression named(QStringLiteral("(Source|Basis|_source|_basis)$"));
  if (line->isReadOnly() || !line->objectName().contains(named)) return false;
  for (const QWidget* w = line; w; w = w->parentWidget())
    if (w == owner_) return true;
  return false;
}

void SourceMemory::offer(QLineEdit* line) {
  if (known_.isEmpty() || !line->text().isEmpty() || !line->isVisible()) return;
  if (line->completer() && line->completer()->objectName() != QStringLiteral("sourceMemory")) return;  // it has a list of its own
  auto* list = new QCompleter(known_, line);
  list->setObjectName(QStringLiteral("sourceMemory"));
  list->setCompletionMode(QCompleter::UnfilteredPopupCompletion);
  line->setCompleter(list);  // (the one before, the line's own child, goes with it)
  list->complete();
}

bool SourceMemory::eventFilter(QObject* watched, QEvent* event) {
  if (event->type() != QEvent::FocusOut && event->type() != QEvent::Hide && event->type() != QEvent::MouseButtonRelease) return false;
  auto* line = qobject_cast<QLineEdit*>(watched);
  if (!line || !ours(line)) return false;
  if (event->type() == QEvent::MouseButtonRelease) {
    const QPointer<QLineEdit> at(line);
    QTimer::singleShot(0, this, [this, at] {
      if (at) offer(at);
    });
    return false;
  }
  if (const QString words = line->text().trimmed(); !words.isEmpty() && line->isModified()) {  // typed, not what was there
    known_.removeAll(words);
    known_.prepend(words);
    while (known_.size() > 8) known_.removeLast();
  }
  return false;
}
}  // namespace sbr::app
