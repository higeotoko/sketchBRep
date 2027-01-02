#pragma once
// Lane worksafe1 (docs/lanes/worksafe1.md): the file window asks about the name as it was typed. An extension put after it
// makes another name, and a file of that one was replaced without a word.

#include <QCoreApplication>
#include <QFileInfo>
#include <QMessageBox>
#include <QWidget>

namespace sbr::app {

// `path` with the extension ("sbr") when it has none of `kept` (this one alone when empty); the person is asked when that
// makes the name of a file that is there. Empty: not to be written.
inline QString withExtensionAsked(QWidget* parent, const QString& path, const QString& extension, bool anyExtension = false) {
  if (path.isEmpty()) return path;
  const QString has = QFileInfo(path).suffix();
  if (anyExtension ? !has.isEmpty() : has.compare(extension, Qt::CaseInsensitive) == 0) return path;
  const QString whole = path + QLatin1Char('.') + extension;
  if (!QFileInfo::exists(whole)) return whole;
  QMessageBox box(QMessageBox::Warning, QCoreApplication::translate("MainWindow", "上書きの確認"),
                  QCoreApplication::translate("MainWindow", "「%1」は、もうあります。置き換えますか？").arg(QFileInfo(whole).fileName()),
                  QMessageBox::Yes | QMessageBox::No, parent);
  box.setObjectName(QStringLiteral("replaceFileBox"));
  box.setDefaultButton(QMessageBox::No);
  return box.exec() == QMessageBox::Yes ? whole : QString();
}

}  // namespace sbr::app
