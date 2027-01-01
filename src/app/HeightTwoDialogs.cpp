// docs/lanes/height2.md (A4-3 の (1)(2)): two screens, opened from stage 10's rows.
// - 前面道路の区域（令132条）: a picture of the site with its roads and the zones coloured (the same colours as the 3D
//   view), each zone's roads and widths, the figures per road (路面の高さ・後退距離・反対側の公園など) and 令134条2項,
//   what is to be confirmed, and buttons to see it in 3D and to select the parts over the zoned road slant.
// - 日影規制（法56条の2）: the result in large words with its reason, the measured 軒の高さ・高さ・階数 (with a button
//   selecting the part that gives them), the ordinance's row, and the inputs it needs (容積率, the areas the region's
//   ordinance names) applied at once (one undo step each).
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

#include <cmath>

#include "NumberFields.h"  // lane persona1b (G-06)
#include "MeaningColors.h"
#include "MainWindow.h"
#include "Viewport.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Region.h"
#include "sbr/doc/RoadZones.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/ShadowRegulation.h"

namespace sbr::app {
namespace {
QString q(const std::string& s) { return QString::fromStdString(s); }
QString districtName(const std::string& code) {
  for (const auto& [c, name] : doc::heightDistrictChoices())
    if (c == code) return q(name);
  return q(code);
}
QColor zoneColor(std::size_t i, int alpha = 255) {
  const auto c = doc::roadZoneColor(i);
  return QColor(c[0], c[1], c[2], alpha);
}

// The site seen from above: the roads as grey strips with their names and widths, the zones in their colours with
// their names, the lines they are cut by.
class RoadZoneMap : public QWidget {
 public:
  explicit RoadZoneMap(QWidget* parent) : QWidget(parent) {
    setObjectName(QStringLiteral("roadZoneMap"));
    setMinimumSize(420, 320);
  }
  void set(std::vector<gp_Pnt> outline, std::vector<std::array<gp_Pnt, 4>> roads, std::vector<QString> roadNames,
           std::optional<doc::RoadZoning> zoning) {
    outline_ = std::move(outline);
    roads_ = std::move(roads);
    roadNames_ = std::move(roadNames);
    zoning_ = std::move(zoning);
    update();
  }

 protected:
  void paintEvent(QPaintEvent*) override {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), palette().base());
    if (outline_.empty()) {
      p.drawText(rect(), Qt::AlignCenter, tr("敷地境界がありません"));
      return;
    }
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
    const auto grow = [&](const gp_Pnt& v) {
      x0 = std::min(x0, v.X()), y0 = std::min(y0, v.Y()), x1 = std::max(x1, v.X()), y1 = std::max(y1, v.Y());
    };
    for (const auto& v : outline_) grow(v);
    for (const auto& r : roads_)
      for (const auto& v : r) grow(v);
    const double margin = 24, scale = std::min((width() - 2 * margin) / std::max(1.0, x1 - x0), (height() - 2 * margin) / std::max(1.0, y1 - y0));
    const double ox = (width() - (x1 - x0) * scale) / 2, oy = (height() - (y1 - y0) * scale) / 2;
    const auto at = [&](const gp_Pnt& v) { return QPointF(ox + (v.X() - x0) * scale, height() - oy - (v.Y() - y0) * scale); };
    const auto polygon = [&](const std::vector<gp_Pnt>& pts) {
      QPolygonF poly;
      for (const auto& v : pts) poly << at(v);
      return poly;
    };
    // The roads.
    QFont small = font();
    small.setPointSizeF(font().pointSizeF() * 0.9);
    for (std::size_t i = 0; i < roads_.size(); ++i) {
      const auto& r = roads_[i];
      p.setPen(QPen(QColor(150, 150, 150), 1));
      p.setBrush(QColor(225, 225, 225));
      p.drawPolygon(polygon({r[0], r[1], r[2], r[3]}));
      const QPointF mid = (at(r[0]) + at(r[1]) + at(r[2]) + at(r[3])) / 4;
      const QLineF run(at(r[0]), at(r[1]));
      double angle = -run.angle();
      if (angle < -90) angle += 180;
      if (angle > 90) angle -= 180;
      p.save();
      p.translate(mid);
      p.rotate(angle);
      p.setFont(small);
      p.setPen(Qt::black);
      p.drawText(QRectF(-200, -10, 400, 20), Qt::AlignCenter, roadNames_[i]);
      p.restore();
    }
    // The zones.
    if (zoning_) {
      for (std::size_t i = 0; i < zoning_->areas.size(); ++i) {
        p.setPen(Qt::NoPen);
        p.setBrush(zoneColor(i, 110));
        QPainterPath path;  // the zone's pieces as one shape (no seams between them)
        for (const auto& plan : zoning_->areas[i].plans) path.addPolygon(polygon(plan));
        p.drawPath(path.simplified());
      }
      p.setPen(QPen(QColor(60, 60, 60), 1.2, Qt::DashLine));
      for (const auto& l : zoning_->lines) p.drawLine(at(l[0]), at(l[1]));
      QFont bold = font();
      bold.setBold(true);
      p.setFont(bold);
      const QFontMetricsF metrics(bold);
      for (std::size_t i = 0; i < zoning_->areas.size(); ++i) {
        const auto& a = zoning_->areas[i];
        const QString name = q(a.name.substr(0, a.name.find("（")));
        const QPointF c = at(a.label);
        const QRectF box(c.x() - metrics.horizontalAdvance(name) / 2 - 6, c.y() - metrics.height() / 2 - 2,
                         metrics.horizontalAdvance(name) + 12, metrics.height() + 4);
        p.setPen(QPen(zoneColor(i).darker(150), 1.5));
        p.setBrush(QColor(255, 255, 255, 230));
        p.drawRoundedRect(box, 4, 4);
        p.setPen(QColor(20, 20, 20));
        p.drawText(box, Qt::AlignCenter, name);
      }
    }
    p.setPen(QPen(Qt::black, 2));
    p.setBrush(Qt::NoBrush);
    p.drawPolygon(polygon(outline_));
  }

