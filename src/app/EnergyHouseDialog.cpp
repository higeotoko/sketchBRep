// docs/lanes/energy5.md (A3-2 段3 の続き): one window for the 一次エネルギー消費量 (住宅版) — the equipment as the national
// web program's own choices (one tab per part: 基本・外皮, 暖房, 冷房, 換気, 給湯, 照明, 太陽光, 太陽熱給湯, コージェネ, 空気集熱; only the fields what is chosen asks for), what is still missing (a
// double click goes to the field, or to the screen that gives it), the two ways (send to the API after a yes; write
// the XML), and the answer (BEI, 達成, the energy by use). The owner: "直感的にわかりやすいように".
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QFont>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QSplitter>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <functional>
#include <map>
#include <memory>

#include "EnergyWebClient.h"
#include "DialogButtons.h"
#include "MeaningColors.h"
#include "MainWindow.h"
#include "sbr/doc/EnergyHouse.h"
#include "sbr/doc/EnergyHouseCandidates.h"
#include "sbr/doc/EnergyHouseHistory.h"
#include "sbr/doc/EnergyWeb.h"
#include "sbr/doc/EnvelopeInputs.h"
#include "sbr/doc/Schedules.h"

namespace sbr::app {

namespace {
// An editor of a field (a choice's combo, a multi's row of checks, a line) and its value as the model keeps it.
std::string editorValue(const QWidget* editor) {
  if (const auto* box = qobject_cast<const QComboBox*>(editor)) return box->currentData().toString().toStdString();
  if (const auto* line = qobject_cast<const QLineEdit*>(editor)) return line->text().trimmed().toStdString();
  QStringList codes;
  for (const auto* check : editor->findChildren<QCheckBox*>())
    if (check->isChecked()) codes << check->property("code").toString();
  return codes.join(QLatin1Char(',')).toStdString();
}
void setEditorValue(QWidget* editor, const std::string& value) {
  const QString text = QString::fromStdString(value);
  if (auto* box = qobject_cast<QComboBox*>(editor)) box->setCurrentIndex(std::max(0, box->findData(text)));
  else if (auto* line = qobject_cast<QLineEdit*>(editor)) line->setText(text);
  else {
    const QStringList codes = text.split(QLatin1Char(','), Qt::SkipEmptyParts);
    for (auto* check : editor->findChildren<QCheckBox*>()) {
      const QSignalBlocker block(check);
      check->setChecked(codes.contains(check->property("code").toString()));
    }
  }
}
// docs/lanes/energy6.md §1: under a field, what the equipment list says of it (with the button that puts it in), or what
// would settle it.
struct HouseHint {
  QFormLayout* form = nullptr;
  QWidget* cell = nullptr;  // the field's: shown while what is chosen asks for it (houseFieldApplies)
  QWidget* row = nullptr;
  QLabel* words = nullptr;
  QPushButton* take = nullptr;
};
}  // namespace

HouseWebSend MainWindow::sendHouseXmlNow() {
  HouseWebSend out;
  out.xml = doc::energyHouseXml(modeler_.document());
  if (!out.xml.complete()) {
    std::string first;
    for (std::size_t i = 0; i < out.xml.missing.size() && i < 5; ++i) first += "\n・" + out.xml.missing[i].words;
    out.message = tr("未入力が %1 件あるので送れません（「XML を書き出す…」はできます）：").arg(out.xml.missing.size()).toStdString() + first;
    return out;
  }
  if (const QString busy = energyWebBusyReason(); !busy.isEmpty()) {
    out.message = busy.toStdString();
    return out;
  }
  out.url = energyHouseUrl().toStdString();
  const QString sentAt = QDateTime::currentDateTime().toString(Qt::ISODate);
  const EnergyWebReply reply = postEnergyWeb(out.url, out.xml.body);
  out.sent = true;
  out.result = doc::parseHouseWebResult(reply.status, reply.body, reply.networkError);
  if (!out.result.ok) {
    out.message = out.result.error;
    return out;
  }
  if (const Status s = doc::recordHouseWebResult(modeler_, out.xml, out.result, sentAt.toStdString(), out.url); !s)
    out.message = s.message();
  refreshPanels();
  return out;
}

bool MainWindow::writeHouseXml(QWidget* parent) {
  const doc::HouseXml xml = doc::energyHouseXml(modeler_.document());
  if (!xml.complete()) {
    QString list;
    for (std::size_t i = 0; i < xml.missing.size() && i < 8; ++i) list += QStringLiteral("\n・") + QString::fromStdString(xml.missing[i].words);
    if (xml.missing.size() > 8) list += tr("\nほか %1 件").arg(xml.missing.size() - 8);
    QMessageBox ask(QMessageBox::Question, tr("XML を書き出す"),
                    tr("未入力が %1 件あります。そのまま書き出します（Web プログラムの「取込」では足りない所が残ります）。%2")
                        .arg(xml.missing.size())
                        .arg(list),
                    QMessageBox::NoButton, parent);
    ask.setObjectName(QStringLiteral("energyHouseExportMissing"));
    QPushButton* go = ask.addButton(tr("書き出す"), QMessageBox::AcceptRole);
    ask.addButton(tr("やめる"), QMessageBox::RejectRole);
    ask.exec();
    if (ask.clickedButton() != go) return false;
  }
  const QString path = QFileDialog::getSaveFileName(parent, tr("一次エネの XML を書き出す"), tr("一次エネ.xml"), tr("XML (*.xml)"));
  if (path.isEmpty()) return false;
  QFile file(path);
  if (!file.open(QIODevice::WriteOnly) || file.write(QByteArray::fromStdString(xml.file)) < 0) {
    QMessageBox::warning(parent, tr("XML を書き出す"), tr("書けませんでした：%1").arg(path));
    return false;
  }
  setStatus(tr("一次エネの XML を書き出しました（住宅版 Ver.3.11.0）：%1").arg(path));
  return true;
}

void MainWindow::showEnergyHouseDialog(const QString& focusField) {
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("energyHouseDialog"));
  dialog.setWindowTitle(tr("一次エネの設備と計算（Web プログラム・住宅版）"));
  // docs/lanes/energy6.md: what is given at the left, what came back at the right (one column left two rows of the fields)
  dialog.resize(QSize(1280, 860).boundedTo(screen()->availableSize() * 0.95));
  auto* layout = new QVBoxLayout(&dialog);

