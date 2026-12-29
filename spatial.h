#pragma once
#include "sharedComponents.h"

void buildBVh2(const std::vector<Object>& objects, std::vector<BVH2Node>& bvhNodes, std::vector<uint32_t>& objectIndices);
void buildBVH4FromBVH2(const std::vector<BVH2Node>& bvh2, std::vector<BVH4Node>& bvh4);
RayHit raycastBVH4(Ray ray, const std::vector<BVH4Node>& bvh4Nodes, const std::vector<uint32_t>& objectIndices, const std::vector<Object>& objects);
Ray makeRay(const glm::vec3& origin, const glm::vec3& direction, float maxDist = std::numeric_limits<float>::max());
