#include <glm/ext/vector_float3.hpp>
#include <vulkan/vulkan_core.h>
#define VULKAN_HPP_NO_STRUCT_CONSTRUCTORS
#define VULKAN_HPP_HANDLE_ERROR_OUT_OF_DATE_AS_SUCCESS

#include <algorithm>
#include <assert.h>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>
#include <array>
#include <vulkan/vulkan.hpp>
#include <vulkan/vk_enum_string_helper.h>
#include <unordered_map>

#if defined(__INTELLISENSE__) || !defined(USE_CPP20_MODULES)
#	include <vulkan/vulkan_raii.hpp>
#else
import vulkan_hpp;
#endif

#define GLFW_INCLUDE_VULKAN        // REQUIRED only for GLFW CreateWindowSurface.
#include <GLFW/glfw3.h>
#define GLM_FORCE_DEFAULT_ALIGNED_GENTYPES
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include "sharedComponents.h"
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/hash.hpp>
#include <glm/gtx/euler_angles.hpp>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define TINYOBJLOADER_IMPLEMENTATION
#include <tiny_obj_loader.h>

constexpr uint32_t WIDTH  = 800;
constexpr uint32_t HEIGHT = 600;
constexpr int MAX_FRAMES_IN_FLIGHT = 2;
constexpr int MAX_TEXTURES = 100;
constexpr int MAX_INSTANCES = 32768;

const std::vector<std::string> textures{"textures/white.png", "textures/red.png", "textures/green.png", "textures/blue.png", "textures/grey.png", "textures/tile.png"};
const std::vector<std::string> models{"models/cube.obj"};

const std::vector<char const *> validationLayers = {
    "VK_LAYER_KHRONOS_validation"};

#ifdef NDEBUG
constexpr bool enableValidationLayers = false;
#else
constexpr bool enableValidationLayers = true;
#endif

struct Vertex
{
	glm::vec3 pos;
	glm::vec3 color;
	glm::vec2 texCoord;
	glm::vec3 normal;

	static vk::VertexInputBindingDescription getBindingDescription()
	{
		return {.binding = 0, .stride = sizeof(Vertex), .inputRate = vk::VertexInputRate::eVertex};
	}

	static std::array<vk::VertexInputAttributeDescription, 4> getAttributeDescriptions()
	{
		return {{{.location = 0, .binding = 0, .format = vk::Format::eR32G32B32Sfloat, .offset = offsetof(Vertex, pos)},
		         {.location = 1, .binding = 0, .format = vk::Format::eR32G32B32Sfloat, .offset = offsetof(Vertex, color)},
		         {.location = 2, .binding = 0, .format = vk::Format::eR32G32Sfloat, .offset = offsetof(Vertex, texCoord)},
				 {.location = 3, .binding = 0, .format = vk::Format::eR32G32B32Sfloat, .offset = offsetof(Vertex, normal)}}};
	}

	bool operator==(const Vertex &other) const
	{
		return pos == other.pos && color == other.color && texCoord == other.texCoord && normal == other.normal;
	}
};

struct InstanceData {
	glm::mat4 model;
	uint32_t textureID;
	uint32_t _pad[3];
};

struct InstanceBatch {
	uint32_t firstInstance = 0;
	uint32_t instanceCount = 0;
};

template <>
struct std::hash<Vertex>
{
	size_t operator()(Vertex const &vertex) const noexcept
	{
		return (((hash<glm::vec3>()(vertex.pos) ^ (hash<glm::vec3>()(vertex.color) << 1)) >> 1) ^ (hash<glm::vec2>()(vertex.texCoord) << 1)) ^ (hash<glm::vec3>()(vertex.normal) << 1);
	}
};

struct UniformBufferObject
{
	glm::mat4 view;
	glm::mat4 proj;
	glm::vec4 sunDir;
};

struct Camera
{
    glm::vec3 position = glm::vec3(0.0f, -10.0f, 30.0f);
    glm::vec3 front    = glm::vec3(0.0f, 0.0f, -1.0f);
    glm::vec3 up       = glm::vec3(0.0f, 0.0f, 1.0f);

    float yaw   = -90.0f; // Looking toward -Z
    float pitch = 0.0f;
    float speed = 10.0f;

    glm::mat4 getViewMatrix() const {
        return glm::lookAt(position, position + front, up);
    }

    void updateVectors() {
        glm::vec3 direction;
        direction.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
        direction.z = sin(glm::radians(pitch));
        direction.y = -sin(glm::radians(yaw)) * cos(glm::radians(pitch));
        front = glm::normalize(direction);
    }
};

class rendercreation
{
  public:
	void start()
	{
		initWindow();
		initVulkan();
	}

	bool isRunning()
	{
		if(!glfwWindowShouldClose(window))
		{
			return true;
		}else{
			return false;
		}
	}

	void tick(float deltaTime, std::vector<Object>& objects)
	{
    	glfwPollEvents();
    	processInput(window, camera, deltaTime);
    	drawFrame(objects);
	}

	void end()
	{
		device.waitIdle();
		cleanup();
	}

	double getGpuTimeMs() const { return lastGpuTimeMs; }

	void createObject(std::vector<Object>& objects, int meshID, int textureID, const glm::vec3& position, const glm::vec3& rotation, const glm::vec3& scale)
	{
    	glm::mat4 model = glm::translate(glm::mat4(1.0f), position)
    	                * glm::eulerAngleXYZ(glm::radians(rotation.x), glm::radians(rotation.y), glm::radians(rotation.z))
    	                * glm::scale(glm::mat4(1.0f), scale);

    	const glm::vec3& localMin = meshes[meshID].minBounds;
    	const glm::vec3& localMax = meshes[meshID].maxBounds;

    	glm::vec3 corners[8] = {
    	    {localMin.x, localMin.y, localMin.z},
    	    {localMax.x, localMin.y, localMin.z},
    	    {localMin.x, localMax.y, localMin.z},
    	    {localMax.x, localMax.y, localMin.z},
    	    {localMin.x, localMin.y, localMax.z},
    	    {localMax.x, localMin.y, localMax.z},
    	    {localMin.x, localMax.y, localMax.z},
    	    {localMax.x, localMax.y, localMax.z}
    	};

    	glm::vec3 worldMin(std::numeric_limits<float>::max());
    	glm::vec3 worldMax(std::numeric_limits<float>::lowest());

    	for (int i = 0; i < 8; ++i) {
    	    glm::vec3 transformed = glm::vec3(model * glm::vec4(corners[i], 1.0f));
    	    worldMin = glm::min(worldMin, transformed);
    	    worldMax = glm::max(worldMax, transformed);
    	}

    	objects.emplace_back(Object{meshID, textureID, position, rotation, scale, worldMin, worldMax});
	}

	void initInstanceBuffer() {
		meshInstanceCounts.resize(meshes.size(), 0);
		meshWriteOffsets.resize(meshes.size(), 0);
		instanceBatches.resize(meshes.size());

		vk::DeviceSize singleFrameBytes = sizeof(InstanceData) * MAX_INSTANCES;
		vk::DeviceSize totalRingBytes   = singleFrameBytes * MAX_FRAMES_IN_FLIGHT;

		auto memProps = physicalDevice.getMemoryProperties();
		for (uint32_t i = 0; i < memProps.memoryTypeCount; ++i) {
			auto flags = memProps.memoryTypes[i].propertyFlags;
			auto heapSize = memProps.memoryHeaps[memProps.memoryTypes[i].heapIndex].size;
			if ((flags & vk::MemoryPropertyFlagBits::eDeviceLocal) &&
			    (flags & vk::MemoryPropertyFlagBits::eHostVisible) &&
			    (flags & vk::MemoryPropertyFlagBits::eHostCoherent) &&
			    heapSize >= totalRingBytes * 4) {
				hasDirectDeviceMemory = true;
				break;
			}
		}

		if (hasDirectDeviceMemory) {
			std::tie(instanceDeviceBuffer, instanceDeviceMemory) = createBuffer(
			    totalRingBytes,
			    vk::BufferUsageFlagBits::eVertexBuffer,
			    vk::MemoryPropertyFlagBits::eDeviceLocal |
			    vk::MemoryPropertyFlagBits::eHostVisible |
			    vk::MemoryPropertyFlagBits::eHostCoherent
			);
			mappedInstancePtr = static_cast<InstanceData*>(
			    instanceDeviceMemory.mapMemory(0, totalRingBytes)
			);
		} else {
			std::tie(instanceStagingBuffer, instanceStagingMemory) = createBuffer(
			    totalRingBytes,
			    vk::BufferUsageFlagBits::eTransferSrc,
			    vk::MemoryPropertyFlagBits::eHostVisible |
			    vk::MemoryPropertyFlagBits::eHostCoherent
			);
			mappedInstancePtr = static_cast<InstanceData*>(
			    instanceStagingMemory.mapMemory(0, totalRingBytes)
			);

			std::tie(instanceDeviceBuffer, instanceDeviceMemory) = createBuffer(
			    totalRingBytes,
			    vk::BufferUsageFlagBits::eVertexBuffer | vk::BufferUsageFlagBits::eTransferDst,
			    vk::MemoryPropertyFlagBits::eDeviceLocal
			);
		}
	}

