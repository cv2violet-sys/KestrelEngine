#pragma once
#include "sharedComponents.h"
#include <vector>

void initPhysics();
void shutdownPhysics();

void createPhysicsBox(
    std::vector<Object>& objects,
    int objectIndex,
    bool isDynamic = true,
    float friction = 0.5f,
    float restitution = 0.2f
);

bool stepPhysics(float deltaTime, std::vector<Object>& objects);