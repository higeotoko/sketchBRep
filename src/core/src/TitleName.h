// Lane plainset1 (docs/lanes/plainset1.md): the title block's 図面名 written anew, fitted to its cell (DrawingSheet.cpp).
#pragma once

#include <string>

#include "sbr/draw/Drawing.h"

namespace sbr::draw::detail {
void writeDrawingName(Sheet& sheet, const std::string& from, const std::string& to);
}  // namespace sbr::draw::detail