  auto* summary = new QLabel;
  summary->setObjectName(QStringLiteral("energyHouseSummary"));
  summary->setWordWrap(true);
  QFont bold = summary->font();
  bold.setBold(true);
  summary->setFont(bold);
  layout->addWidget(summary);
  // Lane wording2 (U-05): the address on the tooltip (and in the window that asks before sending).
  auto* where = new QLabel(tr("送り先：建築研究所の Web プログラム（エネルギー消費性能計算プログラム（住宅版）Ver.3.11.0）"));
  where->setToolTip(energyHouseUrl());
  where->setObjectName(QStringLiteral("energyHouseWhere"));
  where->setWordWrap(true);
  layout->addWidget(where);

  auto* apply = new QPushButton(tr("設備をモデルに入れる"));  // lane wording2 (U-14): what it puts in
  apply->setObjectName(QStringLiteral("energyHouseApply"));
  apply->setToolTip(tr("この窓で選んだ設備をモデルに入れます（1 回の元に戻す）"));
  auto* send = new QPushButton(tr("Web プログラムで計算する（送る）…"));
  send->setObjectName(QStringLiteral("energyHouseSend"));
  auto* write = new QPushButton(tr("XML を書き出す…"));
  write->setObjectName(QStringLiteral("energyHouseExport"));
  write->setToolTip(tr("送らずに、同じ XML をファイルに保存します（住宅版の Web の「取込」・記録・API が使えない時の道）"));

  auto* sides = new QSplitter(Qt::Horizontal);
  sides->setObjectName(QStringLiteral("energyHouseSides"));
  sides->setChildrenCollapsible(false);
  auto* leftSide = new QWidget;
  auto* rightSide = new QWidget;
  auto* given = new QVBoxLayout(leftSide);
  auto* answers = new QVBoxLayout(rightSide);
  given->setContentsMargins(0, 0, 0, 0);
  answers->setContentsMargins(0, 0, 0, 0);
  sides->addWidget(leftSide);
  sides->addWidget(rightSide);
  sides->setStretchFactor(0, 3);
  sides->setStretchFactor(1, 2);
  sides->setSizes({720, 540});
  layout->addWidget(sides, 1);
  auto* missingLabel = new QLabel(tr("未入力（押すと、入れる所へ）"));
  given->addWidget(missingLabel);
  auto* missing = new QListWidget;
  missing->setObjectName(QStringLiteral("energyHouseMissing"));
  missing->setMaximumHeight(96);
  given->addWidget(missing);

  // docs/lanes/energy6.md §1: what the equipment list gives, all at once
  auto* listBox = new QGroupBox(tr("機器表から"));
  auto* listLayout = new QHBoxLayout(listBox);
  auto* listWords = new QLabel;
  listWords->setObjectName(QStringLiteral("energyHouseCandidates"));
  listWords->setWordWrap(true);
  auto* takeAll = new QPushButton(tr("空いている欄にまとめて入れる"));
  takeAll->setObjectName(QStringLiteral("energyHouseTakeAll"));
  takeAll->setAutoDefault(false);
  takeAll->setToolTip(tr("機器表・平面図の器具から決まる値を、まだ空いている欄に入れます。もう値がある欄は変えません。モデルに入るのは「設備をモデルに入れる」の時です"));
  auto* toList = new QPushButton(tr("設備の機器..."));
  toList->setObjectName(QStringLiteral("energyHouseEquipment"));
  toList->setAutoDefault(false);
  toList->setToolTip(tr("機器表（図面の紙）を直します"));
  listLayout->addWidget(listWords, 1);
  listLayout->addWidget(takeAll);
  listLayout->addWidget(toList);
  given->addWidget(listBox);

