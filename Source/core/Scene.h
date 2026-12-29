#pragma once
#include "Globals.h"
#include <vector>

#include "GameObject.h"
#include "Light.h"
#include "Model.h"
#include "dx12/RenderTarget.h"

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
     * Return all lights in the scene in no particular order
     * @return vector of Light*
     */
    [[nodiscard]] virtual const std::vector<Light*>* getLights() const =0;
    [[nodiscard]] virtual Light* getGlobalLight() const { return nullptr;};

    /**
     * Return all models in the scene in no particular order
     * @return vector of Model*
     */
    [[nodiscard]] virtual  const std::vector<Model*>* getModels() const =0;

    /**
     * The offscreen target owned by this scene and displayed by the UI.
     */
    [[nodiscard]] RenderTarget* getRenderTarget() { return &renderTarget; }

    /**
     * Selects a model of this scene (nullptr clears the selection). Models
     * that do not belong to this scene are rejected.
     */
    void setSelectedModel(Model* model);
    [[nodiscard]] Model* getModelSelected() const { return selectedModel; }

    /**
     * Selection applied when the scene becomes active. Scene switches reset
     * the selection to this default (nullptr by default).
     */
    [[nodiscard]] virtual Model* getDefaultSelectedModel() const { return nullptr; }

    /**
     * Returns the model under the given viewport UV (0..1, y down), using a
     * ray against each mesh instance's oriented bounding box. The nearest
     * hit wins. Returns nullptr when nothing is hit.
     */
    [[nodiscard]] Model* pickModel(const Vector2& uv, const Matrix& view, const Matrix& proj) const;

    /**
     * World-space corners of the model's oriented bounding box, in the corner
     * order expected by dd::box() (+Y face first, then -Y face).
     */
    bool getModelBoxCorners(const Model* model, Vector3 corners[8]) const;
    bool getSelectedModelBoxCorners(Vector3 corners[8]) const;

    /**
     * Recreates the scene target if its size differs from the request.
     * The old resources are released through ModuleResources' deferred queue,
     * so this does not stall the GPU.
     */
    virtual bool ensureSize(uint32_t width, uint32_t height);

protected:
    void drawDebugSelectionBox() const;
    RenderTarget renderTarget;

private:
    Model* selectedModel = nullptr;
};
