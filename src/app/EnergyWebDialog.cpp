// docs/lanes/energy4.md (A3-2 段3, docs/406 その 3 の 6): one window for the national web program — what would be
// sent (rows, values, the XML) and where, what is still missing, the two ways (send to the API after a yes; write the
// XML file), the last result beside the reference calculation, and where the official PDF is kept. The owner: "直感的
// にわかりやすいように".
#include <QApplication>
#include <QBrush>
#include <QColor>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QFont>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

#include <map>
#include <memory>

#include "EnergyWebClient.h"
#include "DialogButtons.h"
#include "MeaningColors.h"
#include "MainWindow.h"
#include "sbr/doc/EnergyWeb.h"
#include "sbr/doc/EnvelopePerformance.h"
#include "sbr/doc/Schedules.h"

namespace sbr::app {

namespace {
QString number(const std::optional<double>& v, int decimals) {
  return v ? QString::number(*v, 'f', decimals) : QStringLiteral("―");
}
}  // namespace

EnergyWebSend MainWindow::sendEnvelopeXmlNow() {
  EnergyWebSend out;
  out.xml = doc::envelopeXml(modeler_.document());
  if (!out.xml.complete()) {
    std::string first;
    for (std::size_t i = 0; i < out.xml.missing.size() && i < 5; ++i) first += "\n・" + out.xml.missing[i];
    out.message = tr("未入力が %1 件あるので送れません（「XML を書き出す…」はできます）：").arg(out.xml.missing.size()).toStdString() + first;
    return out;
  }
  if (const QString busy = energyWebBusyReason(); !busy.isEmpty()) {
    out.message = busy.toStdString();
    return out;
  }
  out.url = energyWebUrl().toStdString();
  const QString sentAt = QDateTime::currentDateTime().toString(Qt::ISODate);
  const EnergyWebReply reply = postEnergyWeb(out.url, out.xml.body);
  out.sent = true;
  out.result = doc::parseEnvelopeWebResult(reply.status, reply.body, reply.networkError);
  if (!out.result.ok) {
    out.message = out.result.error;
    return out;
  }
  if (const Status s = doc::recordEnvelopeWebResult(modeler_, out.xml, out.result, sentAt.toStdString(), out.url); !s)
    out.message = s.message();
  refreshPanels();
  return out;
}

bool MainWindow::writeEnvelopeXml(QWidget* parent) {
  const doc::EnvelopeXml xml = doc::envelopeXml(modeler_.document());
  if (xml.rows.empty()) {
    QMessageBox::information(parent, tr("XML を書き出す"), tr("外皮の部位（外壁・床・天井・屋根）がまだありません。"));
    return false;
  }
  if (!xml.complete()) {
    QString list;
    for (std::size_t i = 0; i < xml.missing.size() && i < 8; ++i) list += QStringLiteral("\n・") + QString::fromStdString(xml.missing[i]);
    if (xml.missing.size() > 8) list += tr("\nほか %1 件").arg(xml.missing.size() - 8);
    QMessageBox ask(QMessageBox::Question, tr("XML を書き出す"),
                    tr("未入力が %1 件あります。未入力の行は書かずに書き出します（あとで入れて書き出し直せます）。%2")
                        .arg(xml.missing.size())
                        .arg(list),
                    QMessageBox::NoButton, parent);
    ask.setObjectName(QStringLiteral("energyWebExportMissing"));
    QPushButton* go = ask.addButton(tr("書き出す"), QMessageBox::AcceptRole);
    ask.addButton(tr("やめる"), QMessageBox::RejectRole);
    ask.exec();
    if (ask.clickedButton() != go) return false;
  }
  const QString path = QFileDialog::getSaveFileName(parent, tr("外皮の XML を書き出す"), tr("外皮.xml"), tr("XML (*.xml)"));
  if (path.isEmpty()) return false;
  QFile file(path);
  if (!file.open(QIODevice::WriteOnly) || file.write(QByteArray::fromStdString(xml.file)) < 0) {
    QMessageBox::warning(parent, tr("XML を書き出す"), tr("書けませんでした：%1").arg(path));
    return false;
  }
  setStatus(tr("外皮の XML を書き出しました（部位 %1 行、Ver.%2）：%3")
                .arg(xml.written())
                .arg(QString::fromUtf8(doc::kEnergyWebVersion))
                .arg(path));
  return true;
}

void MainWindow::showEnergyWebDialog() {
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("energyWebDialog"));
  dialog.setWindowTitle(tr("省エネの Web プログラム（外皮性能の計算）"));
  dialog.resize(980, 720);
  auto* layout = new QVBoxLayout(&dialog);

