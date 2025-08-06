//GameComponents.h
#ifndef GAME_COMPONENTS_H_
#define GAME_COMPONENTS_H_
#include "../DRAW/DrawComponents.h" 
#include <random>

namespace GAME
{
    ///*** Tags ***///
    struct Player {};
    struct Enemy {};
    struct Bullet {};
    struct Collidable {};
    struct Obstacle {};
    struct ToDestroy {};
    struct GameOver {};

    ///*** Components ***///
    struct Transform
    {
        GW::MATH::GMATRIXF matrix;
    };

    struct GameManager
    {
        // Handle game systems in the update function
    };

    struct Velocity
    {
        GW::MATH::GVECTORF direction;
        float speed;

        Velocity(const GW::MATH::GVECTORF& dir, float spd) : direction(dir), speed(spd) {}
    };

    struct Health
    {
        int currentHealth;
        int maxHealth;

        Health(int health) : currentHealth(health), maxHealth(health) {}

        void TakeDamage(int damage) {
            currentHealth -= damage;
            if (currentHealth < 0) {
                currentHealth = 0;
            }
        }

        bool IsAlive() const {
            return currentHealth > 0;
        }

        float GetHealthPercentage() const {
            if (maxHealth <= 0) return 0.0f;
            return static_cast<float>(currentHealth) / static_cast<float>(maxHealth);
        }
    };

    // New component for player invulnerability period
    struct Invulnerable
    {
        float cooldown;

        Invulnerable(float cd) : cooldown(cd) {}
    };

    struct Shatters
    {
        int remainingShatterCount;
        int shatterAmount;
        float shatterScale;

        Shatters(int shatterCount, int amount, float scale)
            : remainingShatterCount(shatterCount), shatterAmount(amount), shatterScale(scale) {
        }

        bool CanShatter() const {
            return remainingShatterCount > 0;
        }

        void UseShatter() {
            if (remainingShatterCount > 0) {
                remainingShatterCount--;
            }
        }
    };

    struct GameOverMessage
    {
        std::string message;
        bool isWin;

        GameOverMessage(const std::string& msg, bool win) : message(msg), isWin(win) {}
    };

    struct PlayAgain
    {
        bool shouldRestart;

        PlayAgain(bool restart = false) : shouldRestart(restart) {}
    };

    struct ScreenFlash
    {
        float duration;
        float maxDuration;
        float red, green, blue, alpha;

        ScreenFlash(float dur, float r = 1.0f, float g = 0.0f, float b = 0.0f, float a = 0.5f)
            : duration(dur), maxDuration(dur), red(r), green(g), blue(b), alpha(a) {
        }

        // Get current alpha based on remaining duration (fade out effect)
        float GetCurrentAlpha() const {
            if (maxDuration <= 0.0f) return 0.0f;
            return alpha * (duration / maxDuration);
        }

        bool IsFinished() const {
            return duration <= 0.0f;
        }

        void Update(float deltaTime) {
            duration -= deltaTime;
            if (duration < 0.0f) duration = 0.0f;
        }
    };

    // Generate a random diagonal direction for enemy movement
    inline GW::MATH::GVECTORF GetRandomDiagonalDirection()
    {
        static std::mt19937 rng(std::random_device{}());

        std::uniform_real_distribution<float> dist(-1.0f, 1.0f);

        GW::MATH::GVECTORF result = { 0.0f, 0.0f, 0.0f, 0.0f };

        // Ensure non-zero x component (at least 0.3 in magnitude)
        do {
            result.x = dist(rng);
        } while (std::abs(result.x) < 0.3f);

        // Ensure non-zero z component (at least 0.3 in magnitude)
        do {
            result.z = dist(rng);
        } while (std::abs(result.z) < 0.3f);

        result.y = 0.0f;

        GW::MATH::GVector::NormalizeF(result, result);

        // std::cout << "Generated random direction: ["
        //     << result.x << ", "
        //     << result.y << ", "
        //     << result.z << "]" << std::endl;

        return result;
    }

    // Helper function to trigger Game Over state with message
    inline void TriggerGameOver(entt::registry& registry, const std::string& message = "", bool isWin = false) {
        auto gameManagerView = registry.view<GameManager>();
        for (auto entity : gameManagerView) {
            if (!registry.all_of<GameOver>(entity)) {
                registry.emplace<GameOver>(entity);

                // Add the message if provided
                if (!message.empty()) {
                    registry.emplace<GameOverMessage>(entity, message, isWin);
                }

                std::cout << "*** GAME OVER TRIGGERED! ***" << std::endl;
            }
        }
    }

