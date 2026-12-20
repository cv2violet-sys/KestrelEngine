#define GLM_FORCE_DEFAULT_ALIGNED_GENTYPES
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#define GLM_ENABLE_EXPERIMENTAL

#include "physics.h"
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/euler_angles.hpp>

#include <Jolt/Jolt.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Physics/PhysicsSettings.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyActivationListener.h>

#include <iostream>
#include <cstdarg>
#include <thread>

JPH_SUPPRESS_WARNINGS

// Collision layers
namespace Layers {
    static constexpr JPH::ObjectLayer NON_MOVING = 0;
    static constexpr JPH::ObjectLayer MOVING     = 1;
    static constexpr JPH::ObjectLayer NUM_LAYERS = 2;
}

namespace BroadPhaseLayers {
    static constexpr JPH::BroadPhaseLayer NON_MOVING(0);
    static constexpr JPH::BroadPhaseLayer MOVING(1);
    static constexpr uint32_t NUM_LAYERS = 2;
}

class ObjectLayerPairFilterImpl : public JPH::ObjectLayerPairFilter {
public:
    bool ShouldCollide(JPH::ObjectLayer inObject1, JPH::ObjectLayer inObject2) const override {
        switch (inObject1) {
            case Layers::NON_MOVING:
                return inObject2 == Layers::MOVING; // Static only collides with dynamic
            case Layers::MOVING:
                return true; // Dynamic collides with everything
            default:
                return false;
        }
    }
};

class BPLayerInterfaceImpl final : public JPH::BroadPhaseLayerInterface {
public:
    BPLayerInterfaceImpl() {
        mObjectToBroadPhase[Layers::NON_MOVING] = BroadPhaseLayers::NON_MOVING;
        mObjectToBroadPhase[Layers::MOVING]     = BroadPhaseLayers::MOVING;
    }

    uint32_t GetNumBroadPhaseLayers() const override {
        return BroadPhaseLayers::NUM_LAYERS;
    }

    JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer inLayer) const override {
        return mObjectToBroadPhase[inLayer];
    }

#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
    const char* GetBroadPhaseLayerName(JPH::BroadPhaseLayer inLayer) const override {
        switch ((JPH::BroadPhaseLayer::Type)inLayer) {
            case (JPH::BroadPhaseLayer::Type)BroadPhaseLayers::NON_MOVING: return "NON_MOVING";
            case (JPH::BroadPhaseLayer::Type)BroadPhaseLayers::MOVING:     return "MOVING";
            default: return "INVALID";
        }
    }
#endif

private:
    JPH::BroadPhaseLayer mObjectToBroadPhase[Layers::NUM_LAYERS];
};

class ObjectVsBroadPhaseLayerFilterImpl : public JPH::ObjectVsBroadPhaseLayerFilter {
public:
    bool ShouldCollide(JPH::ObjectLayer inLayer1, JPH::BroadPhaseLayer inLayer2) const override {
        switch (inLayer1) {
            case Layers::NON_MOVING:
                return inLayer2 == BroadPhaseLayers::MOVING;
            case Layers::MOVING:
                return true;
            default:
                return false;
        }
    }
};

static void TraceImpl(const char* inFmt, ...) {
    va_list list;
    va_start(list, inFmt);
    char buffer[1024];
    vsnprintf(buffer, sizeof(buffer), inFmt, list);
    va_end(list);
    std::cout << "[Jolt] " << buffer << std::endl;
}

// Global physics state
static JPH::TempAllocatorImpl*             tempAllocator      = nullptr;
static JPH::JobSystemThreadPool*           jobSystem          = nullptr;
static JPH::PhysicsSystem*                 physicsSystem      = nullptr;
static BPLayerInterfaceImpl                bpLayerInterface;
static ObjectVsBroadPhaseLayerFilterImpl   objectVsBpFilter;
static ObjectLayerPairFilterImpl           objectPairFilter;

// Maps objectIndex -> Jolt BodyID
static std::vector<JPH::BodyID> objectBodyIDs;
static float physicsAccumulator = 0.0f;

// Helper: Convert Euler XYZ degrees (matching render.cpp) <-> JPH::Quat
static JPH::Quat eulerDegreesToJoltQuat(const glm::vec3& eulerDeg) {
    glm::mat4 rotMat = glm::eulerAngleXYZ(
        glm::radians(eulerDeg.x),
        glm::radians(eulerDeg.y),
        glm::radians(eulerDeg.z)
    );
    glm::quat q = glm::quat_cast(rotMat);
    return JPH::Quat(q.x, q.y, q.z, q.w);
}

static glm::vec3 joltQuatToEulerDegrees(const JPH::Quat& jq) {
    glm::quat q(jq.GetW(), jq.GetX(), jq.GetY(), jq.GetZ());
    float rx, ry, rz;
    glm::extractEulerAngleXYZ(glm::mat4_cast(q), rx, ry, rz);
    return glm::degrees(glm::vec3(rx, ry, rz));
}

