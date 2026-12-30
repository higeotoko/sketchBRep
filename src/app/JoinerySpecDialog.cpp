// Lane refcompare5: see JoinerySpecDialog.h.
#include "JoinerySpecDialog.h"

#include <QPushButton>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QVBoxLayout>

#include <algorithm>
#include <optional>
#include <utility>

#include "Messages.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

namespace sbr::app {
namespace {
QString tr(const char* text) { return QCoreApplication::translate("JoinerySpecDialog", text); }
}  // namespace

QString askJoinerySpec(QWidget* parent, doc::Modeler& modeler, const std::vector<std::string>& marks) {
  std::vector<doc::OpeningRow> rows;
  for (const doc::OpeningRow& r : doc::openingSchedule(modeler.document()).rows)
    if (std::find(marks.begin(), marks.end(), r.mark) != marks.end()) rows.push_back(r);
  if (rows.empty()) return {};
  // The one value all of them have; none when they differ (then it stays as it is unless something is written).
  const auto common = [&](std::string doc::OpeningRow::*of) -> std::optional<std::string> {
    for (const doc::OpeningRow& r : rows)
      if (r.*of != rows.front().*of) return std::nullopt;
    return rows.front().*of;
  };

  QDialog dialog(parent);
  dialog.setObjectName(QStringLiteral("joinerySpecDialog"));
  dialog.setWindowTitle(tr("建具の材質・金物"));
  auto* layout = new QVBoxLayout(&dialog);
  QStringList names;
  for (const std::string& m : marks) names << QString::fromStdString(m);
  auto* head = new QLabel(tr("%1 の開口 %2 か所にまとめて入れます。実施図の「建具の姿図」と建具表に出ます。\n"
                             "決まっていない所は空のままにします（図に「未入力」と出ます）。")
                              .arg(names.join(QStringLiteral("・"))).arg(rows.size()));
  head->setWordWrap(true);
  layout->addWidget(head);
  auto* form = new QFormLayout;
  struct Field {
    QLineEdit* edit;
    std::optional<std::string> before;
    std::optional<std::string> doc::JoineryChange::*to;
  };
  std::vector<Field> fields;
  const auto field = [&](const QString& label, const char* name, const QString& example, std::string doc::OpeningRow::*of,
                         std::optional<std::string> doc::JoineryChange::*to) {
    const auto before = common(of);
    auto* edit = new QLineEdit(before ? QString::fromStdString(*before) : QString());
    edit->setObjectName(QString::fromLatin1(name));
    edit->setPlaceholderText(before ? example : tr("開口で違う（書くと全部そろえます）"));
    edit->setMinimumWidth(320);
    form->addRow(label, edit);
    fields.push_back({edit, before, to});
  };
  field(tr("材質"), "joineryMaterial", tr("例：木製フラッシュ、アルミ樹脂複合"), &doc::OpeningRow::material, &doc::JoineryChange::material);
  field(tr("仕上げ・色"), "joineryFinish", tr("例：シート貼り 白、外 黒／内 木目"), &doc::OpeningRow::finish, &doc::JoineryChange::finish);
  field(tr("金物"), "joineryHardware", tr("例：レバーハンドル、表示錠、丁番 3 枚、戸当り"), &doc::OpeningRow::hardware, &doc::JoineryChange::hardware);
  // Lane fitout1: figures in mm; the 有効幅 is not shown on the drawings when it is not given.
  field(tr("引手・取っ手の高さ"), "joineryHandle", tr("床から mm。例：900"), &doc::OpeningRow::handleHeight, &doc::JoineryChange::handleHeight);
  field(tr("有効幅"), "joineryClearWidth", tr("mm。測った値か製品の値（空なら図に出しません）"), &doc::OpeningRow::clearWidth, &doc::JoineryChange::clearWidth);
  field(tr("錠の種類"), "joineryLock", tr("例：表示錠、間仕切錠、シリンダー錠、なし"), &doc::OpeningRow::lock, &doc::JoineryChange::lock);
  const auto screenBefore = common(&doc::OpeningRow::screen);
  auto* screen = new QComboBox;
  screen->setObjectName(QStringLiteral("joineryScreen"));
  if (!screenBefore) screen->addItem(tr("開口で違う（そのまま）"), QStringLiteral("keep"));
  screen->addItem(tr("未入力"), QString());
  screen->addItem(tr("あり"), QStringLiteral("yes"));
  screen->addItem(tr("なし"), QStringLiteral("no"));
  if (screenBefore) screen->setCurrentIndex(std::max(0, screen->findData(QString::fromStdString(*screenBefore))));
  form->addRow(tr("網戸"), screen);
  field(tr("備考"), "joineryNote", tr("例：アンダーカット 10、採光窓付き"), &doc::OpeningRow::joineryNote, &doc::JoineryChange::note);
  layout->addLayout(form);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Ok)->setText(QObject::tr("材質・金物を決める"));
  layout->addWidget(buttons);
  QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  bool changed = false;
  QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
    doc::JoineryChange change;
    bool any = false;
    for (const Field& f : fields) {
      const std::string now = f.edit->text().trimmed().toStdString();
      if (f.before ? now == *f.before : now.empty()) continue;  // different ones left empty: as they are
      change.*(f.to) = now;
      any = true;
    }
    const std::string net = screen->currentData().toString().toStdString();
    if (net != "keep" && (!screenBefore || net != *screenBefore)) change.screen = net, any = true;
    if (!any) {
      dialog.accept();
      return;
    }
    std::vector<std::pair<doc::ObjectId, std::size_t>> which;
    for (const doc::OpeningRow& r : rows) which.push_back({r.host, r.index});
    if (const Status s = modeler.setJoinerySpec(which, change); !s) {
      QMessageBox::warning(&dialog, dialog.windowTitle(), userMessage(QString::fromStdString(s.message())));
      return;
    }
    changed = true;
    dialog.accept();
  });
  dialog.exec();
  return changed ? tr("%1 の材質・金物などを入れました（開口 %2 か所。Ctrl+Z で戻せます）").arg(names.join(QStringLiteral("・"))).arg(rows.size()) : QString();
}
}  // namespace sbr::app
