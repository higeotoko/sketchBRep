#include "NumberFields.h"  // lane persona1b (G-06)
#include "ElidedLabel.h"
#include "PropertiesPanel.h"
#include "MeaningColors.h"

#include "FlowRow.h"  // lane uxwalk1
#include "FoldSection.h"  // lane uilayout1
#include "InputLinks.h"
#include "ListNames.h"  // lane guifix4
#include "Messages.h"
#include "DetailInputsDialog.h"  // lane partdetail2
#include "sbr/doc/StairWork.h"  // lane codereview19
#include "sbr/doc/WoodJointPlaces.h"  // lane jointsize1
#include "sbr/doc/EntrancePlatform.h"

#include <QSignalBlocker>
#include <QPointer>

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <set>

#include <QAbstractItemView>
#include <QColorDialog>
#include <QComboBox>
#include <QTimer>
#include <QDoubleSpinBox>
#include <QCheckBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QIcon>
#include <QPixmap>
#include <QMenu>
#include <QLineEdit>
#include <QSpinBox>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSplitter>
#include <QCompleter>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <nlohmann/json.hpp>
#include "sbr/Units.h"
#include "sbr/WallTypes.h"
#include "sbr/doc/SmokeWindowless.h"  // lane energyfix
#include "sbr/doc/RoofBoards.h"  // lane panelfix2
#include "sbr/doc/RoofLayers.h"  // docs/lanes/rooflayers.md
#include "sbr/doc/SlopedCeiling.h"  // lane nobori4
#include <QLocale>
#include "sbr/doc/Roofing.h"     // docs/lanes/smallrules.md
#include "FittingExtrasRow.h"  // lane fittings1
#include "sbr/FittingExtras.h"  // lane fittings1
#include "sbr/OpeningSymbols.h"
#include "sbr/FrameJoints.h"  // lane frame238 (B)
#include "sbr/doc/BeamCheck.h"  // base500: columnHeadShort
#include "sbr/BearingWall.h"  // lane bearingwall (M-5)
#include "BearingWallKindRows.h"  // lane gui2
#include <memory>  // lane facepanel
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SashCatalog.h"  // docs/lanes/sash.md
#include "sbr/doc/Fixtures.h"
#include "sbr/doc/FinishLaying.h"  // lane fitout1
#include "sbr/doc/Furnishing.h"
#include "sbr/doc/ExteriorDevices.h"  // lane exterior3
#include "sbr/doc/Lighting.h"  // docs/lanes/light1.md
#include "sbr/doc/Mep.h"  // docs/lanes/mep1.md  // docs/lanes/fixtures.md
#include "sbr/doc/PipeSleeves.h"  // lane elevparts1
#include "sbr/doc/SectionDetails.h"
#include "sbr/doc/VentilationCalc.h"
#include "sbr/doc/VentOutlets.h"  // lane drawpolish1
#include "sbr/doc/EnvelopeInputs.h"  // docs/lanes/energy1.md
#include "sbr/doc/EarthFloor.h"      // docs/lanes/doma.md
#include "sbr/doc/LoweredFloor.h"
#include "sbr/doc/OpeningSwing.h"    // lane housefix2
#include "sbr/doc/Porch.h"           // docs/lanes/porch.md
#include "sbr/doc/BayWindow.h"       // docs/lanes/baywindow.md
#include "sbr/doc/RegionalRules.h"   // docs/lanes/smallfix4.md
#include "sbr/doc/OpeningFrame.h"    // lane persona1b (G-12)
#include "sbr/doc/RoofParts.h"
#include "sbr/geom/Measure.h"
#include "sbr/geom/Validation.h"

namespace sbr::app {
namespace {

QString kindLabel(doc::ObjectKind kind) {
  switch (kind) {
    case doc::ObjectKind::Solid: return QObject::tr("ソリッド");
    case doc::ObjectKind::Face: return QObject::tr("面");
    case doc::ObjectKind::Shell: return QObject::tr("開いた形状");
    case doc::ObjectKind::Image: return QObject::tr("画像（下敷き）");
    case doc::ObjectKind::Curve: return QObject::tr("線");
    case doc::ObjectKind::Group: return QObject::tr("グループ");
    case doc::ObjectKind::Instance: return QObject::tr("コンポーネント");
    case doc::ObjectKind::Annotation: return QObject::tr("注記");
    case doc::ObjectKind::Guide: return QObject::tr("ガイド");
    case doc::ObjectKind::Empty: return QObject::tr("空");
    case doc::ObjectKind::Other: break;
  }
  return QObject::tr("その他");
}

QString parameterLabel(const doc::Parameter& p) {
  // Boolean operands: "<operand name>: <label>"; translate the tail only.
  const auto colon = p.label.rfind(": ");
  const std::string tail = colon == std::string::npos ? p.label : p.label.substr(colon + 2);
  const QString head = colon == std::string::npos
                           ? QString()
                           : QString::fromStdString(p.label.substr(0, colon)) + QStringLiteral(": ");
  QString label;
  if (tail == "Width") {
    label = QObject::tr("幅");
  } else if (tail == "Height") {
    label = QObject::tr("奥行");
  } else if (tail == "Radius") {
    label = QObject::tr("半径");
  } else if (tail == "Sides") {
    label = QObject::tr("辺の数");
  } else if (tail == "Bulge") {
    label = QObject::tr("膨らみ");
  } else if (tail == "Extrude distance") {
    label = QObject::tr("押出距離");
  } else if (tail == "Offset distance") {
    label = QObject::tr("オフセット距離");
  } else if (tail == "Revolve angle") {
    label = QObject::tr("回転角 (°)");
  } else if (tail.rfind("Push/Pull", 0) == 0) {
    label = QObject::tr("プッシュ/プル %1").arg(QString::fromStdString(tail.substr(10, tail.find(' ', 10) - 10)));
  } else {
    label = QString::fromStdString(tail);
  }
  return head + label;
}

// Whole-number parameters (polygon sides, also inside boolean operands).
void adjustForKey(QDoubleSpinBox* spin, const std::string& key) {
  if (key.size() >= 5 && key.compare(key.size() - 5, 5, "sides") == 0) {
    spin->setDecimals(0);
    spin->setRange(3, 256);
  }
}

QDoubleSpinBox* lengthSpin(double value) {
  auto* spin = new NumberSpinBox(NumberSpinBox::Kind::Plain);
  spin->setRange(-1e9, 1e9);
  spin->setDecimals(3);
  spin->setSuffix(QObject::tr(" mm"));
  spin->setKeyboardTracking(false);
  spin->setValue(value);
  return spin;
}

// docs/134: a slab's / roof's type name, and the others of that name made like it.
void addTypeRow(PropertiesPanel* panel, QFormLayout* form, const doc::Modeler& modeler, const doc::Object& o,
                const QString& sizes) {
  const auto found = o.attributes.find("type_name");
  const QString name = found == o.attributes.end() ? QString() : QString::fromStdString(found->second);
  auto* edit = new QLineEdit(name);
  edit->setObjectName(QStringLiteral("typeName"));
  edit->setPlaceholderText(QObject::tr("種類名（例 F1、R1）"));
  edit->setToolTip(QObject::tr("同じ種類名の物は 1 つの種類です。1 つを直して「揃える」と、同じ種類の全部が%1になります").arg(sizes));
  edit->setMaxLength(40);
  edit->setEnabled(!o.locked);
  const doc::ObjectId id = o.id;
  // Registered types of this part (docs/149) are offered as the name is typed.
  const std::string kind = o.attributes.count("kind") ? o.attributes.at("kind") : std::string();
  const std::string part = kind == "slab" ? "floor" : "roof";
  QStringList registered;
  std::optional<doc::Modeler::ElementTypeDefinition> mine;
  for (const auto& t : modeler.elementTypes()) {
    if (t.part != part) continue;
    registered << QString::fromStdString(t.name);
    if (QString::fromStdString(t.name) == name) mine = t;
  }
  if (!registered.isEmpty()) {
    auto* completer = new QCompleter(registered, edit);
    completer->setCaseSensitivity(Qt::CaseInsensitive);
    completer->setCompletionMode(QCompleter::UnfilteredPopupCompletion);
    edit->setCompleter(completer);
    edit->setToolTip(edit->toolTip() + QObject::tr("。登録した種類（%1）の名前を付けると、その値になります").arg(registered.join(QStringLiteral("・"))));
  }
  QObject::connect(edit, &QLineEdit::editingFinished, panel, [panel, id, edit, name] {
    if (edit->text().trimmed() != name) emit panel->typeNameEdited(id, edit->text().trimmed());
  });
  form->addRow(QObject::tr("種類名"), edit);
  if (name.isEmpty()) return;
  auto* reg = new QToolButton;
  reg->setObjectName(QStringLiteral("typeRegister"));
  reg->setText(mine ? QObject::tr("種類 %1 の登録を、これの値にする").arg(name) : QObject::tr("種類 %1 を、これの値で登録する").arg(name));
  reg->setToolTip(QObject::tr("登録した種類は図面といっしょに保存されます。あとでこの種類名を付けた物は、登録した%1になります。"
                              "同じ種類名の物も、これと同じになります。Ctrl+Z 1 回で戻せます").arg(sizes));
  reg->setEnabled(!o.locked);
  QObject::connect(reg, &QToolButton::clicked, panel, [panel, id] { emit panel->typeRegistered(id); });
  form->addRow(reg);
  int others = 0;
  for (const doc::Object& other : modeler.document().objects()) {
    const auto it = other.attributes.find("type_name");
    others += other.id != id && it != other.attributes.end() && QString::fromStdString(it->second) == name;
  }
  if (others == 0) return;
  auto* match = new QToolButton;
  match->setObjectName(QStringLiteral("typeMatch"));
  match->setText(QObject::tr("同じ種類（%1）のほか %2 個を、これと同じにする").arg(name).arg(others));
  match->setToolTip(QObject::tr("同じ種類名の物が、これと同じ%1になります。Ctrl+Z 1 回で戻せます").arg(sizes));
  match->setEnabled(!o.locked);
  QObject::connect(match, &QToolButton::clicked, panel, [panel, id] { emit panel->typeMatched(id); });
  form->addRow(match);
}

// Lane blankwalk4: of the roofs selected together too (first when they differ or have none).
void addRoofsBuildUpRow(PropertiesPanel* panel, QFormLayout* form, const std::vector<doc::ObjectId>& ids, const doc::Document& document) {
  std::set<std::string> kinds;
  bool locked = false;
  for (const doc::ObjectId& id : ids) {
    const doc::Object* o = document.find(id);
    if (!o || !o->attributes.count("kind") || o->attributes.at("kind") != "roof") return;
    const construction::RoofType* now = doc::roofTypeOf(*o);
    kinds.insert(now ? now->id : std::string());
    locked |= o->locked;
  }
  auto* buildUps = new QComboBox;
  buildUps->setObjectName(QStringLiteral("roofBuildUp"));
  if (kinds.size() > 1) buildUps->addItem(QObject::tr("（それぞれのまま）"), QStringLiteral("\x01"));
  buildUps->addItem(QObject::tr("選ばない"), QString());
  for (const auto& t : construction::roofTypes()) buildUps->addItem(QString::fromStdString(t.name), QString::fromStdString(t.id));
  if (kinds.size() == 1) buildUps->setCurrentIndex(std::max(0, buildUps->findData(QString::fromStdString(*kinds.begin()))));
  buildUps->setEnabled(!locked);
  buildUps->setToolTip(QObject::tr("選んだ屋根 %1 枚の構成（ふき材・下葺き・野地板・垂木）を、まとめて決めます。Ctrl+Z 1 回で戻せます").arg(ids.size()));
  QObject::connect(buildUps, &QComboBox::activated, panel, [panel, ids, buildUps] {
    const QString type = buildUps->currentData().toString();
    if (type != QStringLiteral("\x01")) emit panel->roofTypesEdited(ids, type);
  });
  form->addRow(QObject::tr("屋根の構成"), buildUps);
}

// docs/lanes/rooflayers.md (A8-6): the roof's build-up (屋根の構成) from construction::roofTypes(), and its layers.
void addRoofBuildUpRow(PropertiesPanel* panel, QFormLayout* form, const doc::Object& o, const doc::Document& document) {
  auto* buildUps = new QComboBox;
  buildUps->setObjectName(QStringLiteral("roofBuildUp"));
  buildUps->addItem(QObject::tr("選ばない"), QString());
  for (const auto& t : construction::roofTypes()) buildUps->addItem(QString::fromStdString(t.name), QString::fromStdString(t.id));
  const construction::RoofType* now = doc::roofTypeOf(o);
  buildUps->setCurrentIndex(now ? std::max(0, buildUps->findData(QString::fromStdString(now->id))) : 0);
  buildUps->setToolTip(QObject::tr("屋根の層（ふき材・下葺き・野地板・垂木）とふき材の取付けを、種類から決めます。構造詳細図の表と断面の層の線に出ます。"
                                   "層の厚さは描くための目安です（種類の登録で直せます）。Ctrl+Z 1 回で戻せます"));
  buildUps->setEnabled(!o.locked);
  const doc::ObjectId id = o.id;
  QObject::connect(buildUps, &QComboBox::activated, panel, [panel, id, buildUps] {
    emit panel->roofEdited(id, QStringLiteral("roof_type"), 0.0, buildUps->currentData().toString());
  });
  form->addRow(QObject::tr("屋根の構成"), buildUps);
  if (!now) return;
  QStringList layers;
  // Lane nobori4: the layers as registered (a 垂木 layer fitted to the frame's 垂木 shows its depth).
  const auto usage = doc::Modeler::layerUsage(document, o);
  if (usage && !usage->layers.empty())
    for (const auto& l : usage->layers) layers << QObject::tr("%1 %2").arg(QString::fromStdString(l.name)).arg(l.thickness);
  else
    for (const auto& l : now->layers) layers << QObject::tr("%1 %2").arg(QString::fromStdString(l.name)).arg(l.thickness);
  auto* list = new TallLabel(layers.join(QStringLiteral("／")));
  list->setObjectName(QStringLiteral("roofLayers"));
  list->setWordWrap(true);
  list->setToolTip(QObject::tr("上から。厚さ mm"));
  form->addRow(QObject::tr("層（上から）"), list);
  for (const doc::RoofBoardIssue& i : doc::roofBoardIssues(document))  // lane panelfix2: the frame's 野地板 says another
    if (i.roof == o.id) {
      auto* differs = new TallLabel(QObject::tr("要確認：%1").arg(QString::fromStdString(i.text)));
      differs->setObjectName(QStringLiteral("roofBoardDiffers"));
      differs->setWordWrap(true);
      form->addRow(differs);
    }
  // Lane nobori4 (frameinputs 聞く事 6): the 垂木 layer as deep as the frame's 垂木.
  const bool hasCore = std::any_of(now->layers.begin(), now->layers.end(), [](const auto& l) { return l.role == "core"; });
  if (hasCore) {
    double layer = 0.0;
    std::string coreName;
    for (const auto& l : now->layers)
      if (l.role == "core") coreName = l.name, layer = l.thickness;
    if (usage)
      for (const auto& l : usage->layers)
        if (l.name == coreName) layer = l.thickness;
    const auto frame = doc::Modeler::frameRafterDepth(document, o);
    auto* fit = new QPushButton(frame ? QObject::tr("垂木の層を架構の垂木に合わせる（%1 → %2 mm）").arg(layer).arg(*frame)
                                      : QObject::tr("垂木の層を架構の垂木に合わせる"));
    fit->setObjectName(QStringLiteral("roofFitRafterLayer"));
    fit->setEnabled(!o.locked && frame && std::abs(*frame - layer) > 0.5);
    fit->setToolTip(QObject::tr("屋根の構成の垂木の層の厚さを、架構の垂木の断面のせいにします（架構が無い時は構造の表の垂木の既定の断面）。"
                                "同じ構成の屋根がみな変わります。Ctrl+Z 1 回で戻せます"));
    QObject::connect(fit, &QPushButton::clicked, panel,
                     [panel, id] { emit panel->roofEdited(id, QStringLiteral("rafter_layer_fit"), 0.0, QString()); });
    form->addRow(QString(), fit);
  } else {
    auto* none = new QLabel(QObject::tr("垂木の層なし：野地板を登り梁に直に張ります（登り梁の天端＝野地板の下）"));
    none->setObjectName(QStringLiteral("roofNoRafterLayer"));
    none->setWordWrap(true);
    form->addRow(QString(), none);
  }
  // docs/lanes/smallrules.md (A8-6): a tile roof's 桟瓦 (告示109号 第1 第3号ニ, against the region's V0).
  if (doc::roofingKind(now->roofing) != "瓦") return;
  const auto attr = [&](const char* key) {
    const auto it = o.attributes.find(key);
    return QString::fromStdString(it == o.attributes.end() ? std::string() : it->second);
  };
  auto* shape = new QComboBox;
  shape->setObjectName(QStringLiteral("roofTileShape"));
  shape->addItem(QObject::tr("未入力"), QString());
  shape->addItem(QObject::tr("J 形"), QStringLiteral("J"));
  shape->addItem(QObject::tr("S 形"), QStringLiteral("S"));
  shape->addItem(QObject::tr("F 形"), QStringLiteral("F"));
  shape->setCurrentIndex(std::max(0, shape->findData(attr("tile_shape"))));
  shape->setEnabled(!o.locked);
  shape->setToolTip(QObject::tr("平部の桟瓦の形。基準風速 V0 が 32 m/s 以上 38 m/s 未満の区域で F 形の時は、2 本以上のくぎ等で緊結するか、"
                                "フックなどで組み合わせます（告示109号 第1 第3号ニ）。Ctrl+Z 1 回で戻せます"));
  QObject::connect(shape, &QComboBox::activated, panel, [panel, id, shape] {
    emit panel->roofEdited(id, QStringLiteral("tile_shape"), 0.0, shape->currentData().toString());
  });
  form->addRow(QObject::tr("瓦の形"), shape);
  auto* nails = new QComboBox;
  nails->setObjectName(QStringLiteral("roofTileNails"));
  nails->addItem(QObject::tr("未入力"), QString());
  nails->addItem(QObject::tr("1 本"), QStringLiteral("1"));
  nails->addItem(QObject::tr("2 本以上"), QStringLiteral("2"));
  nails->setCurrentIndex(std::max(0, nails->findData(attr("tile_nails"))));
  nails->setEnabled(!o.locked);
  nails->setToolTip(QObject::tr("平部の桟瓦 1 枚を下地に緊結するくぎ等（容易に抜け出ないよう加工したくぎ又はねじ）の本数。Ctrl+Z 1 回で戻せます"));
  QObject::connect(nails, &QComboBox::activated, panel, [panel, id, nails] {
    emit panel->roofEdited(id, QStringLiteral("tile_nails"), 0.0, nails->currentData().toString());
  });
  form->addRow(QObject::tr("平部のくぎ等"), nails);
}

}  // namespace

namespace {
// Lane uilayout1: the sections one under another, never pressed together: as high as their wrapped rows are at this width
// (the scroll area asks before the rows of the sections within have their heights).
class FormHost : public QWidget {
 protected:
  bool event(QEvent* e) override {
    const bool done = QWidget::event(e);
    if ((e->type() == QEvent::LayoutRequest || e->type() == QEvent::Resize) && layout()) {
      const int needed = layout()->hasHeightForWidth() ? layout()->totalHeightForWidth(width()) : layout()->totalMinimumSize().height();
      if (needed != minimumHeight()) setMinimumHeight(needed);
    }
    return done;
  }
};
}  // namespace

PropertiesPanel::PropertiesPanel(QWidget* parent) : QWidget(parent) {
  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(4, 4, 4, 4);

  // Lane gui3 (docs/lanes/gui2.md §4-2): the attributes get the room. The object tree and the attributes share a
  // splitter (the line between them can be dragged; the attributes take three parts of four at first), and the tree
  // folds away under its heading (▾ / ▸), as the browsers of the usual CAD do. The materials and tags are tabs of the
  // same column (MainWindow::buildUi), not under it.
  auto* treeToggle = new QToolButton;
  treeToggle->setObjectName(QStringLiteral("objectTreeToggle"));
  treeToggle->setText(tr("オブジェクト"));
  treeToggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
  treeToggle->setArrowType(Qt::DownArrow);
  treeToggle->setCheckable(true);
  treeToggle->setChecked(true);
  treeToggle->setAutoRaise(true);
  treeToggle->setStyleSheet(QStringLiteral("QToolButton { font-weight: bold; }"));
  treeToggle->setToolTip(tr("オブジェクトの一覧を畳む・開く（畳むと属性が広くなる）"));
  layout->addWidget(treeToggle);
  auto* split = new QSplitter(Qt::Vertical);
  split->setObjectName(QStringLiteral("propertiesSplit"));
  split->setChildrenCollapsible(false);
  layout->addWidget(split, 1);
  tree_ = new QTreeWidget;
  tree_->setColumnCount(3);
  tree_->setHeaderLabels({tr("名前"), tr("種類"), tr("タグ")});
  tree_->setSelectionMode(QAbstractItemView::ExtendedSelection);
  tree_->header()->setSectionResizeMode(0, QHeaderView::Stretch);
  // Lane persona1b (U-15): the kind and tag columns as wide as a few words (they took the width as their longest entry,
  // and the names were cut to 「s...」 at 175%); widened by dragging, the names get the rest.
  tree_->header()->setStretchLastSection(false);
  tree_->header()->setSectionResizeMode(1, QHeaderView::Interactive);
  tree_->header()->setSectionResizeMode(2, QHeaderView::Interactive);
  tree_->header()->resizeSection(1, tree_->fontMetrics().horizontalAdvance(QStringLiteral("コンポーネン")) + 16);
  tree_->header()->resizeSection(2, tree_->fontMetrics().horizontalAdvance(QStringLiteral("標準 (Def")) + 16);
  tree_->setTextElideMode(Qt::ElideMiddle);
  tree_->setMinimumHeight(60);
  split->addWidget(tree_);

  auto* attributes = new QWidget;
  attributes->setObjectName(QStringLiteral("attributesArea"));
  auto* attributesLayout = new QVBoxLayout(attributes);
  attributesLayout->setContentsMargins(0, 0, 0, 0);
  attributesHeading_ = new QLabel(tr("<b>属性・パラメータ</b>"));
  attributesHeading_->setObjectName(QStringLiteral("attributesHeading"));
  attributesHeading_->setTextFormat(Qt::RichText);
  attributesHeading_->setWordWrap(true);
  attributesLayout->addWidget(attributesHeading_);
  formHost_ = new FormHost;
  auto* parts = new QVBoxLayout(formHost_);  // lane uilayout1: the sections (startSections)
  parts->setContentsMargins(0, 0, 0, 0);
  parts->setSpacing(6);
  auto* scroll = new QScrollArea;
  scroll->setObjectName(QStringLiteral("attributesScroll"));
  scroll->setWidgetResizable(true);
  scroll->setFrameShape(QFrame::NoFrame);
  scroll->setWidget(formHost_);
  connect(scroll->verticalScrollBar(), &QScrollBar::rangeChanged, this, &PropertiesPanel::showPickedOpening);  // lane uxwalk1
  attributesLayout->addWidget(scroll, 1);
  split->addWidget(attributes);
  split->setStretchFactor(0, 1);
  split->setStretchFactor(1, 3);
  split->setSizes({1000, 3000});  // (stretch alone leaves the tree its size hint)
  connect(treeToggle, &QToolButton::toggled, this, [this, treeToggle](bool open) {
    treeToggle->setArrowType(open ? Qt::DownArrow : Qt::RightArrow);
    tree_->setVisible(open);
  });

  connect(tree_, &QTreeWidget::itemSelectionChanged, this, [this] {
    if (updating_) return;
    std::vector<doc::ObjectId> ids;
    for (QTreeWidgetItem* item : tree_->selectedItems()) {
      ids.push_back(item->data(0, Qt::UserRole).toString().toStdString());
    }
    emit selectionChanged(ids);
  });
  connect(tree_, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem* item, int column) {
    if (updating_ || column != 0) return;
    emit visibilityToggled(item->data(0, Qt::UserRole).toString().toStdString(),
                           item->checkState(0) == Qt::Checked);
  });
}

void PropertiesPanel::refresh(const doc::Modeler& modeler,
                              const std::vector<doc::ObjectId>& selection,
                              const QString& elementSummary, std::size_t focusOpening) {
  updating_ = true;
  const doc::Document& document = modeler.document();
  bool rebuild = treeDocument_ != &document || document.sequence() == 0;
  if (!rebuild && treeSequence_ != document.sequence()) {
    // Objects only changed (moved, reshaped, renamed...): their rows are
    // updated in place; added, removed or regrouped ones rebuild the tree.
    const auto changed = document.changedSince(treeSequence_);
    rebuild = !changed;
    for (std::size_t i = 0; !rebuild && i < changed->size(); ++i) {
      const doc::Object* o = document.find((*changed)[i]);
      const auto it = o ? treeItems_.find(o->id) : treeItems_.end();
      const QTreeWidgetItem* parentItem = it == treeItems_.end() ? nullptr : it->second->parent();
      const QString shownParent = parentItem ? parentItem->data(0, Qt::UserRole).toString() : QString();
      rebuild = it == treeItems_.end() || shownParent != QString::fromStdString(o->parent);
    }
    if (!rebuild) {
      for (const doc::ObjectId& id : *changed) {
        const doc::Object* o = document.find(id);
        QTreeWidgetItem* item = treeItems_.at(id);
        item->setText(0, listName(document, *o));  // lane guifix4: a room by its name
        item->setText(1, kindLabel(o->kind()));
        item->setText(2, QString::fromStdString(o->layer));
        item->setCheckState(0, o->visible ? Qt::Checked : Qt::Unchecked);
      }
      treeSequence_ = document.sequence();
    }
  }
  if (rebuild) {
    treeDocument_ = &modeler.document();
    treeSequence_ = modeler.document().sequence();
    tree_->clear();
    treeItems_.clear();
    std::map<doc::ObjectId, QTreeWidgetItem*>& items = treeItems_;
    const auto& objects = modeler.document().objects();
    // Parents may appear after their children in the list: create in passes.
    std::vector<const doc::Object*> pending;
    for (const doc::Object& o : objects) pending.push_back(&o);
    while (!pending.empty()) {
      std::vector<const doc::Object*> next;
      for (const doc::Object* o : pending) {
        QTreeWidgetItem* parentItem = nullptr;
        if (!o->parent.empty()) {
          const auto it = items.find(o->parent);
          if (it == items.end()) {
            if (modeler.document().find(o->parent)) {
              next.push_back(o);
              continue;
            }
          } else {
            parentItem = it->second;
          }
        }
        auto* item = parentItem ? new QTreeWidgetItem(parentItem) : new QTreeWidgetItem(tree_);
        item->setText(0, listName(modeler.document(), *o));  // lane guifix4: a room by its name
        item->setText(1, kindLabel(o->kind()));
        item->setText(2, QString::fromStdString(o->layer));
        item->setData(0, Qt::UserRole, QString::fromStdString(o->id));
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(0, o->visible ? Qt::Checked : Qt::Unchecked);
        item->setToolTip(0, tr("チェックで表示/非表示"));
        items[o->id] = item;
      }
      if (next.size() == pending.size()) break;  // broken hierarchy: stop
      pending = std::move(next);
    }
    tree_->expandAll();
  }
  {
    // Thousands of rows selected at once: the view repaints once, not per row.
    const QSignalBlocker quiet(tree_->selectionModel());
    tree_->clearSelection();
    for (const doc::ObjectId& id : selection) {
      const auto it = treeItems_.find(id);
      if (it != treeItems_.end()) it->second->setSelected(true);
    }
  }
  tree_->viewport()->update();
  updating_ = false;
  // Lane uxwalk1: a window or door clicked had its rows far below the wall's (the bearing wall's, the frame's, the layers'):
  // nothing of it was in sight. Picked anew, the panel goes to its heading; its value changed, the panel stays.
  const bool picked = focusOpening > 0 && (focusOpening != focusOpening_ || selection != focusSelection_);
  focusOpening_ = focusOpening;
  focusSelection_ = selection;
  startSections(modeler, selection);
  rebuildForm(modeler, selection, elementSummary);
  endSections();
  pickedWords_ = wordsOf(modeler, selection, elementSummary);
  fitFormToWidth();
  if (picked) {
    // The rows are laid out later (from a short form, the bar has no way to go yet): when its range grows too.
    // Lane uifix3: on a large house that took longer than the 300 ms given (例題 H), and the panel stayed at the wall's rows. Now
    // until it has stood at the heading for three looks, 3 s at most; a person who scrolls meanwhile is left alone.
    openingToShow_ = true;
    if (auto* before = findChild<QTimer*>(QStringLiteral("openingToShowTimer"))) {
      before->stop();
      before->setObjectName(QString());
      before->deleteLater();
    }
    auto* looks = new QTimer(this);
    looks->setObjectName(QStringLiteral("openingToShowTimer"));
    connect(looks, &QTimer::timeout, this, [this, looks, tries = 0, stood = 0, last = -1]() mutable {
      const auto* heading = formHost_->findChild<QLabel*>(QStringLiteral("openingFocus"));
      auto* scroll = findChild<QScrollArea*>(QStringLiteral("attributesScroll"));
      const int y = heading ? heading->mapTo(formHost_, QPoint(0, 0)).y() : 0;
      const bool moved = scroll && stood > 0 && y == last && scroll->verticalScrollBar()->value() != std::min(y, scroll->verticalScrollBar()->maximum());
      if (!moved) showPickedOpening();
      const bool there = scroll && y > 0 && scroll->verticalScrollBar()->maximum() > 0;
      stood = there && y == last ? stood + 1 : 0;
      last = y;
      if (!moved && stood < 3 && ++tries < 30) return;
      openingToShow_ = false;
      looks->stop();
      looks->deleteLater();
    });
    looks->start(100);
    QTimer::singleShot(0, this, &PropertiesPanel::showPickedOpening);
  }
}

// Lane base522: the field of this name brought into sight, the cursor in it (the rows are laid out after a selection: once they stand).
void PropertiesPanel::goToField(const QStringList& names) {
  auto* looks = new QTimer(this);
  connect(looks, &QTimer::timeout, this, [this, looks, names, tries = 0, stood = 0, last = -1, was = QPointer<QWidget>()]() mutable {
    auto* scroll = findChild<QScrollArea*>(QStringLiteral("attributesScroll"));
    QWidget* field = nullptr;
    for (const QString& name : names)
      if (!field) field = formHost_->findChild<QWidget*>(name);
    const bool there = field && scroll && field->isVisible();
    const int y = there ? field->mapTo(formHost_, QPoint(0, 0)).y() : 0;
    const bool inSight = there && !field->visibleRegion().isEmpty() && y == last;  // (the form grows for a while after a selection)
    if (there && !inSight) scroll->verticalScrollBar()->setValue(std::max(0, y - 60));  // (its heading over it)
    // (the view takes the keys after a selection; a person gone on to another field is left there)
    const QWidget* at = window()->focusWidget();
    const bool mine = there && at && formHost_->isAncestorOf(at);
    if (there && (field != was || !mine)) field->setFocus(Qt::OtherFocusReason);
    stood = inSight && field == was && mine ? stood + 1 : 0;
    last = y, was = field;
    if (stood < 4 && ++tries < 30) return;
    looks->stop();
    looks->deleteLater();
  });
  looks->start(100);
}

void PropertiesPanel::showPickedOpening() {
  if (!openingToShow_) return;
  const auto* heading = formHost_->findChild<QLabel*>(QStringLiteral("openingFocus"));
  auto* scroll = findChild<QScrollArea*>(QStringLiteral("attributesScroll"));
  if (heading && scroll) scroll->verticalScrollBar()->setValue(heading->mapTo(formHost_, QPoint(0, 0)).y());
}

// Lane guidefix1 (docs/lanes/guide2.md 不具合 20): the rows inside the panel's width, not beside it. A choice list asked for the
// width of its longest line and a long note for one line: the whole form then had to be moved sideways to be read. A
// list's own popup still shows its lines whole.
void PropertiesPanel::fitFormToWidth() {
  for (QComboBox* box : formHost_->findChildren<QComboBox*>()) {
    if (box->sizeAdjustPolicy() == QComboBox::AdjustToMinimumContentsLengthWithIcon) continue;
    int longest = 0;
    for (int i = 0; i < box->count(); ++i) longest = std::max(longest, box->fontMetrics().horizontalAdvance(box->itemText(i)));
    box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    box->setMinimumContentsLength(8);
    box->view()->setMinimumWidth(std::min(longest + 48, 900));
    if (box->toolTip().isEmpty()) box->setToolTip(box->currentText());
  }
  // Lane uxwalk1: so did a window's or door's rows of fields (幅・高さ・種類・開き方): they go on in the next line.
  for (QWidget* row : formHost_->findChildren<QWidget*>()) {
    auto* line = qobject_cast<QHBoxLayout*>(row->layout());
    if (!line || line->count() < 2 || line->minimumSize().width() <= 220) continue;
    bool plain = true;
    for (int i = 0; i < line->count(); ++i) plain = plain && !line->itemAt(i)->layout();
    if (!plain) continue;
    std::vector<QWidget*> fields;
    while (QLayoutItem* item = line->takeAt(0)) {
      if (item->widget()) fields.push_back(item->widget());
      delete item;
    }
    delete line;
    auto* flow = new FlowRow(row);
    for (QWidget* field : fields) flow->addWidget(field);
  }
  for (QLabel* label : formHost_->findChildren<QLabel*>())
    if (!label->wordWrap() && !dynamic_cast<ElidedLabel*>(label) && label->pixmap(Qt::ReturnByValue).isNull() && label->sizeHint().width() > 160)
      label->setWordWrap(true);
}

// Lane uilayout1 (docs/lanes/uilayout1.md, 案 2): the rows in sections, what was pressed first. A window: its size, then the
// wall it is in. A wall: its kind and sizes, its openings. What is seldom wanted (耐力壁・架構・断熱...) is folded to one line
// with its value of now. The rows are made in the order they always were; each goes into its section.
void PropertiesPanel::startSections(const doc::Modeler& modeler, const std::vector<doc::ObjectId>& selection) {
  qDeleteAll(formHost_->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly));
  while (QLayoutItem* item = formHost_->layout()->takeAt(0)) delete item;
  sections_.clear();
  folds_.clear();
  struct Wanted {
    const char* key;
    QString title;  // empty: not folded
  };
  std::vector<Wanted> wanted;
  const doc::Object* one = selection.size() == 1 ? modeler.document().find(selection.front()) : nullptr;
  if (one) {
    const auto it = one->attributes.find("kind");
    const std::string kind = it == one->attributes.end() ? std::string() : it->second;
    const bool part = kind == "roof" || static_cast<bool>(modeler.memberInfo(one->id));
    const QString bearing = tr("耐力壁"), frame = tr("架構（柱・梁）"), ends = tr("角・付属・図面"), place = tr("高さ・通り芯"),
                  insulation = tr("断熱・外皮"), base = part && !one->locked ? tr("名前・ロック・素材") : QString();
    if (focusOpening_ > 0) wanted = {{"opening", {}}, {"stale", {}}, {"main", tr("この壁の種類と大きさ")}, {"joints", {}}};
    else wanted = {{"stale", {}}, {"main", {}}, {"joints", {}}, {"opening", {}}};
    for (const Wanted& w : std::vector<Wanted>{{"place", place}, {"ends", ends}, {"bearing", bearing}, {"frame", frame}, {"insulation", insulation},
                                               {"base", base}, {"details", {}}})
      wanted.push_back(w);
  } else {
    wanted = {{"main", {}}, {"joints", {}}, {"stale", {}}, {"bearing", {}}, {"frame", {}}};
  }
  auto* parts = qobject_cast<QVBoxLayout*>(formHost_->layout());
  for (const Wanted& w : wanted) {
    QFormLayout* rows = nullptr;
    if (w.title.isEmpty()) {
      auto* host = new QWidget(formHost_);
      rows = new QFormLayout(host);
      rows->setContentsMargins(0, 0, 0, 0);
      parts->addWidget(host);
    } else {
      auto* fold = new FoldSection(QLatin1String(w.key), w.title, formHost_);
      rows = fold->rows();
      folds_[w.key] = fold;
      parts->addWidget(fold);
    }
    rows->setRowWrapPolicy(QFormLayout::WrapLongRows);  // lane guidefix1 (不具合 20)
    rows->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    sections_[w.key] = rows;
  }
  parts->addStretch(1);
  form_ = sections_.at("main");
}

QFormLayout* PropertiesPanel::inSection(const char* key) { return form_ = sections_.at(key); }

void PropertiesPanel::foldValue(const char* key, const QString& text) {
  if (const auto it = folds_.find(key); it != folds_.end() && !text.isEmpty()) {
    const QString before = it->second->value();
    it->second->setValue(before.isEmpty() ? text : before + tr("・") + text);
  }
}

void PropertiesPanel::endSections() {
  for (const auto& [key, rows] : sections_) {
    if (rows->rowCount() > 0) continue;
    if (const auto it = folds_.find(key); it != folds_.end()) it->second->hide();
    else rows->parentWidget()->hide();
  }
}

// What is picked, in a few words: its name and sizes (the line at the foot of the lists worked through).
QString PropertiesPanel::wordsOf(const doc::Modeler& modeler, const std::vector<doc::ObjectId>& selection, const QString& elementSummary) const {
  if (selection.empty()) return {};
  if (selection.size() > 1) return tr("%1 個").arg(selection.size());
  const doc::Object* o = modeler.document().find(selection.front());
  if (!o) return {};
  if (focusOpening_ > 0 && !elementSummary.isEmpty()) return elementSummary;
  QStringList sizes;
  if (const auto info = modeler.memberInfo(o->id))
    for (const auto& field : info->fields)
      if (field.unit == "mm" && (field.key == "width" || field.key == "depth" || field.key == "length" || field.key == "height" || field.key == "thickness"))
        sizes << QString::number(field.value, 'f', 0);
  const QString name = listName(modeler.document(), *o);
  return sizes.isEmpty() ? name : tr("%1（%2）").arg(name, sizes.join(QStringLiteral(" × ")));
}

void PropertiesPanel::rebuildForm(const doc::Modeler& modeler,
                                  const std::vector<doc::ObjectId>& selection,
                                  const QString& elementSummary) {
  // Lane persona1b (U-12): the heading names what is selected (「室「LDK」」), which was 40 rows down at 「名前」.
  if (attributesHeading_) {
    const doc::Object* one = selection.size() == 1 ? modeler.document().find(selection.front()) : nullptr;
    attributesHeading_->setText(
        one ? tr("<b>属性：%1「%2」</b>").arg(kindLabel(one->kind()), listName(modeler.document(), *one).toHtmlEscaped())
        : selection.size() > 1 ? tr("<b>属性：%1 個を選択中</b>").arg(selection.size())
                               : tr("<b>属性・パラメータ</b>"));
  }
  // docs/lanes/permit-gaps.md: steel floor posts (one or many selected): their 鋼製束 product, chosen together.
  const auto floorPostRow = [&] {
    const doc::Document& d = modeler.document();
    if (selection.empty()) return;
    for (const auto& sid : selection) {
      const doc::Object* p = d.find(sid);
      if (!p || !doc::Modeler::isSteelFloorPost(d, *p)) return;
    }
    const auto all = doc::Modeler::floorPostProductsOf(d);
    std::set<QString> current;
    for (const auto& sid : selection) {
      const doc::Object* p = d.find(sid);
      const auto key = p->attributes.count("frame_key") ? p->attributes.at("frame_key") : std::string();
      current.insert(all.posts.count(key) ? QString::fromStdString(all.posts.at(key)) : QString());
    }
    auto* title = new QLabel(tr("<b>鋼製束</b>"));
    title->setObjectName(QStringLiteral("partTitle"));
    form_->addRow(title);
    auto* combo = new QComboBox;
    combo->setObjectName(QStringLiteral("floorPostProduct"));
    combo->addItem(all.use.empty() ? tr("まとめて使う製品（未選定）")
                                   : tr("まとめて使う製品（%1）").arg(QString::fromStdString(all.use)),
                   QString());
    for (const auto& p : all.products)
      combo->addItem(tr("%1（調整 %2〜%3 mm）").arg(QString::fromStdString(p.name)).arg(p.adjustMin).arg(p.adjustMax),
                     QString::fromStdString(p.name));
    if (current.size() == 1) combo->setCurrentIndex(std::max(0, combo->findData(*current.begin())));
    else combo->setCurrentIndex(-1);  // the selected posts take different ones
    combo->setToolTip(tr("この床束（鋼製束）に使う製品。製品の一覧（値と資料）は 申請 › 構造・材料の入力 › 鋼製束 で入れます。"
                         "「まとめて使う製品」は、そのタブで選んだ物です"));
    const std::vector<doc::ObjectId> ids = selection;
    connect(combo, &QComboBox::activated, this, [this, ids, combo] {
      emit floorPostProductChosen(ids, combo->currentData().toString());
    });
    form_->addRow(tr("鋼製束の製品"), combo);
    if (all.products.empty()) {
      auto* hint = new QLabel(tr("製品がまだありません。申請 › 構造・材料の入力 › 鋼製束 で、カタログなどの資料にある値と資料を入れます。"));
      hint->setObjectName(QStringLiteral("floorPostProductHint"));
      hint->setWordWrap(true);
      form_->addRow(hint);
    }
  };
  // Lane frame238 (B): timber members or their joint marks (one or many, of one use): the joint's form and fastening
  // (継手, 令47条1項) or, for 筋かい, the たすき掛け reinforcement (令45条4項ただし書), a row of the joints table.
  const auto jointRow = [&] {
    const doc::Document& d = modeler.document();
    if (selection.empty()) return;
    const nlohmann::json report = construction::frameJointsReport(d, selection);
    const auto& picked = report.at("selected");
    if (picked.size() != selection.size()) return;
    const std::string use = picked.front().at("use");
    std::set<std::string> current, allowed;
    for (const auto& s : picked) {
      if (s.at("use") != use) return;
      current.insert(s.value("spec", std::string()));
      for (const auto& c : s.at("choices")) allowed.insert(c.get<std::string>());
    }
    if (allowed.empty()) return;
    const bool brace = use == "cross_brace", seat = use == "beam_seat";
    // base500: a column's 受け金物: only where its head stops short of the beam over it (床を下げた時), or where one was given.
    double shortBy = 0;
    if (seat) {
      if (selection.size() != 1) return;
      shortBy = doc::columnHeadShort(d, selection.front());
      if (shortBy <= 0 && current == std::set<std::string>{std::string()}) return;
    }
    auto* title = new QLabel(brace ? tr("<b>たすき掛けの補強</b>") : seat ? tr("<b>柱の頭の受け金物</b>") : tr("<b>継手の形・緊結</b>"));
    title->setObjectName(QStringLiteral("partTitle"));
    form_->addRow(title);
    if (seat) {
      auto* gap = new QLabel(shortBy > 0 ? tr("柱の頭が、上の梁の下端より %1 mm 低い所にあります。金物か受け材で受ける時に入れます。").arg(shortBy, 0, 'f', 0)
                                         : tr("柱の頭は梁に届いています。この受け金物は使われていません。"));
      gap->setObjectName(QStringLiteral("beamSeatGap"));
      gap->setWordWrap(true);
      form_->addRow(gap);
    }
    auto* combo = new QComboBox;
    combo->setObjectName(QStringLiteral("frameJointSpec"));
    combo->addItem(tr("（未入力）"), QString());
    std::map<QString, bool> needs;
    for (const auto& e : report.at("specs")) {
      const std::string id = e.at("id");
      if (!allowed.count(id)) continue;
      QString name = QString::fromStdString(e.at("name").get<std::string>());
      if (e.at("status") == "not_evaluated") name += tr("（未評価の行）");
      combo->addItem(name, QString::fromStdString(id));
      combo->setItemData(combo->count() - 1, QString::fromStdString(e.at("basis").at("text").get<std::string>()), Qt::ToolTipRole);
      needs[QString::fromStdString(id)] = !e.value("needs", nlohmann::json::array()).empty();
    }
    if (current.size() == 1) combo->setCurrentIndex(std::max(0, combo->findData(QString::fromStdString(*current.begin()))));
    else combo->setCurrentIndex(-1);  // the selected members take different ones
    combo->setToolTip(seat ? tr("この柱で梁を受ける金物・受け材。梁の検討が支えに数え、掛かる長期の力を許容耐力と比べます")
                      : brace ? tr("たすき掛けの筋かいの交差の補強（令45条4項ただし書）。表の行から選びます。耐力は計算しません")
                            : tr("定尺より長い部材の継手の形と緊結（令47条1項）。表の行から選びます。耐力は計算しません。"
                                 "継手の目印を選んでも、その部材に入ります"));
    form_->addRow(brace ? tr("補強") : seat ? tr("受け方") : tr("継手"), combo);
    auto* product = new QLineEdit;
    product->setObjectName(QStringLiteral("frameJointProduct"));
    product->setPlaceholderText(tr("金物の製品名（その行で要る時）"));
    auto* source = new QLineEdit;
    source->setObjectName(QStringLiteral("frameJointSource"));
    source->setPlaceholderText(tr("資料（カタログ・認定書など）"));
    if (picked.size() == 1 || current.size() == 1) {
      product->setText(QString::fromStdString(picked.front().value("product", std::string())));
      source->setText(QString::fromStdString(picked.front().value("source", std::string())));
    }
    form_->addRow(tr("製品"), product);
    form_->addRow(tr("資料"), source);
    auto* capacity = new QDoubleSpinBox;
    capacity->setObjectName(QStringLiteral("frameJointCapacity"));
    capacity->setRange(0, 1000);
    capacity->setDecimals(2);
    capacity->setSuffix(QStringLiteral(" kN"));
    capacity->setSpecialValueText(tr("（未入力）"));
    capacity->setToolTip(tr("長期の許容耐力。製品の資料にある値を入れます"));
    capacity->setValue(picked.front().value("capacity_kn", 0.0));
    if (seat) form_->addRow(tr("長期の許容耐力"), capacity);
    else capacity->setParent(this), capacity->hide();
    auto* whole = new QCheckBox(tr("同じ役割の部材の全部に（部材ごとの選びが先）"));
    whole->setObjectName(QStringLiteral("frameJointWholeRole"));
    form_->addRow(whole);
    if (seat) whole->hide();
    auto* apply = new QPushButton(tr("決める"));
    apply->setObjectName(QStringLiteral("frameJointApply"));
    form_->addRow(apply);
    const auto ready = [combo, product, source, capacity, seat, apply, needs] {
      const QString id = combo->currentData().toString();
      const bool need = needs.count(id) && needs.at(id);
      product->setEnabled(need);
      source->setEnabled(need);
      capacity->setEnabled(need);
      apply->setEnabled(combo->currentIndex() >= 0 && (!need || ((!seat || capacity->value() > 0) && !product->text().trimmed().isEmpty() && !source->text().trimmed().isEmpty())));
    };
    ready();
    connect(product, &QLineEdit::textChanged, this, ready);
    connect(source, &QLineEdit::textChanged, this, ready);
    connect(capacity, &QDoubleSpinBox::valueChanged, this, ready);
    const std::vector<doc::ObjectId> ids = selection;
    if (use == "splice")  // lane jointsize1: how it is cut there
      if (const nlohmann::json cut = doc::woodJointPlacesJson(d, ids); !cut.at("places").empty()) {
        std::set<std::string> ways;
        for (const doc::WoodJointPlace& p : doc::woodJointPlaces(d))
          if (std::find(ids.begin(), ids.end(), p.joint) != ids.end() || std::find(ids.begin(), ids.end(), p.member) != ids.end()) ways.insert(p.words());
        auto* now = new QLabel(ways.size() == 1 ? (ways.begin()->empty() ? tr("未入力") : QString::fromStdString(*ways.begin())) : tr("場所で違う（%1 通り）").arg(static_cast<int>(ways.size())));
        now->setObjectName(QStringLiteral("woodJointCutNow"));
        now->setWordWrap(true);
        form_->addRow(tr("継手の寸法"), now);
        auto* open = new QPushButton(tr("この場所だけ変える..."));
        open->setObjectName(QStringLiteral("woodJointPlacesOpen"));
        open->setToolTip(tr("継手 %1 か所の形と寸法を、建物の値と別に決める窓を開きます").arg(static_cast<int>(cut.at("places").size())));
        form_->addRow(open);
        connect(open, &QPushButton::clicked, this, [this, ids] { emit woodJointPlacesRequested(ids); });
      }
    const auto send = [this, ids, combo, product, source, capacity, seat, whole, needs] {
      const QString id = combo->currentData().toString();
      const bool need = needs.count(id) && needs.at(id);
      emit frameJointChosen(ids, id, need ? product->text().trimmed() : QString(), need ? source->text().trimmed() : QString(),
                            whole->isChecked() && !seat, need && seat ? capacity->value() : 0.0);
    };
    // A row that needs nothing more is chosen at once; one with a product waits for 決める.
    connect(combo, &QComboBox::activated, this, [combo, needs, send, ready] {
      ready();
      const QString id = combo->currentData().toString();
      if (!(needs.count(id) && needs.at(id))) send();
    });
    connect(apply, &QPushButton::clicked, this, send);
    for (const auto& s : picked)
      if (s.contains("problem")) {
        auto* hint = new QLabel(QString::fromStdString(s.at("problem").get<std::string>()));
        hint->setObjectName(QStringLiteral("frameJointProblem"));
        hint->setWordWrap(true);
        form_->addRow(hint);
        break;
      }
  };
  // Lane bearingwall (M-5): a wall (or two columns of the timber frame) selected: 耐力壁を入れる - the interval between
  // the columns on it, the kind (a row of the wall calculation's table) and whether the specification was checked.
  const auto bearingWallRow = [&] {
    const doc::Document& d = modeler.document();
    // Lane guidefix1 (不具合 11): walls selected together (and a frame there): one window for all of them.
    if (selection.size() > 1 && std::all_of(selection.begin(), selection.end(), [&](const doc::ObjectId& sid) {
          const doc::Object* so = d.find(sid);
          return so && so->attributes.count("kind") && so->attributes.at("kind") == "wall";
        })) {
      const bool framed = std::any_of(d.objects().begin(), d.objects().end(), [](const doc::Object& so) {
        const auto* g = std::get_if<doc::GroupNode>(&so.recipe.base);
        return g && !g->constructionFrame.empty();
      });
      if (!framed) return;
      auto* title = new QLabel(tr("<b>耐力壁を入れる</b>"));
      title->setObjectName(QStringLiteral("partTitle"));
      form_->addRow(title);
      auto* open = new QPushButton(tr("選んだ壁へまとめて入れる..."));
      open->setObjectName(QStringLiteral("bearingWallsOpen"));
      open->setToolTip(tr("選んだ壁の区間を並べます。印を付けた所へ、同じ種類の耐力壁を一度に入れます（Ctrl+Z で 1 回で戻せます）"));
      form_->addRow(open);
      connect(open, &QPushButton::clicked, this, [this] { emit bearingWallsRequested(); });
      return;
    }
    if (selection.empty() || selection.size() > 2) return;
    for (const auto& sid : selection) {
      const doc::Object* so = d.find(sid);
      if (!so || !so->attributes.count("kind")) return;
      const std::string& k = so->attributes.at("kind");
      if (selection.size() == 1 && k != "wall") return;
      if (selection.size() == 2 && k != "column" && k != "through_column") return;
    }
    const nlohmann::json choices = construction::bearingWallChoices(modeler, selection);
    if (choices.at("intervals").empty() && !choices.contains("problem")) return;
    auto* title = new QLabel(tr("<b>耐力壁を入れる</b>"));
    title->setObjectName(QStringLiteral("partTitle"));
    form_->addRow(title);
    if (choices.at("intervals").empty()) {
      auto* hint = new QLabel(withoutAiWords(QString::fromStdString(choices.at("problem").get<std::string>())));
      hint->setObjectName(QStringLiteral("bearingWallProblem"));
      hint->setWordWrap(true);
      form_->addRow(hint);
      return;
    }
    auto* interval = new QComboBox;
    interval->setObjectName(QStringLiteral("bearingWallInterval"));
    for (const auto& i : choices.at("intervals")) {
      QString label = QString::fromStdString(i.at("label").get<std::string>());
      if (i.contains("blocked")) label += tr("（%1）").arg(QString::fromStdString(i.at("blocked").get<std::string>()));
      interval->addItem(label, QString::fromStdString(i.at("args").dump()));
    }
    interval->setToolTip(tr("柱と柱の間（通り芯の交点の間）。開口のある区間には入りません"));
    form_->addRow(tr("区間"), interval);
    // Lane facepanel (M-7) / gui2: the kind and, for a 面材 row, the material and nail (shared with the window).
    const BearingWallKindRows rows = BearingWallKindRows::add(form_, nullptr, choices.at("kinds"), QStringLiteral("bearingWall"));
    auto* verified = new QCheckBox(tr("壁の仕様（施工・断面・接合）を確かめた"));
    verified->setObjectName(QStringLiteral("bearingWallVerified"));
    verified->setToolTip(tr("確かめるまで壁量には数えません（形からは決めません）"));
    form_->addRow(verified);
    auto* apply = new QPushButton(tr("耐力壁を入れる"));
    apply->setObjectName(QStringLiteral("bearingWallApply"));
    apply->setToolTip(tr("筋かい・端の柱・柱頭柱脚の接合（N値）・壁量の壁を一度に入れます（Ctrl+Z で 1 回で戻せます）"));
    form_->addRow(apply);
    connect(apply, &QPushButton::clicked, this, [this, interval, rows, verified] {
      nlohmann::json args = nlohmann::json::parse(interval->currentData().toString().toStdString());
      rows.write(args);
      args["verified"] = verified->isChecked();
      emit bearingWallRequested(QString::fromStdString(args.dump()));
    });
  };
  // Lane wallframe (M-6): walls selected: 架構を作る (the timber frame from the walls drawn, generate_frame from_walls).
  const auto wallFrameRow = [&] {
    if (selection.empty()) return;
    for (const auto& sid : selection) {
      const doc::Object* so = modeler.document().find(sid);
      if (!so || !so->attributes.count("kind") || so->attributes.at("kind") != "wall") return;
    }
    bool framed = false;
    nlohmann::json made = nlohmann::json::object();  // lane wallframe2: the options the frame was made with
    for (const auto& o : modeler.document().objects())
      if (const auto* g = std::get_if<doc::GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) {
        framed = true;
        const auto manifest = nlohmann::json::parse(g->constructionFrame, nullptr, false);
        if (manifest.is_object() && manifest.contains("inputs") && manifest.at("inputs").contains("from_walls") &&
            manifest.at("inputs").at("from_walls").is_object())
          made = manifest.at("inputs").at("from_walls").value("options", nlohmann::json::object());
      }
    if (!made.is_object()) made = nlohmann::json::object();
    auto* title = new QLabel(tr("<b>架構</b>"));
    title->setObjectName(QStringLiteral("partTitle"));
    form_->addRow(title);
    foldValue("frame", framed ? tr("作ってある") : tr("まだ"));
    auto* make = new QPushButton(framed ? tr("壁から架構を作り直す") : tr("壁から架構を作る"));
    make->setObjectName(QStringLiteral("wallFrameApply"));
    make->setToolTip(tr("描いた壁の線・角・T 字・十字・開口から、柱・間柱・土台・横架材・まぐさ・窓台・受けを作ります"
                        "（通り芯が無くても作れます。AI の generate_frame {from_walls} と同じ。Ctrl+Z で 1 回で戻せます）"));
    // Lane wallframe2: what goes in besides the columns, sills and beams (the same as from_walls' options).
    auto* studs = new QCheckBox(tr("内部の壁に間柱"));
    studs->setObjectName(QStringLiteral("wallFrameInteriorStuds"));
    studs->setChecked(made.value("interior_studs", true));
    studs->setToolTip(tr("内部の壁にも、外周と同じに 1 マスの真ん中に間柱を立てます（窓の脇の縦材は片側 1 本のまま）"));
    auto* sides = new QCheckBox(tr("幅 910 を超える開口の脇に柱"));
    sides->setObjectName(QStringLiteral("wallFrameOpeningSideColumns"));
    sides->setChecked(made.value("opening_side_columns", std::string("none")) == "auto");
    sides->setToolTip(tr("開口の縁から柱が外れる最初の半モジュール（455）に柱を立てます。既定は立てずに受けで受けます"
                         "（照合 MOD-01 はこの柱を「開口の脇の柱」として対象外にします）"));
    form_->addRow(studs);
    form_->addRow(sides);
    form_->addRow(make);
    connect(make, &QPushButton::clicked, this, [this, studs, sides] {
      nlohmann::json options = {{"interior_studs", studs->isChecked()},
                                {"opening_side_columns", sides->isChecked() ? "auto" : "none"}};
      emit wallFrameRequested(QString::fromStdString(options.dump()));
    });
  };
  if (selection.size() != 1) {
    QString text = selection.empty() ? tr("未選択") : tr("%1 個のオブジェクト").arg(selection.size());
    if (!elementSummary.isEmpty()) text = tr("選択: %1").arg(elementSummary) + QStringLiteral("\n") + text;
    form_->addRow(new QLabel(text));
    // Lane gui3 (hands-on report 2-1): walls selected together are put on the levels together (one undo step): the
    // same 下端・上端のレベル rows as one wall has, blank when they differ.
    if (selection.size() > 1 && !modeler.levels().empty()) {
      bool allWalls = true;
      for (const doc::ObjectId& sid : selection) {
        const doc::Object* w = modeler.document().find(sid);
        allWalls &= w && w->attributes.count("kind") && w->attributes.at("kind") == "wall";
      }
      if (allWalls) {
        auto* title = new QLabel(tr("<b>壁 %1 枚</b>").arg(selection.size()));
        title->setObjectName(QStringLiteral("wallsTitle"));
        form_->addRow(title);
        const std::vector<doc::ObjectId> ids = selection;
        auto row = [&](bool top, const QString& label) {
          auto* level = new QComboBox;
          level->setObjectName(top ? QStringLiteral("wallsLevelTop") : QStringLiteral("wallsLevelBase"));
          level->addItem(tr("（それぞれのまま）"), QStringLiteral("\x01"));
          level->addItem(tr("なし（レベルに付けない）"), QString());
          for (const doc::FloorLevel& l : modeler.levels())
            level->addItem(tr("%1（%2）").arg(QString::fromStdString(l.name),
                                            QString::fromStdString(units::formatLength(l.elevation))),
                           QString::fromStdString(l.id));
          std::set<std::string> values;
          for (const doc::ObjectId& sid : ids) {
            const doc::Object* w = modeler.document().find(sid);
            const auto it = w->attributes.find(top ? "top_level" : "base_level");
            values.insert(it == w->attributes.end() ? std::string() : it->second);
          }
          if (values.size() == 1) {
            const int at = level->findData(QString::fromStdString(*values.begin()));
            if (at > 0) level->setCurrentIndex(at);
          }
          level->setToolTip(top ? tr("選んだ壁の上端を、まとめてこのレベルに付けます（角・T 字も付け直す。元に戻す 1 回）")
                                : tr("選んだ壁の足元を、まとめてこのレベルに付けます（元に戻す 1 回）"));
          connect(level, &QComboBox::activated, this, [this, ids, top, level] {
            const QString value = level->currentData().toString();
            if (value != QStringLiteral("\x01")) emit levelsAttachmentEdited(ids, top, value);
          });
          form_->addRow(label, level);
        };
        row(false, tr("下端のレベル"));
        row(true, tr("上端のレベル"));
      }
    }
    addRoomsFinishRows(modeler, selection);  // lane guidefix1 (不具合 12)
    if (selection.size() > 1) addRoofsBuildUpRow(this, form_, selection, modeler.document());
    inSection("joints");
    floorPostRow();
    addRoofFrameStaleRow(modeler, selection);  // lane roofux1fix
    addRoofMemberRows(modeler, selection);  // lane roofmat1
    addFrameMemberRows(modeler, selection);  // lane gui2 (docs/453 §2.3): first - what asks to be looked at, 耐力壁を外す
    addColumnJointRows(modeler, selection);  // lane fix3: the columns' 柱頭・柱脚 金物
    jointRow();
    inSection("stale");
    addWallsStaleRow(modeler, selection);  // lane gui2 (docs/453 §2.3): walls changed since the frame was made
    inSection("bearing");
    bearingWallRow();
    inSection("frame");
    wallFrameRow();
    return;
  }
  const doc::Document& document = modeler.document();
  const doc::Object* o = document.find(selection.front());
  if (!o) return;
  const doc::ObjectId id = o->id;
  inSection("joints");
  floorPostRow();  // docs/lanes/permit-gaps.md: a steel floor post: its product first
  inSection("stale");
  addRoofFrameStaleRow(modeler, selection);  // lane roofux1fix: the roof changed since the frame under it was made
  addRoofMemberRows(modeler, selection);  // lane roofmat1: 野地板・鼻隠し・けらばの腕木: their 材料 first
  addFrameMemberRows(modeler, selection);  // lane gui2: a frame's member: its notes, 耐力壁を外す, the frame's staleness
  inSection("joints");
  addColumnJointRows(modeler, selection);  // lane fix3: a frame column: the 金物 put at its 柱頭・柱脚
  jointRow();      // lane frame238 (B): a member's joint / a brace's cross reinforcement
  inSection("stale");
  addWallsStaleRow(modeler, selection);          // lane gui2: walls changed since the frame was made (first)
  inSection("bearing");
  addHostedBearingWallRows(modeler, selection);  // lane gui2: a wall: its bearing walls, 外す
  bearingWallRow();  // lane bearingwall (M-5): a wall: 耐力壁を入れる
  {
    QStringList put;
    for (const QLabel* l : sections_.at("bearing")->parentWidget()->findChildren<QLabel*>(QStringLiteral("hostedBearingWall")))
      put << l->property("kindName").toString();
    foldValue("bearing", put.isEmpty() ? tr("なし") : put.join(tr("・")));
  }
  inSection("frame");
  wallFrameRow();    // lane wallframe (M-6): a wall: 架構を作る
  inSection("main");

  // ===== A roof (docs/90 G-08): kind, storey, reference, sizes - the same order as other parts.
  if (const auto kind = o->attributes.find("kind"); kind != o->attributes.end() && kind->second == "roof") {
    auto* title = new QLabel(tr("<b>屋根</b>"));
    title->setObjectName(QStringLiteral("partTitle"));
    form_->addRow(title);
    const auto roof = modeler.roofInfo(id);
    if (!roof) {
      auto* why = new QLabel(userMessage(QString::fromStdString(roof.error())));
      why->setObjectName(QStringLiteral("roofProblem"));
      why->setWordWrap(true);
      form_->addRow(why);
    } else {
      auto* kinds = new QComboBox;
      kinds->setObjectName(QStringLiteral("roofKind"));
      kinds->addItem(tr("切妻"), QStringLiteral("gable"));
      kinds->addItem(tr("寄棟"), QStringLiteral("hip"));
      kinds->addItem(tr("片流れ"), QStringLiteral("shed"));
      kinds->setCurrentIndex(std::max(0, kinds->findData(QString::fromStdString(roof->spec.kind))));
      kinds->setEnabled(!o->locked);
      connect(kinds, &QComboBox::activated, this, [this, id, kinds] {
        emit roofEdited(id, QStringLiteral("kind"), 0.0, kinds->currentData().toString());
      });
      form_->addRow(tr("種類"), kinds);
      // Lane persona1b (K-06): a 片流れ's way down, on the screen (it was the AI's change_roof fall only).
      if (roof->spec.kind == "shed") {
        auto* fall = new QComboBox;
        fall->setObjectName(QStringLiteral("roofFall"));
        const std::pair<QString, QString> ways[] = {{tr("図面の下へ（−Y）"), QStringLiteral("0,-1")},
                                                    {tr("図面の上へ（＋Y）"), QStringLiteral("0,1")},
                                                    {tr("図面の右へ（＋X）"), QStringLiteral("1,0")},
                                                    {tr("図面の左へ（−X）"), QStringLiteral("-1,0")}};
        for (const auto& [words, code] : ways) fall->addItem(words, code);
        const double fx = roof->spec.fallX, fy = roof->spec.fallY;
        int at = -1;
        if (std::abs(fx) < 1e-6 && fy < -1e-6) at = 0;
        else if (std::abs(fx) < 1e-6 && fy > 1e-6) at = 1;
        else if (std::abs(fy) < 1e-6 && fx > 1e-6) at = 2;
        else if (std::abs(fy) < 1e-6 && fx < -1e-6) at = 3;
        if (at < 0) fall->addItem(tr("斜め（%1, %2）").arg(fx, 0, 'f', 2).arg(fy, 0, 'f', 2), QStringLiteral("%1,%2").arg(fx).arg(fy));
        fall->setCurrentIndex(at < 0 ? fall->count() - 1 : at);
        fall->setToolTip(tr("片流れの下がる向き。高い側の辺が壁に付く時は、その反対へ下げます"));
        fall->setEnabled(!o->locked);
        connect(fall, &QComboBox::activated, this, [this, id, fall] {
          emit roofEdited(id, QStringLiteral("fall"), 0.0, fall->currentData().toString());
        });
        form_->addRow(tr("流れの向き"), fall);
      }
      addRoofBuildUpRow(this, form_, *o, modeler.document());  // docs/lanes/rooflayers.md (A8-6)
      QString level = tr("なし（レベルの高さにありません）");
      for (const doc::FloorLevel& l : modeler.levels())
        if (l.id == roof->level) level = tr("%1 に付いています").arg(QString::fromStdString(doc::levelLabel(modeler.document(), l.name)));
      auto* storey = new QLabel(level);
      storey->setObjectName(QStringLiteral("partStorey"));
      storey->setToolTip(tr("レベルの高さで作った屋根は、そのレベルの高さを変えると付いてきます"));
      form_->addRow(tr("階"), storey);
      auto* reference = new QLabel(tr("下面が、外周の線の上を「軒の高さ」で通る"));
      reference->setObjectName(QStringLiteral("partReference"));
      reference->setWordWrap(true);
      form_->addRow(tr("基準"), reference);
      auto size = [&](const QString& label, const char* key, double value, bool length, const QString& tip) {
        auto* spin = length ? lengthSpin(value) : new NumberSpinBox(NumberSpinBox::Kind::Plain);
        if (!length) {
          spin->setDecimals(2);
          spin->setSingleStep(0.5);
          spin->setSuffix(tr(" 寸"));
          spin->setKeyboardTracking(false);
          spin->setRange(0.1, 30.0);
          spin->setValue(value);
        } else if (QLatin1String(key) != QLatin1String("height")) {
          spin->setRange(QLatin1String(key) == QLatin1String("thickness") ? 1 : 0, 1e9);
        }
        spin->setObjectName(QStringLiteral("roofSize_") + QLatin1String(key));
        spin->setToolTip(tip);
        spin->setEnabled(!o->locked);
        const QString k = QLatin1String(key);
        const double initial = spin->value();
        connect(spin, &QDoubleSpinBox::editingFinished, this, [this, id, spin, k, initial] {
          if (std::abs(spin->value() - initial) > 1e-9) emit roofEdited(id, k, spin->value(), QString());
        });
        form_->addRow(label, spin);
      };
      size(tr("勾配"), "pitch", roof->spec.pitch, false, tr("10 に対する立ち上がり（4 寸 = 4/10）"));
      size(tr("軒の出"), "eave", roof->spec.eave, true, tr("外周の線から軒先まで（水平）"));
      size(tr("けらばの出"), "gable_eave", roof->spec.gableEave, true, tr("妻側の出（水平）。片流れでは、流れに沿う 2 辺の出。寄棟では使いません"));
      size(tr("厚さ"), "thickness", roof->spec.thickness, true, tr("勾配に直角に測った厚さ"));
      size(tr("軒の高さ"), "height", roof->spec.height, true, tr("屋根の下面が、外周の線の上を通る高さ（壁・桁の上端）"));
      if (roof->spec.kind == "gable") {
        // docs/138: which sides end in gables, for outlines with slanted sides.
        QStringList sides;
        for (const int g : roof->spec.gableSides) sides << QString::number(g + 1);
        auto* gables = new QLineEdit(sides.join(QStringLiteral(",")));
        gables->setObjectName(QStringLiteral("roofGableSides"));
        gables->setPlaceholderText(tr("自動（向かい合う平行な辺の短い方）"));
        gables->setToolTip(tr("斜めの辺がある外周で、妻（切妻の三角の面）にする辺の番号。1 番目の角から 2 番目の角までが 1。"
                              "「1,3」のように。空：向かい合う平行な 2 辺のうち短い方の組（棟が長い方になる）。直角だけの外周では使いません"));
        gables->setEnabled(!o->locked);
        const QString initial = gables->text();
        connect(gables, &QLineEdit::editingFinished, this, [this, id, gables, initial] {
          if (gables->text().trimmed() != initial) emit roofEdited(id, QStringLiteral("gable_sides"), 0.0, gables->text().trimmed());
        });
        form_->addRow(tr("妻の辺"), gables);
      }
      // docs/160: sides with a pitch / an overhang of their own, as "side:value" pairs.
      auto own = [&](const QString& label, const char* name, const char* key, const std::map<int, double>& values, const QString& tip) {
        QStringList pairs;
        for (const auto& [side, value] : values) pairs << QStringLiteral("%1:%2").arg(side + 1).arg(value, 0, 'g', 6);
        auto* edit = new QLineEdit(pairs.join(QStringLiteral(", ")));
        edit->setObjectName(QLatin1String(name));
        edit->setPlaceholderText(tr("なし（どの辺も同じ）"));
        edit->setToolTip(tip);
        edit->setEnabled(!o->locked);
        const QString initial = edit->text();
        const QString k = QLatin1String(key);
        connect(edit, &QLineEdit::editingFinished, this, [this, id, edit, initial, k] {
          if (edit->text().trimmed() != initial) emit roofEdited(id, k, 0.0, edit->text().trimmed());
        });
        form_->addRow(label, edit);
      };
      if (roof->spec.kind != "shed")
        own(tr("辺ごとの勾配"), "roofSidePitch", "side_pitch", roof->spec.sidePitch,
            tr("辺の番号と勾配を「1:6, 3:2.5」のように（1 番目の角から 2 番目の角までが 1）。書かない辺は上の「勾配」。"
               "妻の辺に書いた勾配は使いません。入れると、直角だけの外周も斜めの外周と同じ作り方になります（L 字の外の角は隅棟）"));
      own(tr("辺ごとの出"), "roofSideEave", "side_eave", roof->spec.sideEave,
          tr("辺の番号と出（mm）を「1:900, 3:300」のように。書かない辺は上の「軒の出」（妻・けらばの辺は「けらばの出」）。"
             "入れると、直角だけの外周も斜めの外周と同じ作り方になります"));
      {
        // docs/161: sides against a wall standing higher (a lower roof at the upper storey).
        QStringList sides;
        for (const int g : roof->spec.wallSides) sides << QString::number(g + 1);
        auto* line = new QWidget;
        auto* box = new QHBoxLayout(line);
        box->setContentsMargins(0, 0, 0, 0);
        auto* edit = new QLineEdit(sides.join(QStringLiteral(",")));
        edit->setObjectName(QStringLiteral("roofWallSides"));
        edit->setPlaceholderText(tr("なし"));
        edit->setToolTip(tr("屋根が、もっと高い壁（上の階の壁など）に当たって終わる辺の番号。「2,3」のように。"
                            "その辺では軒もけらばも出さず、縦に切ります（切妻・寄棟・片流れのどれでも）"));
        edit->setEnabled(!o->locked);
        const QString initial = edit->text();
        connect(edit, &QLineEdit::editingFinished, this, [this, id, edit, initial] {
          if (edit->text().trimmed() != initial) emit roofEdited(id, QStringLiteral("wall_sides"), 0.0, edit->text().trimmed());
        });
        auto* find = new QPushButton(tr("見つける"));
        find->setObjectName(QStringLiteral("roofFindWallSides"));
        find->setToolTip(tr("外周の辺のうち、この屋根の軒の高さより上まで立っている壁に沿っている辺を見つけて入れます"));
        find->setEnabled(!o->locked);
        connect(find, &QPushButton::clicked, this, [this, id] { emit roofEdited(id, QStringLiteral("wall_sides_auto"), 0.0, QString()); });
        box->addWidget(edit, 1);
        box->addWidget(find);
        form_->addRow(tr("壁に付く辺"), line);
      }
      {
        // C1-1: a lower roof drawn under the upper storey is cut by that storey's shape.
        auto* cut = new QPushButton(tr("上の階の形で切る"));
        cut->setObjectName(QStringLiteral("roofCutByUpperStorey"));
        cut->setToolTip(tr("この屋根（下屋）の外周が上の階の下まで入っている時に、上の階の壁が囲む形で屋根を切り取ります。"
                           "切った所は「壁に付く辺」になり、ほかの辺から上がって来た面が壁の所で終わります。"
                           "2 つ以上に分かれた時は、別々の屋根になります。上の階が屋根の真ん中に立つ時は、"
                           "上の階のまわりを囲む屋根（穴のあいた屋根）になります（Ctrl+Z で戻せます）"));
        cut->setEnabled(!o->locked);
        connect(cut, &QPushButton::clicked, this, [this, id] { emit roofEdited(id, QStringLiteral("cut_by_upper_storey"), 0.0, QString()); });
        auto* line = new QWidget;
        auto* box = new QHBoxLayout(line);
        box->setContentsMargins(0, 0, 0, 0);
        box->addWidget(cut);
        if (!roof->spec.holes.empty()) {
          // Roof all round an upper storey: said here, and taken back here.
          auto* holes = new QLabel(tr("穴 %1（上の階）").arg(roof->spec.holes.size()));
          holes->setObjectName(QStringLiteral("roofHoles"));
          auto* fill = new QPushButton(tr("穴をふさぐ"));
          fill->setObjectName(QStringLiteral("roofFillHoles"));
          fill->setToolTip(tr("上の階のまわりを囲む屋根の穴を無くして、外周どおりの屋根に戻します"));
          fill->setEnabled(!o->locked);
          connect(fill, &QPushButton::clicked, this, [this, id] { emit roofEdited(id, QStringLiteral("fill_holes"), 0.0, QString()); });
          box->addWidget(holes);
          box->addWidget(fill);
        }
        form_->addRow(tr("上の階との取り合い"), line);
      }
      {
        // C1-1: roofs that run into each other (ridges at different heights, a wing into a slope).
        auto* line = new QWidget;
        auto* box = new QHBoxLayout(line);
        box->setContentsMargins(0, 0, 0, 0);
        auto* join = new QPushButton(tr("当たる屋根と取り合わせる"));
        join->setObjectName(QStringLiteral("roofJoin"));
        join->setToolTip(tr("この屋根と、高さの違うほかの屋根（棟違い、屋根面に当たって来る低い翼の屋根）が当たっている時に、"
                            "ほかの屋根の建物の中に入った部分を無くして、面どうしを取り合わせます（谷ができます）。"
                            "屋根の寸法はそのままで、屋根を動かす・変えると取り合わせ直します。"
                            "軒の下を通るだけの屋根は変わりません（Ctrl+Z で戻せます）"));
        join->setEnabled(!o->locked);
        connect(join, &QPushButton::clicked, this, [this, id] { emit roofEdited(id, QStringLiteral("join_roofs"), 0.0, QString()); });
        box->addWidget(join);
        if (!roof->joins.empty()) {
          QStringList names;
          for (const doc::ObjectId& other : roof->joins)
            if (const doc::Object* partner = modeler.document().find(other)) names << QString::fromStdString(doc::shownName(partner->name));
          auto* joined = new QLabel(tr("取り合い %1").arg(roof->joins.size()));
          joined->setObjectName(QStringLiteral("roofJoins"));
          joined->setToolTip(tr("取り合わせてある屋根：%1").arg(names.join(QStringLiteral("、"))));
          auto* release = new QPushButton(tr("外す"));
          release->setObjectName(QStringLiteral("roofReleaseJoins"));
          release->setToolTip(tr("取り合わせをやめて、寸法どおりの屋根に戻します（相手の屋根も）"));
          release->setEnabled(!o->locked);
          connect(release, &QPushButton::clicked, this, [this, id] { emit roofEdited(id, QStringLiteral("release_roof_joins"), 0.0, QString()); });
          box->addWidget(joined);
          box->addWidget(release);
        }
        form_->addRow(tr("ほかの屋根との取り合い"), line);
      }
      {
        // C1-1: the flashing where the roof ends against walls (雨押さえ).
        auto* line = new QWidget;
        auto* box = new QHBoxLayout(line);
        box->setContentsMargins(0, 0, 0, 0);
        if (!roof->flashing) {
          auto* flash = new QPushButton(tr("雨押さえを付ける"));
          flash->setObjectName(QStringLiteral("roofFlash"));
          flash->setToolTip(tr("屋根が高い壁に当たって終わる所（「壁に付く辺」と、上の階を囲む穴のまわり）に、雨押さえの板金を付けます。"
                               "ほかの屋根と取り合わせてあって、この屋根が相手の屋根面に当たって終わる所（谷）には、谷板金を付けます。"
                               "屋根面にかかる幅 150・壁際の立上り 120 で作り、付けた後にここで直せます。"
                               "屋根を変える・動かすと付いて来ます（Ctrl+Z で戻せます）"));
          flash->setEnabled(!o->locked);
          connect(flash, &QPushButton::clicked, this, [this, id] { emit roofEdited(id, QStringLiteral("flash_roof"), 0.0, QString()); });
          box->addWidget(flash);
        } else {
          const bool valley = roof->flashing->valleyLength > 1.0, wall = roof->flashing->length > 1.0;
          auto* length = new QLabel(valley && wall ? tr("%1 m＋谷 %2 m").arg(roof->flashing->length / 1000.0, 0, 'f', 2).arg(roof->flashing->valleyLength / 1000.0, 0, 'f', 2)
                                    : valley       ? tr("谷 %1 m").arg(roof->flashing->valleyLength / 1000.0, 0, 'f', 2)
                                                   : tr("%1 m").arg(roof->flashing->length / 1000.0, 0, 'f', 2));
          length->setObjectName(QStringLiteral("roofFlashingLength"));
          length->setToolTip(tr("雨押さえの長さ（屋根の上の端に沿って。流れに沿う所は斜めの長さ）：水上側 %1 m、流れ方向 %2 m。"
                                "谷板金（取り合わせた屋根の屋根面に当たる所）：%3 m")
                                 .arg(roof->flashing->levelLength / 1000.0, 0, 'f', 2)
                                 .arg((roof->flashing->length - roof->flashing->levelLength) / 1000.0, 0, 'f', 2)
                                 .arg(roof->flashing->valleyLength / 1000.0, 0, 'f', 2));
          box->addWidget(length);
          auto size = [&](const QString& label, const char* key, double value, const QString& tip) {
            auto* spin = lengthSpin(value);
            spin->setRange(10, 1000);
            spin->setValue(value);
            spin->setObjectName(QStringLiteral("roofFlashing_") + QLatin1String(key));
            spin->setToolTip(tip);
            spin->setEnabled(!o->locked);
            const QString k = QStringLiteral("flashing_") + QLatin1String(key);
            const double initial = spin->value();
            connect(spin, &QDoubleSpinBox::editingFinished, this, [this, id, spin, k, initial] {
              if (std::abs(spin->value() - initial) > 1e-9) emit roofEdited(id, k, spin->value(), QString());
            });
            box->addWidget(new QLabel(label));
            box->addWidget(spin);
          };
          size(tr("立上り"), "rise", roof->flashing->rise, tr("壁際の立上り（屋根の上の面から、まっすぐ上に測った高さ）"));
          size(tr("幅"), "width", roof->flashing->width, tr("屋根面にかかる幅（壁の線から、水平に測った幅）"));
          auto* remove = new QPushButton(tr("外す"));
          remove->setObjectName(QStringLiteral("roofRemoveFlashing"));
          remove->setToolTip(tr("この屋根の雨押さえを無くします（雨押さえを選んで消しても同じです）"));
          remove->setEnabled(!o->locked);
          connect(remove, &QPushButton::clicked, this, [this, id] { emit roofEdited(id, QStringLiteral("remove_flashing"), 0.0, QString()); });
          box->addWidget(remove);
        }
        form_->addRow(tr("雨押さえ"), line);
      }
      {
        // docs/lanes/roofparts1.md: the parts on this roof, and the window that puts, changes and removes them.
        std::map<std::string, int> count;
        int lost = 0;
        for (const doc::PlacedRoofPart& p : doc::roofParts(modeler.document(), true))
          if (p.roof == id) ++count[p.spec.kind], lost += !p.lost.empty();
        QString text;
        for (const std::string& k : doc::roofPartKinds())
          if (count.count(k)) text += (text.isEmpty() ? QString() : tr("・")) + QString::fromUtf8(doc::roofPartWord(k)) + QStringLiteral(" %1").arg(count[k]);
        auto* line = new QWidget;
        auto* box = new QHBoxLayout(line);
        box->setContentsMargins(0, 0, 0, 0);
        auto* said = new QLabel((text.isEmpty() ? tr("なし") : text) + (lost ? tr("（付く所が無い %1）").arg(lost) : QString()));
        said->setObjectName(QStringLiteral("roofPartsCount"));
        said->setWordWrap(true);
        auto* open = new QPushButton(tr("屋根の部品..."));
        open->setObjectName(QStringLiteral("roofPartsOpen"));
        open->setToolTip(tr("この屋根に、軒樋・竪樋・雪止め・トップライト・換気棟を置く・直す・消す"));
        open->setEnabled(!o->locked);
        connect(open, &QPushButton::clicked, this, [this, id] { emit roofPartsRequested(id); });
        box->addWidget(said, 1);
        box->addWidget(open);
        form_->addRow(tr("部品"), line);
      }
      addRoofMembersOfRoofRow(modeler, *o);  // lane roofmat1
      addTypeRow(this, form_, modeler, *o, tr("勾配・厚さ・軒の出・けらばの出"));
      auto row = [&](const QString& label, const QString& text, const char* name) {
        auto* value = new QLabel(text);
        value->setObjectName(QLatin1String(name));
        form_->addRow(label, value);
      };
      {
        // The walls under it: up to its underside, or flat again.
        const std::size_t fitted = modeler.wallsFittedToRoof(id).size();
        const std::size_t under = modeler.wallsUnderRoof(id).size();
        auto* line = new QWidget;
        auto* box = new QHBoxLayout(line);
        box->setContentsMargins(0, 0, 0, 0);
        auto* state = new QLabel(fitted > 0 ? tr("%1 枚が屋根まで").arg(fitted) : tr("合わせていない（下に %1 枚）").arg(under));
        state->setObjectName(QStringLiteral("roofWallsState"));
        auto* fit = new QPushButton(tr("合わせる"));
        fit->setObjectName(QStringLiteral("roofFitWalls"));
        fit->setToolTip(tr("この屋根の下にある壁（壁ツールで描いた壁）の上端を、屋根の下面まで伸ばして合わせます。"
                           "妻側の壁は三角になります。壁は壁のまま（長さ・仕様・開口を直せます）"));
        fit->setEnabled(under > 0);
        auto* release = new QPushButton(tr("外す"));
        release->setObjectName(QStringLiteral("roofReleaseWalls"));
        release->setToolTip(tr("合わせた壁を、元の高さの平らな上端に戻します"));
        release->setEnabled(fitted > 0);
        connect(fit, &QPushButton::clicked, this, [this, id] { emit roofWallsRequested(id, true); });
        connect(release, &QPushButton::clicked, this, [this, id] { emit roofWallsRequested(id, false); });
        box->addWidget(state, 1);
        box->addWidget(fit);
        box->addWidget(release);
        form_->addRow(tr("下の壁"), line);
        if (const auto gaps = doc::Modeler::wallsWithGapUnderRoof(modeler.document(), id); !gaps.empty()) {  // lane blankwalk5
          auto* close = new QPushButton(tr("すき間を閉じる（長い外壁 %1 枚）").arg(gaps.size()));
          close->setObjectName(QStringLiteral("roofCloseGaps"));
          close->setToolTip(tr("この屋根の下に一部だけ入る外壁の、その部分だけを屋根の下面まで伸ばします。ほかの部分の高さは変わりません（Ctrl+Z で戻せます）"));
          connect(close, &QPushButton::clicked, this, [this, id] { emit roofGapsRequested(id); });
          form_->addRow(tr("三角のすき間"), close);
        }
      }
      row(tr("屋根面積"), tr("%1 ㎡（勾配なりの上面）").arg(roof->slopeArea / 1e6, 0, 'f', 2), "roofSlopeArea");
      row(tr("水平投影"), tr("%1 ㎡（軒の出を含む）").arg(roof->planArea / 1e6, 0, 'f', 2), "roofPlanArea");
      row(tr("いちばん高い所"), tr("%1 mm").arg(roof->ridgeHeight, 0, 'f', 1), "roofRidgeHeight");
    }
  }

  // ===== A canopy (docs/147, docs/154): its sizes, made again over its opening when changed.
  if (const auto kind = o->attributes.find("kind"); kind != o->attributes.end() && kind->second == "canopy") {
    auto* title = new QLabel(tr("<b>庇</b>"));
    title->setObjectName(QStringLiteral("partTitle"));
    form_->addRow(title);
    const auto spec = modeler.canopySpec(id);
    if (!spec) {
      auto* why = new QLabel(userMessage(QString::fromStdString(spec.error())));
      why->setWordWrap(true);
      form_->addRow(why);
    } else {
      auto size = [&](const QString& label, const char* key, double value, double low, double high, const QString& tip) {
        auto* spin = lengthSpin(value);
        spin->setRange(low, high);
        spin->setValue(value);
        spin->setObjectName(QStringLiteral("canopySize_") + QLatin1String(key));
        spin->setToolTip(tip);
        spin->setEnabled(!o->locked);
        const QString k = QLatin1String(key);
        connect(spin, &QDoubleSpinBox::editingFinished, this, [this, id, spin, k, value] {
          if (std::abs(spin->value() - value) > 1e-9) emit canopyEdited(id, k, spin->value());
        });
        form_->addRow(label, spin);
      };
      size(tr("出"), "depth", spec->depth, 100, 5000, tr("開口をあけた面から先まで（水平）"));
      size(tr("厚さ"), "thickness", spec->thickness, 10, 500, tr("板の厚さ"));
      size(tr("両側の長さ"), "extra", spec->extra, 0, 2000, tr("開口の幅より、片側でどれだけ長いか"));
      size(tr("開口の上から"), "above", spec->above, 0, 2000, tr("開口の上端から、庇の下の面まで"));
    }
  }

  // ===== A bay window (出窓, docs/lanes/baywindow.md): what it is, how it counts, 「出窓を直す...」 and the front
  // window's product (the wall opening's サッシ).
  if (const auto kind = o->attributes.find("kind"); kind != o->attributes.end() && kind->second == "baywindow") {
    auto* title = new QLabel(tr("<b>出窓</b>"));
    title->setObjectName(QStringLiteral("partTitle"));
    form_->addRow(title);
    const nlohmann::json all = nlohmann::json::parse(doc::bayWindowsJson(modeler.document()), nullptr, false);
    std::string host, opening;
    for (const auto& b : all.value("bay_windows", nlohmann::json::array())) {
      if (b.value("id", std::string()) != id) continue;
      host = b.value("host", std::string());
      opening = b.value("opening", std::string());
      const double fl = b.value("floor_level", 0.0);
      form_->addRow(tr("形"), new QLabel(QString::fromStdString(b.value("shape_label", std::string()))));
      form_->addRow(tr("大きさ"), new QLabel(tr("幅 %1 × 出 %2 mm").arg(b.value("outer_width", 0.0), 0, 'f', 0).arg(b.value("depth", 0.0), 0, 'f', 0)));
      form_->addRow(tr("台の上面"), new QLabel(tr("FL+%1").arg(b.value("sill_z", 0.0) - fl, 0, 'f', 0)));
      form_->addRow(tr("屋根"), new QLabel(QString::fromStdString(b.value("roof_label", std::string()))));
      QStringList windows;
      for (const auto& w : b.value("windows", nlohmann::json::array()))
        windows << tr("%1 %2×%3").arg(w.value("face", std::string()) == "front" ? tr("前面") : w.value("face", std::string()) == "left" ? tr("左の袖") : tr("右の袖"))
                       .arg(w.value("width", 0.0), 0, 'f', 0).arg(w.value("height", 0.0), 0, 'f', 0);
      form_->addRow(tr("窓"), new QLabel(windows.isEmpty() ? tr("なし") : windows.join(QStringLiteral("、"))));
      const nlohmann::json j = b.value("judgement", nlohmann::json::object());
      auto* state = new QLabel(QString::fromStdString(j.value("state", std::string())));
      state->setObjectName(QStringLiteral("bay_state"));
      form_->addRow(tr("床面積・建築面積"), state);
      auto* why = new QLabel(QString::fromStdString(j.value("text", std::string())));
      why->setWordWrap(true);
      why->setObjectName(QStringLiteral("bay_judgement"));
      form_->addRow(tr("判定"), why);
      for (const auto& l : b.value("look_at", nlohmann::json::array())) {
        auto* look = new QLabel(QString::fromStdString(l.get<std::string>()));
        look->setWordWrap(true);
        form_->addRow(tr("見る事"), look);
      }
    }
    auto* change = new QToolButton;
    change->setObjectName(QStringLiteral("bayWindowChange"));
    change->setText(tr("出窓を直す..."));
    change->setEnabled(!o->locked);
    connect(change, &QToolButton::clicked, this, [this, id] { emit bayWindowRequested(id, 0); });
    form_->addRow(change);
    // The front window's product: the wall opening's (the catalog's window, docs/lanes/sash.md).
    int index = 0;
    if (const auto list = doc::Modeler::openingsIn(modeler.document(), host))
      for (const auto& op : *list)
        if (op.id == opening) index = static_cast<int>(op.index);
    if (index > 0) {
      auto* sash = new QToolButton;
      sash->setObjectName(QStringLiteral("bayWindowSash"));
      sash->setText(tr("前面の窓の製品（サッシ）を選ぶ..."));
      sash->setToolTip(tr("出窓の前面の窓は、壁の開口の建具です。LIXIL のカタログから製品を選ぶと、建具表・採光・防火設備に入ります"));
      connect(sash, &QToolButton::clicked, this, [this, host, index] { emit openingSashRequested(host, index); });
      form_->addRow(sash);
    }
  }

  // ===== A part on a roof (docs/lanes/roofparts1.md): what it is and 「屋根の部品を直す...」.
  if (const auto part = doc::roofPartOf(modeler.document(), *o)) {
    auto* title = new QLabel(tr("<b>%1（屋根の部品）</b>").arg(QString::fromUtf8(doc::roofPartWord(part->spec.kind))));
    title->setObjectName(QStringLiteral("partTitle"));
    form_->addRow(title);
    if (const doc::Object* roof = modeler.document().find(part->roof)) form_->addRow(tr("屋根"), new QLabel(QString::fromStdString(roof->name)));
    auto* what = new QLabel(QString::fromStdString(part->words()));
    what->setObjectName(QStringLiteral("roofPartWords"));
    what->setWordWrap(true);
    form_->addRow(tr("内容"), what);
    if (!part->lost.empty()) {
      auto* why = new QLabel(tr("%1。屋根伏図には描いていません。置き直すか消します").arg(QString::fromStdString(part->lost)));
      why->setObjectName(QStringLiteral("roofPartLost"));
      why->setWordWrap(true);
      form_->addRow(tr("要確認"), why);
    }
    auto* change = new QToolButton;
    change->setObjectName(QStringLiteral("roofPartChange"));
    change->setText(tr("屋根の部品を直す..."));
    change->setEnabled(!o->locked);
    connect(change, &QToolButton::clicked, this, [this, id] { emit roofPartsRequested(id); });
    form_->addRow(change);
  }

  // ===== A porch / outside steps (docs/lanes/porch.md): what it is, how it counts, and 「ポーチを直す...」.
  if (const auto kind = o->attributes.find("kind"); kind != o->attributes.end() && kind->second == "porch") {
    auto* title = new QLabel(tr("<b>ポーチ・外の段</b>"));
    title->setObjectName(QStringLiteral("partTitle"));
    form_->addRow(title);
    const nlohmann::json all = nlohmann::json::parse(doc::porchesJson(modeler.document()), nullptr, false);
    for (const auto& p : all.value("porches", nlohmann::json::array())) {
      if (p.value("id", std::string()) != id) continue;
      auto text = [](const nlohmann::json& j, const char* key) { return QString::fromStdString(j.value(key, std::string())); };
      form_->addRow(tr("種類"), new QLabel(text(p, "type_label")));
      if (p.value("type", std::string()) == "slope") {  // docs/lanes/porch2.md
        form_->addRow(tr("勾配"), new QLabel(tr("%1（高低差 %2・長さ %3 mm）").arg(text(p, "gradient")).arg(p.value("rise", 0.0), 0, 'f', 0)
                                               .arg(p.value("length", 0.0), 0, 'f', 0)));
        form_->addRow(tr("幅"), new QLabel(tr("%1 mm").arg(p.value("width", 0.0), 0, 'f', 0)));
        const std::string r = p.value("rails", std::string("none"));
        form_->addRow(tr("手摺"), new QLabel(r == "none" ? tr("なし") : r == "both" ? tr("両側") : r == "outer" ? tr("外側") : r == "wall" ? tr("壁側")
                                             : r == "left" ? tr("左") : tr("右")));
        form_->addRow(tr("柱"), new QLabel(tr("%1 本").arg(p.value("posts", nlohmann::json::array()).size())));
      } else {
      form_->addRow(tr("大きさ"), new QLabel(tr("%1 × %2 mm").arg(p.value("width", 0.0), 0, 'f', 0).arg(p.value("depth", 0.0), 0, 'f', 0)));
      form_->addRow(tr("床の高さ"), new QLabel(tr("GL+%1（FL%2）").arg(p.value("gl_offset", 0.0), 0, 'f', 0)
                                                     .arg(QString::number(p.value("fl_offset", 0.0), 'f', 0))));
      form_->addRow(tr("段"), new QLabel(tr("%1 段（蹴上 %2・踏面 %3）").arg(p.value("steps", 0)).arg(p.value("rise", 0.0), 0, 'f', 0)
                                            .arg(p.value("tread", 0.0), 0, 'f', 0)));
      }
      for (const auto& [label, key] : {std::pair{tr("床面積"), "floor_area"}, std::pair{tr("建築面積"), "building_area"}}) {
        auto* why = new QLabel(QString::fromStdString(p.value(key, nlohmann::json::object()).value("text", std::string())));
        why->setWordWrap(true);
        why->setObjectName(QStringLiteral("porch_") + QLatin1String(key));
        form_->addRow(label, why);
      }
      for (const auto& problem : p.value("problems", nlohmann::json::array())) {
        auto* why = new QLabel(QString::fromStdString(problem.get<std::string>()));
        why->setWordWrap(true);
        form_->addRow(tr("要確認"), why);
      }
    }
    const auto info = doc::porchOf(modeler.document(), *o);
    const bool slope = info && info->slope();
    auto* change = new QToolButton;
    change->setObjectName(QStringLiteral("porchChange"));
    change->setText(slope ? tr("スロープを直す...") : tr("ポーチを直す..."));
    change->setEnabled(!o->locked);
    connect(change, &QToolButton::clicked, this, [this, id] { emit porchRequested(id, 0, {}); });
    form_->addRow(change);
    // docs/lanes/porch2.md: a slope down from this porch (its landing).
    if (info && !slope && info->spec.type != "ground") {
      auto* addSlope = new QToolButton;
      addSlope->setObjectName(QStringLiteral("porchAddSlope"));
      addSlope->setText(tr("スロープを付ける..."));
      addSlope->setToolTip(tr("このポーチを踊り場にして、横か前へ地面まで下りるスロープ（勾配・幅・手摺・柱）を付けます（AI からは make_slope）"));
      addSlope->setEnabled(!o->locked);
      connect(addSlope, &QToolButton::clicked, this, [this, id] { emit porchRequested(id, 0, QStringLiteral("slope")); });
      form_->addRow(addSlope);
    }
  }

  // ===== A balcony (docs/163): its place on its wall, its sizes, its rail, how it counts as floor area.
  if (const auto kind = o->attributes.find("kind"); kind != o->attributes.end() && kind->second == "balcony") {
    auto* title = new QLabel(tr("<b>バルコニー</b>"));
    title->setObjectName(QStringLiteral("partTitle"));
    form_->addRow(title);
    const auto spec = modeler.balconySpec(id);
    if (!spec) {
      auto* why = new QLabel(userMessage(QString::fromStdString(spec.error())));
      why->setWordWrap(true);
      form_->addRow(why);
    } else {
      auto size = [&](const QString& label, const char* key, double value, double low, double high, const QString& tip) {
        auto* spin = lengthSpin(value);
        spin->setRange(low, high);
        spin->setValue(value);
        spin->setObjectName(QStringLiteral("balconySize_") + QLatin1String(key));
        spin->setToolTip(tip);
        spin->setEnabled(!o->locked);
        const QString k = QLatin1String(key);
        connect(spin, &QDoubleSpinBox::editingFinished, this, [this, id, spin, k, value] {
          if (std::abs(spin->value() - value) > 1e-9) emit balconyEdited(id, k, spin->value(), QString());
        });
        form_->addRow(label, spin);
      };
      auto choice = [&](const QString& label, const char* key, const QString& current, const QList<QPair<QString, QString>>& items, const QString& tip) {
        auto* combo = new QComboBox;
        combo->setObjectName(QStringLiteral("balcony_") + QLatin1String(key));
        for (const auto& item : items) combo->addItem(item.first, item.second);
        combo->setCurrentIndex(std::max(0, combo->findData(current)));
        combo->setToolTip(tip);
        combo->setEnabled(!o->locked);
        const QString k = QLatin1String(key);
        connect(combo, qOverload<int>(&QComboBox::activated), this, [this, id, combo, k, current](int) {
          if (combo->currentData().toString() != current) emit balconyEdited(id, k, 0.0, combo->currentData().toString());
        });
        form_->addRow(label, combo);
      };
      size(tr("壁の上の位置"), "along", spec->along, 0, 100000, tr("壁の描き始めの端から、バルコニーの真ん中まで（壁の線に沿って）"));
      choice(tr("付く面"), "side", QString::number(spec->side >= 0 ? 1 : -1),
             {{tr("壁の線の左（描いた向きに見て）"), QStringLiteral("1")}, {tr("壁の線の右"), QStringLiteral("-1")}},
             tr("壁のどちらの面から出すか。仕様のある外壁は、左が外です"));
      size(tr("幅"), "width", spec->width, 300, 20000, tr("壁に沿った長さ"));
      size(tr("出"), "depth", spec->depth, 300, 5000, tr("壁の面から先まで（水平）"));
      size(tr("床の高さ"), "top", spec->top, -100000, 100000, tr("バルコニーの床の上の面の高さ"));
      size(tr("床の厚さ"), "thickness", spec->thickness, 50, 500, tr("床の板の厚さ"));
      choice(tr("手すり"), "rail", QString::fromStdString(spec->rail),
             {{tr("腰壁"), QStringLiteral("wall")}, {tr("手すり（笠木と柱）"), QStringLiteral("bars")}, {tr("なし"), QStringLiteral("none")}},
             tr("壁でない 3 方に付けます"));
      if (spec->rail != "none") size(tr("手すりの高さ"), "rail_height", spec->railHeight, 300, 2000, tr("床の上の面から、手すり・腰壁の上端まで"));
      // docs/167: posts under its front edge.
      choice(tr("柱"), "posts", QString::number(spec->posts),
             {{tr("なし（壁から持ち出し）"), QStringLiteral("0")}, {tr("2 本（先の角）"), QStringLiteral("2")}, {tr("3 本"), QStringLiteral("3")},
              {tr("4 本"), QStringLiteral("4")}, {tr("5 本"), QStringLiteral("5")}, {tr("6 本"), QStringLiteral("6")}},
             tr("先の辺の下に立てる柱。下の階のレベルから床の下まで。柱があると、建築面積は柱の中心線まで全部入れます"));
      if (spec->posts > 0) size(tr("柱の太さ"), "post_size", spec->postSize, 50, 500, tr("柱の角の寸法（正方形）"));
      // docs/168: round the outer corner.
      choice(tr("角を回る"), "wrap", QString::fromStdString(spec->wrap),
             {{tr("回らない"), QString()}, {tr("描き始めの端で回る"), QStringLiteral("start")}, {tr("描き終わりの端で回る"), QStringLiteral("end")}},
             tr("壁の端の外の角で、となりの壁にまたがる L 字にします。壁に沿っては「幅」の向こうの端から角まで、となりの壁には下の「回った先の長さ」"));
      if (!spec->wrap.empty())
        size(tr("回った先の長さ"), "wrap_length", spec->wrapLength, 300, 20000, tr("角から、となりの壁の外の面に沿った長さ"));
      choice(tr("床面積"), "floor_area", QString::fromStdString(spec->floorArea),
             {{tr("通達どおり（自動）"), QString()}, {tr("全部入れる"), QStringLiteral("count")}, {tr("入れない"), QStringLiteral("exclude")}},
             tr("法の床面積。自動では、通達（昭和 61 年 住指発第 115 号）どおり：開放の高さが 1.1 m 以上かつ天井の高さの 1/2 以上なら、"
                "壁の中心線から 2 m までは入れず、その先だけ入れます。足りなければ全部入れます。特定行政庁の取扱いが違う時は、手で選び直します。"
                "建築面積は、壁の中心線から 1 m 以上出た分を、端（先と両側。建物に付く側を除く）から 1 m 下がった線の内側まで自動で入れます"));
      // Lane persona3a (K-11): its waterproofing and drainage, as words (the plans' note; stage 6 asks for them).
      auto words = [&](const QString& label, const char* key, const std::string& current, const QString& example, const QString& tip) {
        auto* edit = new QLineEdit(QString::fromStdString(current));
        edit->setObjectName(QStringLiteral("balcony_") + QLatin1String(key));
        edit->setPlaceholderText(example);
        edit->setToolTip(tip);
        edit->setMaxLength(120);
        edit->setEnabled(!o->locked);
        const QString k = QLatin1String(key);
        const QString was = QString::fromStdString(current);
        connect(edit, &QLineEdit::editingFinished, this, [this, id, edit, k, was] {
          if (edit->text().trimmed() != was) emit balconyEdited(id, k, 0.0, edit->text().trimmed());
        });
        form_->addRow(label, edit);
      };
      words(tr("防水"), "waterproof", spec->waterproof, tr("例：FRP防水 2層"),
            tr("バルコニーの床の防水の仕様。平面図のバルコニーの注に出ます。入れるまで、申請図の工程 6 が「未入力」と言います"));
      words(tr("排水"), "drain", spec->drain, tr("例：ドレン・オーバーフロー管"),
            tr("バルコニーの床の排水（ドレン・オーバーフロー管など）。平面図のバルコニーの注に出ます"));
      addDetailInputsRow(form_, modeler.document(), *o, [this, id] { emit detailInputsRequested(id); });  // lane partdetail2
    }
  }

  // ===== A stair (docs/90 G-09, docs/103): storeys, sizes, what it measures, the floor over it.
  if (const auto kind = o->attributes.find("kind"); kind != o->attributes.end() && kind->second == "stair") {
    auto* title = new QLabel(tr("<b>階段</b>"));
    title->setObjectName(QStringLiteral("partTitle"));
    form_->addRow(title);
    const auto stair = modeler.stairInfo(id);
    if (!stair) {
      auto* why = new QLabel(userMessage(QString::fromStdString(stair.error())));
      why->setObjectName(QStringLiteral("stairProblem"));
      why->setWordWrap(true);
      form_->addRow(why);
    } else {
      auto levelName = [&](const std::string& levelId) {
        for (const doc::FloorLevel& l : modeler.levels())
          if (l.id == levelId) return QString::fromStdString(doc::levelLabel(modeler.document(), l.name));  // lane persona1a (U-16)
        return tr("レベルなし");
      };
      auto* storey = new QLabel(tr("%1 から %2 へ").arg(levelName(stair->baseLevel), levelName(stair->topLevel)));
      storey->setObjectName(QStringLiteral("partStorey"));
      storey->setToolTip(tr("レベルの高さで作った階段は、そのレベルの高さを変えると付いてきます（段数が自動なら、段数も変わります）"));
      form_->addRow(tr("階"), storey);
      addAlarmExemptionRows(modeler, *o);  // docs/lanes/smallfix4.md (A2-4)
      addDetailInputsRow(form_, modeler.document(), *o, [this, id] { emit detailInputsRequested(id); });  // lane partdetail2
      auto* reference = new QLabel(tr("描いた線が幅の真ん中。上がりきった所が、上の階の床の端"));
      reference->setObjectName(QStringLiteral("partReference"));
      reference->setWordWrap(true);
      form_->addRow(tr("基準"), reference);
      auto size = [&](const QString& label, const char* key, double value, double least, const QString& tip) {
        auto* spin = lengthSpin(value);
        spin->setRange(least, 1e9);
        spin->setValue(value);
        spin->setObjectName(QStringLiteral("stairSize_") + QLatin1String(key));
        spin->setToolTip(tip);
        spin->setEnabled(!o->locked);
        const QString k = QLatin1String(key);
        const double initial = spin->value();
        connect(spin, &QDoubleSpinBox::editingFinished, this, [this, id, spin, k, initial] {
          if (std::abs(spin->value() - initial) > 1e-9) emit stairEdited(id, k, spin->value(), QString());
        });
        form_->addRow(label, spin);
      };
      if (stair->spec.shape != "spiral") {  // lane blankwalk4: it had to be deleted and drawn again
        auto* reverse = new QPushButton(tr("上がる向きを反対にする"));
        reverse->setObjectName(QStringLiteral("stairReverse"));
        reverse->setToolTip(tr("上がり始めと上がりきりを入れ替えます。段数・幅・回り段はそのまま。上の床の開口もあけ直します（Ctrl+Z 1 回で戻せます）"));
        reverse->setEnabled(!o->locked);
        connect(reverse, &QPushButton::clicked, this, [this, id] { emit stairEdited(id, QStringLiteral("reverse"), 0.0, QString()); });
        form_->addRow(tr("向き"), reverse);
      }
      size(tr("幅"), "width", stair->spec.width, 300, tr("階段の幅（描いた線の両側に半分ずつ）"));
      if (stair->clearWidth < stair->spec.width - 0.05) {  // lane stairrail1
        auto* clear = new QLabel(tr("%1 mm（%2を引いた幅）").arg(QString::fromStdString(doc::stairTenth(stair->clearWidth)), stair->spec.notched > 0 ? tr("横架材・通し柱に当たる所など") : tr("側板など")));
        clear->setObjectName(QStringLiteral("stairClearWidth"));
        clear->setToolTip(tr("法の照合（令第23条）に使う幅。手すりと親柱は、出が 10 cm までなら無いものとして数えます"));
        form_->addRow(tr("有効な幅"), clear);
      }
      {
        // docs/116: handrails, looking up the stair. Lane blankwalk2 (S16): beside the width, as the law asks for one (令第25条).
        auto* rail = new QComboBox;
        rail->setObjectName(QStringLiteral("stairHandrail"));
        rail->addItem(tr("なし"), QStringLiteral("none"));
        rail->addItem(tr("左"), QStringLiteral("left"));
        rail->addItem(tr("右"), QStringLiteral("right"));
        rail->addItem(tr("両側"), QStringLiteral("both"));
        rail->setCurrentIndex(std::max(0, rail->findData(QString::fromStdString(stair->spec.handrail))));
        rail->setToolTip(tr("上りの向きに見て、左・右。段の先から上へ測った高さに、丸い手すり（径 35）を付けます"));
        rail->setEnabled(!o->locked);
        connect(rail, &QComboBox::activated, this, [this, id, rail] {
          emit stairEdited(id, QStringLiteral("handrail"), 0.0, rail->currentData().toString());
        });
        form_->addRow(tr("手すり"), rail);
        if (stair->spec.handrail != "none")
          size(tr("手すりの高さ"), "handrail_height", stair->spec.handrailHeight, 600, tr("段の先から手すりの上まで（600〜1200）"));
        if (stair->spec.shape == "line") {
          // Lane stairrail1: newels and balusters where the rail has no wall.
          auto* balusters = new QComboBox;
          balusters->setObjectName(QStringLiteral("stairBalusters"));
          balusters->addItem(tr("なし"), QStringLiteral("none"));
          balusters->addItem(tr("壁の無い所だけ（自動）"), QStringLiteral("open"));
          balusters->addItem(tr("左"), QStringLiteral("left"));
          balusters->addItem(tr("右"), QStringLiteral("right"));
          balusters->addItem(tr("両側"), QStringLiteral("both"));
          balusters->setCurrentIndex(std::max(0, balusters->findData(QString::fromStdString(stair->spec.balusters))));
          balusters->setToolTip(tr("壁の無い側の手すりを、上がり始め・上がりきり・曲がり角の親柱と、段ごとの手すり子で受けます。\n"
                                   "「壁の無い所だけ」は、手すりの高さに壁が無い側と段を、今の壁から選びます"));
          balusters->setEnabled(!o->locked);
          connect(balusters, &QComboBox::activated, this, [this, id, balusters] {
            emit stairEdited(id, QStringLiteral("balusters"), 0.0, balusters->currentData().toString());
          });
          form_->addRow(tr("親柱と手すり子"), balusters);
          if (stair->spec.balusters != "none") {
            const int newels = static_cast<int>(std::count_if(stair->posts.begin(), stair->posts.end(), [](const auto& p) { return p.kind != "baluster"; }));
            auto* count = new QLabel(tr("親柱 %1 本・手すり子 %2 本").arg(newels).arg(static_cast<int>(stair->posts.size()) - newels));
            count->setObjectName(QStringLiteral("stairPosts"));
            form_->addRow(QString(), count);
            size(tr("親柱の太さ"), "newel_size", stair->spec.newelSize, 60, tr("親柱の一辺（60〜240）"));
            size(tr("手すり子の間隔"), "baluster_pitch", stair->spec.balusterPitch, 0, tr("0 は 1 段に 1 本。数字（60〜1000）を入れると、これ以下の間隔で並べます"));
          }
        }
      }
      size(tr("上がる高さ"), "rise", stair->spec.rise, 100, tr("下の階の床から、上の階の床まで"));
      auto* risers = new QSpinBox;
      risers->setObjectName(QStringLiteral("stairRisers"));
      risers->setRange(0, 200);
      risers->setSpecialValueText(tr("自動（今は %1 段）").arg(stair->risers));
      risers->setValue(stair->spec.risers);
      risers->setKeyboardTracking(false);
      risers->setToolTip(tr("蹴上の数。0（自動）は、蹴上が上限以下になるいちばん少ない段数。階高を変えると数え直します"));
      risers->setEnabled(!o->locked);
      const int risersBefore = stair->spec.risers;
      connect(risers, &QSpinBox::editingFinished, this, [this, id, risers, risersBefore] {
        if (risers->value() != risersBefore) emit stairEdited(id, QStringLiteral("risers"), risers->value(), QString());
      });
      form_->addRow(tr("段数"), risers);
      size(tr("蹴上の上限"), "riser_limit", stair->spec.riserLimit, 50, tr("段数が自動の時に、蹴上がこれ以下になるようにします"));
      // One choice per turn, in order up the stair (docs/119); a straight stair has none to make.
      const int corners = std::max(1, static_cast<int>(stair->spec.path.size()) - 2);
      for (int c = 0; c < corners; ++c) {
        auto* turn = new QComboBox;
        turn->setObjectName(c == 0 ? QStringLiteral("stairTurn") : QStringLiteral("stairTurn%1").arg(c + 1));
        turn->addItem(tr("踊り場"), 1);
        for (int t = 2; t <= 6; ++t) turn->addItem(tr("%1 段回り（%2°）").arg(t).arg(90.0 / t, 0, 'g', 3), t);
        const std::vector<int>& turns = stair->spec.turns;
        const int now = turns.empty() ? 3 : turns[std::min<std::size_t>(static_cast<std::size_t>(c), turns.size() - 1)];
        turn->setCurrentIndex(std::max(0, turn->findData(now)));
        turn->setToolTip(tr("曲がり角の四角（幅 × 幅）の作り方。回り段は、内側の角から三角の段に分けます。上りの順に、角ごとに選べます"));
        turn->setEnabled(!o->locked && stair->spec.path.size() > 2);
        connect(turn, &QComboBox::activated, this, [this, id, turn, c] {
          emit stairEdited(id, QStringLiteral("turn%1").arg(c + 1), turn->currentData().toInt(), QString());
        });
        form_->addRow(corners > 1 ? tr("曲がり角 %1").arg(c + 1) : tr("曲がり角"), turn);
      }
      auto* style = new QComboBox;
      style->setObjectName(QStringLiteral("stairStyle"));
      style->addItem(tr("段々の塊"), QStringLiteral("block"));
      style->addItem(tr("踏板だけ"), QStringLiteral("boards"));
      style->setCurrentIndex(std::max(0, style->findData(QString::fromStdString(stair->spec.style))));
      style->setEnabled(!o->locked);
      connect(style, &QComboBox::activated, this, [this, id, style] {
        emit stairEdited(id, QStringLiteral("style"), 0.0, style->currentData().toString());
      });
      form_->addRow(tr("形"), style);
      size(tr("踏板の厚さ"), "thickness", stair->spec.thickness, 5, tr("踏板の厚さ。段々の塊では、段の裏の厚さ（蹴上より小さく）"));
      size(tr("段鼻の出"), "nosing", stair->spec.nosing, 0, tr("踏板が前の縁から前へ出る長さ（0〜50）。踏面の寸法（法の照合）には入れません"));
      if (stair->spec.shape == "spiral") {
        // docs/139: how far it turns (degrees, + counter-clockwise going up).
        auto* sweep = new NumberSpinBox(NumberSpinBox::Kind::Plain);
        sweep->setObjectName(QStringLiteral("stairSweep"));
        sweep->setRange(-720, 720);
        sweep->setDecimals(1);
        sweep->setSuffix(tr(" °"));
        sweep->setKeyboardTracking(false);
        sweep->setValue(stair->spec.sweep);
        sweep->setToolTip(tr("らせん階段が上りながら回る角度（90〜720、正：反時計回り、負：時計回り）"));
        sweep->setEnabled(!o->locked);
        const double initial = stair->spec.sweep;
        connect(sweep, &QDoubleSpinBox::editingFinished, this, [this, id, sweep, initial] {
          if (std::abs(sweep->value() - initial) > 1e-9) emit stairEdited(id, QStringLiteral("sweep"), sweep->value(), QString());
        });
        form_->addRow(tr("回る角度"), sweep);
      }
      {
        // docs/128: side boards (ささら桁・側板), looking up the stair.
        auto* sides = new QComboBox;
        sides->setObjectName(QStringLiteral("stairStringer"));
        sides->addItem(tr("なし"), QStringLiteral("none"));
        sides->addItem(tr("左"), QStringLiteral("left"));
        sides->addItem(tr("右"), QStringLiteral("right"));
        sides->addItem(tr("両側"), QStringLiteral("both"));
        sides->setCurrentIndex(std::max(0, sides->findData(QString::fromStdString(stair->spec.stringer))));
        sides->setToolTip(tr("上りの向きに見て、左・右。幅のすぐ外に側板を付けます（上は段の先の線より 50 上、段板をくわえる深さ）"));
        sides->setEnabled(!o->locked);
        connect(sides, &QComboBox::activated, this, [this, id, sides] {
          emit stairEdited(id, QStringLiteral("stringer"), 0.0, sides->currentData().toString());
        });
        form_->addRow(tr("側板（ささら桁）"), sides);
        if (stair->spec.stringer != "none") {
          size(tr("側板の厚さ"), "stringer_thickness", stair->spec.stringerThickness, 15, tr("側板の厚さ（15〜100）"));
          if (stair->spec.stringerStyle == "side" && stair->spec.shape == "line") {  // lane stairrail1
            auto* within = new QComboBox;
            within->setObjectName(QStringLiteral("stairStringerInside"));
            within->addItem(tr("幅の外"), QStringLiteral("none"));
            within->addItem(tr("左だけ幅の内"), QStringLiteral("left"));
            within->addItem(tr("右だけ幅の内"), QStringLiteral("right"));
            within->addItem(tr("幅の内"), QStringLiteral("both"));
            within->setCurrentIndex(std::max(0, within->findData(QString::fromStdString(stair->spec.stringerInside))));
            within->setToolTip(tr("幅が壁と壁の間いっぱいの時は、幅の内に取ります（外に付けると、壁・柱・梁に当たります）。有効な幅は側板の分だけ狭くなります"));
            within->setEnabled(!o->locked);
            connect(within, &QComboBox::activated, this, [this, id, within] {
              emit stairEdited(id, QStringLiteral("stringer_inside"), 0.0, within->currentData().toString());
            });
            form_->addRow(tr("側板の位置"), within);
          }
          // docs/135: side boards or a cut stringer; newel posts.
          auto* shape = new QComboBox;
          shape->setObjectName(QStringLiteral("stairStringerStyle"));
          shape->addItem(tr("側板（段をはさむ）"), QStringLiteral("side"));
          shape->addItem(tr("ささら桁（段を上に乗せる）"), QStringLiteral("cut"));
          shape->setCurrentIndex(std::max(0, shape->findData(QString::fromStdString(stair->spec.stringerStyle))));
          shape->setEnabled(!o->locked);
          connect(shape, &QComboBox::activated, this, [this, id, shape] {
            emit stairEdited(id, QStringLiteral("stringer_style"), 0.0, shape->currentData().toString());
          });
          form_->addRow(tr("板の形"), shape);
          auto* newel = new QCheckBox(tr("親柱（足元と、回りの内側の角）"));
          newel->setObjectName(QStringLiteral("stairNewels"));
          newel->setChecked(stair->spec.newels);
          newel->setEnabled(!o->locked);
          connect(newel, &QCheckBox::toggled, this, [this, id](bool on) {
            emit stairEdited(id, QStringLiteral("newels"), 0.0, on ? QStringLiteral("true") : QStringLiteral("false"));
          });
          form_->addRow(QString(), newel);
        }
        if (stair->spec.style == "boards") {
          auto* risers = new QCheckBox(tr("蹴込み板（段の前の板）"));
          risers->setObjectName(QStringLiteral("stairRiserBoards"));
          risers->setChecked(stair->spec.riserBoards);
          risers->setEnabled(!o->locked);
          connect(risers, &QCheckBox::toggled, this, [this, id](bool on) {
            emit stairEdited(id, QStringLiteral("riser_boards"), 0.0, on ? QStringLiteral("true") : QStringLiteral("false"));
          });
          form_->addRow(QString(), risers);
        }
      }
      auto row = [&](const QString& label, const QString& text, const char* name) {
        auto* value = new QLabel(text);
        value->setObjectName(QLatin1String(name));
        value->setWordWrap(true);
        form_->addRow(label, value);
      };
      row(tr("蹴上"), tr("%1 mm × %2 段").arg(stair->riser, 0, 'f', 1).arg(stair->risers), "stairRiser");
      if (stair->goingMin > 0)
        row(tr("踏面"), std::abs(stair->goingMax - stair->goingMin) < 0.05
                            ? tr("%1 mm").arg(stair->goingMin, 0, 'f', 1)
                            : tr("%1〜%2 mm（直の部分ごとに割り付け）").arg(stair->goingMin, 0, 'f', 1).arg(stair->goingMax, 0, 'f', 1),
            "stairGoing");
      if (stair->winders > 0)
        row(tr("回り段の踏面"), stair->winderGoing > 0 ? tr("%1 mm（狭い端から 300 の位置）").arg(stair->winderGoing, 0, 'f', 1)
                                                       : tr("未評価（幅が 300 以下で測れません）"),
            "stairWinderGoing");
      {
        // Against the sizes for a house's stair: what is not measured is said, never passed.
        QStringList lines;
        for (const geom::StairCheck& c : stair->checks) {
          const QString item = c.item == "riser" ? tr("蹴上") : c.item == "going" ? tr("踏面") : c.item == "winder_going" ? tr("回り段の踏面")
                               : c.item == "width" ? tr("幅") : c.item == "landing" ? tr("踊場（高さ 4 m ごと）") : tr("手すり");
          if (c.state == "not_evaluated") {
            lines << tr("%1：未評価").arg(item);
            continue;
          }
          const bool atMost = c.item == "riser" || c.item == "landing";
          lines << tr("%1 %2（%3 %4）：%5").arg(item).arg(c.value, 0, 'f', 1).arg(c.limit, 0, 'f', 0)
                       .arg(atMost ? tr("以下") : tr("以上"), c.state == "ok" ? tr("範囲内") : tr("範囲外"));
        }
        auto* checks = new QLabel(lines.join(QStringLiteral("\n")));
        checks->setObjectName(QStringLiteral("stairChecks"));
        checks->setWordWrap(true);
        checks->setToolTip(tr("住宅の階段（共同住宅の共用階段を除く）の寸法との照合です（建築基準法施行令 第 23〜25 条。"
                              "）。幅は立体の幅で、手すり・仕上げを引いた有効幅ではありません。"
                              "未評価は、ここでは測っていない項目です。合否の判定ではありません"));
        form_->addRow(tr("寸法の照合（住宅）"), checks);
      }
      {
        const std::size_t opened = stair->openedSlabs.size();
        auto* line = new QWidget;
        auto* box = new QHBoxLayout(line);
        box->setContentsMargins(0, 0, 0, 0);
        auto* state = new QLabel(opened > 0 ? tr("%1 枚に開口あり").arg(opened) : tr("開口なし"));
        state->setObjectName(QStringLiteral("stairFloorState"));
        auto* open = new QPushButton(tr("あける"));
        open->setObjectName(QStringLiteral("stairOpenFloor"));
        open->setToolTip(tr("上がりきった高さにある床（床ツールで作った床）に、頭の上が 2000 より低くなる段の分だけ開口をあけます。"
                            "床は床のまま（外周・厚さを直せます）。階段を変える・動かすと開口も付いてきます"));
        auto* close = new QPushButton(tr("閉じる"));
        close->setObjectName(QStringLiteral("stairCloseFloor"));
        close->setEnabled(opened > 0);
        connect(open, &QPushButton::clicked, this, [this, id] { emit stairFloorRequested(id, true); });
        connect(close, &QPushButton::clicked, this, [this, id] { emit stairFloorRequested(id, false); });
        box->addWidget(state, 1);
        box->addWidget(open);
        box->addWidget(close);
        form_->addRow(tr("上の床"), line);
      }
    }
  }

  // ===== A wall standing up to a roof (docs/97 N-05): said, and released here.
  if (const auto roofOf = o->attributes.find("top_roof"); roofOf != o->attributes.end()) {
    const doc::Object* roofObject = document.find(roofOf->second);
    auto* line = new QWidget;
    auto* box = new QHBoxLayout(line);
    box->setContentsMargins(0, 0, 0, 0);
    auto* state = new QLabel(roofObject ? tr("屋根「%1」まで").arg(QString::fromStdString(doc::shownName(roofObject->name)))
                                        : tr("屋根まで（その屋根は、もうありません）"));
    state->setObjectName(QStringLiteral("wallTopRoof"));
    auto* release = new QPushButton(tr("外す"));
    release->setObjectName(QStringLiteral("wallReleaseRoof"));
    release->setToolTip(tr("この壁を、元の高さの平らな上端に戻します"));
    release->setEnabled(!o->locked);
    connect(release, &QPushButton::clicked, this, [this, id] { emit roofWallsRequested(id, false); });
    box->addWidget(state, 1);
    box->addWidget(release);
    inSection("place")->addRow(tr("上端"), line);
    inSection("main");
    foldValue("place", state->text());
  }

  // A6-6 (docs/lanes/kanabakari.md): in the drawing set, the 矩計図 across this outer wall / the 展開図 of this room.
  if (const auto kind = o->attributes.find("kind"); kind != o->attributes.end() && (kind->second == "wall" || kind->second == "room")) {
    const bool wall = kind->second == "wall";
    const doc::DetailDrawings asked = doc::detailDrawingsOf(modeler.document());
    bool offered = false;
    if (wall) {
      for (const auto& c : doc::kanabakariCandidates(modeler.document())) offered = offered || c.wall == id;
    } else {
      for (const auto& r : doc::interiorElevationCandidates(modeler.document())) offered = offered || r.id == id;
    }
    if (offered) {
      const auto& list = wall ? asked.kanabakariWalls : asked.elevationRooms;
      auto* drawn = new QCheckBox(wall ? tr("この壁で矩計図を描く") : tr("この室の展開図を描く"));
      drawn->setObjectName(wall ? QStringLiteral("wallKanabakari") : QStringLiteral("roomInteriorElevation"));
      drawn->setChecked(std::find(list.begin(), list.end(), id) != list.end());
      drawn->setEnabled(!wall || asked.kanabakari);
      drawn->setToolTip(wall ? tr("図面一式の矩計図（外壁を基礎から軒まで切った断面）を、この壁の所で切ります。窓があれば窓を通る位置。"
                                  "平面図に切断位置が出ます。どの壁にもチェックが無ければ、プログラムが選んだ壁で 1 枚描きます"
                                  "（ファイル › 図面一式... の「描き方 › 矩計図・展開図の設定」でまとめて選べます）")
                             : tr("図面一式に、この室の展開図（室の中から四方の壁 a・b・c・d を見た図）を 1 枚入れます。"
                                  "この階の平面図に展開記号が付きます（ファイル › 図面一式... の「描き方 › 矩計図・展開図の設定」でまとめて選べます）"));
      connect(drawn, &QCheckBox::clicked, this, [this, id](bool on) { emit detailDrawingEdited(id, on); });
      inSection(wall ? "ends" : "main")->addRow(tr("図面一式"), drawn);
      inSection("main");
      if (wall && drawn->isChecked()) foldValue("ends", tr("矩計図を描く"));
    }
  }

  // ===== A room (docs/90 G-07): its areas as the walls are now.
  if (const auto kind = o->attributes.find("kind"); kind != o->attributes.end() && kind->second == "room") {
    for (const doc::RoomInfo& room : modeler.rooms()) {
      if (room.id != id) continue;
      auto* title = new QLabel(tr("<b>室</b>"));
      title->setObjectName(QStringLiteral("partTitle"));
      form_->addRow(title);
      {  // Lane blankwalk4: its name first, the one on the drawings (a hundred rows down was only that of the list).
        auto* named = new QLineEdit(QString::fromStdString(room.name));
        named->setObjectName(QStringLiteral("roomName"));
        named->setEnabled(!o->locked);
        connect(named, &QLineEdit::editingFinished, this, [this, id, named, before = QString::fromStdString(room.name)] {
          const QString now = named->text().trimmed();
          if (!now.isEmpty() && now != before) emit annotationTextEdited(id, now);
        });
        form_->addRow(tr("室名"), named);
      }
      // Lane persona1b (F-18): the room's 40-odd fields under headings that say what each group is for (the stage of the
      // permit workflow that reads it), so a person sees which ones move the work on.
      int headings = 0;
      const auto heading = [this, &headings](const QString& text) {
        auto* label = new QLabel(QStringLiteral("<b>") + text + QStringLiteral("</b>"));
        label->setObjectName(QStringLiteral("roomHeading%1").arg(++headings));
        label->setContentsMargins(0, 8, 0, 0);
        form_->addRow(label);
      };
      QString level = tr("なし（レベルの高さにありません）");
      for (const doc::FloorLevel& l : modeler.levels())
        if (l.id == room.level) level = QString::fromStdString(doc::levelLabel(modeler.document(), l.name));
      auto* storey = new QLabel(level);
      storey->setObjectName(QStringLiteral("partStorey"));
      form_->addRow(tr("階"), storey);
      auto row = [&](const QString& label, const QString& text, const char* name, const QString& tip) {
        auto* value = new QLabel(text);
        value->setObjectName(QLatin1String(name));
        value->setToolTip(tip);
        value->setWordWrap(true);
        form_->addRow(label, value);
      };
      if (room.closed) {
        row(tr("壁芯の面積"), tr("%1 ㎡").arg(room.centreArea / 1e6, 0, 'f', 2), "roomAreaCentre",
            tr("壁を描いた線（木造の壁は柱心）の内側。壁を動かすと変わります"));
        row(tr("内法の面積"), room.innerKnown ? tr("%1 ㎡").arg(room.innerArea / 1e6, 0, 'f', 2) : tr("未評価"), "roomAreaInner",
            room.innerKnown ? tr("壁の面の内側") : tr("室の中に壁の端があるなど、壁の面から形を決められないため、数字を出していません"));
        row(tr("囲む壁"), tr("%1 枚").arg(room.walls.size()), "roomWalls", QString());
        if (!room.problem.empty())
          row(tr("注意"), userMessage(QString::fromStdString(room.problem)), "roomProblem", QString());
      } else {
        QString why = userMessage(QString::fromStdString(room.problem));
        if (!room.looseEnds.empty())
          why += tr("。近くの壁の端: X %1, Y %2").arg(room.looseEnds.front().X(), 0, 'f', 0).arg(room.looseEnds.front().Y(), 0, 'f', 0);
        if (room.unreadableWalls > 0) why += tr("。形を直接変えた壁 %1 枚は壁として数えていません").arg(room.unreadableWalls);
        row(tr("面積"), tr("なし（%1）").arg(why), "roomProblem", QString());
      }
      {
        // docs/115: its use and finishes, for the finish schedule.
        const doc::RoomFinish finish = doc::roomFinishOf(*o);
        auto word = [&](const QString& label, const char* key, const std::string& value, const QString& hint) {
          auto* edit = new QLineEdit(QString::fromStdString(value));
          edit->setObjectName(QStringLiteral("roomFinish_") + QLatin1String(key));
          edit->setPlaceholderText(hint);
          edit->setMaxLength(60);
          edit->setEnabled(!o->locked);
          const QString k = QLatin1String(key), before = QString::fromStdString(value);
          connect(edit, &QLineEdit::editingFinished, this, [this, id, edit, k, before] {
            if (edit->text().trimmed() != before) emit roomFinishEdited(id, k, edit->text(), 0.0);
          });
          form_->addRow(label, edit);
        };
        heading(tr("■ 用途と室の種類（面積・省エネの区分）"));  // lane persona1b (F-18)
        word(tr("用途"), "use", finish.use, tr("例：居間"));
        {
          // A3-5 (docs/lanes/energy2.md): the room's kind for the energy rules; by default guessed from its name and use.
          auto* kind = new QComboBox;
          kind->setObjectName(QStringLiteral("roomKind"));
          const std::string guessed = doc::guessRoomKind(room.name, finish.use);
          const doc::RoomKind* guess = doc::findRoomKind(guessed);
          kind->addItem(guess ? tr("名前から：%1").arg(QString::fromUtf8(guess->label)) : tr("名前から：決まらない"), QString());
          for (const doc::RoomKind& k : doc::roomKinds()) kind->addItem(QString::fromUtf8(k.label), QString::fromLatin1(k.code));
          kind->setCurrentIndex(std::max(0, kind->findData(QString::fromStdString(finish.kind))));
          kind->setToolTip(tr("省エネの基準が見る室の種類です。浴室・台所・洗面所が一つも無い住戸には給湯の基準を当てはめません"
                              "（告示第266号 2 ただし書き）。照明の基準は非居室を見ます。ふだんは室の名前・用途から推します"));
          kind->setEnabled(!o->locked);
          connect(kind, qOverload<int>(&QComboBox::activated), this, [this, id, kind](int) {
            emit roomFinishEdited(id, QStringLiteral("kind"), kind->currentData().toString(), 0.0);
          });
          form_->addRow(tr("室の種類"), kind);
        }
        addAlarmExemptionRows(modeler, *o);  // docs/lanes/smallfix4.md (A2-4)
        {
          // docs/lanes/energy1.md (A3-2 段1): 土間床等 (玄関・浴室の土間) for the envelope's input table.
          const doc::EnvelopeObjectInput in = doc::envelopeObjectInput(modeler.document(), id);
          auto* earth = new QComboBox;
          earth->setObjectName(QStringLiteral("envelopeEarthFloor"));
          earth->addItem(in.earthGuess ? tr("種類から：土間床等") : tr("種類から：土間床でない"), QString());
          earth->addItem(tr("土間床等"), QStringLiteral("yes"));
          earth->addItem(tr("土間床でない"), QStringLiteral("no"));
          earth->setCurrentIndex(std::max(0, earth->findData(QString::fromStdString(in.earthFloor))));
          earth->setToolTip(tr("外皮の入力表の土間床等（地盤面をコンクリート等で覆った床、または床裏が外気に通じない床）。"
                               "1 階の玄関・浴室はふだん土間床等と推します。外周の長さと地盤面との高さの差を形から出します"));
          earth->setEnabled(!o->locked);
          connect(earth, qOverload<int>(&QComboBox::activated), this, [this, id, earth](int) {
            emit envelopeInputEdited(id, QStringLiteral("earth_floor"), earth->currentData().toString());
          });
          form_->addRow(tr("土間床等"), earth);
        }
        {
          // docs/162: a part left out of the floor area the floor area ratio is worked out from.
          auto* part = new QComboBox;
          part->setObjectName(QStringLiteral("roomRatioPart"));
          part->addItem(tr("入れる（ふつうの室）"), QString());
          for (const doc::FloorRatioPart& kind : doc::floorRatioParts())
            part->addItem(kind.share > 0.0 ? tr("%1（延べ面積の 1/%2 まで入れない）").arg(QString::fromUtf8(kind.label)).arg(qRound(1.0 / kind.share))
                                           : tr("%1（入れない）").arg(QString::fromUtf8(kind.label)),
                          QString::fromLatin1(kind.code));
          part->setCurrentIndex(std::max(0, part->findData(QString::fromStdString(finish.ratioPart))));
          part->setToolTip(tr("容積率の算定の延べ面積に入れない部分なら、ここで選びます（面積の表の「容積率の算定の延べ面積」に効きます）。"
                              "その室が本当に条文の用途に当たるかは、アプリでは見ていません"));
          part->setEnabled(!o->locked);
          connect(part, qOverload<int>(&QComboBox::activated), this, [this, id, part](int) {
            emit roomFinishEdited(id, QStringLiteral("ratio_part"), part->currentData().toString(), 0.0);
          });
          form_->addRow(tr("容積率の区分"), part);
        }
        {
          // docs/204: its kind for daylight (法 28 条) and how it is ventilated (docs/203).
          const nlohmann::json daylight = [&] {
            const auto it = o->attributes.find("room_daylight");
            return it == o->attributes.end() ? nlohmann::json() : nlohmann::json::parse(it->second, nullptr, false);
          }();
          const QString kind0 = QString::fromStdString(daylight.is_object() ? daylight.value("kind", std::string()) : std::string());
          const QString vent0 = QString::fromStdString(daylight.is_object() ? daylight.value("ventilation", std::string()) : std::string());
          auto* kind = new QComboBox;
          kind->setObjectName(QStringLiteral("roomDaylightKind"));
          // A3-5 (docs/lanes/intake.md): not chosen, the guess from the room's kind and the main use shows first.
          QString guessed;
          for (const doc::RoomRow& r : doc::roomSchedule(modeler.document()).rows)
            if (r.id == id && !r.daylightKindGiven)
              guessed = QString::fromStdString(doc::daylightKindGuessText(r.daylightKind));
          kind->addItem(guessed.isEmpty() ? tr("未入力") : guessed, QString());
          if (!guessed.isEmpty())
            kind->setItemData(0, tr("入れなければ、室の種類（と計画概要の主要用途）から推した区分で照らします。違う時は下から選びます"),
                              Qt::ToolTipRole);
          kind->addItem(tr("住宅の居住のための居室"), QStringLiteral("dwelling"));
          kind->addItem(tr("その他の居室"), QStringLiteral("other"));
          kind->addItem(tr("居室でない"), QStringLiteral("none"));
          kind->setCurrentIndex(std::max(0, kind->findData(kind0)));
          kind->setToolTip(tr("採光・換気の照合に使います（建築基準法 第 28 条、施行令 第 19 条）。住宅の居住のための居室は"
                              "床面積の 1/7 と比べます。申請図の工程の「4 居室・採光・換気」に出ます"));
          auto* vent = new QComboBox;
          vent->setObjectName(QStringLiteral("roomVentilation"));
          vent->addItem(tr("未入力（窓として照らす）"), QString());
          vent->addItem(tr("窓"), QStringLiteral("window"));
          vent->addItem(tr("換気設備"), QStringLiteral("equipment"));
          vent->setCurrentIndex(std::max(0, vent->findData(vent0)));
          vent->setToolTip(tr("窓なら、開口の「換気の面積」の合計を床面積の 1/20 と比べます。換気設備（法 28 条 2 項ただし書き）なら、"
                              "設備の基準は未評価です"));
          kind->setEnabled(!o->locked);
          vent->setEnabled(!o->locked);
          const auto changed = [this, id, kind, vent, kind0, vent0](int) {
            const QString k = kind->currentData().toString(), v = vent->currentData().toString();
            if (k != kind0 || v != vent0) emit roomDaylightEdited(id, k, v);
          };
          connect(kind, qOverload<int>(&QComboBox::activated), this, changed);
          connect(vent, qOverload<int>(&QComboBox::activated), this, changed);
          heading(tr("■ 採光・換気（申請図の工程 4）"));  // lane persona1b (F-18)
          form_->addRow(tr("居室の区分"), kind);
          form_->addRow(tr("換気"), vent);
          // docs/213: the room it is one with (docs/211) and the airflow of its mechanical ventilation.
          const QString joined0 = QString::fromStdString(daylight.is_object() ? daylight.value("joined_with", std::string()) : std::string());
          const double fan0 = daylight.is_object() && daylight.contains("fan_m3h") && daylight.at("fan_m3h").is_number()
                                  ? daylight.at("fan_m3h").get<double>() : 0.0;
          auto* joined = new QComboBox;
          joined->setObjectName(QStringLiteral("roomJoinedWith"));
          joined->addItem(tr("なし"), QString());
          for (const doc::RoomRow& r : doc::roomSchedule(modeler.document()).rows) {
            if (r.id == id) continue;
            joined->addItem(r.level.empty() ? QString::fromStdString(r.name)
                                            : QStringLiteral("%1（%2）").arg(QString::fromStdString(r.name), QString::fromStdString(r.level)),
                            QString::fromStdString(r.id));
          }
          joined->setCurrentIndex(std::max(0, joined->findData(joined0)));
          joined->setToolTip(tr("ふすま・障子など、随時開けられるもので仕切られた相手の室（建築基準法 第 28 条 4 項）。"
                                "2 室を一室として、床面積と採光・換気の面積を合わせて照らします。相手の室にも入ります"));
          auto* fan = new NumberSpinBox(NumberSpinBox::Kind::Plain);
          fan->setObjectName(QStringLiteral("roomFanAirflow"));
          fan->setRange(0.0, 100000.0);
          fan->setDecimals(1);
          fan->setSingleStep(10.0);
          fan->setSpecialValueText(tr("未入力"));
          fan->setSuffix(QStringLiteral(" m³/h"));
          fan->setValue(fan0);
          fan->setToolTip(tr("この室をまかなう機械換気設備の有効換気量。必要有効換気量 Vr＝n×床面積×天井高"
                             "（施行令 第 20 条の 8、住宅等の居室 n＝0.5）と比べます。0 で消します"));
          joined->setEnabled(!o->locked);
          fan->setEnabled(!o->locked);
          connect(joined, qOverload<int>(&QComboBox::activated), this, [this, id, joined, joined0](int) {
            const QString j = joined->currentData().toString();
            if (j != joined0) emit roomVentilationEdited(id, j, std::numeric_limits<double>::quiet_NaN(), true);
          });
          connect(fan, &QDoubleSpinBox::editingFinished, this, [this, id, fan, fan0] {
            if (std::abs(fan->value() - fan0) > 1e-9) emit roomVentilationEdited(id, QString(), fan->value(), false);
          });
          const QString unit0 = QString::fromStdString(daylight.is_object() ? daylight.value("fan_unit", std::string()) : std::string());
          auto* unit = new QLineEdit(unit0);
          unit->setObjectName(QStringLiteral("roomFanUnit"));
          unit->setMaxLength(40);
          unit->setPlaceholderText(tr("例：第3種換気 1"));
          unit->setToolTip(tr("この室をまかなう換気設備の名前。同じ名前の室は1台でまかなうとして、各室の必要有効換気量の合計と"
                              "比べます（施行令 第 20 条の 8 第 1 項第 1 号イ（2））。量は同じ名前の室すべてに入ります"));
          unit->setEnabled(!o->locked);
          connect(unit, &QLineEdit::editingFinished, this, [this, id, unit, unit0] {
            if (unit->text().trimmed() != unit0) emit roomFanUnitEdited(id, unit->text().trimmed());
          });
          form_->addRow(tr("一続きの室"), joined);
          // Lane energyfix: how a 排煙上の無窓居室 is handled: the designer's decision with its source, for a room that is
          // (or may be) one, or has a decision.
          {
            const QString smoke0 = QString::fromStdString(daylight.is_object() ? daylight.value("smoke_exemption", std::string()) : std::string());
            const QString source0 = QString::fromStdString(daylight.is_object() ? daylight.value("smoke_source", std::string()) : std::string());
            QString state, model;
            for (const doc::SmokeRoom& r : doc::smokeWindowlessReview(modeler.document()).rooms)
              if (r.id == id) state = QString::fromStdString(r.state), model = QString::fromStdString(r.smokeEquipmentText);
            if (!smoke0.isEmpty() || (!state.isEmpty() && state != QStringLiteral("無窓でない"))) {
              auto* smoke = new QComboBox;
              smoke->setObjectName(QStringLiteral("roomSmokeHandling"));
              smoke->addItem(tr("未入力（%1）").arg(state), QString());
              smoke->addItem(tr("排煙設備を設ける"), QStringLiteral("equipment"));
              smoke->addItem(tr("告示1436号 第三号イ（設けない）"), QStringLiteral("notice1436_3i"));
              smoke->addItem(tr("ほかの除外（設けない）"), QStringLiteral("other"));
              if (pendingSmoke_.first != id) pendingSmoke_ = {};
              const bool pending = !pendingSmoke_.second.isEmpty();
              smoke->setCurrentIndex(std::max(0, smoke->findData(pending ? pendingSmoke_.second : smoke0)));
              smoke->setToolTip(tr("排煙上の無窓居室（施行令 第 116 条の 2 第 1 項第二号）の扱い（施行令 第 126 条の 2）。アプリは選びません。"
                                   "設計者が決めて、下の欄に出どころを入れると、採光・換気計算表に出ます。\n%1").arg(model));
              auto* source = new QLineEdit(source0);
              source->setObjectName(QStringLiteral("roomSmokeSource"));
              source->setMaxLength(200);
              source->setPlaceholderText(tr("必須：確かめた条文・告示・打合せなど"));
              smoke->setEnabled(!o->locked);
              source->setEnabled(!o->locked);
              const auto changed = [this, id, smoke, source, smoke0, source0] {
                const QString how = smoke->currentData().toString(), from = source->text().trimmed();
                pendingSmoke_ = {};
                if (how == smoke0 && (from == source0 || how.isEmpty())) return;
                if (!how.isEmpty() && from.isEmpty()) {  // kept in the model only with its source
                  pendingSmoke_ = {id, how};
                  source->setFocus();
                  return;
                }
                emit roomSmokeEdited(id, how, how.isEmpty() ? QString() : from);
              };
              connect(smoke, qOverload<int>(&QComboBox::activated), this, changed);
              connect(source, &QLineEdit::editingFinished, this, changed);
              form_->addRow(tr("排煙（無窓の扱い）"), smoke);
              form_->addRow(tr("排煙の扱いの出どころ"), source);
            }
          }
          heading(tr("■ 24 時間換気・シックハウス（工程 4）"));  // lane persona1b (F-18)
          form_->addRow(tr("換気設備"), unit);
          form_->addRow(tr("機械換気の量"), fan);
          // A2-3: the kind, 告示274号 第1 三 (air pressure) and 第1 一 (capacity) with its basis. Each goes to every
          // room of the ventilation unit; the rows of 申請図の工程 3 list the 居室 still without them.
          const auto stored = [&daylight](const char* key) {
            return QString::fromStdString(daylight.is_object() ? daylight.value(key, std::string()) : std::string());
          };
          const QString method0 = stored("vent_method"), pressure0 = stored("vent_pressure"),
                        capacity0 = stored("vent_capacity"), basis0 = stored("vent_capacity_basis");
          const auto combo = [&](const char* name, const QString& now, std::initializer_list<std::pair<QString, QString>> items) {
            auto* c = new QComboBox;
            c->setObjectName(QString::fromLatin1(name));
            c->addItem(tr("未入力"), QString());
            for (const auto& [label, value] : items) c->addItem(label, value);
            c->setCurrentIndex(std::max(0, c->findData(now)));
            c->setEnabled(!o->locked);
            return c;
          };
          auto* method = combo("roomVentMethod", method0,
                               {{tr("第一種（給気機＋排気機）"), QStringLiteral("type1")},
                                {tr("第二種（給気機＋排気口）"), QStringLiteral("type2")},
                                {tr("第三種（給気口＋排気機）"), QStringLiteral("type3")}});
          method->setToolTip(tr("機械換気設備の組合せ（施行令 第 129 条の 2 の 5 第 2 項第一号）。同じ換気設備の室すべてに入ります"));
          auto* pressure = combo("roomVentPressure", pressure0,
                                 {{tr("居室の空気圧を天井裏等以上にする"), QStringLiteral("positive")},
                                  {tr("イ：気密層・通気止めで区画"), QStringLiteral("airtight")},
                                  {tr("ロ：天井裏等の下地材を F☆☆☆ 以上"), QStringLiteral("f3star")}});
          pressure->setToolTip(tr("居室の空気圧を、天井裏・小屋裏・床裏・壁・物置などの空気圧以上にします。ただし、イ：連続した"
                                  "気密層・通気止めで区画した物、ロ：下地材・断熱材などの面材に F☆☆☆ 以上だけを使う物は除きます"
                                  "（平成15年国土交通省告示第274号 第1 三）。第三種換気では居室が負圧になりやすいので、イかロで満たします"));
          auto* capacity = combo("roomVentCapacity", capacity0,
                                 {{tr("全圧力損失を考慮した計算"), QStringLiteral("calculated")},
                                  {tr("明らかな場合（ただし書き）"), QStringLiteral("obvious")}});
          capacity->setToolTip(tr("給気機・排気機の能力を、換気経路の全圧力損失（直管部・局部・諸機器その他）を考えた計算で確かめたか、"
                                  "居室の規模・換気経路などで明らかな場合か（告示第274号 第1 一）。「明らか」の扱いは審査機関に確かめます"));
          auto* basis = new QLineEdit(basis0);
          basis->setObjectName(QStringLiteral("roomVentCapacityBasis"));
          basis->setMaxLength(200);
          basis->setPlaceholderText(tr("例：機器の静圧－風量の資料と、ダクトの圧力損失の計算書"));
          basis->setToolTip(tr("計算なら使った資料（機器の静圧－風量、解説書など）。明らかな場合なら、その理由（例：ダクトの無い壁付けの換気扇）"));
          basis->setEnabled(!o->locked);
          const auto basisChanged = [this, id, method, pressure, capacity, basis, method0, pressure0, capacity0, basis0] {
            const QString m = method->currentData().toString(), p = pressure->currentData().toString(),
                          c = capacity->currentData().toString(), b = basis->text().trimmed();
            if (m != method0 || p != pressure0 || c != capacity0 || b != basis0) emit roomVentilationBasisEdited(id, m, p, c, b);
          };
          connect(method, qOverload<int>(&QComboBox::activated), this, basisChanged);
          connect(pressure, qOverload<int>(&QComboBox::activated), this, basisChanged);
          connect(capacity, qOverload<int>(&QComboBox::activated), this, basisChanged);
          connect(basis, &QLineEdit::editingFinished, this, basisChanged);
          form_->addRow(tr("換気の方式"), method);
          form_->addRow(tr("天井裏等との空気圧"), pressure);
          form_->addRow(tr("能力の確かめ方"), capacity);
          form_->addRow(tr("能力の根拠"), basis);
          {  // A2-6 (docs/lanes/vent3.md): the fans, their P-Q points and the losses of the way (換気能力の計算書).
            auto* calc = new QPushButton(doc::ventilationCalcOf(modeler.document(), id) ? tr("能力の計算…（入力あり）")
                                                                                         : tr("能力の計算…"));
            calc->setObjectName(QStringLiteral("roomVentCalc"));
            calc->setToolTip(tr("換気設備の送風機の静圧－風量（P-Q）と、ダクトの直管部・曲がり・端末などの圧力損失を入れて、"
                                "全圧力損失と機器の静圧を比べます（告示第274号 第1 一）。同じ換気設備の室すべてに入ります"));
            calc->setEnabled(!o->locked);
            connect(calc, &QPushButton::clicked, this, [this, id] { emit ventilationCalcRequested(id); });
            form_->addRow(tr("能力の計算"), calc);
          }
          // docs/lanes/vent2.md: 告示273号 (this room only), its open area or 真壁造 condition, and 令第20条の3's
          // kitchen / other. Each change is one undo step; the rows of 申請図の工程 3 and 4 follow.
          const QString route0 = stored("hcho_route"), shinkabe0 = stored("hcho_shinkabe"), fire0 = stored("fire_room");
          const double open0 = daylight.is_object() && daylight.contains("hcho_open_m2") && daylight.at("hcho_open_m2").is_number()
                                   ? daylight.at("hcho_open_m2").get<double>() : -1.0;
          auto* route = combo("roomHchoRoute", route0,
                              {{tr("第1：天井高 2.7m 以上（n 0.6〜0.1）"), QStringLiteral("n1")},
                               {tr("第2一：天井高 2.9m 以上（n 0.4〜0.1）"), QStringLiteral("n2_1")},
                               {tr("第2二：常時開放の開口部等 15/10000 以上"), QStringLiteral("n2_2")},
                               {tr("第2三：使用時に開放する開口部等 15/10000 以上"), QStringLiteral("n2_3")},
                               {tr("第2四：真壁造"), QStringLiteral("n2_4")}});
          route->setItemText(0, tr("使わない（令の 0.5／0.3 回）"));
          route->setToolTip(tr("平成15年国土交通省告示第273号で、施行令 第 20 条の 8 の換気設備に代える・換気回数を変える時に選びます。"
                               "第1：天井高 2.7m 以上で必要有効換気量 Vr＝nAh（n は天井高で 0.6〜0.1）。内装の表で 0.7 回以上に相当。"
                               "第2一：天井高 2.9m 以上で n 0.4〜0.1。第2二：外気に常時開放された開口部等の換気上有効な面積が床面積の 15/10000 以上なら"
                               "機械換気は要りません。第2三 は住宅等の居室では家具等の売場だけ。第2四：真壁造の条件。この室だけに入ります"));
          auto* openArea = new NumberSpinBox(NumberSpinBox::Kind::Plain);
          openArea->setObjectName(QStringLiteral("roomHchoOpenArea"));
          openArea->setRange(-1.0, 100.0);
          openArea->setDecimals(4);
          openArea->setSingleStep(0.001);
          openArea->setSpecialValueText(tr("未入力"));
          openArea->setSuffix(QStringLiteral(" m²"));
          openArea->setValue(open0 < 0 ? -1.0 : open0);
          openArea->setToolTip(tr("第2二・三 の開口部等の換気上有効な面積の合計（m²、例：0.002 = 20 cm²）。床面積×15/10000 と比べます。未入力に戻すと消えます"));
          openArea->setEnabled(!o->locked && (route0 == QLatin1String("n2_2") || route0 == QLatin1String("n2_3")));
          auto* shinkabe = combo("roomHchoShinkabe", shinkabe0,
                                 {{tr("天井・床に板状の材料を用いない"), QStringLiteral("no_boards")},
                                  {tr("外壁の建具（通気の空隙あり）に木製枠"), QStringLiteral("wood_frames")}});
          shinkabe->setToolTip(tr("告示第273号 第2四：真壁造の建築物（外壁に合板その他の板状の材料を用いない）の居室で、どちらに当たるか"));
          shinkabe->setEnabled(!o->locked && route0 == QLatin1String("n2_4"));
          auto* fireRoom = combo("roomFireRoom", fire0,
                                 {{tr("調理室"), QStringLiteral("kitchen")}, {tr("調理室以外"), QStringLiteral("other")}});
          fireRoom->setItemText(0, tr("室名から（台所・キッチン・…K は調理室）"));
          fireRoom->setToolTip(tr("こんろ等のある室の区分（施行令 第 20 条の 3 第 1 項）。調理室：延べ 100㎡ 以内の一戸建ての住宅で 12kW 以下、"
                                  "換気の面積が床面積の 1/10（0.8㎡ 以上）なら換気設備が要りません（第二号）。調理室以外：6kW 以下で換気上有効な開口が"
                                  "あれば要りません（第三号）。開口の換気の面積は開口のプロパティで入れます"));
          const auto ownChanged = [this, id, route, openArea, shinkabe, fireRoom, route0, open0, shinkabe0, fire0] {
            const QString r = route->currentData().toString(), s = shinkabe->currentData().toString(), f = fireRoom->currentData().toString();
            const double a = openArea->value() < 0 ? -1.0 : openArea->value();
            if (r != route0 || s != shinkabe0 || f != fire0 || std::abs(a - open0) > 1e-9) emit roomVentilationRouteEdited(id, r, a, s, f);
          };
          connect(route, qOverload<int>(&QComboBox::activated), this, ownChanged);
          connect(shinkabe, qOverload<int>(&QComboBox::activated), this, ownChanged);
          connect(fireRoom, qOverload<int>(&QComboBox::activated), this, ownChanged);
          connect(openArea, &QDoubleSpinBox::editingFinished, this, ownChanged);
          form_->addRow(tr("告示273号"), route);
          form_->addRow(tr("開口部等の換気の面積"), openArea);
          form_->addRow(tr("真壁造の条件"), shinkabe);
          heading(tr("■ 火を使う室・家全体の換気"));  // lane persona1b (F-18)
          form_->addRow(tr("火を使用する室"), fireRoom);
          // Lane hdraw (docs/439): in the whole house's ventilation table or not (a room that is not a 居室).
          const QString whole0 = stored("whole_house");
          auto* whole = combo("roomWholeHouse", whole0,
                              {{tr("入れる"), QStringLiteral("include")}, {tr("入れない"), QStringLiteral("exclude")}});
          whole->setItemText(0, tr("換気経路から（居室から排気までの経路の室は入れる）"));
          whole->setToolTip(tr("居室でない室（廊下・トイレ・階段など）を、必要換気量の計算（全体）の換気対象に入れるか。"
                               "施行令 第 20 条の 7 第 1 項第一号は、常時開放された開口部で居室と通気が確保される廊下などを居室に含めます。"
                               "初めは換気経路の表から決めます。この室だけに入ります"));
          connect(whole, qOverload<int>(&QComboBox::activated), this, [this, id, whole, whole0] {
            const QString v = whole->currentData().toString();
            if (v != whole0) emit roomWholeHouseEdited(id, v);
          });
          form_->addRow(tr("全体の換気の計算"), whole);
        }
        heading(tr("■ 仕上げ（仕上げ表・内装）"));  // lane persona1b (F-18)
        word(tr("床"), "floor", finish.floor, tr("例：フローリング t15"));
        // Lane sheetnotes: the boards under each finish and the 巾木・廻り縁 (the finish schedule's columns).
        // Lane fitout1: the way the boards run and where the laying starts (an arrow and 「起」 on the 平面詳細図・天井伏図).
        const auto laying = [&](const QString& label, const char* direction, const std::string& way, const char* start, const std::string& from) {
          auto* pair = new QWidget;
          auto* row = new QHBoxLayout(pair);
          row->setContentsMargins(0, 0, 0, 0);
          const auto choose = [&](const char* key, const QString& none, const std::string& now, const std::vector<std::pair<std::string, QString>>& items) {
            auto* box = new QComboBox;
            box->setObjectName(QStringLiteral("roomFinish_") + QString::fromLatin1(key));
            box->addItem(none, QString());
            for (const auto& [value, text] : items) box->addItem(text, QString::fromStdString(value));
            const QString was = QString::fromStdString(now);
            if (box->findData(was) < 0) box->addItem(QString::fromStdString(doc::layingDirectionLabel(now)), was);
            box->setCurrentIndex(box->findData(was));
            box->setEnabled(!o->locked);
            box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
            connect(box, qOverload<int>(&QComboBox::activated), this, [this, id, box, was, k = QString::fromLatin1(key)] {
              if (box->currentData().toString() != was) emit roomFinishEdited(id, k, box->currentData().toString(), 0.0);
            });
            row->addWidget(box);
          };
          choose(direction, tr("方向 未入力"), way, {{"x", tr("図の左右")}, {"y", tr("図の上下")}, {"45", tr("斜め 45°")}, {"135", tr("斜め 135°")}});
          std::vector<std::pair<std::string, QString>> starts;
          for (const auto& [key, text] : doc::layingStarts()) starts.push_back({key, QString::fromStdString(text)});
          choose(start, tr("起点 未入力"), from, starts);
          pair->setToolTip(tr("板を張る方向（板の長い方）と、割付を始める所。実施図の平面詳細図・天井伏図に矢印と「起」で出ます"));
          form_->addRow(label, pair);
        };
        laying(tr("床の張り方"), "floor_direction", finish.floorDirection, "floor_start", finish.floorStart);
        word(tr("床の下地"), "floor_base", finish.floorBase, tr("例：構造用合板 t24"));
        word(tr("巾木"), "skirting", finish.skirting, tr("例：木製 H60"));
        if (const auto doma = doc::earthFloorOf(modeler.document(), *o); doma && !doma->whole) {  // lane housefix2
          word(tr("土間の仕上げ"), "earth_floor_finish", doma->finish, tr("例：磁器質タイル 300角"));
          word(tr("土間の巾木"), "earth_floor_skirting", doma->skirting, tr("例：磁器質タイル H100"));
        }
        word(tr("壁"), "wall", finish.wall, tr("例：PB t12.5 クロス貼り"));
        word(tr("壁の下地"), "wall_base", finish.wallBase, tr("例：PB t12.5"));
        word(tr("天井"), "ceiling", finish.ceiling, tr("例：PB t9.5 クロス貼り"));
        laying(tr("板張り天井の張り方"), "ceiling_direction", finish.ceilingDirection, "ceiling_start", finish.ceilingStart);
        word(tr("天井の下地"), "ceiling_base", finish.ceilingBase, tr("例：PB t9.5"));
        word(tr("廻り縁"), "cornice", finish.cornice, tr("例：塩ビ製"));
        // Lane hlast: the fittings' material on the room's side (使用建築材料表の行「建具」、令第20条の7).
        word(tr("建具"), "fittings", finish.fittings, tr("例：木製フラッシュ戸 F☆☆☆☆（材料の区分は 内装の材料 で）"));
        auto* height = lengthSpin(finish.ceilingHeight);
        height->setObjectName(QStringLiteral("roomFinish_ceiling_height"));
        height->setRange(0, 10000);
        height->setSpecialValueText(tr("未入力"));
        height->setValue(finish.ceilingHeight);
        height->setToolTip(tr("床から天井まで（mm）。0 で消します"));
        height->setEnabled(!o->locked);
        const double h0 = finish.ceilingHeight;
        connect(height, &QDoubleSpinBox::editingFinished, this, [this, id, height, h0] {
          if (std::abs(height->value() - h0) > 1e-9) emit roomFinishEdited(id, QStringLiteral("ceiling_height"), QString(), height->value());
        });
        // Lane handfix (handson-pre §3 の 18): with a sloped ceiling this field is the height above which it is flat, said so.
        if (finish.slopedCeiling) height->setSpecialValueText(tr("なし（屋根なりのまま）"));
        heading(tr("■ 天井高・床の高さ（気積・天井高の確認）"));  // lane persona1b (F-18)
        form_->addRow(finish.slopedCeiling ? tr("水平にする高さ") : tr("天井高"), height);
        // Lane nobori4 (docs/406 その 22): 水平 or 勾配 (along the roof: under the 登り梁, or the roof's underside).
        {
          auto* shape = new QComboBox;
          shape->setObjectName(QStringLiteral("roomFinish_ceiling_shape"));
          shape->addItem(tr("水平"), QStringLiteral("flat"));
          shape->addItem(tr("勾配（屋根なり）"), QStringLiteral("sloped"));
          shape->setCurrentIndex(finish.slopedCeiling ? 1 : 0);
          shape->setEnabled(!o->locked && !finish.noCeiling);
          shape->setToolTip(tr("勾配：天井を屋根に沿わせて張ります。登り梁がある所は登り梁の下面、無い所は屋根の下面に沿います。"
                               "天井高を入れると、それより上は水平（その高さ）になります。居室の天井高（令21条 2.1 m）と換気の気積は平均の高さ"
                               "（天井の下の容積÷床面積）で照らします。天井を作ってある室はすぐ作り直します。Ctrl+Z で戻せます"));
          connect(shape, &QComboBox::activated, this, [this, id, shape] {
            emit roomFinishEdited(id, QStringLiteral("ceiling_shape"), shape->currentData().toString(), 0.0);
          });
          form_->addRow(tr("天井の形"), shape);
          if (finish.slopedCeiling) {
            height->setToolTip(tr("勾配天井：これより上は水平にします（mm、床から）。0 で屋根なりのまま"));
            const auto sloped = doc::slopedCeilingOfRoom(modeler.document(), id);
            auto* info = new QLabel(
                sloped ? tr("平均 %1 mm（%2〜%3 mm）・%4")
                             .arg(QLocale().toString(std::round(sloped->average), 'f', 0))
                             .arg(QLocale().toString(std::round(sloped->lowest), 'f', 0))
                             .arg(QLocale().toString(std::round(sloped->highest), 'f', 0))
                             .arg(sloped->underBeams ? tr("登り梁の下面に沿う") : tr("屋根の下面に沿う"))
                       : tr("室の上に屋根が無いか、室が閉じていません（屋根を作ると屋根なりにします）"));
            info->setObjectName(QStringLiteral("roomFinish_sloped_info"));
            info->setWordWrap(true);
            info->setToolTip(tr("令第21条第2項：一室で天井の高さの異なる部分がある時は平均の高さ。ここでは天井の下の容積÷床面積"));
            form_->addRow(tr("勾配天井"), info);
          }
        }
        // docs/lanes/smallrules.md (A2-4): a room with no ceiling (the roof's underside is its ceiling).
        auto* noCeiling = new QCheckBox(tr("天井なし（屋根か階段の下面が天井）"));
        noCeiling->setObjectName(QStringLiteral("roomFinish_no_ceiling"));
        noCeiling->setChecked(finish.noCeiling);
        noCeiling->setEnabled(!o->locked && finish.ceilingHeight <= 0);
        noCeiling->setToolTip(tr("天井を張らない室（勾配天井・小屋裏を見せる室・階段の下の物入など）。住宅用防災機器の位置は、感知器の真上の屋根の下面を天井として照らし、"
                                 "要確認にします（総務省令第138号 第7条第2号。勾配の時の測り方は所轄の消防と確かめる）。天井高があると選べません"));
        connect(noCeiling, &QCheckBox::clicked, this, [this, id](bool on) {
          emit roomFinishEdited(id, QStringLiteral("no_ceiling"), QString(), on ? 1.0 : 0.0);
        });
        form_->addRow(QString(), noCeiling);
        // docs/321: the room's floor from its storey's FL; empty: not given (no FL written on the plan).
        auto* floorLevel = new QLineEdit(finish.floorOffset ? QString::number(*finish.floorOffset, 'g', 10) : QString());
        floorLevel->setObjectName(QStringLiteral("roomFinish_floor_offset"));
        floorLevel->setPlaceholderText(tr("未入力"));
        floorLevel->setToolTip(tr("階の FL からこの室の床まで（mm、例：玄関 -180、同じ高さなら 0）。平面図の室名の下に (FL-180) と書きます。空欄で消します"));
        floorLevel->setEnabled(!o->locked);
        const QString f0 = floorLevel->text();
        connect(floorLevel, &QLineEdit::editingFinished, this, [this, id, floorLevel, f0] {
          if (floorLevel->text().trimmed() != f0) emit roomFinishEdited(id, QStringLiteral("floor_offset"), floorLevel->text().trimmed(), 0.0);
        });
        form_->addRow(tr("床の高さ（FL から）"), floorLevel);
        {
          // Lane doma (docs/lanes/doma.md): the room (or a part of it) as an earth floor: 土間にする / 作り直す / 外す.
          const auto shaped = doc::earthFloorOf(modeler.document(), *o);
          auto* row = new QWidget;
          auto* line = new QHBoxLayout(row);
          line->setContentsMargins(0, 0, 0, 0);
          auto* make = new QPushButton(shaped ? tr("作り直す...") : tr("土間にする..."));
          make->setObjectName(QStringLiteral("roomEarthFloorMake"));
          make->setEnabled(!o->locked);
          make->setToolTip(tr("この室を土間（玄関の土間など、階の床より一段低いコンクリートの床）にします。床組を抜き、周りに土台と基礎の立上りを回し、"
                              "土間コンクリートと上がり框を入れます。室の一部だけの時は、床に長方形を描いて選んでから、ツール › 基礎 › 土間にする"));
          connect(make, &QPushButton::clicked, this, [this, id] { emit roomFinishEdited(id, QStringLiteral("earth_floor"), QStringLiteral("make"), 0.0); });
          line->addWidget(make);
          if (shaped) {
            auto* remove = new QPushButton(tr("外す"));
            remove->setObjectName(QStringLiteral("roomEarthFloorRemove"));
            remove->setEnabled(!o->locked);
            remove->setToolTip(tr("土間を外して、床組と基礎を土間の無い形に作り直します（室の「床の高さ」はそのまま）"));
            connect(remove, &QPushButton::clicked, this, [this, id] { emit roomFinishEdited(id, QStringLiteral("earth_floor"), QStringLiteral("remove"), 0.0); });
            line->addWidget(remove);
            auto* state = new QLabel(tr("土間 FL%1%2（%3）")
                                         .arg(shaped->floorOffset > 0 ? QStringLiteral("+") : shaped->floorOffset < 0 ? QStringLiteral("−") : QStringLiteral("±"))
                                         .arg(QString::number(std::abs(shaped->floorOffset), 'f', 0))
                                         .arg(shaped->whole ? tr("室ぜんぶ") : tr("室の一部")));
            state->setObjectName(QStringLiteral("roomEarthFloorState"));
            line->addWidget(state);
          }
          line->addStretch(1);
          form_->addRow(tr("土間"), row);
          addDetailInputsRow(form_, modeler.document(), *o, [this, id] { emit detailInputsRequested(id); });  // lane partdetail2
          if (!shaped) {  // lane refbuild3: the timber floor let down
            const auto low = doc::loweredFloorOf(modeler.document(), *o);
            auto* lowRow = new QWidget;
            auto* lowLine = new QHBoxLayout(lowRow);
            lowLine->setContentsMargins(0, 0, 0, 0);
            auto* lower = new QPushButton(low ? tr("FL−%1 を変える...").arg(low->drop, 0, 'f', 0) : tr("床を下げる..."));
            lower->setObjectName(QStringLiteral("roomLowerFloor"));
            lower->setEnabled(!o->locked);
            lower->setToolTip(tr("この室の床を、木の床のまま一段下げます。床組・基礎の立上り・上がり框も一緒に作ります。2 階の室は、梁を下げる・梁の間に落とし込む・床の層を薄くする、から選びます"));
            connect(lower, &QPushButton::clicked, this, [this, id] { emit roomFinishEdited(id, QStringLiteral("lower_floor"), QStringLiteral("make"), 0.0); });
            lowLine->addWidget(lower);
            if (low) {
              auto* undo = new QPushButton(tr("戻す"));
              undo->setObjectName(QStringLiteral("roomRestoreFloor"));
              undo->setEnabled(!o->locked);
              undo->setToolTip(tr("床と床組を階の高さに戻します"));
              connect(undo, &QPushButton::clicked, this, [this, id] { emit roomFinishEdited(id, QStringLiteral("lower_floor"), QStringLiteral("remove"), 0.0); });
              lowLine->addWidget(undo);
            }
            lowLine->addStretch(1);
            form_->addRow(tr("下げた床"), lowRow);
          }
        }
        // docs/325: the room's use for 第五面 7.用途別床面積 (a building of more than one use): the form's five-digit
        // code and its name in one field, e.g. "08440 物品販売業を営む店舗"; empty: the outline's main use.
        const QString use0 = finish.useCode.empty() ? QString()
            : QString::fromStdString(finish.useCode) + QLatin1Char(' ') + QString::fromStdString(finish.useName);
        auto* useClass = new QLineEdit(use0);
        useClass->setObjectName(QStringLiteral("roomFinish_use_class"));
        useClass->setPlaceholderText(tr("主要用途（例：08440 物品販売業を営む店舗）"));
        useClass->setToolTip(tr("用途が混ざる建物で、この室の用途の区分（様式の5桁の番号）と具体的な用途の名称。確認申請書 第五面の用途別床面積に階ごとに足されます。空欄で主要用途に戻します"));
        useClass->setEnabled(!o->locked);
        connect(useClass, &QLineEdit::editingFinished, this, [this, id, useClass, use0] {
          if (useClass->text().trimmed() != use0) emit roomFinishEdited(id, QStringLiteral("use_class"), useClass->text().trimmed(), 0.0);
        });
        form_->addRow(tr("用途の区分"), useClass);
        auto* ceiling = new QPushButton(tr("天井を作る（作り直す）"));
        ceiling->setObjectName(QStringLiteral("roomMakeCeiling"));
        ceiling->setToolTip(tr("天井高の所に、壁の面の内側の形で天井板（厚さ 10）を作ります。壁を動かした後・天井高を変えた後は、もう一度押すと作り直します"));
        ceiling->setEnabled(!o->locked && finish.ceilingHeight > 0);
        connect(ceiling, &QPushButton::clicked, this, [this, id] { emit roomCeilingRequested(id); });
        form_->addRow(QString(), ceiling);
      }
      break;
    }
  }

  // ===== The part (docs/90 G-04): what it is, in the same order for every building part:
  // kind (種類), storey (階), reference (基準), sizes (寸法). The same words as its tool's settings.
  const std::string partKind = [&] {
    const auto it = o->attributes.find("kind");
    const std::string kind = it == o->attributes.end() ? std::string() : it->second;
    const auto info = modeler.memberInfo(id);
    if (!info) return std::string();
    if (kind == "wall" || kind == "slab") return kind;
    return info->element == "member" ? std::string("member") : std::string();
  }();
  // Columns, beams and other members (step 3): placed ones of a generated frame are shown,
  // and edited through the frame; a member of its own is edited here.
  const bool ownMember = partKind == "member" && std::holds_alternative<doc::LinearMember>(o->recipe.base);
  if (!partKind.empty()) {
    QString what = partKind == "wall" ? tr("壁") : partKind == "slab" ? tr("床") : tr("部材");
    if (partKind == "member") {
      const auto it = o->attributes.find("kind");
      const std::string role = it == o->attributes.end() ? std::string() : it->second;
      static const std::map<std::string, QString> names = {
          {"column", tr("柱")}, {"through_column", tr("通し柱")}, {"beam", tr("梁")}, {"girder", tr("大梁")},
          {"floor_beam", tr("床梁")}, {"rim_beam", tr("胴差")}, {"eave_beam", tr("軒桁")}, {"roof_beam", tr("小屋梁")},
          {"sill", tr("土台")}, {"joist", tr("根太")}, {"rafter", tr("垂木")}, {"stud", tr("間柱")},
          {"brace", tr("筋かい")}, {"purlin", tr("母屋")}, {"ridge", tr("棟木")}, {"hip_rafter", tr("隅木")}, {"valley_rafter", tr("谷木")}, {"roof_post", tr("小屋束")},
          {"sloped_beam", tr("登り梁")},  // lane nobori1
          {"eave_arm", tr("軒の腕木")},  // lane refbuild5
          {"verge_arm", tr("けらばの腕木")}, {"fascia", tr("鼻隠し")}, {"roof_sheathing", tr("野地板")},  // lane roofux1fix
          {"blocking", tr("転び止め")}, {"horizontal_brace", tr("火打梁")},  // lane nobori2
          {"roof_nuki", tr("小屋貫")}, {"roof_sway_brace", tr("桁行筋かい")},  // lane sway1
          {"floor_post", tr("床束")}, {"floor_girder", tr("大引")}, {"lintel", tr("まぐさ")}};
      if (const auto found = names.find(role); found != names.end()) what = found->second;
    }
    auto* title = new QLabel(QStringLiteral("<b>%1</b>").arg(what));
    title->setObjectName(QStringLiteral("partTitle"));
    form_->addRow(title);
    // Lane nobori1: a 登り梁 says its pitch, its two ends' tops (天端) and what they meet, and the 仕口 chosen (made by
    // generate_frame; its section is chosen with the frame's 部材の断面, its 仕口 in the frame's dialog).
    if (partKind == "member" && o->attributes.count("kind") && o->attributes.at("kind") == "sloped_beam") {
      const auto attr = [&](const char* key) {
        const auto it = o->attributes.find(key);
        return it == o->attributes.end() ? QString() : QString::fromStdString(it->second);
      };
      const auto end = [&](const char* place, const char* meets) {
        const QStringList xyz = attr(place).split(QLatin1Char(','));
        const QString m = attr(meets);
        const QString name = m == QStringLiteral("eave") ? tr("軒（桁）") : m == QStringLiteral("ridge") ? tr("棟木")
                           : m == QStringLiteral("hip") ? tr("隅木") : m == QStringLiteral("valley") ? tr("谷木")
                           : m == QStringLiteral("wall") ? tr("上の階の壁") : tr("屋根の端");
        return xyz.size() == 3 ? tr("%1　天端 %2").arg(name, xyz[2]) : name;
      };
      const QString eave = attr("eave_joint"), ridge = attr("ridge_joint");
      auto* info = new QLabel(tr("勾配 %1 寸・水平の長さ %2 mm<br>下端：%3<br>上端：%4<br>桁との仕口：%5　棟木との仕口：%6%7")
                                  .arg(attr("pitch_sun"), attr("run_mm"), end("low_end_top", "low_end"), end("high_end_top", "high_end"),
                                       eave == QStringLiteral("watariago") ? tr("渡り腮") : eave == QStringLiteral("ookire") ? tr("大入れ蟻掛け")
                                       : eave == QStringLiteral("arms") ? tr("桁の内側で止め、軒は腕木") : tr("乗せ掛け"),
                                       ridge == QStringLiteral("butt") ? tr("突き付け") : tr("乗せる"),
                                       attr("eave_hardware").isEmpty() && attr("ridge_hardware").isEmpty()
                                           ? QString()
                                           : tr("<br>金物：%1 / %2").arg(attr("eave_hardware"), attr("ridge_hardware"))));
      info->setObjectName(QStringLiteral("slopedBeamInfo"));
      info->setWordWrap(true);
      info->setToolTip(tr("登り梁は架構の入力（木造架構の画面の「小屋組の形」）で作ります。"
                          "1 本の断面は右クリックの「架構の部材の断面」で変えられ、作り直しても残ります。"));
      form_->addRow(info);
    }
    // Lane refbuild5: a 軒の腕木 says its reach and how it is held.
    if (partKind == "member" && o->attributes.count("kind") && o->attributes.at("kind") == "eave_arm") {
      const auto attr = [&](const char* key) {
        const auto it = o->attributes.find(key);
        return it == o->attributes.end() ? QString() : QString::fromStdString(it->second);
      };
      auto* info = new QLabel(tr("桁芯から外へ %1 mm・内へ %2 mm<br>登り梁の側面に添えて、桁に載せる<br>留め付け：%3<br>強さ・吹き上げは未評価")
                                  .arg(attr("overhang_mm"), attr("back_mm"), attr("arm_hardware").isEmpty() ? tr("未入力") : attr("arm_hardware").toHtmlEscaped()));
      info->setObjectName(QStringLiteral("eaveArmInfo"));
      info->setWordWrap(true);
      info->setToolTip(tr("木造架構の画面の「小屋組の形」→「桁との仕口」で作ります。引き込みと留め付けもそこで入れます。"));
      form_->addRow(info);
    }
  }
  if (partKind == "member") {
    const auto info = modeler.memberInfo(id);
    // 種類: its section.
    auto* section = new QLabel(QString::fromStdString(info->section));
    section->setObjectName(QStringLiteral("partSection"));
    section->setToolTip(tr("断面。別の断面にする時は「部材」パネルで選びます"));
    form_->addRow(tr("種類"), section);
    // 階: the levels its ends stand on (set when placed on a grid with levels, docs/45).
    auto levelName = [&](const std::string& levelId) {
      for (const doc::FloorLevel& l : modeler.levels())
        if (l.id == levelId) return QString::fromStdString(doc::levelLabel(modeler.document(), l.name));  // lane persona1a (U-16)
      return levelId.empty() ? tr("なし") : tr("（削除されたレベル）");
    };
    auto* storey = new QLabel(o->gridPin ? tr("下端 %1 ／ 上端 %2").arg(levelName(o->gridPin->startLevel), levelName(o->gridPin->endLevel))
                                         : tr("なし（レベルに付けていない）"));
    storey->setObjectName(QStringLiteral("partStorey"));
    storey->setToolTip(tr("「通り芯に柱・梁を配置」でレベルを選んで置いた部材は、階高を変えると付いてきます"));
    form_->addRow(tr("階"), storey);
  }
  // docs/90 G-10 (lane modeler-c): a wall whose shape was edited directly says so here.
  if (modeler.isEditedWall(id)) {
    auto* edited = new QLabel(tr("形を直接変えた壁（長さ・厚さ・壁の種類は変えられません。壁のつながり・室・壁量も読みません。"
                                 "変えた直後なら Ctrl+Z で壁に戻ります）"));
    edited->setObjectName(QStringLiteral("wallEditedNote"));
    edited->setWordWrap(true);
    form_->addRow(tr("壁"), edited);
  }
  // A wall's build-up on its drawn line (timber walls).
  if (const doc::Object* o = modeler.document().find(id);
      o && o->attributes.count("kind") && o->attributes.at("kind") == "wall") {
    auto* type = new QComboBox;
    type->setObjectName(QStringLiteral("wallType"));
    type->addItem(tr("厚さ指定（仕様なし）"), QString());
    for (const auto& t : construction::wallTypes())
      type->addItem(QString::fromStdString(t.name), QString::fromStdString(t.id));
    const auto current = o->attributes.find("wall_type");
    type->setCurrentIndex(current == o->attributes.end()
                              ? 0
                              : std::max(0, type->findData(QString::fromStdString(current->second))));
    type->setToolTip(tr("描いた線（柱心）はそのままで、外側・内側の仕上げの厚みが付きます。何枚もまとめて変える時は、壁を選んで建築ツールバーの仕様から。"
                        "角・T字の取り合いと開口も合わせて直します"));
    connect(type, &QComboBox::activated, this, [this, id, type] {
      const QString value = type->currentData().toString();
      if (!value.isEmpty()) emit wallTypeEdited(id, value);
    });
    form_->addRow(tr("種類"), type);
    // docs/180: its mark for mitred corners (and boards turning the corner at T joints).
    auto* mitre = new QCheckBox(tr("角を留めにする"));
    mitre->setObjectName(QStringLiteral("wallMitre"));
    mitre->setChecked(o->attributes.count("corner_mitre") > 0);
    mitre->setEnabled(!o->locked);
    mitre->setToolTip(tr("相手の壁にも印がある角は対角線の留めに、仕様のある壁どうしの T 字は間仕切りのボードが回り込む形になります。"
                         "外すと突き付けに戻ります（壁ツールで描いた壁は初めから入っています）"));
    connect(mitre, &QCheckBox::toggled, this, [this, id](bool on) { emit wallMitreEdited(id, on); });
    inSection("ends")->addRow(tr("角"), mitre);
    foldValue("ends", mitre->isChecked() ? tr("角は留め") : tr("角は突き付け"));
    // docs/163: a balcony on this wall.
    auto* balcony = new QPushButton(tr("バルコニーを付ける"));
    balcony->setObjectName(QStringLiteral("wallAddBalcony"));
    balcony->setToolTip(tr("この壁の真ん中に、バルコニー（床と腰壁）を付けます。付けた後、バルコニーを選ぶと、位置・幅・出・床の高さ・手すりを直せます"));
    balcony->setEnabled(!o->locked);
    connect(balcony, &QPushButton::clicked, this, [this, id] { emit balconyRequested(id); });
    form_->addRow(tr("付属"), balcony);
    inSection("main");
  }
  if (partKind == "slab") addTypeRow(this, form_, modeler, *o, tr("厚さ（上の面はそのまま）"));
  if (partKind == "slab") addDetailInputsRow(form_, modeler.document(), *o, [this, id] { emit detailInputsRequested(id); });  // lane partdetail2

  // The levels a wall or a slab is on (docs/90 G-02): it follows them when a storey height
  // changes. Choosing a level puts that end on it now.
  if (const doc::Object* o = modeler.document().find(id);
      o && o->attributes.count("kind") && (o->attributes.at("kind") == "wall" || o->attributes.at("kind") == "slab") &&
      !modeler.levels().empty()) {
    const bool wall = o->attributes.at("kind") == "wall";
    inSection("place");
    auto row = [&](bool top, const QString& label, const QString& tip) {
      auto* level = new QComboBox;
      level->setObjectName(top ? QStringLiteral("levelTop") : QStringLiteral("levelBase"));
      level->addItem(tr("なし（レベルに付けない）"), QString());
      for (const doc::FloorLevel& l : modeler.levels())
        level->addItem(tr("%1（%2）").arg(QString::fromStdString(l.name),
                                        QString::fromStdString(units::formatLength(l.elevation))),
                       QString::fromStdString(l.id));
      const auto current = o->attributes.find(top ? "top_level" : "base_level");
      const int at = current == o->attributes.end() ? 0 : level->findData(QString::fromStdString(current->second));
      if (at < 0) {
        // Its level was taken away: it stays where it is, and says so.
        level->insertItem(1, tr("（削除されたレベル）"), QString::fromStdString(current->second));
        level->setCurrentIndex(1);
      } else {
        level->setCurrentIndex(at);
      }
      level->setToolTip(tip);
      connect(level, &QComboBox::activated, this, [this, id, top, level] {
        emit levelAttachmentEdited(id, top, level->currentData().toString());
      });
      form_->addRow(label, level);
      QString now = tr("なし");
      for (const doc::FloorLevel& l : modeler.levels())
        if (l.id == level->currentData().toString().toStdString()) now = QString::fromStdString(l.name);
      foldValue("place", !wall ? tr("上面 %1").arg(now) : top ? tr("上端 %1").arg(now) : tr("下端 %1").arg(now));
    };
    if (wall) {
      row(false, tr("下端のレベル"),
          tr("壁の足元を、このレベルに付けます。選ぶと足元がその高さに動き、あとでレベルの高さを変えると付いてきます。"
             "上端がレベルに付いている壁は、上端をそのままにして伸び縮みします"));
      row(true, tr("上端のレベル"),
          tr("壁の上端を、このレベルに付けます。選ぶと高さがそのレベルまでになり、階高を変えると伸び縮みします。"
             "「なし」の壁は、高さを保ったまま足元と一緒に動きます。開口の腰高は変わりません"));
    } else {
      row(true, tr("上面のレベル"),
          tr("床の上面を、このレベルに付けます。選ぶと上面がその高さに動き、あとでレベルの高さを変えると付いてきます"));
    }
  }

  if (!partKind.empty()) {
    // 基準: what stays put when the sizes change.
    auto attribute = [&](const char* key) {
      const auto it = o->attributes.find(key);
      return it == o->attributes.end() ? std::string() : it->second;
    };
    QString reference = tr("上面（厚さを変えても上面はそのまま）");
    if (partKind == "member") {
      reference = tr("なし（通り芯に付けていない）");
      if (o->gridPin) {
        auto axisName = [&](const std::string& axisId) {
          if (const doc::GridSpec* grid = modeler.gridSpec(o->gridPin->grid)) {
            for (const auto* list : {&grid->x, &grid->y})
              for (const doc::GridAxis& a : *list)
                if (a.id == axisId) return QString::fromStdString(a.name);
          }
          return tr("？");
        };
        const QString start = axisName(o->gridPin->startX) + QLatin1Char('/') + axisName(o->gridPin->startY);
        const QString end = axisName(o->gridPin->endX) + QLatin1Char('/') + axisName(o->gridPin->endY);
        reference = start == end ? tr("通り芯 %1").arg(start) : tr("通り芯 %1 〜 %2").arg(start, end);
      }
    }
    if (partKind == "wall") {
      const std::string line = attribute("wall_line");
      reference = line == "left" ? tr("基準線：左の面") : line == "right" ? tr("基準線：右の面")
                  : line == "offset" ? tr("基準線：柱心") : tr("基準線：中心");
      if (const std::string outside = attribute("wall_outside"); !outside.empty())
        reference += outside == "right" ? tr("／外側：右") : tr("／外側：左");
    }
    auto* label = new QLabel(reference);
    label->setObjectName(QStringLiteral("partReference"));
    label->setToolTip(partKind == "member"
                          ? tr("通り芯に付けた部材は、通り芯を動かすと付いてきます")
                          : tr("描いた時の基準。左右は、描いた向きに進んで見た時。外側の入れ替えは建築ツールバーの「外⇄内」"));
    inSection("place")->addRow(tr("基準"), label);
    if (partKind == "member") foldValue("place", reference);
    // Lane gui3 (docs/90 §3 B-02): a column / beam drawn by itself or a drawn wall is put on the grid (or let go of it)
    // where its 基準 is shown, not only from the level menu: pin_to_grid / unpin_from_grid on this one.
    if (ownMember || partKind == "wall") {
      bool anyGrid = false;
      for (const doc::Object& other : modeler.document().objects()) anyGrid |= modeler.gridSpec(other.id) != nullptr;
      auto axisName = [&](const std::string& gridId, const std::string& axisId) {
        if (const doc::GridSpec* grid = modeler.gridSpec(gridId))
          for (const auto* list : {&grid->x, &grid->y})
            for (const doc::GridAxis& a : *list)
              if (a.id == axisId) return QString::fromStdString(a.name);
        return tr("？");
      };
      bool pinned = partKind == "member" && o->gridPin.has_value();
      QString where;
      if (partKind == "wall") {
        const std::string stored = attribute("wall_grid_pin");
        const nlohmann::json pin = stored.empty() ? nlohmann::json() : nlohmann::json::parse(stored, nullptr, false);
        if (pin.is_object()) {
          pinned = true;
          const std::string grid = pin.value("grid", std::string());
          QStringList ends;
          if (pin.contains("ends") && pin.at("ends").is_array())
            for (const auto& end : pin.at("ends"))
              if (end.is_array() && end.size() == 2 && end[0].is_string() && end[1].is_string())
                ends << axisName(grid, end[0].get<std::string>()) + QLatin1Char('/') + axisName(grid, end[1].get<std::string>());
          where = ends.size() == 2 ? tr("通り芯 %1 〜 %2").arg(ends[0], ends[1]) : tr("通り芯");
        }
      }
      if (pinned || anyGrid) {
        auto* line = new QWidget;
        auto* box = new QHBoxLayout(line);
        box->setContentsMargins(0, 0, 0, 0);
        auto* state = new QLabel(pinned ? (where.isEmpty() ? tr("付いている") : where) : tr("付いていない"));
        state->setObjectName(QStringLiteral("partGridPin"));
        box->addWidget(state, 1);
        auto* button = new QPushButton(pinned ? tr("通り芯から外す") : tr("通り芯に付ける"));
        button->setObjectName(QStringLiteral("partGridPinButton"));
        button->setToolTip(pinned ? tr("その場に残し、通り芯を動かしても付いてこなくします（AI の unpin_from_grid と同じ。Ctrl+Z 1 回で戻る）")
                                  : partKind == "wall"
                                        ? tr("壁の線の両端を、壁の厚さの内にある通り芯の交点に付けます。通り芯の間隔を変えると付いてきます"
                                             "（AI の pin_to_grid と同じ。Ctrl+Z 1 回で戻る）")
                                        : tr("両端が通り芯の交点（10 mm 以内）にある柱・梁を付けます。通り芯・レベルを動かすと付いてきます"
                                             "（AI の pin_to_grid と同じ。Ctrl+Z 1 回で戻る）"));
        const doc::ObjectId target = id;
        connect(button, &QPushButton::clicked, this, [this, target, pinned] { emit gridPinRequested(target, !pinned); });
        box->addWidget(button);
        form_->addRow(tr("通り芯"), line);
      }
    }
    // 寸法: the part's own sizes, in its own words (a wall: 長さ・厚さ・高さ).
    inSection("main");
    if (const auto info = modeler.memberInfo(id)) {
      for (const auto& field : info->fields) {
        if (field.unit != "mm") continue;  // a member's roll is turned with the rotate tool
        const QString name = field.key == "length" ? tr("長さ") : field.key == "thickness" ? tr("厚さ")
                             : field.key == "height" ? tr("高さ") : field.key == "top" ? tr("上面の高さ")
                             : field.key == "width" ? tr("幅") : field.key == "depth" ? tr("せい")
                             : field.key == "diameter" ? tr("直径") : field.key == "web" ? tr("ウェブ厚")
                             : field.key == "flange" ? tr("フランジ厚") : field.key == "radius" ? tr("隅の丸み")
                             : QString::fromStdString(field.key);
        auto* spin = lengthSpin(field.value);
        spin->setObjectName(QStringLiteral("partSize_") + QString::fromStdString(field.key));
        if (field.key != "top") spin->setRange(field.key == "radius" ? 0 : 1, 1e9);
        else spin->setRange(-1e9, 1e9);
        spin->setEnabled(field.editable && (partKind != "member" || ownMember));
        if (partKind == "member" && !ownMember)
          spin->setToolTip(tr("木造架構などの配置された部材です。寸法は、架構の作り直しか「部材」パネルで変えます"));
        else if (partKind == "member")
          spin->setToolTip(QString::fromStdString(field.note));
        else if (!field.editable)
          spin->setToolTip(field.key == "thickness" ? tr("開口のある壁の厚さは、上の「種類」（壁の仕様）で変えます。開口も合わせて直ります")
                                                    : tr("上面の高さは「階」のレベル、または移動で変えます"));
        else if (field.key == "length" || field.key == "height")
          spin->setToolTip(tr("開口はそのままの位置に残ります。開口が壁からはみ出す寸法にはできません"));
        const std::string key = field.key;
        const double initial = field.value;
        const bool wallLength = partKind == "wall" && field.key == "length";
        connect(spin, &QDoubleSpinBox::editingFinished, this, [this, id, key, spin, initial, wallLength] {
          if (std::abs(spin->value() - initial) < 1e-9) return;
          // docs/lanes/corners.md: a wall's length from the end chosen below ("length@start": the
          // end it was drawn from moves, the far one stays).
          emit partSizeEdited(id, wallLength && wallLengthFromStart_ ? QStringLiteral("length@start") : QString::fromStdString(key),
                              spin->value());
        });
        form_->addRow(name, spin);
        if (field.key != "top") foldValue("main", tr("%1 %2").arg(name).arg(field.value, 0, 'f', 0));
        if (wallLength && field.editable) {
          // Which end moves when the length is typed: named by the side of the wall it is on
          // (the model's axes, as the red / green axis lines show them).
          auto* ends = new QComboBox;
          ends->setObjectName(QStringLiteral("wallLengthEnd"));
          QString endAt, startAt;
          if (const auto line = doc::Modeler::wallReferenceLine(modeler.document(), *o)) {
            auto side = [](const gp_Vec& v) {
              return std::abs(v.X()) >= std::abs(v.Y()) ? (v.X() > 0 ? tr("（X＋ 側）") : tr("（X− 側）"))
                                                        : (v.Y() > 0 ? tr("（Y＋ 側）") : tr("（Y− 側）"));
            };
            startAt = side(gp_Vec(line->second, line->first));
            endAt = side(gp_Vec(line->first, line->second));
          }
          ends->addItem(tr("描き終わりの端%1").arg(endAt));
          ends->addItem(tr("描き始めの端%1").arg(startAt));
          ends->setCurrentIndex(wallLengthFromStart_ ? 1 : 0);
          ends->setToolTip(tr("長さを数値で変えた時に動く端。もう片方の端は動きません。動く端の角の壁は一緒に動きます。"
                              "端の面をプッシュ/プルしても同じです"));
          connect(ends, qOverload<int>(&QComboBox::activated), this, [this](int index) { wallLengthFromStart_ = index == 1; });
          form_->addRow(tr("動かす端"), ends);
        }
      }
    }
  }

  // ===== Basic: what you need while modelling =====================================
  // Lane wording2: an older file's 「Wall 27」 shown 「壁 27」; left as shown, the name is not changed (MainWindow).
  auto* name = new QLineEdit(QString::fromStdString(doc::shownName(o->name)));
  connect(name, &QLineEdit::editingFinished, this, [this, id, name] {
    emit renameRequested(id, name->text());
  });
  // Lane persona1b (F-18): a room has two names on the panel: the one of the list and the AI, and the one on the drawings.
  const bool roomMarker = [&] {
    const auto k = o->attributes.find("kind");
    return k != o->attributes.end() && k->second == "room";
  }();
  if (!elementSummary.isEmpty() && focusOpening_ == 0) form_->addRow(tr("選択"), new QLabel(elementSummary));
  inSection("base")->addRow(roomMarker ? tr("名前（一覧・AI）") : tr("名前"), name);
  foldValue("base", name->text());
  // docs/215: the insulation of a wall, slab or roof (docs/210), shown and given in its dialog.
  if (const auto kind = o->attributes.find("kind");
      kind != o->attributes.end() &&
      (kind->second == "wall" || kind->second == "slab" || kind->second == "roof" || kind->second == "ceiling")) {  // docs/236
    QString text = tr("未入力");
    if (const auto it = o->attributes.find("insulation"); it != o->attributes.end()) {
      const auto j = nlohmann::json::parse(it->second, nullptr, false);
      if (j.is_object()) {
        text = QStringLiteral("%1 %2 mm").arg(QString::fromStdString(j.value("material", std::string())))
                   .arg(j.value("thickness_mm", 0.0), 0, 'g', 6);
        const std::string placement = j.value("placement", std::string());
        if (!placement.empty())
          text += placement == "fill" ? tr("（充填）") : placement == "outside" ? tr("（外張り）") : tr("（内張り）");
      }
    }
    auto* row = new QWidget;
    auto* h = new QHBoxLayout(row);
    h->setContentsMargins(0, 0, 0, 0);
    auto* label = new QLabel(text);
    label->setObjectName(QStringLiteral("insulationSummary"));
    label->setWordWrap(true);
    auto* button = new QPushButton(tr("断熱を入れる..."));
    button->setObjectName(QStringLiteral("insulationButton"));
    button->setEnabled(!o->locked);
    connect(button, &QPushButton::clicked, this, [this] { emit insulationRequested(); });
    h->addWidget(label, 1);
    h->addWidget(button);
    inSection("insulation")->addRow(tr("断熱"), row);
    foldValue("insulation", text);
    // docs/lanes/energy1.md (A3-2 段1): what the envelope's input table needs and the shape does not give: the space on
    // the other side (隣接空間) and the 工法・断熱の位置. First: the guess the table uses when nothing is chosen.
    const doc::EnvelopeObjectInput in = doc::envelopeObjectInput(modeler.document(), id);
    const std::string part = doc::envelopePartKindOf(*o);
    auto* adjacent = new QComboBox;
    adjacent->setObjectName(QStringLiteral("envelopeAdjacent"));
    adjacent->addItem(tr("形から：%1").arg(QString::fromStdString(doc::envelopeChoiceLabel(doc::envelopeAdjacentChoices(), in.adjacentGuess))),
                      QString());
    for (const auto& c : doc::envelopeAdjacentChoices()) adjacent->addItem(QString::fromUtf8(c.label), QString::fromLatin1(c.code));
    adjacent->setCurrentIndex(std::max(0, adjacent->findData(QString::fromStdString(in.adjacent))));
    adjacent->setToolTip(tr("この部位の外側の空間（建研 第三章第二節 付録B の温度差係数の区分）。外皮の入力表に出ます。"
                            "ふだんは形から推します。外皮でない部位は「外皮でない」で表から外します"));
    adjacent->setEnabled(!o->locked);
    connect(adjacent, qOverload<int>(&QComboBox::activated), this, [this, id, adjacent](int) {
      emit envelopeInputEdited(id, QStringLiteral("adjacent"), adjacent->currentData().toString());
    });
    form_->addRow(tr("外皮の隣接空間"), adjacent);
    auto* method = new QComboBox;
    method->setObjectName(QStringLiteral("envelopeMethod"));
    const auto methods = doc::envelopeMethodChoices(part);
    method->addItem(in.methodGuess.empty() ? tr("未入力") : tr("断熱から：%1").arg(QString::fromStdString(doc::envelopeChoiceLabel(methods, in.methodGuess))),
                    QString());
    for (const auto& c : methods) method->addItem(QString::fromUtf8(c.label), QString::fromLatin1(c.code));
    method->setCurrentIndex(std::max(0, method->findData(QString::fromStdString(in.method))));
    method->setToolTip(tr("面積比率法の構法と断熱の位置（建研 第三章第三節 表3）。壁・天井・屋根はふだん断熱の入れ方から推し、"
                          "床は選びます"));
    method->setEnabled(!o->locked);
    connect(method, qOverload<int>(&QComboBox::activated), this, [this, id, method](int) {
      emit envelopeInputEdited(id, QStringLiteral("method"), method->currentData().toString());
    });
    form_->addRow(tr("工法・断熱の位置"), method);
  }
  if (o->kind() == doc::ObjectKind::Shell) {
    auto* hint = new QLabel(tr("! 開いた形状です（面を消した状態）。描く・塗る・面を消すはそのまま続けられます。"
                               "押し出し・ブール演算は「編集 > 穴をふさぐ」でソリッドに戻してから"));
    hint->setWordWrap(true);
    showMeaning(hint, Meaning::Attention);
    form_->addRow(hint);
  }
  inSection("base");
  // Lock: shown first for images (calibrate, then lock to trace over).
  {
    auto* lock = new QCheckBox(tr("動かない・消えない"));  // short: the long one made the panel scroll sideways (uxreview1)
    lock->setToolTip(tr("ロック：選択・移動・削除できなくなります。吸着はします"));
    lock->setObjectName(QStringLiteral("lockCheck"));
    lock->setChecked(o->locked);
    connect(lock, &QCheckBox::toggled, this, [this, id](bool on) { emit lockToggled(id, on); });
    form_->addRow(tr("ロック"), lock);
  }
  // Material: own, else where it comes from; faces painted on their own.
  {
    auto nameOf = [&](const std::string& mid) {
      const doc::Material* mat = document.findMaterial(mid);
      return mat ? QString::fromStdString(mat->name) : QString();
    };
    const std::string shown = document.inheritedMaterial(*o);
    QString text = !o->material.empty() ? nameOf(o->material)
                   : !shown.empty()     ? tr("%1（グループ・配置から）").arg(nameOf(shown))
                                        : tr("なし");
    if (!o->faceMaterials.empty()) {
      const doc::FaceMaterialMap faces = doc::resolveFaceMaterials(*o);
      text += tr(" ／ 面ごと %1").arg(faces.faces.size());
      if (faces.unresolved) text += tr("（%1 件は形の変更で面を特定できず未適用）").arg(faces.unresolved);
    }
    // Pressing it offers the library: assign to this object, edit, or new.
    auto* button = new QToolButton;
    button->setObjectName(QStringLiteral("materialButton"));
    button->setText(text + QStringLiteral(" ▾"));
    button->setPopupMode(QToolButton::InstantPopup);
    button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    button->setToolTip(tr("部材全体のマテリアルを選び、編集します。面ごとに塗る時はペイントツール（B）を使います。面の素材が部材全体より優先されます"));
    if (const doc::Material* mat = document.findMaterial(o->material)) {
      QPixmap swatch(16, 12);
      swatch.fill(QColor::fromRgbF(mat->color.r, mat->color.g, mat->color.b));
      button->setIcon(QIcon(swatch));
    }
    auto* menu = new QMenu(button);
    for (const doc::Material& mat : document.materials()) {
      QPixmap swatch(16, 12);
      swatch.fill(QColor::fromRgbF(mat.color.r, mat.color.g, mat.color.b));
      const std::string mid = mat.id;
      QAction* a = menu->addAction(QIcon(swatch), QString::fromStdString(mat.name),
                                   this, [this, id, mid] { emit materialAssigned(id, mid); });
      a->setCheckable(true);
      a->setChecked(mid == o->material);
    }
    menu->addAction(tr("（なし：グループ・配置から継承）"), this, [this, id] { emit materialAssigned(id, {}); });
    menu->addSeparator();
    if (!o->material.empty()) {
      const std::string mid = o->material;
      menu->addAction(tr("このマテリアルの名前・色を変更..."), this, [this, mid] { emit materialEditRequested(mid); });
    }
    menu->addAction(tr("新しいマテリアル..."), this, [this] { emit materialEditRequested({}); });
    button->setMenu(menu);
    form_->addRow(tr("マテリアル"), button);
    foldValue("base", tr("素材 %1").arg(text));
  }
  inSection("main");
  const bool device = o->attributes.count("kind") && o->attributes.at("kind") == "device";
  if (device && doc::isLightDeviceKind(o->attributes.count("device") ? o->attributes.at("device") : std::string())) {
    // Lane light1 (docs/lanes/light1.md): its height above the floor, how many, its make and the switches' letter.
    for (const doc::LightDevice& d : doc::lightDevicesIn(document)) {
      if (d.id != id) continue;
      const doc::LightDeviceKind* kind = doc::lightDeviceKind(d.kind);
      const doc::LightModel rooms = doc::lightModel(document);
      const doc::LightRoom* room = rooms.roomOf(d);
      form_->addRow(new QLabel(tr("<b>%1</b>%2").arg(QString::fromStdString(kind->label).toHtmlEscaped(),
                                                    room ? tr("（%1）").arg(QString::fromStdString(room->name).toHtmlEscaped()) : QString())));
      if (d.proposed) {  // lane refcompare4
        auto* confirm = new QPushButton(tr("確かめた（案の印を外す）"));
        confirm->setObjectName(QStringLiteral("lightConfirm"));
        confirm->setToolTip(tr("室の種類から出した案のままの器具です。位置・数を見て、これでよければ押します"));
        connect(confirm, &QPushButton::clicked, this, [this, id] { emit lightDeviceConfirmed(id); });
        form_->addRow(tr("案のまま"), confirm);
      }
      const double was = rooms.heightOf(d);
      auto* height = lengthSpin(was);
      height->setObjectName(QStringLiteral("lightHeight"));
      height->setRange(-1000, 20000);
      auto* count = new NumberSpinBox(NumberSpinBox::Kind::Plain);
      count->setObjectName(QStringLiteral("lightCount"));
      count->setDecimals(0);
      count->setRange(1, 10);
      count->setValue(d.count);
      auto* earth = new QCheckBox(tr("アース付き（E）"));
      earth->setObjectName(QStringLiteral("lightEarth"));
      earth->setChecked(d.earth);
      auto* proof = new QCheckBox(tr("防雨形（WP）"));
      proof->setObjectName(QStringLiteral("lightWeatherproof"));
      proof->setChecked(d.weatherproof);
      auto* product = new QLineEdit(QString::fromStdString(d.product));
      product->setObjectName(QStringLiteral("lightProduct"));
      product->setPlaceholderText(tr("未入力（メーカー・品番）"));
      auto* note = new QLineEdit(QString::fromStdString(d.note));
      note->setObjectName(QStringLiteral("deviceNote"));
      const auto changed = [this, id, height, count, earth, proof, product, note, d, was] {
        if (std::abs(height->value() - was) < 0.05 && std::lround(count->value()) == d.count && earth->isChecked() == d.earth &&
            proof->isChecked() == d.weatherproof && product->text().toStdString() == d.product && note->text().toStdString() == d.note)
          return;
        emit lightDeviceEdited(id, height->value(), static_cast<int>(std::lround(count->value())), earth->isChecked(), proof->isChecked(),
                               product->text(), note->text());
      };
      for (QDoubleSpinBox* spin : {static_cast<QDoubleSpinBox*>(height), static_cast<QDoubleSpinBox*>(count)})
        connect(spin, &QDoubleSpinBox::editingFinished, this, changed);
      for (QCheckBox* box : {earth, proof}) connect(box, &QCheckBox::clicked, this, changed);
      for (QLineEdit* line : {product, note}) connect(line, &QLineEdit::editingFinished, this, changed);
      if (kind->place == "wall") {
        const bool post = !room && doc::standFaceAt(rooms.stands, d.position, 100.0);  // lane exterior3: on a 門柱: from the ground
        form_->addRow(post ? (d.guide ? tr("地面からの高さ（目安のまま）") : tr("地面からの高さ")) : d.guide ? tr("床からの高さ（目安のまま）") : tr("床からの高さ"), height);
        if (d.guide) height->setToolTip(QString::fromStdString(kind->basis));
      } else if (kind->place == "site") {  // lane exterior3
        form_->addRow(d.guide ? tr("地面からの高さ（目安のまま）") : tr("地面からの高さ"), height);
      } else {
        height->setParent(this), height->hide(), height->deleteLater();
      }
      if (kind->group == "switch" || kind->group == "outlet") form_->addRow(kind->group == "switch" ? tr("連数") : tr("口数"), count);
      else count->setParent(this), count->hide(), count->deleteLater();
      if (doc::isPowerOutlet(d.kind)) {
        form_->addRow(QString(), earth);
        form_->addRow(QString(), proof);
      } else {
        for (QCheckBox* box : {earth, proof}) box->setParent(this), box->hide(), box->deleteLater();
      }
      if (kind->group == "light" || doc::isPowerOutlet(d.kind) || d.kind == "intercom_main") {  // lane refcompare5
        auto* use = new QLineEdit(QString::fromStdString(d.use));
        use->setObjectName(QStringLiteral("lightUse"));
        use->setPlaceholderText(tr("一般（冷蔵庫・エアコン専用 など）"));
        auto* circuit = new QLineEdit(QString::fromStdString(d.circuit));
        circuit->setObjectName(QStringLiteral("lightCircuit"));
        circuit->setPlaceholderText(tr("未入力"));
        circuit->setToolTip(tr("分電盤の回路の番号。まとめて決める時は 照明・電気 ▸ 分電盤の回路"));
        const auto put = [this, id, use, circuit, d] {
          if (use->text().trimmed().toStdString() != d.use || circuit->text().trimmed().toStdString() != d.circuit)
            emit lightDeviceCircuitEdited(id, circuit->text().trimmed(), use->text().trimmed());
        };
        for (QLineEdit* line : {use, circuit}) connect(line, &QLineEdit::editingFinished, this, put);
        if (doc::isPowerOutlet(d.kind)) form_->addRow(tr("用途"), use);
        else use->setParent(this), use->hide(), use->deleteLater();
        form_->addRow(tr("回路"), circuit);
      }
      form_->addRow(tr("品番・製品名"), product);
      form_->addRow(tr("注記"), note);
      if (kind->group == "light" || kind->group == "switch") {
        const auto letters = doc::lightCircuitLetters(document);
        const auto it = letters.find(id);
        auto* by = new QLabel(it != letters.end() ? tr("%1（同じ字の照明とスイッチ）").arg(QString::fromStdString(it->second))
                                                  : tr("未入力：照明とスイッチを一緒に選び、照明・電気 ▸ 選んだ照明とスイッチをつなぐ"));
        by->setObjectName(QStringLiteral("lightLetters"));
        by->setWordWrap(true);
        form_->addRow(tr("点滅"), by);
      }
    }
  } else if (device) {
    // docs/385 (U6): a placed device: where it is, its height, the way its air goes and its note.
    const auto devices = doc::Modeler::devicesIn(document);
    const auto found = std::find_if(devices.begin(), devices.end(), [&](const auto& d) { return d.id == id; });
    if (found != devices.end()) {
      const doc::Modeler::DeviceInfo info = *found;
      auto* x = lengthSpin(info.position.X());
      auto* y = lengthSpin(info.position.Y());
      auto* z = lengthSpin(info.position.Z());
      for (auto* spin : {x, y, z}) spin->setRange(-1e7, 1e7);
      x->setObjectName(QStringLiteral("deviceX"));
      y->setObjectName(QStringLiteral("deviceY"));
      z->setObjectName(QStringLiteral("deviceZ"));
      z->setToolTip(tr("高さ（Z）。換気扇・給気口・レンジフードは FL+2100、感知器は FL+2300 などで置いています"));
      QDoubleSpinBox* angle = nullptr;
      if (info.airflow) {
        angle = new NumberSpinBox(NumberSpinBox::Kind::Plain);
        angle->setObjectName(QStringLiteral("deviceAirflow"));
        angle->setRange(-180, 180);
        angle->setDecimals(1);
        angle->setSuffix(tr(" °"));
        angle->setValue(std::atan2(info.airflow->Y(), info.airflow->X()) * 180.0 / 3.14159265358979323846);
        angle->setToolTip(tr("空気の向き（+X から反時計回りの角度）。平面図の矢印と換気経路の表がこの向きを使います"));
      }
      auto* note = new QLineEdit(QString::fromStdString(info.note));
      note->setObjectName(QStringLiteral("deviceNote"));
      note->setToolTip(tr("凡例に出る注記（例：100φ・防火覆い付）。こんろ等は種別と発熱量、天井点検口は寸法（例：450×450）"));
      const auto changed = [this, id, x, y, z, angle, note, info] {
        const double deg = angle ? angle->value() : std::numeric_limits<double>::quiet_NaN();
        const double was = info.airflow ? std::atan2(info.airflow->Y(), info.airflow->X()) * 180.0 / 3.14159265358979323846 : deg;
        const bool moved = std::abs(x->value() - info.position.X()) > 1e-6 || std::abs(y->value() - info.position.Y()) > 1e-6 ||
                           std::abs(z->value() - info.position.Z()) > 1e-6;
        const bool turned = angle && std::abs(deg - was) > 1e-6;
        if (moved || turned || note->text().toStdString() != info.note) emit deviceEdited(id, x->value(), y->value(), z->value(), deg, note->text());
      };
      for (auto* spin : {x, y, z}) connect(spin, &QDoubleSpinBox::editingFinished, this, changed);
      if (angle) connect(angle, &QDoubleSpinBox::editingFinished, this, changed);
      connect(note, &QLineEdit::editingFinished, this, changed);
      form_->addRow(tr("X"), x);
      form_->addRow(tr("Y"), y);
      form_->addRow(tr("高さ（Z）"), z);
      if (angle) form_->addRow(tr("空気の向き"), angle);
      form_->addRow(tr("注記"), note);
      // Lane drawpolish1 (令第129条の2の5第2項第三号): the opening to the outside.
      if (doc::isSiteDeviceKind(info.kind)) {  // lane exterior3
        const auto has = o->attributes.find("device_product");
        const QString before = has == o->attributes.end() ? QString() : QString::fromStdString(has->second);
        auto* edit = new QLineEdit(before);
        edit->setObjectName(QStringLiteral("deviceProduct"));
        edit->setPlaceholderText(tr("未入力（メーカー・品番）"));
        edit->setToolTip(tr("実施図の外構図の「外の設備の表」に出ます"));
        connect(edit, &QLineEdit::editingFinished, this, [this, id, edit, before] {
          if (edit->text().trimmed() != before) emit siteDeviceProductEdited(id, edit->text().trimmed());
        });
        form_->addRow(tr("品番"), edit);
      }
      if (doc::opensOutside(info.kind)) {
        const auto given = o->attributes.find("device_outside_guard");
        const QString was = given == o->attributes.end() ? QString() : QString::fromStdString(given->second);
        auto* guard = new QLineEdit(was);
        guard->setObjectName(QStringLiteral("deviceOutsideGuard"));
        guard->setPlaceholderText(tr("未入力（例：深形フード・防虫網）"));
        guard->setToolTip(tr("外の口に設ける、雨水の浸入とねずみ・虫・ほこり等を防ぐ設備（建築基準法施行令 第129条の2の5第2項第三号）。機器表に出ます"));
        connect(guard, &QLineEdit::editingFinished, this, [this, id, guard, was] {
          if (guard->text().trimmed() != was) emit deviceOutsideGuardEdited(id, guard->text().trimmed());
        });
        form_->addRow(tr("外の口の雨水・虫よけ"), guard);
        // Lane refcompare5: for the construction set's 換気・空調図.
        for (const bool duct : {false, true}) {
          const auto has = o->attributes.find(duct ? "device_duct" : "device_product");
          const QString before = has == o->attributes.end() ? QString() : QString::fromStdString(has->second);
          auto* edit = new QLineEdit(before);
          edit->setObjectName(duct ? QStringLiteral("deviceDuct") : QStringLiteral("deviceProduct"));
          edit->setPlaceholderText(duct ? tr("未入力（例：100φ）") : tr("未入力"));
          edit->setToolTip(tr("実施図の換気・空調図と機器表に出ます"));
          connect(edit, &QLineEdit::editingFinished, this, [this, id, edit, before, duct] {
            if (edit->text().trimmed() != before) emit deviceAirworkEdited(id, duct, edit->text().trimmed());
          });
          form_->addRow(duct ? tr("ダクト・穴の径") : tr("品番"), edit);
        }
      }
      // docs/lanes/smallfix.md (A2-4): how a detector is mounted, as stage 3 looks at its place.
      if (info.kind == "smoke_detector" || info.kind == "heat_detector") {
        auto* mount = new QComboBox;
        mount->setObjectName(QStringLiteral("deviceMount"));
        mount->addItem(tr("未入力"), QString());
        mount->addItem(tr("天井付け（壁・はりから 0.6 m 以上）"), QStringLiteral("ceiling"));
        mount->addItem(tr("壁付け（天井から下へ 0.15〜0.5 m）"), QStringLiteral("wall"));
        mount->setCurrentIndex(std::max(0, mount->findData(QString::fromStdString(info.mount))));
        mount->setToolTip(tr("住宅用防災警報器の付け方（総務省令第138号 第7条第2号、横浜市火災予防条例 第35条の3第2項）。"
                             "壁付けは、高さ（Z）を感知器の中心として、室の天井高さから測ります"));
        connect(mount, qOverload<int>(&QComboBox::activated), this,
                [this, id, mount] { emit deviceMountEdited(id, mount->currentData().toString()); });
        form_->addRow(tr("付け方"), mount);
      }
      // docs/395 (A2-1): the room using fire (令第20条の3・告示第1826号): a cooking appliance's fuel, heat and sealed; a
      // hood's form and a hood's or a fan's effective airflow with its source.
      const bool cookingAppliance = info.kind == "cooking_appliance";
      const bool exhaust = info.kind == "range_hood" || info.kind == "exhaust_fan" || info.kind == "supply_vent";  // lane refcompare5: the vent's airflow
      if (cookingAppliance || exhaust) {
        QComboBox* fuel = nullptr;
        QDoubleSpinBox* heat = nullptr;
        QCheckBox* sealed = nullptr;
        QComboBox* hood = nullptr;
        QDoubleSpinBox* flow = nullptr;
        QLineEdit* source = nullptr;
        if (cookingAppliance) {
          fuel = new QComboBox;
          fuel->setObjectName(QStringLiteral("deviceFuel"));
          fuel->addItem(tr("未入力"), QString());
          fuel->addItem(tr("都市ガス"), QStringLiteral("city_gas"));
          fuel->addItem(tr("LPガス"), QStringLiteral("lpg"));
          fuel->addItem(tr("灯油"), QStringLiteral("kerosene"));
          fuel->addItem(tr("電気（IH など）"), QStringLiteral("electric"));
          fuel->setCurrentIndex(std::max(0, fuel->findData(QString::fromStdString(info.fuel))));
          heat = new NumberSpinBox(NumberSpinBox::Kind::Plain);
          heat->setObjectName(QStringLiteral("deviceHeat"));
          heat->setRange(0, 999);
          heat->setDecimals(2);
          heat->setSpecialValueText(tr("未入力"));
          heat->setSuffix(info.fuel == "kerosene" ? tr(" kg/h") : tr(" kW"));
          heat->setValue(info.heat.value_or(0.0));
          heat->setToolTip(tr("器具の実況に応じた燃料消費量（銘板の値、こんろは口の合計。灯油は kg/h）"));
          sealed = new QCheckBox(tr("密閉式（直接屋外から給排気）"));
          sealed->setObjectName(QStringLiteral("deviceSealed"));
          sealed->setChecked(info.sealed);
          form_->addRow(tr("燃料"), fuel);
          form_->addRow(tr("発熱量"), heat);
          form_->addRow(QString(), sealed);
        } else {
          if (info.kind == "range_hood") {
            hood = new QComboBox;
            hood->setObjectName(QStringLiteral("deviceHood"));
            hood->addItem(tr("未入力"), QString());
            hood->addItem(tr("イ形（火源等を覆う、N 30）"), QStringLiteral("i"));
            hood->addItem(tr("ロ形（周囲も覆い垂下り5cm以上、N 20）"), QStringLiteral("ro"));
            hood->addItem(tr("フードなし（N 40）"), QStringLiteral("none"));
            hood->setCurrentIndex(std::max(0, hood->findData(QString::fromStdString(info.hood))));
            hood->setToolTip(tr("昭和45年建設省告示第1826号 第三 四：排気フードの形で必要換気量の N が決まります"));
            form_->addRow(tr("フードの形"), hood);
          }
          flow = new NumberSpinBox(NumberSpinBox::Kind::Plain);
          flow->setObjectName(QStringLiteral("deviceFlow"));
          flow->setRange(0, 100000);
          flow->setDecimals(1);
          flow->setSpecialValueText(tr("未入力"));
          flow->setSuffix(tr(" m³/h"));
          flow->setValue(info.flowM3h.value_or(0.0));
          flow->setToolTip(tr("有効換気量（ダクトの圧力損失を見た、実際に出る風量。メーカーの資料から）"));
          source = new QLineEdit(QString::fromStdString(info.flowSource));
          source->setObjectName(QStringLiteral("deviceFlowSource"));
          source->setPlaceholderText(tr("有効換気量の出どころ（機種・資料）"));
          form_->addRow(tr("有効換気量"), flow);
          form_->addRow(tr("出どころ"), source);
        }
        const auto ventilationChanged = [this, id, fuel, heat, sealed, hood, flow, source] {
          emit deviceVentilationEdited(id, fuel ? fuel->currentData().toString() : QString(),
                                       heat ? heat->value() : 0.0, sealed && sealed->isChecked(),
                                       hood ? hood->currentData().toString() : QString(), flow ? flow->value() : 0.0,
                                       source ? source->text().trimmed() : QString());
        };
        if (fuel) connect(fuel, qOverload<int>(&QComboBox::activated), this, ventilationChanged);
        if (heat) connect(heat, &QDoubleSpinBox::editingFinished, this, ventilationChanged);
        if (sealed) connect(sealed, &QCheckBox::clicked, this, ventilationChanged);
        if (hood) connect(hood, qOverload<int>(&QComboBox::activated), this, ventilationChanged);
        if (flow) connect(flow, &QDoubleSpinBox::editingFinished, this, ventilationChanged);
        if (source) connect(source, &QLineEdit::editingFinished, this, ventilationChanged);
      }
    }
  }
  // docs/lanes/fixtures.md: a sanitary fixture: its size chosen again from the catalog, the way it faces, its hand, put
  // again in its room, and what its room is compared with.
  const bool fixture = doc::isFixture(*o);
  if (fixture) {
    std::optional<doc::FixtureInfo> info;
    for (const doc::FixtureInfo& f : doc::fixturesIn(document))
      if (f.id == id) info = f;
    if (info) {
      form_->addRow(new QLabel(tr("<b>水回り：%1</b>").arg(QString::fromStdString(doc::fixtureKindLabel(info->kind)).toHtmlEscaped())));
      auto* product = new QComboBox;
      product->setObjectName(QStringLiteral("fixtureProduct"));
      for (const doc::FixtureProduct* p : doc::fixtureProductsOf(info->kind))
        product->addItem(tr("%1（%2×%3）").arg(QString::fromStdString(p->label)).arg(p->width).arg(p->depth),
                         QString::fromStdString(p->id));
      if (!info->product) product->insertItem(0, tr("カタログに無い製品：%1").arg(QString::fromStdString(info->productId)), QString());
      product->setCurrentIndex(std::max(0, product->findData(QString::fromStdString(info->productId))));
      product->setToolTip(tr("サイズを選び直します（背の位置はそのまま）。値は LIXIL のカタログから（fixtures フォルダ）"));
      connect(product, qOverload<int>(&QComboBox::activated), this, [this, id, product, info] {
        const QString chosen = product->currentData().toString();
        if (!chosen.isEmpty() && chosen.toStdString() != info->productId)
          emit fixtureEdited(id, QStringLiteral("{\"product\": \"%1\"}").arg(chosen));
      });
      form_->addRow(tr("製品・サイズ"), product);
      auto* angle = new NumberSpinBox(NumberSpinBox::Kind::Plain);
      angle->setObjectName(QStringLiteral("fixtureFront"));
      angle->setRange(-180, 180);
      angle->setDecimals(1);
      angle->setSuffix(tr(" °"));
      angle->setValue(std::atan2(info->front.Y(), info->front.X()) * 180.0 / 3.14159265358979323846);
      angle->setToolTip(tr("器具の正面の向き（+X から反時計回り。壁から室の中へ。ユニットバスは浴槽の端から洗い場へ）"));
      const double was = angle->value();
      connect(angle, &QDoubleSpinBox::editingFinished, this, [this, id, angle, was] {
        if (std::abs(angle->value() - was) < 1e-6) return;
        const double r = angle->value() * 3.14159265358979323846 / 180.0;
        emit fixtureEdited(id, QStringLiteral("{\"front\": [%1, %2]}").arg(std::cos(r), 0, 'g', 12).arg(std::sin(r), 0, 'g', 12));
      });
      auto* turn = new QPushButton(tr("90° 回す"));
      turn->setObjectName(QStringLiteral("fixtureTurn"));
      const gp_Dir front = info->front;
      connect(turn, &QPushButton::clicked, this, [this, id, front] {
        emit fixtureEdited(id, QStringLiteral("{\"front\": [%1, %2]}").arg(-front.Y(), 0, 'g', 12).arg(front.X(), 0, 'g', 12));
      });
      auto* ways = new QWidget;
      auto* waysRow = new QHBoxLayout(ways);
      waysRow->setContentsMargins(0, 0, 0, 0);
      waysRow->addWidget(angle, 1);
      waysRow->addWidget(turn);
      form_->addRow(tr("正面の向き"), ways);
      auto* mirror = new QCheckBox(info->kind == "kitchen" ? tr("左右反転（シンクを反対の端に）") : tr("左右反転"));
      mirror->setObjectName(QStringLiteral("fixtureMirror"));
      mirror->setChecked(info->mirrored);
      connect(mirror, &QCheckBox::toggled, this, [this, id](bool on) {
        emit fixtureEdited(id, on ? QStringLiteral("{\"mirrored\": true}") : QStringLiteral("{\"mirrored\": false}"));
      });
      form_->addRow(QString(), mirror);
      auto* refit = new QPushButton(info->kind == "unit_bath" ? tr("室いっぱいに置き直す") : tr("近くの壁に付け直す"));
      refit->setObjectName(QStringLiteral("fixtureRefit"));
      refit->setToolTip(tr("置く時のクリックと同じ置き方で、今の位置で置き直します"));
      connect(refit, &QPushButton::clicked, this, [this, id] { emit fixtureEdited(id, QStringLiteral("{\"refit\": true}")); });
      form_->addRow(QString(), refit);
      // Lane mep1 (docs/lanes/mep1.md): where it drains (the nearest 汚水ます unless chosen) and whether it has hot water.
      for (const doc::FixturePlumbing& p : doc::fixturePlumbing(document)) {
        if (p.id != id) continue;
        auto* drain = new QComboBox;
        drain->setObjectName(QStringLiteral("fixtureDrainTo"));
        drain->addItem(p.drain.given || p.drain.key.empty() ? tr("自動（最寄りのます）")
                                                            : tr("自動：%1").arg(QString::fromStdString(p.drain.name)),
                       QStringLiteral("auto"));
        for (const doc::DrainBasin& b : doc::drainBasins(document))
          drain->addItem(QString::fromStdString(b.name), QString::fromStdString("basin:" + std::to_string(b.number)));
        for (const doc::Modeler::DeviceInfo& d : doc::Modeler::devicesIn(document))
          if (d.kind == "drain_stack")
            drain->addItem(tr("排水立て管 %1").arg(QString::fromStdString(d.note)), QString::fromStdString(d.id));
        if (p.drain.given && !p.drain.missing) drain->setCurrentIndex(std::max(0, drain->findData(QString::fromStdString(p.drain.key))));
        if (p.drain.missing) drain->insertItem(0, tr("選んだ行き先がありません（選び直す）"), QStringLiteral("auto")), drain->setCurrentIndex(0);
        drain->setToolTip(tr("この器具の排水の行き先（配管設備の系統図に出ます）。自動は最寄りの汚水ます、2 階以上は最寄りの排水立て管。"
                             "ますは敷地の排水（配置図）で入れます"));
        connect(drain, qOverload<int>(&QComboBox::activated), this, [this, id, drain] {
          emit fixtureEdited(id, QStringLiteral("{\"drain_to\": \"%1\"}").arg(drain->currentData().toString()));
        });
        form_->addRow(tr("排水の行き先"), drain);
        auto* hot = new QComboBox;
        hot->setObjectName(QStringLiteral("fixtureHot"));
        hot->addItem(p.hot ? tr("自動（給湯あり）") : tr("自動（給水だけ）"), QStringLiteral("auto"));
        hot->addItem(tr("給湯あり"), QStringLiteral("yes"));
        hot->addItem(tr("給水だけ"), QStringLiteral("no"));
        if (p.hotGiven) hot->setCurrentIndex(p.hot ? 1 : 2);
        hot->setToolTip(tr("自動は器具の種類から（浴室・洗面・キッチンは給湯あり、便器・洗濯機パンは給水だけ）"));
        connect(hot, qOverload<int>(&QComboBox::activated), this, [this, id, hot] {
          emit fixtureEdited(id, QStringLiteral("{\"hot\": \"%1\"}").arg(hot->currentData().toString()));
        });
        form_->addRow(tr("給湯"), hot);
        // Lane refcompare5: where its pipes come up and the product as ordered: optional, folded, empty = 未入力.
        const doc::FixtureDetails& d = p.details;
        const bool some = !d.tap.empty() || !d.drain.empty() || !d.reheat.empty() || !d.partNumber.empty() || !d.accessories.empty() || !d.positionSource.empty();
        auto* fold = new QToolButton;
        fold->setObjectName(QStringLiteral("fixtureDetailsToggle"));
        fold->setText(d.positionsForOther || d.partForOther ? tr("品番・配管の位置（要確認：製品を変える前の値）")
                      : some                               ? tr("品番・配管の位置（入力あり）")
                                                           : tr("品番・配管の位置（未入力）"));
        fold->setToolTip(tr("実施図の衛生器具表と給排水衛生・電気設備図に出ます。分からない物は空のまま（未入力）で構いません"));
        fold->setCheckable(true);
        fold->setChecked(fixtureDetailsExpanded_);
        fold->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        fold->setArrowType(fixtureDetailsExpanded_ ? Qt::DownArrow : Qt::RightArrow);
        fold->setAutoRaise(true);
        form_->addRow(fold);
        auto* group = new QWidget;
        group->setObjectName(QStringLiteral("fixtureDetails"));
        auto* rows = new QFormLayout(group);
        rows->setContentsMargins(12, 0, 0, 0);
        group->setVisible(fixtureDetailsExpanded_);
        form_->addRow(group);
        connect(fold, &QToolButton::toggled, this, [this, fold, group](bool on) {
          fixtureDetailsExpanded_ = on;
          fold->setArrowType(on ? Qt::DownArrow : Qt::RightArrow);
          group->setVisible(on);
        });
        const auto words = [&](const char* name, const char* key, const std::string& now, const QString& label, const QString& tip) {
          auto* edit = new QLineEdit(QString::fromStdString(now));
          edit->setObjectName(QString::fromLatin1(name));
          edit->setPlaceholderText(tr("未入力"));
          edit->setToolTip(tip);
          connect(edit, &QLineEdit::editingFinished, this, [this, id, edit, now, key = std::string(key)] {
            const std::string next = edit->text().trimmed().toStdString();
            if (next != now) emit fixtureEdited(id, QString::fromStdString(nlohmann::json{{key, next}}.dump()));
          });
          rows->addRow(label, edit);
        };
        const auto numbers = [&](const char* outlet, const doc::FixtureOutlet& now, const QString& label) {
          auto* line = new QWidget;
          auto* row = new QHBoxLayout(line);
          row->setContentsMargins(0, 0, 0, 0);
          const auto one = [&](const char* key, const std::optional<double>& value, const QString& lead, const QString& tip) {
            const QString shown = value ? QString::number(*value, 'g', 10) : QString();
            auto* edit = new QLineEdit(shown);
            edit->setObjectName(QStringLiteral("fixture_%1_%2").arg(QString::fromLatin1(outlet), QString::fromLatin1(key)));
            edit->setPlaceholderText(tr("未入力"));
            edit->setToolTip(tip);
            connect(edit, &QLineEdit::editingFinished, this, [this, id, edit, shown, outlet = std::string(outlet), key = std::string(key)] {
              const QString text = edit->text().normalized(QString::NormalizationForm_KC).remove(QLatin1Char(',')).trimmed();
              if (text == shown) return;
              bool number = false;
              const double v = text.toDouble(&number);
              nlohmann::json change;
              change[outlet][key] = text.isEmpty() ? nlohmann::json(nullptr) : number ? nlohmann::json(v) : nlohmann::json(text.toStdString());
              emit fixtureEdited(id, QString::fromStdString(change.dump()));
            });
            row->addWidget(new QLabel(lead));
            row->addWidget(edit, 1);
          };
          one("side_mm", now.side, tr("左右"), tr("器具の芯から mm。器具に向かって右が＋、左が −"));
          one("back_mm", now.back, tr("背から"), tr("器具の背（壁側の面）から前へ mm"));
          if (std::string(outlet) != "drain") one("height_mm", now.height, tr("高さ"), tr("床から mm"));
          rows->addRow(label, line);
        };
        words("fixturePartNumber", "part_number", d.partNumber, tr("品番"), tr("注文する品番（衛生器具表に出ます）"));
        words("fixtureAccessories", "accessories", d.accessories, tr("付属品・色"), tr("水栓金具・紙巻器・鏡・色など（衛生器具表に出ます）"));
        numbers("tap", d.tap, tr("水栓・給水"));
        numbers("drain", d.drain, tr("排水"));
        if (p.kind == "unit_bath") numbers("reheat_outlet", d.reheat, tr("追焚きの口"));  // lane detailrest3
        words("fixturePositionSource", "position_source", d.positionSource, tr("位置の資料"), tr("位置を読んだ製品図・施工図の名前"));
      }
      QString about;
      if (info->product) {
        const doc::FixtureFamily* family = nullptr;
        doc::fixtureProduct(info->productId, &family);
        about = tr("幅 %1 × 奥行 %2 × 高さ %3 mm").arg(info->product->width).arg(info->product->depth).arg(info->product->height);
        if (info->kind == "unit_bath")
          about += tr("。UB 内寸 %1×%2、据付必要寸法 %3×%4、天井高 2205").arg(info->product->innerW).arg(info->product->innerD)
                       .arg(info->product->installW).arg(info->product->installD) +
                   (info->product->onGrid ? QString() : tr("。910 のグリッドに乗らないサイズ（芯々 %1×%2）").arg(info->product->gridW).arg(info->product->gridD));
        if (info->kind == "toilet")
          about += tr("。取付最小スペース %1×%2（目安）").arg(info->product->spaceW).arg(info->product->spaceD);
        if (family) about += tr("\n出典：%1").arg(QString::fromStdString(doc::fixtureSourceText(*family)));
      }
      for (const doc::FixtureCheck& c : doc::fixtureChecks(document))
        if (c.fixture == id && !c.state.empty()) about += tr("\n%1：%2").arg(QString::fromStdString(c.state), QString::fromStdString(c.text));
      auto* label = new QLabel(about);
      label->setObjectName(QStringLiteral("fixtureAbout"));
      label->setWordWrap(true);
      form_->addRow(label);
    }
  }
  // Lane furniture1: a 造作: its sizes, its words (none given: 未入力), whether its wall needs 下地の補強, what does not fit.
  if (const auto f = doc::isFurnishing(*o) ? doc::furnishingOf(document, id) : std::nullopt) {
    const doc::FurnishingSpec& s = f->spec;
    const doc::FurnishingKind* kind = doc::furnishingKind(s.kind);
    form_->addRow(new QLabel(tr("<b>造作：%1　%2</b>").arg(QString::fromStdString(s.mark).toHtmlEscaped(), QString::fromStdString(kind->label).toHtmlEscaped())));
    const auto send = [this, id](const std::string& key, const nlohmann::json& value) { emit furnishingEdited(id, QString::fromStdString(nlohmann::json{{key, value}}.dump())); };
    const bool bar = doc::furnishingBar(s.kind), closet = s.kind == "closet", cabinet = doc::furnishingCabinet(s.kind), guard = doc::furnishingGuard(s.kind);
    const auto size = [&](const char* key, const QString& label, double value, const QString& hint = QString()) {
      auto* spin = lengthSpin(value);
      spin->setObjectName(QStringLiteral("furnishing_") + QString::fromLatin1(key));
      spin->setToolTip(hint);
      connect(spin, &QDoubleSpinBox::editingFinished, this, [send, spin, value, k = std::string(key)] {
        if (std::abs(spin->value() - value) > 1e-6) send(k, spin->value());
      });
      form_->addRow(label, spin);
    };
    size("width", tr("幅"), s.width, tr("壁に沿った長さ（真ん中はそのまま）"));
    if (s.kind != "mirror") size("depth", closet ? tr("中段の奥行") : bar ? tr("壁から芯まで") : s.kind == "niche" ? tr("壁の中への深さ") : guard ? tr("厚さ") : tr("奥行"), s.depth);
    if (closet) {
      size("middle", tr("中段の上端"), s.middle, tr("床から。0 で中段なし"));
      size("height", tr("枕棚の上端"), s.height, tr("床から"));
      size("upper_depth", tr("枕棚の奥行"), s.upperDepth, tr("0 で枕棚なし"));
    } else {
      if (cabinet || guard || s.kind == doc::kEntrancePlatform || s.kind == "paper_holder" || s.kind == "mirror" || s.kind == "niche" || (s.kind == "shelf" && s.tiers > 1)) size("height", tr("高さ"), s.height);
      size("mount", tr("取付高さ（%1）").arg(QString::fromStdString(kind->mountWord)), s.mount, tr("床の仕上げから"));
    }
    if (s.kind != "paper_holder") size("board", bar ? tr("径") : guard ? tr("材の太さ") : s.kind == "mirror" ? tr("厚さ") : tr("板の厚さ"), s.board);
    const auto count = [&](const char* key, const QString& label, int value, int most = 20) {
      auto* spin = new QSpinBox;
      spin->setObjectName(QStringLiteral("furnishing_") + QString::fromLatin1(key));
      spin->setRange(0, most);
      spin->setValue(value);
      connect(spin, &QSpinBox::editingFinished, this, [send, spin, value, k = std::string(key)] {
        if (spin->value() != value) send(k, spin->value());
      });
      form_->addRow(label, spin);
    };
    if (cabinet || s.kind == "shelf") count("tiers", cabinet ? tr("中の棚板") : tr("棚板の枚数"), s.tiers);
    if (cabinet) count("doors", tr("扉の枚数"), s.doors);
    // Lane fitout1: movable or fixed, the drawers, a 柵's bars; where the 下地 behind it is.
    const auto choose = [&](const char* key, const QString& label, const std::string& now, const std::vector<std::pair<std::string, QString>>& items) {
      auto* box = new QComboBox;
      box->setObjectName(QStringLiteral("furnishing_") + QString::fromLatin1(key));
      for (const auto& [value, text] : items) box->addItem(text, QString::fromStdString(value));
      box->setCurrentIndex(std::max(0, box->findData(QString::fromStdString(now))));
      connect(box, qOverload<int>(&QComboBox::activated), this, [send, box, now, k = std::string(key)] {
        if (const std::string v = box->currentData().toString().toStdString(); v != now) send(k, v);
      });
      form_->addRow(label, box);
    };
    if (s.kind == "shelf" || (cabinet && s.tiers > 0)) choose("shelf_type", tr("棚板の可動・固定"), s.shelfType, {{"", tr("未入力")}, {"movable", tr("可動")}, {"fixed", tr("固定")}});
    if (cabinet) count("drawers", tr("引出しの段"), s.drawers);
    if (cabinet && s.drawers > 0 && s.doors > 0) choose("drawer_side", tr("引出しの側"), s.drawersLeft ? "left" : "right", {{"right", tr("右")}, {"left", tr("左")}});
    if (guard) count("bars", tr("縦格子の本数"), s.bars, 200);
    if (!guard)
      for (const auto& [key, label, value] : {std::tuple{"backing_width", tr("下地の範囲：幅"), s.backingWidth}, std::tuple{"backing_bottom", tr("下地の範囲：下端"), s.backingBottom},
                                              std::tuple{"backing_top", tr("下地の範囲：上端"), s.backingTop}}) {
        auto* edit = new QLineEdit(value < 0 ? QString() : QString::number(value, 'g', 8));
        edit->setObjectName(QStringLiteral("furnishing_") + QString::fromLatin1(key));
        edit->setPlaceholderText(tr("未入力"));
        edit->setToolTip(tr("後ろの合板・受け材を入れる範囲（mm）。幅の真ん中は造作の真ん中、下端・上端は床から。平面詳細図・展開図・天井伏図に印が出ます"));
        connect(edit, &QLineEdit::editingFinished, this, [send, edit, was = edit->text(), k = std::string(key)] {
          const QString now = edit->text().trimmed();
          if (now == was) return;
          bool okay = false;
          const double v = now.toDouble(&okay);
          if (now.isEmpty()) send(k, nullptr);
          else if (okay) send(k, v);
          else edit->setText(was);
        });
        form_->addRow(label, edit);
      }
    for (const auto& [key, label, value, hint] : std::vector<std::tuple<const char*, QString, std::string, QString>>{
             {"mark", tr("符号"), s.mark, tr("造1 …")},
             {"name", tr("図に書く名前"), s.name, QString::fromStdString(kind->label)},
             {"material", tr("材料"), s.material, tr("未入力")},
             {"finish", tr("仕上"), s.finish, tr("未入力")},
             {"hardware", tr("金物"), s.hardware, tr("未入力")},
             {"backing", tr("壁の下地の補強"), s.backing, f->needsBacking() ? tr("未入力（例：合板の厚さ）") : tr("ふつうは要らない種類")},
             {"note", tr("備考"), s.note, QString()}}) {
      auto* edit = new QLineEdit(QString::fromStdString(value));
      edit->setObjectName(QStringLiteral("furnishing_") + QString::fromLatin1(key));
      edit->setPlaceholderText(hint);
      connect(edit, &QLineEdit::editingFinished, this, [send, edit, k = std::string(key), was = value] {
        const std::string now = edit->text().trimmed().toStdString();
        if (now != was) send(k, now);
      });
      form_->addRow(label, edit);
    }
    auto* backing = new QCheckBox(tr("展開図に下地の印を付ける"));
    backing->setObjectName(QStringLiteral("furnishing_needs_backing"));
    backing->setChecked(f->needsBacking());
    connect(backing, &QCheckBox::toggled, this, [send](bool on) { send("needs_backing", on); });
    form_->addRow(QString(), backing);
    auto* refit = new QPushButton(tr("近くの壁に付け直す"));
    refit->setObjectName(QStringLiteral("furnishing_refit"));
    connect(refit, &QPushButton::clicked, this, [send] { send("refit", true); });
    form_->addRow(QString(), refit);
    QString about = f->roomName.empty() ? tr("室の外") : tr("室：%1").arg(QString::fromStdString(f->roomName));
    if (s.guide) about += tr("\n寸法は既定（目安）のままです");
    for (const std::string& p : f->problems) about += tr("\n要確認：%1").arg(QString::fromStdString(p));
    auto* label = new QLabel(about);
    label->setObjectName(QStringLiteral("furnishingAbout"));
    label->setWordWrap(true);
    form_->addRow(label);
  }
  // Lane mep1 段 2: a run of a pipe or a cable: its system, size, place and slope (the drain's: 「1/100」), what it joins.
  if (doc::isPipeRun(*o)) {
    for (const doc::PipeRun& r : doc::pipeRunsIn(document)) {
      if (r.id != id) continue;
      form_->addRow(new QLabel(tr("<b>配管・配線の経路：%1</b>").arg(QString::fromStdString(doc::runSystemLabel(r.system)).toHtmlEscaped())));
      auto* system = new QComboBox;
      system->setObjectName(QStringLiteral("pipeRunSystem"));
      for (const auto& [key, label] : doc::runSystems()) system->addItem(QString::fromStdString(label), QString::fromStdString(key));
      system->setCurrentIndex(std::max(0, system->findData(QString::fromStdString(r.system))));
      connect(system, qOverload<int>(&QComboBox::activated), this, [this, id, system] {
        emit pipeRunEdited(id, QString::fromStdString(nlohmann::json{{"system", system->currentData().toString().toStdString()}}.dump()));
      });
      form_->addRow(tr("系統"), system);
      for (const auto& [key, label, value, hint] : std::vector<std::tuple<const char*, QString, std::string, QString>>{
               {"size", tr("管径"), r.size, tr("例：75φ・20A")},
               {"place", tr("部位"), r.place, tr("例：床下・壁内・屋外埋設")},
               {"slope", tr("勾配"), r.slope, tr("排水は「1/100」の形（線の落差でも描ける）")},
               {"sleeve", tr("スリーブの径"), r.sleeve, tr("未入力（基礎を貫く所。例：150φ）")},  // lane elevparts1
               {"sleeve_bars", tr("スリーブの補強筋"), r.sleeveBars, tr("未入力（例：斜め 4-D13）")}}) {
        if (doc::isAirRun(r.system) && std::string(key) == "slope") continue;  // lane refcompare5
        if ((doc::isAirRun(r.system) || r.system == "power") && std::string(key).rfind("sleeve", 0) == 0) continue;
        auto* edit = new QLineEdit(QString::fromStdString(value));
        edit->setObjectName(QStringLiteral("pipeRun_") + QString::fromLatin1(key));
        edit->setPlaceholderText(hint);
        const std::string k = key, was = value;
        connect(edit, &QLineEdit::editingFinished, this, [this, id, edit, k, was] {
          const std::string now = edit->text().trimmed().toStdString();
          if (now != was) emit pipeRunEdited(id, QString::fromStdString(nlohmann::json{{k, now}}.dump()));
        });
        form_->addRow(label, edit);
      }
      auto* about = new QLabel(tr("長さ %1 m・落差 %2 mm%3").arg(r.length / 1000.0, 0, 'f', 2).arg(std::lround(r.drop))
                                   .arg(r.proposed ? tr("（アプリの案。直すとあなたの経路になります）") : QString()));
      if (const QString through = QString::fromStdString(doc::pipeSleeveWords(document, r.id)); !through.isEmpty())  // lane elevparts1
        about->setText(about->text() + QLatin1Char('\n') + through);
      about->setObjectName(QStringLiteral("pipeRunAbout"));
      about->setWordWrap(true);
      form_->addRow(about);
      if (!doc::isAirRun(r.system) && r.system != "power") {  // lane detailrest3: named; the way is the person's to change
        const auto clashes = doc::pipeClashes(document, id);
        QStringList lines;
        for (const doc::PipeClash& c : clashes)
          lines << QStringLiteral("・") + QString::fromStdString(c.name() + " " + doc::pipeClashWords(c)) + tr("：") + QString::fromStdString(c.decide);
        auto* hits = new QLabel(clashes.empty() ? tr("基礎の立上り・柱・梁・耐力壁に当たる所は見つかりません")
                                                : tr("要確認：構造に当たる所 %1 か所\n%2").arg(clashes.size()).arg(lines.join(QLatin1Char('\n'))));
        hits->setObjectName(QStringLiteral("pipeRunClashes"));
        hits->setWordWrap(true);
        hits->setToolTip(tr("道は自動では変えません。線の点を動かすと見直します。通してよいかは構造の設計者が決めます"));
        form_->addRow(hits);
      }
    }
  }
  if (o->kind() == doc::ObjectKind::Annotation && !device && !fixture) {
    // Dimensions: empty = measured value.
    const bool dimension = std::holds_alternative<doc::LinearDimension>(o->recipe.base);
    const auto* d = std::get_if<doc::LinearDimension>(&o->recipe.base);
    const auto* t = std::get_if<doc::TextNote>(&o->recipe.base);
    auto* text = new QLineEdit(QString::fromStdString(d ? d->text : t ? t->text : std::string()));
    if (dimension) {
      const auto label = doc::annotationLabel(o->recipe);
      text->setPlaceholderText(label ? tr("自動: %1").arg(QString::fromStdString(label->text)) : QString());
    }
    connect(text, &QLineEdit::editingFinished, this, [this, id, text] { emit annotationTextEdited(id, text->text()); });
    form_->addRow(roomMarker ? tr("室名（図面）") : tr("テキスト"), text);
  }

  auto addParameter = [&](QFormLayout* target, const doc::Parameter& p) {
    auto* spin = lengthSpin(p.value);
    if (!p.isLength) spin->setSuffix(QString());
    adjustForKey(spin, p.key);
    const std::string key = p.key;
    const double initial = p.value;
    connect(spin, &QDoubleSpinBox::editingFinished, this, [this, id, key, spin, initial] {
      if (std::abs(spin->value() - initial) > 1e-9) emit parameterEdited(id, key, spin->value());
    });
    target->addRow(parameterLabel(p), spin);
  };

  // Own dimensions are basic; dimensions of nested inputs (Boolean operands,
  // loft sections, ...) live in the details.
  std::vector<doc::Parameter> nested;
  for (const doc::Parameter& p : modeler.parameters(id)) {
    if (p.key.rfind("in", 0) == 0 || !partKind.empty()) {
      nested.push_back(p);
    } else {
      addParameter(form_, p);
    }
  }

  const doc::ComponentDefinition* def = nullptr;
  if (const auto* ref = std::get_if<doc::ComponentInstance>(&o->recipe.base)) {
    def = document.findDefinition(ref->definitionId);
  }
  if (def) {
    const std::string defId = def->id;
    const doc::ObjectId instanceId = o->id;
    const auto& ref = std::get<doc::ComponentInstance>(o->recipe.base);
    const int count = static_cast<int>(document.instanceCount(defId));
    form_->addRow(new QLabel(tr("<b>コンポーネント「%1」</b>（配置 %2 個）")
                                 .arg(QString::fromStdString(def->name).toHtmlEscaped())
                                 .arg(count)));
    // What a dimension edit reaches: every placement, or only this one.
    auto* scope = new QComboBox;
    scope->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);  // lane uilayout1: within the column
    scope->setMinimumContentsLength(8);
    scope->addItem(tr("すべての配置（%1 個）に反映").arg(count));
    scope->addItem(tr("この配置だけ変更"));
    scope->setCurrentIndex(placementOnly_ ? 1 : 0);
    const doc::Modeler* source = &modeler;
    const std::vector<doc::ObjectId> selected = selection;
    connect(scope, qOverload<int>(&QComboBox::currentIndexChanged), this, [this, source, selected](int index) {
      placementOnly_ = index == 1;
      QTimer::singleShot(0, this, [this, source, selected] { refresh(*source, selected); });
    });
    form_->addRow(tr("寸法の変更"), scope);
    int own = 0;
    for (const doc::Modeler::PlacementParameter& p : modeler.placementParameters(instanceId)) {
      own += p.own;
      const double shown = placementOnly_ ? p.parameter.value : p.shared;
      auto* spin = lengthSpin(shown);
      if (!p.parameter.isLength) spin->setSuffix(QString());
      adjustForKey(spin, p.parameter.key);
      const std::string key = p.parameter.key;
      const doc::ObjectId childId = p.object;
      const bool only = placementOnly_;
      connect(spin, &QDoubleSpinBox::editingFinished, this,
              [this, defId, instanceId, childId, key, spin, shown, only] {
                if (std::abs(spin->value() - shown) <= 1e-9) return;
                if (only) {
                  emit placementParameterEdited(instanceId, childId, key, spin->value());
                } else {
                  emit definitionParameterEdited(defId, childId, key, spin->value());
                }
              });
      QString label = QString::fromStdString(p.objectName) + QStringLiteral(": ") + parameterLabel(p.parameter);
      if (p.own) {
        // Marked in both modes: a shared edit does not reach this placement.
        label += tr(" ＊");
        spin->setToolTip(tr("この配置だけ %1（共通は %2）")
                             .arg(QString::number(p.parameter.value), QString::number(p.shared)));
      }
      form_->addRow(label, spin);
    }
    if (own > 0) {
      auto* note = new QLabel(tr("＊ この配置だけの寸法 %1 件（共通寸法を変えてもこの配置は変わりません）").arg(own));
      note->setWordWrap(true);
      showMeaning(note, Meaning::Guide, QStringLiteral("font-size: 9pt;"));
      form_->addRow(note);
    }
    if (ref.mirrored) form_->addRow(new QLabel(tr("この配置は鏡像です")));

    auto* actions = new QWidget;
    auto* h = new QHBoxLayout(actions);
    h->setContentsMargins(0, 0, 0, 0);
    auto addAction = [&](const QString& text, const QString& tip, const QString& action, bool enabled = true) {
      auto* b = new QToolButton;
      b->setText(text);
      b->setToolTip(tip);
      b->setEnabled(enabled);
      connect(b, &QToolButton::clicked, this, [this, instanceId, action] { emit placementAction(instanceId, action); });
      h->addWidget(b);
    };
    addAction(tr("独立"), tr("この配置だけ別のコンポーネントにする（ほかの %1 個はそのまま）").arg(count - 1),
              QStringLiteral("unique"), count > 1);
    addAction(tr("寸法を戻す"), tr("この配置だけの寸法をやめて共通寸法に戻す"), QStringLiteral("reset"), own > 0);
    addAction(tr("鏡像"), tr("赤軸方向に反転（その場で）"), QStringLiteral("mirror0"));
    addAction(tr("軸…"), tr("原点と赤軸の向きを決め直す（どの配置も動きません）"), QStringLiteral("axes"));
    h->addStretch();
    form_->addRow(actions);
  }

  // Openings cut into this object (walls): width x height, editable.
  if (const auto openings = modeler.openings(id); openings && !openings->empty()) {
    // Their marks as the schedule has them (docs/104, docs/109): one's own, or worked out.
    std::map<std::string, const doc::OpeningRow*> marks;
    const doc::OpeningSchedule schedule = doc::openingSchedule(modeler.document());
    for (const doc::OpeningRow& r : schedule.rows)
      if (r.host == id) marks[r.openingId] = &r;
    inSection("opening");
    QLabel* hint = nullptr;  // under the opening's rows
    if (const std::size_t focusOpening = focusOpening_; focusOpening > 0) {
      // One opening picked by a face of its hole: it alone (docs/110), by its mark too (lane guifix4).
      std::string focusMark;
      for (const auto& [openingId, r] : marks)
        if (r->index == focusOpening) focusMark = r->mark;
      auto* heading = new QLabel(tr("<b>%1 を選んでいます</b>").arg(openingLabel(focusOpening, focusMark)));
      heading->setObjectName(QStringLiteral("openingFocus"));
      form_->addRow(heading);
      hint = new QLabel(tr("Delete でふさぐ。移動ツールで穴をつかむと動かせます（Ctrl でコピー）。壁全体はトリプルクリックで選べます"));
      hint->setWordWrap(true);
    } else {
      form_->addRow(new QLabel(tr("<b>開口</b>")));
    }
    nlohmann::json fittings = nlohmann::json::object();
    if (const doc::Object* host = modeler.document().find(id)) {
      if (const auto it = host->attributes.find("opening_fittings"); it != host->attributes.end()) {
        fittings = nlohmann::json::parse(it->second, nullptr, false);
        if (!fittings.is_object()) fittings = nlohmann::json::object();
      }
    }
    // Door / window kinds, shown in the plan (cut) and on plan drawings. 内 = into the room the door is for
    // (lane housefix2); left / right as seen from the side it opens to.
    std::vector<std::pair<QString, std::string>> kinds;
    for (const auto& c : draw::fittingChoices()) kinds.emplace_back(QString::fromStdString(c.label), c.fitting);
    for (const doc::Modeler::OpeningInfo& op : *openings) {
      if (focusOpening_ > 0 && op.index != focusOpening_) continue;
      auto* row = new QWidget;
      auto* h = new QHBoxLayout(row);
      h->setContentsMargins(0, 0, 0, 0);
      auto* w = lengthSpin(op.width);
      auto* ht = lengthSpin(op.height);
      w->setRange(1, 1e9);
      ht->setRange(1, 1e9);
      w->setPrefix(tr("幅 "));
      ht->setPrefix(tr("高さ "));
      // Lane persona1b (G-20): named, as the other fields of the opening (the AI and the tests find them by name).
      w->setObjectName(QStringLiteral("openingWidth%1").arg(op.index));
      ht->setObjectName(QStringLiteral("openingHeight%1").arg(op.index));
      h->addWidget(w);
      h->addWidget(ht);
      const int index = static_cast<int>(op.index);
      const double w0 = op.width, h0 = op.height;
      auto commit = [this, id, index, w, ht, w0, h0] {
        if (std::abs(w->value() - w0) > 1e-9 || std::abs(ht->value() - h0) > 1e-9) {
          emit openingSizeEdited(id, index, w->value(), ht->value());
        }
      };
      connect(w, &QDoubleSpinBox::editingFinished, this, commit);
      connect(ht, &QDoubleSpinBox::editingFinished, this, commit);
      // docs/188 (as the owner's SketchUp extension has it): the kind, then the way it opens (only
      // those the kind has), or the way chosen in plan with the door swing tool.
      auto* kind = new QComboBox;
      kind->setObjectName(QStringLiteral("openingFitting%1").arg(index));
      kind->setToolTip(tr("建具の形式。平面（切断）と平面図に記号を描きます。開き方は右の欄か「平面で」"));
      const nlohmann::json current = fittings.contains(op.id) ? fittings.at(op.id) : nlohmann::json{{"type", "none"}};
      const std::string currentKind = current.value("type", std::string("none"));
      for (const auto& c : draw::fittingKinds()) {
        kind->addItem(QString::fromStdString(c.label), QString::fromStdString(c.fitting));
        if (nlohmann::json::parse(c.fitting).value("type", std::string()) == currentKind) kind->setCurrentIndex(kind->count() - 1);
      }
      // Another kind keeps the sizes given and the way it opened, where it has one.
      connect(kind, &QComboBox::activated, this, [this, id, index, kind, current] {
        nlohmann::json next = nlohmann::json::parse(kind->currentData().toString().toStdString());
        if (next.value("type", std::string("none")) != "none")
          for (const char* key : {"frame", "leaf", "glass", "sash", "frame_depth", "reveal", "frame_material", "undercut", "threshold", "threshold_height", "threshold_width", "casing",
                                  "casing_width", "casing_thickness", "hinge", "swing", "slide", "fold", "child", "pivot", "transom", "hung"})
            if (current.contains(key)) next[key] = current.at(key);
        if (next.value("type", std::string()) == "folding" && !next.contains("fold") && current.contains("hinge"))
          next["fold"] = current.at("hinge");
        const auto valid = draw::normalizeFitting(next.dump());
        if (!valid) {  // a way this kind does not have: its first
          for (const char* key : {"hinge", "swing", "slide", "fold", "child", "pivot", "transom", "hung", "undercut", "threshold", "threshold_height", "threshold_width"}) next.erase(key);
        }
        // Another kind by hand: no longer its fitting type (docs/171).
        emit openingFittingEdited(id, index, QString::fromStdString(next.dump()));
      });
      h->addWidget(kind, 1);
      const auto ways = draw::fittingWays(currentKind);
      if (!ways.empty()) {
        auto* way = new QComboBox;
        way->setObjectName(QStringLiteral("openingWay%1").arg(index));
        const bool atFace = doc::OpeningSwing(modeler.document()).roomAtFace(id, op.id);  // lane housefix2: as the 建具表
        way->setToolTip(tr("開き方。内開き・外開きは、その戸を使う室から見て（外壁の戸は屋内から）。左右は開く側から見て（引戸は開口をあけた面の側から見て）。"
                           "迷ったら「平面で」：扉の横にマウスを乗せると、その開き方を描きます"));
        for (const auto& c : ways) {
          way->addItem(QString::fromStdString(doc::swingWords(c.label, atFace)), QString::fromStdString(c.fitting));
          bool same = true;
          const nlohmann::json keys = nlohmann::json::parse(c.fitting);  // kept: a loop over a temporary's items would dangle
          for (const auto& [key, value] : keys.items())
            same = same && current.contains(key) && current.at(key) == value;
          if (same) way->setCurrentIndex(way->count() - 1);
        }
        connect(way, &QComboBox::activated, this, [this, id, index, way, current] {
          nlohmann::json next = current;
          const nlohmann::json chosen = nlohmann::json::parse(way->currentData().toString().toStdString());
          for (const auto& [key, value] : chosen.items()) next[key] = value;
          emit openingFittingEdited(id, index, QString::fromStdString(next.dump()));
        });
        h->addWidget(way, 1);
        auto* pick = new QToolButton;
        pick->setObjectName(QStringLiteral("openingWayInPlan%1").arg(index));
        pick->setText(tr("平面で"));
        pick->setToolTip(tr("開き勝手の道具：扉の横で、開く側・吊元にしたい半分にマウスを乗せると、その開き方を描きます。クリックで決めます"));
        connect(pick, &QToolButton::clicked, this, [this] { emit doorSwingRequested(); });
        h->addWidget(pick);
      }
      // Lane smallfix8 (docs/444): an opening left without a fitting: "建具なし" decided (a passage without a door), so the
      // permit stage 3 does not ask about it again. Only while it has no fitting.
      if (currentKind == "none") {
        const auto decided = marks.find(op.id);
        // Lane detailrest2: cut for a stair to go through: said so (it has no mark and no line in the 建具表), nothing to decide.
        if (decided != marks.end() && decided->second->forStair) {
          auto* stair = new QLabel(tr("階段が通る所"));
          stair->setObjectName(QStringLiteral("openingForStair%1").arg(index));
          stair->setToolTip(tr("階段の踊り場や段が通るためにあけた所です。建具表と図の記号には出しません。建具を選ぶか符号を入れると、ふつうの開口になります"));
          h->addWidget(stair);
        }
        auto* bare = new QCheckBox(tr("建具なし"));
        bare->setObjectName(QStringLiteral("openingNoFitting%1").arg(index));
        bare->setChecked(decided != marks.end() && decided->second->noFitting);
        bare->setEnabled(!o->locked);
        bare->setToolTip(tr("戸の無い通路など、建具を付けないと決めた開口に印を付けます。申請図の工程 3「開口」の要確認から外れます。"
                            "建具を選ぶと印は外れます"));
        connect(bare, &QCheckBox::clicked, this, [this, id, index](bool on) { emit openingNoFittingEdited(id, index, on); });
        h->addWidget(bare);
        if (decided != marks.end() && decided->second->forStair) bare->hide();
      }
      row->setObjectName(QStringLiteral("opening%1").arg(index));
      // Its fitting's sizes (docs/157): the frame's face, a door leaf, the glass (3D and elevations).
      // Lane slopewin1 (docs/lanes/slopewin1.md): the height at each end (a top edge along the roof, a triangle): shown for the
      // opening taken alone, and wherever the two differ.
      QWidget* topRow = nullptr;
      if (std::abs(op.normal.Z()) < 1e-6 && (focusOpening_ > 0 || op.shape().raked())) {
        topRow = new QWidget;
        auto* th = new QHBoxLayout(topRow);
        th->setContentsMargins(0, 0, 0, 0);
        const double l0 = op.shape().leftHeight(), r0 = op.shape().rightHeight();
        auto* l = lengthSpin(l0);
        auto* r = lengthSpin(r0);
        for (auto* spin : {l, r}) {
          spin->setRange(0, 1e9);
          spin->setEnabled(!o->locked);
          spin->setToolTip(tr("開口の下端から上の辺までの高さ（開口を切った面から見た左・右）。違う値で上の辺が傾き、片側 0 で三角になります。"
                              "3D・立面では、選んだ開口の上の角の緑のつまみを上下にドラッグしても変えられます"));
          th->addWidget(spin);
        }
        l->setValue(l0), r->setValue(r0);
        l->setPrefix(tr("左の高さ "));
        r->setPrefix(tr("右の高さ "));
        l->setObjectName(QStringLiteral("openingTopLeft%1").arg(index));
        r->setObjectName(QStringLiteral("openingTopRight%1").arg(index));
        const auto edited = [this, id, index, l, r, l0, r0] {
          if (std::abs(l->value() - l0) > 1e-9 || std::abs(r->value() - r0) > 1e-9) emit openingTopEdited(id, index, l->value(), r->value());
        };
        connect(l, &QDoubleSpinBox::editingFinished, this, edited);
        connect(r, &QDoubleSpinBox::editingFinished, this, edited);
        auto* along = new QToolButton;
        along->setObjectName(QStringLiteral("openingTopUnder%1").arg(index));
        along->setText(tr("なり..."));
        along->setEnabled(!o->locked);
        along->setPopupMode(QToolButton::InstantPopup);
        along->setToolTip(tr("上の辺を、上にある屋根・勾配天井と平行にします（高い側は今の高さのまま）。後で屋根を変えても付いては動きません"));
        auto* menu = new QMenu(along);
        connect(menu->addAction(tr("屋根なり")), &QAction::triggered, this, [this, id, index] { emit openingTopUnderRequested(id, index, QStringLiteral("roof")); });
        connect(menu->addAction(tr("勾配天井なり")), &QAction::triggered, this, [this, id, index] { emit openingTopUnderRequested(id, index, QStringLiteral("ceiling")); });
        const double high = op.height;
        auto* level = menu->addAction(tr("水平にもどす"));
        level->setEnabled(op.shape().raked());
        connect(level, &QAction::triggered, this, [this, id, index, high] { emit openingTopEdited(id, index, high, high); });
        along->setMenu(menu);
        th->addWidget(along);
      }
      auto* sizesRow = new QWidget;
      auto* sh = new QHBoxLayout(sizesRow);
      sh->setContentsMargins(0, 0, 0, 0);
      const bool fitted = current.value("type", std::string("none")) != "none";
      auto sizeSpin = [&](const char* key, double fallback, double low, double high, const QString& prefix, const QString& tip) {
        auto* spin = lengthSpin(current.value(key, fallback));
        spin->setRange(low, high);
        spin->setValue(current.value(key, fallback));
        spin->setPrefix(prefix);
        spin->setObjectName(QStringLiteral("opening_%1_%2").arg(QLatin1String(key)).arg(index));
        spin->setToolTip(tip);
        spin->setEnabled(fitted);
        const double before = spin->value();
        const QString k = QLatin1String(key);
        connect(spin, &QDoubleSpinBox::editingFinished, this, [this, id, index, spin, k, before, current] {
          if (std::abs(spin->value() - before) < 1e-9) return;
          nlohmann::json next = current;
          next[k.toStdString()] = spin->value();
          next.erase("type_name");  // a size by hand: no longer its fitting type (docs/171)
          emit openingFittingEdited(id, index, QString::fromStdString(next.dump()));
        });
        sh->addWidget(spin);
      };
      sizeSpin("frame", 30, 10, 200, tr("枠 "), tr("枠の見付（開口の内側に出る幅）。3D・立面の建具の形"));
      sizeSpin("leaf", 40, 10, 100, tr("扉 "), tr("扉の板の厚さ（下端が床の建具）"));
      sizeSpin("glass", 6, 3, 30, tr("ガラス "), tr("ガラスの厚さ（窓）"));
      // Lane frameinputs (例題I 抜-5): a door's 欄間 (transom), the fixed glass over its leaves; 0 = none.
      {
        const std::string kindNow = current.value("type", std::string("none"));
        if (kindNow != "none" && kindNow != "window" && kindNow != "projected")
          sizeSpin("transom", 0, 0, 1500, tr("欄間 "), tr("扉の上の欄間（はめ殺しのガラス）の高さ。開口の上端から測ります。0 で欄間なし。"
                                                         "建具表の種類に「欄間付き」と出ます"));
      }
      sizesRow->setObjectName(QStringLiteral("openingSizes%1").arg(index));
      // Lane detailrest2: the frame's depth and its ちり, for the construction set's details: 「未入力」 until a person gives them (0 is
      // a ちり: flush with the finish).
      const auto rowOf = [&](const char* name) {
        auto* made = new QWidget;
        made->setObjectName(QString::fromLatin1(name) + QString::number(index));
        auto* line = new QHBoxLayout(made);
        line->setContentsMargins(0, 0, 0, 0);
        return made;
      };
      // Every change of a fitting by hand takes it off its registered type.
      const auto sendFitting = [this, id, index](nlohmann::json next) {
        next.erase("type_name");
        emit openingFittingEdited(id, index, QString::fromStdString(next.dump()));
      };
      auto* frameRow = rowOf("openingFrameSizes");
      using OpenSize = std::tuple<const char*, double, double, double, QString, QString>;
      const auto openSizes = [&](QWidget* into, bool enabled, const std::vector<OpenSize>& sizes) {
      for (const auto& [key, open, low, high, prefix, tip] : sizes) {
        auto* spin = lengthSpin(open);
        spin->setRange(open, high);
        spin->setDecimals(1);
        spin->setSpecialValueText(prefix + tr("未入力"));
        spin->setValue(current.value(key, open));
        spin->setPrefix(prefix);
        spin->setObjectName(QStringLiteral("opening_%1_%2").arg(QLatin1String(key)).arg(index));
        spin->setToolTip(tip);
        spin->setEnabled(enabled);
        connect(spin, &QDoubleSpinBox::editingFinished, this, [spin, sendFitting, k = std::string(key), least = low, before = spin->value(), current] {
          if (std::abs(spin->value() - before) < 1e-9) return;
          nlohmann::json next = current;
          if (spin->value() < least) next.erase(k);
          else next[k] = spin->value();
          sendFitting(next);
        });
        into->layout()->addWidget(spin);
      }
      };
      openSizes(frameRow, fitted, {
               {"frame_depth", 9, 10, 500, tr("見込み "), tr("枠の見込み（壁の厚さの向きの奥行き）。入れると 3D・断面・部分詳細図の枠がこの奥行きになります。いちばん下まで下げると未入力")},
               {"reveal", -1, 0, 100, tr("ちり "), tr("ちり（室内の仕上げの面から枠が出る長さ。0 は面一）。部分詳細図に出ます。いちばん下まで下げると未入力")}});
      auto* materialRow = rowOf("openingFrameMaterial");
      // Lane detailrest3: 枠の材, the gap under the leaf, the 敷居・沓摺, the ケーシング: for the 部分詳細図 and the construction set's
      // 建具表. A size of the last two only where there is one.
      {
        auto* material = new QLineEdit(QString::fromStdString(current.value("frame_material", std::string())));
        material->setObjectName(QStringLiteral("opening_frame_material_%1").arg(index));
        material->setPlaceholderText(tr("未入力"));
        material->setToolTip(tr("枠の材（例：スプルス 塗装）。部分詳細図と実施図の建具表に出ます。空にすると未入力"));
        material->setEnabled(fitted);
        connect(material, &QLineEdit::editingFinished, this, [material, sendFitting, current] {
          const std::string now = material->text().trimmed().toStdString();
          if (now == current.value("frame_material", std::string())) return;
          nlohmann::json next = current;
          if (now.empty()) next.erase("frame_material");
          else next["frame_material"] = now;
          sendFitting(next);
        });
        // Lane guide2: a line of its own: beside the two sizes it was 34 px wide and showed one letter of what was written.
        materialRow->layout()->addWidget(new QLabel(tr("枠の材")));
        materialRow->layout()->addWidget(material);
      }
      const bool doorKind = fitted && currentKind != "window" && currentKind != "projected";
      const auto choice = [&](QWidget* into, const char* key, const std::vector<std::pair<QString, const char*>>& items, const std::vector<std::string>& sizes, const QString& tip) {
        auto* box = new QComboBox;
        box->setObjectName(QStringLiteral("opening_%1_%2").arg(QLatin1String(key)).arg(index));
        for (const auto& [label, value] : items) box->addItem(label, QString::fromLatin1(value));
        box->setCurrentIndex(std::max(0, box->findData(QString::fromStdString(current.value(key, std::string())))));
        box->setToolTip(tip);
        box->setEnabled(fitted);
        connect(box, &QComboBox::activated, this, [box, sendFitting, k = std::string(key), sizes, current] {
          const std::string now = box->currentData().toString().toStdString();
          if (now == current.value(k, std::string())) return;
          nlohmann::json next = current;
          if (now.empty()) next.erase(k);
          else next[k] = now;
          if (now.empty() || now == "none")
            for (const std::string& s : sizes) next.erase(s);
          sendFitting(next);
        });
        into->layout()->addWidget(box);
        const std::string has = current.value(key, std::string());
        return fitted && !has.empty() && has != "none";
      };
      auto* thresholdRow = rowOf("openingThreshold");
      {
        openSizes(thresholdRow, doorKind, {{"undercut", -1, 0, 100, tr("戸の下 "), tr("戸の下のすき間（床、または敷居・沓摺の上から戸の下の縁まで）。3D・断面・部分詳細図の戸がこの分だけ上がります。いちばん下まで下げると未入力")}});
        const bool there = choice(thresholdRow, "threshold", {{tr("敷居・沓摺 未入力"), ""}, {tr("敷居・沓摺 なし"), "none"}, {tr("敷居"), "shikii"}, {tr("沓摺"), "kutsuzuri"}},
                                  {"threshold_height", "threshold_width"}, tr("戸の下の床にある敷居・沓摺（くつずり）。無いと決めた時は「なし」"));
        openSizes(thresholdRow, there, {{"threshold_height", -1, 0, 200, tr("高さ "), tr("敷居・沓摺が床から出る高さ（0 は床と同じ高さ）。見込みと両方入れると描きます")},
                                        {"threshold_width", 9, 10, 500, tr("見込み "), tr("敷居・沓摺の、壁の厚さの向きの幅")}});
        if (!doorKind) thresholdRow->hide();
      }
      auto* casingRow = rowOf("openingCasing");
      {
        const bool there = choice(casingRow, "casing", {{tr("ケーシング 未入力"), ""}, {tr("ケーシング なし"), "none"}, {tr("ケーシング あり"), "yes"}},
                                  {"casing_width", "casing_thickness"}, tr("枠のまわりの壁に付ける見切りの板（ケーシング）。内壁は両面、外壁は室内側に描きます"));
        openSizes(casingRow, there, {{"casing_width", 9, 10, 300, tr("見付 "), tr("ケーシングの正面から見た幅。厚さと両方入れると描きます")},
                                     {"casing_thickness", 2, 3, 60, tr("厚さ "), tr("ケーシングが壁の面から出る厚さ")}});
      }
      // Its fitting type (docs/171): one registered by name, or this one registered.
      auto* typeRow = new QWidget;
      auto* typeLine = new QHBoxLayout(typeRow);
      typeLine->setContentsMargins(0, 0, 0, 0);
      auto* fittingType = new QComboBox;
      fittingType->setObjectName(QStringLiteral("openingFittingType%1").arg(index));
      fittingType->addItem(tr("型なし"), QString());
      const std::string currentType = current.value("type_name", std::string());
      for (const auto& [name, unused] : modeler.fittingTypes()) {
        fittingType->addItem(QString::fromStdString(name), QString::fromStdString(name));
        if (name == currentType) fittingType->setCurrentIndex(fittingType->count() - 1);
      }
      fittingType->setToolTip(tr("登録した建具の型。選ぶと、その型の種類と寸法になります。カタログの製品の型なら、開口の幅・高さと製品（品番・性能）もそろいます。"
                                 "吊元・開き勝手は、この開口のまま。"
                                 "型を登録し直すと、その型の建具が全部の壁で直ります。種類や寸法を手で変えると、型から外れます"));
      fittingType->setEnabled(!o->locked && !modeler.fittingTypes().empty());
      // Lane comparefix1: the type it has, chosen again, gives its size back to an opening resized by hand.
      bool resized = false;
      if (const auto size = currentType.empty() ? std::nullopt : modeler.fittingOpeningSize(currentType))
        if (const auto list = modeler.openings(id))
          for (const auto& other : *list)
            if (static_cast<int>(other.index) == index)
              resized = std::abs(other.width - size->width) > 0.5 || std::abs(other.height - size->height) > 0.5;
      connect(fittingType, &QComboBox::activated, this, [this, id, index, fittingType, current, currentType, resized] {
        const std::string chosen = fittingType->currentData().toString().toStdString();
        if (chosen == currentType && !resized) return;
        nlohmann::json next;
        if (chosen.empty()) {
          next = current;
          next.erase("type_name");
        } else {
          next = {{"type_name", chosen}};
          for (const char* hand : {"hinge", "swing", "slide", "fold", "cover_side"})
            if (current.contains(hand)) next[hand] = current.at(hand);
        }
        emit openingFittingEdited(id, index, QString::fromStdString(next.dump()));
      });
      auto* registerType = new QPushButton(tr("型として登録"));
      registerType->setObjectName(QStringLiteral("openingRegisterFittingType%1").arg(index));
      registerType->setToolTip(tr("この建具の種類と寸法、および開口の幅・高さ・腰高を型として登録します（同じ名前なら上書き）"));
      registerType->setEnabled(!o->locked && fitted);
      connect(registerType, &QPushButton::clicked, this, [this, id, index, current] {
        emit fittingTypeRegistered(id, index, QString::fromStdString(current.dump()));
      });
      typeLine->addWidget(new QLabel(tr("型")));
      typeLine->addWidget(fittingType, 1);
      typeLine->addWidget(registerType);
      auto* dropType = new QPushButton(tr("登録を外す"));  // lane mcpaudit2 (remove_fitting_type)
      dropType->setObjectName(QStringLiteral("openingRemoveFittingType%1").arg(index));
      dropType->setToolTip(tr("この型の登録を消します。この型で入れた建具は、種類も寸法もそのまま残ります"));
      dropType->setEnabled(!currentType.empty() && modeler.fittingTypes().count(currentType) > 0);
      connect(dropType, &QPushButton::clicked, this, [this, currentType] { emit fittingTypeRemoved(QString::fromStdString(currentType)); });
      typeLine->addWidget(dropType);
      typeRow->setObjectName(QStringLiteral("openingTypeRow%1").arg(index));
      // Where it sits in the wall, and removing it. The opening keeps its fitting when it moves,
      // and the other openings keep theirs when it is removed (they are kept by id, not number).
      auto* place = new QWidget;
      auto* ph = new QHBoxLayout(place);
      ph->setContentsMargins(0, 0, 0, 0);
      auto* offset = lengthSpin(op.offset);
      auto* sill = lengthSpin(op.sill);
      offset->setRange(0, 1e9);
      sill->setRange(0, 1e9);
      offset->setObjectName(QStringLiteral("openingOffset%1").arg(index));
      sill->setObjectName(QStringLiteral("openingSill%1").arg(index));
      offset->setToolTip(tr("壁の左端から開口の左の縁まで（開口をあけた面の側から見て）"));
      sill->setToolTip(tr("壁の下端から開口の下の縁まで（腰高）"));
      sill->setPrefix(tr("腰高 "));
      offset->setPrefix(tr("左端から "));
      ph->addWidget(sill);
      ph->addWidget(offset);
      const double o0 = op.offset, s0 = op.sill;
      auto moved = [this, id, index, offset, sill, o0, s0] {
        if (std::abs(offset->value() - o0) > 1e-9 || std::abs(sill->value() - s0) > 1e-9)
          emit openingPlaced(id, index, offset->value(), sill->value());
      };
      connect(offset, &QDoubleSpinBox::editingFinished, this, moved);
      connect(sill, &QDoubleSpinBox::editingFinished, this, moved);
      auto* remove = new QToolButton;
      remove->setObjectName(QStringLiteral("openingRemove%1").arg(index));
      remove->setText(tr("削除"));
      remove->setToolTip(tr("この開口をふさぎます。ほかの開口の建具・寸法は変わりません"));
      connect(remove, &QToolButton::clicked, this, [this, id, index] { emit openingRemoved(id, index); });
      ph->addWidget(remove);
      place->setObjectName(QStringLiteral("openingPlace%1").arg(index));
      // Lane persona1b (G-12): where it sits set out from a grid line, as on the drawings (「通り芯 Y4 から中心まで」): the
      // left end above is the wall's with its finish, which no drawing gives. Shown when a grid line crosses the wall.
      QWidget* fromGrid = nullptr;
      if (const auto lines = doc::openingGridDistances(modeler.document(), id, op.center, op.normal, op.bottom, op.height, op.offset);
          !lines.empty()) {
        fromGrid = new QWidget;
        fromGrid->setObjectName(QStringLiteral("openingFromGrid%1").arg(index));
        auto* gh = new QHBoxLayout(fromGrid);
        gh->setContentsMargins(0, 0, 0, 0);
        auto* line = new QComboBox;
        line->setObjectName(QStringLiteral("openingGridLine%1").arg(index));
        for (const auto& l : lines) line->addItem(tr("通り芯 %1").arg(QString::fromStdString(l.line)));
        line->setToolTip(tr("この壁を横切る通り芯（近い順）"));
        auto* distance = lengthSpin(lines.front().fromLine);
        distance->setObjectName(QStringLiteral("openingGridDistance%1").arg(index));
        distance->setPrefix(tr("から中心まで "));
        distance->setToolTip(tr("選んだ通り芯から開口の中心まで。＋は開口をあけた面の側から見て右、－は左。"
                                "幅を変えても中心はここのまま。上の「左端から」は壁の仕上げの端からです"));
        distance->setEnabled(!o->locked);
        line->setEnabled(!o->locked);
        gh->addWidget(line);
        gh->addWidget(distance, 1);
        connect(line, &QComboBox::currentIndexChanged, this, [distance, lines](int i) {
          if (i < 0 || i >= static_cast<int>(lines.size())) return;
          const QSignalBlocker quiet(distance);
          distance->setValue(lines[static_cast<std::size_t>(i)].fromLine);
        });
        connect(distance, &QDoubleSpinBox::editingFinished, this, [this, id, index, line, distance, lines, sill] {
          const int i = line->currentIndex();
          if (i < 0 || i >= static_cast<int>(lines.size())) return;
          const auto& l = lines[static_cast<std::size_t>(i)];
          if (std::abs(distance->value() - l.fromLine) < 1e-6) return;
          emit openingPlaced(id, index, l.offsetFor(distance->value()), sill->value());
        });
      }
      // Its mark and product number (docs/109): typed in, they stay whatever else changes;
      // left empty, the mark is worked out from kind and size (shown greyed).
      auto* tag = new QWidget;
      auto* th = new QHBoxLayout(tag);
      th->setContentsMargins(0, 0, 0, 0);
      const auto found = marks.find(op.id);
      const doc::OpeningRow* scheduled = found != marks.end() ? found->second : nullptr;
      const QString own = scheduled && scheduled->ownMark ? QString::fromStdString(scheduled->mark) : QString();
      const QString product = scheduled ? QString::fromStdString(scheduled->product) : QString();
      auto* markEdit = new QLineEdit(own);
      markEdit->setObjectName(QStringLiteral("openingMark%1").arg(index));
      markEdit->setPlaceholderText(scheduled && !scheduled->ownMark ? tr("符号 %1（自動）").arg(QString::fromStdString(scheduled->mark))
                                                                     : tr("符号"));
      markEdit->setToolTip(tr("建具表と平面の札に出る符号。入れると、開口を足したり大きさを変えたりしても変わりません。"
                              "空にすると、種類・建具・大きさから自動で付けます"));
      markEdit->setMaxLength(40);
      auto* productEdit = new QLineEdit(product);
      productEdit->setObjectName(QStringLiteral("openingProduct%1").arg(index));
      productEdit->setPlaceholderText(tr("品番"));
      productEdit->setToolTip(tr("建具表と CSV の「品番」の列に出ます"));
      productEdit->setMaxLength(120);
      markEdit->setEnabled(!modeler.document().find(id) || !modeler.document().find(id)->locked);
      productEdit->setEnabled(markEdit->isEnabled());
      th->addWidget(markEdit, 1);
      th->addWidget(productEdit, 2);
      auto named = [this, id, index, markEdit, productEdit, own, product] {
        const QString m = markEdit->text().trimmed(), p = productEdit->text().trimmed();
        if (m != own || p != product) emit openingMarkEdited(id, index, m, p);
      };
      connect(markEdit, &QLineEdit::editingFinished, this, named);
      connect(productEdit, &QLineEdit::editingFinished, this, named);
      tag->setObjectName(QStringLiteral("openingTag%1").arg(index));
      // docs/204: what a person worked out for daylight and ventilation (docs/203).
      auto* light = new QWidget;
      auto* lh = new QHBoxLayout(light);
      lh->setContentsMargins(0, 0, 0, 0);
      const double f0 = scheduled ? scheduled->daylightFactor : -1.0, v0 = scheduled ? scheduled->ventilationM2 : -1.0;
      const QString b0 = scheduled ? QString::fromStdString(scheduled->daylightBasis) : QString();
      auto* factor = new NumberSpinBox(NumberSpinBox::Kind::Plain);
      factor->setObjectName(QStringLiteral("openingDaylightFactor%1").arg(index));
      factor->setRange(-0.01, 3.0);
      factor->setDecimals(2);
      factor->setSingleStep(0.1);
      factor->setSpecialValueText(tr("係数 未入力"));
      factor->setPrefix(tr("採光係数 "));
      factor->setValue(f0 >= 0 ? f0 : -0.01);
      factor->setToolTip(tr("採光補正係数（施行令 第 20 条、0〜3.0）。隣地境界線などまでの距離から求めた値を入れます。"
                            "一番下（未入力）で消します"));
      auto* basis = new QLineEdit(b0);
      basis->setObjectName(QStringLiteral("openingDaylightBasis%1").arg(index));
      basis->setPlaceholderText(tr("係数の根拠"));
      basis->setMaxLength(100);
      auto* ventArea = new NumberSpinBox(NumberSpinBox::Kind::Plain);
      ventArea->setObjectName(QStringLiteral("openingVentilation%1").arg(index));
      ventArea->setRange(-0.01, 100.0);
      ventArea->setDecimals(2);
      ventArea->setSingleStep(0.1);
      ventArea->setSpecialValueText(tr("換気 未入力"));
      ventArea->setPrefix(tr("換気 "));
      ventArea->setSuffix(QStringLiteral(" ㎡"));
      ventArea->setValue(v0 >= 0 ? v0 : -0.01);
      ventArea->setToolTip(tr("換気に有効な面積（建築基準法 第 28 条 2 項）。開けられる部分の面積（引違いなら片側分など）を入れます"));
      for (QWidget* w : {static_cast<QWidget*>(factor), static_cast<QWidget*>(basis), static_cast<QWidget*>(ventArea)})
        w->setEnabled(markEdit->isEnabled());
      lh->addWidget(factor, 1);
      lh->addWidget(basis, 2);
      lh->addWidget(ventArea, 1);
      // Lane reviewfix1: a door has panels and a frame: its glass is what lets the daylight in.
      if (scheduled && scheduled->kind == "door" && !scheduled->inner) {
        const double g0 = scheduled->glassM2;
        auto* glass = new NumberSpinBox(NumberSpinBox::Kind::Plain);
        glass->setObjectName(QStringLiteral("openingGlass%1").arg(index));
        glass->setRange(-0.01, scheduled->clearShape().area() / 1e6);
        glass->setDecimals(2);
        glass->setSingleStep(0.1);
        glass->setSpecialValueText(tr("ガラス 未入力"));
        glass->setPrefix(tr("ガラス "));
        glass->setSuffix(QStringLiteral(" ㎡"));
        glass->setValue(g0 >= 0 ? g0 : -0.01);
        glass->setEnabled(markEdit->isEnabled());
        glass->setToolTip(tr("扉のガラスの部分の面積。入れると、採光はこの面積で数えます（未入力は戸の全面）。一番下（未入力）で消します"));
        connect(glass, &QDoubleSpinBox::editingFinished, this, [this, id, index, glass, g0] {
          const double g = glass->value() < 0 ? -1.0 : glass->value();
          if ((g < 0) != (g0 < 0) || (g >= 0 && std::abs(g - g0) > 0.0051)) emit openingGlassEdited(id, index, g);
        });
        lh->addWidget(glass, 1);
      }
      // docs/213: a veranda 90 cm wide or more outside it (令 20 条 2 項: the worked-out factor x 0.7).
      auto* veranda = new QCheckBox(tr("縁側"));
      veranda->setObjectName(QStringLiteral("openingVeranda%1").arg(index));
      veranda->setChecked(scheduled && scheduled->veranda);
      veranda->setEnabled(markEdit->isEnabled());
      veranda->setToolTip(tr("外側に幅 90 cm 以上の縁側（ぬれ縁を除く）があります。モデルから求める採光補正係数に ×0.7 をかけます"
                             "（施行令 第 20 条 2 項）"));
      connect(veranda, &QCheckBox::clicked, this, [this, id, index](bool on) { emit openingVerandaEdited(id, index, on); });
      lh->addWidget(veranda);
      // docs/lanes/sash.md: a product from the sash catalog (size, fitting, 品番, performance, 防火設備, ventilation at once).
      {
        QString label = tr("サッシ...");
        QString tip = tr("カタログ（LIXIL 木造用サッシ）から製品を選びます。開口の大きさ・建具・品番・性能・防火設備・換気がまとめて入ります");
        for (const auto& s : doc::openingSashes(modeler.document(), id))
          if (static_cast<int>(s.index) == index) {
            label = tr("サッシ ✓");
            tip = tr("カタログの製品：%1（選び直す・外す）").arg(QString::fromStdString(s.label));
          }
        auto* sash = new QPushButton(label);
        sash->setObjectName(QStringLiteral("openingSash%1").arg(index));
        sash->setEnabled(markEdit->isEnabled());
        sash->setToolTip(tip);
        connect(sash, &QPushButton::clicked, this, [this, id, index] { emit openingSashRequested(id, index); });
        lh->addWidget(sash);
      }
      // docs/215: its heat transmittance, glass and source (docs/210), in a dialog.
      auto* performance = new QPushButton(scheduled && scheduled->uValue >= 0
                                              ? QStringLiteral("U %1").arg(scheduled->uValue, 0, 'f', 2)
                                              : tr("性能..."));
      performance->setObjectName(QStringLiteral("openingPerformance%1").arg(index));
      performance->setEnabled(markEdit->isEnabled());
      performance->setToolTip(tr("建具の熱貫流率・ガラス・資料（省エネの仕様の表に出ます）"));
      connect(performance, &QPushButton::clicked, this, [this, id, index] { emit openingPerformanceRequested(id, index); });
      lh->addWidget(performance);
      // docs/367 (U1): 防火設備 (docs/335), given on the screen: "防" when it is one, else "防火...".
      auto* fire = new QPushButton(scheduled && !scheduled->fireSpec.empty() ? tr("防") : tr("防火..."));
      fire->setObjectName(QStringLiteral("openingFire%1").arg(index));
      fire->setEnabled(markEdit->isEnabled());
      fire->setToolTip(scheduled && !scheduled->fireSpec.empty()
                           ? tr("防火設備：%1").arg(QString::fromStdString(scheduled->fireSpec))
                           : tr("防火設備にする（仕様・認定番号・資料）。平面図に「防」が付き、防火の照合に入ります"));
      connect(fire, &QPushButton::clicked, this, [this, id, index] { emit openingFireRequested(id, index); });
      lh->addWidget(fire);
      light->setObjectName(QStringLiteral("openingDaylight%1").arg(index));
      const auto lit = [this, id, index, factor, basis, ventArea, f0, b0, v0] {
        const double f = factor->value() < 0 ? -1.0 : factor->value(), v = ventArea->value() < 0 ? -1.0 : ventArea->value();
        const bool fChanged = (f < 0) != (f0 < 0) || (f >= 0 && std::abs(f - f0) > 1e-9);
        const bool vChanged = (v < 0) != (v0 < 0) || (v >= 0 && std::abs(v - v0) > 1e-9);
        if (fChanged || vChanged || basis->text().trimmed() != b0) emit openingDaylightEdited(id, index, f, basis->text().trimmed(), v);
      };
      connect(factor, &QDoubleSpinBox::editingFinished, this, lit);
      connect(basis, &QLineEdit::editingFinished, this, lit);
      connect(ventArea, &QDoubleSpinBox::editingFinished, this, lit);
      // One row per opening: its size and fitting, its mark, then where it sits.
      auto* cell = new QWidget;
      auto* lines = new QVBoxLayout(cell);
      lines->setContentsMargins(0, 0, 0, 0);
      lines->setSpacing(2);
      lines->addWidget(row);
      if (focusOpening_ > 0) lines->addWidget(place);  // lane uilayout1: 幅・高さ, then 床から, first of all
      if (topRow) lines->addWidget(topRow);  // lane slopewin1
      lines->addWidget(sizesRow);
      lines->addWidget(frameRow);
      lines->addWidget(materialRow);
      lines->addWidget(thresholdRow);
      lines->addWidget(casingRow);
      // Lane fittings1: 雨戸・窓シャッター, 上吊り. Off its fitting type (docs/171) only where the type itself says a cover.
      bool typeSays = false;
      if (const auto types = modeler.fittingTypes(); !currentType.empty() && types.count(currentType)) {
        const nlohmann::json its = nlohmann::json::parse(types.at(currentType), nullptr, false);
        typeSays = its.is_object() && (its.contains("cover") || its.value("type", std::string()) == "shutter" || its.contains("hung"));
      }
      if (QWidget* extras = fittingExtrasRow(current, index, !o->locked, draw::fittingProblems(modeler.document(), id, op.id),
                                             [this, id, index, typeSays](const nlohmann::json& next) {
                                               nlohmann::json now = next;
                                               if (typeSays) now.erase("type_name");
                                               emit openingFittingEdited(id, index, QString::fromStdString(now.dump()));
                                             }))
        lines->addWidget(extras);
      lines->addWidget(typeRow);
      lines->addWidget(tag);
      lines->addWidget(light);
      if (focusOpening_ == 0) lines->addWidget(place);
      if (fromGrid) lines->addWidget(fromGrid);
      // docs/147: a canopy over it.
      if (focusOpening_ > 0) {
        auto* canopy = new QToolButton;
        canopy->setObjectName(QStringLiteral("openingCanopy"));
        canopy->setText(tr("この開口に庇を付ける（出 600）"));
        canopy->setToolTip(tr("開口をあけた面の側に、出 600・厚さ 60・両側に 150 長い庇を、開口の上端より 100 上に付けます。"
                              "大きさは庇を選んで変えられます（AI からは make_canopy）"));
        canopy->setEnabled(markEdit->isEnabled());
        connect(canopy, &QToolButton::clicked, this, [this, id, index] { emit canopyRequested(id, index); });
        lines->addWidget(canopy);
        // docs/lanes/baywindow.md: a window (an opening with its foot above the floor): a bay window round it.
        if (op.sill >= 1.0) {
          auto* bay = new QToolButton;
          bay->setObjectName(QStringLiteral("openingBayWindow"));
          bay->setText(tr("この窓を出窓にする..."));
          bay->setToolTip(tr("窓の外に出窓（台・袖・前面・屋根）を付けます。台の高さ・出・窓の割合で床面積・建築面積の扱いが決まります（AI からは make_bay_window）"));
          bay->setEnabled(markEdit->isEnabled());
          connect(bay, &QToolButton::clicked, this, [this, id, index] { emit bayWindowRequested(id, index); });
          lines->addWidget(bay);
        }
        // docs/lanes/porch.md: a door (an opening down to the floor): the porch or the steps in front of it.
        if (op.sill < 1.0) {
          auto* porch = new QToolButton;
          porch->setObjectName(QStringLiteral("openingPorch"));
          porch->setText(tr("この扉にポーチを付ける..."));
          porch->setToolTip(tr("玄関の外のポーチ（床・段・柱・袖壁）。庇の下か寄り付きか、囲いの有無で床面積・建築面積の扱いが決まります（AI からは make_porch）"));
          porch->setEnabled(markEdit->isEnabled());
          connect(porch, &QToolButton::clicked, this, [this, id, index] { emit porchRequested(id, index, QStringLiteral("canopy")); });
          lines->addWidget(porch);
          auto* steps = new QToolButton;
          steps->setObjectName(QStringLiteral("openingSteps"));
          steps->setText(tr("この扉の外に段を付ける（勝手口）..."));
          steps->setToolTip(tr("地面に置く段（屋根・柱・壁なし）。床面積・建築面積には数えず、配置図・平面図に描きます"));
          steps->setEnabled(markEdit->isEnabled());
          connect(steps, &QToolButton::clicked, this, [this, id, index] { emit porchRequested(id, index, QStringLiteral("ground")); });
          lines->addWidget(steps);
        }
      } else {
        // Lane handfix: the whole wall picked (the usual way, and what the porch / bay window tools say): each
        // opening's row has one 「付ける ▾」 with the same things as the row of one opening picked.
        auto* attach = new QToolButton;
        attach->setObjectName(QStringLiteral("openingAttach%1").arg(index));
        attach->setText(op.sill < 1.0 ? tr("この扉に付ける ▾") : tr("この窓に付ける ▾"));
        attach->setToolTip(op.sill < 1.0 ? tr("この扉（開口 %1）に、庇・ポーチ・勝手口の段を付けます").arg(index)
                                         : tr("この窓（開口 %1）に、庇を付けるか出窓にします").arg(index));
        attach->setPopupMode(QToolButton::InstantPopup);
        attach->setEnabled(markEdit->isEnabled());
        auto* menu = new QMenu(attach);
        QAction* canopy = menu->addAction(tr("庇を付ける（出 600）"));
        canopy->setObjectName(QStringLiteral("openingCanopy%1").arg(index));
        connect(canopy, &QAction::triggered, this, [this, id, index] { emit canopyRequested(id, index); });
        if (op.sill >= 1.0) {
          QAction* bay = menu->addAction(tr("出窓にする..."));
          bay->setObjectName(QStringLiteral("openingBayWindow%1").arg(index));
          connect(bay, &QAction::triggered, this, [this, id, index] { emit bayWindowRequested(id, index); });
        } else {
          QAction* porch = menu->addAction(tr("ポーチを付ける..."));
          porch->setObjectName(QStringLiteral("openingPorch%1").arg(index));
          connect(porch, &QAction::triggered, this,
                  [this, id, index] { emit porchRequested(id, index, QStringLiteral("canopy")); });
          QAction* steps = menu->addAction(tr("外に段を付ける（勝手口）..."));
          steps->setObjectName(QStringLiteral("openingSteps%1").arg(index));
          connect(steps, &QAction::triggered, this,
                  [this, id, index] { emit porchRequested(id, index, QStringLiteral("ground")); });
        }
        attach->setMenu(menu);
        lines->addWidget(attach);
      }
      // docs/133: one picked, others of its mark elsewhere: make them all like this one.
      if (focusOpening_ > 0 && scheduled) {
        int same = 0;
        for (const doc::OpeningRow& r : schedule.rows) same += r.mark == scheduled->mark;
        if (same > 1) {
          auto* match = new QToolButton;
          match->setObjectName(QStringLiteral("openingMatchType"));
          match->setText(tr("ほかの %1（%2 個）もこれに合わせる").arg(QString::fromStdString(scheduled->mark)).arg(same - 1));
          match->setToolTip(tr("建具表で同じ符号のほかの開口（どの壁でも）が、この開口の幅・高さ・建具・品番になります。位置と腰高はそのまま。Ctrl+Z 1 回で戻せます"));
          match->setEnabled(markEdit->isEnabled());
          connect(match, &QToolButton::clicked, this, [this, id, index] { emit openingTypeMatched(id, index); });
          lines->addWidget(match);
        }
      }
      if (focusOpening_ > 0) form_->addRow(cell);  // its heading names it
      else form_->addRow(openingLabel(index, scheduled ? scheduled->mark : std::string()), cell);
    }
    if (hint) form_->addRow(hint);
  }

  // ===== Details: folded, for reference ===========================================
  inSection("details");
  auto* toggle = new QToolButton;
  toggle->setText(tr("詳細"));
  toggle->setCheckable(true);
  toggle->setChecked(detailsExpanded_);
  toggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
  toggle->setArrowType(detailsExpanded_ ? Qt::DownArrow : Qt::RightArrow);
  toggle->setAutoRaise(true);
  form_->addRow(toggle);

  auto* details = new QWidget;
  auto* detailsForm = new QFormLayout(details);
  detailsForm->setContentsMargins(12, 0, 0, 0);
  details->setVisible(detailsExpanded_);
  form_->addRow(details);
  connect(toggle, &QToolButton::toggled, this, [this, toggle, details](bool on) {
    detailsExpanded_ = on;
    toggle->setArrowType(on ? Qt::DownArrow : Qt::RightArrow);
    details->setVisible(on);
  });

  detailsForm->addRow(tr("種類"), new QLabel(kindLabel(o->kind())));
  if (o->follow) {
    const doc::Object* host = modeler.document().find(o->follow->host);
    auto* label = new QLabel(host ? tr("「%1」に追従中").arg(QString::fromStdString(doc::shownName(host->name)))
                                  : tr("追従先がありません（その場に保持。戻れば再び追従）"));
    label->setObjectName(QStringLiteral("followLabel"));
    detailsForm->addRow(tr("追従"), label);
  }
  if (o->kind() == doc::ObjectKind::Solid || o->kind() == doc::ObjectKind::Shell || o->kind() == doc::ObjectKind::Face) {
    // Role and material class (docs/41): added to any shape afterwards;
    // they change nothing about it (no resizing, no rules).
    auto choose = [&](const QString& label, const char* key, const QString& objectName,
                      std::initializer_list<std::pair<QString, QString>> options) {
      auto* box = new QComboBox;
      box->setObjectName(objectName);
      for (const auto& [text, value] : options) box->addItem(text, value);
      const auto it = o->attributes.find(key);
      const QString now = it == o->attributes.end() ? QString() : QString::fromStdString(it->second);
      int index = box->findData(now);
      if (index < 0) {  // a value set elsewhere: shown as it is
        box->addItem(now, now);
        index = box->count() - 1;
      }
      box->setCurrentIndex(index);
      const std::string attribute = key;
      connect(box, &QComboBox::activated, this, [this, id, box, attribute] {
        emit attributeEdited(id, attribute, box->currentData().toString().toStdString());
      });
      detailsForm->addRow(label, box);
    };
    choose(tr("用途"), "kind", QStringLiteral("roleBox"),
           {{tr("なし"), QString()}, {tr("柱"), QStringLiteral("column")}, {tr("梁"), QStringLiteral("beam")},
            {tr("筋かい"), QStringLiteral("brace")}, {tr("壁"), QStringLiteral("wall")}, {tr("床"), QStringLiteral("slab")}});
    choose(tr("材料種別"), "material_class", QStringLiteral("materialClassBox"),
           {{tr("未設定"), QString()}, {tr("木"), QStringLiteral("timber")}, {tr("鋼"), QStringLiteral("steel")},
            {tr("RC"), QStringLiteral("rc")}});
  }
  if (!o->attributes.empty()) {
    // Meaning attributes (set by people or agents, e.g. level = 2F).
    QStringList pairs;
    for (const auto& [key, value] : o->attributes) {
      pairs << QStringLiteral("%1 = %2").arg(QString::fromStdString(key), QString::fromStdString(value));
    }
    auto* label = new QLabel(pairs.join(QStringLiteral("\n")));
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    detailsForm->addRow(tr("属性"), label);
  }
  auto* tag = new QLineEdit(QString::fromStdString(o->layer));
  connect(tag, &QLineEdit::editingFinished, this, [this, id, tag] { emit tagEdited(id, tag->text()); });
  detailsForm->addRow(tr("タグ"), tag);

  if (o->kind() != doc::ObjectKind::Group) {
    auto* color = new QPushButton;
    const QColor qc = QColor::fromRgbF(o->color.r, o->color.g, o->color.b);
    color->setStyleSheet(QStringLiteral("background-color: %1").arg(qc.name()));
    color->setText(qc.name());
    connect(color, &QPushButton::clicked, this, [this, id, qc] {
      const QColor chosen = QColorDialog::getColor(qc, this, tr("マテリアル色"));
      if (chosen.isValid()) emit colorEdited(id, doc::Color{chosen.redF(), chosen.greenF(), chosen.blueF()});
    });
    detailsForm->addRow(tr("色"), color);
  }

  {
    const gp_XYZ t = o->transform.TranslationPart();
    auto* row = new QWidget;
    auto* h = new QHBoxLayout(row);
    h->setContentsMargins(0, 0, 0, 0);
    QDoubleSpinBox* spins[3] = {lengthSpin(t.X()), lengthSpin(t.Y()), lengthSpin(t.Z())};
    for (QDoubleSpinBox* spin : spins) {
      spin->setSuffix(QString());
      spin->setDecimals(1);
      h->addWidget(spin);
      connect(spin, &QDoubleSpinBox::editingFinished, this, [this, id, spins, t] {
        const double x = spins[0]->value(), y = spins[1]->value(), z = spins[2]->value();
        if (std::abs(x - t.X()) + std::abs(y - t.Y()) + std::abs(z - t.Z()) > 1e-9) {
          emit positionEdited(id, x, y, z);
        }
      });
    }
    detailsForm->addRow(tr("位置 (mm)"), row);
  }

  switch (o->kind()) {
    case doc::ObjectKind::Solid: {
      const geom::ValidationReport r = geom::validateShape(o->shape, false);
      detailsForm->addRow(tr("体積"), new QLabel(QString::number(r.volume / 1e9, 'f', 6) + tr(" m³")));
      detailsForm->addRow(tr("B-rep"), new QLabel(r.solidValid ? tr("ソリッドとして有効 (ソリッド %1 / 面 %2 / 稜線 %3)")
                                                                     .arg(r.solids).arg(r.faces).arg(r.edges)
                                                               : r.drawingValid ? tr("作図として有効（ソリッドとしては不完全）")
                                                                                : tr("不正")));
      break;
    }
    case doc::ObjectKind::Shell: {
      const geom::ValidationReport r = geom::validateShape(o->shape, false);
      detailsForm->addRow(tr("B-rep"), new QLabel(r.drawingValid ? tr("作図として有効・開いた形状（面 %1 / 開いた縁 %2 本）")
                                                                       .arg(r.faces).arg(r.freeEdges)
                                                                 : tr("不正")));
      break;
    }
    case doc::ObjectKind::Face:
      detailsForm->addRow(tr("面積"), new QLabel(QString::number(geom::area(o->shape) / 1e6, 'f', 6) + tr(" m²")));
      break;
    case doc::ObjectKind::Group:
      detailsForm->addRow(tr("子要素"), new QLabel(QString::number(document.children(id).size())));
      break;
    default:
      break;
  }

  if (const auto* curve = std::get_if<doc::InterpolatedCurve>(&o->recipe.base)) {
    detailsForm->addRow(new QLabel(tr("<b>通過点 (mm)</b>")));
    for (int i = 0; i < static_cast<int>(curve->points.size()); ++i) {
      const gp_Pnt pt = curve->points[static_cast<std::size_t>(i)];
      auto* row = new QWidget;
      auto* h = new QHBoxLayout(row);
      h->setContentsMargins(0, 0, 0, 0);
      QDoubleSpinBox* spins[3] = {lengthSpin(pt.X()), lengthSpin(pt.Y()), lengthSpin(pt.Z())};
      for (QDoubleSpinBox* spin : spins) {
        spin->setSuffix(QString());
        spin->setDecimals(1);
        h->addWidget(spin);
        connect(spin, &QDoubleSpinBox::editingFinished, this, [this, id, i, spins, pt] {
          const double x = spins[0]->value(), y = spins[1]->value(), z = spins[2]->value();
          if (gp_Pnt(x, y, z).Distance(pt) > 1e-9) emit curvePointEdited(id, i, x, y, z);
        });
      }
      detailsForm->addRow(tr("点 %1").arg(i + 1), row);
    }
  }

  if (!nested.empty()) {
    detailsForm->addRow(new QLabel(tr("<b>入力の寸法</b>")));
    for (const doc::Parameter& p : nested) addParameter(detailsForm, p);
  }

  if (def) {
    const std::string defId = def->id;
    auto* defName = new QLineEdit(QString::fromStdString(def->name));
    connect(defName, &QLineEdit::editingFinished, this, [this, defId, defName] {
      emit definitionRenamed(defId, defName->text());
    });
    detailsForm->addRow(tr("定義名"), defName);
  }

  auto* recipe = new QLabel(QString::fromStdString(doc::describe(o->recipe)));
  recipe->setWordWrap(true);
  detailsForm->addRow(tr("履歴"), recipe);
  auto* idLabel = new QLabel(QString::fromStdString(o->id));
  idLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
  showMeaning(idLabel, Meaning::Aside, QStringLiteral("font-size: 9pt;"));
  detailsForm->addRow(tr("ID"), idLabel);
}

// docs/lanes/smallfix4.md (A2-4): 「警報器の免除」: the equipment whose effective range stands in for the 住宅用防災警報器
// here (the region's fire prevention ordinance), with the drawing it is read from. Stage 3 tells it and stays 要確認.
// Lane guidefix1 (docs/lanes/guide2.md 不具合 12): rooms selected together: the finishes most rooms share, given to all of
// them at once (set_room_finish with ids: one undo step). A field shows what they have when it is the same in all; where
// they differ it is empty and says so, and stays as it is unless something is typed.
void PropertiesPanel::addRoomsFinishRows(const doc::Modeler& modeler, const std::vector<doc::ObjectId>& selection) {
  if (selection.size() < 2) return;
  std::vector<doc::RoomFinish> all;
  bool locked = false;
  for (const doc::ObjectId& id : selection) {
    const doc::Object* o = modeler.document().find(id);
    if (!o || !o->attributes.count("kind") || o->attributes.at("kind") != "room") return;
    all.push_back(doc::roomFinishOf(*o));
    locked = locked || o->locked;
  }
  auto* title = new QLabel(tr("<b>室 %1 つの仕上げ</b>").arg(selection.size()));
  title->setObjectName(QStringLiteral("roomsTitle"));
  form_->addRow(title);
  auto* hint = new QLabel(tr("入れた欄だけ、選んだ室すべてに入ります。"));
  hint->setWordWrap(true);
  form_->addRow(hint);
  const std::vector<doc::ObjectId> ids = selection;
  const auto word = [&](const QString& label, const char* key, std::string doc::RoomFinish::*field, const QString& example) {
    const bool same = std::all_of(all.begin(), all.end(), [&](const doc::RoomFinish& f) { return f.*field == all.front().*field; });
    const QString before = same ? QString::fromStdString(all.front().*field) : QString();
    auto* edit = new QLineEdit(before);
    edit->setObjectName(QStringLiteral("roomsFinish_") + QLatin1String(key));
    edit->setPlaceholderText(same ? example : tr("（室ごとに違う。入れると全部同じに）"));
    edit->setMaxLength(60);
    edit->setEnabled(!locked);
    const QString k = QLatin1String(key);
    connect(edit, &QLineEdit::editingFinished, this, [this, ids, edit, k, before] {
      if (edit->text().trimmed() != before) emit roomsFinishEdited(ids, k, edit->text());
    });
    form_->addRow(label, edit);
  };
  word(tr("床"), "floor", &doc::RoomFinish::floor, tr("例：フローリング t12"));
  word(tr("床の下地"), "floor_base", &doc::RoomFinish::floorBase, tr("例：構造用合板 t24"));
  word(tr("巾木"), "skirting", &doc::RoomFinish::skirting, tr("例：木製 H60"));
  word(tr("壁"), "wall", &doc::RoomFinish::wall, tr("例：PB t12.5 クロス貼り"));
  word(tr("壁の下地"), "wall_base", &doc::RoomFinish::wallBase, tr("例：PB t12.5"));
  word(tr("天井"), "ceiling", &doc::RoomFinish::ceiling, tr("例：PB t9.5 クロス貼り"));
  word(tr("天井の下地"), "ceiling_base", &doc::RoomFinish::ceilingBase, tr("例：PB t9.5"));
  word(tr("廻り縁"), "cornice", &doc::RoomFinish::cornice, tr("例：塩ビ製"));
  word(tr("建具"), "fittings", &doc::RoomFinish::fittings, tr("例：木製フラッシュ戸 F☆☆☆☆"));
  const bool same = std::all_of(all.begin(), all.end(), [&](const doc::RoomFinish& f) { return f.ceilingHeight == all.front().ceilingHeight; });
  auto* height = new QLineEdit(same && all.front().ceilingHeight > 0 ? QString::number(all.front().ceilingHeight, 'g', 10) : QString());
  height->setObjectName(QStringLiteral("roomsFinish_ceiling_height"));
  height->setPlaceholderText(same ? tr("例：2400（mm）") : tr("（室ごとに違う。入れると全部同じに）"));
  height->setToolTip(tr("床から天井まで（mm）"));
  height->setEnabled(!locked);
  const QString h0 = height->text();
  connect(height, &QLineEdit::editingFinished, this, [this, ids, height, h0] {
    const QString now = height->text().trimmed();
    if (now == h0) return;
    const auto mm = now.isEmpty() ? std::optional<double>(0.0) : units::parseLength(now.toStdString());
    if (!mm) {
      height->setText(h0);
      return;
    }
    emit roomsFinishEdited(ids, QStringLiteral("ceiling_height"), QString::number(*mm, 'g', 10));
  });
  form_->addRow(tr("天井高"), height);
  // Lane uxwalk1: the permit stage 3 selects every 居室 with no 換気の方式, and the panel of several rooms had no such row.
  auto* vent = new QLabel(tr("<b>室 %1 つの 24 時間換気</b>").arg(selection.size()));
  vent->setObjectName(QStringLiteral("roomsVentTitle"));
  form_->addRow(vent);
  const auto choice = [&](const QString& label, const char* key, std::initializer_list<std::pair<QString, QString>> items) {
    std::vector<QString> now;
    for (const doc::ObjectId& id : ids) {
      const doc::Object* o = modeler.document().find(id);
      const auto it = o->attributes.find("room_daylight");
      const auto j = it == o->attributes.end() ? nlohmann::json() : nlohmann::json::parse(it->second, nullptr, false);
      now.push_back(j.is_object() ? QString::fromStdString(j.value(key, std::string())) : QString());
    }
    const bool alike = std::all_of(now.begin(), now.end(), [&](const QString& v) { return v == now.front(); });
    auto* box = new QComboBox;
    box->setObjectName(QStringLiteral("rooms_") + QLatin1String(key));
    box->addItem(alike ? tr("未入力") : tr("（室ごとに違う。選ぶと全部同じに）"), QString());
    for (const auto& [text, value] : items) box->addItem(text, value);
    if (alike) box->setCurrentIndex(std::max(0, box->findData(now.front())));
    box->setEnabled(!locked);
    const QString k = QLatin1String(key);
    connect(box, qOverload<int>(&QComboBox::activated), this, [this, ids, box, k, alike, first = now.front()] {
      const QString value = box->currentData().toString();
      if ((!alike && !value.isEmpty()) || (alike && value != first)) emit roomsVentilationEdited(ids, k, value);
    });
    form_->addRow(label, box);
  };
  {  // Lane base522: the fan that serves them: its name first (one name: one fan for all), then its airflow.
    std::vector<QString> units, flows;
    for (const doc::ObjectId& id : ids) {
      const doc::Object* o = modeler.document().find(id);
      const auto it = o->attributes.find("room_daylight");
      const auto j = it == o->attributes.end() ? nlohmann::json() : nlohmann::json::parse(it->second, nullptr, false);
      units.push_back(j.is_object() ? QString::fromStdString(j.value("fan_unit", std::string())) : QString());
      flows.push_back(j.is_object() && j.contains("fan_m3h") && j.at("fan_m3h").is_number() ? QString::number(j.at("fan_m3h").get<double>(), 'g', 10) : QString());
    }
    const auto alike = [](const std::vector<QString>& v) { return std::all_of(v.begin(), v.end(), [&](const QString& x) { return x == v.front(); }); };
    const bool oneUnit = alike(units), named = oneUnit && !units.front().isEmpty(), oneFlow = alike(flows);
    auto* unit = new QLineEdit(oneUnit ? units.front() : QString());
    unit->setObjectName(QStringLiteral("rooms_fan_unit"));
    unit->setMaxLength(40);
    unit->setPlaceholderText(oneUnit ? tr("例：24 時間換気 1") : tr("（室ごとに違う。入れると全部同じに）"));
    unit->setToolTip(tr("この %1 室をまかなう換気設備の名前。同じ名前の室は 1 台でまかなうとして、各室の必要有効換気量の合計と比べます"
                        "（施行令 第 20 条の 8 第 1 項第 1 号イ（2））。室ごとに別の換気扇なら、室を 1 つずつ選んで入れます").arg(ids.size()));
    unit->setEnabled(!locked);
    connect(unit, &QLineEdit::editingFinished, this, [this, ids, unit, before = unit->text()] {
      if (unit->text().trimmed() != before) emit roomsVentilationEdited(ids, QStringLiteral("fan_unit"), unit->text().trimmed());
    });
    form_->addRow(tr("換気設備の名前"), unit);
    auto* fan = new NumberSpinBox(NumberSpinBox::Kind::Plain);
    fan->setObjectName(QStringLiteral("rooms_fan_m3h"));
    fan->setRange(0.0, 100000.0);
    fan->setDecimals(1);
    fan->setSingleStep(10.0);
    fan->setSpecialValueText(!named ? tr("先に換気設備の名前を入れます") : oneFlow ? tr("未入力") : tr("（室ごとに違う）"));
    fan->setSuffix(QStringLiteral(" m³/h"));
    fan->setValue(named && oneFlow ? flows.front().toDouble() : 0.0);
    fan->setToolTip(tr("この換気設備 1 台の有効換気量（室ごとの量ではありません）。同じ名前の室すべてに入り、必要有効換気量の合計と比べます。0 で消します"));
    fan->setEnabled(!locked && named);  // with no name each room would have a fan of this airflow of its own
    connect(fan, &QDoubleSpinBox::editingFinished, this, [this, ids, fan, before = fan->value()] {
      if (std::abs(fan->value() - before) > 1e-9) emit roomsVentilationEdited(ids, QStringLiteral("fan_m3h"), QString::number(fan->value(), 'g', 10));
    });
    form_->addRow(tr("機械換気の量（1 台）"), fan);
  }
  choice(tr("換気の方式"), "vent_method", {{tr("第一種（給気機＋排気機）"), QStringLiteral("type1")},
                                           {tr("第二種（給気機＋排気口）"), QStringLiteral("type2")},
                                           {tr("第三種（給気口＋排気機）"), QStringLiteral("type3")}});
  choice(tr("天井裏等との空気圧"), "vent_pressure", {{tr("居室の空気圧を天井裏等以上にする"), QStringLiteral("positive")},
                                                     {tr("イ：気密層・通気止めで区画"), QStringLiteral("airtight")},
                                                     {tr("ロ：天井裏等の下地材を F☆☆☆ 以上"), QStringLiteral("f3star")}});
  choice(tr("能力の確かめ方"), "vent_capacity", {{tr("全圧力損失を考慮した計算"), QStringLiteral("calculated")},
                                                 {tr("明らかな場合（ただし書き）"), QStringLiteral("obvious")}});
  {  // Lane blankwalk6: the 根拠 of it, asked for with the above (one room had the line, several had not)
    std::vector<QString> now;
    for (const doc::ObjectId& id : ids) {
      const doc::Object* o = modeler.document().find(id);
      const auto it = o->attributes.find("room_daylight");
      const auto j = it == o->attributes.end() ? nlohmann::json() : nlohmann::json::parse(it->second, nullptr, false);
      now.push_back(j.is_object() ? QString::fromStdString(j.value("vent_capacity_basis", std::string())) : QString());
    }
    const bool alike = std::all_of(now.begin(), now.end(), [&](const QString& v) { return v == now.front(); });
    auto* basis = new QLineEdit(alike ? now.front() : QString());
    basis->setObjectName(QStringLiteral("rooms_vent_capacity_basis"));
    basis->setMaxLength(200);
    basis->setPlaceholderText(alike ? tr("例：機器の静圧－風量の資料と、ダクトの圧力損失の計算書") : tr("（室ごとに違う。入れると全部同じに）"));
    basis->setToolTip(tr("計算なら使った資料（機器の静圧－風量、解説書など）。明らかな場合なら、その理由（例：ダクトの無い壁付けの換気扇）。選んだ %1 室に同じ字が入ります").arg(ids.size()));
    basis->setEnabled(!locked);
    connect(basis, &QLineEdit::editingFinished, this, [this, ids, basis, before = basis->text()] {
      if (basis->text().trimmed() != before) emit roomsVentilationEdited(ids, QStringLiteral("vent_capacity_basis"), basis->text().trimmed());
    });
    form_->addRow(tr("能力の根拠"), basis);
  }
}

void PropertiesPanel::addAlarmExemptionRows(const doc::Modeler& modeler, const doc::Object& o) {
  const auto given = o.attributes.find(doc::kHomeAlarmExemptionKey);
  const auto from = o.attributes.find(doc::kHomeAlarmExemptionSourceKey);
  const QString code = given == o.attributes.end() ? QString() : QString::fromStdString(given->second);
  const QString was = from == o.attributes.end() ? QString() : QString::fromStdString(from->second);
  auto* box = new QComboBox;
  box->setObjectName(QStringLiteral("homeAlarmExemption"));
  box->addItem(tr("なし（感知器を付ける）"), QString());
  for (const auto& c : doc::homeFireAlarmExemptionCodes())
    box->addItem(QString::fromStdString(doc::homeFireAlarmExemptionLabel(modeler.document(), c.first)), QString::fromStdString(c.first));
  box->setCurrentIndex(std::max(0, box->findData(code)));
  const std::string rule = doc::homeFireAlarmExemptionRule(modeler.document());
  box->setToolTip(tr("スプリンクラー設備・自動火災報知設備などの有効範囲は、住宅用防災警報器を付けなくてよい事があります。"
                     "ここで設備を選ぶと、申請図の工程 3「住宅用防災機器」が、この所を免除として数えます（有効範囲は設備の図で確かめるので、要確認のまま）。\n%1")
                      .arg(rule.empty() ? tr("免除の条件は、その市町村の火災予防条例で確かめます。") : QString::fromStdString(rule)));
  box->setEnabled(!o.locked);
  auto* source = new QLineEdit(was);
  source->setObjectName(QStringLiteral("homeAlarmExemptionSource"));
  source->setPlaceholderText(tr("資料（例：スプリンクラー設備図 S-01）"));
  source->setMaxLength(100);
  source->setEnabled(!o.locked && !code.isEmpty());
  const doc::ObjectId id = o.id;
  const QPointer<QLineEdit> line(source);
  connect(box, qOverload<int>(&QComboBox::activated), this, [this, id, box, line, code] {
    const QString now = box->currentData().toString();
    if (now != code) emit homeAlarmExemptionEdited(id, now, now.isEmpty() || !line ? QString() : line->text().trimmed());
  });
  // The equipment as the form was built (the line is enabled only with one chosen): editingFinished also comes while
  // the form is torn down, when the combo box may be gone already.
  connect(source, &QLineEdit::editingFinished, this, [this, id, source, code, was] {
    const QString text = source->text().trimmed();
    if (!code.isEmpty() && text != was) emit homeAlarmExemptionEdited(id, code, text);
  });
  form_->addRow(tr("警報器の免除"), box);
  form_->addRow(tr("免除の資料"), source);
}

}  // namespace sbr::app
