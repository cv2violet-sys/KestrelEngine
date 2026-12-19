#include "render.h"
#include "sharedComponents.h"
#include "spacial.h"
#include <glm/glm.hpp>
#include <chrono>
#include <glm/glm.hpp>
#include <iostream>
#include <cstdlib>

std::vector<Object> objects;
std::vector<BVH2Node> bvhNodes;
std::vector<BVH4Node> bvh4Nodes;
std::vector<uint32_t> objectIndices;

int main() {
    try {
        startRenderer();
        auto boc = std::chrono::steady_clock::now();
        createObject(objects, 0, 5, glm::vec3(0.0f,0.0f,-3.0f), glm::vec3(0.0f), glm::vec3(20.0f, 20.0f, 1.0f));
        createObject(objects, 0, 5, glm::vec3(10.0f,0.0f,0.0f), glm::vec3(0.0f), glm::vec3(1.0f));
        auto aoc = std::chrono::steady_clock::now();

        float totalTime = 0.0f;
        int totalFrames = 0;

        auto lastTime = std::chrono::steady_clock::now();
        while (isRendererRunning()) {
            auto currentTime = std::chrono::steady_clock::now();
            float deltaTime = std::chrono::duration<float>(currentTime - lastTime).count();
            lastTime = currentTime;
            buildBVh2(objects, bvhNodes, objectIndices);
            buildBVH4FromBVH2(bvhNodes, bvh4Nodes);
            RayHit ray = raycastBVH4(makeRay(getCameraPosition(), getCameraFront(), 100.0f), bvh4Nodes, objectIndices, objects);

            totalTime += deltaTime;
            totalFrames++;

            if (totalTime >= 0.5f) {
                float averageFps = totalFrames / totalTime;
                std::cout << "CPU average Fps: " << averageFps << "| GPU last frame fps: " << 1000 / getGpuTimeMs() << '\n';

                totalTime = 0.0f;
                totalFrames = 0;
            }
            
            tickRenderer(deltaTime, objects);
        }

        endRenderer();
    } catch (const std::exception& e) {
        std::cerr << e.what() << std::endl;
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
