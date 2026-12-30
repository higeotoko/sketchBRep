// docs/369 (A8-4): the site plan's drainage (basins, pipes, the public sewer) and retaining walls, entered on the screen:
// a table each, rows added by hand or from the lines the person drew and selected (each selected line becomes a pipe, a
// sewer main or a retaining wall; its corners can become basins). Kept with Modeler::setSiteDrainage (one undo step).
#include "MainWindow.h"
#include "StatusGuide.h"  // lane uifix3: 「くわしく」
#include "TableColumns.h"  // docs/lanes/uifix.md

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>

#include <tuple>

#include <BRepTools_WireExplorer.hxx>
#include <BRep_Tool.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS_Vertex.hxx>
#include <TopoDS_Wire.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Edge.hxx>
#include <nlohmann/json.hpp>

#include "sbr/doc/SiteDrainage.h"

namespace sbr::app {
namespace {
using json = nlohmann::json;

// "x,y; x,y; ..." <-> points (mm)
QString pointsText(const json& points) {
  QStringList parts;
  for (const auto& p : points)
    parts << QStringLiteral("%1,%2").arg(p[0].get<double>(), 0, 'f', 0).arg(p[1].get<double>(), 0, 'f', 0);
  return parts.join(QStringLiteral("; "));
}
std::optional<json> parsePoints(const QString& text) {
  json out = json::array();
  for (const auto& part : text.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
    const auto xy = part.split(QLatin1Char(','));
    if (xy.size() != 2) return std::nullopt;
    bool okX = false, okY = false;
    const double x = xy[0].trimmed().toDouble(&okX), y = xy[1].trimmed().toDouble(&okY);
    if (!okX || !okY) return std::nullopt;
    out.push_back({x, y});
  }
  return out;
}

QComboBox* kindBox(const std::vector<std::pair<QString, QString>>& kinds, const QString& value) {
  auto* box = new QComboBox;
  for (const auto& [code, name] : kinds) box->addItem(name, code);
  const int at = box->findData(value);
  box->setCurrentIndex(at < 0 ? 0 : at);
  return box;
}

QTableWidget* table(const QStringList& headers, const char* name) {
  auto* t = new QTableWidget(0, headers.size());
  t->setObjectName(QString::fromLatin1(name));
  t->setHorizontalHeaderLabels(headers);
  t->horizontalHeader()->setStretchLastSection(true);
  t->verticalHeader()->setVisible(false);
  fitColumnsToContents(t);  // docs/lanes/uifix.md: the rows added later make their columns grow
  return t;
}

QString cell(QTableWidget* t, int row, int column) {
  const auto* item = t->item(row, column);
  return item ? item->text().trimmed() : QString();
}
void setCell(QTableWidget* t, int row, int column, const QString& text) {
  t->setItem(row, column, new QTableWidgetItem(text));
}
}  // namespace

void MainWindow::showSiteDrainageDialog() {
  const auto& doc = modeler_.document();
  const json given = json::parse(doc.settings().siteDrainage, nullptr, false);
  const std::vector<std::pair<QString, QString>> pointKinds = {
      {QStringLiteral("sewage_basin"), tr("汚水ます")}, {QStringLiteral("rain_basin"), tr("雨水ます")},
      {QStringLiteral("public_basin"), tr("公共ます")}, {QStringLiteral("manhole"), tr("マンホール")},
      {QStringLiteral("downspout"), tr("竪樋")}};  // docs/lanes/roofparts1.md: (without it a 竪樋 given came back as a 汚水ます)
  const std::vector<std::pair<QString, QString>> routeKinds = {
      {QStringLiteral("sewage"), tr("汚水管")}, {QStringLiteral("rain"), tr("雨水管")}, {QStringLiteral("combined"), tr("合流")},
      {QStringLiteral("effluent"), tr("放流管（浄化槽から）")}};
  // Lane septic: 令第32条第1項の表の区域
  const std::vector<std::pair<QString, QString>> zones = {
      {QString(), tr("未入力")}, {QStringLiteral("other"), tr("その他の区域")},
      {QStringLiteral("special"), tr("特に支障があると指定する区域")}, {QStringLiteral("lenient"), tr("特に支障がないと指定する区域")}};

  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("siteDrainageDialog"));
  dialog.setWindowTitle(tr("配置図の排水・擁壁"));
  auto* layout = new QVBoxLayout(&dialog);
  layout->addWidget(new DetailNote(tr("配置図に描く、ます・排水管・公共下水道・擁壁を入れます。"),
                             tr("排水管は上流から下流へ。位置は mm（x,y; x,y …）。\n線を描いて選んでおくと「選んだ線から足す」で入ります。")));
  auto* tabs = new QTabWidget;
  layout->addWidget(tabs);

