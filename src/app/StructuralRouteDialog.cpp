// Lane route1 (docs/lanes/structurecalc.md): 木造 > 構造の確かめ方（許容応力度計算の入口）. Which way of showing the structure safe
// the house needs (each question, the value read, the limit, the article), the 仕様規定 a calculation takes away and those
// that stay, and what the app's checks say of each. The calculation meant and the answers of its conditions are the
// person's: the table follows them as they are given; OK keeps them in one undo step (Modeler::setOtherLaws).
#include "MainWindow.h"

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSplitter>
#include <QTabWidget>
#include <QTableWidget>
#include <QTextBrowser>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <map>

#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/StructuralRoute.h"

namespace sbr::app {
namespace {
using json = nlohmann::json;
QString q(const std::string& s) { return QString::fromStdString(s); }
QString esc(const std::string& s) { return q(s).toHtmlEscaped(); }
const char* const kRed = "#d03030";

QTableWidgetItem* cell(const std::string& text) {
  auto* item = new QTableWidgetItem(q(text));
  item->setFlags(item->flags() & ~Qt::ItemIsEditable);
  item->setToolTip(q(text));
  return item;
}
QTableWidget* tableOf(const QString& name, const QStringList& headers, const std::vector<int>& widths) {
  auto* t = new QTableWidget(0, static_cast<int>(headers.size()));
  t->setObjectName(name);
  t->setHorizontalHeaderLabels(headers);
  t->verticalHeader()->setVisible(false);
  t->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);  // rows follow the widths once shown
  t->setSelectionBehavior(QAbstractItemView::SelectRows);
  t->setSelectionMode(QAbstractItemView::SingleSelection);
  t->setWordWrap(true);
  t->horizontalHeader()->setStretchLastSection(true);
  for (std::size_t i = 0; i < widths.size(); ++i) t->setColumnWidth(static_cast<int>(i), widths[i]);
  return t;
}
}  // namespace

