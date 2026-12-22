#pragma once

#include <cstddef>

#include "engine/math/Vec2.h"
#include "engine/input/ICommand.h"
#include "pokemon_rpg/state/GameplayIntent.h"

namespace pokemon_rpg
{
class MoveCommand : public engine::ICommand<GameplayIntent>
{
public:
    explicit MoveCommand(engine::Vec2f movement)
        : movement_(movement)
    {
    }

    void execute(GameplayIntent &intent) const override
    {
        intent.control.move += movement_;
    }

private:
    engine::Vec2f movement_;
};

class SprintCommand : public engine::ICommand<GameplayIntent>
{
public:
    void execute(GameplayIntent &intent) const override
    {
        intent.control.sprint = true;
    }
};

class JumpCommand : public engine::ICommand<GameplayIntent>
{
public:
    void execute(GameplayIntent &intent) const override
    {
        intent.control.jump = true;
    }
};

class InteractCommand : public engine::ICommand<GameplayIntent>
{
public:
    void execute(GameplayIntent &intent) const override
    {
        intent.control.interact = true;
    }
};

// Uses the move in `slot` (0–3) of the player's moveset (B10, D55). Which key
// fires a slot is the binding; which move a slot holds is MovesetComponent.
// The aim is filled by BattleState from the mouse when a press is present.
class AttackCommand : public engine::ICommand<GameplayIntent>
{
public:
    explicit AttackCommand(std::size_t slot)
        : slot_(slot)
    {
    }

    void execute(GameplayIntent &intent) const override
    {
        intent.control.attack = AttackRequest{slot_, {}};
    }

private:
    std::size_t slot_;
};

// Has the one at `place` of the player's team (0-5, in the order before the battle)
// fight on in place of the one that is out (D233).
class SwitchPokemonCommand : public engine::ICommand<GameplayIntent>
{
public:
    explicit SwitchPokemonCommand(std::size_t place)
        : place_(place)
    {
    }

    void execute(GameplayIntent &intent) const override
    {
        intent.control.switchTo = place_;
    }

private:
    std::size_t place_;
};

// Throws a ball (CaptureService). The aim is filled by the state in control from the
// mouse, as an attack's is.
class ThrowBallCommand : public engine::ICommand<GameplayIntent>
{
public:
    void execute(GameplayIntent &intent) const override
    {
        intent.control.throwBall = engine::Vec2f{};
    }
};

class OpenPauseCommand : public engine::ICommand<GameplayIntent>
{
public:
    void execute(GameplayIntent &intent) const override
    {
        intent.openPause = true;
    }
};

class OpenInventoryCommand : public engine::ICommand<GameplayIntent>
{
public:
    void execute(GameplayIntent &intent) const override
    {
        intent.openInventory = true;
    }
};

class OpenTeamCommand : public engine::ICommand<GameplayIntent>
{
public:
    void execute(GameplayIntent &intent) const override
    {
        intent.openTeam = true;
    }
};

class CycleDebugMapCommand : public engine::ICommand<GameplayIntent>
{
public:
    void execute(GameplayIntent &intent) const override
    {
        intent.cycleDebugMap = true;
    }
};

// Debug: give the player the exp to its next level (E05), to test levels and
// evolution without grinding.
class DebugLevelUpCommand : public engine::ICommand<GameplayIntent>
{
public:
    void execute(GameplayIntent &intent) const override
    {
        intent.debugLevelUp = true;
    }
};

// Debug: give the player four of the newer moves (GameplayState.cpp), as it can't play who learns them.
class DebugTeachMovesCommand : public engine::ICommand<GameplayIntent>
{
public:
    void execute(GameplayIntent &intent) const override
    {
        intent.debugTeachMoves = true;
    }
};

// Debug: one more Pokemon in the player's team (GameplayState.cpp), to try it without catching one.
class DebugAddPokemonCommand : public engine::ICommand<GameplayIntent>
{
public:
    void execute(GameplayIntent &intent) const override
    {
        intent.debugAddPokemon = true;
    }
};

// Debug: the next of the team leads, to try it without the team's screen.
class DebugNextLeaderCommand : public engine::ICommand<GameplayIntent>
{
public:
    void execute(GameplayIntent &intent) const override
    {
        intent.debugNextLeader = true;
    }
};

} // namespace pokemon_rpg
