#pragma once

#include "beam/core/asset.h"
#include "beam/core/screen.h"
#include <any>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <utility>

namespace beam {

class Manager {
private:
  std::unordered_map<std::string, std::unique_ptr<Asset>> assets;
  std::unordered_map<std::string, std::any> states;
  Color bg;
  bool isclosed;
  // Whether this Manager opened the audio device, and so has to close it.
  bool ownsAudioDevice;

  // Helper template to map raylib types to asset types
  template <typename T> struct AssetTypeMap {
    using type = void; // Default case
  };

public:
  Manager() : bg(RAYWHITE), isclosed(false), ownsAudioDevice(false) {}

  // Manager owns Assets via unique_ptr and is always shared through
  // SharedManager; deleting these explicitly (rather than leaving them
  // implicitly deleted) keeps compilers from having to instantiate the
  // asset map's copy constructor just to determine copyability.
  Manager(const Manager &) = delete;
  Manager &operator=(const Manager &) = delete;

  // Starts raylib's audio device unless it is already running, whoever
  // started it. Call this *before* LoadSound()/LoadMusicStream(): raylib
  // converts to the device's sample rate while loading, so anything loaded
  // without a device comes out empty. Only audio code calls it, so apps that
  // never use audio never pay InitAudioDevice's cost.
  void ensureAudioDevice() {
    if (!IsAudioDeviceReady()) {
      InitAudioDevice();
      ownsAudioDevice = IsAudioDeviceReady();
    }
  }

  // Shuts down the audio device if ensureAudioDevice() started it.
  // A destructor body runs *before* member destruction, so `assets` (which
  // may own Sound/Music resources whose dtors call UnloadSound/
  // UnloadMusicStream) is cleared explicitly here first, ensuring every
  // audio asset is unloaded while the device is still open.
  ~Manager() {
    assets.clear();
    if (ownsAudioDevice) {
      CloseAudioDevice();
    }
  }

  bool hasAsset(const std::string &name) {
    return !assets.empty() && assets.find(name) != assets.end();
  }

  // Drop an asset from the registry, which destroys it -- for a mesh, texture
  // or the like that means its GPU memory is released there and then. Anything
  // still holding the raylib value it handed out (a Mesh3D drawing that mesh,
  // say) is left pointing at freed memory, so detach such users first.
  //
  // Returns whether there was anything under `name`.
  bool removeAsset(const std::string &name) { return assets.erase(name) > 0; }

  template <typename T> T &getAsset(const std::string &name) {
    auto it = assets.find(name);
    if (it == assets.end()) {
      throw std::runtime_error("Asset not found: " + name);
    }

    if constexpr (std::is_same_v<T, Image>) {
      auto *asset = it->second->asImage();
      if (!asset)
        throw std::runtime_error("Asset is not an Image");
      return asset->data;
    } else if constexpr (std::is_same_v<T, Texture2D>) {
      auto *asset = it->second->asTexture();
      if (!asset)
        throw std::runtime_error("Asset is not a Texture2D");
      return asset->data;
    } else if constexpr (std::is_same_v<T, Font>) {
      auto *asset = it->second->asFont();
      if (!asset)
        throw std::runtime_error("Asset is not a Font");
      return asset->data;
    } else if constexpr (std::is_same_v<T, Sound>) {
      auto *asset = it->second->asSound();
      if (!asset)
        throw std::runtime_error("Asset is not a Sound");
      return asset->data;
    } else if constexpr (std::is_same_v<T, Music>) {
      auto *asset = it->second->asMusic();
      if (!asset)
        throw std::runtime_error("Asset is not a Music");
      return asset->data;
    } else if constexpr (std::is_same_v<T, Mesh>) {
      auto *asset = it->second->asMesh();
      if (!asset)
        throw std::runtime_error("Asset is not a Mesh");
      return asset->data;
    } else if constexpr (std::is_same_v<T, Material>) {
      auto *asset = it->second->asMaterial();
      if (!asset)
        throw std::runtime_error("Asset is not a Material");
      return asset->data;
    } else if constexpr (std::is_same_v<T, Model>) {
      auto *asset = it->second->asModel();
      if (!asset)
        throw std::runtime_error("Asset is not a Model");
      return asset->data;
    } else {
      static_assert(always_false<T>::value, "Unsupported asset type");
    }
  }

