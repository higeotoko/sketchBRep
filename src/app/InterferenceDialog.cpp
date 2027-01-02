// Lane smalltools (docs/lanes/smalltools.md): see InterferenceDialog.h.
#include "InterferenceDialog.h"
#include "ListNames.h"
#include "DialogButtons.h"
#include "StatusGuide.h"  // lane uifix3: 「くわしく」

#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRep_Builder.hxx>
#include <Bnd_Box.hxx>
#include <TopoDS_Compound.hxx>
#include <gp_Pnt.hxx>

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

#include <nlohmann/json.hpp>

#include "MainWindow.h"
#include "Viewport.h"
#include "sbr/Interference.h"
#include "sbr/doc/SelectionTools.h"

namespace sbr::app {
namespace {
using json = nlohmann::json;

gp_Pnt pnt(const json& p) { return gp_Pnt(p[0].get<double>(), p[1].get<double>(), p[2].get<double>()); }

// The overlap's box as its 12 edges (a marker the person sees through the model).
void addBoxEdges(BRep_Builder& builder, TopoDS_Compound& into, const json& bounds) {
  const gp_Pnt lo = pnt(bounds["min"]), hi = pnt(bounds["max"]);
  const double e = 5;  // a flat overlap still shows as a box
  const double x[2] = {lo.X() - e, hi.X() + e}, y[2] = {lo.Y() - e, hi.Y() + e}, z[2] = {lo.Z() - e, hi.Z() + e};
  const auto corner = [&](int i, int j, int k) { return gp_Pnt(x[i], y[j], z[k]); };
  for (int a = 0; a < 2; ++a)
    for (int b = 0; b < 2; ++b) {
      builder.Add(into, BRepBuilderAPI_MakeEdge(corner(0, a, b), corner(1, a, b)).Edge());
      builder.Add(into, BRepBuilderAPI_MakeEdge(corner(a, 0, b), corner(a, 1, b)).Edge());
      builder.Add(into, BRepBuilderAPI_MakeEdge(corner(a, b, 0), corner(a, b, 1)).Edge());
    }
}

QString nameOf(const doc::Document& d, const std::string& id, const std::string& name) {
  std::string label;
  if (const doc::Object* o = d.find(id)) doc::similarKey(d, *o, doc::SimilarBy::Kind, &label);
  if (const doc::Object* o = d.find(id); o && o->attributes.count("kind") && label == o->attributes.at("kind")) label.clear();  // no word for it
  if (name.empty()) return QString::fromStdString(label);
  // Lane uifuzz1: a part of a frame by what it is and where (「通し柱 6/6/1」).
  if (const QString said = withPartNames(QString::fromStdString(name)); label.empty() || said != QString::fromStdString(name)) return said;
  return QStringLiteral("%1（%2）").arg(QString::fromStdString(name), QString::fromStdString(label));
}
}  // namespace

InterferenceDialog::InterferenceDialog(MainWindow* window)
    : QDialog(window), window_(window), viewport_(&window->viewport()) {
  setObjectName(QStringLiteral("interferenceDialog"));
  setWindowTitle(tr("干渉検査（立体の重なり）"));
  resize(820, 460);
  auto* layout = new QVBoxLayout(this);
  auto* explanation = new DetailNote(tr("立体が重なっている所を探します。形の重なりだけで、耐力・納まりの合否ではありません。"),
                             tr("行を選ぶと 2 つの物を選び、その所へ寄ります（橙の箱が重なり）。\n木造の架構の部材どうしは「構造の診断」（COM-01）が見るので、ここでは見ません。\n壁と中の部材など、わざと重ねて描く組は表で外します（下の行にカーソルを置くと理由）。"), this);
  layout->addWidget(explanation);
  scope_ = new QLabel(this);
  scope_->setObjectName(QStringLiteral("interferenceScope"));
  layout->addWidget(scope_);
  table_ = new QTableWidget(this);
  table_->setObjectName(QStringLiteral("interferenceTable"));
  table_->setColumnCount(4);
  table_->setHorizontalHeaderLabels({tr("物 A"), tr("物 B"), tr("重なり cm³"), tr("場所 X, Y, Z（mm）")});
  table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
  table_->setSelectionBehavior(QAbstractItemView::SelectRows);
  table_->setSelectionMode(QAbstractItemView::SingleSelection);
  table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  layout->addWidget(table_);
  status_ = new QLabel(this);
  status_->setObjectName(QStringLiteral("interferenceStatus"));
  status_->setWordWrap(true);
  layout->addWidget(status_);
  hidden_ = new QCheckBox(tr("隠した物も調べる"), this);
  hidden_->setObjectName(QStringLiteral("interferenceHidden"));
  layout->addWidget(hidden_);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
  buttons->button(QDialogButtonBox::Close)->setText(tr("閉じる"));
  auto* selected = buttons->addButton(tr("選んだ物で調べる"), QDialogButtonBox::ActionRole);
  selected->setObjectName(QStringLiteral("interferenceCheckSelection"));
  auto* whole = buttons->addButton(tr("モデル全体で調べる"), QDialogButtonBox::ActionRole);
  markMain(selected), markMain(whole);
  whole->setObjectName(QStringLiteral("interferenceCheckModel"));
  layout->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
  connect(selected, &QPushButton::clicked, this, [this] { check(window_->selection()); });
  connect(whole, &QPushButton::clicked, this, [this] { check({}); });
  connect(hidden_, &QCheckBox::toggled, this, [this] { check(ids_); });
  connect(table_, &QTableWidget::itemSelectionChanged, this, [this] { showRow(table_->currentRow()); });
  connect(this, &QDialog::finished, this, [this] {
    if (viewport_) viewport_->setInspectionMarker({});
  });
  auto* poll = new QTimer(this);
  poll->setInterval(200);
  connect(poll, &QTimer::timeout, this, [this] {
    if (!result_.empty() && sequence_ != window_->modeler().document().sequence())
      clear(tr("モデルが変わりました。「選んだ物で調べる」か「モデル全体で調べる」でもう一度調べます。"));
  });
  poll->start();
}

InterferenceDialog::~InterferenceDialog() {
  if (viewport_) viewport_->setInspectionMarker({});
}

void InterferenceDialog::clear(const QString& why) {
  result_.clear();
  const QSignalBlocker block(table_);
  table_->setRowCount(0);
  status_->setText(why);
  if (viewport_) viewport_->setInspectionMarker({});
}

void InterferenceDialog::check(const std::vector<std::string>& ids) {
  ids_ = ids;
  interference::Options options;
  options.ids = ids;
  options.includeHidden = hidden_->isChecked();
  json r;
  try {
    r = interference::checkInterference(window_->modeler().document(), options);
  } catch (const std::exception& e) {
    clear(QString::fromStdString(e.what()));
    return;
  }
  result_ = r.dump();
  sequence_ = r["sequence"].get<std::uint64_t>();
  const std::string scope = r["scope"];
  scope_->setText(scope == "model" ? tr("モデル全体（%1 個の立体）").arg(r["checked_objects"].get<long long>())
                  : scope == "selection"
                      ? tr("選んだ物どうし（%1 個の立体）").arg(r["objects_in_scope"].get<long long>())
                      : tr("選んだ物と、ほかの全部（%1 個の立体）").arg(r["checked_objects"].get<long long>()));
  const doc::Document& d = window_->modeler().document();
  {
    const QSignalBlocker block(table_);
    table_->setRowCount(0);
    for (const json& c : r["clashes"]) {
      const int row = table_->rowCount();
      table_->insertRow(row);
      const json& p = c["center"];
      const QStringList values{nameOf(d, c["a"], c["a_name"]), nameOf(d, c["b"], c["b_name"]),
                               QString::number(c["volume_mm3"].get<double>() / 1000.0, 'f', 1),
                               QStringLiteral("%1, %2, %3")
                                   .arg(p[0].get<double>(), 0, 'f', 0)
                                   .arg(p[1].get<double>(), 0, 'f', 0)
                                   .arg(p[2].get<double>(), 0, 'f', 0)};
      for (int column = 0; column < values.size(); ++column) {
        auto* item = new QTableWidgetItem(values[column]);
        item->setToolTip(values[column]);
        table_->setItem(row, column, item);
      }
    }
  }
  QStringList allowed;
  long long allowedPairs = 0;
  for (const json& a : r["allowed"]) {
    allowedPairs += a["pairs"].get<long long>();
    allowed << QStringLiteral("%1（%2 組）：%3")
                   .arg(QString::fromStdString(a["id"]))
                   .arg(a["pairs"].get<long long>())
                   .arg(QString::fromStdString(a["reason"]));
  }
  const long long count = r["count"].get<long long>();
  const long long notReached = r["time_limit"]["pairs_not_checked"].get<long long>();  // lane fuzz1
  QString text = count == 0 ? (notReached > 0 ? tr("見た範囲では、重なりは見つかりませんでした。") : tr("重なりは見つかりませんでした。"))
                            : tr("重なり %1 か所。").arg(count);
  if (r["listed"].get<long long>() < count) text += tr("（大きい順に %1 か所を表示）").arg(r["listed"].get<long long>());
  text += tr("架構の部材どうし %1 組は COM-01 へ、わざと重ねる組 %2 組は外しました。")
              .arg(r["pairs"]["covered_by_com01"].get<long long>())
              .arg(allowedPairs);
  if (!r["not_evaluated"].empty()) text += tr("形状演算ができず未評価 %1 組。").arg(r["not_evaluated"].size());
  if (notReached > 0) text += tr("時間の上限に届き、%1 組は見ていません（未評価）。見る物をしぼって調べます。").arg(notReached);
  if (r["not_solid"].get<long long>() > 0) text += tr("閉じた立体でない物 %1 個は見ていません。").arg(r["not_solid"].get<long long>());
  status_->setText(text);
  status_->setToolTip(allowed.join(QStringLiteral("\n")));
  showAll();
}

void InterferenceDialog::showAll() {
  if (!viewport_ || result_.empty()) return;
  const json r = json::parse(result_);
  TopoDS_Compound marks;
  BRep_Builder builder;
  builder.MakeCompound(marks);
  for (const json& c : r["clashes"]) addBoxEdges(builder, marks, c["bounds"]);
  viewport_->setInspectionMarker(r["clashes"].empty() ? TopoDS_Shape() : TopoDS_Shape(marks));
}

void InterferenceDialog::showRow(int row) {
  if (result_.empty() || sequence_ != window_->modeler().document().sequence()) return;
  const json r = json::parse(result_);
  if (row < 0 || row >= static_cast<int>(r["clashes"].size())) {
    showAll();
    return;
  }
  const json& c = r["clashes"][row];
  window_->setSelection({c["a"].get<std::string>(), c["b"].get<std::string>()});
  if (!viewport_) return;
  TopoDS_Compound marks;
  BRep_Builder builder;
  builder.MakeCompound(marks);
  addBoxEdges(builder, marks, c["bounds"]);
  viewport_->setInspectionMarker(marks);
  // Go there: the overlap with room around it (at least 1.5 m), not the two whole objects (a wall is long).
  Bnd_Box box;
  box.Add(pnt(c["bounds"]["min"]));
  box.Add(pnt(c["bounds"]["max"]));
  box.Enlarge(1500);
  viewport_->fitBox(box);
}

}  // namespace sbr::app
