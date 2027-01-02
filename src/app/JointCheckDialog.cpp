// Lane joint1 (docs/lanes/structurecalc.md): ツール › 木造 › 接合部の引抜き力（柱頭・柱脚と筋かい）…: the pull at each column's ends with every
// term of the sum, the check against the 金物 put, the 筋かい's ends, and the inputs that are in no law (the 金物's allowable
// forces, the columns' axial force, the storeys' 検定比), each with its source. The same values as the AI's
// column_joint_checks. 「入力を反映」 is one undo step. An empty cell is 未入力, never 0.
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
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
#include <nlohmann/json.hpp>
#include <optional>

#include "MainWindow.h"
#include "Messages.h"
#include "NumberFields.h"
#include "TableColumns.h"
#include "sbr/ConstructionWall.h"
#include "sbr/doc/JointCheck.h"
#include "sbr/doc/StructuralChain.h"

namespace sbr::app {
namespace {
using nlohmann::json;
QString q(const std::string& s) { return QString::fromStdString(s); }
std::string s(const QString& t) { return t.trimmed().toStdString(); }
QString num(const json& j, const char* key, int digits = 2) {
  return j.contains(key) && j.at(key).is_number() ? QString::number(j.at(key).get<double>() + 0.0, 'f', digits) : QStringLiteral("—");
}
QString given(const json& j, const char* key) {
  return j.contains(key) && j.at(key).is_number() ? QString::number(j.at(key).get<double>(), 'g', 10) : QString();
}
QString statusWord(const std::string& status) {
  return status == "within" ? QStringLiteral("参考値内")
         : status == "over" ? QStringLiteral("外れる")
         : status == "none" ? QStringLiteral("接合なし")
                            : QStringLiteral("未評価");
}
QString joined(const json& list) {
  QStringList out;
  for (const auto& t : list) out << q(t.get<std::string>());
  return out.join(QStringLiteral("／"));
}
QTableWidget* makeTable(const char* name, const QStringList& headers, bool edit) {
  auto* t = new QTableWidget(0, static_cast<int>(headers.size()));
  t->setObjectName(QLatin1String(name));
  t->setHorizontalHeaderLabels(headers);
  t->setWordWrap(false);
  if (!edit) {
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
  }
  return t;
}
void addRow(QTableWidget* t, const QStringList& cells) {
  const int r = t->rowCount();
  t->insertRow(r);
  for (int c = 0; c < cells.size(); ++c) {
    auto* item = new QTableWidgetItem(cells[c]);
    if (cells[c].size() > 24) item->setToolTip(cells[c]);
    t->setItem(r, c, item);
  }
}
void lock(QTableWidget* t, int row, int column) { t->item(row, column)->setFlags(t->item(row, column)->flags() & ~Qt::ItemIsEditable); }
QString textAt(const QTableWidget* t, int r, int c) { return t->item(r, c) ? t->item(r, c)->text() : QString(); }
void fit(QTableWidget* t) {  // the last column holds sentences: not made as wide as them
  t->resizeColumnsToContents();
  if (const int last = t->columnCount() - 1; last >= 0) t->setColumnWidth(last, std::min(t->columnWidth(last), 460));
}
constexpr const char* kBraces[] = {"15x90", "30x90", "45x90", "90x90"};
}  // namespace

void MainWindow::showJointCheckDialog() {
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("jointCheckDialog"));
  dialog.setWindowTitle(tr("接合部の引抜き力（柱頭・柱脚と筋かい、参考）"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* summary = new QLabel;
  summary->setObjectName(QStringLiteral("jointCheckSummary"));
  summary->setWordWrap(true);
  layout->addWidget(summary);
  auto* tabs = new QTabWidget;
  tabs->setObjectName(QStringLiteral("jointCheckTabs"));
  layout->addWidget(tabs, 1);

  auto* ends = makeTable("jointEndTable", {tr("階"), tr("柱"), tr("位置"), tr("端"), tr("引抜き力 T kN"), tr("向き"), tr("付けた金物"), tr("許容 Ta kN"), tr("T / Ta"), tr("せん断との組合せ"),
                                          tr("足りる金物"), tr("N値換算"), tr("N値計算の接合"), tr("結果"), tr("長期・積雪時（壁の力なし）"), tr("未評価の理由・大きめに見た物")}, false);
  tabs->addTab(ends, tr("柱頭・柱脚の検定"));
  auto* page = new QWidget;
  auto* pageLayout = new QVBoxLayout(page);
  auto* pulls = makeTable("jointPullTable", {tr("階"), tr("柱"), tr("位置"), tr("力の向き"), QStringLiteral("ΔQa kN/m"), QStringLiteral("H m"), tr("B 柱頭"), tr("B 柱脚"), tr("上の階から kN"),
                                            QStringLiteral("Nw kN"), tr("T 柱頭 kN"), tr("T 柱脚 kN"), tr("式")}, false);
  pageLayout->addWidget(pulls, 3);
  auto* detail = new QPlainTextEdit;
  detail->setObjectName(QStringLiteral("jointPullDetail"));
  detail->setReadOnly(true);
  pageLayout->addWidget(detail, 1);
  tabs->addTab(page, tr("引抜き力の計算"));
  auto* braces = makeTable("jointBraceTable", {tr("階"), tr("筋かい"), tr("壁"), tr("告示の区分"), tr("引張り kN/m"), tr("長さ m"), tr("引張力 kN"), tr("圧縮力 kN"), tr("許容 kN"), tr("比"), tr("結果"),
                                              tr("式・未評価の理由")}, false);
  tabs->addTab(braces, tr("筋かいの端"));

  // ---- the inputs
  auto* inputs = new QWidget;
  auto* in = new QVBoxLayout(inputs);
  const auto words = [&](const QString& t) {
    auto* l = new QLabel(t);
    l->setWordWrap(true);
    in->addWidget(l);
  };
  words(tr("どれも法令の本文に無い値なので、カタログ・証明書・ほかの計算の値を、出典と一緒に入れます。空欄は未入力です。"));
  words(tr("金物の許容耐力（告示1460号 表三の記号ごと、短期。「長期の引張り」だけ長期）。長期の値は、張り出した梁のてこで、壁の力が無い時も引き上げられる柱に使います。空欄ならその柱は未評価で、短期の値からは換算しません。出典は行に 1 つなので、長期の値の出典も書き足します。せん断と n は、筋かいの金物を柱だけに留める時に使います（n は 1、曲げで効くピンで木の厚さが径の 8 倍以上なら 2）。"));
  auto* capacity = makeTable("jointCapacityTable", {tr("記号"), tr("接合方法"), tr("引張り Ta kN"), tr("長期の引張り Ta kN"), tr("せん断 Qa kN"), QStringLiteral("n"), tr("出典")}, true);
  capacity->setMinimumHeight(240);
  in->addWidget(capacity, 3);
  words(tr("筋かいの端の金物"));
  auto* braceJoint = makeTable("jointBraceInputTable", {tr("筋かい"), tr("引張り kN"), tr("留め方"), tr("出典")}, true);
  braceJoint->setMinimumHeight(150);
  in->addWidget(braceJoint, 1);
  words(tr("階の検定比（鉛直構面の検定で、地震と風の大きい方）：上の階の引抜きを減らす α に使います"));
  auto* ratio = makeTable("jointRatioTable", {tr("階"), QStringLiteral("X"), QStringLiteral("Y"), tr("出典")}, true);
  ratio->setMinimumHeight(100);
  in->addWidget(ratio, 1);
  words(tr("柱の長期の軸力 Nw（圧縮。1 本ずつの行が、全部の行より先に使われます）"));
  auto* axial = makeTable("jointAxialTable", {tr("どの柱"), tr("軸力 kN"), tr("出典"), tr("屋根の風の吹上げ kN")}, true);  // lane structfig1: the lift, blank = the model's
  axial->horizontalHeaderItem(3)->setToolTip(tr("暴風時に、その柱へ来る屋根の吹上げ（上向き）。空なら屋根と風圧力の計算の値。屋根がモデルに無い時は計算できないので、ここに入れます（出典は同じ行）"));
  axial->setMinimumHeight(140);
  in->addWidget(axial, 2);
  auto* buttonsRow = new QHBoxLayout;
  auto* addAxial = new QPushButton(tr("軸力の行を足す"));
  addAxial->setObjectName(QStringLiteral("jointAxialAdd"));
  auto* removeAxial = new QPushButton(tr("選んだ行を消す"));
  removeAxial->setObjectName(QStringLiteral("jointAxialRemove"));
  buttonsRow->addWidget(addAxial);
  buttonsRow->addWidget(removeAxial);
  buttonsRow->addStretch(1);
  in->addLayout(buttonsRow);
  struct Single {
    const char *part, *key;
    QLineEdit *value, *source;
  };
  std::vector<Single> singles;
  auto* form = new QFormLayout;
  const auto single = [&](const char* part, const char* key, const QString& label, const QString& empty) {
    auto* row = new QHBoxLayout;
    auto *value = new QLineEdit, *source = new QLineEdit;
    value->setObjectName(QStringLiteral("joint_%1").arg(QLatin1String(part)));
    source->setObjectName(QStringLiteral("joint_%1_source").arg(QLatin1String(part)));
    value->setPlaceholderText(empty);
    source->setPlaceholderText(tr("出典"));
    row->addWidget(value, 1);
    row->addWidget(source, 2);
    form->addRow(label, row);
    singles.push_back({part, key, value, source});
  };
  single("corner_head_b", "value", tr("出隅の柱頭の B"), tr("空欄：0.8（柱脚と同じ）"));
  single("friction", "mu", tr("押される筋かいの摩擦係数 μ"), tr("空欄：減らさない"));
  single("unit_shear", "kn_m", tr("壁倍率 1 あたりの耐力 kN/m"), tr("空欄：1.96（告示1100号 第三の式から）"));
  in->addLayout(form);
  auto* apply = new QPushButton(tr("入力を反映"));
  apply->setObjectName(QStringLiteral("jointCheckApply"));
  auto* scroll = new QScrollArea;
  scroll->setWidgetResizable(true);
  scroll->setWidget(inputs);
  auto* inputPage = new QWidget;
  auto* inputLayout = new QVBoxLayout(inputPage);
  inputLayout->addWidget(scroll, 1);
  inputLayout->addWidget(apply, 0, Qt::AlignRight);
  tabs->addTab(inputPage, tr("入力（金物の耐力・軸力・検定比）"));
  auto* basis = new QPlainTextEdit;
  basis->setObjectName(QStringLiteral("jointCheckBasis"));
  basis->setReadOnly(true);
  tabs->addTab(basis, tr("式と根拠"));

  auto* message = new QLabel;
  message->setObjectName(QStringLiteral("jointCheckMessage"));
  message->setWordWrap(true);
  layout->addWidget(message);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
  layout->addWidget(buttons);
  QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

  json result;
  std::vector<QString> pullTexts;
  const auto fill = [&] {
    result = json::parse(doc::chainAnswer(modeler_.document(), "joints"));
    const auto& counts = result.at("counts");
    const auto told = [&](const char* group) {
      const auto& c = counts.at(group);
      return tr("参考値内 %1・外れる %2・未評価 %3").arg(c.at("within").get<int>()).arg(c.at("over").get<int>()).arg(c.at("not_evaluated").get<int>());
    };
    summary->setText(tr("柱頭・柱脚：%1　筋かいの端：%2\n%3%4")
                         .arg(told("ends"), told("braces"), q(result.value("notice", std::string())),
                              result.at("missing").empty() ? QString() : tr("\n足りない物：") + joined(result.at("missing"))));
    for (auto* t : {ends, pulls, braces}) t->setRowCount(0);
    pullTexts.clear();
    for (const auto& c : result.at("columns")) {
      const QString floor = q(c.value("floor", std::string())), number = QString::number(c.at("number").get<int>());
      const QString where = !c.at("corner").is_boolean() ? QStringLiteral("—") : c.at("corner").get<bool>() ? tr("出隅") : tr("その他");
      for (const char* end : {"head", "foot"}) {
        const auto& e = c.at("ends").at(end);
        const auto word = [&](const char* key) { return e.contains(key) && e.at(key).is_string() ? q(e.at(key).get<std::string>()) : QStringLiteral("—"); };
        QStringList why;
        if (!e.at("missing").empty()) why << joined(e.at("missing"));
        else if (e.contains("assumed") && !e.at("assumed").empty()) why << joined(e.at("assumed"));
        QStringList lifts;  // lane structfig1: the vertical loads alone
        for (const auto& v : e.value("vertical", json::array()))
          lifts << QStringLiteral("%1 %2 kN %3").arg(q(v.value("label", std::string())), num(v, "pull_kn"), statusWord(v.value("status", std::string()))) +
                       (v.at("ratio").is_number() ? tr("（比 %1）").arg(num(v, "ratio")) : QString());
        QString equivalent = num(e, "equivalent_n");
        if (e.contains("equivalent_mark")) equivalent += QStringLiteral(" ") + word("equivalent_mark");
        addRow(ends, {floor, number, where, QLatin1String(end) == QLatin1String("head") ? tr("柱頭") : tr("柱脚"), num(e, "pull_kn"), word("case"),
                      e.at("mark").is_string() ? word("mark") : e.at("status") == "none" ? QStringLiteral("—") : tr("未入力"), num(e, "ta_kn"), num(e, "ratio"),
                      e.at("combined").is_object() ? num(e.at("combined"), "value") : QStringLiteral("—"), word("needed_mark"), equivalent,
                      c.contains("n_joint") ? q(c.at("n_joint").get<std::string>()) + QStringLiteral("（N %1）").arg(num(c, "n_value")) : QStringLiteral("—"),
                      statusWord(e.value("status", std::string())), lifts.isEmpty() ? QStringLiteral("—") : lifts.join(QStringLiteral("／")), why.join(QStringLiteral("／"))});
        if (e.at("combined").is_object()) ends->item(ends->rowCount() - 1, 9)->setToolTip(q(e.at("combined").value("text", std::string())));
      }
      for (const auto& p : c.at("cases")) {
        addRow(pulls, {floor, number, where, q(p.value("direction", std::string())) + (p.at("load") == "+" ? QStringLiteral("＋") : QStringLiteral("−")), num(p, "dq"), num(p, "height_m"),
                       num(p, "b_head"), num(p, "b_foot"), num(p, "upper_kn"), c.at("nw_kn").is_number() ? num(c, "nw_kn") : tr("未入力（0）"), num(p, "head_kn"), num(p, "foot_kn"),
                       q(p.value("text", std::string()))});
        QString more = floor + tr(" 柱 ") + number + QStringLiteral("（") + where + QStringLiteral("）\n") + q(p.value("text", std::string()));
        for (const auto& u : p.at("upper"))
          more += tr("\n上の階（%1 階）の柱 %2：ΔQa %3 × H %4 × B %5 × β %6 × α %7 ＝ %8 kN")
                      .arg(u.at("storey").get<int>()).arg(u.at("number").get<int>()).arg(num(u, "dq"), num(u, "height_m"), num(u, "b"), num(u, "beta", 3),
                           u.at("alpha").is_number() ? num(u, "alpha") : tr("1.00（検定比が未入力）"), num(u, "kn"));
        if (!c.value("nw_source", std::string()).empty()) more += tr("\n軸力の出典：") + q(c.value("nw_source", std::string()));
        if (!c.at("blocked").empty()) more += tr("\n未評価：") + joined(c.at("blocked"));
        pullTexts.push_back(more);
      }
    }
    for (const auto& b : result.at("braces"))
      addRow(braces, {b.contains("floor") ? q(b.at("floor").get<std::string>()) : QStringLiteral("—"),
                      (b.contains("class_name") ? q(b.at("class_name").get<std::string>()) : QStringLiteral("—")) + (b.value("cross", false) ? tr("（たすき掛け）") : QString()),
                      b.contains("wall") ? q(b.at("wall").get<std::string>()) : QStringLiteral("—"), b.contains("spec") ? q(b.at("spec").get<std::string>()) : QStringLiteral("—"),
                      num(b, "tension_kn_m"), num(b, "length_m"), num(b, "tension_kn"), num(b, "compression_kn"), num(b, "capacity_kn"), num(b, "ratio"),
                      statusWord(b.value("status", std::string())), q(b.value("text", std::string()))});
    for (auto* t : {ends, pulls, braces}) fit(t);
    QStringList lines;
    lines << tr("壁倍率 1 あたり %1 kN/m：%2").arg(num(result.at("unit_shear"), "kn_m"), q(result.at("unit_shear").value("basis", std::string())));
    for (const char* part : {"assumptions", "basis"})
      if (result.contains(part))
        for (const auto& t : result.at(part)) lines << QStringLiteral("・") + q(t.get<std::string>());
    basis->setPlainText(lines.join(QLatin1Char('\n')));
    if (pulls->rowCount() > 0) pulls->setCurrentCell(0, 0);
  };
  const auto addAxialRow = [&](const std::string& key, const json& row) {
    const int r = axial->rowCount();
    axial->insertRow(r);
    auto* who = new QComboBox;
    who->addItem(tr("柱（全部）"), QStringLiteral("role:column"));
    who->addItem(tr("通し柱（全部）"), QStringLiteral("role:through_column"));
    for (const auto& f : result.at("storeys")) {
      const QString at = QStringLiteral("@%1").arg(f.at("index").get<int>()), name = q(f.at("name").get<std::string>());
      who->addItem(tr("%1の柱（全部）").arg(name), QString(QStringLiteral("role:column") + at));
      who->addItem(tr("%1の通し柱（全部）").arg(name), QString(QStringLiteral("role:through_column") + at));
    }
    for (const auto& c : result.at("columns"))
      who->addItem(q(c.value("floor", std::string())) + tr(" 柱 ") + QString::number(c.at("number").get<int>()),
                   q("member:" + c.value("column", std::string()) + "@" + std::to_string(c.at("storey").get<int>())));
    if (who->findData(q(key)) < 0) who->addItem(q(key), q(key));
    who->setCurrentIndex(who->findData(q(key)));
    axial->setCellWidget(r, 0, who);
    axial->setItem(r, 1, new QTableWidgetItem(given(row, "n_kn")));
    axial->setItem(r, 2, new QTableWidgetItem(q(row.value("source", std::string()))));
    axial->setItem(r, 3, new QTableWidgetItem(given(row, "lift_kn")));
  };
  const auto part = [&](const char* key) { return result.at("input").value(key, json::object()); };
  const auto fillInputs = [&] {
    for (auto* t : {capacity, braceJoint, ratio, axial}) t->setRowCount(0);
    const json caps = part("capacity"), joints = part("brace_joint"), ratios = part("storey_ratio");
    for (const auto& j : construction::jointMethods()) {
      const json row = caps.value(j.mark, json::object());
      addRow(capacity, {q(j.mark), q(j.name), given(row, "ta_kn"), given(row, "ta_long_kn"), given(row, "qa_kn"), given(row, "n"), q(row.value("source", std::string()))});
      lock(capacity, capacity->rowCount() - 1, 0);
      lock(capacity, capacity->rowCount() - 1, 1);
    }
    for (const char* cls : kBraces) {
      const json row = joints.value(cls, json::object());
      addRow(braceJoint, {QString(QLatin1String(cls)).replace(QLatin1Char('x'), QStringLiteral("×")) + tr(" 以上"), given(row, "tension_kn"), QString(), q(row.value("source", std::string()))});
      const int r = braceJoint->rowCount() - 1;
      lock(braceJoint, r, 0);
      auto* how = new QComboBox;
      how->addItem(tr("未入力"), QString());
      how->addItem(tr("柱と横架材に留める"), QStringLiteral("beam"));
      how->addItem(tr("柱だけに留める"), QStringLiteral("column"));
      how->setCurrentIndex(std::max(0, how->findData(q(row.value("fastened", std::string())))));
      braceJoint->setCellWidget(r, 2, how);
    }
    for (const auto& f : result.at("storeys")) {
      const json row = ratios.value(f.at("id").get<std::string>(), json::object());
      addRow(ratio, {q(f.at("name").get<std::string>()), given(row, "X"), given(row, "Y"), q(row.value("source", std::string()))});
      ratio->item(ratio->rowCount() - 1, 0)->setData(Qt::UserRole, q(f.at("id").get<std::string>()));
      lock(ratio, ratio->rowCount() - 1, 0);
    }
    const json forces = part("axial");
    for (const auto& [key, row] : forces.items()) addAxialRow(key, row);
    for (const auto& one : singles) {
      const json row = part(one.part);
      one.value->setText(given(row, one.key));
      one.source->setText(q(row.value("source", std::string())));
    }
    for (auto* t : {capacity, braceJoint, ratio, axial}) fitColumnsToContents(t);
  };
  fill();
  fillInputs();
  const auto showDetail = [&] {
    const int r = pulls->currentRow();
    detail->setPlainText(r >= 0 && r < static_cast<int>(pullTexts.size()) ? pullTexts[static_cast<std::size_t>(r)] : QString());
  };
  showDetail();
  QObject::connect(pulls, &QTableWidget::itemSelectionChanged, &dialog, showDetail);
  QObject::connect(addAxial, &QPushButton::clicked, &dialog, [&] {
    addAxialRow("role:column", json::object());
    fitColumnsToContents(axial);
  });
  QObject::connect(removeAxial, &QPushButton::clicked, &dialog, [&] {
    if (axial->currentRow() >= 0) axial->removeRow(axial->currentRow());
  });
  QObject::connect(apply, &QPushButton::clicked, &dialog, [&] {
    QString wrong;
    const auto put = [&](json& row, const char* key, const QString& text, const QString& what) {
      if (text.trimmed().isEmpty()) return;
      const auto v = numberFromText(text);
      if (v) row[key] = *v;
      else if (wrong.isEmpty()) wrong = tr("%1「%2」は数で入れます").arg(what, text);
    };
    // a map as it is in the table: what is no longer there is taken away
    const auto map = [&](const char* key) {
      json m = json::object();
      const json before = part(key);
      for (const auto& one : before.items()) m[one.key()] = nullptr;
      return m;
    };
    json caps = map("capacity"), joints = map("brace_joint"), ratios = map("storey_ratio"), forces = map("axial"), change = json::object();
    const auto keep = [&](json& m, const std::string& key, json row, const QString& source) {
      if (!s(source).empty()) row["source"] = s(source);
      if (!row.empty()) m[key] = std::move(row);
    };
    for (int r = 0; r < capacity->rowCount(); ++r) {
      json row = json::object();
      const QString mark = textAt(capacity, r, 0);
      put(row, "ta_kn", textAt(capacity, r, 2), mark + tr(" の引張り"));
      put(row, "ta_long_kn", textAt(capacity, r, 3), mark + tr(" の長期の引張り"));
      put(row, "qa_kn", textAt(capacity, r, 4), mark + tr(" のせん断"));
      put(row, "n", textAt(capacity, r, 5), mark + tr(" の n"));
      keep(caps, s(mark), row, textAt(capacity, r, 6));
    }
    for (int r = 0; r < braceJoint->rowCount(); ++r) {
      json row = json::object();
      put(row, "tension_kn", textAt(braceJoint, r, 1), textAt(braceJoint, r, 0) + tr(" の引張り"));
      if (const auto* how = qobject_cast<QComboBox*>(braceJoint->cellWidget(r, 2)); how && !how->currentData().toString().isEmpty()) row["fastened"] = s(how->currentData().toString());
      keep(joints, kBraces[r], row, textAt(braceJoint, r, 3));
    }
    for (int r = 0; r < ratio->rowCount(); ++r) {
      json row = json::object();
      put(row, "X", textAt(ratio, r, 1), tr("検定比 X"));
      put(row, "Y", textAt(ratio, r, 2), tr("検定比 Y"));
      keep(ratios, s(ratio->item(r, 0)->data(Qt::UserRole).toString()), row, textAt(ratio, r, 3));
    }
    for (int r = 0; r < axial->rowCount(); ++r) {
      const auto* who = qobject_cast<QComboBox*>(axial->cellWidget(r, 0));
      const std::string key = s(who->currentData().toString());
      if (forces.contains(key) && forces.at(key).is_object() && wrong.isEmpty()) wrong = tr("「%1」の軸力の行が 2 つあります").arg(who->currentText());
      json row = json::object();
      put(row, "n_kn", textAt(axial, r, 1), tr("軸力"));
      put(row, "lift_kn", textAt(axial, r, 3), tr("屋根の風の吹上げ"));
      keep(forces, key, row, textAt(axial, r, 2));
    }
    for (const auto& one : singles) {
      json row = json::object();
      put(row, one.key, one.value->text(), QString());
      if (!s(one.source->text()).empty()) row["source"] = s(one.source->text());
      change[one.part] = row.empty() ? json(nullptr) : row;
    }
    if (!wrong.isEmpty()) {
      message->setText(wrong);
      return;
    }
    change["capacity"] = caps;
    change["brace_joint"] = joints;
    change["storey_ratio"] = ratios;
    change["axial"] = forces;
    const auto text = doc::jointCheckText(modeler_.document(), change.dump());
    const Status status = text ? doc::setJointCheck(modeler_, *text) : Status::failure(text.error());
    if (!status) {
      message->setText(userMessage(q(status.message())));
      return;
    }
    fill();
    fillInputs();
    showDetail();
    message->setText(tr("入力を反映して、計算し直しました（Ctrl+Z で戻せます）"));
    tabs->setCurrentIndex(0);
  });
  const QRect area = screen() ? screen()->availableGeometry() : QRect(0, 0, 1200, 800);
  dialog.resize(std::min(1280, area.width() * 9 / 10), std::min(800, area.height() * 9 / 10));
  dialog.exec();
}

}  // namespace sbr::app
