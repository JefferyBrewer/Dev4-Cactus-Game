//main.cpp
// main entry point for the application
// enables components to define their behaviors locally in an .hpp file
#include "CCL.h"
#include "UTIL/Utilities.h"
// include all components, tags, and systems used by this program
#include "DRAW/DrawComponents.h"
#include "GAME/GameComponents.h"
//#include "AUDIO/AudioComponents.h"
#include "APP/Window.hpp"

// Local routines for specific application behavior
void GraphicsBehavior(entt::registry& registry);
void GameplayBehavior(entt::registry& registry);
void MainLoopBehavior(entt::registry& registry);

// Architecture is based on components/entities pushing updates to other components/entities (via "patch" function)
int main()
{
    std::cout << "*** MAIN STARTING ***" << std::endl;
    entt::registry registry;

    CCL::InitializeComponentLogic(registry);

    unsigned int time = std::chrono::steady_clock::now().time_since_epoch().count();
    srand(time);

    registry.ctx().emplace<UTIL::Config>();

    GraphicsBehavior(registry);

    GameplayBehavior(registry);

    MainLoopBehavior(registry);

    // Clear all entities and components from the registry
    // Invoke on_destroy() for all components that have it
    registry.clear();

    return 0;
}

// Handle all graphics data loading and initialization
void GraphicsBehavior(entt::registry& registry)
{
    std::cout << "*** GRAPHICS BEHAVIOR STARTING ***" << std::endl;
    std::shared_ptr<const GameConfig> config = registry.ctx().get<UTIL::Config>().gameConfig;

    auto display = registry.create();

    // Create CPULevel first
    std::string levelJsonPath = (*config).at("Level1").at("levelFile").as<std::string>();
    std::string modelAssetFolder = (*config).at("Level1").at("modelPath").as<std::string>();
    registry.emplace<DRAW::CPULevel>(display,
        DRAW::CPULevel{ levelJsonPath, modelAssetFolder });

    // Create and initialize Window component
    int windowWidth = (*config).at("Window").at("width").as<int>();
    int windowHeight = (*config).at("Window").at("height").as<int>();
    int startX = (*config).at("Window").at("xstart").as<int>();
    int startY = (*config).at("Window").at("ystart").as<int>();
    registry.emplace<APP::Window>(display,
        APP::Window{ startX, startY, windowWidth, windowHeight, GW::SYSTEM::GWindowStyle::WINDOWEDBORDERED, "Jeffery Brewer- Week 4" });

    // Create the input
    auto& input = registry.ctx().emplace<UTIL::Input>();
    auto& window = registry.get<GW::SYSTEM::GWindow>(display);
    input.bufferedInput.Create(window);
    input.immediateInput.Create(window);
    input.gamePads.Create();
    auto& pressEvents = registry.ctx().emplace<GW::CORE::GEventCache>();
    pressEvents.Create(32);
    input.bufferedInput.Register(pressEvents);
    input.gamePads.Register(pressEvents);

    //// CREATE AUDIO SYSTEM - but don't play music yet
    //auto audioEntity = registry.create();
    //registry.emplace<AUDIO::AudioManager>(audioEntity);

    //// IMPORTANT: Trigger AudioManager construction immediately
    //registry.patch<AUDIO::AudioManager>(audioEntity);

    // Create a transient component to initialize the Renderer
    std::string vertShader = (*config).at("Shaders").at("vertex").as<std::string>();
    std::string pixelShader = (*config).at("Shaders").at("pixel").as<std::string>();
    registry.emplace<DRAW::VulkanRendererInitialization>(display,
        DRAW::VulkanRendererInitialization{
            vertShader, pixelShader,
            { {0.2f, 0.2f, 0.25f, 1} } , { 1.0f, 0u }, 75.f, 0.1f, 100.0f });
    registry.emplace<DRAW::VulkanRenderer>(display);

    registry.emplace<DRAW::GPULevel>(display);

    // Register for Vulkan clean up
    GW::CORE::GEventResponder shutdown;
    shutdown.Create([&](const GW::GEvent& e) {
        GW::GRAPHICS::GVulkanSurface::Events event;
        GW::GRAPHICS::GVulkanSurface::EVENT_DATA data;
        if (+e.Read(event, data) && event == GW::GRAPHICS::GVulkanSurface::Events::RELEASE_RESOURCES) {
            registry.clear<DRAW::VulkanRenderer>();
        }
        });
    registry.get<DRAW::VulkanRenderer>(display).vlkSurface.Register(shutdown);
    registry.emplace<GW::CORE::GEventResponder>(display, shutdown.Relinquish());

    // Create a camera and emplace it
    GW::MATH::GMATRIXF initialCamera;
    GW::MATH::GVECTORF translate = { 0.0f,  45.0f, -5.0f };
    GW::MATH::GVECTORF lookat = { 0.0f, 0.0f, 0.0f };
    GW::MATH::GVECTORF up = { 0.0f, 1.0f, 0.0f };
    GW::MATH::GMatrix::TranslateGlobalF(initialCamera, translate, initialCamera);
    GW::MATH::GMatrix::LookAtLHF(translate, lookat, up, initialCamera);
    // Inverse to turn it into a camera matrix, not a view matrix
    GW::MATH::GMatrix::InverseF(initialCamera, initialCamera);
    registry.emplace<DRAW::Camera>(display,
        DRAW::Camera{ initialCamera });

}


