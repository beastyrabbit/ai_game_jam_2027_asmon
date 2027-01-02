// Index the shared low-resolution parameterization at pixel centres.
#include <algorithm>
#include <cmath>

extern "C" int raster(int size, int count, const float *uv, int *index,
                      float *weights) {
  int over = 0;
  for (int face = 0; face < count; face++, uv += 6) {
    double ax = uv[0] * size, ay = uv[1] * size, bx = uv[2] * size,
           by = uv[3] * size, cx = uv[4] * size, cy = uv[5] * size;
    double d = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay);
    if (d <= 0)
      return -1;
    int x0 = std::max(0, int(std::min({ax, bx, cx}))),
        x1 = std::min(size - 1, int(std::max({ax, bx, cx})));
    int y0 = std::max(0, int(std::min({ay, by, cy}))),
        y1 = std::min(size - 1, int(std::max({ay, by, cy})));
    for (int y = y0; y <= y1; ++y)
      for (int x = x0; x <= x1; ++x) {
        const double u = x + .5 - ax, v = y + .5 - ay;
        const double p = (u * (cy - ay) - v * (cx - ax)) / d,
                     q = ((bx - ax) * v - (by - ay) * u) / d;
        double a = 1 - p - q;
        if (a < 0 || p < 0 || q < 0)
          continue;
        int k = y * size + x;
        if (index[k] != -1 && std::min({a, p, q}) > 1.e-6)
          over++;
        index[k] = face;
        weights[k * 3] = a;
        weights[k * 3 + 1] = p;
        weights[k * 3 + 2] = q;
      }
  }
  return over;
}
