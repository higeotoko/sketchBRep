// docs/lanes/roofmat1.md: the 野地板・鼻隠し・けらばの腕木 of a wooden frame on the screen: 材料・厚さ・仕上げ・留め方, roof by roof.
// - one picked in the 3D: its fields are at the top of the properties panel (this roof alone), with 「全部の屋根をこの値にそろえる」;
// - 「屋根の部材」 (敷地・配置図 menu, a roof's properties, a part's): every roof in one list, one changed or all made alike.
// Both go through construction::setRoofMembers, as the AI's set_roof_members does: one undo step each. An empty field is 「未入力」;
// the words in the lists are offered, never put in by themselves.
#include "MainWindow.h"
#include "Messages.h"
#include "NumberFields.h"
#include "PropertiesPanel.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

#include <map>
#include <nlohmann/json.hpp>
#include <set>

#include "sbr/ConstructionRoofParts.h"
#include "sbr/doc/RoofBoards.h"  // lane panelfix2
#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"

namespace sbr::app {
namespace {
using json = nlohmann::json;

struct Field {
  const char* key;
  const char* label;
  const char* attribute;  // of the part standing
  bool number;
  const char* tip;
};
struct Part {
  const char* key;
  const char* role;
  const char* name;
  std::vector<Field> fields;
};
const std::vector<Part>& parts() {
  static const std::vector<Part> list = {
      {"sheathing", "roof_sheathing", "野地板",
       {{"material", "材料", "part_material", false, "合板の種類・樹種など"},
        {"thickness", "厚さ (mm)", "thickness_mm", true, "空欄は、屋根の構成（層）にある野地板の厚さ"},
        {"finish", "仕上げ", "part_finish", false, "見える所（化粧野地板など）だけ。空欄でもよい"},
        {"fixing", "留め方", "part_fixing", false, "釘の種類と間隔"}}},
      {"fascia", "fascia", "鼻隠し",
       {{"material", "材料", "part_material", false, "樹種・製品の種類"},
        {"thickness", "厚さ (mm)", "thickness_mm", true, "鼻隠しの板の厚さ"},
        {"depth", "せい (mm)", "", true, "鼻隠しの板の高さ"},
        {"finish", "仕上げ", "part_finish", false, "塗装・板金の包みなど"},
        {"fixing", "留め方", "part_fixing", false, "釘・ビスの種類と本数"}}},
      {"verge_arms", "verge_arm", "けらばの腕木",
       {{"section", "断面", "", false, "例：TIMBER-45x105（幅 45・せい 105）"},
        {"spacing", "間隔 (mm)", "", true, "屋根の勾配に沿った間隔（これ以下に割ります）"},
        {"back", "引き込み (mm)", "", true, "妻の壁の芯から家の中へ入る長さ。空欄は次の登り梁まで"},
        {"hardware", "留め方", "arm_hardware", false, "登り梁への留め付け"}}}};
  return list;
}
const Part* partOf(const std::string& role) {
  for (const Part& p : parts())
    if (role == p.role) return &p;
  return nullptr;
}
QString utf(const char* s) { return QString::fromUtf8(s); }
QString words(const json& value) {
  if (value.is_string()) return QString::fromStdString(value.get<std::string>());
  if (value.is_number()) return QString::number(value.get<double>(), 'g', 8);
  return {};
}
// One value: typed, or picked from what is often written. Empty: 未入力.
QComboBox* editorOf(const Part& part, const Field& field, const QString& value, QWidget* parent = nullptr) {
  auto* box = new QComboBox(parent);
  box->setEditable(true);
  box->setInsertPolicy(QComboBox::NoInsert);
  box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
  box->setMinimumContentsLength(10);
  const std::vector<std::string> offered = construction::roofMemberCandidates(part.key, field.key);
  for (const auto& word : offered) box->addItem(QString::fromStdString(word));
  box->setCurrentIndex(-1);
  box->setEditText(value);
  box->lineEdit()->setPlaceholderText(QObject::tr("未入力"));
  box->setToolTip(QObject::tr("%1。▼ はよく書く言葉の候補です（すすめる値ではありません）。空欄は「未入力」のまま").arg(utf(field.tip)));
  return box;
}
// The field's text as the value of set_roof_members; false: not a number.
bool valueOf(const Field& field, const QString& text, json& out) {
  const QString typed = text.trimmed();
  if (typed.isEmpty()) out = nullptr;
  else if (!field.number) out = typed.toStdString();
  else if (const auto n = lengthFromText(typed)) out = *n;
  else return false;
  return true;
}
QString summary(const Part& part, const json& values) {
  if (!values.is_object()) return QObject::tr("作らない");
  QStringList out;
  for (const Field& f : part.fields) {
    const QString v = values.contains(f.key) ? words(values.at(f.key)) : QString();
    const std::string key = f.key;
    if (key == "thickness") out << (v.isEmpty() ? QObject::tr("厚さは屋根の構成") : QObject::tr("厚 %1").arg(v));
    else if (key == "depth") out << QObject::tr("せい %1").arg(v);
    else if (key == "spacing") out << QStringLiteral("@%1").arg(v);
    else if (key == "back") out << (v.isEmpty() ? QString() : QObject::tr("引き込み %1").arg(v));
    else if (key == "section") out << v;
    else out << QStringLiteral("%1 %2").arg(utf(f.label), v.isEmpty() ? QObject::tr("未入力") : v);
  }
  out.removeAll(QString());
  return out.join(QStringLiteral("、"));
}
}  // namespace

void PropertiesPanel::queueRoofMembers(const QString& args, bool drop) {
  if (drop) roofMembersWaiting_.clear();
  roofMembersWaiting_ << args;
  if (roofMembersWaiting_.size() > 1) return;  // its timer runs
  // Not while a button is down: the panel is built again by the change, and the press on one of its buttons would be lost.
  auto* timer = new QTimer(this);
  timer->setInterval(20);
  connect(timer, &QTimer::timeout, this, [this, timer] {
    if (QApplication::mouseButtons() != Qt::NoButton) return;
    timer->stop();
    timer->deleteLater();
    const QStringList now = std::exchange(roofMembersWaiting_, {});
    for (const QString& one : now) emit roofMembersEdited(one);
  });
  timer->start();
}

void PropertiesPanel::addRoofMemberRows(const doc::Modeler& modeler, const std::vector<doc::ObjectId>& selection) {
  if (selection.empty() || selection.size() > 200) return;
  const doc::Document& document = modeler.document();
  const auto attribute = [](const doc::Object& o, const char* key) {
    const auto it = o.attributes.find(key);
    return it == o.attributes.end() ? std::string() : it->second;
  };
  const Part* part = nullptr;
  std::vector<std::string> roofs;
  for (const auto& id : selection) {
    const doc::Object* o = document.find(id);
    const Part* at = o ? partOf(attribute(*o, "kind")) : nullptr;
    const std::string roof = o ? construction::roofOfFramePart(attribute(*o, "frame_key")) : std::string();
    if (!at || roof.empty() || (part && at != part)) return;
    part = at;
    if (std::find(roofs.begin(), roofs.end(), roof) == roofs.end()) roofs.push_back(roof);
  }
  const json all = construction::roofMembers(document).at("roofs");
  std::map<std::string, json> rows;
  for (const auto& row : all) rows[row.at("id").get<std::string>()] = row;
  QStringList names;
  for (const auto& roof : roofs) {
    if (!rows.count(roof) || !rows.at(roof).at(part->key).is_object()) return;  // a frame with no record of it
    names << QString::fromStdString(rows.at(roof).at("name").get<std::string>());
  }
  auto* title = new QLabel(tr("<b>屋根の部材：%1</b>（%2）").arg(utf(part->name), names.join(QStringLiteral("・")).toHtmlEscaped()));
  title->setObjectName(QStringLiteral("roofMemberTitle"));
  title->setWordWrap(true);
  form_->addRow(title);
  const bool arms = std::string(part->key) == "verge_arms";
  const std::string key = part->key;
  json scope = json::array();
  for (const auto& roof : roofs) scope.push_back(roof);
  auto editors = std::make_shared<std::vector<std::pair<Field, QComboBox*>>>();
  for (const Field& f : part->fields) {
    if (arms && std::string(f.key) != "hardware") continue;  // its sizes: in the window
    std::set<QString> now;
    for (const auto& roof : roofs) {
      const json& values = rows.at(roof).at(part->key);
      now.insert(values.contains(f.key) ? words(values.at(f.key)) : QString());
    }
    const QString value = now.size() == 1 ? *now.begin() : QString();
    auto* box = editorOf(*part, f, value);
    box->setObjectName(QStringLiteral("roofMember_") + utf(f.key));
    if (now.size() > 1) box->lineEdit()->setPlaceholderText(tr("（屋根ごとに違う）"));
    else if (std::string(f.key) == "thickness" && value.isEmpty())
      if (const auto* o = document.find(selection.front())) box->lineEdit()->setPlaceholderText(tr("%1（屋根の構成の層）").arg(QString::fromStdString(attribute(*o, "thickness_mm"))));
    box->setProperty("was", value);
    const auto commit = [this, box, f, key, scope] {
      const QString text = box->currentText().trimmed();
      if (text == box->property("was").toString()) return;
      json value;
      if (!valueOf(f, text, value)) {
        box->setEditText(box->property("was").toString());
        emit roofMemberRefused(tr("%1 は数で入れます（分からない時は空欄）").arg(utf(f.label)));
        return;
      }
      box->setProperty("was", text);
      queueRoofMembers(QString::fromStdString(json{{"roofs", scope}, {key, {{f.key, value}}}}.dump()));
    };
    connect(box->lineEdit(), &QLineEdit::editingFinished, this, commit);
    connect(box, &QComboBox::activated, this, commit);
    form_->addRow(utf(f.label), box);
    editors->push_back({f, box});
  }
  if (arms) {
    auto* material = new QPushButton(tr("使用構造材料..."));
    material->setObjectName(QStringLiteral("roofMemberStructural"));
    material->setToolTip(tr("腕木は構造材なので、樹種・等級は「使用構造材料」の「けらばの腕木」に入れます"));
    connect(material, &QPushButton::clicked, this, [this] { emit structuralMaterialsRequested(); });
    form_->addRow(tr("材料"), material);
  }
  if (all.size() > 1) {
    auto* note = new QLabel(roofs.size() == 1 ? tr("上の欄は、この屋根だけを替えます。") : tr("上の欄は、選んだ %1 つの屋根を替えます。").arg(roofs.size()));
    note->setWordWrap(true);
    form_->addRow(note);
    auto* alike = new QPushButton(tr("全部の屋根（%1）をこの値にそろえる").arg(all.size()));
    alike->setObjectName(QStringLiteral("roofMemberAll"));
    alike->setToolTip(tr("ほかの屋根の%1も、上の欄の値にします（空欄は「未入力」に）。Ctrl+Z で 1 回で戻せます").arg(utf(part->name)));
    connect(alike, &QPushButton::clicked, this, [this, editors, key] {
      json given = json::object();
      for (const auto& [f, box] : *editors) {
        const QString text = box->currentText().trimmed();
        if (text.isEmpty() && box->lineEdit()->placeholderText() == tr("（屋根ごとに違う）")) continue;  // said nothing about it
        json value;
        if (!valueOf(f, text, value)) return;
        given[f.key] = value;
      }
      queueRoofMembers(QString::fromStdString(json{{"all", true}, {key, given}}.dump()), true);
    });
    form_->addRow(alike);
  }
  auto* open = new QPushButton(tr("屋根の部材をまとめて見る..."));
  open->setObjectName(QStringLiteral("roofMembersOpen"));
  open->setToolTip(tr("屋根ごとの野地板・鼻隠し・けらばの腕木を並べて見て、直します"));
  connect(open, &QPushButton::clicked, this, [this, roof = roofs.front()] { emit roofMembersRequested(roof); });
  form_->addRow(open);
}

void PropertiesPanel::addRoofMembersOfRoofRow(const doc::Modeler& modeler, const doc::Object& roof) {
  const json at = construction::roofMembers(modeler.document(), roof.id).at("roofs");
  QStringList has;
  std::size_t open = 0;
  if (!at.empty()) {
    for (const Part& p : parts())
      if (at[0].at(p.key).is_object()) has << utf(p.name);
    open = at[0].at("open").size();
  }
  auto* line = new QWidget;
  auto* box = new QHBoxLayout(line);
  box->setContentsMargins(0, 0, 0, 0);
  auto* said = new QLabel((has.isEmpty() ? tr("なし") : has.join(QStringLiteral("・"))) + (open ? tr("（未入力 %1）").arg(open) : QString()));
  said->setObjectName(QStringLiteral("roofMembersSaid"));
  said->setWordWrap(true);
  auto* button = new QPushButton(tr("屋根の部材..."));
  button->setObjectName(QStringLiteral("roofMembersOpen"));
  button->setToolTip(tr("この屋根の野地板・鼻隠し・けらばの腕木の、材料・厚さ・仕上げ・留め方"));
  connect(button, &QPushButton::clicked, this, [this, id = roof.id] { emit roofMembersRequested(id); });
  box->addWidget(said, 1);
  box->addWidget(button);
  form_->addRow(tr("部材"), line);
}

bool MainWindow::setRoofMembers(const std::string& args, QString* why) {
  json given = json::parse(args);
  // The parts selected are found again by their keys: a frame made again may give them other ids.
  std::set<std::string> keys;
  const auto keyOf = [](const doc::Object& o) {
    const auto it = o.attributes.find("frame_key");
    return it == o.attributes.end() ? std::string() : it->second;
  };
  const std::vector<doc::ObjectId> before = selection_;
  for (const auto& id : before)
    if (const auto* o = modeler_.document().find(id))
      if (const std::string key = keyOf(*o); !construction::roofOfFramePart(key).empty()) keys.insert(key);
  json done;
  for (;;) {
    try {
      QApplication::setOverrideCursor(Qt::WaitCursor);
      done = construction::setRoofMembers(modeler_, given);
      QApplication::restoreOverrideCursor();
      break;
    } catch (const std::exception& e) {
      QApplication::restoreOverrideCursor();
      const QString text = QString::fromUtf8(e.what());
      if (text.contains(QStringLiteral("requires_decision")) && !given.contains("on_modified")) {
        const auto keep = QMessageBox::question(this, tr("手で編集した部材があります"),
                                                tr("この変更は架構を作り直します。手で編集・追加・削除した部材を保持して、残りを作り直しますか？"),
                                                QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);
        if (keep == QMessageBox::Yes) {
          given["on_modified"] = "preserve";
          continue;
        }
        if (why) *why = tr("替えていません（手で編集した部材があるため、やめました）");
        return false;
      }
      if (why) *why = userMessage(text);
      return false;
    }
  }
  if (!keys.empty() && std::any_of(before.begin(), before.end(), [&](const auto& id) { return !modeler_.document().find(id); })) {
    std::vector<doc::ObjectId> again;
    for (const auto& o : modeler_.document().objects())
      if (keys.count(keyOf(o))) again.push_back(o.id);
    setSelection(again);
  }
  refreshPanels();
  const int changed = static_cast<int>(done.at("changed").size());
  QString said = changed ? tr("屋根の部材を替えました（屋根 %1 つ。Ctrl+Z で 1 回で戻せます）").arg(changed) : tr("もう同じ値です（何も替えていません）");
  for (const auto& n : done.at("not_made"))
    said += tr("／%1は作れませんでした：%2").arg(QString::fromStdString(n.at("part").get<std::string>()), QString::fromStdString(n.at("reason").get<std::string>()));
  for (const auto& issue : doc::roofBoardIssues(modeler_.document()))  // lane panelfix2
    for (const auto& id : done.at("changed"))
      if (id == issue.roof && given.contains("sheathing")) said += tr("／要確認：%1").arg(QString::fromStdString(issue.where));
  if (why) *why = said;
  setStatus(said);
  return true;
}

void MainWindow::showRoofMembersDialog(const doc::ObjectId& id) {
  const json first = construction::roofMembers(modeler_.document());
  if (first.at("roofs").empty()) {
    reportError(first.at("without_frame").empty()
                    ? tr("屋根がありません。屋根を描いて、木造架構を作ってから開きます")
                    : tr("屋根に合わせて作った木造架構がありません。木造架構を作る（作り直す）と、その屋根の野地板・鼻隠しを入れられます"));
    return;
  }
  std::string roof = id;
  if (const auto* o = modeler_.document().find(id))
    if (const auto key = o->attributes.find("frame_key"); key != o->attributes.end())
      if (const std::string of = construction::roofOfFramePart(key->second); !of.empty()) roof = of;

  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("roofMembersDialog"));
  dialog.setWindowTitle(tr("屋根の部材（野地板・鼻隠し・けらばの腕木）"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* head = new QLabel(tr("屋根ごとに、材料・厚さ・仕上げ・留め方を入れます。空欄は「未入力」のまま図に出ます。▼ は、よく書く言葉の候補です（すすめる値ではありません）。"), &dialog);
  head->setWordWrap(true);
  layout->addWidget(head);
  auto* list = new QTableWidget(0, 5, &dialog);
  list->setObjectName(QStringLiteral("roofMembersList"));
  list->setHorizontalHeaderLabels({tr("屋根"), tr("野地板"), tr("鼻隠し"), tr("けらばの腕木"), tr("未入力")});
  list->verticalHeader()->setVisible(false);
  list->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  list->setSelectionBehavior(QAbstractItemView::SelectRows);
  list->setSelectionMode(QAbstractItemView::SingleSelection);
  list->setEditTriggers(QAbstractItemView::NoEditTriggers);
  list->setWordWrap(true);
  list->setMinimumHeight(110);
  layout->addWidget(list, 1);
  auto* top = new QFormLayout;
  auto* roofBox = new QComboBox(&dialog);
  roofBox->setObjectName(QStringLiteral("roofMembersRoof"));
  for (const auto& r : first.at("roofs")) roofBox->addItem(QString::fromStdString(r.at("name").get<std::string>()), QString::fromStdString(r.at("id").get<std::string>()));
  top->addRow(tr("直す屋根"), roofBox);
  layout->addLayout(top);

  struct Group {
    const Part* part;
    QGroupBox* box;
    std::vector<QComboBox*> editors;
    bool had = false;
  };
  std::vector<Group> groups;
  auto* across = new QHBoxLayout;
  bool filling = false, dirty = false;
  for (const Part& p : parts()) {
    Group g{&p, new QGroupBox(tr("%1を作る").arg(utf(p.name)), &dialog), {}, false};
    g.box->setObjectName(QStringLiteral("roofMembers_") + utf(p.key));
    g.box->setCheckable(true);
    auto* form = new QFormLayout(g.box);
    form->setRowWrapPolicy(QFormLayout::WrapAllRows);
    for (const Field& f : p.fields) {
      auto* box = editorOf(p, f, {}, g.box);
      box->setObjectName(QStringLiteral("roofMembers_%1_%2").arg(utf(p.key), utf(f.key)));
      form->addRow(utf(f.label), box);
      connect(box, &QComboBox::editTextChanged, &dialog, [&] { dirty = dirty || !filling; });
      g.editors.push_back(box);
    }
    if (std::string(p.key) == "verge_arms") {
      auto* note = new QLabel(tr("登り梁の屋根だけ。樹種・等級は「使用構造材料」に入れます。"), g.box);
      note->setWordWrap(true);
      form->addRow(note);
    }
    connect(g.box, &QGroupBox::toggled, &dialog, [&] { dirty = dirty || !filling; });
    across->addWidget(g.box, 1);
    groups.push_back(g);
  }
  layout->addLayout(across);
  auto* message = new QLabel(&dialog);
  message->setObjectName(QStringLiteral("roofMembersMessage"));
  message->setWordWrap(true);
  layout->addWidget(message);
  auto* buttons = new QHBoxLayout;
  auto* one = new QPushButton(&dialog);
  one->setObjectName(QStringLiteral("roofMembersApplyOne"));
  auto* every = new QPushButton(tr("全部の屋根をこの値にそろえる"), &dialog);
  every->setObjectName(QStringLiteral("roofMembersApplyAll"));
  every->setToolTip(tr("下の値を、全部の屋根に入れます。印を外した部材は、この屋根にも無ければほかの屋根のまま残します。Ctrl+Z で 1 回で戻せます"));
  auto* close = new QPushButton(tr("閉じる"), &dialog);
  close->setObjectName(QStringLiteral("roofMembersClose"));
  for (auto* b : {one, every, close}) b->setAutoDefault(false);
  buttons->addWidget(one);
  buttons->addWidget(every);
  buttons->addStretch();
  buttons->addWidget(close);
  layout->addLayout(buttons);

  json rows;
  const auto say = [&](const QString& text, bool bad) {
    message->setText(text);
    message->setStyleSheet(bad ? QStringLiteral("color:#b3261e") : QString());
  };
  const auto fill = [&] {
    rows = construction::roofMembers(modeler_.document()).at("roofs");
    filling = true;
    list->setRowCount(static_cast<int>(rows.size()));
    for (int r = 0; r < list->rowCount(); ++r) {
      const json& row = rows.at(static_cast<std::size_t>(r));
      QStringList open;
      for (const auto& w : row.at("open")) open << QString::fromStdString(w.get<std::string>());
      const QStringList cells = {QString::fromStdString(row.at("name").get<std::string>()), summary(parts()[0], row.at("sheathing")), summary(parts()[1], row.at("fascia")),
                                 summary(parts()[2], row.at("verge_arms")), open.isEmpty() ? tr("なし") : open.join(QStringLiteral("・"))};
      for (int c = 0; c < cells.size(); ++c) {
        auto* item = new QTableWidgetItem(cells[c]);
        item->setToolTip(cells[c]);
        list->setItem(r, c, item);
      }
    }
    list->resizeRowsToContents();
    list->selectRow(roofBox->currentIndex());
    const json& now = rows.at(static_cast<std::size_t>(roofBox->currentIndex()));
    for (Group& g : groups) {
      const json& values = now.at(g.part->key);
      g.had = values.is_object();
      g.box->setChecked(g.had);
      for (std::size_t i = 0; i < g.editors.size(); ++i) {
        const Field& f = g.part->fields[i];
        g.editors[i]->setEditText(g.had && values.contains(f.key) ? words(values.at(f.key)) : QString());
        if (std::string(f.key) == "thickness" && std::string(g.part->key) == "sheathing") g.editors[i]->lineEdit()->setPlaceholderText(tr("屋根の構成の層の厚さ"));
        else if (std::string(f.key) == "back") g.editors[i]->lineEdit()->setPlaceholderText(tr("次の登り梁まで"));
      }
    }
    one->setText(rows.size() > 1 ? tr("「%1」だけ替える").arg(roofBox->currentText()) : tr("替える"));
    every->setVisible(rows.size() > 1);
    filling = false;
    dirty = false;
  };
  const auto leave = [&] {
    if (!dirty) return true;
    return QMessageBox::question(&dialog, tr("まだ入れていない値があります"), tr("欄に書いた値は、まだモデルに入っていません。捨てて進みますか？"),
                                 QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Cancel) == QMessageBox::Discard;
  };
  int shown = std::max(0, roofBox->findData(QString::fromStdString(roof)));
  roofBox->setCurrentIndex(shown);
  const auto go = [&](int to) {
    if (filling || to < 0 || to == shown) return;
    filling = true;
    const bool leaves = leave();
    if (leaves) shown = to;
    roofBox->setCurrentIndex(shown);
    list->selectRow(shown);
    filling = false;
    if (leaves) {
      say({}, false);
      fill();
    }
  };
  connect(roofBox, &QComboBox::currentIndexChanged, &dialog, go);
  connect(list, &QTableWidget::itemSelectionChanged, &dialog, [&] { go(list->currentRow()); });
  const auto apply = [&](bool all) {
    json args = all ? json{{"all", true}} : json{{"roof", rows.at(static_cast<std::size_t>(shown)).at("id")}};
    for (const Group& g : groups) {
      if (!g.box->isChecked()) {
        if (g.had) args[g.part->key] = nullptr;
        continue;
      }
      json given = json::object();
      for (std::size_t i = 0; i < g.editors.size(); ++i) {
        const Field& f = g.part->fields[i];
        json value;
        if (!valueOf(f, g.editors[i]->currentText(), value)) {
          g.editors[i]->setFocus();
          return say(tr("%1の%2は数で入れます（分からない時は空欄）").arg(utf(g.part->name), utf(f.label)), true);
        }
        given[f.key] = value;
      }
      args[g.part->key] = given;
    }
    if (args.size() == 1) return say(tr("作る部材に印を付けて、値を入れます"), true);
    QString said;
    const bool done = setRoofMembers(args.dump(), &said);
    if (done) fill();
    say(said, !done);
  };
  connect(one, &QPushButton::clicked, &dialog, [&] { apply(false); });
  connect(every, &QPushButton::clicked, &dialog, [&] { apply(true); });
  connect(close, &QPushButton::clicked, &dialog, [&] {
    if (leave()) dialog.accept();
  });
  fill();
  dialog.resize(860, 640);
  dialog.exec();
}
}  // namespace sbr::app
