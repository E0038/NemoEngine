#pragma once

#define TINYGLTF_NO_STB_IMAGE_WRITE
#define TINYGLTF_NO_STB_IMAGE
#define TINYGLTF_NO_EXTERNAL_IMAGE
#include "tiny_gltf.h"


inline size_t getAccessorElementSize(const tinygltf::Accessor& accessor)
{
    const int componentSize = tinygltf::GetComponentSizeInBytes(accessor.componentType);
    const int componentCount = tinygltf::GetNumComponentsInType(accessor.type);
    if (componentSize <= 0 || componentCount <= 0)
        return 0;
    return static_cast<size_t>(componentSize) * static_cast<size_t>(componentCount);
}


inline size_t getAccessorElementSize(const tinygltf::Model& model, int index)
{
    if (index < 0 || static_cast<size_t>(index) >= model.accessors.size())
        return 0;
    return getAccessorElementSize(model.accessors[index]);
}

inline bool loadAccessorData(uint8_t* data, size_t elemSize, size_t stride, size_t count,
                             const tinygltf::Model& model, int index)
{
    if (data == nullptr || elemSize == 0 || stride < elemSize || count == 0 || index < 0 ||
        static_cast<size_t>(index) >= model.accessors.size())
        return false;

    const tinygltf::Accessor& accessor = model.accessors[index];
    if (count != accessor.count || accessor.bufferView < 0 ||
        static_cast<size_t>(accessor.bufferView) >= model.bufferViews.size())
        return false;

    const tinygltf::BufferView& view = model.bufferViews[accessor.bufferView];
    if (view.buffer < 0 || static_cast<size_t>(view.buffer) >= model.buffers.size())
        return false;

    const tinygltf::Buffer& buffer = model.buffers[view.buffer];
    const size_t bufferElemSize = getAccessorElementSize(accessor);
    if (bufferElemSize != elemSize ||
        view.byteOffset > buffer.data.size() || view.byteLength > buffer.data.size() - view.byteOffset ||
        accessor.byteOffset > view.byteLength)
        return false;

    const size_t viewRemaining = view.byteLength - accessor.byteOffset;
    const int bufferStrideValue = accessor.ByteStride(view);
    if (bufferElemSize > viewRemaining || bufferStrideValue <= 0)
        return false;

    const size_t bufferStride = static_cast<size_t>(bufferStrideValue);
    if (bufferStride < bufferElemSize)
        return false;

    const size_t available = viewRemaining - bufferElemSize;
    if (count > 1 && count - 1 > available / bufferStride)
        return false;

    const uint8_t* bufferData = buffer.data.data() + view.byteOffset + accessor.byteOffset;
    for (size_t i = 0; i < count; ++i)
    {
        std::memcpy(data, bufferData, elemSize);
        data += stride;
        bufferData += bufferStride;
    }

    return true;
}

inline bool loadAccessorData(uint8_t* data, size_t elemSize, size_t stride, size_t count,
                             const tinygltf::Model& model, const std::map<std::string, int>& attributes,
                             const char* accessorName)
{
    const auto& it = attributes.find(accessorName);
    return it != attributes.end() && loadAccessorData(data, elemSize, stride, count, model, it->second);
}

template <class T>
inline bool loadAccessorTyped(std::unique_ptr<T[]>& data, UINT& count, const tinygltf::Model& model, int index)
{
    data.reset();
    count = 0;

    if (index < 0 || static_cast<size_t>(index) >= model.accessors.size())
        return false;

    const tinygltf::Accessor& accessor = model.accessors[index];
    if (accessor.count > std::numeric_limits<UINT>::max())
        return false;

    count = static_cast<UINT>(accessor.count);
    data = std::make_unique<T[]>(count);
    if (!loadAccessorData(reinterpret_cast<uint8_t*>(data.get()), sizeof(T), sizeof(T), count, model, index))
    {
        data.reset();
        count = 0;
        return false;
    }

    return true;
}


template <class T>
inline bool loadAccessorTyped(std::unique_ptr<T[]>& data, UINT& count, const tinygltf::Model& model,
                              const std::map<std::string, int>& attributes, const char* accessorName)
{
    const auto& it = attributes.find(accessorName);
    if (it != attributes.end())
        return loadAccessorTyped(data, count, model, it->second);

    data.reset();
    count = 0;
    return false;
}
