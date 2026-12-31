#include <BulletCollision/BroadphaseCollision/btBroadphaseInterface.h>
#include <BulletCollision/BroadphaseCollision/btDispatcher.h>
#include <forge/PhysicsWorld.h>
#include <forge/Logger.h>

#include <btBulletDynamicsCommon.h>
#include <BulletCollision/CollisionDispatch/btGhostObject.h>
#include <memory>

namespace forge {
// Helpers to convert from GLM -> bullet vectors
static btVector3 toBt(const glm::vec3& v) {
  return btVector3(
    static_cast<btScalar>(v.x),
    static_cast<btScalar>(v.y),
    static_cast<btScalar>(v.z)
  ); 
}
static glm::vec3 toGlm(const btVector3& v) { return glm::vec3(v.x(), v.y(), v.z()); }

// Triggers are ghosts with no contact response. A ray should pass through them, or the
// camera zooms in whenever one sits behind the player. A filter mask can't express this:
// TriggerVolume uses group 2, which is also StaticFilter, the group of the level geometry
struct SolidRayCallback : btCollisionWorld::ClosestRayResultCallback {
  using ClosestRayResultCallback::ClosestRayResultCallback;

  bool needsCollision(btBroadphaseProxy* proxy) const override {
    const auto* obj = static_cast<const btCollisionObject*>(proxy->m_clientObject);
    if (!obj->hasContactResponse()) return false;
    return ClosestRayResultCallback::needsCollision(proxy);
  }
};

PhysicsWorld::PhysicsWorld() {
  m_config = std::make_unique<btDefaultCollisionConfiguration>();
  m_dispatcher = std::make_unique<btCollisionDispatcher>(m_config.get());
  m_broadphase = std::make_unique<btDbvtBroadphase>();
  m_solver = std::make_unique<btSequentialImpulseConstraintSolver>();

  m_world = std::make_unique<btDiscreteDynamicsWorld>(
    m_dispatcher.get(),
    m_broadphase.get(),
    m_solver.get(),
    m_config.get()
  );

  m_world->setGravity(btVector3(0.0f, -9.81f, 0.0f));

  m_ghostPairCallback = std::make_unique<btGhostPairCallback>();
  m_world->getPairCache()->setInternalGhostPairCallback(m_ghostPairCallback.get());

  LOG_INFO("[Physics] World initialized");
}

PhysicsWorld::~PhysicsWorld() {
  LOG_INFO("[Physics] World Destroyed");
}

// simulation
void PhysicsWorld::step(float dt, int maxSubSteps) {
  m_world->stepSimulation(dt, maxSubSteps, k_fixedStep);
}

void PhysicsWorld::addRigidBody(btRigidBody* body) {
  m_world->addRigidBody(body);
}

void PhysicsWorld::removeRigidBody(btRigidBody* body) {
  m_world->removeRigidBody(body);
}

void PhysicsWorld::setGravity(const glm::vec3& gravity) {
  m_world->setGravity(toBt(gravity));
}

// Ghost objects (character controller)
void PhysicsWorld::addGhostObject(btCollisionObject* ghost, int group, int mask) {
  m_world->addCollisionObject(
    ghost,
    static_cast<short>(group),
    static_cast<short>(mask)
  );
}

void PhysicsWorld::removeGhostObject(btCollisionObject* ghost) {
  m_world->removeCollisionObject(ghost);
}

// Action interfaces
void PhysicsWorld::addAction(btActionInterface* action) {
  m_world->addAction(action);
}

void PhysicsWorld::removeAction(btActionInterface* action) {
  m_world->removeAction(action);
}
// Raycast

RaycastHit PhysicsWorld::raycast(const glm::vec3& from, const glm::vec3& to) const {
  btVector3 btFrom = toBt(from);
  btVector3 btTo = toBt(to);

  // ClosestRayResultCallback fills itself with hit info
  SolidRayCallback callback(btFrom, btTo);
  m_world->rayTest(btFrom, btTo, callback);

  RaycastHit result;
  if (callback.hasHit()) {
    result.hit = true;
    result.point = toGlm(callback.m_hitPointWorld);
    result.normal = toGlm(callback.m_hitNormalWorld);
    result.distance = glm::length(result.point - from);
  }
  return result;
}

btBroadphaseInterface* PhysicsWorld::getBroadphase() const {
  return m_broadphase.get();
}

btDispatcher* PhysicsWorld::getDispatcher() const {
  return m_dispatcher.get();
}

}
