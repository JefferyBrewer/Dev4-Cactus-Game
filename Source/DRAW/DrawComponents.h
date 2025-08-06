#ifndef DRAW_COMPONENTS_H
#define DRAW_COMPONENTS_H
#include "./Utility/load_data_oriented.h"
namespace DRAW
{
	//*** TAGS ***//
	struct DoNotRender {}; // Empty tag component to mark entities that should not be rendered

	//*** COMPONENTS ***//
	struct VulkanRendererInitialization
	{
		std::string vertexShaderName;
		std::string fragmentShaderName;
		VkClearColorValue clearColor;
		VkClearDepthStencilValue depthStencil;
		float fovDegrees;
		float nearPlane;
		float farPlane;
	};

	struct MeshCollection
	{
		std::vector<entt::entity> meshEntities;
		GW::MATH::GCollision collision; // Interface for collision operations
		GW::MATH::GOBBF collider;
	};

	struct VulkanRenderer
	{
		GW::GRAPHICS::GVulkanSurface vlkSurface;
		VkDevice device = nullptr;
		VkPhysicalDevice physicalDevice = nullptr;
		VkRenderPass renderPass;
		VkShaderModule vertexShader = nullptr;
		VkShaderModule fragmentShader = nullptr;
		VkPipeline pipeline = nullptr;
		VkPipelineLayout pipelineLayout = nullptr;
		GW::MATH::GMATRIXF projMatrix;
		VkDescriptorSetLayout descriptorLayout = nullptr;
		VkDescriptorPool descriptorPool = nullptr;
		std::vector<VkDescriptorSet> descriptorSets;
		VkClearValue clrAndDepth[2];
	};

	struct VulkanVertexBuffer
	{
		VkBuffer buffer = VK_NULL_HANDLE;
		VkDeviceMemory memory = VK_NULL_HANDLE;
	};

	struct VulkanIndexBuffer
	{
		VkBuffer buffer = VK_NULL_HANDLE;
		VkDeviceMemory memory = VK_NULL_HANDLE;
	};

	struct GeometryData
	{
		unsigned int indexStart, indexCount, vertexStart;
		inline bool operator < (const GeometryData a) const {
			return indexStart < a.indexStart;
		}
	};

	struct GPUInstance
	{
		GW::MATH::GMATRIXF	transform;
		H2B::ATTRIBUTES		matData;
	};

	struct VulkanGPUInstanceBuffer
	{
		unsigned long long element_count = 1;
		std::vector<VkBuffer> buffer;
		std::vector<VkDeviceMemory> memory;
	};

	struct SceneData
	{
		GW::MATH::GVECTORF sunDirection, sunColor, sunAmbient, camPos;
		GW::MATH::GMATRIXF viewMatrix, projectionMatrix;
	};

	struct VulkanUniformBuffer
	{
		std::vector<VkBuffer> buffer;
		std::vector<VkDeviceMemory> memory;
	};

	struct Camera
	{
		GW::MATH::GMATRIXF camMatrix;
	};

	struct CPULevel
	{
		std::string levelJsonPath;    // Path to the JSON level file
		std::string modelAssetFolder; // Path to the folder containing model assets
		Level_Data levelData;    // Container for loaded level data
	};

	struct GPULevel
	{
		// Empty component used as a marker for entities with GPU-resident level data
		// This component doesn't need to store anything, as mentioned in the requirements
	};

	struct ModelManager
	{
		std::unordered_map<std::string, MeshCollection> modelCollections;
		// Helper method to get a copy of the mesh entities for a specific model
		std::vector<entt::entity> GetModelMeshes(const std::string& modelName) {
			auto it = modelCollections.find(modelName);
			if (it != modelCollections.end()) {
				return it->second.meshEntities;
			}
			return {}; // Return empty vector if model not found
		}
	};

	//*** FLASH EFFECT COMPONENTS ***//
	struct VulkanFlashPipeline
	{
		VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
		VkPipeline pipeline = VK_NULL_HANDLE;
		VkDescriptorSetLayout descriptorLayout = VK_NULL_HANDLE;
		VkDescriptorPool descriptorPool = VK_NULL_HANDLE;
		std::vector<VkDescriptorSet> descriptorSets;
		VkBuffer vertexBuffer = VK_NULL_HANDLE;
		VkDeviceMemory vertexBufferMemory = VK_NULL_HANDLE;
		VkShaderModule vertexShader = VK_NULL_HANDLE;
		VkShaderModule fragmentShader = VK_NULL_HANDLE;
		std::vector<VkBuffer> uniformBuffers;
		std::vector<VkDeviceMemory> uniformBuffersMemory;
	};

	struct FlashVertex
	{
		float pos[2];   // 2D position for screen quad
		float uv[2];    // UV coordinates
	};

	struct FlashUniform
	{
		float color[4]; // RGBA color
	};

	//*** FUNCTION DECLARATIONS ***//
	// Helper functions
	VkViewport CreateViewportFromWindowDimensions(unsigned int windowWidth, unsigned int windowHeight);
	VkRect2D CreateScissorFromWindowDimensions(unsigned int windowWidth, unsigned int windowHeight);

	// Pipeline initialization
	void InitializeDescriptors(entt::registry& registry, entt::entity entity);
	void InitializeGraphicsPipeline(entt::registry& registry, entt::entity entity);
	void InitializeFlashPipeline(entt::registry& registry, entt::entity entity);

	// Flash rendering
	void RenderFlashEffect(entt::registry& registry, entt::entity entity, VkCommandBuffer commandBuffer, unsigned int frameIndex);

	// Component systems
	void Construct_VulkanRenderer(entt::registry& registry, entt::entity entity);
	void Update_VulkanRenderer(entt::registry& registry, entt::entity entity);
	void Destroy_VulkanRenderer(entt::registry& registry, entt::entity entity);
	void Destroy_VulkanFlashPipeline(entt::registry& registry, entt::entity entity);

} // namespace DRAW
#endif // !DRAW_COMPONENTS_H