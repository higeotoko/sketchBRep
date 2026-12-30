// See BeamHolesPage.h.
#include "BeamHolesPage.h"

#include <utility>
#include <vector>

#include <QCoreApplication>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>

namespace sbr::app {
BeamHolesPage beamHolesPage(const doc::BeamHoles& now) {
  auto* page = new QWidget;
  auto* form = new QFormLayout(page);
  auto* note = new QLabel(QCoreApplication::translate("BeamHolesPage", "配管・ダクト・配線のために梁へ開けてよい孔の決まりです。実施図の「構造詳細図（仕様）」に出ます。構造を決めた人や材のメーカーの値を、出所と一緒に入れます。このソフトは値を提案せず、強さも確かめません。空の時は「未入力」と出ます。"));
  note->setWordWrap(true);
  form->addRow(note);
  std::vector<std::pair<const doc::BeamHoleField*, QLineEdit*>> edits;
  for (const doc::BeamHoleField& f : doc::beamHoleFields()) {
    auto* edit = new QLineEdit(QString::fromStdString(now.*(f.of)));
    edit->setObjectName(QStringLiteral("beamHole_") + QString::fromLatin1(f.key));
    edit->setMaxLength(100);
    edit->setPlaceholderText(QString::fromUtf8(f.asks));
    form->addRow(QString::fromUtf8(f.words), edit);
    edits.push_back({&f, edit});
  }
  return {page, [edits] {
            doc::BeamHoles out;
            for (const auto& [f, edit] : edits) out.*(f->of) = edit->text().trimmed().toStdString();
            return out;
          }};
}
}  // namespace sbr::app
