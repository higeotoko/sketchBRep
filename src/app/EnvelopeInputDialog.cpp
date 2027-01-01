// docs/lanes/energy1.md (A3-2 段1): the envelope's input table's rows taken in from the tables window: one small screen per
// row with only what that row still needs (隣接空間・工法・枠の種類・土間床等・土間の高さ・室の種類), and the ways to the
// screens that hold the rest (断熱・建具の性能). OK: the envelope's inputs in one undo step (doc::setEnvelopeInputs).
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include "MainWindow.h"
#include "UndoStep.h"
#include "Messages.h"
#include "sbr/doc/EnvelopeInputs.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

namespace sbr::app {

void MainWindow::setEnvelopeTableTips(QTableWidget* table, int which) {
  // Short meanings of the columns, in the web programs' words.
  static const std::map<QString, QString> tips = {
      {QStringLiteral("部位"), QStringLiteral("Web の部位の種類（屋根・天井・外壁・床・ドア・窓・土間床等）")},
      {QStringLiteral("方位"), QStringLiteral("外へ向く面の向き。真北から 8 方位（±22.5 度）、屋根・天井は上面、床は下面")},
      {QStringLiteral("隣接空間"), QStringLiteral("部位の外側の空間。温度差係数の区分（外気・外気に通じる空間・床裏など）")},
      {QStringLiteral("XML"), QStringLiteral("外皮の XML の Adjacent の値（Web の外皮計算に読み込ませる時の言葉）")},
      {QStringLiteral("面積 m²"), QStringLiteral("壁芯・見付けの面積。m² で小数二位（四捨五入）")},
      {QStringLiteral("断熱の仕様"), QStringLiteral("断熱材の名前・厚さ・熱伝導率 λ／熱抵抗 R・充填か外張りか")},
      {QStringLiteral("工法・断熱の位置"), QStringLiteral("面積比率法の構法（柱・間柱間、根太間、桁・梁間、たるき間など）")},
      {QStringLiteral("開口の性能"), QStringLiteral("熱貫流率 U・日射熱取得率 η・ガラスの η・枠の種類・付属部材")},
      {QStringLiteral("ひさし y1・y2・z／土間床等 外周・高さの差"),
       QStringLiteral("窓：取得日射熱補正係数の簡易式の y1（日よけの下端〜窓の上端）・y2（窓の高さ）・z（出）mm。"
                      "土間床等：外周の長さ（m）と、土間床上端の地盤面からの高さ")},
      {QStringLiteral("未入力"), QStringLiteral("まだ入っていない値。行を押して「この行を入れる…」で入れます")},
      {QStringLiteral("区分"), QStringLiteral("一次エネの床面積の区分：主たる居室（居間・食堂・台所）・その他の居室・非居室")},
      // docs/lanes/energy2b.md: table 19 (外皮の参考計算)
      {QStringLiteral("順"), QStringLiteral("熱の逃げの大きい順。― は足りない値があって出せない部位")},
      {QStringLiteral("U（土間は Ψ）"),
       QStringLiteral("熱貫流率 W/(m²K)：面積比率法（柱・間柱間など）か建具の U。土間床等は外周部の線熱貫流率 Ψ W/(mK)")},
      {QStringLiteral("H"), QStringLiteral("温度差係数：外気・外気に通じる空間 1.0、床裏 0.7、住戸など 0.05／0.15（隣接空間から）")},
      {QStringLiteral("熱の逃げ W/K"), QStringLiteral("面積×U×H（土間床等は外周×Ψ×H）。合計を外皮の面積の合計で割ると UA")},
      {QStringLiteral("割合 %"), QStringLiteral("熱の逃げの合計に対する割合。大きい部位の断熱・建具を良くすると UA がよく下がります")},
      {QStringLiteral("階・方位"), QStringLiteral("部位の階と、外へ向く面の向き（真北から 8 方位、上面・下面）")},
      {QStringLiteral("ηH・ηC"),
       QStringLiteral("暖房期・冷房期の日射熱取得率（一般部位・ドアは 0.034×U、窓は f×ηd で f は軒・ひさしの y1・y2・z から）。"
                      "同じ値なら一つ。方位係数はこの表に出していません（AI の envelope_performance で読めます）")},
      {QStringLiteral("求め方・未評価"), QStringLiteral("値の出し方。足りない値があれば「未評価：」の後に何が足りないか")}};
  for (int c = 0; c < table->columnCount(); ++c)
    if (QTableWidgetItem* h = table->horizontalHeaderItem(c)) {
      const auto it = tips.find(h->text());
      if (it != tips.end()) h->setToolTip(it->second);
    }
  table->setToolTip(which == 17   ? tr("行を押すとその部位を選びます。ダブルクリックか「この行を入れる…」で、足りない値を入れます")
                    : which == 19 ? tr("参考値（計算書ではない）。行を押すとその部位を選び、ダブルクリックか「この行を入れる…」でその部位の入力へ")
                                  : tr("行をダブルクリックか「この行を入れる…」で、室の種類を選びます"));
}

bool MainWindow::editEnvelopeRow(int which, int row, QWidget* parent) {
  const doc::Document& document = modeler_.document();
  QDialog dialog(parent ? parent : this);
  dialog.setObjectName(QStringLiteral("envelopeRowDialog"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* form = new QFormLayout;
  layout->addLayout(form);
  QComboBox *adjacent = nullptr, *method = nullptr, *frame = nullptr, *earth = nullptr, *kind = nullptr, *scope = nullptr;
  QLineEdit* floorOffset = nullptr;
  doc::ObjectId id;
  std::size_t index = 0;
  std::optional<double> offsetBefore;
  std::string kindBefore;
  const auto combo = [&](const char* name, const QString& first, const std::vector<doc::EnvelopeChoice>& choices,
                         const std::string& current) {
    auto* c = new QComboBox;
    c->setObjectName(QLatin1String(name));
    c->addItem(first, QString());
    for (const auto& x : choices) c->addItem(QString::fromUtf8(x.label), QString::fromLatin1(x.code));
    c->setCurrentIndex(std::max(0, c->findData(QString::fromStdString(current))));
    return c;
  };
  if (which == 17) {
    const doc::EnvelopeInputs in = doc::envelopeInputs(document);
    if (row < 0 || row >= static_cast<int>(in.parts.size())) return false;
    const doc::EnvelopePart& p = in.parts[static_cast<std::size_t>(row)];
    id = p.id;
    index = p.index;
    dialog.setWindowTitle(tr("外皮の入力（%1 %2）").arg(QString::fromStdString(doc::envelopePartLabel(p.part)),
                                                       QString::fromStdString(p.name)));
    QString missing;
    for (const std::string& m : p.missing) missing += (missing.isEmpty() ? QString() : QStringLiteral("・")) + QString::fromStdString(m);
    auto* left = new QLabel(missing.isEmpty() ? tr("足りない値はありません") : tr("未入力：%1").arg(missing));
    left->setObjectName(QStringLiteral("envelopeRowMissing"));
    left->setWordWrap(true);
    form->addRow(tr("この行"), left);
    if (missing.contains(tr("外側"))) {  // lane blankwalk5: it has no field of its own: what settles it
      auto* how = new QLabel(tr("外側は、壁から水平に見て別の壁に当たらない方です。外壁を一周つなぐと決まります。外皮でない壁なら、下の「隣接空間」で「外皮でない」を選びます"));
      how->setObjectName(QStringLiteral("envelopeRowOutside"));
      how->setWordWrap(true);
      form->addRow(tr("外側"), how);
    }
    const doc::Object* object = document.find(p.id);
    const bool plain = object && !doc::envelopePartKindOf(*object).empty();
    if (p.part == "foundation_wall") {
      // docs/lanes/energy3.md: a 基礎壁 (the foundation's stem): 基礎断熱 for the whole house or the earth floors only,
      // and the stems' insulation.
      if (!object || doc::envelopeInputs(document).foundation.stem != p.id) {
        auto* how = new QLabel(tr("基礎（立上り）を作ると、基礎壁の高さが出ます（構造 › 基礎）"));
        how->setWordWrap(true);
        form->addRow(tr("基礎"), how);
      } else {
        const doc::EnvelopeObjectInput given = doc::envelopeObjectInput(document, p.id);
        const auto scopeLabel = [this](const std::string& code) {
          return code == "whole" ? tr("基礎断熱（家全体。床下は室内）") : tr("土間床等の所だけ（床断熱の家）");
        };
        scope = new QComboBox;
        scope->setObjectName(QStringLiteral("envelopeRowFoundation"));
        scope->addItem(tr("断熱から：%1").arg(scopeLabel(given.foundationGuess)), QString());
        scope->addItem(scopeLabel("whole"), QStringLiteral("whole"));
        scope->addItem(scopeLabel("earth"), QStringLiteral("earth"));
        scope->setCurrentIndex(std::max(0, scope->findData(QString::fromStdString(given.foundation))));
        scope->setToolTip(tr("基礎断熱なら 1 階の床は外皮でなく、1 階の室すべてが土間床等。床断熱なら玄関・浴室などの土間だけ"));
        form->addRow(tr("基礎断熱の範囲"), scope);
        auto* insulation = new QPushButton(tr("立上りの断熱を入れる…"));
        insulation->setObjectName(QStringLiteral("envelopeRowInsulation"));
        connect(insulation, &QPushButton::clicked, &dialog, [this, &dialog, id] {
          dialog.reject();
          setSelection({id});
          showInsulationDialog();
        });
        form->addRow(tr("断熱"), insulation);
        form->addRow(tr("基礎壁"), new QLabel(tr("長さ %1 m・高さ %2 mm（土間床上端と地盤面の高い方から基礎天端まで）")
                                                .arg(p.lengthM, 0, 'f', 2)
                                                .arg(p.heightMm, 0, 'f', 0)));
      }
    } else if (p.part == "floor" && !plain) {
      // A floor row read from a room (no floor made with the floor tool): the inputs go on a floor.
      auto* how = new QLabel(p.adjacent == "outside"
                                 ? tr("床ツールで下が外気の床（跳ね出し）を作ると、ここで工法を、「断熱を入れる」で断熱を入れられます")
                                 : tr("床ツールで 1 階の床を作ると、ここで隣接空間・工法を、「断熱を入れる」で断熱を入れられます"));
      how->setWordWrap(true);
      form->addRow(tr("床"), how);
    } else if (p.overLeanTo) {
      // Lane handcheck2: read from the shape, with the upper storey's wall's insulation: nothing of its own to put in.
      auto* how = new QLabel(tr("下屋の天井から上の階の床までの壁（下屋の小屋裏に向く）です。形から出し、断熱は上の階の外壁と同じとしています。"
                                "違う断熱にする時は、下の間仕切りの壁に断熱と隣接空間（外気に通じる空間）を入れます"));
      how->setWordWrap(true);
      form->addRow(tr("壁"), how);
    } else if (plain) {
      const doc::EnvelopeObjectInput given = doc::envelopeObjectInput(document, p.id);
      adjacent = combo("envelopeRowAdjacent",
                       tr("形から：%1").arg(QString::fromStdString(doc::envelopeChoiceLabel(doc::envelopeAdjacentChoices(), given.adjacentGuess))),
                       doc::envelopeAdjacentChoices(), given.adjacent);
      adjacent->setToolTip(tr("部位の外側の空間（温度差係数の区分）。外皮でない部位は「外皮でない」で表から外します"));
      form->addRow(tr("隣接空間"), adjacent);
      const auto methods = doc::envelopeMethodChoices(p.part);
      method = combo("envelopeRowMethod",
                     given.methodGuess.empty() ? tr("未入力")
                                               : tr("断熱から：%1").arg(QString::fromStdString(doc::envelopeChoiceLabel(methods, given.methodGuess))),
                     methods, given.method);
      method->setToolTip(tr("面積比率法の構法と断熱の位置（建研 第三章第三節 表3）"));
      form->addRow(tr("工法・断熱の位置"), method);
      auto* insulation = new QPushButton(tr("断熱の仕様を入れる…"));
      insulation->setObjectName(QStringLiteral("envelopeRowInsulation"));
      connect(insulation, &QPushButton::clicked, &dialog, [this, &dialog, id] {
        dialog.reject();
        setSelection({id});
        showInsulationDialog();
      });
      form->addRow(tr("断熱"), insulation);
    } else if (p.part == "window" || p.part == "door") {
      if (p.part == "window") {
        frame = combo("envelopeRowFrame", tr("未入力"), doc::envelopeFrameChoices(), p.frame);
        frame->setToolTip(tr("窓の枠の種類。ガラスの η から開口部の η を出す時に要ります"));
        form->addRow(tr("枠の種類"), frame);
      }
      auto* performance = new QPushButton(tr("U・η を入れる（建具の性能）…"));
      performance->setObjectName(QStringLiteral("envelopeRowPerformance"));
      const int at = static_cast<int>(p.index);
      connect(performance, &QPushButton::clicked, &dialog, [this, &dialog, id, at] {
        dialog.reject();
        setSelection({id});
        showOpeningPerformanceDialog(id, at);
      });
      form->addRow(tr("建具の性能"), performance);
      form->addRow(tr("隣接空間"), new QLabel(tr("壁と同じ（壁の行で変えます）")));
    } else if (p.part == "earth_floor") {
      const doc::EnvelopeObjectInput given = doc::envelopeObjectInput(document, p.id);
      earth = new QComboBox;
      earth->setObjectName(QStringLiteral("envelopeRowEarthFloor"));
      earth->addItem(given.earthGuess ? tr("種類から：土間床等") : tr("種類から：土間床でない"), QString());
      earth->addItem(tr("土間床等"), QStringLiteral("yes"));
      earth->addItem(tr("土間床でない"), QStringLiteral("no"));
      earth->setCurrentIndex(std::max(0, earth->findData(QString::fromStdString(given.earthFloor))));
      form->addRow(tr("土間床等"), earth);
      if (const doc::Object* marker = document.find(p.id)) offsetBefore = doc::roomFinishOf(*marker).floorOffset;
      floorOffset = new QLineEdit(offsetBefore ? QString::number(*offsetBefore, 'g', 8) : QString());
      floorOffset->setObjectName(QStringLiteral("envelopeRowFloorOffset"));
      floorOffset->setPlaceholderText(tr("例：-180"));
      floorOffset->setToolTip(tr("土間床上端の高さ（階の FL から、mm）。地盤面との差を出すのに使います"));
      form->addRow(tr("土間の高さ（FL から mm）"), floorOffset);
      if (!p.earthTopBasis.empty()) {  // docs/lanes/energy3.md: where the top comes from now
        auto* now = new QLabel(tr("今の土間床上端：%1").arg(QString::fromStdString(p.earthTopBasis)));
        now->setObjectName(QStringLiteral("envelopeRowEarthTop"));
        now->setWordWrap(true);
        form->addRow(QString(), now);
      }
    }
  } else if (which == 18) {
    const std::vector<doc::ObjectId> targets = doc::envelopeTableTargets(document, 18);
    if (row < 0 || row >= static_cast<int>(targets.size())) return false;
    id = targets[static_cast<std::size_t>(row)];
    const doc::Object* marker = document.find(id);
    if (!marker) return false;
    const doc::RoomFinish finish = doc::roomFinishOf(*marker);
    kindBefore = finish.kind;
    dialog.setWindowTitle(tr("室の種類（%1）").arg(QString::fromStdString(marker->name)));
    kind = new QComboBox;
    kind->setObjectName(QStringLiteral("envelopeRowRoomKind"));
    const doc::RoomKind* guess = doc::findRoomKind(doc::guessRoomKind(marker->name, finish.use));
    kind->addItem(guess ? tr("名前から：%1").arg(QString::fromUtf8(guess->label)) : tr("名前から：決まらない"), QString());
    for (const doc::RoomKind& k : doc::roomKinds()) kind->addItem(QString::fromUtf8(k.label), QString::fromLatin1(k.code));
    kind->setCurrentIndex(std::max(0, kind->findData(QString::fromStdString(finish.kind))));
    kind->setToolTip(tr("主たる居室＝居間・食堂・台所、その他の居室＝寝室・個室など、非居室＝浴室・便所・玄関・廊下・収納など"));
    form->addRow(tr("室の種類"), kind);
  } else {
    return false;
  }
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Ok)->setText(kind ? tr("室の種類を決める") : tr("この行に入れる"));  // lane mcpaudit2: said 室の種類 on a wall's row too
  layout->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  if (dialog.exec() != QDialog::Accepted) return false;
  bool changed = false;
  // Lane mcpaudit2: the height read first, and one undo step: a word there left the rest of the row written.
  std::optional<double> typedOffset;
  if (floorOffset && !floorOffset->text().trimmed().isEmpty()) {
    bool okay = false;
    typedOffset = floorOffset->text().trimmed().toDouble(&okay);
    if (!okay) {
      reportError(tr("土間の高さは数値（mm）で入れます"));
      return false;
    }
  }
  UndoStep step(modeler_, "Envelope Input");
  doc::EnvelopeEdit edit;
  edit.id = id;
  if (adjacent) edit.adjacent = adjacent->currentData().toString().toStdString();
  if (method) edit.method = method->currentData().toString().toStdString();
  if (frame) {
    edit.index = index;
    edit.frame = frame->currentData().toString().toStdString();
  }
  if (earth) edit.earthFloor = earth->currentData().toString().toStdString();
  if (scope) edit.foundation = scope->currentData().toString().toStdString();
  if (edit.adjacent || edit.method || edit.frame || edit.earthFloor || edit.foundation) {
    const Status s = doc::setEnvelopeInputs(modeler_, {edit});
    if (!s) {
      reportError(tr("外皮の入力を変えられません: %1").arg(userMessage(QString::fromStdString(s.message()))));
      return false;
    }
    changed = true;
  }
  if (floorOffset || kind) {
    const doc::Object* marker = modeler_.document().find(id);
    if (marker) {
      doc::RoomFinish finish = doc::roomFinishOf(*marker);
      bool differs = false;
      if (floorOffset) {
        differs = typedOffset != offsetBefore;
        finish.floorOffset = typedOffset;
      }
      if (kind) {
        finish.kind = kind->currentData().toString().toStdString();
        differs = differs || finish.kind != kindBefore;
      }
      if (differs) {
        if (!report(modeler_.setRoomFinish(id, finish))) return false;
        changed = true;
      }
    }
  }
  step.keep();
  if (changed) setStatus(tr("外皮の入力表の行を入れました（Ctrl+Z で戻せます）"));
  refreshPanels();
  return changed;
}

}  // namespace sbr::app
