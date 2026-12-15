#pragma once
#include "Globals.h"
#include "Module.h"

class ModuleRingBuffer : public Module
{
public:
    bool init() override;
    void preRender() override;

};
