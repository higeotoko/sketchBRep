#pragma once
// Lane f6 (docs/lanes/f6.md, docs/428 §3 F6, オーナー 2026-12-07「レイアウトを作業できるようにしておきたい。文字の改行で
// あったりとか、引張線の修正とか」): the papers of the drawing set finished by hand, on the screen. The set's sheets in a
// list; the sheet chosen shown large (wheel: closer; right or middle drag: the paper moved); every word lights up under
// the pointer and is dragged to where the person wants it, a drawing is dragged by its caption; the word chosen is
// framed, the point it names marked, its bent leader's knee dragged (its angle and the end of the words it comes out
// of); beside the paper: the words broken into lines, the leader's angle / side / on-off, back to the automatic place,
// the sheet's scale. What is by hand is marked (orange) on the paper and in the list. Every change is one undo step
// (Ctrl+Z here too) kept with the project (LabelEdits.h); the AI does the same with set_label_position.

//
// Lane drawhub (docs/lanes/drawhub.md, オーナー 2026-12-11「図面一式で書き出すのなかからさらに選べるようにまとめてほしい。
// PDF で書き出す、プレビューで書き出す、みたいな感じで」): the same window is the one door of the drawing set (図面一式):
// above the paper a row to write it out (PDF, DXF・JWW), to choose how it is put together, its paper and scales, and how
// it is drawn (sections, pens, 矩計・展開), and the single drawings; on the left every sheet as a small picture with ◀ ▶
// to page through; on the paper the check's marks (words on words, a line through words, words off the paper): a mark
// clicked takes the word, which is dragged away; the marks left are counted down as they are cleared.

#include <QDialog>
#include <QPoint>
#include <QString>
#include <functional>
#include <memory>
#include <optional>
#include <string>

#include "sbr/Types.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc {
class Modeler;
}

namespace sbr::app {

// Lane drawhub: what the window opens of the main window's (its settings' windows; the single drawings). Each one that
// is not given is not offered.
struct DrawingSetHub {
  std::function<void()> sheetScales, sections, pen, detail;  // 紙ごとの縮尺 / 図面一式に出す断面 / 図面のペン / 矩計・展開
  std::function<void()> finishMaterials;  // 仕上材の一覧 (docs/lanes/finishspec1.md)
  std::function<void()> specInputs;  // 特記仕様書の入力 (docs/lanes/interior1.md)
  std::function<void()> standardSpecs;  // 未入力と標準の仕様 (docs/lanes/stdspec1.md)
  std::function<void()> singleDrawing, sitePlan, areaEvidence;  // 1 枚ずつの図面 / 配置図だけ / 求積図
};

class SheetLayoutDialog : public QDialog {
 public:
  SheetLayoutDialog(doc::Modeler& modeler, doc::DrawingSetSpec spec, QWidget* parent = nullptr);
  ~SheetLayoutDialog() override;
  // Lane drawhub.
  void setHub(DrawingSetHub hub);
  // How the set is put together (0: a drawing per sheet, 1: the tables beside the lowest plan, 2: the plans on one
  // sheet and the elevations and sections on another), made again.
  void setArrangement(int arrangement);
  int arrangement() const;
  // Lane submitset: which sheets: "all", "submit" (the 確認申請's) or "keep" (every sheet, marked), made again.
  void setPurpose(const std::string& purpose);
  std::string purpose() const;
  // The sheets as made now (waits for the making), written as one PDF or as a file per sheet (dxf / jww) in a folder
  // (files that are there are not replaced: nothing written). How many sheets were written.
  Result<int> exportPdf(const QString& path);
  Result<int> exportFiles(const QString& folder, const QString& format);
  // The check's marks: on the sheet shown, in the whole set, at the first making; a mark on the canvas (pixels);
  // the mark chosen (taken: its word selected, the paper brought to it). `next` goes on through the set.
  int issuesOnSheet() const;
  int issuesInAll() const;
  int issuesAtFirst() const;
  std::optional<QPoint> issueOnCanvas(int index) const;
  bool goToIssue(bool next);
  int currentIssue() const;
  // Paging (◀ ▶): the sheet shown by its place in the set.
  bool showPage(int index);
  int page() const;
  int pages() const;
  // The drawings are made on another thread (the window stays usable); for checks: wait for them.
  bool computing() const;
  // Lane perfdrawings: the sheets shown are the ones made before (shown at once, marked old) while they are made again.
  bool showingOld() const;
  // Lane perfdrawings2: while the set is made again, each sheet made is put in place of the old one (by number and
  // name) as it comes: how many were, since the window was opened (the sheets that came out the same are not counted).
  int sheetsReplacedWhileMaking() const;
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
  // Lane oneanswer1: the line on the control sheet written beside the application set just now (empty: another set).
  QString controlSheetSaid() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> d;
};

}  // namespace sbr::app
