#pragma once
#include "InputManager.h"

#include <unordered_map>

// InputBuffer
// Remembers a press for a short time so that pressing slightly early still counts.
// InputManager answers "did the key go down this frame", this answers "is there a press
// that nobody has used yet".
//
// Per frame: tick(dt), record() each fresh press, then consumers peek() and consume().
// Skip tick() during hit-stop, so a press made in the freeze is still there afterwards
class InputBuffer {
public:
  static constexpr float k_window = 0.2f; // seconds a press stays usable

  void record(InputAction a) { m_timeLeft[a] = k_window; }

  void tick(float dt) {
    for (auto& [action, t] : m_timeLeft) t -= dt;
  }

  bool peek(InputAction a) const {
    auto it = m_timeLeft.find(a);
    return it != m_timeLeft.end() && it->second > 0.0f;
  }

  // True if there was an unused press, which is now used
  bool consume(InputAction a) {
    const bool had = peek(a);
    m_timeLeft.erase(a);
    return had;
  }

  void clear() { m_timeLeft.clear(); }

private:
  std::unordered_map<InputAction, float> m_timeLeft;
};
