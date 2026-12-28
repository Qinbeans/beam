#include "beam/core/screen.h"

#include "beam/core/logger.h"
#include "rlgl.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace beam::screen {
namespace {

// raylib reports a jump for the first events after the pointer is captured.
constexpr int SETTLING_FRAMES = 2;

struct State {
  // As asked for; a height of 0 means drawing straight to the window.
  int wantedWidth = 0;
  int wantedHeight = 0;

  // Worked out from that and the window by layOut().
  int width = 0;
  int height = 0;
  Rectangle target{}; // where in the window the picture goes
  Vector2 mouseScale{1.0f, 1.0f};

  RenderTexture2D texture{};
  bool drawing = false; // whether `texture` is being drawn to

  Shader shader{};
  std::shared_ptr<void> shaderOwner;
  bool hasShader = false;

  std::string screenshot;

  bool captured = false;
  bool movedSinceCapture = false;
  bool focused = true;
  int settling = 0;
};

State state;

bool isVirtual() { return state.wantedHeight > 0; }

void layOut() {
  if (!isVirtual()) {
    state.mouseScale = {1.0f, 1.0f};
    SetMouseOffset(0, 0);
    SetMouseScale(1.0f, 1.0f);
    return;
  }
  // A minimized window can be 0 by 0.
  float windowWidth = static_cast<float>(std::max(GetScreenWidth(), 1));
  float windowHeight = static_cast<float>(std::max(GetScreenHeight(), 1));

  state.height = state.wantedHeight;
  if (state.wantedWidth > 0) {
    state.width = state.wantedWidth;
    float scale = std::min(windowWidth / static_cast<float>(state.width),
                           windowHeight / static_cast<float>(state.height));
    // Whole pixels, as the mouse offset is one.
    float width = std::round(static_cast<float>(state.width) * scale);
    float height = std::round(static_cast<float>(state.height) * scale);
    state.target = {std::floor((windowWidth - width) / 2.0f),
                    std::floor((windowHeight - height) / 2.0f), width, height};
  } else {
    float width = static_cast<float>(state.height) * windowWidth / windowHeight;
    state.width = std::max(static_cast<int>(std::lround(width)), 1);
    state.target = {0.0f, 0.0f, windowWidth, windowHeight};
  }

  state.mouseScale = {static_cast<float>(state.width) / std::max(state.target.width, 1.0f),
                      static_cast<float>(state.height) / std::max(state.target.height, 1.0f)};
  SetMouseOffset(-static_cast<int>(state.target.x), -static_cast<int>(state.target.y));
  SetMouseScale(state.mouseScale.x, state.mouseScale.y);
}

void unloadTexture() {
  if (state.texture.id != 0)
    UnloadRenderTexture(state.texture);
  state.texture = {};
}

// glGetString through raylib's loader; `name` is a GL enum. raylib exposes
// neither the function nor the enums.
std::string glText(unsigned int name) {
#if defined(_WIN32)
  using GetString = const unsigned char *(__stdcall *)(unsigned int);
#else
  using GetString = const unsigned char *(*)(unsigned int);
#endif
  if (!IsWindowReady())
    return {}; // no GL context, and before the first window no loader either
  auto getString = reinterpret_cast<GetString>(rlGetProcAddress("glGetString"));
  const unsigned char *text = getString ? getString(name) : nullptr;
  return text ? reinterpret_cast<const char *>(text) : "";
}

// A captured mouse has a position of GLFW's own making, and raylib takes the
// movement from the difference to the one it knows. DisableCursor() means both to
// begin in the middle, but GLFW does not follow under Wayland, where a program
// cannot move the pointer, nor without the focus. The first movement, however late,
// would then have the way between the two in it. Once captured, GLFW does accept
// a position, so this repeats it until a movement has made the two agree.
// To be called when the frame is done with the delta, before raylib polls.
void centreCapturedMouse() {
  if (!state.captured || state.movedSinceCapture)
    return;
  Vector2 delta = GetMouseDelta();
  if (delta.x != 0.0f || delta.y != 0.0f)
    state.movedSinceCapture = true;
  else
    SetMousePosition(GetScreenWidth() / 2, GetScreenHeight() / 2);
}

void takeScreenshot() {
  std::string path = std::exchange(state.screenshot, {});
  rlDrawRenderBatchActive();
  Image image = LoadImageFromScreen();
  if (!ExportImage(image, path.c_str()))
    logger::error << "could not save the screenshot to " + path;
  UnloadImage(image);
}

} // namespace

