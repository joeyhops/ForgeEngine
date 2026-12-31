#include <forge/TaskSystem.h>

#include <forge/AnimationClip.h>
#include <forge/Bone.h>
#include <forge/Logger.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>

namespace forge {

// PosePool

void PosePool::Init(int boneCount, int poolSize) {
  m_boneCount = boneCount;
  m_pool.clear();
  m_free.clear();
  m_pool.resize(poolSize);
  for (auto& buff : m_pool) {
    buff.localTransforms.assign(boneCount, glm::mat4(1.0f)); // presize each buffer
    buff.refCount = 0;
  }
  m_free.reserve(poolSize);
  for (auto& buff : m_pool) m_free.push_back(&buff);
}

PoseBuffer* PosePool::Acquire() {
  if (m_free.empty()) {
    // Pool exhausted: the graph is deeper than poolSize, or something leaks. Grow, so
    // two owners never share one buffer. The pool keeps the new size, so a deep graph
    // logs this once per extra buffer and a leak logs it forever
    LOG_ERROR("[PosePool] exhausted (capacity {}), growing. Increase poolSize, or look "
              "for a missing Release().", (int)m_pool.size());
    PoseBuffer& extra = m_pool.emplace_back();
    extra.localTransforms.assign(m_boneCount, glm::mat4(1.0f));
    m_free.push_back(&extra);
  }
  PoseBuffer* buff = m_free.back();
  m_free.pop_back();
  buff->refCount = 1;
  return buff;
}

void PosePool::Release(PoseBuffer* buff) {
  if (!buff) return;
  if (buff->refCount <= 0) {
    // Already free. Pushing it again would put it in the free-list twice
    LOG_ERROR("[PosePool] double release ignored");
    return;
  }
  if (--buff->refCount <= 0) {
    buff->refCount = 0;
    m_free.push_back(buff);
  }
}

// Pose maths. Rotation has to be blended as a rotation: averaging two rotation matrices
// element by element shortens the basis vectors (0.707 at 90 degrees apart), which
// shows up as limbs shrinking in the middle of a crossfade
namespace {

struct TRS {
  glm::vec3 t{ 0.0f };
  glm::quat r{ 1.0f, 0.0f, 0.0f, 0.0f };
  glm::vec3 s{ 1.0f };
};

TRS Decompose(const glm::mat4& m) {
  TRS out;
  out.t = glm::vec3(m[3]);
  glm::mat3 basis(m);
  out.s = { glm::length(basis[0]), glm::length(basis[1]), glm::length(basis[2]) };
  if (glm::determinant(basis) < 0.0f) out.s.x = -out.s.x; // mirrored bone
  for (int i = 0; i < 3; ++i) {
    if (std::abs(out.s[i]) < 1e-8f) return out; // zero scale has no rotation to recover
    basis[i] /= out.s[i];
  }
  out.r = glm::normalize(glm::quat_cast(basis));
  return out;
}

glm::mat4 Compose(const TRS& p) {
  glm::mat4 m = glm::mat4_cast(p.r);
  m[0] *= p.s.x;
  m[1] *= p.s.y;
  m[2] *= p.s.z;
  m[3] = glm::vec4(p.t, 1.0f);
  return m;
}

glm::mat4 BlendLocal(const glm::mat4& a, const glm::mat4& b, float w) {
  const TRS A = Decompose(a);
  const TRS B = Decompose(b);
  // glm::slerp already takes the short way round
  return Compose({ glm::mix(A.t, B.t, w), glm::slerp(A.r, B.r, w), glm::mix(A.s, B.s, w) });
}

}

// SampleTask -- decompress one clip frame at a fixed time into a pooled buffer
PoseBuffer* SampleTask::Execute(TaskSystem& /*sys*/, PosePool& pool) {
  PoseBuffer* buff = pool.Acquire();
  if (m_clip && m_skeleton && !m_skeleton->empty()) {
    m_clip->sample(m_time, *m_skeleton, buff->localTransforms);
  }
  return buff;
}

// BlendTask -- out - from*(1-w) + to*w 
PoseBuffer* BlendTask::Execute(TaskSystem& sys, PosePool& pool) {
  PoseBuffer* from = sys.Execute(m_a); // Weight applied to 'to'
  PoseBuffer* to = sys.Execute(m_b);
  if (!from) {
    LOG_WARN("[TaskSystem] BlendTask::Execute PoseBuffer 'from' not found, defaulting to 'to' by default.");
    return to;
  }

  if (!to) {
    LOG_WARN("[TaskSystem] BlendTask::Execute PoseBuffer 'to' not found, defaulting to 'from' by default.");
    return from;
  }

  // Normally we are the only owner of 'from' and can write the result straight into it.
  // If another consumer holds it too, take a private copy first
  if (from->refCount > 1) {
    PoseBuffer* copy = pool.Acquire();
    copy->localTransforms = from->localTransforms;
    pool.Release(from);
    from = copy;
  } else {
    sys.Forget(m_a); // about to be overwritten
  }

  const size_t count = std::min(from->localTransforms.size(),
                                to->localTransforms.size());
  for (size_t i = 0; i < count; ++i)
    from->localTransforms[i] = BlendLocal(from->localTransforms[i], to->localTransforms[i], m_weight);

  if (to->refCount == 1) sys.Forget(m_b); // the next line hands it back to the pool
  pool.Release(to);
  return from;
}

// AdditiveTask -- out - base + additive*weight. Unregistered by any node in current phase 22; exists so a future
// additive-layer node has its primitive ready
PoseBuffer* AdditiveTask::Execute(TaskSystem& sys, PosePool& pool) {
  PoseBuffer* base = sys.Execute(m_base);
  PoseBuffer* add = sys.Execute(m_additive);
  if (!base) {
    LOG_WARN("[TaskSystem] AdditiveTask::Execute PoseBuffer 'base' not found, defaulting to 'add' by default.");
    return add;
  }

  if (!add) {
    LOG_WARN("[TaskSystem] AdditiveTask::Execute PoseBuffer 'add' not found, defaulting to 'base' by default.");
    return base;
  }

  const size_t count = std::min(base->localTransforms.size(),
                                add->localTransforms.size());
  for (size_t i = 0; i < count; ++i) {
    base->localTransforms[i] =
       base->localTransforms[i] + add->localTransforms[i] * m_weight;
  }

  pool.Release(add);
  return base;
}

// TaskSystem

void TaskSystem::Init(int boneCount, int poolSize) {
  m_pool.Init(boneCount, poolSize);
  m_tasks.clear();
  m_results.clear();
  m_executedCount = 0;
}

void TaskSystem::Reset() {
  m_tasks.clear(); // frees the frames task objects
  m_results.clear(); // drops cached buffer pointers
  m_executedCount = 0;
  // Pool buffers not freed here; they return to the free-list via Release()
  // during execution. Any buffer still 'in use' at this point is a leak
}

PoseBuffer* TaskSystem::Execute(TaskIndex idx) {
  if (idx < 0 || idx >= (TaskIndex)m_tasks.size()) return nullptr;

  if (m_results[idx]) {
    // Already executed (shared subtree). hand back the same buffer and bump its
    // ref count for this additional consumer
    ++m_results[idx]->refCount;
    return m_results[idx];
  }

  PoseBuffer* result = m_tasks[idx]->Execute(*this, m_pool);
  ++m_executedCount;
  m_results[idx] = result;
  return result;
}

PoseBuffer* TaskSystem::ExecutePrePhysicsTasks(TaskIndex root) {
  if (root < 0 || root >= (TaskIndex)m_tasks.size()) return nullptr;
  if (m_tasks[root]->phase != TaskPhase::PrePhysics) return nullptr;
  return Execute(root);
}

PoseBuffer* TaskSystem::ExecutePostPhysicsTasks(TaskIndex root) {
  if (root < 0 || root >= (TaskIndex)m_tasks.size()) return nullptr;
  // A pre-physics root was already executed and cached; a post-physics root
  // would layer corrections atop it.
  return GetResult(root) ? GetResult(root) : Execute(root);
}

void TaskSystem::Forget(TaskIndex idx) {
  if (idx >= 0 && idx < (TaskIndex)m_results.size()) m_results[idx] = nullptr;
}

PoseBuffer* TaskSystem::GetResult(TaskIndex idx) {
  if (idx < 0 || idx >= (TaskIndex)m_tasks.size()) return nullptr;
  return m_results[idx];
}

}
