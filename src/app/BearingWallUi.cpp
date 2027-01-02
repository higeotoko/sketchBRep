// Lane bearingwall (M-5, docs/lanes/bearingwall.md): 耐力壁を入れる on the screen. Click a wall (or two columns), then
// in the properties panel's 「耐力壁を入れる」 or 木造 › 耐力壁を入れる... choose the interval and the kind: the same
// command as the AI's (add_bearing_wall, through the AI bridge: previewed, then applied as one undo step). A refusal
// is told with its reasons and how to put it right; nothing is changed then.
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QEventLoop>
#include <QListWidget>
#include <QMouseEvent>
#include <QFormLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QGuiApplication>
#include <QStatusBar>
#include <QScrollArea>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <optional>
#include <vector>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <Bnd_Box.hxx>
#include <nlohmann/json.hpp>

#include "AiBridge.h"
#include "BearingWallKindRows.h"  // lane gui2
#include "MainWindow.h"
#include "Messages.h"
#include "InputLinks.h"
#include "Viewport.h"
#include "sbr/ConstructionWall.h"  // lane wallpart1
#include "sbr/BearingWall.h"
#include "sbr/doc/Schedules.h"

namespace sbr::app {
using json = nlohmann::json;

// Lane trialguide1: what became of 「壁入力完了」 with the walls just put in (complete_when_enough).
static QString completedText(const json& result) {
  const json done = result.value("walls_complete", json::object());
  const auto names = [&done](const char* key) {
    QStringList out;
    const json list = done.is_object() ? done.value(key, json::array()) : json::array();
    for (const auto& n : list) out << QString::fromStdString(n.get<std::string>());
    return out.join(QStringLiteral("・"));
  };
  QString text;
  if (const QString marked = names("marked"); !marked.isEmpty())
    text += MainWindow::tr("%1は足りました（「壁入力完了」に印を付けました）。").arg(marked);
  if (const QString balance = names("balance"); !balance.isEmpty())
    text += MainWindow::tr("%1は長さは足りましたが、配置のつり合い（四分割法）がまだです。").arg(balance);
  // Lane trialwalk1: a quantity that cannot be worked out says what is lacking, and where it is put in.
  const json unknown = done.is_object() ? done.value("not_evaluated", json::array()) : json::array();
  for (const auto& f : unknown) {
    QStringList why;
    const json reasons = f.value("reasons", json::array());
    for (const auto& r : reasons) why << withoutAiWords(QString::fromStdString(r.get<std::string>()));
    const auto more = why.size() - 2;
    if (more > 0) why = why.mid(0, 2);
    text += (f.value("model_short", false) ? MainWindow::tr("%1の壁量は%2%3（ツール › 木造 › 木造の壁量 で直します）。")
                                           : MainWindow::tr("%1の壁量はまだ計算できません：%2%3（ツール › 木造 › 木造の壁量 で入れます）。"))
                .arg(QString::fromStdString(f.value("name", std::string())), why.join(QStringLiteral("、")),
                     more > 0 ? MainWindow::tr(" ほか %1 件").arg(more) : QString());
  }
  return text;
}

// Lane blankwalk1 (S22): 3 to 7 seconds with the words of the step before and nothing moving. The words on the bar and the wait
// cursor while it works (no window: nothing to be taken for the one asked for).
namespace {
struct Working {
  Working(MainWindow* window, const QString& words) {
    window->setStatus(words);
    for (QWidget* bar : window->findChildren<QStatusBar*>()) bar->repaint();
    QGuiApplication::setOverrideCursor(Qt::WaitCursor);
  }
  ~Working() { QGuiApplication::restoreOverrideCursor(); }
};
}  // namespace

bool MainWindow::putBearingWall(const std::string& argsJson) {
  json args = json::parse(argsJson);
  args["complete_when_enough"] = true;
  args["preview"] = true;
  const Working working(this, tr("耐力壁と、柱・金物・壁量を計算しています…"));
  const json preview = json::parse(aiBridge_->executeForPerson(json{{"command", "add_bearing_wall"}, {"args", args}}.dump()));
  const auto refused = [this](const json& list, const QString& fallback) {
    QStringList lines;
    for (const auto& r : list)
      lines << tr("・%1\n　直し方：%2")
                   .arg(withoutAiWords(QString::fromStdString(r.value("reason", std::string()))))
                   .arg(withoutAiWords(QString::fromStdString(r.value("fix", std::string()))));
    const QString text = tr("耐力壁を入れられません（何も変えていません）\n%1").arg(lines.isEmpty() ? fallback : lines.join(QStringLiteral("\n")));
    reportError(text);
    // Lane gui3 (hands-on report 2026-12-17): the status bar's notice goes in seconds and named only the AI's command.
    // A refusal the wall calculation's window puts right stays on the screen, with the button that opens that window.
    bool wallInputs = false;
    for (const auto& r : list) wallInputs |= r.value("rule", std::string()) == "WALLS";
    if (!wallInputs) return;
    auto* box = new QMessageBox(QMessageBox::Information, tr("耐力壁を入れられません"), text, QMessageBox::NoButton, this);
    box->setObjectName(QStringLiteral("bearingWallRefusedBox"));
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setWindowModality(Qt::NonModal);
    QPushButton* open = box->addButton(tr("木造の壁量を開く..."), QMessageBox::AcceptRole);
    open->setObjectName(QStringLiteral("bearingWallOpenWallQuantity"));
    box->addButton(tr("閉じる"), QMessageBox::RejectRole);
    connect(open, &QPushButton::clicked, this, [this] { QTimer::singleShot(0, this, [this] { showWallQuantityDialog(); }); });
    box->show();
  };
  if (!preview.value("ok", false)) {
    refused(json::array(), QString::fromStdString(preview.value("error", std::string())));
    return false;
  }
  const json& p = preview.at("result");
  if (p.value("status", std::string()) != "ok") {
    refused(p.value("refused", json::array()), tr("理由が分かりません"));
    return false;
  }
  args["preview"] = false;
  args["expected_revision"] = p.at("revision");
  const json done = json::parse(aiBridge_->executeForPerson(json{{"command", "add_bearing_wall"}, {"args", args}}.dump()));
  if (!done.value("ok", false)) {
    refused(json::array(), QString::fromStdString(done.value("error", std::string())));
    return false;
  }
  const json& r = done.at("result");
  QString text = tr("耐力壁 %1 を入れました（%2 階 %3〜%4、%5）")
                     .arg(QString::fromStdString(r.value("id", std::string())))
                     .arg(r.value("storey", 1))
                     .arg(QString::fromStdString(r.value("from", std::string())))
                     .arg(QString::fromStdString(r.value("to", std::string())))
                     .arg(QString::fromStdString(r.value("kind_name", std::string())));
  if (!r.value("columns_added", json::array()).empty()) text += tr("。端の柱を %1 本足しました").arg(r.at("columns_added").size());
  // Lane facepanel (M-7): the 面材's sheets and the studs / 受け材 under their joints.
  if (r.contains("panel_frame")) {
    const json& f = r.at("panel_frame");
    text += tr("。面材 %1 枚（%2・%3）").arg(f.value("sheets", 0))
                .arg(QString::fromStdString(r.at("panel").value("material_name", r.at("panel").value("material", std::string()))))
                .arg(QString::fromStdString(r.at("panel").value("nail", std::string())));
    const auto studs = f.value("joint_studs", json::array()).size() + f.value("field_studs", json::array()).size();
    if (studs > 0) text += tr("、継ぎ目・板の中の間柱 %1 本").arg(studs);
    if (!f.value("blocking", json::array()).empty()) text += tr("、受け材 %1 本").arg(f.at("blocking").size());
  }
  // Lane refbuild4: an inside corner with another wall's 面材: what was made, and that it is not counted.
  if (r.contains("panel_corners"))
    text += tr("。入隅でほかの耐力壁の面材と当たるので、柱の脇に受け材を入れて止めました（この納まりの壁は壁量に数えません：未評価。数えるなら面材を反対の面に張ります）");
  if (!r.value("panel_problems", json::array()).empty())
    text += tr("（面材の仕様が告示1100号 別表第二の行に合わないので壁量に数えません：%1）")
                .arg(QString::fromStdString(r.at("panel_problems")[0].get<std::string>()));
  const json after = r.value("effect", json::object()).value("wall_quantity_after", json::object()).value("row", json::object());
  if (after.value("existing_m", json()).is_number() && after.value("required_m", json()).is_number())
    // Lane guifix4 (hands-on 7-2): which storey and direction the figures are of.
    text += tr("。%1 %2 方向の壁量 %3 m／必要 %4 m")
                .arg(QString::fromStdString(after.value("name", after.value("floor", std::string()))),
                     QString::fromStdString(after.value("direction", std::string())))
                .arg(after.at("existing_m").get<double>(), 0, 'f', 2)
                .arg(after.at("required_m").get<double>(), 0, 'f', 2) +
            (!construction::leftOutWords(after).empty() ? tr("：%1").arg(QString::fromStdString(construction::leftOutWords(after))) : QString());  // lane wallpart1
  if (!r.value("wall", json::object()).value("verified", false)) text += tr("（仕様を確かめるまで壁量に数えません）");
  setStatus(text + tr("。") + completedText(r) + tr("Ctrl+Z で戻せます"));
  refreshPanels();
  return true;
}

// Lane guidefix1 (不具合 11): several bearing walls at once: add_bearing_walls previewed, then applied as one undo step. A
// refusal (which place, why, how to put it right) stays on the screen; nothing is changed then.
bool MainWindow::putBearingWalls(const std::string& listJson) {
  json args = {{"walls", json::parse(listJson)}, {"preview", true}, {"complete_when_enough", true}};
  const auto refused = [this](const QString& why, bool wallInputs = false) {
    const QString text = tr("耐力壁をまとめて入れられません（何も変えていません）\n%1").arg(withoutAiWords(why));
    reportError(text);
    auto* box = new QMessageBox(QMessageBox::Information, tr("耐力壁を入れられません"), text, QMessageBox::NoButton, this);
    box->setObjectName(QStringLiteral("bearingWallsRefusedBox"));
    if (wallInputs) {  // the window that puts it right, as for one wall
      QPushButton* open = box->addButton(tr("木造の壁量を開く..."), QMessageBox::AcceptRole);
      connect(open, &QPushButton::clicked, this, [this] { QTimer::singleShot(0, this, [this] { showWallQuantityDialog(); }); });
    }
    box->addButton(tr("閉じる"), QMessageBox::RejectRole);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setWindowModality(Qt::NonModal);
    box->show();
    return false;
  };
  const Working working(this, tr("耐力壁 %1 か所と、柱・金物・壁量を計算しています…").arg(args.at("walls").size()));
  // Lane blankwalk5: put in at once (refused as a whole, nothing changed, as the preview would): previewed first, 19 places took the
  // frame made again twice, 7 to 9 seconds. What is refused is asked again as a preview, which tells each reason and its way out.
  args["preview"] = false;
  args["expected_revision"] = modeler_.history().revision();
  json done = json::parse(aiBridge_->executeForPerson(json{{"command", "add_bearing_walls"}, {"args", args}}.dump()));
  if (!done.value("ok", false)) {
    args["preview"] = true;
    args.erase("expected_revision");
    const json preview = json::parse(aiBridge_->executeForPerson(json{{"command", "add_bearing_walls"}, {"args", args}}.dump()));
    if (!preview.value("ok", false)) return refused(userMessage(QString::fromStdString(preview.value("error", std::string()))));
    const json& p = preview.at("result");
    if (p.value("status", std::string()) != "ok") {
      QStringList lines;
      bool wallInputs = false;
      for (const auto& r : p.value("refused", json::array())) wallInputs |= r.value("rule", std::string()) == "WALLS";
      for (const auto& r : p.value("refused", json::array()))
        lines << tr("・%1\n　直し方：%2").arg(withoutAiWords(QString::fromStdString(r.value("reason", std::string()))), withoutAiWords(QString::fromStdString(r.value("fix", std::string()))));
      return refused(lines.isEmpty() ? tr("理由が分かりません") : lines.join(QStringLiteral("\n")), wallInputs);
    }
    args["preview"] = false;
    args["expected_revision"] = p.at("revision");
    done = json::parse(aiBridge_->executeForPerson(json{{"command", "add_bearing_walls"}, {"args", args}}.dump()));
    if (!done.value("ok", false)) return refused(userMessage(QString::fromStdString(done.value("error", std::string()))));
  }
  const json& r = done.at("result");
  QStringList rows;
  for (const auto& q : r.value("effect", json::object()).value("wall_quantity_after", json::array()))
    if (q.value("existing_m", json()).is_number() && q.value("required_m", json()).is_number())
      rows << tr("%1階 %2 方向 %3 m／必要 %4 m")
                  .arg(QString::fromStdString(q.at("floor").is_string() ? q.at("floor").get<std::string>() : q.at("floor").dump()),
                       QString::fromStdString(q.value("direction", std::string())))
                  .arg(q.at("existing_m").get<double>(), 0, 'f', 2)
                  .arg(q.at("required_m").get<double>(), 0, 'f', 2) +
              (!construction::leftOutWords(q).empty() ? tr("：%1").arg(QString::fromStdString(construction::leftOutWords(q))) : QString());  // lane wallpart1
  bool verified = true;
  for (const auto& w : args.at("walls")) verified = verified && w.value("verified", false);
  setStatus(tr("耐力壁を %1 か所に入れました。").arg(r.value("walls", json::array()).size()) +
            (rows.isEmpty() ? QString() : tr("壁量：%1。").arg(rows.join(QStringLiteral("、")))) +
            (verified ? QString() : tr("（仕様を確かめるまで壁量に数えません）")) + completedText(r) + tr("Ctrl+Z で 1 回で戻せます"));
  refreshPanels();
  return true;
}

// Lane trialwalk2: the walls that stand on the storey the plan shows (every wall in 3D): what 耐力壁を入れる is about when no
// wall is chosen. Four walls of each storey had to be found and Shift+clicked between the posts first.
static std::vector<doc::ObjectId> wallsOfPlan(const doc::Modeler& m, const Viewport& view) {
  std::vector<doc::ObjectId> out;
  std::optional<double> floor, next;
  if (view.planCut()) {
    floor = view.workOffset();
    for (const doc::FloorLevel& l : m.levels())
      if (doc::isFloorLevelName(l.name) && l.elevation > *floor + 1.0 && (!next || l.elevation < *next)) next = l.elevation;
  }
  for (const doc::Object& o : m.document().objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "wall") continue;
    if (floor) {
      const Bnd_Box box = m.document().worldBounds(o);
      if (box.IsVoid()) continue;
      const double z = box.CornerMin().Z() + box.GetGap();
      if (z < *floor - 300.0 || (next && z >= *next - 300.0)) continue;
    }
    out.push_back(o.id);
  }
  return out;
}

