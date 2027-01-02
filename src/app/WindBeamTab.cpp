// Lane windbeam1 (docs/lanes/structurecalc.md): see WindBeamTab.h. One row per member and kind of check group, its formulas and numbers under the
// table. The forces, sizes and strengths come from the model and the other chapters: only what none of them has is typed here, with its
// source, one undo step when 「入力を反映」 is pressed.
#include "WindBeamTab.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <memory>
#include <nlohmann/json.hpp>
#include <string>
#include <utility>
#include <vector>

#include "Messages.h"
#include "NumberFields.h"
#include "TableColumns.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/StructuralChain.h"
#include "sbr/doc/WindBeamCheck.h"

namespace sbr::app {
namespace {
using nlohmann::json;
QString q(const std::string& s) { return QString::fromStdString(s); }
std::string s(const QString& t) { return t.trimmed().toStdString(); }
QString tr(const char* text) { return QCoreApplication::translate("MainWindow", text); }
QString word(const json& j, const char* key) { return j.is_object() && j.contains(key) && j.at(key).is_string() ? q(j.at(key).get<std::string>()) : QString(); }
QString statusWord(const QString& status) {
  return status == QLatin1String("within") ? QStringLiteral("参考値内") : status == QLatin1String("over") ? QStringLiteral("外れる") : QStringLiteral("未評価");
}
QString joined(const json& list, const QString& between = QStringLiteral("／")) {
  QStringList out;
  for (const auto& t : list) out << q(t.get<std::string>());
  return out.join(between);
}
QString ratioWord(const json& v) { return v.is_number() ? QString::number(v.get<double>(), 'f', 2) : QStringLiteral("—"); }

// An input: its words, and "group" (the member is picked) or "group/who" (for all of its kind).
const std::vector<std::pair<const char*, const char*>>& items() {
  static const std::vector<std::pair<const char*, const char*>> list = {{"横のたわみの限度・耐風梁（長さ ÷）", "sag/beam"},
                                                                        {"横のたわみの限度・外周の柱（長さ ÷）", "sag/column"},
                                                                        {"梁が横に留まる所（X か Y）mm", "held"},
                                                                        {"継手の横の曲げの短期耐力 kN·m", "splice"},
                                                                        {"端の仕口の横の力の短期耐力 kN", "end"},
                                                                        {"梁の軸力 kN（計算の代わり）", "axial"},
                                                                        {"梁の座屈長さ mm", "buckling"},
                                                                        {"梁の材の引張り Ft N/mm²", "strength/beam_ft"},
                                                                        {"梁の材の圧縮 Fc N/mm²", "strength/beam_fc"},
                                                                        {"梁の材のヤング係数 N/mm²", "strength/beam_e"},
                                                                        {"柱の材のせん断 Fs N/mm²", "strength/column_fs"},
                                                                        {"柱の材のヤング係数 N/mm²", "strength/column_e"}};
  return list;
}

struct Page {
  doc::Modeler& modeler;
  QLabel* message = nullptr;
  QLabel* summary = nullptr;
  QTableWidget *table = nullptr, *inputs = nullptr;
  QPlainTextEdit* detail = nullptr;
  json result = json::object();
  std::vector<std::pair<std::string, std::size_t>> rows = {};  // the list and the row in it

