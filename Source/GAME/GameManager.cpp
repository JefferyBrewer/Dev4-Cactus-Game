//GameManager.cpp 
#ifdef _WIN32
#include <windows.h>
#endif

#include "GameComponents.h"
#include "../CCL.h"
#include "../DRAW/DrawComponents.h"
#include "../UTIL/Utilities.h"
#include "../APP/Window.hpp" 

#include <iostream>
#include <chrono>
#include <string>
#include <ctime>

using namespace GW::MATH;

namespace GAME
{
    void Update_GameManager(entt::registry& registry, entt::entity entity);
    void UpdateVelocities(entt::registry& registry);
    void UpdateModelTransforms(entt::registry& registry);
    void HandleOBBCollisions(entt::registry& registry);

    // Update all model transforms based on entity transforms
    void UpdateModelTransforms(entt::registry& registry)
    {
        auto view = registry.view<Transform, DRAW::MeshCollection>();

        for (auto entity : view) {
            const auto& transform = view.get<Transform>(entity);
            const auto& collection = view.get<DRAW::MeshCollection>(entity);

            for (auto meshEntity : collection.meshEntities) {
                if (registry.all_of<DRAW::GPUInstance>(meshEntity)) {
                    auto& instance = registry.get<DRAW::GPUInstance>(meshEntity);
                    instance.transform = transform.matrix;
                }
            }
        }
    }

    // Update entity positions based on velocity
    void UpdateVelocities(entt::registry& registry)
    {
        static int frameCount = 0;
        frameCount++;

        double deltaTime = registry.ctx().get<UTIL::DeltaTime>().dtSec;

        // Fix the tiny deltatime issue
        if (deltaTime < 0.1) {
            //std::cout << "WARNING: DeltaTime too small (" << deltaTime << "), using fixed 0.016" << std::endl;
            //deltaTime = 0.016; // 60 FPS
        }

        // Debug delta time occasionally to ensure it's reasonable
        if (frameCount <= 5 || frameCount % 180 == 0) {
            // std::cout << "Frame " << frameCount << " deltaTime: " << deltaTime << std::endl;
        }

        // Global speed multiplier - adjust this to slow down all movement
        const float GLOBAL_SPEED_MULTIPLIER = 1.0f; // Reduce to 25% speed
        /*0.1f = 10 % speed(very slow)
           0.25f = 25 % speed(quarter speed)
           0.5f = 50 % speed(half speed)
           0.75f = 75 % speed(three - quarter speed)
           1.0f = 100 % speed(normal speed)*/

        auto view = registry.view<Transform, Velocity>();

        for (auto entity : view) {
            auto& transform = view.get<Transform>(entity);
            const auto& velocity = view.get<Velocity>(entity);

            // Calculate movement with global speed multiplier applied
            float dx = velocity.direction.x * velocity.speed * static_cast<float>(deltaTime) * GLOBAL_SPEED_MULTIPLIER;
            float dy = velocity.direction.y * velocity.speed * static_cast<float>(deltaTime) * GLOBAL_SPEED_MULTIPLIER;
            float dz = velocity.direction.z * velocity.speed * static_cast<float>(deltaTime) * GLOBAL_SPEED_MULTIPLIER;

            // Apply movement directly to transform position
            transform.matrix.row4.x += dx;
            transform.matrix.row4.y += dy;
            transform.matrix.row4.z += dz;

            // Update all mesh instances immediately
            if (registry.all_of<DRAW::MeshCollection>(entity)) {
                auto& meshCollection = registry.get<DRAW::MeshCollection>(entity);
                for (auto meshEntity : meshCollection.meshEntities) {
                    if (registry.all_of<DRAW::GPUInstance>(meshEntity)) {
                        auto& instance = registry.get<DRAW::GPUInstance>(meshEntity);
                        instance.transform = transform.matrix;
                    }
                }
            }
        }
    }

