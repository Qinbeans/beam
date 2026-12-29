// The C++ half of the Rust bindings: a C interface over beam that Rust can call.
//
// The per-class functions are generated from objects.api into objects.inc,
// included at the end. What is written out here is what cannot be a one-line
// forward: ownership, callbacks, errors, and the checks that let the Rust side
// offer beam as a safe API.
//
// Conventions:
//  - A node is passed as a `NodePtr *`, a heap-allocated shared_ptr that Rust
//    owns (beam_node_free). A Manager likewise.
//  - Anything that can fail returns whether it succeeded and writes its result
//    through a trailing `out`. No exception may cross into Rust.
//  - A panic in a Rust callback comes back as `false`, is carried through
//    beam's frames as a CallbackPanic, and resumes once back in Rust.

#include <algorithm>
#include <atomic>
#include <map>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "beam/core/app.h"
#include "beam/core/event.h"
#include "beam/core/logger.h"
#include "beam/core/manager.h"
#include "beam/core/node.h"
#include "beam/core/screen.h"
#include "beam/core/websocket_client.h"
#include "beam/objects/audio_source.h"
#include "beam/objects/button.h"
#include "beam/objects/camera2d.h"
#include "beam/objects/camera3d.h"
#include "beam/objects/checkbox.h"
#include "beam/objects/color_bar_alpha.h"
#include "beam/objects/color_bar_hue.h"
#include "beam/objects/color_panel.h"
#include "beam/objects/color_picker.h"
#include "beam/objects/combo_box.h"
#include "beam/objects/cube3d.h"
#include "beam/objects/dropdown_box.h"
#include "beam/objects/dummy_rec.h"
#include "beam/objects/frame.h"
#include "beam/objects/game_object.h"
#include "beam/objects/grid.h"
#include "beam/objects/group_box.h"
#include "beam/objects/input.h"
#include "beam/objects/label_button.h"
#include "beam/objects/line.h"
#include "beam/objects/list_view.h"
#include "beam/objects/mesh3d.h"
#include "beam/objects/message_box.h"
#include "beam/objects/model3d.h"
#include "beam/objects/music_player.h"
#include "beam/objects/object3d.h"
#include "beam/objects/progress_bar.h"
#include "beam/objects/scroll_panel.h"
#include "beam/objects/slider.h"
#include "beam/objects/slider_bar.h"
#include "beam/objects/spinner.h"
#include "beam/objects/sprite.h"
#include "beam/objects/status_bar.h"
#include "beam/objects/tab_bar.h"
#include "beam/objects/text.h"
#include "beam/objects/text_input_box.h"
#include "beam/objects/tilemap.h"
#include "beam/objects/toggle.h"
#include "beam/objects/toggle_group.h"
#include "beam/objects/toggle_slider.h"
#include "beam/objects/value_box.h"
#include "beam/objects/value_box_float.h"
#include "beam/objects/view3d.h"
#include "beam/objects/window_box.h"
#include "beam/scene/scene.h"
#include "beam/scene/scene_manager.h"

// After raylib.h, which defines RL_MATRIX_TYPE (see python/src/bindings.cpp).
#include "raygui.h"
#include "rlgl.h"

using NodePtr = std::shared_ptr<beam::Node>;
using beam::Padding;

// rust/src/types.rs declares these by hand.
static_assert(sizeof(Vector2) == 8 && sizeof(Vector3) == 12 && sizeof(Color) == 4);
static_assert(sizeof(Rectangle) == 16 && sizeof(Padding) == 16 && sizeof(Matrix) == 64);
static_assert(sizeof(BoundingBox) == 24 && sizeof(Ray) == 24 && sizeof(RayCollision) == 32);

