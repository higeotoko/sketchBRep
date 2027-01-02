// Lane guifix4: the names a person reads in the object list (see ListNames.h).
#include "ListNames.h"

#include <variant>

#include <QObject>
#include <QRegularExpression>
#include <QStringList>

#include "sbr/doc/Document.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SelectionTools.h"

namespace sbr::app {

QString listName(const doc::Document& document, const doc::Object& o) {
  (void)document;
  const auto kind = o.attributes.find("kind");
  if (kind != o.attributes.end() && kind->second == "room")
    if (const auto* note = std::get_if<doc::TextNote>(&o.recipe.base); note && !note->text.empty())
      return QString::fromStdString(note->text);
  return QString::fromStdString(doc::shownName(o.name));  // lane wording2: 「Wall 27」 of an older file as 「壁 27」
}

QString withPartNames(const QString& text) {
  static const QRegularExpression part(QStringLiteral("\\b([a-z]+(?:_[a-z]+)*) ([a-z]+[a-z0-9_]*(?:/[A-Za-z0-9_,.:-]+)+)"));
  static const QRegularExpression inside(QStringLiteral("^[a-z]{2,}[a-z0-9_]*$"));
  static const doc::Document none;
  QString out;
  int at = 0;
  for (auto it = part.globalMatch(text); it.hasNext();) {
    const auto m = it.next();
    doc::Object o;
    o.attributes["kind"] = m.captured(1).toStdString();
    std::string label;
    doc::similarKey(none, o, doc::SimilarBy::Kind, &label);
    if (label.empty() || label == o.attributes["kind"]) continue;  // not one of the frame's
    QStringList where;
    for (const QString& s : m.captured(2).split(QLatin1Char('/')))
      if (!inside.match(s).hasMatch()) where << s;
    out += text.mid(at, m.capturedStart() - at) + QString::fromStdString(label);
    if (!where.isEmpty()) out += QLatin1Char(' ') + where.join(QLatin1Char('/'));
    at = static_cast<int>(m.capturedEnd());
  }
  return at == 0 ? text : out + text.mid(at);
}

QString openingLabel(std::size_t index, const std::string& mark) {
  return mark.empty() ? QObject::tr("開口 %1").arg(index)
                      : QObject::tr("開口 %1（%2）").arg(index).arg(QString::fromStdString(mark));
}

}  // namespace sbr::app