    // Handle OBB collisions between all collidable entities
    void HandleOBBCollisions(entt::registry& registry)
    {
        static int frameCount = 0;
        frameCount++;

        // if (frameCount <= 5) {
        //     std::cout << "@@@ HandleOBBCollisions STARTING (Frame " << frameCount << ") @@@" << std::endl;
        // }

        auto& collisions = registry.view<Transform, DRAW::MeshCollection, Collidable>();

        // Count entities for debug
        // int bulletCount = 0;
        // int obstacleCount = 0;
        // int enemyCount = 0;
        // int playerCount = 0;
        // for (auto entity : collisions) {
        //     if (registry.all_of<Bullet>(entity)) bulletCount++;
        //     if (registry.all_of<Obstacle>(entity)) obstacleCount++;
        //     if (registry.all_of<Enemy>(entity)) enemyCount++;
        //     if (registry.all_of<Player>(entity)) playerCount++;
        // }

        // if (frameCount <= 5) {
        //     std::cout << "@@@ Found " << bulletCount << " bullets, " << obstacleCount
        //         << " obstacles, " << enemyCount << " enemies, " << playerCount << " players @@@" << std::endl;
        // }

        // Standard collision detection loop using transformed OBBs
        for (auto a = collisions.begin(); a != collisions.end(); a++)
        {
            using namespace GW::MATH;

            // Get a copy of the OBB and transform
            auto obbA = registry.get<DRAW::MeshCollection>(*a).collider;
            auto& transA = registry.get<Transform>(*a).matrix;

            // Scale the OBB
            GVECTORF vecA;
            GMatrix::GetScaleF(transA, vecA);
            obbA.extent.x *= vecA.x;
            obbA.extent.y *= vecA.y;
            obbA.extent.z *= vecA.z;

            // Transform the center position
            obbA.center.x = transA.row4.x;
            obbA.center.y = transA.row4.y;
            obbA.center.z = transA.row4.z;

            // Apply rotation
            GQUATERNIONF qA;
            GQuaternion::SetByMatrixF(transA, qA);
            GQuaternion::MultiplyQuaternionF(obbA.rotation, qA, obbA.rotation);

            auto b = a;
            for (b++; b != collisions.end(); b++)
            {
                // Get a copy of the second OBB and transform
                auto obbB = registry.get<DRAW::MeshCollection>(*b).collider;
                auto& transB = registry.get<Transform>(*b).matrix;

                // Scale the OBB
                GVECTORF vecB;
                GMatrix::GetScaleF(transB, vecB);
                obbB.extent.x *= vecB.x;
                obbB.extent.y *= vecB.y;
                obbB.extent.z *= vecB.z;

                // Transform the center position
                obbB.center.x = transB.row4.x;
                obbB.center.y = transB.row4.y;
                obbB.center.z = transB.row4.z;

                // Apply rotation
                GQUATERNIONF qB;
                GQuaternion::SetByMatrixF(transB, qB);
                GQuaternion::MultiplyQuaternionF(obbB.rotation, qB, obbB.rotation);

                // Test collision using GCollision
                auto& collisionInterface = registry.get<DRAW::MeshCollection>(*a).collision;
                GW::MATH::GCollision::GCollisionCheck result;
                collisionInterface.TestOBBToOBBF(obbA, obbB, result);

                if (result == GW::MATH::GCollision::GCollisionCheck::COLLISION)
                {
                    // std::cout << "*** COLLISION DETECTED! ***" << std::endl;

                    // Handle bullet-wall collisions
                    if (registry.all_of<Bullet>(*a) && registry.all_of<Obstacle>(*b))
                    {
                        // std::cout << "@@@ BULLET-WALL COLLISION: Bullet " << static_cast<uint32_t>(*a)
                        //     << " hit obstacle " << static_cast<uint32_t>(*b) << " @@@" << std::endl;
                        registry.emplace_or_replace<ToDestroy>(*a);
                    }
                    if (registry.all_of<Bullet>(*b) && registry.all_of<Obstacle>(*a))
                    {
                        // std::cout << "@@@ BULLET-WALL COLLISION: Bullet " << static_cast<uint32_t>(*b)
                        //     << " hit obstacle " << static_cast<uint32_t>(*a) << " @@@" << std::endl;
                        registry.emplace_or_replace<ToDestroy>(*b);
                    }

                    // Handle enemy-wall collisions with reflection
                    if (registry.all_of<Enemy>(*a) && registry.all_of<Obstacle>(*b))
                    {
                        // std::cout << "@@@ ENEMY-WALL COLLISION: Enemy " << static_cast<uint32_t>(*a)
                        //     << " hit wall " << static_cast<uint32_t>(*b) << " @@@" << std::endl;

                        GVECTORF enemyPos = { obbA.center.x, obbA.center.y, obbA.center.z, 1.0f };
                        auto& enemyVelocity = registry.get<Velocity>(*a);

                        // Find closest point on wall from enemy position
                        GVECTORF closestPointOnWall;
                        collisionInterface.ClosestPointToOBBF(obbB, enemyPos, closestPointOnWall);

                        // Create normal vector from wall pointing to enemy
                        GVECTORF normal = {
                            enemyPos.x - closestPointOnWall.x,
                            0.0f,
                            enemyPos.z - closestPointOnWall.z,
                            0.0f
                        };

                        // Normalize the normal vector
                        GVector::NormalizeF(normal, normal);

                        // std::cout << "  Enemy position: [" << enemyPos.x << ", " << enemyPos.z << "]" << std::endl;
                        // std::cout << "  Closest wall point: [" << closestPointOnWall.x << ", " << closestPointOnWall.z << "]" << std::endl;
                        // std::cout << "  Normal before normalize: [" << (enemyPos.x - closestPointOnWall.x)
                        //     << ", " << (enemyPos.z - closestPointOnWall.z) << "]" << std::endl;
                        // std::cout << "  Normal after normalize: [" << normal.x << ", " << normal.z << "]" << std::endl;

                        GVECTORF currentVel = enemyVelocity.direction;
                        // std::cout << "  Current velocity: [" << currentVel.x << ", " << currentVel.z << "]" << std::endl;

                        // Calculate reflection: w = v - (2 * (v � n) * n)
                        float dotProduct;
                        GVector::DotF(currentVel, normal, dotProduct);
                        // std::cout << "  Dot product (v � n): " << dotProduct << std::endl;

                        GVECTORF reflection;
                        GVector::ScaleF(normal, 2.0f * dotProduct, reflection);
                        GVector::SubtractVectorF(currentVel, reflection, reflection);

                        // Update enemy velocity with reflection
                        enemyVelocity.direction = reflection;

                        // std::cout << "  Enemy bounced! New direction: ["
                        //     << reflection.x << ", " << reflection.y << ", " << reflection.z << "]" << std::endl;
                    }

                    if (registry.all_of<Enemy>(*b) && registry.all_of<Obstacle>(*a))
                    {
                        // std::cout << "@@@ ENEMY-WALL COLLISION: Enemy " << static_cast<uint32_t>(*b)
                        //     << " hit wall " << static_cast<uint32_t>(*a) << " @@@" << std::endl;

                        GVECTORF enemyPos = { obbB.center.x, obbB.center.y, obbB.center.z, 1.0f };
                        auto& enemyVelocity = registry.get<Velocity>(*b);

                        // Find closest point on wall from enemy position
                        GVECTORF closestPointOnWall;
                        collisionInterface.ClosestPointToOBBF(obbA, enemyPos, closestPointOnWall);

                        // Create normal vector from wall pointing to enemy
                        GVECTORF normal = {
                            enemyPos.x - closestPointOnWall.x,
                            0.0f,
                            enemyPos.z - closestPointOnWall.z,
                            0.0f
                        };

                        // Normalize the normal vector
                        GVector::NormalizeF(normal, normal);

                        // std::cout << "  Enemy position: [" << enemyPos.x << ", " << enemyPos.z << "]" << std::endl;
                        // std::cout << "  Closest wall point: [" << closestPointOnWall.x << ", " << closestPointOnWall.z << "]" << std::endl;
                        // std::cout << "  Normal before normalize: [" << (enemyPos.x - closestPointOnWall.x)
                        //     << ", " << (enemyPos.z - closestPointOnWall.z) << "]" << std::endl;
                        // std::cout << "  Normal after normalize: [" << normal.x << ", " << normal.z << "]" << std::endl;

                        GVECTORF currentVel = enemyVelocity.direction;
                        // std::cout << "  Current velocity: [" << currentVel.x << ", " << currentVel.z << "]" << std::endl;

                        // Calculate reflection: w = v - (2 * (v � n) * n)
                        float dotProduct;
                        GVector::DotF(currentVel, normal, dotProduct);
                        // std::cout << "  Dot product (v � n): " << dotProduct << std::endl;

                        GVECTORF reflection;
                        GVector::ScaleF(normal, 2.0f * dotProduct, reflection);
                        GVector::SubtractVectorF(currentVel, reflection, reflection);

                        // Update enemy velocity with reflection
                        enemyVelocity.direction = reflection;

                        // std::cout << "  Enemy bounced! New direction: ["
                        //     << reflection.x << ", " << reflection.y << ", " << reflection.z << "]" << std::endl;
                    }

                    // Handle bullet-enemy collisions
                    if (registry.all_of<Bullet>(*a) && registry.all_of<Enemy>(*b))
                    {
                        // std::cout << "@@@ BULLET-ENEMY COLLISION: Bullet " << static_cast<uint32_t>(*a)
                        //     << " hit enemy " << static_cast<uint32_t>(*b) << " @@@" << std::endl;

                        // Destroy the bullet
                        registry.emplace_or_replace<ToDestroy>(*a);
                        // std::cout << "  Bullet marked for destruction" << std::endl;

                        // Damage the enemy if it has health
                        if (registry.all_of<Health>(*b)) {
                            auto& enemyHealth = registry.get<Health>(*b);

                            int damage = 1;

                            // int healthBefore = enemyHealth.currentHealth;
                            enemyHealth.TakeDamage(damage);

                            // std::cout << "  Enemy took " << damage << " damage" << std::endl;
                            // std::cout << "  Enemy health: " << healthBefore << " -> " << enemyHealth.currentHealth
                            //     << "/" << enemyHealth.maxHealth << std::endl;

                            // if (!enemyHealth.IsAlive()) {
                            //     std::cout << "  Enemy health depleted! (Health: 0/" << enemyHealth.maxHealth << ")" << std::endl;
                            // }
                            // else {
                            //     std::cout << "  Enemy still alive (" << enemyHealth.GetHealthPercentage() * 100.0f
                            //         << "% health remaining)" << std::endl;
                            // }
                        }
                        else {
                            std::cout << "  WARNING: Enemy has no Health component!" << std::endl;
                        }
                    }

                    if (registry.all_of<Bullet>(*b) && registry.all_of<Enemy>(*a))
                    {
                        // std::cout << "@@@ BULLET-ENEMY COLLISION: Bullet " << static_cast<uint32_t>(*b)
                        //     << " hit enemy " << static_cast<uint32_t>(*a) << " @@@" << std::endl;

                        // Destroy the bullet
                        registry.emplace_or_replace<ToDestroy>(*b);
                        // std::cout << "  Bullet marked for destruction" << std::endl;

                        // Damage the enemy if it has health
                        if (registry.all_of<Health>(*a)) {
                            auto& enemyHealth = registry.get<Health>(*a);

                            int damage = 1;

                            // int healthBefore = enemyHealth.currentHealth;
                            enemyHealth.TakeDamage(damage);

                            // std::cout << "  Enemy took " << damage << " damage" << std::endl;
                            // std::cout << "  Enemy health: " << healthBefore << " -> " << enemyHealth.currentHealth
                            //     << "/" << enemyHealth.maxHealth << std::endl;

                            // if (!enemyHealth.IsAlive()) {
                            //     std::cout << "  Enemy health depleted! (Health: 0/" << enemyHealth.maxHealth << ")" << std::endl;
                            // }
                            // else {
                            //     std::cout << "  Enemy still alive (" << enemyHealth.GetHealthPercentage() * 100.0f
                            //         << "% health remaining)" << std::endl;
                            // }
                        }
                        else {
                            std::cout << "  WARNING: Enemy has no Health component!" << std::endl;
                        }
                    }

                    // Handle player-enemy collisions 
                    if (registry.all_of<Player>(*a) && registry.all_of<Enemy>(*b))
                    {
                        // Only damage player if not invulnerable
                        if (!registry.all_of<Invulnerable>(*a) && registry.all_of<Health>(*a)) {
                            auto& playerHealth = registry.get<Health>(*a);

                            int damage = 1;
                            playerHealth.TakeDamage(damage);

                            // Trigger red flash effect
                            TriggerDamageFlash(registry);

                            //  PLAYER DAMAGE SOUND
                            //AUDIO::PlaySound(registry, AUDIO::SoundNames::PLAYER_DAMAGE, 0.7f, false);

                            //  invulnerability period
                            float invulnerabilityTime = 2.0f; // Default 2 seconds
                            try {
                                auto& config = registry.ctx().get<UTIL::Config>();
                                invulnerabilityTime = (*config.gameConfig).at("Player").at("invulnPeriod").as<float>();
                            }
                            catch (const std::exception&) {
                                // Use default if not found
                            }

                            registry.emplace_or_replace<Invulnerable>(*a, invulnerabilityTime);
                        }
                    }

                    // Also update the second player-enemy collision case:
                    if (registry.all_of<Player>(*b) && registry.all_of<Enemy>(*a))
                    {
                        // Only damage player if not invulnerable
                        if (!registry.all_of<Invulnerable>(*b) && registry.all_of<Health>(*b)) {
                            auto& playerHealth = registry.get<Health>(*b);

                            int damage = 1;
                            playerHealth.TakeDamage(damage);

                            //  Trigger red flash effect
                            TriggerDamageFlash(registry);

                            //  PLAYER DAMAGE SOUND
                            //AUDIO::PlaySound(registry, AUDIO::SoundNames::PLAYER_DAMAGE, 0.7f, false);

                            // invulnerability period
                            float invulnerabilityTime = 2.0f; // Default 2 seconds
                            try {
                                auto& config = registry.ctx().get<UTIL::Config>();
                                invulnerabilityTime = (*config.gameConfig).at("Player").at("invulnPeriod").as<float>();
                            }
                            catch (const std::exception&) {
                                // Use default if not found
                            }

                            registry.emplace_or_replace<Invulnerable>(*b, invulnerabilityTime);
                        }
                    }

                    // Ignore bullet-player collisions (bullets pass through player)
                    if ((registry.all_of<Bullet>(*a) && registry.all_of<Player>(*b)) ||
                        (registry.all_of<Bullet>(*b) && registry.all_of<Player>(*a))) {
                        // std::cout << "@@@ IGNORING BULLET-PLAYER COLLISION (feature disabled) @@@" << std::endl;
                        // Don't destroy anything - let bullet continue
                    }
                }
            }
        }

        // Destroy all entities marked for destruction
        auto toDestroy = registry.view<ToDestroy>();
        // int destroyCount = 0;
        // for ([[maybe_unused]] auto e : toDestroy) {
        //     destroyCount++;
        // }

        // if (destroyCount > 0) {
        //     std::cout << "*** Destroying " << destroyCount << " entities ***" << std::endl;
        // }

        for (auto ent : toDestroy)
        {
            // std::cout << "@@@ Destroying entity " << static_cast<uint32_t>(ent) << " @@@" << std::endl;
            registry.destroy(ent);
        }

        // if (frameCount <= 5) {
        //     std::cout << "@@@ HandleOBBCollisions COMPLETED @@@" << std::endl;
        // }
    }