namespace shim {

// -- errors -------------------------------------------------------------------

struct CallbackPanic : std::exception {
  const char *what() const noexcept override { return "a Rust callback panicked"; }
};

thread_local std::string lastError;

template <typename F> bool guard(F &&body) {
  try {
    body();
    return true;
  } catch (const std::exception &e) {
    lastError = e.what();
  } catch (...) {
    lastError = "unknown C++ exception";
  }
  return false;
}

// -- the window ---------------------------------------------------------------

// raylib keeps one window in global state, and its GL context belongs to the
// thread that opened it. Calling into GL without it is a crash rather than an
// error, so everything that gets there checks first.
std::atomic<bool> appOpen{false};
std::atomic<std::thread::id> windowThread;
// Which window a GPU handle was made with; handles are meaningless in the next.
std::atomic<unsigned> windowGeneration{0};
std::weak_ptr<beam::Manager> currentManager;

bool windowUsable() {
  return appOpen && windowThread.load() == std::this_thread::get_id() && IsWindowReady();
}

void requireWindow() {
  if (!windowUsable())
    throw std::runtime_error(
        "this needs an open window: create the App first, keep it alive, and "
        "stay on its thread");
}

void requireFile(const std::string &path) {
  if (!FileExists(path.c_str()))
    throw std::runtime_error("no such file: " + path);
}

// The device has to be open before a sound is loaded, see
// Manager::ensureAudioDevice(). Not being able to open one is an error here.
void requireAudio(const SharedManager &manager) {
  manager->ensureAudioDevice();
  if (!IsAudioDeviceReady())
    throw std::runtime_error("could not open an audio device");
}

// -- strings ------------------------------------------------------------------

struct Str {
  const char *data;
  size_t len;
  std::string str() const { return std::string(data, len); }
  // Optional strings are passed with a null `data`.
  std::optional<std::string> optional() const {
    return data ? std::optional<std::string>(str()) : std::nullopt;
  }
};

std::vector<std::string> strings(const Str *items, size_t count) {
  std::vector<std::string> out;
  out.reserve(count);
  for (size_t i = 0; i < count; i++)
    out.push_back(items[i].str());
  return out;
}

// -- callbacks ----------------------------------------------------------------

// A boxed Rust closure. One signature serves every kind of callback; each uses
// the arguments it needs and ignores the rest.
struct RawCallback {
  void *data;
  bool (*call)(void *data, const NodePtr *self, const SharedManager *manager,
               float delta, int index);
  void (*drop)(void *data);
};

template <typename Raw> std::shared_ptr<Raw> own(Raw raw) {
  return std::shared_ptr<Raw>(new Raw(raw), [](Raw *r) {
    r->drop(r->data);
    delete r;
  });
}

using Callback = std::shared_ptr<RawCallback>;

// By value: the callback may replace itself, which destroys the std::function
// it was called from. The copy keeps the closure alive until it has returned.
void invoke(Callback callback, NodePtr self, SharedManager manager,
            float delta = 0.0f, int index = 0) {
  if (!callback->call(callback->data, &self, &manager, delta, index))
    throw CallbackPanic();
}

template <typename T> auto eventCallback(RawCallback raw) {
  return [callback = own(raw)](T *self, SharedManager manager) {
    invoke(callback, self->shared_from_this(), manager);
  };
}
template <typename T> auto updateCallback(RawCallback raw) {
  return [callback = own(raw)](float delta, T *self, SharedManager manager) {
    invoke(callback, self->shared_from_this(), manager, delta);
  };
}
template <typename T> auto buttonCallback(RawCallback raw) {
  return [callback = own(raw)](T *self, SharedManager manager, int index) {
    invoke(callback, self->shared_from_this(), manager, 0.0f, index);
  };
}

// -- nodes --------------------------------------------------------------------

// Rust's types guarantee the node behind the pointer is a T.
template <typename T> T &as(const NodePtr *node) { return static_cast<T &>(**node); }

template <typename T, typename... Args> NodePtr *make(Args &&...args) {
  return new NodePtr(std::make_shared<T>(std::forward<Args>(args)...));
}

// beam's containers walk a std::vector of children while calling back into user
// code, and appending to it from there would invalidate the walk. Spawning
// something from an update callback is what games do, so hold such additions
// back until the walk is over.
template <typename Base, typename Child> class Container : public Base {
public:
  using Base::Base;

  void init(SharedManager manager) override {
    walk([&] { Base::init(manager); });
  }
  void update(float delta, SharedManager manager) override {
    walk([&] { Base::update(delta, manager); });
  }
  void draw(SharedManager manager) override {
    walk([&] { Base::draw(manager); });
  }
  void release() override {
    if (walking > 0) {
      releasing = true;
      return;
    }
    walk([&] {
      Base::release();
      pending.clear();
    });
  }

  void add(std::shared_ptr<Child> child) {
    if (walking > 0)
      pending.push_back(std::move(child));
    else
      static_cast<Base &>(*this) << child;
  }

  // Camera3D only. It copes with removal during a walk, but would destroy a
  // child nothing else owns in the middle of that child's own update.
  bool removeChild(const std::shared_ptr<Child> &child) {
    auto it = std::find(pending.begin(), pending.end(), child);
    if (it != pending.end()) {
      pending.erase(it);
      return true;
    }
    if (walking > 0)
      removed.push_back(child);
    return Base::remove(child);
  }

private:
  template <typename F> void walk(F &&body) {
    NodePtr self = this->shared_from_this();
    {
      struct Depth {
        int &depth;
        explicit Depth(int &d) : depth(d) { ++depth; }
        ~Depth() { --depth; }
      } depth(walking);
      body();
    }
    if (walking > 0)
      return;
    for (auto &child : std::exchange(pending, {}))
      static_cast<Base &>(*this) << child;
    std::exchange(removed, {});
    if (std::exchange(releasing, false))
      release();
  }

  int walking = 0;
  bool releasing = false;
  std::vector<std::shared_ptr<Child>> pending;
  std::vector<std::shared_ptr<Child>> removed;
};

using RustEvent = Container<beam::Event, beam::Node>;

// What a behavior's callback is asked to do, passed as its `index`.
enum Hook { HOOK_INIT, HOOK_UPDATE, HOOK_DRAW, HOOK_ENTER, HOOK_EXIT };

// A Node or Scene whose overridable methods are implemented in Rust, the
// counterpart of the trampolines in python/src/bindings.cpp.
template <typename Base> class WithBehavior : public Base {
public:
  WithBehavior(const std::string &name, Callback behavior)
      : Base(name), behavior(std::move(behavior)) {}

  void init(SharedManager manager) override {
    if (!hook(HOOK_INIT, manager))
      Base::init(manager);
  }
  void update(float delta, SharedManager manager) override {
    if (!hook(HOOK_UPDATE, manager, delta))
      Base::update(delta, manager);
  }
  void draw(SharedManager manager) override {
    if (!hook(HOOK_DRAW, manager))
      Base::draw(manager);
  }
  void release() override {
    Base::release();
    std::exchange(behavior, nullptr);
  }

protected:
  bool hook(Hook which, const SharedManager &manager, float delta = 0.0f) {
    if (!behavior)
      return false;
    invoke(behavior, this->shared_from_this(), manager, delta, which);
    return true;
  }

private:
  Callback behavior;
};

using RustNode = WithBehavior<beam::Node>;
using SceneBase = Container<beam::Scene, beam::Node>;

class RustScene : public WithBehavior<SceneBase> {
public:
  using WithBehavior::WithBehavior;
  void onEnter(SharedManager manager) override { hook(HOOK_ENTER, manager); }
  void onExit(SharedManager manager) override { hook(HOOK_EXIT, manager); }
};

// Switching scenes calls on_exit on the scene being left. Done from within that
// scene's own update, that would re-enter a behavior Rust holds `&mut`, so what
// happens during a pass over the scenes takes effect when the pass is done.
class RustSceneManager : public beam::SceneManager {
public:
  using SceneManager::SceneManager;

  void init(SharedManager manager) override {
    pass([&] { SceneManager::init(manager); });
  }
  void update(float delta, SharedManager manager) override {
    pass([&] { SceneManager::update(delta, manager); });
  }
  void draw(SharedManager manager) override {
    pass([&] { SceneManager::draw(manager); });
  }
  void release() override {
    if (busy) {
      queue.push_back({});
      return;
    }
    pass([&] {
      SceneManager::release();
      queue.clear();
    });
  }

  void add(std::shared_ptr<beam::Scene> scene) {
    queue.push_back({std::move(scene), "", nullptr});
    if (!busy)
      pass([] {});
  }

  bool switchTo(const std::string &name, SharedManager manager) {
    if (!find(name))
      return false;
    queue.push_back({nullptr, name, std::move(manager)});
    if (!busy)
      pass([] {});
    return true;
  }

  std::shared_ptr<beam::Scene> find(const std::string &name) const {
    for (auto it = queue.rbegin(); it != queue.rend(); ++it)
      if (it->scene && it->scene->getName() == name)
        return it->scene;
    return getScene(name);
  }

private:
  struct Change {
    std::shared_ptr<beam::Scene> scene; // to add, or else
    std::string name;                   // to switch to, given
    SharedManager manager;              // this; if neither, release everything
  };