  template <typename T> void setAsset(const std::string &name, T asset) {
    if constexpr (std::is_same_v<T, Image>) {
      assets[name] = std::make_unique<ImageAsset>(asset);
    } else if constexpr (std::is_same_v<T, Texture2D>) {
      assets[name] = std::make_unique<TextureAsset>(asset);
    } else if constexpr (std::is_same_v<T, Font>) {
      assets[name] = std::make_unique<FontAsset>(asset);
    } else if constexpr (std::is_same_v<T, Sound>) {
      ensureAudioDevice();
      assets[name] = std::make_unique<SoundAsset>(asset);
    } else if constexpr (std::is_same_v<T, Music>) {
      ensureAudioDevice();
      assets[name] = std::make_unique<MusicAsset>(asset);
    } else if constexpr (std::is_same_v<T, Mesh>) {
      assets[name] = std::make_unique<MeshAsset>(asset);
    } else if constexpr (std::is_same_v<T, Material>) {
      assets[name] = std::make_unique<MaterialAsset>(asset);
    } else if constexpr (std::is_same_v<T, Model>) {
      assets[name] = std::make_unique<ModelAsset>(asset);
    } else {
      static_assert(always_false<T>::value, "Unsupported asset type");
    }
  }

  template <typename T> T &getState(const std::string &name) {
    return std::any_cast<T &>(states[name]);
  }

  template <typename T> void setState(const std::string &name, T value) {
    states[name] = value;
  }

  // Model animation clips are a pointer+count pair (raylib's
  // LoadModelAnimations returns a heap array), not a single copyable
  // raylib value struct, so they don't fit the getAsset<T>/setAsset<T>
  // pattern used above and get their own accessors instead.
  void setAnimations(const std::string &name, ModelAnimation *animations,
                      int count) {
    assets[name] = std::make_unique<ModelAnimationAsset>(animations, count);
  }

  ModelAnimation *getAnimations(const std::string &name, int &count) {
    auto it = assets.find(name);
    if (it == assets.end()) {
      throw std::runtime_error("Asset not found: " + name);
    }
    auto *asset = it->second->asModelAnimation();
    if (!asset)
      throw std::runtime_error("Asset is not a ModelAnimation set");
    count = asset->count;
    return asset->data;
  }

  void close() { isclosed = true; }
  bool closed() const { return isclosed; }

  void setBackgroundColor(Color color) { bg = color; }
  Color getBackgroundColor() const { return bg; }

  // The size of what is drawn to, which is the virtual size if one is set.
  int getScreenWidth() const { return screen::width(); }
  int getScreenHeight() const { return screen::height(); }
  int getWindowWidth() const { return GetRenderWidth(); }
  int getWindowHeight() const { return GetRenderHeight(); }
  int getFPS() const { return GetFPS(); }
  bool isWindowResized() const { return IsWindowResized(); }
  bool isWindowFocused() const { return IsWindowFocused(); }

  // The picture and the window; see screen.h for all of these.
  void setVirtualSize(int width, int height) {
    screen::setVirtualSize(width, height);
  }
  void setFineHeight(int lines) { screen::setFineHeight(lines); }
  void setScreenShader(Shader shader, std::shared_ptr<void> keep = nullptr) {
    screen::setShader(shader, std::move(keep));
  }
  void resetScreenShader() { screen::resetShader(); }
  void saveScreenshot(const std::string &path) { screen::saveScreenshot(path); }
  void setTargetFPS(int fps) { screen::setTargetFPS(fps); }
  std::vector<std::string> monitorNames() const {
    return screen::monitorNames();
  }
  void setMonitor(std::optional<int> monitor) { screen::setMonitor(monitor); }
  void setBorderless(bool borderless) { screen::setBorderless(borderless); }
  bool isBorderless() const { return screen::isBorderless(); }
  void setFullscreen(bool fullscreen) { screen::setFullscreen(fullscreen); }
  bool isFullscreen() const { return screen::isFullscreen(); }

  // Empty without a window.
  std::string getGraphicsCardName() const { return screen::graphicsCardName(); }
  std::string getGraphicsVendor() const { return screen::graphicsVendor(); }
  std::string getOpenGLVersion() const { return screen::openGLVersion(); }

  // Input handling methods
  int getKeyPressed() const { return GetKeyPressed(); }
  char getCharPressed() const { return GetCharPressed(); }
  int getMouseX() const { return GetMouseX(); }
  int getMouseY() const { return GetMouseY(); }
  void setMouseCaptured(bool captured) { screen::setMouseCaptured(captured); }
  bool isMouseCaptured() const { return screen::isMouseCaptured(); }
  Vector2 getMouseDelta() const { return screen::mouseDelta(); }
  // Notches turned since the last frame; positive is away from the user.
  float getMouseWheel() const { return GetMouseWheelMove(); }

  bool isMouseButtonDown(int button) const { return IsMouseButtonDown(button); }
  bool isMouseButtonPressed(int button) const {
    return IsMouseButtonPressed(button);
  }
  bool isMouseButtonReleased(int button) const {
    return IsMouseButtonReleased(button);
  }

  bool isKeyDown(int key) const { return IsKeyDown(key); }
  bool isKeyPressed(int key) const { return IsKeyPressed(key); }
  bool isKeyReleased(int key) const { return IsKeyReleased(key); }

private:
  template <typename T> struct always_false : std::false_type {};
};

} // namespace beam

using SharedManager = std::shared_ptr<beam::Manager>;