    void HandleEnemyDestruction(entt::registry& registry)
    {
        static int frameCount = 0;
        frameCount++;

        bool shouldDebug = (frameCount <= 5 || frameCount % 60 == 0);

        // if (shouldDebug) {
        //     std::cout << "@@@ HandleEnemyDestruction Frame " << frameCount << " @@@" << std::endl;
        // }

        // Get all enemies with Health components
        auto enemiesWithHealth = registry.view<Enemy, Health>();

        std::vector<entt::entity> enemiesToDestroy;

        // Check each enemy's health status
        for (auto enemyEntity : enemiesWithHealth) {
            auto& health = registry.get<Health>(enemyEntity);

            if (!health.IsAlive()) {
                // std::cout << "@@@ ENEMY DEFEATED: Enemy " << static_cast<uint32_t>(enemyEntity)
                //     << " has " << health.currentHealth << " health @@@" << std::endl;

                enemiesToDestroy.push_back(enemyEntity);
            }
        }

        // Process each defeated enemy
        for (auto defeatedEnemy : enemiesToDestroy) {
            // std::cout << "Processing defeated enemy: " << static_cast<uint32_t>(defeatedEnemy) << std::endl;

            // SHATTER SOUND
            //AUDIO::PlaySound(registry, AUDIO::SoundNames::ENEMY_SHATTER, 0.9f, false);

            // Check if this enemy can shatter
            if (registry.all_of<Shatters>(defeatedEnemy)) {
                auto& shatters = registry.get<Shatters>(defeatedEnemy);

                if (shatters.CanShatter()) {
                    // std::cout << "Enemy can shatter! Remaining shatters: " << shatters.remainingShatterCount << std::endl;

                    // Get the defeated enemy's properties for creating new enemies
                    auto& defeatedTransform = registry.get<Transform>(defeatedEnemy);
                    auto& defeatedVelocity = registry.get<Velocity>(defeatedEnemy);
                    auto& defeatedHealth = registry.get<Health>(defeatedEnemy);

                    // std::cout << "Creating " << shatters.shatterAmount << " new enemies at scale "
                    //     << shatters.shatterScale << std::endl;

                    // Create new smaller enemies
                    for (int i = 0; i < shatters.shatterAmount; ++i) {
                        auto newEnemyEntity = registry.create();

                        // Basic enemy components
                        registry.emplace<Enemy>(newEnemyEntity);
                        registry.emplace<Collidable>(newEnemyEntity);

                        //  Health component (same health as original)
                        registry.emplace<Health>(newEnemyEntity, defeatedHealth.maxHealth);

                        // Get config values for model name
                        std::string enemyModelName = "Cactus";
                        try {
                            auto& config = registry.ctx().get<UTIL::Config>();
                            enemyModelName = (*config.gameConfig).at("Enemy1").at("model").as<std::string>();
                        }
                        catch (const std::exception&) {
                            // Use default
                        }

                        // Create the visual model
                        CreateEntityWithModel(registry, enemyModelName, newEnemyEntity);

                        // Set up transform with scaling
                        auto& newTransform = registry.get<Transform>(newEnemyEntity);
                        newTransform.matrix = defeatedTransform.matrix;

                        // Apply shatter scale to the transform matrix
                        GW::MATH::GMATRIXF scaleMatrix = GW::MATH::GIdentityMatrixF;
                        GW::MATH::GVECTORF scaleVector = { shatters.shatterScale, shatters.shatterScale, shatters.shatterScale, 1.0f };
                        GW::MATH::GMatrix::ScaleLocalF(scaleMatrix, scaleVector, scaleMatrix);
                        GW::MATH::GMatrix::MultiplyMatrixF(newTransform.matrix, scaleMatrix, newTransform.matrix);

                        // Offset position slightly so enemies don't overlap
                        float offsetAngle = (2.0f * 3.14159f * i) / shatters.shatterAmount;
                        float offsetDistance = 2.0f;
                        newTransform.matrix.row4.x += cos(offsetAngle) * offsetDistance;
                        newTransform.matrix.row4.z += sin(offsetAngle) * offsetDistance;

                        // Update mesh transforms to match the scaled transform
                        if (registry.all_of<DRAW::MeshCollection>(newEnemyEntity)) {
                            auto& meshCollection = registry.get<DRAW::MeshCollection>(newEnemyEntity);
                            for (auto meshEntity : meshCollection.meshEntities) {
                                if (registry.all_of<DRAW::GPUInstance>(meshEntity)) {
                                    auto& instance = registry.get<DRAW::GPUInstance>(meshEntity);
                                    instance.transform = newTransform.matrix;
                                }
                            }
                        }

                        // Random velocity
                        GW::MATH::GVECTORF newDirection = GetRandomDiagonalDirection();
                        registry.emplace<Velocity>(newEnemyEntity, newDirection, defeatedVelocity.speed);

                        // Shatters component ONLY if there are remaining shatters
                        shatters.UseShatter(); // Decrement the original enemy's shatter count

                        if (shatters.remainingShatterCount > 0) {
                            // New enemies get the decremented shatter count
                            registry.emplace<Shatters>(newEnemyEntity,
                                shatters.remainingShatterCount,
                                shatters.shatterAmount,
                                shatters.shatterScale);
                            // std::cout << "  New enemy " << static_cast<uint32_t>(newEnemyEntity)
                            //     << " can shatter " << shatters.remainingShatterCount << " more times" << std::endl;
                        }
                        else {
                            // std::cout << "  New enemy " << static_cast<uint32_t>(newEnemyEntity)
                            //     << " cannot shatter (final generation)" << std::endl;
                        }

                        // std::cout << "Created shattered enemy " << static_cast<uint32_t>(newEnemyEntity)
                        //     << " at position [" << newTransform.matrix.row4.x
                        //     << ", " << newTransform.matrix.row4.z << "] with scale "
                        //     << shatters.shatterScale << std::endl;
                    }
                }
                else {
                    // std::cout << "Enemy cannot shatter (no remaining shatters)" << std::endl;
                }
            }
            else {
                // std::cout << "Enemy does not have Shatters component (final generation enemy)" << std::endl;
            }

            // Mark the defeated enemy for destruction
            registry.emplace_or_replace<ToDestroy>(defeatedEnemy);
            // std::cout << "Marked defeated enemy " << static_cast<uint32_t>(defeatedEnemy)
            //     << " for destruction" << std::endl;
        }

        // if (shouldDebug && !enemiesToDestroy.empty()) {
        //     std::cout << "Processed " << enemiesToDestroy.size() << " defeated enemies" << std::endl;
        // }

        // if (shouldDebug) {
        //     std::cout << "@@@ HandleEnemyDestruction COMPLETED @@@" << std::endl;
        // }
    }

