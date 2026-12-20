#include "Globals.h"
#include "Mesh.h"
#include "Application.h"
#include "dx12/ModuleResources.h"
#include <cstddef>
#include <string>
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
    {
        "NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, offsetof(Vertex, normal),
        D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0
    },
    {
        "TANGENT", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, offsetof(Vertex, tangent),
        D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0
    }
};

const D3D12_INPUT_LAYOUT_DESC Mesh::inputLayoutDesc = {&inputLayout[0], UINT(std::size(inputLayout))};

bool Mesh::load(const tinygltf::Model& model, const tinygltf::Mesh& mesh, const tinygltf::Primitive& primitive)
{
    name = mesh.name;
    materialIndex = primitive.material;

    const auto& itPos = primitive.attributes.find("POSITION");
    if (itPos == primitive.attributes.end())
        return false;

    ModuleResources* resources = app->getResources();

    const tinygltf::Accessor& posAcc = model.accessors[itPos->second];

    // Load vertex attributes
    vertexCount = uint32_t(posAcc.count);

    std::unique_ptr<uint8_t[]> indices;
    std::unique_ptr<Vertex[]> vertices = std::make_unique<Vertex[]>(vertexCount);
    auto* vertexData = reinterpret_cast<uint8_t*>(vertices.get());

    if (!loadAccessorData(vertexData + offsetof(Vertex, position), sizeof(Vector3), sizeof(Vertex), vertexCount, model,
                          itPos->second))
        return false;

    loadAccessorData(vertexData + offsetof(Vertex, texCoord0), sizeof(Vector2), sizeof(Vertex), vertexCount, model,
                     primitive.attributes, "TEXCOORD_0");
    loadAccessorData(vertexData + offsetof(Vertex, texCoord1), sizeof(Vector2), sizeof(Vertex), vertexCount, model,
                     primitive.attributes, "TEXCOORD_1");
    loadAccessorData(vertexData + offsetof(Vertex, normal), sizeof(Vector3), sizeof(Vertex), vertexCount, model,
                     primitive.attributes, "NORMAL");

    bool hasTangents = loadAccessorData(vertexData + offsetof(Vertex, tangent), sizeof(Vector3), sizeof(Vertex),
                                        vertexCount, model, primitive.attributes, "TANGENT");

    if (!hasTangents)
    {
        std::vector<Vector4> tangents;
        tangents.resize(vertexCount);

        hasTangents = loadAccessorData(reinterpret_cast<uint8_t*>(tangents.data()), sizeof(Vector4),
                                       sizeof(Vector4), vertexCount, model, primitive.attributes, "TANGENT");
        if (hasTangents)
        {
            for (UINT i = 0; i < vertexCount; ++i)
            {
                Vector3& dst = vertices[i].tangent;
                const Vector4& src = tangents[i];
                dst.x = src.x;
                dst.y = src.y;
                dst.z = src.z * src.w;
            }
        }
    }

    if (vertexCount > 0)
    {
        BoundingBox::CreateFromPoints(bbox, vertexCount, &vertices[0].position, sizeof(Vertex));
        BoundingSphere::CreateFromPoints(bSphere, vertexCount, &vertices[0].position, sizeof(Vertex));
    }

    // Load indices
    if (primitive.indices < 0)
        return false;

    const tinygltf::Accessor& indAcc = model.accessors[primitive.indices];

    _ASSERT_EXPR(indAcc.componentType == TINYGLTF_PARAMETER_TYPE_UNSIGNED_INT ||
                 indAcc.componentType == TINYGLTF_PARAMETER_TYPE_UNSIGNED_SHORT ||
                 indAcc.componentType == TINYGLTF_PARAMETER_TYPE_UNSIGNED_BYTE, "Unsupported index format");

    if (indAcc.componentType != TINYGLTF_PARAMETER_TYPE_UNSIGNED_INT &&
        indAcc.componentType != TINYGLTF_PARAMETER_TYPE_UNSIGNED_SHORT &&
        indAcc.componentType != TINYGLTF_PARAMETER_TYPE_UNSIGNED_BYTE)
        return false;

    indexSize = tinygltf::GetComponentSizeInBytes(indAcc.componentType);
    indexCount = uint32_t(indAcc.count);

    if (indexCount == 0)
        return false;

    indices = std::make_unique<uint8_t[]>(indexCount * indexSize);
    if (!loadAccessorData(indices.get(), indexSize, indexSize, indexCount, model, primitive.indices))
        return false;

    if (indexSize == 1) // D3D12 has no 8-bit index format: widen to 16 bits
    {
        std::unique_ptr<uint8_t[]> wide(new uint8_t[indexCount * sizeof(uint16_t)]);
        for (uint32_t i = 0; i < indexCount; ++i)
            reinterpret_cast<uint16_t*>(wide.get())[i] = indices[i];
        indices = std::move(wide);
        indexSize = sizeof(uint16_t);
    }

    if (!resources->allocIndexBuffer(indexCount, indexSize, indices.get(), indexBufferView))
        return false;

    if (!resources->allocVertexBuffer(vertexCount, UINT(sizeof(Vertex)), vertices.get(), vertexBufferView))
        return false;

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
    materialIndex = -1;
    name.clear();
}
