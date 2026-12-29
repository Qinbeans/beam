#include "beam/core/culling.h"

namespace beam::culling {
namespace {

struct Plane {
  float x, y, z, w;
};

bool culling = false;
Plane planes[6];

} // namespace

bool active() { return culling; }

void begin(Matrix v, Matrix p) {
  // The rows of projection * view.
  const float a[4][4] = {{v.m0, v.m4, v.m8, v.m12},
                         {v.m1, v.m5, v.m9, v.m13},
                         {v.m2, v.m6, v.m10, v.m14},
                         {v.m3, v.m7, v.m11, v.m15}};
  const float b[4][4] = {{p.m0, p.m4, p.m8, p.m12},
                         {p.m1, p.m5, p.m9, p.m13},
                         {p.m2, p.m6, p.m10, p.m14},
                         {p.m3, p.m7, p.m11, p.m15}};
  float m[4][4] = {};
  for (int row = 0; row < 4; row++)
    for (int column = 0; column < 4; column++)
      for (int i = 0; i < 4; i++)
        m[row][column] += b[row][i] * a[i][column];
  for (int i = 0; i < 6; i++) {
    float sign = i % 2 ? -1.0f : 1.0f;
    const float *row = m[i / 2];
    planes[i] = {m[3][0] + sign * row[0], m[3][1] + sign * row[1],
                 m[3][2] + sign * row[2], m[3][3] + sign * row[3]};
  }
  culling = true;
}

void end() { culling = false; }

bool visible(BoundingBox box) {
  if (!culling)
    return true;
  for (const Plane &plane : planes) {
    // The corner furthest to the inner side.
    float x = plane.x > 0 ? box.max.x : box.min.x;
    float y = plane.y > 0 ? box.max.y : box.min.y;
    float z = plane.z > 0 ? box.max.z : box.min.z;
    if (plane.x * x + plane.y * y + plane.z * z + plane.w < 0)
      return false;
  }
  return true;
}

} // namespace beam::culling