    void CheckPlayerDeath(entt::registry& registry)
    {
        static int frameCount = 0;
        frameCount++;

        bool shouldDebug = (frameCount <= 5 || frameCount % 120 == 0);

        if (shouldDebug) {
            // std::cout << "@@@ CheckPlayerDeath Frame " << frameCount << " @@@" << std::endl;
        }

        // Get all players with Health components
        auto playersWithHealth = registry.view<Player, Health>();

        // Count total players and alive players
        int totalPlayers = 0;
        int alivePlayers = 0;

        for (auto playerEntity : playersWithHealth) {
            totalPlayers++;
            const auto& health = registry.get<Health>(playerEntity);

            if (health.IsAlive()) {
                alivePlayers++;
            }

            if (shouldDebug) {
                // std::cout << "Player " << static_cast<uint32_t>(playerEntity) 
                //     << " health: " << health.currentHealth << "/" << health.maxHealth 
                //     << " (alive: " << (health.IsAlive() ? "YES" : "NO") << ")" << std::endl;
            }
        }

        if (shouldDebug) {
            // std::cout << "Players alive: " << alivePlayers << "/" << totalPlayers << std::endl;
        }

        // Check if we have players but none are alive
        if (totalPlayers > 0 && alivePlayers == 0) {
            std::cout << "*** ALL PLAYERS DEAD! ***" << std::endl;
            std::cout << "You lose, game over" << std::endl;

            // GAME LOSE SOUND
            //AUDIO::PlaySound(registry, AUDIO::SoundNames::GAME_LOSE, 1.0f, false);

            // Trigger Game Over with lose message
            TriggerGameOver(registry, "YOU LOSE", false);
        }

        // Optional: Handle case where no players exist at all
        if (totalPlayers == 0) {
            if (shouldDebug) {
                // std::cout << "WARNING: No players found in the game!" << std::endl;
            }
        }
    }

