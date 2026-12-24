#pragma once
// The message of a geometry kernel (OCCT) failure, never null: some
// failures carry no message, and building a std::string from a null
// pointer crashes the program (a failed push / pull took SketchBRep down).

#include <string>
#include <typeinfo>

#include <Standard_Failure.hxx>

namespace sbr {

inline std::string kernelMessage(const Standard_Failure& e) {
  const char* m = e.GetMessageString();
  std::string text = m ? m : "";
  // Lane fuzz1: "gp_Dir() - input vector has zero norm" says a name of the program's inside to the one who drew two points
  // at one place. The name goes, the reason stays.
  if (text.find("zero norm") != std::string::npos) return "two points at the same place, or a direction without a length";
  const std::size_t named = text.find("()");
  if (named != std::string::npos && text.find(' ') > named) {
    const std::size_t rest = text.find_first_not_of(" -:", named + 2);
    text = rest == std::string::npos ? std::string() : text.substr(rest);
  }
  if (text.find("Standard_") != std::string::npos || text.find("StdFail_") != std::string::npos) text.clear();
  if (!text.empty()) return text;
  return "this shape could not be worked out";
}

}  // namespace sbr
