// Lane gable2 (docs/lanes/gable2.md): the outer wall that is there and not drawn: a wall drawn to the plates only, under a roof
// that goes on up over it (妻の三角, the high side of a 片流れ). One reading for every check that weighs a wall: check_beams,
// the storeys' Σwi and the lean-to's weight.
#pragma once
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "sbr/ConstructionRoofFit.h"
#include "sbr/doc/Document.h"

namespace sbr::doc {
struct PlainBox {
  double x0 = 0.0, y0 = 0.0, z0 = 0.0, x1 = 0.0, y1 = 0.0, z1 = 0.0;
  double cx() const { return (x0 + x1) / 2; }
  double cy() const { return (y0 + y1) / 2; }
};
// Lane beamgap3 (docs/lanes/beamgap3.md): the roofs of the model. A roof whose sizes are gone (reshaped by hand, tilted) is read by its
// solid's underside; one that cannot be read so is in `unread`.
struct RoofsRead {
  std::vector<construction::RoofFit> fitted;
  struct Unread {
    std::string name;
    PlainBox box;
  };
  std::vector<Unread> unread;
  std::vector<std::string> byShape;  // the names of those read by the solid
};
RoofsRead roofsRead(const Document& document);

class UndrawnWalls {
 public:
  explicit UndrawnWalls(const Document& document);
  ~UndrawnWalls();
  UndrawnWalls(const UndrawnWalls&) = delete;
  UndrawnWalls& operator=(const UndrawnWalls&) = delete;

  struct Place {
    double x = 0.0, y = 0.0, head = 0.0;  // on the wall's line, world mm; the drawn wall's head there
  };
  struct Over {
    std::vector<std::pair<double, double>> gaps;  // for each place, the heights the undrawn wall goes between (second <= first: none)
    bool any = false;
    std::string unreadRoof;  // the name of a roof over it that cannot be read: what is up there is not known
  };
  // Over an outer wall not fitted to a roof (「壁を屋根に合わせる」): from its head, or from the top of the plate lying on it, to
  // the underside of the lowest roof over the place; nothing where another wall stands on it, or where it is 300 mm at the most
  // (what the roof's slope makes over the wall's own thickness, a plate, an eaves side). `alongAxis`: it runs along X or Y.
  Over over(const Object& wall, const std::vector<Place>& places, double wallTop, bool alongAxis, bool alongX) const;
  const RoofsRead& roofs() const;

 private:
  struct Data;
  static std::shared_ptr<const Data> read(const Document& document);
  std::shared_ptr<const Data> data_;  // lane guispeed2: kept with the document (read three times by one check of the wall quantity)
  const Document& document_;
};
}  // namespace sbr::doc