void setVirtualSize(int width, int height) {
  state.wantedWidth = std::max(width, 0);
  state.wantedHeight = std::max(height, 0);
  layOut();
}

void setShader(Shader shader, std::shared_ptr<void> keep) {
  state.shader = shader;
  state.shaderOwner = std::move(keep);
  state.hasShader = true;
}

void resetShader() {
  state.hasShader = false;
  state.shader = {};
  state.shaderOwner = nullptr;
}

int width() { return isVirtual() ? state.width : GetScreenWidth(); }
int height() { return isVirtual() ? state.height : GetScreenHeight(); }

Image capture() {
  rlDrawRenderBatchActive();
  if (!state.drawing)
    return LoadImageFromScreen();
  Image image{};
  image.width = state.texture.texture.width;
  image.height = state.texture.texture.height;
  image.mipmaps = 1;
  image.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
  image.data = rlReadScreenPixels(image.width, image.height);
  return image;
}

void saveScreenshot(const std::string &path) { state.screenshot = path; }

void setMouseCaptured(bool captured) {
  if (captured == state.captured)
    return;
  state.captured = captured;
  state.movedSinceCapture = false;
  state.settling = SETTLING_FRAMES;
  if (captured)
    DisableCursor();
  else
    EnableCursor();
}

bool isMouseCaptured() { return state.captured; }

Vector2 mouseDelta() {
  if (state.settling > 0 || !state.focused)
    return {0.0f, 0.0f};
  Vector2 delta = GetMouseDelta();
  return {delta.x / state.mouseScale.x, delta.y / state.mouseScale.y};
}

void setBorderless(bool borderless) {
  if (borderless != isBorderless())
    ToggleBorderlessWindowed(); // leaves exclusive fullscreen by itself
}

bool isBorderless() { return IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE); }

void setFullscreen(bool fullscreen) {
  if (fullscreen == isFullscreen())
    return;
  if (fullscreen)
    setBorderless(false);
  ToggleFullscreen();
}

bool isFullscreen() { return IsWindowFullscreen(); }

std::string graphicsCardName() { return glText(0x1F01); } // GL_RENDERER
std::string graphicsVendor() { return glText(0x1F00); }   // GL_VENDOR
std::string openGLVersion() { return glText(0x1F02); }    // GL_VERSION

void beginFrame() {
  // Left over from a frame that an exception cut short.
  if (state.drawing) {
    EndTextureMode();
    state.drawing = false;
  }
  layOut();

  bool focused = IsWindowFocused();
  if (focused && !state.focused)
    state.settling = SETTLING_FRAMES;
  else if (state.settling > 0)
    --state.settling;
  state.focused = focused;
}

void beginDraw(Color background) {
  if (!isVirtual()) {
    unloadTexture();
    ClearBackground(background);
    return;
  }
  if (state.texture.texture.width != state.width ||
      state.texture.texture.height != state.height) {
    unloadTexture();
    state.texture = LoadRenderTexture(state.width, state.height);
    SetTextureFilter(state.texture.texture, TEXTURE_FILTER_POINT);
  }
  ClearBackground(BLACK);
  BeginTextureMode(state.texture);
  state.drawing = true;
  ClearBackground(background);
}

void endDraw() {
  if (state.drawing) {
    EndTextureMode();
    state.drawing = false;

    const Texture2D &picture = state.texture.texture;
    // Upside down, as OpenGL keeps it.
    Rectangle source{0.0f, 0.0f, static_cast<float>(picture.width),
                     -static_cast<float>(picture.height)};
    if (state.hasShader)
      BeginShaderMode(state.shader);
    // Anything translucent left its alpha in the picture. It has been blended
    // already, so copy the colours as they are.
    rlDrawRenderBatchActive();
    rlDisableColorBlend();
    DrawTexturePro(picture, source, state.target, {0.0f, 0.0f}, 0.0f, WHITE);
    rlDrawRenderBatchActive();
    rlEnableColorBlend();
    if (state.hasShader)
      EndShaderMode();
  }
  if (!state.screenshot.empty())
    takeScreenshot();
  centreCapturedMouse();
}

void shutdown() {
  if (IsWindowReady())
    unloadTexture();
  state = {}; // drops the shader, while there still is a window to unload it from
}

} // namespace beam::screen
