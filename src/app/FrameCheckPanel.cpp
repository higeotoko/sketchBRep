#include "FrameCheckPanel.h"

#include <algorithm>
#include <chrono>
#include <map>
#include <tuple>

#include <Bnd_Box.hxx>

#include <BRepPrimAPI_MakeSphere.hxx>
#include <QCheckBox>
#include <QFileDialog>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QSaveFile>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <nlohmann/json.hpp>

#include "CheckTable.h"  // lane uilayout1
#include "MainWindow.h"
#include "Viewport.h"
#include "InputLinks.h"
#include "sbr/ConstructionCheck.h"
#include "sbr/ConstructionGuide.h"
#include "sbr/doc/SiteFit.h"  // gridPlace

namespace sbr::app {
namespace {
using json = nlohmann::json;
QString string(const std::string& s) { return withoutAiWords(QString::fromStdString(s)); }
QString outcome(const std::string& s) {
  if (s == "pass") return QStringLiteral("満たす");  // lane wording: 「合格」 is not said (a frame rule, not the law)
  if (s == "fail") return QStringLiteral("満たさない");
  if (s == "not_evaluated") return QStringLiteral("未評価");
  return QStringLiteral("対象外");
}
// Lane bugfix1 (handson 9-1): a row lacking a key the line wants is drawn with what it has (a list it lacks counts 0, a
// number it lacks is 「—」), never thrown out of: one such row emptied the whole table before.
int countOf(const json& j, const char* key) {
  return j.is_object() && j.contains(key) && j.at(key).is_array() ? static_cast<int>(j.at(key).size()) : 0;
}
QString measures(const json& row) {
  static const json none = json::object();
  const json& m = row.contains("measured") && row.at("measured").is_object() ? row.at("measured") : none;
  const json& r = row.contains("required") && row.at("required").is_object() ? row.at("required") : none;
  auto number = [](const json& v) { return v.is_number() ? QString::number(v.get<double>(), 'f', 1) : QStringLiteral("—"); };
  if (m.contains("length"))
    return QStringLiteral("長さ %1 mm ／ 定尺 %2 mm")
        .arg(number(m.at("length")), number(r.at("stock_length")));
  if (m.contains("max_offset"))
    return QStringLiteral("通り芯から %1 mm ／ 許容 %2 mm")
        .arg(number(m.at("max_offset")), number(r.at("tolerance")));
  if (m.contains("max_plan_offset"))
    return QStringLiteral("割付から %1 mm ／ 許容 %2 mm")
        .arg(number(m.at("max_plan_offset")), number(r.at("tolerance")));
  if (m.contains("intersection_volume"))
    return QStringLiteral("重複体積 %1 mm³").arg(number(m.at("intersection_volume")));
  if (m.contains("cantilever"))  // lane nobori7: a cantilever end, told for reference
    return QStringLiteral("持ち出し %1 mm ／ 内側の支点間 %2 mm（参考）").arg(number(m.at("cantilever")), number(m.at("back_span")));
  if (m.contains("at")) {
    const auto& at = m.at("at");
    return QStringLiteral("端部 (%1, %2, %3) mm ／ 受け材 %4件")
        .arg(number(at[0]), number(at[1]), number(at[2]))
        .arg(countOf(m, "supports"));
  }
  if (m.contains("start_z"))
    return QStringLiteral("柱 %1〜%2 mm ／ 1FL %3・2FL %4 mm")
        .arg(number(m.at("start_z")), number(m.at("end_z")), number(r.at("first_fl")),
             number(r.at("second_fl")));
  // lane sway1: the 振れ止め rows
  if (row.at("rule").get<std::string>() == "SWAY-01") {
    if (m.contains("post_height_mm")) return QStringLiteral("小屋束の横架材の間 %1 mm（600 mm を超える）").arg(number(m.at("post_height_mm")));
    if (m.contains("posts"))
      return QStringLiteral("小屋束 %1 本 ／ 600 mm 超 %2 本 ／ 小屋貫 %3 ／ 桁行筋かい %4")
          .arg(m.value("posts", 0))
          .arg(m.value("over_600", 0))
          .arg(m.value("nuki", 0))
          .arg(m.value("braces", 0));
  }
  // lane nobori2: the 登り梁 rows
  if (row.at("rule").get<std::string>().rfind("NOB-", 0) == 0) {
    if (m.contains("max_span"))
      return QStringLiteral("支点間 最大 %1 mm ／ 支点 %2 か所 ／ 支点の間の柱の無い交点 %3 か所")
          .arg(number(m.at("max_span")))
          .arg(countOf(m, "supports"))
          .arg(countOf(m, "crossings_between"));
    if (m.contains("unsupported_ends"))
      return QStringLiteral("受け %1 か所 ／ 受けの無い端 %2").arg(countOf(m, "supports")).arg(countOf(m, "unsupported_ends"));
    if (m.contains("lacking"))
      return QStringLiteral("火打ち %1 か所 ／ 無い隅角 %2 か所").arg(countOf(m, "corners")).arg(countOf(m, "lacking"));
    if (m.contains("without"))
      return QStringLiteral("登り梁 %1 本 ／ 転び止めの無い物 %2 本").arg(m.at("sloped_beams").get<int>()).arg(m.at("without").get<int>());
    if (m.contains("hardware"))
      return QStringLiteral("%1 本 ／ 金物 %2")
          .arg(m.at("count").get<int>())
          .arg(m.at("hardware").get<std::string>().empty() ? QStringLiteral("（未入力）") : string(m.at("hardware")));
    if (m.contains("steepest_pitch_deg"))
      return QStringLiteral("最も急な勾配 %1° ／ %2").arg(number(m.at("steepest_pitch_deg")), string(m.at("band")));
    return {};
  }
  if (m.contains("candidate_pairs"))
    return QStringLiteral("候補 %1組 ／ 衝突 %2組 ／ 接合候補 %3組")
        .arg(m.at("candidate_pairs").get<int>())
        .arg(m.at("collisions").get<int>())
        .arg(m.at("excluded_end_connections").get<int>());
  return {};
}
QString csv(QString s) {
  s.replace('"', QStringLiteral("\"\""));
  return '"' + s + '"';
}
}  // namespace
FrameCheckPanel::FrameCheckPanel(MainWindow* window)
    : PanelDock(tr("架構チェック"), window), window_(window) {
  setObjectName(QStringLiteral("frameCheckPanel"));
  setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);  // lane uilayout1: the 点検 tab (it floated over the house)
  auto* content = new QWidget(this);
  auto* layout = new QVBoxLayout(content);
  auto* notice = new QLabel(tr("意匠・概略の検討用。構造の安全・法令適合・施工可否は判定しません。\n接触は形"
                               "の確認で、接合耐力の評価ではありません。"),
                            content);
  notice->setWordWrap(true);
  layout->addWidget(notice);
  status_ = new QLabel(content);
  status_->setObjectName(QStringLiteral("frameCheckStatus"));
  status_->setWordWrap(true);
  layout->addWidget(status_);
  issues_ = new QCheckBox(tr("不適合・未評価だけ表示"), content);
  issues_->setChecked(true);
  layout->addWidget(issues_);
  table_ = new CheckTable(content);
  table_->setObjectName(QStringLiteral("frameCheckResults"));
  table_->setColumnCount(5);
  table_->setHorizontalHeaderLabels({tr("判定"), tr("ルール"), tr("対象"), tr("理由"), tr("測定値・必要値")});
  table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
  table_->setColumnWidth(0, 75);
  table_->setColumnWidth(1, 85);
  table_->setColumnWidth(2, 210);
  table_->setColumnWidth(3, 330);
  table_->horizontalHeader()->setStretchLastSection(true);
  layout->addWidget(table_, 1);
  auto* rest = new QLabel(content);
  rest->setObjectName(QStringLiteral("frameCheckRow"));
  layout->addWidget(rest);
  table_->setNarrow(620, {0, 3}, rest);
  auto* refresh = new QPushButton(tr("再チェック"), content);
  auto* exportButton = new QPushButton(tr("結果をCSVに保存..."), content);
  // Lane uilayout1 (案 5): what it does at the right, the other thing at the left (they were as wide as the window, stacked).
  auto* foot = new QHBoxLayout;
  foot->addWidget(exportButton);
  foot->addStretch(1);
  foot->addWidget(refresh);
  layout->addLayout(foot);
  connect(refresh, &QPushButton::clicked, this, &FrameCheckPanel::invalidate);
  connect(issues_, &QCheckBox::toggled, this, [this] { populate(); });
  connect(exportButton, &QPushButton::clicked, this, [this] {
    if (result_.empty()) return;
    const auto path =
        QFileDialog::getSaveFileName(this, tr("チェック結果を保存"), QString(), tr("CSV (*.csv)"));
    if (!path.isEmpty() && !exportCsv(path)) status_->setText(tr("CSVを保存できませんでした"));
  });
  // Lane nobori2 (直感操作: 見た目で分かる): a row clicked lights its members in 3D in the row's colour, and the
  // places it names (an end with nothing under it, a crossing without a post, a corner without a 火打ち) as balls;
  // double-click also brings them into view.
  connect(table_, &QTableWidget::currentCellChanged, this, [this](int row, int) { highlightRow(row); });
  connect(table_, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
    std::vector<doc::ObjectId> targets;
    for (const int k : table_->rowsFor(row))
      for (const auto& id : table_->item(k, 0)->data(Qt::UserRole).toStringList())
        if (window_->modeler().document().find(id.toStdString())) targets.push_back(id.toStdString());
    if (targets.empty()) return;
    window_->setSelection(targets);
    window_->viewport().fitObjects(targets);
  });
  connect(table_, &CheckTable::folded, this, [this] { highlightRow(table_->currentRow()); });
  setWidget(content);
  setFloatSize(QSize(900, 500));
  debounce_ = new QTimer(this);
  debounce_->setObjectName(QStringLiteral("frameCheckDebounce"));
  debounce_->setSingleShot(true);
  debounce_->setInterval(250);
  poll_ = new QTimer(this);
  poll_->setInterval(30);
  connect(debounce_, &QTimer::timeout, this, &FrameCheckPanel::launch);
  connect(poll_, &QTimer::timeout, this, &FrameCheckPanel::collect);
  connect(this, &QDockWidget::visibilityChanged, this, [this](bool visible) {
    // Lane uilayout1: behind another tab (「属性」, to mend what a row says) its marks stay in 3D and nothing is worked out
    // again; closed, they go.
    if (visible) {
      if (dirty_) debounce_->start();
    } else if (isHidden()) {
      if (cancel_) *cancel_ = true;
      dirty_ = dirty_ || job_.valid();
      window_->viewport().setCheckHighlight({});  // lane nobori2
    }
  });
  invalidate();
}
FrameCheckPanel::~FrameCheckPanel() {
  if (cancel_) *cancel_ = true;
  if (job_.valid()) job_.wait();
}
void FrameCheckPanel::invalidate() {
  ++epoch_;
  dirty_ = true;
  result_.clear();
  table_->setRowCount(0);
  window_->viewport().setCheckHighlight({});  // lane nobori2: the lit members may have changed
  status_->setText(tr("モデル変更後の結果は未評価です。更新を待っています…"));
  if (cancel_) *cancel_ = true;
  if (inFront()) debounce_->start();
}
void FrameCheckPanel::launch() {
  if (!inFront() || !dirty_ || job_.valid()) return;
  auto snapshot = std::make_shared<doc::Document>();
  const auto& document = window_->modeler().document();
  snapshot->settings() = document.settings();
  for (const auto& def : document.definitions()) snapshot->putDefinition(def);
  std::vector<std::pair<doc::Object, std::optional<std::size_t>>> objects;
  for (const auto& object : document.objects()) objects.push_back({object, std::nullopt});
  snapshot->insertMany(std::move(objects));
  jobEpoch_ = epoch_;
  jobRevision_ = window_->modeler().history().revision();
  dirty_ = false;
  cancel_ = std::make_shared<std::atomic<bool>>(false);
  job_ = std::async(std::launch::async, [snapshot, cancel = cancel_] {
    return construction::checkFrame(*snapshot, "{}", cancel.get());
  });
  status_->setText(tr("チェック中…その間も編集できます"));
  poll_->start();
}
void FrameCheckPanel::collect() {
  if (!job_.valid() || job_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
  const auto result = job_.get();
  poll_->stop();
  if (jobEpoch_ != epoch_) {
    if (inFront()) debounce_->start();
    return;
  }
  if (!result) {
    status_->setText(tr("未評価：%1").arg(string(result.error())));
    return;
  }
  auto data = json::parse(*result);
  data["revision"] = jobRevision_;
  result_ = data.dump();
  populate();
}
void FrameCheckPanel::populate() {
  table_->setRowCount(0);
  if (result_.empty()) return;
  const auto data = json::parse(result_);
  const auto& counts = data.at("counts");
  status_->setText(tr("満たす %1 ／ 満たさない %2 ／ 未評価 %3 ／ 対象外 %4（%5 ms、版 %6）")
                       .arg(counts.at("pass").get<int>())
                       .arg(counts.at("fail").get<int>())
                       .arg(counts.at("not_evaluated").get<int>())
                       .arg(counts.at("not_applicable").get<int>())
                       .arg(data.at("elapsed_ms").get<double>(), 0, 'f', 0)
                       .arg(string(data.at("checker_version"))));
  const auto& patches = window_->modeler().document().settings().constructionOverrides;
  const auto patch = patches.find("timber");
  const auto guide =
      json::parse(construction::guideData("timber", patch == patches.end() ? "{}" : patch->second));
  table_->setUpdatesEnabled(false);
  // Lane uilayout1 (案 4): the rows of one rule, verdict and reason one after another, in the order they first come.
  std::vector<const json*> rows;
  QStringList reasons;
  {
    std::map<std::string, std::size_t> firstAt;
    std::vector<std::tuple<std::size_t, std::string, const json*>> ordered;
    for (const auto& r : data.at("results")) {
      const std::string state = r.at("status");
      if (issues_->isChecked() && state != "fail" && state != "not_evaluated") continue;
      const std::string key = state + "|" + r.value("rule", std::string()) + "|" + r.value("message", std::string());
      ordered.push_back({firstAt.emplace(key, firstAt.size()).first->second, key, &r});
    }
    std::stable_sort(ordered.begin(), ordered.end(), [](const auto& a, const auto& b) { return std::get<0>(a) < std::get<0>(b); });
    for (const auto& [at, key, r] : ordered) rows.push_back(r), reasons << string(key);
  }
  const auto& model = window_->modeler().document();
  const auto placeOf = [&](const doc::Object& object) {
    const Bnd_Box box = model.worldBounds(object);
    if (box.IsVoid()) return QString();
    const gp_Pnt lo = box.CornerMin(), hi = box.CornerMax();
    return string(doc::gridPlace(model, gp_Pnt((lo.X() + hi.X()) / 2, (lo.Y() + hi.Y()) / 2, lo.Z())));
  };
  for (const json* rowOf : rows) {
    const json& r = *rowOf;
    const std::string state = r.at("status");
    QStringList ids, names;
    for (const auto& id : r.at("targets")) {
      ids << string(id);
      const auto* object = window_->modeler().document().find(id.get<std::string>());
      if (object && object->attributes.count("frame_key") && object->attributes.count("kind") &&
          guide.at("roles").at("entries").contains(object->attributes.at("kind"))) {
        const auto role = object->attributes.at("kind");
        // Its place by the grid's names (its number is in the row's tooltip and the CSV).
        const QString place = placeOf(*object);
        names << string(guide.at("roles").at("entries").at(role).at("name")) +
                     QStringLiteral("（%1・%2）").arg(string(object->layer), place.isEmpty() ? string(object->id.substr(0, 8)) : place);
      } else
        names << (object ? string(object->name) : string(id));
    }
    QString measured;
    try {
      measured = measures(r);
    } catch (const std::exception&) {  // lane bugfix1 (handson 9-1): the row stays, its figures as the tooltip has them
      measured = QStringLiteral("—");
    }
    const QStringList fields = {outcome(state), string(r.value("rule", std::string())), names.join(QStringLiteral(" / ")),
                                string(r.value("message", std::string())), measured};
    const int row = table_->rowCount();
    table_->insertRow(row);
    for (int col = 0; col < fields.size(); ++col) {
      auto* item = new QTableWidgetItem(fields[col]);
      item->setToolTip(string(r.dump(2)));
      table_->setItem(row, col, item);
    }
    table_->item(row, 0)->setData(Qt::UserRole, ids);
    // lane nobori2: what lights in 3D when the row is clicked
    table_->item(row, 0)->setData(Qt::UserRole + 1, string(state));
    table_->item(row, 0)->setData(Qt::UserRole + 2,
                                  string(r.at("measured").is_object() ? r.at("measured").value("points", json::array()).dump() : "[]"));
  }
  table_->setReasons(reasons);
  table_->setUpdatesEnabled(true);
}
// A line that stands for several places lights them all.
void FrameCheckPanel::highlightRow(int row) {
  std::vector<std::pair<TopoDS_Shape, Quantity_Color>> shapes;
  const std::vector<int> stoodFor = table_->rowsFor(row);
  for (const int row : stoodFor) {
    if (row < 0 || row >= table_->rowCount() || !table_->item(row, 0)) continue;
    const auto state = table_->item(row, 0)->data(Qt::UserRole + 1).toString();
    const Quantity_Color tone = state == QStringLiteral("fail")            ? Quantity_Color(0.95, 0.15, 0.10, Quantity_TOC_sRGB)
                                : state == QStringLiteral("not_evaluated") ? Quantity_Color(1.00, 0.65, 0.00, Quantity_TOC_sRGB)
                                : state == QStringLiteral("pass")          ? Quantity_Color(0.10, 0.75, 0.30, Quantity_TOC_sRGB)
                                                                           : Quantity_Color(0.40, 0.55, 0.95, Quantity_TOC_sRGB);
    const auto& d = window_->modeler().document();
    for (const auto& id : table_->item(row, 0)->data(Qt::UserRole).toStringList()) {
      const auto* o = d.find(id.toStdString());
      if (!o) continue;
      const TopoDS_Shape shape = d.worldShape(*o);
      if (!shape.IsNull()) shapes.push_back({shape, tone});
    }
    const auto points = json::parse(table_->item(row, 0)->data(Qt::UserRole + 2).toString().toStdString());
    for (const auto& p : points)
      if (p.is_array() && p.size() == 3)
        shapes.push_back({BRepPrimAPI_MakeSphere(gp_Pnt(p[0].get<double>(), p[1].get<double>(), p[2].get<double>()), 90).Shape(),
                          Quantity_Color(0.95, 0.15, 0.10, Quantity_TOC_sRGB)});
  }
  highlighted_ = static_cast<int>(shapes.size());
  window_->viewport().setCheckHighlight(shapes);
}
bool FrameCheckPanel::exportCsv(const QString& path) const {
  if (result_.empty()) return false;
  const auto data = json::parse(result_);
  QString text = QStringLiteral(
      "rule,status,targets,reason_code,message,measured,required,source,checker_version,revision,notice\r\n");
  for (const auto& r : data.at("results")) {
    QStringList fields;
    for (const auto* key : {"rule", "status", "targets", "reason_code", "message", "measured", "required",
                            "source", "checker_version"})
      fields << csv(r.at(key).is_string() ? string(r.at(key)) : string(r.at(key).dump()));
    fields << csv(string(data.at("revision").dump())) << csv(string(r.value("notice", data.at("notice"))));
    text += fields.join(',') + QStringLiteral("\r\n");
  }
  QSaveFile file(path);
  if (!file.open(QIODevice::WriteOnly)) return false;
  const auto bytes = QString(QChar(0xfeff)).toUtf8() + text.toUtf8();
  return file.write(bytes) == bytes.size() && file.commit();
}
}  // namespace sbr::app
