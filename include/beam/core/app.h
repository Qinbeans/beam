// App.hpp
#pragma once

#include "beam/core/event.h"
#include "beam/core/manager.h"
#include "beam/scene/scene_manager.h"
#include <memory>

namespace beam {

class App {
private:
  std::string title;
  int width;
  int height;
  int targetFPS;
  std::shared_ptr<Event> rootEvent;
  std::shared_ptr<SceneManager> sceneManager;
  SharedManager manager;

public:
  App(const std::string &windowTitle, int windowWidth, int windowHeight,
      int fps, bool fullscreen = false, bool resizable = false);
  ~App();

  Event &getEvent();
  SceneManager &getSceneManager();
  void init();
  /**
   * @brief Run the game loop until the window closes, then release the tree
   * (see release()).
   */
  void run();

  /// @brief Run the game loop until the window closes, and release nothing.
  void runLoop();

  /**
   * @brief Drop every node, scene and callback the app holds (see
   * Node::release()). run() does this itself once the loop ends; after it,
   * the app has nothing left to draw.
   */
  void release();

  // getters
  SharedManager getManager() const;
};

} // namespace beam
