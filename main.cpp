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
        for(int x = 0; x < 10; ++x){
            for(int y = 0; y < 10; ++y){
                for(int z = 0; z < 10; ++z){
            createObject(objects, 0, z % 5, glm::vec3(x * 3.0f,y * 3.0f,z * 3.0f), glm::vec3(0,0,0),glm::vec3(1,1,1));
                }
            }
        }
        auto aoc = std::chrono::steady_clock::now();
        std::chrono::duration<double> elapsed = aoc - boc;
        std::cout << "Created " << objects.size() << " objects in " << elapsed.count() * 1000.0 << " ms.\n";
        auto bvhStart = std::chrono::steady_clock::now();
        buildBVh2(objects, bvhNodes, objectIndices);
        auto bvhEnd = std::chrono::steady_clock::now();
        std::chrono::duration<double> bvhElapsed = bvhEnd - bvhStart;
        std::cout << "Built BVH with " << bvhNodes.size() << " nodes in " << bvhElapsed.count() * 1000.0 << " ms.\n";
        auto bvh4Start = std::chrono::steady_clock::now();
        buildBVH4FromBVH2(bvhNodes, bvh4Nodes);
        auto bvh4End = std::chrono::steady_clock::now();
        std::chrono::duration<double> bvh4Elapsed = bvh4End - bvh4Start;
        std::cout << "Built BVH4 with " << bvh4Nodes.size() << " nodes in " << bvh4Elapsed.count() * 1000.0 << " ms.\n";

        float totalTime = 0.0f;
        int totalFrames = 0;

        auto lastTime = std::chrono::steady_clock::now();
        while (isRendererRunning()) {
            auto currentTime = std::chrono::steady_clock::now();
            float deltaTime = std::chrono::duration<float>(currentTime - lastTime).count();
            lastTime = currentTime;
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
