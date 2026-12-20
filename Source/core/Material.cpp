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
    data.flags = 0;
    data.texCoords = 0;

    // Descriptors
    shaderTable = app->getShaderDescriptors()->allocTable();

    // Base Color Texture
    if (material.pbrMetallicRoughness.baseColorTexture.index >= 0 &&
        loadTexture(model, basePath, material.pbrMetallicRoughness.baseColorTexture.index,
                    textures[TEX_SLOT_BASE_COLOUR]))
    {
        data.flags |= FLAG_HAS_BASECOLOUR_TEX;

        _ASSERTE(material.pbrMetallicRoughness.baseColorTexture.texCoord <= 1);
        if (material.pbrMetallicRoughness.baseColorTexture.texCoord == 1)
            data.texCoords |= FLAG_HAS_BASECOLOUR_TEX;

        shaderTable.createTextureShaderResourceView(textures[TEX_SLOT_BASE_COLOUR].texture.Get(),
                                                    TEX_SLOT_BASE_COLOUR);
    }
    else
    {
        shaderTable.createNullTexture2D_SRV(TEX_SLOT_BASE_COLOUR);
    }

    // Metallic Roughness Texture
    if (material.pbrMetallicRoughness.metallicRoughnessTexture.index >= 0 &&
        loadTexture(model, basePath, material.pbrMetallicRoughness.metallicRoughnessTexture.index,
                    textures[TEX_SLOT_METALLIC_ROUGHNESS]))
    {
        data.flags |= FLAG_HAS_METALLICROUGHNESS_TEX;

        _ASSERTE(material.pbrMetallicRoughness.metallicRoughnessTexture.texCoord <= 1);
        if (material.pbrMetallicRoughness.metallicRoughnessTexture.texCoord == 1)
            data.texCoords |= FLAG_HAS_METALLICROUGHNESS_TEX;

        shaderTable.createTextureShaderResourceView(textures[TEX_SLOT_METALLIC_ROUGHNESS].texture.Get(),
                                                    TEX_SLOT_METALLIC_ROUGHNESS);
    }
    else
    {
        shaderTable.createNullTexture2D_SRV(TEX_SLOT_METALLIC_ROUGHNESS);
    }

    // Normals Texture
    if (material.normalTexture.index >= 0 &&
        loadTexture(model, basePath, material.normalTexture.index, textures[TEX_SLOT_NORMAL]))
    {
        data.flags |= FLAG_HAS_NORMAL_TEX;

        const DXGI_FORMAT format = textures[TEX_SLOT_NORMAL].texture->GetDesc().Format;
        if (format == DXGI_FORMAT_BC5_TYPELESS || format == DXGI_FORMAT_BC5_UNORM || format == DXGI_FORMAT_BC5_SNORM)
            data.flags |= FLAG_HAS_COMPRESSED_NORMAL;

        _ASSERTE(material.normalTexture.texCoord <= 1);
        if (material.normalTexture.texCoord == 1)
            data.texCoords |= FLAG_HAS_NORMAL_TEX;

        shaderTable.createTextureShaderResourceView(textures[TEX_SLOT_NORMAL].texture.Get(), TEX_SLOT_NORMAL);
    }
    else
    {
        shaderTable.createNullTexture2D_SRV(TEX_SLOT_NORMAL);
    }

    data.normalScale = static_cast<float>(material.normalTexture.scale);

    // Occlusion Texture
    if (material.occlusionTexture.index >= 0 &&
        loadTexture(model, basePath, material.occlusionTexture.index, textures[TEX_SLOT_OCCLUSION]))
    {
        data.flags |= FLAG_HAS_OCCLUSION_TEX;

        _ASSERTE(material.occlusionTexture.texCoord <= 1);
        if (material.occlusionTexture.texCoord == 1)
            data.texCoords |= FLAG_HAS_OCCLUSION_TEX;

        shaderTable.createTextureShaderResourceView(textures[TEX_SLOT_OCCLUSION].texture.Get(), TEX_SLOT_OCCLUSION);
    }
    else
    {
        shaderTable.createNullTexture2D_SRV(TEX_SLOT_OCCLUSION);
    }

    data.occlusionStrength = static_cast<float>(material.occlusionTexture.strength);

    // Emissive Texture
    if (material.emissiveTexture.index >= 0 &&
        loadTexture(model, basePath, material.emissiveTexture.index, textures[TEX_SLOT_EMISSIVE]))
    {
        data.flags |= FLAG_HAS_EMISSIVE_TEX;

        _ASSERTE(material.emissiveTexture.texCoord <= 1);
        if (material.emissiveTexture.texCoord == 1)
            data.texCoords |= FLAG_HAS_EMISSIVE_TEX;

        shaderTable.createTextureShaderResourceView(textures[TEX_SLOT_EMISSIVE].texture.Get(), TEX_SLOT_EMISSIVE);
    }
    else
    {
        shaderTable.createNullTexture2D_SRV(TEX_SLOT_EMISSIVE);
    }

    if (material.alphaMode == "BLEND")
    {
        alphaMode = ALPHA_MODE_BLEND;
    }
    else
    {
        alphaMode = ALPHA_MODE_OPAQUE;

        if (material.alphaMode == "MASK")
            data.alphaCutoff = static_cast<float>(material.alphaCutoff);
    }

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
