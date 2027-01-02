#include "NumberFields.h"  // lane persona1b (G-06)
#include "MainWindow.h"
#include "AiBridge.h"
#include "sbr/doc/FoundationDeep.h"
#include "sbr/ConstructionFoundation.h"
#include "sbr/ConstructionFrame.h"  // lane frameinputs
#include <QScopedValueRollback>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <QPushButton>
#include <QTextBrowser>
#include <QVBoxLayout>
#include <algorithm>
#include <nlohmann/json.hpp>

namespace sbr::app {
using json=nlohmann::json;
bool MainWindow::previewFoundation(const std::string& inputs,const std::string& replace,bool replaceEdited) {
  json args={{"inputs",json::parse(inputs)},{"preview",true},{"expected_revision",modeler_.history().revision()}};
  auto type=args["inputs"].value("type",std::string("strip"));
  // docs/lanes/smallfix4.md: made again with its own inputs ({}): its type from the plan.
  if(!args["inputs"].contains("type") && !replace.empty())
    if(const auto* plan=modeler_.document().find(replace); plan && plan->attributes.count("foundation_plan")) {
      const auto manifest=json::parse(plan->attributes.at("foundation_plan"),nullptr,false);
      if(manifest.is_object() && manifest.contains("inputs")) type=manifest["inputs"].value("type",std::string("strip"));
    }
  const auto title=type=="pads"?tr("束石・独立基礎計画"):type=="mat"?tr("べた基礎計画"):tr("布基礎計画");
  if(!replace.empty()) args["replace"]=replace;
  if(replaceEdited) args["on_modified"]="replace";
  const auto trial=json::parse(aiBridge_->executeForPerson(json{{"command","generate_foundation"},{"args",args}}.dump()));
  if(!trial.value("ok",false)) { lastError_=QString::fromStdString(trial.value("error",std::string("基礎を生成できません")));return false; }
  const double volume=trial["result"]["generated_parts_volume_m3"].get<double>();
  args["preview"]=false;args.erase("expected_revision");
  const json request={{"command","propose"},{"args",{{"description",title.toStdString()},
      {"commands",json::array({{{"command","generate_foundation"},{"args",args}}})}}}};
  const QScopedValueRollback<bool> person(personAsks_, true);  // docs/lanes/uxreview1.md: not 「AI の提案」
  const auto response=json::parse(aiBridge_->executeForPerson(request.dump()));
  if(!response.value("ok",false)) { lastError_=QString::fromStdString(response.value("error",std::string("プレビューできません")));return false; }
  lastError_.clear();
  proposalLabel_->setText(tr("%1 — コンクリート %2 m³（計画形状）。「適用」／「却下」").arg(title).arg(volume,0,'f',3));
  if (viewport_->planCut()) viewport_->unlockView();  // lane uxwalk1: in a plan it lay under the floor, with nothing to look at
  setStatus(tr("%1をプレビューしています。地盤・構造・配筋等は未照査です。確認して「適用」を押します").arg(title));
  return true;
}

void MainWindow::showFoundationDialog() {
  showFoundationDialogFor(false);
}
void MainWindow::showFoundationPadsDialog() {
  showFoundationDialogFor(true);
}
void MainWindow::showFoundationMatDialog() {
  showFoundationDialogFor(false,true);
}
// Strip and mat share the sill-based dialog (a type choice); pads have their own.
void MainWindow::showFoundationDialogFor(bool pads,bool mat) {
  const auto openedRevision=modeler_.history().revision();
  QDialog dialog(this);dialog.setObjectName(QStringLiteral("foundationDialog"));
  dialog.setWindowTitle(pads?tr("束石・独立基礎計画（床束・柱から）"):tr("布基礎・べた基礎計画（土台から作成・作り直し）"));dialog.resize(780,720);
  auto* layout=new QVBoxLayout(&dialog);
  auto* notice=new QLabel(pads?tr("選択した実在する床束・柱の下面から、束石・独立基礎の計画形状を作ります。\n"
      "寸法は仮の計画値です。地盤・支持力・凍結・構造・配筋・アンカー等は未照査です。\n"
      "未選定の床束の目印は対象外です。既存基礎と重なる配置は避け、支持先一覧で未検出の床束を選びます。"):
      tr("実在する土台から基礎のコンクリート形状を作ります。布基礎は立上りと底盤、べた基礎は立上りと外周の内側の耐圧盤です。\n"
      "初期寸法は計画用です。地盤・支持力・構造・配筋・凍結深度・防湿・換気は未照査です。\n"
      "対象は指定した土台の下のみ。べた基礎は外周の土台が一周つながっている必要があります。"),&dialog);
  notice->setWordWrap(true);layout->addWidget(notice);
  auto* form=new QFormLayout;
  auto* plans=new QComboBox(&dialog);plans->setObjectName(QStringLiteral("foundationPlan"));plans->addItem(tr("新規"),QString());
  auto* kind=new QComboBox(&dialog);kind->setObjectName(QStringLiteral("foundationType"));
  kind->addItem(tr("布基礎（立上り＋底盤）"),QStringLiteral("strip"));kind->addItem(tr("べた基礎（立上り＋耐圧盤）"),QStringLiteral("mat"));
  kind->setCurrentIndex(mat?1:0);kind->setVisible(!pads);
  auto* frames=new QComboBox(&dialog);frames->setObjectName(QStringLiteral("foundationSourceFrame"));
  const json initialSources=selection_;
  json selectedSources=initialSources;
  frames->addItem(pads?tr("選択した実部材の床束・柱"):tr("現在選択した土台（グループを除く）"),QString());
  if(pads) frames->addItem(tr("この計画に保存した参照部材"),QString());
  for(const auto& o:modeler_.document().objects()) {
    if(o.attributes.count("foundation_plan") && (json::parse(o.attributes.at("foundation_plan"))["inputs"].value("type",std::string("strip"))=="pads")==pads)
      plans->addItem(QString::fromStdString(o.name),QString::fromStdString(o.id));
    const auto* group=std::get_if<doc::GroupNode>(&o.recipe.base);
    if(!pads && group && (!group->constructionFrame.empty() || (selection_.size()==1 && selection_[0]==o.id)))
      frames->addItem(QString::fromStdString(o.name),QString::fromStdString(o.id));
  }
  // Lane uxwalk1: with a wall (or anything but a sill) selected, 「現在選択した土台」 had none: refused with an id, the window gone.
  const auto noSillSelected=[this]{ return std::none_of(selection_.begin(),selection_.end(),[this](const doc::ObjectId& id){
    const auto* o=modeler_.document().find(id);
    const auto kindOf=o?o->attributes.find("kind"):std::map<std::string,std::string>::const_iterator();
    return o && kindOf!=o->attributes.end() && kindOf->second=="sill";}); };
  if(!pads && frames->count()>1 && noSillSelected()) frames->setCurrentIndex(1);
  for(int i=1;i<frames->count();++i) if(selection_.size()==1 && frames->itemData(i).toString().toStdString()==selection_[0]) frames->setCurrentIndex(i);
  form->addRow(tr("基礎計画"),plans);if(!pads) form->addRow(tr("種別"),kind);form->addRow(pads?tr("対象の床束・柱"):tr("対象の土台"),frames);
  // Lane pile3 (docs/lanes/pile3.md): the plan's piles (基礎ぐい) in one line, and the way to their panel and tool.
  auto* pileSummaryLabel=new QLabel(&dialog);pileSummaryLabel->setObjectName(QStringLiteral("foundationPilesSummary"));pileSummaryLabel->setWordWrap(true);
  auto* pileOpen=new QPushButton(tr("杭の画面を開く..."),&dialog);pileOpen->setObjectName(QStringLiteral("foundationPilesOpen"));
  pileOpen->setToolTip(tr("この基礎の杭を、図でクリックして置く・動かす・消す画面と、仕様・照合の欄を開きます"));
  auto* pileRow=new QHBoxLayout;pileRow->addWidget(pileSummaryLabel,1);pileRow->addWidget(pileOpen);
  form->addRow(tr("杭（基礎ぐい）"),pileRow);
  doc::ObjectId pilesFor;
  connect(pileOpen,&QPushButton::clicked,&dialog,[&]{ pilesFor=plans->currentData().toString().toStdString();dialog.reject(); });
  auto number=[&](const QString& name,double value,double minimum,double maximum) {
    auto* spin=new NumberSpinBox(NumberSpinBox::Kind::Plain, &dialog);spin->setObjectName(name);spin->setRange(minimum,maximum);spin->setDecimals(1);spin->setValue(value);return spin;
  };
  auto* stemWidth=number("foundationStemWidth",150,1,10000);
  auto* stemHeight=number("foundationStemHeight",600,1,10000);
  auto* footWidth=number("foundationFootWidth",pads?300:450,1,10000);
  auto* footHeight=number("foundationFootHeight",150,1,10000);
  auto* padDepth=number("foundationPadDepth",300,1,10000);padDepth->setVisible(pads);
  auto* packing=number("foundationPacking",20,0,1000);
  auto* top=number("foundationTop",400,-1000000,1000000);
  auto* slabThickness=number("foundationSlabThickness",150,1,10000);
  auto* edgeWidth=number("foundationEdgeWidth",300,1,10000);
  auto* edgeDepth=number("foundationEdgeDepth",150,0,10000);
  auto* innerWidth=number("foundationInnerWidth",300,1,10000);
  auto* innerDepth=number("foundationInnerDepth",0,0,10000);
  // docs/lanes/smallfix3.md: the 防湿コンクリート (土間) of a strip foundation; 0 = none.
  auto* dampProof=number("foundationDampProof",0,0,1000);
  auto* dampProofLabel=new QLabel(tr("防湿コンクリート（土間）の厚さ mm"),&dialog);
  const auto dampProofTip=tr("布基礎の立上りの内側を、底盤の上から この厚さで埋めます（0 で作りません）。\n"
                             "鋼製束はこの上に立ちます（工程 8「土台・柱の支え」）。下の砕石・防湿フィルム・地盤面との高さは確認していません");
  for(QWidget* w:std::initializer_list<QWidget*>{dampProofLabel,dampProof}) w->setToolTip(dampProofTip);
  auto* passages=new QLineEdit(&dialog);passages->setObjectName(QStringLiteral("foundationPassages"));
  passages->setPlaceholderText(tr("例：1500,1000; 4500,2730（内部立上りの上の点 X,Y mm）"));
  passages->setToolTip(tr("掘り下げた所の段差の壁の人通口は、ここには出ません（そのまま残ります）。ツール › 基礎 › 配筋・人通口 で入れます・直します"));
  auto* passageWidth=number("foundationPassageWidth",600,1,8000);
  auto* passageHeight=number("foundationPassageHeight",330,1,2000);
  stemWidth->setVisible(!pads);stemHeight->setVisible(!pads);packing->setVisible(!pads);
  auto* stemHeightLabel=new QLabel(&dialog);
  if(!pads) {form->addRow(tr("立上り幅 mm"),stemWidth);form->addRow(stemHeightLabel,stemHeight);}
  auto* footWidthLabel=new QLabel(pads?tr("束石の幅（世界X）mm"):tr("底盤幅 mm"),&dialog);
  form->addRow(footWidthLabel,footWidth);
  if(pads) form->addRow(tr("束石の奥行（世界Y）mm"),padDepth);
  auto* footHeightLabel=new QLabel(pads?tr("束石の高さ mm"):tr("底盤厚 mm"),&dialog);
  form->addRow(footHeightLabel,footHeight);
  if(!pads) form->addRow(dampProofLabel,dampProof);
  else {dampProofLabel->hide();dampProof->hide();}
  auto* slabLabel=new QLabel(tr("耐圧盤の厚さ mm"),&dialog);
  auto* edgeLabel=new QLabel(tr("外周の根入れ部 幅・深さ mm"),&dialog);
  const auto edgeTip=tr("外周の立上りの下に、耐圧盤の下面から下へ作る帯（根入れ部）。深さは耐圧盤の下面から。0 で作りません。\n"
                        "地盤面からの根入れ深さ・凍結深度は確認していません");
  for(QWidget* w:std::initializer_list<QWidget*>{edgeLabel,edgeWidth,edgeDepth}) w->setToolTip(edgeTip);
  auto* innerLabel=new QLabel(tr("内部の地中梁 幅・深さ mm"),&dialog);
  const auto innerTip=tr("内部の立上りの下に、耐圧盤の下面から下へ作る帯（地中梁）。深さ 0 で作りません（初期値）。\n"
                         "耐圧盤の外にはみ出す分と外周の根入れ部との重なりは除きます。断面・配筋は確認していません");
  for(QWidget* w:std::initializer_list<QWidget*>{innerLabel,innerWidth,innerDepth}) w->setToolTip(innerTip);
  auto* innerSize=new QHBoxLayout;innerSize->addWidget(innerWidth);innerSize->addWidget(innerDepth);
  auto* edgeSize=new QHBoxLayout;edgeSize->addWidget(edgeWidth);edgeSize->addWidget(edgeDepth);
  auto* passagesLabel=new QLabel(tr("人通口の位置"),&dialog);
  auto* passageSizeLabel=new QLabel(tr("人通口の幅・高さ mm"),&dialog);
  auto* passageSize=new QHBoxLayout;passageSize->addWidget(passageWidth);passageSize->addWidget(passageHeight);
  // Lane ownerans1 (the owner's answer 2026-12-16, 人通口「必要なら入れて」): the passages added so every underfloor
  // compartment is reached (passages_auto, on by default), each with the reinforcement of the ones given by hand (else the
  // default: 横筋 D13 両側 550・斜め筋 D10 定着 400, a practice's value: 告示1347号 has none for a 人通口).
  auto* passagesAuto=new QCheckBox(tr("床下の区画が全部つながるまで人通口を足す（足した人通口にも補強を入れる）"),&dialog);
  passagesAuto->setObjectName(QStringLiteral("foundationPassagesAuto"));passagesAuto->setChecked(true);
  passagesAuto->setToolTip(tr("内部の立上りで仕切られた床下の区画を、点検で回れるように人通口でつなぎます（柱を避けた区間の中ほど、幅・高さは上の値）。\n"
                              "足した人通口の補強は、手で入れた人通口の補強と同じ（無ければ 横筋 D13 両側 550・斜め筋 D10 定着 400：慣行の目安。告示1347号に人通口の値はありません）。\n"
                              "切ると、上の位置の人通口だけになります"));
  if(!pads) {form->addRow(slabLabel,slabThickness);form->addRow(edgeLabel,edgeSize);form->addRow(innerLabel,innerSize);
    form->addRow(passagesLabel,passages);form->addRow(passageSizeLabel,passageSize);form->addRow(passagesAuto);}
  else {passagesAuto->hide();for(QLayout* l:std::initializer_list<QLayout*>{innerSize,edgeSize,passageSize}) delete l;  // lane memgrow1: in no form, they were left behind
    for(QWidget* w:std::initializer_list<QWidget*>{slabLabel,slabThickness,edgeLabel,edgeWidth,edgeDepth,innerLabel,innerWidth,innerDepth,
                                                      passagesLabel,passages,passageSizeLabel,passageWidth,passageHeight,stemHeightLabel}) w->hide();}
  // (lane gui2 placed this choice too: one check box, above, since the merge of lane ownerans1)
  // docs/lanes/porch2.md (例題I 抜-6・抜-7・抜-8): the interior stems' own size, and the porches' post footings and terraces.
  auto* innerStemWidth=number("foundationInnerStemWidth",0,0,600);innerStemWidth->setSpecialValueText(tr("外周と同じ"));
  auto* innerStemHeight=number("foundationInnerStemHeight",0,0,10000);innerStemHeight->setSpecialValueText(tr("外周と同じ"));
  auto* innerStemSize=new QHBoxLayout;innerStemSize->addWidget(innerStemWidth);innerStemSize->addWidget(innerStemHeight);
  auto* innerStemLabel=new QLabel(tr("内部の立上り 幅・高さ mm"),&dialog);
  innerStemLabel->setToolTip(tr("外周でない立上り（家の中を仕切る立上り）の幅と高さ。0 は外周と同じ。べた基礎の高さは耐圧盤の上から"));
  auto* porchFootings=new QCheckBox(tr("ポーチ・スロープの柱の基礎とテラス基礎も作る"),&dialog);
  porchFootings->setObjectName(QStringLiteral("foundationPorchFootings"));
  porchFootings->setToolTip(tr("ポーチ・スロープ（戸を選んで属性の「この扉にポーチを付ける...」で作った物）の独立柱の下に独立基礎、床の下にテラス基礎を作ります。杭をその下に置けます"));
  auto* postFootWidth=number("foundationPostFootingWidth",600,150,3000);auto* postFootDepth=number("foundationPostFootingDepth",400,100,3000);
  auto* postFootSize=new QHBoxLayout;postFootSize->addWidget(postFootWidth);postFootSize->addWidget(postFootDepth);
  auto* postFootLabel=new QLabel(tr("独立柱の基礎 幅・GL からの深さ mm"),&dialog);
  auto* terraceThick=number("foundationTerraceThickness",150,50,1000);auto* terraceEdge=number("foundationTerraceEdgeDepth",250,0,3000);
  auto* terraceSize=new QHBoxLayout;terraceSize->addWidget(terraceThick);terraceSize->addWidget(terraceEdge);
  auto* terraceLabel=new QLabel(tr("テラス基礎 厚さ・縁の深さ mm"),&dialog);
  if(!pads) {form->addRow(innerStemLabel,innerStemSize);form->addRow(porchFootings);form->addRow(postFootLabel,postFootSize);
    form->addRow(terraceLabel,terraceSize);}
  else {for(QLayout* l:std::initializer_list<QLayout*>{innerStemSize,postFootSize,terraceSize}) delete l;  // lane memgrow1
    for(QWidget* w:std::initializer_list<QWidget*>{innerStemLabel,innerStemWidth,innerStemHeight,porchFootings,postFootLabel,postFootWidth,
                                                   postFootDepth,terraceLabel,terraceThick,terraceEdge}) w->hide();}
  {
    bool anyPorch=false;
    for(const auto& o:modeler_.document().objects()) { const auto k=o.attributes.find("kind"); anyPorch|=k!=o.attributes.end() && k->second=="porch"; }
    porchFootings->setEnabled(anyPorch);
    if(!anyPorch) porchFootings->setText(tr("ポーチ・スロープの柱の基礎とテラス基礎も作る（ポーチがありません）"));
  }
  // Show the fields of the chosen type; the mat stem height is its rise above the slab top.
  auto showType=[=]{
    if(pads) return;
    const bool isMat=kind->currentData().toString()==QStringLiteral("mat");
    stemHeightLabel->setText(isMat?tr("立上り高さ（耐圧盤の上から）mm"):tr("立上り高さ mm"));
    for(QWidget* w:std::initializer_list<QWidget*>{footWidthLabel,footWidth,footHeightLabel,footHeight,dampProofLabel,dampProof}) w->setVisible(!isMat);
    for(QWidget* w:std::initializer_list<QWidget*>{slabLabel,slabThickness,edgeLabel,edgeWidth,edgeDepth,innerLabel,innerWidth,innerDepth}) w->setVisible(isMat);
    // Lane rebarloft: a strip foundation's 人通口 too (cut from the stem's top down); the reinforcement in 配筋・人通口.
    for(QWidget* w:std::initializer_list<QWidget*>{passagesLabel,passages,passageSizeLabel,passageWidth,passageHeight}) w->setVisible(true);
  };
  auto typeDefaults=[=]{
    // Planning placeholders per type (not design values); a loaded plan overwrites them.
    if(!pads) stemHeight->setValue(kind->currentData().toString()==QStringLiteral("mat")?400:600);
    showType();
  };
  connect(kind,qOverload<int>(&QComboBox::currentIndexChanged),&dialog,typeDefaults);typeDefaults();
  if(!pads) form->addRow(tr("土台下のパッキン高さ mm"),packing);
  auto* automatic=new QCheckBox(pads?tr("各床束・柱の下面に天端を合わせる"):tr("土台下面−パッキンで基礎天端を算出"),&dialog);automatic->setChecked(true);
  automatic->setObjectName(QStringLiteral("foundationAutomaticTop"));form->addRow(automatic);
  auto* topLabel=new QLabel(tr("基礎天端（世界Z）mm"),&dialog);form->addRow(topLabel,top);
  auto visibility=[=]{ top->setVisible(!automatic->isChecked());topLabel->setVisible(!automatic->isChecked()); };
  connect(automatic,&QCheckBox::toggled,&dialog,visibility);visibility();
  auto* overwrite=new QCheckBox(tr("手編集した基礎も置換する（プレビューで確認）"),&dialog);
  overwrite->setObjectName(QStringLiteral("foundationReplaceEdited"));form->addRow(overwrite);
  layout->addLayout(form);
  auto* report=new QTextBrowser(&dialog);report->setObjectName(QStringLiteral("foundationReport"));layout->addWidget(report,1);
  auto refreshReport=[&] {
    const auto id=plans->currentData().toString().toStdString();
    if(id.empty()) { report->setPlainText(tr("新規計画はプレビューで形状とコンクリート量を確認できます。基礎は文書直下の独立グループに作成します。"));return; }
    const auto result=construction::checkFoundation(modeler_.document(),json{{"foundation",id}}.dump());
    if(!result) { report->setPlainText(QString::fromStdString(result.error()));return; }
    const auto p=json::parse(*result)["plans"][0];
    QStringList text;
    const auto state=p["status"].get<std::string>();
    text<<tr("状態：%1").arg(state=="current"?tr("参照部材・生成形状に変更なし（構造の合否ではありません）"):
        state=="needs_regeneration"?tr("参照部材の変更あり・再生成が必要"):state=="modified"?tr("基礎に手編集あり"):tr("参照部材がない・未対応"));
    text<<(p["top_z"].is_number()?tr("基礎天端 Z=%1 mm").arg(p["top_z"].get<double>()):tr("基礎天端：各部材の下面に合わせた高さ"));
    if(p["generated_parts_volume_m3"].is_number()) text<<tr("コンクリート %1 m³").arg(p["generated_parts_volume_m3"].get<double>(),0,'f',3);
    for(const auto& [role,q]:p["quantities"].items()) text<<tr("%1：%2 m³／連続体 %3 個").arg(
        role=="foundation_stem"?tr("立上り"):role=="foundation_pad"?tr("束石・独立基礎"):role=="foundation_slab"?tr("耐圧盤"):role=="foundation_edge_footing"?tr("外周の根入れ部"):role=="foundation_ground_beam"?tr("内部の地中梁"):role=="foundation_damp_proof"?tr("防湿コンクリート（土間）"):role=="foundation_earth_floor"?tr("土間コンクリート"):role=="foundation_earth_fill"?tr("土間下の埋め戻し（コンクリートの量に入れていません）"):role=="foundation_post_footing"?tr("独立柱の基礎"):role=="foundation_terrace"?tr("テラス基礎"):role=="foundation_step"?tr("基礎の段差（壁と斜めの打ち増し）"):tr("底盤")).arg(q["volume_m3"].get<double>(),0,'f',3).arg(q["solids"].get<int>());
    for(const auto& deep:doc::deepFoundations(modeler_.document()))  // lane refbuild6
      if(deep.plan==id) text<<tr("掘り下げた所%1：%2 mm 下げる。%3").arg(deep.roomName.empty()?QString():tr("（%1）").arg(QString::fromStdString(deep.roomName)))
          .arg(deep.depth,0,'f',0).arg(QString::fromStdString(doc::deepQuantityWords(modeler_.document(),deep)));
    for(const auto& s:p["sources"]) {
      text<<tr("%1：部材下面から基礎天端 %2 mm").arg(QString::fromStdString(s["name"])).arg(s["packing_gap_mm"].get<double>(),0,'f',1);
      if(s["packing_gap_matches"]==false) text<<(pads?tr("  要確認：部材下面と基礎天端が一致しません。"):tr("  要確認：設定したパッキン高さと一致しません。"));
    }
    for(const auto& reason:p["reasons"]) text<<QString::fromStdString(reason);
    text<<tr("地盤・構造・配筋・開口等の設計確認は含みません。");report->setPlainText(text.join(QStringLiteral("\n")));
  };
  double loadedPassageWidth=-1,loadedPassageHeight=-1;  // lane mcpaudit2: as the boxes were filled
  json loadedPassages=json::array();  // lane rebarloft: their from / reinforcement kept when the positions are kept
  // Lane frameinputs (例題I 抜-1): a new plan's packing starts at the gap its frame leaves (the frame's 基礎パッキン).
  auto framePackingDefault=[&] {
    if(pads || !plans->currentData().toString().isEmpty()) return;
    doc::ObjectId from=frames->currentData().toString().toStdString();
    if(from.empty() && !selectedSources.empty() && selectedSources.is_array()) from=selectedSources.front().get<std::string>();
    if(from.empty()) return;
    if(const auto gap=construction::framePacking(modeler_.document(),from); gap && *gap>=0 && *gap<=100) packing->setValue(*gap);
  };
  connect(frames,qOverload<int>(&QComboBox::currentIndexChanged),&dialog,[&]{framePackingDefault();});
  auto loadPlan=[&] {
    const auto id=plans->currentData().toString().toStdString();overwrite->setChecked(false);loadedPassages=json::array();
    kind->setEnabled(id.empty());  // a plan keeps its type; make a new plan for another type
    pileOpen->setEnabled(!id.empty());  // lane pile3
    pileSummaryLabel->setText(id.empty()?tr("基礎を作った後に、杭の画面で杭を置けます"):pileSummary(id));
    if(id.empty()) { selectedSources=initialSources;if(pads) frames->setCurrentIndex(0);framePackingDefault();refreshReport();return; }
    const auto* root=modeler_.document().find(id);if(!root) return;
    const auto manifest=json::parse(root->attributes.at("foundation_plan"));const auto& in=manifest["inputs"];
    if(in.contains("frame")) {
      const auto sourceId=QString::fromStdString(in["frame"]);
      int index=frames->findData(sourceId);
      if(index<0) {
        const auto* source=modeler_.document().find(in["frame"].get<std::string>());
        frames->addItem(source?QString::fromStdString(source->name):tr("参照グループなし（対象を選び直します）"),sourceId);
        index=frames->count()-1;
      }
      frames->setCurrentIndex(index);
    }
    else { selectedSources=in["sources"];frames->setCurrentIndex(pads?1:0); }
    if(pads) {footWidth->setValue(in["width"]);padDepth->setValue(in["depth"]);footHeight->setValue(in["height"]);}
    else {
      const bool isMat=in.value("type",std::string("strip"))=="mat";
      { const QSignalBlocker block(kind);kind->setCurrentIndex(isMat?1:0); }showType();
      stemWidth->setValue(in["stem_width"]);stemHeight->setValue(in["stem_height"]);packing->setValue(in["packing_mm"]);
      {
        QStringList points;
        loadedPassages=in.value("passages",json::array());
        passagesAuto->setChecked(in.value("passages_auto",true));
        for(const auto& p:loadedPassages) {
          if(p.value("auto",false)) continue;  // lane ownerans1: an added one is made again from the stems, not kept as given
          if(p.value("from",std::string())=="step") continue;  // lane stepcrawl1: kept as it is; changed in 配筋・人通口
          points<<QStringLiteral("%1,%2").arg(p["at"][0].get<double>()).arg(p["at"][1].get<double>());
          passageWidth->setValue(p["width"]);passageHeight->setValue(p["height"]);
        }
        loadedPassageWidth=passageWidth->value();loadedPassageHeight=passageHeight->value();
        passages->setText(points.join(QStringLiteral("; ")));
      }
      if(isMat) {
        slabThickness->setValue(in["slab_thickness"]);
        edgeWidth->setValue(in.value("edge_width",300.0));edgeDepth->setValue(in.value("edge_depth",150.0));
        innerWidth->setValue(in.value("inner_width",300.0));innerDepth->setValue(in.value("inner_depth",0.0));
      } else {footWidth->setValue(in["footing_width"]);footHeight->setValue(in["footing_thickness"]);
        dampProof->setValue(in.value("damp_proof_thickness",0.0));}
    }
    if(!pads) {  // docs/lanes/porch2.md
      innerStemWidth->setValue(in.value("inner_stem_width",0.0));innerStemHeight->setValue(in.value("inner_stem_height",0.0));
      porchFootings->setChecked(in.contains("porch_footings"));
      const auto pf=in.value("porch_footings",json::object());
      postFootWidth->setValue(pf.value("post",json::object()).value("width",600.0));postFootDepth->setValue(pf.value("post",json::object()).value("depth",400.0));
      terraceThick->setValue(pf.value("terrace",json::object()).value("thickness",150.0));
      terraceEdge->setValue(pf.value("terrace",json::object()).value("edge_depth",250.0));
    }
    automatic->setChecked(!in.contains("top_z"));if(manifest["top_z"].is_number()) top->setValue(manifest["top_z"]);refreshReport();
  };
  connect(plans,qOverload<int>(&QComboBox::currentIndexChanged),&dialog,[&]{loadPlan();});
  for(int i=1;i<plans->count();++i) if(selection_.size()==1 && plans->itemData(i).toString().toStdString()==selection_[0]) plans->setCurrentIndex(i);
  loadPlan();
  auto* buttons=new QDialogButtonBox(QDialogButtonBox::Cancel,&dialog);
  buttons->button(QDialogButtonBox::Cancel)->setText(tr("キャンセル"));
  auto* preview=buttons->addButton(tr("プレビュー"),QDialogButtonBox::AcceptRole);preview->setObjectName(QStringLiteral("foundationPreview"));
  auto* inspect=buttons->addButton(tr("検査・数量を更新"),QDialogButtonBox::ActionRole);inspect->setObjectName(QStringLiteral("foundationInspect"));
  connect(inspect,&QPushButton::clicked,&dialog,refreshReport);
  connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
  connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{
    if(!pads && plans->currentData().toString().isEmpty() && frames->currentData().toString().isEmpty() && noSillSelected()) {  // lane uxwalk1
      report->setPlainText(tr("土台が選ばれていません。「対象の土台」で木造架構を選ぶか、キャンセルして土台を選んでから開きます（架構がまだ無い時は、先に壁から架構を作ります）。"));
      return;
    }
    dialog.accept();
  });layout->addWidget(buttons);
  if(dialog.exec()!=QDialog::Accepted) {
    if(!pilesFor.empty()) { showFoundationPilesPanel(pilesFor);startPilePlacing(pilesFor); }  // lane pile3
    return;
  }
  if(modeler_.history().revision()!=openedRevision) { reportError(tr("モデルが変更されました。基礎の設定を開き直します"));return; }
  json inputs={{"stem_width",stemWidth->value()},{"stem_height",stemHeight->value()},
      {"footing_width",footWidth->value()},{"footing_thickness",footHeight->value()},{"packing_mm",packing->value()}};
  // 0 removes it (merge-patch null), so a plan made before keeps the same inputs when nothing is chosen.
  if(!pads) inputs["damp_proof_thickness"]=dampProof->value()>0?json(dampProof->value()):json();
  json list=json::array();
  if(!pads) for(const auto& item:passages->text().split(QLatin1Char(';'),Qt::SkipEmptyParts)) {
    if(item.trimmed().isEmpty()) continue;
    const auto xy=item.split(QRegularExpression(QStringLiteral("[,\\s]+")),Qt::SkipEmptyParts);
    bool okX=false,okY=false;const double x=xy.value(0).toDouble(&okX),y=xy.value(1).toDouble(&okY);
    if(xy.size()!=2 || !okX || !okY) { reportError(tr("人通口の位置は「X,Y」をセミコロンで区切って入力します: %1").arg(item.trimmed()));return; }
    json p={{"at",{x,y}},{"width",passageWidth->value()},{"height",passageHeight->value()}};
    // lane rebarloft: a passage kept where it was keeps its cutting way and its reinforcement (配筋・人通口 の画面の値).
    for(const auto& old:loadedPassages)
      if(std::abs(old["at"][0].get<double>()-x)<0.5 && std::abs(old["at"][1].get<double>()-y)<0.5)
      {
        for(const char* key:{"from","reinforcement"}) if(old.contains(key)) p[key]=old[key];
        // Lane mcpaudit2: one box for all of them; a passage with a size of its own keeps it while the box is not changed.
        if(std::abs(passageWidth->value()-loadedPassageWidth)<1e-9 && old.contains("width")) p["width"]=old["width"];
        if(std::abs(passageHeight->value()-loadedPassageHeight)<1e-9 && old.contains("height")) p["height"]=old["height"];
      }
    list.push_back(p);
  }
  // Lane stepcrawl1: the 人通口 in the walls of the steps go on as they are (their own size and height: 配筋・人通口 の画面).
  if(!pads && !plans->currentData().toString().isEmpty())
    for(const auto& p:loadedPassages) if(p.value("from",std::string())=="step") list.push_back(p);
  if(!pads && kind->currentData().toString()!=QStringLiteral("mat")) inputs["passages"]=list.empty()?json():list;  // lane rebarloft
  if(!pads && kind->currentData().toString()==QStringLiteral("mat")) {
    inputs={{"type","mat"},{"stem_width",stemWidth->value()},{"stem_height",stemHeight->value()},
            {"slab_thickness",slabThickness->value()},{"edge_width",edgeWidth->value()},{"edge_depth",edgeDepth->value()},
            {"inner_width",innerWidth->value()},{"inner_depth",innerDepth->value()},
            {"packing_mm",packing->value()},{"passages",list}};
  }
  if(!pads) inputs["passages_auto"]=passagesAuto->isChecked()?json():json(false);  // lane ownerans1 (null: the default, on)
  if(!pads) {  // docs/lanes/porch2.md: 0 / unticked removes them (merge-patch null)
    inputs["inner_stem_width"]=innerStemWidth->value()>0?json(innerStemWidth->value()):json();
    inputs["inner_stem_height"]=innerStemHeight->value()>0?json(innerStemHeight->value()):json();
    inputs["porch_footings"]=porchFootings->isChecked()
      ?json{{"post",{{"width",postFootWidth->value()},{"depth",postFootDepth->value()}}},
            {"terrace",{{"thickness",terraceThick->value()},{"edge_depth",terraceEdge->value()}}}}:json();
  }
  const auto source=frames->currentData().toString().toStdString();
  if(pads) inputs={{"type","pads"},{"width",footWidth->value()},{"depth",padDepth->value()},{"height",footHeight->value()}};
  if(pads) inputs["sources"]=frames->currentIndex()==0?initialSources:selectedSources;
  else if(source.empty()) { inputs["sources"]=selectedSources;inputs["frame"]=nullptr; }
  else { inputs["frame"]=source;inputs["sources"]=nullptr; }
  inputs["top_z"]=automatic->isChecked()?json():json(top->value());
  // merge-patch null removes a previous manual height when switching to auto.
  const auto replace=plans->currentData().toString().toStdString();
  if(!previewFoundation(inputs.dump(),replace,overwrite->isChecked())) reportError(lastError_);
}
}