  auto* summary = new QLabel;
  summary->setObjectName(QStringLiteral("energyWebSummary"));
  summary->setWordWrap(true);
  QFont bold = summary->font();
  bold.setBold(true);
  summary->setFont(bold);
  layout->addWidget(summary);
  // Lane wording2 (U-05): the address on the tooltip (and in the window that asks before sending).
  auto* where = new QLabel(tr("送り先：建築研究所の Web プログラム（住宅・住戸の外皮性能の計算プログラム Ver.%1）")
                               .arg(QString::fromUtf8(doc::kEnergyWebVersion)));
  where->setToolTip(energyWebUrl());
  where->setObjectName(QStringLiteral("energyWebWhere"));
  where->setWordWrap(true);
  where->setTextInteractionFlags(Qt::TextSelectableByMouse);
  layout->addWidget(where);

  // the two ways, at the foot of the window (lane uilayout1)
  auto* send = new QPushButton(tr("Web プログラムで計算する（送る）…"));
  send->setObjectName(QStringLiteral("energyWebSend"));
  auto* write = new QPushButton(tr("XML を書き出す…"));
  write->setObjectName(QStringLiteral("energyWebExport"));
  write->setToolTip(tr("送らずに、同じ XML をファイルに保存します（記録・API が使えない時の道）"));
  // docs/lanes/energy5.md: the next step, the 一次エネ (it takes this window's result as its envelope's values)
  auto* next = new QPushButton(tr("次へ：一次エネの設備と計算…"));
  next->setObjectName(QStringLiteral("energyWebToHouse"));
  next->setToolTip(tr("外皮の結果（UA・ηAC・ηAH・外皮面積）を使って、一次エネルギー消費量（BEI）を計算します"));
  connect(next, &QPushButton::clicked, &dialog, [this, &dialog] {
    dialog.reject();
    QTimer::singleShot(0, this, [this] { showEnergyHouseDialog(); });
  });

  auto* rows = new QTableWidget;
  rows->setObjectName(QStringLiteral("energyWebRows"));
  rows->setColumnCount(5);
  rows->setHorizontalHeaderLabels({tr("送る名前"), tr("XML"), tr("送る値"), tr("未入力"), tr("Web の U・Ψ（参考計算）")});
  rows->horizontalHeaderItem(4)->setToolTip(tr("送った後に、Web プログラムが部位ごとに出した U（土間床等は Ψ）と、このアプリの参考計算の値"));
  auto webParts = std::make_shared<std::map<std::string, QString>>();  // the last answer's parts (this window)
  rows->setEditTriggers(QAbstractItemView::NoEditTriggers);
  rows->setSelectionBehavior(QAbstractItemView::SelectRows);
  rows->horizontalHeader()->setStretchLastSection(true);
  rows->setWordWrap(true);
  layout->addWidget(rows, 1);

  auto* missing = new QLabel;
  missing->setObjectName(QStringLiteral("energyWebMissing"));
  missing->setWordWrap(true);
  showMeaning(missing, Meaning::Attention);
  layout->addWidget(missing);
  auto* notes = new QLabel;  // what the XML decides (not a fault: not red)
  notes->setObjectName(QStringLiteral("energyWebNotes"));
  notes->setWordWrap(true);
  layout->addWidget(notes);

