// Lane ground3 (docs/lanes/structurecalc.md): べた基礎の接地圧（区画ごとの長期、地震・風の短期）と転倒 (ツール › 基礎). What the person writes is above,
// the table of what comes out, with the steps' values, below, made again as they write; OK keeps it in one undo step. An empty field is
// 未入力: nothing is filled in for them.
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScreen>
#include <QSplitter>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <functional>
#include <set>
#include <vector>

#include <nlohmann/json.hpp>

#include "MainWindow.h"
#include "Messages.h"
#include "sbr/doc/FoundationPressure.h"

namespace sbr::app {
namespace {
using nlohmann::json;
QString q(const std::string& s) { return QString::fromStdString(s); }
json wordsOf(const QString& text) {
  const QString t = text.trimmed();
  return t.isEmpty() ? json() : json(t.toStdString());
}
// What cannot be read as a number stays as the words written: the check then names the field instead of dropping the value.
json numberOf(const QString& text) {
  bool ok = false;
  const double v = text.trimmed().toDouble(&ok);
  return ok ? json(v) : wordsOf(text);
}
QString shown(const json& in, const char* key) {
  if (!in.is_object() || !in.contains(key)) return {};
  const json& v = in.at(key);
  if (v.is_number()) return QString::number(v.get<double>(), 'g', 10);
  return v.is_string() ? q(v.get<std::string>()) : QString();
}
json group(const json& in, const char* key) { return in.is_object() && in.contains(key) ? in.at(key) : json::object(); }
QString cell(const QTableWidget* t, int row, int column) { return t->item(row, column) ? t->item(row, column)->text() : QString(); }
}  // namespace

void MainWindow::showFoundationPressureDialog() {
  const doc::Document& document = modeler_.document();
  const doc::PressureAnswers answers = doc::pressureAnswers(document);  // the other calculations: once, only the inputs change here
  const json in = json::parse(doc::foundationPressureInputs(document));
  const json first = json::parse(doc::foundationPressureReport(document, nullptr, &answers));

  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("foundationPressureDialog"));
  dialog.setWindowTitle(tr("べた基礎の接地圧と転倒（参考値）"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* splitter = new QSplitter(Qt::Vertical, &dialog);
  splitter->setChildrenCollapsible(false);
  layout->addWidget(splitter, 1);
  auto* tabs = new QTabWidget;
  tabs->setObjectName(QStringLiteral("foundationPressureTabs"));
  splitter->addWidget(tabs);
  std::function<void()> changed = [] {};
  const auto note = [](const QString& text) {
    auto* label = new QLabel(text);
    label->setWordWrap(true);
    return label;
  };

  // 前提の値: each a number with its source.
  struct Single {
    const char *key, *value;
    QLineEdit *number, *source;
  };
  std::vector<Single> singles;
  {
    auto* inner = new QWidget;
    auto* form = new QFormLayout(inner);
    form->addRow(note(tr("地盤の長期の値は「構造・材料の入力 › 基礎・地盤」、屋根・壁・床の重さは「構造・材料の入力 › 荷重」の値を使います。ここでは残りを足します。")));
    const auto line = [&](const QString& label, const char* key, const char* value, const QString& hint) {
      const json now = group(in, key);
      auto* number = new QLineEdit(shown(now, value));
      number->setObjectName(QStringLiteral("fp_") + QLatin1String(key));
      number->setPlaceholderText(hint);
      auto* source = new QLineEdit(shown(now, "source"));
      source->setObjectName(QStringLiteral("fp_") + QLatin1String(key) + QStringLiteral("_source"));
      source->setPlaceholderText(tr("出典（値を入れた時は必須）"));
      auto* both = new QHBoxLayout;
      both->addWidget(number, 1);
      both->addWidget(source, 1);
      form->addRow(label, both);
      for (auto* e : {number, source}) connect(e, &QLineEdit::textChanged, &dialog, [&changed] { changed(); });
      singles.push_back({key, value, number, source});
    };
    line(tr("鉄筋コンクリートの単位の重さ（kN/m³）"), "concrete_unit", "kn_m3", tr("設計で使う値。モデルの基礎の体積に掛けます"));
    line(tr("地盤の短期許容応力度（kN/m²）"), "qa_short", "kn_m2", tr("長期の 2 倍とは限らないので、自動では入れません"));
    line(tr("床の積載荷重・基礎の計算（N/m²）"), "live", "n_m2", tr("空なら令85条の表（ろ）1,300"));
    line(tr("屋根全体の積雪荷重 S（kN）"), "snow", "kn", tr("積雪時の短期 G＋P＋S に使います（多雪区域は 0.7S・0.35S も）。空なら、垂直積雪量と屋根の水平投影から求めます（多雪区域は入力）"));
    line(tr("屋根の風の吹上げの合計（kN）"), "wind_lift", "kn", tr("空なら「風圧力」と屋根の形から求めます。モデルに屋根が無い時に入れます（無ければ 0）"));
    line(tr("1 階の下半分に当たる風の力 X（kN）"), "wind_low_x", "kn", tr("空なら「風圧力」から求めます。階の層せん断力に入らない、基礎へ直接行く分"));
    line(tr("1 階の下半分に当たる風の力 Y（kN）"), "wind_low_y", "kn", tr("空なら「風圧力」から求めます"));
    tabs->addTab(inner, tr("前提の値"));
  }
  const auto tablePage = [&](const QString& title, const QString& words, const char* objectName, const QStringList& heads) {
    auto* inner = new QWidget;
    auto* box = new QVBoxLayout(inner);
    box->addWidget(note(words));
    auto* table = new QTableWidget(0, static_cast<int>(heads.size()));
    table->setObjectName(QLatin1String(objectName));
    table->setHorizontalHeaderLabels(heads);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table->horizontalHeader()->setStretchLastSection(true);
    box->addWidget(table, 1);
    tabs->addTab(inner, title);
    connect(table, &QTableWidget::itemChanged, &dialog, [&changed] { changed(); });
    return std::pair{table, box};
  };
  const auto fill = [](QTableWidget* table, const QStringList& texts) {
    const int row = table->rowCount();
    table->insertRow(row);
    for (int c = 0; c < texts.size(); ++c) table->setItem(row, c, new QTableWidgetItem(texts[c]));
  };
  const auto [storeys, storeysBox] = tablePage(tr("各階の力と高さ"),
      tr("各階の層せん断力（その階の壁が受ける、上からの横の力の合計）。地震力・風圧力の計算があれば空のままでその値を使い、入れた時は入れた値を使います。高さも空ならモデルから読みます。"),
      "foundationPressureStoreys", {tr("階"), tr("地震（kN）"), tr("風 X（kN）"), tr("風 Y（kN）"), tr("高さ（m）"), tr("出典")});
  const json given = group(in, "storeys");
  std::set<std::string> there;
  const auto storeyRow = [&, table = storeys](const std::string& name) {
    if (!there.insert(name).second) return;
    const json s = group(given, name.c_str());
    fill(table, {q(name), shown(s, "q_earthquake_kn"), shown(s, "q_wind_x_kn"), shown(s, "q_wind_y_kn"), shown(s, "height_m"), shown(s, "source")});
    auto* item = table->item(table->rowCount() - 1, 0);
    item->setFlags(item->flags() & ~Qt::ItemIsEditable);
  };
  for (const auto& s : first.at("storeys")) storeyRow(s.at("name").get<std::string>());
  for (const auto& [name, s] : given.items()) (void)s, storeyRow(name);
  if (storeys->rowCount() == 0) storeysBox->addWidget(note(tr("べた基礎と、壁で囲まれた階があると、階の行が出ます。")));

  const auto [extras, extrasBox] = tablePage(tr("ほかの重さ"),
      tr("モデルの部位に無い重さ（太陽光・浴槽・バルコニー・造作など）。平面の位置（mm）を入れるとその区画に、空なら全体に面積で割り振ります。"),
      "foundationPressureExtras", {tr("名前"), tr("重さ（kN）"), tr("位置 X（mm）"), tr("位置 Y（mm）"), tr("出典")});
  if (in.contains("extras"))
    for (const auto& e : in.at("extras")) {
      const auto at = [&e](int i) { return e.contains("at") ? QString::number(e.at("at")[static_cast<std::size_t>(i)].get<double>(), 'g', 10) : QString(); };
      fill(extras, {shown(e, "name"), shown(e, "kn"), at(0), at(1), shown(e, "source")});
    }
  {
    auto* add = new QPushButton(tr("行を足す"));
    add->setObjectName(QStringLiteral("foundationPressureExtraAdd"));
    auto* remove = new QPushButton(tr("選んだ行を消す"));
    auto* row = new QHBoxLayout;
    row->addWidget(add);
    row->addWidget(remove);
    row->addStretch();
    extrasBox->addLayout(row);
    connect(add, &QPushButton::clicked, &dialog, [fill, table = extras] { fill(table, {{}, {}, {}, {}, {}}); });
    connect(remove, &QPushButton::clicked, &dialog, [&changed, table = extras] {
      if (table->currentRow() < 0) return;
      table->removeRow(table->currentRow());
      changed();
    });
  }

  auto* lower = new QTabWidget;
  lower->setObjectName(QStringLiteral("foundationPressureOutput"));
  const auto output = [&](const QString& title, const char* objectName, const QStringList& heads, const std::vector<int>& widths) {
    auto* t = new QTableWidget(0, static_cast<int>(heads.size()));
    t->setObjectName(QLatin1String(objectName));
    t->setHorizontalHeaderLabels(heads);
    t->verticalHeader()->hide();
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setWordWrap(true);
    for (std::size_t i = 0; i < widths.size(); ++i) t->setColumnWidth(static_cast<int>(i), widths[i]);
    t->horizontalHeader()->setStretchLastSection(true);
    lower->addTab(t, title);
    return t;
  };
  auto* results = output(tr("結果と途中の式"), "foundationPressureResults", {tr("区分"), tr("項目"), tr("状態"), tr("内容"), tr("根拠")}, {130, 200, 110, 520});
  auto* parts = output(tr("区画ごとの重さの内訳（長期）"), "foundationPressureParts", {tr("区画"), tr("部位"), tr("名前"), tr("割り振り"), tr("kN"), tr("計算")},
                       {180, 70, 220, 80, 80});
  connect(lower, &QTabWidget::currentChanged, &dialog, [parts, results] {  // a table not shown yet has no widths to measure its rows by
    for (auto* t : {results, parts}) t->resizeRowsToContents();
  });
  splitter->addWidget(lower);
  splitter->setStretchFactor(0, 1);
  splitter->setStretchFactor(1, 2);
  auto* reading = note(q(first.at("reading").get<std::string>()) + QStringLiteral("。") + q(first.at("not_included").get<std::string>()));
  lower->addTab(reading, tr("数え方・入れていない物"));
  reading->setAlignment(Qt::AlignTop);
  reading->setMargin(8);
  layout->addWidget(note(tr("どの値も参考値で、適合を確かめたものではありません。底盤・立上り・地中梁の強さの検討は入っていません。")));
  auto* message = new QLabel;
  message->setObjectName(QStringLiteral("foundationPressureMessage"));
  message->setWordWrap(true);
  layout->addWidget(message);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  layout->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

  // The whole input as the screen shows it, checked (made from nothing: a field emptied is taken away).
  const auto collect = [&, storeyTable = storeys, extraTable = extras] {
    json out = json::object();
    const auto put = [](json& to, const char* key, const json& v) {
      if (!v.is_null()) to[key] = v;
    };
    for (const Single& s : singles) {
      json one = json::object();
      put(one, s.value, numberOf(s.number->text()));
      put(one, "source", wordsOf(s.source->text()));
      if (!one.empty()) out[s.key] = one;
    }
    for (int r = 0; r < storeyTable->rowCount(); ++r) {
      json one = json::object();
      int column = 1;
      for (const char* key : {"q_earthquake_kn", "q_wind_x_kn", "q_wind_y_kn", "height_m"}) put(one, key, numberOf(cell(storeyTable, r, column++)));
      if (!one.empty()) {
        put(one, "source", wordsOf(cell(storeyTable, r, column)));
        out["storeys"][cell(storeyTable, r, 0).toStdString()] = one;
      }
    }
    for (int r = 0; r < extraTable->rowCount(); ++r) {
      json one = json::object();
      put(one, "name", wordsOf(cell(extraTable, r, 0)));
      put(one, "kn", numberOf(cell(extraTable, r, 1)));
      const json x = numberOf(cell(extraTable, r, 2)), y = numberOf(cell(extraTable, r, 3));
      if (!x.is_null() || !y.is_null()) one["at"] = json::array({x, y});
      put(one, "source", wordsOf(cell(extraTable, r, 4)));
      if (!one.empty()) out["extras"].push_back(one);
    }
    return doc::foundationPressureText("{}", out.dump());
  };
  const auto refresh = [&] {
    const auto text = collect();
    message->setText(text ? QString() : userMessage(q(text.error())));
    lower->setEnabled(static_cast<bool>(text));  // the last table that could be made stays, greyed, while a field cannot be read
    if (!text) return;
    const std::string inputs = *text;
    const json report = json::parse(doc::foundationPressureReport(document, &inputs, &answers));
    const auto show = [](QTableWidget* t, const std::vector<QStringList>& rows, int state) {
      t->setRowCount(static_cast<int>(rows.size()));
      for (int r = 0; r < t->rowCount(); ++r)
        for (int c = 0; c < t->columnCount(); ++c) {
          auto* item = new QTableWidgetItem(rows[static_cast<std::size_t>(r)][c]);
          item->setToolTip(item->text());
          if (c == state && (item->text() == tr("参考値を超える") || item->text() == tr("規定外"))) item->setForeground(Qt::red);
          t->setItem(r, c, item);
        }
      t->resizeRowsToContents();
    };
    std::vector<QStringList> rows, weights;
    for (const auto& r : report.at("rows")) rows.push_back({shown(r, "part"), shown(r, "item"), shown(r, "state"), shown(r, "value"), shown(r, "basis")});
    for (const auto& n : report.at("notes")) rows.push_back({tr("注意"), {}, {}, q(n.get<std::string>()), {}});
    for (const auto& region : report.at("regions"))
      for (const auto& p : region.at("parts"))
        weights.push_back({QString::number(region.at("number").get<int>()) + QStringLiteral("　") + shown(region, "name"), shown(p, "part"), shown(p, "name"),
                           QString::number(p.at("share").get<double>() * 100, 'f', 1) + QStringLiteral("%"), QString::number(p.at("kn").get<double>(), 'f', 2), shown(p, "basis")});
    show(results, rows, 2);
    show(parts, weights, -1);
  };
  QTimer later;  // one table for a run of keys
  later.setSingleShot(true);
  later.setInterval(150);
  connect(&later, &QTimer::timeout, &dialog, refresh);
  const QRect room = screen() ? screen()->availableGeometry() : QRect(0, 0, 1280, 800);
  dialog.resize(std::min(1240, room.width() * 9 / 10), std::min(860, room.height() * 9 / 10));
  refresh();
  changed = [&later] { later.start(); };

  connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
    const auto text = collect();
    if (!text) {
      message->setText(userMessage(q(text.error())));
      return;
    }
    json change = json::parse(*text);  // what is no longer there is said as null: the input is changed by its parts
    for (const auto& [key, value] : in.items())
      if (!change.contains(key)) change[key] = nullptr;
      else if (key == "storeys")
        for (const auto& [name, s] : value.items()) (void)s, change[key].contains(name) ? void() : void(change[key][name] = nullptr);
    if (const auto status = doc::setFoundationPressure(modeler_, change.dump()); !status) {
      message->setText(userMessage(q(status.message())));
      return;
    }
    dialog.accept();
  });
  if (dialog.exec() == QDialog::Accepted) setStatus(tr("べた基礎の接地圧の入力を反映しました"));
}

}  // namespace sbr::app
