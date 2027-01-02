#pragma once
// Lane persona1b (docs/lanes/persona1b.md, the persona check F-06・F-08): the site's small inputs in one window each.
// F-06: the site boundary, the true north by its angle and the group of use zones asked a value in one window and then,
// unannounced, 「確認に使った資料」 in a second one with the same title (closed by mistake, the value was lost). Now the
// value and its source are in one window, as the road's window has them.
// F-08: the road's kind (道路種別) was a blank line: the kinds of 建築基準法 第42条 are offered (e-Gov, the text in force from
// 2026-11-24, read 2026-12-18), words of one's own still allowed.

#include <optional>

#include <QString>
#include <QStringList>

class QComboBox;
class QWidget;

namespace sbr::app {

// A value and the source it was checked with, from one window.
struct SourcedValue {
  int choice = -1;      // the picked row (a choice)
  double number = 0.0;  // the number (a number)
  QString source;
};

// Lane blankwalk2 (S5): the value given in another window already, taken with one press (never by itself).
struct SameAs {
  QString words;   // the button: 「計画概要と同じにする（第一種低層住居専用地域）」
  int choice = -1;
  QString source;  // written only where none is
};

// `what`: a line said above the fields (e.g. the area of the outline picked). `sourceLabel`: 「確認に使った資料（測量図など）」.
// `needSource`: OK only with a source given.
// No value field: the window asks the source alone (with `what`).
std::optional<SourcedValue> askSource(QWidget* parent, const QString& title, const QString& what, const QString& sourceLabel,
                                      const QString& previousSource, bool needSource);
// A choice among `labels` (`current` picked first). `noSourceFor`: the row that needs no source (「未入力にする」).
std::optional<SourcedValue> askChoiceWithSource(QWidget* parent, const QString& title, const QString& what, const QString& valueLabel,
                                                const QStringList& labels, int current, const QString& sourceLabel,
                                                const QString& previousSource, bool needSource, int noSourceFor = -1,
                                                const std::optional<SameAs>& same = std::nullopt);
// A number (`min`..`max`, `decimals`, `suffix`).
std::optional<SourcedValue> askNumberWithSource(QWidget* parent, const QString& title, const QString& what, const QString& valueLabel,
                                                double value, double min, double max, int decimals, const QString& suffix,
                                                const QString& sourceLabel, const QString& previousSource, bool needSource,
                                                bool bearing = false);

// F-08: the road kinds of 建築基準法 第42条 (第1項第1号〜第5号, 第2項), as written in the 配置図 and the forms. A 2項 road under
// 4 m has its setback line drawn (docs/304: the kind holds 「2項」).
QStringList roadKinds();
// An editable combo with the kinds; `current` (words of one's own too) shown.
QComboBox* roadKindBox(const QString& current, QWidget* parent = nullptr);

}  // namespace sbr::app
