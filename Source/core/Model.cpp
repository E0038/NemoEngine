#include "Globals.h"

#include "Model.h"
#include <unordered_set>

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

    tinygltf::TinyGLTF gltfContext;
    tinygltf::Model model;
    std::string error, warning;
    bool loadOk;

    if (ext == ".gltf")
    {
        loadOk = gltfContext.LoadASCIIFromFile(&model, &error, &warning, assetFileName);
    }
    //Only support gltf for now.
    /*else if (ext == ".glb")
    {
        //fixme: the binary glb fails with error:  No LoadImageData callback specified.
        // gltfContext.SetImageLoader(loadImageCB, nullptr);
        loadOk = gltfContext.LoadBinaryFromFile(&model, &error, &warning, assetFileName);
    }*/
    else
    {
        LOG("Error unrecognized model format %s", assetFileName);
        return false;
    }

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
        return false;
    }

    name = fp.filename().string();
    return true;
}

bool Model::loadFromGltf(const tinygltf::Model& model)
{
    // One Mesh is created per primitive, so remember where the primitives of
    // every glTF mesh start to be able to build the node instances later on.
    // This list is only load-time bookkeeping: ownership passes to the
    // instances that reference each mesh.
    std::vector<Mesh*> loadedMeshes;
    std::vector<std::pair<UINT, UINT>> meshMappings;
    meshMappings.reserve(model.meshes.size());

    for (const auto& srcMesh : model.meshes)
    {
        const UINT firstMesh = UINT(loadedMeshes.size());
        UINT primitiveCount = 0;

        for (const auto& primitive : srcMesh.primitives)
        {
            Mesh* mesh = new Mesh();
            if (!mesh->load(model, srcMesh, primitive))
                LOG("Error loading mesh '%s' primitive", srcMesh.name.c_str());
            loadedMeshes.push_back(mesh);
            ++primitiveCount;
        }

        meshMappings.emplace_back(firstMesh, primitiveCount);
    }

    std::vector<Material*> loadedMaterials;
    loadedMaterials.reserve(model.materials.size());

    for (const auto& srcMaterial : model.materials)
    {
        auto* material = new Material();
        material->load(model, srcMaterial, basePath);
        loadedMaterials.push_back(material);
    }

    // Primitives without a material use the glTF default: white, opaque and
    // untextured. Always created so every instance has a valid material.
    auto* defaultMaterial = new Material();
    defaultMaterial->load(model, tinygltf::Material(), basePath);

    const LoadContext context{loadedMeshes, loadedMaterials, defaultMaterial};

    if (model.defaultScene >= 0 && static_cast<size_t>(model.defaultScene) < model.scenes.size())
    {
        for (const int nodeIndex : model.scenes[model.defaultScene].nodes)
            loadNodes(model, nodeIndex, Matrix::Identity, meshMappings, context);
    }
    else
    {
        // No scene: draw every mesh with an identity transform.
        for (Mesh* mesh : loadedMeshes)
            meshInstances.push_back(makeInstance(mesh, context));
    }

    // Meshes, materials and the default material not referenced by any
    // instance are never rendered, so release them instead of keeping them
    // alive for the lifetime of the model.
    std::unordered_set<Mesh*> referencedMeshes;
    std::unordered_set<Material*> referencedMaterials;
    for (const MeshInstance& instance : meshInstances)
    {
        referencedMeshes.insert(instance.mesh);
        referencedMaterials.insert(instance.material);
    }

    for (Mesh* mesh : loadedMeshes)
    {
        if (!referencedMeshes.contains(mesh))
        {
            mesh->destroy();
            delete mesh;
        }
    }

    for (Material* material : loadedMaterials)
    {
        if (!referencedMaterials.contains(material))
        {
            material->destroy();
            delete material;
        }
    }

    if (!referencedMaterials.contains(defaultMaterial))
    {
        defaultMaterial->destroy();
        delete defaultMaterial;
    }

    return !loadedMeshes.empty();
}

Model::MeshInstance Model::makeInstance(Mesh* mesh, const LoadContext& context) const
{
    MeshInstance instance;
    instance.mesh = mesh;

    const int materialIndex = mesh->getMaterialIndex();
    instance.material = materialIndex >= 0 && static_cast<size_t>(materialIndex) < context.loadedMaterials.size()
                            ? context.loadedMaterials[materialIndex]
                            : context.defaultMaterial;

    return instance;
}

void Model::loadNodes(const tinygltf::Model& model, int nodeIndex, const Matrix& parentTransform,
                      const std::vector<std::pair<UINT, UINT>>& meshMappings, const LoadContext& context)
{
    if (nodeIndex < 0 || static_cast<size_t>(nodeIndex) >= model.nodes.size())
        return;

    const tinygltf::Node& node = model.nodes[nodeIndex];

    Matrix local = Matrix::Identity;
    if (node.matrix.size() == 16)
    {
        // glTF stores matrices in column-major order. SimpleMath matrices are
        // row-major and transforms are applied as row-vector * matrix, so the
        // two conventions cancel out and the values can be copied in order.
        float* dst = reinterpret_cast<float*>(&local);
        for (UINT i = 0; i < 16; ++i)
            dst[i] = static_cast<float>(node.matrix[i]);
    }
    else
    {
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

    if (node.mesh >= 0 && static_cast<size_t>(node.mesh) < meshMappings.size())
    {
        const auto [firstMesh, primitiveCount] = meshMappings[node.mesh];

        for (UINT i = 0; i < primitiveCount; ++i)
        {
            Mesh* mesh = context.loadedMeshes[firstMesh + i];

            MeshInstance instance = makeInstance(mesh, context);
            instance.transformations = world;
            meshInstances.push_back(instance);
        }
    }

    for (const int childIndex : node.children)
        loadNodes(model, childIndex, world, meshMappings, context);
}

bool Model::destroy()
{
    // Several instances can share the same mesh or material, so delete each
    // one once.
    std::unordered_set<Mesh*> uniqueMeshes;
    std::unordered_set<Material*> uniqueMaterials;
    for (const MeshInstance& instance : meshInstances)
    {
        uniqueMeshes.insert(instance.mesh);
        uniqueMaterials.insert(instance.material);
    }

    for (Mesh* mesh : uniqueMeshes)
    {
        if (mesh)
        {
            mesh->destroy();
            delete mesh;
        }
    }

    for (Material* material : uniqueMaterials)
    {
        if (material)
        {
            material->destroy();
            delete material;
        }
    }

    meshInstances.clear();

    return true;
}
