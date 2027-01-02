// Lane nobori1 (docs/406 その 22, docs/lanes/nobori1.md): the 小屋組 choice of the timber frame dialog.
#include "RoofFramingEditor.h"

#include "sbr/ConstructionGuide.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <set>

namespace sbr::app {
using nlohmann::json;
namespace {
QString tr(const char* text) { return QCoreApplication::translate("RoofFramingEditor", text); }

// The two pictures: a 和小屋 (a 小屋梁 across, 束 standing on it up to the roof) and a 登り梁 (thick beams along the
// roof from the walls to the ridge, a post under the ridge only).
QPixmap framingPicture(bool nobori) {
  QPixmap pixmap(72, 48);
  pixmap.fill(Qt::transparent);
  QPainter p(&pixmap);
  p.setRenderHint(QPainter::Antialiasing);
  const QPointF left(6, 40), right(66, 40), ridge(36, 10);
  p.setPen(QPen(QColor(110, 110, 110), 1.5));
  p.drawLine(QPointF(4, 42), QPointF(68, 42));  // the walls' top (桁)
  if (nobori) {
    p.setPen(QPen(QColor(220, 132, 56), 6, Qt::SolidLine, Qt::FlatCap));
    p.drawLine(left, ridge);
    p.drawLine(right, ridge);
    p.setPen(QPen(QColor(110, 110, 110), 3));
    p.drawLine(QPointF(36, 42), QPointF(36, 17));  // the post under the 棟木
  } else {
    p.setPen(QPen(QColor(150, 150, 150), 1.5));
    p.drawLine(left, ridge);
    p.drawLine(right, ridge);
    p.setPen(QPen(QColor(110, 110, 110), 4, Qt::SolidLine, Qt::FlatCap));
    p.drawLine(QPointF(8, 37), QPointF(64, 37));  // 小屋梁
    p.setPen(QPen(QColor(110, 110, 110), 2.5));
    for (const double x : {21.0, 36.0, 51.0}) {
      const double top = 40 - (30 - std::abs(x - 36)) * 1.0;  // under the roof line
      p.drawLine(QPointF(x, 35), QPointF(x, top + 3));
    }
  }
  return pixmap;
}

// The side view of one 登り梁 as chosen: the 桁 (a square), the 登り梁 seated over it (乗せ掛け・渡り腮) or framed into
// its side (大入れ), out to the eave or not, and at the top on the 棟木 or against it.
QPixmap seatPicture(const QString& eave, bool toRoofEdge, int projection, const QString& ridge) {
  QPixmap pixmap(300, 120);
  pixmap.fill(Qt::white);
  QPainter p(&pixmap);
  p.setRenderHint(QPainter::Antialiasing);
  const double slope = .25, depth = 18, wallX = 60, plate = 20;  // drawing units (the slope flattened to fit)
  const double plateTop = 96;
  const double seat = eave == QStringLiteral("watariago") ? 5 : 0;
  // The 登り梁's top line: z(x) = top0 - slope (x - wallX); its underside at the plate's inner face on the plate's top.
  const double inner = wallX + plate / 2;
  const double plumb = depth * std::sqrt(1 + slope * slope);
  const bool arms = eave == QStringLiteral("arms");  // lane refbuild5: stopped inside the 桁, the eave on an arm over it
  const double armDepth = 8, armPlumb = armDepth * std::sqrt(1 + slope * slope);
  double top0;  // top at the wall line
  if (eave == QStringLiteral("ookire"))
    top0 = plateTop + slope * plate / 2;  // its top at the inner face with the plate's
  else if (arms)
    top0 = plateTop - armPlumb;  // the arm's underside at the wall line on the plate's top
  else
    top0 = plateTop - plumb + seat + slope * plate / 2;
  const auto topAt = [&](double x) { return top0 - slope * (x - wallX); };
  const double ridgeX = 262, ridgeW = 18;
  const double reach = toRoofEdge ? 14 : std::max(14.0, wallX - projection / 20.0);
  double start = eave == QStringLiteral("ookire") || arms ? inner : toRoofEdge ? 14 : std::max(14.0, wallX - projection / 20.0);
  double end = ridge == QStringLiteral("butt") ? ridgeX - ridgeW / 2 : ridgeX;
  // the roof
  p.setPen(QPen(QColor(170, 170, 170), 1, Qt::DashLine));
  p.drawLine(QPointF(8, topAt(8) - 1), QPointF(ridgeX, topAt(ridgeX) - 1));
  // the plate (桁) and the wall under it
  p.setPen(QPen(QColor(90, 90, 90), 1.2));
  p.setBrush(QColor(225, 225, 225));
  p.drawRect(QRectF(wallX - plate / 2, plateTop, plate, plate));
  p.drawLine(QPointF(wallX, plateTop + plate), QPointF(wallX, 118));
  // the 棟木
  const double ridgeTop = ridge == QStringLiteral("butt") ? topAt(ridgeX - ridgeW / 2) : topAt(ridgeX) + plumb;
  p.drawRect(QRectF(ridgeX - ridgeW / 2, ridgeTop, ridgeW, 26));
  p.drawLine(QPointF(ridgeX, ridgeTop + 26), QPointF(ridgeX, 118));
  // the 登り梁: plumb ends, cut level where it sits on the plate / the 棟木
  QPainterPath beam;
  const auto under = [&](double x) { return topAt(x) + plumb; };
  beam.moveTo(start, topAt(start));
  beam.lineTo(end, topAt(end));
  beam.lineTo(end, under(end));
  if (ridge != QStringLiteral("butt")) {  // the seat on the 棟木
    beam.lineTo(std::max(start, ridgeX - ridgeW / 2), std::min(under(ridgeX - ridgeW / 2), ridgeTop));
  }
  if (eave != QStringLiteral("ookire") && !arms && start < wallX + plate / 2) {  // the seat on the plate
    beam.lineTo(inner, std::min(under(inner), plateTop));
    beam.lineTo(std::max(start, wallX - plate / 2), plateTop);
    if (start < wallX - plate / 2) beam.lineTo(wallX - plate / 2, under(wallX - plate / 2));
  }
  beam.lineTo(start, under(start));
  beam.closeSubpath();
  p.setPen(QPen(QColor(150, 80, 20), 1.2));
  p.setBrush(QColor(236, 160, 90));
  p.drawPath(beam);
  if (arms) {  // beside the 登り梁, over the plate, out to the eave and back twice as far
    const double back = std::min(ridgeX - 30, wallX + 2 * (wallX - reach));
    p.setPen(QPen(QColor(120, 70, 20), 1.2));
    p.setBrush(QColor(250, 205, 140));
    p.drawPolygon(QPolygonF({QPointF(reach, topAt(reach)), QPointF(back, topAt(back)), QPointF(back, topAt(back) + armPlumb),
                             QPointF(reach, topAt(reach) + armPlumb)}));
  }
  p.setPen(QColor(60, 60, 60));
  p.setFont(QFont(p.font().family(), 8));
  p.drawText(QPointF(wallX + plate / 2 + 3, 116), tr("桁"));
  p.drawText(QPointF(ridgeX - ridgeW / 2 - 26, 116), tr("棟木"));
  if (arms) p.drawText(QPointF(16, topAt(16) - 8), tr("腕木"));
  p.drawText(QPointF(arms ? 170 : 130, topAt(arms ? 170 : 130) - 6), tr("登り梁"));
  return pixmap;
}
}  // namespace

RoofFramingEditor makeRoofFramingEditor(QWidget* parent, const json& initial, const json& guide) {
  auto* box = new QGroupBox(tr("小屋組の形（屋根の区域ごと）"), parent);
  box->setObjectName(QStringLiteral("timberRoofFraming"));
  auto* layout = new QVBoxLayout(box);
  const json framing = initial.value("roof_framing", json());
  const auto initialOf = [&](const char* zone) {
    if (framing.is_string()) return QString::fromStdString(framing.get<std::string>());
    if (framing.is_object() && framing.contains(zone) && framing.at(zone).is_string())
      return QString::fromStdString(framing.at(zone).get<std::string>());
    return QStringLiteral("wagoya");
  };
  struct Zone { const char* key; QButtonGroup* group; };
  std::vector<Zone> zones;
  for (const auto& [key, label] : {std::pair{"main", tr("2 階・平屋の屋根")}, std::pair{"lower", tr("下屋")}}) {
    auto* row = new QHBoxLayout;
    auto* name = new QLabel(label, box);
    name->setMinimumWidth(110);
    row->addWidget(name);
    auto* group = new QButtonGroup(box);
    group->setExclusive(true);
    for (const bool nobori : {false, true}) {
      auto* button = new QToolButton(box);
      button->setObjectName(QStringLiteral("timberFraming_%1_%2").arg(QString::fromLatin1(key), nobori ? QStringLiteral("noboribari") : QStringLiteral("wagoya")));
      button->setCheckable(true);
      button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
      button->setIcon(QIcon(framingPicture(nobori)));
      button->setIconSize(QSize(72, 48));
      button->setText(nobori ? tr("登り梁") : tr("和小屋"));
      button->setToolTip(nobori ? tr("登り梁：桁から棟木へ、屋根の勾配なりに梁を架けます。小屋梁・小屋束は作りません（勾配天井・現しの屋根）。\n"
                                     "屋根ツールで描いた屋根に合わせて架けます（屋根が無い時は和小屋で作ります）。")
                                : tr("和小屋：小屋梁の上に小屋束を立て、母屋・棟木・垂木を載せます（今までの形）。"));
      button->setChecked(nobori == (initialOf(key) == QStringLiteral("noboribari")));
      group->addButton(button, nobori ? 1 : 0);
      row->addWidget(button);
    }
    row->addStretch(1);
    layout->addLayout(row);
    zones.push_back({key, group});
  }
  // Lane sway1 (docs/lanes/sway1.md): the 和小屋's 振れ止め (令46条3項): 小屋貫・桁行筋かい between the 小屋束 along each
  // 母屋・棟木, and the person's word that the 小屋ばり組 is made as 平28国交告691号 第三号 (then check_frame SWAY-01 judges 600 mm).
  const json swaySpec = initial.value("roof_sway", json::object());
  auto* swayRow = new QWidget(box);
  swayRow->setObjectName(QStringLiteral("timberRoofSway"));
  auto* swayLayout = new QHBoxLayout(swayRow);
  swayLayout->setContentsMargins(0, 0, 0, 0);
  swayLayout->addWidget(new QLabel(tr("和小屋の振れ止め"), swayRow));
  auto* swayMembers = new QComboBox(swayRow);
  swayMembers->setObjectName(QStringLiteral("timberRoofSwayMembers"));
  swayMembers->addItem(tr("作らない（図に示すだけ）"), QStringLiteral("none"));
  swayMembers->addItem(tr("小屋貫 27×105"), QStringLiteral("nuki"));
  swayMembers->addItem(tr("桁行筋かい 15×90（N50×2）"), QStringLiteral("brace"));
  swayMembers->setCurrentIndex(std::max(0, swayMembers->findData(QString::fromStdString(swaySpec.is_object() ? swaySpec.value("members", std::string("none")) : std::string("none")))));
  swayMembers->setToolTip(tr("令46条3項は小屋組に振れ止めを求めます（寸法の決まりは無い）。母屋・棟木の下に並ぶ小屋束を、桁行方向に小屋貫か桁行筋かいでつなぎます。\n"
                             "大きさは平28国交告691号 第三号ホ（小屋貫 厚さ27・幅105 以上、桁行筋かい 厚さ15・幅90 以上で端部 N50 二本以上）。"));
  auto* swayOver = new QCheckBox(tr("横架材の間が 600 mm を超える所だけ"), swayRow);
  swayOver->setObjectName(QStringLiteral("timberRoofSwayOver600"));
  swayOver->setChecked(!swaySpec.is_object() || swaySpec.value("when", std::string("over600")) != "all");
  auto* swayRoute = new QCheckBox(tr("小屋ばり組を平28国交告691号 第三号で作る（火打ち・板なし）"), swayRow);
  swayRoute->setObjectName(QStringLiteral("timberRoofSwayRoute"));
  swayRoute->setChecked(swaySpec.is_object() && swaySpec.value("route", json()) == "notice691_3");
  swayRoute->setToolTip(tr("選ぶと、架構チェック SWAY-01 が、小屋束の横架材の間が 600 mm を超える所に小屋貫・桁行筋かいが無いのを不合格にします（第三号ホ）。\n"
                           "選ばない時は、振れ止めを図に示す確認の行（未評価）だけです。第三号のほかの条件（イ〜リ）は見ていません。"));
  swayLayout->addWidget(swayMembers);
  swayLayout->addWidget(swayOver);
  swayLayout->addWidget(swayRoute);
  swayLayout->addStretch(1);
  layout->addWidget(swayRow);
  // The 登り梁's choices.
  auto* options = new QWidget(box);
  auto* form = new QFormLayout(options);
  form->setContentsMargins(0, 0, 0, 0);
  const json spec = initial.value("noboribari", json::object());
  const auto& role = guide.at("roles").at("entries").at("sloped_beam");
  auto* section = new QComboBox(options);
  section->setObjectName(QStringLiteral("timberSlopedBeamSection"));
  const std::string initialSection =
      initial.value("sections", json::object()).value("sloped_beam", role.at("default_section").get<std::string>());
  for (const auto& id : role.at("sections")) {
    const std::string s = id.get<std::string>();
    const auto& sections = guide.at("sections").at("entries");
    section->addItem(QString::fromStdString(construction::sectionLabel(guide.at("sections"), s)), QString::fromStdString(s));
  }
  if (section->findData(QString::fromStdString(initialSection)) < 0)
    section->addItem(QString::fromStdString(initialSection), QString::fromStdString(initialSection));
  section->setCurrentIndex(section->findData(QString::fromStdString(initialSection)));
  section->setToolTip(tr("登り梁の断面（せいは形を作る仮の値。スパンからは決めません）。棟木・母屋・隅木・谷木も、選ばない時はこの断面です。"));
  form->addRow(tr("登り梁の断面"), section);
  auto* spacing = new QSpinBox(options);
  spacing->setObjectName(QStringLiteral("timberNoboriSpacing"));
  spacing->setRange(300, 2000);
  spacing->setSuffix(tr(" mm"));
  spacing->setValue(static_cast<int>(spec.value("spacing", initial.value("module", 910.0))));
  spacing->setToolTip(tr("登り梁の間隔（@）。通り芯の上に架け、その間を等分します。"));
  form->addRow(tr("間隔（@）"), spacing);
  auto* eave = new QComboBox(options);
  eave->setObjectName(QStringLiteral("timberNoboriEaveJoint"));
  eave->addItem(tr("乗せ掛け（桁に載せる）"), QStringLiteral("nosekake"));
  eave->addItem(tr("渡り腮（欠いて桁に載せる）"), QStringLiteral("watariago"));
  eave->addItem(tr("大入れ蟻掛け（桁の内側に納める・持ち出さない）"), QStringLiteral("ookire"));
  eave->addItem(tr("桁の内側で止め、軒は桁の上の腕木で受ける"), QStringLiteral("arms"));  // lane refbuild5
  eave->setCurrentIndex(std::max(0, eave->findData(QString::fromStdString(spec.value("eave_joint", std::string("nosekake"))))));
  form->addRow(tr("桁との仕口"), eave);
  auto* seat = new QSpinBox(options);
  seat->setObjectName(QStringLiteral("timberNoboriSeatDepth"));
  seat->setRange(0, 100);
  seat->setSuffix(tr(" mm"));
  seat->setValue(static_cast<int>(spec.value("seat_depth", 30.0)));
  form->addRow(tr("渡り腮の欠きの深さ"), seat);
  // Lane refbuild5: the 軒の腕木's own choices, shown only with them.
  auto* armBox = new QWidget(options);
  armBox->setObjectName(QStringLiteral("timberNoboriArms"));
  auto* armForm = new QFormLayout(armBox);
  armForm->setContentsMargins(0, 0, 0, 0);
  const auto& armRole = guide.at("roles").at("entries").at("eave_arm");
  const std::string armDefault = armRole.at("default_section").get<std::string>();
  auto* armSection = new QComboBox(armBox);
  armSection->setObjectName(QStringLiteral("timberNoboriArmSection"));
  for (const auto& id : armRole.at("sections"))
    armSection->addItem(QString::fromStdString(construction::sectionLabel(guide.at("sections"), id.get<std::string>())),
                        QString::fromStdString(id.get<std::string>()));
  const QString initialArm = QString::fromStdString(initial.value("sections", json::object()).value("eave_arm", armDefault));
  if (armSection->findData(initialArm) < 0) armSection->addItem(initialArm, initialArm);
  armSection->setCurrentIndex(armSection->findData(initialArm));
  armSection->setToolTip(tr("腕木の断面（形を作る仮の値。軒の出からは決めません）。屋根の高さは、桁の天端に腕木のせいを足した所になります。"));
  armForm->addRow(tr("腕木の断面"), armSection);
  auto* armBack = new QSpinBox(armBox);
  armBack->setObjectName(QStringLiteral("timberNoboriArmBack"));
  armBack->setRange(190, 4000);
  armBack->setSingleStep(10);
  armBack->setSuffix(tr(" mm（桁芯から室内側）"));
  armBack->setSpecialValueText(tr("出る長さの 2 倍（慣行の目安）"));
  armBack->setValue(spec.contains("eave_arm_back") && spec.at("eave_arm_back").is_number() ? static_cast<int>(spec.at("eave_arm_back").get<double>()) : 190);
  armForm->addRow(tr("腕木の引き込み"), armBack);
  auto* armHardware = new QLineEdit(
      QString::fromStdString(spec.contains("eave_arm_hardware") && spec.at("eave_arm_hardware").is_string() ? spec.at("eave_arm_hardware").get<std::string>() : std::string()), armBox);
  armHardware->setObjectName(QStringLiteral("timberNoboriArmHardware"));
  armHardware->setPlaceholderText(tr("任意（金物・ねじの製品名）"));
  armForm->addRow(tr("腕木の留め付け"), armHardware);
  auto* armNote = new QLabel(tr("登り梁の横に添えて桁に載せます。腕木の強さ・吹き上げ・留め付けは未評価です。隅木・谷木は今までどおり軒先まで 1 本で出します。"), armBox);
  armNote->setWordWrap(true);
  armForm->addRow(armNote);
  form->addRow(armBox);
  auto* projectionRow = new QWidget(options);
  auto* projectionLayout = new QHBoxLayout(projectionRow);
  projectionLayout->setContentsMargins(0, 0, 0, 0);
  auto* toEdge = new QCheckBox(tr("屋根の軒先まで"), projectionRow);
  toEdge->setObjectName(QStringLiteral("timberNoboriEaveToRoof"));
  auto* projection = new QSpinBox(projectionRow);
  projection->setObjectName(QStringLiteral("timberNoboriEaveProjection"));
  projection->setRange(0, 2000);
  projection->setSuffix(tr(" mm（桁芯から）"));
  const bool hasProjection = spec.contains("eave_projection") && spec.at("eave_projection").is_number();
  toEdge->setChecked(!hasProjection);
  projection->setValue(hasProjection ? static_cast<int>(spec.at("eave_projection").get<double>()) : 600);
  projectionLayout->addWidget(toEdge);
  projectionLayout->addWidget(projection, 1);
  form->addRow(tr("軒への持ち出し"), projectionRow);
  auto* ridge = new QComboBox(options);
  ridge->setObjectName(QStringLiteral("timberNoboriRidgeJoint"));
  ridge->addItem(tr("棟木に乗せる"), QStringLiteral("on_ridge"));
  ridge->addItem(tr("棟木に突き付け（金物で留める）"), QStringLiteral("butt"));
  ridge->setCurrentIndex(std::max(0, ridge->findData(QString::fromStdString(spec.value("ridge_joint", std::string("on_ridge"))))));
  form->addRow(tr("棟木との仕口"), ridge);
  auto* purlins = new QComboBox(options);
  purlins->setObjectName(QStringLiteral("timberNoboriPurlins"));
  purlins->addItem(tr("なし（桁から棟木へ 1 本で架ける）"), QStringLiteral("none"));
  purlins->addItem(tr("中ほどに 1 本（柱・束で受ける）"), QStringLiteral("middle"));
  if (spec.contains("purlins") && spec.at("purlins").is_array()) {
    QStringList names;
    for (const auto& n : spec.at("purlins")) names << QString::fromStdString(n.get<std::string>());
    purlins->addItem(tr("通り芯で指定（%1）").arg(names.join(QStringLiteral("・"))), QStringLiteral("lines"));
    purlins->setCurrentIndex(2);
  } else {
    purlins->setCurrentIndex(std::max(0, purlins->findData(QString::fromStdString(spec.value("purlins", std::string("none"))))));
  }
  purlins->setToolTip(tr("登り梁の下の母屋。片流れの水上の壁の上の母屋は、いつも作ります。"));
  form->addRow(tr("中間の母屋"), purlins);
  auto* eaveHardware = new QLineEdit(QString::fromStdString(spec.value("eave_hardware", std::string())), options);
  eaveHardware->setObjectName(QStringLiteral("timberNoboriEaveHardware"));
  eaveHardware->setPlaceholderText(tr("任意（金物の製品名）"));
  form->addRow(tr("桁側の金物"), eaveHardware);
  auto* ridgeHardware = new QLineEdit(QString::fromStdString(spec.value("ridge_hardware", std::string())), options);
  ridgeHardware->setObjectName(QStringLiteral("timberNoboriRidgeHardware"));
  ridgeHardware->setPlaceholderText(tr("任意（金物の製品名）"));
  form->addRow(tr("棟側の金物"), ridgeHardware);
  // Lane nobori2: the level frame (令46条3項・平28国交告691号) and the 振れ止め, and the marks' letters.
  auto* diaphragm = new QComboBox(options);
  diaphragm->setObjectName(QStringLiteral("timberNoboriDiaphragm"));
  diaphragm->addItem(tr("桁の隅に火打ち（告示691号 一）"), QStringLiteral("hiuchi"));
  diaphragm->addItem(tr("屋根面の板材でとる（火打ちなし・照合は未評価）"), QStringLiteral("roof_sheathing"));
  diaphragm->setCurrentIndex(std::max(0, diaphragm->findData(QString::fromStdString(spec.value("diaphragm", std::string("hiuchi"))))));
  diaphragm->setToolTip(tr("登り梁の区域には小屋梁が無いので、小屋ばり組の水平構面は桁の高さの火打ちでとります（令46条3項・平28国交告691号）。\n"
                           "屋根面の合板でとる時は、告示の「同等以上」を照らせないので、架構チェックは未評価と言います。"));
  form->addRow(tr("水平構面"), diaphragm);
  auto* blocking = new QCheckBox(tr("登り梁の間に転び止めを入れる（振れ止め）"), options);
  blocking->setObjectName(QStringLiteral("timberNoboriBlocking"));
  blocking->setChecked(spec.value("blocking", true));
  blocking->setToolTip(tr("令46条3項は小屋組に振れ止めを求めます。登り梁が載る桁・棟木・母屋の上で、隣り合う登り梁の間に転び止めを入れます。"));
  form->addRow(tr("振れ止め"), blocking);
  // Lane nobori7 (nobori5 §4 B3): the columns raised up to the 棟木 (棟持ち柱) are longer: their section.
  auto* ridgePost = new QComboBox(options);
  ridgePost->setObjectName(QStringLiteral("timberNoboriRidgePost"));
  ridgePost->addItem(tr("管柱と同じ"), QString());
  {
    std::set<std::string> seen;
    for (const char* r : {"column", "through_column"})
      for (const auto& id : guide.at("roles").at("entries").at(r).at("sections")) {
        const std::string s = id.get<std::string>();
        if (!seen.insert(s).second) continue;
        const auto& sections = guide.at("sections").at("entries");
        ridgePost->addItem(QString::fromStdString(construction::sectionLabel(guide.at("sections"), s)), QString::fromStdString(s));
      }
  }
  if (spec.contains("ridge_post_section") && spec.at("ridge_post_section").is_string())
    ridgePost->setCurrentIndex(std::max(0, ridgePost->findData(QString::fromStdString(spec.at("ridge_post_section").get<std::string>()))));
  ridgePost->setToolTip(tr("棟木の下の柱は棟木まで伸ばします（棟持ち柱）。長くなるので、柱の小径（令43条）に合う断面を選びます。1 本ごとは「架構の部材の断面」で。"));
  form->addRow(tr("棟持ち柱の断面"), ridgePost);
  auto* prefix = new QLineEdit(QString::fromStdString(role.value("mark_prefix", std::string("G"))), options);
  prefix->setObjectName(QStringLiteral("timberNoboriMarkPrefix"));
  prefix->setMaxLength(3);
  prefix->setValidator(new QRegularExpressionValidator(QRegularExpression(QStringLiteral("[A-Za-z]{1,3}")), prefix));
  QObject::connect(prefix, &QLineEdit::textEdited, prefix, [prefix](const QString& t) {
    const int at = prefix->cursorPosition();
    prefix->setText(t.toUpper());
    prefix->setCursorPosition(at);
  });
  prefix->setToolTip(tr("拾い出し・伏図の登り梁の符号の頭文字（G01・G02…）。図面ごとに選べます（英大文字 1〜3 字）。"));
  form->addRow(tr("符号の頭文字"), prefix);
  auto* picture = new QLabel(options);
  picture->setObjectName(QStringLiteral("timberNoboriPicture"));
  picture->setFixedSize(300, 120);  // the whole side view, never squeezed by the form
  form->addRow(picture);
  auto* note = new QLabel(tr("登り梁の上端は屋根の下面（野地の下）に合わせます。桁に載るには屋根を少し上げる必要があり、"
                             "プレビューの時に上げるかを聞きます。支え・水平構面・振れ止め・仕口は「架構チェック」の NOB の行で照らします"
                             "（行を押すと、その部材が 3D で光ります）。"),
                          options);
  note->setWordWrap(true);
  form->addRow(note);
  layout->addWidget(options);
  const auto sync = [=] {
    bool any = false;
    for (const auto& z : zones) any |= z.group->checkedId() == 1;
    options->setVisible(any);
    seat->setEnabled(eave->currentData().toString() == QStringLiteral("watariago"));
    const bool housed = eave->currentData().toString() == QStringLiteral("ookire");
    toEdge->setEnabled(!housed);
    armBox->setVisible(eave->currentData().toString() == QStringLiteral("arms"));
    projection->setEnabled(!housed && !toEdge->isChecked());
    picture->setPixmap(seatPicture(eave->currentData().toString(), toEdge->isChecked(), projection->value(),
                                   ridge->currentData().toString()));
  };
  for (const auto& z : zones) QObject::connect(z.group, &QButtonGroup::idClicked, box, sync);
  QObject::connect(eave, qOverload<int>(&QComboBox::currentIndexChanged), box, sync);
  QObject::connect(ridge, qOverload<int>(&QComboBox::currentIndexChanged), box, sync);
  QObject::connect(toEdge, &QCheckBox::toggled, box, sync);
  QObject::connect(projection, qOverload<int>(&QSpinBox::valueChanged), box, sync);
  sync();
  RoofFramingEditor editor;
  editor.widget = box;
  const json initialPurlins = spec.value("purlins", json());
  const bool hadFraming = initial.contains("roof_framing") && !initial.at("roof_framing").is_null();
  const bool hadOptions = initial.contains("noboribari") && !initial.at("noboribari").is_null();
  const bool hadSection = initial.value("sections", json::object()).contains("sloped_beam");
  const bool hadSway = initial.contains("roof_sway") && !initial.at("roof_sway").is_null();
  editor.markPrefix = [=]() -> std::string {
    bool any = false;
    for (const auto& z : zones) any |= z.group->checkedId() == 1;
    return any && prefix->hasAcceptableInput() ? prefix->text().toUpper().toStdString() : std::string();
  };
  editor.write = [=](json& inputs, bool replacing) {
    const QString main = zones[0].group->checkedId() == 1 ? QStringLiteral("noboribari") : QStringLiteral("wagoya");
    const QString lower = zones[1].group->checkedId() == 1 ? QStringLiteral("noboribari") : QStringLiteral("wagoya");
    const bool any = main == QStringLiteral("noboribari") || lower == QStringLiteral("noboribari");
    {  // lane sway1: written only when something is chosen (null when replacing a frame that had it)
      const std::string members = swayMembers->currentData().toString().toStdString();
      if (members != "none" || swayRoute->isChecked() || !swayOver->isChecked()) {
        json sway = {{"members", members}, {"when", swayOver->isChecked() ? "over600" : "all"}};
        sway["route"] = swayRoute->isChecked() ? json("notice691_3") : json(nullptr);
        if (!replacing && sway["route"].is_null()) sway.erase("route");
        inputs["roof_sway"] = sway;
      } else if (replacing && hadSway) {
        inputs["roof_sway"] = nullptr;
      }
    }
    if (!any) {
      if (replacing && hadFraming) inputs["roof_framing"] = nullptr;
      if (replacing && hadOptions) inputs["noboribari"] = nullptr;
      return;
    }
    if (main == lower) inputs["roof_framing"] = main.toStdString();
    else inputs["roof_framing"] = {{"main", main.toStdString()}, {"lower", lower.toStdString()}};
    json o = {{"spacing", spacing->value()},
              {"eave_joint", eave->currentData().toString().toStdString()},
              {"ridge_joint", ridge->currentData().toString().toStdString()}};
    if (eave->currentData().toString() == QStringLiteral("watariago")) o["seat_depth"] = seat->value();
    {  // lane refbuild5
      const bool arms = eave->currentData().toString() == QStringLiteral("arms");
      o["eave_arm_back"] = arms && armBack->value() >= 200 ? json(armBack->value()) : json(nullptr);
      o["eave_arm_hardware"] = arms && !armHardware->text().trimmed().isEmpty() ? json(armHardware->text().trimmed().toStdString()) : json(nullptr);
      const std::string chosen = armSection->currentData().toString().toStdString();
      if (arms && (chosen != armDefault || initialArm.toStdString() != armDefault)) {
        if (!inputs.contains("sections") || !inputs.at("sections").is_object()) inputs["sections"] = json::object();
        inputs["sections"]["eave_arm"] = chosen;
      }
    }
    if (!toEdge->isChecked() && eave->currentData().toString() != QStringLiteral("ookire")) o["eave_projection"] = projection->value();
    else if (replacing) o["eave_projection"] = nullptr;
    const QString p = purlins->currentData().toString();
    o["purlins"] = p == QStringLiteral("lines") ? initialPurlins : json(p.toStdString());
    o["eave_hardware"] = eaveHardware->text().trimmed().isEmpty() ? json(nullptr) : json(eaveHardware->text().trimmed().toStdString());
    o["ridge_hardware"] = ridgeHardware->text().trimmed().isEmpty() ? json(nullptr) : json(ridgeHardware->text().trimmed().toStdString());
    // lane nobori2: the defaults (hiuchi, true) are not written, as the other choices' are
    const QString dia = diaphragm->currentData().toString();
    o["diaphragm"] = dia == QStringLiteral("hiuchi") ? json(nullptr) : json(dia.toStdString());
    o["blocking"] = blocking->isChecked() ? json(nullptr) : json(false);
    o["ridge_post_section"] = ridgePost->currentData().toString().isEmpty() ? json(nullptr) : json(ridgePost->currentData().toString().toStdString());
    if (replacing) inputs["noboribari"] = o;  // merge-patched into the kept inputs
    else {
      json clean = json::object();
      for (const auto& [k, v] : o.items())
        if (!v.is_null()) clean[k] = v;
      inputs["noboribari"] = clean;
    }
    const std::string chosen = section->currentData().toString().toStdString();
    if (chosen != role.at("default_section").get<std::string>() || hadSection) {
      if (!inputs.contains("sections") || !inputs.at("sections").is_object()) inputs["sections"] = json::object();
      inputs["sections"]["sloped_beam"] = chosen;
    }
  };
  return editor;
}

}  // namespace sbr::app
