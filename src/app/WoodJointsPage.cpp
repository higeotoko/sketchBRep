// See WoodJointsPage.h.
#include "WoodJointsPage.h"

#include <map>
#include <string>
#include <utility>
#include <vector>

#include <QComboBox>
#include <QCoreApplication>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QVBoxLayout>

#include "sbr/doc/Document.h"
#include "sbr/doc/StandardSpecs.h"

namespace sbr::app {
namespace {
QString tr(const char* s) { return QCoreApplication::translate("WoodJointsPage", s); }
QString q(const std::string& s) { return QString::fromStdString(s); }
// As 標準の仕様の窓 (StandardSpecsDialog.cpp specFieldName) looks for it.
QString nameOf(const std::string& key) {
  QString out = QStringLiteral("spec");
  for (const QString& part : q(key).split(QLatin1Char('_'))) out += part.left(1).toUpper() + part.mid(1);
  return out;
}
}  // namespace

WoodJointsPage woodJointsPage(const doc::Document& document) {
  const doc::WoodJoints now = doc::woodJointsOf(document);
  auto* page = new QWidget;
  auto* box = new QVBoxLayout(page);
  auto* note = new QLabel(tr("継手・仕口の形と寸法です。実施図の柱脚・柱頭、土台の継手、梁の端の図と「構造詳細図（仕様）」に出ます。決めた人の値を根拠と一緒に入れます。空の時は、図は例で描いて「標準の例」「未入力」と書きます。公開の標準の値は「標準の仕様」の窓から選べます。場所によって違う継手は、図面 ＞「継手の寸法を場所ごとに...」か、継手の印（▽）を選んで属性パネルで変えます。このソフトは強さを確かめません。"));
  note->setWordWrap(true);
  box->addWidget(note);
  std::vector<std::pair<std::string, std::function<QString()>>> values, sources;
  std::map<std::string, std::string> marked;
  for (const doc::StandardMark& m : doc::standardMarks(document)) marked[m.field] = m.source + " " + m.at;
  for (const doc::WoodJointGroup& g : doc::woodJointGroups()) {
    auto* group = new QGroupBox(QString::fromUtf8(g.label));
    auto* form = new QFormLayout(group);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    const doc::WoodJointKind kind = doc::woodJointKind(document, g.key);
    for (const doc::WoodJointField& f : doc::woodJointFields()) {
      if (f.group != g.key) continue;
      const QString value = q(now.words(f.key));
      QWidget* field = nullptr;
      if (!f.choices.empty()) {
        auto* combo = new QComboBox;
        combo->setEditable(true);
        combo->addItem(QString());
        for (const std::string& c : f.choices) combo->addItem(q(c));
        combo->setCurrentText(value);
        combo->lineEdit()->setMaxLength(60);
        combo->lineEdit()->setPlaceholderText(kind.from == "members" ? tr("部材に選んだ継手：%1").arg(q(kind.words)) : q(f.hint));
        values.emplace_back(f.key, [combo] { return combo->currentText(); });
        field = combo;
      } else {
        auto* edit = new QLineEdit(value);
        edit->setMaxLength(60);
        edit->setPlaceholderText(q(f.hint));
        values.emplace_back(f.key, [edit] { return edit->text(); });
        field = edit;
      }
      field->setObjectName(nameOf(f.key));
      if (const auto m = marked.find("wood_joints." + f.key); m != marked.end()) field->setToolTip(tr("標準の仕様から：%1").arg(q(m->second)));
      else field->setToolTip(q(f.hint));
      form->addRow(q(f.label) + (f.number ? tr("（mm）") : QString()), field);
    }
    if (!kind.conflict.empty()) {
      auto* other = new QLabel(tr("要確認：種類が違います。%1").arg(q(kind.conflict)));
      other->setObjectName(QStringLiteral("woodJointConflict_") + QString::fromLatin1(g.key));
      other->setWordWrap(true);
      form->addRow(other);
    }
    auto* source = new QLineEdit(now.sources.count(g.key) ? q(now.sources.at(g.key)) : QString());
    source->setObjectName(QStringLiteral("woodJointSource_") + QString::fromLatin1(g.key));
    source->setMaxLength(100);
    source->setPlaceholderText(tr("だれが決めたか、プレカット工場の加工図・仕様書の名前と版など"));
    form->addRow(tr("根拠"), source);
    sources.emplace_back(g.key, [source] { return source->text(); });
    box->addWidget(group);
  }
  box->addStretch(1);
  return {page, [values, sources] {
            doc::WoodJoints out;
            for (const auto& [key, text] : values)
              if (const std::string v = text().trimmed().toStdString(); !v.empty()) out.values[key] = v;
            for (const auto& [key, text] : sources)
              if (const std::string v = text().trimmed().toStdString(); !v.empty()) out.sources[key] = v;
            return out;
          }};
}
}  // namespace sbr::app