  // the fields, one tab per part, as houseFields() gives them
  auto* tabs = new QTabWidget;
  tabs->setObjectName(QStringLiteral("energyHouseTabs"));
  std::map<std::string, int> tabOf;
  std::map<std::string, QFormLayout*> forms;
  std::map<std::string, QWidget*> editors;
  std::map<std::string, HouseHint> hints;
  auto dirty = std::make_shared<bool>(false);
  auto edited = std::make_shared<std::function<void()>>();  // after a value here changed
  const auto touch = [dirty, edited] {
    *dirty = true;
    if (*edited) (*edited)();
  };
  for (const doc::HouseField& f : doc::houseFields()) {
    if (!forms.count(f.section)) {
      auto* scroll = new QScrollArea;
      scroll->setWidgetResizable(true);
      auto* page = new QWidget;
      forms[f.section] = new QFormLayout(page);
      forms[f.section]->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
      forms[f.section]->setRowWrapPolicy(QFormLayout::WrapLongRows);
      scroll->setWidget(page);
      tabOf[f.section] = tabs->addTab(scroll, QString::fromStdString(f.section));
    }
    QWidget* editor = nullptr;
    if (f.kind == "choice") {
      auto* box = new QComboBox;
      box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
      box->setMinimumContentsLength(14);
      box->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
      box->addItem(tr("未入力"), QString());
      for (const auto& [code, label] : f.choices) box->addItem(QString::fromStdString(label), QString::fromStdString(code));
      connect(box, &QComboBox::activated, &dialog, touch);
      editor = box;
    } else if (f.kind == "multi") {
      auto* row = new QWidget;
      auto* h = new QGridLayout(row);  // two beside each other: the row is not wider than the window's left side
      h->setContentsMargins(0, 0, 0, 0);
      h->setVerticalSpacing(2);
      int at = 0;
      for (const auto& [code, label] : f.choices) {
        auto* check = new QCheckBox(QString::fromStdString(label));
        check->setProperty("code", QString::fromStdString(code));
        connect(check, &QCheckBox::toggled, &dialog, touch);
        h->addWidget(check, at / 2, at % 2);
        ++at;
      }
      h->setColumnStretch(2, 1);
      editor = row;
    } else {
      auto* line = new QLineEdit;
      line->setPlaceholderText(QString::fromStdString(f.hint.empty() ? f.unit : f.hint + (f.unit.empty() ? "" : "（" + f.unit + "）")));
      connect(line, &QLineEdit::textEdited, &dialog, touch);
      editor = line;
    }
    editor->setObjectName(QStringLiteral("energyHouse_") + QString::fromStdString(f.key));
    if (!f.hint.empty()) editor->setToolTip(QString::fromStdString(f.hint));
    auto* cell = new QWidget;
    auto* cellLayout = new QVBoxLayout(cell);
    cellLayout->setContentsMargins(0, 0, 0, 0);
    cellLayout->setSpacing(2);
    cellLayout->addWidget(editor);
    HouseHint hint;
    hint.form = forms[f.section];
    hint.cell = cell;
    hint.row = new QWidget;
    auto* hintLayout = new QHBoxLayout(hint.row);
    hintLayout->setContentsMargins(0, 0, 0, 4);
    hint.words = new QLabel;
    hint.words->setObjectName(QStringLiteral("energyHouseHint_") + QString::fromStdString(f.key));
    hint.words->setWordWrap(true);
    hint.take = new QPushButton(tr("入れる"));
    hint.take->setObjectName(QStringLiteral("energyHouseTake_") + QString::fromStdString(f.key));
    hint.take->setAutoDefault(false);
    hintLayout->addWidget(hint.words, 1);
    hintLayout->addWidget(hint.take, 0, Qt::AlignTop);
    hint.row->setVisible(false);
    cellLayout->addWidget(hint.row);
    hints[f.key] = hint;
    forms[f.section]->addRow(QString::fromStdString(f.label + (f.unit.empty() ? "" : "（" + f.unit + "）")), cell);
    editors[f.key] = editor;
  }
  given->addWidget(tabs, 1);

  auto* notes = new QLabel;  // what the XML decides (not a fault)
  notes->setObjectName(QStringLiteral("energyHouseNotes"));
  notes->setWordWrap(true);
  auto* info = new QLabel;  // the floor areas and the envelope's values the XML uses
  info->setObjectName(QStringLiteral("energyHouseInfo"));
  info->setWordWrap(true);

