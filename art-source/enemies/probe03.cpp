// Offline geometry probes for the runner. Coordinates and ray lengths in cm.
#include <algorithm>
#include <cmath>
#include <cstring>
#include <embree4/rtcore.h>

struct V {
  float x, y, z;
  V operator+(V b) const { return {x + b.x, y + b.y, z + b.z}; }
  V operator*(float f) const { return {x * f, y * f, z * f}; }
  V cross(V b) const {
    return {y * b.z - z * b.y, z * b.x - x * b.z, x * b.y - y * b.x};
  }
  V unit() const {
    return *this * (1.f / std::sqrt(std::max(1.e-12f, x * x + y * y + z * z)));
  }
};
static RTCRay ray(V p, V d, float length) {
  RTCRay r{};
  r.org_x = p.x;
  r.org_y = p.y;
  r.org_z = p.z;
  r.dir_x = d.x;
  r.dir_y = d.y;
  r.dir_z = d.z;
  r.tnear = .012f;
  r.tfar = length;
  r.mask = ~0u;
  return r;
}
extern "C" int probe_at(int vertices, int count, V *p, V *n, int tris,
                        unsigned *indices, float *results) {
  RTCDevice dev = rtcNewDevice("threads=5");
  RTCScene scene = rtcNewScene(dev);
  RTCGeometry geom = rtcNewGeometry(dev, RTC_GEOMETRY_TYPE_TRIANGLE);
  auto v = rtcSetNewGeometryBuffer(geom, RTC_BUFFER_TYPE_VERTEX, 0,
                                   RTC_FORMAT_FLOAT3, 12, vertices);
  auto f = rtcSetNewGeometryBuffer(geom, RTC_BUFFER_TYPE_INDEX, 0,
                                   RTC_FORMAT_UINT3, 12, tris);
  std::memcpy(v, p, vertices * 12);
  std::memcpy(f, indices, tris * 12);
  rtcCommitGeometry(geom);
  rtcAttachGeometry(scene, geom);
  rtcReleaseGeometry(geom);
  rtcCommitScene(scene);
#pragma omp parallel for schedule(dynamic, 512) num_threads(5)
  for (int i = 0; i < count; i++) {
    V normal = n[i],
      a = normal.cross(std::abs(normal.z) < .88f ? V{0, 0, 1} : V{0, 1, 0})
              .unit(),
      b = normal.cross(a);
    float visible = 0, thickness = 0;
    float phase = (unsigned(i) * 2654435761u >> 16) * .000095874f;
    for (int j = 0; j < 24; j++) {
      float z = (j + .5f) / 24.f, t = phase + j * 2.39996323f;
      V tangent = a * std::cos(t) + b * std::sin(t);
      RTCRay r =
          ray(p[i], normal * std::sqrt(z) + tangent * std::sqrt(1 - z), 18.f);
      rtcOccluded1(scene, &r);
      visible += (r.tfar > 0);
      if (j < 5) {
        RTCRayHit hit{};
        hit.ray =
            ray(p[i], (normal * (-1) + tangent * (j * .09f)).unit(), 16.f);
        hit.hit.geomID = RTC_INVALID_GEOMETRY_ID;
        rtcIntersect1(scene, &hit);
        thickness += hit.ray.tfar;
      }
    }
    results[2 * i] = visible / 24;
    results[2 * i + 1] = thickness / 80;
  }
  int error = rtcGetDeviceError(dev);
  rtcReleaseScene(scene);
  rtcReleaseDevice(dev);
  return error;
}

// The older atlases sample one ray bundle per mesh vertex.
extern "C" int probe(int count, V *p, V *n, int tris, unsigned *indices,
                     float *results) {
  return probe_at(count, count, p, n, tris, indices, results);
}
