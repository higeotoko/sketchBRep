// docs/367 (U1): the inputs of the permit drawings that had no place on the screen (only the AI could give them):
// the structural timber's materials (使用構造材料一覧表), the interior materials' formaldehyde class (使用建築材料表),
// the ground survey (基礎・地盤説明書) and the structural specifications (構造詳細図（仕様）), on one dialog's tabs.
// Each tab changed is one undo step when OK is pressed. Only what the person writes: nothing is guessed.
#include <QCheckBox>
#include <QAbstractItemView>
#include <QCompleter>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QScrollArea>
#include <QTabWidget>
#include <QScreen>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <map>
#include <memory>
#include <set>

#include "NumberFields.h"  // lane persona1b (G-06)
#include "UndoStep.h"
#include "StatusGuide.h"  // lane uifix3: 「くわしく」
#include "MainWindow.h"
#include "Messages.h"
#include "TableColumns.h"  // docs/lanes/uifix.md
#include "sbr/ConstructionFoundation.h"
#include "sbr/ConstructionGuide.h"
#include "sbr/ConstructionWall.h"
#include "BeamHolesPage.h"
#include "WoodJointsPage.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/FireEnvelope.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/Loads.h"  // docs/lanes/loads.md
#include "sbr/doc/BeamCheck.h"  // docs/lanes/beamcheck.md
#include "sbr/doc/Schedules.h"