  auto* showXml = new QPushButton(tr("送る XML を見る"));
  showXml->setObjectName(QStringLiteral("energyWebShowXml"));
  showXml->setCheckable(true);
  auto* xmlText = new QPlainTextEdit;
  xmlText->setObjectName(QStringLiteral("energyWebXml"));
  xmlText->setReadOnly(true);
  xmlText->setVisible(false);
  xmlText->setMinimumHeight(160);
  connect(showXml, &QPushButton::toggled, xmlText, &QWidget::setVisible);
  layout->addWidget(showXml, 0, Qt::AlignLeft);
  layout->addWidget(xmlText, 1);

  auto* resultBox = new QGroupBox(tr("結果（Web プログラム）と参考計算"));
  auto* resultLayout = new QVBoxLayout(resultBox);
  auto* result = new QTableWidget(4, 3);
  result->setObjectName(QStringLiteral("energyWebResult"));
  result->setHorizontalHeaderLabels({tr("Web プログラム"), tr("基準値"), tr("参考計算（このアプリ）")});
  result->setVerticalHeaderLabels({tr("UA（W/m²K）"), tr("ηAC"), tr("ηAH"), tr("外皮面積（m²）")});
  result->setEditTriggers(QAbstractItemView::NoEditTriggers);
  result->setMaximumHeight(150);
  resultLayout->addWidget(result);
  auto* resultNote = new QLabel;
  resultNote->setObjectName(QStringLiteral("energyWebResultNote"));
  resultNote->setWordWrap(true);
  resultLayout->addWidget(resultNote);
  auto* reportRow = new QHBoxLayout;
  auto* report = new QLineEdit;
  report->setObjectName(QStringLiteral("energyWebReport"));
  report->setMaxLength(100);
  report->setPlaceholderText(tr("正式な計算書（Web の結果 PDF・適判用 PDF）のファイルの場所や整理番号"));
  auto* pick = new QPushButton(tr("選ぶ…"));
  auto* keep = new QPushButton(tr("在りかを入れる"));
  keep->setObjectName(QStringLiteral("energyWebReportKeep"));
  reportRow->addWidget(new QLabel(tr("計算書の在りか")));
  reportRow->addWidget(report, 1);
  reportRow->addWidget(pick);
  reportRow->addWidget(keep);
  resultLayout->addLayout(reportRow);
  layout->addWidget(resultBox);

  auto* credit = new QLabel(QString::fromUtf8(doc::energyWebCredit()) + QStringLiteral("\n") +
                            QString::fromUtf8(doc::energyWebPrivacyNote()));
  credit->setObjectName(QStringLiteral("energyWebCredit"));
  credit->setWordWrap(true);
  QFont small = credit->font();
  small.setPointSizeF(small.pointSizeF() * 0.9);
  credit->setFont(small);
  layout->addWidget(credit);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
  for (auto* b : {write, next, send}) buttons->addButton(b, QDialogButtonBox::ActionRole);
  markOther(write), markOther(next), markMain(send);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  layout->addWidget(buttons);

