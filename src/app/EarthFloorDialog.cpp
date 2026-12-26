// Lane doma (docs/lanes/doma.md, docs/428 P0'): 土間にする on the screen. A room (its marker selected, or the room a
// selected rectangle / polygon lies in) is made an earth floor: the whole room, or the part the selected rectangle /
// polygon covers (a 玄関 that is one room with its ホール: draw a rectangle on the floor where the 土間 is, select it,
// then this command). The floor's height from the FL and the concrete's thickness are asked; OK runs
// doc::makeEarthFloor (one undo step) and shows what was done and what was left with the reason.
#include "MainWindow.h"
#include "Messages.h"

#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QVBoxLayout>

#include <cmath>
#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"
#include "sbr/doc/EarthFloor.h"
#include "sbr/doc/Modeler.h"

namespace sbr::app {
namespace {
using json = nlohmann::json;

bool isRoom(const doc::Object& o) {
  const auto kind = o.attributes.find("kind");
  return kind != o.attributes.end() && kind->second == "room";
}
// A flat closed outline drawn on a floor (a rectangle or a polygon with nothing done to it): its corners (world).
std::vector<gp_Pnt> flatOutline(const doc::Document& d, const doc::Object& o) {
  std::vector<gp_Pnt> out;
  if (!o.recipe.modifiers.empty()) return out;
  const gp_Trsf world = d.worldTransform(o);
  if (const auto* r = std::get_if<doc::RectangleProfile>(&o.recipe.base)) {
    const gp_Vec x = gp_Vec(r->plane.xDir) * r->width, y = gp_Vec(r->plane.yDir()) * r->height;
    for (const gp_Pnt& p : {r->plane.origin, r->plane.origin.Translated(x), r->plane.origin.Translated(x + y), r->plane.origin.Translated(y)})
      out.push_back(p.Transformed(world));
  } else if (const auto* p = std::get_if<doc::PolygonProfile>(&o.recipe.base)) {
    for (const gp_Pnt& q : p->points) out.push_back(q.Transformed(world));
  }
  if (out.size() < 3) return {};
  for (const gp_Pnt& p : out)
    if (std::abs(p.Z() - out.front().Z()) > 1.0) return {};  // not level
  return out;
}
// What the result says, for a person.
QString resultText(const json& r) {
  QStringList lines;
  lines << QString::fromStdString(r.value("text", std::string()));
  for (const char* key : {"frames", "foundations"})
    for (const auto& row : r.value(key, json::array())) lines << QStringLiteral("・") + QString::fromStdString(row.value("text", std::string()));
  const auto steps = r.value("steps", json::array()).size();
  if (steps) lines << QStringLiteral("・") + MainWindow::tr("上がり框 %1 本を入れました。").arg(steps);
  const auto floors = r.value("floors_opened", json::array()).size();
  if (floors) lines << QStringLiteral("・") + MainWindow::tr("床ツールの床 %1 枚を、土間の所で開けました。").arg(floors);
  for (const auto& note : r.value("notes", json::array())) lines << QStringLiteral("・") + QString::fromStdString(note.get<std::string>());
  return lines.join(QLatin1Char('\n'));
}
}  // namespace

void MainWindow::showEarthFloorDialog(const doc::ObjectId& asked) {
  const doc::Document& document = modeler_.document();
  // The room: the one asked for, else a selected room marker, else the room a selected outline lies in.
  doc::ObjectId roomId = asked, outlineId;
  std::vector<gp_Pnt> outline;
  for (const doc::ObjectId& id : selection_) {
    const doc::Object* o = document.find(id);
    if (!o) continue;
    if (roomId.empty() && isRoom(*o)) roomId = id;
    if (outline.empty()) {
      outline = flatOutline(document, *o);
      if (!outline.empty()) outlineId = id;
    }
  }
  const std::vector<doc::RoomInfo> rooms = modeler_.rooms();
  if (roomId.empty() && !outline.empty()) {
    gp_Pnt middle(0, 0, 0);
    for (const gp_Pnt& p : outline) middle.Translate(gp_Vec(p.XYZ()) / static_cast<double>(outline.size()));
    double best = 1e300;
    for (const doc::RoomInfo& r : rooms) {  // the room of the storey just under the outline whose region holds its middle
      if (!r.closed || r.at.Z() > middle.Z() + 1.0 || middle.Z() - r.at.Z() > best) continue;
      const doc::RoomInfo at = modeler_.roomAt(gp_Pnt(middle.X(), middle.Y(), r.at.Z()));
      if (!at.closed || std::abs(at.centreArea - r.centreArea) > 1.0 || at.centre.size() != r.centre.size()) continue;
      bool same = true;
      for (std::size_t i = 0; same && i < r.centre.size(); ++i) same = at.centre[i].Distance(r.centre[i]) < 1.0;
      if (!same) continue;
      best = middle.Z() - r.at.Z();
      roomId = r.id;
    }
  }
  const doc::RoomInfo* room = nullptr;
  for (const doc::RoomInfo& r : rooms)
    if (r.id == roomId) room = &r;
  if (!room) {
    reportError(tr("土間にする室を選びます（室の名前の文字を選ぶ。室の一部を土間にする時は、床に長方形を描いて、それを選んでから）"));
    return;
  }
  const doc::Object* marker = document.find(roomId);
  const auto kept = marker ? doc::earthFloorOf(document, *marker) : std::nullopt;
  const doc::RoomFinish finish = marker ? doc::roomFinishOf(*marker) : doc::RoomFinish{};

  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("earthFloorDialog"));
  dialog.setWindowTitle(tr("土間にする"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* head = new QLabel(tr("室「%1」を土間（玄関の土間など、階の床より一段低いコンクリートの床）にします。\n"
                             "床組（大引・根太・床板・床束）を土間の所で抜き、周りに土台と基礎の立上りを回し、土間コンクリートと上がり框を入れます。\n"
                             "架構と基礎は同じ入力で作り直します。Ctrl+Z で 1 回で戻せます。")
                              .arg(QString::fromStdString(room->name)),
                          &dialog);
  head->setWordWrap(true);
  layout->addWidget(head);
  auto* whole = new QRadioButton(tr("室ぜんぶを土間にする"), &dialog);
  whole->setObjectName(QStringLiteral("earthFloorWhole"));
  auto* part = new QRadioButton(tr("選んでいる長方形・多角形の所だけ土間にする（室の一部。玄関とホールが 1 室の時）"), &dialog);
  part->setObjectName(QStringLiteral("earthFloorPart"));
  part->setEnabled(!outline.empty());
  if (outline.empty())
    part->setToolTip(tr("床に長方形（または多角形）を描いて、それを選んでから「土間にする」を開くと選べます"));
  (outline.empty() ? whole : part)->setChecked(true);
  layout->addWidget(whole);
  layout->addWidget(part);
  auto* form = new QFormLayout;
  const std::optional<double> before = kept ? std::optional<double>(kept->floorOffset) : finish.floorOffset;
  auto* offset = new QLineEdit(before ? QString::number(*before, 'g', 10) : QStringLiteral("-180"), &dialog);
  offset->setObjectName(QStringLiteral("earthFloorOffset"));
  offset->setToolTip(tr("階の FL から土間の上端まで（mm、0 以下）。初めの -180 は例（熊本県の確認申請図書の作成例の玄関）で、法令の値ではありません"));
  form->addRow(tr("土間の床の高さ（FL から mm）"), offset);
  auto* thickness = new QLineEdit(QString::number(kept ? kept->thickness : 150.0, 'g', 10), &dialog);
  thickness->setObjectName(QStringLiteral("earthFloorThickness"));
  thickness->setToolTip(tr("土間コンクリートの厚さ（mm）。初めの 150 は描くための目安で、設計値・法令の値ではありません"));
  form->addRow(tr("土間コンクリートの厚さ（mm）"), thickness);
  // Lanes housefix2 and refcompare5: the 仕上げ表's row of a part's earth floor (a whole room's takes the room's own finish).
  const bool keptPart = kept && !kept->whole;
  auto* finishWords = new QLineEdit(keptPart ? QString::fromStdString(kept->finish) : QString(), &dialog);
  finishWords->setObjectName(QStringLiteral("earthFloorFinish"));
  finishWords->setPlaceholderText(tr("例：磁器質タイル 300角（未入力なら仕上げ表に「未入力」）"));
  auto* skirtingWords = new QLineEdit(keptPart ? QString::fromStdString(kept->skirting) : QString(), &dialog);
  skirtingWords->setObjectName(QStringLiteral("earthFloorSkirting"));
  form->addRow(tr("土間の仕上げ（室の一部の時）"), finishWords);
  form->addRow(tr("土間の巾木（室の一部の時）"), skirtingWords);
  for (QLineEdit* line : {finishWords, skirtingWords}) {
    line->setToolTip(tr("室の一部の土間の仕上げ。室ぜんぶを土間にする時は、室のプロパティの「床」「巾木」に入れます"));
    line->setEnabled(part->isChecked() || keptPart);
    connect(part, &QRadioButton::toggled, line, [line, keptPart](bool on) { line->setEnabled(on || keptPart); });
  }
  layout->addLayout(form);
  auto* step = new QCheckBox(tr("上がり框を入れる（室の中の辺と、内壁の戸の所）"), &dialog);
  step->setObjectName(QStringLiteral("earthFloorStep"));
  step->setChecked(kept ? kept->step : true);
  layout->addWidget(step);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  buttons->button(QDialogButtonBox::Ok)->setText(kept ? tr("土間を作り直す") : tr("土間にする"));
  layout->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  constexpr int kFinishOnly = 2;
  if (keptPart) {
    auto* only = buttons->addButton(tr("仕上げだけ変える"), QDialogButtonBox::ActionRole);
    only->setObjectName(QStringLiteral("earthFloorFinishOnly"));
    only->setToolTip(tr("今の土間の形・架構・基礎はそのままで、仕上げの言葉だけを変えます"));
    connect(only, &QPushButton::clicked, &dialog, [&dialog] { dialog.done(kFinishOnly); });
  }
  const int answer = dialog.exec();
  const auto setWords = [&] {
    return doc::setEarthFloorFinish(modeler_, json{{"room", roomId}, {"finish", finishWords->text().trimmed().toStdString()},
                                                   {"skirting", skirtingWords->text().trimmed().toStdString()}}.dump());
  };
  if (answer == kFinishOnly) {
    const auto done = setWords();
    if (!done) reportError(tr("土間の仕上げを変えられません: %1").arg(userMessage(QString::fromStdString(done.error()))));
    else setStatus(tr("室「%1」の土間の仕上げを変えました（Ctrl+Z で戻せます）").arg(QString::fromStdString(room->name)));
    refreshPanels();
    return;
  }
  if (answer != QDialog::Accepted) return;

  bool okOffset = false, okThickness = false;
  const double offsetValue = offset->text().trimmed().toDouble(&okOffset), thicknessValue = thickness->text().trimmed().toDouble(&okThickness);
  if (!okOffset || !okThickness) {
    reportError(tr("土間の床の高さと厚さは数値（mm）で入れます"));
    return;
  }
  json args = {{"room", roomId}, {"floor_offset", offsetValue}, {"thickness", thicknessValue}, {"step", step->isChecked()}};
  const bool usePart = part->isChecked() && !outline.empty();
  if (usePart) {
    args["outline"] = json::array();
    for (const gp_Pnt& p : outline) args["outline"].push_back({p.X(), p.Y()});
  }
  modeler_.history().beginGroup("Earth Floor");
  const auto made = doc::makeEarthFloor(modeler_, args.dump());
  if (!made) {
    modeler_.history().abortGroup();
    reportError(tr("土間にできません: %1").arg(userMessage(QString::fromStdString(made.error()))));
    refreshPanels();
    return;
  }
  if (usePart) {
    const auto words = setWords();
    if (!words) {
      modeler_.history().abortGroup();
      reportError(tr("土間にできません: %1").arg(userMessage(QString::fromStdString(words.error()))));
      refreshPanels();
      return;
    }
  }
  // The outline drawn for it has done its work: it goes in the same step (it would lie on the floor as a loose face).
  if (usePart && !outlineId.empty() && modeler_.document().find(outlineId)) (void)modeler_.remove({outlineId});
  modeler_.history().endGroup();
  const json result = json::parse(*made, nullptr, false);
  setStatus(QString::fromStdString(result.value("text", std::string())) + tr("（Ctrl+Z で戻せます）"));
  refreshPanels();
  QMessageBox box(QMessageBox::Information, tr("土間にする"), resultText(result), QMessageBox::Ok, this);
  box.setObjectName(QStringLiteral("earthFloorResult"));
  box.exec();
}

void MainWindow::removeEarthFloorOf(const doc::ObjectId& room) {
  const auto done = doc::removeEarthFloor(modeler_, json{{"room", room}}.dump());
  if (!done) {
    reportError(tr("土間を外せません: %1").arg(userMessage(QString::fromStdString(done.error()))));
    refreshPanels();
    return;
  }
  const json result = json::parse(*done, nullptr, false);
  setStatus(QString::fromStdString(result.value("text", std::string())) + tr("（床組・基礎を土間の無い形に作り直しました。Ctrl+Z で戻せます）"));
  refreshPanels();
}

}  // namespace sbr::app
