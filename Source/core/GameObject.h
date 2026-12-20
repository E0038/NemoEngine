#pragma once
#include "Globals.h"
/*
 Base class for all game objects
*/
class GameObject
{
public:
    enum ObjectType
    {
        UNDEFINED,
        MODEL,
        LIGHT,
        SIZE
    };

    virtual ~GameObject() = default;
    virtual bool init(){return true;};
    virtual void update(){};
    virtual void render(){};
    virtual bool destroy() { return true; };


    [[nodiscard]] virtual ObjectType getType() const
    {
        return UNDEFINED;
    }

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
