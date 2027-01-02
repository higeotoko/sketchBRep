// Lane finishspec1 (docs/lanes/finishspec1.md): 仕上材の一覧 of the construction set: what is ordered for each finish the model has (its
// maker, product, colour, size, coat). The materials are the model's own words (a room's 床・壁・天井・巾木・廻り縁, an outer wall's and a
// roof's outermost layer, the 外部仕上表's rows); only what no other place keeps is given here, ONCE for a material wherever it is
// used: the 記号 (FF・WF・C・W・R) is the same BuildUps has on every sheet. Kept in the project outline's JSON under "finish_materials".
#pragma once
#include <string>
#include <vector>

#include "sbr/Types.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;
class Modeler;

struct FinishProduct {
  std::string maker, product, color, size, coat, note;
  bool empty() const { return maker.empty() && product.empty() && color.empty() && size.empty() && coat.empty() && note.empty(); }
  bool operator==(const FinishProduct& o) const {
    return maker == o.maker && product == o.product && color == o.color && size == o.size && coat == o.coat && note == o.note;
  }
};
// The fields in the table's order: the key (set_finish_materials), the column's words.
struct FinishField {
  const char* key;
  const char* words;
  std::string FinishProduct::*of;
};
const std::vector<FinishField>& finishFields();
// Lane workset3 (docs/lanes/workset3.md): whether this kind of material has the field at all, by its words: a tatami, a wallpaper, a tile
// and a vinyl floor are not painted on site and a wallpaper has no size to choose. What the words do not say is asked (the safe side); 備考
// is never asked. The table, the window and the commands' 'missing' all ask this one.
bool finishAsks(const std::string& material, const FinishField& field);

struct FinishEntry {
  std::string material;  // the model's words
  std::string use;       // empty: wherever it is used; else FinishUse::key: this use of it alone (an accent wall's own colour)
  FinishProduct product;
  bool operator==(const FinishEntry& o) const { return material == o.material && use == o.use && product == o.product; }
};
// One use of a material: a part of the house and what it is on. Its key does not have the 記号 in it, which is numbered again as
// the model changes.
struct FinishUse {
  std::string key, part;
  std::vector<std::string> codes;   // 「WF1」; none: a part with no symbol (巾木, 軒天)
  std::vector<std::string> places;  // the rooms, or the storeys
  std::string label() const;        // 「WF1（壁の仕上げ）」, 「巾木」
};
struct FinishRow {
  std::string material, use;  // as FinishEntry's
  std::vector<FinishUse> uses;
  std::vector<double> thickness;  // the model's own (a layer's; lane workset3: else the material's words, 「フローリング 厚 12」), each once
  std::string named;              // lane workset3: the size the words have (「H60」, 「300角」)
  bool thicknessOpen = false;     // lane workset3: they say a size, or the thickness of a part of it, and not the (whole) thickness
  FinishProduct product;
  std::string classes;  // 「F☆☆☆☆・準不燃材料」 of the material's class given elsewhere (set_interior_materials)
  std::string codes() const, places() const, size() const;  // the table's cells
  bool open(const FinishField& field) const;                 // lane workset3: asked, and not (wholly) given
  std::string cell(const FinishField& field) const;          // lane workset3: the words, 「未入力」, or 「―」 when it is not asked
};
struct FinishList {
  std::vector<FinishRow> rows;       // every material the house has, given or not
  std::vector<FinishEntry> unused;   // given, and in the house no more (a finish renamed): kept, and told
};
FinishList finishList(const Document& document);
FinishList finishList(const Document& document, const std::vector<FinishEntry>& given);  // as it would be with these (the window)
std::vector<FinishEntry> finishEntriesOf(const Document& document);
// The whole of them, one undo step; entries with nothing given are left out unless they part a use from the rest (use not empty).
// Refused with nothing changed: a material twice for one use, words of more than one line or 100 characters, more than 500.
Status setFinishEntries(Modeler& modeler, const std::vector<FinishEntry>& entries);

inline constexpr const char* kFinishMaterialsTitle = "仕上材の一覧";
draw::Table finishMaterialTable(const Document& document);  // no rows without a finish
// The rows that lack the maker, the product or the colour, of how many (the 特記仕様書's row); {0, 0}: no finishes.
struct FinishCount {
  int open = 0, all = 0;
};
FinishCount finishCount(const Document& document);
}  // namespace sbr::doc