  // The selected lines' points (world X, Y), one list per selected object, in the order of its edges.
  const auto selectedLines = [this]() {
    std::vector<json> lines;
    for (const auto& id : selection_) {
      const auto* object = modeler_.document().find(id);
      if (!object || object->shape.IsNull()) continue;
      json points = json::array();
      const auto add = [&](const gp_Pnt& p) {
        if (!points.empty() && std::hypot(points.back()[0].get<double>() - p.X(), points.back()[1].get<double>() - p.Y()) < 1.0)
          return;
        points.push_back({std::round(p.X()), std::round(p.Y())});
      };
      const auto shape = modeler_.document().worldShape(*object);
      // along the wire, each edge's ends in the wire's direction; lines without a wire: edge by edge
      const auto edgeEnds = [&](const TopoDS_Edge& edge) {
        TopoDS_Vertex first, last;
        TopExp::Vertices(edge, first, last, Standard_True);
        if (!first.IsNull()) add(BRep_Tool::Pnt(first));
        if (!last.IsNull()) add(BRep_Tool::Pnt(last));
      };
      bool wire = false;
      for (TopExp_Explorer w(shape, TopAbs_WIRE); w.More() && !wire; w.Next()) {
        for (BRepTools_WireExplorer e(TopoDS::Wire(w.Current())); e.More(); e.Next()) edgeEnds(e.Current());
        wire = true;
      }
      if (!wire)
        for (TopExp_Explorer e(shape, TopAbs_EDGE); e.More(); e.Next()) edgeEnds(TopoDS::Edge(e.Current()));
      if (points.size() >= 2) lines.push_back(points);
    }
    return lines;
  };

