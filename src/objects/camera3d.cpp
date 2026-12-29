#include "beam/objects/camera3d.h"

#include "beam/core/screen.h"
#include "rlgl.h"
#include <algorithm>

namespace beam {

Camera3D::Camera3D(const std::string &name, Vector3 position, Vector3 target,
                    Vector3 up, float fovy, int projection, int mode)
    : GameObject(name), camera{position, target, up, fovy, projection},
      mode(mode) {}

void Camera3D::init(SharedManager manager) {
  ++walking;
  for (auto &child : buffer) {
    if (child)
      child->init(manager);
  }
  --walking;
  compact();
}

bool Camera3D::remove(const std::shared_ptr<GameObject> &child) {
  auto it = std::find(buffer.begin(), buffer.end(), child);
  if (!child || it == buffer.end())
    return false;

  child->setParent(nullptr);
  if (walking > 0) {
    it->reset();
    holes = true;
  } else {
    buffer.erase(it);
  }
  return true;
}

size_t Camera3D::childCount() const {
  return static_cast<size_t>(
      std::count_if(buffer.begin(), buffer.end(),
                    [](const std::shared_ptr<GameObject> &c) { return c != nullptr; }));
}

void Camera3D::compact() {
  if (walking > 0 || !holes)
    return;
  buffer.erase(std::remove(buffer.begin(), buffer.end(), nullptr), buffer.end());
  holes = false;
}

void Camera3D::update(float delta, SharedManager manager) {
  GameObject::update(delta, manager);
  if (!isActive())
    return;

  if (mode != CAMERA_CUSTOM) {
    UpdateCamera(&camera, mode);
  }

  ++walking;
  for (auto &child : buffer) {
    if (child)
      child->update(delta, manager);
  }
  --walking;
  compact();

  if (updateCallback) {
    updateCallback(delta, this, manager);
  }
}

void Camera3D::draw(SharedManager manager) {
  GameObject::draw(manager);
  if (!isActive())
    return;

  if (fine)
    screen::beginFine();
  BeginMode3D(camera);
  if (clearsDepth) {
    // rlgl only clears depth together with colour, so mask the colour off.
    rlColorMask(false, false, false, false);
    rlClearScreenBuffers();
    rlColorMask(true, true, true, true);
  }
  ++walking;
  for (auto &child : buffer) {
    if (child)
      child->draw(manager);
  }
  --walking;
  compact();
  EndMode3D();
  if (fine)
    screen::endFine();

  if (drawCallback) {
    drawCallback(this, manager);
  }
}

void Camera3D::drawChildren(SharedManager manager) {
  ++walking;
  // By index, and holding the child: it may add to or take from the camera.
  for (size_t i = 0; i < buffer.size(); i++) {
    if (std::shared_ptr<GameObject> child = buffer[i])
      child->draw(manager);
  }
  --walking;
  compact();
}

void Camera3D::setPosition(Vector3 position) { camera.position = position; }

void Camera3D::setTarget(Vector3 target) { camera.target = target; }

void Camera3D::setUp(Vector3 up) { camera.up = up; }

void Camera3D::setFovy(float fovy) { camera.fovy = fovy; }

void Camera3D::setProjection(int projection) { camera.projection = projection; }

void Camera3D::setClearDepth(bool clear) { clearsDepth = clear; }

void Camera3D::setFine(bool fine) { this->fine = fine; }

void Camera3D::setMode(int mode) { this->mode = mode; }

Vector3 Camera3D::getPosition() const { return camera.position; }

Vector3 Camera3D::getTarget() const { return camera.target; }

Vector3 Camera3D::getUp() const { return camera.up; }

float Camera3D::getFovy() const { return camera.fovy; }

int Camera3D::getProjection() const { return camera.projection; }

int Camera3D::getMode() const { return mode; }

Matrix Camera3D::getViewMatrix() const { return GetCameraMatrix(camera); }

Vector2 Camera3D::worldToScreen(Vector3 point) const {
  return GetWorldToScreenEx(point, camera, screen::width(), screen::height());
}

Ray Camera3D::screenToWorldRay(Vector2 point) const {
  return GetScreenToWorldRayEx(point, camera, screen::width(), screen::height());
}

void Camera3D::onUpdate(
    std::function<void(float, Camera3D *, SharedManager)> callback) {
  updateCallback = callback;
}

void Camera3D::onDraw(
    std::function<void(Camera3D *, SharedManager)> callback) {
  drawCallback = callback;
}

} // namespace beam