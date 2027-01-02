#include "sbr/geom/ShapeIO.h"
#include "sbr/FileWrite.h"
#include "sbr/InputGuard.h"
#include "sbr/KernelError.h"
#include "ReadApart.h"  // lane importfuzz1

#include <filesystem>
#include <algorithm>
#include <cstdlib>
#include <initializer_list>
#include <map>
#include <fstream>
#include <sstream>
#include <locale>
#include <mutex>
#include <type_traits>
#include <iostream>
#include <BRepBuilderAPI_Copy.hxx>
#include <BRepCheck_Analyzer.hxx>
#include <BRepLib.hxx>
#include <BRepTools.hxx>
#include <BRep_Builder.hxx>
#include <IGESControl_Controller.hxx>
#include <IGESControl_Reader.hxx>
#include <IGESControl_Writer.hxx>
#include <IGESSolid_EdgeList.hxx>
#include <IGESSolid_Face.hxx>
#include <IGESSolid_Loop.hxx>
#include <IGESSolid_Shell.hxx>
#include <IGESSolid_VertexList.hxx>
#include <Interface_InterfaceModel.hxx>
#include <Interface_Static.hxx>
#include <Message.hxx>
#include <Message_Messenger.hxx>
#include <Message_PrinterOStream.hxx>
#include <Standard_CLocaleSentry.hxx>
#include <Standard_Failure.hxx>
#include <TopExp_Explorer.hxx>
#include <XSControl_WorkSession.hxx>