    void CheckEnemyVictory(entt::registry& registry)
    {
        static int frameCount = 0;
        frameCount++;

        bool shouldDebug = (frameCount <= 5 || frameCount % 120 == 0);

        if (shouldDebug) {
            // std::cout << "@@@ CheckEnemyVictory Frame " << frameCount << " @@@" << std::endl;
        }

        // Get all entities tagged as Enemy
        auto enemyView = registry.view<Enemy>();

        // Check if the view is empty (no enemies left)
        bool noEnemiesLeft = (enemyView.begin() == enemyView.end());

        if (shouldDebug) {
            int enemyCount = 0;
            for ([[maybe_unused]] auto entity : enemyView) {
                enemyCount++;
            }
            // std::cout << "Current enemy count: " << enemyCount << std::endl;
        }

        // If no enemies exist, trigger victory
        if (noEnemiesLeft) {
            std::cout << "*** ALL ENEMIES DEFEATED! ***" << std::endl;
            std::cout << "You win, good job!" << std::endl;

            // GAME WIN SOUND
            //AUDIO::PlaySound(registry, AUDIO::SoundNames::GAME_WIN, 1.0f, false);

            // Trigger Game Over with win message
            TriggerGameOver(registry, "YOU WIN", true);
        }
    }

    void DisplayGameOverMessage(entt::registry& registry)
    {
        static bool messageShown = false;
        static entt::entity lastGameOverEntity = entt::null; // Track which entity we showed message for

        // Find GameManager with GameOverMessage
        auto gameOverView = registry.view<GameManager, GameOver, GameOverMessage>();

        for (auto entity : gameOverView) {
            // Reset messageShown if this is a different GameManager entity (new game)
            if (lastGameOverEntity != entity) {
                messageShown = false;
                lastGameOverEntity = entity;
                //std::cout << "New game over detected - resetting message display" << std::endl;
            }

            if (!messageShown) {
                const auto& gameOverMsg = registry.get<GameOverMessage>(entity);

                // Display popup message using Windows MessageBox

                std::string title = gameOverMsg.isWin ? "Victory!" : "Game Over";
                std::string fullMessage = gameOverMsg.message;

                if (gameOverMsg.isWin) {
                    fullMessage += "\n\nCongratulations! You defeated all enemies!";
                }
                else {
                    fullMessage += "\n\nBetter luck next time!";
                }

                fullMessage += "\n\nWould you like to play again?";

                // MB_YESNO = Yes and No buttons
                // MB_ICONINFORMATION for win, MB_ICONEXCLAMATION for lose
                UINT iconType = gameOverMsg.isWin ? MB_ICONINFORMATION : MB_ICONEXCLAMATION;

                int result = MessageBoxA(NULL, fullMessage.c_str(), title.c_str(), MB_YESNO | iconType);

                std::cout << "Displayed popup: " << gameOverMsg.message << std::endl;

                // Handle the user's choice
                if (result == IDYES) {
                    std::cout << "Player chose to play again!" << std::endl;
                    registry.emplace<PlayAgain>(entity, true);
                }
                else {
                    std::cout << "Player chose not to play again." << std::endl;
                    registry.emplace<PlayAgain>(entity, false);
                }


                messageShown = true;
            }
            break; // Only process the first one
        }
    }


