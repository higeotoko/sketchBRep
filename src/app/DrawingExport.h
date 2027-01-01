#pragma once
// 2D drawings (docs/50): the dialog that makes them (kind, where to cut,
// scale, paper, frame and title block, with a preview), and the PDF writer.
// The preview and the PDF are painted by the same code.

#include <functional>
#include <future>
#include <memory>
#include <optional>
#include <vector>

#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>

#include <QDialog>
#include <QPixmap>
#include <QPointF>
#include <QRectF>
#include <QString>

#include "sbr/Types.h"
#include "sbr/draw/Drawing.h"

class QPainter;
class QPrinter;
class QComboBox;
class QCheckBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QTimer;
class QListWidget;
class QVBoxLayout;

namespace sbr::doc {
class Document;
}

namespace sbr::app {

// Paints the sheet into `target` (keeping the paper's proportions).
void renderSheet(QPainter& painter, const draw::Sheet& sheet, const QRectF& target);
Status writePdf(const draw::Sheet& sheet, const QString& path);
// Several sheets as the pages of one PDF, each on its own paper size (docs/125).
// `before` (lane guispeed2): asked before each sheet; false: nothing is written.
Status writePdfPages(const std::vector<draw::Sheet>& sheets, const QString& path, const std::function<bool(std::size_t)>& before = {});
// Printing: the printer set to the sheet's paper (landscape, no margins),
// then the sheet at real size; shrunk to fit a smaller paper (*scaled).
void setUpPrinter(const draw::Sheet& sheet, QPrinter& printer);
Status printSheet(const draw::Sheet& sheet, QPrinter& printer, bool* scaled = nullptr);

class DrawingDialog : public QDialog {
  Q_OBJECT
 public:
  DrawingDialog(const doc::Document& document, QWidget* parent = nullptr, bool showSitePlan = false);
  ~DrawingDialog() override;
  // True while a view is being made on another thread (the dialog stays
  // usable; the preview shows the last drawing until it is ready).
  bool computing() const;
  // Views started on the other thread so far (for checks: a small view can
  // be ready before anyone sees computing()).
  int jobsStarted() const { return jobsStarted_; }
  // For checks and the AI: what would be written now.
  const std::optional<draw::Sheet>& sheet() const { return sheet_; }
  QString lastError() const { return error_; }
  // Writes the sheet (format by extension: .pdf, .dxf, .jww).
  Status exportTo(const QString& path);
  Status printTo(QPrinter& printer, bool* scaled = nullptr);
  Status exportQuantityCsv(const QString& path);
  // Recalculates and waits for it (normally done in the background after
  // a short pause in the changes).
  void refreshNow();
  // docs/365 (U4): how a word dragged on the preview is kept (the main window: Modeler::setLabelPlacement, one undo
  // step); nullopt puts it back to the automatic place. Without it the words cannot be moved here.
  using LabelMover = std::function<Status(const std::string& key, std::optional<std::pair<double, double>> offsetMm)>;
  void setLabelMover(LabelMover mover) { labelMover_ = std::move(mover); }
  // For checks: the preview's point (widget pixels) where a movable word with this key is, if it is on the sheet.
  std::optional<QPointF> labelOnPreview(const std::string& key) const;
  // Lane layout (docs/406 その 14 の 3, オーナー「直感的操作であることは忘れないでね」): the drawings' choices reachable
  // from where the drawing is looked at: buttons above the preview open the words' heights and leaders (図面のペン), the
  // sections of the set and the sheets' scales; the site plan's outer sizes and the levels' ±0 are chosen right there. The
  // main window gives what each does (one undo step each); after it the drawing is made again from the model, so the
  // change is seen on this sheet at once. Without them the row is not shown.
  struct SettingsHooks {
    std::function<void()> textHeights, sections, sheetScales;
    std::function<Status(const std::string& key, const std::string& value)> choose;
    std::function<std::string(const std::string& key)> chosen;
    std::function<void()> districtPlan;  // lane district2: 地区計画・建築協定… (DistrictPlanDialog.cpp)
  };
  void setSettingsHooks(SettingsHooks hooks);
  // The model changed (its drawing choices): the dialog's copy is taken again and the drawing made again.
  void documentChanged();

