#pragma once
#define GLM_FORCE_DEFAULT_ALIGNED_GENTYPES
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/hash.hpp>
#include <glm/gtx/euler_angles.hpp>
#define PI 3.14159265358979323846f
#include <limits>
#include <cstdint>

struct Object {
    int meshID = 0;
    int textureID = 0;
    glm::vec3 position = glm::vec3(0.0f);
    glm::vec3 rotation = glm::vec3(0.0f); // Euler XYZ degrees (used when set manually)
    glm::quat orientation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    glm::vec3 scale = glm::vec3(1.0f);
    glm::vec3 localMin = glm::vec3(-0.5f);
    glm::vec3 localMax = glm::vec3(0.5f);
    glm::vec3 minBounds = glm::vec3(-0.5f);
    glm::vec3 maxBounds = glm::vec3(0.5f);
    glm::mat4 modelMatrix = glm::mat4(1.0f);
    bool isDirty = false;

    void updateTransformAndBounds() {
        modelMatrix = glm::translate(glm::mat4(1.0f), position)
                    * glm::mat4_cast(orientation)
                    * glm::scale(glm::mat4(1.0f), scale);

        glm::vec3 localCenter  = 0.5f * (localMin + localMax);
        glm::vec3 localExtents = 0.5f * (localMax - localMin);
        glm::vec3 worldCenter  = glm::vec3(modelMatrix * glm::vec4(localCenter, 1.0f));
        glm::vec3 worldExtents(
            std::abs(modelMatrix[0][0]) * localExtents.x + std::abs(modelMatrix[1][0]) * localExtents.y + std::abs(modelMatrix[2][0]) * localExtents.z,
            std::abs(modelMatrix[0][1]) * localExtents.x + std::abs(modelMatrix[1][1]) * localExtents.y + std::abs(modelMatrix[2][1]) * localExtents.z,
            std::abs(modelMatrix[0][2]) * localExtents.x + std::abs(modelMatrix[1][2]) * localExtents.y + std::abs(modelMatrix[2][2]) * localExtents.z
        );

        minBounds = worldCenter - worldExtents;
        maxBounds = worldCenter + worldExtents;
        isDirty   = true;
    }

    void setRotation(float x, float y, float z) {
        rotation = glm::vec3(x, y, z);
        glm::mat4 rotMat = glm::eulerAngleXYZ(glm::radians(x), glm::radians(y), glm::radians(z));
        orientation = glm::quat_cast(rotMat);
        updateTransformAndBounds();
    }

    void setPhysicsTransform(const glm::vec3& pos, const glm::quat& quat, const glm::vec3& worldMin, const glm::vec3& worldMax) {
        position    = pos;
        orientation = quat;
        modelMatrix = glm::translate(glm::mat4(1.0f), position)
                    * glm::mat4_cast(orientation)
                    * glm::scale(glm::mat4(1.0f), scale);
        minBounds   = worldMin;
        maxBounds   = worldMax;
        isDirty     = true;
    }

    void setPosition(float x, float y, float z) {
        position = glm::vec3(x, y, z);
        updateTransformAndBounds();
    }

    void setScale(float x, float y, float z) {
        scale = glm::vec3(x, y, z);
        updateTransformAndBounds();
    }
};

struct Ray {
    glm::vec3 origin;
    glm::vec3 direction;
    glm::vec3 invDirection;
    float maxDistance;
};

struct RayHit {
    int objectIndex = -1;
    float distance = std::numeric_limits<float>::max();
    glm::vec3 hitPoint = glm::vec3(0.0f);
    glm::vec3 hitNormal = glm::vec3(0.0f);
};

struct alignas(64) BVH4Node {
    float minX[4], maxX[4];
    float minY[4], maxY[4];
    float minZ[4], maxZ[4];

    uint32_t childIndex[4];
    uint32_t objectCount[4];
};

struct BVH2Node {
	glm::vec3 minBounds;
	glm::vec3 maxBounds;
	int leftChild;
	int rightChild;
	int objectIndexStart;
	int objectCount;
};