namespace {
// Space on several rows chosen (Shift or Ctrl+click): all of them ticked, or all of them cleared when the current one is.
class TickRows : public QObject {
 public:
  explicit TickRows(QListWidget* list) : QObject(list), list_(list) {}
  bool eventFilter(QObject*, QEvent* event) override {
    if (event->type() != QEvent::KeyPress || static_cast<QKeyEvent*>(event)->key() != Qt::Key_Space) return false;
    const QListWidgetItem* current = list_->currentItem();
    if (!current) return false;
    const Qt::CheckState to = current->checkState() == Qt::Checked ? Qt::Unchecked : Qt::Checked;
    for (QListWidgetItem* item : list_->selectedItems())
      if (item->flags() & Qt::ItemIsUserCheckable) item->setCheckState(to);
    return true;
  }

 private:
  QListWidget* list_;
};
}  // namespace

// Lane blankwalk5: the places of the window in the plan and in 3D, each a strip over its bay: those that can be chosen thin, those
// ticked filled, the row chosen in another colour. A press on one in the view chooses its row and ticks it (again: clears it);
// a press anywhere else is the view's own.
namespace {
constexpr const char* kPlaceMarks = "bearing_places";
Quantity_Color placeColor(bool current, bool ticked) {
  return current ? Quantity_Color(1.0, 0.45, 0.0, Quantity_TOC_sRGB)
         : ticked ? Quantity_Color(0.0, 0.62, 0.35, Quantity_TOC_sRGB)
                  : Quantity_Color(0.25, 0.55, 0.95, Quantity_TOC_sRGB);
}
class PlacesInView : public QObject {
 public:
  PlacesInView(QListWidget* list, const json& intervals, Viewport* view) : QObject(list), list_(list), view_(view) {
    for (const auto& i : intervals) {
      Place p;
      const json ends = i.value("ends_mm", json::array()), z = i.value("z_mm", json::array());
      if (ends.size() == 2 && z.size() == 2) {
        p.a = gp_Pnt(ends[0][0].get<double>(), ends[0][1].get<double>(), z[0].get<double>());
        p.b = gp_Pnt(ends[1][0].get<double>(), ends[1][1].get<double>(), z[0].get<double>());
        p.top = z[1].get<double>();
        p.known = p.a.Distance(p.b) > 1.0;
      }
      places_.push_back(p);
    }
    view_->installEventFilter(this);
    view_->setMarkLegend({{"青：耐力壁を入れられる区間（押すと印が付く）", placeColor(false, false)},
                          {"緑：印を付けた区間（窓の「入れる」で壁が入る）", placeColor(false, true)},
                          {"橙：今選んでいる区間（印の有無は窓の表で見る）", placeColor(true, false)}});
    QObject::connect(list_, &QListWidget::currentRowChanged, this, [this] { light(); });
    QObject::connect(list_, &QListWidget::itemChanged, this, [this] { light(); });
    light();
  }
  ~PlacesInView() override {
    if (!view_) return;
    view_->setMarks(kPlaceMarks, {});
    view_->setMarkLegend({});
  }
  bool eventFilter(QObject*, QEvent* event) override {
    if (event->type() != QEvent::MouseButtonPress && event->type() != QEvent::MouseButtonRelease) return false;
    const auto* mouse = static_cast<QMouseEvent*>(event);
    if (mouse->button() != Qt::LeftButton || mouse->modifiers() != Qt::NoModifier) return false;
    if (event->type() == QEvent::MouseButtonRelease) {
      const bool mine = pressed_ >= 0;
      pressed_ = -1;
      return mine;
    }
    pressed_ = at(mouse->pos());
    if (pressed_ < 0) return false;
    QListWidgetItem* item = list_->item(pressed_);
    if (item->flags() & Qt::ItemIsUserCheckable) item->setCheckState(item->checkState() == Qt::Checked ? Qt::Unchecked : Qt::Checked);
    list_->setCurrentRow(pressed_);
    list_->scrollToItem(item, QAbstractItemView::PositionAtCenter);
    return true;
  }