	void updateInstanceBuffer(const std::vector<Object>& objects) {
		if (meshInstanceCounts.size() != meshes.size()) {
			meshInstanceCounts.resize(meshes.size(), 0);
			meshWriteOffsets.resize(meshes.size(), 0);
			instanceBatches.resize(meshes.size());
		}

		std::fill(meshInstanceCounts.begin(), meshInstanceCounts.end(), 0);

		for (const auto& obj : objects) {
			if (obj.meshID < 0 || obj.meshID >= static_cast<int>(meshes.size())) continue;
			meshInstanceCounts[obj.meshID]++;
		}

		uint32_t runningOffset = 0;
		for (size_t m = 0; m < meshes.size(); ++m) {
			instanceBatches[m].firstInstance = runningOffset;
			instanceBatches[m].instanceCount = meshInstanceCounts[m];
			meshWriteOffsets[m] = runningOffset;
			runningOffset += meshInstanceCounts[m];
		}

		activeInstanceCount = std::min(runningOffset, static_cast<uint32_t>(MAX_INSTANCES));
		InstanceData* frameBasePtr = mappedInstancePtr + (frameIndex * MAX_INSTANCES);

		for (const auto& obj : objects) {
			if (obj.meshID < 0 || obj.meshID >= static_cast<int>(meshes.size())) continue;
			uint32_t writeIdx = meshWriteOffsets[obj.meshID]++;
			if (writeIdx >= MAX_INSTANCES) continue;

			frameBasePtr[writeIdx] = InstanceData{
			    .model     = meshes[obj.meshID].getModelMatrix(obj.position, obj.rotation, obj.scale),
			    .textureID = static_cast<uint32_t>(obj.textureID)
			};
		}
	}

	void recordInstanceUpload(vk::raii::CommandBuffer& commandBuffer) {
		if (hasDirectDeviceMemory || activeInstanceCount == 0) return;

		vk::DeviceSize frameByteOffset = frameIndex * MAX_INSTANCES * sizeof(InstanceData);
		vk::DeviceSize copyBytes       = activeInstanceCount * sizeof(InstanceData);

		vk::BufferCopy copyRegion{
		    .srcOffset = frameByteOffset,
		    .dstOffset = frameByteOffset,
		    .size      = copyBytes
		};
		commandBuffer.copyBuffer(*instanceStagingBuffer, *instanceDeviceBuffer, copyRegion);

		vk::BufferMemoryBarrier2 barrier{
		    .srcStageMask        = vk::PipelineStageFlagBits2::eTransfer,
		    .srcAccessMask       = vk::AccessFlagBits2::eTransferWrite,
		    .dstStageMask        = vk::PipelineStageFlagBits2::eVertexInput,
		    .dstAccessMask       = vk::AccessFlagBits2::eVertexAttributeRead,
		    .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
		    .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
		    .buffer              = *instanceDeviceBuffer,
		    .offset              = frameByteOffset,
		    .size                = copyBytes
		};

		vk::DependencyInfo depInfo{
		    .bufferMemoryBarrierCount = 1,
		    .pBufferMemoryBarriers    = &barrier
		};
		commandBuffer.pipelineBarrier2(depInfo);
	}

	glm::vec3 getCameraPosition() const {
		return camera.position;
	}

	glm::vec3 getCameraFront() const {
		return camera.front;
	}

  private:
	GLFWwindow                      *window = nullptr;
	vk::raii::Context                context;
	vk::raii::Instance               instance       = nullptr;
	vk::raii::DebugUtilsMessengerEXT debugMessenger = nullptr;
	vk::raii::SurfaceKHR             surface        = nullptr;
	vk::raii::PhysicalDevice         physicalDevice = nullptr;
	vk::raii::Device                 device         = nullptr;
	uint32_t                         queueIndex     = ~0;
	vk::raii::Queue                  queue          = nullptr;
	vk::raii::SwapchainKHR           swapChain      = nullptr;
	std::vector<vk::Image>           swapChainImages;
	vk::SurfaceFormatKHR             swapChainSurfaceFormat;
	vk::Extent2D                     swapChainExtent;
	std::vector<vk::raii::ImageView> swapChainImageViews;

	vk::raii::DescriptorSetLayout cameraSetLayout = nullptr;
	vk::raii::DescriptorSetLayout textureSetLayout = nullptr;
	vk::raii::PipelineLayout pipelineLayout   = nullptr;
	vk::raii::Pipeline       graphicsPipeline = nullptr;
	vk::raii::CommandPool    commandPool      = nullptr;
	std::vector<vk::raii::CommandBuffer> commandBuffers;

	vk::raii::QueryPool timestampPool     = nullptr;
	float               timestampPeriodNs = 1.0f;
	double              lastGpuTimeMs     = 0.0;

	vk::raii::Buffer instanceStagingBuffer = nullptr;
	vk::raii::DeviceMemory instanceStagingMemory = nullptr;
	InstanceData* mappedInstancePtr = nullptr;

	vk::raii::Buffer instanceDeviceBuffer = nullptr;
	vk::raii::DeviceMemory instanceDeviceMemory = nullptr;
	bool hasDirectDeviceMemory = false;
	uint32_t activeInstanceCount = 0;

	std::vector<uint32_t> meshInstanceCounts;
	std::vector<uint32_t> meshWriteOffsets;
	std::vector<InstanceBatch> instanceBatches;

	struct Mesh {
    	vk::raii::Buffer vertexBuffer = nullptr;
    	vk::raii::DeviceMemory vertexBufferMemory = nullptr;
    	vk::raii::Buffer indexBuffer = nullptr;
    	vk::raii::DeviceMemory indexBufferMemory = nullptr;
    	uint32_t indexCount = 0;

		glm::vec3 minBounds;
		glm::vec3 maxBounds;

	    glm::mat4 getModelMatrix(glm::vec3 position, glm::vec3 rotation, glm::vec3 scale) const 
		{
	        glm::mat4 model = glm::mat4(1.0f);
	        model = glm::translate(model, position);
	        model *= glm::eulerAngleXYZ( glm::radians(rotation.x), glm::radians(rotation.y), glm::radians(rotation.z));
	        model = glm::scale(model, scale);
	        return model;
	    }

	    // Accepts vk::PipelineLayout (which vk::raii::PipelineLayout converts to automatically!)
	    void draw(vk::raii::CommandBuffer& commandBuffer, vk::PipelineLayout layout, glm::vec3 position, glm::vec3 rotation, glm::vec3 scale) const 
		{
	        glm::mat4 model = getModelMatrix(position, rotation, scale);
	        commandBuffer.pushConstants(layout, vk::ShaderStageFlagBits::eVertex, 0, sizeof(glm::mat4), &model);
	        commandBuffer.bindVertexBuffers(0, *vertexBuffer, {0});
	        commandBuffer.bindIndexBuffer(*indexBuffer, 0, vk::IndexType::eUint32);
	        commandBuffer.drawIndexed(indexCount, 1, 0, 0, 0);
	    }
	};