  // ます
  auto* points = table({tr("種類"), tr("x (mm)"), tr("y (mm)"), tr("名前"), tr("注記"), tr("大きさ"), tr("深さ (mm)"), tr("管底 (mm)"), tr("ふた"), tr("天端 (mm)")},
                       "siteDrainagePoints");
  // Lane refcompare5: what the work needs of each; for the 外構図 of the construction set, none is asked for the application.
  points->horizontalHeaderItem(5)->setToolTip(tr("例：φ150、300×300"));
  points->horizontalHeaderItem(6)->setToolTip(tr("地盤面からますの底まで"));
  points->horizontalHeaderItem(7)->setToolTip(tr("管の底の高さ。図面の ±0 から（下は −）。両端のますに入れると、管の勾配を出して入力した勾配と比べます"));
  points->horizontalHeaderItem(8)->setToolTip(tr("例：樹脂、鋳鉄（車が乗る所）"));
  const auto addPoint = [&](const QString& kind, double x, double y, const QString& name, const QString& note, const json& more = json::object()) {
    const int row = points->rowCount();
    points->insertRow(row);
    points->setCellWidget(row, 0, kindBox(pointKinds, kind));
    setCell(points, row, 1, QString::number(x, 'f', 0));
    setCell(points, row, 2, QString::number(y, 'f', 0));
    setCell(points, row, 3, name);
    setCell(points, row, 4, note);
    const auto figure = [&](const char* key) { return more.contains(key) && more.at(key).is_number() ? QString::number(more.at(key).get<double>(), 'g', 10) : QString(); };
    setCell(points, row, 5, QString::fromStdString(more.value("size", std::string())));
    setCell(points, row, 6, figure("depth_mm"));
    setCell(points, row, 7, figure("invert_mm"));
    setCell(points, row, 8, QString::fromStdString(more.value("cover", std::string())));
    setCell(points, row, 9, figure("top_mm"));  // lane exterior3
  };
  for (const auto& p : given.value("points", json::array()))
    addPoint(QString::fromStdString(p.value("kind", std::string())), p["at"][0].get<double>(), p["at"][1].get<double>(),
             QString::fromStdString(p.value("name", std::string())), QString::fromStdString(p.value("note", std::string())), p);
  // 排水管・公共下水道・擁壁: a line each
  auto* routes = table({tr("種類"), tr("経路（上流→下流）"), tr("管"), tr("勾配")}, "siteDrainageRoutes");
  const auto addRoute = [&](const QString& kind, const QString& line, const QString& pipe, const QString& slope) {
    const int row = routes->rowCount();
    routes->insertRow(row);
    routes->setCellWidget(row, 0, kindBox(routeKinds, kind));
    setCell(routes, row, 1, line);
    setCell(routes, row, 2, pipe);
    setCell(routes, row, 3, slope);
  };
  for (const auto& r : given.value("routes", json::array()))
    addRoute(QString::fromStdString(r.value("kind", std::string())), pointsText(r["points"]),
             QString::fromStdString(r.value("pipe", std::string())), QString::fromStdString(r.value("slope", std::string())));
  auto* sewers = table({tr("本管の位置"), tr("名前")}, "siteDrainageSewers");
  const auto addSewer = [&](const QString& line, const QString& label) {
    const int row = sewers->rowCount();
    sewers->insertRow(row);
    setCell(sewers, row, 0, line);
    setCell(sewers, row, 1, label);
  };
  for (const auto& s : given.value("sewers", json::array()))
    addSewer(pointsText(s["points"]), QString::fromStdString(s.value("label", std::string())));
  auto* walls = table({tr("位置"), tr("高さ (mm)"), tr("構造"), tr("既存"), tr("注記")}, "siteDrainageWalls");
  const auto addWall = [&](const QString& line, double height, const QString& structure, bool existing, const QString& note) {
    const int row = walls->rowCount();
    walls->insertRow(row);
    setCell(walls, row, 0, line);
    setCell(walls, row, 1, height > 0 ? QString::number(height, 'f', 0) : QString());
    setCell(walls, row, 2, structure);
    auto* box = new QCheckBox;
    box->setChecked(existing);
    walls->setCellWidget(row, 3, box);
    setCell(walls, row, 4, note);
  };
  for (const auto& w : given.value("retaining_walls", json::array()))
    addWall(pointsText(w["points"]), w.value("height_mm", 0.0), QString::fromStdString(w.value("structure", std::string())),
            w.value("existing", false), QString::fromStdString(w.value("note", std::string())));
  // Lane septic (docs/lanes/septic.md): the septic tanks (規則第1条の3 第4項 表一（四）).
  auto* tanks = table({tr("x (mm)"), tr("y (mm)"), tr("幅 (mm)"), tr("長さ (mm)"), tr("名前"), tr("処理対象人員"),
                       tr("算出方法"), tr("型式・認定番号"), tr("処理方式"), tr("BOD 除去率 (%)"), tr("放流水 BOD (mg/L)"),
                       tr("大腸菌数 (CFU/mL)"), tr("区域（令32条）"), tr("各槽の有効容量"), tr("放流先又は放流方法"),
                       tr("構造詳細図（資料）"), tr("注記")},
                      "siteDrainageSeptic");
  const auto numberText = [](const json& t, const char* key) {
    return t.contains(key) && t.at(key).is_number() ? QString::number(t.at(key).get<double>(), 'g', 10) : QString();
  };
  const auto addTank = [&](const json& t) {
    const int row = tanks->rowCount();
    tanks->insertRow(row);
    const json at = t.value("at", json::array({0.0, 0.0}));
    setCell(tanks, row, 0, QString::number(at[0].get<double>(), 'f', 0));
    setCell(tanks, row, 1, QString::number(at[1].get<double>(), 'f', 0));
    setCell(tanks, row, 2, numberText(t, "width_mm"));
    setCell(tanks, row, 3, numberText(t, "length_mm"));
    setCell(tanks, row, 4, QString::fromStdString(t.value("name", std::string())));
    setCell(tanks, row, 5, numberText(t, "people"));
    setCell(tanks, row, 6, QString::fromStdString(t.value("people_method", std::string())));
    setCell(tanks, row, 7, QString::fromStdString(t.value("model", std::string())));
    setCell(tanks, row, 8, QString::fromStdString(t.value("method", std::string())));
    setCell(tanks, row, 9, numberText(t, "bod_removal"));
    setCell(tanks, row, 10, numberText(t, "bod_out"));
    setCell(tanks, row, 11, numberText(t, "coliform"));
    tanks->setCellWidget(row, 12, kindBox(zones, QString::fromStdString(t.value("zone", std::string()))));
    setCell(tanks, row, 13, QString::fromStdString(t.value("volumes", std::string())));
    setCell(tanks, row, 14, QString::fromStdString(t.value("discharge", std::string())));
    setCell(tanks, row, 15, QString::fromStdString(t.value("structure", std::string())));
    setCell(tanks, row, 16, QString::fromStdString(t.value("note", std::string())));
  };
  for (const auto& t : given.value("septic_tanks", json::array())) addTank(t);
  auto* noWall = new QCheckBox(tr("擁壁なし（確認した）"));
  noWall->setObjectName(QStringLiteral("siteDrainageNoWall"));
  noWall->setChecked(given.value("no_retaining_wall", false));

