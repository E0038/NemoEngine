#pragma once
#include <filesystem>
#include "GameObject.h"
#include "Material.h"


class Model:public GameObject
{

public:
    static bool load(std::string assetFileName);


    bool hasMaterials() const
    {
        return false;
    }

    [[nodiscard]] Material* getMaterial() const
    {
        return nullptr;
    }

};
