#pragma once
#include <glm/glm.hpp>
#define PI 3.14159265358979323846f
#include <limits>
#include <cstdint>

struct Object {
	int meshID;
	int textureID;
	glm::vec3 position;
	glm::vec3 rotation;
	glm::vec3 scale;
	glm::vec3 minBounds;
	glm::vec3 maxBounds;
    bool isDirty;

    void setRotation(float x,float y,float z){
        this->rotation = glm::vec3(x,y,z);
        this->isDirty = true;
    }

    void setPosition(float x,float y,float z){
        this->position = glm::vec3(x,y,z);
        this->isDirty = true;
    }

    void setScale(float x,float y,float z){
        this->scale = glm::vec3(x,y,z);
        this->isDirty = true;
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