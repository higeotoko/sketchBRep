// Lane wind1 (docs/lanes/wind1.md): ツール › 木造 › 風圧力（令87条）…: the person's inputs (地表面粗度区分 and what it was read
// from, the heights when not the model's, how the storeys are cut) over the tables they give, worked out again as they
// change (sbr/doc/WindLoad.h: the same as the AI's wind_load). OK keeps the inputs in the model, one undo step.
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QTabWidget>
#include <QTableWidget>
#include <QPushButton>
#include <QTextBrowser>
#include <QVBoxLayout>

#include <algorithm>

#include <nlohmann/json.hpp>

#include "InputLinks.h"
#include "MeaningColors.h"
#include "MainWindow.h"
#include "Messages.h"
#include "NumberFields.h"
#include "TableColumns.h"
#include "sbr/doc/StructuralReport.h"
#include "sbr/doc/WindLoad.h"

namespace sbr::app {
namespace {
using json = nlohmann::json;
QString q(const std::string& s) { return QString::fromStdString(s); }
// A number of the report, or 「—」 when it was not worked out.
QString n(const json& row, const char* key, int digits) {
  return row.contains(key) && row.at(key).is_number() ? QString::number(row.at(key).get<double>(), 'f', digits) : QStringLiteral("—");
}
QTableWidget* tableOf(const char* name, const QStringList& headers) {
  auto* t = new QTableWidget(0, headers.size());
  t->setObjectName(QLatin1String(name));
  t->setHorizontalHeaderLabels(headers);
  t->setEditTriggers(QAbstractItemView::NoEditTriggers);
  t->setSelectionBehavior(QAbstractItemView::SelectRows);
  return t;
}
void addRow(QTableWidget* t, const QStringList& words) {
  const int row = t->rowCount();
  t->insertRow(row);
  for (int c = 0; c < words.size(); ++c) t->setItem(row, c, new QTableWidgetItem(words[c]));
}
QString list(const json& items) {
  QString out = QStringLiteral("<ul>");
  for (const auto& item : items) out += QStringLiteral("<li>") + q(item.get<std::string>()).toHtmlEscaped() + QStringLiteral("</li>");
  return out + QStringLiteral("</ul>");
}
}  // namespace

void MainWindow::showWindLoadDialog() {
  const doc::WindLoadInputs before = doc::windLoadInputsOf(modeler_.document());
  InputDialog dialog(this);
  dialog.setObjectName(QStringLiteral("windLoadDialog"));
  dialog.setWindowTitle(tr("風圧力（令第87条・平12建告第1454号）　参考値"));
  auto* layout = new QVBoxLayout(&dialog);

  auto* form = new QFormLayout;
  auto* roughness = new QComboBox;
  roughness->setObjectName(QStringLiteral("windRoughness"));
  roughness->addItem(tr("未入力（特定行政庁の規則を確かめて選びます）"), QString());
  for (const char* id : {"I", "II", "III", "IV"}) {
    const auto* r = doc::windRoughness(id);
    const QString words = QString::fromUtf8(r->text);
    roughness->addItem(QStringLiteral("%1　%2").arg(QString::fromUtf8(r->label), words.size() > 44 ? words.left(44) + QStringLiteral("…") : words),
                       QLatin1String(id));
    roughness->setItemData(roughness->count() - 1, words, Qt::ToolTipRole);
  }
  roughness->setCurrentIndex(std::max(0, roughness->findData(q(before.roughness))));
  form->addRow(tr("地表面粗度区分"), roughness);
  auto* meaning = new QLabel;
  meaning->setObjectName(QStringLiteral("windRoughnessText"));
  meaning->setWordWrap(true);
  form->addRow(QString(), meaning);
  auto* source = new QLineEdit(q(before.source));
  source->setObjectName(QStringLiteral("windRoughnessSource"));
  source->setPlaceholderText(tr("例：○○市建築基準法施行細則 第○条に区域の定めなし（確かめた日）"));
  form->addRow(tr("区分の確認資料"), source);
  const auto metres = [&](const char* name, double value) {
    auto* field = new NumberSpinBox(NumberSpinBox::Kind::Plain);
    field->setObjectName(QLatin1String(name));
    field->setRange(0, 60);
    field->setDecimals(3);
    field->setSingleStep(0.1);
    field->setSuffix(QStringLiteral(" m"));
    field->setSpecialValueText(tr("モデルから"));
    field->setToolTip(tr("地盤面からの高さ。0 で、モデルの値に戻します"));
    field->setValue(value);
    return field;
  };
  auto* height = metres("windHeight", before.heightM);
  auto* eave = metres("windEaveHeight", before.eaveM);
  auto* heights = new QHBoxLayout;
  heights->addWidget(new QLabel(tr("建築物の高さ")));
  heights->addWidget(height);
  heights->addWidget(new QLabel(tr("軒の高さ")));
  heights->addWidget(eave);
  heights->addStretch();
  form->addRow(tr("高さ（地盤面から）"), heights);
  auto* split = new QComboBox;
  split->setObjectName(QStringLiteral("windSplit"));
  split->addItem(tr("階の高さの半分より上（既定）"), QStringLiteral("half"));
  split->addItem(tr("床面＋1.35 m より上（壁量計算の見付面積と同じ）"), QStringLiteral("fl1350"));
  split->setCurrentIndex(std::max(0, split->findData(q(before.split))));
  split->setToolTip(tr("その階の層せん断力に数える風圧力の範囲。令・告示に分け方の定めは無いので、選べるようにしています"));
  form->addRow(tr("階への分け方"), split);
  auto* openness = new QComboBox;  // lane structfig1
  openness->setObjectName(QStringLiteral("windOpenness"));
  openness->addItem(tr("閉鎖型（ふつうの家。内圧係数 0 と −0.2）"), QString());
  openness->addItem(tr("開いた面がある：風の向きで風上にも風下にもなる（0.6 と −0.4）"), QStringLiteral("both"));
  openness->addItem(tr("風上開放だけ（0.6）"), QStringLiteral("windward"));
  openness->addItem(tr("風下開放だけ（−0.4）"), QStringLiteral("leeward"));
  openness->setCurrentIndex(std::max(0, openness->findData(q(before.openness))));
  openness->setToolTip(tr("告示第1454号 第三 表五。どれだけ開いていれば開放型かは、告示に数字がありません"));
  form->addRow(tr("建物の型（内圧）"), openness);
  layout->addLayout(form);

  auto* summary = new QLabel;
  summary->setObjectName(QStringLiteral("windSummary"));
  summary->setWordWrap(true);
  summary->setTextInteractionFlags(Qt::TextBrowserInteraction);
  layout->addWidget(summary);
  auto* tabs = new QTabWidget;
  tabs->setObjectName(QStringLiteral("windTabs"));
  auto* storeys = tableOf("windStoreyTable", {tr("力の方向"), tr("階"), tr("風の向き"), tr("受ける面積 m²"), tr("速度圧 q N/m²"), tr("風力係数 Cf"), tr("風圧力 kN"),
                                              tr("層せん断力 kN")});
  auto* parts = tableOf("windPartTable", {tr("風の向き"), tr("階"), tr("面"), tr("勾配 °"), tr("面積 m²"), tr("係数"), tr("風圧力 kN"), tr("根拠")});
  auto* roof = tableOf("windRoofTable", {tr("屋根"), tr("下る向き"), tr("場所（軒の出を含む）"), tr("勾配 °"), tr("面積 m²"), tr("風の向き"), tr("位置"), tr("範囲"), tr("外圧係数 Cpe"),
                                         tr("風力係数 Cf（内圧ごと）"), tr("風圧力 N/m²（負：吹上げ）")});
  auto* basis = new QTextBrowser;
  basis->setObjectName(QStringLiteral("windBasis"));
  basis->setOpenExternalLinks(true);
  tabs->addTab(storeys, tr("階ごとの風圧力"));
  tabs->addTab(parts, tr("面ごとの内訳"));
  tabs->addTab(roof, tr("屋根の吹上げ（係数）"));
  tabs->addTab(basis, tr("根拠・入れていない物"));
  layout->addWidget(tabs, 1);
  auto* message = new QLabel;
  message->setObjectName(QStringLiteral("windMessage"));
  message->setWordWrap(true);
  showMeaning(message, Meaning::Bad);
  message->hide();
  layout->addWidget(message);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("入力をモデルに保存"));
  layout->addWidget(buttons);

