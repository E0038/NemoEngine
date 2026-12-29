#pragma once

#include <filesystem>
#include <memory>
#include <utility>
#include <vector>

#include "GameObject.h"
#include "Material.h"
#include "Mesh.h"

namespace tinygltf
{
    class Model;
}

class Model : public GameObject
{
public:
    struct MeshInstance
    {
        Mesh* mesh = nullptr;
        Material* material = nullptr;
        Matrix transformations = Matrix::Identity;
    };

    Model() = default;
    ~Model() override;

    bool load(const char* assetFileName);
    bool loadFromGltf(const tinygltf::Model& model);
    bool destroy() override;

    [[nodiscard]] const std::vector<MeshInstance>& getMeshInstances() const { return meshInstances; }

    [[nodiscard]] const Matrix& getTransform() const { return transform; }
    [[nodiscard]] Matrix& getTransform() { return transform; }

private:
    // Load-time data shared by loadFromGltf and loadNodes. Model owns the
    // meshes and materials; instances only refer to them.
    struct LoadContext
    {
        const std::vector<std::unique_ptr<Mesh>>& loadedMeshes;
        const std::vector<std::unique_ptr<Material>>& loadedMaterials;
        Material* defaultMaterial;
        std::vector<MeshInstance>& instances;
    };

    MeshInstance makeInstance(Mesh* mesh, const LoadContext& context) const;
    bool loadNodes(const tinygltf::Model& model, int nodeIndex, const Matrix& parentTransform,
                   const std::vector<std::pair<uint32_t, uint32_t>>& meshMappings, const LoadContext& context);

    std::filesystem::path basePath;
    Matrix transform = Matrix::Identity;
    std::vector<MeshInstance> meshInstances;
    std::vector<std::unique_ptr<Mesh>> meshes;
    std::vector<std::unique_ptr<Material>> materials;
};
