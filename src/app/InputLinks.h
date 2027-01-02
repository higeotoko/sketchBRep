#pragma once
// Lane uxreview2 (docs/lanes/uxreview2.md): from a missing input's words to the place it is typed, in one press. The windows
// of the structure named what was missing in one long text; the person then looked for the field, or for another window.

#include <functional>
#include <vector>

#include <QDialog>
#include <QString>
#include <QStringList>

class QLabel;

namespace sbr::app {

// A place an input is typed at. `target`:
//   "field:NAME"      a field of the window the words are shown in (its object name)
//   "structure:N"     構造・材料の入力, its tab N
//   "outline:KEY"     計画概要の項目, at the item
//   "site_values"     敷地の条例の条件, at the region's values
//   "levels"          レベル（GL・FL）を編集
//   "frame"           木造架構を作成 (the 3D view is needed: the asking window closes first)
struct InputPlace {
  QString target, label;
  bool operator==(const InputPlace& o) const { return target == o.target && label == o.label; }
};
// By the words the reports use (seismicForceReport, windLoadReport, memberChecks, groundStressReport); none when the words
// name no input (a shape to put right in the model).
std::vector<InputPlace> inputPlacesOf(const QString& missing);

// The words for a person: what a report says to an AI (「（AI は set_wind_load）」) and the path to the window one is in
// already are left out.
QString wordsForPerson(const QString& text);
// Lane uxwalk1: only what is said to an AI left out (the paths to other windows stay): for the panels and the status bar.
QString withoutAiWords(const QString& text);

// `head`, then a line for each of `missing` with its places as links. For a QLabel: rich text, all of `missing` escaped.
QString missingAsLinks(const QString& head, const QStringList& missing, const QStringList& after = {});

// A window with inputs: closed (Esc, the frame's button, 閉じる) with something typed that is not in the model yet, it asks
// first, where it threw all of it away without a word. キャンセル says what it does: it discards (connect it to discard()).
class InputDialog : public QDialog {
 public:
  using QDialog::QDialog;
  std::function<bool()> apply;     // puts the inputs in; false: refused, and why is on the window
  std::function<QString()> state;  // the inputs as words; none: read from the fields
  void keepAsSaved();              // the fields as they stand are what the model has
  bool changed() const;
  void reject() override;
  void discard() { QDialog::reject(); }

 private:
  QString now() const;
  QString saved_;
};

// Shows a field of the dialog wherever it is: its tab, its place in a scroll area, the focus.
bool goToField(QDialog* dialog, const QString& objectName);

}  // namespace sbr::app