    void RestartGame(entt::registry& registry)
    {
        std::cout << "*** RESTARTING GAME ***" << std::endl;

        // Clear all game entities (but keep the display/window entities)
        std::vector<entt::entity> entitiesToDestroy;

        // Collect all game entities to destroy
        auto allEntities = registry.view<entt::entity>();
        for (auto entity : allEntities) {
            // Don't destroy display/window/renderer entities
            bool isDisplayEntity = registry.any_of<APP::Window, DRAW::VulkanRenderer, DRAW::CPULevel, DRAW::GPULevel>(entity) ||
                registry.any_of<GW::SYSTEM::GWindow>(entity);

            if (!isDisplayEntity) {
                entitiesToDestroy.push_back(entity);
            }
        }

        // Destroy all game entities
        for (auto entity : entitiesToDestroy) {
            registry.destroy(entity);
        }
        std::cout << "Destroyed " << entitiesToDestroy.size() << " game entities" << std::endl;

        // Clear the ModelManager to reset dynamic models
        if (registry.ctx().contains<DRAW::ModelManager>()) {
            auto& modelManager = registry.ctx().get<DRAW::ModelManager>();
            modelManager.modelCollections.clear();
            std::cout << "Cleared ModelManager collections" << std::endl;
        }

        // FORCE level reconstruction by removing and recreating GPULevel component
        auto displayEntities = registry.view<DRAW::CPULevel>();
        for (auto entity : displayEntities) {
            std::cout << "Forcing complete level reconstruction..." << std::endl;

            // Remove the GPULevel component completely
            if (registry.all_of<DRAW::GPULevel>(entity)) {
                registry.remove<DRAW::GPULevel>(entity);
                std::cout << "Removed GPULevel component" << std::endl;
            }

            // Add it back - this will trigger the Construct_GPULevel function
            registry.emplace<DRAW::GPULevel>(entity);
            std::cout << "Re-added GPULevel component - triggering reconstruction" << std::endl;
        }

        // Verify ModelManager was rebuilt properly
        if (registry.ctx().contains<DRAW::ModelManager>()) {
            auto& modelManager = registry.ctx().get<DRAW::ModelManager>();
            std::cout << "ModelManager now contains " << modelManager.modelCollections.size() << " model collections" << std::endl;

            // Debug: List available models
            for (const auto& [name, collection] : modelManager.modelCollections) {
                std::cout << "  Available model: " << name << " (" << collection.meshEntities.size() << " meshes)" << std::endl;
            }

            // If still empty, there's a deeper issue with level reconstruction
            if (modelManager.modelCollections.empty()) {
                //std::cout << "ERROR: Level reconstruction failed to rebuild ModelManager!" << std::endl;
                //std::cout << "This indicates an issue with the level loading system." << std::endl;
                return; // Don't create entities without models
            }
        }

        // Recreate the Player entity
        auto playerEntity = registry.create();
        registry.emplace_or_replace<GAME::Player>(playerEntity);
        registry.emplace_or_replace<GAME::Collidable>(playerEntity);

        // Add Health component to player using config value
        int playerHealth = 3; // Default value
        try {
            auto& config = registry.ctx().get<UTIL::Config>();
            playerHealth = (*config.gameConfig).at("Player").at("hitpoints").as<int>();
        }
        catch (const std::exception&) {
            // Use default
        }
        registry.emplace<GAME::Health>(playerEntity, playerHealth);

        // Get player model name from config
        std::string playerModelName = "Turtle";
        try {
            auto& config = registry.ctx().get<UTIL::Config>();
            playerModelName = (*config.gameConfig).at("Player").at("model").as<std::string>();
        }
        catch (const std::exception&) {
            // Use default
        }

        //std::cout << "Creating player with model: " << playerModelName << std::endl;
        GAME::CreateEntityWithModel(registry, playerModelName, playerEntity);

        // Verify player was created properly
        if (registry.all_of<DRAW::MeshCollection>(playerEntity)) {
            auto& playerCollection = registry.get<DRAW::MeshCollection>(playerEntity);
           // std::cout << "Player created successfully with " << playerCollection.meshEntities.size() << " mesh entities" << std::endl;
        }
        else {
            //std::cout << "ERROR: Player creation failed - no MeshCollection!" << std::endl;
        }

        // Recreate the Enemy entity
        auto enemyEntity = registry.create();
        registry.emplace_or_replace<GAME::Enemy>(enemyEntity);
        registry.emplace_or_replace<GAME::Collidable>(enemyEntity);

        // Add Health component to enemy
        int enemyHealth = 4;
        try {
            auto& config = registry.ctx().get<UTIL::Config>();
            enemyHealth = (*config.gameConfig).at("Enemy1").at("hitpoints").as<int>();
        }
        catch (const std::exception&) {
            // Use default
        }
        registry.emplace<GAME::Health>(enemyEntity, enemyHealth);

        // Add Shatters component
        int initialShatterCount = 4;
        int shatterAmount = 2;
        float shatterScale = 0.7f;
        try {
            auto& config = registry.ctx().get<UTIL::Config>();
            initialShatterCount = (*config.gameConfig).at("Enemy1").at("initialShatterCount").as<int>();
            shatterAmount = (*config.gameConfig).at("Enemy1").at("shatterAmount").as<int>();
            shatterScale = (*config.gameConfig).at("Enemy1").at("shatterScale").as<float>();
        }
        catch (const std::exception&) {
            // Use defaults
        }
        registry.emplace<GAME::Shatters>(enemyEntity, initialShatterCount, shatterAmount, shatterScale);

        // Get enemy model and speed from config
        std::string enemyModelName = "Cactus";
        float enemySpeed = 8.0f;
        try {
            auto& config = registry.ctx().get<UTIL::Config>();
            enemyModelName = (*config.gameConfig).at("Enemy1").at("model").as<std::string>();
            enemySpeed = (*config.gameConfig).at("Enemy1").at("speed").as<float>();
        }
        catch (const std::exception&) {
            // Use defaults
        }

        //std::cout << "Creating enemy with model: " << enemyModelName << std::endl;
        GAME::CreateEntityWithModel(registry, enemyModelName, enemyEntity);

        // Verify enemy was created properly
        if (registry.all_of<DRAW::MeshCollection>(enemyEntity)) {
            auto& enemyCollection = registry.get<DRAW::MeshCollection>(enemyEntity);
            //std::cout << "Enemy created successfully with " << enemyCollection.meshEntities.size() << " mesh entities" << std::endl;
        }
        else {
            //std::cout << "ERROR: Enemy creation failed - no MeshCollection!" << std::endl;
        }

        // Add velocity to enemy
        GW::MATH::GVECTORF enemyDirection = GAME::GetRandomDiagonalDirection();
        registry.emplace<GAME::Velocity>(enemyEntity, enemyDirection, enemySpeed);

        // Recreate the GameManager entity (without GameOver tags)
        auto gameManagerEntity = registry.create();
        registry.emplace_or_replace<GAME::GameManager>(gameManagerEntity);
        //std::cout << "Created new GameManager entity" << std::endl;

        // Final verification
        auto playerCount = registry.view<GAME::Player>().size();
        auto enemyCount = registry.view<GAME::Enemy>().size();
        auto gameManagerCount = registry.view<GAME::GameManager>().size();

        std::cout << "*** GAME RESTART COMPLETED ***" << std::endl;
        std::cout << "Final entity counts - Players: " << playerCount
            << ", Enemies: " << enemyCount
            << ", GameManagers: " << gameManagerCount << std::endl;

        // Restart background music
       // AUDIO::StopSound(registry, AUDIO::SoundNames::BACKGROUND_MUSIC);
       // AUDIO::PlaySound(registry, AUDIO::SoundNames::BACKGROUND_MUSIC, 0.7f, true);
    }

