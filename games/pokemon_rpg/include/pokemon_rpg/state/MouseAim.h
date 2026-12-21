#pragma once
#include "engine/input/InputManager.h"
#include "engine/math/Vec2.h"
#include "engine/render/CameraView.h"
#include "pokemon_rpg/session/GameSession.h"

namespace pokemon_rpg
{
// Where the mouse points in the world, through the camera view the last frame was
// drawn with (B10): the aim of an attack or a throw.
inline engine::Vec2f mouseAim(const engine::InputManager &input, const GameSession &session)
{
    return engine::windowToWorld(input.mousePosition(), input.windowSize(),
                                 session.cameraView().value_or(engine::CameraView{}));
}

} // namespace pokemon_rpg
