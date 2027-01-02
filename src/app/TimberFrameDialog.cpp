#include <QScopedValueRollback>
#include <QScreen>
#include <QCheckBox>
#include <QComboBox>
#include <QDate>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QSpinBox>
#include <QVBoxLayout>
#include <QTableWidget>
#include <QHeaderView>
#include <QScrollArea>
#include <QTimer>
#include <tuple>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <nlohmann/json.hpp>

#include "NumberFields.h"  // lane persona1b (G-06)
#include "StatusGuide.h"  // lane uifix3: 「くわしく」
#include "AiBridge.h"
#include "FrameWave1Rows.h"  // lane gui2
#include "MainWindow.h"
#include "RoofFramingEditor.h"  // lane nobori1
#include "sbr/ConstructionFoundation.h"  // docs/lanes/smallfix4.md
#include "sbr/ConstructionFrame.h"  // lane frameinputs
#include "sbr/ConstructionGuide.h"
#include "sbr/ConstructionRoofFit.h"
#include "sbr/Probe.h"

namespace sbr::app {
using nlohmann::json;
namespace {
// Lane handfix (handson-pre §3 の 13): a grid number shown as its axis's name (X3.5, Y2) where the grid has one; the
// value stays the number (the input the AI gives). Typing a name or a number works.
class GridIndexSpin : public QSpinBox {
 public:
  GridIndexSpin(QWidget* parent, QStringList names) : QSpinBox(parent), names_(std::move(names)) {
    if (!names_.isEmpty()) setToolTip(tr("通り芯 %1（番号 0 から %2）").arg(names_.join(QStringLiteral("・"))).arg(names_.size() - 1));
  }
 protected:
  QString textFromValue(int value) const override {
    return value >= 0 && value < names_.size() ? names_[value] : QString::number(value);
  }
  int valueFromText(const QString& text) const override {
    const int at = names_.indexOf(text.trimmed());
    return at >= 0 ? at : text.trimmed().toInt();
  }
  QValidator::State validate(QString& text, int&) const override {
    bool number = false;
    text.trimmed().toInt(&number);
    if (number || names_.contains(text.trimmed())) return QValidator::Acceptable;
    for (const QString& n : names_)
      if (n.startsWith(text.trimmed())) return QValidator::Intermediate;
    return text.trimmed().isEmpty() ? QValidator::Intermediate : QValidator::Invalid;
  }
 private:
  QStringList names_;
};
}  // namespace

bool MainWindow::previewTimberFrame(const std::string& inputs, const std::string& replace,
                                    bool preserveEdited, const std::vector<std::string>& foundations,
                                    const std::string& roofChanges) {
  json command = {{"command", "generate_frame"},
                  {"args",
                   {{"system", "timber"},
                    {"recipe", "post_beam_2storey"},
                    {"inputs", json::parse(inputs)},
                    {"preview", false}}}};
  if (!replace.empty()) command["args"]["replace"] = replace;
  if (preserveEdited) command["args"]["on_modified"] = "preserve";
  if (frameMoveLevels_ && !replace.empty()) command["args"]["move_levels"] = true;  // lane smallfix10
  // Lane nobori1: the roofs raised for the 登り梁 to sit on the 桁 go first, in the same proposal (one undo step).
  json commands = json::array();
  if (!frameOverrides_.empty())  // lane nobori2: the marks' letters chosen in the dialog
    commands.push_back({{"command", "set_construction_overrides"},
                        {"args", {{"system", "timber"}, {"overrides", json::parse(frameOverrides_)}}}});
  for (const auto& change : json::parse(roofChanges.empty() ? std::string("[]") : roofChanges))
    commands.push_back({{"command", "change_roof"}, {"args", change}});
  commands.push_back(command);
  // docs/lanes/smallfix4.md: the foundations the person chose to make again, with the inputs they were made with.
  for (const auto& id : foundations)
    commands.push_back({{"command", "generate_foundation"}, {"args", {{"replace", id}, {"preview", false}}}});
  const json request = {
      {"command", "propose"},
      {"args", {{"commands", commands},
                {"description", foundations.empty() ? "木造架構のプレビュー" : "木造架構と基礎のプレビュー"}}}};
  const QScopedValueRollback<bool> person(personAsks_, true);  // docs/lanes/uxreview1.md: not 「AI の提案」
  const json response = json::parse(aiBridge_->executeForPerson(request.dump()));
  if (!response.value("ok", false)) {
    lastError_ = QString::fromStdString(response.value("error", std::string("生成できませんでした")));
    return false;
  }
  // Lane nobori1: the 登り梁 want their roofs higher (their tops are on the roof's underside, the roof was made on the
  // 桁): asked once; yes previews again with the roofs raised in the same proposal.
  if (roofChanges.empty()) {
    json raise = json::array();
    QStringList lines;
    for (const auto& zone : response.at("result").value("noboribari", json::array()))
      if (zone.contains("roof_adjust") && zone.at("roof_adjust").is_object()) {
        const auto& a = zone.at("roof_adjust");
        raise.push_back(a.at("change_roof"));
        lines << tr("屋根「%1」：%2 → %3（%4 mm）")
                     .arg(QString::fromStdString(a.value("name", std::string())))
                     .arg(a.value("height", 0.0), 0, 'f', 0)
                     .arg(a.value("height_needed", 0.0), 0, 'f', 0)
                     .arg(a.value("raise_mm", 0.0), 0, 'f', 0);
      }
    if (!raise.empty()) {
      const auto answer = QMessageBox::question(
          this, tr("登り梁を桁に載せる"),
          tr("登り梁（と軒の腕木）の上端は屋根の下面に合わせます。桁に載るには、屋根を次の高さにします。\n%1\n\n"
             "屋根の高さを合わせて、架構と一緒にプレビューしますか？（「いいえ」はそのまま。登り梁が桁に食い込む所は欠きを作りません）")
              .arg(lines.join(QStringLiteral("\n"))),
          QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
      if (answer == QMessageBox::Yes) {
        rejectProposal();
        return previewTimberFrame(inputs, replace, preserveEdited, foundations, raise.dump());
      }
    }
  }
  // The frame's word that its foundation is to be made again is answered by the foundation steps in the same proposal.
  json warnings = json::array();
  for (const auto& w : response.at("result").value("warnings", json::array()))
    if (foundations.empty() || !w.is_string() || w.get<std::string>().find("作り直す前の土台から作られています") == std::string::npos)
      warnings.push_back(w);
  if (!foundations.empty()) {
    QStringList lines = proposalLabel_->toolTip().split(QLatin1Char('\n'));
    lines.erase(std::remove_if(lines.begin(), lines.end(),
                               [](const QString& l) { return l.contains(QStringLiteral("作り直す前の土台から作られています")); }),
                lines.end());
    proposalLabel_->setToolTip(lines.join(QLatin1Char('\n')));
  }
  // Lane struct3: the columns / 受け梁 added for the beam joints (beam_supports) are told, not added silently.
  const auto added = response.at("result").value("added_supports", json::array());
  QString supports = added.empty() ? QString()
      : tr("梁を継ぐための柱・受け梁を %1 本足しました。").arg(static_cast<qulonglong>(added.size()));
  // Lane opening-columns (A1-11): the side columns of the wide openings are told; the proposals to align an opening
  // with the grid go to the status bar (the opening is not moved).
  const auto sides = response.at("result").value("added_side_columns", json::array());
  if (!sides.empty()) supports += tr("開口の脇に柱を %1 本足しました。").arg(static_cast<qulonglong>(sides.size()));
  // Lane frame-roof: which roofs the 小屋組 followed (the whole of it in the tooltip, with the other details).
  for (const auto& zone : response.at("result").value("roof_fit", json::array()))
    if (zone.value("status", std::string()) == "fitted")
      supports += QStringLiteral(" ") + QString::fromStdString(zone.value("text", std::string()));
  const QString what = foundations.empty() ? tr("木造架構のプレビュー")
                                           : tr("木造架構と基礎（同じ入力で作り直し %1 件）のプレビュー").arg(static_cast<qulonglong>(foundations.size()));
  proposalLabel_->setText((warnings.empty()
      ? tr("%1 — 「適用」で確定、「却下」で取り消し").arg(what)
      : tr("%1 — 警告 %2 件（重ねると詳細）。「適用」／「却下」").arg(what)
          .arg(static_cast<qulonglong>(warnings.size()))) + supports);
  // Lane nobori1: the 登り梁 zones said in the bar.
  for (const auto& zone : response.at("result").value("noboribari", json::array()))
    if (zone.value("status", std::string()) == "made") supports += QStringLiteral(" ") + QString::fromStdString(zone.value("text", std::string()));
  const auto aligned = response.at("result").value("opening_alignment", json::array());
  QString status = tr("木造架構を青色でプレビューしています。寸法・接合は概略値です。確認して「適用」を押します");
  if (!aligned.empty())
    status += tr("。開口を通り芯に揃える案 %1 件（ほかはプレビューの文のツールチップ）: %2")
                  .arg(static_cast<qulonglong>(aligned.size()))
                  .arg(QString::fromStdString(aligned.front().value("text", std::string())));
  // lane bugfix1: a frame made before the defaults changed is told which it took and how to have the old layout back
  if (const json& r = response.at("result"); r.contains("defaults_changed"))
    status += QStringLiteral("。") + QString::fromStdString(r.at("defaults_changed").value("text", std::string()));
  setStatus(status);
  return true;
}

void MainWindow::showTimberFrameDialog(const QString& field) {
  sbr::probe::Laps laps("timber frame dialog");
  const auto& patches = modeler_.document().settings().constructionOverrides;
  const auto found = patches.find("timber");
  const auto guide =
      json::parse(construction::guideData("timber", found == patches.end() ? "{}" : found->second));
  const auto value = [&](const char* key) {
    return guide.at("presets").at("entries").at(key).at("value").get<double>();
  };
  std::string grid, frame;
  for (const auto& id : selection_) {
    if (modeler_.gridSpec(id)) grid = id;
    const doc::Object* o = modeler_.document().find(id);
    while (o) {
      if (const auto* g = std::get_if<doc::GroupNode>(&o->recipe.base); g && !g->constructionFrame.empty()) {
        frame = o->id;
        break;
      }
      o = o->parent.empty() ? nullptr : modeler_.document().find(o->parent);
    }
  }
  // Lane handfix (handson-pre §3 の 4): opened with nothing of a frame picked, the model's one frame is the one to make
  // again (not a second frame beside it). With several, the person picks one first: said in the window.
  int frames = 0;
  if (frame.empty()) {
    std::string only;
    for (const doc::Object& o : modeler_.document().objects())
      if (const auto* g = std::get_if<doc::GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty() && o.parent.empty())
        ++frames, only = o.id;
    if (frames == 1) frame = only;
  }
  json initial = guide.at("recipes").at("entries").at("post_beam_2storey").at("defaults");
  if (!frame.empty()) {
    const auto& state =
        std::get<doc::GroupNode>(modeler_.document().find(frame)->recipe.base).constructionFrame;
    initial.merge_patch(json::parse(state).at("inputs"));
    // lane wallrates3 (code review 2026-12-20, 10): a frame made before the sills under the braces were the default
    // (defaults version 3) and not naming it had none: the box starts as it was made
    if (const json made = json::parse(state); made.value("defaults_version", 1) < 3 && !made.at("inputs").contains("sills_under_braces"))
      initial["sills_under_braces"] = false;
    if (grid.empty() && initial.contains("grid")) grid = initial.at("grid").get<std::string>();
  }
  // Lane persona1a (F-11・F-12): a new frame starts from the model: its grid (the only one, when none is picked) and its
  // bays, its storeys, its 軒高; made new or again, the walls with openings go in as opening_hosts (まぐさ・窓台, no column
  // in an opening).
  const json start = construction::frameStartFromModel(modeler_, grid);
  if (frame.empty()) {
    if (grid.empty() && start.contains("grid")) grid = start.at("grid").get<std::string>();
    for (const char* key : {"x_bays", "y_bays", "storeys", "eave_height"})
      if (start.contains(key)) initial[key] = start.at(key);
  }
  // Lane handfix: the grid's axis names, for the tables given in grid numbers.
  QStringList xNames, yNames;
  if (const auto* g = grid.empty() ? nullptr : modeler_.gridSpec(grid)) {
    for (const auto& a : g->x) xNames << QString::fromStdString(a.name);
    for (const auto& a : g->y) yNames << QString::fromStdString(a.name);
  }
  // Lane persona1b (U-17): a frame made without a grid chosen keeps its own grid inside it (例題 G): its names then, so the
  // points read 「X7・Y1」 as on the screen, not 「6, 0」 counted from 0. Or the model's only grid.
  if (xNames.isEmpty()) {
    const doc::Document& d = modeler_.document();
    std::vector<const doc::Object*> grids;
    for (const doc::Object& o : d.objects()) {
      const auto* group = std::get_if<doc::GroupNode>(&o.recipe.base);
      if (group && group->grid) grids.push_back(&o);
    }
    const doc::Object* chosen = grids.size() == 1 ? grids.front() : nullptr;
    for (const doc::Object* g : grids)
      for (const doc::Object* p = g; p && !frame.empty(); p = p->parent.empty() ? nullptr : d.find(p->parent))
        if (p->id == frame) chosen = g;
    if (chosen) {
      const auto& spec = *std::get<doc::GroupNode>(chosen->recipe.base).grid;
      for (const auto& a : spec.x) xNames << QString::fromStdString(a.name);
      for (const auto& a : spec.y) yNames << QString::fromStdString(a.name);
    }
  }
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("timberFrameDialog"));
  const QString frameName = frame.empty() ? QString() : QString::fromStdString(modeler_.document().find(frame)->name);
  dialog.setWindowTitle(frame.empty() ? tr("木造架構を作成") : tr("木造架構を作り直す（%1）").arg(frameName));
  auto* layout = new QVBoxLayout(&dialog);
  QString head = frame.empty()
      ? tr("在来軸組と小屋組（和小屋・登り梁）の概略形を作ります。プレビューしてから確定できます。<br>")
      : tr("今の架構「%1」を、下の入力で作り直します（入力は今の架構の物）。プレビューしてから確定できます。<br>").arg(frameName);
  if (frame.empty() && frames > 1)
    head += tr("<b>架構が %1 個あります。作り直す時は、その架構を選んでから開きます（このままでは新しく作ります）。</b><br>").arg(frames);
  if (frame.empty())  // lane persona1a (F-11)
    for (const auto& note : start.value("notes", json::array())) head += QString::fromStdString(note.get<std::string>()) + tr("。<br>");
  if (frame.empty())
    head += tr("床・基礎は、モデルの 1FL（レベル）の下に組みます（土台と床が入らない時は、その事をプレビューで知らせます）。<br>");
  auto* intro = new QLabel(head + tr("梁せいは仮の値、金物の製品と継手は未選定です。構造の照査は行いません。"));
  intro->setWordWrap(true);
  layout->addWidget(intro);
  auto* settings = new QWidget(&dialog);
  auto* form = new QFormLayout(settings);
  auto* scroll = new QScrollArea(&dialog);
  scroll->setWidgetResizable(true);
  scroll->setWidget(settings);
  layout->addWidget(scroll, 1);
  dialog.resize(680, 820);
  auto* useGrid = new QCheckBox(tr("選択中の通り芯を使う"));
  useGrid->setObjectName(QStringLiteral("timberUseGrid"));
  useGrid->setChecked(!grid.empty());
  useGrid->setEnabled(!grid.empty());
  form->addRow(useGrid);
  auto* replacing = new QCheckBox(frame.empty() ? tr("選択した架構を作り直す") : tr("架構「%1」を作り直す（外すと、もう 1 つ新しく作ります）").arg(frameName));
  replacing->setObjectName(QStringLiteral("timberReplace"));
  replacing->setChecked(!frame.empty());
  replacing->setEnabled(!frame.empty());
  form->addRow(replacing);
  // docs/lanes/smallfix4.md: the foundation plans made from this frame's sills. Made again, the frame's sills are new
  // objects and those plans ask to be made again (stage 8 「土台が変わりました」): the person may choose to make them again
  // with the same inputs, in the same preview. Never chosen for them; a plan made from sills or posts picked one by
  // one is told to be picked again in the foundation dialog.
  std::vector<std::string> remakeIds;
  QStringList remakeNames, pickedNames;
  laps("guide, grid, frame");
  for (const auto& f : json::parse(construction::foundationsOnFrame(modeler_.document(), frame))) {
    if (f.value("regenerable", false)) {
      remakeIds.push_back(f.value("foundation", std::string()));
      remakeNames << QString::fromStdString(f.value("name", std::string()));
    } else {
      pickedNames << QString::fromStdString(f.value("name", std::string()));
    }
  }
  auto* remakeFoundations = new QCheckBox(tr("基礎（%1）も同じ入力で作り直す").arg(remakeNames.join(QStringLiteral("・"))));
  remakeFoundations->setObjectName(QStringLiteral("timberRemakeFoundation"));
  remakeFoundations->setChecked(false);
  remakeFoundations->setToolTip(
      tr("架構を作り直すと土台が別の物になり、土台から作った基礎は申請図の工程 8 で「土台が変わりました。基礎を作り直します」の要確認になります。"
         "チェックすると、架構と一緒に基礎も前と同じ寸法・入力でプレビューします（「適用」も元に戻すも 1 回）。"
         "チェックしなければ基礎はそのまま残り、あとで工程 8 の行の「基礎を同じ入力で作り直す」から作り直せます。"));
  remakeFoundations->setVisible(!remakeIds.empty());
  form->addRow(remakeFoundations);
  if (!pickedNames.isEmpty()) {
    auto* picked = new QLabel(tr("基礎（%1）は土台・床束を 1 本ずつ選んで作った物です。架構を作り直した後、基礎の画面で選び直して作り直します。")
                                  .arg(pickedNames.join(QStringLiteral("・"))));
    picked->setObjectName(QStringLiteral("timberPickedFoundations"));
    picked->setWordWrap(true);
    form->addRow(picked);
  }
  auto* x = new QSpinBox;
  x->setObjectName(QStringLiteral("timberXBays"));
  x->setRange(1, 40);
  x->setValue(initial.value("x_bays", 10));
  auto* y = new QSpinBox;
  y->setObjectName(QStringLiteral("timberYBays"));
  y->setRange(1, 40);
  y->setValue(initial.value("y_bays", 8));
  form->addRow(tr("X方向のマス数"), x);
  form->addRow(tr("Y方向のマス数"), y);
  auto numeric = [&](const char* id, double initial, double minimum, double maximum, const QString& suffix) {
    auto* spin = new NumberSpinBox(NumberSpinBox::Kind::Plain);
    spin->setObjectName(QString::fromLatin1(id));
    spin->setRange(minimum, maximum);
    spin->setDecimals(1);
    spin->setValue(initial);
    spin->setSuffix(suffix);
    return spin;
  };
  auto* module = numeric("timberModule", initial.value("module", value("module")), 100, 10000, tr(" mm"));
  form->addRow(tr("モジュール"), module);
  auto* storeys = new QComboBox;
  storeys->setObjectName(QStringLiteral("timberStoreys"));
  storeys->addItem(tr("平屋"), 1);
  storeys->addItem(tr("2階建て"), 2);
  storeys->setCurrentIndex(initial.value("storeys", 2) == 2 ? 1 : 0);
  form->addRow(tr("階数"), storeys);
  // Lane owner-small (A1-16, docs/406 1A): which columns of a 2-storey frame are through columns (通し柱), right under
  // 階数 so it is seen. The default stays perimeter; the input is through_columns, the same the AI gives
  // generate_frame (docs/381). The points are grid indices on the second floor's outline.
  auto* through = new QComboBox(settings);
  through->setObjectName(QStringLiteral("timberThroughColumns"));
  // Lane posts (D-15): the default is now the corners and the key points (key); perimeter is still chosen here.
  through->addItem(tr("隅と要所（既定）"), QStringLiteral("key"));
  through->setItemData(0,
                       tr("2階の隅（出隅・入隅）と、1階の隅が2階の外周に来る所だけを通し柱にします。ほかの外周の柱は"
                          " 1 階・2 階の管柱で、胴差がその上を通ります（慣行の目安・要確認）。令第43条第5項の隅柱は満たします。"),
                       Qt::ToolTipRole);
  through->addItem(tr("2階の外周の柱を全部"), QStringLiteral("perimeter"));
  through->setItemData(1,
                       tr("2階の外周にある柱を全部、土台から軒桁までの通し柱にします。前の既定です。"),
                       Qt::ToolTipRole);
  through->addItem(tr("2階の隅の 4 本だけ"), QStringLiteral("corners"));
  through->setItemData(2,
                       tr("2階の四隅の柱だけを通し柱にし、ほかの外周の柱は 1 階・2 階の管柱にします（胴差はその上を通ります）。"
                          "令第43条第5項の隅柱は満たします。「隅柱に準ずる柱」に当たる柱があるかは未評価です。"),
                       Qt::ToolTipRole);
  through->addItem(tr("通り芯の点を指定"), QStringLiteral("points"));
  through->setItemData(3,
                       tr("下の表の通り芯の交点（X7・Y1 のように通り芯の名前で）だけを通し柱にします。点は2階の外周の上に置きます。"
                          "隅を外すと令第43条第5項の警告が出ます（接合部の補強は未評価）。"),
                       Qt::ToolTipRole);
  through->setToolTip(tr("通し柱（土台から2階の軒桁まで 1 本で通す柱）の選び方。\n"
                         "・隅と要所（既定）：2階の隅と、1階の隅が2階の外周に来る所。\n"
                         "・外周を全部：2階の外周の柱を全部通し柱（前の既定）。\n"
                         "・隅の 4 本だけ：2階の四隅だけ。ほかは管柱で、胴差がその上を通る。\n"
                         "・点を指定：表の交点だけ。隅を外すと令第43条第5項の警告。\n"
                         "平屋では使いません。"));
  const json initialThrough = initial.value("through_columns", json("key"));
  through->setCurrentIndex(initialThrough.is_array()                ? 3
                           : initialThrough == json("corners")      ? 2
                           : initialThrough == json("perimeter")    ? 1
                                                                   : 0);
  form->addRow(tr("通し柱"), through);
  auto* throughPoints = new QTableWidget(settings);
  throughPoints->setObjectName(QStringLiteral("timberThroughPoints"));
  throughPoints->setColumnCount(2);
  throughPoints->setHorizontalHeaderLabels({tr("X"), tr("Y")});
  throughPoints->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  throughPoints->setMaximumHeight(140);
  throughPoints->setToolTip(through->itemData(3, Qt::ToolTipRole).toString());
  auto addThroughPoint = [throughPoints, xNames, yNames](int i, int j) {
    const int row = throughPoints->rowCount();
    throughPoints->insertRow(row);
    for (int c = 0; c < 2; ++c) {
      auto* spin = new GridIndexSpin(throughPoints, c == 0 ? xNames : yNames);
      spin->setRange(0, 40);
      spin->setValue(c == 0 ? i : j);
      throughPoints->setCellWidget(row, c, spin);
    }
  };
  if (initialThrough.is_array()) {
    for (const auto& p : initialThrough)
      if (p.is_array() && p.size() == 2 && p[0].is_number_integer() && p[1].is_number_integer())
        addThroughPoint(p[0].get<int>(), p[1].get<int>());
  } else if (!frame.empty()) {
    // The through columns the selected frame has now, so 点を指定 starts from them.
    laps("foundations on the frame and after");
    for (const auto& o : modeler_.document().objects()) {
      const auto kind = o.attributes.find("kind"), key = o.attributes.find("frame_key");
      if (kind == o.attributes.end() || kind->second != "through_column" || key == o.attributes.end()) continue;
      bool inFrame = false;
      for (const doc::Object* p = &o; p && !inFrame; p = p->parent.empty() ? nullptr : modeler_.document().find(p->parent))
        inFrame = p->id == frame;
      int i = 0, j = 0;
      if (inFrame && std::sscanf(key->second.c_str(), "column/%d/%d/1", &i, &j) == 2) addThroughPoint(i, j);
    }
  }
  form->addRow(tr("通し柱の点（通り芯の交点）"), throughPoints);
  auto* throughButtons = new QWidget(settings);
  auto* throughRow = new QHBoxLayout(throughButtons);
  throughRow->setContentsMargins(0, 0, 0, 0);
  auto* addThrough = new QPushButton(tr("通し柱の点を追加"), settings);
  addThrough->setObjectName(QStringLiteral("timberAddThroughPoint"));
  auto* removeThrough = new QPushButton(tr("選択した点を削除"), settings);
  throughRow->addWidget(addThrough);
  throughRow->addWidget(removeThrough);
  form->addRow(throughButtons);
  connect(addThrough, &QPushButton::clicked, &dialog, [=] { addThroughPoint(0, 0); });
  connect(removeThrough, &QPushButton::clicked, &dialog,
          [=] { throughPoints->removeRow(throughPoints->currentRow()); });
  // Lane posts (D-16): the members carrying the balconies and the bay windows drawn in the model (跳ね出し梁・持ち出し材), on by
  // default. The input is overhang_members (auto | off), the same the AI gives generate_frame.
  auto* overhangMembers = new QCheckBox(tr("バルコニー・出窓を受ける材を作る（跳ね出し梁・持ち出し材）"), settings);
  overhangMembers->setObjectName(QStringLiteral("timberOverhangMembers"));
  overhangMembers->setChecked(initial.value("overhang_members", std::string("auto")) != "off");
  overhangMembers->setToolTip(tr("モデルに描いたバルコニー（2階の外周）の下に、2階の床梁を外へ延ばした跳ね出し梁と先の梁を作り、"
                                 "出窓の台の下に、開口の両脇の柱から持ち出し材（腕木）を作ります。\n"
                                 "跳ね出し梁の引き込みは跳ね出しの 2 倍以上を目安にします（慣行の目安・要確認）。断面・仕口は設計で決めます。"));
  form->addRow(overhangMembers);
  // Lane frame-roof (C2-5): the 小屋組 follows the roofs drawn in the model (on by default), and what is there now
  // is said under it. The input is roof_fit (auto | off), the same the AI gives generate_frame.
  auto* roofFit = new QCheckBox(tr("屋根に合わせる（モデルに描いた屋根の形で、小屋組を作る）"), settings);
  roofFit->setObjectName(QStringLiteral("timberRoofFit"));
  roofFit->setChecked(initial.value("roof_fit", std::string("auto")) != "off");
  roofFit->setToolTip(tr("屋根ツールで描いた屋根（切妻・寄棟・片流れ、L 字の谷、上の階で切った下屋）が架構の上にある所は、"
                         "垂木・母屋・棟木・隅木・谷木・小屋束を、その屋根の面に合わせて作ります。屋根は動かしません。"
                         "屋根が無い所は、下の「屋根」の形（下屋は片流れの概略形）で作ります。"));
  form->addRow(roofFit);
  auto* roofFitNote = new QLabel(settings);
  roofFitNote->setObjectName(QStringLiteral("timberRoofFitNote"));
  roofFitNote->setWordWrap(true);
  {
    QStringList names;
    laps("up to roofsToFit");
    for (const auto& r : construction::roofsToFit(modeler_.document(), gp_Trsf()))
      names << tr("「%1」（%2）").arg(QString::fromStdString(r.name),
                                     r.kind == "hip" ? tr("寄棟") : r.kind == "shed" ? tr("片流れ") : tr("切妻"));
    const QString found = names.isEmpty()
        ? tr("モデルに屋根がまだありません。下の「屋根」の形で作ります（屋根を描いてから作り直すと、屋根に合わせます）。")
        : tr("モデルの屋根 %1 つ：%2。架構の上にある屋根に合わせます（下の「屋根」は、屋根が無い所の形です）。")
              .arg(names.size()).arg(names.join(QStringLiteral("、")));
    const auto tell = [=] {
      roofFitNote->setText(roofFit->isChecked() ? found : tr("屋根には合わせません。下の「屋根」の形で作ります（下屋は片流れの概略形）。"));
    };
    QObject::connect(roofFit, &QCheckBox::toggled, roofFitNote, tell);
    tell();
  }
  form->addRow(roofFitNote);
  // Lane nobori1 (docs/406 その 22): per roof zone 和小屋 / 登り梁, with the 登り梁's choices.
  const RoofFramingEditor framing = makeRoofFramingEditor(settings, initial, guide);
  form->addRow(framing.widget);
  auto* roof = new QComboBox;
  roof->setObjectName(QStringLiteral("timberRoof"));
  roof->addItem(tr("切妻"), "gable");
  roof->addItem(tr("片流れ"), "shed");
  roof->setCurrentIndex(initial.value("roof", std::string("gable")) == "shed" ? 1 : 0);
  form->addRow(tr("屋根"), roof);
  auto* axis = new QComboBox;
  axis->addItem(tr("X方向"), "x");
  axis->addItem(tr("Y方向"), "y");
  axis->setCurrentIndex(initial.value("ridge_axis", std::string("x")) == "y" ? 1 : 0);
  form->addRow(tr("棟・母屋の向き"), axis);
  auto* slope =
      numeric("timberRoofPitch",
              initial.contains("roof_angle")
                  ? std::tan(initial.at("roof_angle").get<double>() * 3.141592653589793 / 180.0) * 10
                  : initial.value("roof_pitch", value("roof_pitch")),
              0.1, 39.9, tr(" 寸"));
  form->addRow(tr("屋根勾配"), slope);
  const double initialPitch = slope->value();
  auto* over = numeric("timberEaveProjection", initial.value("eave_projection", value("eave_projection")), 0,
                       10000, tr(" mm"));
  form->addRow(tr("軒の出（柱芯から）"), over);
  auto* gable = numeric("timberGableProjection", initial.value("gable_projection", value("gable_projection")),
                        0, 10000, tr(" mm"));
  form->addRow(tr("けらばの出（柱芯から）"), gable);
  auto* height = numeric("timberStoreyHeight", initial.value("storey_height", value("storey_height")), 100,
                         10000, tr(" mm"));
  form->addRow(tr("1FL→2FL"), height);
  auto* eave =
      numeric("timberEaveHeight", initial.value("eave_height", value("eave_height")), 100, 10000, tr(" mm"));
  form->addRow(tr("最上階FL→桁天端"), eave);
  // Lane frameinputs (例題I 抜-1): the 基礎パッキン under the sills (土台天端 = 基礎天端 + パッキン + 土台せい); the
  // foundation made from the frame takes the same gap. Made again, the heights follow the levels (as above).
  auto* packing = numeric("timberSillPacking", initial.value("sill_packing", value("sill_packing")), 0, 100, tr(" mm"));
  packing->setToolTip(tr("土台の下の基礎パッキンの厚さ。土台天端＝基礎天端＋パッキン＋土台のせい。\n"
                         "この架構から作る基礎は、同じすき間を packing_mm にします。\n"
                         "作り直す時は、下の「レベルも同じだけ動かす」で土台天端から上のレベルも一緒に動かせます（切ると今のレベルのまま）。"));
  form->addRow(tr("基礎パッキンの厚さ"), packing);
  // Lane smallfix10 (frameinputs 聞く事 2): made again, the packing starts from the gap the frame has, and another one
  // moves the 土台天端 and the frame's levels above it (1FL, 2FL, 軒高) with it, in the same undo step.
  std::optional<double> gapNow;
  laps("up to framePacking");
  if (!frame.empty()) gapNow = construction::framePacking(modeler_.document(), frame);
  laps("framePacking");
  if (gapNow && *gapNow >= 0 && *gapNow <= 100) packing->setValue(*gapNow);
  auto* moveLevels = new QCheckBox(tr("作り直す時、土台天端と 1FL・2FL・軒高のレベルも同じだけ動かす"), settings);
  moveLevels->setObjectName(QStringLiteral("timberMoveLevels"));
  moveLevels->setChecked(true);
  moveLevels->setToolTip(tr("基礎パッキンの厚さを変えて作り直す時、この架構のレベル（土台天端から上）を、変えた分だけ上げ下げします。\n"
                            "レベルに付いた壁・床なども一緒に動きます。GL と基礎天端は動きません。1 回の「元に戻す」で戻ります。\n"
                            "切ると、レベルは今のままで、違うパッキンは警告になります。"));
  form->addRow(moveLevels);
  auto floor = [&](const char* id, const char* preset) {
    auto* box = new QComboBox;
    box->setObjectName(QString::fromLatin1(id));
    box->addItem(tr("根太床"), "joist");
    box->addItem(tr("根太レス（合板）"), "joistless");
    box->setCurrentIndex(box->findData(QString::fromStdString(
        initial.value(preset, guide.at("presets").at("entries").at(preset).at("value").get<std::string>()))));
    return box;
  };
  auto* first = floor("timberFirstFloor", "first_floor_system");
  auto* second = floor("timberSecondFloor", "second_floor_system");
  form->addRow(tr("1階の床"), first);
  // Subfloor board on the first-floor joists (joist floor only): none, or a thickness.
  auto* board = new QComboBox;
  board->setObjectName(QStringLiteral("timberFirstFloorBoard"));
  // Lane ownerans1: first, the board the floor's build-up gives (the standard 12, a floor type's layer): not written.
  board->addItem(tr("床の積み上げに従う"), -1.0);
  board->addItem(tr("なし"), 0.0);
  for (double mm : {12.0, 15.0, 24.0, 28.0}) board->addItem(tr("合板 %1 mm").arg(mm), mm);
  {
    const double current = initial.contains("first_floor_board") && initial.at("first_floor_board").is_number()
                               ? initial.at("first_floor_board").get<double>() : -1.0;
    int index = board->findData(current);
    if (index < 0) { board->addItem(tr("合板 %1 mm").arg(current), current); index = board->count() - 1; }
    board->setCurrentIndex(index);
  }
  board->setToolTip(tr("根太床の時、根太の上に張る床下地の合板。1FL は合板の厚みだけ上がります。根太レスでは使いません"));
  auto syncBoard = [=] { board->setEnabled(first->currentData().toString() == QStringLiteral("joist")); };
  QObject::connect(first, qOverload<int>(&QComboBox::currentIndexChanged), board, syncBoard);
  syncBoard();
  form->addRow(tr("1階の根太の上の床下地"), board);
  // Lane ownerans1 (D-26, the owner's answer 2026-12-16): the floor's build-up on the 土台天端 (the layers not chosen
  // above): the standard (a 12 board on the joists and a 12 finish, the default), a registered floor type's layers
  // (define_type, docs/151), or none. The 1FL is the 土台天端 plus it; a frame made again keeps its levels.
  auto* buildup = new QComboBox;
  buildup->setObjectName(QStringLiteral("timberFloorBuildup"));
  buildup->addItem(tr("標準の積み上げ（根太の上の合板 12・仕上げ 12）"), QStringLiteral("standard"));
  buildup->addItem(tr("入力のまま（無い層は 0）"), QStringLiteral("as_given"));
  for (const auto& t : modeler_.elementTypes())
    if (t.part == "floor" && !t.layers.empty())
      buildup->addItem(tr("床の種類「%1」の層").arg(QString::fromStdString(t.name)), QStringLiteral("type:") + QString::fromStdString(t.name));
  {
    QString current = QString::fromStdString(initial.value("floor_buildup", std::string("standard")));
    if (initial.contains("floor_type") && initial.at("floor_type").is_string())
      current = QStringLiteral("type:") + QString::fromStdString(initial.at("floor_type").get<std::string>());
    int index = buildup->findData(current);
    if (index < 0 && current.startsWith(QStringLiteral("type:"))) {
      buildup->addItem(tr("床の種類「%1」の層（見つかりません）").arg(current.mid(5)), current);
      index = buildup->count() - 1;
    }
    buildup->setCurrentIndex(std::max(index, 0));
  }
  buildup->setToolTip(tr("土台天端の上の床の積み上げ（根太・合板・仕上げ、根太レスは厚い合板・仕上げ）。1FL は土台天端＋この厚み（新しく作る時）。\n"
                         "標準：根太の上に合板 12・仕上げ 12（住宅の仕様の慣行の目安）。床の種類：登録した床の種類（define_type の層）のうち、"
                         "床組より上の層。\n作り直す時はレベルを動かしません（入らない時は結果で知らせます。レベル編集で動かせます）"));
  form->addRow(tr("床の積み上げ"), buildup);
  form->addRow(tr("2階の床"), second);
  auto* floorPost=new QComboBox;
  floorPost->setObjectName(QStringLiteral("timberFloorPostSection"));
  const auto& postRole=guide.at("roles").at("entries").at("floor_post");
  const auto initialPost=initial.value("sections",json::object()).value("floor_post",postRole.at("default_section").get<std::string>());
  for(const auto& entry:postRole.at("sections")) {
    const auto id=entry.get<std::string>();
    const auto& sections=guide.at("sections").at("entries");
    const auto name=construction::sectionLabel(guide.at("sections"),id);  // lane smallfix10
    floorPost->addItem(id=="STEEL-POST-UNSELECTED"?tr("鋼製束（製品未選定の目印）"):tr("木製床束 %1（実形状・耐力未照査）").arg(QString::fromStdString(name)),QString::fromStdString(id));
  }
  int postIndex=floorPost->findData(QString::fromStdString(initialPost));
  if(postIndex<0) {floorPost->addItem(QString::fromStdString(initialPost),QString::fromStdString(initialPost));postIndex=floorPost->count()-1;}
  floorPost->setCurrentIndex(postIndex);form->addRow(tr("1階の床束"),floorPost);
  // Lane gridframe (例題H の抜け 9): the floor board of a joistless floor (根太レス), 24 or 28 mm: the floor levels and
  // the take-off follow it (inputs.sections.floor_sheathing, the same input the AI gives).
  auto* sheathing=new QComboBox;
  sheathing->setObjectName(QStringLiteral("timberFloorSheathing"));
  const auto& sheathingRole=guide.at("roles").at("entries").at("floor_sheathing");
  const auto initialSheathing=initial.value("sections",json::object()).value("floor_sheathing",sheathingRole.at("default_section").get<std::string>());
  for(const auto& entry:sheathingRole.at("sections")) {
    const auto id=entry.get<std::string>();
    const auto& sections=guide.at("sections").at("entries");
    const double thick=sections.contains(id)?sections.at(id).value("thickness",0.0):0.0;
    sheathing->addItem(thick>0?tr("構造用合板 %1 mm").arg(thick):QString::fromStdString(id),QString::fromStdString(id));
  }
  int sheathingIndex=sheathing->findData(QString::fromStdString(initialSheathing));
  if(sheathingIndex<0) {sheathing->addItem(QString::fromStdString(initialSheathing),QString::fromStdString(initialSheathing));sheathingIndex=sheathing->count()-1;}
  sheathing->setCurrentIndex(sheathingIndex);
  sheathing->setToolTip(tr("根太レスの床の下地合板の厚さ。床の高さ（1FL・2FL から下の梁の天端）と、拾い出し・仕様表の寸法に効きます。"));
  form->addRow(tr("根太レスの床の合板"),sheathing);
  // Lane blankwalk1 (S25): 「柱を 112 mm 以上の角に」 had no field on the screen (only the AI's inputs.sections).
  struct PostSize {
    const char* role;
    QComboBox* box;
    std::string initial;
  };
  std::vector<PostSize> posts;
  for (const auto& [role, name, label] : {std::tuple{"column", "timberColumnSection", tr("管柱の太さ")},
                                         std::tuple{"through_column", "timberThroughColumnSection", tr("通し柱の太さ")}}) {
    auto* box = new QComboBox;
    box->setObjectName(QString::fromLatin1(name));
    const auto& entry = guide.at("roles").at("entries").at(role);
    const std::string now = initial.value("sections", json::object()).value(role, entry.at("default_section").get<std::string>());
    for (const auto& s : entry.at("sections"))
      box->addItem(QString::fromStdString(construction::sectionLabel(guide.at("sections"), s.get<std::string>())), QString::fromStdString(s.get<std::string>()));
    if (box->findData(QString::fromStdString(now)) < 0) box->addItem(QString::fromStdString(now), QString::fromStdString(now));
    box->setCurrentIndex(box->findData(QString::fromStdString(now)));
    box->setToolTip(tr("申請図の工程 7「柱の小径」で太さが足りない時は、ここで太くして作り直します（壁の厚さ・間柱の納まりも見直します）"));
    form->addRow(label, box);
    posts.push_back({role, box, now});
  }
  // Lane gui2 (docs/455 §6): wave 1's inputs - 小屋の火打梁・浴室の床組・2 階の大梁と小梁・小梁の断面.
  const FrameWave1Rows wave1 = FrameWave1Rows::add(form, nullptr, initial, guide, storeys);
  // Lane lshape (C2-5): the first floor's plan, a rectangle or an L (the box with one corner left out, so many bays
  // along X and along Y). The input first_floor is its outline (grid indices); one given by the AI in another form
  // is kept as it is.
  auto* shape = new QComboBox(settings);
  shape->setObjectName(QStringLiteral("timberPlanShape"));
  shape->addItem(tr("長方形"), QStringLiteral("rect"));
  shape->addItem(tr("L 字（1 つの隅を欠く）"), QStringLiteral("l"));
  auto* notchCorner = new QComboBox(settings);
  notchCorner->setObjectName(QStringLiteral("timberNotchCorner"));
  notchCorner->addItem(tr("X末尾・Y末尾の隅（右上）"), QStringLiteral("x1y1"));
  notchCorner->addItem(tr("X先頭・Y末尾の隅（左上）"), QStringLiteral("x0y1"));
  notchCorner->addItem(tr("X末尾・Y先頭の隅（右下）"), QStringLiteral("x1y0"));
  notchCorner->addItem(tr("X先頭・Y先頭の隅（左下）"), QStringLiteral("x0y0"));
  auto* notchX = new QSpinBox(settings);
  notchX->setObjectName(QStringLiteral("timberNotchX"));
  notchX->setRange(1, 39);
  notchX->setValue(4);
  auto* notchY = new QSpinBox(settings);
  notchY->setObjectName(QStringLiteral("timberNotchY"));
  notchY->setRange(1, 39);
  notchY->setValue(4);
  const json givenPlan = initial.value("first_floor", json());
  if (givenPlan.is_object()) {
    // An outline of six points that is its box with one corner left out: show it as that L.
    bool shown = false;
    const json outline = givenPlan.value("outline", json());
    if (outline.is_array() && outline.size() == 6) {
      int x0 = 1 << 20, x1 = -1, y0 = 1 << 20, y1 = -1;
      for (const auto& p : outline) {
        x0 = std::min(x0, p.at(0).get<int>()), x1 = std::max(x1, p.at(0).get<int>());
        y0 = std::min(y0, p.at(1).get<int>()), y1 = std::max(y1, p.at(1).get<int>());
      }
      const auto has = [&](int i, int j) {
        return std::any_of(outline.begin(), outline.end(), [&](const json& p) { return p.at(0) == i && p.at(1) == j; });
      };
      for (int c = 0; c < 4 && !shown; ++c) {
        const bool hx = c == 0 || c == 2, hy = c == 0 || c == 1;  // x1y1, x0y1, x1y0, x0y0
        const int cx = hx ? x1 : x0, cy = hy ? y1 : y0;
        // Only an L across the whole grid (the dialog makes it so): another box stays as given.
        const auto* g = grid.empty() ? nullptr : modeler_.gridSpec(grid);
        const int nx = g ? static_cast<int>(g->x.size()) - 1 : x->value(),
                  ny = g ? static_cast<int>(g->y.size()) - 1 : y->value();
        if (has(cx, cy) || x0 != 0 || y0 != 0 || x1 != nx || y1 != ny) continue;
        for (const auto& p : outline) {
          const int i = p.at(0), j = p.at(1);
          if (i != x0 && i != x1 && j != y0 && j != y1) {  // the inner corner (入隅)
            shape->setCurrentIndex(1);
            notchCorner->setCurrentIndex(c);
            notchX->setValue(std::abs(cx - i));
            notchY->setValue(std::abs(cy - j));
            shown = true;
          }
        }
      }
    }
    if (!shown) {
      shape->addItem(tr("入力のまま（AI で指定した形）"), QStringLiteral("keep"));
      shape->setCurrentIndex(shape->count() - 1);
    }
  }
  form->addRow(tr("1階の平面"), shape);
  auto* notchRow = new QWidget(settings);
  auto* notchLayout = new QHBoxLayout(notchRow);
  notchLayout->setContentsMargins(0, 0, 0, 0);
  notchLayout->addWidget(notchCorner);
  notchLayout->addWidget(new QLabel(tr("X"), notchRow));
  notchLayout->addWidget(notchX);
  notchLayout->addWidget(new QLabel(tr("Y"), notchRow));
  notchLayout->addWidget(notchY);
  notchLayout->addWidget(new QLabel(tr("マス"), notchRow));
  notchRow->setToolTip(tr("L 字の欠く隅と、欠く大きさ（通り芯のマスの数）。2階の範囲を指定しない時は、1階の中の一番大きい"
                          "長方形が2階になります。下屋の小屋組は、屋根を描いてあればその形に合わせます（無ければ区域ごとの片流れの概略形）"));
  form->addRow(tr("欠く隅と大きさ"), notchRow);
  auto syncShape = [=] { notchRow->setEnabled(shape->currentData().toString() == QStringLiteral("l")); };
  QObject::connect(shape, qOverload<int>(&QComboBox::currentIndexChanged), notchRow, syncShape);
  syncShape();
  auto* range = new QCheckBox(tr("2階の範囲を通り芯の番号で指定（先頭は0）"));
  range->setObjectName(QStringLiteral("timberSecondFloorRange"));
  form->addRow(range);
  auto* rangeRow = new QWidget;
  auto* row = new QHBoxLayout(rangeRow);
  row->setContentsMargins(0, 0, 0, 0);
  QSpinBox* limits[4];
  for (int i = 0; i < 4; ++i) {
    limits[i] = new QSpinBox;
    limits[i]->setRange(0, 40);
    row->addWidget(limits[i]);
  }
  const auto* selectedGrid = grid.empty() ? nullptr : modeler_.gridSpec(grid);
  limits[1]->setValue(selectedGrid ? static_cast<int>(selectedGrid->x.size()) - 1 : x->value());
  limits[3]->setValue(selectedGrid ? static_cast<int>(selectedGrid->y.size()) - 1 : y->value());
  // lane upperfree: a second floor of rectangles (an L, an overhang: made from the walls) is not shown as one range
  // Lane mcpaudit2: such a one (outline / rectangles) goes on as it is until a range is chosen here; made again it was gone.
  const json keptSecond = initial.contains("second_floor") && initial.at("second_floor").is_object() && !initial.at("second_floor").contains("x")
                              ? initial.at("second_floor") : json();
  if (keptSecond.is_object())
    range->setToolTip(tr("今の2階は、長方形 1 つでない形（L 形・張り出しなど）で入っています。ここをチェックしなければ、その形のまま作り直します"));
  if (initial.contains("second_floor") && initial.at("second_floor").is_object() && initial.at("second_floor").contains("x")) {
    const auto& r = initial.at("second_floor");
    limits[0]->setValue(r.at("x").at(0));
    limits[1]->setValue(r.at("x").at(1));
    limits[2]->setValue(r.at("y").at(0));
    limits[3]->setValue(r.at("y").at(1));
    range->setChecked(true);
  }
  rangeRow->setEnabled(range->isChecked());
  form->addRow(tr("Xの先頭・末尾 / Yの先頭・末尾"), rangeRow);
  connect(range, &QCheckBox::toggled, rangeRow, &QWidget::setEnabled);
  auto* apertures = new QTableWidget(settings);
  apertures->setObjectName(QStringLiteral("timberFloorOpenings"));
  apertures->setColumnCount(5);
  apertures->setHorizontalHeaderLabels({tr("階"), tr("X先頭"), tr("X末尾"), tr("Y先頭"), tr("Y末尾")});
  apertures->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  apertures->setMaximumHeight(140);
  // Lane mcpaudit2: what a row has besides the table's columns (a brace's section, the sill under it and the 耐力壁 it belongs to;
  // a sill's 耐力壁 ...) stays with it; of a row moved elsewhere only `movable` (it is no longer that wall's).
  const auto keepRow = [](QTableWidget* t, int r, const json& entry) { t->cellWidget(r, 0)->setProperty("sbrRow", QString::fromStdString(entry.dump())); };
  const auto keptRow = [](QTableWidget* t, int r, json now, const std::vector<std::string>& movable) {
    const json was = json::parse(t->cellWidget(r, 0)->property("sbrRow").toString().toStdString(), nullptr, false);
    if (!was.is_object()) return now;
    bool same = true;
    for (const auto& [key, value] : now.items())
      if (was.contains(key) ? was.at(key) != value : key != "storey") same = false;
    for (const auto& [key, value] : was.items())
      if (!now.contains(key) && (same || std::find(movable.begin(), movable.end(), key) != movable.end())) now[key] = value;
    return now;
  };
  auto addAperture = [&](const json& entry) {
    const int row = apertures->rowCount();
    apertures->insertRow(row);
    const int values[] = {entry.value("storey", 2), entry.at("x")[0], entry.at("x")[1], entry.at("y")[0],
                          entry.at("y")[1]};
    for (int c = 0; c < 5; ++c) {
      auto* spin = c == 0 ? new QSpinBox(apertures) : new GridIndexSpin(apertures, c <= 2 ? xNames : yNames);
      spin->setRange(c == 0 ? 1 : 0, c == 0 ? 2 : 40);
      spin->setValue(values[c]);
      apertures->setCellWidget(row, c, spin);
    }
    keepRow(apertures, row, entry);
  };
  for (const auto& entry : initial.value("floor_openings", json::array())) addAperture(entry);
  form->addRow(tr("階段・吹抜けの床開口（通り芯番号）"), apertures);
  auto* apertureButtons = new QWidget(settings);
  auto* apertureRow = new QHBoxLayout(apertureButtons);
  apertureRow->setContentsMargins(0, 0, 0, 0);
  auto* addHole = new QPushButton(tr("床開口を追加"), settings);
  auto* removeHole = new QPushButton(tr("選択した床開口を削除"), settings);
  apertureRow->addWidget(addHole);
  apertureRow->addWidget(removeHole);
  form->addRow(apertureButtons);
  connect(addHole, &QPushButton::clicked, &dialog,
          [&] { addAperture({{"storey", storeys->currentData().toInt()}, {"x", {0, 1}}, {"y", {0, 1}}}); });
  connect(removeHole, &QPushButton::clicked, &dialog, [&] { apertures->removeRow(apertures->currentRow()); });
  auto* apertureNotice =
      new QLabel(tr("開口内の床材・梁・根太を除き、周囲に受け梁の概略形を置きます。柱は自動削除しません。\n"
                    "階段・手すり、受け梁の断面・接合、仕上げ後の有効寸法は別途確認します。"),
                 settings);
  apertureNotice->setWordWrap(true);
  form->addRow(apertureNotice);
  // Lane framefix1: the hole over a stair ends at the stair (a 受け梁 there), or goes to the grid lines (inputs.stair_openings).
  const std::string stairHoles = initial.value("stair_openings", std::string("auto"));
  auto* stairEdge = new QCheckBox(tr("階段の上の開口を、階段の端までにする（升目の途中に受け梁）"), settings);
  stairEdge->setObjectName(QStringLiteral("timberStairEdge"));
  stairEdge->setChecked(stairHoles != "grid");
  stairEdge->setToolTip(tr("開口の升目が階段の端より 300 mm 以上広い時に、階段の端に受け梁を入れ、その先は床にします。階段を動かして作り直すと、\n"
                           "開口も付いて来ます。外すと、通り芯の升目まで開けます。階段の升目と違う大きさで入れた開口は、入れたままです。"));
  form->addRow(stairEdge);
  // Interior sills under bearing walls (grid runs), so a foundation plan can follow them.
  auto* innerSills = new QTableWidget(settings);
  innerSills->setObjectName(QStringLiteral("timberInteriorSills"));
  innerSills->setColumnCount(4);
  innerSills->setHorizontalHeaderLabels({tr("始点X"), tr("始点Y"), tr("終点X"), tr("終点Y")});
  innerSills->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  innerSills->setMaximumHeight(140);
  auto addInnerSill = [&](const json& entry) {
    const int row = innerSills->rowCount();
    innerSills->insertRow(row);
    const int values[] = {entry.at("from")[0], entry.at("from")[1], entry.at("to")[0], entry.at("to")[1]};
    for (int c = 0; c < 4; ++c) {
      auto* spin = new GridIndexSpin(innerSills, c % 2 == 0 ? xNames : yNames);
      spin->setRange(0, 40);
      spin->setValue(values[c]);
      innerSills->setCellWidget(row, c, spin);
    }
    keepRow(innerSills, row, entry);
  };
  for (const auto& entry : initial.value("interior_sills", json::array())) addInnerSill(entry);
  form->addRow(tr("内部の土台（通り芯番号の区間）"), innerSills);
  auto* innerButtons = new QWidget(settings);
  auto* innerRow = new QHBoxLayout(innerButtons);
  innerRow->setContentsMargins(0, 0, 0, 0);
  auto* addInner = new QPushButton(tr("内部の土台を追加"), settings);
  addInner->setObjectName(QStringLiteral("timberAddInteriorSill"));
  auto* removeInner = new QPushButton(tr("選択した内部の土台を削除"), settings);
  innerRow->addWidget(addInner);
  innerRow->addWidget(removeInner);
  form->addRow(innerButtons);
  connect(addInner, &QPushButton::clicked, &dialog, [&] { addInnerSill({{"from", {0, 1}}, {"to", {1, 1}}}); });
  connect(removeInner, &QPushButton::clicked, &dialog, [&] { innerSills->removeRow(innerSills->currentRow()); });
  // Lane gridframe (例題H の抜け 5): the braces (筋かい), as grid runs - the same input the AI gives (inputs.braces). A
  // run over two grid bays or more (1,365, 1,820) is one bay: no column is made between its ends in that storey.
  auto* braceTable = new QTableWidget(settings);
  braceTable->setObjectName(QStringLiteral("timberBraces"));
  braceTable->setColumnCount(5);
  braceTable->setHorizontalHeaderLabels({tr("階"), tr("始点X"), tr("始点Y"), tr("終点X"), tr("終点Y")});
  braceTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  braceTable->setMaximumHeight(160);
  braceTable->setToolTip(tr("筋かいを通り芯番号の区間で入れます（始点＝下の端、終点＝上の端）。通り芯 2 区間以上にまたがる筋かい"
                            "（1,365・1,820 など）は 1 つの柱間として扱い、その途中の通り芯には柱を立てず、間柱にします。"));
  auto addBrace = [&](const json& entry) {
    if (!entry.is_object() || !entry.contains("from") || !entry.contains("to") || !entry.at("from").is_array() ||
        !entry.at("to").is_array() || entry.at("from").size() != 2 || entry.at("to").size() != 2)
      return;
    const int row = braceTable->rowCount();
    braceTable->insertRow(row);
    const int values[] = {entry.value("storey", 1), entry.at("from")[0], entry.at("from")[1], entry.at("to")[0], entry.at("to")[1]};
    for (int c = 0; c < 5; ++c) {
      auto* spin = c == 0 ? new QSpinBox(braceTable) : new GridIndexSpin(braceTable, c % 2 == 1 ? xNames : yNames);
      spin->setRange(c == 0 ? 1 : 0, c == 0 ? 2 : 40);
      spin->setValue(values[c]);
      braceTable->setCellWidget(row, c, spin);
    }
    keepRow(braceTable, row, entry);
  };
  const bool hadBraces = initial.contains("braces") && initial.at("braces").is_array();
  for (const auto& entry : initial.value("braces", json::array())) addBrace(entry);
  form->addRow(tr("筋かい（通り芯の区間）"), braceTable);
  auto* braceButtons = new QWidget(settings);
  auto* braceRow = new QHBoxLayout(braceButtons);
  braceRow->setContentsMargins(0, 0, 0, 0);
  auto* addBraceButton = new QPushButton(tr("筋かいを追加"), settings);
  addBraceButton->setObjectName(QStringLiteral("timberAddBrace"));
  auto* removeBraceButton = new QPushButton(tr("選択した筋かいを削除"), settings);
  removeBraceButton->setObjectName(QStringLiteral("timberRemoveBrace"));
  braceRow->addWidget(addBraceButton);
  braceRow->addWidget(removeBraceButton);
  form->addRow(braceButtons);
  connect(addBraceButton, &QPushButton::clicked, &dialog, [&] { addBrace({{"storey", 1}, {"from", {0, 0}}, {"to", {1, 0}}}); });
  connect(removeBraceButton, &QPushButton::clicked, &dialog, [&] { braceTable->removeRow(braceTable->currentRow()); });
  // Lane gridframe: grid lines that carry no column of their own (a 半間 line drawn for one wall).
  auto* secondary = new QLineEdit(settings);
  secondary->setObjectName(QStringLiteral("timberSecondaryAxes"));
  {
    QStringList names;
    const json given = initial.value("secondary_axes", json::object());
    const auto* g = grid.empty() ? nullptr : modeler_.gridSpec(grid);
    for (const char* family : {"x", "y"})
      for (const auto& item : given.is_object() ? given.value(family, json::array()) : json::array()) {
        if (item.is_string()) names << QString::fromStdString(item.get<std::string>());
        else if (item.is_number_integer() && g) {
          const auto& axes = family[0] == 'x' ? g->x : g->y;
          const int n = item.get<int>();
          if (n >= 0 && n < static_cast<int>(axes.size())) names << QString::fromStdString(axes[static_cast<std::size_t>(n)].name);
        }
      }
    secondary->setText(names.join(QStringLiteral(", ")));
  }
  secondary->setPlaceholderText(tr("例：X3.5, Y10.5"));
  secondary->setToolTip(tr("半間など、1 枚の壁のために足した通り芯の名前を、カンマで区切って入れます。その通りが外周を横切る所には、"
                           "柱を自動で立てません（筋かいの端・「足す柱」・通し柱の指定・隅には立てます）。通り芯を使う時だけ効きます。"));
  form->addRow(tr("柱を自動で立てない通り芯"), secondary);
  auto* underBraces = new QCheckBox(tr("1階の内部の筋かい壁の下にも土台を入れる"), settings);
  underBraces->setObjectName(QStringLiteral("timberSillsUnderBraces"));
  underBraces->setChecked(initial.value("sills_under_braces", true));  // lane persona1a (K-03): on by default
  form->addRow(underBraces);
  // Lane outerface1: the 横架材 of the outline: their middles on the grid line, or their outer faces at the columns'.
  auto* outerBeams = new QComboBox(settings);
  outerBeams->setObjectName(QStringLiteral("timberOuterBeams"));
  outerBeams->addItem(tr("芯を柱の芯にそろえる"), QStringLiteral("centre"));
  outerBeams->addItem(tr("外の面を柱の外の面にそろえる"), QStringLiteral("column_face"));
  outerBeams->setToolTip(tr("外周の土台・胴差・桁の位置です。横架材が柱より太い時（柱 105・横架材 120）、芯をそろえると横架材が 7.5 mm 外へ出て、\n"
                            "外に張る構造用合板が柱から浮きます。外の面をそろえると、合板が柱・間柱・横架材の全部に付きます（室内側の段は 15 mm になります）。\n"
                            "隅の太い通し柱（120）も、外の面がそろう所へ寄ります。新しく作る架構は「外の面」が初めの値です。前に作った架構は、ここを変えるまで動きません。通り芯・ほかの柱・基礎・アンカーボルトは動きません。今ある架構は、ここを変えて作り直します（手で直した材は残します）。"));
  outerBeams->setCurrentIndex(std::max(0, outerBeams->findData(QString::fromStdString(
      initial.contains("outer_beams") && initial.at("outer_beams").is_string() ? initial.at("outer_beams").get<std::string>() : std::string(frame.empty() ? construction::kOuterBeamsDefault : construction::kOuterBeamsUnsaid)))));
  form->addRow(tr("外周の横架材"), outerBeams);
  // Lane subfloor1: the joist at a wall along the joists.
  auto* edgeJoists = new QComboBox(settings);
  edgeJoists->setObjectName(QStringLiteral("timberEdgeJoists"));
  edgeJoists->addItem(tr("壁の芯に置く"), QStringLiteral("on_line"));
  edgeJoists->addItem(tr("際根太にして、合板の端を受ける"), QStringLiteral("beside_wall"));
  edgeJoists->setToolTip(tr("根太で作る 1 階の床の、根太と平行な壁ぎわの納まりです。床下地合板は土台の面で止まるので、根太を壁の芯に置くと合板の端の下に何もありません。\n"
                            "際根太にすると、根太を土台の室内側の面に寄せ、合板の端を載せます（内部の壁では両側に 1 本ずつ）。下げた床では、梁・大引の間に受け材を入れます。\n"
                            "新しく作る架構は「際根太」が初めの値です。前に作った架構は、ここを変えて作り直すまで動きません。根太レスの床は、もとから合板が土台・胴差の芯まで載っています。"));
  edgeJoists->setCurrentIndex(std::max(0, edgeJoists->findData(QString::fromStdString(
      initial.contains("edge_joists") && initial.at("edge_joists").is_string() ? initial.at("edge_joists").get<std::string>() : std::string(frame.empty() ? construction::kEdgeJoistsDefault : construction::kEdgeJoistsUnsaid)))));
  form->addRow(tr("壁ぎわの根太"), edgeJoists);
  // Lane frameends1: the 桁 out to the verge, and the beam over an opening.
  auto* vergeBeams = new QComboBox(settings);
  vergeBeams->setObjectName(QStringLiteral("timberVergeBeams"));
  vergeBeams->addItem(tr("角の柱の上で分ける"), QStringLiteral("split"));
  vergeBeams->addItem(tr("壁の桁を 1 本で通す"), QStringLiteral("through"));
  vergeBeams->setToolTip(tr("登り梁の屋根で、けらばの下へ持ち出す桁の作り方です。角の柱の上で分けると、持ち出した側の材を後ろで押さえる物がありません。\n"
                            "1 本で通すと、壁の桁がそのままけらばまで出ます。桁・母屋・棟木の継手も、持ち出しのすぐ内側の柱間を避けます。\n"
                            "新しく作る架構は「1 本で通す」が初めの値です。前に作った架構は、ここを変えて作り直すまで動きません。通せない所は「要確認」と出します。"));
  vergeBeams->setCurrentIndex(std::max(0, vergeBeams->findData(QString::fromStdString(
      initial.contains("verge_beams") && initial.at("verge_beams").is_string() ? initial.at("verge_beams").get<std::string>() : std::string(frame.empty() ? construction::kVergeBeamsDefault : construction::kVergeBeamsUnsaid)))));
  form->addRow(tr("けらばの桁"), vergeBeams);
  auto* openingBeams = new QComboBox(settings);
  openingBeams->setObjectName(QStringLiteral("timberOpeningBeams"));
  openingBeams->addItem(tr("床梁の下に受け梁を置く"), QStringLiteral("under"));
  openingBeams->addItem(tr("床梁と同じ高さの 1 本で受ける"), QStringLiteral("one"));
  openingBeams->setToolTip(tr("1 階の戸・窓の上を床梁が横切り、下に柱を立てられない所の受け方です。下に受け梁を置くと、壁の線の床梁と上下 2 本になります。\n"
                              "1 本で受けると、開口の両脇の柱の間に床梁と同じ高さの梁を渡し、横切る床梁をその横に掛けます（床梁はそこで分かれます）。\n"
                              "新しく作る架構は「1 本」が初めの値です。前に作った架構は、ここを変えて作り直すまで動きません。1 本にできない所は、理由を「要確認」で出します。"));
  openingBeams->setCurrentIndex(std::max(0, openingBeams->findData(QString::fromStdString(
      initial.contains("opening_beams") && initial.at("opening_beams").is_string() ? initial.at("opening_beams").get<std::string>() : std::string(frame.empty() ? construction::kOpeningBeamsDefault : construction::kOpeningBeamsUnsaid)))));
  form->addRow(tr("開口の上の床梁"), openingBeams);
  // docs/366 (U3): the stock the sills (and beams) are cut from, and how far past a column a sill's joint goes
  // (docs/362: no column stands on a joint; the bolts follow the MLIT manual 図3-41).
  auto* stock = new QComboBox(settings);
  stock->setObjectName(QStringLiteral("timberStockLength"));
  for (const int mm : {3000, 4000, 6000}) stock->addItem(tr("%1 mm").arg(mm), mm);
  const int stockGiven = static_cast<int>(initial.value("stock_length", 4000.0));
  if (stock->findData(stockGiven) < 0) stock->addItem(tr("%1 mm").arg(stockGiven), stockGiven);
  stock->setCurrentIndex(stock->findData(stockGiven));
  form->addRow(tr("定尺（材の長さ）"), stock);
  auto* jointOffset = new QSpinBox(settings);
  jointOffset->setObjectName(QStringLiteral("timberSillJointOffset"));
  jointOffset->setRange(0, 600);
  jointOffset->setSingleStep(10);
  jointOffset->setSuffix(tr(" mm"));
  jointOffset->setValue(static_cast<int>(initial.value("sill_joint_offset_mm", 150.0)));
  jointOffset->setToolTip(tr("土台の継手を、柱の芯からどれだけ先に置くか。柱が継手の上に乗らないようにします。"));
  form->addRow(tr("土台の継手（柱の芯から）"), jointOffset);
  // Lane struct3 (A1-15): where the beams are joined, and what holds up a long floor / roof beam that has no place to
  // be joined within the stock (木造住宅工事仕様書 5.9.5・5.6.2: past a column or 受け材). The joint marks show on
  // the 継手 layer; these change them on regeneration.
  auto* beamOffset = new QSpinBox(settings);
  beamOffset->setObjectName(QStringLiteral("timberBeamJointOffset"));
  beamOffset->setRange(0, 600);
  beamOffset->setSingleStep(10);
  beamOffset->setSuffix(tr(" mm"));
  beamOffset->setValue(static_cast<int>(initial.value("beam_joint_offset_mm", 150.0)));
  beamOffset->setToolTip(tr("大引・床梁・小屋梁・胴差・桁などの継手を、下の柱・束・受け材の芯からどれだけ先に置くか"
                            "（木造住宅工事仕様書 5.9.1・5.9.5 の 150 mm 内外）。"));
  form->addRow(tr("梁の継手（支えの芯から）"), beamOffset);
  auto* beamSupports = new QCheckBox(tr("定尺の中に継ぐ所が無い床梁・小屋梁の下に、柱（開口の上は受け梁）を足す"), settings);
  beamSupports->setObjectName(QStringLiteral("timberBeamSupports"));
  beamSupports->setChecked(initial.value("beam_supports", std::string("auto")) != "none");
  beamSupports->setToolTip(tr("1階の柱は土台の上、2階の柱は下で支えられた床梁の上だけに立てます。足した物は結果の一覧と"
                              "部材の属性 beam_support に出ます。外すと、継手は定尺の所に置いて警告します。"));
  form->addRow(beamSupports);
  // Lane opening-columns (A1-11, docs/406 §2 案 A): a column each side of a wide opening, chosen here (the default:
  // not added). The same input as the AI's (opening_side_columns).
  auto* sideColumns = new QCheckBox(tr("幅がモジュール（910）を超える開口の両側に、柱を足す"), settings);
  sideColumns->setObjectName(QStringLiteral("timberOpeningSideColumns"));
  sideColumns->setChecked(initial.value("opening_side_columns", std::string("none")) == "auto");
  sideColumns->setToolTip(tr("架構を開口つきで作り直す時（開口のある壁）に効きます。柱は開口の端のすぐ外の、455 の刻みの所に"
                             "立てます。1階は土台の上、2階は下で支えられた床梁の上だけ。足した柱は結果の一覧と部材の属性 "
                             "opening_side に出ます。開口の位置を通り芯に揃える案は、ステータスに出します（開口は動かしません）。"));
  form->addRow(sideColumns);
  auto* columns = new QTableWidget(settings);
  columns->setObjectName(QStringLiteral("timberColumns"));
  columns->setColumnCount(2);
  columns->setHorizontalHeaderLabels({tr("X"), tr("Y")});
  columns->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  columns->setMaximumHeight(140);
  auto addColumn = [&](const json& point) {
    const int row = columns->rowCount();
    columns->insertRow(row);
    for (int c = 0; c < 2; ++c) {
      auto* spin = new GridIndexSpin(columns, c == 0 ? xNames : yNames);
      spin->setRange(0, 40);
      spin->setValue(point.is_array() && point.size() == 2 && point[c].is_number_integer() ? point[c].get<int>() : 0);
      columns->setCellWidget(row, c, spin);
    }
  };
  // Lane gridframe: the columns given for one storey only ({at, storey}: the AI's input) are not in this table; they
  // are kept as they are when the frame is made again from here.
  json storeyColumns = json::array();
  for (const auto& point : initial.value("columns", json::array())) {
    if (point.is_object()) storeyColumns.push_back(point);
    else addColumn(point);
  }
  form->addRow(tr("足す柱（通り芯番号の交点）"), columns);
  auto* columnButtons = new QWidget(settings);
  auto* columnRow = new QHBoxLayout(columnButtons);
  columnRow->setContentsMargins(0, 0, 0, 0);
  auto* addPost = new QPushButton(tr("柱を追加"), settings);
  addPost->setObjectName(QStringLiteral("timberAddColumn"));
  auto* removePost = new QPushButton(tr("選択した柱を削除"), settings);
  columnRow->addWidget(addPost);
  columnRow->addWidget(removePost);
  form->addRow(columnButtons);
  connect(addPost, &QPushButton::clicked, &dialog, [&] { addColumn(json::array({1, 1})); });
  connect(removePost, &QPushButton::clicked, &dialog, [&] { columns->removeRow(columns->currentRow()); });
  auto* innerNotice =
      new QLabel(tr("内部の耐力壁の下に土台を置くと、基礎計画（布基礎・べた基礎）がその下にも立上りを作ります。\n"
                    "同じ通りの大引はその区間を外し、土台が床を受けます。外周には既に土台があるので指定できません。"),
                 settings);
  innerNotice->setWordWrap(true);
  form->addRow(innerNotice);
  auto update = [&] {
    const bool gridMode = useGrid->isChecked(), regen = replacing->isChecked();
    remakeFoundations->setEnabled(regen);  // docs/lanes/smallfix4.md
    x->setEnabled(!gridMode);
    y->setEnabled(!gridMode);
    module->setEnabled(!gridMode);
    height->setEnabled(!regen);
    eave->setEnabled(!regen);
    moveLevels->setEnabled(regen && gapNow.has_value());  // lane smallfix10
    second->setEnabled(storeys->currentData().toInt() == 2);
    range->setEnabled(storeys->currentData().toInt() == 2);
    const bool twoStoreys = storeys->currentData().toInt() == 2,
               points = through->currentData().toString() == QStringLiteral("points");
    through->setEnabled(twoStoreys);
    throughPoints->setEnabled(twoStoreys && points);
    throughButtons->setEnabled(twoStoreys && points);
  };
  connect(useGrid, &QCheckBox::toggled, &dialog, [&] { update(); });
  connect(replacing, &QCheckBox::toggled, &dialog, [&] { update(); });
  connect(storeys, &QComboBox::currentIndexChanged, &dialog, [&] { update(); });
  connect(through, &QComboBox::currentIndexChanged, &dialog, [&] { update(); });
  update();
  auto* note = new QLabel(
      tr("作り直すときの高さは現在のレベルを使います。高さは「レベル（GL・FL）を編集」で変更できます。"));
  note->setWordWrap(true);
  layout->addWidget(note);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel);
  auto* preview = buttons->addButton(tr("プレビュー"), QDialogButtonBox::AcceptRole);
  preview->setObjectName(QStringLiteral("timberPreview"));
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  layout->addWidget(buttons);
  laps("rest of the widgets");
  // docs/lanes/uxreview1.md: as wide as its settings (the right edge was cut and scrolled sideways), within the screen.
  dialog.resize(std::min(std::max(680, settings->sizeHint().width() + 60), screen()->availableGeometry().width() - 40), 820);
  if (!field.isEmpty())  // lane blankwalk1: opened for one field: there at once
    QTimer::singleShot(0, &dialog, [&dialog, scroll, field] {
      if (auto* at = dialog.findChild<QWidget*>(field)) scroll->ensureWidgetVisible(at, 0, 200), at->setFocus();
    });
  if (dialog.exec() != QDialog::Accepted) return;
  json inputs = {{"storeys", storeys->currentData().toInt()},
                 {"roof", roof->currentData().toString().toStdString()},
                 {"ridge_axis", axis->currentData().toString().toStdString()},
                 {"roof_pitch", slope->value()},
                 {"eave_projection", over->value()},
                 {"gable_projection", gable->value()},
                 {"first_floor_system", first->currentData().toString().toStdString()},
                 {"second_floor_system", second->currentData().toString().toStdString()},
                 {"first_floor_board", !board->isEnabled() ? json(0.0)
                                       : board->currentData().toDouble() < 0 ? json() : json(board->currentData().toDouble())}};
  {  // lane ownerans1: the floor's build-up (null takes a former choice off when made again)
    const QString b = buildup->currentData().toString();
    inputs["floor_buildup"] = b == QStringLiteral("as_given") ? "as_given" : "standard";
    inputs["floor_type"] = b.startsWith(QStringLiteral("type:")) ? json(b.mid(5).toStdString()) : json();
  }
  if (useGrid->isChecked())
    inputs["grid"] = grid;
  else {
    inputs["x_bays"] = x->value();
    inputs["y_bays"] = y->value();
    inputs["module"] = module->value();
  }
  const auto selectedPost=floorPost->currentData().toString().toStdString();
  if(selectedPost!=initialPost || initial.value("sections",json::object()).contains("floor_post")) inputs["sections"]["floor_post"]=selectedPost;
  // Lane gridframe: written only when chosen away from what it was (an older frame's inputs stay as they were).
  const auto selectedSheathing=sheathing->currentData().toString().toStdString();
  if(selectedSheathing!=initialSheathing || initial.value("sections",json::object()).contains("floor_sheathing")) inputs["sections"]["floor_sheathing"]=selectedSheathing;
  for (const PostSize& p : posts)  // lane blankwalk1
    if (const auto to = p.box->currentData().toString().toStdString(); to != p.initial || initial.value("sections", json::object()).contains(p.role))
      inputs["sections"][p.role] = to;
  framing.write(inputs, replacing->isChecked());  // lane nobori1
  wave1.write(inputs, replacing->isChecked());     // lane gui2
  // Lane nobori2 (nobori1 の聞く事 5): a changed mark letter goes into the project's overrides with the frame.
  frameOverrides_.clear();
  if (const std::string letters = framing.markPrefix();
      !letters.empty() && letters != guide.at("roles").at("entries").at("sloped_beam").value("mark_prefix", std::string("G"))) {
    const auto& patches = modeler_.document().settings().constructionOverrides;
    const auto it = patches.find("timber");
    json patch = it == patches.end() ? json::object() : json::parse(it->second);
    if (!patch.contains("source"))
      patch["source"] = {{"name", "架構の画面（小屋組の形・符号の頭文字）"}, {"version", "1"}, {"date", QDate::currentDate().toString(Qt::ISODate).toStdString()}, {"url", "local"}};
    if (!patch.contains("normative")) patch["normative"] = "user";
    patch["roles"]["entries"]["sloped_beam"]["mark_prefix"] = letters;
    frameOverrides_ = patch.dump();
  }
  struct ClearOverrides {
    std::string& s;
    ~ClearOverrides() { s.clear(); }
  } clearOverrides{frameOverrides_};  // only this dialog's previews carry them
  frameMoveLevels_ = false;
  if (replacing->isChecked() && gapNow && std::abs(packing->value() - *gapNow) > 0.5) {  // lane smallfix10
    inputs["sill_packing"] = packing->value();
    frameMoveLevels_ = moveLevels->isChecked();
  }
  struct ClearMove {
    bool& b;
    ~ClearMove() { b = false; }
  } clearMove{frameMoveLevels_};
  if (!replacing->isChecked()) {
    inputs["storey_height"] = height->value();
    inputs["eave_height"] = eave->value();
    inputs["sill_packing"] = packing->value();  // lane frameinputs
  }
  if (range->isChecked() && storeys->currentData().toInt() == 2)
    inputs["second_floor"] = {{"x", {limits[0]->value(), limits[1]->value()}},
                              {"y", {limits[2]->value(), limits[3]->value()}}};
  else if (replacing->isChecked())
    inputs["second_floor"] = keptSecond.is_object() && storeys->currentData().toInt() == 2 ? keptSecond : json();
  // Lane lshape: the L as its outline through the grid's points, counter-clockwise from X先頭・Y先頭.
  const QString planShape = shape->currentData().toString();
  if (planShape == QStringLiteral("l")) {
    const auto* g = useGrid->isChecked() ? modeler_.gridSpec(grid) : nullptr;
    const int nx = g ? static_cast<int>(g->x.size()) - 1 : x->value(),
              ny = g ? static_cast<int>(g->y.size()) - 1 : y->value();
    const int a = notchX->value(), b = notchY->value();
    const QString c = notchCorner->currentData().toString();
    json outline;
    if (c == QStringLiteral("x1y1"))
      outline = {{0, 0}, {nx, 0}, {nx, ny - b}, {nx - a, ny - b}, {nx - a, ny}, {0, ny}};
    else if (c == QStringLiteral("x0y1"))
      outline = {{0, 0}, {nx, 0}, {nx, ny}, {a, ny}, {a, ny - b}, {0, ny - b}};
    else if (c == QStringLiteral("x1y0"))
      outline = {{0, 0}, {nx - a, 0}, {nx - a, b}, {nx, b}, {nx, ny}, {0, ny}};
    else
      outline = {{a, 0}, {nx, 0}, {nx, ny}, {0, ny}, {0, b}, {a, b}};
    inputs["first_floor"] = {{"outline", outline}};
  } else if (planShape == QStringLiteral("keep")) {
    inputs["first_floor"] = givenPlan;
  } else if (replacing->isChecked()) {
    inputs["first_floor"] = nullptr;
  }
  if (replacing->isChecked() &&
      (!initial.contains("roof_angle") || std::abs(slope->value() - initialPitch) > 1e-9))
    inputs["roof_angle"] = nullptr;
  inputs["floor_openings"] = json::array();
  for (int r = 0; r < apertures->rowCount(); ++r) {
    int v[5];
    for (int c = 0; c < 5; ++c) v[c] = qobject_cast<QSpinBox*>(apertures->cellWidget(r, c))->value();
    inputs["floor_openings"].push_back(keptRow(apertures, r, {{"storey", v[0]}, {"x", {v[1], v[2]}}, {"y", {v[3], v[4]}}}, {}));
  }
  inputs["interior_sills"] = json::array();
  for (int r = 0; r < innerSills->rowCount(); ++r) {
    int v[4];
    for (int c = 0; c < 4; ++c) v[c] = qobject_cast<QSpinBox*>(innerSills->cellWidget(r, c))->value();
    inputs["interior_sills"].push_back(keptRow(innerSills, r, {{"from", {v[0], v[1]}}, {"to", {v[2], v[3]}}}, {}));
  }
  inputs["sills_under_braces"] = underBraces->isChecked();
  inputs["outer_beams"] = outerBeams->currentData().toString().toStdString();  // lane outerface1
  inputs["edge_joists"] = edgeJoists->currentData().toString().toStdString();  // lane subfloor1
  inputs["verge_beams"] = vergeBeams->currentData().toString().toStdString();  // lane frameends1
  inputs["opening_beams"] = openingBeams->currentData().toString().toStdString();
  // Lane gridframe: the braces as the table has them (not written when there were none and none is given).
  if (hadBraces || braceTable->rowCount() > 0) {
    inputs["braces"] = json::array();
    for (const auto& entry : initial.value("braces", json::array()))  // lane mcpaudit2: one the table has no way to show stays
      if (!entry.is_object() || !entry.contains("from") || !entry.contains("to") || !entry.at("from").is_array() || !entry.at("to").is_array() ||
          entry.at("from").size() != 2 || entry.at("to").size() != 2)
        inputs["braces"].push_back(entry);
    for (int r = 0; r < braceTable->rowCount(); ++r) {
      int v[5];
      for (int c = 0; c < 5; ++c) v[c] = qobject_cast<QSpinBox*>(braceTable->cellWidget(r, c))->value();
      inputs["braces"].push_back(keptRow(braceTable, r, {{"storey", v[0]}, {"from", {v[1], v[2]}}, {"to", {v[3], v[4]}}}, {"section", "sill"}));
    }
  }
  {
    const auto* g = useGrid->isChecked() ? modeler_.gridSpec(grid) : nullptr;
    json axes = {{"x", json::array()}, {"y", json::array()}};
    QStringList unknown;
    for (const QString& part : secondary->text().split(QRegularExpression(QStringLiteral("[,、\\s]+")), Qt::SkipEmptyParts)) {
      const std::string name = part.trimmed().toStdString();
      bool found = false;
      if (g) {
        for (const auto& a : g->x) if (a.name == name) { axes["x"].push_back(name); found = true; }
        for (const auto& a : g->y) if (a.name == name) { axes["y"].push_back(name); found = true; }
      }
      if (!found) unknown << part.trimmed();
    }
    if (!unknown.isEmpty()) {
      reportError(tr("「柱を自動で立てない通り芯」の %1 は、この通り芯にありません（通り芯の名前をカンマで区切って入れます）。").arg(unknown.join(QStringLiteral("・"))));
      return;
    }
    if (!axes["x"].empty() || !axes["y"].empty()) inputs["secondary_axes"] = axes;
    else if (initial.contains("secondary_axes")) inputs["secondary_axes"] = nullptr;
  }
  inputs["stock_length"] = stock->currentData().toInt();          // docs/366
  inputs["sill_joint_offset_mm"] = jointOffset->value();
  inputs["beam_joint_offset_mm"] = beamOffset->value();  // lane struct3
  inputs["beam_supports"] = beamSupports->isChecked() ? "auto" : "none";
  if (stairEdge->isChecked() != (stairHoles != "grid")) inputs["stair_openings"] = stairEdge->isChecked() ? "auto" : "grid";  // lane framefix1
  inputs["opening_side_columns"] = sideColumns->isChecked() ? "auto" : "none";  // lane opening-columns
  {  // lane persona1a (F-12): the walls with openings now, with those the frame had
    json hosts = json::array();
    for (const auto& h : initial.value("opening_hosts", json::array()))
      if (h.is_string() && modeler_.document().find(h.get<std::string>())) hosts.push_back(h);  // a wall since erased: left out
    for (const auto& h : start.value("opening_hosts", json::array()))
      if (std::find(hosts.begin(), hosts.end(), h) == hosts.end()) hosts.push_back(h);
    if (!hosts.empty()) inputs["opening_hosts"] = hosts;
    if (!hosts.empty() && !initial.contains("omit_columns_in_openings")) inputs["omit_columns_in_openings"] = true;
  }
  // Lane frame-roof: auto is the default and is not written (on regeneration a given off is taken back to it).
  if (!overhangMembers->isChecked())  // lane posts (D-16)
    inputs["overhang_members"] = "off";
  else if (replacing->isChecked())
    inputs["overhang_members"] = nullptr;
  if (!roofFit->isChecked())
    inputs["roof_fit"] = "off";
  else if (replacing->isChecked())
    inputs["roof_fit"] = nullptr;
  inputs["columns"] = json::array();
  for (int r = 0; r < columns->rowCount(); ++r)
    inputs["columns"].push_back({qobject_cast<QSpinBox*>(columns->cellWidget(r, 0))->value(),
                                 qobject_cast<QSpinBox*>(columns->cellWidget(r, 1))->value()});
  for (const auto& kept : storeyColumns) inputs["columns"].push_back(kept);  // lane gridframe
  // Lane owner-small (A1-16): the default is not written (on regeneration a given value is taken back to it). Lane posts
  // (D-15): the default is key now; perimeter is written when chosen.
  {
    const QString mode = through->currentData().toString();
    if (storeys->currentData().toInt() != 2 || mode == QStringLiteral("key")) {
      if (replacing->isChecked()) inputs["through_columns"] = nullptr;
    } else if (mode == QStringLiteral("corners") || mode == QStringLiteral("perimeter")) {
      inputs["through_columns"] = mode.toStdString();
    } else {
      inputs["through_columns"] = json::array();
      for (int r = 0; r < throughPoints->rowCount(); ++r)
        inputs["through_columns"].push_back({qobject_cast<QSpinBox*>(throughPoints->cellWidget(r, 0))->value(),
                                             qobject_cast<QSpinBox*>(throughPoints->cellWidget(r, 1))->value()});
    }
  }
  const std::string replace = replacing->isChecked() ? frame : std::string();
  const std::vector<std::string> remake =  // docs/lanes/smallfix4.md
      replacing->isChecked() && remakeFoundations->isChecked() ? remakeIds : std::vector<std::string>();
  if (previewTimberFrame(inputs.dump(), replace, false, remake)) return;
  if (lastError_.contains(QStringLiteral("コンテナー"))) {
    const auto choice =
        QMessageBox::question(this, tr("架構全体が編集されています"),
                              tr("元の架構を保持し、入力した条件で別の架構をプレビューしますか？"),
                              QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);
    if (choice == QMessageBox::Yes && previewTimberFrame(inputs.dump())) return;
    return;
  }
  if (lastError_.contains(QStringLiteral("requires_decision"))) {
    const auto choice = QMessageBox::question(this, tr("手で編集した部材があります"),
                                              tr("手で編集・追加・削除した部材を保持して、残りを作り直します"
                                                 "か？\n保持した部材と同じ場所には新しい部材を重ねません。"),
                                              QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);
    if (choice == QMessageBox::Yes && previewTimberFrame(inputs.dump(), replace, true, remake)) return;
  }
  reportError(lastError_);
}

