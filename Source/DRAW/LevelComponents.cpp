// LevelComponents.cpp
#include "DrawComponents.h"
#include "../CCL.h"
#include "../GAME/GameComponents.h"

namespace DRAW
{
    void Construct_CPULevel(entt::registry& registry, entt::entity entity);
    void Construct_GPULevel(entt::registry& registry, entt::entity entity);
    void Destroy_MeshCollection(entt::registry& registry, entt::entity entity);

    // Handle MeshCollection destruction by cleaning up all mesh entities
    void Destroy_MeshCollection(entt::registry& registry, entt::entity entity) {
        auto& collection = registry.get<MeshCollection>(entity);

        // std::cout << "*** MeshCollection destruction handler called for entity "
        //     << static_cast<uint32_t>(entity) << " ***" << std::endl;
        // std::cout << "Destroying " << collection.meshEntities.size() << " mesh entities" << std::endl;

        // I actually destroy the mesh entities instead of just clearing the vector
        for (auto meshEntity : collection.meshEntities) {
            // std::cout << "  Destroying visual mesh entity " << static_cast<uint32_t>(meshEntity) << std::endl;
            registry.destroy(meshEntity);
        }

        collection.meshEntities.clear();

        // std::cout << "*** MeshCollection cleanup completed ***" << std::endl;
    }

    // Load level data when CPULevel component is created
    void Construct_CPULevel(entt::registry& registry, entt::entity entity)
    {
        auto& cpuLevel = registry.get<CPULevel>(entity);

        GW::SYSTEM::GLog log;
        log.Create("LevelLoader");
        log.EnableConsoleLogging(true);

        log.LogCategorized("EVENT", "Starting to load level data");

        // Load the level using the stored paths
        bool loadSuccess = cpuLevel.levelData.LoadLevel(
            cpuLevel.levelJsonPath.c_str(),
            cpuLevel.modelAssetFolder.c_str(),
            log);

        if (loadSuccess) {
            log.LogCategorized("SUCCESS", "Level data loaded successfully");

            // std::cout << "Level data loaded: "
            //     << cpuLevel.levelData.levelVertices.size() << " vertices, "
            //     << cpuLevel.levelData.levelIndices.size() << " indices, "
            //     << cpuLevel.levelData.blenderObjects.size() << " objects" << std::endl;

        }
        else {
            log.LogCategorized("ERROR", "Failed to load level data");
        }
    }

