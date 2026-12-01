

// SceneManager.hpp
#pragma once

#include "beam/core/manager.h"
#include "beam/scene/scene.h"
#include <unordered_map>

namespace beam {

class SceneManager : public Node {
private:
  std::unordered_map<std::string, std::shared_ptr<Scene>> scenes;
  std::shared_ptr<Scene> currentScene;

public:
  explicit SceneManager(const std::string &name = "SceneManager");

  template <typename T> SceneManager &operator<<(std::shared_ptr<T> child) {
    static_assert(std::is_base_of<Scene, T>::value,
                  "Child must be derived from Scene");
    scenes[child->getName()] = child;
    child->setParent(shared_from_this());
    return *this;
  }

  void init(SharedManager) override;
  void update(float deltaTime, SharedManager) override;
  void draw(SharedManager) override;

  /// @brief Drop every scene, and the scenes' children (see Node::release).
  void release() override {
    Node::release();
    for (auto &[name, scene] : scenes) {
      if (scene) {
        scene->release();
      }
    }
    scenes.clear();
    currentScene.reset();
  }

  void switchToScene(const std::string &name, SharedManager);
  std::shared_ptr<Scene> getCurrentScene() const;
  std::shared_ptr<Scene> getScene(const std::string &name) const;
};

} // namespace beam
