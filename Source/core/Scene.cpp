#include "Globals.h"
#include "Scene.h"

#include <algorithm>
#include <cfloat>
#include <cmath>

#include "Application.h"
#include "core/Mesh.h"
#include "core/Model.h"
#include "dx12/ModuleD3D12.h"

namespace
{
    // Test the ray against one mesh instance's oriented bounding box by
    // transforming the ray into mesh-local space. Returns the world-space hit
    // distance, or -1 on miss.
    //it's a bit messy but works, maybe can be optimized or simplified
    float rayInstanceDistance(const Model::MeshInstance& instance, const Matrix& modelTransform,
                              const Ray& ray)
    {
        if (!instance.mesh || !instance.mesh->isValid())
            return -1.0f;

        const Matrix world = instance.transformations * modelTransform;
        const Matrix invWorld = world.Invert();

        const Vector3 localOrigin = Vector3::Transform(ray.position, invWorld);
        Vector3 localDirection = Vector3::TransformNormal(ray.direction, invWorld);

        // SimpleMath's ray/box test requires a normalized direction.
        const float localDirectionLength = localDirection.Length();
        if (localDirectionLength < 1e-8f)
            return -1.0f;
        localDirection /= localDirectionLength;

        const Ray localRay(localOrigin, localDirection);
        float localHit = 0.0f;
        if (!localRay.Intersects(instance.mesh->getBoundingBox(), localHit))
            return -1.0f;

        // A negative entry distance means the ray origin is inside the box.
        localHit = std::max(localHit, 0.0f);
        const Vector3 worldHit = Vector3::Transform(localOrigin + localDirection * localHit, world);
        return (worldHit - ray.position).Length();
    }
} // namespace

bool Scene::ensureSize(uint32_t width, uint32_t height)
{
    if (width == 0 || height == 0)
        return false;

    if (renderTarget.isValid() && renderTarget.getWidth() == width && renderTarget.getHeight() == height)
        return true;

    if (renderTarget.isValid() &&
        std::abs(static_cast<int>(renderTarget.getWidth()) - static_cast<int>(width)) < RenderTarget::RESIZE_THRESHOLD
        &&
        std::abs(static_cast<int>(renderTarget.getHeight()) - static_cast<int>(height)) <
        RenderTarget::RESIZE_THRESHOLD)
        return true;

    ModuleD3D12* d3d12 = app->getDX12Module();
    return renderTarget.create(d3d12->getDevice(), d3d12->getImGUI(), width, height);
}

void Scene::drawDebugSelectionBox() const
{
    Vector3 corners[8];
    if (getSelectedModelBoxCorners(corners))
    {
        ddVec3 points[8];
        for (int i = 0; i < 8; ++i)
        {
            points[i][0] = corners[i].x;
            points[i][1] = corners[i].y;
            points[i][2] = corners[i].z;
        }
        dd::box(points, dd::colors::Yellow);
    }
}

void Scene::setSelectedModel(Model* model)
{
    if (model == nullptr)
    {
        selectedModel = nullptr;
        return;
    }

    // Only allow selecting models that belong to this scene.
    const auto* models = getModels();
    if (models)
    {
        for (const Model* m : *models)
        {
            if (m == model)
            {
                selectedModel = model;
                return;
            }
        }
    }
}

bool Scene::getModelBoxCorners(const Model* model, Vector3 corners[8]) const
{
    if (!model)
        return false;

    Matrix modelTransform = model->getTransform();
    Vector3 mins(FLT_MAX, FLT_MAX, FLT_MAX);
    Vector3 maxs(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    bool hasValidMesh = false;

    for (const Model::MeshInstance& instance : model->getMeshInstances())
    {
        if (!instance.mesh || !instance.mesh->isValid())
            continue;

        const BoundingBox& box = instance.mesh->getBoundingBox();
        for (int i = 0; i < 8; ++i)
        {
            const Vector3 corner(box.Center.x + (i & 1 ? box.Extents.x : -box.Extents.x),
                                 box.Center.y + (i & 2 ? box.Extents.y : -box.Extents.y),
                                 box.Center.z + (i & 4 ? box.Extents.z : -box.Extents.z));
            const Vector3 modelCorner = Vector3::Transform(corner, instance.transformations);
            mins = Vector3::Min(mins, modelCorner);
            maxs = Vector3::Max(maxs, modelCorner);
            hasValidMesh = true;
        }
    }

    if (!hasValidMesh)
        return false;

    const Vector3 center = (mins + maxs) * 0.5f;
    const Vector3 extents = (maxs - mins) * 0.5f;

    // Corner order matches dd::box(): +Y face first, then -Y face.
    const int signs[8][3] = {
        {-1, 1, 1}, {-1, 1, -1}, {1, 1, -1}, {1, 1, 1},
        {-1, -1, 1}, {-1, -1, -1}, {1, -1, -1}, {1, -1, 1}
    };
    for (int i = 0; i < 8; ++i)
    {
        const Vector3 localCorner(center.x + signs[i][0] * extents.x,
                                  center.y + signs[i][1] * extents.y,
                                  center.z + signs[i][2] * extents.z);
        corners[i] = Vector3::Transform(localCorner, modelTransform);
    }
    return true;
}

bool Scene::getSelectedModelBoxCorners(Vector3 corners[8]) const
{
    return getModelBoxCorners(selectedModel, corners);
}

//references: https://stackoverflow.com/questions/2093096/implementing-ray-picking
Model* Scene::pickModel(const Vector2& uv, const Matrix& view, const Matrix& proj) const
{
    const auto* models = getModels();
    if (!models || models->empty())
        return nullptr;

    // Build a world-space ray by unprojecting the viewport UV.
    const Matrix invViewProj = (view * proj).Invert();
    const float nearClickX = uv.x * 2.0f - 1.0f;
    const float nearClickY = 1.0f - uv.y * 2.0f;

    const auto unproject = [&](float z, Vector3& out)
    {
        const Vector4 p = Vector4::Transform(Vector4(nearClickX, nearClickY, z, 1.0f), invViewProj);
        if (std::abs(p.w) < 1e-6f)
            return false;
        out = Vector3(p.x / p.w, p.y / p.w, p.z / p.w);
        return true;
    };

    Vector3 rayOrigin, rayFar;
    if (!unproject(0.0f, rayOrigin) || !unproject(1.0f, rayFar))
        return nullptr;

    Vector3 rayDirection = rayFar - rayOrigin;
    if (rayDirection.LengthSquared() < 1e-12f)
        return nullptr;
    rayDirection.Normalize();
    const Ray ray(rayOrigin, rayDirection);

    Model* best = nullptr;
    float bestDist = FLT_MAX;

    for (Model* model : *models)
    {
        if (!model)
            continue;

        const Matrix modelTransform = model->getTransform();

        for (const Model::MeshInstance& instance : model->getMeshInstances())
        {
            const float dist = rayInstanceDistance(instance, modelTransform, ray);
            if (dist >= 0.0f && dist < bestDist)
            {
                bestDist = dist;
                best = model;
            }
        }
    }

    return best;
}