 private:
  std::vector<gp_Pnt> outline_;
  std::vector<std::array<gp_Pnt, 4>> roads_;
  std::vector<QString> roadNames_;
  std::optional<doc::RoadZoning> zoning_;
};

}  // namespace

void MainWindow::showRoadZonesDialog() {
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("roadZonesDialog"));
  dialog.setWindowTitle(tr("前面道路の区域（令132条）"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* state = new QLabel(&dialog);
  state->setObjectName(QStringLiteral("roadZonesState"));
  state->setWordWrap(true);
  layout->addWidget(state);
  auto* top = new QHBoxLayout;
  auto* map = new RoadZoneMap(&dialog);
  top->addWidget(map, 3);
  auto* legend = new QLabel(&dialog);
  legend->setObjectName(QStringLiteral("roadZonesLegend"));
  legend->setWordWrap(true);
  legend->setAlignment(Qt::AlignTop | Qt::AlignLeft);
  legend->setTextFormat(Qt::RichText);
  top->addWidget(legend, 2);
  layout->addLayout(top, 1);
  auto* reviews = new QLabel(&dialog);
  reviews->setObjectName(QStringLiteral("roadZonesReviews"));
  reviews->setWordWrap(true);
  layout->addWidget(reviews);

  auto* inputsBox = new QGroupBox(tr("道路ごとの値（変えるとすぐ反映、1 回ずつ Ctrl+Z で戻せます）"), &dialog);
  auto* inputsLayout = new QVBoxLayout(inputsBox);
  auto* roadsTable = new QTableWidget(0, 4, inputsBox);
  roadsTable->setObjectName(QStringLiteral("roadZonesRoads"));
  roadsTable->setHorizontalHeaderLabels({tr("道路"), tr("路面の中心の高さ（敷地から mm）"), tr("後退距離（m）"), tr("反対側の公園・水面など（m）")});
  roadsTable->verticalHeader()->hide();
  roadsTable->horizontalHeader()->setStretchLastSection(true);
  inputsLayout->addWidget(roadsTable);
  auto* park = new QCheckBox(tr("令134条2項を使う（反対側に公園・水面などがある道路を基準に区域を取る）"), inputsBox);
  park->setObjectName(QStringLiteral("roadZonesPark134"));
  inputsLayout->addWidget(park);
  layout->addWidget(inputsBox);

  auto* buttonsRow = new QHBoxLayout;
  auto* conditions = new QPushButton(tr("合成する条件を開く…"), &dialog);
  conditions->setObjectName(QStringLiteral("roadZonesConditions"));
  auto* show3d = new QPushButton(tr("3D で区域と制限面を見る"), &dialog);
  show3d->setObjectName(QStringLiteral("roadZonesShow3d"));
  auto* selectOver = new QPushButton(&dialog);
  selectOver->setObjectName(QStringLiteral("roadZonesSelectOver"));
  buttonsRow->addWidget(conditions);
  buttonsRow->addWidget(show3d);
  buttonsRow->addWidget(selectOver);
  buttonsRow->addStretch(1);
  layout->addLayout(buttonsRow);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  layout->addWidget(buttons);

  std::vector<doc::ObjectId> over;
  bool filling = false;
  std::function<void()> refresh;
  auto later = [&dialog, &refresh] { QTimer::singleShot(0, &dialog, [&refresh] { refresh(); }); };
  // Applies the table's figures to the stored study (one undo step).
  auto apply = [&, later] {
    if (filling) return;
    auto study = doc::savedHeightStudy(modeler_.document());
    if (!study) return;
    study->roads.clear();
    for (int row = 0; row < roadsTable->rowCount(); ++row) {
      doc::HeightStudyRoad r;
      r.road = static_cast<std::size_t>(roadsTable->item(row, 0)->data(Qt::UserRole).toInt());
      if (auto* z = qobject_cast<QLineEdit*>(roadsTable->cellWidget(row, 1)); z && !z->text().trimmed().isEmpty()) {
        bool ok = false;
        const double v = z->text().toDouble(&ok);
        if (!ok) {  // lane mcpaudit2: a word took the height away without a word
          reportError(tr("道路 %1 の路面の高さ「%2」は数（mm）で入れます").arg(row + 1).arg(z->text().trimmed()));
          later();
          return;
        }
        r.roadZMm = study->groundZMm + v;
      }
      if (auto* s = qobject_cast<QDoubleSpinBox*>(roadsTable->cellWidget(row, 2))) r.setbackMm = s->value() * 1000;
      if (auto* p = qobject_cast<QDoubleSpinBox*>(roadsTable->cellWidget(row, 3))) r.parkMm = p->value() * 1000;
      if (r.road == 0) r.setbackMm = 0, r.roadZMm.reset();
      if (r.roadZMm || r.setbackMm > 0 || r.parkMm > 0) study->roads.push_back(r);
    }
    study->park134 = park->isChecked();
    if (report(modeler_.setHeightStudyText(doc::heightStudyText(modeler_.document(), *study)))) {
      setStatus(tr("道路ごとの値を変えました（Ctrl+Z で戻せます）"));
      refreshPanels();
    }
    later();
  };
  refresh = [&, later] {
    filling = true;
    const doc::Document& document = modeler_.document();
    const auto study = doc::savedHeightStudy(document);
    std::vector<doc::ObjectId> parts;
    for (const doc::Object& o : document.objects()) {
      const auto k = o.attributes.find("kind");
      if (k != o.attributes.end() && (k->second == "wall" || k->second == "roof" || k->second == "balcony" || k->second == "canopy" ||
                                      k->second == "baywindow") &&  // lane baywindow
          !o.shape.IsNull() && document.isVisible(o.id))
        parts.push_back(o.id);
    }
    std::optional<doc::CombinedHeightComparison> comparison;
    if (study && !parts.empty())
      if (auto c = doc::compareCombinedHeight(document, *study, parts)) comparison = std::move(c.value());
    const doc::PermitCheck check = doc::roadZonesPermitCheck(document, study, comparison ? &*comparison : nullptr);
    over = check.targets;
    state->setText(tr("<b>%1</b>　%2").arg(q(check.state).toHtmlEscaped(),
                                          q(check.details.substr(0, check.details.find('\n'))).toHtmlEscaped()));
    std::optional<doc::RoadZoning> zoning;
    if (study)
      if (auto z = doc::roadZoning(document, *study)) zoning = std::move(z.value());
    // The picture: the outline, each road as a strip outside its edge, the zones.
    std::vector<gp_Pnt> outline;
    std::vector<std::array<gp_Pnt, 4>> roads;
    std::vector<QString> names;
    const auto& site = document.settings().siteBoundary;
    if (site)
      if (const auto geometry = document.siteBoundaryGeometry(site->outline)) {
        outline = geometry->vertices;
        std::size_t index = 0;
        for (const auto& e : document.siteRoadEdges(*geometry)) {
          index = e.first ? 0 : static_cast<std::size_t>(e.road - site->otherRoads.data()) + 1;
          gp_Vec along(e.edge[0], e.edge[1]);
          along.SetZ(0);
          if (along.Magnitude() < 1) continue;
          gp_Vec out(along.Y(), -along.X(), 0);
          out.Normalize();
          const gp_Pnt mid((e.edge[0].XYZ() + e.edge[1].XYZ()) / 2);
          // Outward: away from the outline's average point.
          gp_XYZ centre(0, 0, 0);
          for (const auto& v : outline) centre += v.XYZ();
          centre /= static_cast<double>(outline.size());
          if (out.Dot(gp_Vec(gp_Pnt(centre), mid)) < 0) out.Reverse();
          const double w = e.road->widthMm > 0 ? e.road->widthMm : 4000.0;
          roads.push_back({e.edge[0], e.edge[1], e.edge[1].Translated(out * w), e.edge[0].Translated(out * w)});
          QString name = tr("道路%1").arg(index + 1);
          if (zoning)
            for (const auto& r : zoning->roads)
              if (r.index == index) name = q(r.name);
          names.push_back(name + QStringLiteral("　") +
                          (e.road->widthMm > 0 ? tr("%1 m").arg(e.road->widthMm / 1000, 0, 'f', 2) : tr("幅員未入力")));
        }
      }
    map->set(outline, roads, names, zoning);
    QString legendText;
    if (zoning)
      for (std::size_t i = 0; i < zoning->areas.size(); ++i) {
        const auto& a = zoning->areas[i];
        legendText += QStringLiteral("<p><span style='background:%1'>&nbsp;&nbsp;&nbsp;&nbsp;</span>&nbsp;<b>%2</b>&nbsp;&nbsp;%3<br>%4</p>")
                          .arg(zoneColor(i).name(), q(a.name).toHtmlEscaped(), tr("%1 ㎡").arg(a.areaMm2 / 1e6, 0, 'f', 1),
                               tr("使う道路：") + q(a.uses).toHtmlEscaped());
      }
    else
      legendText = tr("区域はまだありません。");
    legend->setText(legendText);
    QString reviewText;
    if (const auto status = doc::heightStudyStatus(document); !study && status.stale())
      reviewText = q(status.issue);  // docs/lanes/heightstale.md
    else if (!study || !study->road)
      reviewText = tr("高さの検討に道路斜線の値がありません。「合成する条件を開く」で道路斜線（勾配・幅員・適用距離など）を入れると、区域に分けます。");
    else if (!zoning)
      reviewText = q(check.details.substr(0, check.details.find('\n')));
    else
      for (const auto& r : zoning->reviews) reviewText += (reviewText.isEmpty() ? QString() : QStringLiteral("\n")) + tr("要確認：") + q(r);
    reviews->setText(reviewText);
    // The figures per road (road 1's level and setback are the road slant's own: shown, not edited here).
    roadsTable->setRowCount(0);
    inputsBox->setEnabled(zoning.has_value());
    if (zoning) {
      for (const auto& r : zoning->roads) {
        const int row = roadsTable->rowCount();
        roadsTable->insertRow(row);
        auto* name = new QTableWidgetItem(q(r.name) + tr("　%1 m").arg(r.widthMm / 1000, 0, 'f', 2));
        name->setData(Qt::UserRole, static_cast<int>(r.index));
        name->setFlags(name->flags() & ~Qt::ItemIsEditable);
        roadsTable->setItem(row, 0, name);
        auto* level = new QLineEdit(roadsTable);
        level->setObjectName(QStringLiteral("roadZonesLevel_%1").arg(r.index + 1));
        if (r.index == 0 || r.roadZGiven) level->setText(QString::number(std::llround(r.roadZMm - study->groundZMm)));
        level->setPlaceholderText(tr("道路1 と同じ"));
        level->setEnabled(r.index != 0);
        if (r.index == 0) level->setToolTip(tr("道路1 の高さは道路斜線の値（合成する条件）から決まります"));
        roadsTable->setCellWidget(row, 1, level);
        auto* setback = new NumberSpinBox(NumberSpinBox::Kind::Plain, roadsTable);
        setback->setObjectName(QStringLiteral("roadZonesSetback_%1").arg(r.index + 1));
        setback->setRange(0, 50);
        setback->setDecimals(2);
        setback->setValue(r.setbackMm / 1000);
        setback->setEnabled(r.index != 0);
        roadsTable->setCellWidget(row, 2, setback);
        auto* parkWidth = new NumberSpinBox(NumberSpinBox::Kind::Plain, roadsTable);
        parkWidth->setObjectName(QStringLiteral("roadZonesPark_%1").arg(r.index + 1));
        parkWidth->setRange(0, 200);
        parkWidth->setDecimals(2);
        parkWidth->setValue(r.parkMm / 1000);
        roadsTable->setCellWidget(row, 3, parkWidth);
        connect(level, &QLineEdit::editingFinished, &dialog, apply);
        connect(setback, &QDoubleSpinBox::editingFinished, &dialog, apply);
        connect(parkWidth, &QDoubleSpinBox::editingFinished, &dialog, apply);
      }
      park->setChecked(zoning->park134 || (study && study->park134));
    }
    roadsTable->resizeColumnsToContents();
    show3d->setEnabled(zoning.has_value());
    selectOver->setText(over.empty() ? tr("超える部分はありません") : tr("区域ごとの道路斜線を超える部分 %1 を選ぶ").arg(over.size()));
    selectOver->setEnabled(!over.empty());
    filling = false;
  };
  connect(park, &QCheckBox::toggled, &dialog, [apply] { apply(); });
  connect(conditions, &QPushButton::clicked, &dialog, [this, later] {
    showCombinedHeightDialog();
    later();
  });
  connect(show3d, &QPushButton::clicked, &dialog, [this, &dialog] {
    const auto study = doc::savedHeightStudy(modeler_.document());
    if (!study) return;
    const auto preview = doc::heightLimitPreview(modeler_.document(), *study);
    if (!report(preview ? Status::success() : Status::failure(preview.error()))) return;
    viewport_->setCombinedHeightSurface(*preview);
    viewport_->setStandardView(Viewport::StandardView::Iso);
    QString names;
    for (const auto& n : preview->roadZoneNames) names += (names.isEmpty() ? QString() : QStringLiteral("／")) + q(n);
    setStatus(tr("高さ制限の合成と前面道路の区域：%1").arg(names));
    dialog.accept();
  });
  connect(selectOver, &QPushButton::clicked, &dialog, [this, &over, &dialog] {
    setSelection(over);
    setStatus(tr("区域ごとの道路斜線を超える部分を選びました"));
    dialog.accept();
  });
  refresh();
  dialog.resize(980, 720);
  dialog.exec();
}

void MainWindow::showShadowConditionsDialog() {
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("shadowDialog"));
  dialog.setWindowTitle(tr("日影規制（法56条の2）"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* result = new QLabel(&dialog);
  result->setObjectName(QStringLiteral("shadowResult"));
  result->setWordWrap(true);
  layout->addWidget(result);
  auto* measure = new QLabel(&dialog);
  measure->setObjectName(QStringLiteral("shadowMeasure"));
  measure->setWordWrap(true);
  auto* measureRow = new QHBoxLayout;
  measureRow->addWidget(measure, 1);
  auto* selectParts = new QPushButton(tr("測った部材を選ぶ"), &dialog);
  selectParts->setObjectName(QStringLiteral("shadowSelectParts"));
  measureRow->addWidget(selectParts);
  layout->addLayout(measureRow);

  auto* inputsBox = new QGroupBox(tr("条例の表を引く値（変えるとすぐ反映、1 回ずつ Ctrl+Z で戻せます）"), &dialog);
  auto* form = new QFormLayout(inputsBox);
  auto* zoneRow = new QHBoxLayout;
  auto* zone = new QLabel(inputsBox);
  zone->setObjectName(QStringLiteral("shadowZone"));
  auto* editConditions = new QPushButton(tr("高さ制限の条件を編集…"), inputsBox);
  editConditions->setObjectName(QStringLiteral("shadowEditConditions"));
  zoneRow->addWidget(zone, 1);
  zoneRow->addWidget(editConditions);
  form->addRow(tr("用途地域・高度地区"), zoneRow);
  auto* ratio = new QSpinBox(inputsBox);
  ratio->setObjectName(QStringLiteral("shadowFar"));
  ratio->setRange(0, 2000);
  ratio->setSingleStep(10);
  ratio->setSuffix(QStringLiteral(" %"));
  ratio->setSpecialValueText(tr("未入力"));
  form->addRow(tr("容積率（都市計画）"), ratio);
  auto* excluded = new QComboBox(inputsBox);
  excluded->setObjectName(QStringLiteral("shadowExcluded"));
  excluded->addItem(tr("未回答（当たらないとして見る）"), QString());
  excluded->addItem(tr("当たらない"), QStringLiteral("no"));
  excluded->addItem(tr("当たる（対象区域の外）"), QStringLiteral("yes"));
  form->addRow(tr("条例で対象区域から除く区域"), excluded);
  // Lane decided1 (lawsafe1 S11): what the region's own ordinance asks (川崎市: the side of the 東急東横線) had no place here.
  std::map<std::string, QComboBox*> regionInputs;
  if (const doc::Region* asking = doc::ordinanceRegionOf(modeler_.document()))
    for (const std::string& key : asking->shadow.inputs) {
      const doc::ShadowInputWords words = doc::shadowInputWords(key);
      if (words.answers.empty()) continue;
      auto* box = new QComboBox(inputsBox);
      box->setObjectName(QStringLiteral("shadowInput_") + q(key));
      box->addItem(tr("未回答"), QString());
      for (const auto& [value, name] : words.answers) box->addItem(q(name), q(value));
      auto* ask = new QLabel(q(words.ask), inputsBox);
      ask->setWordWrap(true);
      form->addRow(ask, box);
      regionInputs[key] = box;
    }
  auto* source = new QLineEdit(inputsBox);
  source->setObjectName(QStringLiteral("shadowSource"));
  source->setPlaceholderText(tr("都市計画図・地区計画の確認など"));
  form->addRow(tr("確認資料"), source);
  layout->addWidget(inputsBox);
  auto* areasTable = new QTableWidget(0, 3, &dialog);
  areasTable->setObjectName(QStringLiteral("shadowAreas"));
  areasTable->setHorizontalHeaderLabels({tr("条例の例外"), tr("区域（条例の字のまま）"), tr("敷地は当たるか")});
  areasTable->verticalHeader()->hide();
  areasTable->horizontalHeader()->setStretchLastSection(false);
  areasTable->setWordWrap(true);
  layout->addWidget(areasTable);
  auto* details = new QLabel(&dialog);
  details->setObjectName(QStringLiteral("shadowDetails"));
  details->setWordWrap(true);
  details->setTextInteractionFlags(Qt::TextSelectableByMouse);
  layout->addWidget(details, 1);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  layout->addWidget(buttons);

  bool filling = false;
  std::vector<doc::ObjectId> targets;
  std::function<void()> refresh;
  auto later = [&dialog, &refresh] { QTimer::singleShot(0, &dialog, [&refresh] { refresh(); }); };
  auto apply = [&, later] {
    if (filling) return;
    doc::ShadowConditions c = doc::shadowConditions(modeler_.document());
    c.farPercent = ratio->value();
    c.excluded = excluded->currentData().toString().toStdString();
    c.source = source->text().trimmed().toStdString();
    for (const auto& [key, box] : regionInputs) {
      const std::string answer = box->currentData().toString().toStdString();
      if (answer.empty()) c.inputs.erase(key);
      else c.inputs[key] = answer;
    }
    for (int row = 0; row < areasTable->rowCount(); ++row)
      if (auto* box = qobject_cast<QComboBox*>(areasTable->cellWidget(row, 2))) {
        const std::string article = areasTable->item(row, 0)->text().toStdString();
        const std::string answer = box->currentData().toString().toStdString();
        if (answer.empty()) c.areas.erase(article);
        else c.areas[article] = answer;
      }
    if (report(doc::setShadowConditions(modeler_, c))) {
      setStatus(tr("日影規制の条件を変えました（Ctrl+Z で戻せます）"));
      refreshPanels();
    }
    later();
  };
  refresh = [&] {
    filling = true;
    const doc::Document& document = modeler_.document();
    const doc::ShadowRegulationResult r = doc::shadowRegulationCheck(document);
    // 対象 is not 「足りない」: a study is needed, the person's to do.
    const Meaning meaning = r.result == "対象外" ? Meaning::Aside : Meaning::Attention;
    result->setText(QStringLiteral("<span style='font-size:16pt; font-weight:bold; color:%1'>%2</span><br>%3")
                        .arg(meaningText(meaning).name(), marked(meaning, q(r.state)).toHtmlEscaped(), q(r.summary).toHtmlEscaped()));
    const auto& m = r.measure;
    measure->setText(tr("軒の高さ %1・高さ %2・地階を除く階数 %3（%4から）")
                         .arg(m.eaveMm ? tr("%1 m").arg(*m.eaveMm / 1000, 0, 'f', 2) : tr("未測定"),
                              m.heightMm ? tr("%1 m").arg(*m.heightMm / 1000, 0, 'f', 2) : tr("未測定"))
                         .arg(m.storeys)
                         .arg(q(m.groundName)));
    targets = r.targets;
    selectParts->setEnabled(!targets.empty());
    const auto conditions = doc::siteHeightConditions(document);
    zone->setText((r.zoneName.empty() ? tr("用途地域 未入力") : q(r.zoneName)) + QStringLiteral("・") +
                  (conditions.district.empty() ? tr("高度地区 未入力") : districtName(conditions.district)) +
                  (r.regionName.empty() ? QString() : tr("（%1）").arg(q(r.regionName))));
    const doc::ShadowConditions c = doc::shadowConditions(document);
    ratio->setValue(c.farPercent);
    excluded->setCurrentIndex(std::max(0, excluded->findData(q(c.excluded))));
    source->setText(q(c.source));
    for (const auto& [key, box] : regionInputs) {
      const auto given = c.inputs.find(key);
      box->setCurrentIndex(given == c.inputs.end() ? 0 : std::max(0, box->findData(q(given->second))));
    }
    const doc::Region* region = doc::ordinanceRegionOf(document);
    excluded->setToolTip(region ? q(region->shadow.excludedNote) : QString());
    inputsBox->setEnabled(document.settings().siteBoundary.has_value());
    areasTable->setRowCount(0);
    for (const auto& k : r.candidates) {
      const int row = areasTable->rowCount();
      areasTable->insertRow(row);
      auto* article = new QTableWidgetItem(q(k.article));
      article->setFlags(article->flags() & ~Qt::ItemIsEditable);
      areasTable->setItem(row, 0, article);
      QString what = q(k.area);
      if (k.kind == "item") what += tr("（当たれば%1号）").arg(k.item == 1 ? tr("（一）") : k.item == 2 ? tr("（二）") : tr("（三）"));
      if (k.kind == "plane") what += tr("（当たれば測定面 %1 m）").arg(k.planeM);
      if (k.kind == "add") what += tr("（当たれば対象区域）");
      if (k.kind == "exclude") what += tr("（当たれば対象区域の外）");
      auto* area = new QTableWidgetItem(what);
      area->setFlags(area->flags() & ~Qt::ItemIsEditable);
      areasTable->setItem(row, 1, area);
      auto* answer = new QComboBox(areasTable);
      answer->setObjectName(QStringLiteral("shadowArea_%1").arg(row));
      answer->addItem(k.area.find("の全域") != std::string::npos ? tr("全域なので当たる") : tr("未回答"), QString());
      answer->addItem(tr("当たる"), QStringLiteral("yes"));
      answer->addItem(tr("当たらない"), QStringLiteral("no"));
      answer->setCurrentIndex(std::max(0, answer->findData(q(k.answer))));
      areasTable->setCellWidget(row, 2, answer);
      connect(answer, &QComboBox::currentIndexChanged, &dialog, apply);
    }
    areasTable->setVisible(!r.candidates.empty());
    areasTable->resizeColumnsToContents();
    areasTable->resizeRowsToContents();
    QString lines;
    for (std::size_t i = 1; i < r.lines.size(); ++i)
      if (r.lines[i].rfind("測った値", 0) != 0) lines += (lines.isEmpty() ? QString() : QStringLiteral("\n")) + q(r.lines[i]);
    details->setText(lines);
    filling = false;
  };
  connect(ratio, &QSpinBox::editingFinished, &dialog, apply);
  connect(excluded, &QComboBox::currentIndexChanged, &dialog, apply);
  connect(source, &QLineEdit::editingFinished, &dialog, apply);
  for (const auto& [key, box] : regionInputs) connect(box, &QComboBox::currentIndexChanged, &dialog, apply);
  connect(editConditions, &QPushButton::clicked, &dialog, [this, later] {
    showSiteHeightConditionsDialog();
    later();
  });
  connect(selectParts, &QPushButton::clicked, &dialog, [this, &targets, &dialog] {
    setSelection(targets);
    setStatus(tr("軒の高さ・高さを測った部材を選びました"));
    dialog.accept();
  });
  refresh();
  dialog.resize(860, 640);
  dialog.exec();
}

}  // namespace sbr::app
