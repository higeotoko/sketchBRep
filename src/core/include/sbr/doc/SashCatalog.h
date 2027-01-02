#pragma once

// docs/lanes/sash.md: the sash catalog (LIXIL's wood-house sashes), made by the wood-sash-library from the maker's
// catalogs, CAD sheets, performance sheets (RWG) and the fire-door certification list, imported into assets/sash
// (tools/sash/import_wood_sash_library.py: the values with their sources; not the maker's files themselves).
//
// A product (one size of one kind) put on an opening gives it, as one undo step, what the person would otherwise type
// in five places: the opening's size (内法基準寸法 w×h, or the frame W×H), the fitting type (named after the product,
// its kind from the catalog, the opening's own hands kept), the 品番 on the schedule, the performance (U of the chosen
// frame, glass and accessory column; η, with a lattice if chosen; the glass's η), the area open for ventilation, and for
// a 防火設備 the specification, 大臣認定番号 and source of the chosen glass grade (a glass the certificate does not list,
// or a size with no certificate for that grade, is refused). The choice itself is kept on the host as attribute
// "opening_sash", so the screen and the AI show where each value came from.

#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "sbr/Types.h"
#include "sbr/doc/Object.h"

namespace sbr::doc {

class Document;
class Modeler;

struct SashGlass {
  std::string frame;  // the performance frame (ブリッジ枠, トリプルガラス（アルゴンガス入り） ...)
  int row = 0;        // its place in the frame's list (the choice is kept by it)
  std::string glass, gas, lowE, type, use, spec;
  double u = -1;                                  // 付属部材無し
  std::vector<std::pair<std::string, double>> uByAccessory;  // in the sheet's order (付属部材無し, シャッター・雨戸付 ...)
  double glassCentreU = -1;  // 「ガラス中央部の熱貫流率（以下）」: the glass's, shown, never the opening's U
  double eta = -1, etaLattice = -1, etaGlass = -1;  // below 0: not in the sheet
  std::string document;                           // the RWG sheet as cited
  // docs/lanes/sash.md (3): a 防火戸 door's design group (採光なし / 採光あり / 採風): the only certificate it goes with.
  std::string fireGrade;
  std::string text() const;                       // 「網6.8+12+3 Low-E グリーン（アルゴン）」
  // smallfix5: a door's design group without glass (LIXIL's 「採光なし」, the library's glass row): no daylight through it.
  bool noGlass() const { return glass == "採光なし"; }
};

struct SashFireSpec {
  std::string grade;  // 網入り / 安全合わせ / 耐熱強化 / トリプル / 複層 / シャッター ...
  std::string spec, certification, source, name;
  std::map<std::string, std::string> glass;  // the glass the certificate lists (室外 / 中空層 / 室内)
};

struct SashProduct {
  std::string id, label, product, use, nominal;
  int panels = 0;
  double W = 0, H = 0, w = 0, h = 0;  // frame outline and 内法基準寸法 (mm)
  std::string fitting;                // JSON {"type": "sliding_double"}
  std::string productNo, scheduleKind, spec;
  std::vector<std::string> frames;    // the performance frames it takes
  bool shown = true;
  std::string hiddenReason;
  std::vector<SashFireSpec> fire;     // empty: not a 防火設備
  std::vector<std::string> notCertified;
  double ventilationM2 = -1, ventilationRatio = -1;  // below 0: not worked out (ventilationMissing says why)
  std::string ventilationBasis, ventilationNote, ventilationSource, ventilationMissing;
  // docs/lanes/sash.md (3): 室内建具 (no glass rows: no U, η or 防火設備), its kind (室内ドア / 室内引戸 ...), the hands
  // the maker sells it in (「左吊元（L）」「右吊元（R）」 ...) and its clear width (有効開口).
  std::string category;
  std::vector<std::string> hands;
  // smallfix5: an outside door (ジエスタ2, 勝手口ドア, 採風勝手口ドア) whose L / R the library checked against a source
  // (LIXIL's 右吊元・左吊元 are seen from outside, the side an outward door opens to): that source, else empty.
  std::string handSource;
  double effectiveWidth = -1;
  // Lane smoke2: the catalog's way of opening as it writes it (「FIX（開かない）」「上げ下げ」「縦すべり出し」…), empty when
  // it gives none.
  std::string openingWay;
  bool fireRated() const { return !fire.empty(); }
  bool interior() const { return frames.empty(); }
};

struct SashFamily {
  std::string id;  // the export's name (fgh-sliding-zairai ...)
  std::string maker, series, kind, construction, mounting;
  std::string library, libraryCommit, exportPath, catalogPath;
  std::vector<std::string> notes;
  std::map<std::string, std::vector<SashGlass>> frames;
  std::vector<SashProduct> products;
  // docs/lanes/sash.md (3): the maker's L / R checked against SketchBRep's hinge / slide (from the catalog's own
  // drawings): only then does a hand chosen with the product go on the opening.
  bool handConfirmed = false;
};

// The maker's L / R of this product is checked (the family's drawings, or the product's own source): a hand chosen with
// it goes on the opening.
bool sashHandConfirmed(const SashFamily& family, const SashProduct& product);

// Every family, read from the catalog folder (in the order of their names): SBR_SASH_DIR, else the program's folder's
// sash\ (the distribution), else the source tree's assets/sash. Empty when none has the catalog (the screens say so).
const std::vector<SashFamily>& sashCatalog();
// The folder read (empty: none).
std::string sashCatalogFolder();
const std::vector<std::string>& sashCatalogUnread();  // its files that could not be read (lane importfuzz1)
const SashProduct* sashProduct(const std::string& id, const SashFamily** family = nullptr);

// What the person chooses for one product.
struct SashChoice {
  std::string product;
  std::string frame;   // empty: the product's only frame (else asked for)
  int glass = -1;      // the row in the frame's list; below 0: the only one (else asked for)
  std::string grade;   // 防火設備: the certified glass grade; empty: the only one (manual shutter first)
  std::string accessory;  // the U column; empty: the first (付属部材無し)
  bool lattice = false;   // 格子入り: η × 0.9 where the sheet gives it
  std::string size = "inner";  // inner (w×h, the framing opening) / outer (W×H)
  // docs/lanes/sash.md (3): "L" / "R", the maker's 左 / 右 (吊元・勝手) to order; empty: the opening's own way kept.
  std::string hand;
};

// Why a glass row cannot go with a 防火設備's grade (empty: it can). The same rules as the library's
// plan_sketchbrep_import.py: the glass kind (網入り, 合わせ, 耐熱強化, triple) and the pane thicknesses the certificate
// lists.
std::string sashGlassRefusal(const SashProduct& product, const SashFireSpec& fire, const SashGlass& glass);

// The choice made whole and checked: the frame, glass row, grade and accessory picked where there is one only, and
// every refusal in words. `resolved` only when `refused` is empty.
struct SashResolved {
  const SashFamily* family = nullptr;
  const SashProduct* product = nullptr;
  const SashGlass* glass = nullptr;
  const SashFireSpec* fire = nullptr;
  std::string accessory;
  double u = -1, eta = -1;
  double width = 0, height = 0;
  std::string refused;
};
SashResolved resolveSash(const SashChoice& choice);

// Puts the product on the opening (one undo step). Fails with the refusal in words, nothing changed. `said`: what the
// person should know about the way it opens (a hand changed, or kept because the maker's 左右 is not checked).
Status applySash(Modeler& modeler, const ObjectId& host, std::size_t index, const SashChoice& choice,
                 std::string* said = nullptr);
// docs/lanes/sash.md (3): the maker's hand (L / R) as SketchBRep's fitting keys for a fitting type ({"hinge": "left"} for
// a hinged leaf, {"slide": "right"} for a 片引き); empty when the type has no hand.
std::string sashHandFitting(const std::string& fittingType, const std::string& hand);
// The maker's hand (L / R) of an opening's fitting, empty when it has none.
std::string sashHandOf(const std::string& fitting);
// Takes the record of the product away (the values it gave stay, as typed values).
Status clearSash(Modeler& modeler, const ObjectId& host, std::size_t index);

// Lane comparefix1 (docs/lanes/comparefix1.md): openings given another fitting type by its name, their size and product going
// with it, as one undo step. A type named after a catalog product (applySash names them so): that product, whole, with the glass
// of the opening's former product (of the same family) or of another opening with the product; when neither can be taken, the
// product's size and 品番, and the former product's values go. Another type: the size registered with it, and a product of the
// catalog the opening has stays and is told as not matching. The opening's own hands, middle and sill stay.
// `given`: a width, a height, a fitting's hands or a 品番 of one's own on top. `said`: what was done, sizes typed by hand named.
struct FittingTypeGiven {
  std::optional<double> width, height;
  std::optional<std::string> product;
  std::string hands;  // JSON: hinge, swing, slide, fold ... ; empty: the opening's own
};
Status applyFittingType(Modeler& modeler, const std::vector<std::pair<ObjectId, std::string>>& openings, const std::string& type,
                        const FittingTypeGiven& given = {}, std::string* said = nullptr);

// Openings whose fitting type, size and catalog product do not say the same thing, each in words.
struct OpeningProductMisfit {
  ObjectId host;
  std::string openingId, text;
};
std::vector<OpeningProductMisfit> openingProductMisfits(const Document& document);

// What an opening was given from the catalog: the choice and the values, as kept ("opening_sash").
struct OpeningSash {
  std::size_t index = 0;
  std::string openingId;
  SashChoice choice;
  std::string label, series, kind, productNo, glassText, certification, document, library;
  double u = -1, eta = -1, ventilationM2 = -1;
  bool interior = false;      // 室内建具: no U, η or 防火設備
  double effectiveWidth = -1;
  std::string hand;           // the maker's L / R of the opening as it opens now (when the maker's 左右 is checked)
  bool noGlass = false;       // smallfix5: the glass row chosen has no glass (a door 採光なし): not counted for daylight
  bool stale = false;  // the catalog no longer has the product
};
std::vector<OpeningSash> openingSashes(const Document& document, const ObjectId& host);

// For the AI and the screen: the catalog as JSON (families; with `family` its products; with `product` its frames,
// glass rows (each with its refusal for every grade) and fire grades).
std::string sashCatalogJson(const std::string& family = {}, const std::string& product = {}, bool all = false);
std::string openingSashesJson(const Document& document, const ObjectId& host);

// A choice as kept (JSON: product, frame, glass, grade, accessory, lattice, size) and read back.
std::string sashChoiceJson(const SashChoice& choice);
std::optional<SashChoice> sashChoiceFromJson(const std::string& text);

// The usual windows of a wood house, offered first when placing an opening: the choice made whole (frame, glass row,
// grade) and a sill (a layout default: heads at 2000). sashCommonJson: them with the size and U they give.
struct SashCommon {
  std::string label;
  SashChoice choice;
  double sill = 0;
};
const std::vector<SashCommon>& sashCommonChoices();
std::string sashCommonJson();

}  // namespace sbr::doc
