// Lane sill1 (docs/lanes/structurecalc.md): 土台とアンカーボルトの検定（参考）: three tables (the 土台 under each column, the anchor bolts' tension, the
// bolts' shear per 通り) with the values of the formulas, and the inputs they need with their source. 「入力を反映」 is one undo step and
// the tables are worked out again. Nothing is guessed: an empty cell is 未入力.
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>

#include "MainWindow.h"
#include "Messages.h"
#include "NumberFields.h"
#include "TableColumns.h"
#include "sbr/ConstructionWall.h"
#include "sbr/doc/SillCheck.h"
#include "sbr/doc/StructuralChain.h"

namespace sbr::app {
namespace {
using nlohmann::json;
QString q(const std::string& s) { return QString::fromStdString(s); }
std::string s(const QString& t) { return t.trimmed().toStdString(); }
QString statusWord(const std::string& status) {
  return status == "within" ? QStringLiteral("参考値内") : status == "over" ? QStringLiteral("外れる") : status == "not_needed" ? QStringLiteral("対象外") : QStringLiteral("未評価");
}
// A value of a row by its path ("bending/ratio"); — when it is not worked out.
QString cell(const json& row, const char* path, int decimals) {
  const auto at = json::json_pointer(std::string("/") + path);
  if (!row.contains(at)) return QStringLiteral("—");
  const json& v = row.at(at);
  return v.is_number() ? QString::number(v.get<double>(), 'f', decimals) : v.is_string() ? q(v.get<std::string>()) : QStringLiteral("—");
}
json at(const json& j, const std::string& key) { return j.is_object() && j.contains(key) ? j.at(key) : json::object(); }
QString numberText(const json& j, const char* key) { return j.is_object() && j.contains(key) && j.at(key).is_number() ? QString::number(j.at(key).get<double>(), 'g', 10) : QString(); }
QString wordText(const json& j, const char* key) { return j.is_object() && j.contains(key) && j.at(key).is_string() ? q(j.at(key).get<std::string>()) : QString(); }
struct Column {
  QString title;
  const char* path;
  int decimals = 2;
};
}  // namespace

void MainWindow::showSillCheckDialog() {
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("sillCheckDialog"));
  dialog.setWindowTitle(tr("土台とアンカーボルトの検定（参考）"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* summary = new QLabel;
  summary->setObjectName(QStringLiteral("sillCheckSummary"));
  summary->setWordWrap(true);
  layout->addWidget(summary);
  auto* tabs = new QTabWidget;
  tabs->setObjectName(QStringLiteral("sillCheckTabs"));
  layout->addWidget(tabs, 1);

  // ---- the three tables
  const std::vector<std::tuple<const char*, QString, std::vector<Column>>> views = {
      {"columns", tr("土台の曲げ・せん断"),
       {{tr("柱の位置"), "place"}, {tr("金物"), "mark"}, {tr("引抜き力 T kN"), "pull_kn"}, {tr("ボルト1"), "bolt1/size"}, {tr("L1 mm"), "bolt1/distance_mm", 0}, {tr("ボルト2"), "bolt2/size"},
        {tr("L2 mm"), "bolt2/distance_mm", 0}, {tr("M kN·m"), "bending/m_knm", 3}, {tr("Z mm³"), "bending/z_mm3", 0}, {tr("σ N/mm²"), "bending/stress"}, {tr("sfb N/mm²"), "bending/allowable"},
        {tr("曲げの検定比"), "bending/ratio"}, {tr("Q kN"), "shear/q_kn"}, {tr("Qa kN"), "shear/capacity_kn"}, {tr("せん断の検定比"), "shear/ratio"}}},
      {"anchors", tr("アンカーボルトの引張り"),
       {{tr("ボルトの位置"), "place"}, {tr("呼び"), "size"}, {tr("端部・中間部"), "position"}, {tr("柱"), "column_place"}, {tr("引抜き力 T kN"), "pull_kn"}, {tr("柱脚の耐力 Ta kN"), "joint_kn"},
        {tr("1 本にかかる力 kN"), "demand_kn"}, {tr("付着 kN"), "bond_kn"}, {tr("鋼材 kN"), "steel_kn"}, {tr("Ac mm²"), "cone_area_mm2", 0}, {tr("コーン kN"), "cone_kn"}, {tr("最小 TA kN"), "capacity_kn"},
        {tr("決まり手"), "governs"}, {tr("引張りの検定比"), "ratio"}, {tr("座金 Ncv kN"), "washer/capacity_kn"}, {tr("座金の検定比"), "washer/ratio"}}},
      {"lines", tr("アンカーボルトのせん断"),
       {{tr("通り"), "name"}, {tr("M12 本"), "m12", 0}, {tr("M16 本"), "m16", 0}, {tr("鉛直構面の耐力 Qa kN"), "q_kn"}, {tr("ΣPa kN"), "capacity_kn"}, {tr("検定比"), "ratio"}, {tr("出典"), "source"}}}};
  std::map<std::string, QTableWidget*> tables;
  for (const auto& [name, title, columns] : views) {
    auto* table = new QTableWidget;
    table->setObjectName(QStringLiteral("sillCheck_%1").arg(QLatin1String(name)));
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setWordWrap(false);
    QStringList headers;
    for (const auto& c : columns) headers << c.title;
    headers << tr("結果") << tr("足りない物");
    table->setColumnCount(static_cast<int>(headers.size()));
    table->setHorizontalHeaderLabels(headers);
    tabs->addTab(table, title);
    tables[name] = table;
  }

  // ---- the inputs: the material and the bolts
  auto* scroll = new QScrollArea;
  scroll->setWidgetResizable(true);
  auto* general = new QWidget;
  auto* form = new QFormLayout(general);
  scroll->setWidget(general);
  std::map<std::string, QLineEdit*> field;
  const auto line = [&](const std::string& key, const QString& hint, int width = 0) {
    auto* e = new QLineEdit;
    e->setObjectName(QStringLiteral("sill_") + q(key));
    e->setPlaceholderText(hint);
    if (width > 0) e->setMaximumWidth(width);
    field[key] = e;
    return e;
  };
  const auto together = [](std::initializer_list<QWidget*> all) {
    auto* row = new QHBoxLayout;
    for (auto* w : all) row->addWidget(w, qobject_cast<QLineEdit*>(w) && w->maximumWidth() > 1000 ? 1 : 0);
    return row;
  };
  auto* timber = new QComboBox;
  timber->setObjectName(QStringLiteral("sillTimber"));
  timber->addItem(tr("（選んでいない）"), QString());
  timber->addItem(tr("自分の値を入れる"), QStringLiteral("own"));
  for (const auto& r : doc::timberStrengthRows())
    if (r.fb > 0) timber->addItem(q(r.kind + " " + r.species + " " + r.grade) + QStringLiteral("（Fb %1）").arg(r.fb, 0, 'f', 1), q(r.id));
  form->addRow(tr("土台の材（基準強度）"), timber);
  auto* lamina = new QComboBox;
  lamina->setObjectName(QStringLiteral("sillLamina"));
  lamina->addItem(tr("（選んでいない）"), QString());
  for (const auto& l : doc::laminaSpecies()) lamina->addItem(q(l.species), q(l.id));
  for (const auto& c : doc::lvlShearClasses()) lamina->addItem(tr("LVL %1種 %2（Fs %3）").arg(QLatin1Char(c.kind)).arg(q(c.id)).arg(std::min(c.fs, c.fsFlat), 0, 'f', 1), QStringLiteral("shear|") + q(c.id));
  form->addRow(tr("集成材のラミナの樹種・LVL の水平せん断区分"), lamina);
  auto* bearing = new QComboBox;
  bearing->setObjectName(QStringLiteral("sillBearing"));
  bearing->addItem(tr("（表示が無い）"), QString());
  for (const char* mark : {"180B", "160B", "135B", "90B"}) bearing->addItem(QLatin1String(mark), QLatin1String(mark));
  form->addRow(tr("A種 LVL のめりこみの表示"), bearing);
  form->addRow(tr("自分の基準強度 N/mm²"), together({line("fb", QStringLiteral("Fb"), 80), line("fs", QStringLiteral("Fs"), 80), line("fcv", QStringLiteral("Fcv"), 80), line("timber_source", tr("出典"))}));
  const auto timberFields = [=] {
    const QString id = timber->currentData().toString();
    for (const char* k : {"fb", "fs", "fcv", "timber_source"}) field.at(k)->setEnabled(id == QLatin1String("own"));
    lamina->setEnabled(id.startsWith(QLatin1String("glulam/")) || id.startsWith(QLatin1String("lvl/")));
    bearing->setEnabled(id.startsWith(QLatin1String("lvl/a/")));
  };
  QObject::connect(timber, &QComboBox::currentIndexChanged, &dialog, timberFields);
  form->addRow(tr("座彫りの欠損低減"), together({line("counterbore", tr("無ければ 1"), 90), line("counterbore_source", tr("出典（1 より小さい時）"))}));
  form->addRow(tr("断面から引く穴の幅 mm"), together({line("hole_M12", QStringLiteral("M12"), 80), line("hole_M16", QStringLiteral("M16"), 80), new QLabel(tr("ボルト穴の径に、見込むゆとりを足した幅"))}));
  auto* wet = new QCheckBox(tr("常時湿潤状態として許容応力度を 0.7 倍にする（令89条3項）"));
  wet->setObjectName(QStringLiteral("sillWet"));
  form->addRow(QString(), wet);
  form->addRow(tr("基礎のコンクリート Fc N/mm²"), together({line("fc", tr("空欄：配筋の入力"), 130), line("fc_source", tr("出典"))}));
  form->addRow(tr("コーン状破壊の式の係数 k"), together({line("cone", tr("k・Ac・√Fc（N・mm²・N/mm²）の k"), 190), line("cone_source", tr("出典（法令に無い値。書名と章）"))}));
  struct BoltFields {
    QComboBox *steel, *end, *shape;
  };
  std::map<std::string, BoltFields> boltFields;
  for (const std::string size : {"M12", "M16"}) {
    auto* title = new QLabel(QStringLiteral("<b>%1 %2</b>").arg(q(size), tr("アンカーボルト")));
    form->addRow(title);
    auto* steel = new QComboBox;
    steel->setObjectName(QStringLiteral("sillSteel_") + q(size));
    steel->addItem(tr("（選んでいない）"), QString());
    for (const auto& a : doc::anchorSteels()) steel->addItem(q(a.name) + QStringLiteral("（F %1）").arg(a.f, 0, 'f', 0), q(a.id));
    steel->addItem(tr("自分の F を入れる"), QStringLiteral("own"));
    form->addRow(tr("鋼材"), together({steel, line(size + "_f", QStringLiteral("F"), 80), line(size + "_f_source", tr("F の出典"))}));
    auto* end = new QComboBox;
    end->setObjectName(QStringLiteral("sillHook_") + q(size));
    end->addItem(tr("先端：未入力"), QString());
    end->addItem(tr("フック・定着板あり（付着は見ない）"), QStringLiteral("hook"));
    end->addItem(tr("まっすぐ（付着を見る）"), QStringLiteral("straight"));
    form->addRow(tr("定着長さ・胴部径 mm"), together({line(size + "_embed_mm", tr("定着長さ"), 100), line(size + "_shank_mm", tr("胴部径（空欄可）"), 130), end}));
    auto* shape = new QComboBox;
    shape->setObjectName(QStringLiteral("sillWasher_") + q(size));
    shape->addItem(tr("座金：未入力"), QString());
    shape->addItem(tr("角座金"), QStringLiteral("square"));
    shape->addItem(tr("丸座金"), QStringLiteral("round"));
    shape->addItem(tr("めり込み面積を入れる"), QStringLiteral("area"));
    form->addRow(tr("座金"), together({shape, line(size + "_washer", tr("辺・径 mm／面積 mm²"), 170), line(size + "_washer_source", tr("面積の出典"))}));
    form->addRow(tr("短期許容せん断耐力 kN/本"), together({line(size + "_shear_kn", QStringLiteral("kN"), 80), line(size + "_shear_source", tr("出典（法令に無い値。書名と章）"))}));
    boltFields[size] = {steel, end, shape};
  }
  auto* demand = new QComboBox;
  demand->setObjectName(QStringLiteral("sillDemand"));
  demand->addItem(tr("柱脚接合部の短期許容引張耐力 Ta（引抜き力の方が大きければ引抜き力）"), QString());
  demand->addItem(tr("柱脚の引抜き力 T"), QStringLiteral("pull"));
  form->addRow(tr("アンカーボルトの引張りで見る力"), demand);
  tabs->addTab(scroll, tr("入力（材・ボルト）"));

  // ---- the inputs: each column's and each line's
  auto* forces = new QWidget;
  auto* forcesLayout = new QVBoxLayout(forces);
  auto* told = new QLabel(tr("引抜き力は、耐力壁が短期許容せん断耐力まで働いた時の値です。引抜きが出ない柱は 0 と入れます（空欄は未入力）。"
                             "柱脚の耐力は、柱ごとに入れるか、右の表に接合方法の記号ごとに入れます（柱ごとの値が先）。"));
  told->setWordWrap(true);
  forcesLayout->addWidget(told);
  const auto inputTable = [&](const char* name, const QStringList& headers) {
    auto* t = new QTableWidget(0, static_cast<int>(headers.size()));
    t->setObjectName(QLatin1String(name));
    t->setHorizontalHeaderLabels(headers);
    return t;
  };
  auto* columnTable = inputTable("sillColumnInputs", {tr("柱の位置"), tr("引抜き力 T kN"), tr("柱脚の耐力 Ta kN"), tr("引き寄せ金物"), tr("出典（どの計算か）")});
  auto* jointTable = inputTable("sillJointInputs", {tr("接合方法"), tr("耐力 kN"), tr("出典")});
  auto* lineTable = inputTable("sillLineInputs", {tr("通り"), tr("鉛直構面の耐力 kN"), tr("足す M16 本"), tr("出典（どの計算か）")});
  auto* upper = new QHBoxLayout;
  upper->addWidget(columnTable, 3);
  upper->addWidget(jointTable, 2);
  forcesLayout->addLayout(upper, 3);
  forcesLayout->addWidget(lineTable, 2);
  tabs->addTab(forces, tr("入力（柱・通り）"));

  auto* detail = new QPlainTextEdit;
  detail->setObjectName(QStringLiteral("sillCheckDetail"));
  detail->setReadOnly(true);
  detail->setMaximumHeight(120);
  layout->addWidget(detail);
  auto* message = new QLabel;
  message->setObjectName(QStringLiteral("sillCheckMessage"));
  message->setWordWrap(true);
  layout->addWidget(message);
  auto* bottom = new QHBoxLayout;
  auto* apply = new QPushButton(tr("入力を反映"));
  apply->setObjectName(QStringLiteral("sillCheckApply"));
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
  bottom->addWidget(apply);
  bottom->addWidget(buttons, 1);
  layout->addLayout(bottom);
  QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

  json result;
  std::vector<std::string> columnKeys, jointMarks, lineKeys;
  const auto fixed = [](const QString& text) {
    auto* item = new QTableWidgetItem(text);
    item->setFlags(item->flags() & ~Qt::ItemIsEditable);
    return item;
  };
  const auto fill = [&] {
    result = json::parse(doc::chainAnswer(modeler_.document(), "sill"));
    const auto counted = [&](const char* table) {
      const auto& c = result.at("counts").at(table);
      return tr("参考値内 %1・外れる %2・未評価 %3・対象外 %4").arg(c.at("within").get<int>()).arg(c.at("over").get<int>()).arg(c.at("not_evaluated").get<int>()).arg(c.at("not_needed").get<int>());
    };
    const auto& skipped = result.at("skipped");
    QString left;
    if (const int a = skipped.at("columns_without_wall").get<int>(), b = skipped.at("lines_without_wall").get<int>(); a + b > 0)
      left = tr("　耐力壁が無いので出していない物：柱 %1 本・通り %2").arg(a).arg(b);
    if (const int off = skipped.value("walls_off_sill", 0); off > 0) left += tr("　下に土台が無く検定に入っていない、耐力壁の柱：%1 か所").arg(off);
    summary->setText(tr("土台：%1　引張り：%2　せん断：%3%4\n土台の材：%5\n%6")
                         .arg(counted("columns"), counted("anchors"), counted("lines"), left, q(result.at("sill").value("text", std::string())), q(result.value("notice", std::string()))));
    for (const auto& [name, title, columns] : views) {
      auto* table = tables.at(name);
      const auto& rows = result.at(name);
      table->setRowCount(static_cast<int>(rows.size()));
      int r = 0;
      for (const auto& row : rows) {
        int c = 0;
        for (const auto& column : columns) table->setItem(r, c++, new QTableWidgetItem(cell(row, column.path, column.decimals)));
        table->setItem(r, c++, new QTableWidgetItem(statusWord(row.value("status", std::string()))));
        auto* why = new QTableWidgetItem(q(row.value("reason", std::string())));
        why->setToolTip(why->text());
        table->setItem(r, c, why);
        ++r;
      }
      table->resizeColumnsToContents();
      const int last = table->columnCount() - 1;
      table->setColumnWidth(last, std::min(table->columnWidth(last), 420));
      if (r > 0) table->setCurrentCell(0, 0);
    }
  };
  const auto fillInputs = [&] {
    const json in = result.at("input"), sill = at(in, "sill"), own = at(sill, "timber"), bolts = at(in, "bolts");
    timber->setCurrentIndex(std::max(0, timber->findData(own.contains("fb") ? QStringLiteral("own") : wordText(own, "row"))));
    lamina->setCurrentIndex(std::max(0, lamina->findData(own.contains("shear_class") ? QStringLiteral("shear|") + wordText(own, "shear_class") : wordText(own, "lamina"))));
    bearing->setCurrentIndex(std::max(0, bearing->findData(wordText(own, "bearing_class"))));
    for (const char* k : {"fb", "fs", "fcv"}) field.at(k)->setText(numberText(own, k));
    field.at("timber_source")->setText(wordText(own, "source"));
    timberFields();
    field.at("counterbore")->setText(numberText(sill, "counterbore"));
    field.at("counterbore_source")->setText(wordText(sill, "counterbore_source"));
    wet->setChecked(sill.value("wet", false));
    field.at("fc")->setText(numberText(at(in, "concrete"), "fc"));
    field.at("fc_source")->setText(wordText(at(in, "concrete"), "source"));
    field.at("cone")->setText(numberText(at(in, "cone"), "per_root_fc"));
    field.at("cone_source")->setText(wordText(at(in, "cone"), "source"));
    for (const auto& [size, f] : boltFields) {
      const json b = at(bolts, size), w = at(b, "washer");
      field.at("hole_" + size)->setText(numberText(at(sill, "hole_mm"), size.c_str()));
      f.steel->setCurrentIndex(std::max(0, f.steel->findData(wordText(b, "steel"))));
      f.end->setCurrentIndex(!b.contains("hook") ? 0 : b.at("hook").get<bool>() ? 1 : 2);
      f.shape->setCurrentIndex(std::max(0, f.shape->findData(w.contains("area_mm2") ? QStringLiteral("area") : wordText(w, "shape"))));
      for (const char* k : {"f", "embed_mm", "shank_mm", "shear_kn"}) field.at(size + "_" + k)->setText(numberText(b, k));
      for (const char* k : {"f_source", "shear_source"}) field.at(size + "_" + k)->setText(wordText(b, k));
      field.at(size + "_washer")->setText(numberText(w, w.contains("area_mm2") ? "area_mm2" : "size_mm"));
      field.at(size + "_washer_source")->setText(wordText(w, "source"));
    }
    demand->setCurrentIndex(in.value("demand", std::string()) == "pull" ? 1 : 0);
    columnKeys.clear(), jointMarks.clear(), lineKeys.clear();
    columnTable->setRowCount(static_cast<int>(result.at("columns").size()));
    for (const auto& row : result.at("columns")) {
      const int r = static_cast<int>(columnKeys.size());
      columnKeys.push_back(row.value("key", std::string()));
      const json j = at(at(in, "columns"), columnKeys.back());
      columnTable->setItem(r, 0, fixed(q(row.value("place", std::string())) + (row.at("mark").is_string() ? QStringLiteral(" ") + q(row.at("mark").get<std::string>()) : QString())));
      columnTable->setItem(r, 1, new QTableWidgetItem(numberText(j, "pull_kn")));
      columnTable->setItem(r, 2, new QTableWidgetItem(numberText(j, "joint_kn")));
      auto* hold = new QComboBox;
      hold->addItems({tr("金物の記号から"), tr("引き寄せ金物"), tr("引き寄せ金物でない")});
      hold->setCurrentIndex(!j.contains("hold_down") ? 0 : j.at("hold_down").get<bool>() ? 1 : 2);
      columnTable->setCellWidget(r, 3, hold);
      columnTable->setItem(r, 4, new QTableWidgetItem(wordText(j, "source")));
    }
    jointTable->setRowCount(static_cast<int>(construction::jointMethods().size()));
    for (const auto& m : construction::jointMethods()) {
      const int r = static_cast<int>(jointMarks.size());
      jointMarks.push_back(m.mark);
      const json j = at(at(in, "joints"), m.mark);
      auto* name = fixed(q(m.mark + " " + m.abbreviation));
      name->setToolTip(q(m.name));
      jointTable->setItem(r, 0, name);
      jointTable->setItem(r, 1, new QTableWidgetItem(numberText(j, "kn")));
      jointTable->setItem(r, 2, new QTableWidgetItem(wordText(j, "source")));
    }
    lineTable->setRowCount(static_cast<int>(result.at("lines").size()));
    for (const auto& row : result.at("lines")) {
      const int r = static_cast<int>(lineKeys.size());
      lineKeys.push_back(row.value("key", std::string()));
      const json j = at(at(in, "lines"), lineKeys.back());
      lineTable->setItem(r, 0, fixed(q(row.value("name", std::string()))));
      lineTable->setItem(r, 1, new QTableWidgetItem(numberText(j, "q_kn")));
      lineTable->setItem(r, 2, new QTableWidgetItem(numberText(j, "extra_m16")));
      lineTable->setItem(r, 3, new QTableWidgetItem(wordText(j, "source")));
    }
    for (auto* t : {columnTable, jointTable, lineTable}) {
      fitColumnsToContents(t);
      t->horizontalHeader()->setStretchLastSection(true);  // the source
    }
  };
  const auto showDetail = [&] {
    const int tab = tabs->currentIndex();
    detail->setVisible(tab < static_cast<int>(views.size()));
    if (tab < 0 || tab >= static_cast<int>(views.size())) return;
    const char* name = std::get<0>(views[static_cast<std::size_t>(tab)]);
    const int r = tables.at(name)->currentRow();
    const auto& rows = result.at(name);
    detail->setPlainText(r >= 0 && r < static_cast<int>(rows.size()) ? q(rows.at(static_cast<std::size_t>(r)).value("text", std::string()))
                                                                     : tr("行がありません。架構（土台・柱・アンカーボルト）と基礎を作ると、ここに出ます。"));
  };
  fill();
  fillInputs();
  showDetail();
  QObject::connect(tabs, &QTabWidget::currentChanged, &dialog, showDetail);
  for (const auto& [name, table] : tables) QObject::connect(table, &QTableWidget::itemSelectionChanged, &dialog, showDetail);

  QObject::connect(apply, &QPushButton::clicked, &dialog, [&] {
    QString wrong;
    const auto number = [&](json& j, const char* key, const QString& text, const QString& what) {
      if (text.trimmed().isEmpty()) return;
      if (const auto v = numberFromText(text)) j[key] = *v;
      else if (wrong.isEmpty()) wrong = tr("%1「%2」は数で入れます").arg(what, text);
    };
    const auto words = [&](json& j, const char* key, const QString& text) {
      if (!text.trimmed().isEmpty()) j[key] = s(text);
    };
    const auto text = [&](const std::string& key) { return field.at(key)->text(); };
    json sill = json::object(), concrete = json::object(), cone = json::object(), bolts = json::object(), columns = json::object(), joints = json::object(), lines = json::object();
    const json before = result.at("input");
    for (const char* k : {"fcv", "fcv_source"})  // given by the AI's command only: kept
      if (at(before, "sill").contains(k)) sill[k] = before.at("sill").at(k);
    json own = json::object();
    const std::string row = s(timber->currentData().toString());
    if (row == "own") {
      for (const char* k : {"fb", "fs", "fcv"}) number(own, k, text(k), tr("土台の基準強度"));
      words(own, "source", text("timber_source"));
    } else if (!row.empty()) {
      own["row"] = row;
      if (const QString picked = lamina->isEnabled() ? lamina->currentData().toString() : QString(); picked.startsWith(QLatin1String("shear|"))) words(own, "shear_class", picked.mid(6));
      else words(own, "lamina", picked);
      if (bearing->isEnabled()) words(own, "bearing_class", bearing->currentData().toString());
    }
    if (!own.empty()) sill["timber"] = own;
    number(sill, "counterbore", text("counterbore"), tr("座彫りの欠損低減"));
    words(sill, "counterbore_source", text("counterbore_source"));
    if (wet->isChecked()) sill["wet"] = true;
    number(concrete, "fc", text("fc"), tr("コンクリートの Fc"));
    words(concrete, "source", text("fc_source"));
    number(cone, "per_root_fc", text("cone"), tr("コーン状破壊の係数"));
    words(cone, "source", text("cone_source"));
    json holes = json::object();
    for (const auto& [size, f] : boltFields) {
      number(holes, size.c_str(), text("hole_" + size), tr("穴の幅"));
      json b = json::object(), w = json::object();
      words(b, "steel", f.steel->currentData().toString());
      for (const char* k : {"f", "embed_mm", "shank_mm", "shear_kn"}) number(b, k, text(size + "_" + k), q(size));
      for (const char* k : {"f_source", "shear_source"}) words(b, k, text(size + "_" + k));
      if (at(at(before, "bolts"), size).contains("deformed")) b["deformed"] = before.at("bolts").at(size).at("deformed");
      if (f.end->currentIndex() > 0) b["hook"] = f.end->currentIndex() == 1;
      if (const std::string shape = s(f.shape->currentData().toString()); !shape.empty()) {
        if (shape != "area") w["shape"] = shape;
        number(w, shape == "area" ? "area_mm2" : "size_mm", text(size + "_washer"), tr("座金"));
        words(w, "source", text(size + "_washer_source"));
        b["washer"] = w;
      }
      bolts[size] = b.empty() ? json(nullptr) : b;
    }
    if (!holes.empty()) sill["hole_mm"] = holes;
    const auto item = [](QTableWidget* t, int r, int c) { return t->item(r, c) ? t->item(r, c)->text() : QString(); };
    for (int r = 0; r < static_cast<int>(columnKeys.size()); ++r) {
      json j = json::object();
      number(j, "pull_kn", item(columnTable, r, 1), tr("引抜き力"));
      number(j, "joint_kn", item(columnTable, r, 2), tr("柱脚の耐力"));
      if (const int hold = qobject_cast<QComboBox*>(columnTable->cellWidget(r, 3))->currentIndex(); hold > 0) j["hold_down"] = hold == 1;
      words(j, "source", item(columnTable, r, 4));
      columns[columnKeys[static_cast<std::size_t>(r)]] = j.empty() ? json(nullptr) : j;
    }
    for (int r = 0; r < static_cast<int>(jointMarks.size()); ++r) {
      json j = json::object();
      number(j, "kn", item(jointTable, r, 1), tr("接合方法の耐力"));
      words(j, "source", item(jointTable, r, 2));
      joints[jointMarks[static_cast<std::size_t>(r)]] = j.empty() ? json(nullptr) : j;
    }
    for (int r = 0; r < static_cast<int>(lineKeys.size()); ++r) {
      json j = json::object();
      number(j, "q_kn", item(lineTable, r, 1), tr("鉛直構面の耐力"));
      number(j, "extra_m16", item(lineTable, r, 2), tr("足す M16 の本数"));
      if (j.contains("extra_m16") && j.at("extra_m16").get<double>() == std::floor(j.at("extra_m16").get<double>())) j["extra_m16"] = static_cast<int>(j.at("extra_m16").get<double>());
      words(j, "source", item(lineTable, r, 3));
      lines[lineKeys[static_cast<std::size_t>(r)]] = j.empty() ? json(nullptr) : j;
    }
    if (!wrong.isEmpty()) {
      message->setText(wrong);
      return;
    }
    const auto orNone = [](const json& j) { return j.empty() ? json(nullptr) : j; };
    const json edit = {{"sill", orNone(sill)}, {"concrete", orNone(concrete)}, {"cone", orNone(cone)}, {"bolts", bolts}, {"joints", joints}, {"columns", columns}, {"lines", lines},
                       {"demand", demand->currentIndex() == 1 ? json("pull") : json(nullptr)}};
    const auto checked = doc::sillCheckText(modeler_.document(), edit.dump());
    const Status status = checked ? modeler_.setSillCheck(*checked) : Status::failure(checked.error());
    if (!status) {
      message->setText(userMessage(q(status.message())));
      return;
    }
    fill();
    fillInputs();
    showDetail();
    message->setText(tr("入力を反映して、検定し直しました（Ctrl+Z で戻せます）"));
  });
  const QRect area = screen() ? screen()->availableGeometry() : QRect(0, 0, 1200, 800);
  dialog.resize(std::min(1280, area.width() * 9 / 10), std::min(800, area.height() * 9 / 10));
  dialog.exec();
}

}  // namespace sbr::app
