#pragma once
#include "Globals.h"
#include <vector>

#include "GameObject.h"
#include "Light.h"
#include "../dx12/RenderTarget.h"

class Model;

//Base class for Scenes future exercises will be using implementing this class instead of the current Module way
class Scene
{
public:
    virtual ~Scene() = default;

    virtual bool init() = 0;
    virtual void update(){};
    virtual void render(ID3D12GraphicsCommandList* commandList) = 0;
    virtual bool destroy() { return true; };

    /**
     * Draws scene specific extra ImGui components.
     * This function is optional and can be left empty.
     *
     * I added mostly for compatibility with old Module way,
     * so each Scene can have its own custom UI components.
     */
    virtual void drawUI() {}

    /**
     * Return all game objects in the scene in no particular order
     * @return vector of GameObject*
     */
    [[nodiscard]] virtual std::vector<GameObject*> getGameObjects() const =0;
    /**
     * Return all lights in the scene in no particular order
     * @return vector of Light*
     */
    [[nodiscard]] virtual std::vector<Light*> getLights() const =0;
    [[nodiscard]] virtual Light* getGlobalLight() const { return nullptr;};

    /**
     * Return all models in the scene in no particular order
     * @return vector of Model*
     */
    [[nodiscard]] virtual std::vector<Model*> getModels() const =0;

    /**
     * The offscreen target owned by this scene and displayed by the UI.
     */
    [[nodiscard]] RenderTarget* getRenderTarget() { return &renderTarget; }
    //todo implment selection logic
    [[nodiscard]] virtual GameObject* getObjectSelected() const { return nullptr; };
    /**
     * Recreates the scene target if its size differs from the request.
     * The old resources are released through ModuleResources' deferred queue,
     * so this does not stall the GPU.
     */
    virtual bool ensureSize(uint32_t width, uint32_t height);

protected:
    RenderTarget renderTarget;
};