  auto* showXml = new QPushButton(tr("送る XML を見る"));
  showXml->setCheckable(true);
  showXml->setAutoDefault(false);  // lane uiwin5: Enter in a field showed the XML
  auto* xmlText = new QPlainTextEdit;
  xmlText->setObjectName(QStringLiteral("energyHouseXml"));
  xmlText->setReadOnly(true);
  xmlText->setVisible(false);
  connect(showXml, &QPushButton::toggled, xmlText, &QWidget::setVisible);

  auto* resultBox = new QGroupBox(tr("結果（Web プログラム）"));
  auto* resultLayout = new QVBoxLayout(resultBox);
  // docs/lanes/energy6.md §3: 「前回 → 今回」, whether the last is old, which earlier one it is compared with
  auto* change = new QLabel;
  change->setObjectName(QStringLiteral("energyHouseChange"));
  change->setWordWrap(true);
  QFont large = bold;
  large.setPointSizeF(large.pointSizeF() * 1.25);
  change->setFont(large);
  resultLayout->addWidget(change);
  auto* stale = new QLabel;
  stale->setObjectName(QStringLiteral("energyHouseStale"));
  stale->setWordWrap(true);
  resultLayout->addWidget(stale);
  auto* runRow = new QWidget;
  auto* runLayout = new QHBoxLayout(runRow);
  runLayout->setContentsMargins(0, 0, 0, 0);
  auto* runs = new QComboBox;
  runs->setObjectName(QStringLiteral("energyHouseRuns"));
  runs->setToolTip(tr("送った結果は最近の %1 回分が残ります").arg(doc::kHouseRunsKept));
  auto* restore = new QPushButton(tr("設備をこの時に戻す"));
  restore->setObjectName(QStringLiteral("energyHouseRestore"));
  restore->setAutoDefault(false);
  restore->setToolTip(tr("設備の欄だけを、選んだ結果を送った時に戻します（1 回の元に戻す）。外皮と室は今のモデルのままです"));
  runLayout->addWidget(new QLabel(tr("くらべる相手")));
  runLayout->addWidget(runs, 1);
  runLayout->addWidget(restore);
  resultLayout->addWidget(runRow);
  auto* result = new QTableWidget(0, 4);
  result->setObjectName(QStringLiteral("energyHouseResult"));
  result->setHorizontalHeaderLabels({tr("項目"), tr("今回"), tr("前回"), tr("増減")});
  result->setEditTriggers(QAbstractItemView::NoEditTriggers);
  result->horizontalHeader()->setStretchLastSection(true);
  result->verticalHeader()->hide();
  resultLayout->addWidget(result, 3);
  auto* changedLabel = new QLabel(tr("その間に変えた所"));
  resultLayout->addWidget(changedLabel);
  auto* changed = new QListWidget;  // what was changed between the two
  changed->setObjectName(QStringLiteral("energyHouseChanged"));
  changed->setWordWrap(true);
  resultLayout->addWidget(changed, 1);
  auto* resultNote = new QLabel;
  resultNote->setObjectName(QStringLiteral("energyHouseResultNote"));
  resultNote->setWordWrap(true);
  resultLayout->addWidget(resultNote);
  answers->addWidget(resultBox, 1);
  answers->addWidget(info);
  answers->addWidget(notes);
  answers->addWidget(showXml, 0, Qt::AlignLeft);
  answers->addWidget(xmlText, 1);

  auto* credit = new QLabel(QString::fromUtf8(doc::energyWebCredit()) +
                            tr("\n「送る」で、床面積の区分・地域・外皮の値（外皮の Web プログラムの結果）と、ここで選んだ設備の値が、国の研究機関"
                               "（建築研究所）の API のサーバーへ送られます。工事名・住所・人の名前は送りません。送った値の扱いは API の利用規約に"
                               "書かれていません。自動では送りません（1 回ずつ）。"));
  credit->setObjectName(QStringLiteral("energyHouseCredit"));
  credit->setWordWrap(true);
  QFont small = credit->font();
  small.setPointSizeF(small.pointSizeF() * 0.9);
  credit->setFont(small);
  layout->addWidget(credit);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
  // Lane uilayout1 (案 5): what the window does at the right of its foot, the other things at the left.
  for (auto* b : {write, send, apply}) buttons->addButton(b, QDialogButtonBox::ActionRole);
  markOther(write), markOther(send), markMain(apply);
  apply->setDefault(true);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  layout->addWidget(buttons);

