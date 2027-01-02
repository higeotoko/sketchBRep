// Lane eave1 (docs/lanes/structurecalc.md): ツール › 木造 › 軒先・けらば・屋根ふき材の風…: the wind that lifts the 垂木・軒桁・母屋・棟木, the pull
// at the rafters' fastenings, the 耐風梁, the roofing by part, and the inputs with their sources. The same values as the AI's
// eave_checks. 「入力を反映」 is one undo step. An empty cell is 未入力, never 0.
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
#include <set>
#include <map>
#include <nlohmann/json.hpp>
#include <optional>

#include "MainWindow.h"
#include "Messages.h"
#include "NumberFields.h"
#include "TableColumns.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/EaveCheck.h"

namespace sbr::app {
namespace {
using nlohmann::json;
QString q(const std::string& s) { return QString::fromStdString(s); }
std::string s(const QString& t) { return t.trimmed().toStdString(); }
QString num(const json& j, const char* key, int digits = 2) {
  return j.is_object() && j.contains(key) && j.at(key).is_number() ? QString::number(j.at(key).get<double>() + 0.0, 'f', digits) : QStringLiteral("—");
}
QString given(const json& j, const char* key) {
  return j.is_object() && j.contains(key) && j.at(key).is_number() ? QString::number(j.at(key).get<double>(), 'g', 10) : QString();
}
QString word(const json& j, const char* key) { return j.is_object() && j.contains(key) && j.at(key).is_string() ? q(j.at(key).get<std::string>()) : QString(); }
QString statusWord(const QString& status) {
  return status == QLatin1String("within") ? QStringLiteral("参考値内") : status == QLatin1String("over") ? QStringLiteral("外れる") : QStringLiteral("未評価");
}
QString joined(const json& list) {
  QStringList out;
  for (const auto& t : list) out << q(t.get<std::string>());
  return out.join(QStringLiteral("／"));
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
struct Key {
  const char *key, *label;
};
constexpr Key kJoints[] = {{"all", "垂木の接合 全部"}, {"eave", "垂木–軒桁"}, {"purlin", "垂木–母屋"}, {"ridge", "垂木–棟木"}, {"wall", "垂木–壁ぎわの受け材"}};
constexpr Key kSections[] = {{"rafter", "垂木"}, {"purlin", "母屋"}, {"ridge", "棟木"}, {"eave_beam", "軒桁"}, {"wind_beam", "耐風梁"}};
constexpr Key kParts[] = {{"general", "一般"}, {"edge", "周辺"}, {"corner", "隅"}, {"ridge_end", "棟の端"}};
}  // namespace

void MainWindow::showEaveCheckDialog() {
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("eaveCheckDialog"));
  dialog.setWindowTitle(tr("軒先・けらば・屋根ふき材の風（参考）"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* summary = new QLabel;
  summary->setObjectName(QStringLiteral("eaveCheckSummary"));
  summary->setWordWrap(true);
  layout->addWidget(summary);
  auto* tabs = new QTabWidget;
  tabs->setObjectName(QStringLiteral("eaveCheckTabs"));
  layout->addWidget(tabs, 1);

  // One result page: the rows, and under them how the chosen one was worked out.
  struct Page {
    QTableWidget* table = nullptr;
    QPlainTextEdit* detail = nullptr;
    std::vector<QString> texts;
  };
  std::map<std::string, Page> pages;
  const auto page = [&](const char* group, const QString& title, const QStringList& headers) {
    auto* w = new QWidget;
    auto* in = new QVBoxLayout(w);
    Page& p = pages[group];
    p.table = new QTableWidget(0, static_cast<int>(headers.size()));
    p.table->setObjectName(QStringLiteral("eaveTable_") + QLatin1String(group));
    p.table->setHorizontalHeaderLabels(headers);
    p.table->setWordWrap(false);
    p.table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    p.table->setSelectionBehavior(QAbstractItemView::SelectRows);
    p.table->setSelectionMode(QAbstractItemView::SingleSelection);
    p.detail = new QPlainTextEdit;
    p.detail->setObjectName(QStringLiteral("eaveDetail_") + QLatin1String(group));
    p.detail->setReadOnly(true);
    in->addWidget(p.table, 3);
    in->addWidget(p.detail, 2);
    tabs->addTab(w, title);
  };
  page("members", tr("軒とけらばの部材"), {tr("材"), tr("場所"), tr("断面"), tr("受ける幅・間隔 mm"), tr("出 mm"), tr("支えの間 mm"), tr("軒の向きの風"), tr("けたの向きの風・けらば"), tr("軒先とけらばの角"), tr("高い側の出"), tr("いちばん大きい比"), tr("結果"), tr("足りない物")});
  page("joints", tr("接合部"), {tr("接合"), tr("場所"), tr("か所"), tr("受ける長さ mm"), tr("軒の向きの風 N"), tr("けたの向きの風 N"), tr("けらばの出の中 N"), tr("軒先とけらばの角 N"), tr("高い側の出 N"), tr("短期の許容 N"), tr("比"), tr("結果"), tr("足りない物")});
  page("wind_beams", tr("耐風梁"), {tr("梁"), tr("場所"), tr("断面"), tr("柱の間 mm"), tr("風の M N·m"), tr("風の比"), tr("鉛直の比"), tr("足した比"), tr("結果"), tr("足りない物")});
  page("roofing", tr("屋根ふき材"), {tr("屋根"), tr("部位"), tr("勾配 °"), tr("ピーク風力係数"), tr("引きはがす力 N/㎡"), tr("短期の許容 N/㎡"), tr("比"), tr("結果"), tr("足りない物")});

  // ---- the inputs
  auto* inputs = new QWidget;
  auto* in = new QVBoxLayout(inputs);
  const auto words = [&](const QString& t) {
    auto* l = new QLabel(t);
    l->setWordWrap(true);
    in->addWidget(l);
  };
  words(tr("空欄は未入力です（0 とは見ません）。数には出典が要ります。梁・母屋・棟木の材と屋根の重さは「構造・材料の入力」、基準風速 V0 は「敷地の条例の条件」の値を使います。"));
  auto* form = new QFormLayout;
  const auto field = [&](const QString& name, const QString& empty) {
    auto* e = new QLineEdit;
    e->setObjectName(name);
    e->setPlaceholderText(empty);
    return e;
  };
  const auto line = [&](const QString& label, std::initializer_list<QWidget*> widgets) {
    auto* row = new QHBoxLayout;
    for (auto* w : widgets) row->addWidget(w, 1);
    form->addRow(label, row);
  };
  auto* rough = new QComboBox;
  rough->setObjectName(QStringLiteral("eaveRoughness"));
  rough->addItem(tr("粗度区分：未入力"), QString());
  for (const auto& [id, label] : {std::pair<const char*, QString>{"I", tr("Ⅰ（規則で定める、平坦で障害物が無い区域）")}, {"II", tr("Ⅱ")}, {"III", tr("Ⅲ（Ⅰ・Ⅱ・Ⅳのどれでもない区域）")}, {"IV", tr("Ⅳ（規則で定める、都市化が極めて著しい区域）")}})
    rough->addItem(label, QLatin1String(id));
  auto *roughSource = field(QStringLiteral("eaveRoughnessSource"), tr("確かめた資料")), *height = field(QStringLiteral("eaveHeight"), tr("建築物の高さ m（空欄：モデル）")), *eaveHeight = field(QStringLiteral("eaveEaveHeight"), tr("軒の高さ m（空欄：モデル）"));
  line(tr("風"), {rough, roughSource, height, eaveHeight});
  auto *increase = field(QStringLiteral("eaveIncrease"), tr("1〜3（空欄：なし）")), *increaseSource = field(QStringLiteral("eaveIncreaseSource"), tr("出典"));
  line(tr("風圧力の割増し（部材・接合部）"), {increase, increaseSource});
  auto* timber = new QComboBox;
  timber->setObjectName(QStringLiteral("eaveTimberRow"));
  timber->addItem(tr("未入力"), QString());
  timber->addItem(tr("自分の値（右に Fb と出典）"), QStringLiteral("own"));
  for (const auto& r : doc::timberStrengthRows())
    if (r.fb > 0) timber->addItem(q(r.kind + " " + r.species + (r.grade.empty() ? "" : " " + r.grade)), q(r.id));
  auto *fb = field(QStringLiteral("eaveFb"), tr("Fb N/mm²")), *timberSource = field(QStringLiteral("eaveTimberSource"), tr("出典"));
  auto* parallel = new QComboBox;
  parallel->setObjectName(QStringLiteral("eaveParallel"));
  parallel->addItem(tr("並列材の割増しなし"), QStringLiteral("no"));  // lane windbeam1: only when the person says so
  parallel->addItem(tr("並列材の条件を満たす（面材なし）"), QStringLiteral("other"));
  parallel->addItem(tr("並列材の条件を満たす（構造用合板などを張る）"), QStringLiteral("panel"));
  line(tr("垂木の材"), {timber, parallel, fb, timberSource});
  auto *dead = field(QStringLiteral("eaveDead"), tr("屋根面 1 ㎡ あたり N（空欄：令第84条の行）")), *deadSource = field(QStringLiteral("eaveDeadSource"), tr("出典"));
  line(tr("屋根の重さ"), {dead, deadSource});
  struct Sourced {
    std::string key;
    QLineEdit *value, *name, *source;
  };
  std::vector<Sourced> joints, sections;
  for (const auto& k : kJoints) {
    const QString id = QStringLiteral("eaveJoint_") + QLatin1String(k.key);
    joints.push_back({k.key, field(id, tr("1 か所の短期許容引張耐力 N")), field(id + QStringLiteral("_name"), tr("金物・くぎの名前")), field(id + QStringLiteral("_source"), tr("出典"))});
    line(QString::fromUtf8(k.label), {joints.back().value, joints.back().name, joints.back().source});
  }
  for (const auto& k : kSections) {
    const QString id = QStringLiteral("eaveSection_") + QLatin1String(k.key);
    sections.push_back({k.key, field(id, tr("0.05〜1（欠き込みが無い時は 1。空欄は未評価）")), nullptr, field(id + QStringLiteral("_source"), tr("出典"))});
    line(tr("%1の断面の残り").arg(QString::fromUtf8(k.label)), {sections.back().value, sections.back().source});
    if (std::string(k.key) == "wind_beam")  // lane structmerge1: read from the beam's own notches in the other check
      sections.back().value->setPlaceholderText(tr("空欄でよい（「耐風梁・外周の柱・横架材の軸力」が、梁の欠き取りから見ます）"));
  }
  in->addLayout(form);
  words(tr("屋根ふき材の短期の許容の引上げ荷重（N/㎡。試験・製品の資料から）。部位の欄が空なら「全部の部位」の値を使います。屋根の行は「全部の屋根」の行より先に使われます。"));
  QStringList headers{tr("屋根"), tr("全部の部位")};
  for (const auto& k : kParts) headers << QString::fromUtf8(k.label);
  headers << tr("出典");
  auto* cover = new QTableWidget(0, static_cast<int>(headers.size()));
  cover->setObjectName(QStringLiteral("eaveRoofingInput"));
  cover->setHorizontalHeaderLabels(headers);
  cover->setMinimumHeight(130);
  in->addWidget(cover);
  words(tr("耐風梁：外周で吹抜けに接する梁は、床のある所から自動で拾います。足す・外す梁はここで選びます。「検定する」は外壁の風で横に曲がる梁、「しない」は下屋の屋根などの水平構面が横に留めている梁です。選んでいた梁は上に出ます（印「選んだ梁」）。"));
  auto* beamTable = new QTableWidget(0, 3);
  beamTable->setObjectName(QStringLiteral("eaveBeamInput"));
  beamTable->setHorizontalHeaderLabels({tr("梁"), tr("場所"), tr("検定")});
  beamTable->setMinimumHeight(160);
  in->addWidget(beamTable);
  auto* apply = new QPushButton(tr("入力を反映"));
  apply->setObjectName(QStringLiteral("eaveCheckApply"));
  auto* scroll = new QScrollArea;
  scroll->setWidgetResizable(true);
  scroll->setWidget(inputs);
  auto* inputPage = new QWidget;
  auto* inputLayout = new QVBoxLayout(inputPage);
  inputLayout->addWidget(scroll, 1);
  inputLayout->addWidget(apply, 0, Qt::AlignRight);
  tabs->addTab(inputPage, tr("入力"));
  auto* basis = new QPlainTextEdit;
  basis->setObjectName(QStringLiteral("eaveCheckBasis"));
  basis->setReadOnly(true);
  tabs->addTab(basis, tr("式と根拠"));
  auto* message = new QLabel;
  message->setObjectName(QStringLiteral("eaveCheckMessage"));
  message->setWordWrap(true);
  layout->addWidget(message);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
  layout->addWidget(buttons);
  QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

  json result;
  const auto fill = [&] {
    result = json::parse(doc::eaveChecks(modeler_.document()));
    const auto told = [&](const char* group) {
      const auto& c = result.at("counts").at(group);
      return tr("参考値内 %1・外れる %2・未評価 %3").arg(c.at("within").get<int>()).arg(c.at("over").get<int>()).arg(c.at("not_evaluated").get<int>());
    };
    summary->setText(tr("部材：%1　接合部：%2　耐風梁：%3　屋根ふき材：%4\n%5\n風：%6%7")
                         .arg(told("members"), told("joints"), told("wind_beams"), told("roofing"), word(result, "notice"), word(result.at("wind"), "text"),
                              result.at("missing").empty() ? QString() : tr("\n足りない物：") + joined(result.at("missing"))));
    const auto value = [](const json& row, std::initializer_list<const char*> ids, const char* key, int digits) {
      for (const char* id : ids)
        for (const auto& c : row.at("cases"))
          if (c.at("case") == id) return num(c, key, digits);
      return QStringLiteral("—");
    };
    for (auto& [group, p] : pages) {
      p.table->setRowCount(0);
      p.texts.clear();
      for (const auto& r : result.at(group)) {
        const QString status = statusWord(word(r, "status")), missing = joined(r.at("missing")), name = word(r, "name"), place = word(r, "place");
        const QString worst = num(r, "ratio") + (word(r, "worst").isEmpty() ? QString() : QStringLiteral("（") + word(r, "worst") + QStringLiteral("）"));
        if (group == "members")
          addRow(p.table, {name + (r.value("count", 1) > 1 ? tr("（%1 本のうち）").arg(r.at("count").get<int>()) : QString()), place, word(r, "section"), r.contains("pitch_mm") ? num(r, "pitch_mm", 0) : num(r, "width_mm", 0), num(r, "out_mm", 0), num(r, "span_mm", 0),
                           value(r, {"eave"}, "ratio", 2), [&] {
                             const QString a = value(r, {"verge"}, "ratio", 2), b = value(r, {"edge"}, "ratio", 2);
                             return a == QStringLiteral("—") ? b : b == QStringLiteral("—") ? a : b + QStringLiteral("・") + a;
                           }(), value(r, {"corner"}, "ratio", 2), value(r, {"high"}, "ratio", 2), worst, status, missing});
        else if (group == "joints")
          addRow(p.table, {name, place, num(r, "count", 0), num(r, "length_mm", 0), value(r, {"eave"}, "t_n", 0), value(r, {"edge"}, "t_n", 0), value(r, {"verge"}, "t_n", 0), value(r, {"corner"}, "t_n", 0), value(r, {"high"}, "t_n", 0), num(r, "allowable_n", 0), worst, status, missing});
        else if (group == "wind_beams")
          addRow(p.table, {name, place, word(r, "section"), num(r, "span_mm", 0), value(r, {"wind"}, "m_nm", 0), value(r, {"wind"}, "ratio", 2), value(r, {"both"}, "vertical_ratio", 2), value(r, {"both"}, "ratio", 2), status, missing});
        else
          addRow(p.table, {place, name, num(r, "theta", 1), num(r, "cf"), num(r, "w_n_m2", 0), num(r, "allowable_n_m2", 0), num(r, "ratio"), status, missing});
        QString more = name + QStringLiteral("　") + place + QStringLiteral("\n") + word(r, "text");
        for (const auto& c : r.at("cases")) more += QStringLiteral("\n") + word(c, "label") + QStringLiteral("　") + statusWord(word(c, "status")) + QStringLiteral("\n　") + word(c, "text");
        if (!missing.isEmpty()) more += tr("\n足りない物：") + missing;
        p.texts.push_back(more);
      }
      p.table->resizeColumnsToContents();
      const int last = p.table->columnCount() - 1;
      p.table->setColumnWidth(last, std::min(p.table->columnWidth(last), 460));
      if (p.table->rowCount() > 0) p.table->setCurrentCell(0, 0);
    }
    QStringList lines;
    for (const auto& [part, title] : {std::pair<const char*, QString>{"notes", tr("このモデルの読み方")}, {"assumptions", tr("いつもの決め事")}, {"basis", tr("根拠")}}) {
      if (result.at(part).empty()) continue;
      if (!lines.isEmpty()) lines << QString();
      lines << title;
      for (const auto& t : result.at(part)) lines << QStringLiteral("・") + q(t.get<std::string>());
    }
    basis->setPlainText(lines.join(QLatin1Char('\n')));
  };
  const auto part = [&](const char* key) { return result.at("input").value(key, json::object()); };
  const auto fillInputs = [&] {
    const json w = part("wind"), i = part("increase"), t = part("rafter_timber"), d = part("roof_dead"), j = part("joints"), c = part("sections"), r = part("roofing"), b = part("wind_beams");
    rough->setCurrentIndex(std::max(0, rough->findData(word(w, "roughness"))));
    roughSource->setText(word(w, "source")), height->setText(given(w, "height_m")), eaveHeight->setText(given(w, "eave_height_m"));
    increase->setText(given(i, "value")), increaseSource->setText(word(i, "source"));
    timber->setCurrentIndex(std::max(0, timber->findData(t.contains("fb") ? QStringLiteral("own") : word(t, "row"))));
    parallel->setCurrentIndex(std::max(0, parallel->findData(word(t, "parallel"))));
    fb->setText(given(t, "fb")), timberSource->setText(word(t, "source"));
    dead->setText(given(d, "n_m2")), deadSource->setText(word(d, "source"));
    for (const auto& e : joints) {
      const json one = j.value(e.key, json::object());
      e.value->setText(given(one, "n")), e.name->setText(word(one, "name")), e.source->setText(word(one, "source"));
    }
    for (const auto& e : sections) {
      const json one = c.value(e.key, json::object());
      e.value->setText(given(one, "factor")), e.source->setText(word(one, "source"));
    }
    cover->setRowCount(0);
    std::vector<std::pair<std::string, QString>> rows = {{"all", tr("全部の屋根")}};
    const auto known = [&](const std::string& id) { return std::any_of(rows.begin(), rows.end(), [&](const auto& x) { return x.first == id; }); };
    for (const auto& row : result.at("roofing"))
      if (const std::string id = row.at("roof"); !known(id)) rows.emplace_back(id, word(row, "roof_name"));
    for (const auto& one : r.items())
      if (!known(one.key())) rows.emplace_back(one.key(), tr("今は読めない屋根 ") + q(one.key()));
    for (const auto& [id, name] : rows) {
      const json one = r.value(id, json::object()), parts = one.value("parts", json::object());
      QStringList cells{name, given(one, "n_m2")};
      for (const auto& k : kParts) cells << given(parts, k.key);
      addRow(cover, cells << word(one, "source"));
      auto* first = cover->item(cover->rowCount() - 1, 0);
      first->setData(Qt::UserRole, q(id));
      first->setFlags(first->flags() & ~Qt::ItemIsEditable);
    }
    fitColumnsToContents(cover);
    beamTable->setRowCount(0);
    std::map<std::string, bool> found;
    for (const auto& row : result.at("wind_beams"))
      for (const auto& id : row.at("ids")) found[id] = !row.at("chosen").get<bool>();
    json left = b;
    json allBeams = json::parse(doc::allBeamChecks(modeler_.document()));  // lane structmerge1: named, it was gone before the first turn
    // Lane structfig1: those in the hand first (what a calculation asks of is brought here so), told by a mark: a house has fifty of them.
    const std::set<std::string> held(selection_.begin(), selection_.end());
    const auto inHand = [&](const json& beam) { return std::any_of(beam.at("beams").begin(), beam.at("beams").end(), [&](const json& id) { return held.count(id.get<std::string>()) > 0; }); };
    std::vector<json> order(allBeams.at("beams").begin(), allBeams.at("beams").end());
    std::stable_partition(order.begin(), order.end(), inHand);
    const auto addBeam = [&](const std::string& key, const QString& name, const QString& place, int choice) {
      addRow(beamTable, {name, place});
      const int at = beamTable->rowCount() - 1;
      for (int col = 0; col < 2; ++col) beamTable->item(at, col)->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
      beamTable->item(at, 0)->setData(Qt::UserRole, q(key));
      auto* pick = new QComboBox;
      pick->addItem(tr("自動"));
      pick->addItem(tr("検定する"));
      pick->addItem(tr("しない"));
      pick->setCurrentIndex(choice);
      beamTable->setCellWidget(at, 2, pick);
    };
    for (const auto& beam : order) {
      const std::string kind = beam.value("kind", std::string());
      if (kind != "rim_beam" && kind != "floor_beam" && kind != "beam" && kind != "girder") continue;
      const bool alongX = beam.value("axis", std::string("x")) == "x";
      std::string key = beam.at("beams").empty() ? beam.value("id", std::string()) : beam.at("beams").at(0).get<std::string>();
      int choice = 0;
      bool automatic = false;
      for (const auto& id : beam.at("beams")) {
        automatic = automatic || (found.count(id) && found.at(id));
        std::vector<std::string> names = {id.get<std::string>()};
        if (const auto* o = modeler_.document().find(names[0])) {
          if (const auto it = o->attributes.find("frame_key"); it != o->attributes.end()) names.push_back(it->second);
        }
        for (const auto& name : names)
          if (left.contains(name)) key = name, choice = left.at(name).get<bool>() ? 1 : 2, left.erase(name);
      }
      const auto mm = [&](const char* k) { return QString::number(beam.value(k, 0.0) + 0.0, 'f', 0); };
      addBeam(key, word(beam, "name") + (automatic ? tr("（自動で拾った）") : QString()) + (inHand(beam) ? tr("（選んだ梁）") : QString()),
              (alongX ? QStringLiteral("Y ") : QStringLiteral("X ")) + mm("line_mm") + QStringLiteral("（") + mm("start_mm") + QStringLiteral("〜") + mm("end_mm") + QStringLiteral("）") + word(beam, "storey"), choice);
    }
    for (const auto& one : left.items()) addBeam(one.key(), tr("今は読めない梁"), q(one.key()), one.value().get<bool>() ? 1 : 2);
    fitColumnsToContents(beamTable);
  };
  fill();
  fillInputs();
  for (auto& [group, p] : pages) {
    Page* at = &p;
    const auto show = [at] {
      const int r = at->table->currentRow();
      at->detail->setPlainText(r >= 0 && r < static_cast<int>(at->texts.size()) ? at->texts[static_cast<std::size_t>(r)] : QString());
    };
    show();
    QObject::connect(p.table, &QTableWidget::itemSelectionChanged, &dialog, show);
  }
  QObject::connect(apply, &QPushButton::clicked, &dialog, [&] {
    QString wrong;
    const auto put = [&](json& row, const char* key, const QString& text, const QString& what) {
      if (text.trimmed().isEmpty()) return;
      const auto v = numberFromText(text);
      if (v) row[key] = *v;
      else if (wrong.isEmpty()) wrong = tr("%1「%2」は数で入れます").arg(what, text);
    };
    const auto sourced = [&](json row, const QString& source) {
      if (!s(source).empty()) row["source"] = s(source);
      return row.empty() ? json(nullptr) : row;
    };
    json change = json::object(), row = json::object();
    if (!rough->currentData().toString().isEmpty()) row["roughness"] = s(rough->currentData().toString());
    put(row, "height_m", height->text(), tr("建築物の高さ"));
    put(row, "eave_height_m", eaveHeight->text(), tr("軒の高さ"));
    change["wind"] = sourced(row, roughSource->text());
    row = json::object();
    put(row, "value", increase->text(), tr("割増し"));
    change["increase"] = sourced(row, increaseSource->text());
    const QString chosen = timber->currentData().toString();
    row = json::object();
    if (chosen == QLatin1String("own")) {
      put(row, "fb", fb->text(), QStringLiteral("Fb"));
      change["rafter_timber"] = sourced(row, timberSource->text());
    } else change["rafter_timber"] = chosen.isEmpty() ? json(nullptr) : json{{"row", s(chosen)}, {"parallel", s(parallel->currentData().toString())}};
    row = json::object();
    put(row, "n_m2", dead->text(), tr("屋根の重さ"));
    change["roof_dead"] = sourced(row, deadSource->text());
    for (const auto& e : joints) {
      row = json::object();
      put(row, "n", e.value->text(), tr("接合部の耐力"));
      if (!s(e.name->text()).empty()) row["name"] = s(e.name->text());
      change["joints"][e.key] = sourced(row, e.source->text());
    }
    for (const auto& e : sections) {
      row = json::object();
      put(row, "factor", e.value->text(), tr("断面の残り"));
      change["sections"][e.key] = sourced(row, e.source->text());
    }
    const auto cell = [&](int r, int c) { return cover->item(r, c) ? cover->item(r, c)->text() : QString(); };
    for (int r = 0; r < cover->rowCount(); ++r) {
      json parts = json::object();
      row = json::object();
      put(row, "n_m2", cell(r, 1), tr("屋根ふき材の耐力"));
      for (int k = 0; k < 4; ++k) put(parts, kParts[k].key, cell(r, 2 + k), tr("屋根ふき材の耐力"));
      if (!parts.empty()) row["parts"] = parts;
      change["roofing"][s(cover->item(r, 0)->data(Qt::UserRole).toString())] = sourced(row, cell(r, 6));
    }
    const json beamsBefore = part("wind_beams");
    change["wind_beams"] = json::object();
    for (int r = 0; r < beamTable->rowCount(); ++r) {
      const std::string key = s(beamTable->item(r, 0)->data(Qt::UserRole).toString());
      const int choice = qobject_cast<QComboBox*>(beamTable->cellWidget(r, 2))->currentIndex();
      if (choice) change["wind_beams"][key] = choice == 1;
      else if (beamsBefore.contains(key)) change["wind_beams"][key] = nullptr;
    }
    if (!wrong.isEmpty()) {
      message->setText(wrong);
      return;
    }
    const auto text = doc::eaveCheckText(modeler_.document(), change.dump());
    const Status status = text ? doc::setEaveCheck(modeler_, *text) : Status::failure(text.error());
    if (!status) {
      message->setText(userMessage(q(status.message())));
      return;
    }
    fill();
    fillInputs();
    message->setText(tr("入力を反映して、計算し直しました（Ctrl+Z で戻せます）"));
    tabs->setCurrentIndex(0);
  });
  const QRect area = screen() ? screen()->availableGeometry() : QRect(0, 0, 1200, 800);
  dialog.resize(std::min(1280, area.width() * 9 / 10), std::min(800, area.height() * 9 / 10));
  dialog.exec();
}

}  // namespace sbr::app
