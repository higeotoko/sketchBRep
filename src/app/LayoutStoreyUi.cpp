// Lane layout1 (docs/lanes/layout1.md): ツール › 壁（間取り・角の留め） › 間取りから壁・開口・室を作る... on the screen. A table of the storey's rooms
// (name, use, the four sides on grid line names or mm, openings in a few words: 「南 窓 1650、寝室へ 戸」), a plan
// picture of the walls worked out, then the same command as the AI's (layout_storey) as a proposal drawn in blue with
// 「適用」/「却下」 (one undo step), as 壁から架構を作る does. Walls of the storey that are not in the table are asked about
// here (残す / 消す), never taken away unasked.
#include <QScopedValueRollback>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QRegularExpression>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>
#include <cmath>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <nlohmann/json.hpp>

#include "AiBridge.h"
#include "MainWindow.h"
#include "Messages.h"
#include "sbr/doc/Schedules.h"

namespace sbr::app {
using json = nlohmann::json;

namespace {
// The plan of a preview: walls (outer thick, inner thin) and the rooms' names at their points.
class LayoutPicture : public QWidget {
 public:
  json plan;
  explicit LayoutPicture(QWidget* parent) : QWidget(parent) {
    setObjectName(QStringLiteral("layoutStoreyPicture"));
    setMinimumSize(320, 320);
  }

