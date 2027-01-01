#include "sbr/geom/ShapeIO.h"
#include "sbr/FileWrite.h"
#include "sbr/InputGuard.h"
#include "sbr/KernelError.h"
#include "ReadApart.h"  // lane importfuzz1

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <locale>
#include <sstream>
#include <typeinfo>

#include <BRepTools.hxx>
#include <BRep_Builder.hxx>
#include <BRep_Tool.hxx>
#include <Quantity_Color.hxx>
#include <STEPCAFControl_Reader.hxx>
#include <STEPCAFControl_Writer.hxx>
#include <TCollection_ExtendedString.hxx>
#include <TDF_ChildIterator.hxx>
#include <TDF_Label.hxx>
#include <TDF_LabelSequence.hxx>
#include <TDataStd_Name.hxx>
#include <TDocStd_Document.hxx>
#include <TopExp_Explorer.hxx>
#include <TopLoc_Location.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Compound.hxx>
#include <XCAFApp_Application.hxx>
#include <XCAFDoc_ColorTool.hxx>
#include <XCAFDoc_DocumentTool.hxx>
#include <XCAFDoc_ShapeTool.hxx>
#include <BRep_Builder.hxx>
#include <IFSelect_ReturnStatus.hxx>
#include <Interface_Check.hxx>
#include <Interface_InterfaceModel.hxx>
#include <Interface_Static.hxx>
#include <STEPControl_Reader.hxx>
#include <STEPControl_Writer.hxx>
#include <Standard_CLocaleSentry.hxx>
#include <XSControl_WorkSession.hxx>
#include <Standard_Failure.hxx>
#include <StepShape_FaceSurface.hxx>
#include <StepShape_ManifoldSolidBrep.hxx>

