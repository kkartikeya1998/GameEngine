#pragma once

#include "engine/math/Vec2.h"
#include "engine/input/ICommand.h"
#include "game/state/GameplayIntent.h"

class MoveCommand : public ICommand<GameplayIntent>
{
public:
    explicit MoveCommand(Vec2f movement)
        : movement_(movement)
    {
    }

    void execute(GameplayIntent &intent) const override
    {
        intent.control.move += movement_;
    }

private:
    Vec2f movement_;
};

class SprintCommand : public ICommand<GameplayIntent>
{
public:
    void execute(GameplayIntent &intent) const override
    {
        intent.control.sprinting = true;
    }
};

class JumpCommand : public ICommand<GameplayIntent>
{
public:
    void execute(GameplayIntent &intent) const override
    {
        intent.control.jumpRequested = true;
    }
};

class InteractCommand : public ICommand<GameplayIntent>
{
public:
    void execute(GameplayIntent &intent) const override
    {
        intent.control.interactRequested = true;
    }
};

class OpenPauseCommand : public ICommand<GameplayIntent>
{
public:
    void execute(GameplayIntent &intent) const override
    {
        intent.openPause = true;
    }
};

class OpenInventoryCommand : public ICommand<GameplayIntent>
{
public:
    void execute(GameplayIntent &intent) const override
    {
        intent.openInventory = true;
    }
};

class CycleDebugMapCommand : public ICommand<GameplayIntent>
{
public:
    void execute(GameplayIntent &intent) const override
    {
        intent.cycleDebugMap = true;
    }
};

class DebugBattleCommand : public ICommand<GameplayIntent>
{
public:
    void execute(GameplayIntent &intent) const override
    {
        intent.debugBattle = true;
    }
};