  const auto inputs = [&] {
    doc::WindLoadInputs in;
    in.roughness = roughness->currentData().toString().toStdString();
    in.source = source->text().trimmed().toStdString();
    in.split = split->currentData().toString().toStdString();
    in.heightM = height->value();
    in.eaveM = eave->value();
    in.openness = openness->currentData().toString().toStdString();
    return in;
  };
  const auto refresh = [&] {
    const json r = json::parse(doc::windLoadReport(modeler_.document(), inputs()));
    const auto* chosen = doc::windRoughness(roughness->currentData().toString().toStdString());
    meaning->setText(chosen ? QString::fromUtf8(chosen->text) : tr("Ⅰ・Ⅱ・Ⅳは特定行政庁が規則で定める区域などです。どれでもない区域はⅢです。決まるまで風圧力は出しません。"));
    const json& h = r.at("height");
    const QString text = tr("H＝（建築物の高さ %1 m ＋ 軒の高さ %2 m）÷ 2 ＝ %3 m　基準：%4　V0＝%5 m/s %6")
                .arg(n(h, "height_m", 2), n(h, "eave_m", 2), n(h, "h_m", 2), q(h.value("ground", std::string())), n(r, "v0", 0),
                     q(r.value("v0_basis", std::string())));
    QStringList missing;
    for (const auto& m : r.at("missing")) missing << q(m.get<std::string>());
    summary->setText(missingAsLinks(q(r.value("text", std::string())), missing, {text}));
    for (QTableWidget* t : {storeys, parts, roof}) t->setRowCount(0);
    for (const auto& row : r.at("rows"))
      addRow(storeys, {q(row.at("direction").get<std::string>()), q(row.at("name").get<std::string>()), q(row.at("wind").get<std::string>()), n(row, "area_m2", 2),
                       n(row, "q_n_m2", 0), n(row, "cf", 2), n(row, "force_kn", 2), n(row, "shear_kn", 2)});
    for (const auto& side : r.at("sides")) {
      const auto add = [&](const QString& floor, const json& items) {
        for (const auto& p : items)
          addRow(parts, {q(side.at("wind").get<std::string>()), floor, q(p.at("part").get<std::string>()), n(p, "theta", 1), n(p, "area_m2", 2), n(p, "cf", 3),
                         n(p, "force_kn", 2), q(p.at("basis").get<std::string>())});
      };
      for (const auto& s : side.at("storeys")) add(q(s.at("name").get<std::string>()), s.at("parts"));
      add(tr("基礎へ直接"), side.at("to_foundation").at("parts"));
    }
    const auto places = doc::bookWords(modeler_.document());  // by the grid's names, as in the 構造計算書
    for (const auto& plane : r.at("roof"))
      for (const auto& c : plane.at("cases"))
        for (const auto& k : c.at("coefficients")) {
          const auto pair = [&](const char* key, int digits) {
            if (!k.at(key).is_array()) return QStringLiteral("—");
            QStringList each;
            for (const auto& v : k.at(key)) each << QString::number(v.get<double>(), 'f', digits);
            return each.join(QStringLiteral(" / "));
          };
          addRow(roof, {q(plane.at("name").get<std::string>()), q(plane.at("faces").get<std::string>()), q(places(plane.at("where").get<std::string>())), n(plane, "theta", 1), n(plane, "area_m2", 2),
                        q(c.at("wind").get<std::string>()), q(c.at("position").get<std::string>()), q(k.at("zone").get<std::string>()), n(k, "cpe", 2), pair("cf", 2),
                        pair("w_n_m2", 0)});
        }
    QString html = QStringLiteral("<p>") + q(r.at("notice").get<std::string>()).toHtmlEscaped() + QStringLiteral("</p><p>") +
                   q(r.at("reading").get<std::string>()).toHtmlEscaped() + QStringLiteral("</p>") + list(r.at("notes")) + tr("<p>読んだ本文</p><ul>");
    for (const auto& s : r.at("sources"))
      html += QStringLiteral("<li>%1：%2<br><a href=\"%3\">%3</a>（%4）</li>")
                  .arg(q(s.at("what").get<std::string>()).toHtmlEscaped(), q(s.at("title").get<std::string>()).toHtmlEscaped(),
                       q(s.at("url").get<std::string>()).toHtmlEscaped(), q(s.at("read_on").get<std::string>()));
    basis->setHtml(html + QStringLiteral("</ul>"));
    message->hide();
    for (QTableWidget* t : {storeys, parts, roof}) fitColumnsToContents(t);  // the tables are empty until the 区分 is chosen
  };
  QObject::connect(roughness, &QComboBox::currentIndexChanged, &dialog, refresh);
  QObject::connect(split, &QComboBox::currentIndexChanged, &dialog, refresh);
  QObject::connect(openness, &QComboBox::currentIndexChanged, &dialog, refresh);
  QObject::connect(source, &QLineEdit::editingFinished, &dialog, refresh);
  QObject::connect(height, &QDoubleSpinBox::valueChanged, &dialog, refresh);
  QObject::connect(eave, &QDoubleSpinBox::valueChanged, &dialog, refresh);
  QObject::connect(summary, &QLabel::linkActivated, &dialog, [&](const QString& target) {
    if (target.startsWith(QStringLiteral("field:"))) {
      goToField(&dialog, target.mid(6));
      return;
    }
    const QString why = openInputPlace(target);  // the inputs of this window stay in its fields
    refresh();
    message->setText(why);
    message->setVisible(!why.isEmpty());
  });
  dialog.apply = [&] {
    if (const Status done = doc::setWindLoadInputs(modeler_, inputs()); !done) {
      message->setText(wordsForPerson(userMessage(q(done.message()))));
      message->show();
      return false;
    }
    dialog.accept();
    return true;
  };
  QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, [&] { dialog.discard(); });
  QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] { dialog.apply(); });
  dialog.ensurePolished();
  refresh();
  dialog.resize(1000, 700);
  dialog.keepAsSaved();
  if (dialog.exec() == QDialog::Accepted) setStatus(tr("風圧力の入力を保存しました（Ctrl+Z で戻せます）"));
}

}  // namespace sbr::app