 protected:
  bool eventFilter(QObject* watched, QEvent* event) override;

 private:
  void viewChanged();
  void refreshInBackground();
  void collectJob();
  void startJob(const draw::ViewSpec& spec);
  void finishJob();
  void layOut();
  void layoutChanged();
  void showPreview();
  void chooseFileAndExport();
  void choosePrinterAndPrint();
  std::optional<draw::ViewSpec> viewSpec(QString* why) const;
  draw::SheetSpec sheetSpec() const;
  void updateVisibleOptions();

  // Where a section can be cut: the active section plane, the grid's
  // axes, else across the model's middle; two sides to look from.
  struct SectionPosition {
    QString label;
    gp_Pnt point;
    gp_Dir viewers[2];
    QString sides[2];
  };
  std::vector<SectionPosition> positions_;
  const doc::Document& document_;
  std::shared_ptr<const doc::Document> snapshot_;
  std::future<Result<draw::View>> job_;
  std::optional<draw::ViewSpec> jobSpec_;
  QTimer* poll_ = nullptr;
  int jobsStarted_ = 0;
  QComboBox* kind_ = nullptr;
  QComboBox* level_ = nullptr;
  QDoubleSpinBox* cutHeight_ = nullptr;
  QComboBox* position_ = nullptr;
  QComboBox* side_ = nullptr;
  QComboBox* scale_ = nullptr;
  QComboBox* paper_ = nullptr;
  QCheckBox* hidden_ = nullptr;
  QCheckBox* fill_ = nullptr;
  QCheckBox* grid_ = nullptr;
  QCheckBox* levels_ = nullptr;
  QCheckBox* annotations_ = nullptr;
  QCheckBox* frame_ = nullptr;
  // docs/130: tables beside the drawing (openings, rooms, areas, finishes).
  QCheckBox* tables_[5] = {nullptr, nullptr, nullptr, nullptr, nullptr};
  QCheckBox* memberLabels_ = nullptr;
  QCheckBox* includeHidden_ = nullptr;
  QComboBox* within_ = nullptr;
  QListWidget* tags_ = nullptr;
  QLineEdit* project_ = nullptr;
  QLineEdit* drawingName_ = nullptr;
  QLineEdit* number_ = nullptr;
  QLineEdit* author_ = nullptr;
  QLineEdit* date_ = nullptr;
  QLabel* preview_ = nullptr;
  QLabel* notes_ = nullptr;
  QTimer* timer_ = nullptr;
  QWidget* planRow_ = nullptr;
  QWidget* sectionRow_ = nullptr;
  QWidget* elevationRow_ = nullptr;
  bool viewDirty_ = true;
  bool nameEdited_ = false;
  std::optional<draw::View> view_;
  std::optional<draw::Sheet> sheet_;
  QString error_;
  // docs/365: dragging a word on the preview.
  LabelMover labelMover_;
  struct PreviewMap {
    double k = 1, ox = 0, oy = 0;
  };
  PreviewMap previewMap() const;
  QPointF toPaper(const QPointF& widget) const;
  const draw::Item* labelAt(const QPointF& widget) const;
  std::string dragKey_;
  QPointF dragFrom_;       // paper mm
  QPointF dragOffset_;     // the word's offset from its point when the drag began, paper mm
  QRectF dragBox_;         // the word's box on the preview when the drag began (widget pixels)
  QPixmap dragBase_;
  // Lane layout: the drawing choices' row (setSettingsHooks).
  QVBoxLayout* right_ = nullptr;
  SettingsHooks settingsHooks_;
};

}  // namespace sbr::app