namespace sbr::app {
namespace {
QString q(const std::string& s) { return QString::fromStdString(s); }
std::string s(const QString& t) { return t.trimmed().toStdString(); }
std::string cell(QTableWidget* t, int row, int column) {
  if (auto* combo = qobject_cast<QComboBox*>(t->cellWidget(row, column)))
    return combo->currentData().isValid() ? combo->currentData().toString().toStdString() : s(combo->currentText());
  const auto* item = t->item(row, column);
  return item ? s(item->text()) : std::string();
}
// Lane blankwalk5: a list of some 200 rows, found by typing a part of the name (「べいまつ 甲種」's 「まつ」); what is no row goes back
// to the one chosen.
void makeSearchable(QComboBox* combo) {
  combo->setEditable(true);
  combo->setInsertPolicy(QComboBox::NoInsert);
  if (auto* find = combo->completer()) {
    find->setCompletionMode(QCompleter::PopupCompletion);
    find->setFilterMode(Qt::MatchContains);
    find->setCaseSensitivity(Qt::CaseInsensitive);
    find->popup()->setMinimumWidth(520);
  }
  combo->setToolTip(QObject::tr("字の一部（例：まつ、E120、LVL）を打つと、当たる行だけが並びます"));
  QObject::connect(combo->lineEdit(), &QLineEdit::editingFinished, combo, [combo] {
    const int at = combo->findText(combo->currentText());
    if (at >= 0) combo->setCurrentIndex(at);
    else combo->setEditText(combo->itemText(combo->currentIndex()));
  });
}
}  // namespace

void MainWindow::showStructureInputsDialog(int tab, const QString& focus) {
  const doc::Document& document = modeler_.document();
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("structureInputsDialog"));
  dialog.setWindowTitle(tr("構造・材料の入力"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* tabs = new QTabWidget(&dialog);
  tabs->setObjectName(QStringLiteral("structureInputsTabs"));
  layout->addWidget(tabs);
  const auto note = [](const QString& text) {
    auto* label = new QLabel(text);
    label->setWordWrap(true);
    return label;
  };

  // 1. 使用構造材料: per member role (or 'default' for every role not given), the species and grade.
  std::vector<std::pair<std::string, QString>> roles{{"default", tr("（ほかの部材すべて）")}};
  {
    const auto guide = nlohmann::json::parse(construction::guideData("timber"), nullptr, false);
    if (guide.is_object() && guide.contains("roles") && guide["roles"].contains("entries"))
      for (const char* role : {"sill", "floor_girder", "floor_post", "joist", "floor_sheathing", "through_column", "column",
                               "stud", "rim_beam", "floor_beam", "eave_beam", "roof_beam", "sloped_beam", "eave_arm", "verge_arm", "blocking", "horizontal_brace", "brace",
                               "roof_post", "purlin", "ridge", "rafter", "hip_rafter", "valley_rafter", "lintel", "window_sill"})  // (鼻隠し・野地板: no structural timber, lane roofux1fix)
        if (guide["roles"]["entries"].contains(role))
          roles.push_back({role, q(guide["roles"]["entries"][role].value("name", std::string(role)))});
  }
  auto* materials = new QTableWidget(0, 6);
  materials->setObjectName(QStringLiteral("structuralMaterialsTable"));
  // docs/373 (A1-6): the moisture content and the decay / termite treatment after the source.
  materials->setHorizontalHeaderLabels({tr("部材"), tr("材料（樹種等）"), tr("等級・規格"), tr("資料"), tr("含水率"), tr("防腐・防蟻")});
  materials->horizontalHeader()->setStretchLastSection(true);
  const auto addMaterial = [&](const doc::Modeler::StructuralMaterial& m) {
    const int row = materials->rowCount();
    materials->insertRow(row);
    auto* role = new QComboBox;
    for (const auto& [key, name] : roles) role->addItem(name, q(key));
    // Lane roofux1fix: a role this list has not (given by the AI) stays itself: it read 「ほかの部材すべて」 and was kept so.
    if (!m.role.empty() && role->findData(q(m.role)) < 0) role->addItem(q(m.role), q(m.role));
    if (const int at = role->findData(q(m.role)); at >= 0) role->setCurrentIndex(at);
    materials->setCellWidget(row, 0, role);
    materials->setItem(row, 1, new QTableWidgetItem(q(m.material)));
    materials->setItem(row, 2, new QTableWidgetItem(q(m.grade)));
    materials->setItem(row, 3, new QTableWidgetItem(q(m.source)));
    materials->setItem(row, 4, new QTableWidgetItem(q(m.moisture)));
    materials->setItem(row, 5, new QTableWidgetItem(q(m.treatment)));
  };
  for (const auto& m : doc::Modeler::structuralMaterialsOf(document)) addMaterial(m);
  // Lane blankwalk5: an empty table said nothing of what goes in it. The roles the model has get their rows (a row left empty is
  // left out at OK), under 「ほかの部材すべて」, whose one row may be enough.
  std::set<std::string> rolesInModel;
  for (const doc::Object& o : document.objects())
    if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && o.attributes.count("frame_key")) rolesInModel.insert(kind->second);
  const auto rolesInTable = [materials] {
    std::set<std::string> in;
    for (int r = 0; r < materials->rowCount(); ++r)
      if (const auto* role = qobject_cast<const QComboBox*>(materials->cellWidget(r, 0))) in.insert(role->currentData().toString().toStdString());
    return in;
  };
  const auto addModelRoles = [&, rolesInTable] {
    const auto in = rolesInTable();
    int added = 0;
    if (in.empty()) addMaterial({"default", "", "", ""});
    for (const auto& [key, name] : roles)
      if (key != "default" && rolesInModel.count(key) && !in.count(key)) addMaterial({key, "", "", ""}), ++added;
    return added;
  };
  const bool materialsEmpty = materials->rowCount() == 0;
  if (materialsEmpty && !rolesInModel.empty()) addModelRoles();
  {
    auto* page = new QWidget;
    auto* box = new QVBoxLayout(page);
    box->addWidget(note(tr("部材ごとの樹種・等級・規格・含水率・防腐防蟻（使用構造材料一覧表）。分からない物は入れません。"
                            "\nモデルにある部材の行を並べてあります。全部が同じ材なら「（ほかの部材すべて）」の 1 行だけで足ります。空の行は無い物として扱います。")));
    box->addWidget(materials, 1);
    auto* add = new QPushButton(tr("行を足す"));
    add->setObjectName(QStringLiteral("structuralMaterialsAdd"));
    auto* remove = new QPushButton(tr("選んだ行を消す"));
    QObject::connect(add, &QPushButton::clicked, &dialog, [&, rolesInTable] {
      // Lane blankwalk5: a role that has no row yet, the model's first (each new row was 「ほかの部材すべて」, refused as given twice).
      const auto in = rolesInTable();
      std::string next = in.count("default") ? std::string() : std::string("default");
      for (const auto& [key, name] : roles)
        if (next.empty() && !in.count(key) && rolesInModel.count(key)) next = key;
      for (const auto& [key, name] : roles)
        if (next.empty() && !in.count(key)) next = key;
      addMaterial({next.empty() ? std::string("default") : next, "", "", ""});
      materials->setCurrentCell(materials->rowCount() - 1, 1);
    });
    QObject::connect(remove, &QPushButton::clicked, &dialog, [&] { materials->removeRow(materials->currentRow()); });
    auto* row = new QHBoxLayout;
    row->addWidget(add);
    row->addWidget(remove);
    row->addStretch();
    box->addLayout(row);
    tabs->addTab(page, tr("使用構造材料"));
  }

  // 2. 内装材の区分: one row per finish written on the rooms (and per one given before), its class and mark.
  // docs/lanes/fire.md (A7-1): and its fire class (不燃・準不燃・難燃), the last column.
  auto* interior = new QTableWidget(0, 5);
  interior->setObjectName(QStringLiteral("interiorMaterialsTable"));
  interior->setHorizontalHeaderLabels(
      {tr("仕上げの材料（室の仕上げのとおり）"), tr("ホルムアルデヒドの区分"), tr("表示"), tr("資料"), tr("防火の性能")});
  interior->horizontalHeader()->setStretchLastSection(true);
  {
    std::vector<std::string> names;
    std::set<std::string> seen;
    for (const auto& r : doc::roomSchedule(document).rows)
      for (const std::string* f : {&r.floor, &r.wall, &r.ceiling})
        if (!f->empty() && seen.insert(*f).second) names.push_back(*f);
    const auto given = doc::Modeler::interiorMaterialsOf(document);
    for (const auto& g : given)
      if (seen.insert(g.name).second) names.push_back(g.name);
    for (const std::string& name : names) {
      const doc::Modeler::InteriorMaterial* m = nullptr;
      for (const auto& g : given)
        if (g.name == name) m = &g;
      const int row = interior->rowCount();
      interior->insertRow(row);
      auto* nameItem = new QTableWidgetItem(q(name));
      nameItem->setFlags(nameItem->flags() & ~Qt::ItemIsEditable);
      interior->setItem(row, 0, nameItem);
      auto* cls = new QComboBox;
      cls->addItem(tr("未入力"), QString());
      cls->addItem(tr("規制対象外（F☆☆☆☆など）"), QStringLiteral("exempt"));
      cls->addItem(tr("第三種"), QStringLiteral("third"));
      cls->addItem(tr("第二種"), QStringLiteral("second"));
      cls->addItem(tr("第一種"), QStringLiteral("first"));
      if (m) cls->setCurrentIndex(std::max(0, cls->findData(q(m->cls))));
      interior->setCellWidget(row, 1, cls);
      interior->setItem(row, 2, new QTableWidgetItem(m ? q(m->mark) : QString()));
      interior->setItem(row, 3, new QTableWidgetItem(m ? q(m->source) : QString()));
      auto* fire = new QComboBox;
      fire->addItem(tr("未入力"), QString());
      fire->addItem(tr("不燃材料"), QStringLiteral("noncombustible"));
      fire->addItem(tr("準不燃材料"), QStringLiteral("quasi_noncombustible"));
      fire->addItem(tr("難燃材料"), QStringLiteral("fire_retardant"));
      fire->addItem(tr("難燃材料でない"), QStringLiteral("none"));
      fire->setToolTip(tr("告示（平成12年告示第1400号・1401号・1402号）か大臣認定（NM-・QM-・RM- の番号）で確かめた区分"));
      if (m) fire->setCurrentIndex(std::max(0, fire->findData(q(m->fire))));
      interior->setCellWidget(row, 4, fire);
    }
    auto* page = new QWidget;
    auto* box = new QVBoxLayout(page);
    box->addWidget(note(tr("室の仕上げに書いた材料ごとの、ホルムアルデヒド発散建築材料の区分（令20条の7）と防火の性能"
                           "（内装制限、令128条の5）。製品の表示・資料で確かめた物だけを入れます。")));
    box->addWidget(interior, 1);
    tabs->addTab(page, tr("内装材の区分"));
  }

  // 3. 基礎・地盤
  const doc::FoundationGround ground = doc::foundationGroundOf(document);
  auto* surveyMethod = new QLineEdit(q(ground.surveyMethod));
  surveyMethod->setObjectName(QStringLiteral("groundSurveyMethod"));
  auto* surveyDate = new QLineEdit(q(ground.surveyDate));
  auto* soil = new QLineEdit(q(ground.soil));
  auto* allowable = new QLineEdit(ground.allowableKNm2 ? QString::number(*ground.allowableKNm2) : QString());
  allowable->setObjectName(QStringLiteral("groundAllowable"));
  auto* basis = new QLineEdit(q(ground.basis));
  auto* improvement = new QLineEdit(q(ground.improvement));
  auto* frost = new QLineEdit(ground.frostDepthMm ? QString::number(*ground.frostDepthMm) : QString());
  auto* groundSource = new QLineEdit(q(ground.source));
  groundSource->setObjectName(QStringLiteral("groundSource"));
  groundSource->setPlaceholderText(tr("何か入れた時は必須（地盤調査報告書の名前など）"));
  // Lane ground1 (docs/lanes/ground1.md): the SWS report table pasted, qa from it, the 自沈 layers, the improvement.
  const nlohmann::json swsBefore = nlohmann::json::parse(ground.sws.empty() ? "{}" : ground.sws, nullptr, false);
  auto* swsText = new QPlainTextEdit;
  swsText->setObjectName(QStringLiteral("groundSwsText"));
  swsText->setPlaceholderText(tr("地盤調査報告書の表をここに貼り付けます（Excel・CSV・文字のまま）。\n例：\n深さ(m)\tWsw(kN)\t半回転数Na\t自沈\n0.25\t0.5\t0\t自沈\n0.50\t1.0\t12"));
  swsText->setFixedHeight(110);
  if (swsBefore.is_object() && swsBefore.contains("rows")) {
    QString t = QStringLiteral("深さ(mm)\tWsw(kN)\tNsw(半回転/m)\t半回転数Na\t自沈\n");
    for (const auto& r : swsBefore.at("rows")) {
      const auto cellOf = [&](const char* k) { return r.contains(k) && r.at(k).is_number() ? QString::number(r.at(k).get<double>(), 'g', 10) : QString(); };
      t += cellOf("depth_mm") + QLatin1Char('\t') + cellOf("wsw_kn") + QLatin1Char('\t') + cellOf("nsw") + QLatin1Char('\t') + cellOf("half_turns") + QLatin1Char('\t') +
           (r.value("sinks", false) ? QStringLiteral("自沈") : QString()) + QLatin1Char('\n');
    }
    swsText->setPlainText(t);
  }
  auto* swsBase = new QLineEdit(swsBefore.is_object() && swsBefore.contains("base_depth_mm") ? QString::number(swsBefore.at("base_depth_mm").get<double>(), 'g', 10) : QString());
  swsBase->setObjectName(QStringLiteral("groundSwsBase"));
  swsBase->setPlaceholderText(tr("基礎の底の GL からの深さ（mm）。qa は、ここから下方 2 m の読みで出します"));
  auto* swsStep = new QLineEdit(swsBefore.is_object() && swsBefore.contains("step_cm") ? QString::number(swsBefore.at("step_cm").get<double>(), 'g', 10) : QStringLiteral("25"));
  swsStep->setObjectName(QStringLiteral("groundSwsStep"));
  auto* swsResult = new QLabel;
  swsResult->setObjectName(QStringLiteral("groundSwsResult"));
  swsResult->setWordWrap(true);
  const auto swsRefresh = [swsText, swsBase, swsStep, swsResult, this] {
    nlohmann::json in = {{"text", swsText->toPlainText().toStdString()}};
    bool ok = false;
    const double base = swsBase->text().toDouble(&ok);
    if (ok) in["base_depth_mm"] = base;
    const double step = swsStep->text().toDouble(&ok);
    if (ok) in["step_cm"] = step;
    if (swsText->toPlainText().trimmed().isEmpty()) {
      swsResult->setText(tr("SWS の表は入っていません"));
      return;
    }
    std::string error;
    const std::string text = doc::normalizeSws(in.dump(), error);
    if (text.empty()) {
      swsResult->setText(tr("表を読めません：%1").arg(QString::fromStdString(error)));
      return;
    }
    doc::FoundationGround probe;
    probe.sws = text;
    const doc::SwsStudy study = doc::swsStudyOf(probe);
    QString out = QString::fromStdString(study.text) + QStringLiteral("\n") + QString::fromStdString(study.formula);
    if (study.sinkApplies > 0) out += tr("\n沈下の検討が要る自沈層が %1 か所あります（告示1113号 第2：基礎の底から 2 m 以内で 1 kN 以下、2 m を超え 5 m 以内で 500 N 以下）。下の欄に記録するまで 未判定です。").arg(study.sinkApplies);
    else if (study.sinkCount > 0) out += tr("\n自沈した層が %1 か所ありますが、告示1113号 第2 の荷重・深さには当たりません。").arg(study.sinkCount);
    swsResult->setText(out);
    (void)this;
  };
  QObject::connect(swsText, &QPlainTextEdit::textChanged, swsResult, swsRefresh);
  QObject::connect(swsBase, &QLineEdit::textChanged, swsResult, swsRefresh);
  QObject::connect(swsStep, &QLineEdit::textChanged, swsResult, swsRefresh);
  const nlohmann::json settleBefore = nlohmann::json::parse(ground.settlementReview.empty() ? "{}" : ground.settlementReview, nullptr, false);
  auto* settleText = new QLineEdit(settleBefore.is_object() ? q(settleBefore.value("text", std::string())) : QString());
  settleText->setObjectName(QStringLiteral("groundSettleText"));
  auto* settleSource = new QLineEdit(settleBefore.is_object() ? q(settleBefore.value("source", std::string())) : QString());
  settleSource->setObjectName(QStringLiteral("groundSettleSource"));
  const nlohmann::json impBefore = nlohmann::json::parse(ground.improvementDetail.empty() ? "{}" : ground.improvementDetail, nullptr, false);
  auto* impType = new QComboBox;
  impType->setObjectName(QStringLiteral("groundImprovementType"));
  impType->addItem(tr("（種類を選ばない）"), QString());
  for (const auto& [id, label] : {std::pair<const char*, const char*>{"surface", "表層改良"}, {"column", "柱状改良"}, {"small_steel_pile", "小口径鋼管杭"}, {"replacement", "置換"}})
    impType->addItem(QString::fromUtf8(label), QString::fromLatin1(id));
  impType->setCurrentIndex(std::max(0, impType->findData(impBefore.is_object() ? q(impBefore.value("type", std::string())) : QString())));
  std::vector<std::pair<const char*, QLineEdit*>> impDims;
  auto* impRow = new QWidget;
  auto* impLayout = new QHBoxLayout(impRow);
  impLayout->setContentsMargins(0, 0, 0, 0);
  for (const auto& [key, label] : {std::pair<const char*, const char*>{"diameter_mm", "径"}, {"length_mm", "長さ"}, {"thickness_mm", "厚さ"}, {"depth_mm", "深さ"}, {"spacing_mm", "間隔"}, {"count", "本数"}}) {
    auto* edit = new QLineEdit(impBefore.is_object() && impBefore.contains(key) ? QString::number(impBefore.at(key).get<double>(), 'g', 10) : QString());
    edit->setObjectName(QStringLiteral("groundImp_%1").arg(QString::fromLatin1(key)));
    edit->setPlaceholderText(QString::fromUtf8(label));
    edit->setMaximumWidth(80);
    impLayout->addWidget(edit);
    impDims.emplace_back(key, edit);
  }
  auto* impDesign = new QLineEdit(impBefore.is_object() ? q(impBefore.value("design", std::string())) : QString());
  impDesign->setObjectName(QStringLiteral("groundImprovementDesign"));
  impDesign->setPlaceholderText(tr("改良設計書の名前（設計の中身は判定しません）"));
  {
    auto* page = new QWidget;
    auto* form = new QFormLayout(page);
    form->addRow(note(tr("地盤調査の結果（基礎・地盤説明書）。調査の報告書のとおりに入れます。")));
    form->addRow(tr("調査の方法"), surveyMethod);
    form->addRow(tr("調査の日"), surveyDate);
    form->addRow(tr("土質・地盤の種類"), soil);
    form->addRow(tr("長期許容応力度（kN/m²）"), allowable);
    form->addRow(tr("その求め方"), basis);
    form->addRow(tr("地盤改良（なし／方法）"), improvement);
    form->addRow(tr("改良の種類と寸法（任意）"), impType);
    form->addRow(QString(), impRow);
    form->addRow(tr("改良設計書"), impDesign);
    form->addRow(tr("凍結深度（mm）"), frost);
    form->addRow(tr("資料（報告書）"), groundSource);
    form->addRow(note(tr("SWS（スクリューウエイト貫入試験）の表：報告書の表を貼ると、告示1113号 第2 の式で qa を出します。上の長期許容応力度が空で、地盤改良が無い時は、この値を使います。")));
    form->addRow(tr("SWS の表（貼り付け）"), swsText);
    form->addRow(tr("基礎の底の深さ（mm）"), swsBase);
    form->addRow(tr("1 回の読みの長さ（cm）"), swsStep);
    form->addRow(tr("読み取り結果"), swsResult);
    form->addRow(tr("沈下の検討（自沈層があるとき）"), settleText);
    form->addRow(tr("その出どころ"), settleSource);
    tabs->addTab(page, tr("基礎・地盤"));
  }

  // 4. 構造の仕様
  const doc::StructuralSpecs specs = doc::structuralSpecsOf(document);
  auto* roofing = new QLineEdit(q(specs.roofing));
  roofing->setObjectName(QStringLiteral("specRoofing"));
  auto* frameMethod = new QLineEdit(q(specs.frameMethod));
  frameMethod->setObjectName(QStringLiteral("specFrameMethod"));
  auto* joints = new QLineEdit(q(specs.joints));
  joints->setObjectName(QStringLiteral("specJoints"));
  auto* wallBase = new QLineEdit(q(specs.wallBase));
  wallBase->setObjectName(QStringLiteral("specWallBase"));
  auto* decay = new QLineEdit(q(specs.decay));
  decay->setObjectName(QStringLiteral("specDecay"));
  auto* specSource = new QLineEdit(q(specs.source));
  specSource->setObjectName(QStringLiteral("specSource"));
  specSource->setPlaceholderText(tr("何か入れた時は必須（仕様書・設計図書の名前など）"));
  // docs/397 (A7-2, 令22条): the outer walls' underfloor ventilation.
  auto* vent = new QComboBox;
  vent->setObjectName(QStringLiteral("specUnderfloorVent"));
  vent->addItem(tr("未入力"), QString());
  vent->addItem(tr("換気孔"), QStringLiteral("vents"));
  vent->addItem(tr("基礎パッキン"), QStringLiteral("packing"));
  vent->addItem(tr("気密パッキン（基礎断熱）"), QStringLiteral("airtight"));  // lane sheetnotes
  vent->setCurrentIndex(std::max(0, vent->findData(q(specs.underfloorVent))));
  // Lane sheetnotes (docs/lanes/sheetnotes.md): the 接合金物の一覧's rafter ties and the 仕様表's plumbing rows.
  auto* rafterTie = new QLineEdit(q(specs.rafterTie));
  rafterTie->setObjectName(QStringLiteral("specRafterTie"));
  rafterTie->setPlaceholderText(tr("例：ひねり金物 ST-15（垂木ごと）"));
  // Lane structdraw: the 床伏図's note of the floor sheathing (its kind and thickness from the materials and the frame).
  auto* floorNailing = new QLineEdit(q(specs.floorNailing));
  floorNailing->setObjectName(QStringLiteral("specFloorNailing"));
  floorNailing->setPlaceholderText(tr("例：N75 @150（外周・その他とも）"));
  // Lane submitset: the 仕様表's rows in place of the framing plans and the 軸組図 (審査マニュアル 1-8).
  auto* beamNotch = new QLineEdit(q(specs.beamNotch));
  beamNotch->setObjectName(QStringLiteral("specBeamNotch"));
  beamNotch->setPlaceholderText(tr("例：中央部付近の下側に耐力上支障のある欠き込みなし"));
  auto* braceNotch = new QLineEdit(q(specs.braceNotch));
  braceNotch->setObjectName(QStringLiteral("specBraceNotch"));
  braceNotch->setPlaceholderText(tr("例：欠き込みなし（たすき掛けの交差部は金物で補強）"));
  auto* floorBracing = new QLineEdit(q(specs.floorBracing));
  floorBracing->setObjectName(QStringLiteral("specFloorBracing"));
  floorBracing->setPlaceholderText(tr("例：床組 構造用合板 24、小屋ばり組 火打ちばり、小屋組 振れ止めあり"));
  auto* columnNotch = new QLineEdit(q(specs.columnNotch));
  columnNotch->setObjectName(QStringLiteral("specColumnNotch"));
  columnNotch->setPlaceholderText(tr("例：所要断面積の 1/3 以上の欠き取りなし（ある時は補強）"));
  // Lane housefix2: the columns outside the N value calculation; the 小屋裏換気 over an insulated ceiling.
  auto* otherColumnJoint = new QLineEdit(q(specs.otherColumnJoint));
  otherColumnJoint->setObjectName(QStringLiteral("specOtherColumnJoint"));
  otherColumnJoint->setPlaceholderText(tr("例：短ほぞ差し・かすがい打ち（N値計算の対象外の柱）"));
  auto* atticVent = new QLineEdit(q(specs.atticVent));
  atticVent->setObjectName(QStringLiteral("specAtticVent"));
  atticVent->setPlaceholderText(tr("例：軒裏給気・棟排気、有効面積の天井面積に対する割合と換気部材の製品名"));
  // Lane jointdraw1: the anchor bolts; left at 未入力 the sheets say the usual example (Zマーク), as one.
  const auto anchorSize = [&](const char* name, double value) {
    auto* box = new NumberSpinBox(NumberSpinBox::Kind::Plain);
    box->setObjectName(QLatin1String(name));
    box->setRange(0, 2000);
    box->setDecimals(1);
    box->setSuffix(tr(" mm"));
    box->setSpecialValueText(tr("未入力（標準の例で出す）"));
    box->setValue(value);
    return box;
  };
  auto* anchorEmbed = anchorSize("specAnchorEmbed", specs.anchorEmbedMm);
  auto* anchorWasher = new QLineEdit(q(specs.anchorWasher));
  anchorWasher->setObjectName(QStringLiteral("specAnchorWasher"));
  anchorWasher->setPlaceholderText(tr("「W4.5×40」の形で（W 厚さ×幅 mm）。空なら W4.5×40 とみなします"));
  auto* holdDownDia = new QComboBox;
  holdDownDia->setObjectName(QStringLiteral("specHoldDownDia"));
  holdDownDia->addItem(tr("未入力（標準の例で出す）"), 0.0);
  for (const int d : {12, 16, 20, 24}) holdDownDia->addItem(QStringLiteral("M%1").arg(d), double(d));
  holdDownDia->setCurrentIndex(std::max(0, holdDownDia->findData(specs.holdDownDiaMm)));
  auto* holdDownEmbed = anchorSize("specHoldDownEmbed", specs.holdDownEmbedMm);
  auto* holdDownOffset = anchorSize("specHoldDownOffset", specs.holdDownOffsetMm);
  auto* waterHeater = new QLineEdit(q(specs.waterHeater));
  waterHeater->setObjectName(QStringLiteral("specWaterHeater"));
  waterHeater->setPlaceholderText(tr("例：貯湯タンクをアンカーボルトで基礎に固定（製品の据付説明書による）"));
  auto* supplyPipe = new QLineEdit(q(specs.supplyPipe));
  supplyPipe->setObjectName(QStringLiteral("specSupplyPipe"));
  supplyPipe->setPlaceholderText(tr("例：屋外 耐衝撃性硬質塩化ビニル管、屋内 架橋ポリエチレン管"));
  auto* drainPipe = new QLineEdit(q(specs.drainPipe));
  drainPipe->setObjectName(QStringLiteral("specDrainPipe"));
  drainPipe->setPlaceholderText(tr("例：硬質塩化ビニル管 勾配 1/100 以上、塩ビ製桝"));
  auto* ventSpacing = new NumberSpinBox(NumberSpinBox::Kind::Plain);
  ventSpacing->setObjectName(QStringLiteral("specVentSpacing"));
  ventSpacing->setRange(0, 100000);
  ventSpacing->setDecimals(0);
  ventSpacing->setSuffix(tr(" mm"));
  ventSpacing->setSpecialValueText(tr("未入力"));
  ventSpacing->setValue(specs.ventSpacingMm);
  auto* ventArea = new NumberSpinBox(NumberSpinBox::Kind::Plain);
  ventArea->setObjectName(QStringLiteral("specVentArea"));
  ventArea->setRange(0, 100000);
  ventArea->setDecimals(0);
  ventArea->setSuffix(tr(" cm²"));
  ventArea->setSpecialValueText(tr("未入力"));
  ventArea->setValue(specs.ventAreaCm2);
  auto* packing = new NumberSpinBox(NumberSpinBox::Kind::Plain);
  packing->setObjectName(QStringLiteral("specPackingArea"));
  packing->setRange(0, 100000);
  packing->setDecimals(0);
  packing->setSuffix(tr(" cm²/m"));
  packing->setSpecialValueText(tr("未入力"));
  packing->setValue(specs.packingCm2PerM);
  packing->setToolTip(tr("製品の有効換気面積（1 m あたり）"));
  auto* rodent = new QCheckBox(tr("ねずみの侵入を防ぐ設備がある"));
  rodent->setObjectName(QStringLiteral("specRodentGuard"));
  rodent->setChecked(specs.rodentGuard);
  {
    auto* page = new QWidget;
    auto* form = new QFormLayout(page);
    form->addRow(note(tr("構造詳細図（仕様）に書く事。設計で決めた事だけを入れます。")));
    form->addRow(tr("屋根ふき材の種別（令39条）"), roofing);
    form->addRow(tr("軸組等の構造方法（令46条）"), frameMethod);
    form->addRow(tr("継手・仕口の構造方法（令47条）"), joints);
    form->addRow(tr("腐りやすい外壁の下地（令49条1項）"), wallBase);
    form->addRow(tr("地面から1 m以内の防腐・防蟻（令49条2項）"), decay);
    form->addRow(tr("床下の換気（令22条）"), vent);
    form->addRow(tr("換気孔の間隔"), ventSpacing);
    form->addRow(tr("換気孔 1 か所の面積"), ventArea);
    form->addRow(tr("基礎パッキンの有効換気面積"), packing);
    form->addRow(QString(), rodent);
    form->addRow(tr("土台のアンカーボルト M12 の埋込み"), anchorEmbed);
    form->addRow(tr("土台のアンカーボルト M12 の座金"), anchorWasher);
    form->addRow(tr("引き寄せ金物用アンカーボルトの径"), holdDownDia);
    form->addRow(tr("引き寄せ金物用アンカーボルトの埋込み"), holdDownEmbed);
    form->addRow(tr("引き寄せ金物用アンカーボルトの柱の芯からの離れ"), holdDownOffset);
    form->addRow(tr("垂木と軒桁の留め付け"), rafterTie);
    form->addRow(tr("耐力壁の付かない柱の柱頭・柱脚（令47条）"), otherColumnJoint);
    form->addRow(tr("小屋裏換気（天井断熱の時）"), atticVent);
    form->addRow(tr("床下地合板のくぎと間隔"), floorNailing);
    form->addRow(tr("柱の欠き取り（令43条4項）"), columnNotch);
    form->addRow(tr("横架材の欠き込み（令44条）"), beamNotch);
    form->addRow(tr("筋かいの欠き込み（令45条4項）"), braceNotch);
    form->addRow(tr("床組・小屋ばり組・振れ止め（令46条3項）"), floorBracing);
    form->addRow(tr("給湯設備の転倒防止（令129条の2の3）"), waterHeater);
    form->addRow(tr("給水・給湯管（令129条の2の4）"), supplyPipe);
    form->addRow(tr("排水管・排水桝（令129条の2の4）"), drainPipe);
    form->addRow(tr("資料"), specSource);
    tabs->addTab(page, tr("構造の仕様"));
  }

  // 5. docs/382 (A1-2): the product per joint mark of 告示1460号 表三, optional (without one the mark's method
  // 「又はこれらと同等以上」 stands, as the MLIT manual's 使用金物一覧 writes it).
  const auto& methods = construction::jointMethods();
  auto* products = new QTableWidget(static_cast<int>(methods.size()), 4);
  products->setObjectName(QStringLiteral("jointProductsTable"));
  products->setHorizontalHeaderLabels({tr("記号"), tr("金物名（同等以上）"), tr("製品"), tr("資料")});
  products->horizontalHeader()->setStretchLastSection(true);
  {
    std::map<std::string, doc::Modeler::JointProduct> given;
    for (const auto& p : doc::Modeler::jointProductsOf(document)) given[p.mark] = p;
    for (int r = 0; r < static_cast<int>(methods.size()); ++r) {
      const auto& m = methods[static_cast<std::size_t>(r)];
      for (int c : {0, 1}) {
        auto* item = new QTableWidgetItem(q(c == 0 ? m.mark : m.name + "（" + m.abbreviation + "）"));
        item->setFlags(item->flags() & ~Qt::ItemIsEditable);
        products->setItem(r, c, item);
      }
      const auto it = given.find(m.mark);
      products->setItem(r, 2, new QTableWidgetItem(it == given.end() ? QString() : q(it->second.product)));
      products->setItem(r, 3, new QTableWidgetItem(it == given.end() ? QString() : q(it->second.source)));
    }
    auto* page = new QWidget;
    auto* box = new QVBoxLayout(page);
    box->addWidget(note(tr("柱頭・柱脚の接合方法（N値計算、告示1460号 表三）の記号ごとに、使う製品を入れられます（任意）。"
                           "入れない記号は、使用金物一覧に「又はこれらと同等以上の接合方法」と出ます。製品を入れる時は資料も入れます。")));
    box->addWidget(products, 1);
    tabs->addTab(page, tr("金物の製品（任意）"));
  }

  // 6. docs/lanes/fire.md (A8-7・A7-1): the fire construction of the outer walls, eaves and roof (告示の仕様 or 大臣認定)
  // and the finish method of each room with fire.
  const doc::FireEnvelope fireBefore = doc::fireEnvelopeOf(document);
  const auto specCombo = [&](const char* name, const std::string& part, const std::string& current) {
    auto* combo = new QComboBox;
    combo->setObjectName(QString::fromLatin1(name));
    combo->addItem(tr("未入力"), QString());
    for (const auto& o : doc::fireSpecOptions())
      if (o.part == part && (!o.legacy || o.code == current)) {  // lane firezone: an old choice only while it is the one kept
        // lane drawcheck §12 (ペルソナ 2 G-04): what the option is first (準耐火構造 as itself, not 「防火構造｜準耐火構造」)
        combo->addItem(q(doc::fireSpecChoiceName(o)), q(o.code));
        combo->setItemData(combo->count() - 1, q(o.basis), Qt::ToolTipRole);
      }
    combo->setCurrentIndex(std::max(0, combo->findData(q(current))));
    combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    combo->setMinimumContentsLength(40);
    return combo;
  };
  auto* fireWall = specCombo("fireWallSpec", "wall", fireBefore.wall);
  auto* fireEave = specCombo("fireEaveSpec", "eave", fireBefore.eave);
  auto* fireRoof = specCombo("fireRoofSpec", "roof", fireBefore.roof);
  auto* fireBuilding = specCombo("fireBuildingSpec", "building", fireBefore.building);  // lane drawcheck §12 (G-03)
  auto* fireWallCert = new QLineEdit(q(fireBefore.wallCert));
  fireWallCert->setObjectName(QStringLiteral("fireWallCert"));
  auto* fireEaveCert = new QLineEdit(q(fireBefore.eaveCert));
  fireEaveCert->setObjectName(QStringLiteral("fireEaveCert"));
  auto* fireRoofCert = new QLineEdit(q(fireBefore.roofCert));
  fireRoofCert->setObjectName(QStringLiteral("fireRoofCert"));
  for (QLineEdit* cert : {fireWallCert, fireEaveCert, fireRoofCert})
    cert->setPlaceholderText(tr("大臣認定を選んだ時：認定番号（例 PC030BE-xxxx）"));
  auto* fireSource = new QLineEdit(q(fireBefore.source));
  fireSource->setObjectName(QStringLiteral("fireSource"));
  fireSource->setPlaceholderText(tr("仕様を選んだ時は必須（仕様書・認定書の名前など）"));
  int fireWanted = 0;  // lane blankwalk5: of the fields below, how many the checks still lack
  auto* kitchens = new QTableWidget(0, 3);
  kitchens->setObjectName(QStringLiteral("fireKitchensTable"));
  kitchens->setHorizontalHeaderLabels({tr("火を使用する室"), tr("壁・天井の仕上げの方法"), tr("こんろまわりの仕上げ（告示225号）")});
  kitchens->horizontalHeader()->setStretchLastSection(true);
  for (const doc::VentilationPathRow& v : doc::ventilationPaths(document)) {
    if (!v.cooking) continue;
    const int row = kitchens->rowCount();
    kitchens->insertRow(row);
    auto* name = new QTableWidgetItem(q(v.level + " " + v.name));
    name->setData(Qt::UserRole, q(v.room));
    name->setFlags(name->flags() & ~Qt::ItemIsEditable);
    kitchens->setItem(row, 0, name);
    auto* method = new QComboBox;
    method->addItem(tr("準不燃材料以上（令128条の5第1項第2号イ）"), QString());
    method->addItem(tr("告示225号の組合せ"), QStringLiteral("notice225"));
    method->addItem(tr("告示251号 第五号（スプリンクラー設備等＋排煙設備。資料が要る）"), QStringLiteral("notice251_5"));
    const auto k = fireBefore.kitchens.find(v.room);
    if (k != fireBefore.kitchens.end()) method->setCurrentIndex(std::max(0, method->findData(q(k->second.method))));
    kitchens->setCellWidget(row, 1, method);
    kitchens->setItem(row, 2, new QTableWidgetItem(k != fireBefore.kitchens.end() ? q(k->second.stoveZone) : QString()));
  }
  {
    auto* page = new QWidget;
    auto* form = new QFormLayout(page);
    // Lane blankwalk5: which of the fields below this house needs, from the checks of 工程 10 (the five were alike).
    {
      QStringList wanted, free;
      for (const auto& c : doc::fireEnvelopeChecks(document)) {
        const QString item = q(c.item);
        const QString part = item.contains(QStringLiteral("層と防火の仕様")) ? QString()  // (compares what was chosen)
                             : item.startsWith(QStringLiteral("外壁")) ? tr("外壁") : item.startsWith(QStringLiteral("軒裏")) ? tr("軒裏")
                             : item.startsWith(QStringLiteral("屋根")) ? tr("屋根") : item.startsWith(QStringLiteral("建築物の防火上の構造")) ? tr("建築物の防火上の構造") : QString();
        if (part.isEmpty()) continue;
        if (c.state == "対象外") free << part;
        else wanted << tr("%1（%2）").arg(part, q(c.state));
      }
      for (int i = static_cast<int>(free.size()) - 1; i >= 0; --i)  // wanted by one rule, free of another: wanted
        if (!wanted.filter(free[i] + tr("（")).isEmpty() || free.indexOf(free[i]) != i) free.removeAt(i);
      fireWanted = static_cast<int>(wanted.filter(tr("未入力")).size());
      auto* head = note(wanted.isEmpty() ? tr("<b>この家では、ここで要る物はありません</b>（防火の指定と規模から）。")
                                         : tr("<b>この家で要る物：%1</b>%2").arg(wanted.join(QStringLiteral("、")), free.isEmpty() ? QString() : tr("　要らない物：%1").arg(free.join(QStringLiteral("、")))));
      head->setObjectName(QStringLiteral("fireWanted"));
      form->addRow(head);
    }
    form->addRow(note(tr("延焼のおそれのある部分の外壁・軒裏と屋根の防火の構造（告示の仕様か大臣認定）。設計で選んだ物だけを入れます。"
                         "壁の層から自動では決めません。申請の工程 10 で防火の指定（防火地域・準防火地域・法22条区域）と照らし、立面図の延焼の"
                         "おそれのある部分の外壁・軒裏に書き込みます。")));
    form->addRow(tr("建築物の防火上の構造（防火・準防火地域、令第136条の2）"), fireBuilding);
    form->addRow(note(tr("防火地域・準防火地域で令第136条の2第一号・第二号に当たる建物（号は階数と延べ面積から工程 10 が出します）の、"
                         "主要構造部と外壁開口部設備の構造です。第三号・第四号の建物では選ばなくてかまいません。")));
    form->addRow(tr("外壁"), fireWall);
    form->addRow(tr("外壁の認定番号"), fireWallCert);
    form->addRow(tr("軒裏"), fireEave);
    form->addRow(tr("軒裏の認定番号"), fireEaveCert);
    form->addRow(tr("屋根"), fireRoof);
    form->addRow(tr("屋根の認定番号"), fireRoofCert);
    form->addRow(tr("資料"), fireSource);
    form->addRow(note(tr("火を使用する室の壁・天井（内装制限、令128条の5第6項）。告示225号は、こんろ（一口 4.2 kW 以下）の加熱部から"
                         "水平 25 cm・上 80 cm の範囲を特定不燃材料、それ以外を難燃材料等にする方法です。こんろまわりの材料名は「内装材の区分」の"
                         "表の名前と同じに書き、防火の性能もそこで入れます。令和2年の改正から一戸建ての住宅に限りませんが、令128条の5第1〜5項で"
                         "準不燃が要る室には使えません。")));
    form->addRow(kitchens);
    tabs->addTab(page, tr("防火の仕様"));
  }

  // 7. docs/lanes/permit-gaps.md: the 鋼製束 (steel floor posts) products: the values the support check uses and their
  // source (required), and the one product used for every steel post. Posts that differ: select them, properties.
  const auto postsBefore = doc::Modeler::floorPostProductsOf(document);
  auto* postProducts = new QTableWidget(static_cast<int>(postsBefore.products.size()) + 3, 5);
  postProducts->setObjectName(QStringLiteral("floorPostProductsTable"));
  postProducts->setHorizontalHeaderLabels(
      {tr("製品"), tr("調整できる高さ 最小 mm"), tr("最大 mm"), tr("長期許容圧縮耐力 kN（任意）"), tr("資料（カタログ・認定書など、必須）")});
  postProducts->horizontalHeader()->setStretchLastSection(true);
  // Lane loads: the value the post's load is compared with (工程 8「鋼製束の耐力」).
  if (auto* header = postProducts->horizontalHeaderItem(3))
    header->setToolTip(tr("製品の資料にある「長期許容圧縮耐力」だけを入れます。床束 1 本の負担（床の荷重×負担面積）と比べます。\n"
                          "「最大圧縮荷重（測定値）」は保証値ではないので、ここには入れません。資料に無い時は空のままにします（未評価になります）。"));
  for (int r = 0; r < static_cast<int>(postsBefore.products.size()); ++r) {
    const auto& p = postsBefore.products[static_cast<std::size_t>(r)];
    postProducts->setItem(r, 0, new QTableWidgetItem(q(p.name)));
    postProducts->setItem(r, 1, new QTableWidgetItem(QString::number(p.adjustMin, 'g', 10)));
    postProducts->setItem(r, 2, new QTableWidgetItem(QString::number(p.adjustMax, 'g', 10)));
    postProducts->setItem(r, 3, new QTableWidgetItem(p.loadKn >= 0 ? QString::number(p.loadKn, 'g', 10) : QString()));
    postProducts->setItem(r, 4, new QTableWidgetItem(q(p.source)));
  }
  auto* postUse = new QComboBox;
  postUse->setObjectName(QStringLiteral("floorPostProductUse"));
  // The names in the table, kept in step as the person types them.
  const auto refreshUse = [postProducts, postUse] {
    const QString current = postUse->currentData().toString();
    QSignalBlocker block(postUse);
    postUse->clear();
    postUse->addItem(MainWindow::tr("選ばない（製品未選定のまま）"), QString());
    for (int r = 0; r < postProducts->rowCount(); ++r)
      if (const auto* item = postProducts->item(r, 0); item && !item->text().trimmed().isEmpty())
        postUse->addItem(item->text().trimmed(), item->text().trimmed());
    postUse->setCurrentIndex(std::max(0, postUse->findData(current)));
  };
  refreshUse();
  postUse->setCurrentIndex(std::max(0, postUse->findData(q(postsBefore.use))));
  // Lane blankwalk5: the only product there is, is the one: it stayed at 「選ばない」 and the posts stayed 未選定.
  auto chosenByHand = std::make_shared<bool>(!postsBefore.use.empty() || !postsBefore.products.empty());
  QObject::connect(postUse, &QComboBox::activated, postUse, [chosenByHand] { *chosenByHand = true; });
  QObject::connect(postProducts, &QTableWidget::itemChanged, postUse, [refreshUse, postUse, chosenByHand] {
    refreshUse();
    if (!*chosenByHand && postUse->count() == 2) postUse->setCurrentIndex(1);
  });
  int steelPosts = 0, ownPosts = 0;
  for (const auto& o : document.objects())
    if (doc::Modeler::isSteelFloorPost(document, o)) {
      ++steelPosts;
      if (o.attributes.count("frame_key") && postsBefore.posts.count(o.attributes.at("frame_key"))) ++ownPosts;
    }
  {
    auto* page = new QWidget;
    auto* box = new QVBoxLayout(page);
    box->addWidget(note(tr("架構の床束を「鋼製束」にした所（%1 本）に使う製品です。製品のカタログ・認定書などの資料にある値だけを入れ、"
                           "その資料を必ず書きます。基礎の照合（土台・柱の支え）で、コンクリートの上面から大引の下面までの高さが"
                           "調整できる高さに入るかを照らします。")
                            .arg(steelPosts)));
    if (const auto heights = construction::floorPostHeights(document); heights.second > 0) {  // lane blankwalk5: what the range is to hold
      auto* now = note(heights.second - heights.first < 0.5 ? tr("<b>今の床束の高さ：%1 mm</b>（コンクリートの上面から大引の下面まで）。この高さが入る製品を選びます。").arg(heights.first, 0, 'f', 0)
                                                            : tr("<b>今の床束の高さ：%1〜%2 mm</b>（コンクリートの上面から大引の下面まで）。この高さが入る製品を選びます。").arg(heights.first, 0, 'f', 0).arg(heights.second, 0, 'f', 0));
      now->setObjectName(QStringLiteral("floorPostHeights"));
      box->addWidget(now);
    }
    box->addWidget(postProducts, 1);
    auto* useRow = new QFormLayout;
    useRow->addRow(tr("床束にまとめて使う製品"), postUse);
    box->addLayout(useRow);
    box->addWidget(note(tr("1本ずつ違う製品にする時は、モデルで床束を選び、プロパティの「鋼製束の製品」で選びます"
                           "（今そうしてある床束 %1 本）。").arg(ownPosts)));
    tabs->addTab(page, tr("鋼製束"));
  }

  // 8. Lane loads (docs/lanes/loads.md): which row of 令第84条・第85条's tables each part of the model takes, or a value
  // of the person's own with its source. Used by the lean-to's weight (工程 7) and the steel posts' loads (工程 8).
  const nlohmann::json loadsBefore = nlohmann::json::parse(doc::loadInputsReport(document));
  const nlohmann::json loadParts = loadsBefore.value("parts", nlohmann::json::array());
  auto* loadTable = new QTableWidget(static_cast<int>(loadParts.size()), 4);
  loadTable->setObjectName(QStringLiteral("loadInputsTable"));
  loadTable->setHorizontalHeaderLabels({tr("部位"), tr("固定荷重・積載荷重（表の行を選ぶ）"), tr("自分の値 N/㎡"), tr("値の出典（自分の値の時は必須）")});
  loadTable->horizontalHeader()->setStretchLastSection(true);
  const auto fits = [](const nlohmann::json& part, const std::string& row) {
    for (const auto& c : part.value("candidates", nlohmann::json::array()))
      if (c.value("row", std::string()) == row) return true;
    return false;
  };
  for (int r = 0; r < static_cast<int>(loadParts.size()); ++r) {
    const auto& p = loadParts[static_cast<std::size_t>(r)];
    auto* label = new QTableWidgetItem(q(p.value("label", std::string())));
    label->setData(Qt::UserRole, q(p.value("key", std::string())));
    label->setFlags(label->flags() & ~Qt::ItemIsEditable);
    label->setToolTip(q(p.value("text", std::string())));
    loadTable->setItem(r, 0, label);
    auto* combo = new QComboBox;
    // What it takes when nothing is chosen: the row the table's words name, or nothing.
    std::string standing = "未入力（決まっていません）";
    for (const auto& row : loadsBefore.value("table", nlohmann::json::array()))
      if ((p.value("from", std::string()) == "default" || p.value("from", std::string()) == "reading") && p.contains("choice") &&
          p.at("choice").is_object() && row.value("id", std::string()) == p.at("choice").value("row", std::string()))
        standing = std::string(p.value("from", std::string()) == "reading" ? "読み替え（要確認）：" : "既定：") + row.value("name", std::string()) + " " +
                   std::to_string(static_cast<int>(row.value("n_m2", 0.0))) + " N/㎡";
    combo->addItem(q(standing), QString());
    for (const auto& id : p.value("rows", nlohmann::json::array()))
      for (const auto& row : loadsBefore.value("table", nlohmann::json::array()))
        if (row.value("id", std::string()) == id.get<std::string>())
          // lane loadsets1: a row of a public document is marked, and so is one that seems to fit the model's layers
          combo->addItem(q((fits(p, id.get<std::string>()) ? "候補：" : "") + row.value("name", std::string()) + " " +
                           std::to_string(static_cast<int>(row.value("n_m2", 0.0))) + " N/㎡" + (row.contains("source") ? "（出典つき）" : "")),
                         q(id.get<std::string>()));
    combo->addItem(tr("自分の値を入れる（右の値と出典）"), QStringLiteral("custom"));
    const bool given = p.value("from", std::string()) == "given" && p.contains("choice") && p.at("choice").is_object();
    const std::string row = given ? p.at("choice").value("row", std::string()) : std::string();
    combo->setCurrentIndex(std::max(0, combo->findData(!given ? QString() : row.empty() ? QStringLiteral("custom") : q(row))));
    loadTable->setCellWidget(r, 1, combo);
    const bool custom = given && row.empty();
    loadTable->setItem(r, 2, new QTableWidgetItem(custom ? QString::number(p.at("choice").value("n_m2", 0.0), 'g', 10) : QString()));
    loadTable->setItem(r, 3, new QTableWidgetItem(custom ? q(p.at("choice").value("source", std::string())) : QString()));
  }
  // Lane trialwalk2: a value written is one's own (no second choice of 「自分の値を入れる」), and the rows with a value and no
  // source take the source written in another of them: seen in the table before OK, and written over where it is another.
  QObject::connect(loadTable, &QTableWidget::itemChanged, loadTable, [loadTable](QTableWidgetItem* changed) {
    const auto text = [loadTable](int r, int c) { return loadTable->item(r, c) ? loadTable->item(r, c)->text().trimmed() : QString(); };
    if (changed->column() < 2 || changed->text().trimmed().isEmpty()) return;
    const QSignalBlocker block(loadTable);
    if (changed->column() == 2) {
      if (auto* combo = qobject_cast<QComboBox*>(loadTable->cellWidget(changed->row(), 1))) combo->setCurrentIndex(combo->findData(QStringLiteral("custom")));
      for (int r = 0; r < loadTable->rowCount() && text(changed->row(), 3).isEmpty(); ++r)
        if (!text(r, 2).isEmpty() && !text(r, 3).isEmpty()) loadTable->item(changed->row(), 3)->setText(text(r, 3));
    } else {
      for (int r = 0; r < loadTable->rowCount(); ++r)
        if (!text(r, 2).isEmpty() && text(r, 3).isEmpty()) loadTable->item(r, 3)->setText(changed->text());
    }
    loadTable->viewport()->update();
  });
  {
    auto* page = new QWidget;
    auto* box = new QVBoxLayout(page);
    box->addWidget(new DetailNote(tr("屋根・壁などの、面積あたりの荷重です（令第84条・第85条の表）。未入力の部位がある間は、下屋の重さは積み上げず、梁も未評価です。"),
                             tr("下屋の重さ（工程 7 の四分割の下屋の必要壁量）、鋼製束 1 本の負担、上の階の柱を受ける梁（工程 8）に使います。\n表の行を選びます。表に行が無い物（化粧スレート・サイディング・せっこうボードなど）は、公的な資料から読んだ「出典つき」の行を選ぶか、製品の資料の値と出典を入れます。選ぶまでは未入力のままです。\n足りない物は工程 7・8 に出します。")));
    // Lane loadsets1 (docs/lanes/loadsets1.md): the likely rows of the public documents put into the parts without a load, by one
    // button (seen in the table, kept only by OK); the source of the row under the cursor; and what the table as it stands
    // would do to the beams.
    auto* bar = new QHBoxLayout;
    auto* fill = new QPushButton(tr("未入力の部位に候補を入れる"));
    fill->setObjectName(QStringLiteral("loadCandidatesButton"));
    fill->setToolTip(tr("屋根の構成・壁の種類・天井の仕上げから、当たりそうな出典つきの荷重を表に入れます。\nOK を押すまで決まりません。1 つずつ選び直せます。"));
    auto* effect = note(QString());
    effect->setObjectName(QStringLiteral("loadEffect"));
    bar->addWidget(fill);
    bar->addWidget(effect, 1);
    box->addLayout(bar);
    auto* remain = note(QString());  // lane blankwalk5: the candidates leave some parts, and nothing said which
    remain->setObjectName(QStringLiteral("loadRemaining"));
    box->addWidget(remain);
    box->addWidget(loadTable, 1);
    auto* about = note(QString());
    about->setObjectName(QStringLiteral("loadSource"));
    about->setTextInteractionFlags(Qt::TextSelectableByMouse);
    box->addWidget(about);
    const auto chosenOf = [loadTable](int r) {
      const auto* combo = qobject_cast<QComboBox*>(loadTable->cellWidget(r, 1));
      return combo ? combo->currentData().toString().toStdString() : std::string();
    };
    const auto tellSource = [this, loadTable, loadsBefore, loadParts, chosenOf, about] {
      const int r = loadTable->currentRow();
      if (r < 0 || r >= static_cast<int>(loadParts.size())) return about->clear();
      const auto& p = loadParts[static_cast<std::size_t>(r)];
      const std::string chosen = chosenOf(r);
      std::string out;
      for (const auto& row : loadsBefore.value("table", nlohmann::json::array()))
        if (!chosen.empty() && row.value("id", std::string()) == chosen && row.contains("source"))
          out = "出典：" + row.value("source", std::string()) + "\n含む物：" + row.value("includes", std::string()) + "　含まない物：" + row.value("excludes", std::string()) +
                "\n" + row.value("url", std::string());
      if (chosen.empty() && p.value("from", std::string()) == "none") {
        for (const auto& c : p.value("candidates", nlohmann::json::array()))
          for (const auto& row : loadsBefore.value("table", nlohmann::json::array()))
            if (row.value("id", std::string()) == c.value("row", std::string()))
              out += (out.empty() ? "候補：" : "\n候補：") + row.value("name", std::string()) + "　" + c.value("why", std::string());
        if (out.empty()) out = p.value("candidates_note", std::string());
      }
      about->setText(out.empty() ? QString() : q(p.value("label", std::string()) + "\n" + out));
    };
    const auto now = [loadTable, chosenOf] {  // the table as it stands; a value without its source is not counted
      std::vector<std::pair<std::string, doc::LoadChoice>> choices;
      for (int r = 0; r < loadTable->rowCount(); ++r) {
        const std::string chosen = chosenOf(r);
        if (chosen.empty()) continue;
        doc::LoadChoice c;
        if (chosen == "custom") {
          bool isNumber = false;
          c.value = QString::fromStdString(cell(loadTable, r, 2)).toDouble(&isNumber);
          c.source = cell(loadTable, r, 3);
          if (!isNumber || c.source.empty()) continue;
        } else {
          c.row = chosen;
        }
        choices.emplace_back(loadTable->item(r, 0)->data(Qt::UserRole).toString().toStdString(), c);
      }
      return doc::loadInputsText(choices);
    };
    const auto tellEffect = [this, now, effect] {
      const auto text = now();
      if (!text) return effect->clear();
      const auto trial = nlohmann::json::parse(doc::loadInputsTrial(modeler_.document(), *text));
      const auto line = [&](const char* key, const QString& name) {
        const auto part = trial.value(key, nlohmann::json::object());
        const auto n = [&](const char* when, const char* state) { return part.value(when, nlohmann::json::object()).value(state, 0); };
        const int all = n("now", "within") + n("now", "over") + n("now", "not_evaluated");
        if (all == 0) return QString();
        return tr("%1 %2 本：未評価 %3 → %4、以内 %5 → %6、超える %7 → %8")
            .arg(name).arg(all).arg(n("now", "not_evaluated")).arg(n("then", "not_evaluated")).arg(n("now", "within")).arg(n("then", "within"))
            .arg(n("now", "over")).arg(n("then", "over"));
      };
      QStringList lines{line("beams", tr("横架材")), line("upper_column_beams", tr("上の階の柱を受ける梁"))};
      lines.removeAll(QString());
      effect->setText(lines.isEmpty() ? tr("架構の梁が無いので、変わる本数はありません。") : tr("この表で OK にすると（いま → 後）\n") + lines.join(QLatin1Char('\n')));
    };
    auto* later = new QTimer(&dialog);  // the beams are worked out once the hand rests, and only with this tab in front
    later->setSingleShot(true);
    later->setInterval(400);
    QObject::connect(later, &QTimer::timeout, page, [page, tellEffect] {
      if (page->isVisible()) tellEffect();
    });
    QObject::connect(tabs, &QTabWidget::currentChanged, later, [later] { later->start(); });
    QObject::connect(loadTable, &QTableWidget::itemChanged, later, [later] { later->start(); });
    QObject::connect(loadTable, &QTableWidget::currentCellChanged, page, [tellSource] { tellSource(); });
    for (int r = 0; r < loadTable->rowCount(); ++r)
      if (auto* combo = qobject_cast<QComboBox*>(loadTable->cellWidget(r, 1)))
        QObject::connect(combo, &QComboBox::currentIndexChanged, page, [loadTable, later, tellSource, r] {
          loadTable->setCurrentCell(r, 0);
          tellSource();
          later->start();
        });
    int toFill = 0, first = -1;
    for (int r = 0; r < loadTable->rowCount(); ++r) {
      const auto& p = loadParts[static_cast<std::size_t>(r)];
      const bool open = p.value("from", std::string()) == "none";
      if (open && !p.value("candidates", nlohmann::json::array()).empty()) ++toFill;
      const std::string key = p.value("key", std::string());
      const bool needed = key == "ceiling" || key.rfind("roof:", 0) == 0 || key.rfind("wall_", 0) == 0 || !p.value("candidates", nlohmann::json::array()).empty();
      if (open && needed && first < 0) first = r;  // the first part whose lack stops a beam
    }
    fill->setEnabled(toFill > 0);
    const auto left = [loadTable, loadParts, chosenOf] {
      std::vector<int> rows;
      for (int r = 0; r < loadTable->rowCount(); ++r)
        if (loadParts[static_cast<std::size_t>(r)].value("from", std::string()) == "none" && chosenOf(r).empty() &&
            !loadTable->item(r, 0)->text().contains(QStringLiteral("選ぶ時だけ")))  // (those two may stay as they are)
          rows.push_back(r);
      return rows;
    };
    const auto tellRemaining = [left, loadTable, remain] {
      QStringList names;
      for (const int r : left()) names << loadTable->item(r, 0)->text();
      remain->setText(names.isEmpty() ? tr("未入力の部位はありません。")
                                      : tr("<b>まだ決まっていない部位 %1：%2</b>。その行で表の行を選ぶか、「自分の値」と出典を入れます。").arg(names.size()).arg(names.mid(0, 8).join(QStringLiteral("、")) + (names.size() > 8 ? tr(" ほか") : QString())));
    };
    tellRemaining();
    for (int r = 0; r < loadTable->rowCount(); ++r)
      if (auto* combo = qobject_cast<QComboBox*>(loadTable->cellWidget(r, 1))) QObject::connect(combo, &QComboBox::currentIndexChanged, page, tellRemaining);
    QObject::connect(fill, &QPushButton::clicked, page, [loadTable, loadParts, chosenOf, left] {
      for (int r = 0; r < loadTable->rowCount(); ++r) {
        const auto& p = loadParts[static_cast<std::size_t>(r)];
        const auto candidates = p.value("candidates", nlohmann::json::array());
        if (p.value("from", std::string()) != "none" || candidates.empty() || !chosenOf(r).empty()) continue;
        if (auto* combo = qobject_cast<QComboBox*>(loadTable->cellWidget(r, 1))) combo->setCurrentIndex(combo->findData(q(candidates.front().value("row", std::string()))));
      }
      if (const auto rows = left(); !rows.empty()) {  // lane blankwalk5: on to the first the candidates left
        loadTable->setCurrentCell(rows.front(), 0);
        loadTable->scrollToItem(loadTable->item(rows.front(), 0), QAbstractItemView::PositionAtCenter);
      }
    });
    if (loadTable->rowCount() > 0) loadTable->setCurrentCell(std::max(0, first), 0);
    later->start();
    box->addWidget(note(q(loadsBefore.value("basis", std::string()))));
    box->addWidget(note(tr("壁は、軸組（令第84条 150 N/㎡）に両面の仕上げを足します。仕上げが無い面は「自分の値」に 0 と、その事を出典に書きます。"
                           "人が入れた下屋の重さ（木造の壁量の「下屋の重さ kN」）がある時は、そちらを先に使い、積み上げの値も並べて出します。")));
    tabs->addTab(page, tr("荷重"));
  }

  // 9. Lane beamcheck (docs/lanes/beamcheck.md): what the beams of each role are made of, for the reference check of
  // the beams that carry an upper storey's column (工程 8): a row of 告示第1452号, or the person's own Fb / Fs with their
  // source; and the Young's modulus (never in the law's text) with its source.
  const nlohmann::json timberBefore = nlohmann::json::parse(doc::beamTimberReport(document));
  const nlohmann::json timberRoles = timberBefore.value("roles", nlohmann::json::array());
  auto* timberTable = new QTableWidget(static_cast<int>(timberRoles.size()), 9);
  timberTable->setObjectName(QStringLiteral("beamTimberTable"));
  timberTable->setHorizontalHeaderLabels({tr("梁の役"), tr("木材の基準強度（告示第1452号・第1024号の行を選ぶ）"), tr("自分の値 Fb N/mm²"), tr("自分の値 Fs N/mm²"),
                                          tr("基準強度の出典（自分の値の時は必須）"), tr("ヤング係数 N/mm²（任意）"), tr("ヤング係数の出典"),
                                          tr("集成材のラミナの樹種・LVL の水平せん断区分（せん断 Fs）"), tr("A種 LVL のめりこみの表示（Fcv）")});
  timberTable->horizontalHeader()->setStretchLastSection(true);
  for (int r = 0; r < static_cast<int>(timberRoles.size()); ++r) {
    const auto& p = timberRoles[static_cast<std::size_t>(r)];
    auto* label = new QTableWidgetItem(q(p.value("label", std::string()) + (p.value("in_model", false) ? "" : "（モデルに無し）")));
    label->setData(Qt::UserRole, q(p.value("role", std::string())));
    label->setFlags(label->flags() & ~Qt::ItemIsEditable);
    label->setToolTip(q(p.value("text", std::string())));
    timberTable->setItem(r, 0, label);
    auto* combo = new QComboBox;
    combo->addItem(p.value("role", std::string()) == "default" ? tr("未入力（決まっていません）") : tr("「ほかの梁（まとめて）」と同じ"), QString());
    for (const auto& row : timberBefore.value("table", nlohmann::json::array())) {
      const std::string grade = row.value("grade", std::string());
      // Lane wood2: 集成材 has Fb by its grade and Fs by the laminae's species (the last column); a 集成材 row that names no number of
      // laminae has no strength: only listed when it is the one chosen (a plan saved before).
      const bool read = row.value("strength_read", true);
      const bool chosen = p.contains("choice") && p.at("choice").is_object() && p.at("choice").value("row", std::string()) == row.value("id", std::string());
      if (!read && !chosen) continue;
      const std::string strength = !read ? std::string("積層数が決まらない等級：Fb・Fs は自分の値")
          : "Fb " + QString::number(row.value("fb", 0.0), 'f', 1).toStdString() +
                (row.contains("fs") && row.at("fs").is_number() ? "・Fs " + QString::number(row.at("fs").get<double>(), 'f', 1).toStdString()
                 : row.value("kind", std::string()) == "集成材" ? std::string("・Fs は右の樹種") : std::string("・Fs は右の水平せん断区分"));
      const std::string young = row.contains("e_low") && row.at("e_low").is_number()
          ? "・E " + QString::number(row.at("e_low").get<double>(), 'f', 0).toStdString() + "（JAS 下限）" : std::string();
      combo->addItem(q(row.value("kind", std::string()) + " " + row.value("species", std::string()) + (grade.empty() ? "" : " " + grade) + "（" + strength + young + "）"),
                     q(row.value("id", std::string())));
    }
    combo->addItem(tr("自分の値を入れる（右の Fb・Fs と出典）"), QStringLiteral("custom"));
    makeSearchable(combo);
    const bool given = p.contains("choice") && p.at("choice").is_object();
    const std::string row = given ? p.at("choice").value("row", std::string()) : std::string();
    combo->setCurrentIndex(std::max(0, combo->findData(!given ? QString() : row.empty() ? QStringLiteral("custom") : q(row))));
    timberTable->setCellWidget(r, 1, combo);
    const bool ownFb = given && p.at("choice").contains("fb"), custom = given && p.at("choice").contains("fs");
    timberTable->setItem(r, 2, new QTableWidgetItem(ownFb ? QString::number(p.at("choice").value("fb", 0.0), 'g', 10) : QString()));
    timberTable->setItem(r, 3, new QTableWidgetItem(custom ? QString::number(p.at("choice").value("fs", 0.0), 'g', 10) : QString()));
    timberTable->setItem(r, 4, new QTableWidgetItem(custom ? q(p.at("choice").value("source", std::string())) : QString()));
    const bool young = given && p.at("choice").contains("e");
    timberTable->setItem(r, 5, new QTableWidgetItem(young ? QString::number(p.at("choice").value("e", 0.0), 'g', 10) : QString()));
    timberTable->setItem(r, 6, new QTableWidgetItem(young ? q(p.at("choice").value("e_source", std::string())) : QString()));
    // Lane wood2: the laminae's species of a 集成材 (告示1024号 第三), each also with 幅はぎ未評価ラミナ (x 0.6).
    auto* lamina = new QComboBox;
    lamina->setObjectName(QStringLiteral("beamTimberLamina%1").arg(r));
    lamina->addItem(tr("（集成材・LVL の時に選ぶ）"), QString());
    for (const auto& l : doc::laminaSpecies()) {
      const QString id = q(l.id), species = q(l.species);
      lamina->addItem(tr("%1（Fs %2）").arg(species).arg(l.fs, 0, 'f', 1), id);
      lamina->addItem(tr("%1、幅はぎ未評価ラミナを含む（Fs %2 × 0.6）").arg(species).arg(l.fs, 0, 'f', 1), id + QStringLiteral("|unrated"));
    }
    if (given && p.at("choice").contains("lamina"))
      lamina->setCurrentIndex(std::max(0, lamina->findData(q(p.at("choice").value("lamina", std::string()) +
                                                             (p.at("choice").value("edge_joint_unrated", false) ? "|unrated" : "")))));
    // Lane structfig1: an LVL's Fs is by the 水平せん断区分 marked on it (表九・表十), and an A種's Fcv may be by its めりこみ性能の表示 (表二).
    for (const auto& c : doc::lvlShearClasses())
      lamina->addItem(tr("LVL %1種 %2（Fs %3）").arg(QLatin1Char(c.kind)).arg(q(c.id)).arg(std::min(c.fs, c.fsFlat), 0, 'f', 1), QStringLiteral("shear|") + q(c.id));
    if (given && p.at("choice").contains("shear_class"))
      lamina->setCurrentIndex(std::max(0, lamina->findData(QStringLiteral("shear|") + q(p.at("choice").value("shear_class", std::string())))));
    timberTable->setCellWidget(r, 7, lamina);
    auto* bearing = new QComboBox;
    bearing->setObjectName(QStringLiteral("beamTimberBearing%1").arg(r));
    bearing->addItem(tr("（表示が無い）"), QString());
    for (const char* mark : {"180B", "160B", "135B", "90B"}) bearing->addItem(QLatin1String(mark), QLatin1String(mark));
    if (given && p.at("choice").contains("bearing_class")) bearing->setCurrentIndex(std::max(0, bearing->findData(q(p.at("choice").value("bearing_class", std::string())))));
    timberTable->setCellWidget(r, 8, bearing);
  }
  {
    auto* page = new QWidget;
    auto* box = new QVBoxLayout(page);
    box->addWidget(new DetailNote(tr("上の階の柱を受ける梁の材です。参考の照合に使う値で、構造計算書ではありません。"),
                             tr("胴差・床梁の、曲げ・せん断・たわみの照合（工程 8「上の階の柱を受ける梁（参考）」）に使います。\n材の樹種・等級は、名前から決めつけず、ここで選んだ物だけを使います。\nいちばん上の「ほかの梁（まとめて）」に入れると、下で選んでいない役の梁にも使います。")));
    box->addWidget(timberTable, 1);
    box->addWidget(note(q(timberBefore.value("basis", std::string()))));
    box->addWidget(new DetailNote(tr("「自分の値を入れる」時は、出典（告示の番号・材の規格）も入れます。ヤング係数が無い時、たわみの検証が要る梁は未評価です。"),
                             tr("集成材は、等級の行とラミナの樹種（右から 2 番目）を選びます。曲げには、梁せいに応じた寸法調整係数を自動で乗じます。\n単板積層材（LVL）は、等級の行と、材に表示された水平せん断区分（右から 2 番目）を選びます。\n表に無い材は「自分の値を入れる」で、曲げ Fb・せん断 Fs の基準強度と出典を入れます。\nヤング係数は令・告示第1452号に値が無いので、材の規格や設計の規準の値を出典つきで入れます。たわみの検証が要るのは、梁せい÷支えの間 が 1/12 以下の梁です。")));
    tabs->addTab(page, tr("梁の材"));
  }
  const BeamHolesPage holes = beamHolesPage(doc::beamHolesOf(document));  // lane finishspec1
  tabs->addTab(holes.widget, tr("梁の孔"));
  const WoodJointsPage cuts = woodJointsPage(document);  // lane stdspec3
  tabs->addTab(cuts.widget, tr("継手・仕口"));

  // docs/lanes/uifix.md: each column as wide as its header and its widest cell or choice (at 175 % the roles' and
  // the headers' words were cut), the rest of the width to the last column.
  for (QTableWidget* t : {materials, interior, products, kitchens, postProducts, loadTable, timberTable}) fitColumnsToContents(t);
  // Lane uxreview2: a page taller than a small screen scrolls (the buttons were under the edge at 1280 x 720).
  for (int i = 0; i < tabs->count(); ++i) {
    QWidget* page = tabs->widget(i);
    if (page->minimumSizeHint().height() <= 420) continue;
    const QString title = tabs->tabText(i);
    tabs->removeTab(i);
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(page);
    tabs->insertTab(i, scroll, title);
  }
  // Lane blankwalk5: eleven tabs, and which of them this house still wants: 「まだ」 with how many, 「済」; nothing on those one may leave.
  {
    const auto mark = [tabs](int at, int lacking, bool wanted) {
      if (!wanted || at >= tabs->count()) return;
      tabs->setTabText(at, tabs->tabText(at) + (lacking > 0 ? tr("（まだ）") : tr("（済）")));
    };
    int finishes = 0, finishesLeft = 0;
    for (int r = 0; r < interior->rowCount(); ++r) {
      ++finishes;
      if (cell(interior, r, 1).empty()) ++finishesLeft;
    }
    int loadsLeft = 0;
    for (const auto& p : loadParts) loadsLeft += p.value("from", std::string()) == "none" && p.value("label", std::string()).find("選ぶ時だけ") == std::string::npos;
    bool beams = false, timberLeft = false;
    // Lane codereview21: done when every part the model has takes one (its own, or that of 「ほか…」): one of many given was 「済」.
    for (const auto& p : timberRoles)
      if (p.value("in_model", false) && p.value("role", std::string()) != "default") beams = true, timberLeft = timberLeft || p.value("from", std::string()) == "none";
    const bool framed = !rolesInModel.empty();
    std::set<std::string> given;
    for (const auto& m : doc::Modeler::structuralMaterialsOf(document)) given.insert(m.role);
    int materialsLeft = 0;
    if (!given.count("default"))
      for (const auto& [key, name] : roles) materialsLeft += key != "default" && rolesInModel.count(key) && !given.count(key);
    mark(0, materialsLeft, framed);
    mark(1, finishesLeft, finishes > 0);
    mark(2, groundSource->text().isEmpty(), true);
    mark(3, specSource->text().isEmpty(), true);
    mark(5, fireWanted, true);
    mark(6, postsBefore.use.empty() && ownPosts < steelPosts, steelPosts > 0);
    mark(7, loadsLeft, !loadParts.empty());
    mark(8, timberLeft, beams && framed);
  }
  if (tab >= 0 && tab < tabs->count()) tabs->setCurrentIndex(tab);
  // Lane uxwalk3: opened from a check that lacks one field: that field, in view and ready to type in.
  if (!focus.isEmpty())
    QTimer::singleShot(0, &dialog, [&dialog, tabs, focus] {
      auto* field = dialog.findChild<QWidget*>(focus);
      if (!field) return;
      if (auto* scroll = qobject_cast<QScrollArea*>(tabs->currentWidget())) scroll->ensureWidgetVisible(field, 40, 80);
      field->setFocus(Qt::OtherFocusReason);
    });
  auto* message = new QLabel;
  message->setObjectName(QStringLiteral("structureInputsMessage"));
  message->setWordWrap(true);
  layout->addWidget(message);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Ok)->setText(QObject::tr("構造・材料を決める"));
  layout->addWidget(buttons);
  QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
    std::vector<doc::Modeler::StructuralMaterial> givenMaterials;
    for (int r = 0; r < materials->rowCount(); ++r) {
      doc::Modeler::StructuralMaterial m{cell(materials, r, 0), cell(materials, r, 1), cell(materials, r, 2), cell(materials, r, 3),
                                         cell(materials, r, 4), cell(materials, r, 5)};
      if (m.material.empty() && m.grade.empty() && m.source.empty() && m.moisture.empty() && m.treatment.empty())
        continue;  // an empty row is left out
      if (std::any_of(givenMaterials.begin(), givenMaterials.end(), [&](const auto& other) { return other.role == m.role; })) {
        const auto* role = qobject_cast<const QComboBox*>(materials->cellWidget(r, 0));
        message->setText(tr("「%1」の行が 2 つあります。片方の部材を選び直すか、行を消します").arg(role ? role->currentText() : q(m.role)));
        tabs->setCurrentIndex(0);
        materials->setCurrentCell(r, 1);
        return;
      }
      givenMaterials.push_back(m);
    }
    std::vector<doc::Modeler::InteriorMaterial> givenInterior;
    for (int r = 0; r < interior->rowCount(); ++r) {
      doc::Modeler::InteriorMaterial m{cell(interior, r, 0), cell(interior, r, 1), cell(interior, r, 2), cell(interior, r, 3),
                                       cell(interior, r, 4)};
      if (m.cls.empty() && m.fire.empty()) continue;  // 未入力
      givenInterior.push_back(m);
    }
    doc::FoundationGround g;
    g.surveyMethod = s(surveyMethod->text());
    g.surveyDate = s(surveyDate->text());
    g.soil = s(soil->text());
    g.basis = s(basis->text());
    g.improvement = s(improvement->text());
    g.source = s(groundSource->text());
    {  // Lane ground1: the SWS table, the improvement and the settlement review
      std::string error;
      if (!swsText->toPlainText().trimmed().isEmpty()) {
        nlohmann::json in = {{"text", swsText->toPlainText().toStdString()}};
        bool numOk = false;
        const double base = swsBase->text().toDouble(&numOk);
        if (numOk) in["base_depth_mm"] = base;
        const double step = swsStep->text().toDouble(&numOk);
        if (numOk) in["step_cm"] = step;
        g.sws = doc::normalizeSws(in.dump(), error);
        if (g.sws.empty()) {
          message->setText(tr("SWS の表：%1").arg(QString::fromStdString(error)));
          return;
        }
      }
      if (!impType->currentData().toString().isEmpty()) {
        nlohmann::json in = {{"type", impType->currentData().toString().toStdString()}};
        for (const auto& [key, edit] : impDims)
          if (!edit->text().trimmed().isEmpty()) {
            bool numOk = false;
            const double v = edit->text().toDouble(&numOk);
            if (!numOk) {
              message->setText(tr("地盤改良の寸法は数で入れます"));
              return;
            }
            in[key] = v;
          }
        if (!s(impDesign->text()).empty()) in["design"] = s(impDesign->text());
        g.improvementDetail = doc::normalizeImprovementDetail(in.dump(), error);
        if (g.improvementDetail.empty()) {
          message->setText(tr("地盤改良：%1").arg(QString::fromStdString(error)));
          return;
        }
      }
      if (!s(settleText->text()).empty() || !s(settleSource->text()).empty()) {
        if (s(settleText->text()).empty() || s(settleSource->text()).empty()) {
          message->setText(tr("沈下の検討は、内容とその出どころを両方入れます"));
          return;
        }
        g.settlementReview = nlohmann::json{{"text", s(settleText->text())}, {"source", s(settleSource->text())}}.dump();
      }
    }
    bool ok = true;
    const auto number = [&](QLineEdit* field, const QString& what) -> std::optional<double> {
      const QString t = field->text().trimmed();
      if (t.isEmpty()) return std::nullopt;
      bool good = false;
      const double v = t.toDouble(&good);
      if (!good || !std::isfinite(v)) {
        message->setText(tr("%1 は数で入れます").arg(what));
        ok = false;
      }
      return good ? std::optional<double>(v) : std::nullopt;
    };
    g.allowableKNm2 = number(allowable, tr("長期許容応力度"));
    g.frostDepthMm = number(frost, tr("凍結深度"));
    if (!ok) return;
    doc::StructuralSpecs sp{s(roofing->text()), s(frameMethod->text()), s(joints->text()), s(wallBase->text()),
                            s(decay->text()), s(specSource->text())};
    sp.underfloorVent = vent->currentData().toString().toStdString();  // docs/397
    sp.ventSpacingMm = ventSpacing->value();
    sp.ventAreaCm2 = ventArea->value();
    sp.packingCm2PerM = packing->value();
    sp.rodentGuard = rodent->isChecked();
    sp.rafterTie = s(rafterTie->text());  // lane sheetnotes
    sp.floorNailing = s(floorNailing->text());  // lane structdraw
    sp.beamNotch = s(beamNotch->text());  // lane submitset
    sp.braceNotch = s(braceNotch->text());
    sp.floorBracing = s(floorBracing->text());
    sp.columnNotch = s(columnNotch->text());
    sp.otherColumnJoint = s(otherColumnJoint->text());  // lane housefix2
    sp.atticVent = s(atticVent->text());
    sp.anchorEmbedMm = anchorEmbed->value();  // lane jointdraw1
    sp.anchorWasher = s(anchorWasher->text());
    sp.holdDownDiaMm = holdDownDia->currentData().toDouble();
    sp.holdDownEmbedMm = holdDownEmbed->value();
    sp.holdDownOffsetMm = holdDownOffset->value();
    sp.waterHeater = s(waterHeater->text());
    sp.supplyPipe = s(supplyPipe->text());
    sp.drainPipe = s(drainPipe->text());
    // Each tab that changed: one undo step each; the first refusal stops (the dialog stays open with the reason).
    const auto sameMaterials = [&] {
      const auto before = doc::Modeler::structuralMaterialsOf(modeler_.document());
      if (before.size() != givenMaterials.size()) return false;
      for (std::size_t k = 0; k < before.size(); ++k)
        if (before[k].role != givenMaterials[k].role || before[k].material != givenMaterials[k].material ||
            before[k].grade != givenMaterials[k].grade || before[k].source != givenMaterials[k].source ||
            before[k].moisture != givenMaterials[k].moisture || before[k].treatment != givenMaterials[k].treatment)
          return false;
      return true;
    };
    const auto sameInterior = [&] {
      const auto before = doc::Modeler::interiorMaterialsOf(modeler_.document());
      if (before.size() != givenInterior.size()) return false;
      for (std::size_t k = 0; k < before.size(); ++k)
        if (before[k].name != givenInterior[k].name || before[k].cls != givenInterior[k].cls ||
            before[k].mark != givenInterior[k].mark || before[k].source != givenInterior[k].source ||
            before[k].fire != givenInterior[k].fire)
          return false;
      return true;
    };
    const doc::FoundationGround groundBefore = doc::foundationGroundOf(modeler_.document());
    const doc::StructuralSpecs specsBefore = doc::structuralSpecsOf(modeler_.document());
    const bool groundSame = groundBefore.surveyMethod == g.surveyMethod && groundBefore.surveyDate == g.surveyDate &&
                            groundBefore.soil == g.soil && groundBefore.allowableKNm2 == g.allowableKNm2 &&
                            groundBefore.basis == g.basis && groundBefore.improvement == g.improvement &&
                            groundBefore.frostDepthMm == g.frostDepthMm && groundBefore.source == g.source &&
                            nlohmann::json::parse(groundBefore.sws.empty() ? "{}" : groundBefore.sws, nullptr, false) == nlohmann::json::parse(g.sws.empty() ? "{}" : g.sws, nullptr, false) &&
                            groundBefore.improvementDetail == g.improvementDetail && groundBefore.settlementReview == g.settlementReview;
    const bool specsSame = specsBefore.roofing == sp.roofing && specsBefore.frameMethod == sp.frameMethod &&
                           specsBefore.joints == sp.joints && specsBefore.wallBase == sp.wallBase &&
                           specsBefore.decay == sp.decay && specsBefore.source == sp.source &&
                           specsBefore.underfloorVent == sp.underfloorVent && specsBefore.ventSpacingMm == sp.ventSpacingMm &&
                           specsBefore.ventAreaCm2 == sp.ventAreaCm2 && specsBefore.packingCm2PerM == sp.packingCm2PerM &&
                           specsBefore.rodentGuard == sp.rodentGuard && specsBefore.rafterTie == sp.rafterTie &&
                           specsBefore.waterHeater == sp.waterHeater && specsBefore.supplyPipe == sp.supplyPipe &&
                           specsBefore.drainPipe == sp.drainPipe && specsBefore.floorNailing == sp.floorNailing &&
                           specsBefore.beamNotch == sp.beamNotch && specsBefore.braceNotch == sp.braceNotch &&
                           specsBefore.floorBracing == sp.floorBracing && specsBefore.columnNotch == sp.columnNotch &&
                           specsBefore.otherColumnJoint == sp.otherColumnJoint && specsBefore.atticVent == sp.atticVent &&
                           specsBefore.anchorEmbedMm == sp.anchorEmbedMm && specsBefore.anchorWasher == sp.anchorWasher &&
                           specsBefore.holdDownDiaMm == sp.holdDownDiaMm && specsBefore.holdDownEmbedMm == sp.holdDownEmbedMm &&
                           specsBefore.holdDownOffsetMm == sp.holdDownOffsetMm;
    UndoStep step(modeler_, "Structure Inputs");  // lane mcpaudit2: one OK, one Ctrl+Z; a refused part takes the rest back
    Status status = Status::success();
    // Lane blankwalk5: a refusal speaks of the tab it is about: shown (it was read on another one, whose fields were all right).
    int refusedAt = -1;
    const auto stand = [&](int at) {
      if (!status && refusedAt < 0) refusedAt = at;
    };
    if (status && !sameMaterials()) status = modeler_.setStructuralMaterials(givenMaterials);
    stand(0);
    if (status && !sameInterior()) status = modeler_.setInteriorMaterials(givenInterior);
    stand(1);
    if (status && !groundSame) status = modeler_.setFoundationGround(g);
    stand(2);
    if (status && !specsSame) status = modeler_.setStructuralSpecs(sp);
    stand(3);
    if (status && !(holes.given() == doc::beamHolesOf(modeler_.document()))) status = doc::setBeamHoles(modeler_, holes.given());  // lane finishspec1
    stand(9);
    if (status && !(cuts.given() == doc::woodJointsOf(modeler_.document()))) status = doc::setWoodJoints(modeler_, cuts.given());  // lane stdspec3
    stand(10);
    if (status) {  // docs/382: the joint products, when changed
      std::vector<doc::Modeler::JointProduct> givenProducts;
      for (int r = 0; r < products->rowCount(); ++r) {
        doc::Modeler::JointProduct p{cell(products, r, 0), cell(products, r, 2), cell(products, r, 3)};
        if (!p.product.empty() || !p.source.empty()) givenProducts.push_back(p);
      }
      const auto before = doc::Modeler::jointProductsOf(modeler_.document());
      bool same = before.size() == givenProducts.size();
      for (std::size_t k = 0; same && k < before.size(); ++k)
        same = before[k].mark == givenProducts[k].mark && before[k].product == givenProducts[k].product &&
               before[k].source == givenProducts[k].source;
      if (!same) status = modeler_.setJointProducts(givenProducts);
    }
    stand(4);
    if (status) {  // docs/lanes/fire.md: the fire construction and the kitchens, when changed
      doc::FireEnvelope e;
      e.wall = fireWall->currentData().toString().toStdString();
      e.eave = fireEave->currentData().toString().toStdString();
      e.roof = fireRoof->currentData().toString().toStdString();
      e.building = fireBuilding->currentData().toString().toStdString();
      e.wallCert = s(fireWallCert->text());
      e.eaveCert = s(fireEaveCert->text());
      e.roofCert = s(fireRoofCert->text());
      e.source = s(fireSource->text());
      for (const auto& [room, k] : fireBefore.kitchens) e.kitchens[room] = k;  // rooms not listed now are kept
      for (int r = 0; r < kitchens->rowCount(); ++r) {
        const std::string room = kitchens->item(r, 0)->data(Qt::UserRole).toString().toStdString();
        doc::KitchenFinish k{cell(kitchens, r, 1), cell(kitchens, r, 2)};
        if (k.method.empty() && k.stoveZone.empty()) e.kitchens.erase(room);
        else e.kitchens[room] = k;
      }
      if (doc::fireEnvelopeJson(e) != doc::fireEnvelopeJson(doc::fireEnvelopeOf(modeler_.document())))
        status = modeler_.setFireEnvelope(e);
    }
    stand(5);
    if (status) {  // docs/lanes/permit-gaps.md: the 鋼製束 products, when changed
      std::vector<doc::Modeler::FloorPostProduct> given;
      for (int r = 0; r < postProducts->rowCount(); ++r) {
        const std::string name = cell(postProducts, r, 0), min = cell(postProducts, r, 1), max = cell(postProducts, r, 2),
                          load = cell(postProducts, r, 3), source = cell(postProducts, r, 4);
        if (name.empty() && min.empty() && max.empty() && load.empty() && source.empty()) continue;
        const auto value = [](const std::string& t, double none) {
          bool ok = false;
          const double v = QString::fromStdString(t).toDouble(&ok);
          return t.empty() ? none : ok ? v : std::nan("");
        };
        given.push_back({name, value(min, 0.0), value(max, 0.0), value(load, -1.0), source});
      }
      const std::string use = postUse->currentData().toString().toStdString();
      const auto before = doc::Modeler::floorPostProductsOf(modeler_.document());
      bool same = before.use == use && before.products.size() == given.size();
      for (std::size_t k = 0; same && k < given.size(); ++k)
        same = before.products[k].name == given[k].name && before.products[k].adjustMin == given[k].adjustMin &&
               before.products[k].adjustMax == given[k].adjustMax && before.products[k].loadKn == given[k].loadKn &&
               before.products[k].source == given[k].source;
      if (!same) status = modeler_.setFloorPostProducts(given, use);
    }
    stand(6);
    if (status) {  // Lane loads: the loads' inputs, when changed
      std::vector<std::pair<std::string, doc::LoadChoice>> choices;
      for (int r = 0; r < loadTable->rowCount(); ++r) {
        const std::string key = loadTable->item(r, 0)->data(Qt::UserRole).toString().toStdString();
        const auto* combo = qobject_cast<QComboBox*>(loadTable->cellWidget(r, 1));
        const std::string chosen = combo->currentData().toString().toStdString();
        if (chosen.empty()) continue;  // the default (or nothing)
        doc::LoadChoice c;
        if (chosen == "custom") {
          bool ok = false;
          const std::string text = cell(loadTable, r, 2);
          const double v = QString::fromStdString(text).toDouble(&ok);
          c.value = text.empty() ? -1.0 : ok ? v : std::nan("");
          c.source = cell(loadTable, r, 3);
          if (text.empty()) {
            status = Status::failure(loadTable->item(r, 0)->text().toStdString() + "：「自分の値を入れる」を選んだ時は、値（N/㎡）と出典を入れます");
            break;
          }
        } else {
          c.row = chosen;
        }
        choices.emplace_back(key, c);
      }
      if (status) {
        const auto text = doc::loadInputsText(choices);
        if (!text) status = Status::failure(text.error());
        else if (*text != modeler_.document().settings().loadInputs) status = modeler_.setLoadInputs(*text);
      }
    }
    stand(7);
    if (status) {  // Lane beamcheck: the beams' timber, when changed
      std::vector<std::pair<std::string, doc::BeamTimberChoice>> choices;
      const auto value = [&](int r, int c, const char* what) {
        bool ok = false;
        const std::string text = cell(timberTable, r, c);
        const double v = QString::fromStdString(text).toDouble(&ok);
        if (!text.empty() && !ok) status = Status::failure(timberTable->item(r, 0)->text().toStdString() + "：" + what + " は数で入れます");
        return text.empty() ? -1.0 : v;
      };
      for (int r = 0; r < timberTable->rowCount() && status; ++r) {
        const std::string role = timberTable->item(r, 0)->data(Qt::UserRole).toString().toStdString();
        const auto* combo = qobject_cast<QComboBox*>(timberTable->cellWidget(r, 1));
        const std::string chosen = combo->currentData().toString().toStdString();
        if (chosen.empty()) {
          if (!cell(timberTable, r, 5).empty() || !cell(timberTable, r, 6).empty())
            status = Status::failure(timberTable->item(r, 0)->text().toStdString() + "：ヤング係数は、木材の基準強度を選んだ行に入れます");
          continue;
        }
        doc::BeamTimberChoice c;
        if (chosen == "custom") {
          c.fb = value(r, 2, "Fb");
          c.fs = value(r, 3, "Fs");
          c.source = cell(timberTable, r, 4);
          if (c.fb < 0) c.fb = 0;  // told by beamTimberText
          if (c.fs < 0) c.fs = 0;
        } else {
          c.row = chosen;
          const QString lamina = qobject_cast<QComboBox*>(timberTable->cellWidget(r, 7))->currentData().toString();
          if (lamina.startsWith(QStringLiteral("shear|"))) c.shearClass = lamina.section(QLatin1Char('|'), 1).toStdString();  // lane structfig1
          else c.lamina = lamina.section(QLatin1Char('|'), 0, 0).toStdString();
          c.edgeJointUnrated = lamina.endsWith(QStringLiteral("|unrated"));
          c.bearingClass = qobject_cast<QComboBox*>(timberTable->cellWidget(r, 8))->currentData().toString().toStdString();
          // Lane wood1・wood2: a row without its own Fs (集成材・LVL) takes the person's beside it.
          if (const auto* picked = doc::timberStrengthRow(chosen); picked && picked->fs <= 0) {
            c.fb = value(r, 2, "Fb");
            c.fs = value(r, 3, "Fs");
            c.source = cell(timberTable, r, 4);
          }
        }
        c.e = value(r, 5, "ヤング係数");
        c.eSource = cell(timberTable, r, 6);
        choices.emplace_back(role, c);
      }
      if (status) {
        const auto text = doc::beamTimberText(choices);
        if (!text) status = Status::failure(text.error());
        else if (*text != modeler_.document().settings().beamTimber) status = modeler_.setBeamTimber(*text);
      }
    }
    stand(8);
    if (!status) {
      if (refusedAt >= 0 && refusedAt < tabs->count()) tabs->setCurrentIndex(refusedAt);
      message->setText(userMessage(q(status.message())));
      return;
    }
    step.keep();
    dialog.accept();
  });
  // docs/lanes/uifix.md: as wide as the widest table needs (no side scroll), within the screen.
  // docs/lanes/uifix2.md: measured with the dialog's own style and fonts (the tables on hidden tabs were not polished yet).
  dialog.ensurePolished();
  for (QTableWidget* t : {materials, interior, products, kitchens, postProducts, loadTable, timberTable}) fitColumnsToContents(t);
  int tablesWidth = 0;
  for (const QTableWidget* t : {materials, interior, products, kitchens, postProducts, loadTable, timberTable})
    tablesWidth = std::max(tablesWidth, tableWidthNeeded(t));
  const int screenWidth = screen() ? screen()->availableGeometry().width() * 9 / 10 : 820;
  dialog.resize(std::clamp(tablesWidth + 80, 820, std::max(820, screenWidth)), 560);
  if (dialog.exec() == QDialog::Accepted) setStatus(tr("構造・材料の入力を反映しました（Ctrl+Z で戻せます）"));
}

}  // namespace sbr::app