 private:
  struct Place {
    gp_Pnt a, b;
    double top = 0;
    bool known = false;
  };
  // The nearest place within reach of the cursor: in a plan its line, in 3D its middle line too.
  int at(const QPoint& pos) const {
    int best = -1;
    double nearest = 12.0;
    for (int i = 0; i < static_cast<int>(places_.size()); ++i) {
      const Place& p = places_[static_cast<std::size_t>(i)];
      if (!p.known) continue;
      for (const double z : {p.a.Z(), (p.a.Z() + p.top) / 2, p.top}) {
        const QPointF s = view_->toWidget(gp_Pnt(p.a.X(), p.a.Y(), z)), e = view_->toWidget(gp_Pnt(p.b.X(), p.b.Y(), z)), d = e - s, c = QPointF(pos) - s;
        const double length = QPointF::dotProduct(d, d);
        const double t = length > 1e-9 ? std::clamp(QPointF::dotProduct(c, d) / length, 0.0, 1.0) : 0.0;
        const QPointF off = c - t * d;
        if (const double away = std::hypot(off.x(), off.y()); away < nearest) nearest = away, best = i;
      }
    }
    return best;
  }
  void light() {
    if (!view_) return;
    std::vector<std::pair<TopoDS_Shape, Quantity_Color>> marks;
    for (int i = 0; i < static_cast<int>(places_.size()) && i < list_->count(); ++i) {
      const Place& p = places_[static_cast<std::size_t>(i)];
      if (!p.known) continue;
      const QListWidgetItem* item = list_->item(i);
      const bool current = i == list_->currentRow(), ticked = item->checkState() == Qt::Checked;
      if (!current && !ticked && !(item->flags() & Qt::ItemIsUserCheckable)) continue;
      const gp_Vec along(p.a, p.b), side = gp_Vec(0, 0, 1).Crossed(along).Normalized();
      const double wide = current ? 150.0 : 110.0;
      const gp_Vec in = along.Normalized() * 60.0, out = side * wide;
      // in a plan a strip on the floor (under the cut); in 3D a sheet up the bay
      BRepBuilderAPI_MakePolygon around;
      const double low = p.a.Z() + 20.0, high = p.top - 20.0;
      const gp_Pnt a = p.a.Translated(in), b = p.b.Translated(-in);
      if (view_->planCut()) {
        for (const gp_Pnt& c : {a.Translated(out), b.Translated(out), b.Translated(-out), a.Translated(-out)}) around.Add(gp_Pnt(c.X(), c.Y(), low));
      } else {
        for (const gp_Pnt& c : {gp_Pnt(a.X(), a.Y(), low), gp_Pnt(b.X(), b.Y(), low), gp_Pnt(b.X(), b.Y(), high), gp_Pnt(a.X(), a.Y(), high)}) around.Add(c);
      }
      around.Close();
      if (!around.IsDone()) continue;
      const Quantity_Color color = placeColor(current, ticked);
      if (!current && !ticked) {
        marks.emplace_back(around.Wire(), color);
        continue;
      }
      BRepBuilderAPI_MakeFace face(around.Wire(), Standard_True);
      if (face.IsDone()) marks.emplace_back(face.Shape(), color);
    }
    view_->setMarks(kPlaceMarks, marks);
  }

