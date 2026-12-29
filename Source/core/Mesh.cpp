#include "Globals.h"
#include "Mesh.h"
#include "Application.h"
#include "dx12/ModuleResources.h"
#include <cstddef>
#include <cstring>
#include <limits>
#include <string>
#include <vector>
#include "gltf_utils.h"

const D3D12_INPUT_ELEMENT_DESC Mesh::inputLayout[numVertexAttribs] = {
    {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    {
        "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(Vertex, texCoord0),
        D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0
    },
    {
        "TEXCOORD", 1, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(Vertex, texCoord1),
        D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0
    },
    {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, offsetof(Vertex, normal), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    {"TANGENT", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, offsetof(Vertex, tangent), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0}
};

const D3D12_INPUT_LAYOUT_DESC Mesh::inputLayoutDesc = {&inputLayout[0], UINT(std::size(inputLayout))};

bool Mesh::load(const tinygltf::Model& model, const tinygltf::Mesh& mesh, const tinygltf::Primitive& primitive)
{
    destroy();
    name = mesh.name;
    materialIndex = primitive.material;

    const auto positionIt = primitive.attributes.find("POSITION");
    if (positionIt == primitive.attributes.end() || positionIt->second < 0 ||
        static_cast<size_t>(positionIt->second) >= model.accessors.size())
        return false;

    const tinygltf::Accessor& posAcc = model.accessors[positionIt->second];
    if (posAcc.count == 0 || posAcc.count > std::numeric_limits<UINT>::max())
        return false;

    vertexCount = static_cast<UINT>(posAcc.count);
    std::vector<Vertex> vertices(vertexCount);
    auto* vertexData = reinterpret_cast<uint8_t*>(vertices.data());

    if (!loadAccessorData(vertexData + offsetof(Vertex, position), sizeof(Vector3), sizeof(Vertex), vertexCount, model,
                          positionIt->second))
        return false;

    const auto loadOptionalAttribute = [&](uint8_t* destination, size_t elementSize, const char* attribute)
    {
        (void)loadAccessorData(destination, elementSize, sizeof(Vertex), vertexCount, model, primitive.attributes,
                               attribute);
    };

    loadOptionalAttribute(vertexData + offsetof(Vertex, texCoord0), sizeof(Vector2), "TEXCOORD_0");
    loadOptionalAttribute(vertexData + offsetof(Vertex, texCoord1), sizeof(Vector2), "TEXCOORD_1");
    loadOptionalAttribute(vertexData + offsetof(Vertex, normal), sizeof(Vector3), "NORMAL");

    // glTF tangents are normally VEC4. Keep accepting VEC3 as well for
    // exporters that omit the handedness component.
    if (!loadAccessorData(vertexData + offsetof(Vertex, tangent), sizeof(Vector3), sizeof(Vertex), vertexCount, model,
                          primitive.attributes, "TANGENT"))
    {
        std::vector<Vector4> tangents(vertexCount);
        if (loadAccessorData(reinterpret_cast<uint8_t*>(tangents.data()), sizeof(Vector4), sizeof(Vector4), vertexCount,
                             model, primitive.attributes, "TANGENT"))
        {
            for (UINT i = 0; i < vertexCount; ++i)
            {
                const Vector4& src = tangents[i];
                vertices[i].tangent = Vector3(src.x, src.y, src.z * src.w);
            }
        }
    }

    if (vertexCount > 0)
    {
        BoundingBox::CreateFromPoints(bbox, vertexCount, &vertices[0].position, sizeof(Vertex));
        BoundingSphere::CreateFromPoints(bSphere, vertexCount, &vertices[0].position, sizeof(Vertex));
    }

    if (primitive.indices < 0 || static_cast<size_t>(primitive.indices) >= model.accessors.size())
        return false;

    const tinygltf::Accessor& indAcc = model.accessors[primitive.indices];
    _ASSERT_EXPR(indAcc.componentType == TINYGLTF_PARAMETER_TYPE_UNSIGNED_INT ||
             indAcc.componentType == TINYGLTF_PARAMETER_TYPE_UNSIGNED_SHORT ||
             indAcc.componentType == TINYGLTF_PARAMETER_TYPE_UNSIGNED_BYTE, "Unsupported index format");

    switch (indAcc.componentType)
    {
    case TINYGLTF_PARAMETER_TYPE_UNSIGNED_BYTE:
        indexSize = sizeof(uint8_t);
        break;
    case TINYGLTF_PARAMETER_TYPE_UNSIGNED_SHORT:
        indexSize = sizeof(uint16_t);
        break;
    case TINYGLTF_PARAMETER_TYPE_UNSIGNED_INT:
        indexSize = sizeof(uint32_t);
        break;
    default:
        LOG("Error unsupported index format in mesh '%s'", name.c_str());
        return false;
    }

    if (indAcc.count == 0 || indAcc.count > std::numeric_limits<UINT>::max())
        return false;
    indexCount = static_cast<UINT>(indAcc.count);

    std::vector<uint8_t> indices(static_cast<size_t>(indexCount) * indexSize);
    if (!loadAccessorData(indices.data(), indexSize, indexSize, indexCount, model, primitive.indices))
        return false;

    if (indexSize == sizeof(uint8_t))
    {
        // D3D12 has no 8-bit index format: widen through an aligned container.
        std::vector<uint16_t> wideIndices(indexCount);
        for (uint32_t i = 0; i < indexCount; ++i)
            wideIndices[i] = indices[i];

        indices.resize(static_cast<size_t>(indexCount) * sizeof(uint16_t));
        std::memcpy(indices.data(), wideIndices.data(), indices.size());
        indexSize = sizeof(uint16_t);
    }

    ModuleResources* resources = app->getResources();
    D3D12_VERTEX_BUFFER_VIEW newVertexView = {};
    D3D12_INDEX_BUFFER_VIEW newIndexView = {};
    if (!resources->allocVertexBuffer(vertexCount, sizeof(Vertex), vertices.data(), newVertexView) ||
        !resources->allocIndexBuffer(indexCount, indexSize, indices.data(), newIndexView))
        return false;

    vertexBufferView = newVertexView;
    indexBufferView = newIndexView;
    return true;
}


void Mesh::draw(ID3D12GraphicsCommandList* commandList) const
{
    if (!isValid())
        return;

    commandList->IASetVertexBuffers(0, 1, &vertexBufferView);
    commandList->IASetIndexBuffer(&indexBufferView);
    commandList->DrawIndexedInstanced(indexCount, 1, 0, 0, 0);
}

void Mesh::destroy()
{
    vertexBufferView = {};
    indexBufferView = {};
    vertexCount = 0;
    indexCount = 0;
    indexSize = 0;
    bbox = {};
    bSphere = {};
    materialIndex = -1;
    name.clear();
}