		Mesh loadMesh(const std::string& path) {
		std::vector<Vertex> tempVertices;
		std::vector<uint32_t> tempIndices;

		tinyobj::attrib_t attrib;
		std::vector<tinyobj::shape_t> shapes;
		std::vector<tinyobj::material_t> materials;
		std::string warn, err;

		if (!tinyobj::LoadObj(&attrib, &shapes, &materials, &warn, &err, path.c_str())) {
			throw std::runtime_error(warn + err);
		}

		glm::vec3 minBounds(std::numeric_limits<float>::max());
		glm::vec3 maxBounds(std::numeric_limits<float>::lowest());

		std::unordered_map<Vertex, uint32_t> uniqueVertices{};
		for (const auto& shape : shapes) {
			for (size_t i = 0; i + 2 < shape.mesh.indices.size(); i += 3) {
				tinyobj::index_t triIdx[3] = {
					shape.mesh.indices[i + 0],
					shape.mesh.indices[i + 1],
					shape.mesh.indices[i + 2]
				};

				glm::vec3 triPos[3];
				for (int c = 0; c < 3; ++c) {
					triPos[c] = {
						attrib.vertices[3 * triIdx[c].vertex_index + 0],
						attrib.vertices[3 * triIdx[c].vertex_index + 1],
						attrib.vertices[3 * triIdx[c].vertex_index + 2]
					};
				}

				// Fallback flat triangle normal if the .obj has no normal data
				glm::vec3 edge1 = triPos[1] - triPos[0];
				glm::vec3 edge2 = triPos[2] - triPos[0];
				glm::vec3 faceNormal = glm::cross(edge1, edge2);
				float len = glm::length(faceNormal);
				faceNormal = (len > 1e-6f) ? (faceNormal / len) : glm::vec3(0.0f, 0.0f, 1.0f);

				for (int c = 0; c < 3; ++c) {
					Vertex vertex{};
					vertex.pos = triPos[c];

					if (triIdx[c].texcoord_index >= 0 && !attrib.texcoords.empty()) {
						vertex.texCoord = {
							attrib.texcoords[2 * triIdx[c].texcoord_index + 0],
							1.0f - attrib.texcoords[2 * triIdx[c].texcoord_index + 1]
						};
					} else {
						vertex.texCoord = {0.0f, 0.0f};
					}

					if (triIdx[c].normal_index >= 0 && !attrib.normals.empty()) {
						vertex.normal = glm::normalize(glm::vec3{
							attrib.normals[3 * triIdx[c].normal_index + 0],
							attrib.normals[3 * triIdx[c].normal_index + 1],
							attrib.normals[3 * triIdx[c].normal_index + 2]
						});
					} else {
						vertex.normal = faceNormal;
					}

					vertex.color = {1.0f, 1.0f, 1.0f};

					auto [it, inserted] = uniqueVertices.insert({vertex, static_cast<uint32_t>(tempVertices.size())});
					if (inserted) {
						tempVertices.push_back(vertex);
						minBounds = glm::min(minBounds, vertex.pos);
						maxBounds = glm::max(maxBounds, vertex.pos);
					}
					tempIndices.push_back(it->second);
				}
			}
		}

		if (tempVertices.empty()) {
			minBounds = glm::vec3(0.0f);
			maxBounds = glm::vec3(0.0f);
		}

		Mesh mesh;
		mesh.indexCount = static_cast<uint32_t>(tempIndices.size());
		mesh.minBounds = minBounds;
		mesh.maxBounds = maxBounds;

		vk::DeviceSize vertexBufferSize = sizeof(tempVertices[0]) * tempVertices.size();
		auto [vStaging, vStagingMem] = createBuffer(vertexBufferSize, vk::BufferUsageFlagBits::eTransferSrc, vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
		void* vData = vStagingMem.mapMemory(0, vertexBufferSize);
		memcpy(vData, tempVertices.data(), vertexBufferSize);
		vStagingMem.unmapMemory();

		std::tie(mesh.vertexBuffer, mesh.vertexBufferMemory) = createBuffer(vertexBufferSize, vk::BufferUsageFlagBits::eVertexBuffer | vk::BufferUsageFlagBits::eTransferDst, vk::MemoryPropertyFlagBits::eDeviceLocal);
		copyBuffer(vStaging, mesh.vertexBuffer, vertexBufferSize);

		vk::DeviceSize indexBufferSize = sizeof(tempIndices[0]) * tempIndices.size();
		auto [iStaging, iStagingMem] = createBuffer(indexBufferSize, vk::BufferUsageFlagBits::eTransferSrc, vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
		void* iData = iStagingMem.mapMemory(0, indexBufferSize);
		memcpy(iData, tempIndices.data(), indexBufferSize);
		iStagingMem.unmapMemory();

		std::tie(mesh.indexBuffer, mesh.indexBufferMemory) = createBuffer(indexBufferSize, vk::BufferUsageFlagBits::eIndexBuffer | vk::BufferUsageFlagBits::eTransferDst, vk::MemoryPropertyFlagBits::eDeviceLocal);
		copyBuffer(iStaging, mesh.indexBuffer, indexBufferSize);

		return mesh;
	}

	std::vector<Mesh> meshes;

	struct MeshInstancePool {
	    vk::raii::Buffer buffer = nullptr;
	    vk::raii::DeviceMemory memory = nullptr;
	    uint32_t instanceCount = 0;
	    int textureID = 0;
	};
	std::vector<MeshInstancePool> instancePools;

	std::vector<vk::raii::Image>        textureImage;
	std::vector<vk::raii::DeviceMemory> textureImageMemory;
	std::vector<vk::raii::ImageView>    textureImageView;

	vk::raii::Sampler      textureSampler     = nullptr;
	vk::raii::Image        depthImage         = nullptr;
	vk::raii::DeviceMemory depthImageMemory   = nullptr;
	vk::raii::ImageView    depthImageView     = nullptr;

	std::vector<vk::raii::Buffer>       uniformBuffers;
	std::vector<vk::raii::DeviceMemory> uniformBuffersMemory;
	std::vector<void *>                 uniformBuffersMapped;

	vk::raii::DescriptorPool             descriptorPool = nullptr;
	std::vector<vk::raii::DescriptorSet> cameraDescriptorSets;
	vk::raii::DescriptorSet textureDescriptorSet = nullptr;

	std::vector<vk::raii::Semaphore> presentCompleteSemaphores;
	std::vector<vk::raii::Semaphore> renderFinishedSemaphores;
	std::vector<vk::raii::Fence>     inFlightFences;

	std::vector<const char *> requiredDeviceExtension = {
	    vk::KHRSwapchainExtensionName};
	
	uint32_t frameIndex = 0;
	bool framebufferResized = false;

	Camera camera;

	void initWindow()
	{
    	glfwInit();
    	glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

    	window = glfwCreateWindow(WIDTH, HEIGHT, "Vulkan", nullptr, nullptr);
		glfwSetWindowUserPointer(window, this);
		glfwSetFramebufferSizeCallback(window, framebufferResizeCallback);
	}

	static void framebufferResizeCallback(GLFWwindow* window, int width, int height)
	{
		auto app = reinterpret_cast<rendercreation*>(glfwGetWindowUserPointer(window));
    	app->framebufferResized = true;

	}


	void initVulkan()
	{
		createInstance();
		setupDebugMessenger();
		createSurface();
		pickPhysicalDevice();
		createLogicalDevice();
		createSwapChain();
		createImageViews();
		createDescriptorSetLayout();
		createGraphicsPipeline();
		createCommandPool();
		createQueryPool();
		createDepthResources();
        for (int i = 0; i < static_cast<int>(textures.size()); i++) {
            createTextureImage(i);
            createTextureImageView(i);
        }
		createTextureSampler();
		createMeshes();
		initInstanceBuffer();
		createUniformBuffers();
		createDescriptorPool();
		createDescriptorSets();
		createCommandBuffers();
		createSyncObjects();
	}

	void cleanup()
	{
		if (mappedInstancePtr) {
			if (hasDirectDeviceMemory) {
				instanceDeviceMemory.unmapMemory();
			} else {
				instanceStagingMemory.unmapMemory();
			}
			mappedInstancePtr = nullptr;
		}
		cleanupSwapChain();

		// Explicitly destroy vk::raii handles before main() exits
		instanceDeviceBuffer = nullptr;
		instanceDeviceMemory = nullptr;
		instanceStagingBuffer = nullptr;
		instanceStagingMemory = nullptr;
		timestampPool = nullptr;
		descriptorPool = nullptr;
		uniformBuffers.clear();
		uniformBuffersMemory.clear();
		textureSampler = nullptr;
		textureImageView.clear();
		textureImage.clear();
		textureImageMemory.clear();
		meshes.clear();
		inFlightFences.clear();
		renderFinishedSemaphores.clear();
		presentCompleteSemaphores.clear();
		commandBuffers.clear();
		commandPool = nullptr;
		graphicsPipeline = nullptr;
		pipelineLayout = nullptr;
		textureSetLayout = nullptr;
		cameraSetLayout = nullptr;
		device = nullptr;
		surface = nullptr;
		debugMessenger = nullptr;
		instance = nullptr;

		glfwDestroyWindow(window);
		glfwTerminate();
	}

	void createInstance()
	{
		constexpr vk::ApplicationInfo appInfo{.pApplicationName   = "Hello Triangle",
		                                      .applicationVersion = VK_MAKE_VERSION(1, 0, 0),
		                                      .pEngineName        = "No Engine",
		                                      .engineVersion      = VK_MAKE_VERSION(1, 0, 0),
		                                      .apiVersion         = vk::ApiVersion14};

		// Get the required layers
		std::vector<char const *> requiredLayers;
		if (enableValidationLayers)
		{
			requiredLayers.assign(validationLayers.begin(), validationLayers.end());
		}

		// Check if the required layers are supported by the Vulkan implementation.
		auto layerProperties    = context.enumerateInstanceLayerProperties();
		auto unsupportedLayerIt = std::ranges::find_if(requiredLayers,
		                                               [&layerProperties](auto const &requiredLayer) {
			                                               return std::ranges::none_of(layerProperties,
			                                                                           [requiredLayer](auto const &layerProperty) { return strcmp(layerProperty.layerName, requiredLayer) == 0; });
		                                               });
		if (unsupportedLayerIt != requiredLayers.end())
		{
			throw std::runtime_error("Required layer not supported: " + std::string(*unsupportedLayerIt));
		}

		// Get the required extensions.
		auto requiredExtensions = getRequiredInstanceExtensions();

		// Check if the required extensions are supported by the Vulkan implementation.
		auto extensionProperties = context.enumerateInstanceExtensionProperties();
		auto unsupportedPropertyIt =
		    std::ranges::find_if(requiredExtensions,
		                         [&extensionProperties](auto const &requiredExtension) {
			                         return std::ranges::none_of(extensionProperties,
			                                                     [requiredExtension](auto const &extensionProperty) { return strcmp(extensionProperty.extensionName, requiredExtension) == 0; });
		                         });
		if (unsupportedPropertyIt != requiredExtensions.end())
		{
			throw std::runtime_error("Required extension not supported: " + std::string(*unsupportedPropertyIt));
		}

		vk::InstanceCreateInfo createInfo{.pApplicationInfo        = &appInfo,
		                                  .enabledLayerCount       = static_cast<uint32_t>(requiredLayers.size()),
		                                  .ppEnabledLayerNames     = requiredLayers.data(),
		                                  .enabledExtensionCount   = static_cast<uint32_t>(requiredExtensions.size()),
		                                  .ppEnabledExtensionNames = requiredExtensions.data()};
		instance = vk::raii::Instance(context, createInfo);
	}

	void createQueryPool()
	{
	    vk::PhysicalDeviceProperties props = physicalDevice.getProperties();
	    timestampPeriodNs = props.limits.timestampPeriod;

	    vk::QueryPoolCreateInfo poolInfo{
	        .queryType  = vk::QueryType::eTimestamp,
	        .queryCount = MAX_FRAMES_IN_FLIGHT * 2
	    };
	    timestampPool = vk::raii::QueryPool(device, poolInfo);
	    timestampPool.reset(0, MAX_FRAMES_IN_FLIGHT * 2);
	}



	void setupDebugMessenger()
	{
		if (!enableValidationLayers)
			return;

		vk::DebugUtilsMessageSeverityFlagsEXT severityFlags(vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning |
		                                                    vk::DebugUtilsMessageSeverityFlagBitsEXT::eError);
		vk::DebugUtilsMessageTypeFlagsEXT     messageTypeFlags(
            vk::DebugUtilsMessageTypeFlagBitsEXT::eGeneral | vk::DebugUtilsMessageTypeFlagBitsEXT::ePerformance | vk::DebugUtilsMessageTypeFlagBitsEXT::eValidation);
		vk::DebugUtilsMessengerCreateInfoEXT debugUtilsMessengerCreateInfoEXT{.messageSeverity = severityFlags,
		                                                                      .messageType     = messageTypeFlags,
		                                                                      .pfnUserCallback = &debugCallback};
		debugMessenger = instance.createDebugUtilsMessengerEXT(debugUtilsMessengerCreateInfoEXT);
	}

	void createSurface()
	{
		VkSurfaceKHR _surface;
		if (glfwCreateWindowSurface(*instance, window, nullptr, &_surface) != VK_SUCCESS)
		{
			throw std::runtime_error("failed to create window surface!");
		}
		surface = vk::raii::SurfaceKHR(instance, _surface);
	}

	bool isDeviceSuitable(vk::raii::PhysicalDevice const &physicalDevice)
	{
		// Check if the physicalDevice supports the Vulkan 1.3 API version
		bool supportsVulkan1_3 = physicalDevice.getProperties().apiVersion >= VK_API_VERSION_1_3;

		// Check if any of the queue families support both graphics and presentation to our surface
		auto     queueFamilies = physicalDevice.getQueueFamilyProperties();
		uint32_t qfpIndex      = 0;
		bool     supportsGraphicsAndPresent =
		    std::ranges::any_of(queueFamilies,
		                        [&physicalDevice, &surface = this->surface, &qfpIndex](auto const &qfp) {
			                        bool const suitable = (qfp.queueFlags & vk::QueueFlagBits::eGraphics) && physicalDevice.getSurfaceSupportKHR(qfpIndex, *surface);
			                        qfpIndex++;
			                        return suitable;
		                        });

		// Check if all required physicalDevice extensions are available
		auto availableDeviceExtensions = physicalDevice.enumerateDeviceExtensionProperties();
		bool supportsAllRequiredExtensions =
		    std::ranges::all_of(requiredDeviceExtension,
		                        [&availableDeviceExtensions](auto const &requiredDeviceExtension) {
			                        return std::ranges::any_of(availableDeviceExtensions,
			                                                   [requiredDeviceExtension](auto const &availableDeviceExtension) { return strcmp(availableDeviceExtension.extensionName, requiredDeviceExtension) == 0; });
		                        });

		// Check if the physicalDevice supports the required features
		auto features                 = physicalDevice.template getFeatures2<vk::PhysicalDeviceFeatures2,
																			 vk::PhysicalDeviceVulkan12Features,
		                                                                     vk::PhysicalDeviceVulkan13Features,
		                                                                     vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT>();
		bool supportsRequiredFeatures = features.template get<vk::PhysicalDeviceFeatures2>().features.samplerAnisotropy &&
		    							features.template get<vk::PhysicalDeviceVulkan12Features>().shaderSampledImageArrayNonUniformIndexing &&
		    							features.template get<vk::PhysicalDeviceVulkan12Features>().descriptorBindingPartiallyBound &&
		                                features.template get<vk::PhysicalDeviceVulkan13Features>().dynamicRendering &&
		                                features.template get<vk::PhysicalDeviceVulkan13Features>().synchronization2 &&
		                                features.template get<vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT>().extendedDynamicState;

		// Return true if the physicalDevice meets all the criteria
		return supportsVulkan1_3 && supportsGraphicsAndPresent && supportsAllRequiredExtensions && supportsRequiredFeatures;
	}

	void pickPhysicalDevice()
	{
		std::vector<vk::raii::PhysicalDevice> physicalDevices = instance.enumeratePhysicalDevices();
		auto const                            devIter         = std::ranges::find_if(physicalDevices, [&](auto const &physicalDevice) { return isDeviceSuitable(physicalDevice); });
		if (devIter == physicalDevices.end())
		{
			throw std::runtime_error("failed to find a suitable GPU!");
		}
		physicalDevice = *devIter;
	}

	void createLogicalDevice()
	{
		std::vector<vk::QueueFamilyProperties> queueFamilyProperties = physicalDevice.getQueueFamilyProperties();

		// get the first index into queueFamilyProperties which supports both graphics and present
		for (uint32_t qfpIndex = 0; qfpIndex < queueFamilyProperties.size(); qfpIndex++)
		{
			if ((queueFamilyProperties[qfpIndex].queueFlags & vk::QueueFlagBits::eGraphics) &&
			    physicalDevice.getSurfaceSupportKHR(qfpIndex, *surface))
			{
				// found a queue family that supports both graphics and present
				queueIndex = qfpIndex;
				break;
			}
		}
		if (queueIndex == ~0)
		{
			throw std::runtime_error("Could not find a queue for graphics and present -> terminating");
		}

		// query for Vulkan 1.2 and 1.3 features
		vk::StructureChain<
		    vk::PhysicalDeviceFeatures2,
		    vk::PhysicalDeviceVulkan12Features,
		    vk::PhysicalDeviceVulkan13Features,
		    vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT> featureChain = {
		    {.features = {.samplerAnisotropy = true}},
		    {.shaderSampledImageArrayNonUniformIndexing = true, .descriptorBindingPartiallyBound = true},
		    {.synchronization2 = true, .dynamicRendering = true},
		    {.extendedDynamicState = true}
		};

		// create a Device
		float                     queuePriority = 0.5f;
		vk::DeviceQueueCreateInfo deviceQueueCreateInfo{.queueFamilyIndex = queueIndex, .queueCount = 1, .pQueuePriorities = &queuePriority};
		vk::DeviceCreateInfo      deviceCreateInfo{.pNext                   = &featureChain.get<vk::PhysicalDeviceFeatures2>(),
		                                           .queueCreateInfoCount    = 1,
		                                           .pQueueCreateInfos       = &deviceQueueCreateInfo,
		                                           .enabledExtensionCount   = static_cast<uint32_t>(requiredDeviceExtension.size()),
		                                           .ppEnabledExtensionNames = requiredDeviceExtension.data()};

		device = vk::raii::Device(physicalDevice, deviceCreateInfo);
		queue  = vk::raii::Queue(device, queueIndex, 0);
	}

	void createSwapChain()
	{
		vk::SurfaceCapabilitiesKHR surfaceCapabilities = physicalDevice.getSurfaceCapabilitiesKHR(*surface);
		swapChainExtent                                = chooseSwapExtent(surfaceCapabilities);
		uint32_t minImageCount                         = chooseSwapMinImageCount(surfaceCapabilities);

		std::vector<vk::SurfaceFormatKHR> availableFormats = physicalDevice.getSurfaceFormatsKHR(*surface);
		swapChainSurfaceFormat                             = chooseSwapSurfaceFormat(availableFormats);

		std::vector<vk::PresentModeKHR> availablePresentModes = physicalDevice.getSurfacePresentModesKHR(*surface);
		vk::PresentModeKHR              presentMode           = chooseSwapPresentMode(availablePresentModes);

		vk::SwapchainCreateInfoKHR swapChainCreateInfo{.surface          = *surface,
		                                               .minImageCount    = minImageCount,
		                                               .imageFormat      = swapChainSurfaceFormat.format,
		                                               .imageColorSpace  = swapChainSurfaceFormat.colorSpace,
		                                               .imageExtent      = swapChainExtent,
		                                               .imageArrayLayers = 1,
		                                               .imageUsage       = vk::ImageUsageFlagBits::eColorAttachment,
		                                               .imageSharingMode = vk::SharingMode::eExclusive,
		                                               .preTransform     = surfaceCapabilities.currentTransform,
		                                               .compositeAlpha   = vk::CompositeAlphaFlagBitsKHR::eOpaque,
		                                               .presentMode      = presentMode,
		                                               .clipped          = true};

		swapChain       = vk::raii::SwapchainKHR(device, swapChainCreateInfo);
		swapChainImages = swapChain.getImages();
	}

	void cleanupSwapChain()
	{
    	depthImageView = nullptr;
    	depthImage = nullptr;
    	depthImageMemory = nullptr;

    	swapChainImageViews.clear();
    	swapChain = nullptr;
	}

	void recreateSwapChain()
	{
    	int width = 0, height = 0;
			while (width == 0 || height == 0)
			{
    	    glfwGetFramebufferSize(window, &width, &height);
    	    glfwWaitEvents();
			}

    	device.waitIdle();

    	cleanupSwapChain();
    	createSwapChain();
    	createImageViews();
    	createDepthResources();
}

	void createImageViews()
	{
	  assert(swapChainImageViews.empty());

	  swapChainImageViews.reserve(swapChainImages.size());
	  for ( auto &image: swapChainImages )
	  {
	    swapChainImageViews.emplace_back(createImageView(image, swapChainSurfaceFormat.format, vk::ImageAspectFlagBits::eColor));
	  }
	}

	void createDescriptorSetLayout()
	{
		vk::DescriptorSetLayoutBinding camerabinding{
		    .binding = 0, 
			.descriptorType = vk::DescriptorType::eUniformBuffer, 
			.descriptorCount = 1, 
			.stageFlags = vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment};
		vk::DescriptorSetLayoutCreateInfo cameraLayoutInfo{.bindingCount = 1, .pBindings = &camerabinding};
		cameraSetLayout = vk::raii::DescriptorSetLayout(device, cameraLayoutInfo);

		vk::DescriptorSetLayoutBinding texturebinding{
		    .binding         = 0,
		    .descriptorType  = vk::DescriptorType::eCombinedImageSampler,
		    .descriptorCount = MAX_TEXTURES,
		    .stageFlags      = vk::ShaderStageFlagBits::eFragment
		};

		vk::DescriptorBindingFlags bindingFlags = vk::DescriptorBindingFlagBits::ePartiallyBound;
		vk::DescriptorSetLayoutBindingFlagsCreateInfo bindingFlagsInfo{
		    .bindingCount  = 1,
		    .pBindingFlags = &bindingFlags
		};

		vk::DescriptorSetLayoutCreateInfo textureLayoutInfo{
		    .pNext        = &bindingFlagsInfo,
		    .bindingCount = 1,
		    .pBindings    = &texturebinding
		};
		textureSetLayout = vk::raii::DescriptorSetLayout(device, textureLayoutInfo);
	}


	void createGraphicsPipeline()
	{
		vk::raii::ShaderModule shaderModule = createShaderModule(readFile("shaders/slang.spv"));

		vk::PipelineShaderStageCreateInfo vertShaderStageInfo{.stage = vk::ShaderStageFlagBits::eVertex, .module = shaderModule, .pName = "vertMain"};
		vk::PipelineShaderStageCreateInfo fragShaderStageInfo{.stage = vk::ShaderStageFlagBits::eFragment, .module = shaderModule, .pName = "fragMain"};
		vk::PipelineShaderStageCreateInfo shaderStages[] = {vertShaderStageInfo, fragShaderStageInfo};

		// Binding 0 = advances once per vertex (mesh geometry)
		// Binding 1 = advances once per instance (each object's glm::mat4)
		std::array<vk::VertexInputBindingDescription, 2> bindingDescriptions = {{
		    {.binding = 0, .stride = sizeof(Vertex),       .inputRate = vk::VertexInputRate::eVertex},
		    {.binding = 1, .stride = sizeof(InstanceData), .inputRate = vk::VertexInputRate::eInstance}
		}};

		std::array<vk::VertexInputAttributeDescription, 9> attributeDescriptions = {{
		    // Binding 0: Per-vertex data
		    {.location = 0, .binding = 0, .format = vk::Format::eR32G32B32Sfloat,    .offset = offsetof(Vertex, pos)},
		    {.location = 1, .binding = 0, .format = vk::Format::eR32G32B32Sfloat,    .offset = offsetof(Vertex, color)},
		    {.location = 2, .binding = 0, .format = vk::Format::eR32G32B32Sfloat,    .offset = offsetof(Vertex, texCoord)},
			{.location = 3, .binding = 0, .format = vk::Format::eR32G32B32Sfloat,    .offset = offsetof(Vertex, normal)},

		    // Binding 1: Per-instance InstanceData
		    {.location = 4, .binding = 1, .format = vk::Format::eR32G32B32A32Sfloat, .offset = 0},
		    {.location = 5, .binding = 1, .format = vk::Format::eR32G32B32A32Sfloat, .offset = 16},
		    {.location = 6, .binding = 1, .format = vk::Format::eR32G32B32A32Sfloat, .offset = 32},
		    {.location = 7, .binding = 1, .format = vk::Format::eR32G32B32A32Sfloat, .offset = 48},
		    {.location = 8, .binding = 1, .format = vk::Format::eR32Uint,            .offset = offsetof(InstanceData, textureID)}
		}};

		vk::PipelineVertexInputStateCreateInfo vertexInputInfo{
		    .vertexBindingDescriptionCount   = static_cast<uint32_t>(bindingDescriptions.size()),
		    .pVertexBindingDescriptions      = bindingDescriptions.data(),
    		.vertexAttributeDescriptionCount = static_cast<uint32_t>(attributeDescriptions.size()),
    		.pVertexAttributeDescriptions    = attributeDescriptions.data()
		};
		vk::PipelineInputAssemblyStateCreateInfo inputAssembly{.topology = vk::PrimitiveTopology::eTriangleList};
		vk::PipelineViewportStateCreateInfo      viewportState{.viewportCount = 1, .scissorCount = 1};

		vk::PipelineRasterizationStateCreateInfo rasterizer{.depthClampEnable        = vk::False,
		                                                    .rasterizerDiscardEnable = vk::False,
		                                                    .polygonMode             = vk::PolygonMode::eFill,
		                                                    .cullMode                = vk::CullModeFlagBits::eBack,
		                                                    .frontFace               = vk::FrontFace::eCounterClockwise,
		                                                    .depthBiasEnable         = vk::False,
		                                                    .lineWidth               = 1.0f};

		vk::PipelineMultisampleStateCreateInfo multisampling{.rasterizationSamples = vk::SampleCountFlagBits::e1, .sampleShadingEnable = vk::False};

		vk::PipelineDepthStencilStateCreateInfo depthStencil{
		    .depthTestEnable       = vk::True,
		    .depthWriteEnable      = vk::True,
		    .depthCompareOp        = vk::CompareOp::eGreater,
		    .depthBoundsTestEnable = vk::False,
		    .stencilTestEnable     = vk::False};
		vk::PipelineColorBlendAttachmentState colorBlendAttachment{
		    .blendEnable    = vk::False,
		    .colorWriteMask = vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG | vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA};

		vk::PipelineColorBlendStateCreateInfo colorBlending{
		    .logicOpEnable = vk::False, .logicOp = vk::LogicOp::eCopy, .attachmentCount = 1, .pAttachments = &colorBlendAttachment};

		std::vector<vk::DynamicState>      dynamicStates = {vk::DynamicState::eViewport, vk::DynamicState::eScissor};
		vk::PipelineDynamicStateCreateInfo dynamicState{.dynamicStateCount = static_cast<uint32_t>(dynamicStates.size()), .pDynamicStates = dynamicStates.data()};

		vk::PushConstantRange pushConstantRange{
    	.stageFlags = vk::ShaderStageFlagBits::eVertex,
    	.offset = 0,
    	.size = sizeof(glm::mat4)};

		std::array<vk::DescriptorSetLayout, 2> setLayouts = {*cameraSetLayout, *textureSetLayout};

		vk::PipelineLayoutCreateInfo pipelineLayoutInfo{.setLayoutCount = static_cast<uint32_t>(setLayouts.size()), .pSetLayouts = setLayouts.data(), .pushConstantRangeCount = 1, .pPushConstantRanges = &pushConstantRange};
		pipelineLayout = vk::raii::PipelineLayout(device, pipelineLayoutInfo);

		vk::Format depthFormat = findDepthFormat();

		vk::StructureChain<vk::GraphicsPipelineCreateInfo, vk::PipelineRenderingCreateInfo> pipelineCreateInfoChain = {
		    {.stageCount          = 2,
		     .pStages             = shaderStages,
		     .pVertexInputState   = &vertexInputInfo,
		     .pInputAssemblyState = &inputAssembly,
		     .pViewportState      = &viewportState,
		     .pRasterizationState = &rasterizer,
		     .pMultisampleState   = &multisampling,
		     .pDepthStencilState  = &depthStencil,
		     .pColorBlendState    = &colorBlending,
		     .pDynamicState       = &dynamicState,
		     .layout              = pipelineLayout,
		     .renderPass          = nullptr},
		    {.colorAttachmentCount = 1, .pColorAttachmentFormats = &swapChainSurfaceFormat.format, .depthAttachmentFormat = depthFormat}};

		graphicsPipeline = vk::raii::Pipeline(device, nullptr, pipelineCreateInfoChain.get<vk::GraphicsPipelineCreateInfo>());
	}

	void createCommandPool()
	{
		vk::CommandPoolCreateInfo poolInfo{.flags            = vk::CommandPoolCreateFlagBits::eResetCommandBuffer,
		                                   .queueFamilyIndex = queueIndex};
		commandPool = vk::raii::CommandPool(device, poolInfo);
	}

	void createDepthResources()
	{
		vk::Format depthFormat = findDepthFormat();
		std::tie(depthImage, depthImageMemory) = createImage(swapChainExtent.width, swapChainExtent.height, depthFormat, vk::ImageTiling::eOptimal, vk::ImageUsageFlagBits::eDepthStencilAttachment, vk::MemoryPropertyFlagBits::eDeviceLocal);
		depthImageView                         = createImageView(depthImage, depthFormat, vk::ImageAspectFlagBits::eDepth);
	}

	vk::Format findSupportedFormat(const std::vector<vk::Format>& candidates, vk::ImageTiling tiling, vk::FormatFeatureFlags features) {
    	for (const auto format : candidates) {
        	vk::FormatProperties props = physicalDevice.getFormatProperties(format);

    	    if (((tiling == vk::ImageTiling::eLinear) && ((props.linearTilingFeatures & features) == features)) ||
    	        ((tiling == vk::ImageTiling::eOptimal) && ((props.optimalTilingFeatures & features) == features)))
    	    {
    	      return format;
    	    }
    	}

    	throw std::runtime_error("failed to find supported format!");
	}

	vk::Format findDepthFormat()
	{
    	return findSupportedFormat({vk::Format::eD32Sfloat, vk::Format::eD32SfloatS8Uint, vk::Format::eD24UnormS8Uint},
                               vk::ImageTiling::eOptimal,
                               vk::FormatFeatureFlagBits::eDepthStencilAttachment);
	}

	void createTextureImage(int texture_index)
	{
		int            texWidth, texHeight, texChannels;
		stbi_uc       *pixels    = stbi_load(textures[texture_index].c_str(), &texWidth, &texHeight, &texChannels, STBI_rgb_alpha);
		vk::DeviceSize imageSize = texWidth * texHeight * 4;

		if (!pixels)
		{
			throw std::runtime_error("failed to load texture image '" + textures[texture_index] + "': " + stbi_failure_reason());
		}

		auto [stagingBuffer, stagingBufferMemory] =
		    createBuffer(imageSize, vk::BufferUsageFlagBits::eTransferSrc, vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);

		void *data = stagingBufferMemory.mapMemory(0, imageSize);
		memcpy(data, pixels, imageSize);
		stagingBufferMemory.unmapMemory();

		stbi_image_free(pixels);

		auto [img, mem] = createImage(texWidth,
                              texHeight,
                              vk::Format::eR8G8B8A8Srgb,
                              vk::ImageTiling::eOptimal,
                              vk::ImageUsageFlagBits::eTransferDst | vk::ImageUsageFlagBits::eSampled,
                              vk::MemoryPropertyFlagBits::eDeviceLocal);

		textureImage.emplace_back(std::move(img));
		textureImageMemory.emplace_back(std::move(mem));

		vk::raii::CommandBuffer commandBuffer = beginSingleTimeCommands();
		transitionImageLayout(commandBuffer, textureImage.back(), vk::ImageLayout::eUndefined, vk::ImageLayout::eTransferDstOptimal);
		copyBufferToImage(commandBuffer, stagingBuffer, textureImage.back(), static_cast<uint32_t>(texWidth), static_cast<uint32_t>(texHeight));
		transitionImageLayout(commandBuffer, textureImage.back(), vk::ImageLayout::eTransferDstOptimal, vk::ImageLayout::eShaderReadOnlyOptimal);
		endSingleTimeCommands(std::move(commandBuffer));
	}

	void createTextureImageView(int texture_index)
	{
		textureImageView.emplace_back(
        createImageView(*textureImage[texture_index], vk::Format::eR8G8B8A8Srgb, vk::ImageAspectFlagBits::eColor)
    	);
	}

	void createTextureSampler()
	{
		vk::PhysicalDeviceProperties properties = physicalDevice.getProperties();
		vk::SamplerCreateInfo        samplerInfo{.magFilter        = vk::Filter::eLinear,
		                                         .minFilter        = vk::Filter::eLinear,
		                                         .mipmapMode       = vk::SamplerMipmapMode::eLinear,
		                                         .addressModeU     = vk::SamplerAddressMode::eRepeat,
		                                         .addressModeV     = vk::SamplerAddressMode::eRepeat,
		                                         .addressModeW     = vk::SamplerAddressMode::eRepeat,
		                                         .mipLodBias       = 0.0f,
		                                         .anisotropyEnable = vk::True,
		                                         .maxAnisotropy    = properties.limits.maxSamplerAnisotropy,
		                                         .compareEnable    = vk::False,
		                                         .compareOp        = vk::CompareOp::eAlways};
		textureSampler = vk::raii::Sampler(device, samplerInfo);
	}

	vk::raii::ImageView createImageView(vk::Image const &image, vk::Format format, vk::ImageAspectFlags aspectFlags)
	{
		vk::ImageViewCreateInfo viewInfo{
		    .image            = image,
		    .viewType         = vk::ImageViewType::e2D,
		    .format           = format,
		    .subresourceRange = {.aspectMask = aspectFlags, .baseMipLevel = 0, .levelCount = 1, .baseArrayLayer = 0, .layerCount = 1}};
		return vk::raii::ImageView(device, viewInfo);
	}

	void transitionImageLayout(vk::raii::CommandBuffer &commandBuffer, const vk::raii::Image &image, vk::ImageLayout oldLayout, vk::ImageLayout newLayout)
	{
		vk::ImageMemoryBarrier barrier{.oldLayout           = oldLayout,
		                               .newLayout           = newLayout,
		                               .srcQueueFamilyIndex = vk::QueueFamilyIgnored,
		                               .dstQueueFamilyIndex = vk::QueueFamilyIgnored,
		                               .image               = image,
		                               .subresourceRange    = {.aspectMask = vk::ImageAspectFlagBits::eColor, .levelCount = 1, .layerCount = 1}};

		vk::PipelineStageFlags sourceStage;
		vk::PipelineStageFlags destinationStage;

		if (oldLayout == vk::ImageLayout::eUndefined && newLayout == vk::ImageLayout::eTransferDstOptimal)
		{
			barrier.srcAccessMask = {};
			barrier.dstAccessMask = vk::AccessFlagBits::eTransferWrite;

			sourceStage      = vk::PipelineStageFlagBits::eTopOfPipe;
			destinationStage = vk::PipelineStageFlagBits::eTransfer;
		}
		else if (oldLayout == vk::ImageLayout::eTransferDstOptimal && newLayout == vk::ImageLayout::eShaderReadOnlyOptimal)
		{
			barrier.srcAccessMask = vk::AccessFlagBits::eTransferWrite;
			barrier.dstAccessMask = vk::AccessFlagBits::eShaderRead;

			sourceStage      = vk::PipelineStageFlagBits::eTransfer;
			destinationStage = vk::PipelineStageFlagBits::eFragmentShader;
		}
		else
		{
			throw std::invalid_argument("unsupported layout transition!");
		}
		commandBuffer.pipelineBarrier(sourceStage, destinationStage, {}, {}, {}, barrier);
	}

	void copyBufferToImage(vk::raii::CommandBuffer &commandBuffer, const vk::raii::Buffer &buffer, vk::raii::Image &image, uint32_t width, uint32_t height)
	{
		vk::BufferImageCopy region{.bufferOffset      = 0,
                           .bufferRowLength   = 0,
                           .bufferImageHeight = 0,
                           .imageSubresource  = {.aspectMask = vk::ImageAspectFlagBits::eColor, .mipLevel = 0, .baseArrayLayer = 0, .layerCount = 1},
                           .imageOffset       = {0, 0, 0},
                           .imageExtent       = {width, height, 1}};
		commandBuffer.copyBufferToImage(buffer, image, vk::ImageLayout::eTransferDstOptimal, region);
	}

	std::pair<vk::raii::Image, vk::raii::DeviceMemory> createImage(uint32_t width, uint32_t height, vk::Format format, vk::ImageTiling tiling, vk::ImageUsageFlags usage, vk::MemoryPropertyFlags properties )
	{
	  vk::ImageCreateInfo imageInfo{.imageType   = vk::ImageType::e2D,
                                .format      = format,
                                .extent      = {width, height, 1},
                                .mipLevels   = 1,
                                .arrayLayers = 1,
                                .samples     = vk::SampleCountFlagBits::e1,
                                .tiling      = tiling,
                                .usage       = usage,
                                .sharingMode = vk::SharingMode::eExclusive};

	  vk::raii::Image image = vk::raii::Image(device, imageInfo);

	  vk::MemoryRequirements memRequirements = image.getMemoryRequirements();
	  vk::MemoryAllocateInfo allocInfo{.allocationSize  = memRequirements.size,
	                                   .memoryTypeIndex = findMemoryType(memRequirements.memoryTypeBits, properties)};
	  vk::raii::DeviceMemory imageMemory = vk::raii::DeviceMemory(device, allocInfo);
	  image.bindMemory(imageMemory, 0);

	  return {std::move(image), std::move(imageMemory)};
	}

	vk::raii::CommandBuffer beginSingleTimeCommands()
	{
	  vk::CommandBufferAllocateInfo allocInfo{.commandPool = commandPool, .level = vk::CommandBufferLevel::ePrimary, .commandBufferCount = 1};
	  vk::raii::CommandBuffer       commandBuffer = std::move(vk::raii::CommandBuffers(device, allocInfo).front());

	  vk::CommandBufferBeginInfo beginInfo{.flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit};
	  commandBuffer.begin(beginInfo);

	  return std::move(commandBuffer);
	}

	void endSingleTimeCommands(vk::raii::CommandBuffer &&commandBuffer)
	{
	  commandBuffer.end();

	  vk::SubmitInfo submitInfo{.commandBufferCount = 1, .pCommandBuffers = &*commandBuffer};
	  queue.submit(submitInfo, nullptr);
	  queue.waitIdle();
	}

	std::pair<vk::raii::Buffer, vk::raii::DeviceMemory> createBuffer(vk::DeviceSize size, vk::BufferUsageFlags usage, vk::MemoryPropertyFlags properties)
	{
	  vk::BufferCreateInfo   bufferInfo{.size = size, .usage = usage, .sharingMode = vk::SharingMode::eExclusive};
	  vk::raii::Buffer       buffer          = vk::raii::Buffer(device, bufferInfo);
	  vk::MemoryRequirements memRequirements = buffer.getMemoryRequirements();
	  vk::MemoryAllocateInfo allocInfo{.allocationSize = memRequirements.size, .memoryTypeIndex = findMemoryType(memRequirements.memoryTypeBits, properties)};
	  vk::raii::DeviceMemory bufferMemory = vk::raii::DeviceMemory(device, allocInfo);
	  buffer.bindMemory(*bufferMemory, 0);
	  return {std::move(buffer), std::move(bufferMemory)};
	}

	void createMeshes() {
		for(const auto& model : models){
    		Mesh mesh = loadMesh(model);
    		meshes.push_back(std::move(mesh));
		}
	}

	void createUniformBuffers()
	{
	    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++)
	    {
	        vk::DeviceSize bufferSize = sizeof(UniformBufferObject);
	        auto [buffer, bufferMem]  = createBuffer(
	            bufferSize, vk::BufferUsageFlagBits::eUniformBuffer, vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
	        uniformBuffers.emplace_back(std::move(buffer));
	        uniformBuffersMemory.emplace_back(std::move(bufferMem));
	        uniformBuffersMapped.emplace_back( uniformBuffersMemory.back().mapMemory(0, bufferSize));
	    }
	}

	void copyBuffer(vk::raii::Buffer &srcBuffer, vk::raii::Buffer &dstBuffer, vk::DeviceSize size)
	{
	  vk::raii::CommandBuffer commandCopyBuffer = beginSingleTimeCommands();
	  commandCopyBuffer.copyBuffer(*srcBuffer, *dstBuffer, vk::BufferCopy{.size = size});
	  endSingleTimeCommands(std::move(commandCopyBuffer));
	}

	uint32_t findMemoryType(uint32_t typeFilter, vk::MemoryPropertyFlags properties) 
	{
		vk::PhysicalDeviceMemoryProperties memProperties = physicalDevice.getMemoryProperties();

		for (uint32_t i = 0; i < memProperties.memoryTypeCount; i++)
		{
    		if ((typeFilter & (1 << i)) && (memProperties.memoryTypes[i].propertyFlags & properties) == properties)
    		{
    		    return i;
    		}
		}

		throw std::runtime_error("failed to find suitable memory type!");
	}

	void createDescriptorPool()
	{
		std::array<vk::DescriptorPoolSize, 2> poolSize{{{.type = vk::DescriptorType::eUniformBuffer, .descriptorCount = MAX_FRAMES_IN_FLIGHT},
		                                                {.type = vk::DescriptorType::eCombinedImageSampler, .descriptorCount = MAX_TEXTURES}}};
		vk::DescriptorPoolCreateInfo          poolInfo{.flags         = vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet,
		                                               .maxSets       = MAX_FRAMES_IN_FLIGHT + MAX_TEXTURES,
		                                               .poolSizeCount = static_cast<uint32_t>(poolSize.size()),
		                                               .pPoolSizes    = poolSize.data()};
		descriptorPool = vk::raii::DescriptorPool(device, poolInfo);
	}

	void createDescriptorSets()
	{
		std::vector<vk::DescriptorSetLayout> cameraLayouts(MAX_FRAMES_IN_FLIGHT, cameraSetLayout);
		vk::DescriptorSetAllocateInfo        cameraAllocInfo{
		    .descriptorPool     = descriptorPool,
		    .descriptorSetCount = static_cast<uint32_t>(cameraLayouts.size()),
		    .pSetLayouts        = cameraLayouts.data()};

		cameraDescriptorSets.clear();
		cameraDescriptorSets = device.allocateDescriptorSets(cameraAllocInfo);

		for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++)
		{
			vk::DescriptorBufferInfo bufferInfo{
        	    .buffer = uniformBuffers[i],
        	    .offset = 0,
        	    .range  = sizeof(UniformBufferObject)};

        	vk::WriteDescriptorSet cameraWrite{
        	    .dstSet          = cameraDescriptorSets[i],
        	    .dstBinding      = 0,
        	    .dstArrayElement = 0,
        	    .descriptorCount = 1,
        	    .descriptorType  = vk::DescriptorType::eUniformBuffer,
        	    .pBufferInfo     = &bufferInfo};

        	device.updateDescriptorSets(cameraWrite, {});
		}

		std::vector<vk::DescriptorSetLayout> textureLayouts(textures.size(), *textureSetLayout);
				vk::DescriptorSetAllocateInfo textureAllocInfo{
		    .descriptorPool     = descriptorPool,
		    .descriptorSetCount = 1,
		    .pSetLayouts        = &*textureSetLayout
		};
		textureDescriptorSet = std::move(device.allocateDescriptorSets(textureAllocInfo).front());

		std::vector<vk::DescriptorImageInfo> imageInfos(textures.size());
		for (size_t i = 0; i < textures.size(); i++) {
			imageInfos[i] = {
			    .sampler     = textureSampler,
			    .imageView   = textureImageView[i],
			    .imageLayout = vk::ImageLayout::eShaderReadOnlyOptimal
			};
		}

		vk::WriteDescriptorSet textureWrite{
		    .dstSet          = *textureDescriptorSet,
		    .dstBinding      = 0,
		    .dstArrayElement = 0,
		    .descriptorCount = static_cast<uint32_t>(imageInfos.size()),
		    .descriptorType  = vk::DescriptorType::eCombinedImageSampler,
		    .pImageInfo      = imageInfos.data()
		};
		device.updateDescriptorSets(textureWrite, {});
	}

	void createCommandBuffers()
	{
		vk::CommandBufferAllocateInfo allocInfo{.commandPool = commandPool, .level = vk::CommandBufferLevel::ePrimary, .commandBufferCount = MAX_FRAMES_IN_FLIGHT};
    	commandBuffers = vk::raii::CommandBuffers( device, allocInfo );
	}

	void recordCommandBuffer(uint32_t imageIndex,const std::vector<Object>& objects)
	{
		auto &commandBuffer = commandBuffers[frameIndex];
		commandBuffer.begin({});

		uint32_t queryStart = frameIndex * 2;
    	uint32_t queryEnd   = queryStart + 1;
    	commandBuffer.resetQueryPool(*timestampPool, queryStart, 2);
    	commandBuffer.writeTimestamp2(vk::PipelineStageFlagBits2::eTopOfPipe, *timestampPool, queryStart);

		// Before starting rendering, transition the swapchain image to vk::ImageLayout::eColorAttachmentOptimal
		transition_image_layout(
		    swapChainImages[imageIndex],
		    vk::ImageLayout::eUndefined,
		    vk::ImageLayout::eColorAttachmentOptimal,
		    {},                                                        // srcAccessMask (no need to wait for previous operations)
		    vk::AccessFlagBits2::eColorAttachmentWrite,                // dstAccessMask
		    vk::PipelineStageFlagBits2::eColorAttachmentOutput,        // srcStage
		    vk::PipelineStageFlagBits2::eColorAttachmentOutput,        // dstStage
		    vk::ImageAspectFlagBits::eColor);

		// Transition depth image to depth attachment optimal layout
		transition_image_layout(
		    *depthImage,
		    vk::ImageLayout::eUndefined,
		    vk::ImageLayout::eDepthAttachmentOptimal,
		    vk::AccessFlagBits2::eDepthStencilAttachmentWrite,
		    vk::AccessFlagBits2::eDepthStencilAttachmentWrite,
		    vk::PipelineStageFlagBits2::eEarlyFragmentTests | vk::PipelineStageFlagBits2::eLateFragmentTests,
		    vk::PipelineStageFlagBits2::eEarlyFragmentTests | vk::PipelineStageFlagBits2::eLateFragmentTests,
		    vk::ImageAspectFlagBits::eDepth);

		vk::ClearValue clearColor = vk::ClearColorValue(0.0f, 0.0f, 0.0f, 1.0f);
		vk::ClearValue clearDepth = vk::ClearDepthStencilValue(0.0f, 0);

		vk::RenderingAttachmentInfo colorAttachmentInfo = {
		    .imageView   = swapChainImageViews[imageIndex],
		    .imageLayout = vk::ImageLayout::eColorAttachmentOptimal,
		    .loadOp      = vk::AttachmentLoadOp::eClear,
		    .storeOp     = vk::AttachmentStoreOp::eStore,
		    .clearValue  = clearColor};

		vk::RenderingAttachmentInfo depthAttachmentInfo = {
		    .imageView   = depthImageView,
		    .imageLayout = vk::ImageLayout::eDepthAttachmentOptimal,
		    .loadOp      = vk::AttachmentLoadOp::eClear,
		    .storeOp     = vk::AttachmentStoreOp::eDontCare,
		    .clearValue  = clearDepth};

		vk::RenderingInfo renderingInfo = {
		    .renderArea           = {.offset = {0, 0}, .extent = swapChainExtent},
		    .layerCount           = 1,
		    .colorAttachmentCount = 1,
		    .pColorAttachments    = &colorAttachmentInfo,
		    .pDepthAttachment     = &depthAttachmentInfo};
		
		recordInstanceUpload(commandBuffer);
		commandBuffer.beginRendering(renderingInfo);
		commandBuffer.bindPipeline(vk::PipelineBindPoint::eGraphics, *graphicsPipeline);
		// Negative height flips Y for Vulkan; see Uniform buffers.
		commandBuffer.setViewport(0, vk::Viewport(0.0f, static_cast<float>(swapChainExtent.height), static_cast<float>(swapChainExtent.width), -static_cast<float>(swapChainExtent.height), 0.0f, 1.0f));
		commandBuffer.setScissor(0, vk::Rect2D(vk::Offset2D(0, 0), swapChainExtent));

		commandBuffer.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, pipelineLayout, 0, *cameraDescriptorSets[frameIndex], nullptr);
		commandBuffer.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, pipelineLayout, 1, *textureDescriptorSet, nullptr);

