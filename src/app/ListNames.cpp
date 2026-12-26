// Lane guifix4: the names a person reads in the object list (see ListNames.h).
#include "ListNames.h"

#include <variant>

#include <QObject>

#include "sbr/doc/Document.h"
#include "sbr/doc/Schedules.h"

namespace sbr::app {

QString listName(const doc::Document& document, const doc::Object& o) {
  (void)document;
  const auto kind = o.attributes.find("kind");
  if (kind != o.attributes.end() && kind->second == "room")
    if (const auto* note = std::get_if<doc::TextNote>(&o.recipe.base); note && !note->text.empty())
      return QString::fromStdString(note->text);
  return QString::fromStdString(doc::shownName(o.name));  // lane wording2: 「Wall 27」 of an older file as 「壁 27」
}

QString openingLabel(std::size_t index, const std::string& mark) {
  return mark.empty() ? QObject::tr("開口 %1").arg(index)
                      : QObject::tr("開口 %1（%2）").arg(index).arg(QString::fromStdString(mark));
}

}  // namespace sbr::app
