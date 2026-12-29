#include "beam/core/screen.h"

#include "beam/core/logger.h"
#include "rlgl.h"
#ifdef BEAM_HAS_GLFW
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#endif
#include <algorithm>
#include <cmath>
#include <utility>

#ifdef BEAM_GLFW_ANY_OUTPUT
extern "C" int _glfwBeamAnyOutput; // added to GLFW, see cmake/PatchGlfw.cmake
#endif

namespace beam::screen {
namespace {

// raylib reports a jump for the first events after the pointer is captured.
constexpr int SETTLING_FRAMES = 2;

struct State {
  // As asked for; a height of 0 means drawing straight to the window.
  int wantedWidth = 0;
  int wantedHeight = 0;
  int fineLines = 0; // of the fine picture, or 0 for none

  // Worked out from that and the window by layOut().
  int width = 0;
  int height = 0;
  Rectangle target{}; // where in the window the picture goes
  Vector2 mouseScale{1.0f, 1.0f};

  RenderTexture2D texture{};
  bool drawing = false; // whether `texture` is being drawn to

  RenderTexture2D fine{};
  bool fineDrawn = false; // whether anything was drawn to it this frame
  Color background{};     // of this frame

  Shader shader{};
  std::shared_ptr<void> shaderOwner;
  bool hasShader = false;
  int fineAt = -1; // its uniforms
  int fineDrawnAt = -1;

  std::string screenshot;

  bool captured = false;
  bool movedSinceCapture = false;
  bool focused = true;
  int settling = 0;

