#pragma once
// Native project file (*.sbr): JSON document + embedded geometry-only BRep.
//
// The parametric recipe is the source of truth for editing; the embedded BRep
// is the exact geometry at save time. On load the recipe is regenerated and
// compared against the stored geometry; on mismatch or failure the stored
// geometry wins and a warning is reported.

#include <optional>
#include <string>
#include <vector>

#include "sbr/FileWrite.h"
#include "sbr/doc/Document.h"

namespace sbr::doc {

// 3: geometry shared by several objects (component placements) is stored
// once in a "shapes" table and referenced; versions 1 and 2 are still read.
constexpr int kNativeFormatVersion = 4;  // 4: shared recipes table
constexpr const char* kNativeFormatMagic = "SketchBRep";
// Lane worksafe1: what a file may hold, counted: one more whenever a version of the app writes something the one before does
// not know (kNativeFormatVersion moves only when that one could not open the file at all). Written with the app's version in
// "app"; a file with a larger one is a newer version's: said on opening, asked about before it is saved over.
constexpr int kNativeFormatContents = 3;  // 1: before the structural calculation; 2: trial builds only
// The names of all items this version knows, one a line ("object.follow"): a test keeps them together with the count.
std::string nativeFormatItems();

std::string serializeDocument(const Document& document);
// Lane guispeed2: while one of these lives, this thread saves and reads alone, not with others beside it (the automatic save behind a
// person at work: the processors are theirs).
class FilesAlone {
 public:
  FilesAlone();
  ~FilesAlone();
  FilesAlone(const FilesAlone&) = delete;
  FilesAlone& operator=(const FilesAlone&) = delete;
};
// Recipe and editable object state, without cached geometry; used to tell
// hand edits from a generated object's last state. No document mutation.
std::string objectStateJson(const Object& object);
// regenerate = false skips re-running the recipes (stored geometry is
// used as is): a structural check of a file just written.
Status deserializeDocument(const std::string& text, Document& document,
                           std::vector<std::string>* warnings = nullptr, bool regenerate = true);

// Whether a recipe still regenerates the stored geometry; a warning text
// (like the ones loading reports) if not. Used to verify recipes after a
// fast load, a few objects at a time.
std::optional<std::string> checkRecipe(const Object& object, const RegenContext& context);

// Atomic save: writes a file of its own beside `path` (NewFile), puts it on the disk, verifies it parses, then renames; the old file stays whatever
// fails before. With `backups` > 0 the versions before are kept as rotateBackups does, once the new one is sound; a
// backup that could not be made does not stop the save (`backupProblem` says why). `stamp`: the file as written.
Status saveDocument(const Document& document, const std::string& path, int backups = 0, std::string* backupProblem = nullptr,
                    FileStamp* stamp = nullptr);
// Before overwriting `path`: keeps the previous `generations` versions as
// "<path>.bak1" (newest) .. "<path>.bakN". Nothing to do when `path` does
// not exist yet. The current file is copied, not moved, so a failing save
// still leaves it in place.
Status rotateBackups(const std::string& path, int generations);
std::string backupPath(const std::string& path, int generation);
Status loadDocument(Document& document, const std::string& path,
                    std::vector<std::string>* warnings = nullptr, bool regenerate = true, FileStamp* stamp = nullptr);

}  // namespace sbr::doc
