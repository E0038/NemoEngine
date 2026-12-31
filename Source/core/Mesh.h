#pragma once

#include "Globals.h"

#include <cstdint>
#include <string>

namespace tinygltf
{
    class Model;
    struct Mesh;
    struct Primitive;
}

//the header is based on the reference the implementation is different.

class Mesh
{
public:
    struct Vertex
    {
        Vector3 position;
        Vector2 texCoord0;
        Vector2 texCoord1;
        Vector3 normal;
        Vector3 tangent;
    };


    bool load(const tinygltf::Model& model, const tinygltf::Mesh& mesh, const tinygltf::Primitive& primitive);
    void draw(ID3D12GraphicsCommandList* commandList) const;
    void destroy();

    [[nodiscard]] bool isValid() const
    {
        return vertexBufferView.BufferLocation != 0 && indexBufferView.BufferLocation != 0 && indexCount > 0;
    }

    [[nodiscard]] const std::string& getName() const { return name; }
    [[nodiscard]] UINT getIndexCount() const { return indexCount; }
    [[nodiscard]] UINT getVertexCount() const { return vertexCount; }
    [[nodiscard]] int getMaterialIndex() const { return materialIndex; }
    [[nodiscard]] const BoundingBox& getBoundingBox() const { return bbox; }

    [[nodiscard]] D3D12_VERTEX_BUFFER_VIEW vertex_buffer_view() const { return vertexBufferView; }
    [[nodiscard]] D3D12_INDEX_BUFFER_VIEW index_buffer_view() const { return indexBufferView; }
    [[nodiscard]] static const D3D12_INPUT_LAYOUT_DESC& getInputLayoutDesc() { return inputLayoutDesc; }

private:
    static constexpr uint32_t numVertexAttribs = 5;
    static const D3D12_INPUT_ELEMENT_DESC inputLayout[numVertexAttribs];
    static const D3D12_INPUT_LAYOUT_DESC inputLayoutDesc;

    D3D12_VERTEX_BUFFER_VIEW vertexBufferView = {};
    D3D12_INDEX_BUFFER_VIEW indexBufferView = {};
    UINT vertexCount = 0;
    UINT indexCount = 0;
    BoundingBox bbox;
    BoundingSphere bSphere;

    std::string name;
    UINT indexSize = 0;
    int materialIndex = -1;
};
