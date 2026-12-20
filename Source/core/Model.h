#pragma once

#include <filesystem>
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
    Matrix& getTransform() { return transform; }

private:
    // Load-time data shared by loadFromGltf and loadNodes. The meshes and
    // materials themselves are owned by the instances created from them.
    struct LoadContext
    {
        const std::vector<Mesh*>& loadedMeshes;
        const std::vector<Material*>& loadedMaterials;
        Material* defaultMaterial;
    };

    MeshInstance makeInstance(Mesh* mesh, const LoadContext& context) const;
    void loadNodes(const tinygltf::Model& model, int nodeIndex, const Matrix& parentTransform,
                   const std::vector<std::pair<UINT, UINT>>& meshMappings, const LoadContext& context);

    std::filesystem::path basePath;
    Matrix transform = Matrix::Identity;
    // Owns the meshes and materials: destroy() deletes each one once, even
    // when several instances share them.
    std::vector<MeshInstance> meshInstances;
};
