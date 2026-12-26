#pragma once
#include "sbr/doc/Document.h"

namespace sbr::construction {
// Counts placed members, not shared definitions or individual B-rep solids.
// Unknown sizes remain null; the document and its undo history are untouched.
Result<std::string> takeOff(const doc::Document& document, const std::string& options = "{}");
std::string takeOffCsv(const std::string& report);
// Lane roofmat1: a row's 役割, with the 材料・仕上げ・留め方 given to a 野地板 or a 鼻隠し (rows apart by them). `row`: JSON text.
std::string takeOffRoleWords(const std::string& row);
}
