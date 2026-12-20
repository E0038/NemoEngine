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
        Vector3 lightDirection;
        bool normalizeLightDirection;

        Color lightColor;
        Color ambientLightColor;
        Color materialDiffuseColor;
        Color materialSpecularColor;
        float shininess;
    };

    bool init() override;
    void startUIComponents();
    [[nodiscard]] SceneOptions getSceneOptions() const { return sceneOptions; };
    // True while the Scene window is the focused ImGui window.
    [[nodiscard]] bool isSceneWindowFocused() const;

    // Animated indeterminate progress bar with a label, used for loading
    // feedback (scene loading, model loading, file picker).
    static void DrawLoadingIndicator(const char* label);

private:
    void SceneOptionsUI();

    SceneOptions sceneOptions;
};
