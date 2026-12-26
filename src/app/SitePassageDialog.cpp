// Lane refcompare1 (docs/lanes/refcompare1.md): 敷地内の通路 (施行令 第128条) and the main entrance on the screen. The line from
// the exit to the road: the lines selected on the site, or the app's candidate (straight from the 玄関); the width is the
// person's. Kept with Modeler::setSitePassages (one undo step); the AI does the same with set_site_passage.
#include "MainWindow.h"

#include <cmath>
#include <optional>

#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include <BRepTools_WireExplorer.hxx>
#include <BRep_Tool.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Edge.hxx>
#include <TopoDS_Vertex.hxx>
#include <TopoDS_Wire.hxx>
#include <nlohmann/json.hpp>

#include "sbr/doc/SitePassage.h"

namespace sbr::app {
namespace {
using json = nlohmann::json;
QString text(const std::string& s) { return QString::fromStdString(s); }
QString pointsText(const std::vector<std::array<double, 2>>& points) {
  QStringList parts;
  for (const auto& p : points) parts << QStringLiteral("%1,%2").arg(p[0], 0, 'f', 0).arg(p[1], 0, 'f', 0);
  return parts.join(QStringLiteral("; "));
}
std::optional<json> parsePoints(const QString& given) {
  json out = json::array();
  for (const auto& part : given.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
    const auto xy = part.split(QLatin1Char(','));
    if (xy.size() != 2) return std::nullopt;
    bool okX = false, okY = false;
    const double x = xy[0].trimmed().toDouble(&okX), y = xy[1].trimmed().toDouble(&okY);
    if (!okX || !okY) return std::nullopt;
    out.push_back({x, y});
  }
  return out;
}
}  // namespace

void MainWindow::showSitePassageDialog() {
  const auto& doc = modeler_.document();
  const doc::SitePassages given = doc::sitePassagesOf(doc);

  std::vector<std::vector<std::array<double, 2>>> picked;  // the selected lines (world X, Y)
  for (const auto& id : selection_) {
    const auto* object = doc.find(id);
    if (!object || object->shape.IsNull()) continue;
    const auto shape = doc.worldShape(*object);
    if (TopExp_Explorer(shape, TopAbs_FACE).More()) continue;
    std::vector<std::array<double, 2>> points;
    const auto ends = [&](const TopoDS_Edge& edge) {
      TopoDS_Vertex first, last;
      TopExp::Vertices(edge, first, last, Standard_True);
      for (const TopoDS_Vertex& v : {first, last}) {
        if (v.IsNull()) continue;
        const gp_Pnt p = BRep_Tool::Pnt(v);
        if (points.empty() || std::hypot(points.back()[0] - p.X(), points.back()[1] - p.Y()) >= 1.0) points.push_back({p.X(), p.Y()});
      }
    };
    if (TopExp_Explorer w(shape, TopAbs_WIRE); w.More())
      for (BRepTools_WireExplorer e(TopoDS::Wire(w.Current())); e.More(); e.Next()) ends(e.Current());
    else
      for (TopExp_Explorer e(shape, TopAbs_EDGE); e.More(); e.Next()) ends(TopoDS::Edge(e.Current()));
    if (points.size() >= 2) picked.push_back(std::move(points));
  }

  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("sitePassageDialog"));
  dialog.setWindowTitle(tr("敷地内の通路・主な出入口"));
  auto* layout = new QVBoxLayout(&dialog);
  const auto review = doc::sitePassageReview(doc);
  auto* lead = new QLabel(tr("屋外への出口から道（又は公園・広場などの空地）までの通路です。配置図に、線・有効幅・主な出入口の印（▲）が出ます。\n"
                             "この建物（令127条・128条）：%1 — %2。\n当たる時に要る幅員：%3 mm 以上（%4）。入れた幅との比べで、適合の判定ではありません。")
                              .arg(text(review.applies), text(review.reason))
                              .arg(review.requiredMm, 0, 'f', 0)
                              .arg(text(review.requiredWhy)));
  lead->setObjectName(QStringLiteral("sitePassageLead"));
  lead->setWordWrap(true);
  layout->addWidget(lead);
  auto* table = new QTableWidget(0, 4);
  table->setObjectName(QStringLiteral("sitePassageTable"));
  table->setHorizontalHeaderLabels({tr("位置：出口から道まで（x,y; x,y …）"), tr("有効幅 (mm)"), tr("行き先（道／空地）"), tr("備考")});
  table->verticalHeader()->setVisible(false);
  table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
  table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
  layout->addWidget(table, 1);
  const auto addRow = [table, this](const std::vector<std::array<double, 2>>& points, double width, bool open, const QString& note) {
    const int at = table->rowCount();
    table->insertRow(at);
    table->setItem(at, 0, new QTableWidgetItem(pointsText(points)));
    table->setItem(at, 1, new QTableWidgetItem(width > 0 ? QString::number(width) : QString()));
    table->setItem(at, 2, new QTableWidgetItem(open ? tr("空地") : tr("道")));
    table->setItem(at, 3, new QTableWidgetItem(note));
    table->setCurrentCell(at, 1);
  };
  for (const auto& p : given.passages) addRow(p.points, p.widthMm, p.to == "open_space", text(p.note));
  auto* row = new QHBoxLayout;
  const auto button = [&](const QString& words, const char* name) {
    auto* b = new QPushButton(words);
    b->setObjectName(QString::fromLatin1(name));
    row->addWidget(b);
    return b;
  };
  auto* candidate = button(tr("玄関から道までの候補を足す"), "sitePassageCandidate");
  auto* fromLines = button(tr("選んだ線から足す"), "sitePassageFromLines");
  auto* remove = button(tr("選んだ行を消す"), "sitePassageRemove");
  row->addStretch();
  layout->addLayout(row);
  auto* form = new QFormLayout;
  auto* entrance = new QLineEdit(given.entrance ? pointsText({*given.entrance}) : QString());
  entrance->setObjectName(QStringLiteral("sitePassageEntrance"));
  entrance->setPlaceholderText(doc::mainEntrance(doc) ? tr("空なら、玄関の外の扉に付けます") : tr("玄関の外の扉が見つかりません。x,y で入れます"));
  auto* source = new QLineEdit(text(given.source));
  source->setObjectName(QStringLiteral("sitePassageSource"));
  form->addRow(tr("主な出入口の位置（x,y）"), entrance);
  form->addRow(tr("確認資料"), source);
  layout->addLayout(form);
  auto* message = new QLabel;
  message->setObjectName(QStringLiteral("sitePassageMessage"));
  message->setWordWrap(true);
  layout->addWidget(message);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("通路を決める"));
  layout->addWidget(buttons);

  connect(candidate, &QPushButton::clicked, &dialog, [&] {
    const auto points = doc::sitePassageCandidate(modeler_.document());
    if (points.size() < 2) {
      message->setText(tr("玄関の外の扉か、道路の辺が見つからないので、候補を出せません。敷地に線を描いて選んでから開きます。"));
      return;
    }
    addRow(points, 0, false, QString());
    message->setText(tr("候補の線を足しました。有効幅（塀・設備などを除いた通れる幅）を入れます。"));
  });
  connect(fromLines, &QPushButton::clicked, &dialog, [&] {
    if (picked.empty()) {
      message->setText(tr("先に敷地に出口から道までの線を描き、選んでから開きます（今は選ばれていません）。"));
      return;
    }
    for (const auto& line : picked) addRow(line, 0, false, QString());
    message->setText(tr("%1 本を足しました。有効幅を入れます。").arg(picked.size()));
  });
  connect(remove, &QPushButton::clicked, &dialog, [&] {
    if (table->currentRow() >= 0) table->removeRow(table->currentRow());
  });
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
    json out = json::object();
    for (int i = 0; i < table->rowCount(); ++i) {
      const auto cell = [&](int c) { return table->item(i, c) ? table->item(i, c)->text().trimmed() : QString(); };
      const auto points = parsePoints(cell(0));
      bool ok = true;
      const double width = cell(1).isEmpty() ? 0.0 : cell(1).remove(QLatin1Char(',')).toDouble(&ok);
      const bool open = cell(2) == tr("空地");
      if (!points || !ok || (!open && cell(2) != tr("道"))) {
        message->setText(tr("%1 行目：位置は x,y; x,y、有効幅は mm の数、行き先は「道」か「空地」で入れます。").arg(i + 1));
        return;
      }
      json p{{"points", *points}, {"to", open ? "open_space" : "road"}};
      if (width != 0) p["width_mm"] = width;
      if (!cell(3).isEmpty()) p["note"] = cell(3).toStdString();
      out["passages"].push_back(std::move(p));
    }
    if (!entrance->text().trimmed().isEmpty()) {
      const auto p = parsePoints(entrance->text());
      if (!p || p->size() != 1) {
        message->setText(tr("主な出入口の位置は x,y（mm）で入れます。"));
        return;
      }
      out["entrance"] = p->front();
    }
    if (!source->text().trimmed().isEmpty()) out["source"] = source->text().trimmed().toStdString();
    if (const auto done = modeler_.setSitePassages(out.dump()); !done) {
      message->setText(text(done.message()));
      return;
    }
    dialog.accept();
  });
  dialog.resize(760, 460);
  if (dialog.exec() == QDialog::Accepted) setStatus(tr("敷地内の通路を入れました（Ctrl+Z で戻せます）。配置図に出ます"));
  else setStatus(tr("敷地内の通路の画面を閉じました（変えていません）"));
}

}  // namespace sbr::app