void initPhysics() {
    JPH::RegisterDefaultAllocator();
    JPH::Trace = TraceImpl;

    JPH::Factory::sInstance = new JPH::Factory();
    JPH::RegisterTypes();

    // 10 MB temp allocator for per-step physics scratch memory
    tempAllocator = new JPH::TempAllocatorImpl(10 * 1024 * 1024);

    uint32_t workerThreads = std::max(1u, std::thread::hardware_concurrency() - 1);
    jobSystem = new JPH::JobSystemThreadPool(JPH::cMaxPhysicsJobs, JPH::cMaxPhysicsBarriers, workerThreads);

    const uint32_t maxBodies             = 65536;
    const uint32_t numBodyMutexes        = 0; // Auto-select
    const uint32_t maxBodyPairs          = 65536;
    const uint32_t maxContactConstraints = 10240;

    physicsSystem = new JPH::PhysicsSystem();
    physicsSystem->Init(
        maxBodies,
        numBodyMutexes,
        maxBodyPairs,
        maxContactConstraints,
        bpLayerInterface,
        objectVsBpFilter,
        objectPairFilter
    );

    // Match your engine's Z-up coordinate system!
    physicsSystem->SetGravity(JPH::Vec3(0.0f, 0.0f, -9.81f));
}

void shutdownPhysics() {
    if (!physicsSystem) return;

    JPH::BodyInterface& bodyInterface = physicsSystem->GetBodyInterface();
    for (const JPH::BodyID& id : objectBodyIDs) {
        if (!id.IsInvalid()) {
            bodyInterface.RemoveBody(id);
            bodyInterface.DestroyBody(id);
        }
    }
    objectBodyIDs.clear();

    delete physicsSystem;
    physicsSystem = nullptr;

    delete jobSystem;
    jobSystem = nullptr;

    delete tempAllocator;
    tempAllocator = nullptr;

    JPH::UnregisterTypes();
    delete JPH::Factory::sInstance;
    JPH::Factory::sInstance = nullptr;
}

void createPhysicsBox(
    std::vector<Object>& objects,
    int objectIndex,
    bool isDynamic,
    float friction,
    float restitution)
{
    if (!physicsSystem || objectIndex < 0 || objectIndex >= static_cast<int>(objects.size())) return;

    if (objectBodyIDs.size() <= static_cast<size_t>(objectIndex)) {
        objectBodyIDs.resize(objects.size());
    }

    const Object& obj = objects[objectIndex];

    // Since base cube mesh is 1m x 1m x 1m (-0.5 to +0.5), half-extents are 0.5 * scale
    JPH::Vec3 halfExtents(
        std::max(0.01f, obj.scale.x * 0.5f),
        std::max(0.01f, obj.scale.y * 0.5f),
        std::max(0.01f, obj.scale.z * 0.5f)
    );

    JPH::BoxShapeSettings shapeSettings(halfExtents);
    JPH::ShapeSettings::ShapeResult shapeResult = shapeSettings.Create();
    if (shapeResult.HasError()) {
        std::cerr << "[Jolt] BoxShape error: " << shapeResult.GetError() << std::endl;
        return;
    }

    JPH::BodyCreationSettings bodySettings(
        shapeResult.Get(),
        JPH::RVec3(obj.position.x, obj.position.y, obj.position.z),
        eulerDegreesToJoltQuat(obj.rotation),
        isDynamic ? JPH::EMotionType::Dynamic : JPH::EMotionType::Static,
        isDynamic ? Layers::MOVING : Layers::NON_MOVING
    );
    bodySettings.mFriction    = friction;
    bodySettings.mRestitution = restitution;

    JPH::BodyInterface& bodyInterface = physicsSystem->GetBodyInterface();
    JPH::BodyID bodyID = bodyInterface.CreateAndAddBody(
        bodySettings,
        isDynamic ? JPH::EActivation::Activate : JPH::EActivation::DontActivate
    );

    objectBodyIDs[objectIndex] = bodyID;
}

bool stepPhysics(float deltaTime, std::vector<Object>& objects) {
    if (!physicsSystem) return false;

    // Clamp deltaTime so a hitch/breakpoint doesn't cause a huge physics explosion
    float clampedDt = std::min(deltaTime, 0.05f);
    physicsAccumulator += clampedDt;

    // Fixed 90 Hz physics step (ideal for Quest 2 90Hz VR & desktop)
    constexpr float fixedDt = 1.0f / 90.0f;
    bool stepped = false;

    while (physicsAccumulator >= fixedDt) {
        physicsSystem->Update(fixedDt, 1, tempAllocator, jobSystem);
        physicsAccumulator -= fixedDt;
        stepped = true;
    }

    if (!stepped) return false;

    bool anyMoved = false;
    JPH::BodyInterface& bodyInterface = physicsSystem->GetBodyInterface();

    size_t count = std::min(objects.size(), objectBodyIDs.size());
    for (size_t i = 0; i < count; ++i) {
        JPH::BodyID id = objectBodyIDs[i];
        if (id.IsInvalid() || !bodyInterface.IsActive(id)) continue;

        JPH::RVec3 pos;
        JPH::Quat  rot;
        bodyInterface.GetPositionAndRotation(id, pos, rot);

        Object& obj = objects[i];
        obj.position = glm::vec3(static_cast<float>(pos.GetX()), static_cast<float>(pos.GetY()), static_cast<float>(pos.GetZ()));
        obj.rotation = joltQuatToEulerDegrees(rot);

        // Grab Jolt's exact world-space AABB directly for your BVH4!
        JPH::AABox worldBounds = bodyInterface.GetTransformedShape(id).GetWorldSpaceBounds();
        obj.minBounds = glm::vec3(worldBounds.mMin.GetX(), worldBounds.mMin.GetY(), worldBounds.mMin.GetZ());
        obj.maxBounds = glm::vec3(worldBounds.mMax.GetX(), worldBounds.mMax.GetY(), worldBounds.mMax.GetZ());
        obj.isDirty   = true;

        anyMoved = true;
    }

    return anyMoved;
}