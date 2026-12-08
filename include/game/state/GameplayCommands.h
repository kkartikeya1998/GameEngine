#pragma once

#include "engine/math/Vec2.h"
#include "game/ecs/player/PlayerControlComponent.h"
#include "engine/input/ICommand.h"

class MoveCommand : public ICommand<PlayerControlComponent>
{
public:
    explicit MoveCommand(Vec2f movement)
        : movement_(movement)
    {
    }

    void execute(PlayerControlComponent &playerControl) const override
    {
        playerControl.move += movement_;
    }

private:
    Vec2f movement_;
};

class SprintCommand : public ICommand<PlayerControlComponent>
{
public:
    void execute(PlayerControlComponent &playerControl) const override
    {
        playerControl.sprinting = true;
    }
};

class JumpCommand : public ICommand<PlayerControlComponent>
{
public:
    void execute(PlayerControlComponent &playerControl) const override
    {
        playerControl.jumpRequested = true;
    }
};

class InteractCommand : public ICommand<PlayerControlComponent>
{
public:
    void execute(PlayerControlComponent &playerControl) const override
    {
        playerControl.interactRequested = true;
    }
};