  // docs/lanes/energy6.md §1: the candidates against what the editors say now (kept or not yet)
  auto candidates = std::make_shared<doc::HouseCandidates>();
  const auto showHints = [candidates, hints, editors, listWords, takeAll] {
    std::map<std::string, std::string> chosen;  // §2: what is chosen asks for only some of the fields
    for (const auto& [key, editor] : editors)
      if (const std::string v = editorValue(editor); !v.empty()) chosen[key] = v;
    for (const auto& [key, hint] : hints) {
      const bool asked = doc::houseFieldApplies(key, chosen);
      if (hint.form->isRowVisible(hint.cell) != asked) hint.form->setRowVisible(hint.cell, asked);
    }
    int fresh = 0, differs = 0;
    for (const auto& [key, hint] : hints) {
      const std::string now = editorValue(editors.at(key));
      const doc::HouseCandidate* c = candidates->of(key);
      const doc::HouseField* f = doc::houseField(key);
      const bool number = f && f->kind == "number";
      const bool same = c && (now == c->value || (number && !now.empty() && QString::fromStdString(now).toDouble() == QString::fromStdString(c->value).toDouble()));
      if (c && !same) {
        if (now.empty()) ++fresh;
        else if (doc::houseFieldApplies(key, chosen)) ++differs;
        hint.words->setText((now.empty() ? tr("機器表から：%1　― %2%3") : tr("! 違います。機器表から：%1　― %2%3"))
                                .arg(QString::fromStdString(c->text), QString::fromStdString(c->source),
                                     c->why.empty() ? QString() : tr("。%1").arg(QString::fromStdString(c->why))));
        showMeaning(hint.words, now.empty() ? Meaning::Guide : Meaning::Attention);
        hint.take->setVisible(true);
        hint.row->setVisible(true);
        continue;
      }
      const auto open = std::find_if(candidates->open.begin(), candidates->open.end(), [&](const doc::HouseOpenPoint& o) { return o.field == key; });
      const bool say = !c && now.empty() && open != candidates->open.end();
      if (say) {
        hint.words->setText(tr("機器表からは決まりません。分かれば決まる事：%1%2")
                                .arg(QString::fromStdString(open->words),
                                     open->source.empty() ? QString() : tr("（%1）").arg(QString::fromStdString(open->source))));
        showMeaning(hint.words, Meaning::Aside);
        hint.take->setVisible(false);
      }
      hint.row->setVisible(say);
    }
    QString text;
    if (candidates->candidates.empty()) text = tr("機器表・平面図の器具から決まる値はまだありません。欄の下に、何が分かれば決まるかが出ます。");
    else if (fresh == 0 && differs == 0) text = tr("機器表から決まる %1 件は、欄と同じです。").arg(candidates->candidates.size());
    else {
      if (fresh > 0) text = tr("空いている欄に入る値が %1 件あります（欄の下に出どころ）。").arg(fresh);
      if (differs > 0) text += tr("欄と機器表で違う値が %1 件あります。どちらかを直します。").arg(differs);
    }
    if (!candidates->lacks.empty()) {
      text += tr("\n機器表に足りない物：");
      for (std::size_t i = 0; i < candidates->lacks.size(); ++i)
        text += (i ? QStringLiteral("／") : QString()) + QString::fromStdString(candidates->lacks[i].words);
    }
    listWords->setText(text);
    takeAll->setEnabled(fresh > 0);
  };
  *edited = showHints;
  for (const auto& [key, hint] : hints)
    connect(hint.take, &QPushButton::clicked, &dialog, [candidates, editors, touch, key = key] {
      if (const doc::HouseCandidate* c = candidates->of(key)) {
        setEditorValue(editors.at(key), c->value);
        touch();
      }
    });
  connect(takeAll, &QPushButton::clicked, &dialog, [this, candidates, editors, touch] {
    int count = 0;
    for (const doc::HouseCandidate& c : candidates->candidates)
      if (const auto it = editors.find(c.field); it != editors.end() && editorValue(it->second).empty()) {
        setEditorValue(it->second, c.value);
        ++count;
      }
    touch();
    setStatus(tr("機器表から %1 件を欄に入れました。「設備をモデルに入れる」で決まります").arg(count));
  });

