// Lane refcompare2 (docs/lanes/refcompare2.md): the markers (境界標・杭) at the site boundary's points on the screen, for the
// 敷地面積求積図. One row per point of the registered boundary, with the side to the next point as the sheet writes it. Kept with
// Modeler::setSiteMarkers (one undo step); the AI does the same with set_site_markers.
#include "MainWindow.h"

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include <nlohmann/json.hpp>

#include "sbr/doc/SiteMarkers.h"

namespace sbr::app {

void MainWindow::showSiteMarkersDialog() {
  using json = nlohmann::json;
  const auto text = [](const std::string& s) { return QString::fromStdString(s); };
  const doc::SiteBoundaryRows boundary = doc::siteBoundaryRows(modeler_.document());

  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("siteMarkersDialog"));
  dialog.setWindowTitle(tr("境界標（杭）の種類"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* lead = new QLabel(boundary.rows.empty()
                              ? tr("敷地境界がまだ登録されていません。先に敷地の輪郭を登録すると、その点ごとに入れられます。")
                              : tr("敷地面積求積図の「境界の点と辺」の表に出ます。測量図や現地で確かめた物だけを入れます。空の点は「未入力」と出ます。"));
  lead->setObjectName(QStringLiteral("siteMarkersLead"));
  lead->setWordWrap(true);
  layout->addWidget(lead);
  const auto kinds = [&](const std::string& now) {
    auto* c = new QComboBox;
    c->addItem(tr("未入力"), QString());
    for (const auto& [key, label] : doc::siteMarkerKinds()) c->addItem(text(label), text(key));
    c->setCurrentIndex(std::max(0, c->findData(text(now))));
    return c;
  };
  const int count = static_cast<int>(boundary.rows.size());
  auto* table = new QTableWidget(count, 4);
  table->setObjectName(QStringLiteral("siteMarkersTable"));
  table->setHorizontalHeaderLabels({tr("点"), tr("境界標（杭）"), tr("備考"), tr("次の点までの辺")});
  table->verticalHeader()->setVisible(false);
  table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
  table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
  table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
  for (int i = 0; i < count; ++i) {
    const auto& r = boundary.rows[static_cast<std::size_t>(i)];
    const auto fixed = [&](int column, const QString& words) {
      auto* item = new QTableWidgetItem(words);
      item->setFlags(item->flags() & ~Qt::ItemIsEditable);
      table->setItem(i, column, item);
    };
    fixed(0, text(r.name));
    table->setCellWidget(i, 1, kinds(r.marker));
    table->setItem(i, 2, new QTableWidgetItem(text(r.note)));
    fixed(3, tr("%1 %2 mm（%3）").arg(text(r.sideName())).arg(r.lengthMm, 0, 'f', 0).arg(text(r.beyond())));
  }
  layout->addWidget(table, 1);
  auto* row = new QHBoxLayout;
  auto* all = kinds({});
  all->setObjectName(QStringLiteral("siteMarkersAllKind"));
  auto* fill = new QPushButton(tr("未入力の点をすべてこの種類にする"));
  fill->setObjectName(QStringLiteral("siteMarkersFill"));
  row->addWidget(all);
  row->addWidget(fill);
  row->addStretch();
  layout->addLayout(row);
  auto* form = new QFormLayout;
  auto* source = new QLineEdit(text(boundary.source));
  source->setObjectName(QStringLiteral("siteMarkersSource"));
  source->setPlaceholderText(tr("例：確定測量図"));
  form->addRow(tr("確認資料"), source);
  layout->addLayout(form);
  auto* message = new QLabel(boundary.unmatched > 0 ? tr("前に入れた %1 点は、今の敷地境界の点に無いので出していません。「杭の種類を決める」で消えます。").arg(boundary.unmatched)
                                                    : QString());
  message->setObjectName(QStringLiteral("siteMarkersMessage"));
  message->setWordWrap(true);
  layout->addWidget(message);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("杭の種類を決める"));
  buttons->button(QDialogButtonBox::Ok)->setEnabled(count > 0);
  fill->setEnabled(count > 0);
  layout->addWidget(buttons);

  const auto kindOf = [table](int i) { return qobject_cast<QComboBox*>(table->cellWidget(i, 1)); };
  connect(fill, &QPushButton::clicked, &dialog, [&] {
    for (int i = 0; i < count; ++i)
      if (kindOf(i)->currentIndex() == 0) kindOf(i)->setCurrentIndex(all->currentIndex());
  });
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
    json out = json::object();
    for (int i = 0; i < count; ++i) {
      const QString kind = kindOf(i)->currentData().toString(), note = table->item(i, 2)->text().trimmed();
      if (kind.isEmpty()) {
        if (note.isEmpty()) continue;
        message->setText(tr("%1：備考だけが入っています。境界標の種類も選びます。").arg(table->item(i, 0)->text()));
        return;
      }
      json p{{"point", i + 1}, {"marker", kind.toStdString()}};
      if (!note.isEmpty()) p["note"] = note.toStdString();
      out["points"].push_back(std::move(p));
    }
    if (!source->text().trimmed().isEmpty()) out["source"] = source->text().trimmed().toStdString();
    if (const auto done = modeler_.setSiteMarkers(out.dump()); !done) {
      message->setText(text(done.message()));
      return;
    }
    dialog.accept();
  });
  dialog.resize(720, 420);
  if (dialog.exec() == QDialog::Accepted) setStatus(tr("境界標の種類を入れました（Ctrl+Z で戻せます）。敷地面積求積図に出ます"));
  else setStatus(tr("境界標の画面を閉じました（変えていません）"));
}

}  // namespace sbr::app
