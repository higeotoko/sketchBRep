// Lane gui2 (docs/453 §2.3, docs/lanes/gui2.md): the properties panel's rows for a timber frame's members and for the
// bearing walls on a drawn wall - what was MCP-only gets its place on the screen, calling the same commands as the AI:
// - 耐力壁を外す (remove_bearing_wall) on a member made for a bearing wall, and on the drawn wall it was put in on;
// - 「この部材の知らせ」: what the member was made with that asks to be looked at (no_head: an interior wall's stud with
//   no 横架材 over it; the beams under a second storey's column or wall: chosen from the table or 要確認 and why), the
//   same as member_info's frame_notes;
// - a frame made from walls the walls no longer match (frame_from_walls' stale), with 「壁から架構を作り直す」.
#include <QApplication>
#include <QComboBox>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <map>
#include <set>
#include <nlohmann/json.hpp>

#include "PropertiesPanel.h"
#include "MeaningColors.h"
#include "sbr/ConstructionFrame.h"
#include "sbr/BearingWall.h"
#include "sbr/ConstructionWall.h"
#include "sbr/ConstructionRoofParts.h"
#include "sbr/FrameMemberNotes.h"
#include "sbr/doc/Modeler.h"

namespace sbr::app {
using json = nlohmann::json;
namespace {
QString text(const json& j, const char* key) { return QString::fromStdString(j.value(key, std::string())); }
// The keys of generate_frame's inputs the walls decide, said as the parts of the frame they are.
QString partName(const std::string& key) { return QString::fromStdString(construction::frameInputPartName(key)); }
}  // namespace

bool PropertiesPanel::addWallFrameStaleRow(const doc::Modeler& modeler, const doc::ObjectId& frame, bool button) {
  const json state = construction::wallFramesStale(modeler);
  for (const auto& f : state.value("frames", json::array())) {
    if (!f.value("stale", false) || (!frame.empty() && f.value("frame", std::string()) != frame)) continue;
    QStringList parts;
    for (const auto& k : f.value("changed", json::array()))
      if (const QString p = partName(k.get<std::string>()); !parts.contains(p)) parts << p;
    QString message = parts.isEmpty()
                          ? tr("⚠ 架構を作った時の壁が読めません（%1）").arg(text(f, "text"))
                          : tr("⚠ 壁が、架構を作った時から変わっています（%1）。架構は今の壁と合っていません。"
                               "「壁から架構を作り直す」で今の壁に合わせます（手で直した部材は残します）")
                                .arg(parts.join(QStringLiteral("・")));
    auto* label = new QLabel(message);
    label->setObjectName(QStringLiteral("wallFrameStale"));
    label->setWordWrap(true);
    showMeaning(label, Meaning::Attention);
    label->setToolTip(tr("AI の frame_from_walls の stale と同じ読み。変わった入力：%1")
                          .arg(QString::fromStdString(f.value("changed", json::array()).dump())));
    form_->addRow(label);
    if (button) {
      auto* remake = new QPushButton(tr("壁から架構を作り直す"));
      remake->setObjectName(QStringLiteral("wallFrameStaleRemake"));
      remake->setToolTip(tr("架構を作った時と同じ選び方で、今の壁から作り直します（AI の generate_frame {from_walls, replace} と同じ。"
                            "Ctrl+Z で 1 回で戻せます）"));
      connect(remake, &QPushButton::clicked, this, [this] { emit wallFrameRequested(QString()); });
      form_->addRow(remake);
    }
    return true;
  }
  return false;
}

// Lane roofux1fix: a roof changed since the frame under it was made, or a part of that frame, selected.
void PropertiesPanel::addRoofFrameStaleRow(const doc::Modeler& modeler, const std::vector<doc::ObjectId>& selection) {
  if (selection.empty() || selection.size() > 200) return;
  for (const auto& off : construction::framesOffTheirRoofs(modeler.document())) {
    if (std::none_of(selection.begin(), selection.end(), [&](const doc::ObjectId& id) {
          return id == off.frame || std::find(off.roofs.begin(), off.roofs.end(), id) != off.roofs.end() || modeler.document().isAncestor(off.frame, id);
        }))
      continue;
    auto* label = new QLabel(tr("⚠ %1").arg(QString::fromStdString(off.text)));
    label->setObjectName(QStringLiteral("roofFrameStale"));
    label->setWordWrap(true);
    showMeaning(label, Meaning::Attention);
    form_->addRow(label);
    auto* remake = new QPushButton(tr("今の屋根で架構を作り直す"));
    remake->setObjectName(QStringLiteral("roofFrameStaleRemake"));
    remake->setToolTip(tr("架構を作った時と同じ入力で、今の屋根に合わせて作り直します（プレビューを見てから「適用」。Ctrl+Z で 1 回で戻せます）"));
    connect(remake, &QPushButton::clicked, this, [this] { emit roofFrameRequested(); });
    form_->addRow(remake);
    return;
  }
}

void PropertiesPanel::addFrameMemberRows(const doc::Modeler& modeler, const std::vector<doc::ObjectId>& selection) {
  if (selection.empty() || selection.size() > 200) return;
  const doc::Document& d = modeler.document();
  // only timber frame members (and the bearing walls' parts): a drawn wall has its own rows
  for (const auto& id : selection) {
    const doc::Object* o = d.find(id);
    if (!o || o->attributes.count("frame_key") == 0) return;
  }
  const json rows = construction::frameMemberNotes(d, selection);
  std::set<doc::ObjectId> frames;
  for (const auto& id : selection)
    if (const auto f = construction::frameRootOf(d, id); !f.empty()) frames.insert(f);
  bool titled = false;
  const auto title = [&] {
    if (titled) return;
    titled = true;
    auto* t = new QLabel(tr("<b>この部材の知らせ</b>"));
    t->setObjectName(QStringLiteral("partTitle"));
    form_->addRow(t);
  };
  // a frame made from walls that no longer matches them (said once, with the button)
  for (const auto& f : frames) {
    const json state = construction::wallFramesStale(modeler);
    bool stale = false;
    for (const auto& s : state.value("frames", json::array()))
      stale = stale || (s.value("frame", std::string()) == f && s.value("stale", false));
    if (!stale) continue;
    title();
    addWallFrameStaleRow(modeler, f, true);
    break;
  }
  // the notes, the same text once (many members selected tell how many)
  std::map<std::string, int> seen;
  std::vector<json> order;
  std::set<std::string> bearing;
  for (const auto& r : rows) {
    if (r.contains("bearing_wall")) bearing.insert(r.at("bearing_wall").get<std::string>());
    for (const auto& n : r.value("notes", json::array())) {
      if (n.value("code", std::string()) == "bearing_wall") continue;  // said by its own row below
      const std::string t = n.value("text", std::string());
      if (seen[t]++ == 0) order.push_back(n);
    }
  }
  for (const auto& n : order) {
    title();
    const std::string status = n.value("status", std::string());
    QString line = QStringLiteral("［%1］%2").arg(QString::fromStdString(status), text(n, "text"));
    if (const int many = seen[n.value("text", std::string())]; many > 1) line += tr("（選んだ %1 本）").arg(many);
    auto* label = new QLabel(line);
    label->setObjectName(QStringLiteral("frameMemberNote"));
    label->setProperty("code", QString::fromStdString(n.value("code", std::string())));
    label->setWordWrap(true);
    if (const auto meaning = meaningOfState(QString::fromStdString(status))) showMeaning(label, *meaning);  // 「［要確認］」 in its words
    form_->addRow(label);
  }
  // Lane blankwalk6: the section, where the person looks for it (it was in the right-click menu only, and a beam in a floor is not to be
  // right-clicked: the floor is taken).
  {
    bool made = true;
    try {
      (void)construction::frameMemberKeys(d, selection);
    } catch (const std::exception&) {
      made = false;
    }
    if (made) {
      title();
      auto* change = new QPushButton(tr("断面を変える..."));
      change->setObjectName(QStringLiteral("frameMemberSectionChange"));
      change->setToolTip(tr("選んだ架構の部材 %1 本の断面（幅×せい）を選びます。架構の入力として残るので、作り直しても同じ断面で作ります").arg(static_cast<qulonglong>(selection.size())));
      connect(change, &QPushButton::clicked, this, [this] { emit frameMemberSectionRequested(); });
      form_->addRow(change);
    }
  }
  // the bearing walls these members were made for: 耐力壁を外す
  for (const auto& b : bearing) {
    title();
    const json found = construction::bearingWallsHosted(d, {}, b);
    QString what = tr("耐力壁 %1").arg(QString::fromStdString(b));
    if (!found.empty())
      what = tr("耐力壁 %1（%2 階 %3〜%4、%5）")
                 .arg(QString::fromStdString(b))
                 .arg(found.front().value("storey", 1))
                 .arg(text(found.front(), "from"), text(found.front(), "to"), text(found.front(), "kind_name"));
    auto* label = new QLabel(tr("%1 のために入れた部材です").arg(what));
    label->setObjectName(QStringLiteral("frameMemberBearingWall"));
    label->setWordWrap(true);
    form_->addRow(label);
    auto* remove = new QPushButton(tr("耐力壁を外す"));
    remove->setObjectName(QStringLiteral("bearingWallRemove"));
    remove->setProperty("bearingWall", QString::fromStdString(b));
    remove->setToolTip(tr("この耐力壁の筋かい・面材・継ぎ目の間柱・受け材・入れた時に足した端の柱と土台・壁量の壁を、まとめて外します"
                          "（AI の remove_bearing_wall と同じ。Ctrl+Z で 1 回で戻せます）"));
    const QString id = QString::fromStdString(b);
    connect(remove, &QPushButton::clicked, this, [this, id] { emit bearingWallRemoveRequested(id); });
    form_->addRow(remove);
  }
}

// Lane fix3 (docs/lanes/fix3.md): the 金物 actually put at the selected frame columns' 柱頭 and 柱脚 - a pick of 告示1460号
// 表三's (い)〜(ぬ) (the names the app has) or 未入力 for each end, many columns set together (one undo step), the method
// the N value needs written beside it and the check: lower than needed NG, not entered 未評価. Only marks; the products
// are named per mark (申請 › 構造・材料の入力, set_joint_products).
void PropertiesPanel::addColumnJointRows(const doc::Modeler& modeler, const std::vector<doc::ObjectId>& selection) {
  if (selection.empty() || selection.size() > 200) return;
  const doc::Document& d = modeler.document();
  std::set<std::string> keys;  // the selected columns' frame keys
  for (const auto& id : selection) {
    const doc::Object* o = d.find(id);
    if (!o) return;
    const auto kind = o->attributes.find("kind");
    if (kind == o->attributes.end() || (kind->second != "column" && kind->second != "through_column") || !o->attributes.count("frame_key"))
      return;
    keys.insert(o->attributes.at("frame_key"));
  }
  // The N value of every column takes seconds on a whole house (例題H about 4 s): read once for the model as it is
  // (its undo revision, its objects and the 金物 entered), not at every click.
  struct Cache {
    const doc::Document* document = nullptr;
    long long revision = -1;
    std::size_t objects = 0;
    std::string joints;
    json n;
  };
  static Cache cache;
  const long long revision = const_cast<doc::Modeler&>(modeler).history().revision();
  if (cache.document != &d || cache.revision != revision || cache.objects != d.objects().size() || cache.joints != d.settings().columnJoints) {
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const auto made = construction::columnNValues(d);
    QApplication::restoreOverrideCursor();
    cache = {&d, revision, d.objects().size(), d.settings().columnJoints, made ? json::parse(*made, nullptr, false) : json()};
  }
  const json& n = cache.n;
  if (!n.is_object()) return;
  const auto& methods = construction::jointMethods();
  const auto rank = [&](const std::string& mark) {
    for (std::size_t k = 0; k < methods.size(); ++k)
      if (methods[k].mark == mark) return static_cast<int>(k);
    return -1;
  };
  struct End {
    std::string key, need, have;  // have: "" not entered
  };
  std::vector<End> heads, foots;
  const auto all = doc::Modeler::columnJointsOf(d);
  for (const auto& c : n.value("columns", json::array())) {
    const std::string column = c.value("column", std::string());
    if (!keys.count(column.substr(0, column.find("（")))) continue;
    const json put = c.value("installed", json::object());
    for (const char* e : {"head", "foot"}) {
      const std::string keyName = std::string(e) + "_key";
      if (!c.contains(keyName)) continue;
      End end{c.at(keyName).get<std::string>(), c.value(e, std::string()), std::string()};
      if (rank(end.need) < 0) end.need.clear();
      if (put.contains(e) && put.at(e).is_string()) end.have = put.at(e).get<std::string>();
      else if (all.count(end.key)) end.have = all.at(end.key);
      (std::string(e) == "head" ? heads : foots).push_back(end);
    }
  }
  auto* title = new QLabel(tr("<b>柱頭・柱脚の金物（付けた物）</b>"));
  title->setObjectName(QStringLiteral("partTitle"));
  form_->addRow(title);
  if (heads.empty() && foots.empty()) {
    auto* none = new QLabel(tr("この柱には、柱頭・柱脚の接合の場所がありません（架構の接合金物が無い柱。架構を作り直すと出ます）"));
    none->setObjectName(QStringLiteral("columnJointNone"));
    none->setWordWrap(true);
    form_->addRow(none);
    return;
  }
  const auto needText = [&](const std::vector<End>& ends) {
    std::set<std::string> needs;
    for (const End& e : ends) needs.insert(e.need.empty() ? std::string("未評価") : e.need);
    QStringList out;
    for (const auto& v : needs) out << QString::fromStdString(v);
    return out.join(QStringLiteral("・"));
  };
  int ng = 0, missing = 0, ok = 0;
  QStringList shortEnds;
  for (const auto* list : {&heads, &foots})
    for (const End& e : *list) {
      if (e.need.empty()) continue;
      if (e.have.empty()) ++missing;
      else if (rank(e.have) < rank(e.need)) {
        ++ng;
        if (shortEnds.size() < 4)
          shortEnds << tr("%1 %2 ＜ 要る %3").arg(list == &heads ? tr("柱頭") : tr("柱脚"), QString::fromStdString(e.have), QString::fromStdString(e.need));
      } else ++ok;
    }
  const auto pick = [&](const std::vector<End>& ends, const QString& part, const QString& name) {
    auto* combo = new QComboBox;
    combo->setObjectName(name);
    combo->addItem(tr("未入力"), QString());
    for (const auto& m : methods)
      combo->addItem(QStringLiteral("%1 %2（%3）").arg(QString::fromStdString(m.mark), QString::fromStdString(m.name), QString::fromStdString(m.abbreviation)),
                     QString::fromStdString(m.mark));
    std::set<std::string> have;
    for (const End& e : ends) have.insert(e.have);
    if (ends.empty()) {
      combo->setEnabled(false);
      combo->setToolTip(tr("この柱の%1には接合がありません（通し柱の続く端など）").arg(part));
    } else {
      if (have.size() == 1) combo->setCurrentIndex(std::max(0, combo->findData(QString::fromStdString(*have.begin()))));
      else {
        combo->setCurrentIndex(-1);
        combo->setPlaceholderText(tr("（柱ごとに違う）"));
      }
      combo->setToolTip(tr("この%1に実際に付けた金物の接合方法（告示1460号 表三の記号）。要る接合方法（N値）より低いと構造の確かめで NG。"
                           "選んだ柱 %2 本の%1をまとめて決めます（Ctrl+Z で 1 回で戻せます。AI の set_column_joints と同じ）")
                            .arg(part).arg(keys.size()));
      std::vector<std::string> endKeys;
      for (const End& e : ends) endKeys.push_back(e.key);
      connect(combo, &QComboBox::activated, this, [this, endKeys, combo] {
        json items = json::object();
        for (const auto& k : endKeys) items[k] = combo->currentData().toString().toStdString();
        emit columnJointsChosen(QString::fromStdString(items.dump()));
      });
    }
    form_->addRow(tr("%1（要る %2）").arg(part, ends.empty() ? tr("―") : needText(ends)), combo);
  };
  pick(heads, tr("柱頭"), QStringLiteral("columnJointHead"));
  pick(foots, tr("柱脚"), QStringLiteral("columnJointFoot"));
  QString verdict;
  if (ng > 0) verdict = tr("照合：NG %1 か所（%2）。要る接合方法以上の金物を選びます").arg(ng).arg(shortEnds.join(QStringLiteral("、")));
  else if (missing > 0) verdict = tr("照合：未評価（金物が未入力の端 %1 か所）").arg(missing);
  else if (ok > 0) verdict = tr("照合：OK（付けた金物が要る接合方法以上）");
  else verdict = tr("照合：未評価（N値を求められない柱。柱頭柱脚金物算定表の理由）");
  const Meaning meaning = ng > 0 ? Meaning::Bad : missing > 0 ? Meaning::Attention : ok > 0 ? Meaning::Good : Meaning::Unrated;
  auto* check = new QLabel(marked(meaning, verdict));
  check->setObjectName(QStringLiteral("columnJointCheck"));
  check->setWordWrap(true);
  showMeaning(check, meaning, ng > 0 ? QStringLiteral("font-weight: bold;") : QString());
  form_->addRow(check);
  // One click to put what the N value needs at every end of the selected columns (marks only, never a product).
  json need = json::object();
  for (const auto* list : {&heads, &foots})
    for (const End& e : *list)
      if (!e.need.empty() && e.have != e.need) need[e.key] = e.need;
  if (!need.empty()) {
    auto* match = new QPushButton(tr("要る接合方法にそろえる（%1 か所）").arg(need.size()));
    match->setObjectName(QStringLiteral("columnJointMatchNeed"));
    match->setToolTip(tr("選んだ柱の柱頭・柱脚を、N値で要る接合方法の記号にします（実際に付ける金物と同じか確かめてから。製品は記号ごとに"
                         "申請 › 構造・材料の入力 で選びます）"));
    const QString items = QString::fromStdString(need.dump());
    connect(match, &QPushButton::clicked, this, [this, items] { emit columnJointsChosen(items); });
    form_->addRow(match);
  }
}

void PropertiesPanel::addWallsStaleRow(const doc::Modeler& modeler, const std::vector<doc::ObjectId>& selection) {
  if (selection.empty() || selection.size() > 200) return;
  for (const auto& id : selection) {
    const doc::Object* o = modeler.document().find(id);
    if (!o || !o->attributes.count("kind") || o->attributes.at("kind") != "wall") return;
  }
  const json state = construction::wallFramesStale(modeler);
  bool stale = false;
  for (const auto& f : state.value("frames", json::array())) stale = stale || f.value("stale", false);
  if (!stale) return;
  auto* title = new QLabel(tr("<b>架構</b>"));
  title->setObjectName(QStringLiteral("partTitle"));
  form_->addRow(title);
  addWallFrameStaleRow(modeler, {}, true);
}

void PropertiesPanel::addHostedBearingWallRows(const doc::Modeler& modeler, const std::vector<doc::ObjectId>& selection) {
  if (selection.size() != 1) return;
  const doc::Object* o = modeler.document().find(selection.front());
  if (!o || !o->attributes.count("kind") || o->attributes.at("kind") != "wall") return;
  const json walls = construction::bearingWallsHosted(modeler.document(), o->id);
  if (walls.empty()) return;
  auto* title = new QLabel(tr("<b>この壁の耐力壁</b>"));
  title->setObjectName(QStringLiteral("partTitle"));
  form_->addRow(title);
  for (const auto& w : walls) {
    QString kind = text(w, "kind_name");
    if (w.contains("kind2_name")) kind += tr("＋%1").arg(text(w, "kind2_name"));
    // the text on its own wrapped row and the button under it (side by side, the button went past a narrow panel)
    auto* label = new QLabel(tr("%1（%2 階 %3〜%4、%5%6）")
                                 .arg(text(w, "id"))
                                 .arg(w.value("storey", 1))
                                 .arg(text(w, "from"), text(w, "to"), kind,
                                      w.value("verified", false) ? QString() : tr("、壁量に数えていない")));
    label->setObjectName(QStringLiteral("hostedBearingWall"));
    label->setProperty("kindName", kind);  // lane uilayout1: said at the fold too
    label->setWordWrap(true);
    form_->addRow(label);
    auto* remove = new QPushButton(tr("耐力壁 %1 を外す").arg(text(w, "id")));
    remove->setObjectName(QStringLiteral("bearingWallRemove"));
    remove->setProperty("bearingWall", text(w, "id"));
    remove->setToolTip(tr("この耐力壁の筋かい・面材・入れた時に足した端の柱と土台・壁量の壁を、まとめて外します"
                          "（AI の remove_bearing_wall と同じ。Ctrl+Z で 1 回で戻せます）"));
    const QString id = text(w, "id");
    connect(remove, &QPushButton::clicked, this, [this, id] { emit bearingWallRemoveRequested(id); });
    form_->addRow(remove);
  }
}
}  // namespace sbr::app