		vk::DeviceSize frameByteOffset = frameIndex * MAX_INSTANCES * sizeof(InstanceData);
		commandBuffer.bindVertexBuffers(1, *instanceDeviceBuffer, frameByteOffset);

		for (size_t m = 0; m < instanceBatches.size(); ++m) {
			const auto& batch = instanceBatches[m];
			if (batch.instanceCount == 0) continue;

			commandBuffer.bindVertexBuffers(0, *meshes[m].vertexBuffer, {0});
			commandBuffer.bindIndexBuffer(*meshes[m].indexBuffer, 0, vk::IndexType::eUint32);
			commandBuffer.drawIndexed(meshes[m].indexCount, batch.instanceCount, 0, 0, batch.firstInstance);
		}

		commandBuffer.endRendering();	

		// After rendering, transition the swapchain image to vk::ImageLayout::ePresentSrcKHR
		transition_image_layout(
		    swapChainImages[imageIndex],
		    vk::ImageLayout::eColorAttachmentOptimal,
		    vk::ImageLayout::ePresentSrcKHR,
		    vk::AccessFlagBits2::eColorAttachmentWrite,                // srcAccessMask
		    {},                                                        // dstAccessMask
		    vk::PipelineStageFlagBits2::eColorAttachmentOutput,        // srcStage
		    vk::PipelineStageFlagBits2::eBottomOfPipe,                 // dstStage
		    vk::ImageAspectFlagBits::eColor);
		