  void fill() {
    result = json::parse(doc::chainAnswer(modeler.document(), "wind_beams"));
    table->setRowCount(0);
    rows.clear();
    QStringList counts;
    for (const auto& [key, name] : {std::pair<const char*, const char*>{"beams", "耐風梁"}, {"columns", "外周の柱"}, {"axial", "梁の軸力"}}) {
      if (!result.contains(key)) continue;
      const json& c = result.at("counts").at(key);
      counts << tr("%1：参考値内 %2・外れる %3・未評価 %4").arg(tr(name)).arg(c.at("within").get<int>()).arg(c.at("over").get<int>()).arg(c.at("not_evaluated").get<int>());
      for (std::size_t i = 0; i < result.at(key).size(); ++i) {
        const json& r = result.at(key)[i];
        const int at = table->rowCount();
        table->insertRow(at);
        const QStringList cells{tr(name), word(r, "storey"), word(r, "name"), word(r, "place"), word(r, "section"), statusWord(word(r, "status")), ratioWord(r.at("ratio")), word(r, "worst"), joined(r.at("missing"))};
        for (int k = 0; k < cells.size(); ++k) {
          auto* item = new QTableWidgetItem(cells[k]);
          if (k >= cells.size() - 2) item->setToolTip(cells[k]);
          table->setItem(at, k, item);
        }
        rows.emplace_back(key, i);
      }
    }
    summary->setText(counts.join(QStringLiteral("　")) + QLatin1Char('\n') + word(result, "notice") + (result.at("missing").empty() ? QString() : tr("\n足りない物は %1 件です（行を選ぶと、下に式と一緒に出ます）。").arg(result.at("missing").size())));
    table->setWordWrap(false);
    table->resizeColumnsToContents();
    for (int c = table->columnCount() - 2; c < table->columnCount(); ++c) table->setColumnWidth(c, std::min(table->columnWidth(c), 360));
    if (table->rowCount() > 0) table->setCurrentCell(0, 0);
    showDetail();
  }
  void showDetail() {
    const int r = table->currentRow();
    if (r < 0 || r >= static_cast<int>(rows.size())) {
      detail->setPlainText(result.contains("missing") ? tr("見る物がありません。") + QLatin1Char('\n') + joined(result.at("missing"), QStringLiteral("\n")) : QString());
      return;
    }
    const json& row = result.at(rows[static_cast<std::size_t>(r)].first)[rows[static_cast<std::size_t>(r)].second];
    QStringList lines{word(row, "storey") + QLatin1Char(' ') + word(row, "name") + QLatin1Char(' ') + word(row, "section") + QStringLiteral("　") + word(row, "place") + QStringLiteral("　") + statusWord(word(row, "status")), word(row, "text")};
    if (!row.at("missing").empty()) lines << tr("足りない物：") + joined(row.at("missing"));
    if (!word(row, "timber").isEmpty()) lines << tr("材：") + word(row, "timber");
    for (const auto& c : row.at("checks"))
      lines << (c.at("status") == "over" ? QStringLiteral("× ") : QString()) + QStringLiteral("【") + word(c, "label") + QStringLiteral("】") + word(c, "where") + QStringLiteral("　比 ") + ratioWord(c.at("ratio")) + QStringLiteral("　") + word(c, "text");
    if (row.contains("notes")) lines << joined(row.at("notes"), QStringLiteral("\n"));
    lines << QString() << tr("出典：") + joined(result.at("basis"), QStringLiteral("\n　　　")) << tr("見方：") + joined(result.at("assumptions"), QStringLiteral("\n　　　"));
    detail->setPlainText(lines.join(QLatin1Char('\n')));
  }

