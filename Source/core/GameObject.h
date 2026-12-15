





#pragma once
#include "Globals.h"
/*
 Base class for all game objects
*/
class GameObject
{
public:
    virtual ~GameObject() = default;
    virtual bool init() = 0;
    virtual void update() = 0;
    virtual void render() = 0;
    virtual bool destroy() = 0;


    [[nodiscard]] Vector3 getPosition() const
    {
        return position;
    }

    void setPosition(const Vector3 pos)
    {
        position = pos;
    }

    std::string getName()
    {
        return name;
    }

protected:
    std::string name; // maybe change to c string if needed to be more efficient
    Vector3 position;
};
