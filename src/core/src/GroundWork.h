// Lane refcompare3 (docs/lanes/refcompare3.md): what the construction set's (実施図) upright drawings say of the foundation under
// the ground: how deep it goes, and what is laid under it (地業: 砕石・捨てコンクリート・防湿シート) as the person gives it on
// the 特記仕様書's window (SpecInputs.h). Never on the 提出用 set's sheets; what is not given is 「未入力」, never a usual value.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "sbr/doc/FoundationDeep.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;

struct FoundationDepth {
  bool mat = false;
  double top = 0, base = 0, bottom = 0;  // world z: the stem's top, the slab's or the footing's top, the lowest concrete
  std::optional<double> ground;          // the GL
};
// Of the first strip or mat plan of the model; none without one.
std::optional<FoundationDepth> foundationDepth(const Document& document);
// Lane codereview4: of every one, in the document's order; and whether they go down to different heights (or are of two kinds), so
// that one's depth is not the others'.
std::vector<FoundationDepth> foundationDepths(const Document& document);
bool foundationDepthsDiffer(const Document& document);
// Lane elevparts1: the tops (world z) of what is laid on the ground: a mat's 耐圧盤, a strip's 防湿コンクリート when it has one, and
// those of the places dug down (`where` names them). From the plan's inputs; the 土間コンクリート is earthFloorsIn's.
struct SurfaceTop {
  std::string name, where;
  double z = 0;
};
std::vector<SurfaceTop> foundationTops(const Document& document);
// Lane houses6b (C-4): a strip's 防湿コンクリート whose top (`top`, z) is under the GL, in words; "" when it is not, or no GL.
std::string dampProofUnderGround(const Document& document, double top);

// Lane permitreview2: the first strip plan's 防湿コンクリート (土間), mm; 0: none.
double dampProofThickness(const Document& document);

// The thickness the words give, mm: 「砕石 厚 100」「t=60」「50mm」; none when they give none.
std::optional<double> thicknessIn(const std::string& words);

// Lane basestd1 (docs/406 その 42): what is laid under the foundation, from the top down, for every drawing, table and quantity: as given on
// the 特記仕様書's window, else the usual one (the public standard's, assets/standards), said to be so. The rows and the thickness are there alone.
struct LaidLayer {
  std::string key, name, words;     // ground_blinding ...; 捨てコンクリート; as given, "" not
  bool none = false;                // 「なし」
  bool standard = false;            // nothing given
  std::optional<double> thickness;  // mm: given or usual; 0: none is laid; nothing for the 防湿シート
  bool usualThickness = false;      // the thickness is the usual one
  std::string label() const;        // on a section: 「捨てコンクリート（標準）」「地業 砕石 厚 120」
  std::string text() const;         // in a note or a table: 「捨てコンクリート 厚 50（標準）」「砕石など 砕石 厚 120」
  std::string value() const;        // the same without the name, for a table that has it
};
std::vector<LaidLayer> laidLayers(const Document& document);
std::string laidLayersSource();  // the standard, its edition and clause

// 「地業：砕石 …、捨てコンクリート …、防湿シート …」 for the notes; empty without a foundation plan.
std::string groundWorkNote(const Document& document);
// The same for a table's one cell.
std::string groundWorkWords(const Document& document);

// The level of the foundation's bottom and the depth from the GL, beside the dimensions of the heights the view has (else at
// `side`, `away` from it).
void addFoundationDepth(const Document& document, draw::View& view, std::optional<double> side = std::nullopt, double away = 0.0,
                        const DeepFoundation* here = nullptr);  // lane drawsmall4: `here`: the drawing cuts it where it is dug down
// Lane refcompare4. A 軸組図: the grid lines past the frame's ends (the building goes on there on another line) left off, so
// that the whole length under it is the frame's.
void keepFrameGrids(draw::View& view);
// A 軸組図: the heights between its levels (the 天端, the GL and the foundation's bottom) in one chain on its right.
void addFrameHeights(const Document& document, draw::View& view);
}  // namespace sbr::doc
