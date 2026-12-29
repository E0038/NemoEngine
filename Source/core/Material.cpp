#include "Globals.h"

#include "Material.h"

#include "Application.h"
#include "dx12/ModuleResources.h"
#include "dx12/ModuleShaderDescriptors.h"
#include "gltf_utils.h"


void Material::destroy()
{
    shaderTable.reset();

    for (TextureInfo& texture : textures)
    {
        texture.texture.Reset();
        texture.path.clear();
    }
}

bool Material::load(const tinygltf::Model& model, const tinygltf::Material& material,
                    const std::filesystem::path& basePath)
{
    destroy();
    data = MaterialData{};
    alphaMode = ALPHA_MODE_OPAQUE;

    name = material.name;
    type = METALLIC_ROUGHNESS;

    const auto& baseColorFactor = material.pbrMetallicRoughness.baseColorFactor;
    data.baseColor = baseColorFactor.size() >= 4
                         ? Vector4(pow(static_cast<float>(baseColorFactor[0]), 2.2f),
                                   pow(static_cast<float>(baseColorFactor[1]), 2.2f),
                                   pow(static_cast<float>(baseColorFactor[2]), 2.2f),
                                   static_cast<float>(baseColorFactor[3]))
                         : Vector4::One;

    data.metallicFactor = static_cast<float>(material.pbrMetallicRoughness.metallicFactor);
    data.roughnessFactor = static_cast<float>(material.pbrMetallicRoughness.roughnessFactor);
    data.emissiveFactor = material.emissiveFactor.size() >= 3
                              ? Vector3(static_cast<float>(material.emissiveFactor[0]),
                                        static_cast<float>(material.emissiveFactor[1]),
                                        static_cast<float>(material.emissiveFactor[2]))
                              : Vector3::Zero;
    data.normalScale = static_cast<float>(material.normalTexture.scale);
    data.occlusionStrength = static_cast<float>(material.occlusionTexture.strength);

    shaderTable = app->getShaderDescriptors()->allocTable();
    if (!shaderTable)
        return false;

    const auto loadTextureSlot = [&](const auto& textureInfo, UINT slot, UINT flag)
    {
        TextureInfo& output = textures[slot];
        if (textureInfo.index >= 0 && loadTexture(model, basePath, textureInfo.index, output))
        {
            data.flags |= flag;

            _ASSERTE(textureInfo.texCoord <= 1);
            if (textureInfo.texCoord == 1)
                data.texCoords |= flag;

            shaderTable.createTextureShaderResourceView(output.texture.Get(), slot);
        }else
        {
            shaderTable.createNullTexture2D_SRV(slot);
        }
    };

    loadTextureSlot(material.pbrMetallicRoughness.baseColorTexture, TEX_SLOT_BASE_COLOUR,
                    FLAG_HAS_BASECOLOUR_TEX);
    loadTextureSlot(material.pbrMetallicRoughness.metallicRoughnessTexture, TEX_SLOT_METALLIC_ROUGHNESS,
                    FLAG_HAS_METALLICROUGHNESS_TEX);
    loadTextureSlot(material.normalTexture, TEX_SLOT_NORMAL, FLAG_HAS_NORMAL_TEX);
    loadTextureSlot(material.occlusionTexture, TEX_SLOT_OCCLUSION, FLAG_HAS_OCCLUSION_TEX);
    loadTextureSlot(material.emissiveTexture, TEX_SLOT_EMISSIVE, FLAG_HAS_EMISSIVE_TEX);

    if (data.flags & FLAG_HAS_NORMAL_TEX)
    {
        const DXGI_FORMAT format = textures[TEX_SLOT_NORMAL].texture->GetDesc().Format;
        if (format == DXGI_FORMAT_BC5_TYPELESS || format == DXGI_FORMAT_BC5_UNORM || format == DXGI_FORMAT_BC5_SNORM)
            data.flags |= FLAG_HAS_COMPRESSED_NORMAL;
    }

    alphaMode = material.alphaMode == "BLEND" ? ALPHA_MODE_BLEND : ALPHA_MODE_OPAQUE;
    if (material.alphaMode == "MASK")
        data.alphaCutoff = static_cast<float>(material.alphaCutoff);

    return true;
}

bool Material::loadTexture(const tinygltf::Model& model, const std::filesystem::path& basePath, int index,
                           TextureInfo& output)
{
    if (index < 0 || static_cast<size_t>(index) >= model.textures.size())
        return false;

    const tinygltf::Texture& texture = model.textures[index];
    if (texture.source < 0 || static_cast<size_t>(texture.source) >= model.images.size())
        return false;

    const tinygltf::Image& image = model.images[texture.source];

    // Images embedded in a buffer view need stb_image, which is disabled in
    // this build. Only external files are supported.
    if (!image.mimeType.empty() || image.uri.empty())
        return false;

    output.path = basePath / image.uri;
    output.texture = app->getResources()->loadTexture(output.path);

    return output.texture != nullptr;
}