 protected:
  void paintEvent(QPaintEvent*) override {
    QPainter p(this);
    p.fillRect(rect(), Qt::white);
    if (!plan.is_object() || !plan.contains("walls")) {
      p.setPen(Qt::gray);
      p.drawText(rect(), Qt::AlignCenter, tr("「間取りを確かめる」で壁の線をここに描きます"));
      return;
    }
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
    const auto grow = [&](const json& pt) {
      x0 = std::min(x0, pt[0].get<double>()), x1 = std::max(x1, pt[0].get<double>());
      y0 = std::min(y0, pt[1].get<double>()), y1 = std::max(y1, pt[1].get<double>());
    };
    for (const json& w : plan.at("walls"))
      for (const json& pt : w.at("points")) grow(pt);
    for (const json& r : plan.value("rooms", json::array())) grow(r.at("at"));
    if (x0 > x1) return;
    const double k = std::min((width() - 40) / std::max(1.0, x1 - x0), (height() - 40) / std::max(1.0, y1 - y0));
    const auto at = [&](const json& pt) { return QPointF(20 + (pt[0].get<double>() - x0) * k, height() - 20 - (pt[1].get<double>() - y0) * k); };
    p.setRenderHint(QPainter::Antialiasing);
    for (const json& w : plan.at("walls")) {
      p.setPen(QPen(w.value("exterior", false) ? QColor(30, 30, 30) : QColor(90, 90, 90), w.value("exterior", false) ? 4 : 2));
      const json& pts = w.at("points");
      for (std::size_t i = 0; i + 1 < pts.size(); ++i) p.drawLine(at(pts[i]), at(pts[i + 1]));
    }
    p.setPen(QColor(0, 70, 160));
    for (const json& o : plan.value("openings", json::array())) {
      const QPointF c = at(o.at("at"));
      p.drawEllipse(c, 4, 4);
    }
    p.setPen(Qt::black);
    for (const json& r : plan.value("rooms", json::array())) {
      const QString name = QString::fromStdString(r.value("name", std::string()));
      const QPointF c = at(r.at("at"));
      p.drawText(QRectF(c.x() - 60, c.y() - 10, 120, 20), Qt::AlignCenter, name);
    }
  }
};

json cellValue(const QTableWidgetItem* item) {
  const QString t = item ? item->text().trimmed() : QString();
  bool number = false;
  const double v = t.toDouble(&number);
  if (number) return v;
  return t.toStdString();
}
// 「南 窓 1650、寝室へ 戸、東 掃出し」: a side (南・北・東・西) or a room (…へ), what (窓・戸・引戸・掃出し・開口＝戸なし), a width
// (×height), and where its middle is: @X3 (a grid line) or @2730 (mm); lane guidefix1 (docs/lanes/guide2.md 不具合 10).
std::optional<json> layoutOpeningsFromWords(const QString& words, QString* error) {
  json out = json::array();
  static const QRegularExpression split(QStringLiteral("[、,;；，]"));
  static const QRegularExpression one(QStringLiteral("^\\s*(?:(南|北|東|西)|(.+?)へ)\\s*(窓|戸なし|戸|引戸|掃出し|掃き出し|開口)?\\s*"
                                                    "(?:(\\d+)(?:\\s*[x×X]\\s*(\\d+))?)?\\s*(?:[@＠]\\s*([^\\s@＠]+))?\\s*$"));
  for (const QString& part : words.split(split, Qt::SkipEmptyParts)) {
    if (part.trimmed().isEmpty()) continue;
    const auto m = one.match(part);
    if (!m.hasMatch()) {
      if (error) *error = QObject::tr("開口「%1」が読めません（例：南 窓 1650、南 窓 780×900 @X3、寝室へ 戸、廊下へ 開口 780）").arg(part.trimmed());
      return std::nullopt;
    }
    json o = json::object();
    static const std::map<QString, std::string> sides = {{QStringLiteral("南"), "south"}, {QStringLiteral("北"), "north"},
                                                         {QStringLiteral("東"), "east"}, {QStringLiteral("西"), "west"}};
    if (!m.captured(1).isEmpty()) o["side"] = sides.at(m.captured(1));
    else o["to"] = m.captured(2).trimmed().toStdString();
    const QString what = m.captured(3);
    if (what == QStringLiteral("窓")) o["kind"] = "window";
    else if (what == QStringLiteral("戸")) o["kind"] = "door";
    else if (what == QStringLiteral("引戸")) o["kind"] = "door", o["fitting"] = {{"type", "sliding_single"}};
    else if (what == QStringLiteral("開口") || what == QStringLiteral("戸なし")) o["kind"] = "door", o["no_fitting"] = true;
    else if (what.startsWith(QStringLiteral("掃"))) o["kind"] = "window", o["sill"] = 0, o["height"] = 1800, o["width"] = 1690;
    if (!m.captured(4).isEmpty()) o["width"] = m.captured(4).toDouble();
    if (!m.captured(5).isEmpty()) o["height"] = m.captured(5).toDouble();
    if (const QString at = m.captured(6); !at.isEmpty()) {
      bool number = false;
      const double mm = at.toDouble(&number);
      // Lane codereview2: as written when it has a letter that is not X / Y's (「Aa」, 例題I); 「x3」 is X3 as before.
      static const QRegularExpression usual(QStringLiteral("^[xy][0-9]+$"));
      o["at"] = number ? json(mm) : json((usual.match(at).hasMatch() ? at.toUpper() : at).toStdString());
    }
    out.push_back(std::move(o));
  }
  return out;
}
}  // namespace

void MainWindow::showLayoutStoreyDialog() {
  if (auto* open = findChild<QDialog*>(QStringLiteral("layoutStoreyDialog")); open && open->isVisible()) {  // lane guidefix1: one window
    open->raise();
    open->activateWindow();
    return;
  }
  auto* dialog = new QDialog(this);
  dialog->setObjectName(QStringLiteral("layoutStoreyDialog"));
  dialog->setAttribute(Qt::WA_DeleteOnClose);
  dialog->setWindowTitle(tr("間取りから壁・開口・室を作る"));
  auto* layout = new QVBoxLayout(dialog);
  auto* intro = new QLabel(tr("室を 1 行ずつ。外周に外壁、2 つの室が接する線に内壁を 1 枚、開口と室（用途）まで 1 回で作ります。"
                              "辺は通り芯の名前（X1 など）か mm。開口は「南 窓 1650、寝室へ 戸、東 掃出し」のように書きます。\n"
                              "同じ辺に 2 つ以上なら、真ん中の位置を @ で：「南 窓 1650 @X3、南 窓 780×900 @5005」。戸の無い開口は「廊下へ 開口 780」。\n"
                              "L 形の室は、足りない四角を次の行に「〃」で続けます（「室の続き（L 形）」）。"),
                           dialog);
  intro->setWordWrap(true);
  layout->addWidget(intro);
  auto* top = new QHBoxLayout;
  auto* level = new QComboBox(dialog);
  level->setObjectName(QStringLiteral("layoutStoreyLevel"));
  for (const doc::FloorLevel& l : modeler_.levels())
    level->addItem(QStringLiteral("%1（%2）").arg(QString::fromStdString(l.name)).arg(l.elevation), QString::fromStdString(l.id));
  // Lane uxwalk1: it opened at the lowest level, GL, and the ground floor was made on the ground. It opens at the lowest storey
  // (1FL, 2FL...) with no room yet: 1FL first, then 2FL for the next.
  {
    std::set<std::string> withRooms;
    for (const doc::RoomRow& r : doc::roomSchedule(modeler_.document()).rows) withRooms.insert(r.level);
    int first = -1, empty = -1;
    for (int i = 0; i < static_cast<int>(modeler_.levels().size()); ++i) {
      const std::string& name = modeler_.levels()[static_cast<std::size_t>(i)].name;
      if (!doc::isFloorLevelName(name)) continue;
      if (first < 0) first = i;
      if (empty < 0 && !withRooms.count(name)) empty = i;
    }
    if (first >= 0) level->setCurrentIndex(empty >= 0 ? empty : first);
  }
  if (level->count() == 0) level->addItem(tr("Z=0（レベルなし）"), QString());
  auto* height = new QSpinBox(dialog);
  height->setObjectName(QStringLiteral("layoutStoreyHeight"));
  height->setRange(0, 10000);
  height->setSingleStep(10);
  height->setSpecialValueText(tr("次のレベルまで"));
  height->setSuffix(tr(" mm"));
  height->setValue(level->count() > 0 && !modeler_.levels().empty() ? 0 : 2800);
  top->addWidget(new QLabel(tr("階"), dialog));
  top->addWidget(level, 1);
  top->addWidget(new QLabel(tr("壁の高さ"), dialog));
  top->addWidget(height);
  layout->addLayout(top);
  auto* body = new QHBoxLayout;
  auto* table = new QTableWidget(0, 7, dialog);
  table->setObjectName(QStringLiteral("layoutStoreyRooms"));
  table->setHorizontalHeaderLabels({tr("室名"), tr("用途"), tr("西"), tr("南"), tr("東"), tr("北"), tr("開口")});
  table->horizontalHeader()->setSectionResizeMode(6, QHeaderView::Stretch);
  // Lane uxwalk1: seven columns of 100 left 30 px for the openings, the longest words of the row.
  table->setColumnWidth(0, 110);
  table->setColumnWidth(1, 110);
  for (int c = 2; c < 6; ++c) table->setColumnWidth(c, 52);
  const auto addRow = [table] {
    table->insertRow(table->rowCount());
    for (int c = 0; c < table->columnCount(); ++c) table->setItem(table->rowCount() - 1, c, new QTableWidgetItem);
  };
  addRow();
  auto* picture = new LayoutPicture(dialog);
  body->addWidget(table, 3);
  body->addWidget(picture, 2);
  layout->addLayout(body, 1);
  auto* rows = new QHBoxLayout;
  auto* add = new QPushButton(tr("室を足す"), dialog);
  add->setObjectName(QStringLiteral("layoutStoreyAddRow"));
  auto* more = new QPushButton(tr("室の続き（L 形）"), dialog);  // lane guidefix1 (不具合 10)
  more->setObjectName(QStringLiteral("layoutStoreyAddPart"));
  more->setToolTip(tr("すぐ上の行の室に、もう 1 つ四角を足します（L 形・凸形の室。2 つの四角は辺で接するように書きます）"));
  auto* remove = new QPushButton(tr("選んだ室を外す"), dialog);
  remove->setObjectName(QStringLiteral("layoutStoreyRemoveRow"));
  auto* check = new QPushButton(tr("間取りを確かめる"), dialog);
  check->setObjectName(QStringLiteral("layoutStoreyPreview"));
  auto* others = new QComboBox(dialog);
  others->setObjectName(QStringLiteral("layoutStoreyOthers"));
  others->addItem(tr("間取りに無い壁：（確かめると出ます）"), QString());
  others->addItem(tr("間取りに無い壁は残す"), QStringLiteral("keep"));
  others->addItem(tr("間取りに無い壁は消す"), QStringLiteral("remove"));
  others->setEnabled(false);
  rows->addWidget(add);
  rows->addWidget(more);
  rows->addWidget(remove);
  rows->addStretch(1);
  rows->addWidget(others);
  rows->addWidget(check);
  layout->addLayout(rows);
  auto* message = new QLabel(dialog);
  message->setObjectName(QStringLiteral("layoutStoreyMessage"));
  message->setWordWrap(true);
  layout->addWidget(message);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, dialog);
  auto* make = buttons->addButton(tr("作る（青いプレビュー）"), QDialogButtonBox::AcceptRole);
  make->setObjectName(QStringLiteral("layoutStoreyMake"));
  layout->addWidget(buttons);
  connect(add, &QPushButton::clicked, dialog, addRow);
  connect(more, &QPushButton::clicked, dialog, [table] {  // under the chosen row (its room, and what already goes on with it)
    int at = table->currentRow() < 0 ? table->rowCount() : table->currentRow() + 1;
    while (at < table->rowCount() && table->item(at, 0) && table->item(at, 0)->text().trimmed() == QStringLiteral("〃")) ++at;
    table->insertRow(at);
    for (int c = 0; c < table->columnCount(); ++c) table->setItem(at, c, new QTableWidgetItem(c == 0 ? QStringLiteral("〃") : QString()));
    table->setCurrentCell(at, 2);
  });
  connect(remove, &QPushButton::clicked, dialog, [table] {
    if (table->currentRow() >= 0) table->removeRow(table->currentRow());
  });