// Handle gameplay entity and component creation
void GameplayBehavior(entt::registry& registry)
{
    std::cout << "*** LOADING GAME CONFIG ***" << std::endl;
    std::shared_ptr<const GameConfig> config = registry.ctx().get<UTIL::Config>().gameConfig;

    // Debug available models in ModelManager
    if (registry.ctx().contains<DRAW::ModelManager>()) {
        auto& modelManager = registry.ctx().get<DRAW::ModelManager>();
        // std::cout << "Available models in ModelManager:" << std::endl;
        // for (const auto& [name, collection] : modelManager.modelCollections) {
        //     std::cout << "- " << name << " (" << collection.meshEntities.size() << " meshes)" << std::endl;
        // }
    }
    else {
        std::cerr << "ERROR: ModelManager not found in registry context!" << std::endl;
        return;
    }

    // Create the Player entity
    auto playerEntity = registry.create();

    registry.emplace_or_replace<GAME::Player>(playerEntity);
    registry.emplace_or_replace<GAME::Collidable>(playerEntity);

    // std::cout << "Created Player entity: " << static_cast<uint32_t>(playerEntity) << std::endl;

    // Add Health component to player using config value
    int playerHealth = 3; // Default value
    try {
        playerHealth = (*config).at("Player").at("hitpoints").as<int>();
        // std::cout << "Player health from config: " << playerHealth << std::endl;
    }
    catch (const std::exception&) {
        // std::cout << "Player health not found in config, using default: " << playerHealth << std::endl;
    }

    if (registry.all_of<GAME::Health>(playerEntity)) {
        // std::cout << "WARNING: Player already has Health component, replacing..." << std::endl;
        registry.replace<GAME::Health>(playerEntity, playerHealth);
    }
    else {
        registry.emplace<GAME::Health>(playerEntity, playerHealth);
    }
    // std::cout << "Added Health component to player with " << playerHealth << " health points" << std::endl;

    std::string playerModelName = "Turtle";
    try {
        playerModelName = (*config).at("Player").at("model").as<std::string>();
        // std::cout << "Player model from config: " << playerModelName << std::endl;
    }
    catch (const std::exception& e) {
        // std::cout << "Using default player model. Error: " << e.what() << std::endl;
    }

    // std::cout << "Creating player with model: " << playerModelName << std::endl;
    GAME::CreateEntityWithModel(registry, playerModelName, playerEntity);

    // Create the Enemy entity with Health and Shatters
    auto enemyEntity = registry.create();

    registry.emplace_or_replace<GAME::Enemy>(enemyEntity);
    registry.emplace_or_replace<GAME::Collidable>(enemyEntity);

    // std::cout << "Created Enemy entity: " << static_cast<uint32_t>(enemyEntity) << std::endl;

    // Create Health component using "hitpoints" from Enemy1 section
    int enemyHealth = 4;
    try {
        enemyHealth = (*config).at("Enemy1").at("hitpoints").as<int>();
        // std::cout << "Enemy health from config: " << enemyHealth << std::endl;
    }
    catch (const std::exception&) {
        // std::cout << "Enemy health not found in config, using default: " << enemyHealth << std::endl;
    }

    if (registry.all_of<GAME::Health>(enemyEntity)) {
        // std::cout << "WARNING: Enemy already has Health component, replacing..." << std::endl;
        registry.replace<GAME::Health>(enemyEntity, enemyHealth);
    }
    else {
        registry.emplace<GAME::Health>(enemyEntity, enemyHealth);
    }
    // std::cout << "Added Health component to enemy with " << enemyHealth << " health points" << std::endl;

    // Add Shatters component using config values
    int initialShatterCount = 4;
    int shatterAmount = 2;
    float shatterScale = 0.7f;

    try {
        initialShatterCount = (*config).at("Enemy1").at("initialShatterCount").as<int>();
        shatterAmount = (*config).at("Enemy1").at("shatterAmount").as<int>();
        shatterScale = (*config).at("Enemy1").at("shatterScale").as<float>();
        // std::cout << "Shatters config - Count: " << initialShatterCount
        //     << ", Amount: " << shatterAmount
        //     << ", Scale: " << shatterScale << std::endl;
    }
    catch (const std::exception&) {
        // std::cout << "Shatters config not found, using defaults" << std::endl;
    }

    if (registry.all_of<GAME::Shatters>(enemyEntity)) {
        // std::cout << "WARNING: Enemy already has Shatters component, replacing..." << std::endl;
        registry.replace<GAME::Shatters>(enemyEntity, initialShatterCount, shatterAmount, shatterScale);
    }
    else {
        registry.emplace<GAME::Shatters>(enemyEntity, initialShatterCount, shatterAmount, shatterScale);
    }
    // std::cout << "Added Shatters component - will shatter " << initialShatterCount
    //     << " times into " << shatterAmount << " pieces at " << shatterScale << "x scale" << std::endl;

    std::string enemyModelName = "Cactus";
    float enemySpeed = 8.0f;
    try {
        enemyModelName = (*config).at("Enemy1").at("model").as<std::string>();
        enemySpeed = (*config).at("Enemy1").at("speed").as<float>();
        // std::cout << "Enemy config - Model: " << enemyModelName << ", Speed: " << enemySpeed << std::endl;
    }
    catch (const std::exception&) {
        // std::cout << "Using default enemy settings" << std::endl;
    }

    // std::cout << "Creating enemy with model: " << enemyModelName << std::endl;
    GAME::CreateEntityWithModel(registry, enemyModelName, enemyEntity);

    // Add velocity component to enemy 
    GW::MATH::GVECTORF enemyDirection = GAME::GetRandomDiagonalDirection();

    if (registry.all_of<GAME::Velocity>(enemyEntity)) {
        // std::cout << "WARNING: Enemy already has Velocity component, replacing..." << std::endl;
        registry.replace<GAME::Velocity>(enemyEntity, enemyDirection, enemySpeed);
    }
    else {
        registry.emplace<GAME::Velocity>(enemyEntity, enemyDirection, enemySpeed);
    }

    // Verify enemy entity setup
    // std::cout << "*** CHECKING ENEMY ENTITY SETUP ***" << std::endl;
    // std::cout << "Enemy entity ID: " << static_cast<uint32_t>(enemyEntity) << std::endl;
    // std::cout << "Has Enemy tag: " << registry.all_of<GAME::Enemy>(enemyEntity) << std::endl;
    // std::cout << "Has Collidable tag: " << registry.all_of<GAME::Collidable>(enemyEntity) << std::endl;
    // std::cout << "Has Transform: " << registry.all_of<GAME::Transform>(enemyEntity) << std::endl;
    // std::cout << "Has Velocity: " << registry.all_of<GAME::Velocity>(enemyEntity) << std::endl;
    // std::cout << "Has MeshCollection: " << registry.all_of<DRAW::MeshCollection>(enemyEntity) << std::endl;
    // std::cout << "Has Health: " << registry.all_of<GAME::Health>(enemyEntity) << std::endl;
    // std::cout << "Has Shatters: " << registry.all_of<GAME::Shatters>(enemyEntity) << std::endl;

    // if (registry.all_of<GAME::Health>(enemyEntity)) {
    //     auto& health = registry.get<GAME::Health>(enemyEntity);
    //     std::cout << "Enemy health: " << health.currentHealth << "/" << health.maxHealth << std::endl;
    // }

    // if (registry.all_of<GAME::Shatters>(enemyEntity)) {
    //     auto& shatters = registry.get<GAME::Shatters>(enemyEntity);
    //     std::cout << "Enemy shatters: " << shatters.remainingShatterCount
    //         << " remaining, creates " << shatters.shatterAmount
    //         << " pieces at " << shatters.shatterScale << "x scale" << std::endl;
    // }

    // if (registry.all_of<GAME::Transform>(enemyEntity)) {
    //     auto& transform = registry.get<GAME::Transform>(enemyEntity);
    //     std::cout << "Enemy initial position: ["
    //         << transform.matrix.row4.x << ", "
    //         << transform.matrix.row4.y << ", "
    //         << transform.matrix.row4.z << "]" << std::endl;
    // }

    // if (registry.all_of<GAME::Velocity>(enemyEntity)) {
    //     auto& velocity = registry.get<GAME::Velocity>(enemyEntity);
    //     std::cout << "Enemy velocity details: direction ["
    //         << velocity.direction.x << ", "
    //         << velocity.direction.y << ", "
    //         << velocity.direction.z << "], speed: "
    //         << velocity.speed << std::endl;
    // }

    // std::cout << "Created Player and Enemy entities with proper component checking" << std::endl;

    // Get counts of different entity types for debugging
    // size_t playerCount = registry.view<GAME::Player>().size();
    // size_t enemyCount = registry.view<GAME::Enemy>().size();
    // size_t collidableCount = registry.view<GAME::Collidable>().size();
    // size_t obstacleCount = registry.view<GAME::Obstacle>().size();

    // std::cout << "Created " << playerCount << " player entities" << std::endl;
    // std::cout << "Created " << enemyCount << " enemy entities" << std::endl;
    // std::cout << "Total collidable entities: " << collidableCount << std::endl;
    // std::cout << "Total obstacle entities: " << obstacleCount << std::endl;

    // Create a GameManager entity to handle gameplay systems
    auto gameManagerEntity = registry.create();
    registry.emplace_or_replace<GAME::GameManager>(gameManagerEntity);
    // std::cout << "Created GameManager entity" << std::endl;
}

