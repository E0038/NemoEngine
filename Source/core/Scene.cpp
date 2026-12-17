#include "Globals.h"
#include "Scene.h"

#include <cmath>

#include "Application.h"
#include "dx12/ModuleD3D12.h"

bool Scene::ensureSize(uint32_t width, uint32_t height)
{

        if (width == 0 || height == 0)
            return false;

        if (renderTarget.isValid() && renderTarget.getWidth() == width && renderTarget.getHeight() == height)
            return true;

        if (renderTarget.isValid() &&
            std::abs(static_cast<int>(renderTarget.getWidth()) - static_cast<int>(width)) < RenderTarget::RESIZE_THRESHOLD &&
            std::abs(static_cast<int>(renderTarget.getHeight()) - static_cast<int>(height)) < RenderTarget::RESIZE_THRESHOLD)
            return true;

        ModuleD3D12* d3d12 = app->getDX12Module();
    return renderTarget.create(d3d12->getDevice(), d3d12->getImGUI(), width, height);
}
