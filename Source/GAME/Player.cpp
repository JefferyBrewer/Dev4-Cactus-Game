//player.cpp
#include "GameComponents.h"
#include "../CCL.h"
#include "../UTIL/Utilities.h"
#include "../DRAW/DrawComponents.h"
//#include "../AUDIO/AudioComponents.h"
#include <iostream>
#include <random>

namespace GAME
{
    // Track firing state with cooldown timer
    struct Firing
    {
        float cooldown;

        Firing(float cd) : cooldown(cd) {}
    };

    // Handle player movement based on key presses
    void Update_Player(entt::registry& registry, entt::entity entity)
    {
        static int frameCounter = 0;
        frameCounter++;

        if (!registry.all_of<Transform>(entity))
        {
            return;
        }

        auto& transform = registry.get<Transform>(entity);

        auto& input = registry.ctx().get<UTIL::Input>();
        double deltaTime = registry.ctx().get<UTIL::DeltaTime>().dtSec;

        // Create movement vector from input
        GW::MATH::GVECTORF moveDir = { 0.0f, 0.0f, 0.0f, 0.0f };

        float keyW = 0.0f, keyA = 0.0f, keyS = 0.0f, keyD = 0.0f;

        GW::INPUT::GInput& gInput = input.immediateInput;

        gInput.GetState(G_KEY_W, keyW);
        gInput.GetState(G_KEY_A, keyA);
        gInput.GetState(G_KEY_S, keyS);
        gInput.GetState(G_KEY_D, keyD);

        // Map the keys to movement directions
        if (keyW > 0.0f) moveDir.z += 1.0f;
        if (keyS > 0.0f) moveDir.z -= 1.0f;
        if (keyA > 0.0f) moveDir.x -= 1.0f;
        if (keyD > 0.0f) moveDir.x += 1.0f;

        // Process movement if any keys are pressed
        if (moveDir.x != 0.0f || moveDir.z != 0.0f) {
            float speed = 8.0f;
            try {
                auto& config = registry.ctx().get<UTIL::Config>();
                speed = (*config.gameConfig).at("Player").at("speed").as<float>();
            }
            catch (const std::exception&) {
                // Skip errors, use default speed
            }

            GW::MATH::GVector::NormalizeF(moveDir, moveDir);

            float totalMovement = speed * static_cast<float>(deltaTime);
            GW::MATH::GVector::ScaleF(moveDir, totalMovement, moveDir);

            GW::MATH::GMATRIXF translationMatrix = GW::MATH::GIdentityMatrixF;
            GW::MATH::GMatrix::TranslateGlobalF(translationMatrix, moveDir, translationMatrix);

            GW::MATH::GMATRIXF newTransform;
            GW::MATH::GMatrix::MultiplyMatrixF(transform.matrix, translationMatrix, newTransform);
            transform.matrix = newTransform;

            // Update all meshes in the player's collection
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

        // Handle invulnerability cooldown if it exists
        if (registry.all_of<Invulnerable>(entity)) {
            auto& invulnerable = registry.get<Invulnerable>(entity);
            invulnerable.cooldown -= static_cast<float>(deltaTime);

            // if (frameCounter % 60 == 0) {
            //     std::cout << "Player invulnerability cooldown: " << invulnerable.cooldown << " seconds remaining" << std::endl;
            // }

            if (invulnerable.cooldown <= 0.0f) {
                registry.remove<Invulnerable>(entity);
                // std::cout << "Player invulnerability ended, can take damage again!" << std::endl;
            }
        }

        // Handle firing cooldown if it exists
        if (registry.all_of<Firing>(entity)) {
            auto& firing = registry.get<Firing>(entity);
            firing.cooldown -= static_cast<float>(deltaTime);

            // if (frameCounter % 800 == 0) {
            //     std::cout << "Player firing cooldown: " << firing.cooldown << " seconds remaining" << std::endl;
            // }

            if (firing.cooldown <= 0.0f) {
                registry.remove<Firing>(entity);
                // std::cout << "Player cooldown ended, ready to fire again!" << std::endl;
            }
        }
        // Check for firing input if not in cooldown
        else {
            float keyUp = 0.0f, keyDown = 0.0f, keyLeft = 0.0f, keyRight = 0.0f;
            gInput.GetState(G_KEY_UP, keyUp);
            gInput.GetState(G_KEY_DOWN, keyDown);
            gInput.GetState(G_KEY_LEFT, keyLeft);
            gInput.GetState(G_KEY_RIGHT, keyRight);

            // if (frameCounter % 60 == 0) {
            //     std::cout << "INPUT DEBUG - Arrow keys: UP=" << keyUp
            //         << " DOWN=" << keyDown << " LEFT=" << keyLeft
            //         << " RIGHT=" << keyRight << std::endl;
            // }

            // Determine firing direction
            GW::MATH::GVECTORF fireDir = { 0.0f, 0.0f, 0.0f, 0.0f };
            if (keyUp > 0.0f) fireDir.z += 1.0f;
            if (keyDown > 0.0f) fireDir.z -= 1.0f;
            if (keyLeft > 0.0f) fireDir.x -= 1.0f;
            if (keyRight > 0.0f) fireDir.x += 1.0f;

            // Fire if a direction key is pressed
            if (keyUp > 0.0f || keyDown > 0.0f || keyLeft > 0.0f || keyRight > 0.0f) {
                // std::cout << "ARROW KEY PRESSED! Direction calculated: [" << fireDir.x << ", " << fireDir.y << ", " << fireDir.z << "]" << std::endl;

                auto bulletEntity = registry.create();

                registry.emplace_or_replace<Bullet>(bulletEntity);
                registry.emplace_or_replace<Collidable>(bulletEntity);

                std::string bulletModelName = "Bullet";
                try {
                    auto& config = registry.ctx().get<UTIL::Config>();
                    bulletModelName = (*config.gameConfig).at("Bullet").at("model").as<std::string>();
                }
                catch (const std::exception&) {
                    // Use default if not found
                }


                CreateEntityWithModel(registry, bulletModelName, bulletEntity);

                // ADD BULLET FIRE SOUND
                //AUDIO::PlaySound(registry, AUDIO::SoundNames::BULLET_FIRE, 0.8f, false);

                // std::cout << "Bullet collision check:" << std::endl;
                // if (registry.all_of<DRAW::MeshCollection>(bulletEntity)) {
                //     auto& bulletCollection = registry.get<DRAW::MeshCollection>(bulletEntity);
                //     std::cout << "  Has MeshCollection: YES" << std::endl;
                //     std::cout << "  Collider extents: ["
                //         << bulletCollection.collider.extent.x << ", "
                //         << bulletCollection.collider.extent.y << ", "
                //         << bulletCollection.collider.extent.z << "]" << std::endl;
                // }
                // else {
                //     std::cout << "  Has MeshCollection: NO" << std::endl;
                // }

                // std::cout << "Added Collidable tag to bullet entity" << std::endl;

                auto& bulletTransform = registry.emplace_or_replace<Transform>(bulletEntity);
                bulletTransform.matrix = GW::MATH::GIdentityMatrixF;

                // Set the position to match the player's position
                bulletTransform.matrix.row4.x = transform.matrix.row4.x;
                bulletTransform.matrix.row4.y = transform.matrix.row4.y;
                bulletTransform.matrix.row4.z = transform.matrix.row4.z;

                // std::cout << "Player position: ["
                //     << transform.matrix.row4.x << ", "
                //     << transform.matrix.row4.y << ", "
                //     << transform.matrix.row4.z << "]" << std::endl;
                // std::cout << "Bullet spawn position: ["
                //     << bulletTransform.matrix.row4.x << ", "
                //     << bulletTransform.matrix.row4.y << ", "
                //     << bulletTransform.matrix.row4.z << "]" << std::endl;

                // Update all mesh transforms immediately
                if (registry.all_of<DRAW::MeshCollection>(bulletEntity)) {
                    auto& meshCollection = registry.get<DRAW::MeshCollection>(bulletEntity);
                    for (auto meshEntity : meshCollection.meshEntities) {
                        if (registry.all_of<DRAW::GPUInstance>(meshEntity)) {
                            auto& instance = registry.get<DRAW::GPUInstance>(meshEntity);
                            instance.transform = bulletTransform.matrix;
                            // std::cout << "Updated mesh instance transform to match bullet" << std::endl;
                        }
                    }
                }

                GW::MATH::GVector::NormalizeF(fireDir, fireDir);

                float bulletSpeed = 20.0f;
                try {
                    auto& config = registry.ctx().get<UTIL::Config>();
                    bulletSpeed = (*config.gameConfig).at("Bullet").at("speed").as<float>();
                    // std::cout << "Bullet speed from config: " << bulletSpeed << std::endl;
                }
                catch (const std::exception&) {
                    // std::cout << "Using default bullet speed: " << bulletSpeed << std::endl;
                }

                if (registry.all_of<Velocity>(bulletEntity)) {
                    // std::cout << "WARNING: Bullet already has Velocity component, replacing..." << std::endl;
                    registry.replace<Velocity>(bulletEntity, fireDir, bulletSpeed);
                }
                else {
                    registry.emplace<Velocity>(bulletEntity, fireDir, bulletSpeed);
                }

                // Verify the velocity was added
                // if (registry.all_of<Velocity>(bulletEntity)) {
                //     const auto& vel = registry.get<Velocity>(bulletEntity);
                //     std::cout << "Bullet created with velocity: ["
                //         << vel.direction.x << ", "
                //         << vel.direction.y << ", "
                //         << vel.direction.z << "], speed: "
                //         << vel.speed << std::endl;
                // }
                // else {
                //     std::cout << "ERROR: Failed to add Velocity component to bullet!" << std::endl;
                // }

                float cooldownTime = 0.25f;
                try {
                    auto& config = registry.ctx().get<UTIL::Config>();
                    cooldownTime = (*config.gameConfig).at("Player").at("firerate").as<float>();
                }
                catch (const std::exception&) {
                    // Use default if not found
                }

                if (registry.all_of<Firing>(entity)) {
                    // std::cout << "WARNING: Player already has Firing component, replacing..." << std::endl;
                    registry.replace<Firing>(entity, cooldownTime);
                }
                else {
                    registry.emplace<Firing>(entity, cooldownTime);
                }

                // std::cout << "Bullet created with speed " << bulletSpeed << " and player cooldown " << cooldownTime << std::endl;
            }
        }
        // if (frameCounter % 120 == 0) {
        //     std::cout << "Player state - Position: ["
        //         << transform.matrix.row4.x << ", "
        //         << transform.matrix.row4.y << ", "
        //         << transform.matrix.row4.z << "] "
        //         << (registry.all_of<Firing>(entity) ?
        //             "Cooldown: " + std::to_string(registry.get<Firing>(entity).cooldown) :
        //             "Ready to fire")
        //         << std::endl;
        // }
    }

    // Use this MACRO to connect the EnTT Component Logic
    CONNECT_COMPONENT_LOGIC() {
        std::cout << "Registering Player component logic..." << std::endl;

        registry.on_update<Player>().connect<Update_Player>();

        std::cout << "Player component logic registered successfully!" << std::endl;
    }
}