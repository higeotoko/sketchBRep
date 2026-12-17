// Lane bearingwall (M-5, docs/lanes/bearingwall.md): 耐力壁を入れる on the screen. Click a wall (or two columns), then
// in the properties panel's 「耐力壁を入れる」 or 木造 › 耐力壁を入れる... choose the interval and the kind: the same
// command as the AI's (add_bearing_wall, through the AI bridge: previewed, then applied as one undo step). A refusal
// is told with its reasons and how to put it right; nothing is changed then.
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>
#include <nlohmann/json.hpp>

#include "AiBridge.h"
#include "BearingWallKindRows.h"  // lane gui2
#include "MainWindow.h"
#include "sbr/BearingWall.h"

namespace sbr::app {
using json = nlohmann::json;

bool MainWindow::putBearingWall(const std::string& argsJson) {
  json args = json::parse(argsJson);
  args["preview"] = true;
  const json preview = json::parse(aiBridge_->execute(json{{"command", "add_bearing_wall"}, {"args", args}}.dump()));
  const auto refused = [this](const json& list, const QString& fallback) {
    QStringList lines;
    for (const auto& r : list)
      lines << tr("・%1\n　直し方：%2")
                   .arg(QString::fromStdString(r.value("reason", std::string())))
                   .arg(QString::fromStdString(r.value("fix", std::string())));
    const QString text = tr("耐力壁を入れられません（何も変えていません）\n%1").arg(lines.isEmpty() ? fallback : lines.join(QStringLiteral("\n")));
    reportError(text);
    // Lane gui3 (hands-on report 2026-12-17): the status bar's notice goes in seconds and named only the AI's command.
    // A refusal the wall calculation's window puts right stays on the screen, with the button that opens that window.
    bool wallInputs = false;
    for (const auto& r : list) wallInputs |= r.value("rule", std::string()) == "WALLS";
    if (!wallInputs) return;
    auto* box = new QMessageBox(QMessageBox::Information, tr("耐力壁を入れられません"), text, QMessageBox::NoButton, this);
    box->setObjectName(QStringLiteral("bearingWallRefusedBox"));
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setWindowModality(Qt::NonModal);
    QPushButton* open = box->addButton(tr("木造の壁量を開く..."), QMessageBox::AcceptRole);
    open->setObjectName(QStringLiteral("bearingWallOpenWallQuantity"));
    box->addButton(tr("閉じる"), QMessageBox::RejectRole);
    connect(open, &QPushButton::clicked, this, [this] { QTimer::singleShot(0, this, [this] { showWallQuantityDialog(); }); });
    box->show();
  };
  if (!preview.value("ok", false)) {
    refused(json::array(), QString::fromStdString(preview.value("error", std::string())));
    return false;
  }
  const json& p = preview.at("result");
  if (p.value("status", std::string()) != "ok") {
    refused(p.value("refused", json::array()), tr("理由が分かりません"));
    return false;
  }
  args["preview"] = false;
  args["expected_revision"] = p.at("revision");
  const json done = json::parse(aiBridge_->execute(json{{"command", "add_bearing_wall"}, {"args", args}}.dump()));
  if (!done.value("ok", false)) {
    refused(json::array(), QString::fromStdString(done.value("error", std::string())));
    return false;
  }
  const json& r = done.at("result");
  QString text = tr("耐力壁 %1 を入れました（%2 階 %3〜%4、%5）")
                     .arg(QString::fromStdString(r.value("id", std::string())))
                     .arg(r.value("storey", 1))
                     .arg(QString::fromStdString(r.value("from", std::string())))
                     .arg(QString::fromStdString(r.value("to", std::string())))
                     .arg(QString::fromStdString(r.value("kind_name", std::string())));
  if (!r.value("columns_added", json::array()).empty()) text += tr("。端の柱を %1 本足しました").arg(r.at("columns_added").size());
  // Lane facepanel (M-7): the 面材's sheets and the studs / 受け材 under their joints.
  if (r.contains("panel_frame")) {
    const json& f = r.at("panel_frame");
    text += tr("。面材 %1 枚（%2・%3）").arg(f.value("sheets", 0))
                .arg(QString::fromStdString(r.at("panel").value("material_name", r.at("panel").value("material", std::string()))))
                .arg(QString::fromStdString(r.at("panel").value("nail", std::string())));
    const auto studs = f.value("joint_studs", json::array()).size() + f.value("field_studs", json::array()).size();
    if (studs > 0) text += tr("、継ぎ目・板の中の間柱 %1 本").arg(studs);
    if (!f.value("blocking", json::array()).empty()) text += tr("、受け材 %1 本").arg(f.at("blocking").size());
  }
  if (!r.value("panel_problems", json::array()).empty())
    text += tr("（面材の仕様が告示1100号 別表第二の行に合わないので壁量に数えません：%1）")
                .arg(QString::fromStdString(r.at("panel_problems")[0].get<std::string>()));
  const json after = r.value("effect", json::object()).value("wall_quantity_after", json::object()).value("row", json::object());
  if (after.value("existing_m", json()).is_number() && after.value("required_m", json()).is_number())
    // Lane guifix4 (hands-on 7-2): which storey and direction the figures are of.
    text += tr("。%1 %2 方向の壁量 %3 m／必要 %4 m")
                .arg(QString::fromStdString(after.value("name", after.value("floor", std::string()))),
                     QString::fromStdString(after.value("direction", std::string())))
                .arg(after.at("existing_m").get<double>(), 0, 'f', 2)
                .arg(after.at("required_m").get<double>(), 0, 'f', 2);
  if (!r.value("wall", json::object()).value("verified", false)) text += tr("（仕様を確かめるまで壁量に数えません）");
  setStatus(text + tr("。Ctrl+Z で戻せます"));
  refreshPanels();
  return true;
}

void MainWindow::showBearingWallDialog() {
  const json choices = construction::bearingWallChoices(modeler_, selection());
  if (choices.at("intervals").empty()) {
    QMessageBox::information(this, tr("耐力壁を入れる"),
                             choices.contains("problem")
                                 ? QString::fromStdString(choices.at("problem").get<std::string>())
                                 : tr("壁を 1 枚か、柱を 2 本選んでから使います（壁なら柱の間の区間を選べます）。"));
    return;
  }
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("bearingWallDialog"));
  dialog.setWindowTitle(tr("耐力壁を入れる"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* note = new QLabel(tr("筋かい・端の柱・柱頭柱脚の接合（N値）・壁量の壁を一度に入れます（元に戻すは 1 回）。"
                             "開口のある区間など、耐力壁として成り立たない入れ方は理由と直し方を出して止めます。"),
                          &dialog);
  note->setWordWrap(true);
  layout->addWidget(note);
  auto* form = new QFormLayout;
  auto* interval = new QComboBox(&dialog);
  interval->setObjectName(QStringLiteral("bearingWallDialogInterval"));
  for (const auto& i : choices.at("intervals")) {
    QString label = QString::fromStdString(i.at("label").get<std::string>());
    if (i.contains("blocked")) label += tr("（%1）").arg(QString::fromStdString(i.at("blocked").get<std::string>()));
    interval->addItem(label, QString::fromStdString(i.at("args").dump()));
  }
  auto* verified = new QCheckBox(tr("壁の仕様（施工・断面・接合）を確かめた（壁量に数える）"), &dialog);
  verified->setObjectName(QStringLiteral("bearingWallDialogVerified"));
  form->addRow(tr("区間"), interval);
  // Lane gui2 (docs/453 §2.3): the kind and, for a 面材 row, its material and nail - the same rows as the panel's.
  const BearingWallKindRows rows = BearingWallKindRows::add(form, &dialog, choices.at("kinds"), QStringLiteral("bearingWallDialog"));
  form->addRow(verified);
  layout->addLayout(form);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("入れる"));
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  layout->addWidget(buttons);
  if (dialog.exec() != QDialog::Accepted) return;
  json args = json::parse(interval->currentData().toString().toStdString());
  rows.write(args);
  args["verified"] = verified->isChecked();
  putBearingWall(args.dump());
}

// Lane gui2 (docs/453 §2.3): 耐力壁を外す on the screen (the properties panel, on a member made for the bearing wall or on
// the wall it is in): remove_bearing_wall through the AI bridge, previewed, then applied as one undo step.
bool MainWindow::removeBearingWall(const std::string& id) {
  json args = {{"id", id}, {"preview", true}};
  const json preview = json::parse(aiBridge_->execute(json{{"command", "remove_bearing_wall"}, {"args", args}}.dump()));
  if (!preview.value("ok", false)) {
    reportError(tr("耐力壁を外せません（何も変えていません）\n%1").arg(QString::fromStdString(preview.value("error", std::string()))));
    return false;
  }
  args["preview"] = false;
  args["expected_revision"] = preview.at("result").at("revision");
  const json done = json::parse(aiBridge_->execute(json{{"command", "remove_bearing_wall"}, {"args", args}}.dump()));
  if (!done.value("ok", false)) {
    reportError(tr("耐力壁を外せません（何も変えていません）\n%1").arg(QString::fromStdString(done.value("error", std::string()))));
    return false;
  }
  const json& r = done.at("result");
  QString text = tr("耐力壁 %1 を外しました").arg(QString::fromStdString(id));
  const json wall = r.value("wall", json::object());
  if (wall.contains("bearing_wall"))
    text = tr("耐力壁 %1（%2 階 %3〜%4）を外しました")
               .arg(QString::fromStdString(id))
               .arg(wall.at("bearing_wall").value("storey", 1))
               .arg(QString::fromStdString(wall.at("bearing_wall").value("from", std::string())))
               .arg(QString::fromStdString(wall.at("bearing_wall").value("to", std::string())));
  setStatus(text + tr("（筋かい・面材・入れた時に足した柱と土台・壁量の壁も）。Ctrl+Z で戻せます"));
  refreshPanels();
  return true;
}
}  // namespace sbr::app
