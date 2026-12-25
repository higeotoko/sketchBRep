#pragma once
// Lane trialwalk2 (docs/lanes/trialwalk2.md): the source (確認資料) is asked for in thirty windows, and a house names the same
// survey or city plan in most of them. A source line clicked while empty offers the ones already written since the file was
// opened. Nothing is filled in unasked: which paper a value was checked against stays the person's word.
#include <QObject>
#include <QStringList>

class QLineEdit;
class QWidget;

namespace sbr::app {
class SourceMemory : public QObject {
 public:
  explicit SourceMemory(QWidget* owner);
  void clear() { known_.clear(); }  // another file: another house's papers
  const QStringList& known() const { return known_; }
  bool eventFilter(QObject* watched, QEvent* event) override;

 private:
  bool ours(const QLineEdit* line) const;
  void offer(QLineEdit* line);
  QWidget* owner_;
  QStringList known_;  // the last written first
};
}  // namespace sbr::app
