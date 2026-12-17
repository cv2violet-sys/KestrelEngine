#pragma once
#include "sharedComponents.h"
#include <glm/glm.hpp>
#include <vector>

void startRenderer();
bool isRendererRunning();
void tickRenderer(float deltaTime, std::vector<Object>& objects);
void endRenderer();
void createObject(std::vector<Object>& objects,int meshID,int textureID,const glm::vec3& position,const glm::vec3& rotation,const glm::vec3& scale);
void updateBVH4DebugLines(const std::vector<BVH4Node>& bvhNodes);
void buildInstanceBuffers(const std::vector<Object>& objects);
glm::vec3 getCameraFront();
glm::vec3 getCameraPosition();
double getGpuTimeMs();