  // The command from the table (nullopt: told why in the message).
  const auto args = [this, table, level, height, others, message]() -> std::optional<json> {
    json a = json::object();
    if (!level->currentData().toString().isEmpty()) a["level"] = level->currentData().toString().toStdString();
    else a["base"] = 0;
    if (height->value() > 0) a["height"] = height->value();
    json rooms = json::array();
    for (int r = 0; r < table->rowCount(); ++r) {
      const QString name = table->item(r, 0) ? table->item(r, 0)->text().trimmed() : QString();
      if (name.isEmpty()) {
        for (int c = 1; c < table->columnCount(); ++c)  // lane guidefix1: a row written but for its name was left out in silence
          if (table->item(r, c) && !table->item(r, c)->text().trimmed().isEmpty()) {
            message->setText(tr("%1 行目に室名がありません（上の室の続きなら「〃」）").arg(r + 1));
            return std::nullopt;
          }
        continue;
      }
      const json rect = {cellValue(table->item(r, 2)), cellValue(table->item(r, 3)), cellValue(table->item(r, 4)), cellValue(table->item(r, 5))};
      if (name == QStringLiteral("〃")) {  // the room above goes on
        if (rooms.empty()) {
          message->setText(tr("%1 行目の「〃」の上に、続ける室がありません").arg(r + 1));
          return std::nullopt;
        }
        json& room = rooms.back();
        if (room.contains("rect")) room["rects"] = json::array({room.at("rect")}), room.erase("rect");
        room["rects"].push_back(rect);
        QString why;
        const auto openings = layoutOpeningsFromWords(table->item(r, 6) ? table->item(r, 6)->text() : QString(), &why);
        if (!openings) {
          message->setText(tr("%1：%2").arg(QString::fromStdString(room.value("name", std::string())), why));
          return std::nullopt;
        }
        if (!room.contains("openings") && !openings->empty()) room["openings"] = json::array();
        for (const json& o : *openings) room["openings"].push_back(o);
        continue;
      }
      json room = {{"name", name.toStdString()}, {"rect", rect}};
      if (const QString use = table->item(r, 1) ? table->item(r, 1)->text().trimmed() : QString(); !use.isEmpty()) room["use"] = use.toStdString();
      QString why;
      const auto openings = layoutOpeningsFromWords(table->item(r, 6) ? table->item(r, 6)->text() : QString(), &why);
      if (!openings) {
        message->setText(tr("%1：%2").arg(name, why));
        return std::nullopt;
      }
      if (!openings->empty()) room["openings"] = *openings;
      rooms.push_back(std::move(room));
    }
    if (rooms.empty()) {
      message->setText(tr("室を 1 つ以上書きます（室名と、西・南・東・北の辺）"));
      return std::nullopt;
    }
    a["rooms"] = rooms;
    if (others->isEnabled() && !others->currentData().toString().isEmpty()) a["others"] = others->currentData().toString().toStdString();
    return a;
  };
  connect(check, &QPushButton::clicked, dialog, [this, args, picture, message, others] {
    auto a = args();
    if (!a) return;
    (*a)["preview"] = true;
    const json r = json::parse(aiBridge_->executeForPerson(json{{"command", "layout_storey"}, {"args", *a}}.dump()));
    if (!r.value("ok", false)) {
      message->setText(userMessage(QString::fromStdString(r.value("error", std::string("間取りを読めません")))));
      picture->plan = json();
      picture->update();
      return;
    }
    const json& plan = r.at("result");
    picture->plan = plan;
    picture->update();
    int outer = 0, inner = 0;
    for (const json& w : plan.at("walls")) ++(w.value("exterior", false) ? outer : inner);
    // Lane uxwalk1: the types by the names of the wall's list, not by their codes (exterior_siding).
    const auto* types = findChild<QComboBox*>(QStringLiteral("architectureWallType"));
    const auto typeName = [&](const char* key) {
      const QString code = QString::fromStdString(plan.at("wall_types").value(key, std::string()));
      const int at = types ? types->findData(code) : -1;
      return at >= 0 ? types->itemText(at) : code;
    };
    QString text = tr("外壁 %1 本・内壁 %2 本（%3・%4）、開口 %5、室 %6。")
                       .arg(outer)
                       .arg(inner)
                       .arg(typeName("exterior"))
                       .arg(typeName("interior"))
                       .arg(plan.at("openings").size())
                       .arg(plan.at("rooms").size());
    if (!plan.at("kept_walls").empty()) text += tr("今ある壁 %1 枚はそのまま使います。").arg(plan.at("kept_walls").size());
    const bool asked = !plan.at("not_in_plan").empty();
    others->setEnabled(asked);
    if (asked) {
      QStringList names;
      for (const json& w : plan.at("not_in_plan")) names << QString::fromStdString(w.value("name", std::string()));
      text += tr("間取りに無い壁が %1 枚あります（%2）：残すか消すかを選んでから作ります。").arg(names.size()).arg(names.join(QStringLiteral("・")));
      if (others->currentData().toString().isEmpty()) others->setCurrentIndex(1);
    } else {
      others->setCurrentIndex(0);
    }
    message->setText(text);
  });
  connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
  connect(make, &QPushButton::clicked, dialog, [this, dialog, args, check, message, others, level] {
    check->click();  // the plan as it is now (and the question about walls not in it)
    auto a = args();
    if (!a) return;
    if (others->isEnabled() && others->currentData().toString().isEmpty()) {
      message->setText(tr("間取りに無い壁を残すか消すかを選びます"));
      return;
    }
    json probe = *a;
    probe["preview"] = true;
    const json tried = json::parse(aiBridge_->executeForPerson(json{{"command", "layout_storey"}, {"args", probe}}.dump()));
    if (!tried.value("ok", false)) return;  // told by the check
    const json request = {{"command", "propose"},
                          {"args", {{"commands", json::array({json{{"command", "layout_storey"}, {"args", *a}}})},
                                    {"description", "間取りから壁・開口・室を作るプレビュー"}}}};
    const QScopedValueRollback<bool> person(personAsks_, true);  // docs/lanes/uxreview1.md: not 「AI の提案」
    const json response = json::parse(aiBridge_->executeForPerson(request.dump()));
    if (!response.value("ok", false)) {
      message->setText(QString::fromStdString(response.value("error", std::string("プレビューできません"))));
      return;
    }
    // Lane trialwalk1: 2FL's walls previewed in the plan of 1FL are above its cut: nothing blue was seen. The plan goes to the
    // storey previewed (3D stays as it is).
    if (viewport_->planCut())
      for (const doc::FloorLevel& l : modeler_.levels())
        if (QString::fromStdString(l.id) == level->currentData().toString() && std::abs(*viewport_->planCut() - (l.elevation + 1100)) > 1) {
          showPlanAt(l.elevation, QString::fromStdString(l.name));
          break;
        }
    const json& plan = tried.at("result");
    proposalLabel_->setText(tr("間取りから壁 %1 本・開口 %2・室 %3 を作るプレビュー — 「適用」で確定（Ctrl+Z で 1 回で戻せます）、「却下」で取り消し")
                                .arg(plan.at("walls").size())
                                .arg(plan.at("openings").size())
                                .arg(plan.at("rooms").size()));
    setStatus(tr("間取りから作る壁・開口・室を青色でプレビューしています。確かめて「適用」を押します"));
    dialog->accept();
  });
  dialog->resize(1100, 560);
  dialog->show();
}
}  // namespace sbr::app
