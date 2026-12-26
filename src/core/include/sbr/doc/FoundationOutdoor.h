#pragma once
// Lane porch2 (docs/lanes/porch2.md, 例題I 抜-6・抜-7・抜-8): what a foundation plan (generate_foundation) holds besides the
// house's own stems and slab:
// - the interior stems' own width and height (inner_stem_width / inner_stem_height: 内部の立上り 120・スラブ上 340 など);
// - the footings of the porches' and slopes' posts (独立柱の基礎) and the terrace foundations under their floors (テラス基礎),
//   made from the porches as they are ("porch_footings") or at points given ("post_footings"); a pile may stand under them.
// Here: their rows in the 基礎・地盤説明書, their words on the 基礎・土台伏図, and their section detail (1:20).

#include <optional>
#include <string>
#include <vector>

#include <gp_Trsf.hxx>
#include <nlohmann/json.hpp>

#include "sbr/doc/FoundationGround.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;

// The rows of one plan (its manifest) after its own: the interior stems against 告示1347号 第1第3項三号 (12 cm), and the
// outdoor footings as made (no figure of the notice is applied to them: told so).
void addFoundationOutdoorRows(const Document& document, const nlohmann::json& manifest, const std::string& part,
                              std::vector<FoundationRow>& rows);
// The 基礎・土台伏図's words for them: 「テラス基礎 t150」 in each terrace; the post footings (「独立柱の基礎 600角 GL-400」) said
// once in the sheet's notes (`notes`), as the grid's lines run through them.
std::vector<draw::Item> foundationOutdoorMarks(const Document& document, const draw::ViewSpec& spec, const gp_Trsf& toLocal,
                                               std::vector<std::string>& notes);
// 構造詳細図（独立柱の基礎・テラス基礎の断面）at 1:20, when a plan has them.
std::optional<draw::View> outdoorFoundationDetailView(const Document& document);
// The interior stem beside the outer one in the foundation's section detail (foundationDetailView), when its size is its
// own: `top` the outer stem's top, `base` the stems' bottom (the slab's top on a mat), `slab` the slab's thickness (0: none).
void addInnerStemDetail(draw::View& view, const nlohmann::json& manifest, double top, double base, double slab);
}  // namespace sbr::doc
