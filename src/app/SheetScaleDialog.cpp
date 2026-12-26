// Lane hfinish (docs/406 その 11 の 1): 図面一式の縮尺 on the screen (ファイル › 図面一式... › 紙と縮尺 › 紙ごとの縮尺...; lane drawhub). Per kind of sheet (配置図,
// 平面図, 立面図 ...) a list of scales with 「既定」 first (the site plan 1:100 or the largest that fits, lane draftfix2; the framing plans and frame elevations 1:50,
// the others the set's 1:100), and the sheets chosen by name (the AI's set_sheet_scales may choose one sheet) shown under
// it. OK keeps it with the project (doc::setSheetScales, one undo step); 全部を既定に puts them all back.
#include "MainWindow.h"

#include <algorithm>

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

#include <nlohmann/json.hpp>

#include "sbr/doc/SheetScales.h"

namespace sbr::app {

void MainWindow::showSheetScaleDialog() {
  using json = nlohmann::json;
  const auto chosen = doc::sheetScalesOf(modeler_.document());
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("sheetScaleDialog"));
  dialog.setWindowTitle(tr("図面一式の縮尺"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* head = new QLabel(tr("図面一式の紙ごとの縮尺です。「既定」は配置図 1:100（紙に入らなければ 1:150・1:200・1:300 の順に縮める）、伏図・軸組図 1:50（平屋の伏図は、1:50 で 1 枚に入らなければ 1:60）、ほかは 1:100 です。"
                             "字・記号は紙の上の大きさで一定です。選んだ縮尺で紙に収まらない図は、次に小さい縮尺で描き、"
                             "その紙の注に書きます。案件に保存され、元に戻せます。"));
  head->setWordWrap(true);
  layout->addWidget(head);
  auto* form = new QFormLayout;
  std::vector<std::pair<std::string, QComboBox*>> boxes;
  for (const doc::SheetScaleKind& k : doc::sheetScaleKinds()) {
    auto* box = new QComboBox(&dialog);
    box->setObjectName(QStringLiteral("sheetScale_") + QString::fromStdString(k.key));
    const double fallback = doc::sheetScaleDefault(k.key, 100.0);
    box->addItem(k.key == "site" ? tr("既定（1:%1、入らなければ縮める）").arg(fallback) : tr("既定（1:%1）").arg(fallback), 0.0);
    for (double n : doc::sheetScaleChoices()) box->addItem(QStringLiteral("1:%1").arg(n), n);
    if (const auto it = chosen.find(k.key); it != chosen.end()) {
      const int at = box->findData(it->second);
      if (at >= 0) box->setCurrentIndex(at);
    }
    form->addRow(QString::fromStdString(k.name), box);
    boxes.emplace_back(k.key, box);
  }
  layout->addLayout(form);
  // The sheets chosen by name (not a kind): shown, kept as they are.
  QStringList named;
  for (const auto& [key, n] : chosen) {
    const bool kind = std::any_of(boxes.begin(), boxes.end(), [&](const auto& b) { return b.first == key; });
    if (!kind) named << QStringLiteral("%1 1:%2").arg(QString::fromStdString(key)).arg(n);
  }
  if (!named.isEmpty()) {
    auto* sheets = new QLabel(tr("紙の名前で選んだ縮尺（そのまま残します）：%1").arg(named.join(QStringLiteral("、"))), &dialog);
    sheets->setObjectName(QStringLiteral("sheetScaleNamed"));
    sheets->setWordWrap(true);
    layout->addWidget(sheets);
  }
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("縮尺を決める"));
  auto* reset = buttons->addButton(tr("全部を既定に"), QDialogButtonBox::ResetRole);
  reset->setObjectName(QStringLiteral("sheetScaleDefault"));
  layout->addWidget(buttons);
  QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  bool backToDefault = false;
  QObject::connect(reset, &QPushButton::clicked, &dialog, [&] {
    backToDefault = true;
    dialog.accept();
  });
  if (dialog.exec() != QDialog::Accepted) return;
  json input = json::object();
  if (backToDefault) {
    input["default"] = true;
  } else {
    json scales = json::object();
    for (const auto& [key, box] : boxes) {
      const double n = box->currentData().toDouble();
      scales[key] = n > 0 ? json(n) : json();
    }
    input["scales"] = scales;
  }
  const Status done = doc::setSheetScales(modeler_, input.dump());
  if (!done) {
    reportError(QString::fromStdString(done.message()));
    return;
  }
  QStringList now;
  for (const doc::SheetScaleKind& k : doc::sheetScaleKinds())
    now << QStringLiteral("%1 1:%2").arg(QString::fromStdString(k.name))
               .arg(doc::sheetScaleFor(doc::sheetScalesOf(modeler_.document()), k.key, "", 100.0));
  setStatus(tr("図面一式の縮尺：%1").arg(now.join(QStringLiteral("・"))));
}

}  // namespace sbr::app
