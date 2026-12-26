#pragma once

#include <optional>

#include "sbr/draw/Drawing.h"

namespace sbr::doc {

class Document;

// docs/383 (A8-6 第1段): 構造詳細図（外壁・軒先の断面）: the model's section through the outer wall that the lowest-lying
// eave stands over (the southmost, -Y), cut to a window round the wall's top and the eave, drawn to be laid out at 1:20
// (the walls' and the roof's layers as the sections draw them), with the table 外壁・屋根の構成 (the layers of that wall
// and that roof from the outside / the top, their thickness and insulation; the roofing as given in the structural
// specifications; docs/lanes/firedraw.md (A8-6): the outer wall's, eaves' and roof's fire construction as chosen
// (fireEnvelopeOf, 未入力 when not) and how the outer walls' layers meet it (fireLayerReview)). Empty when the model has
// no wall and roof.
struct EnvelopeDetail {
  draw::View view;
  draw::Table table;
};
std::optional<EnvelopeDetail> eaveDetail(const Document& document);

}  // namespace sbr::doc