namespace sbr::geom {
std::string brokenShapeRecord(const Handle(Interface_InterfaceModel)& model);  // ShapeIO.cpp
bool everyFaceHasSurface(const TopoDS_Shape& shape);                              // ShapeIO.cpp
namespace {
bool hasGeometry(const TopoDS_Shape& shape) {
  return !shape.IsNull() && (TopExp_Explorer(shape,TopAbs_VERTEX).More() ||
      TopExp_Explorer(shape,TopAbs_EDGE).More() || TopExp_Explorer(shape,TopAbs_FACE).More());
}
std::mutex exchangeMutex;
// OCCT's IGES reader emits diagnostics through the global messenger. Keep
// stdout as JSON for CLI/MCP, and restore the application's printers after I/O.
struct ExchangeDiagnostics {
  Handle(Message_Messenger) messenger=Message::DefaultMessenger();
  std::decay_t<decltype(Message::DefaultMessenger()->Printers())> saved=messenger->Printers();
  std::streambuf* stdoutBuffer=nullptr;
  ExchangeDiagnostics() {
    Handle(Message_PrinterOStream) printer=new Message_PrinterOStream("cerr",Standard_True,Message_Warning);
    messenger->ChangePrinters().Clear();
    printer->SetToColorize(Standard_False);messenger->AddPrinter(printer);
    stdoutBuffer=std::cout.rdbuf(std::cerr.rdbuf());
  }
  ~ExchangeDiagnostics(){std::cout.rdbuf(stdoutBuffer);messenger->ChangePrinters()=saved;}
};
}
Status writeBrep(const TopoDS_Shape& shape,const std::string& path) {
  if(!hasGeometry(shape))return Status::failure("Nothing to export");
  Standard_CLocaleSentry locale;
  try {
    if(!BRepCheck_Analyzer(shape).IsValid())return Status::failure("Cannot export invalid BRep geometry");
    std::ostringstream file(std::ios::binary);
    file.imbue(std::locale::classic());
    BRepTools::Write(shape,file,Standard_False,Standard_False,TopTools_FormatVersion_CURRENT);
    return writeWholeFile(path,file.str());
  }catch(const Standard_Failure& e){return Status::failure(std::string("BRep export failed: ")+sbr::kernelMessage(e));}
   catch(const std::exception& e){return Status::failure(std::string("BRep export failed: ")+e.what());}
}
Result<TopoDS_Shape> readBrep(const std::string& path) {
  if(auto there=apart::brep(path))return std::move(there.value());
  return apart::brepHere(path);
}
Result<TopoDS_Shape> apart::brepHere(const std::string& path) {
  using R=Result<TopoDS_Shape>;
  std::lock_guard<std::mutex> guard(exchangeMutex);Standard_CLocaleSentry locale;ExchangeDiagnostics diagnostics;
  try {
    if(const std::string why=whyNotRead(path);!why.empty())return R::failure(why);
    std::ifstream file(std::filesystem::u8path(path),std::ios::binary);
    if(!file)return R::failure("Cannot open BRep file: "+path);
    file.imbue(std::locale::classic());TopoDS_Shape shape;BRep_Builder builder;
    // See shapeFromBRepString: a file that is cut off must not keep the kernel's reader waiting.
    file.exceptions(std::ios::failbit|std::ios::badbit);
    BRepTools::Read(shape,file,builder);
    if(file.fail() || !hasGeometry(shape))return R::failure("Empty or unreadable BRep file");
    if(!everyFaceHasSurface(shape))return R::failure("Invalid BRep geometry: a face without its surface");
    // An edge known only on its faces gets its curve in space: without one the check below ends the program.
    BRepLib::BuildCurves3d(shape);
    BRepTools::Clean(shape);
    if(!BRepCheck_Analyzer(shape).IsValid())return R::failure("Invalid BRep geometry");
    return shape;
  }catch(const Standard_Failure& e){return R::failure(std::string("BRep import failed: ")+sbr::kernelMessage(e));}
   catch(const std::ios_base::failure&){return R::failure("BRep import failed: the file is cut off or broken");}
   catch(const std::exception& e){return R::failure(std::string("BRep import failed: ")+e.what());}
}
Status writeIges(const TopoDS_Shape& shape,const std::string& path) {
  if(!hasGeometry(shape))return Status::failure("Nothing to export");
  std::lock_guard<std::mutex> guard(exchangeMutex);Standard_CLocaleSentry locale;ExchangeDiagnostics diagnostics;
  try {
    if(!BRepCheck_Analyzer(shape).IsValid())return Status::failure("Cannot export invalid IGES geometry");
    IGESControl_Controller::Init();Interface_Static::SetCVal("xstep.cascade.unit","MM");
    IGESControl_Writer writer("MM",1);
    const auto copy=BRepBuilderAPI_Copy(shape,Standard_True,Standard_False).Shape();
    if(!writer.AddShape(copy))return Status::failure("IGES geometry transfer failed");
    std::ostringstream file(std::ios::binary);
    file.imbue(std::locale::classic());const bool written=writer.Write(file);
    return written ? writeWholeFile(path,file.str()) : Status::failure("IGES geometry transfer failed");
  }catch(const Standard_Failure& e){return Status::failure(std::string("IGES export failed: ")+sbr::kernelMessage(e));}
   catch(const std::exception& e){return Status::failure(std::string("IGES export failed: ")+e.what());}
}
namespace {
// Lane worksafe1: what the kernel's IGES reader takes as it finds it and ends the program on, looked at in the text
// before it reads. A line is 80 columns: on a longer or shorter one the fields after it are read from other places, and a
// place as a record. Loops, edges, faces and shells name their parts by number: each must be there, and be such a part.
std::string brokenIgesText(const std::string& path) {
  std::ifstream in(std::filesystem::u8path(path),std::ios::binary);
  std::string line,global;
  std::map<long long,int> types;             // record -> its type
  std::map<long long,std::string> written;   // record -> its parameters
  const auto number=[](const std::string& text){return std::strtoll(text.c_str(),nullptr,10);};
  for(std::size_t n=1;std::getline(in,line);++n) {
    while(!line.empty() && (line.back()=='\r' || line.back()==' ' || line.back()=='\t'))line.pop_back();
    if(line.size()>80)return "line "+std::to_string(n)+" is longer than 80 columns";
    if(line.empty())continue;
    if(line.size()<74 || std::string("SGDPTCB").find(line[72])==std::string::npos)return "line "+std::to_string(n)+" is not laid out in the columns of IGES";
    const long long at=number(line.substr(73));
    if(line[72]=='G')global+=line.substr(0,72);
    else if(line[72]=='D' && at%2==1)types[at]=static_cast<int>(number(line.substr(0,8)));
    else if(line[72]=='P')written[number(line.substr(64,8))]+=line.substr(0,64);
  }
  char between=',',end=';';
  std::size_t at=0;
  if(global.rfind("1H",0)==0 && global.size()>3){between=global[2];at=3;}
  if(at<global.size() && global[at]==between)++at;
  if(global.compare(at,2,"1H")==0 && global.size()>at+2)end=global[at+2];
  const auto is=[&](long long record,std::initializer_list<int> wanted) {  // none wanted: any record
    const auto found=types.find(record);
    return found!=types.end() && (wanted.size()==0 || std::find(wanted.begin(),wanted.end(),found->second)!=wanted.end());
  };
  for(const auto& [record,text]:written) {
    const auto type=types.find(record);
    if(type==types.end())continue;
    const int kind=type->second;
    if(kind!=186 && kind!=504 && kind!=508 && kind!=510 && kind!=514)continue;
    std::vector<long long> v;
    std::string one;
    for(const char c:text) {
      if(c!=between && c!=end){one+=c;continue;}
      v.push_back(number(one));one.clear();
      if(c==end)break;
    }
    const auto get=[&](std::size_t i){return i<v.size()?v[i]:-1;};
    bool whole=true;
    std::size_t i=2;
    const long long n=kind==186?get(3):kind==510?get(2):get(1);
    if(n<0 || static_cast<unsigned long long>(n)>v.size())whole=false;
    if(kind==186){whole=whole && is(get(1),{514});i=4;}
    if(kind==510){whole=whole && is(get(1),{});i=4;}
    for(long long k=0;whole && k<n;++k) {
      if(kind==186 || kind==514){whole=is(get(i),{kind==186?514:510});i+=2;}
      else if(kind==510){whole=is(get(i),{508});++i;}
      else if(kind==504){whole=is(get(i),{}) && is(get(i+1),{502}) && is(get(i+3),{502});i+=5;}
      else {
        whole=is(get(i+1),{get(i)==0?504:502});
        const long long curves=get(i+4);
        if(curves<0 || static_cast<unsigned long long>(curves)>v.size()){whole=false;break;}
        i+=5;
        for(long long c=0;whole && c<curves;++c,i+=2)whole=is(get(i+1),{});
      }
    }
    if(!whole)return "record "+std::to_string(record)+" ("+std::to_string(kind)+") names a part that is not there";
  }
  return {};
}
// Loops, faces and shells naming a part that is not there (a record of 0, or a number past its list).
std::string brokenIgesParts(const Handle(Interface_InterfaceModel)& model) {
  const auto vertexThere=[](const Handle(IGESSolid_VertexList)& list,int k){return !list.IsNull() && k>=1 && k<=list->NbVertices();};
  for(int i=1;i<=model->NbEntities();++i) {
    const Handle(Standard_Transient) record=model->Value(i);
    const std::string where=" (record "+std::to_string(i)+")";
    if(const Handle(IGESSolid_EdgeList) list=Handle(IGESSolid_EdgeList)::DownCast(record);!list.IsNull()) {
      for(int k=1;k<=list->NbEdges();++k)
        if(list->Curve(k).IsNull() || !vertexThere(list->StartVertexList(k),list->StartVertexIndex(k)) || !vertexThere(list->EndVertexList(k),list->EndVertexIndex(k)))
          return "an edge without its curve or its ends"+where;
    } else if(const Handle(IGESSolid_Loop) loop=Handle(IGESSolid_Loop)::DownCast(record);!loop.IsNull()) {
      for(int k=1;k<=loop->NbEdges();++k) {
        const Handle(IGESSolid_EdgeList) edges=Handle(IGESSolid_EdgeList)::DownCast(loop->Edge(k));
        const Handle(IGESSolid_VertexList) ends=Handle(IGESSolid_VertexList)::DownCast(loop->Edge(k));
        const int at=loop->ListIndex(k);
        const bool there=loop->EdgeType(k)==0 ? !edges.IsNull() && at>=1 && at<=edges->NbEdges() : vertexThere(ends,at);
        if(!there)return "a loop without one of its edges"+where;
      }
    } else if(const Handle(IGESSolid_Face) face=Handle(IGESSolid_Face)::DownCast(record);!face.IsNull()) {
      bool whole=!face->Surface().IsNull();
      for(int k=1;k<=face->NbLoops();++k)whole=whole && !face->Loop(k).IsNull();
      if(!whole)return "a face without its surface or a loop"+where;
    } else if(const Handle(IGESSolid_Shell) shell=Handle(IGESSolid_Shell)::DownCast(record);!shell.IsNull()) {
      for(int k=1;k<=shell->NbFaces();++k)if(shell->Face(k).IsNull())return "a shell without one of its faces"+where;
    }
  }
  return {};
}
}
Result<std::vector<NamedShape>> readIges(const std::string& path, std::string* missing) {
  std::string local;
  std::string& what=missing?*missing:local;
  what.clear();
  if(auto there=apart::iges(path,what))return std::move(there.value());
  return apart::igesHere(path,what);
}
Result<std::vector<NamedShape>> apart::igesHere(const std::string& path, std::string& missing) {
  using R=Result<std::vector<NamedShape>>;
  std::lock_guard<std::mutex> guard(exchangeMutex);Standard_CLocaleSentry locale;ExchangeDiagnostics diagnostics;
  try {
    IGESControl_Controller::Init();Interface_Static::SetCVal("xstep.cascade.unit","MM");
    if(const std::string why=whyNotRead(path);!why.empty())return R::failure(why);
    if(const std::string broken=brokenIgesText(path);!broken.empty())return R::failure("IGES file is broken; nothing imported: "+broken);
    IGESControl_Reader reader;reader.SetReadVisible(Standard_True);
    if(reader.ReadFile(path.c_str())!=IFSelect_RetDone)return R::failure("Cannot read IGES file: "+path);
    if(const std::string broken=brokenShapeRecord(reader.WS()->Model());!broken.empty())return R::failure("IGES file is broken; nothing imported: "+broken);
    if(const std::string broken=brokenIgesParts(reader.WS()->Model());!broken.empty())return R::failure("IGES file is broken; nothing imported: "+broken);
    const int roots=reader.NbRootsForTransfer();const int transferred=reader.TransferRoots();
    if(roots==0 || transferred==0 || reader.NbShapes()==0)return R::failure("No supported geometry in IGES file");
    if(transferred!=roots)return R::failure("IGES transfer was incomplete; nothing imported");
    std::vector<NamedShape> parts;
    for(int i=1;i<=reader.NbShapes();++i) {
      auto shape=reader.Shape(i);
      if(!hasGeometry(shape) || !BRepCheck_Analyzer(shape).IsValid())return R::failure("Invalid IGES geometry; nothing imported");
      BRepTools::Clean(shape);
      parts.push_back({shape,"IGES "+std::to_string(i),std::nullopt,{}});
    }
    std::size_t faces=0;
    for(int i=1;i<=reader.WS()->Model()->NbEntities();++i)if(reader.WS()->Model()->Value(i)->IsKind(STANDARD_TYPE(IGESSolid_Face)))++faces;
    missing=missingOf(parts,faces,0);
    return parts;
  }catch(const Standard_Failure& e){return R::failure(std::string("IGES import failed: ")+sbr::kernelMessage(e));}
   catch(const std::exception& e){return R::failure(std::string("IGES import failed: ")+e.what());}
}
} // namespace sbr::geom
