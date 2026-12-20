#include "render.h"
#include "sharedComponents.h"
#include "spacial.h"
#include "physics.h"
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
        initPhysics();
        
        createObject(objects, 0, 5, glm::vec3(0,0,-2.5), glm::vec3(0), glm::vec3(20,20,1));
        createPhysicsBox(objects, 0, false);

        for(int x = -4; x < 5; ++x){
            for(int y = -4; y < 5; ++y){
                for(int z = 0; z < 5; ++z){
                    createObject(objects, 0, 4, glm::vec3(x*2, y*2, z*2), glm::vec3(0), glm::vec3(1));
                    createPhysicsBox(objects, objects.size()-1, true);
                }
            }
        }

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

            if (stepPhysics(deltaTime, objects)) {
                buildBVh2(objects, bvhNodes, objectIndices);
                buildBVH4FromBVH2(bvhNodes, bvh4Nodes);
            }
            
            tickRenderer(deltaTime, objects);
        }

        shutdownPhysics();
        endRenderer();
    } catch (const std::exception& e) {
        std::cerr << e.what() << std::endl;
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
