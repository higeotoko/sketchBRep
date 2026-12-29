// Lane refbuild3 (docs/lanes/refbuild3.md): 床を下げる on the screen. The room is the one selected, or, with a floor selected, one
// of the rooms on it; how far down is typed; what it does to the ceiling height is shown while typing. OK runs
// doc::lowerFloor (one undo step) and shows what was made and what is left to look at.
#include "MainWindow.h"
#include "StatusGuide.h"  // lane uifix3: 「くわしく」
#include "Messages.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

#include <Bnd_Box.hxx>
#include <cmath>
#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"
#include "sbr/doc/EarthFloor.h"
#include "sbr/doc/FoundationDeep.h"  // lane detailrest2
#include "sbr/doc/LoweredFloor.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SiteFit.h"

namespace sbr::app {
using json = nlohmann::json;

void MainWindow::showLowerFloorDialog(const doc::ObjectId& asked) {
  const doc::Document& document = modeler_.document();
  const auto kindOf = [](const doc::Object& o) {
    const auto it = o.attributes.find("kind");
    return it == o.attributes.end() ? std::string() : it->second;
  };
  doc::ObjectId wanted = asked;
  Bnd_Box floor;
  for (const doc::ObjectId& id : selection_) {
    const doc::Object* o = document.find(id);
    if (!o) continue;
    if (wanted.empty() && kindOf(*o) == "room") wanted = id;
    if (kindOf(*o) != "slab") continue;
    if (const auto low = o->attributes.find("lowered_floor_room"); low != o->attributes.end() && wanted.empty()) wanted = low->second;
    floor.Add(document.worldBounds(*o));
  }
  const std::vector<doc::RoomInfo> rooms = modeler_.rooms();
  double lowest = 1e300;
  for (const auto& r : rooms) lowest = std::min(lowest, r.at.Z());
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("lowerFloorDialog"));
  dialog.setWindowTitle(tr("床を下げる"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* head = new DetailNote(tr("室の床を、木の床のまま一段下げます（ダウンフロアの居間など）。Ctrl+Z で 1 回で戻せます。"),
                             tr("1 階は、周りに土台と基礎の立上りを回し、中に下げた大引・床束・厚物合板・床を入れます。\n室の一部だけの時は、先に「壁の無い所で室を分ける」で線を引きます。\n2 階の室は、床組の下げ方を選びます。"), &dialog);
  layout->addWidget(head);
  auto* form = new QFormLayout;
  auto* room = new QComboBox(&dialog);
  room->setObjectName(QStringLiteral("lowerFloorRoom"));
  for (const auto& r : rooms) {
    const doc::Object* marker = document.find(r.id);
    if (!r.closed || !marker || marker->locked || doc::earthFloorOf(document, *marker)) continue;
    if (wanted.empty() && !floor.IsVoid()) {  // a floor selected: the rooms on it
      const gp_Pnt lo = floor.CornerMin(), hi = floor.CornerMax();
      if (r.at.X() < lo.X() || r.at.X() > hi.X() || r.at.Y() < lo.Y() || r.at.Y() > hi.Y() || std::abs(hi.Z() - r.at.Z()) > 5) continue;
    }
    const bool up = r.at.Z() > lowest + 1.0;  // lane upperfloor1
    room->addItem((up ? tr("%1（上の階、%2 m²）") : tr("%1（%2 m²）")).arg(QString::fromStdString(r.name)).arg(r.centreArea / 1e6, 0, 'f', 2), QString::fromStdString(r.id));
    room->setItemData(room->count() - 1, up, Qt::UserRole + 1);
  }
  // Lane lowerfix1: rooms taken away while the frame still has their lowered floor: only to be put back.
  for (const auto& gone : doc::loweredFloorsGone(document)) {
    room->addItem(tr("%1（消えた室：FL−%2 の床組が残っています）").arg(QString::fromStdString(gone.shape.name)).arg(gone.shape.drop, 0, 'f', 0),
                  QString::fromStdString(gone.shape.room));
    room->setItemData(room->count() - 1, gone.shape.upper(), Qt::UserRole + 1);
    room->setItemData(room->count() - 1, true, Qt::UserRole + 2);
  }
  if (room->count() == 0) {
    reportError(tr("床を下げられる室がありません（壁か線で囲まれた室。土間の室は除く）"));
    return;
  }
  if (!wanted.empty()) {
    const int at = room->findData(QString::fromStdString(wanted));
    if (at < 0) {
      reportError(tr("この室の床は下げられません（壁か線で囲まれた室だけ。土間の室は先に土間を外します）"));
      return;
    }
    room->setCurrentIndex(at);
  }
  form->addRow(tr("室"), room);
  auto* drop = new QLineEdit(&dialog);
  drop->setObjectName(QStringLiteral("lowerFloorDrop"));
  drop->setPlaceholderText(tr("例：300"));
  drop->setToolTip(tr("階の FL から、下げた床の上面まで（mm）"));
  form->addRow(tr("下げる寸法（mm）"), drop);
  // Lane upperfloor1: how, for a room of the second storey: nothing chosen until a person does (入力待ち).
  auto* way = new QComboBox(&dialog);
  way->setObjectName(QStringLiteral("lowerFloorMethod"));
  way->addItem(tr("選んでください（入力待ち）"), QString());
  for (const char* method : {"beams", "hung", "layers"}) way->addItem(QString::fromStdString(doc::loweredFloorWay(method)), QString::fromLatin1(method));
  way->setItemData(1, tr("室の中の梁・根太・合板をまとめて下げ、周りの梁の横に掛けます。下の階の天井が低くなります"), Qt::ToolTipRole);
  way->setItemData(2, tr("室の中に梁を通さず、周りの梁の間に受け材と根太で床を落とし込みます。浴室・洗面などの小さい室向き"), Qt::ToolTipRole);
  way->setItemData(3, tr("梁は動かさず、根太をやめて厚物合板を直に張るか、仕上げを薄くします。下げられるのは床の層の厚さの分だけ"), Qt::ToolTipRole);
  form->addRow(tr("2 階の床の下げ方"), way);
  layout->addLayout(form);
  auto* keep = new QCheckBox(tr("天井はそのままの高さにする（この室の天井高が増える）"), &dialog);
  keep->setObjectName(QStringLiteral("lowerFloorKeepCeiling"));
  keep->setChecked(true);
  layout->addWidget(keep);
  auto* step = new QCheckBox(tr("上がり框と、段差の立上り板を入れる"), &dialog);
  step->setObjectName(QStringLiteral("lowerFloorStep"));
  step->setChecked(true);
  layout->addWidget(step);
  auto* dig = new QCheckBox(tr("基礎の底も掘り下げる（布基礎・べた基礎を、この室の下だけ低くする）"), &dialog);  // lane refbuild6
  dig->setObjectName(QStringLiteral("lowerFloorDig"));
  dig->setToolTip(tr("大引の下が下のコンクリートに届くほど下げる時に使います。周りに段差の壁と斜めの打ち増しを作り、根切りの増える分も出します"));
  layout->addWidget(dig);
  auto* deepForm = new QFormLayout;
  auto* depth = new QLineEdit(&dialog);
  depth->setObjectName(QStringLiteral("lowerFloorDigDepth"));
  depth->setPlaceholderText(tr("空欄：床と同じだけ"));
  depth->setEnabled(false);
  deepForm->addRow(tr("掘り下げる深さ（mm）"), depth);
  layout->addLayout(deepForm);
  auto* told = new QLabel(&dialog);
  told->setObjectName(QStringLiteral("lowerFloorPreview"));
  told->setWordWrap(true);
  layout->addWidget(told);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  auto* go = buttons->button(QDialogButtonBox::Ok);
  go->setText(tr("床を下げる"));
  auto* back = buttons->addButton(tr("元の高さに戻す"), QDialogButtonBox::ActionRole);
  back->setObjectName(QStringLiteral("lowerFloorRestore"));
  layout->addWidget(buttons);
  const auto chosen = [&] { return room->currentData().toString().toStdString(); };
  const auto isUpper = [&] { return room->currentData(Qt::UserRole + 1).toBool(); };
  const auto isGone = [&] { return room->currentData(Qt::UserRole + 2).toBool(); };  // lane lowerfix1
  const auto preview = [&] {
    if (isGone()) {
      go->setEnabled(false);
      told->setText(tr("この室は消えていますが、架構の床組は下げたままです。「元の高さに戻す」で、床組と基礎を階の高さに戻します（Ctrl+Z で 1 回で戻せます）。"));
      return;
    }
    bool number = false;
    const double value = drop->text().trimmed().toDouble(&number);
    bool deepNumber = false;
    const double deep = depth->text().trimmed().toDouble(&deepNumber);
    const bool deepBlank = depth->text().trimmed().isEmpty();
    go->setEnabled(number && value > 0 && (!dig->isChecked() || deepBlank || (deepNumber && deep > 0)) &&
                   (!isUpper() || !way->currentData().toString().isEmpty()));
    const doc::Object* marker = document.find(chosen());
    if (!marker || !number || value <= 0) {
      told->setText(QString());
      return;
    }
    const auto kept = doc::loweredFloorOf(document, *marker);
    const double height = doc::roomFinishOf(*marker).ceilingHeight - (kept ? kept->ceilingAdded : 0);
    QString text = tr("床は FL−%1。").arg(value, 0, 'f', 0);
    if (height > 0) text += tr("天井高は %1 mm。").arg(height + (keep->isChecked() ? value + (kept ? kept->offsetBefore : doc::roomFinishOf(*marker).floorOffset).value_or(0.0) : 0), 0, 'f', 0);
    if (value > 230) text += tr("段差が 23 cm（住宅の階段の蹴上げの上限）を超えるので、間に踏み段が要るか確かめます。");
    if (dig->isChecked() && (deepBlank || (deepNumber && deep > 0)))
      text += tr("基礎の底は %1 mm 下げます（段差の壁の配筋・土圧・止水は未評価）。").arg(deepBlank ? value : deep, 0, 'f', 0);
    if (isUpper())  // lane upperfloor1
      text += way->currentData().toString().isEmpty() ? tr("2 階の室なので、床の下げ方を選びます（入力待ち）。")
                                                      : tr("床の段差で水平構面が切れるので、床の固さは要確認になります。下の階の天井に当たる時は「納まらない所」に出ます。");
    told->setText(text);
    // Lane uxwalk3: the words came in at the window's old height, and the head's last line and the fields were cut.
    layout->activate();
    const int need = layout->hasHeightForWidth() ? layout->totalHeightForWidth(dialog.width()) : layout->totalSizeHint().height();
    if (dialog.isVisible() && need > dialog.height()) dialog.resize(dialog.width(), need);
  };
  const auto load = [&] {
    const doc::Object* marker = document.find(chosen());
    const auto kept = marker ? doc::loweredFloorOf(document, *marker) : std::nullopt;
    form->setRowVisible(way, isUpper());
    dig->setVisible(!isUpper());
    deepForm->setRowVisible(depth, !isUpper());
    way->setCurrentIndex(kept ? std::max(0, way->findData(QString::fromStdString(kept->method))) : 0);
    if (kept) {
      drop->setText(QString::number(kept->drop, 'g', 8));
      step->setChecked(kept->step);
      keep->setChecked(std::abs(kept->ceilingAdded) > 0);  // lane lowerfix1: as it was chosen
    }
    dig->setChecked(kept && kept->dig > 0);
    depth->setText(kept && kept->dig > 0 && !kept->digSame ? QString::number(kept->dig, 'g', 8) : QString());
    back->setVisible(kept.has_value() || isGone());
    for (QWidget* w : std::initializer_list<QWidget*>{drop, way, keep, step, dig}) w->setEnabled(!isGone());
    preview();
  };
  connect(room, &QComboBox::currentIndexChanged, &dialog, load);
  connect(drop, &QLineEdit::textChanged, &dialog, preview);
  connect(way, &QComboBox::currentIndexChanged, &dialog, preview);
  connect(keep, &QCheckBox::toggled, &dialog, preview);
  connect(dig, &QCheckBox::toggled, depth, &QWidget::setEnabled);
  connect(dig, &QCheckBox::toggled, &dialog, preview);
  connect(depth, &QLineEdit::textChanged, &dialog, preview);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  constexpr int kRestore = 2;
  connect(back, &QPushButton::clicked, &dialog, [&dialog] { dialog.done(kRestore); });
  load();
  drop->setFocus();
  const int answer = dialog.exec();
  if (answer == kRestore) {
    restoreFloorOf(chosen());
    return;
  }
  if (answer != QDialog::Accepted) return;
  json asks = {{"room", chosen()}, {"drop", drop->text().trimmed().toDouble()}, {"keep_ceiling", keep->isChecked()}, {"step", step->isChecked()}};
  if (isUpper()) asks["method"] = way->currentData().toString().toStdString();
  else if (!dig->isChecked()) asks["dig"] = false;
  else if (depth->text().trimmed().isEmpty()) asks["dig"] = true;
  else asks["dig"] = depth->text().trimmed().toDouble();
  auto made = doc::lowerFloor(modeler_, asks.dump());
  if (!made && keepHandChanges(made.error())) {  // lane lowerfix1
    asks["on_modified"] = "preserve";
    made = doc::lowerFloor(modeler_, asks.dump());
  }
  if (!made) {
    reportError(tr("床を下げられません: %1").arg(userMessage(QString::fromStdString(made.error()))));
    refreshPanels();
    return;
  }
  const json result = json::parse(*made, nullptr, false);
  setStatus(tr("室「%1」の床を %2 mm 下げました（Ctrl+Z で戻せます）")
                .arg(QString::fromStdString(result.value("name", std::string()))).arg(result.value("drop", 0.0), 0, 'f', 0));
  refreshPanels();
  QStringList lines;
  lines << QString::fromStdString(result.value("text", std::string()));
  for (const auto& note : result.value("notes", json::array())) lines << QStringLiteral("・") + QString::fromStdString(note.get<std::string>());
  for (const auto& problem : result.value("problems", json::array())) lines << QStringLiteral("・") + QString::fromStdString(problem.get<std::string>());
  for (const auto& misfit : result.value("misfits", json::array())) lines << tr("・納まらない所：%1").arg(QString::fromStdString(misfit.get<std::string>()));
  for (const auto& c : result.value("checks", json::array()))
    lines << tr("・%1（%2）：%3").arg(QString::fromStdString(c.value("item", std::string())), QString::fromStdString(c.value("status", std::string())),
                                      QString::fromStdString(c.value("text", std::string())));
  QMessageBox box(QMessageBox::Information, tr("床を下げる"), lines.join(QLatin1Char('\n')), QMessageBox::Ok, this);
  box.setObjectName(QStringLiteral("lowerFloorResult"));
  // Lane uxwalk3: the notes named places and the window led to none of them: stage 3 has a line for each, with 「その場所を見る」.
  auto* places = box.addButton(tr("納まらない所を見る"), QMessageBox::ActionRole);
  places->setObjectName(QStringLiteral("lowerFloorPlaces"));
  places->setVisible(!doc::siteFits(document).empty());
  // Lane detailrest2: the foundation dug down has its own values to give (the wall's rebar, how it is dug): from here to them.
  doc::ObjectId dugPlan;
  for (const doc::DeepFoundation& d : doc::deepFoundations(document))
    if (d.room == chosen()) dugPlan = d.plan;
  auto* deeper = box.addButton(tr("掘り下げた所の配筋と余掘りを入れる..."), QMessageBox::ActionRole);
  deeper->setObjectName(QStringLiteral("lowerFloorDeepWork"));
  deeper->setVisible(!dugPlan.empty());
  box.setDefaultButton(QMessageBox::Ok);
  box.exec();
  if (box.clickedButton() == places) showPermitStage(3);
  if (box.clickedButton() == deeper) showFoundationRebarDialog(dugPlan, true);
}

// Lane lowerfix1: a frame with parts changed by hand: kept, and the rest made again? (As when the frame itself is made again.)
bool MainWindow::keepHandChanges(const std::string& error) {
  if (error.find("requires_decision") == std::string::npos) return false;
  return QMessageBox::question(this, tr("手で編集した部材があります"), tr("手で編集・追加・削除した部材を保持して、残りを作り直しますか？"),
                               QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) == QMessageBox::Yes;
}

void MainWindow::restoreFloorOf(const doc::ObjectId& room) {
  auto done = doc::restoreFloor(modeler_, json{{"room", room}}.dump());
  if (!done && keepHandChanges(done.error())) done = doc::restoreFloor(modeler_, json{{"room", room}, {"on_modified", "preserve"}}.dump());
  if (!done) reportError(tr("床を戻せません: %1").arg(userMessage(QString::fromStdString(done.error()))));
  else setStatus(tr("床を元の高さに戻しました（Ctrl+Z で戻せます）"));
  refreshPanels();
}

}  // namespace sbr::app