    // Overload for backwards compatibility
    inline void TriggerGameOver(entt::registry& registry) {
        TriggerGameOver(registry, "", false);
    }

    // Helper function to check if game is over
    inline bool IsGameOver(entt::registry& registry) {
        auto gameManagerView = registry.view<GameManager, GameOver>();
        return gameManagerView.begin() != gameManagerView.end();
    }

    void Update_Player(entt::registry& registry, entt::entity entity);
    void UpdateVelocities(entt::registry& registry);
    void Update_GameManager(entt::registry& registry, entt::entity entity);
    void HandleEnemyDestruction(entt::registry& registry);
    void CheckPlayerDeath(entt::registry& registry);
    void CheckEnemyVictory(entt::registry& registry);
    void DisplayGameOverMessage(entt::registry& registry);
    void RestartGame(entt::registry& registry);
    void UpdateScreenFlash(entt::registry& registry);
    void TriggerDamageFlash(entt::registry& registry);


    inline void UpdatePlayerEntity(entt::registry& registry, entt::entity entity) {
        Update_Player(registry, entity);
    }

    // Create a game entity with meshes from the ModelManager
    inline void CreateEntityWithModel(
        entt::registry& registry,
        const std::string& modelName,
        entt::entity entityId)
    {
        if (!registry.ctx().contains<DRAW::ModelManager>()) {
            std::cout << "ERROR: ModelManager not found in registry context!" << std::endl;
            return;
        }
        auto& modelManager = registry.ctx().get<DRAW::ModelManager>();

        auto it = modelManager.modelCollections.find(modelName);
        if (it == modelManager.modelCollections.end()) {
            std::cout << "ERROR: Model '" << modelName << "' not found in ModelManager!" << std::endl;
            return;
        }

        // Create or replace MeshCollection for this entity
        DRAW::MeshCollection* collection = nullptr;
        if (registry.all_of<DRAW::MeshCollection>(entityId)) {
            // std::cout << "WARNING: Entity already has MeshCollection, replacing..." << std::endl;
            collection = &registry.replace<DRAW::MeshCollection>(entityId);
        }
        else {
            collection = &registry.emplace<DRAW::MeshCollection>(entityId);
        }

        // Copy the collision interface and collider OBB data
        collection->collision = it->second.collision;
        collection->collider = it->second.collider;

        // std::cout << "Copied collision interface from " << modelName << " to entity "
        //     << static_cast<uint32_t>(entityId) << std::endl;

        // std::cout << "Copied collider extents: ["
        //     << collection->collider.extent.x << ", "
        //     << collection->collider.extent.y << ", "
        //     << collection->collider.extent.z << "]" << std::endl;

        collection->meshEntities.clear();

        // Create new entities for each mesh in the source collection
        for (auto sourceMeshEntity : it->second.meshEntities) {
            auto newMeshEntity = registry.create();

            const auto& sourceGeo = registry.get<DRAW::GeometryData>(sourceMeshEntity);
            const auto& sourceInstance = registry.get<DRAW::GPUInstance>(sourceMeshEntity);
            registry.emplace<DRAW::GeometryData>(newMeshEntity, sourceGeo);
            registry.emplace<DRAW::GPUInstance>(newMeshEntity, sourceInstance);

            collection->meshEntities.push_back(newMeshEntity);
        }

        // Set the entity's transform to the first mesh's transform if meshes exist
        if (!collection->meshEntities.empty()) {
            auto firstMeshEntity = collection->meshEntities[0];
            const auto& instance = registry.get<DRAW::GPUInstance>(firstMeshEntity);

            if (registry.all_of<Transform>(entityId)) {
                auto& existingTransform = registry.get<Transform>(entityId);
                existingTransform.matrix = instance.transform;
                // std::cout << "Updated existing Transform component" << std::endl;
            }
            else {
                auto& transform = registry.emplace<Transform>(entityId);
                transform.matrix = instance.transform;
                // std::cout << "Created new Transform component" << std::endl;
            }
        }
    }
}// namespace GAME
#endif // !GAME_COMPONENTS_H_