  std::vector<std::pair<QString, QString>> members() const {
    std::vector<std::pair<QString, QString>> list = {{tr("全部"), QStringLiteral("all")}};
    for (const char* key : {"beams", "axial"})
      if (result.contains(key))
        for (const auto& r : result.at(key)) {
          const QString id = word(r, "key");
          if (std::none_of(list.begin(), list.end(), [&](const auto& one) { return one.second == id; })) list.emplace_back(word(r, "storey") + QLatin1Char(' ') + word(r, "name") + QLatin1Char(' ') + word(r, "place"), id);
        }
    return list;
  }
  static QComboBox* combo(QTableWidget* t, int r, int c) { return qobject_cast<QComboBox*>(t->cellWidget(r, c)); }
  void add(const QString& item, const QString& who, const json& one) {
    const int r = inputs->rowCount();
    inputs->insertRow(r);
    auto* what = new QComboBox;
    for (const auto& [words, key] : items()) what->addItem(tr(words), QString::fromLatin1(key));
    what->setCurrentIndex(std::max(0, what->findData(item)));
    inputs->setCellWidget(r, 0, what);
    auto* which = new QComboBox;
    for (const auto& [words, key] : members()) which->addItem(words, key);
    if (!who.isEmpty() && which->findData(who) < 0) which->addItem(who, who);  // one no longer in the table
    which->setCurrentIndex(std::max(0, which->findData(who)));
    inputs->setCellWidget(r, 1, which);
    const auto ready = [what, which] { which->setEnabled(!what->currentData().toString().contains(QLatin1Char('/'))); };
    QObject::connect(what, &QComboBox::currentIndexChanged, which, ready);
    ready();
    inputs->setItem(r, 2, new QTableWidgetItem(one.contains("value") ? QString::number(one.at("value").get<double>(), 'g', 10) : QString()));
    inputs->setItem(r, 3, new QTableWidgetItem(word(one, "source")));
  }
  void fillInputs() {
    inputs->setRowCount(0);
    const json in = result.contains("input") ? result.at("input") : json::object();
    for (const auto& [group, list] : in.items())
      for (const auto& [who, one] : list.items()) {
        const QString fixed = q(group + "/" + who);
        if (one.is_array())
          for (const auto& each : one) add(q(group), q(who), each);
        else if (group == "sag" || group == "strength") add(fixed, QString(), one);
        else add(q(group), q(who), one);
      }
    fitColumnsToContents(inputs);
  }
  bool apply() {
    QString wrong;
    json e = json::object();
    const json in = result.contains("input") ? result.at("input") : json::object();
    for (const auto& [group, list] : in.items())
      for (const auto& [who, one] : list.items()) {  // what is no longer in the table is taken away
        (void)one;
        e[group][who] = nullptr;
      }
    for (int r = 0; r < inputs->rowCount(); ++r) {
      const QString item = combo(inputs, r, 0)->currentData().toString(), text = inputs->item(r, 2) ? inputs->item(r, 2)->text() : QString();
      const std::string source = inputs->item(r, 3) ? s(inputs->item(r, 3)->text()) : std::string();
      const auto slash = item.indexOf(QLatin1Char('/'));
      const std::string group = s(slash < 0 ? item : item.left(slash)), who = s(slash < 0 ? combo(inputs, r, 1)->currentData().toString() : item.mid(slash + 1));
      json one = json::object();
      if (const auto v = numberFromText(text)) one["value"] = *v;
      else if (wrong.isEmpty()) wrong = tr("%1「%2」は数で入れます").arg(combo(inputs, r, 0)->currentText(), text);
      if (!source.empty()) one["source"] = source;
      json& to = e[group][who];
      if (group == "held") {
        if (!to.is_array()) to = json::array();
        to.push_back(one);
      } else if (!to.is_null() && wrong.isEmpty()) wrong = tr("「%1」の同じ行が 2 つあります").arg(combo(inputs, r, 0)->currentText());
      else to = one;
    }
    if (!wrong.isEmpty()) {
      message->setText(wrong);
      return false;
    }
    const auto made = doc::windBeamText(modeler.document(), e.dump());
    const Status status = made ? doc::setWindBeam(modeler, *made) : Status::failure(made.error());
    if (!status) {
      message->setText(userMessage(q(status.message())));
      return false;
    }
    fill();
    fillInputs();
    message->setText(tr("入力を反映して、耐風梁・柱・軸力を検定し直しました（Ctrl+Z で戻せます）"));
    return true;
  }
};
}  // namespace

std::function<void()> addWindBeamTabs(QTabWidget* tabs, doc::Modeler& modeler, QLabel* message) {
  const auto page = std::make_shared<Page>(Page{modeler, message});
  auto* top = new QWidget;
  auto* layout = new QVBoxLayout(top);
  page->summary = new QLabel;
  page->summary->setObjectName(QStringLiteral("windBeamSummary"));
  page->summary->setWordWrap(true);
  layout->addWidget(page->summary);
  const auto makeTable = [](const char* name, const QStringList& headers) {
    auto* t = new QTableWidget(0, static_cast<int>(headers.size()));
    t->setObjectName(QLatin1String(name));
    t->setHorizontalHeaderLabels(headers);
    return t;
  };
  page->table = makeTable("windBeamTable", {tr("見る事"), tr("階"), tr("部材"), tr("位置"), tr("断面"), tr("結果"), tr("検定比"), tr("いちばん大きい所"), tr("足りない物")});
  page->table->setEditTriggers(QAbstractItemView::NoEditTriggers);
  page->table->setSelectionBehavior(QAbstractItemView::SelectRows);
  page->table->setSelectionMode(QAbstractItemView::SingleSelection);
  layout->addWidget(page->table, 3);
  page->detail = new QPlainTextEdit;
  page->detail->setObjectName(QStringLiteral("windBeamDetail"));
  page->detail->setReadOnly(true);
  layout->addWidget(page->detail, 2);
  tabs->addTab(top, tr("耐風梁・外周の柱・梁の軸力"));

  auto* inputPage = new QWidget;
  auto* in = new QVBoxLayout(inputPage);
  auto* words = new QLabel(tr("ここに入れるのは、モデルにもほかの検定にも無い物だけです。空欄は未入力です（0 とは見ません）。どの値にも、出典か、だれの判断かを書きます。\n"
                              "どの梁が耐風梁かと風の割増しは「屋根ふき材・軒先の検定」、欠き取りと並列材は「入力（梁の欠き取り・仕口・たわみ）」、柱が風を受ける幅は「柱の軸力と座屈」の入力を使います。"));
  words->setWordWrap(true);
  in->addWidget(words);
  page->inputs = makeTable("windBeamInputTable", {tr("何の値"), tr("どの部材"), tr("値"), tr("出典・根拠")});
  in->addWidget(page->inputs, 1);
  const auto button = [](const char* name, const QString& t) {
    auto* b = new QPushButton(t);
    b->setObjectName(QLatin1String(name));
    return b;
  };
  auto *addRow = button("windBeamAdd", tr("行を足す")), *addPicked = button("windBeamAddPicked", tr("選んだ部材の行を足す")), *removeRow = button("windBeamRemove", tr("選んだ行を消す")), *apply = button("windBeamApply", tr("入力を反映"));
  auto* row = new QHBoxLayout;
  for (auto* b : {addRow, addPicked, removeRow}) row->addWidget(b);
  row->addStretch(1);
  row->addWidget(apply);
  in->addLayout(row);
  const int first = tabs->indexOf(top);
  tabs->addTab(inputPage, tr("入力（耐風梁・柱・軸力）"));

  QObject::connect(page->table, &QTableWidget::itemSelectionChanged, top, [page] { page->showDetail(); });
  QObject::connect(addRow, &QPushButton::clicked, top, [page] {
    page->add(QStringLiteral("sag/beam"), QString(), json::object());
    fitColumnsToContents(page->inputs);
  });
  QObject::connect(addPicked, &QPushButton::clicked, top, [page] {
    const int r = page->table->currentRow();
    if (r < 0 || r >= static_cast<int>(page->rows.size()) || page->rows[static_cast<std::size_t>(r)].first == "columns") {
      page->message->setText(tr("表で、梁の行を選んでから押します。"));
      return;
    }
    const auto& [list, i] = page->rows[static_cast<std::size_t>(r)];
    page->add(list == "beams" ? QStringLiteral("held") : QStringLiteral("axial"), word(page->result.at(list)[i], "key"), json::object());
    fitColumnsToContents(page->inputs);
  });
  QObject::connect(removeRow, &QPushButton::clicked, top, [page] {
    if (page->inputs->currentRow() >= 0) page->inputs->removeRow(page->inputs->currentRow());
  });
  QObject::connect(apply, &QPushButton::clicked, top, [page, tabs, first] {
    if (page->apply()) tabs->setCurrentIndex(first);
  });
  page->fill();
  page->fillInputs();
  return [page] { page->fill(); };
}

}  // namespace sbr::app
