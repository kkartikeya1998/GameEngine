#pragma once

namespace flappy
{
// Port: where the best score is kept between runs of the program.
// Implemented outside the domain (the app's file store; a fake in tests).
class IBestScoreStore
{
public:
    virtual ~IBestScoreStore() = default;
    // The saved best, 0 if there is none or it can't be read.
    virtual int load() = 0;
    // Saves a new best. Failures are the store's to report; the game goes on.
    virtual void save(int best) = 0;
};

} // namespace flappy
