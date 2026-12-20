#pragma once
#include "sea.h"
namespace minamo {
// Linear dispersive packets. Events have stable timestamps and never depend on
// render cadence.
struct Packet {
  double x, z, start, radius, amplitude, wavelength, speed, lifetime;
  double height(double px, double pz, double t) const {
    double age = t - start;
    if (age < 0)
      return 0;
    double d = hypot(px - x, pz - z), q = (d - speed * age) / radius;
    return amplitude * sin(std::min(age * 8., 1.) * tau * .25) *
           exp(-q * q - age / lifetime) *
           cos(tau * (d - speed * age * 2) / wavelength) / sqrt(1 + d / radius);
  }
};
// Local wind sea envelope, travelling with a storm. Waves trail the gust.
// The past forcing is sampled analytically so seeks never need a warm-up.
struct Squall {
  double x = 0, z = 0, vx = 0, vz = 0, radius = 1, energy = 0, dir = 0,
         rain = 0;
  double envelope(double a, double b, double t) const {
    double dx = (a - x - vx * t) / radius, dz = (b - z - vz * t) / radius;
    return exp(-(dx * dx + dz * dz) * 2.);
  }
  double height(double a, double b, double t) const {
    if (energy <= 0)
      return 0;
    double trail = .45 * envelope(a, b, t) + .35 * envelope(a, b, t - 10) +
                   .2 * envelope(a, b, t - 32);
    double h = 0;
    for (int i = 0; i < 5; i++) {
      double theta = dir + .36 * sin(17. * i), k = .49 + .39 * i;
      h += cos(k * (a * cos(theta) + b * sin(theta)) - sqrt(gravity * k) * t +
               13. * i) /
           (1. + i);
    }
    return energy * h * trail;
  }
};
struct Surface {
  Squall squall;
  V current{};
  double density = 1025;
  Timeline timeline;
  FFT fft;
  std::vector<Grid> grids;
  std::vector<Packet> packets;
  double cached = -1e100;
  float chop = .75f;
  Surface(int n, bool large, uint32_t seed) : timeline(n, large, seed), fft(n) {
    for (auto b : timeline.bs)
      grids.emplace_back(n, b.length);
  }
  void update(double t) {
    if (cached == t)
      return;
    Frame f = timeline.at(t);
    std::vector<std::future<void>> jobs;
    for (int j = 1; j < int(grids.size()); ++j)
      jobs.emplace_back(std::async(std::launch::async, [this, j, f, t]() {
        fft.evaluate(grids[j], f, j, t, chop);
      }));
    fft.evaluate(grids[0], f, 0, t, chop);
    for (auto &job : jobs)
      job.get();
    cached = t;
  }
  double disturbance(double x, double z, double t) const {
    double h = squall.height(x, z, t);
    for (auto &p : packets)
      h += p.height(x - current.x * (t - p.start),
                    z - current.z * (t - p.start), t);
    return h;
  }
  Cell at(double x, double z) const {
    Cell val{};
    for (int j = 0; j < int(grids.size()); ++j)
      val = val + grids[j].sample(x - current.x * cached,
                                  z - current.z * cached, j == 2);
    return val;
  }
  Sample query(double x, double z) const {
    double u = x, v = z;
    // Match the reference six steps first. Steep waves may need
    // additional refinement. Keep the best iterate if a fold oscillates.
    double best = 1.e100, bu = u, bv = v;
    for (int i = 0; i < 16; i++) {
      V d = at(u, v).disp;
      double residual = hypot((x - u) - d.x, (z - v) - d.z);
      if (residual < best) {
        best = residual;
        bu = u;
        bv = v;
      }
      if (i >= 5 && residual < 1.e-6)
        break;
      u += ((x - u) - d.x) * .85;
      v += ((z - v) - d.z) * .85;
    }
    u = bu;
    v = bv;
    Cell c = at(u, v);
    double err = hypot((x - u) - c.disp.x, (z - v) - c.disp.z);
    auto point = [&](double a, double b) {
      V r = at(u + a, v + b).disp + V{a, 0, b};
      r.y += disturbance(u + r.x, v + r.z, cached);
      return r;
    };
    V a = point(.005, 0) - point(-.005, 0),
      b = point(0, .005) - point(0, -.005);
    V normal{b.y * a.z - b.z * a.y, b.z * a.x - b.x * a.z,
             b.x * a.y - b.y * a.x};
    double l =
        sqrt(normal.x * normal.x + normal.y * normal.y + normal.z * normal.z);
    c.disp.y += disturbance(x, z, cached);
    c.velocity = c.velocity + current;
    c.velocity.y += (disturbance(x + .001 * current.x, z + .001 * current.z,
                                 cached + .001) -
                     disturbance(x - .001 * current.x, z - .001 * current.z,
                                 cached - .001)) *
                    500;
    return {c, l > 1e-15 ? normal * (1. / l) : V{0, 1, 0}, err};
  }
};
} // namespace minamo
