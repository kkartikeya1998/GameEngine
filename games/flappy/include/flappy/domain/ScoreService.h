#pragma once

namespace flappy
{
class IBestScoreStore;

// ---------------------------------------------------------------------------
// ScoreService — owns the score of the current run and the best score. The
// only code that changes them. Loads the best from the store on
// construction and saves it when a run ends with a new best.
//
// A run: startRun() → addPoint()* → finishRun(). Points outside a run are
// ignored, so a point delivered after the crash doesn't count.
// ---------------------------------------------------------------------------
class ScoreService
{
public:
    // store must outlive the service (the app owns both, store first).
    explicit ScoreService(IBestScoreStore &store);

    void startRun();
    void addPoint();
    // Ends the run; saves the best if this run beat it. Idempotent.
    void finishRun();

    int score() const { return score_; }
    int best() const { return best_; }
    bool running() const { return running_; }
    // Whether the last finished run set a new best.
    bool newBest() const { return newBest_; }

private:
    IBestScoreStore &store_; // owned by the app, declared before this service
    int score_ = 0;
    int best_ = 0;
    bool running_ = false;
    bool newBest_ = false;
};

} // namespace flappy