  const auto page = [&](QTableWidget* t, const QString& title, std::function<void()> add,
                        std::function<void()> fromLines, const QString& fromLabel, QWidget* extra = nullptr) {
    auto* w = new QWidget;
    auto* v = new QVBoxLayout(w);
    v->addWidget(t);
    auto* buttons = new QHBoxLayout;
    auto* addButton = new QPushButton(tr("行を足す"));
    connect(addButton, &QPushButton::clicked, &dialog, add);
    buttons->addWidget(addButton);
    if (fromLines) {
      auto* fromButton = new QPushButton(fromLabel);
      fromButton->setObjectName(t->objectName() + QStringLiteral("FromLines"));
      // Lane uxwalk1: with no line selected it did nothing and told nothing.
      connect(fromButton, &QPushButton::clicked, &dialog, [&dialog, t, fromLines] {
        const int before = t->rowCount();
        fromLines();
        if (auto* told = dialog.findChild<QLabel*>(QStringLiteral("siteDrainageMessage")))
          told->setText(t->rowCount() > before
                            ? tr("選んだ線から %1 行足しました。種類などは表で変えられます。").arg(t->rowCount() - before)
                            : tr("線が選ばれていません。この窓を閉じ、平面で線（L）を敷地に描いて選んでから、もう一度開きます。"
                                 "位置が分かっている時は「行を足す」で数を入れます。"));
      });
      buttons->addWidget(fromButton);
    }
    auto* removeButton = new QPushButton(tr("選んだ行を消す"));
    connect(removeButton, &QPushButton::clicked, &dialog, [t] {
      if (t->currentRow() >= 0) t->removeRow(t->currentRow());
    });
    buttons->addWidget(removeButton);
    buttons->addStretch();
    v->addLayout(buttons);
    if (extra) v->addWidget(extra);
    tabs->addTab(w, title);
  };
  // docs/lanes/roofparts1.md: the 竪樋 the model has on its roofs are the site's too: not to be entered again.
  int spouts = 0;
  for (const auto& p : doc::siteDrainageOf(doc).points) spouts += !p.part.empty();
  auto* spoutNote = new QLabel(spouts > 0 ? tr("このほかに、屋根に置いた竪樋が %1 か所あります（配置図に描きます。直すのは「屋根の部品」）。").arg(spouts)
                                          : tr("竪樋は「屋根の部品」でモデルに置くこともできます（置いた物は配置図にも出るので、ここには入れません）。"));
  spoutNote->setObjectName(QStringLiteral("siteDrainageSpouts"));
  spoutNote->setWordWrap(true);
  page(points, tr("ます・竪樋"), [&] { addPoint(QStringLiteral("sewage_basin"), 0, 0, {}, {}); },
       [&] {  // the corners of the selected lines become sewage basins (the kind can be changed in the table)
         for (const auto& line : selectedLines())
           for (const auto& p : line) addPoint(QStringLiteral("sewage_basin"), p[0].get<double>(), p[1].get<double>(), {}, {});
       },
       tr("選んだ線の角にますを置く"), spoutNote);
  page(routes, tr("排水管"), [&] { addRoute(QStringLiteral("sewage"), {}, {}, {}); },
       [&] {
         for (const auto& line : selectedLines()) addRoute(QStringLiteral("sewage"), pointsText(line), {}, {});
       },
       tr("選んだ線から足す"));
  page(sewers, tr("公共下水道"), [&] { addSewer({}, tr("公共下水道")); },
       [&] {
         for (const auto& line : selectedLines()) addSewer(pointsText(line), tr("公共下水道"));
       },
       tr("選んだ線から足す"));
  page(walls, tr("擁壁"), [&] { addWall({}, 0, {}, false, {}); },
       [&] {
         for (const auto& line : selectedLines()) addWall(pointsText(line), 0, {}, false, {});
       },
       tr("選んだ線から足す"), noWall);
  auto* septicNote = new QLabel(tr("人員・型式・性能・容量は型式の認定書・メーカーの資料の値を入れます（空欄は「未入力」のまま）。"
                                   "性能は令第32条第1項の表（区域と処理対象人員）に照らします。"));
  septicNote->setWordWrap(true);
  page(tanks, tr("浄化槽"), [&] { addTank(json::object()); },
       [&] {  // the centre of each selected line's points
         for (const auto& line : selectedLines()) {
           double x = 0, y = 0;
           for (const auto& p : line) x += p[0].get<double>(), y += p[1].get<double>();
           addTank(json{{"at", {std::round(x / line.size()), std::round(y / line.size())}}});
         }
       },
       tr("選んだ線の中心に置く"), septicNote);

