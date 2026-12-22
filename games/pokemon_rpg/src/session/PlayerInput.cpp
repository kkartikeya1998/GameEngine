#include "pokemon_rpg/session/PlayerInput.h"

namespace pokemon_rpg
{

void PlayerInput::steer(const ActorIntentComponent &input)
{
    pending_.move = input.move;
    pending_.sprint = input.sprint;
    pending_.interact = pending_.interact || input.interact;
    pending_.jump = pending_.jump || input.jump;
    // An attack takes the slot and aim of its press; a later press before the
    // next fixed step replaces them (B10).
    if (input.attack)
        pending_.attack = input.attack;
    if (input.throwBall) // as an attack
        pending_.throwBall = input.throwBall;
    if (input.switchTo) // likewise
        pending_.switchTo = input.switchTo;
}

} // namespace pokemon_rpg
