#include <algorithm>

#include "flappy/content/FlappyTuning.h"
#include "flappy/domain/Difficulty.h"
#include "flappy/domain/IBestScoreStore.h"
#include "flappy/domain/ScoreService.h"

namespace flappy
{
Difficulty difficultyFor(int score, const FlappyTuning &tuning)
{
    const int level = std::max(score, 0) / std::max(tuning.rampEvery, 1);
    const float steps = static_cast<float>(level);
    return Difficulty{level, std::max(tuning.gapStart - steps * tuning.gapStep, tuning.gapMin),
                      std::min(tuning.speedStart + steps * tuning.speedStep, tuning.speedMax)};
}

ScoreService::ScoreService(IBestScoreStore &store) : store_(store), best_(std::max(store.load(), 0))
{
}

void ScoreService::startRun()
{
    score_ = 0;
    running_ = true;
    newBest_ = false;
}

void ScoreService::addPoint()
{
    if (running_)
        ++score_;
}

void ScoreService::finishRun()
{
    if (!running_)
        return;
    running_ = false;
    if (score_ > best_)
    {
        best_ = score_;
        newBest_ = true;
        store_.save(best_);
    }
}

} // namespace flappy
