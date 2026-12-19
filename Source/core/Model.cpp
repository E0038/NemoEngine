#include "Globals.h"

#include "Model.h"
#define TINYGLTF_NO_STB_IMAGE_WRITE
#define TINYGLTF_NO_STB_IMAGE
#define TINYGLTF_NO_EXTERNAL_IMAGE
#define TINYGLTF_IMPLEMENTATION /* Only in one of the includes */
#include "tiny_gltf.h"

bool Model::load(const std::string& assetFileName)
{
    auto fp = std::filesystem::path(assetFileName);
    auto ext = fp.extension();
    tinygltf::TinyGLTF gltfContext;
    tinygltf::Model model;
    std::string error, warning;
    bool loadOk;
    if (ext == "gltf")
    {
        loadOk = gltfContext.LoadASCIIFromFile(&model, &error, &warning, assetFileName);
    }else if (ext == "glb")
    {
        loadOk = gltfContext.LoadBinaryFromFile(&model, &error,&warning, assetFileName);
    }else
    {
        LOG("Error unrecognized model format %s: %s", assetFileName.c_str(), error.c_str());
        return false;
    }
    // For .glb files, use LoadBinaryFromFile with the same arguments
    if (!warning.empty())
        LOG("Warning loading %s: %s", assetFileName.c_str(), warning.c_str());
    if (loadOk)
    {
        // Load model implementation
    }
    else
        LOG("Error loading %s: %s", assetFileName, error.c_str());
    return loadOk;
}
