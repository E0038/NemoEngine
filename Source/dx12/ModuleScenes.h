#pragma once
#include "Globals.h"
#include "Module.h"
#include "SceneRenderTarget.h"

#include <map>
#include <string>
#include <vector>

/**
 * Registry of offscreen scenes. Exercises/rendering modules register a scene
 * with a name and render into it; the UI module lists the registered scenes and
 * displays them through ImGui::Image().
 */
class ModuleScenes : public Module
{
public:
    static constexpr uint32_t INVALID_SCENE_ID = 0;
    // Used to avoid recreating (and flushing) for every pixel, 16px was just a guess adjust if necessary
    static constexpr uint32_t RESIZE_THRESHOLD = 16;
    bool cleanUp() override;

    /**
     * Registers a new scene with an automatically assigned id.
     * @return the new scene id, or INVALID_SCENE_ID on failure
     */
    uint32_t registerScene(const std::string& name, UINT width, UINT height);

    /**
     * Registers a new scene with an explicit id.
     * @return the scene id, or INVALID_SCENE_ID if the id/name are already used
     */
    uint32_t registerScene(uint32_t id, const std::string& name, UINT width, UINT height);
    bool unregisterScene(uint32_t id);
    bool unregisterScene(const std::string& name);

    [[nodiscard]] SceneRenderTarget* getScene(uint32_t id);
    [[nodiscard]] const SceneRenderTarget* getScene(uint32_t id) const;
    [[nodiscard]] SceneRenderTarget* getScene(const std::string& name);
    [[nodiscard]] const SceneRenderTarget* getScene(const std::string& name) const;

    [[nodiscard]] uint32_t getSceneId(const std::string& name) const;
    [[nodiscard]] std::vector<std::string> getSceneNames() const;
    [[nodiscard]] std::vector<uint32_t> getSceneIds() const;
    [[nodiscard]] size_t getSceneCount() const { return scenes.size(); }


    /**
     * Recreates the scene target if its size differs from the request.
     * Waits for the GPU before releasing the old resources.
     */
    bool ensureSceneSize(uint32_t id, UINT width, UINT height);

private:
    struct Entry
    {
        std::string name;
        SceneRenderTarget target;
    };

    std::map<uint32_t, Entry> scenes;
    std::unordered_map<std::string, uint32_t> sceneNames;
    uint32_t nextSceneId = 1;
};
