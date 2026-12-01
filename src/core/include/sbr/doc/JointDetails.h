#pragma once

#include <optional>

#include "sbr/draw/Drawing.h"

namespace sbr::doc {

class Document;

// docs/375 (A1-6 第2段): 構造詳細図（継手・仕口・金物）: figures of the timber frame's connections drawn from the model:
// the column foot on the sill and the foundation, the column head under a horizontal member, a brace end, a sill
// joint with its anchor bolt, a beam end. The members' sections are the model's (take-off); the joint marks and
// counts are the N-value calculation's and the frame's hardware parts'. The shapes of joints and hardware are
// symbols: the products are not chosen (A1-2) and the joints' kind is what the structural specifications give.
// Drawn in real mm to be laid out at 1:20. Empty when the model has no frame hardware.
std::optional<draw::View> jointDetailView(const Document& document);

}  // namespace sbr::doc
