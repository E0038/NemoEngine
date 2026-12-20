#pragma once
#include "Globals.h"
#include "Module.h"
#include "core/Scene.h"

#include <functional>
#include <future>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

/**
 * Loads a single Scene at a time and renders it into an offscreen target that the
 * UI displays through ImGui::Image(). Switching scenes initializes the new scene
 * on a background thread: the current scene keeps rendering (with a loading
 * message from the UI) until the new one is ready and is then destroyed.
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
     * Starts loading a scene on a background thread. The current scene keeps
     * rendering until the new one is ready; isLoading() reports the load for
     * UI feedback. Requests made while a load is running are queued (last one
     * wins).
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

    // True while a scene is being initialized on the loading thread.
    [[nodiscard]] bool isLoading() const { return loading; }
    [[nodiscard]] const std::string& getLoadingSceneName() const { return loadingName; }

private:
    bool loadScene(const std::string& name); // synchronous, used for the initial scene
    bool unloadScene();
    void startAsyncLoad(const std::string& name);
    void processFinishedLoad();
    void processPendingSize();

    std::unordered_map<std::string, std::function<std::unique_ptr<Scene>()>> factories;
    std::vector<std::string> sceneNames;
    std::unique_ptr<Scene> active;
    std::string activeName;
    std::string pendingSceneName; // queued request while a load is running
    std::future<std::unique_ptr<Scene>> loadFuture;
    std::string loadingName;
    bool loading = false;
    UINT pendingWidth = 0;
    UINT pendingHeight = 0;
};
