#include "sharedComponents.h"
#include <algorithm>
#include <immintrin.h>
#include <limits>
#include <cstdint>
#include <glm/glm.hpp>

void mergeAABBs(
    const std::vector<Object>& objects,
    const std::vector<uint32_t>& objectIndices,
    uint32_t start,
    uint32_t end,
    glm::vec3& minBounds,
    glm::vec3& maxBounds)
{
    if (start >= end) {
        minBounds = glm::vec3(0.0f);
        maxBounds = glm::vec3(0.0f);
        return;
    }

    minBounds = objects[objectIndices[start]].minBounds;
    maxBounds = objects[objectIndices[start]].maxBounds;

    for (uint32_t i = start + 1; i < end; ++i) {
        minBounds = glm::min(minBounds, objects[objectIndices[i]].minBounds);
        maxBounds = glm::max(maxBounds, objects[objectIndices[i]].maxBounds);
    }
}


bool insideAABB(const glm::vec3& point, const glm::vec3& minBounds, const glm::vec3& maxBounds)
{
    return (point.x >= minBounds.x && point.x <= maxBounds.x) &&
           (point.y >= minBounds.y && point.y <= maxBounds.y) &&
           (point.z >= minBounds.z && point.z <= maxBounds.z);
}

bool AABBsintersect(const glm::vec3& minA, const glm::vec3& maxA, const glm::vec3& minB, const glm::vec3& maxB)
{
    return (minA.x <= maxB.x && maxA.x >= minB.x) &&
           (minA.y <= maxB.y && maxA.y >= minB.y) &&
           (minA.z <= maxB.z && maxA.z >= minB.z);
}

struct NodeRange {
    uint32_t start = 0;
    uint32_t count = 0;
};

void buildBVh2(
    const std::vector<Object>& objects,
    std::vector<BVH2Node>& bvhNodes,
    std::vector<uint32_t>& objectIndices)
{
    if (objects.empty()) return;

    int levels = static_cast<int>(std::log2(objects.size())) + 1;
    size_t totalNodes = (1ULL << levels) - 1;
    bvhNodes.resize(totalNodes);

    // 1. Fill objectIndices with 0, 1, 2, ... N-1
    objectIndices.resize(objects.size());
    for (uint32_t i = 0; i < objects.size(); ++i) objectIndices[i] = i;

    // 2. Track which slice [start, start + count) of objectIndices each node owns
    std::vector<NodeRange> ranges(totalNodes);
    ranges[0] = {0, static_cast<uint32_t>(objects.size())};

    glm::vec3 minBounds, maxBounds;
    mergeAABBs(objects, objectIndices, 0, objects.size(), minBounds, maxBounds);
    bvhNodes[0] = {minBounds, maxBounds, 1, 2, 0, 0};

    for (int i = 0; i < levels - 1; ++i) {
        int branches = 1 << i;
        for (int j = 0; j < branches; ++j) {
            int parentIndex = (1 << i) - 1 + j;
            int leftChildIndex = (1 << (i + 1)) - 1 + (j * 2);
            int rightChildIndex = leftChildIndex + 1;

            NodeRange parentRange = ranges[parentIndex];

            if (parentRange.count <= 1) {
                bvhNodes[parentIndex].leftChild = -1;
                bvhNodes[parentIndex].rightChild = -1;
                bvhNodes[parentIndex].objectIndexStart = parentRange.start;
                bvhNodes[parentIndex].objectCount = parentRange.count;
                continue;
            }

            bvhNodes[parentIndex].leftChild = leftChildIndex;
            bvhNodes[parentIndex].rightChild = rightChildIndex;

            glm::vec3 extent = bvhNodes[parentIndex].maxBounds - bvhNodes[parentIndex].minBounds;
            int axis = 0;
            if (extent.y > extent.x && extent.y >= extent.z) axis = 1;
            if (extent.z > extent.x && extent.z > extent.y) axis = 2;
            float splitValue = bvhNodes[parentIndex].minBounds[axis] + extent[axis] * 0.5f;

            uint32_t start = parentRange.start;
            uint32_t end = start + parentRange.count;
            auto midIt = std::partition(
                objectIndices.begin() + start,
                objectIndices.begin() + end,
                [&](uint32_t idx) {
                    float centroid = 0.5f * (objects[idx].minBounds[axis] + objects[idx].maxBounds[axis]);
                    return centroid < splitValue;
                }
            );

            uint32_t mid = static_cast<uint32_t>(std::distance(objectIndices.begin(), midIt));
            if (mid == start || mid == end) mid = start + parentRange.count / 2;

            ranges[leftChildIndex] = {start, mid - start};
            ranges[rightChildIndex] = {mid, end - mid};

            mergeAABBs(objects, objectIndices, start, mid, bvhNodes[leftChildIndex].minBounds, bvhNodes[leftChildIndex].maxBounds);
            mergeAABBs(objects, objectIndices, mid, end, bvhNodes[rightChildIndex].minBounds, bvhNodes[rightChildIndex].maxBounds);

        }
    }

    int lastLevelStart = (1 << (levels - 1)) - 1;
    for (size_t k = lastLevelStart; k < totalNodes; ++k) {
        bvhNodes[k].leftChild = -1;
        bvhNodes[k].rightChild = -1;
        bvhNodes[k].objectIndexStart = ranges[k].start;
        bvhNodes[k].objectCount = ranges[k].count;
    }
}