  template <typename F> void pass(F &&body) {
    if (busy)
      return body();
    NodePtr self = shared_from_this();
    struct Busy {
      bool &flag;
      explicit Busy(bool &f) : flag(f) { flag = true; }
      ~Busy() { flag = false; }
    } guard(busy);
    body();
    while (!queue.empty()) {
      Change change = std::move(queue.front());
      queue.erase(queue.begin());
      if (change.scene) {
        *this << change.scene;
      } else if (!change.manager) {
        SceneManager::release();
      } else {
        // Held here: on_exit might add a new scene under the same name.
        auto leaving = getCurrentScene();
        switchToScene(change.name, change.manager);
      }
    }
  }

  bool busy = false;
  std::vector<Change> queue;
};

// Nodes that keep raylib values out of the Manager's registry, which point into
// memory the registry owns. Keep it alive as long as they are.
template <typename Base> class WithManager : public Base {
public:
  template <typename... Args>
  explicit WithManager(SharedManager manager, Args &&...args)
      : Base(manager, std::forward<Args>(args)...), manager(manager) {}
  void requireSame(const SharedManager &other) const {
    if (other != manager)
      throw std::runtime_error("this node was created with a different Manager");
  }

protected:
  SharedManager manager;
};

class RustModel3D : public WithManager<beam::Model3D> {
public:
  using WithManager::WithManager;
  // Animating re-uploads vertices.
  void update(float delta, SharedManager m) override {
    requireWindow();
    Model3D::update(delta, m);
  }
};

struct ShaderHandle {
  Shader data;
  unsigned generation = windowGeneration;
  explicit ShaderHandle(Shader shader) : data(shader) {}
  ShaderHandle(const ShaderHandle &) = delete;
  ShaderHandle &operator=(const ShaderHandle &) = delete;
  ~ShaderHandle() {
    if (windowUsable() && generation == windowGeneration)
      UnloadShader(data);
  }
};
using ShaderPtr = std::shared_ptr<ShaderHandle>;

class RustMesh3D : public WithManager<beam::Mesh3D> {
public:
  RustMesh3D(SharedManager manager, const std::string &name, const std::string &key,
             Mesh mesh, Vector3 position)
      : WithManager(manager, name, key, mesh, position), user(manager.get(), key) {}

  // setMesh destroys the mesh it displaces. Another node drawing the same key
  // would be left with a dangling copy, so refuse.
  void replaceMesh(const SharedManager &m, const std::string &key, Mesh mesh) {
    requireSame(m);
    int own = user.key.second == key ? 1 : 0;
    auto it = User::counts().find({m.get(), key});
    if (it != User::counts().end() && it->second > own)
      throw std::runtime_error("another Mesh3D is still drawing the mesh cached as '" +
                               key + "'");
    setMesh(m, key, mesh);
    user = User(m.get(), key);
  }

  void useMesh(const SharedManager &m, const std::string &key) {
    requireSame(m);
    // Setting the mesh a key already holds just switches to it.
    setMesh(m, key, m->getAsset<Mesh>(key + "Mesh"));
    user = User(m.get(), key);
  }

  void useShader(ShaderPtr next) {
    setShader(next ? next->data : Shader{rlGetShaderIdDefault(), rlGetShaderLocsDefault()});
    shader = std::move(next);
  }

private:
  // Counts the nodes drawing each cached mesh.
  struct User {
    using Key = std::pair<beam::Manager *, std::string>;
    static std::map<Key, int> &counts() {
      // Never destroyed, so it outlasts any node.
      static thread_local auto *map = new std::map<Key, int>();
      return *map;
    }
    Key key;
    User(beam::Manager *manager, const std::string &name) : key(manager, name) {
      ++counts()[key];
    }
    User(const User &) = delete;
    User &operator=(User &&other) {
      std::swap(key, other.key);
      return *this;
    }
    ~User() {
      auto it = counts().find(key);
      if (--it->second == 0)
        counts().erase(it);
    }
  };
  User user;
  ShaderPtr shader;
};

// ~TileMap unloads its texture unconditionally, which crashes once the window
// has gone. The texture went with the window; leak what little is left.
NodePtr *adoptTileMap(beam::TileMap *map) {
  unsigned generation = windowGeneration;
  return new NodePtr(map, [generation](beam::TileMap *m) {
    m->release();
    if (generation == windowGeneration && (generation == 0 || windowUsable()))
      delete m;
  });
}

struct RawRandomizer {
  void *data;
  bool (*call)(void *data, int x, int y, float worldX, float worldY, int *out);
  void (*drop)(void *data);
};

beam::TileRandomizerFunc randomizerCallback(RawRandomizer raw) {
  return [shared = own(raw)](int x, int y, float worldX, float worldY) {
    auto callback = shared;
    int tile = 0;
    if (!callback->call(callback->data, x, y, worldX, worldY, &tile))
      throw CallbackPanic();
    return tile;
  };
}

// -- app ----------------------------------------------------------------------

struct RustApp {
  beam::App app;
  // App's own root and SceneManager are plain engine types, so hang guarded
  // ones underneath and use those instead. Same order of update as App's own:
  // the scenes, then whatever was added to the root event.
  std::shared_ptr<RustEvent> root = std::make_shared<RustEvent>("Root");
  std::shared_ptr<RustSceneManager> scenes = std::make_shared<RustSceneManager>();
  bool running = false;

  RustApp(const std::string &title, int width, int height, int fps, bool resizable)
      : app(title, width, height, fps, /*fullscreen=*/false, resizable) {
    attach();
  }

  void attach() {
    app.getEvent() << root;
    root->add(scenes);
  }

  template <typename F> void run(F &&body) {
    if (running)
      throw std::runtime_error("the App is already running");
    struct Running {
      bool &flag;
      explicit Running(bool &f) : flag(f) { flag = true; }
      ~Running() { flag = false; }
    } guard(running);
    requireWindow();
    body();
  }
};

// -- assets -------------------------------------------------------------------

template <typename T> struct Resource {
  T data;
  bool owned;
  unsigned generation = windowGeneration;
};

bool canUnload(const Resource<Image> &) { return true; }
bool canUnload(const Resource<Sound> &) { return IsAudioDeviceReady(); }
bool canUnload(const Resource<Music> &) { return IsAudioDeviceReady(); }
template <typename T> bool canUnload(const Resource<T> &r) {
  return windowUsable() && r.generation == windowGeneration;
}

template <typename T, typename Unload> void freeResource(Resource<T> *r, Unload unload) {
  if (r->owned && canUnload(*r))
    unload(r->data);
  delete r;
}

template <typename T> void setResource(const SharedManager &m, Str name, Resource<T> *r) {
  std::string key = name.str();
  if (m->hasAsset(key))
    throw std::runtime_error("there already is an asset named '" + key + "'");
  if (r->generation != windowGeneration)
    throw std::runtime_error("this asset belongs to a window that has been closed");
  m->setAsset<T>(key, r->data);
  r->owned = false;
}

template <typename T>
Resource<T> *checked(T value, bool valid, const std::string &what) {
  if (!valid)
    throw std::runtime_error("could not load " + what);
  return new Resource<T>{value, true};
}

template <typename T> T *cloneArray(const T *source, size_t count) {
  if (!source)
    return nullptr;
  // UnloadMesh frees these with raylib's allocator.
  size_t bytes = count * sizeof(T);
  auto *copy = static_cast<T *>(MemAlloc(static_cast<unsigned int>(bytes)));
  std::copy(source, source + count, copy);
  return copy;
}

} // namespace shim
using namespace shim;

