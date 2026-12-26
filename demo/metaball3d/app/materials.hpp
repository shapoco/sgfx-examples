#ifndef METABALL3D_MATERIALS_HPP
#define METABALL3D_MATERIALS_HPP

// The materials of the balls: one that the renderer lights by itself, the
// others custom shaders (Material::shader, needs SHAPOGFX3D_SHADER=1).
//
// Mercury, water and the bubble depend on the normal and the line of sight.
// The others have a pattern that belongs to the balls and has to move and
// flow together with them, though the mesh is a new one in every frame: the
// vertex shader works out where a vertex lies within the balls around it, as
// the mean of its positions relative to their centers, weighed by their
// fields. Where two balls merge, their patterns are pulled into each other.

#include "common.hpp"

namespace metaball3d {

enum class MaterialId : uint8_t {
  CLAY,
  MERCURY,
  WATER,
  BUBBLE,
  LAVA,
  WOOD,
  BRICK,
  COW,
};
constexpr int MATERIAL_COUNT = 8;
const char *materialName(MaterialId id);

// Smooth noise in space, with its slope
class Field {
 public:
  static constexpr int N = 16;
  bool init(Pool &pool);
  // About -1..1 at p, repeating every N; the slope goes to `slope`
  float at(const vec3f &p, vec3f &slope) const;
  float at(const vec3f &p) const {
    vec3f ignored;
    return at(p, ignored);
  }

 private:
  int8_t *v_ = nullptr;
};

// What the shaders know of the frame (Shader::user). The space of the balls
// is that of the view, moved by the distance of the camera.
struct Uniforms {
  const Field *field = nullptr;
  const float *cosine = nullptr;  // of 0..255 / 256 turns
  Backdrop backdrop;
  int originX = 0, originY = 0;  // of the 3D picture on the screen, pixels
  float time = 0;
  float eye = 0, focal = 0, invFocal = 0, centerX = 0, centerY = 0;
  bool sparse = false;  // shade every other pixel (a large picture), the ones between from their neighbors
  float invDepth0 = 0, invDepthZ = 0;  // 1 / depth = invDepth0 - invDepthZ * SpanArgs::z
  vec3f light = {};                    // towards the light
  const g3::Metaball *balls = nullptr;
  int ballCount = 0;
  float reach = 2;
};

class Materials {
 public:
  bool init(Pool &pool);
  // Camera of the 3D picture of width x height pixels
  void setCamera(int width, int height, float eye, float focal, float zNear, float zFar);
  void setBackdrop(const Backdrop &b, int originX, int originY);
  void setLight(const vec3f &towards) { uniforms_.light = towards; }
  void setTime(float t) { uniforms_.time = t; }
  // The balls the mesh will be made of; they must stay until it is put
  void setBalls(const g3::Metaball *balls, int count, float reach) {
    uniforms_.balls = balls, uniforms_.ballCount = count, uniforms_.reach = reach;
  }
  // The material, valid until the next call
  const g3::Material &get(MaterialId id);

 private:
  Field field_;
  Uniforms uniforms_;
  g3::Shader shader_;
  g3::Material mat_;
};

}  // namespace metaball3d

#endif
