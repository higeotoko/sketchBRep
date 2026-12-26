#pragma once
// Lane guifix4 (hands-on 4-1, X-2): the names a person reads in the object list and the attribute panel. The stored
// names stay as they are (the AI finds things by them and by id); only what is shown is the room's name and the
// opening's mark.
#include <string>

#include <QString>

namespace sbr::doc {
class Document;
struct Object;
}  // namespace sbr::doc

namespace sbr::app {

// The object list's name of `o`: a room (its marker) by the room's name ("台所"), anything else by its own name.
QString listName(const doc::Document& document, const doc::Object& o);
// Lane uifuzz1: the parts of a generated frame named in a sentence or a table ("rim_beam floor2/rim/0,0-0,8") by what they
// are and where: 「胴差 0,0-0,8」. Everything else as it is.
QString withPartNames(const QString& text);
// An opening as a person reads it: "開口 2（AW1）", or "開口 2" without a mark.
QString openingLabel(std::size_t index, const std::string& mark);

}  // namespace sbr::app
