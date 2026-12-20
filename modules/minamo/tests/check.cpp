#include "../sea.h"
#include <cassert>
#include <fstream>
#include <iostream>
using namespace minamo;
int main(int argc, char **argv) {
  Timeline sea;
  sea.add(0, Weather{});
  auto &m = sea.keys[0].modes;
  assert(argc == 2);
  std::ifstream file(argv[1], std::ios::binary);
  double diff = 0, energy = 0;
  float worst = 0;
  for (auto mode : m)
    for (C h : {mode.a, mode.b})
      for (float value : {h.real(), h.imag()}) {
        float ref = 0;
        file.read(reinterpret_cast<char *>(&ref), 4);
        assert(file);
        diff += pow(ref - value, 2);
        energy += ref * ref;
        worst = std::max(worst, std::abs(ref - value));
      }
  std::cout << m.size() * 4 << " components, relative L2 "
            << sqrt(diff / energy) << " max " << worst << std::endl;
  assert(diff < energy * 1e-12);
  FFT fft(256);
  Grid g(256, 250);
  fft.evaluate(g, sea.at(0), 0, 0, .75);
  for (int i : {0, 3, 511, 2048, 43999}) {
    double expected = 0;
    for (int j = 0; j < 65536; j++) {
      double p = tau *
                 ((j % 256 - 128) * (i % 256) + (j / 256 - 128) * (i / 256)) /
                 256;
      C h = m[j].a + m[j].b;
      expected += h.real() * cos(p) - h.imag() * sin(p);
    }
    std::cout << i << " " << expected << " " << g.data[i].disp.y << std::endl;
    assert(std::abs(expected - g.data[i].disp.y) < 1e-5);
  }
}