inline float nodeSurfaceArea(const BVH2Node& n) {
    glm::vec3 d = n.maxBounds - n.minBounds;
    return d.x * d.y + d.y * d.z + d.z * d.x;
}

void collapseRecursive(
    const std::vector<BVH2Node>& bvh2,
    int bvh2Idx,
    std::vector<BVH4Node>& bvh4,
    int bvh4Idx)
{
    // Collect up to 4 BVH2 children/grandchildren
    int slots[4] = {-1, -1, -1, -1};
    int slotCount = 0;

    const BVH2Node& root2 = bvh2[bvh2Idx];
    if (root2.leftChild != -1)  slots[slotCount++] = root2.leftChild;
    if (root2.rightChild != -1) slots[slotCount++] = root2.rightChild;

    // Pull grandchildren up until we have 4 slots or only leaves remain
    while (slotCount < 4) {
        int bestSlot = -1;
        float bestArea = -1.0f;

        for (int i = 0; i < slotCount; ++i) {
            const BVH2Node& candidate = bvh2[slots[i]];
            bool isInternal = (candidate.leftChild != -1 || candidate.rightChild != -1);
            if (isInternal) {
                float area = nodeSurfaceArea(candidate);
                if (area > bestArea) {
                    bestArea = area;
                    bestSlot = i;
                }
            }
        }

        if (bestSlot == -1) break; // All current slots are leaves

        const BVH2Node& toExpand = bvh2[slots[bestSlot]];
        slots[bestSlot] = toExpand.leftChild;
        slots[slotCount++] = toExpand.rightChild;
    }

    // Pack the 4 slots into SoA format
    for (int i = 0; i < 4; ++i) {
        if (i < slotCount && slots[i] != -1) {
            const BVH2Node& child2 = bvh2[slots[i]];
            bvh4[bvh4Idx].minX[i] = child2.minBounds.x;
            bvh4[bvh4Idx].maxX[i] = child2.maxBounds.x;
            bvh4[bvh4Idx].minY[i] = child2.minBounds.y;
            bvh4[bvh4Idx].maxY[i] = child2.maxBounds.y;
            bvh4[bvh4Idx].minZ[i] = child2.minBounds.z;
            bvh4[bvh4Idx].maxZ[i] = child2.maxBounds.z;

            bool isLeaf = (child2.leftChild == -1 && child2.rightChild == -1);
            if (isLeaf) {
                if (child2.objectCount == 0) {
                    bvh4[bvh4Idx].childIndex[i]  = UINT32_MAX;
                    bvh4[bvh4Idx].objectCount[i] = 0;
                } else {
                    bvh4[bvh4Idx].childIndex[i]  = child2.objectIndexStart;
                    bvh4[bvh4Idx].objectCount[i] = child2.objectCount;
                }
            } else {
                int nextBvh4Idx = static_cast<int>(bvh4.size());
                bvh4.emplace_back();
                bvh4[bvh4Idx].childIndex[i]  = static_cast<uint32_t>(nextBvh4Idx);
                bvh4[bvh4Idx].objectCount[i] = 0; // 0 marks internal node
                collapseRecursive(bvh2, slots[i], bvh4, nextBvh4Idx);
            }
        } else {
            // Pad unused lanes with inverted bounds so SIMD slab test always misses
            bvh4[bvh4Idx].minX[i] = std::numeric_limits<float>::max();
            bvh4[bvh4Idx].maxX[i] = std::numeric_limits<float>::lowest();
            bvh4[bvh4Idx].minY[i] = std::numeric_limits<float>::max();
            bvh4[bvh4Idx].maxY[i] = std::numeric_limits<float>::lowest();
            bvh4[bvh4Idx].minZ[i] = std::numeric_limits<float>::max();
            bvh4[bvh4Idx].maxZ[i] = std::numeric_limits<float>::lowest();
            bvh4[bvh4Idx].childIndex[i]  = UINT32_MAX;
            bvh4[bvh4Idx].objectCount[i] = 0;
        }
    }
}