  const auto refresh = [this, summary, send, rows, missing, notes, xmlText, result, resultNote, report, webParts] {
    const doc::Document& document = modeler_.document();
    const doc::EnvelopeXml xml = doc::envelopeXml(document);
    const doc::EnvelopePerformance ref = doc::envelopePerformance(document);
    const auto record = doc::energyWebRecord(document);
    QString head;
    if (xml.rows.empty()) head = tr("外皮の部位（外壁・床・天井・屋根）がまだありません。");
    else if (xml.complete()) head = tr("送れます：外皮の部位 %1 行（%2 地域）。送る前に、送る値と送り先を確かめる窓が出ます。").arg(xml.written()).arg(xml.region);
    else head = tr("未入力 %1 件：このままでは送れません（XML の書き出しは、入っている %2 行でできます）。").arg(xml.missing.size()).arg(xml.written());
    summary->setText(head);
    send->setEnabled(xml.complete());
    send->setToolTip(xml.complete() ? tr("送る値と送り先を見せてから、国の Web プログラム（API）へ送ります")
                                    : tr("未入力を入れると送れます（下の「! 未入力」の一覧）"));
    rows->setRowCount(static_cast<int>(xml.rows.size()));
    for (int i = 0; i < static_cast<int>(xml.rows.size()); ++i) {
      const doc::EnergyWebRow& r = xml.rows[static_cast<std::size_t>(i)];
      QString m;
      for (const std::string& w : r.missing) m += (m.isEmpty() ? QString() : QStringLiteral("／")) + QString::fromStdString(w);
      const QStringList cells = {QString::fromStdString(r.name), QString::fromStdString(r.element),
                                 QString::fromStdString(r.values), m};
      const auto web = webParts->find(r.name);
      const QString webCell = web == webParts->end() ? QString() : web->second;
      for (int c = 0; c < 5; ++c) {
        auto* item = new QTableWidgetItem(c < 4 ? cells[c] : webCell);
        if (!r.written()) item->setForeground(meaningText(Meaning::Attention));
        if (!r.written() && c == 0) showMeaning(item, Meaning::Attention);
        rows->setItem(i, c, item);
      }
    }
    rows->resizeColumnsToContents();
    QString list;
    for (std::size_t i = 0; i < xml.missing.size() && i < 10; ++i)
      list += (list.isEmpty() ? tr("! 未入力：") : QStringLiteral("\n")) + QString::fromStdString(xml.missing[i]);
    if (xml.missing.size() > 10) list += tr("\nほか %1 件").arg(xml.missing.size() - 10);
    missing->setText(list);
    missing->setVisible(!list.isEmpty());
    QString noteText;
    for (const std::string& n : xml.notes)
      noteText += (noteText.isEmpty() ? QString() : QStringLiteral("\n")) + tr("注：") + QString::fromStdString(n);
    notes->setText(noteText);
    xmlText->setPlainText(QString::fromStdString(xml.body));
    const auto set = [result](int row, int column, const QString& text) { result->setItem(row, column, new QTableWidgetItem(text)); };
    set(0, 0, record ? number(record->ua, 2) : QStringLiteral("―"));
    set(1, 0, record ? number(record->etaAC, 1) : QStringLiteral("―"));
    set(2, 0, record ? number(record->etaAH, 1) : QStringLiteral("―"));
    set(3, 0, record ? number(record->totalArea, 2) : QStringLiteral("―"));
    set(0, 1, record && record->uaStandard ? number(record->uaStandard, 2) : number(ref.ua.standard, 2));
    set(1, 1, record && record->etaACStandard ? number(record->etaACStandard, 1) : number(ref.etaAC.standard, 1));
    set(2, 1, QStringLiteral("―"));
    set(3, 1, QStringLiteral("―"));
    set(0, 2, ref.ua.value ? number(ref.ua.value, 2) : tr("未評価"));
    set(1, 2, ref.etaAC.value ? number(ref.etaAC.value, 1) : tr("未評価"));
    set(2, 2, ref.etaAH.value ? number(ref.etaAH.value, 1) : tr("未評価"));
    set(3, 2, QString::number(ref.aEnv, 'f', 2));
    result->resizeColumnsToContents();
    if (!record) resultNote->setText(tr("まだ送っていません。結果は計画概要（省エネ計算の結果）と申請図の工程 9 に残ります。"));
    else
      resultNote->setText(tr("%1\n%2")
                              .arg(QString::fromStdString(doc::energyWebResultLine(*record)))
                              .arg(record->hash == xml.hash ? tr("今のモデルの値で送った結果です。")
                                                            : tr("送った後にモデルが変わりました（古い結果）。送り直すか、XML を書き出します。")));
    const auto outline = doc::projectOutline(document);
    const auto it = outline.find("energy_report");
    report->setText(it == outline.end() ? QString() : QString::fromStdString(it->second));
  };
  refresh();

