#include "Globals.h"
#include "ModuleScenes.h"

#include <ranges>

#include "Application.h"
#include "dx12/ModuleD3D12.h"

bool ModuleScenes::cleanUp()
{
    // Make sure the GPU is done with every registered target before releasing them.
    if (app && app->getDX12Module())
        app->getDX12Module()->flush();

    scenes.clear();
    return true;
}

uint32_t ModuleScenes::registerScene(const std::string& name, UINT width, UINT height)
{
    return registerScene(nextSceneId, name, width, height);
}

uint32_t ModuleScenes::registerScene(uint32_t id, const std::string& name, UINT width, UINT height)
{
    if (id == INVALID_SCENE_ID || name.empty())
        return INVALID_SCENE_ID;
    if (scenes.contains(id) || getSceneId(name) != INVALID_SCENE_ID)
        return INVALID_SCENE_ID;

    ModuleD3D12* d3d12 = app->getDX12Module();
    if (!d3d12 || !d3d12->getImGUI())
        return INVALID_SCENE_ID;

    Entry& entry = scenes[id];
    entry.name = name;
    sceneNames[name] = id;

    if (!entry.target.create(d3d12->getDevice(), d3d12->getImGUI(), width, height))
    {
        scenes.erase(id);
        sceneNames.erase(name);
        return INVALID_SCENE_ID;
    }

    if (id >= nextSceneId)
        nextSceneId = id + 1;

    return id;
}

bool ModuleScenes::unregisterScene(uint32_t id)
{
    const auto it = scenes.find(id);
    if (it == scenes.end())
        return false;

    // Make sure the GPU is done with the target before it is released.
    if (app->getDX12Module())
        app->getDX12Module()->flush();

    sceneNames.erase(it->second.name);
    scenes.erase(it);
    return true;
}

bool ModuleScenes::unregisterScene(const std::string& name)
{
    const uint32_t id = getSceneId(name);
    return id != INVALID_SCENE_ID && unregisterScene(id);
}

SceneRenderTarget* ModuleScenes::getScene(uint32_t id)
{
    auto it = scenes.find(id);
    return it != scenes.end() ? &it->second.target : nullptr;
}


const SceneRenderTarget* ModuleScenes::getScene(uint32_t id) const
{
    auto it = scenes.find(id);
    return it != scenes.end() ? &it->second.target : nullptr;
}

SceneRenderTarget* ModuleScenes::getScene(const std::string& name)
{
    return getScene(getSceneId(name));
}


const SceneRenderTarget* ModuleScenes::getScene(const std::string& name) const
{
    return getScene(getSceneId(name));
}

uint32_t ModuleScenes::getSceneId(const std::string& name) const
{
    for (const auto& [id, entry] : scenes)
    {
        if (entry.name == name)
            return id;
    }
    return INVALID_SCENE_ID;
}

std::vector<std::string> ModuleScenes::getSceneNames() const
{
    std::vector<std::string> names;
    names.reserve(sceneNames.size());
    for (const auto& entry : sceneNames | std::views::keys)
        names.push_back(entry);
    return names;
}

std::vector<uint32_t> ModuleScenes::getSceneIds() const
{
    std::vector<uint32_t> ids;
    ids.reserve(scenes.size());
    for (const auto& [id, entry] : scenes)
        ids.push_back(id);
    return ids;
}

bool ModuleScenes::ensureSceneSize(uint32_t id, UINT width, UINT height)
{
    SceneRenderTarget* target = getScene(id);
    if (!target || width == 0 || height == 0)
        return false;

    if (target->isValid() && target->getWidth() == width && target->getHeight() == height)
        return true;


    if (target->isValid() &&
        std::abs(static_cast<int>(target->getWidth()) - static_cast<int>(width)) < RESIZE_THRESHOLD &&
        std::abs(static_cast<int>(target->getHeight()) - static_cast<int>(height)) < RESIZE_THRESHOLD)
        return true;

    ModuleD3D12* d3d12 = app->getDX12Module();
    if (!d3d12)
        return false;

    d3d12->flush();
    return target->create(d3d12->getDevice(), d3d12->getImGUI(), width, height);
}