void buildBVH4FromBVH2(const std::vector<BVH2Node>& bvh2, std::vector<BVH4Node>& bvh4)
{
    bvh4.clear();
    if (bvh2.empty()) return;

    bvh4.reserve(bvh2.size() / 2 + 1);
    bvh4.emplace_back(); // Root at index 0
    collapseRecursive(bvh2, 0, bvh4, 0);
}

Ray makeRay(const glm::vec3& origin, const glm::vec3& direction, float maxDist = std::numeric_limits<float>::max()) {
    glm::vec3 dir = glm::normalize(direction);
    glm::vec3 invDir(
        std::abs(dir.x) > 1e-8f ? 1.0f / dir.x : (dir.x >= 0.0f ? 1e8f : -1e8f),
        std::abs(dir.y) > 1e-8f ? 1.0f / dir.y : (dir.y >= 0.0f ? 1e8f : -1e8f),
        std::abs(dir.z) > 1e-8f ? 1.0f / dir.z : (dir.z >= 0.0f ? 1e8f : -1e8f)
    );
    return {origin, dir, invDir, maxDist};
}

inline bool intersectAABB(const Ray& ray, const glm::vec3& minB, const glm::vec3& maxB, float& outTMin) {
    glm::vec3 t0 = (minB - ray.origin) * ray.invDirection;
    glm::vec3 t1 = (maxB - ray.origin) * ray.invDirection;

    glm::vec3 tSmaller = glm::min(t0, t1);
    glm::vec3 tBigger  = glm::max(t0, t1);

    float tMin = std::max({tSmaller.x, tSmaller.y, tSmaller.z, 0.0f});
    float tMax = std::min({tBigger.x,  tBigger.y,  tBigger.z,  ray.maxDistance});

    outTMin = tMin;
    return tMin <= tMax;
}

