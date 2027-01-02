// Lane seismic1: see SeismicLoadDialog.h.
#include "SeismicLoadDialog.h"
#include "StatusGuide.h"  // lane uifix3: 「くわしく」
#include "MeaningColors.h"

#include <algorithm>

#include <QAction>
#include <QAbstractButton>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QTabWidget>
#include <QTableWidget>
#include <QTextBrowser>
#include <QTimer>
#include <QVBoxLayout>
#include <nlohmann/json.hpp>

#include "MainWindow.h"
#include "NumberFields.h"
#include "TableColumns.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SeismicLoad.h"

namespace sbr::app {
using json = nlohmann::json;
namespace {
QString q(const std::string& s) { return QString::fromStdString(s); }
QString words(const json& o, const char* key) { return o.contains(key) && o.at(key).is_string() ? q(o.at(key).get<std::string>()) : QString(); }
QString figure(const json& o, const char* key, int digits) {
  return o.contains(key) && o.at(key).is_number() ? QString::number(o.at(key).get<double>(), 'f', digits) : QStringLiteral("―");
}
// A value typed before, as it was typed (no digits lost, none added); empty when there is none.
QString plain(const json& o, const char* key) {
  return o.contains(key) && o.at(key).is_number() ? QString::number(o.at(key).get<double>(), 'g', 12) : QString();
}
QTableWidgetItem* cell(const QString& text, bool right = false, bool editable = false) {
  auto* item = new QTableWidgetItem(text);
  item->setToolTip(text);
  if (right) item->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
  if (!editable) item->setFlags(item->flags() & ~Qt::ItemIsEditable);
  return item;
}
QString textAt(const QTableWidget* t, int row, int column) { return t->item(row, column) ? t->item(row, column)->text().trimmed() : QString(); }
bool editable(const QTableWidget* t, int row, int column) { return t->item(row, column) && (t->item(row, column)->flags() & Qt::ItemIsEditable); }
struct Unreadable {
  QString message;
};
json numberFrom(const QString& text, const QString& what) {
  const auto v = numberFromText(text);
  if (!v) throw Unreadable{QObject::tr("%1「%2」は数で入れます").arg(what, text)};
  return *v;
}
}  // namespace

SeismicLoadDialog::SeismicLoadDialog(MainWindow* window) : InputDialog(window), window_(window) {
  apply = [this] { return applyInputs(); };
  setObjectName(QStringLiteral("seismicLoadDialog"));
  setWindowTitle(tr("建物の重さと地震力（令88条・参考値）"));
  resize(1120, 780);
  auto* layout = new QVBoxLayout(this);
  auto* notice = new DetailNote(tr("モデルの重さから、階ごとの地震力 Qi を出します。参考値で、構造計算書ではありません。"),
                             tr("部位ごとの重さを拾い、Qi ＝ Ci × ΣW（Ci ＝ Z・Rt・Ai・C0）で出します。\n重さの分からない部位がある間は、合計を出さず、足りない物を名指しします。青い文字を押すと、入れる所へ行きます。"), this);
  layout->addWidget(notice);
  const auto table = [this](const char* name, const QStringList& headers) {
    auto* t = new QTableWidget(0, static_cast<int>(headers.size()), this);
    t->setObjectName(QString::fromLatin1(name));
    t->setHorizontalHeaderLabels(headers);
    t->verticalHeader()->hide();
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    return t;
  };
  result_ = table("seismicResult", {tr("階"), tr("その階の重さ W kN"), tr("上からの合計 ΣW kN"), tr("αi"), tr("Ai"), tr("Ci"), tr("層せん断力 Qi kN"),
                                    tr("その階に加わる力 kN"), tr("状態")});
  result_->setMaximumHeight(170);
  layout->addWidget(result_);
  // Lane uxreview2: what is missing right under the results, before the factors and the tables, each with its place to press.
  status_ = new QLabel;
  status_->setObjectName(QStringLiteral("seismicStatus"));
  status_->setWordWrap(true);
  status_->setTextInteractionFlags(Qt::TextBrowserInteraction);
  connect(status_, &QLabel::linkActivated, this, [this](const QString& target) { goTo(target); });
  status_->setAlignment(Qt::AlignTop | Qt::AlignLeft);
  auto* scroll = new QScrollArea(this);  // the list of what is missing can be long: never pushes the tables out
  scroll->setWidget(status_);
  scroll->setWidgetResizable(true);
  scroll->setFixedHeight(150);
  layout->addWidget(scroll);

  factors_ = new QLabel(this);
  factors_->setObjectName(QStringLiteral("seismicFactors"));
  factors_->setWordWrap(true);
  factors_->setTextInteractionFlags(Qt::TextSelectableByMouse);
  layout->addWidget(factors_);
  tabs_ = new QTabWidget(this);
  tabs_->setObjectName(QStringLiteral("seismicTabs"));
  layout->addWidget(tabs_, 1);

  parts_ = table("seismicParts", {tr("どの階へ"), tr("部位"), tr("量"), tr("単位の重さ"), tr("重さ kN"), tr("名前"), tr("根拠")});
  tabs_->addTab(parts_, tr("重さの拾い出し"));

  auto* page = new QWidget(this);
  auto* form = new QFormLayout;
  auto* box = new QVBoxLayout(page);
  box->addLayout(form);
  soil_ = new QComboBox(page);
  soil_->setObjectName(QStringLiteral("seismicSoil"));
  soil_->addItem(tr("未入力"), 0);
  soil_->addItem(tr("第一種地盤（岩盤・硬質砂れき層など。Tc 0.4 秒）"), 1);
  soil_->addItem(tr("第二種地盤（第一種・第三種以外。Tc 0.6 秒）"), 2);
  soil_->addItem(tr("第三種地盤（腐植土・泥土などの深い沖積層、新しい埋立て。Tc 0.8 秒）"), 3);
  soil_->setToolTip(tr("昭和55年建設省告示第1793号 第二の表。周期 T が 0.4 秒より短い家は、どの種別でも Rt ＝ 1 なので、未入力でも計算します"));
  soilSource_ = new QLineEdit(page);
  soilSource_->setObjectName(QStringLiteral("seismicSoilSource"));
  soilSource_->setPlaceholderText(tr("出典（地盤調査の報告書など。種別を選んだ時は必須）"));
  auto* soilRow = new QHBoxLayout;
  soilRow->addWidget(soil_);
  soilRow->addWidget(soilSource_, 1);
  form->addRow(tr("地盤の種別"), soilRow);
  soft_ = new QComboBox(page);
  soft_->setObjectName(QStringLiteral("seismicSoftGround"));
  soft_->addItem(tr("未入力"), QString());
  soft_->addItem(tr("区域ではない（C0 ＝ 0.2）"), QStringLiteral("no"));
  soft_->addItem(tr("区域の中（C0 ＝ 0.3）"), QStringLiteral("yes"));
  form->addRow(tr("地盤が著しく軟弱な区域（令88条2項）"), soft_);
  height_ = new QLineEdit(page);
  height_->setObjectName(QStringLiteral("seismicHeight"));
  form->addRow(tr("建築物の高さ h（m）"), height_);
  snow_ = new QComboBox(page);
  snow_->setObjectName(QStringLiteral("seismicHeavySnow"));
  snow_->addItem(tr("地域の値を使う"), QString());
  snow_->addItem(tr("多雪区域ではない"), QStringLiteral("no"));
  snow_->addItem(tr("多雪区域"), QStringLiteral("yes"));
  snowSource_ = new QLineEdit(page);
  snowSource_->setObjectName(QStringLiteral("seismicHeavySnowSource"));
  snowSource_->setPlaceholderText(tr("出典（特定行政庁の細則など。選んだ時は必須）"));
  auto* snowRow = new QHBoxLayout;
  snowRow->addWidget(snow_);
  snowRow->addWidget(snowSource_, 1);
  form->addRow(tr("多雪区域（令86条2項）"), snowRow);
  auto* othersNote = new QLabel(tr("令84条の表に行が無い部位（今のモデルに有る物だけ）。値と出典を入れます。ほかの値に含めた時は 0 と、その事を出典に書きます。"), page);
  othersNote->setWordWrap(true);
  box->addWidget(othersNote);
  others_ = table("seismicOthers", {tr("部位"), tr("どの階へ"), tr("量（モデルから）"), tr("値"), tr("値の単位"), tr("値の出典")});
  box->addWidget(others_, 2);
  auto* storeyNote = new QLabel(tr("階ごとの、その他の荷重（重い設備など）と、多雪区域の積雪荷重。壁量計算の入力に有る値はそちらを使い、ここでは直せません。"), page);
  storeyNote->setWordWrap(true);
  box->addWidget(storeyNote);
  storeys_ = table("seismicStoreys", {tr("階"), tr("その他の荷重 kN"), tr("出典"), tr("積雪荷重 kN"), tr("出典")});
  storeys_->setMinimumHeight(100);
  for (QTableWidget* t : {parts_, others_, storeys_}) t->horizontalHeader()->setStretchLastSection(true);
  box->addWidget(storeys_, 1);
  others_->setMinimumHeight(120);
  auto* pageScroll = new QScrollArea(this);  // lane uxreview2: on a small screen the inputs scroll, the buttons stay
  pageScroll->setWidgetResizable(true);
  pageScroll->setFrameShape(QFrame::NoFrame);
  pageScroll->setWidget(page);
  tabs_->addTab(pageScroll, tr("足りない値の入力"));
  pageScroll->setObjectName(QStringLiteral("seismicInputsPage"));

  working_ = new QTextBrowser(this);
  working_->setObjectName(QStringLiteral("seismicWorking"));
  tabs_->addTab(working_, tr("計算の過程と根拠"));

  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
  buttons->button(QDialogButtonBox::Close)->setText(tr("閉じる"));
  auto* apply = buttons->addButton(tr("入れた値で計算"), QDialogButtonBox::ActionRole);
  apply->setObjectName(QStringLiteral("seismicApply"));
  auto* loads = buttons->addButton(tr("屋根・壁・天井・床の荷重..."), QDialogButtonBox::ActionRole);
  loads->setObjectName(QStringLiteral("seismicOpenLoads"));
  auto* region = buttons->addButton(tr("地域の値（Z・積雪）..."), QDialogButtonBox::ActionRole);
  region->setObjectName(QStringLiteral("seismicOpenRegion"));
  layout->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
  connect(apply, &QPushButton::clicked, this, [this] { applyInputs(); });
  // What is typed here is kept first: the other window's change makes the fields again.
  connect(loads, &QPushButton::clicked, this, [this] {
    goTo(QStringLiteral("structure:7"));
  });
  connect(region, &QPushButton::clicked, this, [this] {
    goTo(QStringLiteral("site_values"));
  });
  reload();
}

void SeismicLoadDialog::reload() {
  const json r = json::parse(doc::seismicForceReport(window_->modeler().document()));
  const json in = r.value("inputs", json::object());
  const json& storeys = r.at("storeys");
  result_->setRowCount(0);
  parts_->setRowCount(0);
  QString working;
  for (std::size_t k = storeys.size(); k-- > 0;) {  // the top storey first, as the calculations are written
    const json& s = storeys.at(k);
    const int row = result_->rowCount();
    result_->insertRow(row);
    result_->setItem(row, 0, cell(words(s, "name")));
    const std::vector<std::pair<const char*, int>> columns = {{"w_kn", 2}, {"sum_kn", 2}, {"alpha", 3}, {"ai", 3}, {"ci", 3}, {"qi_kn", 2}, {"pi_kn", 2}};
    for (std::size_t c = 0; c < columns.size(); ++c) result_->setItem(row, static_cast<int>(c) + 1, cell(figure(s, columns[c].first, columns[c].second), true));
    result_->setItem(row, 8, cell(s.at("status") == "ok" ? tr("参考値") : tr("未評価")));
    if (s.at("status") != "ok") showMeaning(result_->item(row, 8), Meaning::Unrated);  // lane uiwin5
    for (const json& p : s.at("parts")) {
      const int at = parts_->rowCount();
      parts_->insertRow(at);
      const QString unit = words(p, "amount_unit");
      const bool known = p.at("kn").is_number();
      const int digits = unit == QStringLiteral("㎥") ? 3 : unit == QStringLiteral("㎡") ? 2 : 0;
      const QStringList cells = {words(s, "name"), words(p, "part"), p.at("amount").is_number() ? figure(p, "amount", digits) + QStringLiteral(" ") + unit : QString(),
                                 p.at("unit_weight").is_number() ? plain(p, "unit_weight") + QStringLiteral(" ") + words(p, "unit_weight_unit") : QString(),
                                 known ? figure(p, "kn", 2) : tr("未入力"), words(p, "name"), words(p, "basis")};
      for (int c = 0; c < cells.size(); ++c) {
        auto* item = cell(cells[c], c >= 2 && c <= 4);
        if (!known) item->setForeground(meaningText(Meaning::Attention));
        if (!known && c == 4) showMeaning(item, Meaning::Attention);  // 「未入力」
        parts_->setItem(at, c, item);
      }
    }
    working += QStringLiteral("【") + words(s, "name") + QStringLiteral("】\n");
    for (const json& l : s.at("lines")) working += QStringLiteral("　") + q(l.get<std::string>()) + QStringLiteral("\n");
    for (const json& l : s.at("missing")) working += tr("　足りない物：") + wordsForPerson(q(l.get<std::string>())) + QStringLiteral("\n");
  }
  const json& f = r.at("factors");
  QStringList lines;
  const auto line = [&](const char* key, const QString& name) {
    const json& j = f.at(key);
    if (!j.contains("missing")) lines << name + wordsForPerson(words(j, "text"));  // what is missing is named above, once
  };
  lines << (f.at("z").at("value").is_number() ? QStringLiteral("Z = ") + figure(f.at("z"), "value", 1) + QStringLiteral("（") + words(f.at("z"), "text") + QStringLiteral("）")
                                              : QString());
  if (!words(f.at("t"), "text").isEmpty()) lines << tr("周期　") + words(f.at("t"), "text") + tr("、h は ") + wordsForPerson(words(f.at("height"), "text"));
  line("rt", QString());
  line("c0", QString());
  line("heavy_snow", tr("積雪　"));
  lines.removeAll(QString());
  factors_->setText(lines.join(QStringLiteral("\n")));
  working += QStringLiteral("\n") + lines.join(QStringLiteral("\n")) + QStringLiteral("\n\n");
  for (const char* key : {"reading", "not_included", "basis", "notice"}) working += wordsForPerson(words(r, key)) + QStringLiteral("\n");
  working_->setPlainText(working);

  // The fields.
  const json soil = in.value("soil", json::object());
  soil_->setCurrentIndex(std::max(0, soil_->findData(soil.value("type", 0))));
  soilSource_->setText(words(soil, "source"));
  soft_->setCurrentIndex(!in.contains("soft_ground") ? 0 : in.at("soft_ground").get<bool>() ? 2 : 1);
  soft_->setToolTip(wordsForPerson(words(f.at("c0"), f.at("c0").contains("missing") ? "missing" : "text")));
  height_->setText(plain(in, "height_m"));
  height_->setPlaceholderText(f.at("height").at("value").is_number() ? tr("空ける：%1 m（%2）").arg(figure(f.at("height"), "value", 3), wordsForPerson(words(f.at("height"), "text"))) : tr("地盤面からの高さ"));
  const json snow = in.value("heavy_snow", json::object());
  snow_->setCurrentIndex(!snow.contains("is") ? 0 : snow.at("is").get<bool>() ? 2 : 1);
  snowSource_->setText(words(snow, "source"));
  others_->setRowCount(0);
  for (const json& o : r.at("others")) {
    const int row = others_->rowCount();
    others_->insertRow(row);
    auto* name = cell(words(o, "label") + (words(o, "what").isEmpty() ? QString() : QStringLiteral("：") + words(o, "what")));
    name->setData(Qt::UserRole, words(o, "key"));
    others_->setItem(row, 0, name);
    QStringList where;
    for (const json& s : o.at("storeys")) where << q(s.get<std::string>());
    others_->setItem(row, 1, cell(where.join(QStringLiteral("・"))));
    const QString unit = words(o, "amount_unit");
    others_->setItem(row, 2, cell(figure(o, "amount", unit == QStringLiteral("㎥") ? 3 : unit == QStringLiteral("㎡") ? 2 : 0) + QStringLiteral(" ") + unit, true));
    const bool given = o.at("from") == "given";
    auto* value = cell(given ? plain(o, "value") : QString(), true, true);
    if (o.at("from") == "default") value->setToolTip(tr("空ける：") + words(o, "text"));
    others_->setItem(row, 3, value);
    others_->setItem(row, 4, cell(words(o, "unit")));
    auto* source = cell(words(o, "source"), false, true);
    if (o.at("from") == "default") source->setToolTip(tr("空ける：") + words(o, "text"));
    others_->setItem(row, 5, source);
  }
  storeys_->setRowCount(0);
  const json& own = r.at("storey_inputs");
  for (std::size_t k = own.size(); k-- > 0;) {
    const json& s = own.at(k);
    const int row = storeys_->rowCount();
    storeys_->insertRow(row);
    storeys_->setItem(row, 0, cell(words(s, "name")));
    int c = 1;
    for (const auto& [kn, source, from] : {std::tuple{"extra_kn", "extra_source", "extra_from"}, std::tuple{"snow_kn", "snow_source", "snow_from"}}) {
      const bool wall = s.at(from) == "wall";
      storeys_->setItem(row, c, cell(plain(s, kn), true, !wall));
      storeys_->setItem(row, c + 1, cell((wall ? tr("壁量計算の入力：") : QString()) + words(s, source), false, !wall));
      c += 2;
    }
  }
  for (QTableWidget* t : {result_, parts_, others_, storeys_}) fitColumnsToContents(t);
  storeys_->setColumnWidth(2, std::max(storeys_->columnWidth(2), 300));
  parts_->setColumnWidth(1, std::min(parts_->columnWidth(1), 300));  // the weights stay in sight; the whole text is in the tooltip
  result_->setFixedHeight(std::min(170, result_->horizontalHeader()->sizeHint().height() + 4 + result_->rowCount() * result_->verticalHeader()->defaultSectionSize()));

  QStringList missing, after;
  for (const json& m : r.at("missing")) missing << q(m.get<std::string>());
  for (const json& m : r.at("notes")) after << tr("確かめる事：") + q(m.get<std::string>());
  after << words(r, "not_included");
  status_->setText(missingAsLinks(missing.isEmpty() ? tr("全部の階の地震力が出ました（参考値）。") : tr("地震力は未評価です。足りない物 %1 件：").arg(missing.size()), missing, after));
  keepAsSaved();
}

void SeismicLoadDialog::goTo(const QString& target) {
  if (target.startsWith(QStringLiteral("field:"))) {
    goToField(this, target.mid(6));
    return;
  }
  if (!applyInputs()) return;  // the other window's change makes the fields again: what is typed is kept first
  if (target == QStringLiteral("frame")) {  // it is previewed in the 3D view: this window makes way for it
    accept();
    QTimer::singleShot(0, window_, [window = window_] {
      if (auto* action = window->findChild<QAction*>(QStringLiteral("timberFrameAction"))) action->trigger();
    });
    return;
  }
  const QString why = window_->openInputPlace(target);
  reload();
  if (!why.isEmpty()) status_->setText(QStringLiteral("<div>") + meaningSpan(Meaning::Bad, marked(Meaning::Bad, why)) + QStringLiteral("</div>") + status_->text());
}

json SeismicLoadDialog::changes() const {
  json c = json::object();
  c["soil"] = nullptr;
  if (const int type = soil_->currentData().toInt()) c["soil"] = {{"type", type}, {"source", soilSource_->text().trimmed().toStdString()}};
  const QString soft = soft_->currentData().toString();
  c["soft_ground"] = soft.isEmpty() ? json(nullptr) : json(soft == QStringLiteral("yes"));
  c["height_m"] = height_->text().trimmed().isEmpty() ? json(nullptr) : numberFrom(height_->text(), tr("建築物の高さ"));
  const QString snow = snow_->currentData().toString();
  c["heavy_snow"] = nullptr;
  if (!snow.isEmpty()) c["heavy_snow"] = {{"is", snow == QStringLiteral("yes")}, {"source", snowSource_->text().trimmed().toStdString()}};
  json others = json::object(), storeys = json::object();
  for (int r = 0; r < others_->rowCount(); ++r) {
    const std::string key = others_->item(r, 0)->data(Qt::UserRole).toString().toStdString();
    const QString value = textAt(others_, r, 3), source = textAt(others_, r, 5);
    if (value.isEmpty() && !source.isEmpty()) throw Unreadable{tr("「%1」に出典だけが入っています。値も入れます").arg(textAt(others_, r, 0))};
    others[key] = nullptr;
    if (!value.isEmpty()) others[key] = {{"value", numberFrom(value, textAt(others_, r, 0))}, {"source", source.toStdString()}};
  }
  // Only the cells of this window: what the wall quantity has is not written here (a value typed here before stays).
  const json before = json::parse(window_->modeler().document().settings().seismicInputs, nullptr, false).value("storeys", json::object());
  for (int r = 0; r < storeys_->rowCount(); ++r) {
    const std::string name = textAt(storeys_, r, 0).toStdString();
    json row = json::object();
    for (const auto& [column, kn, source] : {std::tuple{1, "extra_kn", "extra_source"}, std::tuple{3, "snow_kn", "snow_source"}}) {
      if (!editable(storeys_, r, column)) {
        if (before.contains(name) && before.at(name).contains(kn)) row[kn] = before.at(name).at(kn), row[source] = before.at(name).at(source);
        continue;
      }
      const QString value = textAt(storeys_, r, column);
      if (value.isEmpty()) {
        if (!textAt(storeys_, r, column + 1).isEmpty()) throw Unreadable{tr("「%1」に出典だけが入っています。値も入れます").arg(textAt(storeys_, r, 0))};
        continue;
      }
      row[kn] = numberFrom(value, textAt(storeys_, r, 0));
      row[source] = textAt(storeys_, r, column + 1).toStdString();
    }
    storeys[name] = row.empty() ? json(nullptr) : row;
  }
  c["others"] = others;
  c["storeys"] = storeys;
  return c;
}

bool SeismicLoadDialog::applyInputs() {
  const auto refuse = [&](const QString& why) {
    status_->setText(meaningSpan(Meaning::Bad, marked(Meaning::Bad, tr("入れた値を受け取れません：%1").arg(wordsForPerson(why)))));
    return false;
  };
  try {
    // A cell still being typed in is part of what is on the window.
    for (QTableWidget* t : {others_, storeys_})
      if (auto* item = t->currentItem(); item && t->isPersistentEditorOpen(item)) t->closePersistentEditor(item);
    auto& modeler = window_->modeler();
    const auto text = doc::seismicInputsText(modeler.document().settings().seismicInputs, changes().dump());
    if (!text) return refuse(q(text.error()));
    if (const auto done = modeler.setSeismicInputs(*text); !done) return refuse(q(done.message()));
  } catch (const Unreadable& u) {
    return refuse(u.message);
  }
  reload();
  return true;
}

void SeismicLoadDialog::showInputs() {
  if (auto* page = findChild<QWidget*>(QStringLiteral("seismicInputsPage"))) tabs_->setCurrentWidget(page);
}

}  // namespace sbr::app
