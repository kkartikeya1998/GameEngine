#pragma once

namespace flappy
{
// Facts published by Flappy's systems on the app's EventBus. Delivered when
// the bus is dispatched (FlappyGame::onFrameEnd), not when published.

// The bird flapped (FlapSystem).
struct Flapped
{
};

// The bird passed a pipe pair (ScoreSystem). One per pair.
struct PipePassed
{
};

enum class CrashCause
{
    Pipe,
    Ground,
    Ceiling
};

// The bird hit something and is no longer alive (CrashSystem). Once per run.
struct BirdCrashed
{
    CrashCause cause = CrashCause::Pipe;
};

} // namespace flappy