  connect(write, &QPushButton::clicked, &dialog, [this, &dialog] { writeEnvelopeXml(&dialog); });
  connect(pick, &QPushButton::clicked, &dialog, [&dialog, report] {
    const QString path = QFileDialog::getOpenFileName(&dialog, QObject::tr("計算書（PDF）を選ぶ"), QString(), QObject::tr("PDF (*.pdf);;すべて (*)"));
    if (!path.isEmpty()) report->setText(path);
  });
  connect(keep, &QPushButton::clicked, &dialog, [this, report, refresh] {
    if (const Status s = modeler_.setProjectOutline({{"energy_report", report->text().trimmed().toStdString()}}); !s) {
      setStatus(tr("在りかを入れられません：%1").arg(QString::fromStdString(s.message())));
      return;
    }
    setStatus(tr("計算書の在りかを計画概要に入れました"));
    refreshPanels();
    refresh();
  });
  connect(send, &QPushButton::clicked, &dialog, [this, &dialog, send, write, refresh, webParts] {
    const doc::EnvelopeXml xml = doc::envelopeXml(modeler_.document());
    QMessageBox ask(QMessageBox::Question, tr("Web プログラムへ送る"),
                    tr("次の値を国の Web プログラム（API）へ送ります。よいですか？\n\n送り先：%1\n送る物：外皮の部位 %2 行と地域の区分（%3 地域）。"
                       "名前は「行の番号・部位・階・方位」だけ\n\n%4\n\n%5")
                        .arg(energyWebUrl())
                        .arg(xml.written())
                        .arg(xml.region)
                        .arg(QString::fromUtf8(doc::energyWebPrivacyNote()))
                        .arg(QString::fromUtf8(doc::energyWebCredit())),
                    QMessageBox::NoButton, &dialog);
    ask.setObjectName(QStringLiteral("energyWebConfirm"));
    QPushButton* go = ask.addButton(tr("送る"), QMessageBox::AcceptRole);
    QPushButton* stop = ask.addButton(tr("やめる"), QMessageBox::RejectRole);
    ask.setDefaultButton(stop);
    ask.exec();
    if (ask.clickedButton() != go) return;
    send->setEnabled(false);
    QApplication::setOverrideCursor(Qt::WaitCursor);
    setStatus(tr("Web プログラムへ送っています…（答えを待っています）"));
    const EnergyWebSend done = sendEnvelopeXmlNow();
    QApplication::restoreOverrideCursor();
    webParts->clear();
    for (const auto& c : doc::compareEnergyWebParts(modeler_.document(), done.result)) {
      const bool earth = c.webPsi.has_value();
      const QString web = earth ? QStringLiteral("Ψ ") + number(c.webPsi, 3) : QStringLiteral("U ") + number(c.webU, 3);
      const QString ref = earth ? number(c.refPsi, 3) : number(c.refU, 3);
      (*webParts)[c.name] = web + tr("（%1）").arg(ref);
    }
    refresh();
    if (done.result.ok && done.message.empty()) {
      setStatus(tr("Web プログラムの結果を受け取りました：UA %1・ηAC %2（計画概要・工程 9 に残しました）")
                    .arg(number(done.result.ua, 2), number(done.result.etaAC, 1)));
      return;
    }
    QMessageBox error(QMessageBox::Warning, tr("Web プログラムへ送る"), QString::fromStdString(done.message), QMessageBox::NoButton,
                      &dialog);
    error.setObjectName(QStringLiteral("energyWebError"));
    QPushButton* toFile = error.addButton(tr("XML を書き出す…"), QMessageBox::ActionRole);
    error.addButton(tr("閉じる"), QMessageBox::RejectRole);
    error.exec();
    setStatus(tr("Web プログラムで計算できませんでした（XML の書き出しの道があります）"));
    if (error.clickedButton() == toFile) write->click();
  });
  dialog.exec();
}

}  // namespace sbr::app
