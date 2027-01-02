// Lane ground2 (docs/lanes/ground2.md): the allowable stresses of the ground, the rebar and the concrete (令93・90・91条) and the contact
// pressure compared with the ground's (ツール › 基礎). What the person writes is above, the table of what comes out below, made again as
// they write; OK keeps it in one undo step. Nothing is filled in for them: an empty field is 未入力.
#include <QComboBox>
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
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
#include <vector>

#include <nlohmann/json.hpp>

#include "InputLinks.h"
#include "MeaningColors.h"
#include "MainWindow.h"
#include "Messages.h"
#include "TableColumns.h"
#include "sbr/doc/GroundStress.h"
#include "sbr/doc/StructuralChain.h"

namespace sbr::app {
namespace {
using nlohmann::json;
QString q(const std::string& s) { return QString::fromStdString(s); }

// One input: where it is kept (section, group inside it or "") and how it is read; a number that cannot be read stays as the words
// written, so the check names the field instead of the value being dropped.
struct Entry {
  std::string section, group, key;
  std::function<json()> read;  // null: nothing given
};
json numberOf(const QString& text) {
  const QString t = text.trimmed();
  if (t.isEmpty()) return nullptr;
  bool ok = false;
  const double v = t.toDouble(&ok);
  return ok ? json(v) : json(t.toStdString());
}
json wordsOf(const QString& text) {
  const QString t = text.trimmed();
  return t.isEmpty() ? json() : json(t.toStdString());
}
json at(const json& in, const std::string& section, const std::string& group, const std::string& key) {
  const json* j = &in;
  for (const std::string* k : {&section, &group, &key}) {
    if (k->empty()) continue;
    if (!j->is_object() || !j->contains(*k)) return nullptr;
    j = &j->at(*k);
  }
  return *j;
}
QString shown(const json& v) {
  if (v.is_number()) return QString::number(v.get<double>(), 'g', 10);
  return v.is_string() ? q(v.get<std::string>()) : QString();
}
}  // namespace

void MainWindow::showGroundStressDialog() {
  const doc::FoundationContact contact = doc::foundationContactOf(modeler_.document());  // measured once: only the inputs change here
  const doc::BuildingWeight weight = doc::StructuralChain(modeler_.document()).groundWeight();  // lane struct1: the same answer as the list's
  const std::string before = modeler_.document().settings().groundStress;
  const json in = json::parse(before, nullptr, false);
  const json choices = json::parse(doc::groundStressReport(modeler_.document(), nullptr, &contact)).at("choices");

  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("groundStressDialog"));
  dialog.setWindowTitle(tr("地盤・鉄筋・コンクリートの許容応力度と接地圧（参考値）"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* splitter = new QSplitter(Qt::Vertical, &dialog);
  layout->addWidget(splitter, 1);
  auto* tabs = new QTabWidget;
  tabs->setObjectName(QStringLiteral("groundStressTabs"));
  splitter->addWidget(tabs);

  std::vector<Entry> entries;
  std::function<void()> changed = [] {};
  const auto note = [](const QString& text) {
    auto* label = new QLabel(text);
    label->setWordWrap(true);
    return label;
  };
  const auto name = [](const std::string& section, const std::string& group, const std::string& key) {
    return QStringLiteral("gs_") + q(section) + (group.empty() ? QString() : QStringLiteral("_") + q(group)) + QStringLiteral("_") + q(key);
  };
  const auto edit = [&](QFormLayout* form, const QString& label, const char* section, const char* group, const char* key, bool isNumber,
                        const QString& hint = {}) {
    auto* e = new QLineEdit(shown(at(in, section, group, key)));
    e->setObjectName(name(section, group, key));
    e->setPlaceholderText(hint);
    form->addRow(label, e);
    entries.push_back({section, group, key, [e, isNumber] { return isNumber ? numberOf(e->text()) : wordsOf(e->text()); }});
    connect(e, &QLineEdit::textChanged, &dialog, [&changed] { changed(); });
  };
  const auto combo = [&](QFormLayout* form, const QString& label, const char* section, const char* group, const char* key,
                         const std::vector<std::pair<QString, QString>>& items) {
    auto* c = new QComboBox;
    c->setObjectName(name(section, group, key));
    for (const auto& [text, data] : items) c->addItem(text, data);
    c->setCurrentIndex(std::max(0, c->findData(shown(at(in, section, group, key)))));
    form->addRow(label, c);
    entries.push_back({section, group, key, [c] { return wordsOf(c->currentData().toString()); }});
    connect(c, &QComboBox::currentIndexChanged, &dialog, [&changed] { changed(); });
    return c;
  };
  const auto page = [&](const QString& title) {
    auto* inner = new QWidget;
    auto* form = new QFormLayout(inner);
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(inner);
    tabs->addTab(scroll, title);
    return form;
  };
  const QString source = tr("出典"), sourceHint = tr("何か入れた時は必須（報告書・設計図書の名前など）");
  const QString kn = tr("kN");

  {
    auto* form = page(tr("地盤"));
    form->addRow(note(tr("SWS の表・報告書の長期許容応力度・地盤改良は「申請 › 構造・材料の入力 › 基礎・地盤」の値を使います。ここでは、ほかの求め方と短期の値を足します。")));
    combo(form, tr("接地圧と比べる値"), "ground", "", "use",
          {{tr("自動（報告書の値が先。無くて、出せる値が 1 つだけならその値）"), QString()},
           {tr("報告書の値"), QStringLiteral("given")},
           {tr("令93条の表の値"), QStringLiteral("table")},
           {tr("土質試験から（告示1113号 第2(1)項）"), QStringLiteral("soil_test")},
           {tr("平板載荷試験から（同(2)項）"), QStringLiteral("plate_test")},
           {tr("SWS 試験から（同(3)項）"), QStringLiteral("sws")}});
    combo(form, tr("地震時の液状化のおそれ"), "ground", "", "liquefaction",
          {{tr("未入力"), QString()}, {tr("ない"), QStringLiteral("none")}, {tr("ある"), QStringLiteral("possible")}});
    edit(form, tr("液状化の判断の出典"), "ground", "", "liquefaction_source", false, sourceHint);
    edit(form, tr("報告書の値の短期（kN/m²）"), "ground", "given_short", "kn_m2", true, tr("長期の 2 倍とは限らないので、自動では入れません"));
    edit(form, source, "ground", "given_short", "source", false, sourceHint);
    form->addRow(note(tr("令93条の表：地盤の種類が調査で分かっている時だけ選びます。")));
    std::vector<std::pair<QString, QString>> rows{{tr("未入力"), QString()}};
    for (const auto& r : choices.at("ground_rows"))
      rows.push_back({q(r.at("name").get<std::string>()) + tr("　長期 %1 kN/m²").arg(r.at("long_kn_m2").get<double>()), q(r.at("id").get<std::string>())});
    combo(form, tr("地盤の種類"), "ground", "table", "row", rows);
    edit(form, source, "ground", "table", "source", false, sourceHint);
  }
  {
    auto* form = page(tr("土質試験"));
    form->addRow(note(tr("告示1113号 第2(1)項。粘着力と摩擦角（土のくっつく力とすべりにくさ）から、地盤が支えられる力を出します。")));
    edit(form, tr("粘着力 C（kN/m²）"), "ground", "soil_test", "c_kn_m2", true);
    edit(form, tr("内部摩擦角 φ（°）"), "ground", "soil_test", "phi_deg", true);
    edit(form, tr("底より下の土の重さ γ1（kN/m³）"), "ground", "soil_test", "gamma1_kn_m3", true, tr("地下水より下は水中単位体積重量"));
    edit(form, tr("底より上の土の平均の重さ γ2（kN/m³）"), "ground", "soil_test", "gamma2_kn_m3", true, tr("地下水より下は水中単位体積重量"));
    edit(form, tr("底の深さ Df（m）"), "ground", "soil_test", "df_m", true, tr("近くの最低の地盤面から"));
    combo(form, tr("底の形"), "ground", "soil_test", "shape",
          {{tr("未入力"), QString()}, {tr("円形以外"), QStringLiteral("other")}, {tr("円形"), QStringLiteral("circle")}});
    edit(form, tr("短辺・短径 B（m）"), "ground", "soil_test", "b_m", true);
    edit(form, tr("長辺・長径 L（m）"), "ground", "soil_test", "l_m", true, tr("円形なら要りません"));
    edit(form, tr("長期の荷重の傾き θ（°）"), "ground", "soil_test", "theta_long_deg", true, tr("鉛直なら 0"));
    edit(form, tr("短期の荷重の傾き θ（°）"), "ground", "soil_test", "theta_short_deg", true, tr("水平の力がある時の、鉛直からの角度"));
    edit(form, source, "ground", "soil_test", "source", false, sourceHint);
  }
  {
    auto* form = page(tr("平板載荷試験"));
    form->addRow(note(tr("告示1113号 第2(2)項。降伏の 1/2 と極限の 1/3 の小さい方を使うので、両方の値が要ります。")));
    edit(form, tr("降伏荷重度（kN/m²）"), "ground", "plate_test", "yield_kn_m2", true);
    edit(form, tr("極限応力度（kN/m²）"), "ground", "plate_test", "ultimate_kn_m2", true);
    std::vector<std::pair<QString, QString>> soils{{tr("未入力"), QString()}};
    for (const auto& r : choices.at("plate_soils")) soils.push_back({q(r.at("name").get<std::string>()), q(r.at("id").get<std::string>())});
    combo(form, tr("底の下の地盤"), "ground", "plate_test", "soil", soils);
    edit(form, tr("底より上の土の平均の重さ γ2（kN/m³）"), "ground", "plate_test", "gamma2_kn_m3", true, tr("地下水より下は水中単位体積重量"));
    edit(form, tr("底の深さ Df（m）"), "ground", "plate_test", "df_m", true, tr("近くの最低の地盤面から"));
    edit(form, source, "ground", "plate_test", "source", false, sourceHint);
  }
  {
    auto* form = page(tr("鉄筋・コンクリート"));
    form->addRow(note(tr("空なら、基礎の配筋の入力（ツール › 基礎 › 配筋・人通口）の種類と強度を使います。")));
    std::vector<std::pair<QString, QString>> grades{{tr("配筋の入力のとおり"), QString()}};
    for (const auto& r : choices.at("rebar_grades")) {
      const QString id = q(r.at("id").get<std::string>());
      grades.push_back({tr("%1　基準強度 F %2").arg(id).arg(r.at("f_n_mm2").get<double>()), id});
    }
    // A name the notice's table does not have (given by the AI) stays as it is until another is chosen.
    if (const QString now = shown(at(in, "rebar", "", "grade"));
        std::none_of(grades.begin(), grades.end(), [&](const auto& g) { return g.second == now; }))
      grades.push_back({now, now});
    combo(form, tr("鉄筋の種類"), "rebar", "", "grade", grades);
    edit(form, source, "rebar", "", "source", false, sourceHint);
    edit(form, tr("コンクリートの設計基準強度（N/mm²）"), "concrete", "", "fc_n_mm2", true);
    auto* light = new QCheckBox(tr("軽量骨材を使う"));
    light->setObjectName(QStringLiteral("gs_concrete_lightweight"));
    light->setChecked(at(in, "concrete", "", "lightweight") == json(true));
    form->addRow(QString(), light);
    entries.push_back({"concrete", "", "lightweight", [light] { return light->isChecked() ? json(true) : json(); }});
    connect(light, &QCheckBox::toggled, &dialog, [&changed] { changed(); });
    edit(form, tr("特定行政庁の規則の上限（N/mm²）"), "concrete", "", "fc_cap_n_mm2", true, tr("令91条2項。規則がある時だけ"));
    edit(form, source, "concrete", "", "source", false, sourceHint);
  }
  auto* parts = new QTableWidget(0, 5);
  parts->setObjectName(QStringLiteral("groundStressParts"));
  {
    auto* form = page(tr("重さ・接地圧"));
    form->addRow(note(tr("接地圧（基礎の底が地盤を押す力）＝ 重さ ÷ 底の面積。面積はモデルの基礎の形から読みます。重さは設計者の計算の値を入れます。")));
    edit(form, tr("基礎より上の建物、長期（kN）"), "loads", "", "building_long_kn", true, tr("固定荷重＋積載荷重（多雪区域は積雪時も）"));
    edit(form, tr("基礎より上の建物、短期（kN）"), "loads", "", "building_short_kn", true, tr("積雪・暴風・地震の組合せで大きい方"));
    edit(form, tr("基礎の重さ（kN）"), "loads", "", "foundation_kn", true, tr("これか、下の単位の重さのどちらか"));
    edit(form, tr("鉄筋コンクリートの単位の重さ（kN/m³）"), "loads", "", "concrete_unit_kn_m3", true, tr("モデルの基礎の体積に掛けます"));
    edit(form, tr("底盤の上の土の重さ（kN）"), "loads", "", "soil_kn", true, tr("布基礎では必須（無ければ 0）"));
    edit(form, source, "loads", "", "source", false, sourceHint);
    parts->setHorizontalHeaderLabels({tr("部分（例：X1 通り 1 m）"), tr("底の面積 m²"), tr("長期の力 %1").arg(kn), tr("短期の力 %1").arg(kn), tr("出典")});
    const auto addPart = [parts](const json& p) {
      const int row = parts->rowCount();
      parts->insertRow(row);
      int column = 0;
      for (const char* key : {"name", "area_m2", "long_kn", "short_kn", "source"})
        parts->setItem(row, column++, new QTableWidgetItem(p.contains(key) ? shown(p.at(key)) : QString()));
    };
    if (const json given = at(in, "loads", "", "parts"); given.is_array())
      for (const auto& p : given) addPart(p);
    parts->setFixedHeight(130);  // 下のボタンが、スクロールしなくても見える高さ
    parts->horizontalHeader()->setStretchLastSection(true);
    form->addRow(note(tr("線や部分ごとに見る時：その部分にかかる力（基礎と土の重さも入れた値）と底の面積を入れます。")));
    form->addRow(parts);
    auto* add = new QPushButton(tr("部分の行を足す"));
    add->setObjectName(QStringLiteral("groundStressPartAdd"));
    auto* remove = new QPushButton(tr("選んだ行を消す"));
    auto* buttons = new QHBoxLayout;
    buttons->addWidget(add);
    buttons->addWidget(remove);
    buttons->addStretch();
    form->addRow(buttons);
    connect(add, &QPushButton::clicked, &dialog, [addPart] { addPart(json::object()); });
    connect(remove, &QPushButton::clicked, &dialog, [parts, &changed] {
      parts->removeRow(parts->currentRow());
      changed();
    });
    connect(parts, &QTableWidget::itemChanged, &dialog, [&changed] { changed(); });
    entries.push_back({"loads", "", "parts", [parts] {
                         json list = json::array();
                         for (int r = 0; r < parts->rowCount(); ++r) {
                           json p = json::object();
                           int column = 0;
                           for (const char* key : {"name", "area_m2", "long_kn", "short_kn", "source"}) {
                             const auto* item = parts->item(r, column);
                             const QString text = item ? item->text() : QString();
                             if (const json v = column >= 1 && column <= 3 ? numberOf(text) : wordsOf(text); !v.is_null()) p[key] = v;
                             ++column;
                           }
                           if (!p.empty()) list.push_back(p);
                         }
                         return list.empty() ? json() : list;
                       }});
  }

  auto* lower = new QWidget;
  auto* lowerLayout = new QVBoxLayout(lower);
  lowerLayout->setContentsMargins(0, 0, 0, 0);
  auto* results = new QTableWidget(0, 5);
  results->setObjectName(QStringLiteral("groundStressResults"));
  results->setHorizontalHeaderLabels({tr("区分"), tr("項目"), tr("状態"), tr("内容"), tr("根拠")});
  results->verticalHeader()->hide();
  results->setEditTriggers(QAbstractItemView::NoEditTriggers);
  results->setSelectionBehavior(QAbstractItemView::SelectRows);
  lowerLayout->addWidget(results, 1);
  // Lane uxreview2: from a row that is 未入力 to where it is typed (a tab above, or 構造・材料の入力).
  auto* go = new QPushButton(tr("選んだ行の値を入れる所へ（行のダブルクリックでも）"));
  go->setObjectName(QStringLiteral("groundStressGo"));
  go->setAutoDefault(false);
  lowerLayout->addWidget(go, 0, Qt::AlignLeft);
  lowerLayout->addWidget(note(tr("どの値も参考値で、適合を確かめたものではありません。接地圧は平均の値です。底盤・立上りの曲げとせん断、沈下の計算は入っていません。")));
  splitter->addWidget(lower);
  splitter->setStretchFactor(0, 1);
  splitter->setStretchFactor(1, 1);
  splitter->setChildrenCollapsible(false);

  auto* message = new QLabel;
  message->setObjectName(QStringLiteral("groundStressMessage"));
  message->setWordWrap(true);
  layout->addWidget(message);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("入力を保存"));
  layout->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

  // The whole input as the screen shows it, checked (made from nothing: a field emptied is taken away).
  const auto collect = [&entries] {
    json out = json::object();
    for (const Entry& e : entries) {
      const json v = e.read();
      if (v.is_null()) continue;
      json& section = out[e.section];
      (e.group.empty() ? section : section[e.group])[e.key] = v;
    }
    return doc::groundStressText("{}", out.dump());
  };
  const auto refresh = [&] {
    const auto text = collect();
    message->setText(text ? QString() : userMessage(q(text.error())));
    results->setEnabled(static_cast<bool>(text));  // the last table that could be made stays, greyed, while a field cannot be read
    if (!text) return;
    const std::string inputs = *text;
    const json rows = json::parse(doc::groundStressReport(modeler_.document(), &inputs, &contact, &weight)).at("rows");
    results->setRowCount(static_cast<int>(rows.size()));
    int row = 0;
    for (const auto& r : rows) {
      int column = 0;
      for (const char* key : {"part", "item", "state", "value", "basis"}) {
        auto* item = new QTableWidgetItem(wordsForPerson(q(r.at(key).get<std::string>())));
        item->setToolTip(item->text());
        if (column == 2)
          if (const auto meaning = meaningOfState(item->text())) showMeaning(item, *meaning);
        results->setItem(row, column++, item);
      }
      ++row;
    }
    results->resizeRowsToContents();
  };
  QTimer later;  // one table for a run of keys
  later.setSingleShot(true);
  later.setInterval(120);
  connect(&later, &QTimer::timeout, &dialog, refresh);
  refresh();
  changed = [&later] { later.start(); };
  const auto goTo = [&](int row) {
    if (row < 0) return message->setText(tr("下の表で「未入力」の行を選んでから押します"));
    QStringList cells;
    for (int c : {0, 1, 3}) cells << results->item(row, c)->text();
    const auto places = inputPlacesOf(cells.at(0) + QStringLiteral("・") + cells.at(1) + QStringLiteral("：") + cells.at(2));
    if (places.empty()) return message->setText(tr("「%1」は、入れる値を待っている行ではありません").arg(cells.at(1)));
    const QString target = places.front().target;
    if (target.startsWith(QStringLiteral("field:"))) {
      goToField(&dialog, target.mid(6));
      return;
    }
    const QString why = openInputPlace(target);
    refresh();
    if (!why.isEmpty()) message->setText(why);
  };
  connect(go, &QPushButton::clicked, &dialog, [&] { goTo(results->currentRow()); });
  connect(results, &QTableWidget::cellDoubleClicked, &dialog, [&](int row, int) { goTo(row); });

  connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
    const auto text = collect();
    if (!text) {
      message->setText(userMessage(q(text.error())));
      return;
    }
    if (const auto status = modeler_.setGroundStress(*text); !status) {
      message->setText(userMessage(q(status.message())));
      return;
    }
    dialog.accept();
  });
  dialog.ensurePolished();
  fitColumnsToContents(parts);
  results->setWordWrap(true);
  results->setColumnWidth(0, 100);
  results->setColumnWidth(1, 230);
  results->setColumnWidth(2, 110);
  results->setColumnWidth(3, 480);
  results->horizontalHeader()->setStretchLastSection(true);
  results->resizeRowsToContents();
  const QRect room = screen() ? screen()->availableGeometry() : QRect(0, 0, 1280, 800);
  dialog.resize(std::min(1180, room.width() * 9 / 10), std::min(820, room.height() * 9 / 10));
  if (dialog.exec() == QDialog::Accepted) setStatus(tr("許容応力度と接地圧の入力を反映しました（Ctrl+Z で戻せます）"));
}

}  // namespace sbr::app
