#include "../surface.h"
#include <fstream>
#include <iostream>
using namespace minamo;
// Compare every texel to actual RD output. GPU writes interleaved Dx, Dy, Dz,
// Dxz.
int main(int argc, char **argv) {
  if (argc != 2)
    return 1;
  std::ifstream input(argv[1], std::ios::binary);
  if (!input)
    return 2;
  Surface sea(256, false, 1337);
  sea.timeline.add(0, Weather{});
  for (double t : {0., 1.5, 120.}) {
    sea.update(t);
    for (int i = 0; i < 3; i++) {
      double worst = 0, rms = 0;
      for (const auto &c : sea.grids[i].data) {
        float v[4];
        input.read((char *)v, sizeof(v));
        if (!input)
          return 3;
        int j = 0;
        for (double d : {c.disp.x, c.disp.y, c.disp.z}) {
          double e = std::abs(d - v[j++]);
          if (!std::isfinite(e))
            return 4;
          worst = std::max(worst, e);
          rms += e * e;
        }
      }
      std::cout << "t=" << t << " band=" << i << " max=" << worst
                << " rms=" << sqrt(rms / 196608) << " m" << std::endl;
      if (worst > .0005)
        return 5;
    }
  }
  return 0;
}
