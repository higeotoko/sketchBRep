// Lane drawhub (docs/lanes/drawhub.md). オーナー 2026-12-11「図面一式で書き出すのなかからさらに選べるようにまとめてほしい」、
// then「多分基本プレビューで確認してから PDF 書き出しの順序なんだと思う。一旦はプレビューを通して、諸々修正確認してから、
// それぞれの書き出しがあるようにしたい」: the drawing set has one door, ファイル › 図面一式..., which opens its preview;
// the papers, scales, pens, the check and the hand work are done there, and the set is written (PDF, DXF, JWW, pictures)
// from buttons in it: what was looked at is what is written. No door writes the set without the preview (the AI's
// export_drawing_set and the like stay as they were).
//
// The actions the menu had keep their names (tests, the AI's ui_trigger, the hands-on scripts, the permit workflow's
// buttons) but are in no menu: the ones that wrote the set open the preview (put together the same way); the settings
// open their windows as before (they are in the preview's row too).
#include "MainWindow.h"

#include <QAction>
#include <QActionGroup>
#include <QMenu>
#include <QSettings>

#include "DrawingExport.h"

namespace sbr::app {

void MainWindow::addDrawingSetMenu(QMenu* file) {
  auto* open = file->addAction(tr("図面一式..."), this, [this] { showSheetLayoutDialog(); });
  open->setObjectName(QStringLiteral("sheetLayoutAction"));  // lane f6's name (紙のレイアウトを仕上げる is this window)
  open->setShortcut(QKeySequence(tr("Ctrl+Shift+P")));
  open->setStatusTip(tr("図面一式のプレビューを開きます。全部の紙を確かめ、字の重なりを直し、紙・縮尺・描き方を選んでから、"
                        "PDF・DXF・JWW・画像で書き出します"));

  // Kept by name only (no menu): what wrote the set at once now opens the preview, put together the same way.
  const auto kept = [this](const QString& name, const QString& text, auto&& slot) {
    auto* a = new QAction(text, this);
    a->setObjectName(name);
    connect(a, &QAction::triggered, this, slot);
    return a;
  };
  kept(QStringLiteral("exportDrawingSetAction"), tr("図面一式（1 枚に 1 つの図）"), [this] { showSheetLayoutDialog(0); });
  kept(QStringLiteral("exportDrawingSetWithTablesAction"), tr("図面一式（表を 1 階の平面図に並べる）"), [this] { showSheetLayoutDialog(1); });
  kept(QStringLiteral("exportDrawingSetCombinedAction"), tr("図面一式（平面図・立面図と断面図をまとめる）"), [this] { showSheetLayoutDialog(2); });
  // docs/378: the paper (A3 as permit sets are submitted, A2, or each sheet the smallest that holds it): the same setting
  // the preview's 紙と縮尺 chooses.
  auto* group = new QActionGroup(this);
  const QString chosen = QSettings().value(QStringLiteral("drawing/paper"), QStringLiteral("A3")).toString();
  for (const QString& key : {QStringLiteral("A3"), QStringLiteral("A2"), QStringLiteral("auto")}) {
    auto* a = kept(QStringLiteral("drawingPaper_") + key, tr("用紙 %1").arg(key), [this, key] {
      QSettings().setValue(QStringLiteral("drawing/paper"), key);
      setStatus(tr("図面一式の用紙：%1").arg(key == QStringLiteral("auto") ? tr("自動") : key));
    });
    a->setCheckable(true);
    a->setChecked(chosen == key);
    group->addAction(a);
  }
  kept(QStringLiteral("sheetScaleAction"), tr("紙ごとの縮尺..."), [this] { showSheetScaleDialog(); });
  kept(QStringLiteral("drawingPenAction"), tr("図面のペン..."), [this] { showDrawingPenDialog(); });
  kept(QStringLiteral("sectionDrawingsAction"), tr("図面一式に出す断面..."), [this] { showSectionDrawingsDialog(); });
  kept(QStringLiteral("detailDrawingsAction"), tr("矩計図・展開図の設定..."), [this] { showDetailDrawingsDialog(); });
  kept(QStringLiteral("standardSpecsAction"), tr("未入力と標準の仕様..."), [this] { showStandardSpecsDialog(); });  // lane stdspec1
  kept(QStringLiteral("woodJointPlacesAction"), tr("継手の寸法を場所ごとに..."), [this] { showWoodJointPlacesDialog(selection()); });  // lane jointsize1
  kept(QStringLiteral("specInputsAction"), tr("特記仕様書の入力..."), [this] { showSpecInputsDialog(); });
  kept(QStringLiteral("finishMaterialsAction"), tr("仕上材の一覧..."), [this] { showFinishMaterialsDialog(); });
  kept(QStringLiteral("exportDrawingAction"), tr("1 枚ずつの図面..."), [this] { showDrawingDialog(); });
  kept(QStringLiteral("showSitePlanAction"), tr("配置図だけ..."), [this] { showSitePlanPreview(); });
  kept(QStringLiteral("areaEvidenceAction"), tr("求積図..."), [this] { showAreaEvidence(); });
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