namespace sbr::geom {

std::string shapeToBRepString(const TopoDS_Shape& shape) {
  Standard_CLocaleSentry localeSentry;
  std::ostringstream stream;
  stream.imbue(std::locale::classic());
  // Geometry only: triangulations belong to the display layer.
  BRepTools::Write(shape, stream, Standard_False, Standard_False, TopTools_FormatVersion_CURRENT);
  // Lane fuzz1: the same shape is the same text whatever was done near it. Of a record's seven flags, "free" (the first)
  // only tells whether the kernel put that part in another shape its usual way (not so after a hollowing), and "checked"
  // (the third) whether it was looked over. Written as they are once the text is read: every part held by another, only the
  // shape itself (the last record) free, nothing checked.
  std::string text = stream.str();
  std::size_t last = std::string::npos;
  for (std::size_t at = text.find("\nTShapes "); at != std::string::npos;) {
    const std::size_t end = text.find('\n', at + 1);
    if (end == std::string::npos) break;
    if (end - at == 8 && text.find_first_not_of("01", at + 1) == end) {
      text[at + 1] = text[at + 3] = '0';
      last = at + 1;
    }
    at = end;
  }
  if (last != std::string::npos) text[last] = '1';
  return text;
}

// A face of a broken text can name a surface that is not in it; the checks of the kernel then end the program.
bool everyFaceHasSurface(const TopoDS_Shape& shape) {
  TopLoc_Location where;
  for (TopExp_Explorer at(shape, TopAbs_FACE); at.More(); at.Next()) {
    if (BRep_Tool::Surface(TopoDS::Face(at.Current()), where).IsNull()) return false;
  }
  return true;
}

Result<TopoDS_Shape> shapeFromBRepString(const std::string& text) {
  Standard_CLocaleSentry localeSentry;
  try {
    std::istringstream stream(text);
    stream.imbue(std::locale::classic());
    // The kernel's reader goes round for ever on text that is cut off: it waits for a number that
    // never comes.  A stream that throws at the first thing it cannot read ends that.
    stream.exceptions(std::ios::failbit | std::ios::badbit);
    TopoDS_Shape shape;
    BRep_Builder builder;
    BRepTools::Read(shape, stream, builder);
    if (shape.IsNull()) return Result<TopoDS_Shape>::failure("Empty or unreadable BRep data");
    if (!everyFaceHasSurface(shape)) return Result<TopoDS_Shape>::failure("BRep read failed: a face without its surface");
    return shape;
  } catch (const Standard_Failure& e) {
    return Result<TopoDS_Shape>::failure(std::string("BRep read failed: ") + sbr::kernelMessage(e));
  } catch (const std::ios_base::failure&) {
    return Result<TopoDS_Shape>::failure("BRep read failed: the shape data is cut off or broken");
  } catch (const std::exception& e) {
    return Result<TopoDS_Shape>::failure(std::string("BRep read failed: ") + e.what());
  }
}

// A STEP or IGES record of the shape that the reader could not fill in, or nothing.  The kernel
// turns records into shapes without looking whether they are whole: a point without its
// coordinates, a face without its loop end the program.  Used by readIges as well.
std::string brokenShapeRecord(const Handle(Interface_InterfaceModel)& model) {
  if (model.IsNull()) return "no records";
  for (int i = 1; i <= model->NbEntities(); ++i) {
    const Handle(Standard_Transient) record = model->Value(i);
    if (record.IsNull()) return "record " + std::to_string(i) + " is empty";
    std::string type = typeid(*record).name();  // "22StepGeom_CartesianPoint", "class StepGeom_…"
    const auto at = type.find_first_of("SI");
    type = at == std::string::npos ? std::string() : type.substr(at);
    // Only what makes the shape: a wrong date or author does not stop an import.
    if (type.rfind("StepGeom_", 0) != 0 && type.rfind("StepShape_", 0) != 0 &&
        type.rfind("IGESGeom_", 0) != 0 && type.rfind("IGESSolid_", 0) != 0) {
      continue;
    }
    const Handle(Interface_Check) check = model->Check(i, Standard_True);
    if (check.IsNull()) continue;
    for (int k = 1; k <= check->NbFails(); ++k) {
      const std::string why = check->CFail(k);
      if (why.find("name)") != std::string::npos) continue;  // a missing name is only a name
      return type + " (" + std::to_string(i) + "): " + cleanUtf8(why);
    }
  }
  return {};
}

// A colour record that is not whole: the kernel ends the program looking for its colour.  The shapes
// are read without colours then.
bool hasBrokenStyle(const Handle(Interface_InterfaceModel)& model) {
  for (int i = 1; i <= model->NbEntities(); ++i) {
    const Handle(Standard_Transient) record = model->Value(i);
    if (record.IsNull() || std::string(typeid(*record).name()).find("StepVisual_") == std::string::npos) continue;
    const Handle(Interface_Check) check = model->Check(i, Standard_True);
    if (!check.IsNull() && check->HasFailed()) return true;
  }
  return false;
}

// A record number past what the kernel counts with ("#1000000000000 = LINE..."): its reader loses
// the record and ends the program at the empty place.
bool hasEndlessRecordNumber(const std::string& path) {
  std::ifstream in(std::filesystem::u8path(path), std::ios::binary);
  std::string line;
  while (std::getline(in, line)) {
    if (line.size() < 12 || line[0] != '#') continue;
    const std::size_t end = line.find_first_not_of("0123456789", 1);
    if (end != std::string::npos && end > 11 && line.find_first_not_of(' ', end) == line.find('=')) return true;
  }
  return false;
}

namespace {
// docs/lanes/exchange2.md: the kernel writes a name (「壁 1」) as raw UTF-8, which a file of this level (2;1) does not hold: other
// programs showed it broken. ISO 10303-21: characters outside ASCII as \X2\....\X0\ (as the IFC does).
std::string stepLetters(const std::string& utf8) {
  std::string out;
  out.reserve(utf8.size() + utf8.size() / 16);
  bool wide = false;
  const auto unit = [&](unsigned v) {
    char b[8];
    std::snprintf(b, sizeof b, "%04X", v & 0xFFFFu);
    out += b;
  };
  for (std::size_t i = 0; i < utf8.size();) {
    const unsigned char c = static_cast<unsigned char>(utf8[i]);
    if (c < 0x80) {
      if (wide) out += "\\X0\\", wide = false;
      out += utf8[i++];
      continue;
    }
    const std::size_t n = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2;
    std::uint32_t cp = c & (0xFFu >> (n + 1));
    for (std::size_t k = 1; k < n && i + k < utf8.size(); ++k) cp = cp << 6 | (static_cast<unsigned char>(utf8[i + k]) & 0x3Fu);
    i += n;
    if (!wide) out += "\\X2\\", wide = true;
    if (cp > 0xFFFF) unit(0xD800u + ((cp - 0x10000u) >> 10)), unit(0xDC00u + ((cp - 0x10000u) & 0x3FFu));
    else unit(cp);
  }
  return out;
}

Status finishStep(NewFile& file) {
  constexpr const char* kEnd = "END-ISO-10303-21;";
  std::string text;
  {
    std::ifstream in(std::filesystem::u8path(file.temp()), std::ios::binary);
    std::ostringstream all;
    all << in.rdbuf();
    text = all.str();
  }
  if (text.find(kEnd, text.size() < 256 ? 0 : text.size() - 256) == std::string::npos) return file.failed(text.size() + 1);
  if (validUtf8(text) && std::any_of(text.begin(), text.end(), [](char c) { return static_cast<unsigned char>(c) >= 0x80; }))
    if (const Status s = file.write(stepLetters(text)); !s) return s;
  return file.commit(kEnd);
}
}  // namespace

Status writeStep(const TopoDS_Shape& shape, const std::string& path) {
  if (shape.IsNull()) return Status::failure("Nothing to export");
  try {
    STEPControl_Writer writer;
    Interface_Static::SetCVal("write.step.unit", "MM");
    Interface_Static::SetCVal("write.step.schema", "AP214IS");
    if (writer.Transfer(shape, STEPControl_AsIs) != IFSelect_RetDone) {
      return Status::failure("STEP transfer failed");
    }
    NewFile file(path);
    if (const Status ready = file.ready(); !ready) return ready;
    if (writer.Write(file.temp().c_str()) != IFSelect_RetDone) return file.failed(1);
    return finishStep(file);
  } catch (const Standard_Failure& e) {
    return Status::failure(std::string("STEP export failed: ") + sbr::kernelMessage(e));
  }
}

Result<TopoDS_Shape> readStep(const std::string& path) {
  try {
    STEPControl_Reader reader;
    Interface_Static::SetCVal("xstep.cascade.unit", "MM");
    if (hasEndlessRecordNumber(path)) {
      return Result<TopoDS_Shape>::failure("STEP file is broken; nothing imported: a record number out of range");
    }
    if (reader.ReadFile(path.c_str()) != IFSelect_RetDone) {
      return Result<TopoDS_Shape>::failure("Could not read STEP file: " + path);
    }
    if (const std::string broken = brokenShapeRecord(reader.WS()->Model()); !broken.empty()) {
      return Result<TopoDS_Shape>::failure("STEP file is broken; nothing imported: " + broken);
    }
    if (reader.TransferRoots() == 0) {
      return Result<TopoDS_Shape>::failure("STEP file contains no transferable shapes");
    }
    TopoDS_Shape shape = reader.OneShape();
    if (shape.IsNull()) return Result<TopoDS_Shape>::failure("STEP file produced an empty shape");
    return shape;
  } catch (const Standard_Failure& e) {
    return Result<TopoDS_Shape>::failure(std::string("STEP import failed: ") +
                                         sbr::kernelMessage(e));
  }
}

namespace {

Handle(TDocStd_Document) newXcafDocument() {
  Handle(TDocStd_Document) document;
  XCAFApp_Application::GetApplication()->NewDocument("MDTV-XCAF", document);
  return document;
}

std::string labelName(const TDF_Label& label) {
  Handle(TDataStd_Name) attr;
  if (!label.FindAttribute(TDataStd_Name::GetID(), attr)) return {};
  const TCollection_ExtendedString& ext = attr->Get();
  std::string out(static_cast<std::size_t>(ext.LengthOfCString()), '\0');
  Standard_PCharacter buffer = out.data();
  ext.ToUTF8CString(buffer);
  out.resize(std::char_traits<char>::length(out.c_str()));
  return out;
}

std::optional<std::array<double, 3>> labelColor(const Handle(XCAFDoc_ColorTool)& colors,
                                                const TDF_Label& label,
                                                const TopoDS_Shape& shape) {
  Quantity_Color c;
  if (colors->GetColor(label, XCAFDoc_ColorSurf, c) || colors->GetColor(label, XCAFDoc_ColorGen, c) ||
      colors->GetColor(shape, XCAFDoc_ColorSurf, c) || colors->GetColor(shape, XCAFDoc_ColorGen, c)) {
    double r, g, b;
    c.Values(r, g, b, Quantity_TOC_RGB);
    return std::array<double, 3>{r, g, b};
  }
  return std::nullopt;
}

void collectParts(const Handle(XCAFDoc_ShapeTool)& shapes, const Handle(XCAFDoc_ColorTool)& colors,
                  const TDF_Label& label, const TopLoc_Location& location,
                  const std::string& inheritedName,
                  std::optional<std::array<double, 3>> inheritedColor,
                  std::vector<NamedShape>& out) {
  std::string name = labelName(label);
  if (name.empty()) name = inheritedName;
  TopoDS_Shape own = XCAFDoc_ShapeTool::GetShape(label);
  auto color = labelColor(colors, label, own);
  if (!color) color = inheritedColor;

  if (XCAFDoc_ShapeTool::IsAssembly(label)) {
    TDF_LabelSequence components;
    XCAFDoc_ShapeTool::GetComponents(label, components);
    for (int i = 1; i <= components.Length(); ++i) {
      const TDF_Label component = components.Value(i);
      TDF_Label referred;
      if (!XCAFDoc_ShapeTool::GetReferredShape(component, referred)) continue;
      const std::string componentName = labelName(component);
      const auto componentColor = labelColor(colors, component, TopoDS_Shape());
      collectParts(shapes, colors, referred, location * XCAFDoc_ShapeTool::GetLocation(component),
                   componentName.empty() ? name : componentName,
                   componentColor ? componentColor : color, out);
    }
    return;
  }
  if (own.IsNull()) return;
  const TopoDS_Shape placed = location.IsIdentity() ? own : own.Moved(location);
  std::vector<TopoDS_Shape> solids;
  for (TopExp_Explorer it(placed, TopAbs_SOLID); it.More(); it.Next()) solids.push_back(it.Current());
  if (solids.empty()) {
    out.push_back({placed, name, color});
    return;
  }
  for (std::size_t i = 0; i < solids.size(); ++i) {
    const std::string partName =
        solids.size() == 1 ? name : name + (name.empty() ? "" : " ") + std::to_string(i + 1);
    out.push_back({solids[i], partName, color});
  }
}

}  // namespace

Status writeStepParts(const std::vector<NamedShape>& parts, const std::string& path) {
  if (parts.empty()) return Status::failure("Nothing to export");
  try {
    Handle(TDocStd_Document) document = newXcafDocument();
    Handle(XCAFDoc_ShapeTool) shapes = XCAFDoc_DocumentTool::ShapeTool(document->Main());
    Handle(XCAFDoc_ColorTool) colors = XCAFDoc_DocumentTool::ColorTool(document->Main());
    for (const NamedShape& part : parts) {
      if (part.shape.IsNull()) continue;
      // Wrap located shapes so that the placement is kept as geometry of a
      // plain product instead of turning into an assembly instance.
      TopoDS_Shape shape = part.shape;
      if (!shape.Location().IsIdentity()) {
        TopoDS_Compound wrapper;
        BRep_Builder builder;
        builder.MakeCompound(wrapper);
        builder.Add(wrapper, shape);
        shape = wrapper;
      }
      const TDF_Label label = shapes->AddShape(shape, Standard_False);
      TDataStd_Name::Set(label, TCollection_ExtendedString(part.name.c_str(), Standard_True));
      if (part.color) {
        colors->SetColor(label,
                         Quantity_Color((*part.color)[0], (*part.color)[1], (*part.color)[2],
                                        Quantity_TOC_RGB),
                         XCAFDoc_ColorGen);
      }
    }
    STEPCAFControl_Writer writer;
    writer.SetNameMode(Standard_True);
    writer.SetColorMode(Standard_True);
    Interface_Static::SetCVal("write.step.unit", "MM");
    Interface_Static::SetCVal("write.step.schema", "AP214IS");
    if (!writer.Transfer(document, STEPControl_AsIs)) return Status::failure("STEP transfer failed");
    NewFile file(path);
    if (const Status ready = file.ready(); !ready) return ready;
    if (writer.Write(file.temp().c_str()) != IFSelect_RetDone) return file.failed(1);
    return finishStep(file);
  } catch (const Standard_Failure& e) {
    return Status::failure(std::string("STEP export failed: ") + sbr::kernelMessage(e));
  }
}

Result<std::vector<NamedShape>> readStepParts(const std::string& path, std::string* missing) {
  std::string local;
  std::string& what = missing ? *missing : local;
  what.clear();
  if (auto there = apart::step(path, what)) return std::move(there.value());
  return apart::stepHere(path, what);
}

Result<std::vector<NamedShape>> apart::stepHere(const std::string& path, std::string& missing) {
  using R = Result<std::vector<NamedShape>>;
  try {
    if (const std::string why = whyNotRead(path); !why.empty()) return R::failure(why);
    STEPCAFControl_Reader reader;
    reader.SetNameMode(Standard_True);
    reader.SetColorMode(Standard_True);
    Interface_Static::SetCVal("xstep.cascade.unit", "MM");
    if (hasEndlessRecordNumber(path)) return R::failure("STEP file is broken; nothing imported: a record number out of range");
    if (reader.ReadFile(path.c_str()) != IFSelect_RetDone) {
      return R::failure("Could not read STEP file: " + path);
    }
    if (const std::string broken = brokenShapeRecord(reader.Reader().WS()->Model());
        !broken.empty()) {
      return R::failure("STEP file is broken; nothing imported: " + broken);
    }
    if (hasBrokenStyle(reader.Reader().WS()->Model())) reader.SetColorMode(Standard_False);
    Handle(TDocStd_Document) document = newXcafDocument();
    if (!reader.Transfer(document)) return R::failure("STEP transfer failed");
    Handle(XCAFDoc_ShapeTool) shapes = XCAFDoc_DocumentTool::ShapeTool(document->Main());
    Handle(XCAFDoc_ColorTool) colors = XCAFDoc_DocumentTool::ColorTool(document->Main());
    TDF_LabelSequence roots;
    shapes->GetFreeShapes(roots);
    std::vector<NamedShape> parts;
    for (int i = 1; i <= roots.Length(); ++i) {
      collectParts(shapes, colors, roots.Value(i), TopLoc_Location(), std::string(), std::nullopt,
                   parts);
    }
    if (parts.empty()) return R::failure("STEP file contains no shapes");
    std::size_t faces = 0, solids = 0;
    const Handle(Interface_InterfaceModel) records = reader.Reader().WS()->Model();
    for (int i = 1; i <= records->NbEntities(); ++i) {
      if (records->Value(i)->IsKind(STANDARD_TYPE(StepShape_FaceSurface))) ++faces;
      else if (records->Value(i)->IsKind(STANDARD_TYPE(StepShape_ManifoldSolidBrep))) ++solids;
    }
    missing = missingOf(parts, faces, solids);
    return parts;
  } catch (const Standard_Failure& e) {
    return R::failure(std::string("STEP import failed: ") + sbr::kernelMessage(e));
  }
}

}  // namespace sbr::geom