		commandBuffer.writeTimestamp2(vk::PipelineStageFlagBits2::eBottomOfPipe, *timestampPool, queryEnd);
		
		commandBuffer.end();
	}

	void transition_image_layout(
	    vk::Image               image,
	    vk::ImageLayout         old_layout,
	    vk::ImageLayout         new_layout,
	    vk::AccessFlags2        src_access_mask,
	    vk::AccessFlags2        dst_access_mask,
	    vk::PipelineStageFlags2 src_stage_mask,
	    vk::PipelineStageFlags2 dst_stage_mask,
		vk::ImageAspectFlags    image_aspect_flags)
	{
		vk::ImageMemoryBarrier2 barrier = {
		    .srcStageMask        = src_stage_mask,
		    .srcAccessMask       = src_access_mask,
		    .dstStageMask        = dst_stage_mask,
		    .dstAccessMask       = dst_access_mask,
		    .oldLayout           = old_layout,
		    .newLayout           = new_layout,
		    .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
		    .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
		    .image               = image,
		    .subresourceRange    = {
		           .aspectMask     = image_aspect_flags,
		           .baseMipLevel   = 0,
		           .levelCount     = 1,
		           .baseArrayLayer = 0,
		           .layerCount     = 1}};
		vk::DependencyInfo dependency_info = {
		    .dependencyFlags         = {},
		    .imageMemoryBarrierCount = 1,
		    .pImageMemoryBarriers    = &barrier};
		commandBuffers[frameIndex].pipelineBarrier2(dependency_info);
	}

	void drawFrame(const std::vector<Object>& objects)
	{
		// Note: inFlightFences, presentCompleteSemaphores, and commandBuffers are indexed by frameIndex,
		//       while renderFinishedSemaphores is indexed by imageIndex
		auto fenceResult = device.waitForFences(*inFlightFences[frameIndex], vk::True, UINT64_MAX);
		if (fenceResult != vk::Result::eSuccess)
		{
			throw std::runtime_error("failed to wait for fence!");
		}

		auto [queryRes, timestamps] = timestampPool.getResults<uint64_t>(
		    frameIndex * 2,
		    2,
		    sizeof(uint64_t) * 2,
		    sizeof(uint64_t),
		    vk::QueryResultFlagBits::e64
		);

		if (queryRes == vk::Result::eSuccess && timestamps[1] >= timestamps[0])
		{
    		double gpuTimeNs = static_cast<double>(timestamps[1] - timestamps[0]) * static_cast<double>(timestampPeriodNs);
    		lastGpuTimeMs = gpuTimeNs / 1'000'000.0;
		}

		auto [result, imageIndex] = swapChain.acquireNextImage(UINT64_MAX, *presentCompleteSemaphores[frameIndex], nullptr);

		// Due to VULKAN_HPP_HANDLE_ERROR_OUT_OF_DATE_AS_SUCCESS being defined, eErrorOutOfDateKHR can be checked as a result
		// here and does not need to be caught by an exception.
		if (result == vk::Result::eErrorOutOfDateKHR)
		{
			recreateSwapChain();
			return;
		}
		// On other success codes than eSuccess and eSuboptimalKHR we just throw an exception.
		// On any error code, aquireNextImage already threw an exception.
		if (result != vk::Result::eSuccess && result != vk::Result::eSuboptimalKHR)
		{
			assert(result == vk::Result::eTimeout || result == vk::Result::eNotReady);
			throw std::runtime_error("failed to acquire swap chain image!");
		}

		// Only reset the fence if we are submitting work
		device.resetFences(*inFlightFences[frameIndex]);

		updateInstanceBuffer(objects);

		commandBuffers[frameIndex].reset();
		recordCommandBuffer(imageIndex, objects);

		updateUniformBuffer(frameIndex);

		vk::PipelineStageFlags waitDestinationStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput);
		const vk::SubmitInfo   submitInfo{.waitSemaphoreCount   = 1,
		                                  .pWaitSemaphores      = &*presentCompleteSemaphores[frameIndex],
		                                  .pWaitDstStageMask    = &waitDestinationStageMask,
		                                  .commandBufferCount   = 1,
		                                  .pCommandBuffers      = &*commandBuffers[frameIndex],
		                                  .signalSemaphoreCount = 1,
		                                  .pSignalSemaphores    = &*renderFinishedSemaphores[imageIndex]};
		queue.submit(submitInfo, *inFlightFences[frameIndex]);

		const vk::PresentInfoKHR presentInfoKHR{.waitSemaphoreCount = 1,
		                                        .pWaitSemaphores    = &*renderFinishedSemaphores[imageIndex],
		                                        .swapchainCount     = 1,
		                                        .pSwapchains        = &*swapChain,
		                                        .pImageIndices      = &imageIndex};
		result = queue.presentKHR(presentInfoKHR);
		// Due to VULKAN_HPP_HANDLE_ERROR_OUT_OF_DATE_AS_SUCCESS being defined, eErrorOutOfDateKHR can be checked as a result
		// here and does not need to be caught by an exception.
		if ((result == vk::Result::eSuboptimalKHR) || (result == vk::Result::eErrorOutOfDateKHR) || framebufferResized)
		{
			framebufferResized = false;
			recreateSwapChain();
		}
		else
		{
			assert(result == vk::Result::eSuccess);
		}
		frameIndex = (frameIndex + 1) % MAX_FRAMES_IN_FLIGHT;
	}

	void updateUniformBuffer(uint32_t currentImage)
	{
		UniformBufferObject ubo{};
		ubo.view = camera.getViewMatrix();

		float fovY   = glm::radians(45.0f);
		float aspect = static_cast<float>(swapChainExtent.width) / static_cast<float>(swapChainExtent.height);
		float nearZ  = 0.1f;
		float f      = 1.0f / tan(fovY * 0.5f);

		ubo.proj = glm::mat4(0.0f);
		ubo.proj[0][0] = f / aspect;
		ubo.proj[1][1] = f;
		ubo.proj[2][2] = 0.0f;
		ubo.proj[2][3] = -1.0f;
		ubo.proj[3][2] = nearZ;

		ubo.sunDir = glm::vec4(glm::normalize(glm::vec3(0.4f, 0.8f, 0.6f)), 0.2f);

		memcpy(uniformBuffersMapped[currentImage], &ubo, sizeof(ubo));
	}

	void createSyncObjects()
	{
		assert(presentCompleteSemaphores.empty() && renderFinishedSemaphores.empty() && inFlightFences.empty());

		for (size_t i = 0; i < swapChainImages.size(); i++)
		{
			renderFinishedSemaphores.emplace_back(device, vk::SemaphoreCreateInfo());
		}

		for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++)
		{
			presentCompleteSemaphores.emplace_back(device, vk::SemaphoreCreateInfo());
			inFlightFences.emplace_back(device, vk::FenceCreateInfo{.flags = vk::FenceCreateFlagBits::eSignaled});
		}
	}

	void processInput(GLFWwindow* window, Camera& camera, float deltaTime)
	{
    	float velocity = camera.speed * deltaTime;

    	// Move Forward / Backward (W / S)
    	if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
    	    camera.position += camera.front * velocity;
    	if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
    	    camera.position -= camera.front * velocity;

    	// Strafe Left / Right (A / D)
    	glm::vec3 right = glm::normalize(glm::cross(camera.front, camera.up));
    	if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
    	    camera.position -= right * velocity;
    	if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
        	camera.position += right * velocity;

    	// Fly Up / Down (Space / Left Shift)
    	if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS)
    	    camera.position += camera.up * velocity;
    	if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS)
    	    camera.position -= camera.up * velocity;

    	// Look Around with Arrow Keys (Super easy to test before adding mouse!)
    	float turnSpeed = 90.0f * deltaTime;
    	if (glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS)  camera.yaw -= turnSpeed;
    	if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS) camera.yaw += turnSpeed;
    	if (glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS)    camera.pitch += turnSpeed;
    	if (glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS)  camera.pitch -= turnSpeed;

	    camera.pitch = glm::clamp(camera.pitch, -89.0f, 89.0f);
	    camera.updateVectors();
	}


	[[nodiscard]] vk::raii::ShaderModule createShaderModule(const std::vector<char> &code) const
	{
		vk::ShaderModuleCreateInfo createInfo{.codeSize = code.size() * sizeof(char), .pCode = reinterpret_cast<const uint32_t *>(code.data())};
		vk::raii::ShaderModule     shaderModule{device, createInfo};

		return shaderModule;
	}

	static uint32_t chooseSwapMinImageCount(vk::SurfaceCapabilitiesKHR const &surfaceCapabilities)
	{
		auto minImageCount = std::max(3u, surfaceCapabilities.minImageCount);
		if ((0 < surfaceCapabilities.maxImageCount) && (surfaceCapabilities.maxImageCount < minImageCount))
		{
			minImageCount = surfaceCapabilities.maxImageCount;
		}
		return minImageCount;
	}

	static vk::SurfaceFormatKHR chooseSwapSurfaceFormat(const std::vector<vk::SurfaceFormatKHR> &availableFormats)
	{
		assert(!availableFormats.empty());
		const auto formatIt = std::ranges::find_if(
		    availableFormats,
		    [](const auto &format) { return format.format == vk::Format::eB8G8R8A8Srgb && format.colorSpace == vk::ColorSpaceKHR::eSrgbNonlinear; });
		return formatIt != availableFormats.end() ? *formatIt : availableFormats[0];
	}

	static vk::PresentModeKHR chooseSwapPresentMode(std::vector<vk::PresentModeKHR> const &availablePresentModes)
	{
		assert(std::ranges::any_of(availablePresentModes, [](auto presentMode) { return presentMode == vk::PresentModeKHR::eFifo; }));
		return std::ranges::any_of(availablePresentModes,
		                           [](const vk::PresentModeKHR value) { return vk::PresentModeKHR::eMailbox == value; }) ?
		           vk::PresentModeKHR::eMailbox:
		           vk::PresentModeKHR::eFifo;
	}

	vk::Extent2D chooseSwapExtent(vk::SurfaceCapabilitiesKHR const &capabilities)
	{
		if (capabilities.currentExtent.width != std::numeric_limits<uint32_t>::max())
		{
			return capabilities.currentExtent;
		}
		int width, height;
		glfwGetFramebufferSize(window, &width, &height);

		return {
		    std::clamp<uint32_t>(width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width),
		    std::clamp<uint32_t>(height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height)};
	}

	std::vector<const char *> getRequiredInstanceExtensions()
	{
		uint32_t glfwExtensionCount = 0;
		auto     glfwExtensions     = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);

		std::vector extensions(glfwExtensions, glfwExtensions + glfwExtensionCount);
		if (enableValidationLayers)
		{
			extensions.push_back(vk::EXTDebugUtilsExtensionName);
		}

		return extensions;
	}

	static VKAPI_ATTR vk::Bool32 VKAPI_CALL debugCallback(vk::DebugUtilsMessageSeverityFlagBitsEXT severity, vk::DebugUtilsMessageTypeFlagsEXT type, const vk::DebugUtilsMessengerCallbackDataEXT *pCallbackData, void *)
	{
		if (severity == vk::DebugUtilsMessageSeverityFlagBitsEXT::eError || severity == vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning)
		{
			std::cerr << "validation layer: type " << to_string(type) << " msg: " << pCallbackData->pMessage << std::endl;
		}

		return vk::False;
	}

	static std::vector<char> readFile(const std::string &filename)
	{
		std::ifstream file(filename, std::ios::ate | std::ios::binary);
		if (!file.is_open())
		{
			throw std::runtime_error("failed to open file!");
		}
		std::vector<char> buffer(file.tellg());
		file.seekg(0, std::ios::beg);
		file.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
		file.close();
		return buffer;
	}
};

static rendercreation app;

void startRenderer() {
    app.start();
}

bool isRendererRunning() {
    return app.isRunning();
}

void tickRenderer(float deltaTime, std::vector<Object>& objects) {
    app.tick(deltaTime, objects);
}

void endRenderer() {
    app.end();
}

void createObject(std::vector<Object>& objects, int meshID, int textureID, const glm::vec3& position, const glm::vec3& rotation, const glm::vec3& scale) {
    app.createObject(objects, meshID, textureID, position, rotation, scale);
}

glm::vec3 getCameraPosition() {
		return app.getCameraPosition();
	}

glm::vec3 getCameraFront() {
	return app.getCameraFront();
}

double getGpuTimeMs() { 
	return app.getGpuTimeMs(); 
}