  // the model's values into the editors
  const auto load = [this, editors, dirty] {
    const auto spec = doc::energyHouseSpec(modeler_.document());
    for (const auto& [key, editor] : editors) {
      const auto it = spec.find(key);
      setEditorValue(editor, it == spec.end() ? std::string() : it->second);
    }
    *dirty = false;
  };
  // the editors' values into the model (one undo step); false when refused
  const auto store = [this, editors, dirty, &dialog]() -> bool {
    if (!*dirty) return true;
    std::map<std::string, std::string> items;
    for (const auto& [key, editor] : editors) items[key] = editorValue(editor);
    const auto before = doc::energyHouseSpec(modeler_.document());
    bool changed = false;
    for (const auto& [key, value] : items) {
      const auto it = before.find(key);
      if (value != (it == before.end() ? std::string() : it->second)) changed = true;
    }
    if (!changed) {
      *dirty = false;
      return true;
    }
    if (const Status s = doc::setEnergyHouseSpec(modeler_, items); !s) {
      QMessageBox::warning(&dialog, tr("一次エネの設備"), QString::fromStdString(s.message()));
      return false;
    }
    *dirty = false;
    refreshPanels();
    return true;
  };
  auto missingFields = std::make_shared<std::vector<std::string>>();
  // docs/lanes/energy6.md §3: the last result, beside the earlier one chosen
  const auto showResult = [this, change, stale, runs, runRow, restore, result, changed, changedLabel] {
    const std::vector<doc::HouseRun> all = doc::houseRuns(modeler_.document());
    const auto choice = static_cast<std::size_t>(std::max(0, runs->currentData().toInt()));
    const bool compared = !all.empty() && choice > 0 && choice < all.size();
    const doc::HouseComparison c = compared ? doc::compareHouseRuns(all[choice], all.front()) : doc::HouseComparison{};
    const auto words = [](const std::string& s) { return s.empty() ? QStringLiteral("―") : QString::fromStdString(s); };
    change->setText(compared ? QString::fromStdString(c.line) : all.empty() ? QString() : tr("BEI %1").arg(words(all.front().value("BEI_gn_du"))));
    change->setVisible(!all.empty());
    runRow->setVisible(!all.empty());
    result->setVisible(!all.empty());
    restore->setEnabled(choice < all.size() && all[choice].spec.has_value());
    const QString old = QString::fromStdString(doc::staleHouseResult(modeler_.document()));
    stale->setText(old);
    stale->setVisible(!old.isEmpty());
    showMeaning(stale, Meaning::Attention);
    result->setRowCount(0);
    result->setColumnHidden(2, !compared);
    result->setColumnHidden(3, !compared);
    const auto add = [&](const QString& label, const QString& now, const QString& before, const QString& by, bool lower, bool plain) {
      const int row = result->rowCount();
      result->insertRow(row);
      const QStringList cells{label, now, before, by};
      for (int i = 0; i < cells.size(); ++i) result->setItem(row, i, new QTableWidgetItem(cells[i]));
      if (!plain && (by.startsWith(QLatin1Char('+')) || by.startsWith(QLatin1Char('-'))))
        showMeaning(result->item(row, 3), (by.startsWith(QLatin1Char('-')) == lower) ? Meaning::Good : Meaning::Attention);
    };
    const auto withUnit = [&](const std::string& v, const std::string& unit) {
      return words(v) + (v.empty() || unit.empty() ? QString() : QStringLiteral(" ") + QString::fromStdString(unit));
    };
    if (compared) {
      for (const doc::HouseChange& h : c.results)  // less is better; a deduction: more is; the standard: neither
        add(QString::fromStdString(h.label), withUnit(h.after, h.unit), withUnit(h.before, h.unit), QString::fromStdString(h.change),
            h.key.rfind("E_S_", 0) != 0, h.key == "E_ST_gn_du_GJ_WO");
    } else if (!all.empty()) {
      for (const doc::HouseResultLine& l : doc::houseResultLines())
        if (const std::string v = all.front().value(l.key); !v.empty()) add(QString::fromStdString(l.label), withUnit(v, l.unit), {}, {}, true, true);
    }
    result->resizeColumnsToContents();
    changed->clear();
    changed->setVisible(compared);
    changedLabel->setVisible(compared);
    if (!compared) return;
    for (const auto* list : {&c.fields, &c.conditions})
      for (const doc::HouseChange& h : *list)
        changed->addItem(tr("%1：%2 → %3").arg(QString::fromStdString(h.label), h.before.empty() ? tr("（空）") : QString::fromStdString(h.before),
                                               h.after.empty() ? tr("（空）") : QString::fromStdString(h.after)));
    if (changed->count() == 0 && c.notes.empty()) changed->addItem(tr("変えた欄はありません"));
    for (const std::string& n : c.notes) changed->addItem(tr("注：") + QString::fromStdString(n));
  };
  const auto fillRuns = [this, runs] {  // the earlier one stays chosen while it is there; else the one before the last
    const std::vector<doc::HouseRun> all = doc::houseRuns(modeler_.document());
    const QString chosen = runs->currentData(Qt::UserRole + 1).toString();
    const QSignalBlocker block(runs);
    runs->clear();
    for (std::size_t i = 0; i < all.size(); ++i) {
      const QString at = QString::fromStdString(all[i].sentAt).left(16).replace(QLatin1Char('T'), QLatin1Char(' '));
      runs->addItem(tr("%1%2　BEI %3").arg(i == 0 ? tr("今回（最後に送った結果）") : i == 1 ? tr("前回 ") : QString(), at,
                                           QString::fromStdString(all[i].value("BEI_gn_du"))),
                    static_cast<int>(i));
      runs->setItemData(static_cast<int>(i), QString::fromStdString(all[i].sentAt), Qt::UserRole + 1);
    }
    const int at = chosen.isEmpty() ? -1 : runs->findData(chosen, Qt::UserRole + 1);
    runs->setCurrentIndex(at > 0 ? at : all.size() > 1 ? 1 : all.empty() ? -1 : 0);
  };
  connect(runs, &QComboBox::activated, &dialog, showResult);
  const auto refresh = [this, summary, send, missingLabel, missing, missingFields, notes, info, xmlText, resultNote, fillRuns, showResult,
                        candidates, showHints] {
    const doc::Document& document = modeler_.document();
    const doc::HouseXml xml = doc::energyHouseXml(document);
    *candidates = doc::houseCandidates(document);
    showHints();
    summary->setText(xml.complete() ? tr("送れます。送る前に、送る値と送り先を確かめる窓が出ます。")
                                    : tr("未入力 %1 件：このままでは送れません（XML の書き出しはできます）。").arg(xml.missing.size()));
    send->setEnabled(xml.complete());
    missing->clear();
    missingFields->clear();
    for (const doc::HouseMissing& m : xml.missing) {
      auto* item = new QListWidgetItem(QString::fromStdString(m.words));
      showMeaning(item, Meaning::Attention);
      missing->addItem(item);
      missingFields->push_back(m.field.empty() ? m.words : m.field);
    }
    missingLabel->setVisible(!xml.missing.empty());
    missing->setVisible(!xml.missing.empty());
    QString noteText;
    for (const std::string& n : xml.notes)
      noteText += (noteText.isEmpty() ? QString() : QStringLiteral("\n")) + tr("注：") + QString::fromStdString(n);
    notes->setText(noteText);
    const doc::EnvelopeInputs in = doc::envelopeInputs(document);
    const auto envelope = doc::energyWebRecord(document);
    info->setText(tr("床面積（室の種類から）：主たる居室 %1 m²・その他の居室 %2 m²・合計 %3 m²　／　外皮（外皮の Web プログラムの結果）：%4")
                      .arg(in.floors.mainM2, 0, 'f', 2)
                      .arg(in.floors.otherM2, 0, 'f', 2)
                      .arg(in.floors.totalM2, 0, 'f', 2)
                      .arg(doc::energyHouseSpec(document).count("envelope.method") &&
                                   doc::energyHouseSpec(document).at("envelope.method") != "Real"
                               ? tr("仕様基準・誘導仕様基準により評価（外皮の値は送らない）")
                           : envelope ? QString::fromStdString(doc::energyWebResultLine(*envelope))
                                      : tr("まだ無い（先に外皮を送る）")));
    xmlText->setPlainText(QString::fromStdString(xml.house));
    const auto record = doc::houseWebRecord(document);
    fillRuns();
    showResult();
    resultNote->setText(!record ? tr("まだ送っていません。結果は計画概要（省エネ計算の結果・一次エネ）と申請図の工程 9 に残ります。")
                                : QString::fromStdString(doc::houseWebResultLine(*record)) +
                                      (record->hash == xml.hash ? tr("\n今のモデルと設備の値で送った結果です。") : QString()));
  };
  // Lane blankwalk5: a field filled in stayed in the list and in the count until 「設備をモデルに入れる」: one could not see what was left.
  const auto tellMissing = [missing, missingFields, editors, summary] {
    int left = 0, filled = 0;
    for (int i = 0; i < missing->count() && i < static_cast<int>(missingFields->size()); ++i) {
      const auto it = editors.find((*missingFields)[static_cast<std::size_t>(i)]);
      const bool given = it != editors.end() && !editorValue(it->second).empty();
      missing->item(i)->setHidden(given);
      ++(given ? filled : left);
    }
    if (filled == 0) return;
    summary->setText(left > 0 ? tr("未入力 残り %1 件（欄に入れた %2 件は「設備をモデルに入れる」で決まります）。").arg(left).arg(filled)
                              : tr("今出ている欄は埋まりました（%1 件）。「設備をモデルに入れる」を押すと決まり、選んだ機器で要る欄が増えた時は、続けてここに出ます。").arg(filled));
  };
  *edited = [showHints, tellMissing] {
    showHints();
    tellMissing();
  };
  connect(restore, &QPushButton::clicked, &dialog, [this, runs, store, load, refresh, &dialog] {
    if (!store()) return;  // what was being chosen is a step of its own: 元に戻す gives it back
    std::string words;
    if (const Status s = doc::restoreHouseRun(modeler_, static_cast<std::size_t>(std::max(0, runs->currentData().toInt())), &words); !s) {
      QMessageBox::information(&dialog, tr("一次エネの設備"), QString::fromStdString(s.message()));
      return;
    }
    load();
    refresh();
    refreshPanels();
    setStatus(QString::fromStdString(words));
  });
  load();
  refresh();

