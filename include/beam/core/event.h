// include/beam/core/Event.hpp
#pragma once

#include "beam/core/manager.h"
#include "node.h"
#include <vector>

namespace beam {

/**
 * @brief Event node that manages a buffer of child nodes
 *
 * Event acts as an orchestrator, managing and updating its buffer of child
 * nodes. It provides stream-like syntax for adding nodes to its buffer.
 */
class Event : public Node {
private:
  std::vector<std::shared_ptr<Node>> buffer;

public:

  /// @brief Drop this node's children (see Node::release).
  void release() override {
    Node::release();
    for (auto &child : buffer) {
      if (child) {
        child->release();
      }
    }
    buffer.clear();
  }

  explicit Event(const std::string &name = "Event");

  /**
   * @brief Stream operator for adding nodes to the buffer
   *
   * Provides a convenient syntax for adding nodes to the event's buffer:
   * event << node1 << node2;
   */
  template <typename T> Event &operator<<(std::shared_ptr<T> child) {
    static_assert(std::is_base_of<Node, T>::value,
                  "Child must be a subclass of Node");
    buffer.push_back(child);
    child->setParent(shared_from_this());
    return *this;
  }

  void init(SharedManager) override;
  void update(float deltaTime, SharedManager) override;
  void draw(SharedManager) override;
};

} // namespace beam