// Lane frameinputs (例題I 抜-2, docs/lanes/frameinputs.md): 梁ごとのせい. The pieces' own section is written into the
// frame's inputs (member_sections, by frame key) and the frame is previewed made again, so the size stays an input:
// every later regeneration makes them with it, and the posts under a beam follow its new underside.
void MainWindow::changeFrameMemberSections(const std::vector<doc::ObjectId>& pieces) {
  std::pair<doc::ObjectId, std::vector<std::string>> found;
  try {
    found = construction::frameMemberKeys(modeler_.document(), pieces);
  } catch (const std::exception& e) {
    reportError(QString::fromStdString(e.what()));
    return;
  }
  const auto& patches = modeler_.document().settings().constructionOverrides;
  const auto patch = patches.find("timber");
  const auto guide = json::parse(construction::guideData("timber", patch == patches.end() ? "{}" : patch->second));
  const doc::Object* first = modeler_.document().find(pieces.front());
  const std::string role = first->attributes.count("kind") ? first->attributes.at("kind") : std::string();
  const auto& roles = guide.at("roles").at("entries");
  const auto& sections = guide.at("sections").at("entries");
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("frameMemberSectionDialog"));
  dialog.setWindowTitle(tr("架構の部材の断面（作り直しても残す）"));
  auto* layout = new QVBoxLayout(&dialog);
  const QString roleName = roles.contains(role) ? QString::fromStdString(roles.at(role).value("name", role)) : QString::fromStdString(role);
  auto* intro = new DetailNote(tr("選んだ %1 本（%2 など）の断面を入れます。断面の安全性（たわみ・曲げ）は照査していません。").arg(static_cast<qulonglong>(pieces.size())).arg(roleName),
                             tr("断面は、架構の入力として持ちます。架構を作り直してもこの断面で作られ、下の柱・束・間柱は梁の下端まで伸び縮みします。"), &dialog);
  layout->addWidget(intro);
  auto* choice = new QComboBox(&dialog);
  choice->setObjectName(QStringLiteral("frameMemberSection"));
  const std::string fallback = roles.contains(role) ? roles.at(role).value("default_section", std::string()) : std::string();
  // Lane ownerans1: a 2 階床の小梁 (floor_beam_grade 小梁) has its own default (sections.floor_secondary_beam, else the
  // beams' width × 150), not the 床梁's.
  const bool secondary = role == "floor_beam" && first->attributes.count("floor_beam_grade") && first->attributes.at("floor_beam_grade") == "小梁";
  if (secondary)
    choice->addItem(tr("床小梁の既定に戻す（架構の入力 sections.floor_secondary_beam、無ければ梁の幅×150）"), QString());
  else
    choice->addItem(tr("役割の既定に戻す（%1）").arg(QString::fromStdString(sections.contains(fallback) ? sections.at(fallback).value("name", fallback) : fallback)), QString());
  std::vector<std::string> ids;
  if (roles.contains(role)) for (const auto& s : roles.at(role).at("sections")) ids.push_back(s.get<std::string>());
  for (const auto& [id, entry] : sections.items())  // the other timber sizes after the role's own
    if (entry.value("kind", std::string()) == "rectangle" && std::find(ids.begin(), ids.end(), id) == ids.end()) ids.push_back(id);
  for (const auto& id : ids)
    if (sections.contains(id) && sections.at(id).value("kind", std::string()) == "rectangle")
    {
      choice->addItem(QString::fromStdString(construction::sectionLabel(guide.at("sections"), id)), QString::fromStdString(id));
      if (sections.at(id).contains("note"))  // lane smallfix10: where the size comes from
        choice->setItemData(choice->count() - 1, QString::fromStdString(sections.at(id).at("note").get<std::string>()), Qt::ToolTipRole);
    }
  const auto current = first->attributes.find("section_override");
  if (current != first->attributes.end()) choice->setCurrentIndex(std::max(0, choice->findData(QString::fromStdString(current->second))));
  else if (secondary) choice->setCurrentIndex(0);
  else if (const int index = choice->findData(QString::fromStdString(fallback)); index > 0) choice->setCurrentIndex(index);
  auto* form = new QFormLayout;
  form->addRow(tr("断面（幅×せい mm）"), choice);
  layout->addLayout(form);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel);
  buttons->addButton(tr("プレビュー"), QDialogButtonBox::AcceptRole)->setObjectName(QStringLiteral("frameMemberSectionPreview"));
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  layout->addWidget(buttons);
  if (dialog.exec() != QDialog::Accepted) return;
  const QString picked = choice->currentData().toString();
  json chosen = json::object();
  for (const auto& key : found.second) chosen[key] = picked.isEmpty() ? json() : json(picked.toStdString());
  const json inputs = {{"member_sections", chosen}};
  if (previewTimberFrame(inputs.dump(), found.first)) return;
  if (lastError_.contains(QStringLiteral("requires_decision"))) {
    const auto again = QMessageBox::question(this, tr("手で編集した部材があります"),
                                             tr("手で編集・追加・削除した部材を保持して、残りを作り直しますか？"),
                                             QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);
    if (again == QMessageBox::Yes && previewTimberFrame(inputs.dump(), found.first, true)) return;
    if (again != QMessageBox::Yes) return;
  }
  reportError(lastError_);
}
}  // namespace sbr::app
