#pragma once
// Port of kanaworksai-hue/minamo 8006c21, src/ocean/{spectrum,ocean}.js.
// See LICENSE.minamo. SI units, world XZ, angles in radians.
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <future>
#include <vector>
namespace minamo {
constexpr double tau = 6.283185307179586, gravity = 9.81;
using C = std::complex<float>;
struct Swell {
  double height = .22, length = 55, direction = tau / 3;
};
struct Weather {
  double wind = 5, fetch = 20000, direction = 100 * tau / 360;
  std::vector<Swell> swells = {{}};
};
struct Band {
  double length, lo, hi;
};
inline std::vector<Band> bands(bool extended = false) {
  std::vector<Band> b = {{250, 0, tau * 6 / 37},
                         {37, tau * 6 / 37, tau * 6 / 7.3},
                         {7.3, tau * 6 / 7.3, 1e9}};
  if (extended) {
    b[0].lo = tau * 4 / 250;
    b.push_back({1861, 0, b[0].lo});
  }
  return b;
}
struct Noise {
  uint32_t a;
  double uniform() {
    uint32_t t = (a += 0x6d2b79f5u);
    t = (t ^ (t >> 15)) * (t | 1u);
    t ^= t + (t ^ (t >> 7)) * (t | 61u);
    return (t ^ (t >> 14)) / 4294967296.;
  }
  C gaussian() {
    double r = sqrt(-2 * log(std::max(1e-7, uniform()))), p = tau * uniform();
    return C(float(r * cos(p)), float(r * sin(p)));
  }
};
inline double shape(double w, double peak, double gamma) {
  double d = (w - peak) / ((w <= peak ? .07 : .09) * peak);
  return exp(-1.25 * pow(peak / w, 4)) * pow(gamma, exp(-.5 * d * d)) /
         pow(w, 5);
}
struct Spectrum {
  struct Peak {
    double omega, scale, angle;
  };
  std::vector<Peak> swells;
  double peak = 1, wind_scale = 0, angle;
  explicit Spectrum(const Weather &w) : angle(w.direction) {
    if (w.wind > 0 && w.fetch > 0) {
      peak = 22 * pow(gravity * gravity / (w.wind * w.fetch), 1. / 3);
      wind_scale = .076 * pow(w.wind * w.wind / (w.fetch * gravity), .22) *
                   gravity * gravity;
    }
    for (auto s : w.swells)
      if (s.height > 0 && s.length > 0) {
        double p = sqrt(tau * gravity / s.length), m = 0;
        for (double f = .05; f < 12; f += .002)
          m += shape(f, p, 6) * .002;
        if (m > 0)
          swells.push_back({p, s.height * s.height / (16 * m), s.direction});
      }
  }
  double energy(double k, double theta) const {
    double w = sqrt(gravity * k), q = w / peak;
    double b = q < .95   ? 2.61 * pow(q, 1.3)
               : q < 1.6 ? 2.28 * pow(q, -1.3)
                         : pow(10, -.4 + .8393 * exp(-.567 * log(q * q)));
    b = std::max(b, .1);
    double d = 1 / cosh(b * std::remainder(theta - angle, tau));
    double s =
        wind_scale * shape(w, peak, 3.3) * b * d * d / (2 * tanh(b * tau * .5));
    for (auto p : swells)
      s += p.scale * shape(w, p.omega, 6) * sqrt(48 / tau) * .5 *
           (1 + 1. / 192) * pow(std::abs(cos(.5 * (theta - p.angle))), 48);
    return s * exp(-k * k * .004 * .004) * gravity / (2 * w * k);
  }
};
struct Mode {
  C a, b;
};
inline std::vector<Mode> build(const Weather &w, int n,
                               const std::vector<Band> &bs,
                               uint32_t seed = 1337) {
  Spectrum s(w);
  Noise rng{seed};
  std::vector<Mode> result(bs.size() * n * n);
  int offset = 0;
  for (auto band : bs) {
    double dk = tau / band.length;
    for (int z = 0; z < n; z++)
      for (int x = 0; x < n; x++) {
        C xi = rng.gaussian();
        double u = (x - n / 2) * dk, v = (z - n / 2) * dk, k = hypot(u, v);
        if (k == 0 || k < band.lo || k >= band.hi)
          continue;
        float amp = float(sqrt(2 * s.energy(k, atan2(v, u)) * dk * dk));
        C h = xi * float(amp / sqrt(2.));
        result[offset + z * n + x].a = h;
        result[offset + ((n - z) % n) * n + (n - x) % n].b = conj(h);
      }
    offset += n * n;
  }
  return result;
}
// Replay uses the same phases at every weather key. Interpolate energy,
// retaining the old directional spectrum as wind turns.
struct Key {
  double time;
  std::vector<Mode> modes;
};
struct Frame {
  const Mode *a, *b;
  float mix;
};
struct Timeline {
  int n;
  std::vector<Band> bs;
  uint32_t seed;
  std::vector<Key> keys;
  Timeline(int size = 256, bool large = false, uint32_t id = 1337)
      : n(size), bs(bands(large)), seed(id) {}
  bool add(double t, const Weather &w) {
    if (!std::isfinite(t) || (!keys.empty() && t <= keys.back().time))
      return false;
    keys.push_back({t, build(w, n, bs, seed)});
    return true;
  }
  Frame at(double t) const {
    auto it =
        std::upper_bound(keys.begin(), keys.end(), t,
                         [](double v, const Key &k) { return v < k.time; });
    if (it == keys.begin() || it == keys.end()) {
      auto p = (it == keys.begin() ? keys.front() : keys.back()).modes.data();
      return {p, p, 0};
    }
    auto &a = *(it - 1);
    float f = float((t - a.time) / (it->time - a.time));
    return {a.modes.data(), it->modes.data(), f * f * (3 - 2 * f)};
  }
};
inline C blend(C a, C b, float f) {
  if (f == 0)
    return a;
  C p = norm(a) > norm(b) ? a : b;
  float m = norm(p);
  return m > 0 ? p * std::sqrt(((1 - f) * norm(a) + f * norm(b)) / m) : C();
}
struct V {
  double x = 0, y = 0, z = 0;
  V operator+(V a) const { return {x + a.x, y + a.y, z + a.z}; }
  V operator-(V a) const { return {x - a.x, y - a.y, z - a.z}; }
  V operator*(double s) const { return {x * s, y * s, z * s}; }
};
struct Cell {
  V disp, velocity;
  Cell operator+(Cell c) const {
    return {disp + c.disp, velocity + c.velocity};
  }
  Cell operator*(double a) const { return {disp * a, velocity * a}; }
};
struct Sample {
  Cell surface;
  V normal;
  double error;
};
struct Grid {
  int n;
  double length;
  std::vector<Cell> data;
  Grid(int size, double l) : n(size), length(l), data(size * size) {}
  Cell sample(double x, double z, bool cubic) const {
    auto axis = [&](double a, int &i) {
      double u = std::remainder(a, length) * n / length - .5;
      i = int(floor(u));
      double f = u - i, g = 1 - f;
      if (!cubic)
        return std::array<double, 4>{g, f, 0, 0};
      --i;
      return std::array<double, 4>{
          g * g * g / 6, (4 - 6 * f * f + 3 * f * f * f) / 6,
          (4 - 6 * g * g + 3 * g * g * g) / 6, f * f * f / 6};
    };
    int ix, iz;
    auto wx = axis(x, ix), wz = axis(z, iz);
    Cell c{};
    int count = cubic ? 4 : 2;
    for (int j = 0; j < count; j++)
      for (int i = 0; i < count; i++)
        c = c + data[((iz + j) & (n - 1)) * n + ((ix + i) & (n - 1))] *
                    (wx[i] * wz[j]);
    return c;
  }
};
struct FFT {
  int n;
  std::vector<int> reverse;
  std::vector<C> roots;
  explicit FFT(int size) : n(size), reverse(n), roots(n) {
    for (int i = 0; i < n; i++) {
      reverse[i] = (reverse[i / 2] >> 1) | ((i & 1) * n / 2);
      roots[i] = std::polar(1.f, float(tau * i / n));
    }
  }
  void line(C *a, int step) const {
    for (int i = 0; i < n; i++)
      if (i < reverse[i])
        std::swap(a[i * step], a[reverse[i] * step]);
    for (int h = 1; h < n; h *= 2)
      for (int j = 0; j < n; j += 2 * h)
        for (int i = 0; i < h; i++) {
          C &u = a[(j + i) * step], &v = a[(j + i + h) * step];
          C d = roots[i * n / (2 * h)] * v;
          v = u - d;
          u += d;
        }
  }
  void evaluate(Grid &g, Frame frame, int c, double t, float chop) const {
    std::vector<C> f(4 * n * n);
    C I(0, 1);
    for (int z = 0; z < n; z++)
      for (int x = 0; x < n; x++) {
        int i = z * n + x, j = c * n * n + i;
        double u = (x - n / 2) * tau / g.length,
               v = (z - n / 2) * tau / g.length, k = hypot(u, v);
        if (k == 0)
          continue;
        float w = float(sqrt(gravity * k));
        C e = std::polar(1.f, float(std::remainder(w * t, tau)));
        Mode a = frame.a[j], b = frame.b[j];
        C p = blend(a.a, b.a, frame.mix) * e,
          q = blend(a.b, b.b, frame.mix) * conj(e);
        C h = p + q, vel = I * w * (p - q),
          xz = chop * C(float(v / k), float(-u / k));
        f[i] = xz * h;
        // Keep the exact Minamo packing at Nyquist. A mixed partial is
        // not Hermitian along the wrap axes, so sharing this channel
        // with vertical velocity changes the finest displacement.
        f[i + n * n] = h - I * float(u * v / k) * h;
        f[i + 3 * n * n] = vel;
        f[i + 2 * n * n] = xz * vel;
      }
    for (int j = 0; j < 4; j++) {
      C *a = f.data() + j * n * n;
      for (int i = 0; i < n; i++)
        line(a + i * n, 1);
      for (int i = 0; i < n; i++)
        line(a + i, n);
    }
    for (int i = 0; i < n * n; i++) {
      float sign = ((i + i / n) & 1) ? -1.f : 1.f;
      C a = f[i] * sign, b = f[i + n * n] * sign, d = f[i + 2 * n * n] * sign;
      g.data[i] = {{a.real(), b.real(), a.imag()},
                   {d.real(), f[i + 3 * n * n].real() * sign, d.imag()}};
    }
  }
};
} // namespace minamo
