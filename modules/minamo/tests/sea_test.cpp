#include "../surface.h"
#include <cassert>
#include <chrono>
#include <iostream>
using namespace minamo;
int main() {
  Surface s(256, true, 1337);
  Weather calm{0, 1, 0, {}}, storm{16, 180000, 1, {{2, 320, 2}, {.6, 55, 1}}};
  assert(s.timeline.add(0, calm));
  assert(!s.timeline.add(0, storm));
  assert(s.timeline.add(40, storm));
  assert(s.timeline.add(80, calm));
  assert(s.timeline.add(160, storm));
  s.update(0);
  assert(s.query(0, 0).surface.disp.y == 0);
  s.packets.push_back({0, 0, 0, 2, .3, 1, 1, 4});
  s.update(.5);
  assert(s.disturbance(0, 0, .5) > .1);
  s.current = {.2, 0, .13};
  s.squall = {-60, 0, 3, 0, 40, .1, 2, 1};
  assert(s.squall.envelope(0, 0, 20) == 1);
  assert(s.squall.envelope(0, 0, 120) < 1.e-5);
  auto start = std::chrono::steady_clock::now();
  double old = 0;
  for (double t : {20., 40., 65., 3600., 86400., 604800., 1e7, 40.}) {
    s.update(t);
    auto h = s.query(11, -21);
    if (t == 40) {
      if (old != 0)
        assert(h.surface.disp.y == old);
      old = h.surface.disp.y;
    }
    for (int i = 0; i < 100; i++) {
      auto p = s.query(1e8 + i * .01, -1e8);
      assert(std::isfinite(p.surface.disp.y + p.normal.y +
                           p.surface.velocity.x + p.error));
    }
    std::cout << t << " " << h.surface.disp.y << " residual " << h.error
              << std::endl;
  }
  assert(old != 0);
  std::cout << "ms/frame incl 101 queries "
            << std::chrono::duration<double, std::milli>(
                   std::chrono::steady_clock::now() - start)
                       .count() /
                   8
            << std::endl;
}
