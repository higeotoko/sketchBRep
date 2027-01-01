// Lane importfuzz1 (docs/lanes/importfuzz1.md): a file from outside is read in a process of its own (sbr_cli --read-file).
//
// The readers believe the file: the kernel's (STEP, IGES, BRep), openNURBS, and, for a shape in a project file, the kernel's
// again. What a broken one makes them do (end the program, go round without end, take all the memory) cannot be told
// beforehand for each of them. So it happens where no work is open: the reader gets a time and a memory that fit the size of
// the file, and this process only ever sees what came through, or why not.
//
// Every public reader (readDxf, readStepParts, ...) asks here first, and is the same function in the worker. Without a worker
// beside the program (the tests, a build folder) the file is read here as before.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "sbr/Types.h"
#include "sbr/geom/Collada.h"
#include "sbr/geom/Dxf.h"
#include "sbr/geom/Jww.h"
#include "sbr/geom/Rhino3dm.h"
#include "sbr/geom/ShapeIO.h"

namespace sbr::geom::apart {

// What a file of this size may take. `patience`: how many times longer than others for its size (a DAE's triangles are sewn one
// by one: 45000 of them, 0.7 MB, take half a minute).
struct Room {
  int seconds = 0;
  std::uint64_t megabytes = 0;
};
Room roomFor(std::uintmax_t bytes, int patience = 1);

// The readers themselves, whichever process they run in (each in its own file).
Result<std::vector<NamedShape>> dxfHere(const std::string& path, const DxfImportOptions& options, DxfImportReport& report);
Result<std::vector<NamedShape>> jwwHere(const std::string& path, const JwwImportOptions& options, JwwImportReport& report);
Result<std::vector<NamedShape>> rhinoHere(const std::string& path, Import3dmReport& report);
Result<std::vector<NamedShape>> stepHere(const std::string& path, std::string& missing);
Result<std::vector<NamedShape>> igesHere(const std::string& path, std::string& missing);
Result<TopoDS_Shape> brepHere(const std::string& path);
Result<std::vector<ColladaPart>> colladaHere(const std::string& path, ColladaReport& report);

// The same in the worker; nothing when there is none (then: read it here).
std::optional<Result<std::vector<NamedShape>>> dxf(const std::string& path, const DxfImportOptions& options, DxfImportReport& report);
std::optional<Result<std::vector<NamedShape>>> jww(const std::string& path, const JwwImportOptions& options, JwwImportReport& report);
std::optional<Result<std::vector<NamedShape>>> rhino(const std::string& path, Import3dmReport& report);
std::optional<Result<std::vector<NamedShape>>> step(const std::string& path, std::string& missing);
std::optional<Result<std::vector<NamedShape>>> iges(const std::string& path, std::string& missing);
std::optional<Result<TopoDS_Shape>> brep(const std::string& path);
std::optional<Result<std::vector<ColladaPart>>> collada(const std::string& path, ColladaReport& report);

// The curves of each layer as one object, named as the layer.
std::vector<NamedShape> byLayer(const std::vector<NamedShape>& parts);

// What of `said` faces and solids in the file did not come: in words; empty: all did. (More came: a closed one is cut in two.)
std::string missingOf(const std::vector<NamedShape>& parts, std::size_t facesSaid, std::size_t solidsSaid);

// A project file opened there once, before it is opened here: success when it can be (or when there is no worker).
// `shown`: it was changed since it was saved: its shapes are measured and meshed too, as the screen will. Else it is only an
// older version's file, and gets six times the time: a person's own work is not turned away for being slow.
Status projectOpens(const std::string& path, bool regenerate, bool shown);

}  // namespace sbr::geom::apart
