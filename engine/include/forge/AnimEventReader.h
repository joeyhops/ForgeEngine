#pragma once
#include <forge/SampledEventsBuffer.h>

#include <algorithm>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace forge {

// Consumer-side adapter over the per-frame SampledEventsBuffer.
//
// Call refresh() once per frame with animators buffer, query, then
// the internal snapshot rolls forward.
class AnimEventReader {
public:
  // Ingest this frames buffer, weightThreshold ignores events blended below
  // `minweight` Default 0.5 matches the "dominant branch" rule
  //
  // Weights are added up per (type, payload) before the threshold: three clips at 1/3
  // each that all author the same event carry it at full weight. Within one clip only
  // the strongest counts, so two overlapping windows can't vote twice
  void refresh(const SampledEventsBuffer& buff, float minWeight = 0.5f) {
    m_prev.swap(m_curr);
    m_curr.clear();
    m_votes.clear();
    for (const auto& e : buff.Events()) {
      if (!HasFlag(e.flags, SampledEvent::Flags::FromActiveBranch)) continue; // ignore fading events

      float& vote = m_votes[key(e.type, e.payload)][e.sourceNodeIdx];
      vote = std::max(vote, e.weight);
    }
    for (const auto& [k, perNode] : m_votes) {
      float total = 0.0f;
      for (const auto& [node, w] : perNode) total += w;
      if (total >= minWeight - 1e-4f) m_curr.insert(k); // tolerance: 0.2 + 0.3 may be 0.49999
    }
  }

  // The strongest active-branch event of a type, for consumers that need its payload or
  // capsules. Ask activeType()/openedType() first: this one applies no threshold.
  // The pointer is into the buffer, so it is only good until the animator's next update
  static const SampledEvent* strongest(const SampledEventsBuffer& buff, AnimEventType t) {
    const SampledEvent* best = nullptr;
    for (const auto& e : buff.Events()) {
      if (e.type != t || !HasFlag(e.flags, SampledEvent::Flags::FromActiveBranch)) continue;
      if (!best || e.weight > best->weight) best = &e;
    }
    return best;
  }

  bool active(AnimEventType t, const std::string& p = {}) const { return m_curr.count(key(t, p)) != 0; }
  bool opened(AnimEventType t, const std::string& p = {}) const {
    return m_curr.count(key(t, p)) && !m_prev.count(key(t, p));
  }
  bool closed(AnimEventType t, const std::string& p = {}) const {
    return !m_curr.count(key(t, p)) && m_prev.count(key(t, p));
  }

  // For payload agnostic queries
  bool activeType(AnimEventType t) const { return anyOfType(m_curr, t); }
  bool openedType(AnimEventType t) const { return anyOfType(m_curr, t) && !anyOfType(m_prev, t); }
  bool closedType(AnimEventType t) const { return !anyOfType(m_curr, t) && anyOfType(m_prev, t); }

private:
  static uint64_t key(AnimEventType t, const std::string& p) {
    const uint32_t ph = static_cast<uint32_t>(std::hash<std::string>{}(p));
    return (static_cast<uint64_t>(t) << 32) | static_cast<uint64_t>(ph);
  }

  static bool anyOfType(const std::unordered_set<uint64_t>& s, AnimEventType t) {
    const uint64_t hi = static_cast<uint64_t>(t) << 32;
    for (uint64_t k : s) if ((k & 0xFFFFFFFF00000000ull) == hi) return true;
    return false;
  }
  std::unordered_set<uint64_t> m_curr, m_prev;
  // (type,payload) -> source node -> weight. A member so its buckets are reused each frame
  std::unordered_map<uint64_t, std::unordered_map<int16_t, float>> m_votes;
};

}