extern "C" {

// -- strings and errors -------------------------------------------------------

Str beam_last_error() { return {lastError.data(), lastError.size()}; }

Str beam_string_get(const std::string *s) { return {s->data(), s->size()}; }
void beam_string_free(std::string *s) { delete s; }
size_t beam_strings_len(const std::vector<std::string> *v) { return v->size(); }
Str beam_strings_get(const std::vector<std::string> *v, size_t i) {
  return {(*v)[i].data(), (*v)[i].size()};
}
void beam_strings_free(std::vector<std::string> *v) { delete v; }

// -- Node ---------------------------------------------------------------------

NodePtr *beam_node_clone(const NodePtr *self) { return new NodePtr(*self); }
void beam_node_free(NodePtr *self) { delete self; }
bool beam_node_same(const NodePtr *a, const NodePtr *b) { return *a == *b; }

bool beam_node_new(Str name, const RawCallback *behavior, NodePtr **out) {
  return guard([&] {
    *out = behavior ? make<RustNode>(name.str(), own(*behavior))
                    : make<beam::Node>(name.str());
  });
}
bool beam_node_init(const NodePtr *self, const SharedManager *m) {
  return guard([&] { (*self)->init(*m); });
}
bool beam_node_update(const NodePtr *self, float delta, const SharedManager *m) {
  return guard([&] { (*self)->update(delta, *m); });
}
bool beam_node_draw(const NodePtr *self, const SharedManager *m) {
  return guard([&] {
    requireWindow();
    (*self)->draw(*m);
  });
}
void beam_node_set_position(const NodePtr *self, float x, float y) {
  (*self)->setPosition(x, y);
}
void beam_node_set_active(const NodePtr *self, bool active) { (*self)->setActive(active); }
void beam_node_set_parent(const NodePtr *self, const NodePtr *parent) {
  (*self)->setParent(*parent);
}
Vector2 beam_node_get_position(const NodePtr *self) { return (*self)->getPosition(); }
bool beam_node_is_active(const NodePtr *self) { return (*self)->isActive(); }
Str beam_node_get_name(const NodePtr *self) {
  const std::string &name = (*self)->getName();
  return {name.data(), name.size()};
}
NodePtr *beam_node_get_parent(const NodePtr *self) {
  NodePtr parent = (*self)->getParent().lock();
  return parent ? new NodePtr(std::move(parent)) : nullptr;
}

// -- Event --------------------------------------------------------------------

bool beam_event_is(const NodePtr *self) {
  return dynamic_cast<RustEvent *>(self->get()) != nullptr;
}
bool beam_event_new(Str name, NodePtr **out) {
  return guard([&] { *out = make<RustEvent>(name.str()); });
}
bool beam_event_add(const NodePtr *self, const NodePtr *child) {
  return guard([&] { as<RustEvent>(self).add(*child); });
}

// -- Scene --------------------------------------------------------------------

bool beam_scene_is(const NodePtr *self) {
  return dynamic_cast<RustScene *>(self->get()) != nullptr;
}
bool beam_scene_new(Str name, const RawCallback *behavior, NodePtr **out) {
  return guard([&] {
    *out = make<RustScene>(name.str(), behavior ? own(*behavior) : nullptr);
  });
}
bool beam_scene_add(const NodePtr *self, const NodePtr *child) {
  return guard([&] { as<RustScene>(self).add(*child); });
}
// Qualified, so these reach the engine's implementation and not the behavior.
bool beam_scene_init_children(const NodePtr *self, const SharedManager *m) {
  return guard([&] { as<RustScene>(self).SceneBase::init(*m); });
}
bool beam_scene_update_children(const NodePtr *self, float delta, const SharedManager *m) {
  return guard([&] { as<RustScene>(self).SceneBase::update(delta, *m); });
}
bool beam_scene_draw_children(const NodePtr *self, const SharedManager *m) {
  return guard([&] {
    requireWindow();
    as<RustScene>(self).SceneBase::draw(*m);
  });
}
bool beam_scene_on_enter(const NodePtr *self, const SharedManager *m) {
  return guard([&] { as<RustScene>(self).onEnter(*m); });
}
bool beam_scene_on_exit(const NodePtr *self, const SharedManager *m) {
  return guard([&] { as<RustScene>(self).onExit(*m); });
}

// -- SceneManager -------------------------------------------------------------

bool beam_scene_manager_is(const NodePtr *self) {
  return dynamic_cast<RustSceneManager *>(self->get()) != nullptr;
}
bool beam_scene_manager_new(Str name, NodePtr **out) {
  return guard([&] { *out = make<RustSceneManager>(name.str()); });
}
bool beam_scene_manager_add(const NodePtr *self, const NodePtr *scene) {
  return guard([&] {
    as<RustSceneManager>(self).add(std::static_pointer_cast<beam::Scene>(*scene));
  });
}
bool beam_scene_manager_switch(const NodePtr *self, Str name, const SharedManager *m,
                               bool *out) {
  return guard([&] { *out = as<RustSceneManager>(self).switchTo(name.str(), *m); });
}
NodePtr *beam_scene_manager_current(const NodePtr *self) {
  auto scene = as<RustSceneManager>(self).getCurrentScene();
  return scene ? new NodePtr(scene) : nullptr;
}
NodePtr *beam_scene_manager_find(const NodePtr *self, Str name) {
  auto scene = as<RustSceneManager>(self).find(name.str());
  return scene ? new NodePtr(scene) : nullptr;
}

// -- App ----------------------------------------------------------------------

bool beam_app_new(Str title, int width, int height, int fps, bool fullscreen,
                  bool resizable, RustApp **out) {
  return guard([&] {
    if (appOpen.exchange(true))
      throw std::runtime_error("another App is still open");
    windowThread = std::this_thread::get_id();
    ++windowGeneration;
    auto *app = new RustApp(title.str(), width, height, fps, resizable);
    // On failure ~App would close a window that never opened; leak it instead.
    if (!IsWindowReady()) {
      appOpen = false;
      throw std::runtime_error("could not open a window");
    }
    if (fullscreen)
      beam::screen::setFullscreen(true);
    currentManager = app->app.getManager();
    *out = app;
  });
}
void beam_app_free(RustApp *self) {
  // ~App closes the window before its members go; free the tree while the GL
  // context is still there.
  self->app.release();
  self->scenes.reset();
  self->root.reset();
  delete self;
  appOpen = false;
}
bool beam_app_init(RustApp *self) {
  return guard([&] { self->run([&] { self->app.init(); }); });
}
bool beam_app_run(RustApp *self) {
  return guard([&] { self->run([&] {
    self->app.run();
    self->attach();
  }); });
}
bool beam_app_release(RustApp *self) {
  return guard([&] { self->run([&] {
    self->app.release();
    self->attach();
  }); });
}
NodePtr *beam_app_event(const RustApp *self) { return new NodePtr(self->root); }
NodePtr *beam_app_scenes(const RustApp *self) { return new NodePtr(self->scenes); }
SharedManager *beam_app_manager(const RustApp *self) {
  return new SharedManager(self->app.getManager());
}

// -- Manager ------------------------------------------------------------------

SharedManager *beam_manager_clone(const SharedManager *self) {
  return new SharedManager(*self);
}
void beam_manager_free(SharedManager *self) { delete self; }
bool beam_manager_has_asset(const SharedManager *self, Str name) {
  return (*self)->hasAsset(name.str());
}
bool beam_manager_remove_asset(const SharedManager *self, Str name) {
  return (*self)->removeAsset(name.str());
}
void beam_manager_close(const SharedManager *self) { (*self)->close(); }
bool beam_manager_closed(const SharedManager *self) { return (*self)->closed(); }
void beam_manager_set_background_color(const SharedManager *self, Color color) {
  (*self)->setBackgroundColor(color);
}
Color beam_manager_get_background_color(const SharedManager *self) {
  return (*self)->getBackgroundColor();
}
int beam_manager_get_screen_width(const SharedManager *self) { return (*self)->getScreenWidth(); }
int beam_manager_get_screen_height(const SharedManager *self) { return (*self)->getScreenHeight(); }
int beam_manager_get_window_width(const SharedManager *self) { return (*self)->getWindowWidth(); }
int beam_manager_get_window_height(const SharedManager *self) { return (*self)->getWindowHeight(); }
int beam_manager_get_fps(const SharedManager *self) { return (*self)->getFPS(); }
bool beam_manager_is_window_resized(const SharedManager *self) { return (*self)->isWindowResized(); }
int beam_manager_get_key_pressed(const SharedManager *self) { return (*self)->getKeyPressed(); }
// Manager::getCharPressed cuts the code point down to a char.
int beam_manager_get_char_pressed(const SharedManager *) { return GetCharPressed(); }
int beam_manager_get_mouse_x(const SharedManager *self) { return (*self)->getMouseX(); }
int beam_manager_get_mouse_y(const SharedManager *self) { return (*self)->getMouseY(); }
Vector2 beam_manager_get_mouse_delta(const SharedManager *self) { return (*self)->getMouseDelta(); }
float beam_manager_get_mouse_wheel(const SharedManager *self) { return (*self)->getMouseWheel(); }
bool beam_manager_is_mouse_captured(const SharedManager *self) { return (*self)->isMouseCaptured(); }
bool beam_manager_is_window_focused(const SharedManager *) { return windowUsable() && IsWindowFocused(); }
bool beam_manager_is_borderless(const SharedManager *) { return windowUsable() && beam::screen::isBorderless(); }
bool beam_manager_is_fullscreen(const SharedManager *) { return windowUsable() && beam::screen::isFullscreen(); }

// Empty without a window, or off its thread.
std::string *beam_manager_get_graphics_card_name(const SharedManager *self) {
  return new std::string(windowUsable() ? (*self)->getGraphicsCardName() : "");
}
std::string *beam_manager_get_graphics_vendor(const SharedManager *self) {
  return new std::string(windowUsable() ? (*self)->getGraphicsVendor() : "");
}
std::string *beam_manager_get_opengl_version(const SharedManager *self) {
  return new std::string(windowUsable() ? (*self)->getOpenGLVersion() : "");
}

bool beam_manager_set_mouse_captured(const SharedManager *self, bool captured) {
  return guard([&] { requireWindow(); (*self)->setMouseCaptured(captured); });
}
std::vector<std::string> *beam_manager_monitor_names(const SharedManager *self) {
  return new std::vector<std::string>(windowUsable() ? (*self)->monitorNames()
                                                     : std::vector<std::string>());
}
bool beam_manager_set_target_fps(const SharedManager *self, int fps) {
  return guard([&] { requireWindow(); (*self)->setTargetFPS(fps); });
}
// A negative monitor is none.
bool beam_manager_set_monitor(const SharedManager *self, int monitor) {
  return guard([&] {
    requireWindow();
    (*self)->setMonitor(monitor < 0 ? std::nullopt : std::optional<int>(monitor));
  });
}
bool beam_manager_set_borderless(const SharedManager *self, bool borderless) {
  return guard([&] { requireWindow(); (*self)->setBorderless(borderless); });
}
bool beam_manager_set_fullscreen(const SharedManager *self, bool fullscreen) {
  return guard([&] { requireWindow(); (*self)->setFullscreen(fullscreen); });
}
bool beam_manager_set_virtual_size(const SharedManager *self, int width, int height) {
  return guard([&] { requireWindow(); (*self)->setVirtualSize(width, height); });
}
bool beam_manager_set_fine_height(const SharedManager *self, int lines) {
  return guard([&] { requireWindow(); (*self)->setFineHeight(lines); });
}
// A null shader is none.
bool beam_manager_set_screen_shader(const SharedManager *self, const ShaderPtr *shader) {
  return guard([&] {
    requireWindow();
    if (shader)
      (*self)->setScreenShader((*shader)->data, *shader);
    else
      (*self)->resetScreenShader();
  });
}
bool beam_manager_save_screenshot(const SharedManager *self, Str path) {
  return guard([&] { requireWindow(); (*self)->saveScreenshot(path.str()); });
}
bool beam_manager_is_mouse_button_down(const SharedManager *self, int b) { return (*self)->isMouseButtonDown(b); }
bool beam_manager_is_mouse_button_pressed(const SharedManager *self, int b) { return (*self)->isMouseButtonPressed(b); }
bool beam_manager_is_mouse_button_released(const SharedManager *self, int b) { return (*self)->isMouseButtonReleased(b); }
bool beam_manager_is_key_down(const SharedManager *self, int k) { return (*self)->isKeyDown(k); }
bool beam_manager_is_key_pressed(const SharedManager *self, int k) { return (*self)->isKeyPressed(k); }
bool beam_manager_is_key_released(const SharedManager *self, int k) { return (*self)->isKeyReleased(k); }

// -- assets -------------------------------------------------------------------

#define BEAM_ASSET(name, T, unload)                                                      \
  void beam_##name##_free(Resource<T> *self) { freeResource(self, unload); }             \
  bool beam_##name##_set(const SharedManager *m, Str key, Resource<T> *asset) {          \
    return guard([&] { setResource<T>(*m, key, asset); });                               \
  }                                                                                      \
  bool beam_##name##_get(const SharedManager *m, Str key, Resource<T> **out) {           \
    return guard([&] { *out = new Resource<T>{(*m)->getAsset<T>(key.str()), false}; });  \
  }