  auto* form = new QFormLayout;
  // Lane septic: the public sewer or a septic tank (法第31条).
  auto* disposal = kindBox({{QString(), tr("未選択")}, {QStringLiteral("public_sewer"), tr("公共下水道")},
                            {QStringLiteral("septic"), tr("浄化槽（法第31条第2項）")}},
                           QString::fromStdString(given.value("disposal", std::string())));
  disposal->setObjectName(QStringLiteral("siteDrainageDisposal"));
  disposal->setToolTip(tr("便所の汚水を終末処理場のある公共下水道へ流すか、浄化槽で処理して放流するか（浄化槽を入れると「浄化槽」になります）"));
  form->addRow(tr("汚水の処理"), disposal);
  // docs/lanes/roofparts1.md: where the rain goes (set_site_drainage's rain_outlet: it was lost when this window was OKed).
  auto* outlet = new QLineEdit(QString::fromStdString(given.value("rain_outlet", std::string())));
  outlet->setObjectName(QStringLiteral("siteDrainageRainOutlet"));
  outlet->setPlaceholderText(tr("道路側溝・公共下水道（雨水管）・敷地内浸透など"));
  form->addRow(tr("雨水の放流先"), outlet);
  auto* source = new QLineEdit(QString::fromStdString(given.value("source", std::string())));
  source->setObjectName(QStringLiteral("siteDrainageSource"));
  source->setPlaceholderText(tr("下水道台帳・現況測量図など"));
  form->addRow(tr("確認資料"), source);
  layout->addLayout(form);
  auto* message = new QLabel;
  message->setObjectName(QStringLiteral("siteDrainageMessage"));
  message->setWordWrap(true);
  layout->addWidget(message);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("排水・擁壁を決める"));
  layout->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
    json out = json::object();
    QStringList errors;
    for (int r = 0; r < points->rowCount(); ++r) {
      bool okX = false, okY = false;
      const double x = cell(points, r, 1).toDouble(&okX), y = cell(points, r, 2).toDouble(&okY);
      if (!okX || !okY) {
        errors << tr("ます %1 行目の位置").arg(r + 1);
        continue;
      }
      json row = {{"kind", static_cast<QComboBox*>(points->cellWidget(r, 0))->currentData().toString().toStdString()},
                  {"at", {x, y}}};
      if (!cell(points, r, 3).isEmpty()) row["name"] = cell(points, r, 3).toStdString();
      if (!cell(points, r, 4).isEmpty()) row["note"] = cell(points, r, 4).toStdString();
      if (!cell(points, r, 5).isEmpty()) row["size"] = cell(points, r, 5).toStdString();
      if (!cell(points, r, 8).isEmpty()) row["cover"] = cell(points, r, 8).toStdString();
      for (const auto& [column, key, words] : {std::tuple{6, "depth_mm", tr("深さ")}, std::tuple{7, "invert_mm", tr("管底")}, std::tuple{9, "top_mm", tr("天端")}}) {
        if (cell(points, r, column).isEmpty()) continue;
        bool okV = false;
        const double v = cell(points, r, column).toDouble(&okV);
        if (okV) row[key] = v;
        else errors << tr("ます %1 行目の%2").arg(r + 1).arg(words);
      }
      out["points"].push_back(row);
    }
    for (int r = 0; r < routes->rowCount(); ++r) {
      const auto line = parsePoints(cell(routes, r, 1));
      if (!line) {
        errors << tr("排水管 %1 行目の経路").arg(r + 1);
        continue;
      }
      json row = {{"kind", static_cast<QComboBox*>(routes->cellWidget(r, 0))->currentData().toString().toStdString()},
                  {"points", *line}};
      if (!cell(routes, r, 2).isEmpty()) row["pipe"] = cell(routes, r, 2).toStdString();
      if (!cell(routes, r, 3).isEmpty()) row["slope"] = cell(routes, r, 3).toStdString();
      out["routes"].push_back(row);
    }
    for (int r = 0; r < sewers->rowCount(); ++r) {
      const auto line = parsePoints(cell(sewers, r, 0));
      if (!line) {
        errors << tr("公共下水道 %1 行目の位置").arg(r + 1);
        continue;
      }
      json row = {{"points", *line}};
      if (!cell(sewers, r, 1).isEmpty()) row["label"] = cell(sewers, r, 1).toStdString();
      out["sewers"].push_back(row);
    }
    for (int r = 0; r < walls->rowCount(); ++r) {
      const auto line = parsePoints(cell(walls, r, 0));
      if (!line) {
        errors << tr("擁壁 %1 行目の位置").arg(r + 1);
        continue;
      }
      json row = {{"points", *line},
                  {"existing", static_cast<QCheckBox*>(walls->cellWidget(r, 3))->isChecked()}};
      if (!cell(walls, r, 1).isEmpty()) {  // lane mcpaudit2: a word was dropped without a word
        bool ok = false;
        const double h = cell(walls, r, 1).toDouble(&ok);
        if (!ok || h < 0) {
          errors << tr("擁壁 %1 行目の高さ（mm の数）").arg(r + 1);
          continue;
        }
        if (h > 0) row["height_mm"] = h;
      }
      if (!cell(walls, r, 2).isEmpty()) row["structure"] = cell(walls, r, 2).toStdString();
      if (!cell(walls, r, 4).isEmpty()) row["note"] = cell(walls, r, 4).toStdString();
      out["retaining_walls"].push_back(row);
    }
    for (int r = 0; r < tanks->rowCount(); ++r) {
      bool okX = false, okY = false;
      const double x = cell(tanks, r, 0).toDouble(&okX), y = cell(tanks, r, 1).toDouble(&okY);
      if (!okX || !okY) {
        errors << tr("浄化槽 %1 行目の位置").arg(r + 1);
        continue;
      }
      json row = {{"at", {x, y}}};
      bool bad = false;
      for (const auto& [column, key] : std::vector<std::pair<int, const char*>>{
               {2, "width_mm"}, {3, "length_mm"}, {5, "people"}, {9, "bod_removal"}, {10, "bod_out"}, {11, "coliform"}}) {
        if (cell(tanks, r, column).isEmpty()) continue;
        bool ok = false;
        const double v = cell(tanks, r, column).toDouble(&ok);
        if (!ok) bad = true;
        else row[key] = v;
      }
      if (bad) {
        errors << tr("浄化槽 %1 行目の数").arg(r + 1);
        continue;
      }
      const QString zone = static_cast<QComboBox*>(tanks->cellWidget(r, 12))->currentData().toString();
      if (!zone.isEmpty()) row["zone"] = zone.toStdString();
      for (const auto& [column, key] : std::vector<std::pair<int, const char*>>{
               {4, "name"}, {6, "people_method"}, {7, "model"}, {8, "method"}, {13, "volumes"}, {14, "discharge"},
               {15, "structure"}, {16, "note"}})
        if (!cell(tanks, r, column).isEmpty()) row[key] = cell(tanks, r, column).toStdString();
      out["septic_tanks"].push_back(row);
    }
    if (const QString d = disposal->currentData().toString(); !d.isEmpty()) out["disposal"] = d.toStdString();
    if (noWall->isChecked()) out["no_retaining_wall"] = true;
    if (!outlet->text().trimmed().isEmpty()) out["rain_outlet"] = outlet->text().trimmed().toStdString();
    if (!source->text().trimmed().isEmpty()) out["source"] = source->text().trimmed().toStdString();
    if (!errors.isEmpty()) {
      message->setText(tr("x,y; x,y の形で入れます：%1").arg(errors.join(QStringLiteral("、"))));
      return;
    }
    const auto done = modeler_.setSiteDrainage(out.dump());
    if (!done) {
      message->setText(QString::fromStdString(done.message()));
      return;
    }
    dialog.accept();
  });
  dialog.resize(960, 620);  // lane uxreview2: its tables were cut at the width of the words above them
  if (dialog.exec() == QDialog::Accepted) setStatus(tr("配置図の排水・擁壁を入れました（Ctrl+Z で戻せます）"));
}

}  // namespace sbr::app
