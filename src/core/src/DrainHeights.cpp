// Lane drawfix3: see DrainHeights.h.
#include "DrainHeights.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <optional>

#include "DrawingInternal.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/SiteDrainage.h"

namespace sbr::doc {
namespace {
constexpr double kPlan = 1.0;    // mm in plan: less is a riser
constexpr double kShort = 500.0;  // a leg shorter than this may be a bend drawn level

double inPlan(const gp_Pnt& a, const gp_Pnt& b) { return std::hypot(b.X() - a.X(), b.Y() - a.Y()); }

// The 管底 of 「basin:3」, world z.
std::optional<double> invertOf(const Document& document, const std::string& key) {
  const std::string mark = "basin:";
  if (key.rfind(mark, 0) != 0) return std::nullopt;
  const int number = std::atoi(key.c_str() + mark.size());
  const auto inverts = drainageInverts(siteDrainageOf(document));
  if (number < 1 || number > static_cast<int>(inverts.size()) || !inverts[static_cast<std::size_t>(number - 1)]) return std::nullopt;
  return draw::detail::levelDatumZ(document) + inverts[static_cast<std::size_t>(number - 1)]->mm;
}
}  // namespace

DrainHeights drainHeights(const Document& document, const PipeRun& run) {
  DrainHeights out;
  out.points = run.points;
  if (run.system != "drain") return out;
  bool level = false;
  for (std::size_t k = 1; k < run.points.size(); ++k) {
    const double length = inPlan(run.points[k - 1], run.points[k]);
    if (length > kShort && std::abs(run.points[k].Z() - run.points[k - 1].Z()) < length / 1000.0) level = true;
  }
  if (!level) return out;

  std::vector<std::string> wanting;
  const auto slope = drainageSlope(run.slope);
  if (!slope || *slope <= 0) wanting.push_back("勾配");
  const bool isTo = run.to.rfind("basin:", 0) == 0;
  const auto invert = invertOf(document, isTo ? run.to : run.from);
  if (!invert) wanting.push_back(isTo || run.from.rfind("basin:", 0) == 0 ? "ますの管底" : "つなぐ先の管底");
  const auto size = pipeDiameterOf(run.size);
  if (!size) wanting.push_back("管の径");
  // From the ます up the pipe. A riser on the way is as high as someone decides: the pipe behind it is not known.
  std::vector<gp_Pnt> up = run.points;
  if (isTo) std::reverse(up.begin(), up.end());
  std::size_t last = 0;  // the last point the level part comes to
  for (std::size_t k = 1; k < up.size(); ++k)
    if (inPlan(up[k - 1], up[k]) > kPlan) last = k;
  bool riser = false;
  for (std::size_t k = 1; k <= last; ++k) riser = riser || (inPlan(up[k - 1], up[k]) <= kPlan && up[k - 1].Distance(up[k]) > kPlan);
  if (riser) wanting.push_back("途中の立て管の高さ");
  if (!wanting.empty()) {
    for (const std::string& w : wanting) out.open += (out.open.empty() ? "" : "・") + w;
    return out;
  }
  double z = *invert + *size / 2;
  up[0].SetZ(z);
  for (std::size_t k = 1; k <= last; ++k) z += *slope * inPlan(up[k - 1], up[k]), up[k].SetZ(z);
  if (isTo) std::reverse(up.begin(), up.end());
  out.points = std::move(up), out.worked = true;
  return out;
}
}  // namespace sbr::doc
