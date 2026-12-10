#pragma once
// Lane f6 (docs/lanes/f6.md, docs/428 §3 F6, オーナー 2026-12-07「レイアウトを作業できるようにしておきたい。文字の改行で
// あったりとか、引張線の修正とか」): the papers of the drawing set finished by hand, on the screen. The set's sheets in a
// list; the sheet chosen shown large (wheel: closer; right or middle drag: the paper moved); every word lights up under
// the pointer and is dragged to where the person wants it, a drawing is dragged by its caption; the word chosen is
// framed, the point it names marked, its bent leader's knee dragged (its angle and the end of the words it comes out
// of); beside the paper: the words broken into lines, the leader's angle / side / on-off, back to the automatic place,
// the sheet's scale. What is by hand is marked (orange) on the paper and in the list. Every change is one undo step
// (Ctrl+Z here too) kept with the project (LabelEdits.h); the AI does the same with set_label_position.

#include <QDialog>
#include <QPoint>
#include <QString>
#include <memory>
#include <optional>
#include <string>

#include "sbr/doc/Schedules.h"

namespace sbr::doc {
class Modeler;
}

namespace sbr::app {

class SheetLayoutDialog : public QDialog {
 public:
  SheetLayoutDialog(doc::Modeler& modeler, doc::DrawingSetSpec spec, QWidget* parent = nullptr);
  ~SheetLayoutDialog() override;
  // The drawings are made on another thread (the window stays usable); for checks: wait for them.
  bool computing() const;
  void refreshNow();
  // For checks and the AI: the sheet shown (by number such as A-04, or name), the words on it.
  bool showSheet(const QString& numberOrName);
  const draw::Sheet* sheet() const;
  QWidget* canvas() const;
  // Where a word (its first line) is on the canvas, in the canvas' pixels; the knee of its bent leader, if it has one.
  std::optional<QPoint> wordOnCanvas(const std::string& key) const;
  std::optional<QPoint> kneeOnCanvas(const std::string& key) const;
  std::string selectedKey() const;
  std::string hoveredKey() const;
  QString statusText() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> d;
};

}  // namespace sbr::app
