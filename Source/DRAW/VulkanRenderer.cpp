#include "DrawComponents.h"
#include "../CCL.h"
// component dependencies
#include "./Utility/FileIntoString.h"
#include "../GAME/GameComponents.h" // For ScreenFlash component

#include "shaderc/shaderc.h" // needed for compiling shaders at runtime
#ifdef _WIN32 // must use MT platform DLL libraries on windows
#pragma comment(lib, "shaderc_combined.lib") 
#endif

namespace DRAW
{
	//*** HELPER METHODS ***//

	VkViewport CreateViewportFromWindowDimensions(unsigned int windowWidth, unsigned int windowHeight)
	{
		VkViewport retval = {};
		retval.x = 0;
		retval.y = 0;
		retval.width = static_cast<float>(windowWidth);
		retval.height = static_cast<float>(windowHeight);
		retval.minDepth = 0;
		retval.maxDepth = 1;
		return retval;
	}

	VkRect2D CreateScissorFromWindowDimensions(unsigned int windowWidth, unsigned int windowHeight)
	{
		VkRect2D retval = {};
		retval.offset.x = 0;
		retval.offset.y = 0;
		retval.extent.width = windowWidth;
		retval.extent.height = windowHeight;
		return retval;
	}

	void InitializeDescriptors(entt::registry& registry, entt::entity entity)
	{
		auto& vulkanRenderer = registry.get<VulkanRenderer>(entity);

		unsigned int frameCount;
		vulkanRenderer.vlkSurface.GetSwapchainImageCount(frameCount);
		vulkanRenderer.descriptorSets.resize(frameCount);

#pragma region Descriptor Layout
		VkDescriptorSetLayoutBinding layoutBinding[2] = {};
		layoutBinding[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
		layoutBinding[0].descriptorCount = 1;
		layoutBinding[0].stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
		layoutBinding[0].binding = 0;
		layoutBinding[0].pImmutableSamplers = nullptr;

		layoutBinding[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
		layoutBinding[1].descriptorCount = 1;
		layoutBinding[1].stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
		layoutBinding[1].binding = 1;
		layoutBinding[1].pImmutableSamplers = nullptr;

		VkDescriptorSetLayoutCreateInfo setCreateInfo = {};
		setCreateInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
		setCreateInfo.bindingCount = 2;
		setCreateInfo.pBindings = layoutBinding;
		setCreateInfo.flags = 0;
		setCreateInfo.pNext = nullptr;
		vkCreateDescriptorSetLayout(vulkanRenderer.device, &setCreateInfo, nullptr, &vulkanRenderer.descriptorLayout);
#pragma endregion

#pragma region Descriptor Pool
		VkDescriptorPoolCreateInfo descriptorpool_create_info = {};
		descriptorpool_create_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
		VkDescriptorPoolSize descriptorpool_size[2] = {
			{ VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, frameCount },
			{ VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, frameCount }
		};
		descriptorpool_create_info.poolSizeCount = 2;
		descriptorpool_create_info.pPoolSizes = descriptorpool_size;
		descriptorpool_create_info.maxSets = frameCount;
		descriptorpool_create_info.flags = 0;
		descriptorpool_create_info.pNext = nullptr;
		vkCreateDescriptorPool(vulkanRenderer.device, &descriptorpool_create_info, nullptr, &vulkanRenderer.descriptorPool);
#pragma endregion

#pragma region Allocate Descriptor Sets
		VkDescriptorSetAllocateInfo allocateInfo = {};
		allocateInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
		allocateInfo.descriptorSetCount = 1;
		allocateInfo.descriptorPool = vulkanRenderer.descriptorPool;
		allocateInfo.pSetLayouts = &vulkanRenderer.descriptorLayout;
		allocateInfo.pNext = nullptr;
		for (int i = 0; i < frameCount; i++)
		{
			vkAllocateDescriptorSets(vulkanRenderer.device, &allocateInfo, &vulkanRenderer.descriptorSets[i]);
		}
#pragma endregion

		// Add the 2 buffers, this will create the initial buffers so we can finish building our descriptor set
		auto& storageBuffer = registry.emplace<VulkanGPUInstanceBuffer>(entity,
			VulkanGPUInstanceBuffer{ 16 }); // Start with a reasonable size of elements. The Buffer will grow if it needs to later
		auto& uniformBuffer = registry.emplace<VulkanUniformBuffer>(entity);


		for (int i = 0; i < frameCount; i++)
		{

			VkDescriptorBufferInfo uniformBufferInfo = { uniformBuffer.buffer[i], 0, VK_WHOLE_SIZE };
			VkWriteDescriptorSet uniformWrite = {};
			uniformWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
			uniformWrite.dstSet = vulkanRenderer.descriptorSets[i];
			uniformWrite.dstBinding = 0; // 0 For the uniform buffer
			uniformWrite.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
			uniformWrite.descriptorCount = 1;
			uniformWrite.pBufferInfo = &uniformBufferInfo;

			VkDescriptorBufferInfo storageBufferInfo = { storageBuffer.buffer[i], 0, VK_WHOLE_SIZE };
			VkWriteDescriptorSet storageWrite = {};
			storageWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
			storageWrite.dstSet = vulkanRenderer.descriptorSets[i];
			storageWrite.dstBinding = 1; // 1 For the storage buffer
			storageWrite.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
			storageWrite.descriptorCount = 1;
			storageWrite.pBufferInfo = &storageBufferInfo;

			VkWriteDescriptorSet descriptorWrites[] = { uniformWrite, storageWrite };
			vkUpdateDescriptorSets(vulkanRenderer.device, 2, descriptorWrites, 0, nullptr);
		}

	}

	void InitializeGraphicsPipeline(entt::registry& registry, entt::entity entity)
	{
		auto& vulkanRenderer = registry.get<VulkanRenderer>(entity);
		GW::SYSTEM::GWindow win = registry.get<GW::SYSTEM::GWindow>(entity);

		// Create Pipeline & Layout (Thanks Tiny!)
		VkPipelineShaderStageCreateInfo stage_create_info[2] = {};
		// Create Stage Info for Vertex Shader
		stage_create_info[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
		stage_create_info[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
		stage_create_info[0].module = vulkanRenderer.vertexShader;
		stage_create_info[0].pName = "main";

		// Create Stage Info for Fragment Shader
		stage_create_info[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
		stage_create_info[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
		stage_create_info[1].module = vulkanRenderer.fragmentShader;
		stage_create_info[1].pName = "main";

		VkPipelineInputAssemblyStateCreateInfo assembly_create_info = {};
		assembly_create_info.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
		assembly_create_info.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
		assembly_create_info.primitiveRestartEnable = false;

		VkVertexInputBindingDescription vertex_binding_description = {};
		vertex_binding_description.binding = 0;
		vertex_binding_description.stride = sizeof(H2B::VERTEX);
		vertex_binding_description.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

		VkVertexInputAttributeDescription vertex_attribute_description[3];
		vertex_attribute_description[0].binding = 0;
		vertex_attribute_description[0].location = 0;
		vertex_attribute_description[0].format = VK_FORMAT_R32G32B32_SFLOAT;
		vertex_attribute_description[0].offset = offsetof(H2B::VERTEX, pos);

		vertex_attribute_description[1].binding = 0;
		vertex_attribute_description[1].location = 1;
		vertex_attribute_description[1].format = VK_FORMAT_R32G32B32_SFLOAT;
		vertex_attribute_description[1].offset = offsetof(H2B::VERTEX, uvw);

		vertex_attribute_description[2].binding = 0;
		vertex_attribute_description[2].location = 2;
		vertex_attribute_description[2].format = VK_FORMAT_R32G32B32_SFLOAT;
		vertex_attribute_description[2].offset = offsetof(H2B::VERTEX, nrm);

		VkPipelineVertexInputStateCreateInfo input_vertex_info = {};
		input_vertex_info.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
		input_vertex_info.vertexBindingDescriptionCount = 1;
		input_vertex_info.pVertexBindingDescriptions = &vertex_binding_description;
		input_vertex_info.vertexAttributeDescriptionCount = 3;
		input_vertex_info.pVertexAttributeDescriptions = vertex_attribute_description;

		unsigned int windowWidth, windowHeight;
		win.GetClientWidth(windowWidth);
		win.GetClientHeight(windowHeight);
		VkViewport viewport = CreateViewportFromWindowDimensions(windowWidth, windowHeight);

		VkRect2D scissor = CreateScissorFromWindowDimensions(windowWidth, windowHeight);

		VkPipelineViewportStateCreateInfo viewport_create_info = {};
		viewport_create_info.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
		viewport_create_info.viewportCount = 1;
		viewport_create_info.pViewports = &viewport;
		viewport_create_info.scissorCount = 1;
		viewport_create_info.pScissors = &scissor;

		VkPipelineRasterizationStateCreateInfo rasterization_create_info = {};
		rasterization_create_info.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
		rasterization_create_info.rasterizerDiscardEnable = VK_FALSE;
		rasterization_create_info.polygonMode = VK_POLYGON_MODE_FILL;
		rasterization_create_info.lineWidth = 1.0f;
		rasterization_create_info.cullMode = VK_CULL_MODE_BACK_BIT;
		rasterization_create_info.frontFace = VK_FRONT_FACE_CLOCKWISE;
		rasterization_create_info.depthClampEnable = VK_FALSE;
		rasterization_create_info.depthBiasEnable = VK_FALSE;
		rasterization_create_info.depthBiasClamp = 0.0f;
		rasterization_create_info.depthBiasConstantFactor = 0.0f;
		rasterization_create_info.depthBiasSlopeFactor = 0.0f;

		VkPipelineMultisampleStateCreateInfo multisample_create_info = {};
		multisample_create_info.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
		multisample_create_info.sampleShadingEnable = VK_FALSE;
		multisample_create_info.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
		multisample_create_info.minSampleShading = 1.0f;
		multisample_create_info.pSampleMask = VK_NULL_HANDLE;
		multisample_create_info.alphaToCoverageEnable = VK_FALSE;
		multisample_create_info.alphaToOneEnable = VK_FALSE;

		VkPipelineDepthStencilStateCreateInfo depth_stencil_create_info = {};
		depth_stencil_create_info.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
		depth_stencil_create_info.depthTestEnable = VK_TRUE;
		depth_stencil_create_info.depthWriteEnable = VK_TRUE;
		depth_stencil_create_info.depthCompareOp = VK_COMPARE_OP_LESS;
		depth_stencil_create_info.depthBoundsTestEnable = VK_FALSE;
		depth_stencil_create_info.minDepthBounds = 0.0f;
		depth_stencil_create_info.maxDepthBounds = 1.0f;
		depth_stencil_create_info.stencilTestEnable = VK_FALSE;

		VkPipelineColorBlendAttachmentState color_blend_attachment_state = {};
		color_blend_attachment_state.colorWriteMask = 0xF;
		color_blend_attachment_state.blendEnable = VK_FALSE;
		color_blend_attachment_state.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_COLOR;
		color_blend_attachment_state.dstColorBlendFactor = VK_BLEND_FACTOR_DST_COLOR;
		color_blend_attachment_state.colorBlendOp = VK_BLEND_OP_ADD;
		color_blend_attachment_state.srcAlphaBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
		color_blend_attachment_state.dstAlphaBlendFactor = VK_BLEND_FACTOR_DST_ALPHA;
		color_blend_attachment_state.alphaBlendOp = VK_BLEND_OP_ADD;

		VkPipelineColorBlendStateCreateInfo color_blend_create_info = {};
		color_blend_create_info.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
		color_blend_create_info.logicOpEnable = VK_FALSE;
		color_blend_create_info.logicOp = VK_LOGIC_OP_COPY;
		color_blend_create_info.attachmentCount = 1;
		color_blend_create_info.pAttachments = &color_blend_attachment_state;
		color_blend_create_info.blendConstants[0] = 0.0f;
		color_blend_create_info.blendConstants[1] = 0.0f;
		color_blend_create_info.blendConstants[2] = 0.0f;
		color_blend_create_info.blendConstants[3] = 0.0f;

		// Dynamic State 
		VkDynamicState dynamic_states[2] =
		{
			// By setting these we do not need to re-create the pipeline on Resize
			VK_DYNAMIC_STATE_VIEWPORT,
			VK_DYNAMIC_STATE_SCISSOR
		};
		VkPipelineDynamicStateCreateInfo dynamic_create_info = {};
		dynamic_create_info.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
		dynamic_create_info.dynamicStateCount = 2;
		dynamic_create_info.pDynamicStates = dynamic_states;

		InitializeDescriptors(registry, entity);

		VkPipelineLayoutCreateInfo pipeline_layout_create_info = {};
		pipeline_layout_create_info.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
		pipeline_layout_create_info.setLayoutCount = 1;
		pipeline_layout_create_info.pSetLayouts = &vulkanRenderer.descriptorLayout;
		pipeline_layout_create_info.pushConstantRangeCount = 0;
		pipeline_layout_create_info.pPushConstantRanges = nullptr;

		vkCreatePipelineLayout(vulkanRenderer.device, &pipeline_layout_create_info, nullptr, &vulkanRenderer.pipelineLayout);

		// Pipeline State... (FINALLY) 
		VkGraphicsPipelineCreateInfo pipeline_create_info = {};
		pipeline_create_info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
		pipeline_create_info.stageCount = 2;
		pipeline_create_info.pStages = stage_create_info;
		pipeline_create_info.pInputAssemblyState = &assembly_create_info;
		pipeline_create_info.pVertexInputState = &input_vertex_info;
		pipeline_create_info.pViewportState = &viewport_create_info;
		pipeline_create_info.pRasterizationState = &rasterization_create_info;
		pipeline_create_info.pMultisampleState = &multisample_create_info;
		pipeline_create_info.pDepthStencilState = &depth_stencil_create_info;
		pipeline_create_info.pColorBlendState = &color_blend_create_info;
		pipeline_create_info.pDynamicState = &dynamic_create_info;
		pipeline_create_info.layout = vulkanRenderer.pipelineLayout;
		pipeline_create_info.renderPass = vulkanRenderer.renderPass;
		pipeline_create_info.subpass = 0;
		pipeline_create_info.basePipelineHandle = VK_NULL_HANDLE;

		vkCreateGraphicsPipelines(vulkanRenderer.device, VK_NULL_HANDLE, 1, &pipeline_create_info, nullptr, &vulkanRenderer.pipeline);
	}

	// NEW: Initialize flash pipeline for screen overlay effects
	void InitializeFlashPipeline(entt::registry& registry, entt::entity entity)
	{
		auto& vulkanRenderer = registry.get<VulkanRenderer>(entity);
		auto& flashPipeline = registry.emplace<VulkanFlashPipeline>(entity);

		unsigned int frameCount;
		vulkanRenderer.vlkSurface.GetSwapchainImageCount(frameCount);

		// Create simple HLSL shaders for full-screen quad
		const char* vertexShaderSource = R"(
			struct VertexInput {
				float2 position : POSITION;
				float2 uv : TEXCOORD;
			};
			
			struct VertexOutput {
				float4 position : SV_Position;
				float2 uv : TEXCOORD;
			};
			
			VertexOutput main(VertexInput input) {
				VertexOutput output;
				output.position = float4(input.position, 0.0, 1.0);
				output.uv = input.uv;
				return output;
			}
		)";

		const char* fragmentShaderSource = R"(
			cbuffer FlashUBO : register(b0) {
				float4 color;
			}
			
			struct PixelInput {
				float4 position : SV_Position;
				float2 uv : TEXCOORD;
			};
			
			float4 main(PixelInput input) : SV_Target {
				return color;
			}
		)";

		// Compile flash shaders using existing shader compiler
		shaderc_compiler_t compiler = shaderc_compiler_initialize();
		shaderc_compile_options_t options = shaderc_compile_options_initialize();
		shaderc_compile_options_set_source_language(options, shaderc_source_language_hlsl);
		shaderc_compile_options_set_invert_y(options, false);

		// Compile vertex shader
		shaderc_compilation_result_t result = shaderc_compile_into_spv(
			compiler, vertexShaderSource, strlen(vertexShaderSource),
			shaderc_vertex_shader, "flash.vert", "main", options);

		if (shaderc_result_get_compilation_status(result) != shaderc_compilation_status_success) {
			std::cout << "Flash Vertex Shader Errors: " << shaderc_result_get_error_message(result) << std::endl;
			shaderc_result_release(result);
			shaderc_compile_options_release(options);
			shaderc_compiler_release(compiler);
			return;
		}

		GvkHelper::create_shader_module(vulkanRenderer.device, shaderc_result_get_length(result),
			(char*)shaderc_result_get_bytes(result), &flashPipeline.vertexShader);
		shaderc_result_release(result);

		// Compile fragment shader
		result = shaderc_compile_into_spv(
			compiler, fragmentShaderSource, strlen(fragmentShaderSource),
			shaderc_fragment_shader, "flash.frag", "main", options);

		if (shaderc_result_get_compilation_status(result) != shaderc_compilation_status_success) {
			std::cout << "Flash Fragment Shader Errors: " << shaderc_result_get_error_message(result) << std::endl;
			shaderc_result_release(result);
			shaderc_compile_options_release(options);
			shaderc_compiler_release(compiler);
			return;
		}

		GvkHelper::create_shader_module(vulkanRenderer.device, shaderc_result_get_length(result),
			(char*)shaderc_result_get_bytes(result), &flashPipeline.fragmentShader);
		shaderc_result_release(result);

		shaderc_compile_options_release(options);
		shaderc_compiler_release(compiler);

		// Create descriptor layout for flash uniform buffer
		VkDescriptorSetLayoutBinding uboLayoutBinding = {};
		uboLayoutBinding.binding = 0;
		uboLayoutBinding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
		uboLayoutBinding.descriptorCount = 1;
		uboLayoutBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

		VkDescriptorSetLayoutCreateInfo layoutInfo = {};
		layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
		layoutInfo.bindingCount = 1;
		layoutInfo.pBindings = &uboLayoutBinding;

		vkCreateDescriptorSetLayout(vulkanRenderer.device, &layoutInfo, nullptr, &flashPipeline.descriptorLayout);

		// Create descriptor pool
		VkDescriptorPoolSize poolSize = {};
		poolSize.type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
		poolSize.descriptorCount = frameCount;

		VkDescriptorPoolCreateInfo poolInfo = {};
		poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
		poolInfo.poolSizeCount = 1;
		poolInfo.pPoolSizes = &poolSize;
		poolInfo.maxSets = frameCount;

		vkCreateDescriptorPool(vulkanRenderer.device, &poolInfo, nullptr, &flashPipeline.descriptorPool);

		// Allocate descriptor sets
		flashPipeline.descriptorSets.resize(frameCount);
		std::vector<VkDescriptorSetLayout> layouts(frameCount, flashPipeline.descriptorLayout);

		VkDescriptorSetAllocateInfo allocInfo = {};
		allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
		allocInfo.descriptorPool = flashPipeline.descriptorPool;
		allocInfo.descriptorSetCount = frameCount;
		allocInfo.pSetLayouts = layouts.data();

		vkAllocateDescriptorSets(vulkanRenderer.device, &allocInfo, flashPipeline.descriptorSets.data());

		// Create uniform buffers for each frame
		flashPipeline.uniformBuffers.resize(frameCount);
		flashPipeline.uniformBuffersMemory.resize(frameCount);

		VkDeviceSize bufferSize = sizeof(FlashUniform);

		for (size_t i = 0; i < frameCount; i++) {
			// Create uniform buffer
			VkBufferCreateInfo bufferInfo = {};
			bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
			bufferInfo.size = bufferSize;
			bufferInfo.usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT;
			bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

			vkCreateBuffer(vulkanRenderer.device, &bufferInfo, nullptr, &flashPipeline.uniformBuffers[i]);

			// Allocate memory
			VkMemoryRequirements memRequirements;
			vkGetBufferMemoryRequirements(vulkanRenderer.device, flashPipeline.uniformBuffers[i], &memRequirements);

			VkMemoryAllocateInfo allocInfo2 = {};
			allocInfo2.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
			allocInfo2.allocationSize = memRequirements.size;

			VkPhysicalDeviceMemoryProperties memProperties;
			vkGetPhysicalDeviceMemoryProperties(vulkanRenderer.physicalDevice, &memProperties);

			for (uint32_t j = 0; j < memProperties.memoryTypeCount; j++) {
				if ((memRequirements.memoryTypeBits & (1 << j)) &&
					(memProperties.memoryTypes[j].propertyFlags & (VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT))) {
					allocInfo2.memoryTypeIndex = j;
					break;
				}
			}

			vkAllocateMemory(vulkanRenderer.device, &allocInfo2, nullptr, &flashPipeline.uniformBuffersMemory[i]);
			vkBindBufferMemory(vulkanRenderer.device, flashPipeline.uniformBuffers[i], flashPipeline.uniformBuffersMemory[i], 0);

			// Update descriptor set
			VkDescriptorBufferInfo bufferInfo2 = {};
			bufferInfo2.buffer = flashPipeline.uniformBuffers[i];
			bufferInfo2.offset = 0;
			bufferInfo2.range = bufferSize;

			VkWriteDescriptorSet descriptorWrite = {};
			descriptorWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
			descriptorWrite.dstSet = flashPipeline.descriptorSets[i];
			descriptorWrite.dstBinding = 0;
			descriptorWrite.dstArrayElement = 0;
			descriptorWrite.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
			descriptorWrite.descriptorCount = 1;
			descriptorWrite.pBufferInfo = &bufferInfo2;

			vkUpdateDescriptorSets(vulkanRenderer.device, 1, &descriptorWrite, 0, nullptr);
		}

		// Create full-screen quad vertices
		FlashVertex vertices[] = {
			{{-1.0f, -1.0f}, {0.0f, 0.0f}},  // Bottom-left
			{{ 1.0f, -1.0f}, {1.0f, 0.0f}},  // Bottom-right  
			{{-1.0f,  1.0f}, {0.0f, 1.0f}},  // Top-left
			{{ 1.0f,  1.0f}, {1.0f, 1.0f}}   // Top-right
		};

		VkBufferCreateInfo bufferInfo = {};
		bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
		bufferInfo.size = sizeof(vertices);
		bufferInfo.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
		bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

		vkCreateBuffer(vulkanRenderer.device, &bufferInfo, nullptr, &flashPipeline.vertexBuffer);

		// Allocate and bind memory for vertex buffer
		VkMemoryRequirements memRequirements;
		vkGetBufferMemoryRequirements(vulkanRenderer.device, flashPipeline.vertexBuffer, &memRequirements);

		VkMemoryAllocateInfo allocInfo3 = {};
		allocInfo3.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
		allocInfo3.allocationSize = memRequirements.size;

		VkPhysicalDeviceMemoryProperties memProperties;
		vkGetPhysicalDeviceMemoryProperties(vulkanRenderer.physicalDevice, &memProperties);

		for (uint32_t i = 0; i < memProperties.memoryTypeCount; i++) {
			if ((memRequirements.memoryTypeBits & (1 << i)) &&
				(memProperties.memoryTypes[i].propertyFlags & (VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT))) {
				allocInfo3.memoryTypeIndex = i;
				break;
			}
		}

		vkAllocateMemory(vulkanRenderer.device, &allocInfo3, nullptr, &flashPipeline.vertexBufferMemory);
		vkBindBufferMemory(vulkanRenderer.device, flashPipeline.vertexBuffer, flashPipeline.vertexBufferMemory, 0);

		// Copy vertex data
		void* data;
		vkMapMemory(vulkanRenderer.device, flashPipeline.vertexBufferMemory, 0, bufferInfo.size, 0, &data);
		memcpy(data, vertices, sizeof(vertices));
		vkUnmapMemory(vulkanRenderer.device, flashPipeline.vertexBufferMemory);

		// Create pipeline layout
		VkPipelineLayoutCreateInfo pipelineLayoutInfo = {};
		pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
		pipelineLayoutInfo.setLayoutCount = 1;
		pipelineLayoutInfo.pSetLayouts = &flashPipeline.descriptorLayout;

		vkCreatePipelineLayout(vulkanRenderer.device, &pipelineLayoutInfo, nullptr, &flashPipeline.pipelineLayout);

		// Create vertex input description for flash pipeline
		VkVertexInputBindingDescription flashVertexBinding = {};
		flashVertexBinding.binding = 0;
		flashVertexBinding.stride = sizeof(FlashVertex);
		flashVertexBinding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

		VkVertexInputAttributeDescription flashVertexAttributes[2];
		// Position attribute
		flashVertexAttributes[0].binding = 0;
		flashVertexAttributes[0].location = 0;
		flashVertexAttributes[0].format = VK_FORMAT_R32G32_SFLOAT;
		flashVertexAttributes[0].offset = offsetof(FlashVertex, pos);

		// UV attribute
		flashVertexAttributes[1].binding = 0;
		flashVertexAttributes[1].location = 1;
		flashVertexAttributes[1].format = VK_FORMAT_R32G32_SFLOAT;
		flashVertexAttributes[1].offset = offsetof(FlashVertex, uv);

		VkPipelineVertexInputStateCreateInfo flashVertexInputInfo = {};
		flashVertexInputInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
		flashVertexInputInfo.vertexBindingDescriptionCount = 1;
		flashVertexInputInfo.pVertexBindingDescriptions = &flashVertexBinding;
		flashVertexInputInfo.vertexAttributeDescriptionCount = 2;
		flashVertexInputInfo.pVertexAttributeDescriptions = flashVertexAttributes;

		// Create shader stage info
		VkPipelineShaderStageCreateInfo flashStageInfo[2] = {};
		flashStageInfo[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
		flashStageInfo[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
		flashStageInfo[0].module = flashPipeline.vertexShader;
		flashStageInfo[0].pName = "main";

		flashStageInfo[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
		flashStageInfo[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
		flashStageInfo[1].module = flashPipeline.fragmentShader;
		flashStageInfo[1].pName = "main";

		// Input assembly
		VkPipelineInputAssemblyStateCreateInfo flashAssemblyInfo = {};
		flashAssemblyInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
		flashAssemblyInfo.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
		flashAssemblyInfo.primitiveRestartEnable = VK_FALSE;

		// Get window dimensions for viewport
		GW::SYSTEM::GWindow win = registry.get<GW::SYSTEM::GWindow>(entity);
		unsigned int windowWidth, windowHeight;
		win.GetClientWidth(windowWidth);
		win.GetClientHeight(windowHeight);

		VkViewport flashViewport = CreateViewportFromWindowDimensions(windowWidth, windowHeight);
		VkRect2D flashScissor = CreateScissorFromWindowDimensions(windowWidth, windowHeight);

		VkPipelineViewportStateCreateInfo flashViewportInfo = {};
		flashViewportInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
		flashViewportInfo.viewportCount = 1;
		flashViewportInfo.pViewports = &flashViewport;
		flashViewportInfo.scissorCount = 1;
		flashViewportInfo.pScissors = &flashScissor;

		// Rasterization
		VkPipelineRasterizationStateCreateInfo flashRasterInfo = {};
		flashRasterInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
		flashRasterInfo.depthClampEnable = VK_FALSE;
		flashRasterInfo.rasterizerDiscardEnable = VK_FALSE;
		flashRasterInfo.polygonMode = VK_POLYGON_MODE_FILL;
		flashRasterInfo.lineWidth = 1.0f;
		flashRasterInfo.cullMode = VK_CULL_MODE_NONE;
		flashRasterInfo.frontFace = VK_FRONT_FACE_CLOCKWISE;
		flashRasterInfo.depthBiasEnable = VK_FALSE;

		// Multisampling
		VkPipelineMultisampleStateCreateInfo flashMultisampleInfo = {};
		flashMultisampleInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
		flashMultisampleInfo.sampleShadingEnable = VK_FALSE;
		flashMultisampleInfo.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

		// Depth stencil (disable depth testing for overlay)
		VkPipelineDepthStencilStateCreateInfo flashDepthStencilInfo = {};
		flashDepthStencilInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
		flashDepthStencilInfo.depthTestEnable = VK_FALSE;
		flashDepthStencilInfo.depthWriteEnable = VK_FALSE;
		flashDepthStencilInfo.stencilTestEnable = VK_FALSE;

		// Color blending (enable alpha blending for transparency)
		VkPipelineColorBlendAttachmentState flashColorBlendAttachment = {};
		flashColorBlendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
		flashColorBlendAttachment.blendEnable = VK_TRUE;
		flashColorBlendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
		flashColorBlendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
		flashColorBlendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
		flashColorBlendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
		flashColorBlendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
		flashColorBlendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;

		VkPipelineColorBlendStateCreateInfo flashColorBlendInfo = {};
		flashColorBlendInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
		flashColorBlendInfo.logicOpEnable = VK_FALSE;
		flashColorBlendInfo.attachmentCount = 1;
		flashColorBlendInfo.pAttachments = &flashColorBlendAttachment;

		// Dynamic state
		VkDynamicState flashDynamicStates[] = {
			VK_DYNAMIC_STATE_VIEWPORT,
			VK_DYNAMIC_STATE_SCISSOR
		};
		VkPipelineDynamicStateCreateInfo flashDynamicStateInfo = {};
		flashDynamicStateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
		flashDynamicStateInfo.dynamicStateCount = 2;
		flashDynamicStateInfo.pDynamicStates = flashDynamicStates;

		// Create the graphics pipeline
		VkGraphicsPipelineCreateInfo flashPipelineInfo = {};
		flashPipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
		flashPipelineInfo.stageCount = 2;
		flashPipelineInfo.pStages = flashStageInfo;
		flashPipelineInfo.pVertexInputState = &flashVertexInputInfo;
		flashPipelineInfo.pInputAssemblyState = &flashAssemblyInfo;
		flashPipelineInfo.pViewportState = &flashViewportInfo;
		flashPipelineInfo.pRasterizationState = &flashRasterInfo;
		flashPipelineInfo.pMultisampleState = &flashMultisampleInfo;
		flashPipelineInfo.pDepthStencilState = &flashDepthStencilInfo;
		flashPipelineInfo.pColorBlendState = &flashColorBlendInfo;
		flashPipelineInfo.pDynamicState = &flashDynamicStateInfo;
		flashPipelineInfo.layout = flashPipeline.pipelineLayout;
		flashPipelineInfo.renderPass = vulkanRenderer.renderPass;
		flashPipelineInfo.subpass = 0;

		vkCreateGraphicsPipelines(vulkanRenderer.device, VK_NULL_HANDLE, 1, &flashPipelineInfo, nullptr, &flashPipeline.pipeline);
	}

	// Render flash effect overlay
	void RenderFlashEffect(entt::registry& registry, entt::entity entity, VkCommandBuffer commandBuffer, unsigned int frameIndex)
	{
		// Check if we have any active screen flash
		auto flashEntities = registry.view<GAME::ScreenFlash>();
		if (flashEntities.empty()) {
			return; // No flash effect active
		}

		// Get the flash pipeline
		if (!registry.all_of<VulkanFlashPipeline>(entity)) {
			return; // Flash pipeline not initialized
		}

		auto& flashPipeline = registry.get<VulkanFlashPipeline>(entity);
		auto& vulkanRenderer = registry.get<VulkanRenderer>(entity);

		// Get the first active flash (you could combine multiple flashes if needed)
		auto firstFlash = flashEntities.begin();
		const auto& flash = registry.get<GAME::ScreenFlash>(*firstFlash);

		// Update uniform buffer with flash color
		FlashUniform flashUniform;
		flashUniform.color[0] = flash.red;
		flashUniform.color[1] = flash.green;
		flashUniform.color[2] = flash.blue;
		flashUniform.color[3] = flash.GetCurrentAlpha(); // Use fade-out alpha

		// Only render if alpha > 0
		if (flashUniform.color[3] <= 0.0f) {
			return;
		}

		// Update uniform buffer
		void* data;
		vkMapMemory(vulkanRenderer.device, flashPipeline.uniformBuffersMemory[frameIndex], 0, sizeof(FlashUniform), 0, &data);
		memcpy(data, &flashUniform, sizeof(FlashUniform));
		vkUnmapMemory(vulkanRenderer.device, flashPipeline.uniformBuffersMemory[frameIndex]);

		// Bind flash pipeline
		vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, flashPipeline.pipeline);

		// Set dynamic viewport and scissor for flash pipeline
		auto win = registry.get<GW::SYSTEM::GWindow>(entity);
		unsigned int windowWidth, windowHeight;
		win.GetClientWidth(windowWidth);
		win.GetClientHeight(windowHeight);
		VkViewport viewport = CreateViewportFromWindowDimensions(windowWidth, windowHeight);
		vkCmdSetViewport(commandBuffer, 0, 1, &viewport);

		VkRect2D scissor = CreateScissorFromWindowDimensions(windowWidth, windowHeight);
		vkCmdSetScissor(commandBuffer, 0, 1, &scissor);

		// Bind descriptor set
		vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
			flashPipeline.pipelineLayout, 0, 1, &flashPipeline.descriptorSets[frameIndex], 0, nullptr);

		// Bind vertex buffer
		VkDeviceSize offsets[] = { 0 };
		vkCmdBindVertexBuffers(commandBuffer, 0, 1, &flashPipeline.vertexBuffer, offsets);

		// Draw full-screen quad (4 vertices as triangle strip)
		vkCmdDraw(commandBuffer, 4, 1, 0, 0);
	}

	// NEW: Clean up flash pipeline resources
	void Destroy_VulkanFlashPipeline(entt::registry& registry, entt::entity entity)
	{
		auto& flashPipeline = registry.get<VulkanFlashPipeline>(entity);
		auto& vulkanRenderer = registry.get<VulkanRenderer>(entity);

		// Wait for device to be idle
		vkDeviceWaitIdle(vulkanRenderer.device);

		// Clean up uniform buffers
		for (size_t i = 0; i < flashPipeline.uniformBuffers.size(); i++) {
			vkDestroyBuffer(vulkanRenderer.device, flashPipeline.uniformBuffers[i], nullptr);
			vkFreeMemory(vulkanRenderer.device, flashPipeline.uniformBuffersMemory[i], nullptr);
		}

		// Clean up vertex buffer
		vkDestroyBuffer(vulkanRenderer.device, flashPipeline.vertexBuffer, nullptr);
		vkFreeMemory(vulkanRenderer.device, flashPipeline.vertexBufferMemory, nullptr);

		// Clean up shaders
		vkDestroyShaderModule(vulkanRenderer.device, flashPipeline.vertexShader, nullptr);
		vkDestroyShaderModule(vulkanRenderer.device, flashPipeline.fragmentShader, nullptr);

		// Clean up pipeline and layout
		vkDestroyPipeline(vulkanRenderer.device, flashPipeline.pipeline, nullptr);
		vkDestroyPipelineLayout(vulkanRenderer.device, flashPipeline.pipelineLayout, nullptr);

		// Clean up descriptor pool and layout
		vkDestroyDescriptorPool(vulkanRenderer.device, flashPipeline.descriptorPool, nullptr);
		vkDestroyDescriptorSetLayout(vulkanRenderer.device, flashPipeline.descriptorLayout, nullptr);
	}

	//*** SYSTEMS ***//

	// run this code when a VulkanRenderer component is connected
	void Construct_VulkanRenderer(entt::registry& registry, entt::entity entity)
	{
		if (!registry.all_of<GW::SYSTEM::GWindow>(entity))
		{
			std::cout << "Window not added to the registry yet!" << std::endl;
			abort();
			return;
		}

		if (!registry.all_of<VulkanRendererInitialization>(entity))
		{
			std::cout << "Initialization Data not added to the registry yet!" << std::endl;
			abort();
			return;
		}

		auto& vulkanRenderer = registry.get<VulkanRenderer>(entity);
		auto& initializationData = registry.get<VulkanRendererInitialization>(entity);

		GW::SYSTEM::GWindow win = registry.get<GW::SYSTEM::GWindow>(entity);
#ifndef NDEBUG
		const char* debugLayers[] = {
			"VK_LAYER_KHRONOS_validation", // standard validation layer
		};
		if (-vulkanRenderer.vlkSurface.Create(win, GW::GRAPHICS::DEPTH_BUFFER_SUPPORT,
			sizeof(debugLayers) / sizeof(debugLayers[0]),
			debugLayers, 0, nullptr, 0, nullptr, false))
#else
		if (-vulkanRenderer.vlkSurface.Create(win, GW::GRAPHICS::DEPTH_BUFFER_SUPPORT))
#endif
		{
			std::cout << "Failed to create Vulkan Surface!" << std::endl;
			abort();
			return;
		}

		vulkanRenderer.clrAndDepth[0].color = initializationData.clearColor;
		vulkanRenderer.clrAndDepth[1].depthStencil = initializationData.depthStencil;

		// Create Projection matrix
		float aspectRatio;
		vulkanRenderer.vlkSurface.GetAspectRatio(aspectRatio);
		GW::MATH::GMatrix::ProjectionVulkanLHF(G2D_DEGREE_TO_RADIAN_F(initializationData.fovDegrees), aspectRatio, initializationData.nearPlane, initializationData.farPlane, vulkanRenderer.projMatrix);


		vulkanRenderer.vlkSurface.GetDevice((void**)&vulkanRenderer.device);
		vulkanRenderer.vlkSurface.GetPhysicalDevice((void**)&vulkanRenderer.physicalDevice);
		vulkanRenderer.vlkSurface.GetRenderPass((void**)&vulkanRenderer.renderPass);

		// Intialize runtime shader compiler HLSL -> SPIRV
		shaderc_compiler_t compiler = shaderc_compiler_initialize();
		shaderc_compile_options_t options = shaderc_compile_options_initialize();
		shaderc_compile_options_set_source_language(options, shaderc_source_language_hlsl);
		shaderc_compile_options_set_invert_y(options, false);
#ifndef NDEBUG
		shaderc_compile_options_set_generate_debug_info(options);
#endif

		// Vertex Shader
		std::string vertexShaderSource = ReadFileIntoString(initializationData.vertexShaderName.c_str());

		shaderc_compilation_result_t result = shaderc_compile_into_spv( // compile
			compiler, vertexShaderSource.c_str(), vertexShaderSource.length(),
			shaderc_vertex_shader, "main.vert", "main", options);

		if (shaderc_result_get_compilation_status(result) != shaderc_compilation_status_success) // errors?
		{
			std::cout << "Vertex Shader Errors : \n" << shaderc_result_get_error_message(result) << std::endl;
			abort();
			return;
		}

		GvkHelper::create_shader_module(vulkanRenderer.device, shaderc_result_get_length(result), // load into Vulkan
			(char*)shaderc_result_get_bytes(result), &vulkanRenderer.vertexShader);

		shaderc_result_release(result); // done

		// Fragment Shader
		std::string fragmentShaderSource = ReadFileIntoString(initializationData.fragmentShaderName.c_str());

		result = shaderc_compile_into_spv( // compile
			compiler, fragmentShaderSource.c_str(), fragmentShaderSource.length(),
			shaderc_fragment_shader, "main.frag", "main", options);

		if (shaderc_result_get_compilation_status(result) != shaderc_compilation_status_success) // errors?
		{
			std::cout << "Fragment Shader Errors : \n" << shaderc_result_get_error_message(result) << std::endl;
			abort();
			return;
		}

		GvkHelper::create_shader_module(vulkanRenderer.device, shaderc_result_get_length(result), // load into Vulkan
			(char*)shaderc_result_get_bytes(result), &vulkanRenderer.fragmentShader);

		shaderc_result_release(result); // done

		// Free runtime shader compiler resources
		shaderc_compile_options_release(options);
		shaderc_compiler_release(compiler);

		InitializeGraphicsPipeline(registry, entity);

		// NEW: Initialize flash pipeline
		InitializeFlashPipeline(registry, entity);

		// Remove the initializtion data as we no longer need it
		registry.remove<VulkanRendererInitialization>(entity);
	}

	// run this code when a VulkanRenderer component is updated
	void Update_VulkanRenderer(entt::registry& registry, entt::entity entity)
	{
		auto& vulkanRenderer = registry.get<VulkanRenderer>(entity);

		if (-vulkanRenderer.vlkSurface.StartFrame(2, vulkanRenderer.clrAndDepth))
		{
			std::cout << "Failed to start frame!" << std::endl;
			return;
		}

		auto win = registry.get<GW::SYSTEM::GWindow>(entity);
		unsigned int frame;
		vulkanRenderer.vlkSurface.GetSwapchainCurrentImage(frame);

		VkCommandBuffer commandBuffer;
		unsigned int currentBuffer;
		vulkanRenderer.vlkSurface.GetSwapchainCurrentImage(currentBuffer);
		vulkanRenderer.vlkSurface.GetCommandBuffer(currentBuffer, (void**)&commandBuffer);

		unsigned int windowWidth, windowHeight;
		win.GetClientWidth(windowWidth);
		win.GetClientHeight(windowHeight);
		VkViewport viewport = CreateViewportFromWindowDimensions(windowWidth, windowHeight);
		vkCmdSetViewport(commandBuffer, 0, 1, &viewport);

		VkRect2D scissor = CreateScissorFromWindowDimensions(windowWidth, windowHeight);
		vkCmdSetScissor(commandBuffer, 0, 1, &scissor);

		vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vulkanRenderer.pipeline);

		// Update uniform and storage buffers
		registry.patch<VulkanUniformBuffer>(entity);

		// Check for presence of the buffers first as they take a few frames before they are created
		if (registry.all_of<VulkanVertexBuffer, VulkanIndexBuffer>(entity))
		{
			auto& vertexBuffer = registry.get<VulkanVertexBuffer>(entity);
			auto& indexBuffer = registry.get<VulkanIndexBuffer>(entity);

			if (vertexBuffer.buffer != VK_NULL_HANDLE && indexBuffer.buffer != VK_NULL_HANDLE)
			{
				VkDeviceSize offsets[] = { 0 };
				vkCmdBindVertexBuffers(commandBuffer, 0, 1, &vertexBuffer.buffer, offsets);
				vkCmdBindIndexBuffer(commandBuffer, indexBuffer.buffer, 0, VkIndexType::VK_INDEX_TYPE_UINT32);

				// Create a group of all entities with both GeometryData and GPUInstance components
				auto instances = registry.group<GeometryData, GPUInstance>();

				// If we have instances to render
				if (!instances.empty()) {
					// Sort the entities by GeometryData to group similar meshes together
					instances.sort<GeometryData>([](const GeometryData& a, const GeometryData& b) {
						return a < b;
						});

					// Map to store geometry data and instance counts
					std::map<GeometryData, int> geometryMap;

					// Vector to store all GPU instances
					std::vector<GPUInstance> gpuInstances;

					// Process all entities, but skip those with DoNotRender tag
					for (auto entityId : instances) {
						// Skip entities with DoNotRender tag
						if (registry.all_of<DoNotRender>(entityId)) {
							continue;
						}

						// Get the components
						const auto& geo = instances.get<GeometryData>(entityId);
						const auto& instance = instances.get<GPUInstance>(entityId);

						// Add the GPU instance to our vector
						gpuInstances.push_back(instance);

						// Add or update the geometry data in our map
						if (geometryMap.find(geo) != geometryMap.end()) {
							// Increment instance count for this geometry
							geometryMap[geo]++;
						}
						else {
							// First instance of this geometry
							geometryMap[geo] = 1;
						}
					}

					// Update the GPU instance buffer for the next frame
					if (!gpuInstances.empty()) {
						registry.emplace_or_replace<std::vector<GPUInstance>>(entity, gpuInstances);
						registry.patch<VulkanGPUInstanceBuffer>(entity);
					}

					// Bind the descriptor sets after updating the GPU instances
					vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vulkanRenderer.pipelineLayout, 0, 1, &vulkanRenderer.descriptorSets[frame], 0, nullptr);

					// Re-bind vertex and index buffers right before drawing
					vkCmdBindVertexBuffers(commandBuffer, 0, 1, &vertexBuffer.buffer, offsets);
					vkCmdBindIndexBuffer(commandBuffer, indexBuffer.buffer, 0, VkIndexType::VK_INDEX_TYPE_UINT32);

					// Draw all geometries
					unsigned int instanceOffset = 0;
					for (const auto& [geo, count] : geometryMap) {
						// Draw this batch with instancing
						vkCmdDrawIndexed(
							commandBuffer,
							geo.indexCount,     // Index count per instance
							count,              // Instance count
							geo.indexStart,     // Index offset
							geo.vertexStart,    // Vertex offset
							instanceOffset      // First instance
						);

						// Move to the next batch
						instanceOffset += count;
					}
				}
				else {
					// Bind the descriptor sets even if there's nothing to draw
					vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vulkanRenderer.pipelineLayout, 0, 1, &vulkanRenderer.descriptorSets[frame], 0, nullptr);
				}
			}
			else {
				// Bind the descriptor sets even if buffers are null
				vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vulkanRenderer.pipelineLayout, 0, 1, &vulkanRenderer.descriptorSets[frame], 0, nullptr);
			}
		}

		// NEW: Render flash effect overlay (if any)
		RenderFlashEffect(registry, entity, commandBuffer, frame);

		vulkanRenderer.vlkSurface.EndFrame(true);
	}

	// run this code when a VulkanRenderer component is destroyed
	void Destroy_VulkanRenderer(entt::registry& registry, entt::entity entity)
	{
		auto& vulkanRenderer = registry.get<VulkanRenderer>(entity);

		// NEW: Clean up flash pipeline first
		if (registry.all_of<VulkanFlashPipeline>(entity)) {
			registry.remove<VulkanFlashPipeline>(entity);
		}

		// wait till everything has completed
		vkDeviceWaitIdle(vulkanRenderer.device);
		// Remove Buffer components
		registry.remove<VulkanIndexBuffer>(entity);
		registry.remove<VulkanVertexBuffer>(entity);
		registry.remove<VulkanGPUInstanceBuffer>(entity);
		registry.remove<VulkanUniformBuffer>(entity);

		vkDestroyDescriptorSetLayout(vulkanRenderer.device, vulkanRenderer.descriptorLayout, nullptr);
		vkDestroyDescriptorPool(vulkanRenderer.device, vulkanRenderer.descriptorPool, nullptr);

		// Release allocated shaders & pipeline
		vkDestroyShaderModule(vulkanRenderer.device, vulkanRenderer.vertexShader, nullptr);
		vkDestroyShaderModule(vulkanRenderer.device, vulkanRenderer.fragmentShader, nullptr);
		vkDestroyPipelineLayout(vulkanRenderer.device, vulkanRenderer.pipelineLayout, nullptr);
		vkDestroyPipeline(vulkanRenderer.device, vulkanRenderer.pipeline, nullptr);
	}

	// Use this MACRO to connect the EnTT Component Logic
	CONNECT_COMPONENT_LOGIC() {
		// register the Window component's logic
		registry.on_construct<VulkanRenderer>().connect<Construct_VulkanRenderer>();
		registry.on_update<VulkanRenderer>().connect<Update_VulkanRenderer>();
		registry.on_destroy<VulkanRenderer>().connect<Destroy_VulkanRenderer>();

		// NEW: Register flash pipeline destructor
		registry.on_destroy<VulkanFlashPipeline>().connect<Destroy_VulkanFlashPipeline>();
	}

} // namespace DRAW