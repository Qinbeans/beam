// include/beam/core/Node.hpp
#pragma once

#include "beam/core/manager.h"
#include <memory>
#include <raylib.h>
#include <string>

namespace beam {

/**
 * @brief Base node class for all Beam components
 *
 * Node represents a basic element in the Beam hierarchy. It can contain
 * child nodes and be contained within a parent node, forming a tree structure
 * for managing game objects and events.
 */
class Node : public std::enable_shared_from_this<Node> {
protected:
  std::weak_ptr<Node> parent;
  Vector2 position;
  bool active;
  std::string name;

public:
  explicit Node(const std::string &nodeName = "Node");
  virtual ~Node() = default;

  virtual void init(SharedManager) {}
  virtual void update(float deltaTime, SharedManager);
  virtual void draw(SharedManager);

  /**
   * @brief Drop every child and callback this node holds, all the way down.
   *
   * A node made in Python is kept alive by the tree it is added to, and the
   * Python objects behind callbacks are kept alive by the node that stores
   * them. Neither reference is visible to Python's garbage collector, so a
   * scene that refers back to its own camera or meshes -- which nearly every
   * scene does -- is a cycle it can never free. App::run() calls this on the
   * whole tree when the loop ends, while the window (and its GL context) is
   * still up, so all of it can be freed then rather than leaked at exit.
   */
  virtual void release() {}

  // Setters
  void setPosition(float x, float y);
  void setActive(bool state);
  void setParent(std::shared_ptr<Node> parentNode);

  // Getters
  Vector2 getPosition() const;
  bool isActive() const;
  const std::string &getName() const;
  std::weak_ptr<Node> getParent() const;

  template <typename T> std::shared_ptr<T> parentAs() {
    auto parent = getParent().lock();
    return std::dynamic_pointer_cast<T>(parent);
  }
};

} // namespace beam