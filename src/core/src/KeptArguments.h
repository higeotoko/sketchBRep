// Lane fuzz1 (docs/lanes/fuzz1.md): a Boolean of two shapes that leaves both as they were. The kernel's own two-shape
// constructor writes curves and tolerances into the shapes it is given; the model's shapes are shared with the undo history
// and the saved file, so a check beside a face made its file longer each time and undo did not give the same file.
#pragma once

#include <BRepBuilderAPI_Copy.hxx>
#include <Message_ProgressRange.hxx>
#include <Standard_TypeDef.hxx>
#include <TopTools_ListOfShape.hxx>
#include <TopoDS_Shape.hxx>

namespace sbr {
// KeptArguments<BRepAlgoAPI_Cut> cut(a, b): as BRepAlgoAPI_Cut cut(a, b), built at once.
template <class Operation>
class KeptArguments : public Operation {
 public:
  KeptArguments(const TopoDS_Shape& a, const TopoDS_Shape& b, const Message_ProgressRange& range = Message_ProgressRange()) {
    TopTools_ListOfShape arguments, tools;
    arguments.Append(a);
    tools.Append(b);
    this->SetArguments(arguments);
    this->SetTools(tools);
    this->SetNonDestructive(Standard_True);
    this->Build(range);
  }
};

// The same for what has no such switch (revolve, loft, sweep, shell, fillet, sewing): the work is done on a copy.
inline TopoDS_Shape workingCopy(const TopoDS_Shape& shape) {
  return shape.IsNull() ? shape : BRepBuilderAPI_Copy(shape, Standard_True, Standard_False).Shape();
}
}  // namespace sbr