BEAM_ASSET(image, Image, UnloadImage)
BEAM_ASSET(texture, Texture2D, UnloadTexture)
BEAM_ASSET(font, Font, UnloadFont)
BEAM_ASSET(sound, Sound, UnloadSound)
BEAM_ASSET(music, Music, UnloadMusicStream)
BEAM_ASSET(mesh, Mesh, UnloadMesh)
BEAM_ASSET(material, Material, UnloadMaterial)
BEAM_ASSET(model, Model, UnloadModel)
#undef BEAM_ASSET

int beam_image_width(const Resource<Image> *r) { return r->data.width; }
int beam_image_height(const Resource<Image> *r) { return r->data.height; }
bool beam_image_export(const Resource<Image> *r, Str path) {
  return ExportImage(r->data, path.str().c_str());
}
// Always RGBA8, whatever the image is stored as.
bool beam_image_pixels(const Resource<Image> *r, std::string **out) {
  return guard([&] {
    Image copy = ImageCopy(r->data);
    ImageFormat(&copy, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    if (!copy.data || copy.format != PIXELFORMAT_UNCOMPRESSED_R8G8B8A8) {
      UnloadImage(copy);
      throw std::runtime_error("this image's format cannot be converted to RGBA");
    }
    *out = new std::string(static_cast<const char *>(copy.data),
                           static_cast<size_t>(copy.width) * copy.height * 4);
    UnloadImage(copy);
  });
}
int beam_texture_width(const Resource<Texture2D> *r) { return r->data.width; }
int beam_texture_height(const Resource<Texture2D> *r) { return r->data.height; }
int beam_font_base_size(const Resource<Font> *r) { return r->data.baseSize; }
int beam_font_glyph_count(const Resource<Font> *r) { return r->data.glyphCount; }
unsigned beam_sound_frame_count(const Resource<Sound> *r) { return r->data.frameCount; }
unsigned beam_music_frame_count(const Resource<Music> *r) { return r->data.frameCount; }
bool beam_music_looping(const Resource<Music> *r) { return r->data.looping; }
int beam_mesh_vertex_count(const Resource<Mesh> *r) { return r->data.vertexCount; }
int beam_mesh_triangle_count(const Resource<Mesh> *r) { return r->data.triangleCount; }
int beam_model_mesh_count(const Resource<Model> *r) { return r->data.meshCount; }
int beam_model_material_count(const Resource<Model> *r) { return r->data.materialCount; }
int beam_model_bone_count(const Resource<Model> *r) { return r->data.skeleton.boneCount; }

bool beam_load_image(Str path, Resource<Image> **out) {
  return guard([&] {
    auto file = path.str();
    requireFile(file);
    Image image = LoadImage(file.c_str());
    *out = checked(image, IsImageValid(image), file);
  });
}
bool beam_load_image_from_screen(Resource<Image> **out) {
  return guard([&] {
    requireWindow();
    Image image = beam::screen::capture();
    *out = checked(image, IsImageValid(image), "the screen");
  });
}
bool beam_load_texture(Str path, Resource<Texture2D> **out) {
  return guard([&] {
    requireWindow();
    auto file = path.str();
    requireFile(file);
    Texture2D texture = LoadTexture(file.c_str());
    *out = checked(texture, IsTextureValid(texture), file);
  });
}
bool beam_load_texture_from_image(const Resource<Image> *image, Resource<Texture2D> **out) {
  return guard([&] {
    requireWindow();
    Texture2D texture = LoadTextureFromImage(image->data);
    *out = checked(texture, IsTextureValid(texture), "a texture from this image");
  });
}
bool beam_load_font(Str path, Resource<Font> **out) {
  return guard([&] {
    requireWindow();
    auto file = path.str();
    requireFile(file);
    // raylib falls back to its default font when loading fails.
    Font font = LoadFont(file.c_str());
    *out = checked(font, IsFontValid(font) && font.texture.id != GetFontDefault().texture.id,
                   file);
  });
}
bool beam_load_sound(Str path, Resource<Sound> **out) {
  return guard([&] {
    requireWindow();
    auto file = path.str();
    requireFile(file);
    requireAudio(currentManager.lock());
    Sound sound = LoadSound(file.c_str());
    *out = checked(sound, IsSoundValid(sound), file);
  });
}
bool beam_load_music(Str path, Resource<Music> **out) {
  return guard([&] {
    requireWindow();
    auto file = path.str();
    requireFile(file);
    requireAudio(currentManager.lock());
    Music music = LoadMusicStream(file.c_str());
    *out = checked(music, IsMusicValid(music), file);
  });
}
bool beam_load_model(Str path, Resource<Model> **out) {
  return guard([&] {
    requireWindow();
    auto file = path.str();
    requireFile(file);
    Model model = LoadModel(file.c_str());
    *out = checked(model, IsModelValid(model), file);
  });
}
bool beam_load_material_default(Resource<Material> **out) {
  return guard([&] {
    requireWindow();
    *out = new Resource<Material>{LoadMaterialDefault(), true};
  });
}

enum Shape { CUBE, SPHERE, CYLINDER, CONE, TORUS, PLANE };
bool beam_gen_mesh(int shape, float a, float b, float c, int m, int n, Resource<Mesh> **out) {
  return guard([&] {
    requireWindow();
    Mesh mesh{};
    switch (shape) {
    case CUBE: mesh = GenMeshCube(a, b, c); break;
    case SPHERE: mesh = GenMeshSphere(a, m, n); break;
    case CYLINDER: mesh = GenMeshCylinder(a, b, m); break;
    case CONE: mesh = GenMeshCone(a, b, m); break;
    case TORUS: mesh = GenMeshTorus(a, b, m, n); break;
    case PLANE: mesh = GenMeshPlane(a, b, m, n); break;
    }
    if (mesh.vertexCount == 0)
      throw std::runtime_error("these parameters do not describe a mesh");
    *out = new Resource<Mesh>{mesh, true};
  });
}
// The lengths have been checked in assets.rs.
bool beam_upload_mesh(int vertexCount, int triangleCount, const float *vertices,
                      const unsigned short *indices, const float *normals,
                      const float *texcoords, const unsigned char *colors, bool dynamic,
                      Resource<Mesh> **out) {
  return guard([&] {
    requireWindow();
    size_t count = static_cast<size_t>(vertexCount);
    Mesh mesh{};
    mesh.vertexCount = vertexCount;
    mesh.triangleCount = triangleCount;
    mesh.vertices = cloneArray(vertices, count * 3);
    mesh.indices = cloneArray(indices, static_cast<size_t>(triangleCount) * 3);
    mesh.normals = cloneArray(normals, count * 3);
    mesh.texcoords = cloneArray(texcoords, count * 2);
    mesh.colors = cloneArray(colors, count * 4);
    UploadMesh(&mesh, dynamic);
    *out = new Resource<Mesh>{mesh, true};
  });
}
bool beam_measure_text(Str text, float size, float spacing, const Resource<Font> *font,
                       Vector2 *out) {
  return guard([&] {
    requireWindow();
    *out = MeasureTextEx(font ? font->data : GetFontDefault(), text.str().c_str(), size, spacing);
  });
}
bool beam_load_gui_style(Str path) {
  return guard([&] {
    requireWindow();
    auto file = path.str();
    requireFile(file);
    GuiLoadStyle(file.c_str());
  });
}

// -- Shader -------------------------------------------------------------------

bool beam_shader_load(Str vertex, Str fragment, bool fromMemory, ShaderPtr **out) {
  return guard([&] {
    requireWindow();
    auto v = vertex.optional(), f = fragment.optional();
    if (!fromMemory) {
      if (v) requireFile(*v);
      if (f) requireFile(*f);
    }
    auto load = fromMemory ? LoadShaderFromMemory : LoadShader;
    Shader shader = load(v ? v->c_str() : nullptr, f ? f->c_str() : nullptr);
    // raylib hands back the default shader when compilation fails.
    if (!IsShaderValid(shader) || ((v || f) && shader.id == rlGetShaderIdDefault()))
      throw std::runtime_error("could not compile the shader (raylib's log says why)");
    *out = new ShaderPtr(std::make_shared<ShaderHandle>(shader));
  });
}
ShaderPtr *beam_shader_clone(const ShaderPtr *self) { return new ShaderPtr(*self); }
void beam_shader_free(ShaderPtr *self) { delete self; }
unsigned beam_shader_id(const ShaderPtr *self) { return (*self)->data.id; }
bool beam_shader_location(const ShaderPtr *self, Str name, int *out) {
  return guard([&] {
    requireWindow();
    *out = GetShaderLocation((*self)->data, name.str().c_str());
  });
}
// `count` floats from `floats`, or if that is null the one int.
bool beam_shader_set(const ShaderPtr *self, int location, const float *floats, int count,
                     int integer) {
  return guard([&] {
    requireWindow();
    const int types[] = {SHADER_UNIFORM_FLOAT, SHADER_UNIFORM_VEC2, SHADER_UNIFORM_VEC3,
                         SHADER_UNIFORM_VEC4};
    if (floats)
      SetShaderValue((*self)->data, location, floats, types[count - 1]);
    else
      SetShaderValue((*self)->data, location, &integer, SHADER_UNIFORM_INT);
  });
}

// -- objects with constructors of their own -----------------------------------

bool beam_Sprite_new(const SharedManager *m, Str name, Vector2 position, Rectangle bound,
                     NodePtr **out) {
  return guard([&] {
    requireWindow();
    auto key = name.str();
    if (!(*m)->hasAsset(key + "Texture")) {
      // raylib copies the cut out without looking whether it is in the image.
      const Image &map = (*m)->getAsset<Image>("textureMap");
      bool inside = bound.x >= 0 && bound.y >= 0 && bound.width >= 1 && bound.height >= 1 &&
                    bound.x + bound.width <= static_cast<float>(map.width) &&
                    bound.y + bound.height <= static_cast<float>(map.height);
      if (!map.data || map.format >= PIXELFORMAT_COMPRESSED_DXT1_RGB || !inside)
        throw std::runtime_error("the sprite's bound is not inside the textureMap image");
    }
    *out = make<beam::Sprite>(*m, key, position, bound);
  });
}

bool beam_TileMap_new(Str name, const int *tiles, size_t columns, size_t rows, int tileWidth,
                      int tileHeight, Color tint, NodePtr **out) {
  return guard([&] {
    std::vector<std::vector<int>> grid;
    grid.reserve(rows);
    for (size_t y = 0; y < rows; y++)
      grid.emplace_back(tiles + y * columns, tiles + (y + 1) * columns);
    *out = adoptTileMap(
        new beam::TileMap(name.str(), grid, tileWidth, tileHeight, tint));
  });
}
bool beam_TileMap_generate(Str name, Str texture, int tileWidth, int tileHeight, int mapWidth,
                           int mapHeight, float worldX, float worldY, RawRandomizer randomizer,
                           Color tint, NodePtr **out) {
  auto callback = randomizerCallback(randomizer);
  return guard([&] {
    requireWindow();
    if (mapWidth < 0 || mapHeight < 0)
      throw std::runtime_error("a TileMap cannot have a negative size");
    *out = adoptTileMap(new beam::TileMap(name.str(), texture.str(), tileWidth, tileHeight,
                                          mapWidth, mapHeight, worldX, worldY, callback, tint));
  });
}
bool beam_TileMap_set_randomizer(const NodePtr *self, RawRandomizer randomizer) {
  return guard([&] {
    as<beam::TileMap>(self).setRandomizerFunction(randomizerCallback(randomizer));
  });
}
bool beam_TileMap_load_texture(const NodePtr *self, Str path, bool *out) {
  return guard([&] {
    requireWindow();
    *out = as<beam::TileMap>(self).loadTexture(path.str());
  });
}

bool beam_Mesh3D_new(const SharedManager *m, Str name, Str key, Resource<Mesh> *mesh,
                     Vector3 position, NodePtr **out) {
  return guard([&] {
    requireWindow();
    mesh->owned = false; // Mesh3D caches it, or unloads it if the key is taken.
    *out = make<RustMesh3D>(*m, name.str(), key.str(), mesh->data, position);
  });
}
bool beam_Mesh3D_set_mesh(const NodePtr *self, const SharedManager *m, Str key,
                          Resource<Mesh> *mesh) {
  return guard([&] {
    requireWindow();
    as<RustMesh3D>(self).replaceMesh(*m, key.str(), mesh->data);
    mesh->owned = false;
  });
}
bool beam_Mesh3D_use_mesh(const NodePtr *self, const SharedManager *m, Str key) {
  return guard([&] { as<RustMesh3D>(self).useMesh(*m, key.str()); });
}
// A null shader is the default one.
bool beam_Mesh3D_set_shader(const NodePtr *self, const ShaderPtr *shader) {
  return guard([&] {
    requireWindow();
    as<RustMesh3D>(self).useShader(shader ? *shader : nullptr);
  });
}

bool beam_Mesh3D_set_view(const NodePtr *self, const NodePtr *view) {
  return guard([&] {
    as<RustMesh3D>(self).setView(std::static_pointer_cast<beam::View3D>(*view));
  });
}

bool beam_View3D_show(const NodePtr *self, const NodePtr *node) {
  return guard([&] {
    as<beam::View3D>(self).show(std::static_pointer_cast<beam::GameObject>(*node));
  });
}
void beam_View3D_clear_shown(const NodePtr *self) {
  as<beam::View3D>(self).clearShown();
}

// By name, so that the manager owns the texture for as long as this node, which
// keeps the manager.
bool beam_Mesh3D_set_texture(const NodePtr *self, const SharedManager *m, Str name) {
  return guard([&] {
    auto &mesh = as<RustMesh3D>(self);
    mesh.requireSame(*m);
    mesh.setTexture((*m)->getAsset<Texture2D>(name.str()));
  });
}
void beam_Mesh3D_reset_texture(const NodePtr *self) { as<RustMesh3D>(self).setTexture({}); }

bool beam_Model3D_new(const SharedManager *m, Str name, Str path, Vector3 position,
                      NodePtr **out) {
  return guard([&] {
    requireWindow();
    auto file = path.str();
    if (!(*m)->hasAsset(file + "Model"))
      requireFile(file);
    *out = make<RustModel3D>(*m, name.str(), file, position);
  });
}
bool beam_Model3D_load_animations(const NodePtr *self, const SharedManager *m, Str path) {
  return guard([&] {
    auto file = path.str();
    requireFile(file);
    auto &model = as<RustModel3D>(self);
    model.requireSame(*m);
    model.loadAnimations(*m, file);
  });
}

bool beam_AudioSource_set_voices(const NodePtr *self, const SharedManager *m, int count) {
  return guard([&] {
    auto &source = as<WithManager<beam::AudioSource>>(self);
    source.requireSame(*m);
    source.setVoices(*m, count);
  });
}
bool beam_AudioSource_new(const SharedManager *m, Str name, Str path, NodePtr **out) {
  return guard([&] {
    auto file = path.str();
    if (!(*m)->hasAsset(file + "Sound"))
      requireFile(file);
    requireAudio(*m);
    *out = make<WithManager<beam::AudioSource>>(*m, name.str(), file);
  });
}
bool beam_MusicPlayer_new(const SharedManager *m, Str name, Str path, NodePtr **out) {
  return guard([&] {
    auto file = path.str();
    if (!(*m)->hasAsset(file + "Music"))
      requireFile(file);
    requireAudio(*m);
    *out = make<WithManager<beam::MusicPlayer>>(*m, name.str(), file);
  });
}

bool beam_Camera3D_remove(const NodePtr *self, const NodePtr *child, bool *out) {
  return guard([&] {
    *out = as<Container<beam::Camera3D, beam::GameObject>>(self).removeChild(
        std::static_pointer_cast<beam::GameObject>(*child));
  });
}

// -- logger -------------------------------------------------------------------

void beam_log(int level, Str message) {
  std::string text = message.str();
  switch (level) {
  case 0: beam::logger::debug << text; break;
  case 1: beam::logger::info << text; break;
  case 2: beam::logger::warning << text; break;
  default: beam::logger::error << text; break;
  }
}

} // extern "C"

