#pragma once

#include "beam/core/manager.h"
#include "beam/objects/game_object.h"
#include "raylib.h"
#include <functional>
#include <memory>
#include <type_traits>
#include <vector>

namespace beam {

/**
 * @brief A 3D camera, wrapping raylib's Camera3D.
 *
 * Beam never exposes the underlying ::Camera3D struct directly; instead
 * position/target/up/fovy/projection are manipulated through this object's
 * own setters and getters, following the same paradigm as the rest of
 * beam's GameObjects (e.g. Sprite wrapping Vector2/Rectangle/Color state).
 *
 * Camera3D behaves like Frame: it owns a buffer of child GameObjects (meant
 * to be Object3D-derived, e.g. Cube3D) added via `operator<<`, and draws
 * them inside a BeginMode3D/EndMode3D block so they're rendered with this
 * camera's projection.
 *
 * `projection` and `mode` use raylib's own CameraProjection/CameraMode int
 * constants (CAMERA_PERSPECTIVE/CAMERA_ORTHOGRAPHIC and
 * CAMERA_CUSTOM/CAMERA_FREE/CAMERA_ORBITAL/CAMERA_FIRST_PERSON/
 * CAMERA_THIRD_PERSON), matching how the rest of beam passes through
 * raylib enums (e.g. Manager::isKeyDown(int key)). When mode is not
 * CAMERA_CUSTOM, update() drives the camera every frame via raylib's
 * UpdateCamera().
 */
class Camera3D : public GameObject {
private:
  ::Camera3D camera;
  int mode;

  std::vector<std::shared_ptr<GameObject>> buffer;

  // Nonzero while init/update/draw are walking `buffer`. A child removed from
  // inside one of those walks (an on_update callback, say) is nulled in place
  // rather than erased, so the loop's iterators stay valid; `compact` sweeps
  // the gaps out once the outermost walk is done.
  int walking = 0;
  bool holes = false;
  void compact();

  bool clearsDepth = false;
  bool fine = false;

  std::function<void(float, Camera3D *, SharedManager)> updateCallback;
  std::function<void(Camera3D *, SharedManager)> drawCallback;

public:

  /// @brief Drop this node's children and callbacks (see Node::release).
  void release() override {
    GameObject::release();
    for (auto &child : buffer) {
      if (child) {
        child->release();
      }
    }
    buffer.clear();
    updateCallback = nullptr;
    drawCallback = nullptr;
  }

  /**
   * @brief Construct a 3D camera.
   * @param name Node name.
   * @param position Camera's world-space position (eye).
   * @param target Point the camera looks at.
   * @param up Camera's up vector (rotation around its own axis).
   * @param fovy Field-of-view aperture in Y, in degrees for perspective, or
   *   near-plane width for orthographic.
   * @param projection Either CAMERA_PERSPECTIVE or CAMERA_ORTHOGRAPHIC.
   * @param mode One of raylib's CameraMode constants (CAMERA_CUSTOM,
   *   CAMERA_FREE, CAMERA_ORBITAL, CAMERA_FIRST_PERSON,
   *   CAMERA_THIRD_PERSON). CAMERA_CUSTOM (the default) leaves the camera
   *   fully under caller control; any other mode drives it every frame via
   *   raylib's UpdateCamera() in update().
   */
  Camera3D(const std::string &name, Vector3 position, Vector3 target,
           Vector3 up = {0.0f, 1.0f, 0.0f}, float fovy = 45.0f,
           int projection = CAMERA_PERSPECTIVE, int mode = CAMERA_CUSTOM);

  /**
   * @brief Add a child GameObject to be drawn inside this camera's 3D mode
   * (BeginMode3D/EndMode3D). Mirrors Frame/Scene's `operator<<`.
   */
  template <typename T> Camera3D &operator<<(std::shared_ptr<T> child) {
    static_assert(std::is_base_of<Node, T>::value,
                  "Child must be derived from Node");
    buffer.push_back(child);
    child->setParent(shared_from_this());
    return *this;
  }

  /**
   * @brief Detach a child added with `operator<<`, so it is no longer updated
   * or drawn, and clear its parent link.
   *
   * The camera's reference is dropped, so the child is destroyed once nothing
   * else holds it. That is what makes it possible to stream geometry in and
   * out: without this a node, once added, lives until the camera does.
   *
   * Safe to call from inside the camera's own update or draw (a child's
   * callback, for instance): the slot is emptied immediately and the list is
   * compacted after the walk.
   *
   * @return Whether `child` was a child of this camera.
   */
  bool remove(const std::shared_ptr<GameObject> &child);

  /// @brief How many children the camera holds.
  size_t childCount() const;

  /// @brief Initialize all child GameObjects.
  void init(SharedManager) override;
  /**
   * @brief Drive the camera (via raylib's UpdateCamera(), when `mode` is not
   * CAMERA_CUSTOM), update all children, then invoke the update callback,
   * if any.
   */
  void update(float, SharedManager) override;
  /**
   * @brief Draw all children inside a BeginMode3D/EndMode3D block using this
   * camera's current state, then invoke the draw callback, if any.
   */
  void draw(SharedManager) override;

  /// @brief Draw the children only, with whatever camera is in use: for View3D.
  void drawChildren(SharedManager);

  /// @brief Set the camera's world-space position (eye).
  void setPosition(Vector3);
  /// @brief Set the point the camera looks at.
  void setTarget(Vector3);
  /// @brief Set the camera's up vector.
  void setUp(Vector3);
  /// @brief Set the field-of-view aperture in Y (degrees for perspective,
  /// near-plane width for orthographic).
  void setFovy(float);
  /// @brief Set the projection mode (CAMERA_PERSPECTIVE/CAMERA_ORTHOGRAPHIC).
  void setProjection(int);
  /// @brief Set the raylib CameraMode driving automatic updates.
  void setMode(int);

  /**
   * @brief Forget the depth of everything drawn earlier in the frame, so that
   * this camera's children always end up in front of it.
   *
   * For a second camera drawn after the world's: what the player holds is then
   * never cut off by a wall they stand against. Off by default.
   */
  void setClearDepth(bool clear);

  /**
   * @brief Draw into the fine picture, if there is one: see
   * screen::setFineHeight(). Off by default.
   */
  void setFine(bool fine);

  /// @brief Get the camera's world-space position (eye).
  Vector3 getPosition() const;
  /// @brief Get the point the camera looks at.
  Vector3 getTarget() const;
  /// @brief Get the camera's up vector.
  Vector3 getUp() const;
  /// @brief Get the field-of-view aperture in Y.
  float getFovy() const;
  /// @brief Get the projection mode.
  int getProjection() const;
  /// @brief Get the raylib CameraMode driving automatic updates.
  int getMode() const;

  /// @brief Get the camera's view transform matrix (raylib's
  /// GetCameraMatrix).
  Matrix getViewMatrix() const;
  /// @brief Project a 3D world-space point to 2D screen space.
  Vector2 worldToScreen(Vector3 point) const;
  /// @brief Get a ray from the camera through a screen-space point (e.g. for
  /// mouse picking).
  Ray screenToWorldRay(Vector2 point) const;

  /// @brief Get a child by index, cast to type T (nullptr if not that type).
  template <typename T> T *getChildAs(int index) {
    return dynamic_cast<T *>(buffer[index].get());
  }

  /// @brief Register a callback invoked at the end of every update().
  void onUpdate(std::function<void(float, Camera3D *, SharedManager)>);
  /// @brief Register a callback invoked at the end of every draw().
  void onDraw(std::function<void(Camera3D *, SharedManager)>);
};

} // namespace beam
