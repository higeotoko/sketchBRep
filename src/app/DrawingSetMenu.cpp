// Lane drawhub (docs/lanes/drawhub.md, オーナー 2026-12-11「図面一式を書き出す、もいっぱいあってどれがどれだかわからないから、
// 図面一式で書き出すのなかからさらに選べるようにまとめてほしい。PDF で書き出す、プレビューで書き出す、みたいな感じで」):
// every door of the drawing set under one item of the File menu, ファイル › 図面一式, in the order a person goes through
// it: look at it (and clear what overlaps), write it out, its paper and scales, how it is drawn, the single drawings.
// The actions keep the names they had (tests, the AI's ui_trigger, the hands-on scripts), only their place changed.
#include "MainWindow.h"

#include <QActionGroup>
#include <QFileDialog>
#include <QMenu>
#include <QSettings>

#include "DrawingExport.h"

namespace sbr::app {

void MainWindow::addDrawingSetMenu(QMenu* file) {
  QMenu* set = file->addMenu(tr("図面一式"));
  set->setObjectName(QStringLiteral("drawingSetMenu"));
  set->setToolTipsVisible(true);

  // 1. The door: every sheet, the check's marks cleared by hand, and the writing out, in one window.
  auto* open = set->addAction(tr("プレビューで見る・重なりを直す・書き出す..."), this, [this] { showSheetLayoutDialog(); });
  open->setObjectName(QStringLiteral("sheetLayoutAction"));  // lane f6's name (紙のレイアウトを仕上げる is this window)
  open->setShortcut(QKeySequence(tr("Ctrl+Shift+P")));
  open->setToolTip(tr("全部の紙を一覧で見て、字の重なり（赤い丸）をその場でつかんで直し、PDF・DXF・JWW で書き出します"));
  set->addSeparator();

  // 2. Written out at once.
  QMenu* pdf = set->addMenu(tr("PDF で書き出す"));
  pdf->setObjectName(QStringLiteral("drawingSetPdfMenu"));
  const auto writePdf = [this](bool tablesWithPlan, bool combineViews) {
    const QString path = QFileDialog::getSaveFileName(this, tr("図面一式を書き出す"), tr("図面一式.pdf"), tr("PDF (*.pdf)"));
    if (!path.isEmpty()) saveDrawingSet(path, tablesWithPlan, combineViews);
  };
  pdf->addAction(tr("1 枚に 1 つの図（図番つき）..."), this, [writePdf] { writePdf(false, false); })
      ->setObjectName(QStringLiteral("exportDrawingSetAction"));
  pdf->addAction(tr("表を 1 階の平面図に並べる..."), this, [writePdf] { writePdf(true, false); })
      ->setObjectName(QStringLiteral("exportDrawingSetWithTablesAction"));
  // docs/306: the storeys' plans on one sheet, the elevations and sections on another.
  pdf->addAction(tr("平面図・立面図と断面図をそれぞれ 1 枚にまとめる..."), this, [writePdf] { writePdf(false, true); })
      ->setObjectName(QStringLiteral("exportDrawingSetCombinedAction"));
  auto* files = set->addAction(tr("DXF・JWW で書き出す（紙ごとに 1 ファイル）..."), this, [this] { showSheetLayoutDialog(QStringLiteral("dxf")); });
  files->setObjectName(QStringLiteral("exportDrawingSetFilesAction"));
  files->setToolTip(tr("プレビューの窓を開いて、書き出すフォルダを聞きます（JWW は窓の「DXF・JWW で書き出す」から）"));
  set->addSeparator();

  // 3. The paper and the scales. docs/378: A3 as permit sets are submitted (横浜市: 原則として図面はA2以下), A2, or each
  // sheet on the smallest paper that holds it.
  QMenu* paper = set->addMenu(tr("紙と縮尺"));
  paper->setObjectName(QStringLiteral("drawingPaperMenu"));
  auto* group = new QActionGroup(paper);
  const QString chosen = QSettings().value(QStringLiteral("drawing/paper"), QStringLiteral("A3")).toString();
  for (const auto& [key, label] : {std::pair{QStringLiteral("A3"), tr("用紙 A3（申請図書の標準）")},
                                   std::pair{QStringLiteral("A2"), tr("用紙 A2")},
                                   std::pair{QStringLiteral("auto"), tr("用紙 自動（シートごとに入る一番小さい紙、A4〜A1）")}}) {
    auto* action = paper->addAction(label);
    action->setObjectName(QStringLiteral("drawingPaper_") + key);
    action->setCheckable(true);
    action->setChecked(chosen == key);
    group->addAction(action);
    connect(action, &QAction::triggered, this, [this, key = key] {
      QSettings().setValue(QStringLiteral("drawing/paper"), key);
      setStatus(tr("図面一式の用紙：%1").arg(key == QStringLiteral("auto") ? tr("自動") : key));
    });
  }
  // The window of 図面一式 chooses the paper too: the ticks follow what was chosen last.
  connect(paper, &QMenu::aboutToShow, this, [paper] {
    const QString now = QSettings().value(QStringLiteral("drawing/paper"), QStringLiteral("A3")).toString();
    for (QAction* a : paper->actions())
      if (a->isCheckable()) a->setChecked(a->objectName() == QStringLiteral("drawingPaper_") + now);
  });
  paper->addSeparator();
  paper->addAction(tr("紙ごとの縮尺..."), this, &MainWindow::showSheetScaleDialog)
      ->setObjectName(QStringLiteral("sheetScaleAction"));  // lane hfinish (docs/406 その 11 の 1)

  // 4. How it is drawn.
  QMenu* drawn = set->addMenu(tr("描き方"));
  drawn->setObjectName(QStringLiteral("drawingSetDrawnMenu"));
  drawn->addAction(tr("図面のペン（字の高さ・引出線の角度・断熱ライン）..."), this, &MainWindow::showDrawingPenDialog)
      ->setObjectName(QStringLiteral("drawingPenAction"));  // A6-2 (docs/lanes/drawsmall.md)
  drawn->addAction(tr("図面一式に出す断面..."), this, &MainWindow::showSectionDrawingsDialog)
      ->setObjectName(QStringLiteral("sectionDrawingsAction"));  // lane layout (docs/406 その 14 の 3)
  drawn->addAction(tr("矩計図・展開図の設定..."), this, &MainWindow::showDetailDrawingsDialog)
      ->setObjectName(QStringLiteral("detailDrawingsAction"));  // A6-6 (docs/lanes/kanabakari.md)
  set->addSeparator();

  // 5. Not the set: one drawing at a time.
  QMenu* single = set->addMenu(tr("1 枚ずつの図面"));
  single->setObjectName(QStringLiteral("drawingSingleMenu"));
  single->addAction(tr("平面・断面・立面・伏図を 1 枚ずつ（縮尺・切る位置を選ぶ）..."), this, &MainWindow::showDrawingDialog)
      ->setObjectName(QStringLiteral("exportDrawingAction"));
  single->addAction(tr("配置図だけ..."), this, &MainWindow::showSitePlanPreview)
      ->setObjectName(QStringLiteral("showSitePlanAction"));
  single->addAction(tr("床面積・建築面積の求積図..."), this, &MainWindow::showAreaEvidence)
      ->setObjectName(QStringLiteral("areaEvidenceAction"));
}

void MainWindow::showSitePlanPreview() {
  DrawingDialog dialog(modeler_.document(), this, true);
  dialog.setLabelMover([this](const std::string& key, std::optional<std::pair<double, double>> offset) {
    return modeler_.setLabelPlacement(key, offset);  // docs/365
  });
  connectDrawingSettings(dialog);  // lane layout
  dialog.resize(1100, 720);
  dialog.exec();
}

}  // namespace sbr::app