  // a missing row: to its field (its tab, focused), or to the screen that gives it
  const auto goTo = [this, tabs, tabOf, editors, &dialog](const std::string& target) {
    if (const auto it = editors.find(target); it != editors.end()) {
      if (const doc::HouseField* f = doc::houseField(target)) tabs->setCurrentIndex(tabOf.at(f->section));
      it->second->setFocus();
      return;
    }
    if (target.find("外皮") != std::string::npos) {
      dialog.done(0);
      QTimer::singleShot(0, this, [this] { showEnergyWebDialog(); });
    } else if (target.find("床面積") != std::string::npos) {
      dialog.done(0);
      QTimer::singleShot(0, this, [this] { showScheduleTab(18); });
    } else if (target.find("地域") != std::string::npos) {
      dialog.done(0);
      QTimer::singleShot(0, this, [this] { showEnergyRouteDialog(); });
    }
  };
  // Lane blankwalk5: one click goes to a field of this window; another window only by a double click.
  connect(missing, &QListWidget::itemClicked, &dialog, [missing, missingFields, editors, goTo](QListWidgetItem* item) {
    const int row = missing->row(item);
    if (row >= 0 && row < static_cast<int>(missingFields->size()) && editors.count((*missingFields)[static_cast<std::size_t>(row)]))
      goTo((*missingFields)[static_cast<std::size_t>(row)]);
  });
  connect(missing, &QListWidget::itemDoubleClicked, &dialog, [missing, missingFields, goTo](QListWidgetItem* item) {
    const int row = missing->row(item);
    if (row >= 0 && row < static_cast<int>(missingFields->size()) && !(*missingFields)[static_cast<std::size_t>(row)].empty())
      goTo((*missingFields)[static_cast<std::size_t>(row)]);
  });
  if (!focusField.isEmpty()) QTimer::singleShot(0, &dialog, [goTo, focusField] { goTo(focusField.toStdString()); });