// -- WebSocketClient ----------------------------------------------------------

namespace shim {

struct RawMessageCallback {
  void *data;
  void (*call)(void *data, Str message);
  void (*drop)(void *data);
};

// Handlers run on the client's network thread, while beam's setters write the
// std::function that thread reads. Install fixed ones up front and swap what
// they forward to under a lock.
struct RustWebSocket {
  enum { MESSAGE, OPEN, CLOSE };
  std::mutex mutex;
  std::shared_ptr<RawMessageCallback> handlers[3];
  bool started = false;
  beam::WebSocketClient client; // last, so its thread is joined first

  RustWebSocket() {
    client.set_message_handler([this](const std::string &text) { call(MESSAGE, text); });
    client.set_open_handler([this] { call(OPEN, ""); });
    client.set_close_handler([this] { call(CLOSE, ""); });
  }

  void call(int which, const std::string &text) {
    std::shared_ptr<RawMessageCallback> handler;
    {
      std::lock_guard<std::mutex> lock(mutex);
      handler = handlers[which];
    }
    if (handler)
      handler->call(handler->data, {text.data(), text.size()});
  }
};

} // namespace shim
using namespace shim;

extern "C" {

bool beam_websocket_new(RustWebSocket **out) {
  return guard([&] { *out = new RustWebSocket(); });
}
void beam_websocket_free(RustWebSocket *self) { delete self; }
bool beam_websocket_connect(RustWebSocket *self, Str uri) {
  return guard([&] {
    // The engine would start a second thread over the first (std::terminate),
    // and does not restart its stopped event loop after disconnect().
    if (self->started)
      throw std::runtime_error("a WebSocketClient can only connect once; create a new one");
    if (!self->client.connect(uri.str()))
      throw std::runtime_error("could not start connecting to " + uri.str());
    self->started = true;
  });
}
bool beam_websocket_disconnect(RustWebSocket *self) {
  return guard([&] { self->client.disconnect(); });
}
bool beam_websocket_send(RustWebSocket *self, Str message) {
  return guard([&] { self->client.send_message(message.str()); });
}
bool beam_websocket_is_connected(const RustWebSocket *self) {
  return self->client.is_connected();
}
void beam_websocket_set_handler(RustWebSocket *self, int which, RawMessageCallback raw) {
  auto handler = own(raw);
  std::lock_guard<std::mutex> lock(self->mutex);
  self->handlers[which].swap(handler);
}

} // extern "C"

#include "objects.inc"
