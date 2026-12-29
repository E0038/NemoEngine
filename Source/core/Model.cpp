#include "Globals.h"

#include "Model.h"

#include <memory>

#define TINYGLTF_NO_STB_IMAGE_WRITE
#define TINYGLTF_NO_STB_IMAGE
#define TINYGLTF_NO_EXTERNAL_IMAGE
#define TINYGLTF_IMPLEMENTATION /* Only in one of the includes */
#include "tiny_gltf.h"


Model::~Model()
{
    Model::destroy();
}

bool Model::load(const char* assetFileName)
{
    destroy();

    const auto fp = std::filesystem::path(assetFileName);
    const auto ext = fp.extension();

    // GLB is not supported yet because image loading is disabled.
    if (ext != ".gltf")
    {
        LOG("Error unrecognized model format %s", assetFileName);
        return false;
    }

    tinygltf::TinyGLTF gltfContext;
    tinygltf::Model model;
    std::string error, warning;
    const bool loadOk = gltfContext.LoadASCIIFromFile(&model, &error, &warning, assetFileName);

    if (!warning.empty())
        LOG("Warning loading %s: %s", assetFileName, warning.c_str());

    if (!loadOk)
    {
        LOG("Error loading %s: %s", assetFileName, error.c_str());
        return false;
    }

    basePath = fp.parent_path();

    if (!loadFromGltf(model))
    {
        LOG("Error loading scene data from %s", assetFileName);
        destroy();
        return false;
    }

    name = fp.filename().string();
    return true;
}

bool Model::loadFromGltf(const tinygltf::Model& model)
{
    destroy();

    // One mesh is created per primitive. The mappings let node instances
    // refer to all primitives belonging to a glTF mesh.
    std::vector<std::unique_ptr<Mesh>> loadedMeshes;
    std::vector<std::pair<uint32_t, uint32_t>> meshMappings;
    meshMappings.reserve(model.meshes.size());

    for (const auto& srcMesh : model.meshes)
    {
        const uint32_t firstMesh = static_cast<uint32_t>(loadedMeshes.size());
        uint32_t primitiveCount = 0;

        for (const auto& primitive : srcMesh.primitives)
        {
            auto mesh = std::make_unique<Mesh>();
            if (!mesh->load(model, srcMesh, primitive))
            {
                LOG("Error loading mesh '%s' primitive", srcMesh.name.c_str());
                return false;
            }

            loadedMeshes.push_back(std::move(mesh));
            ++primitiveCount;
        }

        meshMappings.emplace_back(firstMesh, primitiveCount);
    }

    std::vector<std::unique_ptr<Material>> loadedMaterials;
    loadedMaterials.reserve(model.materials.size() + 1);

    for (const auto& srcMaterial : model.materials)
    {
        auto material = std::make_unique<Material>();
        if (!material->load(model, srcMaterial, basePath))
            return false;
        loadedMaterials.push_back(std::move(material));
    }

    // Primitives without a material use the glTF default: white, opaque and
    // untextured. Keep the default in the same owning collection so it is
    // destroyed exactly once like every other material.
    auto defaultMaterial = std::make_unique<Material>();
    if (!defaultMaterial->load(model, tinygltf::Material(), basePath))
        return false;
    Material* defaultMaterialPtr = defaultMaterial.get();
    loadedMaterials.push_back(std::move(defaultMaterial));

    std::vector<MeshInstance> loadedInstances;
    const LoadContext context{loadedMeshes, loadedMaterials, defaultMaterialPtr, loadedInstances};

    if (model.defaultScene >= 0 && static_cast<size_t>(model.defaultScene) < model.scenes.size())
    {
        for (const int nodeIndex : model.scenes[model.defaultScene].nodes)
        {
            if (!loadNodes(model, nodeIndex, Matrix::Identity, meshMappings, context))
                return false;
        }
    }
    else
    {
        // No scene: draw every mesh with an identity transform.
        for (const auto& mesh : loadedMeshes)
            loadedInstances.push_back(makeInstance(mesh.get(), context));
    }

    // Move ownership only after the complete load succeeds. Moving the
    // unique_ptr containers does not move the pointed-to objects, so the
    // non-owning instance pointers remain valid.
    meshes = std::move(loadedMeshes);
    materials = std::move(loadedMaterials);
    meshInstances = std::move(loadedInstances);

    return !meshes.empty();
}

