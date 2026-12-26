// Lane mep1 (docs/lanes/mep1.md): the building services' tables on the screen (設備 ▸ 配管設備の材料表・仕様書…): the
// 配管設備の使用材料表 (a row per pipe: its system, place, material, diameter, measure, source), the 配管設備の仕様書's nine
// items (each with the manual's example words shown grey, never filled in) and the electricity's supply. OK keeps all
// three as one undo step (the AI's set_pipe_materials, set_plumbing_spec and set_electrical_service do the same), and
// the review of 表一 (mep_review) shows below as it was when opened.
#include "MainWindow.h"
#include "InputLinks.h"

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QTableWidget>
#include <QVBoxLayout>

#include "sbr/doc/Mep.h"

namespace sbr::app {

void MainWindow::showPlumbingDialog() {
  const auto& document = modeler_.document();
  const doc::PlumbingData given = doc::plumbingOf(document);
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("plumbingDialog"));
  dialog.setWindowTitle(tr("配管設備（使用材料表・仕様書・電源の種類）"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* scroll = new QScrollArea;
  scroll->setWidgetResizable(true);
  auto* body = new QWidget;
  auto* column = new QVBoxLayout(body);
  scroll->setWidget(body);
  layout->addWidget(scroll, 1);

  // The 使用材料表.
  auto* materialsBox = new QGroupBox(tr("配管設備の使用材料表（規則第1条の3 第4項 表一（十）：配管設備に用いる材料の種別）"));
  auto* materialsLayout = new QVBoxLayout(materialsBox);
  auto* table = new QTableWidget(0, 6);
  table->setObjectName(QStringLiteral("pipeMaterials"));
  table->setHorizontalHeaderLabels({tr("系統"), tr("部位"), tr("材料の種別（必須）"), tr("管径"), tr("措置（保温・防露・防食）"), tr("資料")});
  table->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
  table->horizontalHeader()->setStretchLastSection(true);
  table->setMinimumHeight(180);
  const auto addRow = [table](const doc::PipeMaterial& r) {
    const int row = table->rowCount();
    table->insertRow(row);
    auto* system = new QComboBox;
    for (const auto& [key, label] : doc::pipeSystems()) system->addItem(QString::fromStdString(label), QString::fromStdString(key));
    system->setCurrentIndex(std::max(0, system->findData(QString::fromStdString(r.system))));
    table->setCellWidget(row, 0, system);
    int c = 1;
    for (const std::string* text : {&r.place, &r.material, &r.diameter, &r.measure, &r.source})
      table->setItem(row, c++, new QTableWidgetItem(QString::fromStdString(*text)));
  };
  for (const doc::PipeMaterial& r : given.materials) addRow(r);
  materialsLayout->addWidget(table);
  auto* buttons = new QHBoxLayout;
  auto* add = new QPushButton(tr("行を足す"));
  add->setObjectName(QStringLiteral("pipeMaterialAdd"));
  auto* remove = new QPushButton(tr("選んだ行を消す"));
  QObject::connect(add, &QPushButton::clicked, table, [addRow] { addRow({"water", "", "", "", "", ""}); });
  QObject::connect(remove, &QPushButton::clicked, table, [table] {
    if (table->currentRow() >= 0) table->removeRow(table->currentRow());
  });
  buttons->addWidget(add);
  buttons->addWidget(remove);
  buttons->addStretch(1);
  materialsLayout->addLayout(buttons);
  auto* materialsNote = new QLabel(tr("人が決めた材料だけを書きます（推測で埋めません）。例：給水管 水道用硬質ポリ塩化ビニル管 20φ 防露 GW 厚 20"
                                      "（確認申請・審査マニュアルの作成例の凡例）"));
  materialsNote->setWordWrap(true);
  materialsLayout->addWidget(materialsNote);
  column->addWidget(materialsBox);

  // The 仕様書.
  auto* specBox = new QGroupBox(tr("配管設備の仕様書（表一（十）の 9 項目。該当しなければ「該当なし（理由）」）"));
  auto* specForm = new QFormLayout(specBox);
  std::vector<std::pair<std::string, QLineEdit*>> specEdits;
  for (const doc::PlumbingSpecItem& item : doc::plumbingSpecItems()) {
    auto* edit = new QLineEdit;
    edit->setObjectName(QStringLiteral("plumbingSpec_") + QString::fromStdString(item.key));
    const auto it = given.spec.find(item.key);
    if (it != given.spec.end()) edit->setText(QString::fromStdString(it->second));
    if (!item.example.empty()) edit->setPlaceholderText(tr("例：%1").arg(QString::fromStdString(item.example)));
    auto* label = new QLabel(QString::fromStdString(item.words));
    label->setWordWrap(true);
    label->setMaximumWidth(360);
    specForm->addRow(label, edit);
    specEdits.push_back({item.key, edit});
  }
  column->addWidget(specBox);

  // The electricity.
  auto* powerBox = new QGroupBox(tr("電気（表一（五）：常用の電源の種類。位置は 設備 ▸ 受電点・分電盤 で置く）"));
  auto* powerForm = new QFormLayout(powerBox);
  auto* supply = new QLineEdit(QString::fromStdString(given.electrical.supply));
  supply->setObjectName(QStringLiteral("electricalSupply"));
  supply->setPlaceholderText(tr("例：単相3線式 100V/200V"));
  auto* service = new QLineEdit(QString::fromStdString(given.electrical.service));
  service->setObjectName(QStringLiteral("electricalService"));
  service->setPlaceholderText(tr("例：架空引込み"));
  auto* note = new QLineEdit(QString::fromStdString(given.electrical.note));
  auto* source = new QLineEdit(QString::fromStdString(given.electrical.source));
  source->setPlaceholderText(tr("資料（電力会社との協議・設計者の指示など）"));
  powerForm->addRow(tr("常用の電源の種類"), supply);
  powerForm->addRow(tr("引込み"), service);
  powerForm->addRow(tr("備考"), note);
  powerForm->addRow(tr("資料"), source);
  column->addWidget(powerBox);

  // The review as it is now.
  QString review;
  for (const doc::MepReviewRow& r : doc::mepReview(document))
    review += tr("%1%2：%3（%4）\n").arg(r.number.empty() ? QString() : QString::fromStdString(r.number) + QStringLiteral(" "),
                                       QString::fromStdString(r.item), QString::fromStdString(r.state), QString::fromStdString(r.details));
  auto* reviewLabel = new QLabel(tr("表一の明示事項（開いた時点。入力の有無だけで、審査の合否ではありません）：\n") + withoutAiWords(review));
  reviewLabel->setObjectName(QStringLiteral("mepReview"));
  reviewLabel->setWordWrap(true);
  column->addWidget(reviewLabel);

  auto* box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  box->button(QDialogButtonBox::Ok)->setText(QObject::tr("配管設備を決める"));
  QObject::connect(box, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  QObject::connect(box, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  layout->addWidget(box);
  dialog.resize(900, 760);
  while (dialog.exec() == QDialog::Accepted) {
    std::vector<doc::PipeMaterial> rows;
    for (int row = 0; row < table->rowCount(); ++row) {
      const auto cell = [&](int c) {
        const auto* item = table->item(row, c);
        return item ? item->text().trimmed().toStdString() : std::string();
      };
      const auto* system = qobject_cast<QComboBox*>(table->cellWidget(row, 0));
      doc::PipeMaterial r{system ? system->currentData().toString().toStdString() : "water", cell(1), cell(2), cell(3), cell(4), cell(5)};
      if (r.place.empty() && r.material.empty() && r.diameter.empty() && r.measure.empty() && r.source.empty()) continue;
      rows.push_back(r);
    }
    std::map<std::string, std::string> spec;
    for (const auto& [key, edit] : specEdits) spec[key] = edit->text().trimmed().toStdString();
    const doc::ElectricalService power{supply->text().trimmed().toStdString(), service->text().trimmed().toStdString(),
                                       note->text().trimmed().toStdString(), source->text().trimmed().toStdString()};
    // One undo step for the three.
    modeler_.history().beginGroup("Plumbing");
    Status done = doc::setPipeMaterials(modeler_, rows);
    if (done) done = doc::setPlumbingSpec(modeler_, spec);
    if (done) done = doc::setElectricalService(modeler_, power);
    if (!done) {
      modeler_.history().abortGroup();
      reportError(tr("配管設備を入れられません: %1").arg(QString::fromStdString(done.message())));
      continue;  // the dialog again, as typed
    }
    modeler_.history().endGroup();
    setStatus(tr("配管設備の使用材料表・仕様書・電源の種類を入れました（図面一式の設備図に出ます。Ctrl+Z で戻せます）"));
    refreshPanels();
    break;
  }
}

// Lane mep1 段 2: 設備 ▸ 経路の案を出す: the routes from the connections written (one undo step; the app's earlier
// proposal replaced, the person's runs kept); what could not be proposed is said.
void MainWindow::proposePipeRoutes() {
  const doc::RouteProposal proposal = doc::proposePipeRoutes(modeler_.document());
  if (proposal.runs.empty()) {
    reportError(tr("経路の案がありません：器具・水道メーター（止水弁）・ます・分電盤などを先に置きます"));
    return;
  }
  const auto made = doc::applyPipeRoutes(modeler_, proposal);
  if (!made) {
    reportError(tr("経路の案を入れられません: %1").arg(QString::fromStdString(made.error())));
    return;
  }
  setSelection(made.value());
  QString notes;
  for (const std::string& n : proposal.notes) notes += QStringLiteral("／") + QString::fromStdString(n);
  setStatus(tr("経路の案を %1 本引きました（選んで直せます。Ctrl+Z で消せます）%2").arg(made.value().size()).arg(notes));
  refreshPanels();
}

}  // namespace sbr::app
