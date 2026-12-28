
// App.cpp
#include "beam/core/app.h"
#include "beam/core/manager.h"
#include "beam/core/screen.h"
#include "raylib.h"
#include <memory>

namespace beam {

App::App(const std::string &windowTitle, int windowWidth, int windowHeight,
         int fps, bool fullscreen, bool resizable)
    : title(windowTitle), width(windowWidth), height(windowHeight),
      targetFPS(fps) {
  if (resizable) {
    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
  }
  InitWindow(width, height, title.c_str());
  SetTargetFPS(targetFPS);

  if (fullscreen) {
    screen::setFullscreen(true);
  }

  SetExitKey(KEY_NULL);

  rootEvent = std::make_shared<Event>("Root");
  sceneManager = std::make_shared<SceneManager>();
  manager = std::make_shared<Manager>();
  *rootEvent << sceneManager;
}

App::~App() {
  screen::shutdown();
  CloseWindow();
}

void App::init() { rootEvent->init(manager); }

Event &App::getEvent() { return *rootEvent; }

SceneManager &App::getSceneManager() { return *sceneManager; }

void App::run() {
  runLoop();
  release();
}

void App::runLoop() {
  while (!WindowShouldClose() && !manager->closed()) {
    float deltaTime = GetFrameTime();
    screen::beginFrame();

    // Update
    rootEvent->update(deltaTime, manager);

    // Draw
    BeginDrawing();
    screen::beginDraw(manager->getBackgroundColor());

    rootEvent->draw(manager);

    screen::endDraw();
    EndDrawing();
  }
}

void App::release() { rootEvent->release(); }

SharedManager App::getManager() const { return manager; }

} // namespace beam