#pragma once
#include "Globals.h"
#include <vector>

#include "GameObject.h"

class Scene
{
public:
    virtual ~Scene() = default;

private:
    virtual bool init();
    virtual void update();
    virtual void render();
    virtual bool destroy();
    virtual std::vector<GameObject*> getGameObjects() =0;
};
