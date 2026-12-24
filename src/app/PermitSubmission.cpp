#include "NumberFields.h"  // lane persona1b (G-06)
#include "PermitSubmission.h"
#include "PermitApplicationArea.h"
#include "PermitForms.h"

#include "sbr/doc/DistrictPlan.h"  // lane district2
#include "sbr/doc/Region.h"
#include "sbr/doc/PermitIntake.h"
#include "sbr/doc/IntakeSheets.h"

#include <functional>
#include <optional>
#include <utility>
#include "sbr/doc/Schedules.h"

#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QDir>
#include <QFileDialog>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QSaveFile>
#include <QRegularExpression>
#include <QLocale>
#include <QScopeGuard>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>

namespace sbr::app {
namespace {

QString tr(const char* text) { return QApplication::translate("PermitSubmission", text); }

struct Requirement {
  QString name;
  QString files;
  QString drawings;
  QString notes;
  bool conditional = false;
  bool feeWorksheet = false;
};

QList<Requirement> requirements() {
  return {
    {tr("確認申請書"), QStringLiteral("確認申請書"), {}, tr("Word様式の第二号様式")},
    {tr("建築計画概要書"), QStringLiteral("建築計画概要書"), {}, tr("Word様式の第三号様式")},
    {tr("意匠・設備受付チェックシート"), QStringLiteral("(意匠.*設備|設備.*意匠).*チェック"), {},
     tr("市の書式（三号物件以外）")},
    {tr("構造受付チェックシート"), QStringLiteral("構造.*チェック"), {}, tr("市の書式。構造の申請ルートを確認")},
    {tr("確認申請手数料算定表"), QStringLiteral("手数料.*算定"), {},
     tr("確認申請書 第三面11欄イの申請部分と照合。金額・加算は市の手数料表で確認"), false, true},
    {tr("建築協定等手続状況届出書"), QStringLiteral("建築協定.*(届出|手続)"), {}, tr("市の書式。協定等の該当状況を記入")},
    {tr("図面一式"), QStringLiteral("図面一式|確認申請図"), {}, tr("一式のファイル候補。個別図の有無は内容と照合")},
    {tr("付近見取図"), QStringLiteral("付近見取図"), QStringLiteral("付近見取図"), tr("地図・敷地の位置を確認")},
    {tr("配置図"), QStringLiteral("配置図"), QStringLiteral("^配置図"), tr("道路・境界・地盤面を確認")},
    {tr("各階平面図"), QStringLiteral("平面図"), QStringLiteral("平面図$"), tr("申請する各階がそろっているか確認")},
    {tr("立面図"), QStringLiteral("立面図"), QStringLiteral("立面図$"), tr("高さ・地盤を各面で照合")},
    {tr("断面図"), QStringLiteral("断面図"), QStringLiteral("断面図$"), tr("高さ・地盤・道路を各図と照合")},
    {tr("求積図"), QStringLiteral("求積図|面積計算"), QStringLiteral("求積図"), tr("敷地・建築面積・各階の床面積を確認")},
    {tr("構造図・構造計算書"), QStringLiteral("伏図|軸組図|接合部|耐力壁|構造計算|壁量"), QStringLiteral("耐力壁配置図|壁量"), tr("申請ルートに応じて必要図書を確認")},
    {tr("使用建築材料・機械換気の図書"), QStringLiteral("使用建築材料|機械換気|換気設備"), QStringLiteral("換気|仕上げ"),
     tr("市の書式、仕上げ・換気設備の図書を確認")},
    {tr("省エネの根拠図書・適判書類"), QStringLiteral("省エネ|断熱|設計内容説明|適合判定"), QStringLiteral("省エネ|断熱"),
     tr("仕様基準・性能基準、適判の要否を確認"), true},
    {tr("適判・消防・その他の添付書類"), QStringLiteral("適合性判定|消防同意|許可|認定|委任状"), {},
     tr("構造適判、消防同意、委任状、許可・認定などは案件に応じて確認"), true},
  };
}

// Lane smallfix7: the 新3号 documents not to attach (doc::attachmentExemption) on their own tab.
void fillExemption(QLabel* summary, QTableWidget* table, const doc::AttachmentExemption& e) {
  QStringList lines;
  lines << QObject::tr("【%1】%2").arg(QString::fromStdString(e.state), QString::fromStdString(e.summary));
  lines << QObject::tr("建物の区分：%1　モデル：%2")
               .arg(e.buildingClass.input.empty() ? QObject::tr("未入力")
                                                  : QString::fromStdString(doc::projectOutlineText("building_class", e.buildingClass.input)),
                    QString::fromStdString(e.buildingClass.modelBasis));
  lines << QObject::tr("建築士の設計：%1%2")
               .arg(e.architect.empty() ? QObject::tr("未入力")
                                        : QString::fromStdString(doc::projectOutlineText("architect_designed", e.architect)),
                    e.rule.empty() ? QString() : QObject::tr("　適用する号：%1").arg(QString::fromStdString(e.rule)));
  for (const auto& r : e.reasons) lines << QObject::tr("・%1").arg(QString::fromStdString(r));
  if (!e.notShown.empty()) {
    QStringList items;
    for (const auto& s : e.notShown) items << QString::fromStdString(s);
    lines << QObject::tr("各階平面図に明示を要しない事項：%1").arg(items.join(QObject::tr("・")));
  }
  summary->setText(lines.join(QLatin1Char('\n')));
  summary->setToolTip(QString::fromStdString(e.citation));
  table->setRowCount(static_cast<int>(e.documents.size()));
  for (int i = 0; i < static_cast<int>(e.documents.size()); ++i) {
    const auto& d = e.documents[static_cast<std::size_t>(i)];
    QStringList sheets;
    for (const auto& s : d.sheets) sheets << QString::fromStdString(s);
    const QString values[] = {QString::fromStdString(d.kind), QString::fromStdString(d.state), sheets.join(QObject::tr("・")),
                              QString::fromStdString(d.basis)};
    const QColor back = d.state == "添付不要" ? QColor(210, 240, 210) : d.state == "一部添付不要" ? QColor(235, 245, 210) : QColor();
    for (int c = 0; c < 4; ++c) {
      auto* cell = new QTableWidgetItem(values[c]);
      cell->setToolTip(values[c]);
      if (back.isValid()) cell->setBackground(back);
      table->setItem(i, c, cell);
    }
  }
}

}  // namespace

void showPermitSubmissionReview(const doc::Document& document, const doc::DrawingSetSpec& spec, QWidget* parent,
                                const std::function<void(const std::string&, const std::string&)>& open,
                                bool focusSheets) {
  QDialog dialog(parent);
  std::optional<std::pair<std::string, std::string>> openAfter;  // A5-3: a row's screen, opened after the dialog
  // Lane smallfix8 (smallfix7 §6 の 4): the tab the review was on when it closed to open another screen; coming back
  // (focusSheets), that tab is shown again (before, always the forms' tab, even from 「添付を要しない図書」's button).
  static QString returnTab;
  // docs/391: the site's region's forms and pages (region data); none: the rows are 未確認.
  const doc::Region* region = doc::regionOf(document);
  const QString regionName = region ? QString::fromStdString(region->name) : QString();
  // Lane wording2 (U-07・U-14): the title begins with the menu's name.
  dialog.setWindowTitle(region ? tr("提出図書を照合（%1の確認申請）").arg(regionName) : tr("提出図書を照合（地域データ無し）"));
  dialog.resize(1050, 640);
  auto* layout = new QVBoxLayout(&dialog);
  auto* intro = new QLabel(
      region ? tr("%1に直接申請する木造2階建ての新築戸建てを基準に、モデルの図面と提出フォルダを照合します。"
                  "ファイル名や図面名が合ったものは候補として表示します。提出前に内容と適用条件を確認します。").arg(regionName)
             : tr("敷地の地域のデータがありません（地名地番を入れるか、計画概要の「地域のデータ」で選びます）。地域の受付書式・"
                  "手数料は照合していません（未確認）。モデルの図面と提出フォルダの照合だけを表示します。"));
  intro->setObjectName(QStringLiteral("permitSubmissionIntro"));
  intro->setWordWrap(true);
  layout->addWidget(intro);
  QStringList linkTexts;
  const auto link = [&](const std::string& url, const QString& text) {
    if (!url.empty()) linkTexts << tr("<a href=\"%1\">%2</a>").arg(QString::fromStdString(url), text.toHtmlEscaped());
  };
  if (region) {
    link(region->intakeFormsSource.url, tr("%1の受付書式").arg(regionName));
    for (const auto& page : region->links) link(page.url, QString::fromStdString(page.title));
    if (doc::districtStatus(document) == "inside")  // lane district2: the district's procedures (URLs only)
      for (const auto& [key, page] : region->districtProcedures)
        if (key == "notification" || key == "greening" || key == "design") link(page.url, QString::fromStdString(page.title));
    link(region->feeSource.url, tr("手数料表"));
  }
  auto* links = new QLabel(linkTexts.join(QStringLiteral("　")));
  links->setObjectName(QStringLiteral("permitSubmissionLinks"));
  links->setTextInteractionFlags(Qt::TextBrowserInteraction);
  links->setOpenExternalLinks(true);
  layout->addWidget(links);
  auto* feeScope = new QCheckBox(tr("手数料確認用に、単一棟の新築の申請部分に全床面積を含める"));
  feeScope->setObjectName(QStringLiteral("permitSubmissionFeeScope"));
  layout->addWidget(feeScope);
  // docs/394 (A5-4): the inspections' fees after the confirmation, and a change of plan's fee from its areas.
  auto* feeDetail = new QLabel;
  feeDetail->setObjectName(QStringLiteral("permitSubmissionFeeDetail"));
  feeDetail->setWordWrap(true);
  layout->addWidget(feeDetail);
  auto* changeRow = new QHBoxLayout;
  auto* changeArea = new NumberSpinBox(NumberSpinBox::Kind::Plain);
  auto* changeAdded = new NumberSpinBox(NumberSpinBox::Kind::Plain);
  changeArea->setObjectName(QStringLiteral("permitSubmissionChangeArea"));
  changeAdded->setObjectName(QStringLiteral("permitSubmissionChangeAdded"));
  for (auto* spin : {changeArea, changeAdded}) {
    spin->setRange(0, 1e6);
    spin->setDecimals(2);
    spin->setSuffix(tr(" ㎡"));
  }
  changeArea->setToolTip(tr("計画の変更で変わる部分の床面積（増えない部分）。手数料はこの面積×0.5（横浜市手数料条例 第134号）"));
  changeAdded->setToolTip(tr("計画の変更で増える部分の床面積（0.5を乗じない）"));
  auto* changeFee = new QLabel;
  changeFee->setObjectName(QStringLiteral("permitSubmissionChangeFee"));
  changeRow->addWidget(new QLabel(tr("計画の変更の確認申請：変更する部分")));
  changeRow->addWidget(changeArea);
  changeRow->addWidget(new QLabel(tr("増える部分")));
  changeRow->addWidget(changeAdded);
  changeRow->addWidget(changeFee, 1);
  layout->addLayout(changeRow);
  const auto refreshChange = [&document, changeArea, changeAdded, changeFee] {
    if (changeArea->value() + changeAdded->value() <= 0) {
      changeFee->setText(QObject::tr("（面積を入れると手数料を出します）"));
      return;
    }
    const auto line = doc::changeOfPlanFee(document, changeArea->value(), changeAdded->value());
    changeFee->setText(line ? QObject::tr("→ %1　%2円").arg(QString::fromStdString(line->bracket),
                                                         QLocale(QLocale::Japanese).toString(line->fee))
                            : QObject::tr("→ 敷地の地域の手数料のデータがありません（未確認）"));
    changeFee->setToolTip(line ? QString::fromStdString(line->basis) : QString());
  };
  QObject::connect(changeArea, qOverload<double>(&QDoubleSpinBox::valueChanged), &dialog, refreshChange);
  QObject::connect(changeAdded, qOverload<double>(&QDoubleSpinBox::valueChanged), &dialog, refreshChange);
  refreshChange();
  auto* table = new QTableWidget(0, 4);
  table->setObjectName(QStringLiteral("permitSubmissionTable"));
  table->setHorizontalHeaderLabels({tr("図書"), tr("モデル／図面一式"), tr("提出フォルダ"), tr("確認事項")});
  table->setEditTriggers(QAbstractItemView::NoEditTriggers);
  table->setSelectionBehavior(QAbstractItemView::SelectRows);
  table->setAlternatingRowColors(true);
  table->verticalHeader()->hide();
  table->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
  table->horizontalHeader()->setStretchLastSection(true);
  table->setColumnWidth(0, 240);
  table->setColumnWidth(1, 215);
  table->setColumnWidth(2, 175);
  // docs/286: each 図書の種類 of the intake check sheets against the drawing set.
  auto* intake = new QTableWidget(0, 5);
  intake->setObjectName(QStringLiteral("permitIntakeTable"));
  intake->setHorizontalHeaderLabels({tr("様式・区分"), tr("図書の種類"), tr("要否"), tr("図面一式"), tr("該当図面・確認事項")});
  intake->setEditTriggers(QAbstractItemView::NoEditTriggers);
  intake->setSelectionBehavior(QAbstractItemView::SelectRows);
  intake->setAlternatingRowColors(true);
  intake->verticalHeader()->hide();
  intake->horizontalHeader()->setStretchLastSection(true);
  intake->setColumnWidth(0, 150);
  intake->setColumnWidth(1, 260);
  intake->setColumnWidth(2, 150);
  intake->setColumnWidth(3, 120);
  auto* tabs = new QTabWidget;
  tabs->setObjectName(QStringLiteral("permitSubmissionTabs"));
  tabs->addTab(table, tr("提出図書"));
  tabs->addTab(intake, tr("受付チェックシートの図書の種類"));
  // Lane smallfix7: 新3号・建築士の設計 → the documents not to attach (法第6条の4第1項第3号, 規則第1条の3第5項).
  auto* exemptPage = new QWidget;
  auto* exemptLayout = new QVBoxLayout(exemptPage);
  auto* exemptSummary = new QLabel;
  exemptSummary->setObjectName(QStringLiteral("permitExemptionSummary"));
  exemptSummary->setWordWrap(true);
  exemptSummary->setTextFormat(Qt::PlainText);
  exemptLayout->addWidget(exemptSummary);
  auto* exemptTable = new QTableWidget(0, 4);
  exemptTable->setObjectName(QStringLiteral("permitExemptionTable"));
  exemptTable->setHorizontalHeaderLabels({tr("図書の種類"), tr("扱い"), tr("図面一式"), tr("根拠")});
  exemptTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
  exemptTable->setSelectionBehavior(QAbstractItemView::SelectRows);
  exemptTable->verticalHeader()->hide();
  exemptTable->horizontalHeader()->setStretchLastSection(true);
  exemptTable->setColumnWidth(0, 260);
  exemptTable->setColumnWidth(1, 100);
  exemptTable->setColumnWidth(2, 200);
  exemptLayout->addWidget(exemptTable, 1);
  auto* exemptRow = new QHBoxLayout;
  exemptRow->addStretch(1);
  auto* exemptClass = new QPushButton(tr("建物の区分・建築士の設計を入れる…"));
  exemptClass->setObjectName(QStringLiteral("permitExemptionInput"));
  exemptClass->setToolTip(tr("計画概要の「建物の区分（法第6条第1項）」「建築士の設計」を開きます"));
  exemptRow->addWidget(exemptClass);
  exemptLayout->addLayout(exemptRow);
  tabs->addTab(exemptPage, tr("添付を要しない図書（新3号）"));  // before the forms' tab (kept last)
  fillExemption(exemptSummary, exemptTable, doc::attachmentExemption(document));
  QObject::connect(exemptClass, &QPushButton::clicked, &dialog, [&] {
    if (!open) return;
    openAfter = std::make_pair(std::string("outline"),
                               doc::projectOutline(document).count("building_class") ? std::string("architect_designed")
                                                                                     : std::string("building_class"));
    dialog.accept();
  });
  // A5-3 (docs/lanes/intake.md): the forms' fields filled in from the case, compared with the application form and
  // the drawings; a row opens the screen where its value is put right.
  auto* sheetsPage = new QWidget;
  auto* sheetsLayout = new QVBoxLayout(sheetsPage);
  auto* sheetsSummary = new QLabel;
  sheetsSummary->setObjectName(QStringLiteral("permitIntakeSheetsSummary"));
  sheetsSummary->setWordWrap(true);
  sheetsLayout->addWidget(sheetsSummary);
  auto* sheets = new QTableWidget(0, 6);
  sheets->setObjectName(QStringLiteral("permitIntakeSheetsTable"));
  sheets->setHorizontalHeaderLabels({tr("様式"), tr("欄"), tr("記入する値"), tr("突き合わせ"), tr("状態"), tr("直す所・注")});
  sheets->setEditTriggers(QAbstractItemView::NoEditTriggers);
  sheets->setSelectionBehavior(QAbstractItemView::SelectRows);
  sheets->setSelectionMode(QAbstractItemView::SingleSelection);
  sheets->verticalHeader()->hide();
  sheets->horizontalHeader()->setStretchLastSection(true);
  sheets->setColumnWidth(0, 70);
  sheets->setColumnWidth(1, 230);
  sheets->setColumnWidth(2, 200);
  sheets->setColumnWidth(3, 200);
  sheets->setColumnWidth(4, 70);
  sheetsLayout->addWidget(sheets, 1);
  auto* sheetsOpen = new QPushButton(tr("直す所を開く"));
  sheetsOpen->setObjectName(QStringLiteral("permitIntakeSheetsOpen"));
  sheetsOpen->setEnabled(false);
  auto* sheetsRow = new QHBoxLayout;
  sheetsRow->addStretch(1);
  sheetsRow->addWidget(sheetsOpen);
  sheetsLayout->addLayout(sheetsRow);
  const int sheetsTab = tabs->addTab(sheetsPage, tr("受付票・手数料算定表の記入と突き合わせ"));
  layout->addWidget(tabs);
  auto* folderLabel = new QLabel(tr("提出フォルダ未選択"));
  folderLabel->setTextFormat(Qt::PlainText);
  layout->addWidget(folderLabel);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
  buttons->button(QDialogButtonBox::Close)->setText(tr("閉じる"));
  auto* scan = buttons->addButton(tr("提出フォルダを選ぶ…"), QDialogButtonBox::ActionRole);
  auto* inspect = buttons->addButton(tr("モデルの図面を確認"), QDialogButtonBox::ActionRole);
  scan->setObjectName(QStringLiteral("permitSubmissionFolder"));
  inspect->setObjectName(QStringLiteral("permitSubmissionModel"));
  // docs/287: the drawing list in the form of 様式1-2's 別紙, after the model's drawings are checked.
  // Lane wording2 (U-14): what is written out on the left, the checks and 閉じる at the right (the window's rule).
  auto* listCsv = new QPushButton(tr("図面リストCSV…"));
  listCsv->setObjectName(QStringLiteral("permitSubmissionListCsv"));
  listCsv->setEnabled(false);
  std::string listCsvText;
  // docs/287: 建築協定等手続状況届出書 (第１号様式), first face from the model.
  auto* agreement = new QPushButton(tr("協定等届出書（Word）…"));
  agreement->setObjectName(QStringLiteral("permitSubmissionAgreement"));
  inspect->setDefault(true);
  auto* buttonRow = new QHBoxLayout;
  buttonRow->addWidget(listCsv);
  buttonRow->addWidget(agreement);
  buttonRow->addStretch(1);
  buttonRow->addWidget(buttons);
  layout->addLayout(buttonRow);

  auto items = requirements();
  // Lane district2: the district's papers (届出書・緑化率の適合証明・形態意匠の認定) when the site is inside and asks for them.
  for (const auto& s : doc::districtSubmissions(document))
    items.push_back({QString::fromStdString(s.name), QString::fromStdString(s.files), QString::fromStdString(s.drawings),
                     QString::fromStdString(s.notes) + (s.url.empty() ? QString() : QStringLiteral(" ") + QString::fromStdString(s.url)), true});
  const auto openedAt = document.sequence();
  table->setRowCount(items.size());
  QString folder, feeArea, feeYen, feeNote;
  bool feeNoRegion = false;  // docs/390: the site's region has no fee data (地域データ無し（未確認）)
  const auto isNewBuilding = [&] {
    const auto outline = doc::projectOutline(document);
    const auto kind = outline.find("work_kind");
    return kind != outline.end() && kind->second == "new";
  };
  feeScope->setEnabled(isNewBuilding());
  QStringList files, drawings;
  bool checkedModel = false;
  QString drawingError;
  const auto matches = [](const QStringList& list, const QString& pattern) {
    if (pattern.isEmpty()) return QStringList{};
    return list.filter(QRegularExpression(pattern));
  };
  const auto refresh = [&] {
    for (int i = 0; i < items.size(); ++i) {
      const auto& item = items[i];
      const auto matchingFiles = matches(files, item.files);
      const auto matchingDrawings = matches(drawings, item.drawings);
      QString model = tr("未照合");
      if (item.drawings.isEmpty()) model = tr("提出ファイルで確認");
      else if (checkedModel)
        model = !drawingError.isEmpty() ? tr("図面一式を確認できません") :
                matchingDrawings.isEmpty() ? tr("該当図面なし") : tr("%1枚の候補").arg(matchingDrawings.size());
      if (item.feeWorksheet) model = !feeScope->isEnabled() ? tr("工事種別・申請部分を確認")
          : !feeScope->isChecked() ? tr("単一棟の申請範囲を確認")
          : feeArea.isEmpty() ? tr("床面積の根拠を確認")
                             : feeNoRegion ? tr("申請部分 %1・手数料は地域データ無し（未確認）").arg(feeArea)
                             : feeYen.isEmpty() ? tr("申請部分 %1（候補）").arg(feeArea)
                                                : tr("申請部分 %1・手数料 %2円（候補）").arg(feeArea, feeYen);
      QString delivery = folder.isEmpty() ? tr("未照合") :
                         matchingFiles.isEmpty() ? (item.conditional ? tr("該当時に確認") : tr("候補ファイルなし"))
                                                 : tr("%1件の候補").arg(matchingFiles.size());
      const QString values[] = {item.name, model, delivery, item.notes};
      const QString hints[] = {item.name, item.feeWorksheet && !feeNote.isEmpty() ? feeNote
                               : matchingDrawings.isEmpty() ? drawingError : matchingDrawings.join('\n'),
                               matchingFiles.join('\n'), item.notes};
      for (int c = 0; c < 4; ++c) {
        auto* cell = new QTableWidgetItem(values[c]);
        cell->setToolTip(hints[c].isEmpty() ? values[c] : hints[c]);
        table->setItem(i, c, cell);
      }
    }
  };
  const auto refreshFee = [&] {
    feeScope->setEnabled(isNewBuilding());
    feeArea.clear();
    feeYen.clear();
    feeNote.clear();
    feeNoRegion = false;
    if (feeScope->isEnabled() && feeScope->isChecked()) {
      const auto area = doc::areaTable(document);
      if (hasApplicationFloorArea(area)) feeArea = QString::number(doc::permitTotalFloorArea(document, area), 'f', 2) + QStringLiteral(" ㎡");  // lane codereview3: as the form writes it
      const auto fee = doc::intakeReview(document, nullptr, {}, true).fee;
      if (fee.known && fee.state == "候補") feeYen = QLocale(QLocale::Japanese).toString(fee.fee);
      feeNoRegion = fee.state == "地域データ無し（未確認）";
      if (feeNoRegion)
        feeNote = tr("敷地の地域に手数料のデータがありません。地名地番を入れるか、計画概要の「地域のデータ」で地域を選びます");
      if (fee.known)
        feeNote = tr("%1（%2）。%3").arg(QString::fromStdString(fee.bracket), QString::fromStdString(fee.state),
                                         QString::fromStdString(fee.note));
      // docs/394 (A5-4): the inspections after it.
      QStringList lines;
      for (const auto& l : fee.inspections)
        lines << (l.applies ? tr("%1：%2　%3円").arg(QString::fromStdString(l.item), QString::fromStdString(l.bracket),
                                                    QLocale(QLocale::Japanese).toString(l.fee))
                            : tr("%1：対象外（%2）").arg(QString::fromStdString(l.item), QString::fromStdString(l.basis)));
      feeDetail->setText(lines.join(QLatin1Char('\n')));
    } else {
      feeDetail->clear();
    }
    refresh();
  };
  // A5-3: the filled fields, with the drawing set when it was made ("モデルの図面を確認").
  std::optional<doc::DrawingSet> lastSet;
  std::string lastSetError;
  std::vector<doc::IntakeEntry> entries;
  const auto refreshSheets = [&] {
    const auto filled = doc::intakeSheets(document, lastSet ? &*lastSet : nullptr,
                                          lastSet ? std::string() : (lastSetError.empty() ? std::string("図面一式は「モデルの図面を確認」で照合します")
                                                                                          : lastSetError),
                                          feeScope->isChecked());
    entries = filled.entries;
    sheetsSummary->setText(
        tr("%1。食い違い %2・未記入 %3・要確認 %4。行をダブルクリックするか「直す所を開く」で、その値を入れる画面を開きます。%5")
            .arg(QString::fromStdString(filled.source))
            .arg(filled.mismatches)
            .arg(filled.missing)
            .arg(filled.toCheck)
            .arg(lastSet ? QString() : tr("（図面一式とはまだ照合していません：「モデルの図面を確認」）")));
    sheets->setRowCount(static_cast<int>(entries.size()));
    for (int i = 0; i < static_cast<int>(entries.size()); ++i) {
      const auto& e = entries[static_cast<std::size_t>(i)];
      QString fix = QString::fromStdString(e.fix.label);
      if (!e.note.empty()) fix = (fix.isEmpty() ? QString() : fix + tr("　")) + QString::fromStdString(e.note);
      const QString values[] = {QString::fromStdString(e.form), QString::fromStdString(e.field), QString::fromStdString(e.value),
                                QString::fromStdString(e.against), QString::fromStdString(e.state), fix};
      const QColor back = e.state == "食い違い" ? QColor(255, 205, 205)
                          : e.state == "未記入"  ? QColor(255, 240, 190)
                          : e.state == "要確認"  ? QColor(255, 225, 200)
                                                 : QColor();
      for (int c = 0; c < 6; ++c) {
        auto* cell = new QTableWidgetItem(values[c]);
        QString tip = values[c];
        if (c == 1 && !e.line.empty()) tip += tr("\n様式の本文の行：%1").arg(QString::fromStdString(e.line));
        if (c == 2 && !e.from.empty()) tip += tr("\nどこから：%1").arg(QString::fromStdString(e.from));
        cell->setToolTip(tip);
        if (back.isValid()) cell->setBackground(back);
        sheets->setItem(i, c, cell);
      }
    }
    sheetsOpen->setEnabled(sheets->currentRow() >= 0);
  };
  const auto openRow = [&](int row) {
    if (row < 0 || row >= static_cast<int>(entries.size())) return;
    const auto& fix = entries[static_cast<std::size_t>(row)].fix;
    if (fix.screen == "fee_scope") {
      feeScope->setChecked(true);
      tabs->setCurrentIndex(sheetsTab);
    } else if (fix.screen == "intake_rows") {
      tabs->setCurrentWidget(intake);
    } else if (fix.screen == "drawings") {
      tabs->setCurrentIndex(sheetsTab);
      folderLabel->setText(tr("図面一式の表題欄の設計者は、計画概要の代表設計者から入ります。図面一式を書き出し直します"));
    } else if (!fix.screen.empty() && open) {
      openAfter = std::make_pair(fix.screen, fix.key);
      dialog.accept();
    }
  };
  QObject::connect(sheets, &QTableWidget::cellDoubleClicked, &dialog, [&](int row, int) { openRow(row); });
  QObject::connect(sheets, &QTableWidget::currentCellChanged, &dialog,
                   [&](int row, int, int, int) { sheetsOpen->setEnabled(row >= 0); });
  QObject::connect(sheetsOpen, &QPushButton::clicked, &dialog, [&] { openRow(sheets->currentRow()); });
  QObject::connect(feeScope, &QCheckBox::toggled, &dialog, refreshFee);
  QObject::connect(feeScope, &QCheckBox::toggled, &dialog, refreshSheets);
  QObject::connect(scan, &QPushButton::clicked, &dialog, [&] {
    QFileDialog chooser(&dialog, tr("提出フォルダを選ぶ"), folder);
    chooser.setObjectName(QStringLiteral("permitSubmissionDirectoryChooser"));
    chooser.setFileMode(QFileDialog::Directory);
    chooser.setOption(QFileDialog::ShowDirsOnly);
    if (chooser.exec() != QDialog::Accepted) return;
    folder = chooser.selectedFiles().value(0);
    if (folder.isEmpty()) return;
    files = QDir(folder).entryList({"*.pdf", "*.docx", "*.xlsx", "*.doc", "*.xls"}, QDir::Files | QDir::Readable, QDir::Name);
    folderLabel->setText(tr("提出フォルダ  %1").arg(QDir::toNativeSeparators(folder)));
    refresh();
  });
  QObject::connect(inspect, &QPushButton::clicked, &dialog, [&] {
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const auto restore = qScopeGuard([] { QApplication::restoreOverrideCursor(); });
    auto currentSpec = spec;
    if (document.sequence() != openedAt) currentSpec.heightEvidence = nullptr;
    const auto set = doc::drawingSet(document, currentSpec);
    checkedModel = true;
    drawings.clear();
    drawingError.clear();
    if (set) {
      for (const auto& name : set->names) drawings.push_back(QString::fromStdString(name));
    } else {
      drawingError = QString::fromStdString(set.error());
    }
    lastSet = set ? std::optional<doc::DrawingSet>(*set) : std::nullopt;  // A5-3
    lastSetError = set ? std::string() : set.error();
    const auto review = doc::intakeReview(document, set ? &*set : nullptr, set ? std::string() : set.error(), false);
    fillExemption(exemptSummary, exemptTable, review.exemption);  // lane smallfix7: with the set's sheets
    listCsvText = review.drawingList.empty() ? std::string() : doc::tableCsv(doc::intakeDrawingList(review));
    listCsv->setEnabled(!listCsvText.empty());
    intake->setRowCount(static_cast<int>(review.rows.size()));
    for (int i = 0; i < static_cast<int>(review.rows.size()); ++i) {
      const auto& r = review.rows[static_cast<std::size_t>(i)];
      QStringList detail;
      for (const auto& sheet : r.sheets) detail.push_back(QString::fromStdString(sheet));
      if (!r.note.empty()) detail.push_back(QString::fromStdString(r.note));
      const QString values[] = {QString::fromStdString(r.form + " " + r.group), QString::fromStdString(r.kind),
                                QString::fromStdString(r.need), QString::fromStdString(r.state), detail.join(QStringLiteral("　"))};
      for (int c = 0; c < 5; ++c) {
        auto* cell = new QTableWidgetItem(values[c]);
        cell->setToolTip(c == 4 ? detail.join(QLatin1Char('\n')) : values[c]);
        intake->setItem(i, c, cell);
      }
    }
    refreshFee();
    refreshSheets();
  });
  QObject::connect(listCsv, &QPushButton::clicked, &dialog, [&] {
    const auto path = QFileDialog::getSaveFileName(&dialog, tr("図面リスト（図書の種類）"), QString(), tr("CSV (*.csv)"));
    if (path.isEmpty()) return;
    QSaveFile file(path);
    const QByteArray bom = QByteArray::fromHex("EFBBBF");  // Excel reads UTF-8 with the mark
    if (!file.open(QIODevice::WriteOnly) || file.write(bom + QByteArray::fromStdString(listCsvText)) < 0 || !file.commit())
      folderLabel->setText(tr("図面リストを保存できません：%1").arg(QDir::toNativeSeparators(path)));
    else
      folderLabel->setText(tr("図面リストを保存しました：%1").arg(QDir::toNativeSeparators(path)));
  });
  QObject::connect(agreement, &QPushButton::clicked, &dialog, [&] {
    QStringList unfilled;
    const auto bytes = buildAgreementForm(document, &unfilled);
    if (bytes.isEmpty()) {
      folderLabel->setText(tr("協定等届出書の様式を読めません"));
      return;
    }
    const auto path = QFileDialog::getSaveFileName(&dialog, tr("建築協定等手続状況届出書"),
        tr("建築協定等手続状況届出書.docx"), tr("Word (*.docx)"));
    if (path.isEmpty()) return;
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) {
      folderLabel->setText(tr("保存できません：%1").arg(QDir::toNativeSeparators(path)));
      return;
    }
    folderLabel->setText(unfilled.isEmpty()
        ? tr("協定等届出書を保存しました：%1。建築主・代理者・日付と第二面は様式に記入").arg(QDir::toNativeSeparators(path))
        : tr("協定等届出書を保存しました：%1。モデルから埋められなかった欄：%2。建築主・代理者・日付と第二面は様式に記入")
              .arg(QDir::toNativeSeparators(path), unfilled.join(tr("、"))));
  });
  QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  refresh();
  refreshSheets();
  if (focusSheets) {
    tabs->setCurrentIndex(sheetsTab);
    for (int i = 0; i < tabs->count(); ++i)
      if (!returnTab.isEmpty() && tabs->tabText(i) == returnTab) tabs->setCurrentIndex(i);
  }
  dialog.exec();
  returnTab = openAfter ? tabs->tabText(tabs->currentIndex()) : QString();
  if (openAfter && open) open(openAfter->first, openAfter->second);
}

}  // namespace sbr::app
