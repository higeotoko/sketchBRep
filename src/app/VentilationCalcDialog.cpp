// A2-6 (docs/lanes/vent3.md): 換気能力の計算 on the screen. The ventilation unit of a room (its fan_unit name): its fans
// (name, 給気機／排気機, design airflow, duct or none, the P-Q points and their source) and the parts of each fan's longest
// way (直管部 in m, 曲がり・端末・諸機器 in pieces, each with its loss at the design airflow and its source). What it
// works out shows as it is typed; OK keeps it on every room of the unit (doc::setVentilationCalc, one undo step).
#include "MainWindow.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>

#include <nlohmann/json.hpp>

#include "Messages.h"
#include "TableColumns.h"  // docs/lanes/uifix.md
#include "sbr/doc/Schedules.h"
#include "sbr/doc/VentilationCalc.h"

namespace sbr::app {
namespace {
using json = nlohmann::json;

// "q:p q:p ..." (m3/h : Pa; spaces, commas, 、 or ; between points).
QString pqToText(const std::vector<std::pair<double, double>>& pq) {
  QStringList parts;
  for (const auto& [q, p] : pq) parts << QStringLiteral("%1:%2").arg(q).arg(p);
  return parts.join(QLatin1Char(' '));
}
bool pqFromText(const QString& text, json& out, QString& error) {
  out = json::array();
  const QStringList parts =
      QString(text).replace(QChar(0xFF1A), QLatin1Char(':')).split(QRegularExpression(QStringLiteral("[\\s,;、]+")), Qt::SkipEmptyParts);
  for (const QString& part : parts) {
    const QStringList qp = part.split(QLatin1Char(':'));
    bool okQ = false, okP = false;
    const double q = qp.size() == 2 ? qp[0].toDouble(&okQ) : 0.0, p = qp.size() == 2 ? qp[1].toDouble(&okP) : 0.0;
    if (!okQ || !okP) {
      error = QObject::tr("P-Q の点は「風量:静圧」を空白で区切って書きます（例：0:150 60:110 120:0）。読めない所：%1").arg(part);
      return false;
    }
    out.push_back({q, p});
  }
  return true;
}

const char* const kKinds[] = {"straight", "bend", "terminal", "device", "other"};

QComboBox* kindBox(const std::string& now) {
  auto* box = new QComboBox;
  for (const char* k : kKinds) box->addItem(QString::fromStdString(doc::ventLossKindLabel(k)), QString::fromLatin1(k));
  box->setCurrentIndex(std::max(0, box->findData(QString::fromStdString(now))));
  return box;
}
QComboBox* roleBox(const std::string& now) {
  auto* box = new QComboBox;
  box->addItem(QObject::tr("排気機"), QStringLiteral("exhaust"));
  box->addItem(QObject::tr("給気機"), QStringLiteral("supply"));
  box->setCurrentIndex(std::max(0, box->findData(QString::fromStdString(now))));
  return box;
}
QString cell(QTableWidget* t, int row, int column) {
  const QTableWidgetItem* item = t->item(row, column);
  return item ? item->text().trimmed() : QString();
}
double number(QTableWidget* t, int row, int column, bool* ok) { return cell(t, row, column).toDouble(ok); }

}  // namespace

void MainWindow::showVentilationCalcDialog(const doc::ObjectId& room) {
  const doc::Document& document = modeler_.document();
  const doc::RoomRow* mine = nullptr;
  const doc::RoomSchedule schedule = doc::roomSchedule(document);
  for (const doc::RoomRow& r : schedule.rows)
    if (r.id == room) mine = &r;
  if (!mine) {
    reportError(tr("換気能力の計算は、室ツールで作った室から開きます"));
    return;
  }
  // The unit's rooms and Σ Vr as worked out now (the unit may not be listed yet: then its rooms by name).
  QString unitText = mine->fanUnit.empty() ? tr("換気設備の名前なし（この室だけ）") : tr("換気設備「%1」").arg(QString::fromStdString(mine->fanUnit));
  for (const doc::VentUnitCalc& u : doc::ventilationCapacityCalcs(document)) {
    if (std::find(u.rooms.begin(), u.rooms.end(), room) == u.rooms.end()) continue;
    QStringList lines;
    for (const auto& l : u.roomLines) lines << QString::fromStdString(l);
    unitText += tr("\nまかなう居室：%1\n必要有効換気量の合計：%2")
                    .arg(lines.isEmpty() ? tr("なし") : lines.join(QStringLiteral("、")),
                         u.required ? tr("%1 m³/h").arg(*u.required, 0, 'f', 1) : tr("未評価"));
  }
  const doc::VentilationCalc given = doc::ventilationCalcOf(document, room).value_or(doc::VentilationCalc{});

  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("ventilationCalcDialog"));
  dialog.setWindowTitle(tr("換気能力の計算（告示第274号 第1 一）"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* head = new QLabel(unitText + tr("\n\n送風機ごとに、設計風量・機器の静圧－風量（P-Q、機器の資料の値）と、最長の経路の部分を入れます。"
                                        "ダクトのある送風機は、設計風量での機器の静圧と全圧力損失（直管部・局部・諸機器その他）を、ダクトの無い"
                                        "壁付けの換気扇は開放状態（0 Pa）の風量を比べます（告示案への国交省の考え方：品確法の算定方法と同じ）。"
                                        "壁付けでも壁貫通管・屋外端末の損失を入れれば、設計風量での静圧と比べます（建研 第五章 付録 B.2）。"
                                        "圧力損失は設計風量の時の値を、資料から入れます。指数 n も入れると、運転点（P-Q と抵抗の交点）を参考に出します。"
                                        "同じ換気設備の室すべてに入ります。"));
  head->setObjectName(QStringLiteral("ventCalcHead"));
  head->setWordWrap(true);
  layout->addWidget(head);

  auto* fans = new QTableWidget(0, 6, &dialog);
  fans->setObjectName(QStringLiteral("ventCalcFans"));
  fans->setHorizontalHeaderLabels({tr("名前"), tr("給排気"), tr("設計風量 m³/h"), tr("ダクト"), tr("P-Q の点（風量:静圧 Pa）"), tr("P-Q の資料")});
  fans->horizontalHeader()->setStretchLastSection(true);
  const auto addFan = [fans](const doc::VentFan& f) {
    const int row = fans->rowCount();
    fans->insertRow(row);
    fans->setItem(row, 0, new QTableWidgetItem(QString::fromStdString(f.name)));
    fans->setCellWidget(row, 1, roleBox(f.role));
    fans->setItem(row, 2, new QTableWidgetItem(f.flowM3h > 0 ? QString::number(f.flowM3h) : QString()));
    auto* ducted = new QTableWidgetItem(tr("あり"));
    ducted->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    ducted->setCheckState(f.ducted ? Qt::Checked : Qt::Unchecked);
    fans->setItem(row, 3, ducted);
    fans->setItem(row, 4, new QTableWidgetItem(pqToText(f.pq)));
    fans->setItem(row, 5, new QTableWidgetItem(QString::fromStdString(f.pqSource)));
  };
  for (const doc::VentFan& f : given.fans) addFan(f);
  fitColumnsToContents(fans);  // docs/lanes/uifix.md
  auto* fanButtons = new QHBoxLayout;
  auto* addFanButton = new QPushButton(tr("送風機を足す"));
  addFanButton->setObjectName(QStringLiteral("ventCalcAddFan"));
  auto* removeFanButton = new QPushButton(tr("選んだ送風機を消す"));
  fanButtons->addWidget(addFanButton);
  fanButtons->addWidget(removeFanButton);
  fanButtons->addStretch();
  layout->addWidget(new QLabel(tr("送風機（給気機・排気機）")));
  layout->addWidget(fans, 1);
  layout->addLayout(fanButtons);

  // docs/lanes/rules-struct: the last column, n of the part's ΔP = a·Q^n (建研 第五章 付録 D) from its source; with n on
  // every part the operating point is shown for reference.
  auto* losses = new QTableWidget(0, 7, &dialog);
  losses->setObjectName(QStringLiteral("ventCalcLosses"));
  losses->setHorizontalHeaderLabels({tr("送風機の番号"), tr("部分"), tr("名前（例：φ100 直管）"), tr("数量（直管は m、ほかは個）"),
                                     tr("1 m・1 個の損失 Pa"), tr("資料"), tr("指数 n（資料の値。空なら運転点なし）")});
  losses->horizontalHeaderItem(6)->setToolTip(
      tr("部材の風量-静圧特性 ΔP(Q)=a·Q^n の n（建研「エネルギー消費性能の計算方法」第五章 付録 D）。全部の部分に入れると、"
         "P-Q と経路の抵抗の交点（運転点）を参考に出します。既定の値はありません。"));
  losses->horizontalHeader()->setStretchLastSection(true);
  const auto addLoss = [losses](int fan, const doc::VentLoss& l) {
    const int row = losses->rowCount();
    losses->insertRow(row);
    losses->setItem(row, 0, new QTableWidgetItem(QString::number(fan)));
    losses->setCellWidget(row, 1, kindBox(l.kind));
    losses->setItem(row, 2, new QTableWidgetItem(QString::fromStdString(l.label)));
    losses->setItem(row, 3, new QTableWidgetItem(l.count > 0 ? QString::number(l.count) : QString()));
    losses->setItem(row, 4, new QTableWidgetItem(l.count > 0 ? QString::number(l.unitPa) : QString()));
    losses->setItem(row, 5, new QTableWidgetItem(QString::fromStdString(l.source)));
    losses->setItem(row, 6, new QTableWidgetItem(l.exponent ? QString::number(*l.exponent) : QString()));
  };
  for (std::size_t i = 0; i < given.fans.size(); ++i)
    for (const doc::VentLoss& l : given.fans[i].losses) addLoss(static_cast<int>(i) + 1, l);
  fitColumnsToContents(losses);  // docs/lanes/uifix.md
  auto* lossButtons = new QHBoxLayout;
  auto* addLossButton = new QPushButton(tr("経路の部分を足す"));
  addLossButton->setObjectName(QStringLiteral("ventCalcAddLoss"));
  auto* removeLossButton = new QPushButton(tr("選んだ部分を消す"));
  lossButtons->addWidget(addLossButton);
  lossButtons->addWidget(removeLossButton);
  lossButtons->addStretch();
  layout->addWidget(new QLabel(tr("最大圧力損失経路の部分（設計風量の時の圧力損失。壁付けは壁貫通管〔直管部〕・屋外端末だけ）")));
  layout->addWidget(losses, 1);
  layout->addLayout(lossButtons);

  auto* result = new QPlainTextEdit(&dialog);
  result->setObjectName(QStringLiteral("ventCalcResult"));
  result->setReadOnly(true);
  result->setMaximumHeight(140);
  layout->addWidget(result);

  // The tables read back into the calculation (an error names the cell).
  const auto read = [fans, losses](doc::VentilationCalc& out, QString& error) {
    json list = json::array();
    for (int row = 0; row < fans->rowCount(); ++row) {
      bool ok = false;
      const double flow = number(fans, row, 2, &ok);
      json pq;
      if (!pqFromText(cell(fans, row, 4), pq, error)) {
        error = tr("送風機 %1: %2").arg(row + 1).arg(error);
        return false;
      }
      auto* role = qobject_cast<QComboBox*>(fans->cellWidget(row, 1));
      const QTableWidgetItem* ducted = fans->item(row, 3);
      list.push_back({{"name", cell(fans, row, 0).toStdString()},
                      {"role", role ? role->currentData().toString().toStdString() : std::string("exhaust")},
                      {"flow_m3h", ok ? flow : 0.0},
                      {"ducted", !ducted || ducted->checkState() == Qt::Checked},
                      {"pq", pq},
                      {"pq_source", cell(fans, row, 5).toStdString()},
                      {"losses", json::array()}});
    }
    for (int row = 0; row < losses->rowCount(); ++row) {
      bool okFan = false, okCount = false, okPa = false;
      const int fan = cell(losses, row, 0).toInt(&okFan);
      if (!okFan || fan < 1 || fan > static_cast<int>(list.size())) {
        error = tr("経路の部分 %1: 送風機の番号は 1〜%2 です").arg(row + 1).arg(list.size());
        return false;
      }
      auto* kind = qobject_cast<QComboBox*>(losses->cellWidget(row, 1));
      const double count = number(losses, row, 3, &okCount), pa = number(losses, row, 4, &okPa);
      if (!okCount || !okPa) {
        error = tr("経路の部分 %1: 数量と損失を数で入れます").arg(row + 1);
        return false;
      }
      json part{{"kind", kind ? kind->currentData().toString().toStdString() : std::string("straight")},
                {"label", cell(losses, row, 2).toStdString()}, {"count", count}, {"unit_pa", pa},
                {"source", cell(losses, row, 5).toStdString()}};
      if (!cell(losses, row, 6).trimmed().isEmpty()) {
        bool okN = false;
        const double n = number(losses, row, 6, &okN);
        if (!okN) {
          error = tr("経路の部分 %1: 指数 n は数で入れます（空なら運転点を出しません）").arg(row + 1);
          return false;
        }
        part["exponent"] = n;
      }
      list[static_cast<std::size_t>(fan - 1)]["losses"].push_back(part);
    }
    const auto calc = doc::ventilationCalcFromJson(json{{"fans", list}}.dump());
    if (!calc) {
      error = QString::fromStdString(calc.error());
      return false;
    }
    out = *calc;
    return true;
  };
  const auto show = [read, result] {
    doc::VentilationCalc calc;
    QString error;
    if (!read(calc, error)) {
      result->setPlainText(tr("入力を読めません：%1").arg(error));
      return;
    }
    QString text;
    for (std::size_t i = 0; i < calc.fans.size(); ++i) {
      const doc::VentFanResult r = doc::ventFanResult(calc.fans[i]);
      text += tr("%1. %2：%3　%4\n").arg(i + 1).arg(QString::fromStdString(calc.fans[i].name), QString::fromStdString(r.state),
                                         QString::fromStdString(r.text));
    }
    result->setPlainText(text.isEmpty() ? tr("送風機がありません。「計算を入れる」で計算の入力を消します。")
                                        : text + tr("足りる／不足 は入力の値の比べで、適否の判定ではありません。"
                                                    "居室の必要有効換気量の合計との比べは、計算書（表の窓の「換気能力」）と申請図の工程 3 に出ます。"));
  };
  connect(fans, &QTableWidget::itemChanged, &dialog, [show] { show(); });
  connect(losses, &QTableWidget::itemChanged, &dialog, [show] { show(); });
  connect(addFanButton, &QPushButton::clicked, &dialog, [addFan, show, fans] {
    doc::VentFan f;
    f.name = tr("排気機 %1").arg(fans->rowCount() + 1).toStdString();
    f.role = "exhaust";
    addFan(f);
    show();
  });
  connect(removeFanButton, &QPushButton::clicked, &dialog, [fans, show] {
    if (fans->currentRow() >= 0) fans->removeRow(fans->currentRow());
    show();
  });
  connect(addLossButton, &QPushButton::clicked, &dialog, [addLoss, show, fans] {
    addLoss(std::max(1, fans->currentRow() + 1), doc::VentLoss{"straight", "", 0, 0, ""});
    show();
  });
  connect(removeLossButton, &QPushButton::clicked, &dialog, [losses, show] {
    if (losses->currentRow() >= 0) losses->removeRow(losses->currentRow());
    show();
  });
  show();

  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("計算を入れる"));
  layout->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
    doc::VentilationCalc calc;
    QString error;
    if (!read(calc, error)) {
      reportError(tr("換気能力の計算を入れられません: %1").arg(error));
      return;
    }
    const Status s = doc::setVentilationCalc(modeler_, room, calc);
    if (!s) {
      reportError(tr("換気能力の計算を入れられません: %1").arg(userMessage(QString::fromStdString(s.message()))));
      return;
    }
    setStatus(calc.fans.empty() ? tr("換気能力の計算の入力を消しました（Ctrl+Z で戻せます）")
                                : tr("換気能力の計算を入れました（同じ換気設備の室にも入ります。計算書は表の窓の「換気能力」。Ctrl+Z で戻せます）"));
    refreshPanels();
    dialog.accept();
  });
  dialog.resize(860, 640);
  dialog.exec();
}

}  // namespace sbr::app
