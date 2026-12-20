#pragma once
#include "Globals.h"
#include "Module.h"

class ModuleUI : public Module
{
public:
    constexpr static unsigned SCENE_SHOW_GRID = 1 << 0;
    constexpr static unsigned SCENE_SHOW_AXIS = 1 << 1;
    constexpr static unsigned SCENE_SHOW_GIZMO = 1 << 2;
    constexpr static unsigned SCENE_MATERIAL_USE_TEXTURE = 1 << 3;

    struct SceneOptions
    {
        int flags;
        Vector3 translation;
        Vector3 rotation;
        Vector3 scale;
        Vector3 lightDirection;
        bool normalizeLightDirection;

        Color lightColor;
        Color ambientLightColor;
        Color materialDiffuseColor;
        Color materialSpecularColor;
        float shininess;
    };
    static void makeInputVector3(const char* label, Vector3& values);

    bool init() override;
    void startUIComponents();
    [[nodiscard]] SceneOptions getSceneOptions() const { return sceneOptions; };
    // World-space transform edited by the scene gizmo, recomposed with the
    // same ImGuizmo convention used by EditTransform (degrees, T * R * S).
    [[nodiscard]] Matrix getSceneTransform() const;

private:
    void SceneOptionsUI();

    SceneOptions sceneOptions;
};
