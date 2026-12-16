#pragma once

#include <cstddef>

#include "engine/math/Vec2.h"
#include "engine/input/ICommand.h"
#include "pokemon_rpg/state/GameplayIntent.h"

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

// Uses the move in `slot` (0–3) of the player's moveset (B10, D55). Which key
// fires a slot is the binding; which move a slot holds is MovesetComponent.
// The aim is filled by GameplayState from the mouse.
class AttackCommand : public ICommand<GameplayIntent>
{
public:
    explicit AttackCommand(std::size_t slot)
        : slot_(slot)
    {
    }

    void execute(GameplayIntent &intent) const override
    {
        intent.control.attackRequested = true;
        intent.control.attackSlot = slot_;
    }

private:
    std::size_t slot_;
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

// Debug: give the player the exp to its next level (E05), to test levels and
// evolution without grinding.
class DebugLevelUpCommand : public ICommand<GameplayIntent>
{
public:
    void execute(GameplayIntent &intent) const override
    {
        intent.debugLevelUp = true;
    }
};
