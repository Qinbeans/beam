#pragma once

#include "beam/core/manager.h"
#include "beam/objects/game_object.h"
#include "raylib.h"
#include <functional>
#include <memory>
#include <vector>

namespace beam {

/**
 * @brief A second view of the 3D world, from its own camera, into a small
 * picture of its own: a scope's glass, a mirror, a screen on a wall.
 *
 * It draws the nodes it is told to show() into a texture of getWidth() by
 * getHeight() pixels, so only those pixels are paid for. Put the texture on a
 * mesh with Mesh3D::setView(), and it moves with whatever the mesh belongs to,
 * or let the view draw it flat on the screen with setArea().
 *
 * Add the view to a Scene, not to a Camera3D or Camera2D, and before the camera
 * that holds its lens. Set inactive, it costs nothing and keeps its last
 * picture.
 *
 * Whatever Mesh3D, Model3D or Cube3D is outside of what the view sees is not
 * drawn for it, see Object3D::setCullable().
 */
class View3D : public GameObject {
private:
  ::Camera3D camera;
  int width, height;
  RenderTexture2D picture{};
  std::vector<std::weak_ptr<GameObject>> shown;

  int interval = 1;
  unsigned int frames = 0; // drawn since the last picture

  Rectangle area{};
  float roundness = 1.0f;
  float rim = 0.0f;
  Vector2 shift{};
  bool fine = false;
  Shader shader{}; // for the area, made when first needed

  std::function<void(float, View3D *, SharedManager)> updateCallback;
  std::function<void(View3D *, SharedManager)> beginCallback;
  std::function<void(View3D *, SharedManager)> endCallback;

  void render(const SharedManager &);
  void drawArea();
  void unload();

public:
  /**
   * @param width Width of the picture in pixels: as many as the glass covers,
   *   or fewer to save time.
   */
  View3D(const std::string &name, Vector3 position, Vector3 target, int width,
         int height);
  ~View3D() override;

  void release() override;
  void update(float, SharedManager) override;
  void draw(SharedManager) override;

  /// @brief Show `node` in this view: a Camera3D's children, or else the node
  /// itself. It is held weakly.
  void show(const std::shared_ptr<GameObject> &node);
  /// @brief Show nothing any more.
  void clearShown();

  void setPosition(Vector3);
  void setTarget(Vector3);
  void setUp(Vector3);
  /// @brief The field of view from top to bottom, in degrees: small to enlarge.
  void setFovy(float);
  void setSize(int width, int height);
  /// @brief Take a new picture every `frames` frames only; 1 is every frame.
  void setInterval(int frames);

  /**
   * @brief Draw the picture on the screen, in the pixels of the virtual size.
   * Zero wide, the default, draws none.
   *
   * @param roundness From 0, square corners, to 1, as round as can be: a circle
   *   if the area is a square.
   */
  void setArea(Rectangle area, float roundness);
  /// @brief Darken the area towards its edge, over this part of its half size,
  /// from 0, not at all, to 1.
  void setRim(float width);
  /// @brief For an eye that is not in line: move the picture in its area by
  /// this part of the area's size, right and down, with the shadow that comes in
  /// from the other side.
  void setShift(Vector2 shift);
  /// @brief Draw the area into the fine picture, see Camera3D::setFine().
  void setFine(bool fine);

  Vector3 getPosition() const;
  Vector3 getTarget() const;
  Vector3 getUp() const;
  float getFovy() const;
  int getWidth() const;
  int getHeight() const;
  /// @brief The picture, upside down as OpenGL keeps it: v = 0 is its bottom.
  /// Empty until the view has been drawn, and another one after setSize().
  Texture2D getTexture() const;

  void onUpdate(std::function<void(float, View3D *, SharedManager)>);
  /// @brief Called before a picture is taken, to set what differs in it: the
  /// uniforms of shaders, say. Not called in frames that take none.
  void onBegin(std::function<void(View3D *, SharedManager)>);
  /// @brief Called after it, to set things back.
  void onEnd(std::function<void(View3D *, SharedManager)>);
};

} // namespace beam
