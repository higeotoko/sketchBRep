// Lane member1 (docs/lanes/member1.md): 柱と梁の検定（長期・短期、参考）: one table of every column and beam with its ratio for each
// combination of 令第82条, and the inputs it needs (the snow, the columns' timber, the forces given with their source). The
// inputs are one undo step when 「入力を反映」 is pressed; the table is worked out again. Nothing is guessed: an empty cell is 未入力.
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScreen>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <functional>
#include <map>
#include <nlohmann/json.hpp>

#include "BeamDetailTab.h"  // docs/lanes/structurecalc.md
#include "WindowsAhead.h"  // lane guispeed1
#include "DialogButtons.h"
#include "InputLinks.h"
#include "MeaningColors.h"
#include "WindBeamTab.h"  // docs/lanes/structurecalc.md
#include "MainWindow.h"
#include "Messages.h"
#include "NumberFields.h"
#include "TableColumns.h"
#include "sbr/LimitText.h"  // lane wallsafe1
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/StructuralChain.h"
#include "sbr/doc/MemberCheck.h"

namespace sbr::app {
namespace {
using nlohmann::json;
QString q(const std::string& s) { return QString::fromStdString(s); }
std::string s(const QString& t) { return t.trimmed().toStdString(); }
QString statusWord(const std::string& status) {
  return status == "within" ? QStringLiteral("参考値内") : status == "over" ? QStringLiteral("外れる") : QStringLiteral("未評価");
}
// The largest ratio of a case, "未" beside it when a part is not worked out.
QString caseCell(const json& c) {
  double most = -1;
  for (const char* part : {"compression", "bending", "shear"})
    if (c.contains(part) && c.at(part).is_object()) most = std::max(most, c.at(part).value("ratio", 0.0));
  const bool open = !c.at("missing").empty();
  return most < 0 ? QStringLiteral("未評価") : QString::fromStdString(besideLimit(most, 1, 2, most > 1)) + (open ? QStringLiteral("（未評価あり）") : QString());
}
QString detailOf(const json& m) {
  QStringList lines{q(m.value("text", std::string()))};
  const auto part = [](const json& c, const char* key, const QString& name) {
    if (!c.contains(key) || !c.at(key).is_object()) return QString();
    const json& p = c.at(key);
    return QStringLiteral("%1 %2 / %3 ＝ %4").arg(name).arg(p.value("stress", 0.0), 0, 'f', 2).arg(p.value("allowable", 0.0), 0, 'f', 2).arg(QString::fromStdString(besideLimit(p.value("ratio", 0.0), 1, 2, p.value("ratio", 0.0) > 1)));
  };
  for (const auto& c : m.at("cases")) {
    QStringList parts;
    for (const auto& t : {part(c, "compression", QStringLiteral("圧縮")), part(c, "bending", QStringLiteral("曲げ")), part(c, "shear", m.value("group", std::string()) == "beam" ? QStringLiteral("梁のせん断") : QStringLiteral("せん断"))})
      if (!t.isEmpty()) parts << t;
    QStringList lacks;
    for (const auto& t : c.at("missing")) lacks << q(t.get<std::string>());
    lines << q(c.value("label", std::string())) + QStringLiteral("（") + q(c.value("formula", std::string())) + QStringLiteral("）：") + statusWord(c.value("status", std::string())) +
                 (parts.isEmpty() ? QString() : QStringLiteral("。") + parts.join(QStringLiteral("、")) + QStringLiteral(" N/mm²")) +
                 (lacks.isEmpty() ? QString() : QStringLiteral("。") + lacks.join(QStringLiteral("／")));
  }
  if (m.at("deflection").is_object()) lines << q(m.at("deflection").value("text", std::string()));
  if (m.at("timber").is_string()) lines << QStringLiteral("材：") + q(m.at("timber").get<std::string>());
  return wordsForPerson(lines.join(QLatin1Char('\n')));
}
}  // namespace

void MainWindow::showMemberCheckDialog() {
  if (!memberChecksAhead(this, modeler_.document())) return;  // lane guispeed1: worked out before the window, said and stoppable
  InputDialog dialog(this);
  dialog.setObjectName(QStringLiteral("memberCheckDialog"));
  dialog.setWindowTitle(tr("柱と梁の検定（長期・短期、参考）"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* summary = new QLabel;
  summary->setObjectName(QStringLiteral("memberCheckSummary"));
  summary->setWordWrap(true);
  layout->addWidget(summary);
  // Lane uxreview2: what is missing, once and with its place to press; it was in every row of the table, cut off.
  auto* lacking = new QLabel;
  lacking->setObjectName(QStringLiteral("memberCheckMissing"));
  lacking->setWordWrap(true);
  lacking->setTextInteractionFlags(Qt::TextBrowserInteraction);
  layout->addWidget(lacking);
  auto* tabs = new QTabWidget;
  tabs->setObjectName(QStringLiteral("memberCheckTabs"));
  layout->addWidget(tabs, 1);

  // ---- the table
  auto* page = new QWidget;
  auto* pageLayout = new QVBoxLayout(page);
  auto* show = new QComboBox;  // the few over their value were among all the rows
  show->setObjectName(QStringLiteral("memberCheckShow"));
  for (const char* status : {"", "over", "not_evaluated"}) show->addItem(QString(), QLatin1String(status));
  auto* showRow = new QHBoxLayout;
  showRow->addWidget(new QLabel(tr("見せる部材")));
  showRow->addWidget(show);
  showRow->addStretch(1);
  pageLayout->addLayout(showRow);
  auto* table = new QTableWidget;
  table->setObjectName(QStringLiteral("memberCheckTable"));
  table->setEditTriggers(QAbstractItemView::NoEditTriggers);
  table->setSelectionBehavior(QAbstractItemView::SelectRows);
  table->setSelectionMode(QAbstractItemView::SingleSelection);
  pageLayout->addWidget(table, 3);
  auto* detail = new QPlainTextEdit;
  detail->setObjectName(QStringLiteral("memberCheckDetail"));
  detail->setReadOnly(true);
  pageLayout->addWidget(detail, 1);
  tabs->addTab(page, tr("検定比の表"));

  // ---- the inputs
  auto* inputs = new QWidget;
  auto* inputLayout = new QVBoxLayout(inputs);
  auto* form = new QFormLayout;
  inputLayout->addLayout(form);
  auto* region = new QComboBox;
  region->setObjectName(QStringLiteral("memberSnowRegion"));
  region->addItem(tr("地域のデータから（無ければ未入力）"), QString());
  region->addItem(tr("多雪区域でない"), QStringLiteral("general"));
  region->addItem(tr("多雪区域"), QStringLiteral("heavy"));
  form->addRow(tr("多雪区域（令86条2項）"), region);
  auto* depth = new QLineEdit;
  depth->setObjectName(QStringLiteral("memberSnowDepth"));
  depth->setPlaceholderText(tr("空欄：敷地の地域の値"));
  form->addRow(tr("垂直積雪量 cm"), depth);
  auto* unit = new QLineEdit;
  unit->setObjectName(QStringLiteral("memberSnowUnit"));
  unit->setPlaceholderText(tr("空欄：多雪区域でなければ 20"));
  form->addRow(tr("積雪の単位荷重 N/㎡/cm"), unit);
  auto* noGuards = new QCheckBox(tr("屋根に雪止めが無い（勾配に応じて減らす。令86条4項）"));
  noGuards->setObjectName(QStringLiteral("memberSnowNoGuards"));
  form->addRow(QString(), noGuards);
  auto* snowSource = new QLineEdit;
  snowSource->setObjectName(QStringLiteral("memberSnowSource"));
  snowSource->setPlaceholderText(tr("例：〇〇県建築基準法施行細則（値を入れた時は必須）"));
  form->addRow(tr("積雪の値の出典"), snowSource);
  auto* columnRow = new QComboBox;
  columnRow->setObjectName(QStringLiteral("memberColumnTimber"));
  columnRow->addItem(tr("柱の小径・構造材料の入力から"), QString());
  columnRow->addItem(tr("自分の値を入れる"), QStringLiteral("own"));
  for (const auto& r : doc::timberStrengthRows())
    if (r.fc > 0) columnRow->addItem(q(r.kind + " " + r.species + " " + r.grade) + QStringLiteral("（Fc %1）").arg(r.fc, 0, 'f', 1), q(r.id));
  form->addRow(tr("柱の材"), columnRow);
  auto* lamina = new QComboBox;
  lamina->setObjectName(QStringLiteral("memberColumnLamina"));
  lamina->addItem(tr("（選んでいない）"), QString());
  for (const auto& l : doc::laminaSpecies()) lamina->addItem(q(l.species), q(l.id));
  for (const auto& c : doc::lvlShearClasses()) lamina->addItem(tr("LVL %1種 %2（Fs %3）").arg(QLatin1Char(c.kind)).arg(q(c.id)).arg(std::min(c.fs, c.fsFlat), 0, 'f', 1), QStringLiteral("shear|") + q(c.id));
  form->addRow(tr("集成材のラミナの樹種・LVL の水平せん断区分"), lamina);
  auto* strengths = new QHBoxLayout;
  std::map<std::string, QLineEdit*> strength;
  for (const char* key : {"fc", "ft", "fb", "fs"}) {
    auto* field = new QLineEdit;
    field->setObjectName(QStringLiteral("memberColumn_%1").arg(QLatin1String(key)));
    field->setPlaceholderText(QString(QLatin1String(key)).replace(0, 1, QStringLiteral("F")));
    strengths->addWidget(field);
    strength[key] = field;
  }
  auto* timberSource = new QLineEdit;
  timberSource->setObjectName(QStringLiteral("memberColumnSource"));
  timberSource->setPlaceholderText(tr("出典"));
  strengths->addWidget(timberSource, 2);
  form->addRow(tr("自分の基準強度 N/mm²"), strengths);
  const auto columnFields = [=] {
    const QString id = columnRow->currentData().toString();
    for (const auto& [key, field] : strength) field->setEnabled(id == QLatin1String("own"));
    timberSource->setEnabled(id == QLatin1String("own"));
    lamina->setEnabled(id.startsWith(QLatin1String("glulam/")) || id.startsWith(QLatin1String("lvl/")));
  };
  QObject::connect(columnRow, &QComboBox::currentIndexChanged, &dialog, columnFields);
  auto* told = new QLabel(tr("部材の力：柱は G＋P・S・W・K の軸力（圧縮が正）・曲げ・せん断、梁は W・K の曲げ・せん断。無い時は 0 と入れます（空欄は未入力）。"
                             "1 本ずつの行が、種類ごとの行より先に使われます。"));
  told->setWordWrap(true);
  inputLayout->addWidget(told);
  auto* forces = new QTableWidget(0, 6);
  forces->setObjectName(QStringLiteral("memberForceTable"));
  forces->setHorizontalHeaderLabels({tr("どの部材"), tr("荷重"), tr("軸力 kN"), tr("曲げ kN·m"), tr("せん断 kN"), tr("出典（どの計算か）")});
  inputLayout->addWidget(forces, 1);
  auto* forceButtons = new QHBoxLayout;
  auto* addRow = new QPushButton(tr("行を足す"));
  addRow->setObjectName(QStringLiteral("memberForceAdd"));
  auto* addPicked = new QPushButton(tr("表で選んだ部材の行を足す"));
  addPicked->setObjectName(QStringLiteral("memberForceAddPicked"));
  auto* removeRow = new QPushButton(tr("選んだ行を消す"));
  removeRow->setObjectName(QStringLiteral("memberForceRemove"));
  auto* apply = new QPushButton(tr("入力を反映"));
  apply->setObjectName(QStringLiteral("memberCheckApply"));
  for (auto* b : {addRow, addPicked, removeRow}) forceButtons->addWidget(b);
  forceButtons->addStretch(1);
  forceButtons->addWidget(apply);
  inputLayout->addLayout(forceButtons);
  tabs->addTab(inputs, tr("入力（積雪・柱の材・部材の力）"));

  auto* message = new QLabel;
  message->setObjectName(QStringLiteral("memberCheckMessage"));
  message->setWordWrap(true);
  layout->addWidget(message);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
  // Lane uiwin5: from a row of the table to the member (nothing led there), and Enter in a field puts the inputs in (it added a row).
  auto* place = buttons->addButton(tr("この部材を見る"), QDialogButtonBox::ActionRole);
  place->setObjectName(QStringLiteral("memberCheckPlace"));
  place->setToolTip(tr("窓を閉じて、表で選んだ部材をモデルで選び、寄って色を付けます。この窓をもう一度開くと、同じ部材の行に戻ります"));
  markMain(place);
  for (auto* b : {addRow, addPicked, removeRow}) b->setAutoDefault(false);
  layout->addWidget(buttons);
  QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

  const auto workWind = addWindBeamTabs(tabs, modeler_, message);  // lane windbeam1
  const auto workDetails = addBeamDetailTabs(tabs, modeler_, message, workWind);  // lane beam2
  const auto workBeams = [&] { workDetails(), workWind(); };

  json result;
  std::vector<std::pair<QString, QString>> targets;  // the words and the key
  const auto addForce = [&](const std::string& key, const std::string& load, const json& f, const std::string& source) {
    const int r = forces->rowCount();
    forces->insertRow(r);
    auto* who = new QComboBox;
    for (const auto& [words, k] : targets) who->addItem(words, k);
    int at = who->findData(q(key));
    if (at < 0) {  // a member of its own, or one no longer in the model
      QString words = q(key);
      for (const auto& m : result.at("members"))
        if (m.value("key", std::string()) == key)
          words = q((m.value("group", std::string()) == "column" ? m.value("storey", std::string()) + "階 " : m.value("storey", std::string()) + " ") + m.value("name", std::string()) + "（" +
                    m.value("place", std::string()) + "）");
      who->addItem(words, q(key));
      at = who->count() - 1;
    }
    who->setCurrentIndex(at);
    forces->setCellWidget(r, 0, who);
    auto* kind = new QComboBox;
    kind->addItem(tr("固定＋積載 G＋P"), QStringLiteral("gp"));
    kind->addItem(tr("積雪 S"), QStringLiteral("s"));
    kind->addItem(tr("風圧力 W"), QStringLiteral("w"));
    kind->addItem(tr("地震力 K"), QStringLiteral("k"));
    kind->setCurrentIndex(std::max(0, kind->findData(q(load))));
    forces->setCellWidget(r, 1, kind);
    int column = 2;
    for (const char* part : {"n_kn", "m_knm", "q_kn"})
      forces->setItem(r, column++, new QTableWidgetItem(f.contains(part) ? QString::number(f.at(part).get<double>(), 'g', 10) : QString()));
    forces->setItem(r, 5, new QTableWidgetItem(q(source)));
  };
  const auto showRows = [&] {
    const std::string only = s(show->currentData().toString());
    int first = -1;
    for (int r = 0; r < table->rowCount(); ++r) {
      const bool shown = only.empty() || result.at("members").at(static_cast<std::size_t>(r)).value("status", std::string()) == only;
      table->setRowHidden(r, !shown);
      if (shown && first < 0) first = r;
    }
    if (first < 0) table->setCurrentCell(-1, -1);
    else if (table->currentRow() < 0 || table->isRowHidden(table->currentRow())) table->setCurrentCell(first, 0);
  };
  QObject::connect(show, &QComboBox::currentIndexChanged, &dialog, showRows);
  const auto fill = [&] {
    if (const auto ahead = memberChecksAhead(&dialog, modeler_.document())) result = json::parse(keptMemberChecks(*ahead));
    else return dialog.reject();  // stopped
    const auto& counts = result.at("counts");
    const auto told = [&](const char* group) {
      const auto& c = counts.at(group);
      return tr("参考値内 %1・外れる %2・未評価 %3").arg(c.at("within").get<int>()).arg(c.at("over").get<int>()).arg(c.at("not_evaluated").get<int>());
    };
    const bool none = result.at("members").empty();
    QStringList lines{tr("柱：%1　梁：%2").arg(told("column"), told("beam"))};
    for (const auto& [name, part] : {std::pair(tr("積雪："), "snow"), std::pair(tr("柱の材："), "column_timber")})  // what is missing is below, once
      if (const QString words = q(result.at(part).value("text", std::string())); !words.contains(QStringLiteral("未入力")) && !words.contains(QStringLiteral("入っていません")))
        lines << name + words;
    lines << q(result.value("notice", std::string()));
    summary->setText(none ? tr("検定する柱・梁がモデルにありません。ツール › 木造 › 木造架構を作成・作り直し で架構を作るか、柱と梁を置いてから開きます。")
                          : wordsForPerson(lines.join(QLatin1Char('\n'))));
    std::vector<std::pair<QString, int>> lacks;  // the words, and how many members they hold back
    int over = 0, open = 0;
    for (const auto& m : result.at("members")) {
      const std::string status = m.value("status", std::string());
      over += status == "over";
      open += status == "not_evaluated";
      for (const auto& t : m.value("missing", json::array())) {
        const QString words = q(t.get<std::string>());
        const auto at = std::find_if(lacks.begin(), lacks.end(), [&](const auto& l) { return l.first == words; });
        if (at == lacks.end()) lacks.emplace_back(words, 1);
        else ++at->second;
      }
    }
    std::stable_sort(lacks.begin(), lacks.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    QStringList missing, rest;
    for (std::size_t i = 0; i < lacks.size() && i < 5; ++i) missing << tr("%1（%2 本）").arg(lacks[i].first).arg(lacks[i].second);
    if (lacks.size() > 5) rest << tr("ほか %1 件は、表の行を選ぶと下に出ます。").arg(lacks.size() - 5);
    lacking->setText(missingAsLinks(tr("足りない物（青い文字を押すと、入れる所へ行きます）："), missing, rest));
    lacking->setVisible(!lacks.empty());
    show->setItemText(0, tr("全部（%1）").arg(result.at("members").size()));
    show->setItemText(1, tr("外れる部材（%1）").arg(over));
    show->setItemText(2, tr("未評価の部材（%1）").arg(open));
    // the cases' columns: those of the region
    std::vector<std::pair<std::string, QString>> cases;
    targets = {{tr("柱（全部）"), QStringLiteral("role:column")}, {tr("通し柱（全部）"), QStringLiteral("role:through_column")}};
    std::map<QString, QString> more;
    for (const auto& m : result.at("members")) {
      if (cases.empty())
        for (const auto& c : m.at("cases")) cases.emplace_back(c.value("case", std::string()), q(c.value("label", std::string())));
      const std::string kind = m.value("kind", std::string()), storey = m.value("storey", std::string());
      const bool column = m.value("group", std::string()) == "column";
      const QString name = q(m.value("name", std::string()));
      if (!column) more[q("role:" + kind)] = name + tr("（全部）");
      more[q("role:" + kind + "@" + storey)] = column ? tr("%1階の%2").arg(q(storey), name) : tr("%1 の%2").arg(q(storey), name);
    }
    for (const auto& [key, words] : more) targets.emplace_back(words, key);
    QStringList headers{tr("階"), tr("部材"), tr("位置"), tr("断面"), tr("長さ mm"), QStringLiteral("λ")};
    for (const auto& [id, label] : cases) headers << label;
    headers << tr("たわみ") << tr("結果") << tr("未評価の理由");
    table->clear();
    table->setColumnCount(static_cast<int>(headers.size()));
    table->setHorizontalHeaderLabels(headers);
    table->setRowCount(static_cast<int>(result.at("members").size()));
    int r = 0;
    for (const auto& m : result.at("members")) {
      const auto& sec = m.at("section");
      const std::string floor = m.value("storey", std::string());
      QStringList cells{floor == "0" ? QStringLiteral("—") : q(floor), q(m.value("name", std::string())), q(m.value("place", std::string())),
                        QStringLiteral("%1×%2").arg(sec.value("width_mm", 0.0), 0, 'f', 0).arg(sec.value("depth_mm", 0.0), 0, 'f', 0),
                        QString::number(m.value("length_mm", 0.0), 'f', 0), m.at("slenderness").is_number() ? QString::number(m.at("slenderness").get<double>(), 'f', 1) : QStringLiteral("—")};
      for (const auto& c : m.at("cases")) cells << caseCell(c);
      const auto& sag = m.at("deflection");
      cells << (!sag.is_object() ? QStringLiteral("—") : sag.at("ratio").is_number() ? QString::fromStdString(besideLimit(sag.at("ratio").get<double>(), 1, 2, sag.at("ratio").get<double>() > 1))
                                                       : sag.value("status", std::string()) == "not_needed" ? tr("検証不要") : tr("未評価"));
      cells << statusWord(m.value("status", std::string())) << wordsForPerson(q(m.value("reason", std::string())));
      for (int c = 0; c < cells.size(); ++c) {
        auto* item = new QTableWidgetItem(cells[c]);
        if (c == cells.size() - 1) item->setToolTip(cells[c]);
        if (c == cells.size() - 2) {
          const std::string status = m.value("status", std::string());
          showMeaning(item, status == "over" ? Meaning::Bad : status == "within" ? Meaning::Good : Meaning::Unrated);
        }
        table->setItem(r, c, item);
      }
      ++r;
    }
    // (the reasons are long: the column is not made as wide as them)
    table->setWordWrap(false);
    table->resizeColumnsToContents();
    const int last = table->columnCount() - 1;
    if (last >= 0) table->setColumnWidth(last, std::min(table->columnWidth(last), 360));
    detail->clear();
    showRows();
  };
  const auto fillInputs = [&] {
    const json in = result.value("input", json::object());
    const json snow = in.value("snow", json::object()), timber = in.value("column_timber", json::object());
    const auto number = [](const json& j, const char* key) { return j.contains(key) ? QString::number(j.at(key).get<double>(), 'g', 10) : QString(); };
    region->setCurrentIndex(std::max(0, region->findData(q(snow.value("region", std::string())))));
    depth->setText(number(snow, "depth_cm"));
    unit->setText(number(snow, "unit_n_m2_cm"));
    noGuards->setChecked(snow.value("no_guards", false));
    snowSource->setText(q(snow.value("source", std::string())));
    columnRow->setCurrentIndex(std::max(0, columnRow->findData(timber.contains("fc") ? QStringLiteral("own") : q(timber.value("row", std::string())))));
    lamina->setCurrentIndex(std::max(0, lamina->findData(timber.contains("shear_class") ? QStringLiteral("shear|") + q(timber.value("shear_class", std::string())) : q(timber.value("lamina", std::string())))));
    for (const auto& [key, field] : strength) field->setText(number(timber, key.c_str()));
    timberSource->setText(q(timber.value("source", std::string())));
    columnFields();
    forces->setRowCount(0);
    const json all = in.value("forces", json::object());
    for (const auto& [key, j] : all.items())
      for (const char* load : {"gp", "s", "w", "k"})
        if (j.contains(load)) addForce(key, load, j.at(load), j.value("source", std::string()));
    fitColumnsToContents(forces);
    dialog.keepAsSaved();
  };
  // The inputs alone (a row of the table picked, or what is shown, is none of them).
  dialog.state = [&] {
    QStringList out{region->currentText(), depth->text(), unit->text(), noGuards->isChecked() ? QStringLiteral("1") : QString(), snowSource->text(), columnRow->currentText(),
                    lamina->currentText(), timberSource->text()};
    for (const auto& [key, field] : strength) out << field->text();
    for (int r = 0; r < forces->rowCount(); ++r) {
      for (int c : {0, 1})
        if (const auto* box = qobject_cast<QComboBox*>(forces->cellWidget(r, c))) out << box->currentData().toString();
      for (int c = 2; c < forces->columnCount(); ++c) out << (forces->item(r, c) ? forces->item(r, c)->text() : QString());
    }
    return out.join(QChar(0x1f));
  };
  fill();
  fillInputs();
  const auto showDetail = [&] {
    const int r = table->currentRow();
    const auto& all = result.at("members");
    detail->setPlainText(r >= 0 && r < static_cast<int>(all.size()) ? detailOf(all.at(static_cast<std::size_t>(r))) : QString());
  };
  showDetail();
  QObject::connect(table, &QTableWidget::itemSelectionChanged, &dialog, showDetail);
  const auto atPage = [=] {  // each page has its own thing for Enter
    const bool checks = tabs->currentIndex() == 0;
    place->setVisible(checks);
    (checks ? place : apply)->setDefault(true);
  };
  atPage();
  QObject::connect(tabs, &QTabWidget::currentChanged, &dialog, atPage);
  const auto placeReady = [&] { place->setEnabled(table->currentRow() >= 0); };
  placeReady();
  QObject::connect(table, &QTableWidget::itemSelectionChanged, &dialog, placeReady);
  if (rowShown_.first == table->objectName() && rowShown_.second < table->rowCount()) {
    table->selectRow(rowShown_.second);
    table->scrollToItem(table->item(rowShown_.second, 0), QAbstractItemView::PositionAtCenter);
    rowShown_ = {};
  }
  QObject::connect(place, &QPushButton::clicked, &dialog, [&] {
    const int r = table->currentRow();
    if (r < 0 || r >= static_cast<int>(result.at("members").size())) return;
    const json& m = result.at("members").at(static_cast<std::size_t>(r));
    std::vector<doc::ObjectId> ids;
    for (const auto& id : m.value("ids", json::array())) ids.push_back(id.get<std::string>());
    if (ids.empty() && m.contains("id") && m.at("id").is_string()) ids.push_back(m.at("id").get<std::string>());
    const std::pair<QString, int> from{table->objectName(), r};
    dialog.reject();  // asks when inputs are not put in yet
    if (dialog.isVisible()) return;
    rowShown_ = from;
    QTimer::singleShot(0, this, [this, ids] { showThings(ids, true); });
  });
  QObject::connect(addRow, &QPushButton::clicked, &dialog, [&] {
    addForce("role:column", "gp", json::object(), "");
    fitColumnsToContents(forces);
  });
  QObject::connect(addPicked, &QPushButton::clicked, &dialog, [&] {
    const int r = table->currentRow();
    if (r < 0 || r >= static_cast<int>(result.at("members").size())) {
      message->setText(tr("検定比の表で、部材の行を選んでから押します。"));
      return;
    }
    const auto& m = result.at("members").at(static_cast<std::size_t>(r));
    addForce(m.value("key", std::string()), m.value("group", std::string()) == "column" ? "gp" : "k", json::object(), "");
    fitColumnsToContents(forces);
  });
  QObject::connect(removeRow, &QPushButton::clicked, &dialog, [&] {
    if (forces->currentRow() >= 0) forces->removeRow(forces->currentRow());
  });
  dialog.apply = [&] {
    QString wrong;
    const auto number = [&](const QString& text, const QString& what) -> std::optional<double> {
      if (text.trimmed().isEmpty()) return std::nullopt;
      const auto v = numberFromText(text);
      if (!v && wrong.isEmpty()) wrong = tr("%1「%2」は数で入れます").arg(what, text);
      return v;
    };
    json snow = json::object(), timber = json::object(), all = json::object();
    if (const std::string r = s(region->currentData().toString()); !r.empty()) snow["region"] = r;
    if (const auto v = number(depth->text(), tr("垂直積雪量"))) snow["depth_cm"] = *v;
    if (const auto v = number(unit->text(), tr("積雪の単位荷重"))) snow["unit_n_m2_cm"] = *v;
    if (noGuards->isChecked()) snow["no_guards"] = true;
    if (!s(snowSource->text()).empty()) snow["source"] = s(snowSource->text());
    const std::string row = s(columnRow->currentData().toString());
    if (row == "own") {
      for (const auto& [key, field] : strength)
        if (const auto v = number(field->text(), tr("柱の基準強度"))) timber[key] = *v;
      timber["source"] = s(timberSource->text());
    } else if (!row.empty()) {
      timber["row"] = row;
      if (const QString picked = lamina->isEnabled() ? lamina->currentData().toString() : QString(); picked.startsWith(QLatin1String("shear|"))) timber["shear_class"] = s(picked.mid(6));
      else if (!picked.isEmpty()) timber["lamina"] = s(picked);
    }
    // what is no longer in the table is taken away
    const json before = result.value("input", json::object()).value("forces", json::object());
    for (const auto& [key, j] : before.items()) {
      (void)j;
      all[key] = nullptr;
    }
    for (int r = 0; r < forces->rowCount(); ++r) {
      const auto combo = [&](int c) { return qobject_cast<QComboBox*>(forces->cellWidget(r, c)); };
      const auto text = [&](int c) { return forces->item(r, c) ? forces->item(r, c)->text() : QString(); };
      const std::string key = s(combo(0)->currentData().toString()), load = s(combo(1)->currentData().toString()), source = s(text(5));
      json f = json::object();
      if (const auto v = number(text(2), tr("軸力"))) f["n_kn"] = *v;
      if (const auto v = number(text(3), tr("曲げ"))) f["m_knm"] = *v;
      if (const auto v = number(text(4), tr("せん断"))) f["q_kn"] = *v;
      json& mine = all[key];
      if (!mine.is_object()) mine = json::object();
      if (mine.contains(load) && wrong.isEmpty()) wrong = tr("「%1」の「%2」の行が 2 つあります").arg(combo(0)->currentText(), combo(1)->currentText());
      if (mine.contains("source") && !source.empty() && mine.at("source") != source && wrong.isEmpty())
        wrong = tr("「%1」の出典が行ごとに違います。同じ部材の行は、同じ出典にまとめて書きます").arg(combo(0)->currentText());
      mine[load] = f;
      if (!source.empty()) mine["source"] = source;
    }
    if (!wrong.isEmpty()) {
      message->setText(wrong);
      return false;
    }
    const auto text = doc::memberCheckText(modeler_.document(), json{{"snow", snow}, {"column_timber", timber}, {"forces", all}}.dump());
    const Status status = text ? modeler_.setMemberCheck(*text) : Status::failure(text.error());
    if (!status) {
      message->setText(wordsForPerson(userMessage(q(status.message()))));
      return false;
    }
    fill();
    fillInputs();
    workBeams();  // lane beam2: the snow is its too
    message->setText(tr("入力を反映して、検定し直しました（Ctrl+Z で戻せます）"));
    tabs->setCurrentIndex(0);
    return true;
  };
  QObject::connect(apply, &QPushButton::clicked, &dialog, [&] { dialog.apply(); });
  QObject::connect(lacking, &QLabel::linkActivated, &dialog, [&](const QString& target) {
    if (target.startsWith(QStringLiteral("field:"))) {
      goToField(&dialog, target.mid(6));
      return;
    }
    const QString why = openInputPlace(target);  // what is typed here stays in its fields
    fill();
    showDetail();
    message->setText(why);
  });
  const QRect area = screen() ? screen()->availableGeometry() : QRect(0, 0, 1200, 800);
  dialog.resize(std::min(1240, area.width() * 9 / 10), std::min(780, area.height() * 9 / 10));
  dialog.exec();
}

}  // namespace sbr::app