    // Create GPU data from level when GPULevel component is created
    void Construct_GPULevel(entt::registry& registry, entt::entity entity)
    {
        auto* cpuLevel = registry.try_get<CPULevel>(entity);

        if (!cpuLevel) {
            std::cout << "ERROR: Tried to create GPULevel but couldn't find CPULevel component" << std::endl;
            return;
        }

        GW::SYSTEM::GLog log;
        log.Create("GPULevelLoader");
        log.EnableConsoleLogging(true);

        log.LogCategorized("EVENT", "Starting to create GPU data from level");

        // I check if there's data to transfer
        if (cpuLevel->levelData.levelVertices.empty() || cpuLevel->levelData.levelIndices.empty()) {
            log.LogCategorized("WARNING", "No level data to transfer to GPU");
            return;
        }

        // I create buffer components if they don't exist
        if (!registry.all_of<VulkanVertexBuffer>(entity)) {
            registry.emplace<VulkanVertexBuffer>(entity);
            log.LogCategorized("INFO", "Created VulkanVertexBuffer component");
        }

        if (!registry.all_of<VulkanIndexBuffer>(entity)) {
            registry.emplace<VulkanIndexBuffer>(entity);
            log.LogCategorized("INFO", "Created VulkanIndexBuffer component");
        }

        // I make sure the entity has a VulkanRenderer before patching
        if (registry.all_of<VulkanRenderer>(entity)) {
            // I prepare the data required for the buffers
            registry.emplace_or_replace<std::vector<H2B::VERTEX>>(
                entity, cpuLevel->levelData.levelVertices);
            log.LogCategorized("INFO", "Vertex data prepared for GPU transfer");

            registry.emplace_or_replace<std::vector<unsigned int>>(
                entity, cpuLevel->levelData.levelIndices);
            log.LogCategorized("INFO", "Index data prepared for GPU transfer");

            // I trigger buffer component updates
            registry.patch<VulkanVertexBuffer>(entity);
            log.LogCategorized("INFO", "Triggered vertex buffer update");

            registry.patch<VulkanIndexBuffer>(entity);
            log.LogCategorized("INFO", "Triggered index buffer update");

            log.LogCategorized("SUCCESS", "Level data transferred to GPU buffers");
        }
        else {
            log.LogCategorized("ERROR", "Cannot update buffers - entity is missing VulkanRenderer component");
        }

        // I create entities for each mesh in the level
        log.LogCategorized("EVENT", "Creating entities for level meshes");

        // I create ModelManager on the context entity if it doesn't exist
        if (!registry.ctx().contains<ModelManager>()) {
            log.LogCategorized("INFO", "Creating ModelManager in registry context");
            registry.ctx().emplace<ModelManager>();
        }

        auto& modelManager = registry.ctx().get<ModelManager>();

        // Loop through all the blender objects in the level
        for (const auto& blenderObj : cpuLevel->levelData.blenderObjects) {
            const auto& modelData = cpuLevel->levelData.levelModels[blenderObj.modelIndex];
            const auto& transform = cpuLevel->levelData.levelTransforms[blenderObj.transformIndex];

            // std::cout << "@@@ Processing object: " << blenderObj.blendername
            //     << " isDynamic: " << modelData.isDynamic
            //     << " isCollidable: " << modelData.isCollidable << " @@@" << std::endl;

            MeshCollection collection;
            bool forceCollidable = false;

            // Initialize collision interface and OBB for ALL dynamic objects
            if (modelData.isDynamic) {
                GW::MATH::GCollision collisionInterface;
                if (collisionInterface.Create() == GW::GReturn::SUCCESS) {
                    collection.collision = collisionInterface;

                    GW::MATH::GOBBF obb;

                    obb.center = { 0.0f, 0.0f, 0.0f, 0.0f };

                    // I calculate extents from boundary data for each model type
                    if (std::string(blenderObj.blendername) == "Bullet") {
                        obb.extent.x = (0.589906f - (-0.554330f)) / 2.0f;
                        obb.extent.y = (2.103265f - 1.103265f) / 2.0f;
                        obb.extent.z = (0.580943f - (-0.580944f)) / 2.0f;
                    }
                    else if (std::string(blenderObj.blendername) == "Cactus") {
                        obb.extent.x = (4.622127f - (-4.622127f)) / 2.0f;
                        obb.extent.y = (10.657980f - 0.000033f) / 2.0f;
                        obb.extent.z = (1.915005f - (-1.911183f)) / 2.0f;
                    }
                    else if (std::string(blenderObj.blendername) == "Turtle") {
                        obb.extent.x = (0.989394f - (-0.967202f)) / 2.0f;
                        obb.extent.y = (1.761221f - (-0.048975f)) / 2.0f;
                        obb.extent.z = (2.351105f - (-1.741199f)) / 2.0f;
                    }
                    else {
                        obb.extent.x = 1.0f;
                        obb.extent.y = 1.0f;
                        obb.extent.z = 1.0f;
                    }

                    obb.rotation = { 0.0f, 0.0f, 0.0f, 1.0f };

                    collection.collider = obb;

                    log.LogCategorized("INFO", ("Initialized GCollision interface and OBB for dynamic object: " +
                        std::string(blenderObj.blendername)).c_str());

                    // std::cout << "@@@ Successfully initialized OBB for " << blenderObj.blendername
                    //     << " - Center: [" << obb.center.x << ", " << obb.center.y << ", " << obb.center.z
                    //     << "], Extents: [" << obb.extent.x << ", " << obb.extent.y << ", " << obb.extent.z << "] @@@" << std::endl;
                }
                else {
                    std::cout << "WARNING: Failed to create collision interface for " << blenderObj.blendername << std::endl;
                }
            }

            // Loop through all meshes in this model
            for (unsigned int meshIdx = 0; meshIdx < modelData.meshCount; ++meshIdx) {
                const auto& mesh = cpuLevel->levelData.levelMeshes[modelData.meshStart + meshIdx];

                auto meshEntity = registry.create();

                // Create the GeometryData component
                GeometryData geoData;
                geoData.indexStart = modelData.indexStart + mesh.drawInfo.indexOffset;
                geoData.indexCount = mesh.drawInfo.indexCount;
                geoData.vertexStart = modelData.vertexStart;

                registry.emplace<GeometryData>(meshEntity, geoData);

                // Create the GPUInstance component
                GPUInstance instance;
                instance.transform = transform;

                unsigned int materialIdx = modelData.materialStart + mesh.materialIndex;
                instance.matData = cpuLevel->levelData.levelMaterials[materialIdx].attrib;

                registry.emplace<GPUInstance>(meshEntity, instance);

                // Add DoNotRender tag ONLY for dynamic objects
                if (modelData.isDynamic) {
                    registry.emplace<DoNotRender>(meshEntity);

                    collection.meshEntities.push_back(meshEntity);

                    log.LogCategorized("INFO", ("Added dynamic mesh entity to collection: " +
                        std::string(blenderObj.blendername) + " - Mesh " +
                        std::to_string(meshIdx)).c_str());
                }
            }

            // Force create collision entities for walls
            if (!modelData.isDynamic && std::string(blenderObj.blendername).find("Wall") != std::string::npos) {
                // std::cout << "@@@ FORCING Wall to be collidable: " << blenderObj.blendername << " @@@" << std::endl;

                GW::MATH::GCollision collisionInterface;
                if (collisionInterface.Create() == GW::GReturn::SUCCESS) {
                    collection.collision = collisionInterface;

                    GW::MATH::GOBBF obb;

                    obb.center = { 0.0f, 0.0f, 0.0f, 0.0f };

                    // Use the original boundary data from the level file
                    obb.extent.x = (0.250000f - (-0.250000f)) / 2.0f;
                    obb.extent.y = (1.250000f - (-1.250000f)) / 2.0f;
                    obb.extent.z = (25.000000f - (-25.000000f)) / 2.0f;

                    obb.rotation = { 0.0f, 0.0f, 0.0f, 1.0f };

                    collection.collider = obb;
                    forceCollidable = true;

                    // std::cout << "@@@ Using ORIGINAL Wall boundary data for " << blenderObj.blendername
                    //     << " - Extents: [" << obb.extent.x << ", " << obb.extent.y << ", " << obb.extent.z << "] @@@" << std::endl;

                    // std::cout << "    Wall will be positioned at: [" << transform.row4.x
                    //     << ", " << transform.row4.y << ", " << transform.row4.z << "]" << std::endl;
                }
                else {
                    std::cout << "WARNING: Failed to create collision interface for wall " << blenderObj.blendername << std::endl;
                }
            }

            // Handle dynamic objects by adding them to ModelManager
            if (modelData.isDynamic && !collection.meshEntities.empty()) {
                std::string objectName = blenderObj.blendername;

                modelManager.modelCollections[objectName] = collection;

                log.LogCategorized("INFO", ("Added MeshCollection for dynamic object: " +
                    objectName + " with " + std::to_string(collection.meshEntities.size()) +
                    " meshes and collision interface").c_str());
            }

            // Handle collidable static objects by creating obstacle entities
            if (!modelData.isDynamic && (modelData.isCollidable || forceCollidable)) {
                // std::cout << "@@@ Creating obstacle entity for: " << blenderObj.blendername << " @@@" << std::endl;

                auto obstacleEntity = registry.create();

                registry.emplace<GAME::Obstacle>(obstacleEntity);
                registry.emplace<GAME::Collidable>(obstacleEntity);

                // Create a MeshCollection with the collision interface and OBB data
                auto& obstacleCollection = registry.emplace<DRAW::MeshCollection>(obstacleEntity);
                obstacleCollection.collision = collection.collision;
                obstacleCollection.collider = collection.collider;

                // Add Transform component with the object's transform
                auto& obstacleTransform = registry.emplace<GAME::Transform>(obstacleEntity);
                obstacleTransform.matrix = transform;
                obstacleTransform.matrix.row4.y = 0.0f;

                log.LogCategorized("INFO", ("Created invisible obstacle entity for collidable object: " +
                    std::string(blenderObj.blendername)).c_str());

                // std::cout << "@@@ Obstacle entity " << static_cast<uint32_t>(obstacleEntity)
                //     << " created with OBB data @@@" << std::endl;
            }
            // else if (!modelData.isDynamic && std::string(blenderObj.blendername).find("Wall") != std::string::npos) {
            //     std::cout << "@@@ Wall " << blenderObj.blendername
            //         << " NOT made into obstacle (isCollidable=" << modelData.isCollidable
            //         << ", forceCollidable=" << forceCollidable
            //         << ", meshes=" << collection.meshEntities.size() << ") @@@" << std::endl;
            // }
        }

        // std::cout << "Created " << registry.view<GeometryData>().size()
        //     << " mesh entities" << std::endl;

        // std::cout << "Created " << modelManager.modelCollections.size()
        //     << " dynamic model collections" << std::endl;

        // size_t obstacleCount = registry.view<GAME::Obstacle>().size();
        // std::cout << "Created " << obstacleCount << " obstacle entities" << std::endl;

        log.LogCategorized("SUCCESS", "Created all mesh entities for level data");
    }

    // Use this MACRO to connect the EnTT Component Logic
    CONNECT_COMPONENT_LOGIC() {
        registry.on_construct<CPULevel>().connect<Construct_CPULevel>();
        registry.on_construct<GPULevel>().connect<Construct_GPULevel>();
        registry.on_destroy<MeshCollection>().connect<Destroy_MeshCollection>();
    }

} // namespace DRAW