    void UpdateScreenFlash(entt::registry& registry)
    {
        double deltaTime = registry.ctx().get<UTIL::DeltaTime>().dtSec;

        // Find entities with ScreenFlash component
        auto flashEntities = registry.view<ScreenFlash>();

        std::vector<entt::entity> finishedFlashes;

        for (auto entity : flashEntities) {
            auto& flash = registry.get<ScreenFlash>(entity);

            // Update the flash duration
            flash.Update(static_cast<float>(deltaTime));

            // Mark finished flashes for removal
            if (flash.IsFinished()) {
                finishedFlashes.push_back(entity);
            }
        }

        // Remove finished flashes
        for (auto entity : finishedFlashes) {
            registry.remove<ScreenFlash>(entity);
        }
    }

    void TriggerDamageFlash(entt::registry& registry)
    {
        // Find GameManager entity to attach flash to
        auto gameManagerView = registry.view<GameManager>();

        for (auto entity : gameManagerView) {
            // Remove any existing flash first
            if (registry.all_of<ScreenFlash>(entity)) {
                registry.remove<ScreenFlash>(entity);
            }

            // Add new damage flash (red, 0.3 second duration, 50% alpha)
            registry.emplace<ScreenFlash>(entity, 0.3f, 1.0f, 0.0f, 0.0f, 0.5f);
            //std::cout << "Triggered damage flash effect" << std::endl;
            break;
        }
    }