Model::MeshInstance Model::makeInstance(Mesh* mesh, const LoadContext& context) const
{
    MeshInstance instance;
    instance.mesh = mesh;

    const int materialIndex = mesh->getMaterialIndex();
    instance.material = materialIndex >= 0 && static_cast<size_t>(materialIndex) < context.loadedMaterials.size()
                            ? context.loadedMaterials[materialIndex].get()
                            : context.defaultMaterial;

    return instance;
}

bool Model::loadNodes(const tinygltf::Model& model, int nodeIndex, const Matrix& parentTransform,
                      const std::vector<std::pair<uint32_t, uint32_t>>& meshMappings, const LoadContext& context)
{
    if (nodeIndex < 0 || static_cast<size_t>(nodeIndex) >= model.nodes.size())
        return false;

    const tinygltf::Node& node = model.nodes[nodeIndex];

    Matrix local = Matrix::Identity;
    if (node.matrix.size() == 16)
    {
        // glTF stores matrices in column-major order. SimpleMath matrices are
        // row-major and transforms are applied as row-vector * matrix, so the
        // two conventions cancel out and the values can be copied in order.
        float* dst = reinterpret_cast<float*>(&local);
        for (size_t i = 0; i < 16; ++i)
            dst[i] = static_cast<float>(node.matrix[i]);
    }
    else
    {
        if (!node.matrix.empty())
            return false;

        Vector3 translation = Vector3::Zero;
        Vector3 scale = Vector3::One;
        Quaternion rotation = Quaternion::Identity;

        if (node.translation.size() == 3)
            translation = Vector3(static_cast<float>(node.translation[0]), static_cast<float>(node.translation[1]),
                                  static_cast<float>(node.translation[2]));
        if (node.rotation.size() == 4)
            rotation = Quaternion(static_cast<float>(node.rotation[0]), static_cast<float>(node.rotation[1]),
                                  static_cast<float>(node.rotation[2]), static_cast<float>(node.rotation[3]));
        if (node.scale.size() == 3)
            scale = Vector3(static_cast<float>(node.scale[0]), static_cast<float>(node.scale[1]),
                            static_cast<float>(node.scale[2]));

        local = Matrix::CreateScale(scale) * Matrix::CreateFromQuaternion(rotation) *
            Matrix::CreateTranslation(translation);
    }

    const Matrix world = local * parentTransform;

    if (node.mesh >= 0)
    {
        const size_t meshIndex = static_cast<size_t>(node.mesh);
        if (meshIndex >= meshMappings.size())
            return false;

        const auto [firstMesh, primitiveCount] = meshMappings[meshIndex];
        if (firstMesh > context.loadedMeshes.size() ||
            primitiveCount > context.loadedMeshes.size() - firstMesh)
            return false;

        for (uint32_t i = 0; i < primitiveCount; ++i)
        {
            Mesh* mesh = context.loadedMeshes[firstMesh + i].get();
            MeshInstance instance = makeInstance(mesh, context);
            instance.transformations = world;
            context.instances.push_back(instance);
        }
    }

    for (const int childIndex : node.children)
    {
        if (!loadNodes(model, childIndex, world, meshMappings, context))
            return false;
    }

    return true;
}

bool Model::destroy()
{
    meshInstances.clear();

    for (auto& mesh : meshes)
    {
        if (mesh)
            mesh->destroy();
    }
    for (auto& material : materials)
    {
        if (material)
            material->destroy();
    }

    meshes.clear();
    materials.clear();
    return true;
}
