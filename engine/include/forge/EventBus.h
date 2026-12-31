#pragma once
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <typeindex>
#include <unordered_map>
#include <utility>

#include <forge/Logger.h>

namespace forge {

class ScopedSubscription;

// Names one subscription. 0 is never valid and ids are never reused, so a stale id is
// harmless
using SubscriptionId = uint64_t;

// Base class so we can store handlers polymorphically
struct HandlerListBase {
  virtual ~HandlerListBase() = default;
  virtual bool remove(SubscriptionId id) = 0;
  virtual void removeAll() = 0;
};

template<typename TEvent>
struct HandlerList : HandlerListBase {
  struct Entry {
    SubscriptionId id = 0; // 0 = removed during a publish, erased when that publish ends
    std::function<void(const TEvent&)> fn;
  };

  // A deque because push_back keeps existing elements where they are: a handler that
  // subscribes another one must not move the std::function it is running from
  std::deque<Entry> handlers;
  int publishDepth = 0; // > 1 when a handler publishes the same event type again
  bool needsSweep = false;

  bool remove(SubscriptionId id) override {
    for (auto& e : handlers) {
      if (e.id != id) continue;
      e.id = 0;
      sweepOrDefer();
      return true;
    }
    return false;
  }

  void removeAll() override {
    for (auto& e : handlers) e.id = 0;
    sweepOrDefer();
  }

  void publish(const TEvent& event) {
    // Leaves the depth correct even if a handler throws
    struct DepthGuard {
      HandlerList& list;
      explicit DepthGuard(HandlerList& l) : list(l) { ++list.publishDepth; }
      ~DepthGuard() {
        --list.publishDepth;
        if (list.needsSweep) list.sweepOrDefer();
      }
    } guard(*this);

    // Fixed count: a handler added during this publish first runs on the next one
    const size_t count = handlers.size();
    for (size_t i = 0; i < count; ++i)
      if (handlers[i].id != 0) handlers[i].fn(event);
  }

private:
  // Never destroy a std::function that may be running. Wait until no publish is active
  void sweepOrDefer() {
    needsSweep = publishDepth > 0;
    if (needsSweep) return;
    std::erase_if(handlers, [](const Entry& e) { return e.id == 0; });
  }
};

// EventBus - static pub/sub system
//
// During a publish:
//  - a handler subscribed now first runs on the next publish
//  - a handler unsubscribed now does not run again, not even in this publish
//  - clear() stops the rest of the delivery
class EventBus {
public:
  // Subscribe to event type
  // Usage: EventBus::subscribe<EntityDiedEvent>([](const EntityDiedEvent& e) {...});
  // Keep the id if the subscriber can die before the bus, or use subscribeScoped()
  template<typename TEvent>
  static SubscriptionId subscribe(std::function<void(const TEvent&)> handler) {
    const SubscriptionId id = s_nextId++;
    getList<TEvent>().handlers.push_back({ id, std::move(handler) });
    return id;
  }

  // Same, but the returned object unsubscribes when it is destroyed. Store it as a member
  template<typename TEvent>
  [[nodiscard]] static ScopedSubscription subscribeScoped(std::function<void(const TEvent&)> handler);

  // Unknown, stale and zero ids are ignored, so this is safe after clear()
  static void unsubscribe(SubscriptionId id) {
    if (id == 0) return;
    for (auto& [type, list] : s_handlers)
      if (list->remove(id)) return;
  }

  template<typename TEvent>
  static void publish(const TEvent& event) {
    auto it = s_handlers.find(std::type_index(typeid(TEvent)));
    if (it == s_handlers.end()) return;
    static_cast<HandlerList<TEvent>*>(it->second.get())->publish(event);
  }

  // Clear all subscriptions - call inbetween scenes or on reset
  // Empties the lists rather than deleting them, because a publish may be running
  static void clear() {
    for (auto& [type, list] : s_handlers) list->removeAll();
  }

private:
  template<typename TEvent>
  static HandlerList<TEvent>& getList() {
    auto& slot = s_handlers[std::type_index(typeid(TEvent))];
    if (!slot) slot = std::make_unique<HandlerList<TEvent>>();
    return *static_cast<HandlerList<TEvent>*>(slot.get());
  }

  static std::unordered_map<std::type_index, std::unique_ptr<HandlerListBase>> s_handlers;
  static SubscriptionId s_nextId;
};

// Move-only owner of one subscription
class ScopedSubscription {
public:
  ScopedSubscription() = default;
  explicit ScopedSubscription(SubscriptionId id) : m_id(id) {}
  ~ScopedSubscription() { reset(); }

  ScopedSubscription(ScopedSubscription&& o) noexcept : m_id(std::exchange(o.m_id, 0)) {}
  ScopedSubscription& operator=(ScopedSubscription&& o) noexcept {
    if (this != &o) {
      reset();
      m_id = std::exchange(o.m_id, 0);
    }
    return *this;
  }
  ScopedSubscription(const ScopedSubscription&) = delete;
  ScopedSubscription& operator=(const ScopedSubscription&) = delete;

  void reset() { EventBus::unsubscribe(std::exchange(m_id, 0)); }
  explicit operator bool() const { return m_id != 0; }

private:
  SubscriptionId m_id = 0;
};

template<typename TEvent>
ScopedSubscription EventBus::subscribeScoped(std::function<void(const TEvent&)> handler) {
  return ScopedSubscription(subscribe<TEvent>(std::move(handler)));
}

}
