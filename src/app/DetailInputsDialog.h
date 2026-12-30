// Lane partdetail2 (docs/lanes/partdetail2.md): the 納まり of a stair, an entrance's step, a balcony, a roof deck: the materials,
// thicknesses and joints the 部分詳細図 draws, by the one table of fields (DetailInputs.h) the AI uses too. One undo step.
#pragma once

#include <functional>

#include <QString>

#include "sbr/doc/Object.h"

class QFormLayout;
class QWidget;
namespace sbr::doc {
class Document;
class Modeler;
}

namespace sbr::app {
// The panel's row 「納まり」 with its button, when the object has such inputs; `ask`: opens the window.
void addDetailInputsRow(QFormLayout* form, const doc::Document& document, const doc::Object& object, std::function<void()> ask);
// What was done, for the status line; empty when nothing was changed.
QString askDetailInputs(QWidget* parent, doc::Modeler& modeler, const doc::ObjectId& id);
}  // namespace sbr::app