inline int intersectBVH4NodeSIMD(const Ray& ray, const BVH4Node& node, float outTMin[4]) {
    __m128 origX = _mm_set1_ps(ray.origin.x);
    __m128 origY = _mm_set1_ps(ray.origin.y);
    __m128 origZ = _mm_set1_ps(ray.origin.z);

    __m128 invX = _mm_set1_ps(ray.invDirection.x);
    __m128 invY = _mm_set1_ps(ray.invDirection.y);
    __m128 invZ = _mm_set1_ps(ray.invDirection.z);

    __m128 t0x = _mm_mul_ps(_mm_sub_ps(_mm_load_ps(node.minX), origX), invX);
    __m128 t1x = _mm_mul_ps(_mm_sub_ps(_mm_load_ps(node.maxX), origX), invX);
    __m128 tMinX = _mm_min_ps(t0x, t1x);
    __m128 tMaxX = _mm_max_ps(t0x, t1x);

    __m128 t0y = _mm_mul_ps(_mm_sub_ps(_mm_load_ps(node.minY), origY), invY);
    __m128 t1y = _mm_mul_ps(_mm_sub_ps(_mm_load_ps(node.maxY), origY), invY);
    __m128 tMinY = _mm_min_ps(t0y, t1y);
    __m128 tMaxY = _mm_max_ps(t0y, t1y);

    __m128 t0z = _mm_mul_ps(_mm_sub_ps(_mm_load_ps(node.minZ), origZ), invZ);
    __m128 t1z = _mm_mul_ps(_mm_sub_ps(_mm_load_ps(node.maxZ), origZ), invZ);
    __m128 tMinZ = _mm_min_ps(t0z, t1z);
    __m128 tMaxZ = _mm_max_ps(t0z, t1z);

    __m128 tMin = _mm_max_ps(_mm_max_ps(tMinX, tMinY), _mm_max_ps(tMinZ, _mm_setzero_ps()));
    __m128 tMax = _mm_min_ps(_mm_min_ps(tMaxX, tMaxY), _mm_min_ps(tMaxZ, _mm_set1_ps(ray.maxDistance)));

    _mm_storeu_ps(outTMin, tMin);

    __m128 hitMaskVec = _mm_cmple_ps(tMin, tMax);
    return _mm_movemask_ps(hitMaskVec);
}

RayHit raycastBVH4(
    Ray ray,
    const std::vector<BVH4Node>& bvh4Nodes,
    const std::vector<uint32_t>& objectIndices,
    const std::vector<Object>& objects)
{
    RayHit closestHit;
    if (bvh4Nodes.empty()) return closestHit;

    uint32_t stack[64];
    int stackPtr = 0;
    stack[stackPtr++] = 0;

    while (stackPtr > 0) {
        uint32_t nodeIdx = stack[--stackPtr];
        const BVH4Node& node = bvh4Nodes[nodeIdx];

        float laneTMin[4];
        int hitMask = intersectBVH4NodeSIMD(ray, node, laneTMin);
        if (hitMask == 0) continue;

        struct StackCandidate {
            uint32_t childIdx;
            float tMin;
        };
        StackCandidate candidates[4];
        int candidateCount = 0;

        for (int i = 0; i < 4; ++i) {
            if ((hitMask & (1 << i)) == 0) continue;
            if (node.childIndex[i] == UINT32_MAX) continue;
            if (laneTMin[i] > ray.maxDistance) continue;

            if (node.objectCount[i] > 0) {
                uint32_t start = node.childIndex[i];
                uint32_t end = start + node.objectCount[i];
                for (uint32_t k = start; k < end; ++k) {
                    uint32_t objIdx = objectIndices[k];
                    float objT = 0.0f;
                    if (intersectAABB(ray, objects[objIdx].minBounds, objects[objIdx].maxBounds, objT)) {
                        if (objT < closestHit.distance) {
                            closestHit.distance = objT;
                            closestHit.objectIndex = static_cast<int>(objIdx);
                            closestHit.hitPoint = ray.origin + ray.direction * objT;
                            ray.maxDistance = objT;
                        }
                    }
                }
            } else {
                candidates[candidateCount++] = {node.childIndex[i], laneTMin[i]};
            }
        }

        for (int a = 0; a < candidateCount - 1; ++a) {
            for (int b = a + 1; b < candidateCount; ++b) {
                if (candidates[a].tMin < candidates[b].tMin) {
                    std::swap(candidates[a], candidates[b]);
                }
            }
        }

        for (int c = 0; c < candidateCount; ++c) {
            if (stackPtr < 64) {
                stack[stackPtr++] = candidates[c].childIdx;
            }
        }
    }

    return closestHit;
}
