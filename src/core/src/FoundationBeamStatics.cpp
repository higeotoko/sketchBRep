// Lane fbeam1 (docs/lanes/structurecalc.md): the stresses, the sections, the beams and the plate alone, no model. See FoundationBeam.h.
#include <algorithm>
#include <cmath>

#include "sbr/doc/FoundationBeam.h"

namespace sbr::doc {
namespace {
constexpr double kPi = 3.14159265358979323846;
}

// ---- The law's figures, read on 2026-12-24 ----
std::optional<RebarStress> rebarStress(const std::string& grade, bool deformed, double diameterMm) {
  struct Row {
    const char* grade;
    bool deformed;
    double f;
  };
  static constexpr Row rows[] = {{"SR235", false, 235}, {"SRR235", false, 235}, {"SR295", false, 295}, {"SDR235", true, 235},
                                 {"SD295A", true, 295}, {"SD295B", true, 295},  {"SD295", true, 295},  {"SD345", true, 345},  {"SD390", true, 390}};
  std::string name;
  for (const char c : grade)
    if (c != ' ' && c != '-') name += c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
  for (const Row& r : rows)
    if (name == r.grade && deformed == r.deformed) {
      const double base = r.f / 1.5, most = !deformed ? 155 : diameterMm <= 28 ? 215 : 195;
      return RebarStress{r.grade, r.f, std::min(base, most), r.f, std::min(base, 195.0), std::min(r.f, deformed ? 390.0 : 295.0)};
    }
  return std::nullopt;
}
double concreteShearStress(double f, bool shortTerm) { return (f <= 21 ? f / 30 : 0.49 + f / 100) * (shortTerm ? 2 : 1); }
std::optional<double> barAreaMm2(bool deformed, double name) {
  if (!deformed) return name > 0 ? std::optional<double>(kPi * name * name / 4) : std::nullopt;
  static constexpr double sizes[][2] = {{6, 6.35},  {8, 7.94},  {10, 9.53}, {13, 12.7}, {16, 15.9}, {19, 19.1}, {22, 22.2},
                                        {25, 25.4}, {29, 28.6}, {32, 31.8}, {35, 34.9}, {38, 38.1}, {41, 41.3}, {51, 50.8}};
  for (const auto& s : sizes)
    if (std::abs(s[0] - name) < 1e-9) return kPi * s[1] * s[1] / 4;
  return std::nullopt;
}

// ---- A section ----
double bendingCapacityKnm(double widthMm, double depthMm, const TensionSide& bars, double ftNmm2, std::optional<double> young, double fcNmm2) {
  const double d = depthMm - bars.faceMm;
  if (d <= 0 || bars.areaMm2 <= 0) return 0;
  double m = bars.areaMm2 * ftNmm2 * d * 7 / 8;
  if (young) {  // b x²/2 = n at (d − x); the pressed edge at fc
    const double k = *young * bars.areaMm2 / widthMm, x = -k + std::sqrt(k * k + 2 * k * d);
    m = std::min(m, widthMm * x * fcNmm2 / 2 * (d - x / 3));
  }
  return m / 1e6;
}
double shearSpanFactor(double mKnm, double qKn, double effectiveMm) {
  if (qKn <= 1e-12 || effectiveMm <= 0) return 1;
  return std::clamp(4 / (std::abs(mKnm) / (qKn * effectiveMm / 1000) + 1), 1.0, 2.0);
}
double shearCapacityKn(double widthMm, double jMm, double alpha, double fs, double wft, double pw, bool shortTerm) {
  if (jMm <= 0) return 0;
  const double ratio = std::clamp(pw, 0.002, shortTerm ? 0.012 : 0.006);
  return widthMm * jMm * (alpha * fs + 0.5 * wft * (ratio - 0.002)) / 1000;
}

// ---- A beam ----
SpanForces spanForces(double lengthM, const std::vector<double>& q) {
  SpanForces s;
  const std::size_t n = q.size();
  if (n == 0 || lengthM <= 0) return s;
  const double step = lengthM / static_cast<double>(n), l = lengthM;
  // Each step's load as one at its middle, and the little the even load over the step adds to it.
  for (std::size_t i = 0; i < n; ++i) {
    const double p = q[i] * step, x = (static_cast<double>(i) + 0.5) * step, own = step * step / 12;
    s.load += p, s.start += p * (l - x) / l, s.end += p * x / l;
    // ∫ x (l − x)² and ∫ x² (l − x) over the step: the middle's value + the second derivative x step²/24
    s.fixedStart += p * (x * (l - x) * (l - x) + (3 * x - 2 * l) * own) / (l * l);
    s.fixedEnd += p * (x * x * (l - x) + (l - 3 * x) * own) / (l * l);
  }
  double v = s.start, m = 0;
  s.shear.push_back(v), s.moment.push_back(m);
  for (std::size_t i = 0; i < n; ++i) {
    m += v * step - q[i] * step * step / 2, v -= q[i] * step;
    s.shear.push_back(v), s.moment.push_back(m);
    s.middle = std::max(s.middle, m);
  }
  return s;
}
double FeetForces::shearAfter(double x) const {
  double v = startReaction;
  for (const auto& p : loads)
    if (p.at <= x + 1e-9) v += p.kn;
  return v;
}
double FeetForces::momentAt(double x) const {
  double m = startReaction * x;
  for (const auto& p : loads)
    if (p.at < x) m += p.kn * (x - p.at);
  return m;
}
FeetForces feetForces(double lengthM, std::vector<FootLoad> loads) {
  FeetForces f;
  f.lengthM = lengthM;
  for (const auto& p : loads) f.startReaction -= p.kn * (lengthM - p.at) / lengthM, f.endReaction -= p.kn * p.at / lengthM;
  f.loads = std::move(loads);
  return f;
}

// ---- A plate ----
namespace {
// ∇⁴ w = 1 on Lx = 1, n x n steps; w = 0 on the edges, the point past an edge the same (fixed) or its opposite (pinned).
PlateMoments plateOnMesh(double ly, const std::array<bool, 4>& fixed, double nu, int n) {
  const int m = n - 1, size = m * m, band = 2 * m;
  const double hx = 1.0 / n, hy = ly / n, x4 = 1 / (hx * hx * hx * hx), y4 = 1 / (hy * hy * hy * hy), xy = 2 / (hx * hx * hy * hy);
  std::vector<double> a(static_cast<std::size_t>(size) * (band + 1), 0.0), w(static_cast<std::size_t>(size), 1.0);
  const auto at = [&](int row, int column) -> double& { return a[static_cast<std::size_t>(row) * (band + 1) + static_cast<std::size_t>(column - row + band)]; };
  for (int j = 0; j < m; ++j)
    for (int i = 0; i < m; ++i) {
      const int row = i + j * m;
      const auto put = [&](int di, int dj, double v) {  // the lower half only
        const int p = i + di, r = j + dj;
        if (p >= 0 && p < m && r >= 0 && r < m && p + r * m <= row) at(row, p + r * m) += v;
      };
      double own = 6 * x4 + 6 * y4 + 4 * xy;
      if (i == 0) own += fixed[0] ? x4 : -x4;
      if (i == m - 1) own += fixed[1] ? x4 : -x4;
      if (j == 0) own += fixed[2] ? y4 : -y4;
      if (j == m - 1) own += fixed[3] ? y4 : -y4;
      put(0, 0, own);
      for (const int s : {-1, 1}) {
        put(s, 0, -4 * x4 - 2 * xy), put(0, s, -4 * y4 - 2 * xy), put(2 * s, 0, x4), put(0, 2 * s, y4);
        for (const int t : {-1, 1}) put(s, t, xy);
      }
    }
  for (int r = 0; r < size; ++r) {  // Cholesky in the band
    for (int c = std::max(0, r - band); c <= r; ++c) {
      double v = at(r, c);
      for (int k = std::max({0, r - band, c - band}); k < c; ++k) v -= at(r, k) * at(c, k);
      at(r, c) = r == c ? std::sqrt(v) : v / at(c, c);
    }
    for (int k = std::max(0, r - band); k < r; ++k) w[static_cast<std::size_t>(r)] -= at(r, k) * w[static_cast<std::size_t>(k)];
    w[static_cast<std::size_t>(r)] /= at(r, r);
  }
  for (int r = size - 1; r >= 0; --r) {
    for (int k = r + 1; k <= std::min(size - 1, r + band); ++k) w[static_cast<std::size_t>(r)] -= at(k, r) * w[static_cast<std::size_t>(k)];
    w[static_cast<std::size_t>(r)] /= at(r, r);
  }
  const auto value = [&](int i, int j) { return i < 0 || i >= m || j < 0 || j >= m ? 0.0 : w[static_cast<std::size_t>(i + j * m)]; };
  PlateMoments out;
  for (int j = 0; j < m; ++j)
    for (int i = 0; i < m; ++i) {
      const double cx = (2 * value(i, j) - value(i - 1, j) - value(i + 1, j)) / (hx * hx), cy = (2 * value(i, j) - value(i, j - 1) - value(i, j + 1)) / (hy * hy);
      out.xMiddle = std::max(out.xMiddle, cx + nu * cy), out.yMiddle = std::max(out.yMiddle, cy + nu * cx);
    }
  for (int k = 0; k < m; ++k) {
    if (fixed[0]) out.xStart = std::max(out.xStart, 2 * value(0, k) / (hx * hx));
    if (fixed[1]) out.xEnd = std::max(out.xEnd, 2 * value(m - 1, k) / (hx * hx));
    if (fixed[2]) out.yStart = std::max(out.yStart, 2 * value(k, 0) / (hy * hy));
    if (fixed[3]) out.yEnd = std::max(out.yEnd, 2 * value(k, m - 1) / (hy * hy));
  }
  return out;
}
}  // namespace
PlateMoments plateMoments(double lyOverLx, const std::array<bool, 4>& fixed, double poisson) {
  const PlateMoments a = plateOnMesh(lyOverLx, fixed, poisson, 16), b = plateOnMesh(lyOverLx, fixed, poisson, 32);
  const auto better = [](double coarse, double fine) { return fine + (fine - coarse) / 3; };
  return {better(a.xStart, b.xStart), better(a.xEnd, b.xEnd), better(a.yStart, b.yStart), better(a.yEnd, b.yEnd), better(a.xMiddle, b.xMiddle), better(a.yMiddle, b.yMiddle)};
}

}  // namespace sbr::doc
