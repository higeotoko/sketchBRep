// Lane layout (docs/406 その 14 の 3, オーナー「直感的操作であることは忘れないでね」): the drawings' choices reachable from where
// a drawing is looked at (図面を書き出す / 配置図をプレビュー, DrawingDialog's row above the preview): the words' heights and
// leaders (図面のペン), the sections of the set (図面一式に出す断面, before only in 表示 › 断面 › 保存済み断面), the sheets'
// scales, the site plan's outer sizes and the levels' ±0 (doc::drawingChoiceKinds). Each change is one undo step; the
// dialog draws the sheet again at once.
#include "MainWindow.h"
#include "UndoStep.h"
#include "StatusGuide.h"  // lane uifix3: 「くわしく」

#include <cmath>

#include <QPushButton>
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QVBoxLayout>

#include "DrawingExport.h"
#include "sbr/doc/DrawingStyle.h"

namespace sbr::app {

// 図面一式に出す断面: the saved sections with a tick each; the vertical ones only (the set's 断面図 are vertical).
void MainWindow::showSectionDrawingsDialog() {
  const auto planes = modeler_.document().settings().sections;
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("sectionDrawingsDialog"));
  dialog.setWindowTitle(tr("図面一式に出す断面"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* head = new DetailNote(tr("印を付けた縦の断面を、図面一式の断面図（A-A、B-B…）にします。"),
                             tr("印が無い時は今カットしている断面、それも無い時は建物の中ほどの A-A・B-B です。\n断面は 表示 › 断面 で作って保存します。"));
  layout->addWidget(head);
  std::vector<std::pair<std::size_t, QCheckBox*>> boxes;
  for (std::size_t i = 0; i < planes.size(); ++i) {
    if (std::abs(planes[i].normal[2]) > 0.5) continue;  // a horizontal cut (a plan) is not a section of the set
    auto* box = new QCheckBox(QString::fromStdString(planes[i].name), &dialog);
    box->setObjectName(QStringLiteral("sectionDrawingBox_%1").arg(i));
    box->setChecked(planes[i].drawing);
    layout->addWidget(box);
    boxes.emplace_back(i, box);
  }
  if (boxes.empty()) {
    auto* none = new QLabel(tr("保存済みの縦の断面はありません。"), &dialog);
    none->setObjectName(QStringLiteral("sectionDrawingsNone"));
    layout->addWidget(none);
  }
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("この断面を出す"));
  layout->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  if (dialog.exec() != QDialog::Accepted) return;
  int changed = 0;
  {
    UndoStep step(modeler_, "Section Drawings");  // lane mcpaudit2
    for (const auto& [i, box] : boxes)
      if (box->isChecked() != planes[i].drawing && modeler_.setSectionDrawing(i, box->isChecked())) ++changed;
    step.keep();
  }
  if (changed > 0) setStatus(tr("図面一式に出す断面を変えました（Ctrl+Z で戻せます）"));
  updateTitle();
}

void MainWindow::connectDrawingSettings(DrawingDialog& dialog) {
  DrawingDialog::SettingsHooks hooks;
  hooks.textHeights = [this] { showDrawingPenDialog(); };
  hooks.sections = [this] { showSectionDrawingsDialog(); };
  hooks.sheetScales = [this] { showSheetScaleDialog(); };
  hooks.districtPlan = [this] { showDistrictPlanDialog(); };  // lane district2
  hooks.choose = [this](const std::string& key, const std::string& value) {
    const Status ok = modeler_.setDrawingChoices({{key, value}});
    if (ok) updateTitle();
    return ok;
  };
  hooks.chosen = [this](const std::string& key) { return doc::drawingChoiceOf(doc::drawingChoices(modeler_.document()), key); };
  dialog.setSettingsHooks(std::move(hooks));
}

}  // namespace sbr::app
