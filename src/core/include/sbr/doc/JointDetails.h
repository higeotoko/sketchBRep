#pragma once

#include <vector>

#include "sbr/draw/Drawing.h"

namespace sbr::doc {

class Document;

// docs/375 (A1-6 第2段): 構造詳細図（継手・仕口・金物）: figures of the timber frame's connections drawn from the model:
// the column foot on the sill and the foundation, the column head under a horizontal member, a brace end, a sill
// joint with its anchor bolt, a beam end. The members' sections are the model's (take-off); the joint marks and
// counts are the N-value calculation's and the frame's hardware parts'. The shapes of joints and hardware are
// symbols: the products are not chosen (A1-2) and the joints' kind is what the structural specifications give.
// Drawn in real mm to be laid out at 1:20, on two sheets that each fit A3 (the columns' ends; the brace end, the
// sill joint and the beam end). Empty when the model has no frame hardware.
// `forWork` (lane precut1, the 実施図): the anchor bolt beside a column measured from the column's middle, as the frame puts it
// and the 基礎・土台伏図 measures it (the detail has it 200 from the column's face).
std::vector<draw::View> jointDetailViews(const Document& document, bool forWork = false);

}  // namespace sbr::doc