  std::optional<int> monitor; // as asked for
  bool running = false;       // whether a frame has been finished
  int windowedMonitor = -1;   // where the window returns to from borderless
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

void unload(RenderTexture2D &texture) {
  if (texture.id != 0)
    UnloadRenderTexture(texture);
  texture = {};
}

void unloadTextures() {
  unload(state.texture);
  unload(state.fine);
}

void fit(RenderTexture2D &texture, int width, int height) {
  if (texture.texture.width == width && texture.texture.height == height)
    return;
  unload(texture);
  texture = LoadRenderTexture(width, height);
  SetTextureFilter(texture.texture, TEXTURE_FILTER_POINT);
}

// Draw on something transparent and get its alpha right, for laying it over
// something else. raylib's own blending would multiply alpha by itself.
void blendForLayer() {
  rlSetBlendFactorsSeparate(RL_SRC_ALPHA, RL_ONE_MINUS_SRC_ALPHA, RL_ONE,
                            RL_ONE_MINUS_SRC_ALPHA, RL_FUNC_ADD, RL_FUNC_ADD);
  rlSetBlendMode(RL_BLEND_CUSTOM_SEPARATE);
}

// Copy a picture to `target`, upside down, as OpenGL keeps it.
void copy(const Texture2D &picture, Rectangle target) {
  Rectangle source{0.0f, 0.0f, static_cast<float>(picture.width),
                   -static_cast<float>(picture.height)};
  DrawTexturePro(picture, source, target, {0.0f, 0.0f}, 0.0f, WHITE);
}

// The fine picture with the small one over it, without a shader.
void layPictures(Rectangle target) {
  rlDrawRenderBatchActive();
  rlDisableColorBlend();
  copy(state.fine.texture, target);
  rlDrawRenderBatchActive();
  rlEnableColorBlend();
  BeginBlendMode(BLEND_ALPHA_PREMULTIPLY);
  copy(state.texture.texture, target);
  EndBlendMode();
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

#ifdef BEAM_HAS_GLFW
bool isWayland() { return glfwGetPlatform() == GLFW_PLATFORM_WAYLAND; }

int indexOf(const GLFWmonitor *monitor) {
  int count = 0;
  GLFWmonitor **monitors = glfwGetMonitors(&count);
  for (int i = 0; i < count; i++)
    if (monitors[i] == monitor)
      return i;
  return -1;
}

// The monitor under the pointer, or -1. For X11.
int pointerMonitor(GLFWwindow *window) {
  // A captured pointer has a position of GLFW's own making.
  if (glfwGetInputMode(window, GLFW_CURSOR) == GLFW_CURSOR_DISABLED)
    return -1;
  int windowX = 0, windowY = 0;
  double x = 0, y = 0;
  glfwGetWindowPos(window, &windowX, &windowY);
  glfwGetCursorPos(window, &x, &y);
  x += windowX;
  y += windowY;

  int count = 0;
  GLFWmonitor **monitors = glfwGetMonitors(&count);
  for (int i = 0; i < count; i++) {
    int left = 0, top = 0;
    glfwGetMonitorPos(monitors[i], &left, &top);
    const GLFWvidmode *mode = glfwGetVideoMode(monitors[i]);
    if (mode && x >= left && x < left + mode->width && y >= top &&
        y < top + mode->height)
      return i;
  }
  return -1;
}
#endif

// The monitor to cover, or -1 to leave it to raylib (the one the window is on)
// or, under Wayland, to the compositor. `fresh` is a choice made from nothing
// rather than for a window that is somewhere already.
int targetMonitor(bool fresh) {
  if (state.monitor && *state.monitor < GetMonitorCount())
    return *state.monitor;
#ifdef BEAM_HAS_GLFW
  if (!fresh || isWayland())
    return -1;
  if (glfwGetPlatform() == GLFW_PLATFORM_X11)
    return pointerMonitor(glfwGetCurrentContext());
  return indexOf(glfwGetPrimaryMonitor());
#else
  (void)fresh;
  return -1;
#endif
}

// Centre the window on a monitor. Not under Wayland, where a program cannot.
void placeWindow(int monitor) {
#ifdef BEAM_HAS_GLFW
  int count = 0;
  GLFWmonitor **monitors = glfwGetMonitors(&count);
  if (isWayland() || monitor < 0 || monitor >= count)
    return;
  int left = 0, top = 0, width = 0, height = 0;
  glfwGetMonitorWorkarea(monitors[monitor], &left, &top, &width, &height);
  SetWindowPosition(left + std::max((width - GetScreenWidth()) / 2, 0),
                    top + std::max((height - GetScreenHeight()) / 2, 0));
#else
  SetWindowMonitor(monitor);
#endif
}

#ifdef BEAM_HAS_GLFW
// Under Wayland, say whether the compositor chooses the screen from now on.
void letCompositorChoose(bool choose) {
#ifdef BEAM_GLFW_ANY_OUTPUT
  _glfwBeamAnyOutput = choose;
#else
  (void)choose;
#endif
}

// Take a window that covers a monitor to another one.
void moveCovering(int monitor) {
  GLFWwindow *window = glfwGetCurrentContext();
  int count = 0;
  GLFWmonitor **monitors = glfwGetMonitors(&count);
  if (isWayland()) {
    // GLFW's idea of the monitor is wrong where the compositor chose one, and it
    // does nothing when told the one it has in mind, so it has to let go first.
    letCompositorChoose(monitor < 0);
    monitor = std::max(monitor, 0);
    if (monitor >= count)
      return;
    glfwSetWindowMonitor(window, nullptr, 0, 0, GetScreenWidth(),
                         GetScreenHeight(), GLFW_DONT_CARE);
  } else if (monitor < 0 || monitor >= count ||
             glfwGetWindowMonitor(window) == monitors[monitor]) {
    return;
  }
  const GLFWvidmode *mode = glfwGetVideoMode(monitors[monitor]);
  if (mode)
    glfwSetWindowMonitor(window, monitors[monitor], 0, 0, mode->width,
                         mode->height, mode->refreshRate);
}
#endif

// Call raylib's toggle for borderless or fullscreen, to cover the right monitor.
void cover(void (*toggle)()) {
  int target = targetMonitor(!state.running);
  state.windowedMonitor = target;
  if (target >= 0)
    placeWindow(target); // raylib covers the monitor the window is on
#ifdef BEAM_HAS_GLFW
  if (isWayland())
    letCompositorChoose(target < 0);
  else if (target < 0)
    state.windowedMonitor = GetCurrentMonitor();
#endif
  toggle();
#ifdef BEAM_HAS_GLFW
  // Window managers move windows when they like, and Wayland not at all.
  if (target >= 0)
    moveCovering(target);
#endif
}

// And back to a window, on the monitor it covered.
void uncover(void (*toggle)()) {
#ifdef BEAM_HAS_GLFW
  int covered = indexOf(glfwGetWindowMonitor(glfwGetCurrentContext()));
  toggle();
  if (covered >= 0 && covered != state.windowedMonitor)
    placeWindow(covered);
#else
  toggle();
#endif
}

} // namespace

void setVirtualSize(int width, int height) {
  state.wantedWidth = std::max(width, 0);
  state.wantedHeight = std::max(height, 0);
  layOut();
}

void setFineHeight(int lines) { state.fineLines = std::max(lines, 0); }

void setShader(Shader shader, std::shared_ptr<void> keep) {
  state.shader = shader;
  state.fineAt = GetShaderLocation(shader, "fine");
  state.fineDrawnAt = GetShaderLocation(shader, "fineDrawn");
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
  if (state.fineDrawn) {
    const Texture2D &fine = state.fine.texture;
    RenderTexture2D both = LoadRenderTexture(fine.width, fine.height);
    EndTextureMode();
    BeginTextureMode(both);
    layPictures({0.0f, 0.0f, static_cast<float>(fine.width),
                 static_cast<float>(fine.height)});
    EndTextureMode();
    image = LoadImageFromTexture(both.texture);
    ImageFlipVertical(&image);
    UnloadRenderTexture(both);
    BeginTextureMode(state.texture);
    blendForLayer();
    return image;
  }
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

void setTargetFPS(int fps) { SetTargetFPS(std::max(fps, 0)); }

std::vector<std::string> monitorNames() {
  std::vector<std::string> names;
  for (int i = 0, count = GetMonitorCount(); i < count; i++)
    names.emplace_back(GetMonitorName(i));
  return names;
}

void setMonitor(std::optional<int> monitor) {
  if (monitor && (*monitor < 0 || *monitor >= GetMonitorCount())) {
    logger::warning << "there is no monitor " + std::to_string(*monitor) +
                           "; choosing one as if none was asked for";
    monitor.reset();
  }
  if (monitor == state.monitor)
    return; // moving a window there again would only make it flicker
  state.monitor = monitor;

  if (!isBorderless() && !isFullscreen()) {
    if (monitor)
      placeWindow(*monitor);
    return;
  }
#ifdef BEAM_HAS_GLFW
  moveCovering(targetMonitor(true));
#else
  if (monitor && isFullscreen())
    SetWindowMonitor(*monitor);
#endif
}

void setBorderless(bool borderless) {
  if (borderless == isBorderless())
    return;
  if (!borderless) {
    uncover(ToggleBorderlessWindowed);
    return;
  }
  setFullscreen(false);
  cover(ToggleBorderlessWindowed);
}

bool isBorderless() { return IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE); }

void setFullscreen(bool fullscreen) {
  if (fullscreen == isFullscreen())
    return;
  if (!fullscreen) {
    uncover(ToggleFullscreen);
    return;
  }
  setBorderless(false);
  cover(ToggleFullscreen);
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
  state.fineDrawn = false;
  state.background = background;
  if (!isVirtual()) {
    unloadTextures();
    ClearBackground(background);
    return;
  }
  fit(state.texture, state.width, state.height);
  ClearBackground(BLACK);
  BeginTextureMode(state.texture);
  state.drawing = true;
  ClearBackground(background);
}

void beginFine() {
  if (!state.drawing || state.fineLines == 0)
    return;
  if (!state.fineDrawn) {
    float shape = state.target.width / std::max(state.target.height, 1.0f);
    float width = static_cast<float>(state.fineLines) * shape;
    fit(state.fine, std::max(static_cast<int>(std::lround(width)), 1),
        state.fineLines);
  }
  EndTextureMode();
  rlSetBlendMode(RL_BLEND_ALPHA);
  BeginTextureMode(state.fine);
  if (!state.fineDrawn)
    ClearBackground(state.background);
}

void endFine() {
  if (!state.drawing || state.fineLines == 0)
    return;
  EndTextureMode();
  BeginTextureMode(state.texture);
  if (!state.fineDrawn)
    ClearBackground(BLANK); // the background is behind the fine picture now
  state.fineDrawn = true;
  blendForLayer();
}

float fineScale() {
  if (!state.drawing || state.fineLines == 0)
    return 1.0f;
  return static_cast<float>(state.fineLines) / static_cast<float>(state.height);
}

void beginOffscreen(RenderTexture2D target) {
  if (state.drawing)
    EndTextureMode();
  rlSetBlendMode(RL_BLEND_ALPHA);
  BeginTextureMode(target);
}

void endOffscreen() {
  EndTextureMode();
  if (!state.drawing)
    return;
  BeginTextureMode(state.texture);
  if (state.fineDrawn)
    blendForLayer();
}

void endDraw() {
  if (state.drawing) {
    EndTextureMode();
    state.drawing = false;
    rlSetBlendMode(RL_BLEND_ALPHA);

    if (state.hasShader) {
      if (state.fineDrawnAt >= 0) {
        float drawn = state.fineDrawn ? 1.0f : 0.0f;
        SetShaderValue(state.shader, state.fineDrawnAt, &drawn,
                       SHADER_UNIFORM_FLOAT);
      }
      BeginShaderMode(state.shader);
      if (state.fineDrawn && state.fineAt >= 0)
        SetShaderValueTexture(state.shader, state.fineAt, state.fine.texture);
      // Anything translucent left its alpha in the picture. It has been blended
      // already, so copy the colours as they are. BeginShaderMode() has drawn
      // what came before, and drawing now would forget the texture.
      rlDisableColorBlend();
      copy(state.texture.texture, state.target);
      rlDrawRenderBatchActive();
      rlEnableColorBlend();
      EndShaderMode();
    } else if (state.fineDrawn) {
      layPictures(state.target);
    } else {
      rlDrawRenderBatchActive();
      rlDisableColorBlend();
      copy(state.texture.texture, state.target);
      rlDrawRenderBatchActive();
      rlEnableColorBlend();
    }
  }
  if (!state.screenshot.empty())
    takeScreenshot();
  centreCapturedMouse();
  state.running = true;
}

void shutdown() {
  if (IsWindowReady())
    unloadTextures();
  state = {}; // drops the shader, while there still is a window to unload it from
}

} // namespace beam::screen