  QListWidget* list_;
  QPointer<Viewport> view_;
  std::vector<Place> places_;
  int pressed_ = -1;
};
}  // namespace

// Lane blankwalk2 (S21): how much of each direction the storeys of these places have now and need, as told after a wall is put in.
static QString quantityWords(const doc::Document& document, const json& saved, const json& intervals) {
  std::set<std::string> floors;
  for (const auto& i : intervals) {
    const int storey = i.value("args", json::object()).value("storey", i.value("storey", 0));
    if (storey >= 1 && static_cast<std::size_t>(storey) <= saved.at("floors").size())
      floors.insert(saved.at("floors")[static_cast<std::size_t>(storey - 1)].value("id", std::string()));
  }
  const auto checked = construction::checkWallQuantity(document);
  if (!checked) return {};
  QStringList lines;
  const json report = json::parse(*checked);
  for (const auto& row : report.value("rows", json::array())) {
    if (!floors.count(row.value("floor", std::string()))) continue;
    // Before the first wall is put in the walls are not yet said to be complete, and the check leaves the length open: here what is
    // counted so far is told, with a word where some are left out.
    const bool open = !row.value("existing_m", json()).is_number();
    const json have = open ? row.value("known_existing_m", json()) : row.at("existing_m"), need = row.value("required_m", json());
    const QString what = MainWindow::tr("%1 %2 方向").arg(QString::fromStdString(row.value("name", row.value("floor", std::string()))),
                                                       QString::fromStdString(row.value("direction", std::string())));
    const QString now = have.is_number() ? MainWindow::tr("%1 m").arg(have.get<double>(), 0, 'f', 2) : MainWindow::tr("未評価");
    if (!need.is_number()) {
      lines << MainWindow::tr("%1：今 %2／必要な長さは未評価（「木造の壁量」の入力が足りません）").arg(what, now);
      continue;
    }
    QString line = MainWindow::tr("%1：今 %2／必要 %3 m").arg(what, now).arg(need.get<double>(), 0, 'f', 2);
    if (have.is_number()) {
      const double more = construction::wallRowNeeded(row).value_or(need.get<double>()) - have.get<double>();  // lane oneanswer1
      line += more > 0.0 ? MainWindow::tr("（あと %1 m）").arg(std::ceil(more * 100.0 - 1e-6) / 100.0, 0, 'f', 2) : MainWindow::tr("（長さは足りています）");
    }
    if (open && row.contains("walls_left_out")) line += MainWindow::tr("（未評価の耐力壁は入れていません）");
    if (construction::wallRowModelShort(row)) line += MainWindow::tr("（要確認：入力の値では足りるが、モデルの値では足りない）");
    lines << line;
  }
  return lines.join(QLatin1Char('\n'));
}