    // Update all game systems each frame
    void Update_GameManager(entt::registry& registry, entt::entity entity)
    {
        static int frameCount = 0;
        frameCount++;

        // Print debug info for first few frames
        if (frameCount <= 5) {
           // std::cout << "*** Update_GameManager STARTING, frame " << frameCount << " ***" << std::endl;
        }

        // CHECK FOR GAME OVER STATE - Skip all game systems if GameOver tag is present
        if (registry.all_of<GameOver>(entity)) {
            if (frameCount <= 5 || frameCount % 120 == 0) {
                //std::cout << "*** GAME OVER - Skipping all game systems ***" << std::endl;
            }

            // Display the game over message if we have one
            DisplayGameOverMessage(registry);

            // Check if player wants to play again
            if (registry.all_of<PlayAgain>(entity)) {
                const auto& playAgain = registry.get<PlayAgain>(entity);

                if (playAgain.shouldRestart) {
                    // Player chose to restart - do it!
                    RestartGame(registry);
                    return; // Exit early since we just restarted everything
                }
                else {
                    // Player chose not to restart - we could close the game or just stay in game over
                    //std::cout << "Staying in Game Over state (player declined restart)" << std::endl;
                }
            }

            return; // Exit early, don't run any game systems
        }

        // Only run game systems if NOT in GameOver state
        UpdateVelocities(registry);

        UpdateModelTransforms(registry);

        HandleOBBCollisions(registry);

        HandleEnemyDestruction(registry);

        // Check if all players are dead and trigger Game Over if needed
        CheckPlayerDeath(registry);

        // Check if all enemies are defeated and trigger victory if needed
        CheckEnemyVictory(registry);

        // NEW: Update screen flash effects
        UpdateScreenFlash(registry);

        // NOTE: Player update is handled in main loop, not here to avoid double-updating

        if (frameCount <= 5) {
            //std::cout << "*** Update_GameManager COMPLETED ***" << std::endl;
        }
    }


    // Use this MACRO to connect the EnTT Component Logic
    CONNECT_COMPONENT_LOGIC() {
        std::cout << "Registering GameManager component logic..." << std::endl;
        registry.on_update<GameManager>().connect<Update_GameManager>();
        std::cout << "GameManager component logic registered successfully!" << std::endl;
    }
}