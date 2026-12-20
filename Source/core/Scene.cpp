#include "Globals.h"
#include "Scene.h"

#include <array>
#include <cfloat>
#include <cmath>

#include "Application.h"
#include "core/Mesh.h"
#include "core/Model.h"
#include "dx12/ModuleD3D12.h"

namespace
{
    // Ray vs AABB slab test. The ray is origin + t * direction. Returns the t
    // value of the entry point (0 if the origin is inside the box), or -1 on
    // miss. direction does not need to be normalized.
    float rayAabbDistance(const Vector3& rayOrigin, const Vector3& rayDirection,
                          const Vector3& boxMin, const Vector3& boxMax)
    {
        const std::array<float, 3> originCoords{rayOrigin.x, rayOrigin.y, rayOrigin.z};
        const std::array<float, 3> directionCoords{rayDirection.x, rayDirection.y, rayDirection.z};
        const std::array<float, 3> minCoords{boxMin.x, boxMin.y, boxMin.z};
        const std::array<float, 3> maxCoords{boxMax.x, boxMax.y, boxMax.z};

        float tEnter = 0.0f;
        float tExit = FLT_MAX;
        for (int axis = 0; axis < 3; ++axis)
        {
            const float directionComponent = directionCoords[axis];
            if (std::abs(directionComponent) < 1e-8f)
            {
                // Parallel to this slab: the ray must already be inside it.
                if (originCoords[axis] < minCoords[axis] || originCoords[axis] > maxCoords[axis])
                    return -1.0f;
                continue;
            }

            float tMinPlane = (minCoords[axis] - originCoords[axis]) / directionComponent;
            float tMaxPlane = (maxCoords[axis] - originCoords[axis]) / directionComponent;
            if (tMinPlane > tMaxPlane)
                std::swap(tMinPlane, tMaxPlane);

            tEnter = std::max(tEnter, tMinPlane);
            tExit = std::min(tExit, tMaxPlane);
            if (tEnter > tExit)
                return -1.0f; // the per-axis intervals do not overlap: miss
        }

        if (tExit < 0.0f)
            return -1.0f; // the box is behind the ray origin

        return tEnter >= 0.0f ? tEnter : 0.0f;
    }

    // Exact world-space hit distance for one mesh instance: the ray is tested
    // against the instance's oriented bounding box by transforming it into
    // mesh-local space. Returns -1 on miss.
    float rayInstanceDistance(const Model::MeshInstance& instance, const Matrix& modelTransform,
                              const Vector3& rayOrigin, const Vector3& rayDir)
    {
        if (!instance.mesh || !instance.mesh->isValid())
            return -1.0f;

        const Matrix world = instance.transformations * modelTransform;
        const Matrix invWorld = world.Invert();

        const Vector3 localOrigin = Vector3::Transform(rayOrigin, invWorld);
        const Vector3 localDir = Vector3::TransformNormal(rayDir, invWorld);

        const BoundingBox& box = instance.mesh->getBoundingBox();
        const Vector3 boxMin = box.Center - box.Extents;
        const Vector3 boxMax = box.Center + box.Extents;

        const float tHit = rayAabbDistance(localOrigin, localDir, boxMin, boxMax);
        if (tHit < 0.0f)
            return -1.0f;

        const Vector3 worldHit = Vector3::Transform(localOrigin + localDir * tHit, world);
        return (worldHit - rayOrigin).Length();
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

    // Merge the instance boxes in model space, then transform the resulting
    // box by the model transform: one oriented box per model that follows
    // the model's rotation.
    const Matrix modelTransform = model->getTransform();
    Vector3 mins(FLT_MAX, FLT_MAX, FLT_MAX);
    Vector3 maxs(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    bool any = false;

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
            any = true;
        }
    }

    if (!any)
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

Model* Scene::pickModel(const Vector2& uv, const Matrix& view, const Matrix& proj) const
{
    const auto* models = getModels();
    if (!models || models->empty())
        return nullptr;

    // Build a world-space ray by unprojecting the viewport UV.
    const Matrix invViewProj = (view * proj).Invert();
    const float ndcX = uv.x * 2.0f - 1.0f;
    const float ndcY = 1.0f - uv.y * 2.0f;

    const auto unproject = [&](float z, Vector3& out)
    {
        const Vector4 p = Vector4::Transform(Vector4(ndcX, ndcY, z, 1.0f), invViewProj);
        if (std::abs(p.w) < 1e-6f)
            return false;
        out = Vector3(p.x / p.w, p.y / p.w, p.z / p.w);
        return true;
    };

    Vector3 rayOrigin, rayFar;
    if (!unproject(0.0f, rayOrigin) || !unproject(1.0f, rayFar))
        return nullptr;

    Vector3 rayDir = rayFar - rayOrigin;
    if (rayDir.LengthSquared() < 1e-12f)
        return nullptr;
    rayDir.Normalize();

    Model* best = nullptr;
    float bestDist = FLT_MAX;

    for (Model* model : *models)
    {
        if (!model)
            continue;

        const Matrix modelTransform = model->getTransform();

        for (const Model::MeshInstance& instance : model->getMeshInstances())
        {
            const float dist = rayInstanceDistance(instance, modelTransform, rayOrigin, rayDir);
            if (dist >= 0.0f && dist < bestDist)
            {
                bestDist = dist;
                best = model;
            }
        }
    }

    return best;
}
