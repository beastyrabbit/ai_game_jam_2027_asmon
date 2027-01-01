// Orthographic two-sided colour and coverage bake. Coordinates in pixel space.
#include <math.h>
#include <stdint.h>
#include <string.h>

typedef struct {
  float x, y, z, u, v;
} Vertex;
void draw(int n, int count, const Vertex *points, const int *indices, int w,
          int h, const uint8_t *tex, uint8_t *rgba, float *depth) {
  for (int f = 0; f < count; f++, indices += 3) {
    Vertex a = points[indices[0]], b = points[indices[1]],
           c = points[indices[2]];
    float bx = b.x - a.x, by = b.y - a.y, cx = c.x - a.x, cy = c.y - a.y;
    float det = bx * cy - cx * by;
    if (fabsf(det) < 1.e-7f)
      continue;
    int left = fmaxf(0, fminf(a.x, fminf(b.x, c.x))),
        right = fminf(n - 1, fmaxf(a.x, fmaxf(b.x, c.x)));
    int top = fmaxf(0, fminf(a.y, fminf(b.y, c.y))),
        bottom = fminf(n - 1, fmaxf(a.y, fmaxf(b.y, c.y)));
    for (int y = top; y <= bottom; y++)
      for (int x = left; x <= right; x++) {
        float dx = x + 0.5f - a.x, dy = y + 0.5f - a.y;
        float j = (dx * cy - dy * cx) / det, k = (dy * bx - dx * by) / det,
              i = 1 - j - k;
        if (i < 0 || j < 0 || k < 0)
          continue;
        float z = i * a.z + j * b.z + k * c.z;
        int pixel = y * n + x;
        if (z <= depth[pixel])
          continue;
        float u = i * a.u + j * b.u + k * c.u, v = i * a.v + j * b.v + k * c.v;
        int tx = ((int)floorf(u * w) % w + w) % w,
            ty = h - 1 - ((int)floorf(v * h) % h + h) % h;
        const uint8_t *sample = tex + 4 * (ty * w + tx);
        if (sample[3] < 128)
          continue;
        memcpy(rgba + 4 * pixel, sample, 4);
        rgba[4 * pixel + 3] = 255;
        depth[pixel] = z;
      }
  }
}