  connect(toList, &QPushButton::clicked, &dialog, [this, &dialog, store] {
    if (!store()) return;
    dialog.done(0);
    QTimer::singleShot(0, this, [this] { showEquipmentDialog(); });
  });
  connect(apply, &QPushButton::clicked, &dialog, [this, store, refresh] {
    if (store()) {
      refresh();
      setStatus(tr("一次エネの設備を入れました"));
    }
  });
  connect(write, &QPushButton::clicked, &dialog, [this, &dialog, store, refresh] {
    if (!store()) return;
    refresh();
    writeHouseXml(&dialog);
  });
  connect(send, &QPushButton::clicked, &dialog, [this, &dialog, store, refresh, write] {
    if (!store()) return;
    refresh();
    const doc::HouseXml xml = doc::energyHouseXml(modeler_.document());
    if (!xml.complete()) return;
    QMessageBox ask(QMessageBox::Question, tr("Web プログラムへ送る"),
                    tr("次の値を国の Web プログラム（API）へ送ります。よいですか？\n\n送り先：%1\n送る物：床面積の区分・地域・外皮の値（外皮の Web "
                       "プログラムの結果）・暖冷房・換気・給湯・照明・太陽光・太陽熱・コージェネレーションの選択。名前は「住宅」だけ（工事名・住所・人の名前は送らない）\n\n%2")
                        .arg(energyHouseUrl())
                        .arg(QString::fromUtf8(doc::energyWebCredit())),
                    QMessageBox::NoButton, &dialog);
    ask.setObjectName(QStringLiteral("energyHouseConfirm"));
    ask.setDetailedText(QString::fromStdString(xml.house));
    QPushButton* go = ask.addButton(tr("送る"), QMessageBox::AcceptRole);
    QPushButton* stop = ask.addButton(tr("やめる"), QMessageBox::RejectRole);
    ask.setDefaultButton(stop);
    ask.exec();
    if (ask.clickedButton() != go) return;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    setStatus(tr("Web プログラムへ送っています…（答えを待っています）"));
    const HouseWebSend done = sendHouseXmlNow();
    QApplication::restoreOverrideCursor();
    refresh();
    if (done.result.ok && done.message.empty()) {
      const std::vector<doc::HouseRun> all = doc::houseRuns(modeler_.document());
      if (const std::string line = all.size() > 1 ? doc::compareHouseRuns(all[1], all[0]).line : std::string(); !line.empty()) {
        setStatus(tr("Web プログラムの結果：%1。計画概要・工程 9 に残しました").arg(QString::fromStdString(line)));
        return;
      }
      setStatus(tr("Web プログラムの結果を受け取りました：BEI %1（%2）。計画概要・工程 9 に残しました")
                    .arg(QString::fromStdString(done.result.text("BEI_gn_du")), QString::fromStdString(done.result.text("STATUS_gn_p"))));
      return;
    }
    QMessageBox error(QMessageBox::Warning, tr("Web プログラムへ送る"), QString::fromStdString(done.message), QMessageBox::NoButton, &dialog);
    error.setObjectName(QStringLiteral("energyHouseError"));
    QPushButton* toFile = error.addButton(tr("XML を書き出す…"), QMessageBox::ActionRole);
    error.addButton(tr("閉じる"), QMessageBox::RejectRole);
    error.exec();
    setStatus(tr("Web プログラムで計算できませんでした（XML の書き出しの道があります）"));
    if (error.clickedButton() == toFile) write->click();
  });
  connect(&dialog, &QDialog::finished, &dialog, [store, dirty](int) {
    if (*dirty) store();  // what was chosen is kept on closing too
  });
  dialog.exec();
}

}  // namespace sbr::app