void MainWindow::showStructuralRouteDialog() {
  const doc::RouteFacts facts = doc::routeFacts(modeler_.document());
  const doc::RouteJudgement judgement = doc::judgeStructuralRoute(facts);
  const doc::RouteInputs kept = doc::routeInputs(modeler_.document());
  std::map<std::string, doc::RouteRuleAnswers> answers;
  for (auto& a : doc::structuralRouteAnswers(modeler_.document())) answers[a.key] = a;

  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("structuralRouteDialog"));
  dialog.setWindowTitle(tr("構造の確かめ方（許容応力度計算の入口）"));
  dialog.resize(1180, 820);
  auto* layout = new QVBoxLayout(&dialog);
  auto* verdict = new QLabel(QStringLiteral("<span style='font-size:large;color:%1'><b>%2</b></span>　%3")
                                 .arg(judgement.scope == "対象" ? QStringLiteral("#207040") : QLatin1String(kRed),
                                      esc(judgement.scope), esc(judgement.reason)));
  verdict->setObjectName(QStringLiteral("structuralRouteVerdict"));
  verdict->setWordWrap(true);
  layout->addWidget(verdict);

  auto* tabs = new QTabWidget;
  tabs->setObjectName(QStringLiteral("structuralRouteTabs"));
  layout->addWidget(tabs, 1);

  // ---- 1: how it was judged
  auto* first = new QWidget;
  auto* firstLayout = new QVBoxLayout(first);
  auto* basis = new QLabel(tr("要る確かめ方：%1<br>根拠：%2<br>法第6条第1項の号（規模から）：%3")
                               .arg(judgement.methodLabel.empty() ? tr("未評価") : esc(judgement.methodLabel),
                                    judgement.basis.empty() ? tr("―") : esc(judgement.basis),
                                    judgement.article6.empty() ? tr("未評価") : esc(judgement.article6)));
  basis->setObjectName(QStringLiteral("structuralRouteBasis"));
  basis->setWordWrap(true);
  firstLayout->addWidget(basis);
  auto* steps = tableOf(QStringLiteral("structuralRouteSteps"), {tr("調べた事"), tr("この建物の値"), tr("境目"), tr("答え"), tr("条文")},
                        {130, 290, 130, 110});
  for (const doc::RouteStep& s : judgement.steps) {
    const int r = steps->rowCount();
    steps->insertRow(r);
    const std::string texts[] = {s.question, s.value, s.limit, s.answer, s.basis};
    for (int c = 0; c < 5; ++c) steps->setItem(r, c, cell(texts[c]));
    const bool size = s.basis.rfind("法第20条", 0) == 0;
    if (s.answer == "未入力" || s.answer == "要確認" || (size && s.answer == "当てはまる") || (!size && s.answer == "当てはまらない" && s.question != "地階"))
      steps->item(r, 3)->setForeground(QColor(QLatin1String(kRed)));
  }
  firstLayout->addWidget(steps, 1);
  auto* where = new QLabel(tr("階数・高さは計画概要とモデルの大きい方、延べ面積は面積の表から読みます。工法と用途は「申請」の「その他の申請・届出と照合の範囲」で答えます。"));
  where->setWordWrap(true);
  firstLayout->addWidget(where);
  tabs->addTab(first, tr("規模の判定"));

  // ---- 2: the rules
  auto* second = new QWidget;
  auto* secondLayout = new QVBoxLayout(second);
  auto* calcRow = new QHBoxLayout;
  calcRow->addWidget(new QLabel(tr("するつもりの計算")));
  auto* calc = new QComboBox;
  calc->setObjectName(QStringLiteral("structuralRouteCalc"));
  calc->addItem(tr("決めていない"), QString());
  for (const auto& [code, label] : doc::routeCalcs()) calc->addItem(q(label), q(code));
  calc->setCurrentIndex(std::max(0, calc->findData(q(kept.calc))));
  calcRow->addWidget(calc, 1);
  secondLayout->addLayout(calcRow);
  auto* box = new QGroupBox(tr("外す条件の答え（構造設計者の計算から写します。アプリは計算の中身を確かめません）"));
  auto* grid = new QGridLayout(box);
  std::map<std::string, QComboBox*> choices;
  std::map<std::string, QLineEdit*> numbers;
  int index = 0;
  for (const doc::RouteInputField& f : doc::routeInputFields()) {
    const int row = index / 2, column = (index % 2) * 2;
    ++index;
    auto* label = new QLabel(q(f.label) + (f.unit.empty() ? QString() : QStringLiteral("（%1）").arg(q(f.unit))));
    label->setToolTip(q(f.hint));
    grid->addWidget(label, row, column);
    if (f.number) {
      auto* edit = new QLineEdit;
      if (const auto v = doc::routeNumber(kept, f.key)) edit->setText(QString::number(*v, 'g', 12));
      edit->setPlaceholderText(tr("未入力"));
      edit->setToolTip(q(f.hint));
      edit->setObjectName(QStringLiteral("structuralRoute_") + q(f.key));
      numbers[f.key] = edit;
      grid->addWidget(edit, row, column + 1);
    } else {
      auto* choice = new QComboBox;
      choice->addItem(tr("未回答"), -1);
      choice->addItem(tr("はい"), 1);
      choice->addItem(tr("いいえ"), 0);
      if (const auto v = doc::routeAnswer(kept, f.key)) choice->setCurrentIndex(*v ? 1 : 2);
      choice->setToolTip(q(f.hint));
      choice->setObjectName(QStringLiteral("structuralRoute_") + q(f.key));
      choices[f.key] = choice;
      grid->addWidget(choice, row, column + 1);
    }
  }
  auto* source = new QLineEdit(q(kept.source));
  source->setObjectName(QStringLiteral("structuralRoute_source"));
  source->setMaxLength(100);
  source->setPlaceholderText(tr("計算書の名前・番号など"));
  grid->addWidget(new QLabel(tr("答えの出どころ")), (index + 1) / 2, 0);
  grid->addWidget(source, (index + 1) / 2, 1, 1, 3);
  grid->setColumnStretch(1, 1);
  grid->setColumnStretch(3, 1);
  secondLayout->addWidget(box);
  auto* summary = new QLabel;
  summary->setObjectName(QStringLiteral("structuralRouteSummary"));
  summary->setWordWrap(true);
  secondLayout->addWidget(summary);
  auto* split = new QSplitter(Qt::Vertical);
  auto* rules = tableOf(QStringLiteral("structuralRouteRules"),
                        {tr("区分"), tr("条文"), tr("仕様規定"), tr("令第82条の計算で"), tr("＋1899号で"), tr("今の扱い"), tr("今の点検の答え")},
                        {215, 215, 190, 110, 110, 160});
  split->addWidget(rules);
  auto* detail = new QTextBrowser;
  detail->setObjectName(QStringLiteral("structuralRouteDetail"));
  split->addWidget(detail);
  split->setStretchFactor(0, 3);
  split->setStretchFactor(1, 1);
  secondLayout->addWidget(split, 1);
  tabs->addTab(second, tr("外せる規定・残る規定"));

  // ---- 3: what a calculation adds, and what this does not say
  auto* third = new QTextBrowser;
  third->setObjectName(QStringLiteral("structuralRouteNotes"));
  QString notes = tr("<b>計算をする時に加わる確かめ</b><ul>");
  for (const auto& [article, what] : doc::routeAddedChecks()) notes += QStringLiteral("<li>%1：%2</li>").arg(esc(article), esc(what));
  notes += tr("</ul><b>注</b><ul>");
  for (const auto& n : doc::routeNotes()) notes += QStringLiteral("<li>%1</li>").arg(esc(n));
  notes += tr("</ul><b>根拠の本文</b><br>%1").arg(esc(doc::kStructuralRouteCitation));
  third->setHtml(notes);
  tabs->addTab(third, tr("加わる確かめ・注"));

  // The window's answers as a patch of the record; "" when one of them is not taken.
  const auto patchOf = [&](std::string* error) {
    json patch = json::object();
    const auto word = [&](const char* key, const std::string& v) { patch[key] = v.empty() ? json() : json(v); };
    word("calc", calc->currentData().toString().toStdString());
    word("source", source->text().trimmed().toStdString());
    for (const auto& [key, choice] : choices) {
      const int v = choice->currentData().toInt();
      patch[key] = v < 0 ? json() : json(v == 1);
    }
    for (const auto& [key, edit] : numbers) {
      const QString text = edit->text().trimmed();
      bool good = true;
      const double v = text.isEmpty() ? 0 : text.toDouble(&good);
      patch[key] = text.isEmpty() ? json() : good ? json(v) : json(text.toStdString());
    }
    std::string merged;
    *error = doc::mergeRouteInputs("{}", patch.dump(), &merged);
    return error->empty() ? merged : std::string();
  };
  std::vector<doc::RouteRule> shown;
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->setObjectName(QStringLiteral("structuralRouteButtons"));

  const auto showDetail = [&] {
    const int r = rules->currentRow();
    if (r < 0 || r >= static_cast<int>(shown.size())) return detail->clear();
    const doc::RouteRule& rule = shown[static_cast<std::size_t>(r)];
    QString html = QStringLiteral("<b>%1　%2</b><br>%3<br>").arg(esc(rule.article), esc(rule.title), esc(rule.what));
    html += tr("<b>根拠</b>：%1<br>").arg(esc(rule.basis));
    if (!rule.conditions.empty()) {
      html += tr("<b>外す条件</b><ul>");
      for (const auto& c : rule.conditions) html += QStringLiteral("<li>%1：%2</li>").arg(esc(c.state), esc(c.text));
      html += QStringLiteral("</ul>");
    }
    const auto a = answers.find(rule.key);
    html += tr("<b>今の点検の答え</b>");
    if (a == answers.end() || a->second.answers.empty()) html += tr("：点検なし（人が確かめる）");
    else {
      html += QStringLiteral("<ul>");
      for (const auto& x : a->second.answers) html += QStringLiteral("<li>［%1］%2（%3）</li>").arg(esc(x.state), esc(x.text), esc(x.source));
      html += QStringLiteral("</ul>");
    }
    detail->setHtml(html);
  };
  const auto fill = [&] {
    std::string error;
    const std::string merged = patchOf(&error);
    buttons->button(QDialogButtonBox::Ok)->setEnabled(error.empty());
    if (!error.empty()) {
      summary->setText(QStringLiteral("<span style='color:%1'>%2</span>").arg(QLatin1String(kRed), esc(error)));
      return;
    }
    const int current = std::max(0, rules->currentRow());
    shown = doc::structuralRouteRules(facts, doc::routeInputsFromJson(merged));
    int waived = 0, open = 0, stays = 0;
    {
      const QSignalBlocker quiet(rules);
      rules->setRowCount(static_cast<int>(shown.size()));
      for (int r = 0; r < static_cast<int>(shown.size()); ++r) {
        const doc::RouteRule& rule = shown[static_cast<std::size_t>(r)];
        const auto a = answers.find(rule.key);
        const std::string state = a == answers.end() ? std::string() : a->second.state;
        const std::string texts[] = {doc::routeGroupLabel(rule.group), rule.article, rule.title, rule.withCalc, rule.with1899, rule.now, state};
        for (int c = 0; c < 7; ++c) rules->setItem(r, c, cell(texts[c]));
        if (rule.waived) rules->item(r, 5)->setForeground(QColor(QStringLiteral("#207040")));
        if (rule.now.find("外す条件") != std::string::npos) rules->item(r, 5)->setForeground(QColor(QStringLiteral("#a06000")));
        if (!rule.waived && rule.now != "当てはまらない" && state == "規定外・要確認あり")
          rules->item(r, 6)->setForeground(QColor(QLatin1String(kRed)));
        waived += rule.waived;
        open += rule.now == "残る（外す条件が未確認）";
        stays += !rule.waived && rule.now != "当てはまらない";
      }
      rules->setCurrentCell(std::min(current, rules->rowCount() - 1), 0);
    }
    summary->setText(tr("外れる %1 件（入力どおり）・残る %2 件（うち外す条件が未確認 %3 件）。行を選ぶと、根拠・条件・点検の答えが下に出ます。")
                         .arg(waived).arg(stays).arg(open));
    showDetail();
  };
  connect(rules, &QTableWidget::currentCellChanged, &dialog, [&](int, int, int, int) { showDetail(); });
  connect(calc, &QComboBox::currentIndexChanged, &dialog, [&](int) { fill(); });
  for (const auto& [key, choice] : choices) connect(choice, &QComboBox::currentIndexChanged, &dialog, [&](int) { fill(); });
  for (const auto& [key, edit] : numbers) connect(edit, &QLineEdit::textChanged, &dialog, [&](const QString&) { fill(); });
  // Lane structgui3: from the entry straight to 「入れる順」, beside the model.
  auto* road = buttons->addButton(tr("保存して、入れる順へ（3D と一緒に）"), QDialogButtonBox::ActionRole);
  road->setObjectName(QStringLiteral("structuralRouteSteps"));
  road->setToolTip(tr("許容応力度計算に足りない入力を、上から順に入れて行きます"));
  connect(road, &QPushButton::clicked, &dialog, [&] {
    QTimer::singleShot(0, this, [this] { showMemberSteps(); });
    dialog.accept();
  });
  layout->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  fill();
  if (dialog.exec() != QDialog::Accepted) return;

  std::string error;
  const std::string merged = patchOf(&error);
  std::string before;
  {  // what is kept now, in the same form: nothing changed, no undo step
    json patch = {{"calc", kept.calc}, {"source", kept.source}};
    for (const auto& f : doc::routeInputFields())
      if (const auto b = doc::routeAnswer(kept, f.key)) patch[f.key] = *b;
      else if (const auto n = doc::routeNumber(kept, f.key)) patch[f.key] = *n;
    doc::mergeRouteInputs("{}", patch.dump(), &before);
  }
  if (merged == before) return;
  json patch = json::parse(merged);
  for (const auto& f : doc::routeInputFields())
    if (!patch.contains(f.key)) patch[f.key] = nullptr;
  for (const char* key : {"calc", "source"})
    if (!patch.contains(key)) patch[key] = nullptr;
  if (report(modeler_.setOtherLaws(json{{doc::kStructuralRouteKey, patch}}.dump())))
    setStatus(tr("構造の確かめ方の入力を記録しました（Ctrl+Z で戻せます）"));
  refreshPanels();
}

}  // namespace sbr::app