// Handle the main loop for updating windows and input
// Handle the main loop for updating windows and input
void MainLoopBehavior(entt::registry& registry)
{
    int closedCount;
    auto winView = registry.view<APP::Window>();
    auto gameManagerView = registry.view<GAME::GameManager>();
    auto playerView = registry.view<GAME::Player>();
    auto& deltaTime = registry.ctx().emplace<UTIL::DeltaTime>().dtSec;

    // auto audioView = registry.view<AUDIO::AudioManager>();

    int frameCount = 0;
    int windowCount = winView.size();

    // Flag to track if we've started music
    // static bool musicStarted = false;

    // Run the main game loop
    do {
        frameCount++;

        // Start background music on first frame
       /* if (!musicStarted) {
            AUDIO::PlaySound(registry, AUDIO::SoundNames::BACKGROUND_MUSIC, 0.7f, true);
            musicStarted = true;
        }*/

        // Set the delta time
        static auto start = std::chrono::steady_clock::now();
        double elapsed = std::chrono::duration<double>(
            std::chrono::steady_clock::now() - start).count();
        start = std::chrono::steady_clock::now();
        // Cap delta time to min 30 fps
        if (elapsed > 1.0 / 30.0)
        {
            elapsed = 1.0 / 30.0;
        }
        deltaTime = elapsed;

        // Check window status before updating
        closedCount = 0;
        for (auto entity : winView) {
            if (registry.any_of<APP::WindowClosed>(entity)) {
                ++closedCount;
            }
        }

        // Only proceed with updates if there are open windows
        if (windowCount != closedCount) {

            // Update Player entities first (this creates bullets when firing)
            for (auto entity : playerView) {
                registry.patch<GAME::Player>(entity);
            }

            // Update GameManager second (this processes bullets that were just created)
            for (auto entity : gameManagerView) {
                registry.patch<GAME::GameManager>(entity);
            }

            // Update Windows last (render everything)
            for (auto entity : winView) {
                if (!registry.any_of<APP::WindowClosed>(entity)) {
                    registry.patch<APP::Window>(entity);
                }
            }

        
        }

    } while (windowCount != closedCount);
}