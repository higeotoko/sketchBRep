// A6-2 (docs/lanes/drawsmall.md): 図面のペン on the screen. The 断熱ライン's colour and width (the line the 断熱範囲図 draw
// along the insulation, unbroken): a colour button and its #RRGGBB, the width in mm on paper, a sample drawn as it will
// print. OK keeps it with the project (Modeler::setInsulationLinePen, one undo step); 既定に戻す puts the default back.
#include "NumberFields.h"  // lane persona1b (G-06)
#include "UndoStep.h"
#include "StatusGuide.h"  // lane uifix3: 「くわしく」
#include "MeaningColors.h"
#include "MainWindow.h"

#include <QColorDialog>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QVBoxLayout>

#include <cmath>
#include <map>
#include <vector>

#include "sbr/doc/DrawingStyle.h"

namespace sbr::app {

void MainWindow::showDrawingPenDialog() {
  const doc::LinePen now = doc::insulationLinePen(modeler_.document());
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("drawingPenDialog"));
  dialog.setWindowTitle(tr("図面のペン（断熱ライン・字の高さ・引出線の角度）"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* head = new DetailNote(tr("図面一式の、断熱ライン・字の高さ・引出線の角度を決めます。"),
                             tr("断熱ライン：断熱範囲図（平面・断面）に、断熱材の位置を一続きの太線で描きます（熊本県の省エネ仕様基準適合説明図の記載例のとおり）。その線の色と太さ（紙の上の mm）です。\n結果は図面一式を描き直すと見えます。案件に保存され、元に戻せます。"));
  layout->addWidget(head);
  auto* form = new QFormLayout;
  auto* colorRow = new QHBoxLayout;
  auto* colorButton = new QPushButton(&dialog);
  colorButton->setObjectName(QStringLiteral("drawingPenColorButton"));
  colorButton->setFixedWidth(48);
  auto* colorText = new QLineEdit(QString::fromStdString(doc::rgbText(now.rgb)), &dialog);
  colorText->setObjectName(QStringLiteral("drawingPenColor"));
  colorText->setMaxLength(7);
  colorRow->addWidget(colorButton);
  colorRow->addWidget(colorText);
  form->addRow(tr("色"), colorRow);
  auto* width = new NumberSpinBox(NumberSpinBox::Kind::Plain, &dialog);
  width->setObjectName(QStringLiteral("drawingPenWidth"));
  width->setRange(doc::kLinePenMinWidth, doc::kLinePenMaxWidth);
  width->setDecimals(2);
  width->setSingleStep(0.05);
  width->setSuffix(tr(" mm"));
  width->setValue(now.width);
  form->addRow(tr("太さ（紙の上）"), width);
  layout->addLayout(form);
  // Lane hdraw (docs/406 その 12 の 2): the words' heights by kind (mm on paper), kept with the project too.
  auto* textHead = new QLabel(tr("図の字の高さ（紙の上の mm。1.8〜7.0）"));
  layout->addWidget(textHead);
  auto* textForm = new QFormLayout;
  const doc::TextHeights heightsNow = doc::textHeights(modeler_.document());
  std::vector<std::pair<std::string, QDoubleSpinBox*>> heightBoxes;
  for (const auto& [key, label] : doc::textHeightKinds()) {
    auto* box = new NumberSpinBox(NumberSpinBox::Kind::Plain, &dialog);
    box->setObjectName(QStringLiteral("textHeight_%1").arg(QString::fromStdString(key)));
    box->setRange(doc::kTextMinHeight, doc::kTextMaxHeight);
    box->setDecimals(1);
    box->setSingleStep(0.1);
    box->setSuffix(tr(" mm"));
    box->setValue(doc::textHeightOf(heightsNow, key));
    textForm->addRow(QString::fromStdString(label), box);
    heightBoxes.emplace_back(key, box);
  }
  // Lane hdraw: the leaders' slant, one of a few angles.
  auto* angle = new QComboBox(&dialog);
  angle->setObjectName(QStringLiteral("leaderAngle"));
  for (const int a : doc::leaderAngles()) angle->addItem(tr("%1°").arg(a), a);
  angle->setCurrentIndex(angle->findData(doc::leaderAngle(modeler_.document())));
  angle->setToolTip(tr("引出線（指す点から斜めに出て、折れて水平に字へ行く線）の斜めの角度。レベルの字・動かした注などにそろえて使います"));
  textForm->addRow(tr("引出線の角度"), angle);
  layout->addLayout(textForm);
  auto* sample = new QLabel(&dialog);
  sample->setObjectName(QStringLiteral("drawingPenSample"));
  sample->setMinimumHeight(40);
  layout->addWidget(sample);
  auto* error = new QLabel(&dialog);
  error->setObjectName(QStringLiteral("drawingPenError"));
  showMeaning(error, Meaning::Bad);
  layout->addWidget(error);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("この設定にする"));
  auto* reset = buttons->addButton(tr("既定に戻す"), QDialogButtonBox::ResetRole);
  reset->setObjectName(QStringLiteral("drawingPenDefault"));
  layout->addWidget(buttons);

  const auto current = [&]() -> std::optional<int> {
    const auto rgb = doc::rgbFromText(colorText->text().trimmed().toStdString());
    if (!rgb) return std::nullopt;
    return *rgb;
  };
  const auto refresh = [&] {
    const auto rgb = current();
    buttons->button(QDialogButtonBox::Ok)->setEnabled(rgb.has_value());
    error->setText(rgb ? QString() : tr("色は #RRGGBB（例：#0000FF）で入れます"));
    const QColor c = rgb ? QColor((*rgb >> 16) & 0xFF, (*rgb >> 8) & 0xFF, *rgb & 0xFF) : QColor(Qt::gray);
    colorButton->setStyleSheet(QStringLiteral("background: %1").arg(c.name()));
    // The sample at the size it prints at on the screen's 96 dpi (mm -> px), on a wall's outline.
    QPixmap picture(320, 40);
    picture.fill(Qt::white);
    QPainter p(&picture);
    p.setRenderHint(QPainter::Antialiasing);
    const double px = 96.0 / 25.4;
    p.setPen(QPen(Qt::black, 0.5 * px * 0.5));
    p.drawLine(QPointF(10, 12), QPointF(310, 12));
    p.drawLine(QPointF(10, 28), QPointF(310, 28));
    QPen line(c, std::max(1.0, width->value() * px));
    line.setCapStyle(Qt::FlatCap);
    p.setPen(line);
    p.drawLine(QPointF(10, 20), QPointF(310, 20));
    p.end();
    sample->setPixmap(picture);
  };
  QObject::connect(colorText, &QLineEdit::textChanged, &dialog, [&] { refresh(); });
  QObject::connect(width, &QDoubleSpinBox::valueChanged, &dialog, [&] { refresh(); });
  QObject::connect(colorButton, &QPushButton::clicked, &dialog, [&] {
    const auto rgb = current().value_or(doc::kInsulationLineRgb);
    const QColor chosen = QColorDialog::getColor(QColor((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF), &dialog, tr("断熱ラインの色"));
    if (chosen.isValid()) colorText->setText(chosen.name().toUpper());
  });
  QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  bool backToDefault = false;
  QObject::connect(reset, &QPushButton::clicked, &dialog, [&] {
    backToDefault = true;
    dialog.accept();
  });
  refresh();
  if (dialog.exec() != QDialog::Accepted) return;
  const auto rgb = current();
  UndoStep step(modeler_, "Drawing Pen");  // lane mcpaudit2: the heights, the leaders' angle and the pen of one OK
  // Lane hdraw: the heights, those changed only (one undo step of their own); 既定に戻す puts them back too.
  {
    std::map<std::string, double> changed;
    for (const auto& [key, box] : heightBoxes)
      if (std::abs(box->value() - doc::textHeightOf(heightsNow, key)) > 1e-9) changed[key] = box->value();
    const Status heights = backToDefault ? modeler_.setTextHeights({}, true) : changed.empty() ? Status::success() : modeler_.setTextHeights(changed);
    if (!heights) {
      reportError(QString::fromStdString(heights.message()));
      return;
    }
    const int chosenAngle = backToDefault ? 0 : angle->currentData().toInt();
    if (chosenAngle != doc::leaderAngle(modeler_.document()) || backToDefault) {
      const Status a = modeler_.setLeaderAngle(chosenAngle);
      if (!a) {
        reportError(QString::fromStdString(a.message()));
        return;
      }
    }
  }
  const Status done = backToDefault ? modeler_.setInsulationLinePen(std::nullopt)
                                    : rgb ? modeler_.setInsulationLinePen(std::make_pair(*rgb, width->value()))
                                          : Status::failure("色は #RRGGBB で入れます");
  if (!done) {
    reportError(QString::fromStdString(done.message()));
    return;
  }
  step.keep();
  const doc::LinePen after = doc::insulationLinePen(modeler_.document());
  setStatus(tr("断熱ラインのペン：%1・%2 mm").arg(QString::fromStdString(doc::rgbText(after.rgb))).arg(after.width, 0, 'f', 2));
}

}  // namespace sbr::app
