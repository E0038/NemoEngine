#pragma once

#include "dx12/ShaderTable.h"

#include <filesystem>
#include <string>

namespace tinygltf
{
    struct Material;
    class Model;
}

//the header is based on the reference the implementation is different.

class Material
{
public:
    Material() = default;

    enum Type
    {
        BASIC = 0,
        METALLIC_ROUGHNESS
    };

    enum ALPHAMODE
    {
        ALPHA_MODE_OPAQUE = 0,
        ALPHA_MODE_BLEND = 2,
    };

    enum FLAGS
    {
        FLAG_HAS_BASECOLOUR_TEX        = 0x1,
        FLAG_HAS_METALLICROUGHNESS_TEX = 0x2,
        FLAG_HAS_NORMAL_TEX            = 0x4,
        FLAG_HAS_COMPRESSED_NORMAL     = 0x8,
        FLAG_HAS_OCCLUSION_TEX         = 0x10,
        FLAG_HAS_EMISSIVE_TEX          = 0x20,
    };

    enum TEXTURE_SLOTS
    {
        TEX_SLOT_BASE_COLOUR = 0,
        TEX_SLOT_METALLIC_ROUGHNESS = 1,
        TEX_SLOT_NORMAL = 2,
        TEX_SLOT_OCCLUSION = 3,
        TEX_SLOT_EMISSIVE = 4,
        TEX_SLOT_COUNT
    };

    struct MaterialData
    {
        Vector4     baseColor = Vector4::One;
        float       metallicFactor = 1.0f;
        float       roughnessFactor = 1.0f;
        float       normalScale = 1.0f;
        float       occlusionStrength = 1.0f;
        Vector3     emissiveFactor = Vector3::Zero;
        float       alphaCutoff = 0.5f;
        UINT        flags = 0;
        UINT        texCoords = 0;
        UINT        padding[2] = { 0, 0 };
    };

    struct TextureInfo
    {
        std::filesystem::path path;
        ComPtr<ID3D12Resource> texture;
    };

    bool load(const tinygltf::Model& model, const tinygltf::Material& material,
              const std::filesystem::path& basePath);
    void destroy();

    [[nodiscard]] Type getType() const { return type; }
    [[nodiscard]] ALPHAMODE getAlphaMode() const { return alphaMode; }
    [[nodiscard]] const std::string& getName() const { return name; }
    [[nodiscard]] const MaterialData& getData() const { return data; }
    [[nodiscard]] const ShaderTable& getShaderTable() const { return shaderTable; }
    [[nodiscard]] static UINT getNumTextureSlots() { return TEX_SLOT_COUNT; }

private:
    bool loadTexture(const tinygltf::Model& model, const std::filesystem::path& basePath, int index,
                     TextureInfo& output);

    TextureInfo textures[TEX_SLOT_COUNT];
    ShaderTable shaderTable;
    Type type = BASIC;
    ALPHAMODE alphaMode = ALPHA_MODE_OPAQUE;
    std::string name;
    MaterialData data;
};
