// Lane gui2 (docs/453 §2.3, docs/lanes/gui2.md): the properties panel's rows for a timber frame's members and for the
// bearing walls on a drawn wall - what was MCP-only gets its place on the screen, calling the same commands as the AI:
// - 耐力壁を外す (remove_bearing_wall) on a member made for a bearing wall, and on the drawn wall it was put in on;
// - 「この部材の知らせ」: what the member was made with that asks to be looked at (no_head: an interior wall's stud with
//   no 横架材 over it; the beams under a second storey's column or wall: chosen from the table or 要確認 and why), the
//   same as member_info's frame_notes;
// - a frame made from walls the walls no longer match (frame_from_walls' stale), with 「壁から架構を作り直す」.
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <map>
#include <set>
#include <nlohmann/json.hpp>

#include "PropertiesPanel.h"
#include "sbr/BearingWall.h"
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
    label->setStyleSheet(QStringLiteral("color: #b35900;"));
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
    if (status == "要確認") label->setStyleSheet(QStringLiteral("color: #b35900;"));
    form_->addRow(label);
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
