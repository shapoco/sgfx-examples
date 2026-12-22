#ifndef DEPTH3D_SHADING_HPP
#define DEPTH3D_SHADING_HPP

// The light of depth3d: a low sun and the sky. The stones and the ground are
// drawn by span shaders that take the sun away where the depth map of the
// sun (the shadow map) says something stands in front of it. Built with
// SHAPOGFX3D_SHADER=1 and SHAPOGFX3D_DEPTH_MAP=1.

#include "shapoco/gfx3d/gfx3d.hpp"
#include "shapoco/gfx3d/shader.hpp"

namespace depth3d {

namespace g2 = shapoco::gfx2d;
namespace g3 = shapoco::gfx3d;
using g3::vec3f;

// What the shaders read, set once per frame before the scene is built
struct Lighting {
  vec3f sky;     // the light of the sky, everywhere (0..1 per channel)
  vec3f sun;     // the sun's, on a surface facing it
  float sunUp;   // the sun's on the ground: sin(elevation)
  const g3::DepthMap *map = nullptr;  // the shadow map, nullptr: no shadows
  int bias = 40;                      // of the map's depth (see DepthMapWalker)
  bool filter = true;                 // soft edges (DepthMapWalker's filter)
  // From screen coordinates (x, y in pixels, NDC depth, 1) to the world's,
  // homogeneous: where a pixel of the ground lies (its color)
  float screenToWorld[16] = {};
};

// The color of the ground at (x, z) of the world: grass, heath and bare
// patches, in 0..255
void groundAlbedo(float x, float z, float out[3]);

// A stone: vertex color = its color, the sun on the surface in u
extern const g3::Shader STONE_SHADER;
// The ground: its color from groundAlbedo() at the pixels of the screen
extern const g3::Shader GROUND_SHADER;
// Shader::user of both
extern Lighting lighting;

}  // namespace depth3d

#endif
