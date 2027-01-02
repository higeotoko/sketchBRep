// Lane plainelev1: the front of a window or a door (OpeningFront.h), on the 建具の姿図's (JoineryElevations.cpp).
#include "sbr/draw/OpeningFront.h"

#include <algorithm>
#include <cmath>

#include "sbr/OpeningSymbols.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/JoineryElevations.h"
#include "sbr/doc/SashSolids.h"
#include "sbr/doc/Schedules.h"

namespace sbr::draw {
namespace {
constexpr double kStile = 130.0;      // a door's panel from its leaf's edges: a sign's sizes, no product's
constexpr double kGripHigh = 950.0;   // the grip's middle over the door's foot
constexpr double kGripIn = 65.0;      // from the free edge
Item segment(double x0, double z0, double x1, double z1) {
  Item i;
  i.kind = Item::Kind::Line;
  i.pen = Pen::Visible;
  i.width = kFrontLine;
  i.points = {gp_Pnt2d(x0, z0), gp_Pnt2d(x1, z1)};
  return i;
}
void box(std::vector<Item>& out, double x0, double z0, double x1, double z1) {
  out.push_back(segment(x0, z0, x1, z0)), out.push_back(segment(x1, z0, x1, z1));
  out.push_back(segment(x1, z1, x0, z1)), out.push_back(segment(x0, z1, x0, z0));
}
// A hung door's panels and grip: on the leaves as its sash has them, as seen from the side the opening was cut from.
void doorLook(const doc::Document& document, const doc::OpeningRow& row, std::vector<Item>& out) {
  const double w = row.width, h = row.height;
  const auto leaf = [&](double x0, double x1, double z0, double z1, bool hingeLeft, bool panels, bool grip, bool bar) {
    if (x1 - x0 < 200.0 || z1 - z0 < 800.0) return;
    if (panels) {
      const double a = x0 + kStile, b = x1 - kStile;
      if (b - a > 100.0) {
        box(out, a, z0 + kStile, b, z1 - kStile);
        for (int k = 1; k < 3; ++k) out.push_back(segment(a + (b - a) * k / 3, z0 + kStile, a + (b - a) * k / 3, z1 - kStile));
      }
    }
    if (!grip) return;
    const double free = hingeLeft ? x1 - kGripIn : x0 + kGripIn, z = z0 + kGripHigh, in = hingeLeft ? -1.0 : 1.0;
    if (bar) box(out, free - 15.0, z - 300.0, free + 15.0, z + 300.0);
    else box(out, std::min(free, free + in * 110.0), z - 12.0, std::max(free, free + in * 110.0), z + 12.0);
  };
  if (const SashAsked asked = openingSash(document, row.host, row.openingId)) {
    const doc::SashSolidsAsk& ask = *asked.ask;
    const auto hung = doc::sashLeaves(ask.sash, ask.hingeLeft);
    const bool entrance = ask.sash.way == doc::SashWay::EntranceDoor;
    if (!entrance && ask.sash.way != doc::SashWay::GlassDoor) return;
    const auto xIn = [&](double x) { return std::clamp(x - ask.holeSide, 0.0, w); };
    const auto zIn = [&](double z) { return std::clamp(z - ask.holeFoot, 0.0, h); };
    for (const auto& q : doc::sashFront(ask, asked.fromRoom).parts) {
      if (q.leaf < 0 || static_cast<std::size_t>(q.leaf) >= hung.size()) continue;
      const auto& l = hung[static_cast<std::size_t>(q.leaf)];
      const bool left = (l.hinge == doc::SashSide::Low) == asked.fromRoom;
      leaf(xIn(q.x0), xIn(q.x1), zIn(q.z0), zIn(q.z1), left, entrance && !q.pane(), l.grip >= 0, entrance);
    }
    return;
  }
}
}  // namespace

std::vector<Item> openingFront(const doc::Document& document, const doc::OpeningRow& row, double scale, bool fromCutSide) {
  std::vector<Item> out = doc::joineryFront(document, row, scale);
  for (Item& i : out) i.width = i.width > 0 ? kFrontOutline : kFrontLine;
  if (row.kind == "door" && !row.shape().raked()) doorLook(document, row, out);
  // (a word wider than its pane is left to the 建具表)
  out.erase(std::remove_if(out.begin(), out.end(), [&](const Item& i) {
              return i.kind == Item::Kind::Text && (row.width < 2.0 * i.height * scale || row.height < 1.4 * i.height * scale);
            }),
            out.end());
  if (!fromCutSide)
    for (Item& i : out)
      for (gp_Pnt2d& p : i.points) p.SetX(row.width - p.X());
  return out;
}
}  // namespace sbr::draw
