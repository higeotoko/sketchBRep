// Lane finishspec1 (docs/lanes/finishspec1.md): 部位の構成図 of the construction set: beside the 部位の構成表, each build-up's layers cut and drawn to scale by
// the thicknesses the table has and with the cut marks (断熱・合板・木材) the sections use, each layer named by a leader.
#pragma once
#include <string>
#include <vector>

#include "sbr/doc/BuildUps.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;

// The layers of words such as 「せっこうボード 9.5＋クロス」: each part's name, and the thickness its words end with (「… 9.5」) or
// say (「厚 12」, 「t12」); 0 when they say none.
std::vector<BuildUp::Layer> layersInWords(const std::string& words);

inline constexpr const char* kBuildUpPictureTitle = "部位の構成図";
struct BuildUpPicture {
  std::string name;
  draw::View view;
  double scale = 5.0;
};
// None without a layer whose thickness is known. At 1:5, 1:10 when a build-up is too thick for that.
std::vector<BuildUpPicture> buildUpPictures(const Document& document);
}  // namespace sbr::doc
