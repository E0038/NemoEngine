#pragma once
#include "Globals.h"
#include "Module.h"
#include "core/Scene.h"

#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

/**
 * Loads a single Scene at a time and renders it into an offscreen target that the
 * UI displays through ImGui::Image(). Switching scenes destroys the current scene
 * (and its GPU resources) and loads the requested one.
 */
class ModuleScenes : public Module
{
public:
    bool init() override;
    void update() override;
    void preRender() override;
    void render() override;
    bool cleanUp() override;

    /**
     * Registers a scene factory so it becomes selectable in the UI.
     */
    void registerScene(const std::string& name, std::function<std::unique_ptr<Scene>()> factory);

    /**
     * Queues a scene switch. The actual load/unload happens at the start of the
     * next preRender, outside of the ImGui UI building.
     */
    void requestLoadScene(const std::string& name);

    /**
     * Queues a resize of the active scene target. The resize is applied in
     * preRender, after the UI has reported the new content size.
     */
    void requestSceneSize(UINT width, UINT height);

    [[nodiscard]] const std::vector<std::string>& getAvailableSceneNames() const { return sceneNames; }
    [[nodiscard]] Scene* getActiveScene() const { return active.get(); }
    [[nodiscard]] const std::string& getActiveSceneName() const { return activeName; }

private:
    bool loadScene(const std::string& name);
    bool unloadScene();
    void processPendingLoad();
    void processPendingSize();

    std::unordered_map<std::string, std::function<std::unique_ptr<Scene>()>> factories;
    std::vector<std::string> sceneNames;
    std::unique_ptr<Scene> active;
    std::string activeName;
    std::string pendingSceneName;
    UINT pendingWidth = 0;
    UINT pendingHeight = 0;
};