void MainWindow::showBearingWallDialog() {
  if (auto* open = findChild<QDialog*>(QStringLiteral("bearingWallDialog"))) {  // lane blankwalk5: it stays beside the view
    open->raise();
    open->activateWindow();
    return;
  }
  std::vector<doc::ObjectId> chosen = selection();
  json choices = construction::bearingWallChoices(modeler_, chosen);
  bool ofPlan = false;
  // Nothing chosen, or a post pressed between the walls (which chooses the whole frame): the walls of the storey shown.
  const bool named = std::any_of(chosen.begin(), chosen.end(), [this](const doc::ObjectId& id) {
    const doc::Object* o = modeler_.document().find(id);
    return o && !o->isContainer();
  });
  if (choices.at("intervals").empty() && !named) {
    const std::vector<doc::ObjectId> walls = wallsOfPlan(modeler_, *viewport_);
    if (!walls.empty()) {
      json all = construction::bearingWallChoices(modeler_, walls);
      if (!all.at("intervals").empty()) choices = std::move(all), chosen = walls, ofPlan = true;
    }
  }
  if (choices.at("intervals").empty()) {
    QMessageBox::information(this, tr("耐力壁を入れる"),
                             choices.contains("problem")
                                 ? withoutAiWords(QString::fromStdString(choices.at("problem").get<std::string>()))
                                 : tr("架構の柱の間にある壁が見つかりません。平面でその階を出すか、壁（何枚でも）か柱を 2 本選んでから使います。"));
    return;
  }
  // Lane uxwalk1: with no storey in the 壁量 yet every place is refused (the core's WALLS rule), told only after eleven places
  // had been ticked, and the ticks were gone. Told before the window opens, with the way there.
  const json saved = json::parse(modeler_.document().settings().wallCalculation, nullptr, false);
  if (!saved.is_object() || !saved.value("floors", json()).is_array() || saved.at("floors").empty()) {
    const QString text = tr("先に「木造の壁量」で、階の床面積・荷重を入れます（モデルから読める値は入っています。保存して閉じるだけでも進めます）。\n"
                            "耐力壁はその階の壁として数えるので、階がまだ無いと入れられません。");
    setStatus(text.section(QLatin1Char('\n'), 0, 0));
    if (auto* there = findChild<QMessageBox*>(QStringLiteral("bearingWallsFirstBox"))) return there->show(), there->raise(), there->activateWindow();  // lane structux1: one box, however often it is pressed
    auto* box = new QMessageBox(QMessageBox::Information, tr("耐力壁の前に、壁量の入力"), text, QMessageBox::NoButton, this);
    box->setObjectName(QStringLiteral("bearingWallsFirstBox"));
    QPushButton* open = box->addButton(tr("木造の壁量を開く..."), QMessageBox::AcceptRole);
    connect(open, &QPushButton::clicked, this, [this] { QTimer::singleShot(0, this, [this] { showWallQuantityDialog(); }); });
    box->addButton(tr("閉じる"), QMessageBox::RejectRole);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setWindowModality(Qt::NonModal);
    box->show();
    return;
  }
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("bearingWallDialog"));
  dialog.setWindowTitle(tr("耐力壁を入れる"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* note = new QLabel(tr("筋かい・端の柱・柱頭柱脚の接合（N値）・壁量の壁を一度に入れます（元に戻すは 1 回）。"
                             "開口のある区間など、耐力壁として成り立たない入れ方は理由と直し方を出して止めます。"),
                          &dialog);
  if (ofPlan) note->setText((viewport_->planCut() ? tr("いま平面で見ている階の壁を並べました。") : tr("全部の階の壁を並べました。")) + note->text());
  note->setWordWrap(true);
  layout->addWidget(note);
  auto* form = new QFormLayout;
  auto* interval = new QComboBox(&dialog);
  interval->setObjectName(QStringLiteral("bearingWallDialogInterval"));
  for (const auto& i : choices.at("intervals")) {
    QString label = QString::fromStdString(i.at("label").get<std::string>());
    if (i.contains("blocked")) label += tr("（%1）").arg(QString::fromStdString(i.at("blocked").get<std::string>()));
    interval->addItem(label, QString::fromStdString(i.at("args").dump()));
  }
  // Lane guidefix1 (不具合 11): several places at once, one window and one undo step (add_bearing_walls).
  auto* places = new QListWidget(&dialog);
  places->setSelectionMode(QAbstractItemView::ExtendedSelection);  // lane trialwalk2
  places->installEventFilter(new TickRows(places));
  places->setObjectName(QStringLiteral("bearingWallDialogPlaces"));
  const bool several = choices.at("intervals").size() > 1;
  for (const auto& i : choices.at("intervals")) {
    QString label = QString::fromStdString(i.at("label").get<std::string>());
    auto* item = new QListWidgetItem(label, places);
    item->setData(Qt::UserRole, QString::fromStdString(i.at("args").dump()));
    const bool blocked = i.contains("blocked");
    if (blocked) item->setText(tr("%1（%2）").arg(label, QString::fromStdString(i.at("blocked").get<std::string>())));
    item->setFlags(blocked ? Qt::ItemIsSelectable : Qt::ItemIsSelectable | Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
    item->setCheckState(Qt::Unchecked);
  }
  places->setToolTip(tr("印を付けた区間へ、下で選んだ同じ種類の耐力壁を一度に入れます。Shift か Ctrl で何行か選んで Space を押すと、まとめて印が付きます。開口や筋かいのある区間は選べません"));
  auto* verified = new QCheckBox(tr("壁の仕様（施工・断面・接合）を確かめた（壁量に数える）"), &dialog);
  verified->setObjectName(QStringLiteral("bearingWallDialogVerified"));
  if (chosen.size() == 1 || !several) form->addRow(tr("区間"), interval);
  else interval->hide();
  if (several) form->addRow(chosen.size() == 1 ? tr("まとめて入れる区間\n（印を付けると\nこちらを使う）") : tr("入れる区間\n（印を付ける）"), places);
  else places->hide();
  // Lane gui2 (docs/453 §2.3): the kind and, for a 面材 row, its material and nail - the same rows as the panel's.
  const BearingWallKindRows rows = BearingWallKindRows::add(form, &dialog, choices.at("kinds"), QStringLiteral("bearingWallDialog"));
  // Lane trialwalk2: the kind put in last time (the storey above mostly takes the same).
  if (const int last = rows.kind->findData(property("lastBearingWallKind")); last >= 0) rows.kind->setCurrentIndex(last);
  form->addRow(verified);
  if (const QString now = quantityWords(modeler_.document(), saved, choices.at("intervals")); !now.isEmpty()) {
    auto* quantity = new QLabel(now, &dialog);
    quantity->setObjectName(QStringLiteral("bearingWallDialogQuantity"));
    quantity->setWordWrap(true);
    form->insertRow(0, tr("今の壁量"), quantity);
  }
  layout->addLayout(form);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("入れる"));
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  layout->addWidget(buttons);
  if (several && chosen.size() > 1) {  // nothing marked: nothing to put in
    auto* ok = buttons->button(QDialogButtonBox::Ok);
    ok->setEnabled(false);
    connect(places, &QListWidget::itemChanged, &dialog, [places, ok] {
      bool any = false;
      for (int i = 0; i < places->count(); ++i) any = any || places->item(i)->checkState() == Qt::Checked;
      ok->setEnabled(any);
    });
  }
  // Lane blankwalk5: beside the view, which stays in use: a press on a bay there chooses its row, the row chosen is lit there. What
  // the window is about is the model as it was opened on: the model changed meanwhile, it closes and says so.
  auto* told = new QLabel(tr("平面や 3D で青く囲った所を押すと、その区間に印が付いて緑になります（もう一度押すと外れます）。今選んでいる行は橙です（図の左上に意味を書いています）。"), &dialog);
  told->setObjectName(QStringLiteral("bearingWallDialogView"));
  told->setWordWrap(true);
  layout->insertWidget(1, told);
  told->setVisible(several);
  std::optional<PlacesInView> inView;
  if (several) inView.emplace(places, choices.at("intervals"), viewport_);
  {
    QEventLoop wait;
    connect(&dialog, &QDialog::finished, &wait, &QEventLoop::quit);
    // Lane codereview21: and the file it is of: one just opened starts at revision 0, as the next one does.
    const auto revision = modeler_.history().revision(), file = modeler_.replacements();
    QTimer changed;
    connect(&changed, &QTimer::timeout, &dialog, [this, revision, file, &dialog] {
      if (modeler_.history().revision() == revision && modeler_.replacements() == file) return;
      dialog.reject();
      setStatus(tr("モデルが変わったので「耐力壁を入れる」を閉じました（もう一度開くと、今のモデルの区間が並びます）"));
    });
    changed.start(250);
    dialog.setModal(false);
    dialog.show();
    const QRect view(viewport_->mapToGlobal(QPoint(0, 0)), viewport_->size());
    dialog.move(std::max(0, view.right() - dialog.frameGeometry().width() - 8), view.top() + 8);
    wait.exec();
  }
  if (several) inView.reset();
  if (dialog.result() != QDialog::Accepted) return;
  if (!ofPlan && chosen.size() >= 1)
    for (const auto& id : chosen)
      if (!modeler_.document().find(id)) return;
  setProperty("lastBearingWallKind", rows.kind->currentData());
  json list = json::array();
  for (int i = 0; i < places->count(); ++i)
    if (places->item(i)->checkState() == Qt::Checked) {
      json one = json::parse(places->item(i)->data(Qt::UserRole).toString().toStdString());
      rows.write(one);
      one["verified"] = verified->isChecked();
      list.push_back(std::move(one));
    }
  if (list.size() == 1) {
    putBearingWall(list[0].dump());
    return;
  }
  if (!list.empty()) {
    putBearingWalls(list.dump());
    return;
  }
  json args = json::parse(interval->currentData().toString().toStdString());
  rows.write(args);
  args["verified"] = verified->isChecked();
  putBearingWall(args.dump());
}

// Lane gui2 (docs/453 §2.3): 耐力壁を外す on the screen (the properties panel, on a member made for the bearing wall or on
// the wall it is in): remove_bearing_wall through the AI bridge, previewed, then applied as one undo step.
bool MainWindow::removeBearingWall(const std::string& id) {
  json args = {{"id", id}, {"preview", true}};
  const json preview = json::parse(aiBridge_->executeForPerson(json{{"command", "remove_bearing_wall"}, {"args", args}}.dump()));
  if (!preview.value("ok", false)) {
    reportError(tr("耐力壁を外せません（何も変えていません）\n%1").arg(QString::fromStdString(preview.value("error", std::string()))));
    return false;
  }
  args["preview"] = false;
  args["expected_revision"] = preview.at("result").at("revision");
  const json done = json::parse(aiBridge_->executeForPerson(json{{"command", "remove_bearing_wall"}, {"args", args}}.dump()));
  if (!done.value("ok", false)) {
    reportError(tr("耐力壁を外せません（何も変えていません）\n%1").arg(QString::fromStdString(done.value("error", std::string()))));
    return false;
  }
  const json& r = done.at("result");
  QString text = tr("耐力壁 %1 を外しました").arg(QString::fromStdString(id));
  const json wall = r.value("wall", json::object());
  if (wall.contains("bearing_wall"))
    text = tr("耐力壁 %1（%2 階 %3〜%4）を外しました")
               .arg(QString::fromStdString(id))
               .arg(wall.at("bearing_wall").value("storey", 1))
               .arg(QString::fromStdString(wall.at("bearing_wall").value("from", std::string())))
               .arg(QString::fromStdString(wall.at("bearing_wall").value("to", std::string())));
  setStatus(text + tr("（筋かい・面材・入れた時に足した柱と土台・壁量の壁も）。Ctrl+Z で戻せます"));
  refreshPanels();
  return true;
}

// Lane wallmove1 (docs/lanes/wallmove1.md): 耐力壁を今の壁に合わせる. What fit_bearing_walls would do is shown a line for each bearing
// wall, with what else could be done with it (another wall near it, taken out, left as it is), then done in one undo step.
bool MainWindow::fitBearingWalls() {
  const auto run = [this](const json& args) {
    return json::parse(aiBridge_->executeForPerson(json{{"command", "fit_bearing_walls"}, {"args", args}}.dump()));
  };
  const auto refused = [this](const std::string& why) {
    reportError(tr("耐力壁を今の壁に合わせられません（何も変えていません）\n%1").arg(withoutAiWords(QString::fromStdString(why))));
    return false;
  };
  const auto whyOf = [](const json& r) {
    std::string text;
    const json refusals = r.value("refused", json::array());
    for (const auto& x : refusals)
      text += (text.empty() ? "" : "\n") + x.value("reason", std::string()) + (x.value("fix", std::string()).empty() ? "" : "\n直し方：" + x.value("fix", std::string()));
    return text;
  };
  const json first = run({{"preview", true}});
  if (!first.value("ok", false)) return refused(first.value("error", std::string()));
  const json shown = first.at("result");
  const json items = shown.value("items", json::array());
  if (items.empty()) {
    if (shown.value("status", std::string()) == "refused") return refused(whyOf(shown));
    setStatus(tr("耐力壁は今の壁に合っています"));
    return false;
  }
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("fitBearingWallsDialog"));
  dialog.setWindowTitle(tr("耐力壁を今の壁に合わせる"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* head = new QLabel(tr("描いた壁と合わない耐力壁が %1 枚あります。筋かい・面材・柱・壁量の計算を、下のとおり一度に直します"
                             "（手で直した部材は残します。Ctrl+Z で 1 回で戻せます）。").arg(items.size()), &dialog);
  head->setWordWrap(true);
  layout->addWidget(head);
  auto* area = new QScrollArea(&dialog);
  area->setWidgetResizable(true);
  area->setFrameShape(QFrame::NoFrame);
  auto* page = new QWidget(area);
  auto* rows = new QVBoxLayout(page);
  std::vector<QComboBox*> ways;
  for (const auto& it : items) {
    auto* line = new QLabel(QString::fromStdString(it.value("text", std::string())), page);
    line->setWordWrap(true);
    line->setTextInteractionFlags(Qt::TextSelectableByMouse);
    rows->addWidget(line);
    auto* way = new QComboBox(page);
    way->setObjectName(QStringLiteral("fitWay_") + QString::fromStdString(it.at("id").get<std::string>()));
    const std::string action = it.value("action", std::string());
    if (action == "move" || action == "move_line") way->addItem(tr("この壁へ移す"), QStringLiteral("as_said"));
    const json candidates = it.value("candidates", json::array());
    for (const auto& c : candidates)
      way->addItem(tr("壁「%1」（%2 mm）へ移す").arg(QString::fromStdString(c.value("name", std::string()))).arg(c.value("away_mm", 0)),
                   QStringLiteral("to:") + QString::fromStdString(c.at("id").get<std::string>()));
    if (action == "remove") way->addItem(tr("外す"), QStringLiteral("as_said"));
    else way->addItem(tr("外す"), QStringLiteral("remove"));
    way->addItem(tr("そのまま残す（壁量には数えません）"), QStringLiteral("leave"));
    if (action == "choose" || action == "refused") way->setCurrentIndex(way->count() - 1);  // not decided for the person
    rows->addWidget(way);
    ways.push_back(way);
  }
  rows->addStretch();
  area->setWidget(page);
  layout->addWidget(area, 1);
  if (shown.value("status", std::string()) == "refused") {
    auto* why = new QLabel(withoutAiWords(QString::fromStdString(whyOf(shown))), &dialog);
    why->setObjectName(QStringLiteral("fitBearingWallsRefused"));
    why->setWordWrap(true);
    layout->addWidget(why);
  }
  // What the frame made again would not pass any more (a post at the wall's end in a window), as the ways stand now.
  const json fails = shown.value("effect", json::object()).value("new_fails", json::array());
  if (!fails.empty()) {
    QStringList lines;
    int count = 0;
    std::map<std::string, int> told;
    for (const auto& f : fails) {
      const int n = f.value("count", 1);
      count += n;
      told[f.value("item", std::string()) + (f.value("fix", std::string()).empty() ? "" : "（" + f.value("fix", std::string()) + "）")] += n;
    }
    for (const auto& [text, n] : told) lines << tr("・%1：%2 か所").arg(withoutAiWords(QString::fromStdString(text))).arg(n);
    if (lines.size() > 6) lines = lines.mid(0, 6) << tr("・ほか");
    auto* more = new QLabel(tr("要確認：上のとおりに直すと、架構の点検で新しく合わなくなる所が %1 か所あります。\n%2").arg(count).arg(lines.join(QStringLiteral("\n"))), &dialog);
    more->setObjectName(QStringLiteral("fitBearingWallsFails"));
    more->setWordWrap(true);
    layout->addWidget(more);
  }
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("合わせる"));
  buttons->button(QDialogButtonBox::Cancel)->setText(tr("やめる"));
  layout->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  dialog.resize(620, std::min(620, 200 + 80 * static_cast<int>(items.size())));
  if (dialog.exec() != QDialog::Accepted) return false;
  json args = {{"preview", true}, {"walls", json::array()}, {"remove", json::array()}, {"to", json::object()}};
  for (std::size_t i = 0; i < ways.size(); ++i) {
    const std::string id = items[i].at("id").get<std::string>(), way = ways[i]->currentData().toString().toStdString();
    if (way == "leave") continue;
    args["walls"].push_back(id);
    if (way == "remove") args["remove"].push_back(id);
    if (way.rfind("to:", 0) == 0) args["to"][id] = way.substr(3);
  }
  if (args.at("walls").empty()) {
    setStatus(tr("何も変えていません"));
    return false;
  }
  const json preview = run(args);
  if (!preview.value("ok", false)) return refused(preview.value("error", std::string()));
  if (preview.at("result").value("status", std::string()) != "ok") return refused(whyOf(preview.at("result")));
  args["preview"] = false;
  args["expected_revision"] = preview.at("result").at("revision");
  const json done = run(args);
  if (!done.value("ok", false)) return refused(done.value("error", std::string()));
  QStringList short_;
  const json effect = done.at("result").value("effect", json::object()).value("rows", json::array());
  for (const auto& r : effect) {
    const json after = r.value("after", json::object());
    if (after.is_object() && after.value("status", std::string()) != "pass")
      short_ << tr("%1 %2 方向の壁量は%3").arg(QString::fromStdString(after.value("name", std::string())), QString::fromStdString(after.value("direction", std::string())),
                                              after.value("status", std::string()) == "fail" ? tr("足りません") : construction::wallRowToConfirm(after) ? tr("要確認です") : tr("未評価です"));
  }
  setStatus(tr("耐力壁 %1 枚を今の壁に合わせました").arg(args.at("walls").size()) + (short_.isEmpty() ? QString() : QStringLiteral("。") + short_.join(QStringLiteral("、"))) +
            tr("。Ctrl+Z で戻せます"));
  refreshPanels();
  return true;
}
}  // namespace sbr::app
