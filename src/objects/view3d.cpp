#include "beam/objects/view3d.h"

#include "beam/core/culling.h"
#include "beam/core/screen.h"
#include "beam/objects/camera3d.h"
#include "rlgl.h"
#include <algorithm>

namespace beam {
namespace {

// The picture in a rounded box, with its rim and the shadow of an eye that is
// not in line.
const char *AREA_SHADER = R"(#version 330
in vec2 fragTexCoord;
out vec4 color;

uniform sampler2D texture0;
uniform vec2 size;       // of the area, in the pixels it is drawn to
uniform float roundness;
uniform float rim;
uniform vec2 shift;      // right and up, in parts of the size

// How far outside of the box, in pixels.
float outside(vec2 at) {
    float corner = roundness * min(size.x, size.y) * 0.5;
    vec2 past = abs(at) - size * 0.5 + corner;
    return length(max(past, 0.0)) + min(max(past.x, past.y), 0.0) - corner;
}

void main() {
    vec2 at = (fragTexCoord - 0.5) * size;
    vec2 from = fragTexCoord - shift;
    float soft = rim * min(size.x, size.y) * 0.5;
    float shade = 0.0;
    for (int i = 0; i < 2; i++) {
        float out_ = outside(at - float(i) * shift * size);
        shade = max(shade, soft > 0.5 ? smoothstep(-soft, 0.0, out_)
                                      : clamp(out_ + 0.5, 0.0, 1.0));
    }
    bool is_there = all(greaterThanEqual(from, vec2(0.0))) && all(lessThanEqual(from, vec2(1.0)));
    vec3 seen = is_there ? texture(texture0, from).rgb : vec3(0.0);
    color = vec4(seen * (1.0 - shade), clamp(0.5 - outside(at), 0.0, 1.0));
}
)";

} // namespace

View3D::View3D(const std::string &name, Vector3 position, Vector3 target,
               int width, int height)
    : GameObject(name),
      camera{position, target, {0.0f, 1.0f, 0.0f}, 15.0f, CAMERA_PERSPECTIVE},
      width(std::max(width, 1)), height(std::max(height, 1)) {}

View3D::~View3D() { unload(); }

void View3D::unload() {
  if (IsWindowReady()) {
    if (picture.id != 0)
      UnloadRenderTexture(picture);
    if (shader.id != 0)
      UnloadShader(shader);
  }
  picture = {};
  shader = {};
}

void View3D::release() {
  GameObject::release();
  shown.clear();
  updateCallback = nullptr;
  beginCallback = nullptr;
  endCallback = nullptr;
  unload();
}

void View3D::update(float delta, SharedManager manager) {
  GameObject::update(delta, manager);
  if (isActive() && updateCallback)
    updateCallback(delta, this, manager);
}

void View3D::draw(SharedManager manager) {
  GameObject::draw(manager);
  if (!isActive())
    return;
  bool stale = picture.texture.width != width || picture.texture.height != height;
  if (stale || ++frames >= static_cast<unsigned int>(interval))
    render(manager);
  if (area.width > 0 && area.height > 0)
    drawArea();
}

void View3D::render(const SharedManager &manager) {
  if (picture.texture.width != width || picture.texture.height != height) {
    if (picture.id != 0)
      UnloadRenderTexture(picture);
    picture = LoadRenderTexture(width, height);
    SetTextureFilter(picture.texture, TEXTURE_FILTER_POINT);
    SetTextureWrap(picture.texture, TEXTURE_WRAP_CLAMP);
  }
  frames = 0;
  if (beginCallback)
    beginCallback(this, manager);

  screen::beginOffscreen(picture);
  ClearBackground(manager->getBackgroundColor());
  BeginMode3D(camera);
  culling::begin(rlGetMatrixModelview(), rlGetMatrixProjection());
  for (size_t i = 0; i < shown.size(); i++) {
    std::shared_ptr<GameObject> node = shown[i].lock();
    if (!node || !node->isActive())
      continue;
    if (auto *world = dynamic_cast<Camera3D *>(node.get()))
      world->drawChildren(manager);
    else
      node->draw(manager);
  }
  rlDrawRenderBatchActive();
  culling::end();
  EndMode3D();
  // What was drawn translucent left its alpha behind, and the lens is not to be
  // seen through.
  rlColorMask(false, false, false, true);
  ClearBackground(BLACK);
  rlColorMask(true, true, true, true);
  screen::endOffscreen();

  if (endCallback)
    endCallback(this, manager);
}

void View3D::drawArea() {
  if (shader.id == 0)
    shader = LoadShaderFromMemory(nullptr, AREA_SHADER);
  if (fine)
    screen::beginFine();
  float scale = fine ? screen::fineScale() : 1.0f;
  Rectangle target{area.x * scale, area.y * scale, area.width * scale,
                   area.height * scale};
  Vector2 size{target.width, target.height};
  Vector2 moved{shift.x, -shift.y};
  SetShaderValue(shader, GetShaderLocation(shader, "size"), &size, SHADER_UNIFORM_VEC2);
  SetShaderValue(shader, GetShaderLocation(shader, "shift"), &moved, SHADER_UNIFORM_VEC2);
  SetShaderValue(shader, GetShaderLocation(shader, "roundness"), &roundness, SHADER_UNIFORM_FLOAT);
  SetShaderValue(shader, GetShaderLocation(shader, "rim"), &rim, SHADER_UNIFORM_FLOAT);
  BeginShaderMode(shader);
  // Upside down, as OpenGL keeps it.
  Rectangle source{0.0f, 0.0f, static_cast<float>(width), -static_cast<float>(height)};
  DrawTexturePro(picture.texture, source, target, {0.0f, 0.0f}, 0.0f, WHITE);
  EndShaderMode();
  if (fine)
    screen::endFine();
}

void View3D::show(const std::shared_ptr<GameObject> &node) {
  if (node && node.get() != this)
    shown.push_back(node);
}

void View3D::clearShown() { shown.clear(); }

void View3D::setPosition(Vector3 position) { camera.position = position; }
void View3D::setTarget(Vector3 target) { camera.target = target; }
void View3D::setUp(Vector3 up) { camera.up = up; }
void View3D::setFovy(float fovy) { camera.fovy = fovy; }
void View3D::setSize(int width, int height) {
  this->width = std::max(width, 1);
  this->height = std::max(height, 1);
}
void View3D::setInterval(int frames) { interval = std::max(frames, 1); }
void View3D::setArea(Rectangle area, float roundness) {
  this->area = area;
  this->roundness = std::clamp(roundness, 0.0f, 1.0f);
}
void View3D::setRim(float width) { rim = std::clamp(width, 0.0f, 1.0f); }
void View3D::setShift(Vector2 shift) { this->shift = shift; }
void View3D::setFine(bool fine) { this->fine = fine; }

Vector3 View3D::getPosition() const { return camera.position; }
Vector3 View3D::getTarget() const { return camera.target; }
Vector3 View3D::getUp() const { return camera.up; }
float View3D::getFovy() const { return camera.fovy; }
int View3D::getWidth() const { return width; }
int View3D::getHeight() const { return height; }
Texture2D View3D::getTexture() const { return picture.texture; }

void View3D::onUpdate(std::function<void(float, View3D *, SharedManager)> callback) {
  updateCallback = callback;
}
void View3D::onBegin(std::function<void(View3D *, SharedManager)> callback) {
  beginCallback = callback;
}
void View3D::onEnd(std::function<void(View3D *, SharedManager)> callback) {
  endCallback = callback;
}

} // namespace beam
