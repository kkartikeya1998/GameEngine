// ScoreService (flappy/domain): the run, the best score and the store port.
#include <doctest/doctest.h>

#include <vector>

#include "flappy/domain/IBestScoreStore.h"
#include "flappy/domain/ScoreService.h"

namespace flappy
{
namespace
{
    class FakeStore : public IBestScoreStore
    {
    public:
        explicit FakeStore(int stored) : stored_(stored) {}
        int load() override { return stored_; }
        void save(int best) override { saves.push_back(best); }

        std::vector<int> saves;

    private:
        int stored_;
    };
}

TEST_SUITE("ScoreService")
{
    TEST_CASE("the best is loaded from the store")
    {
        FakeStore store(7);
        ScoreService score(store);
        CHECK(score.best() == 7);
        CHECK(score.score() == 0);
    }

    TEST_CASE("a run that beats the best saves it once but a run that doesn't saves nothing")
    {
        FakeStore store(2);
        ScoreService score(store);

        score.startRun();
        score.addPoint();
        score.addPoint();
        score.addPoint();
        score.finishRun();
        score.finishRun(); // idempotent
        CHECK(score.best() == 3);
        CHECK(score.newBest());
        CHECK(store.saves == std::vector<int>{3});

        score.startRun();
        score.addPoint();
        score.finishRun();
        CHECK(score.score() == 1);
        CHECK(score.best() == 3);
        CHECK_FALSE(score.newBest());
        CHECK(store.saves.size() == 1);
    }

    TEST_CASE("points outside a run don't count")
    {
        FakeStore store(0);
        ScoreService score(store);
        score.addPoint();
        CHECK(score.score() == 0);

        score.startRun();
        score.finishRun();
        score.addPoint();
        CHECK(score.score() == 0);
    }

    TEST_CASE("a negative stored best reads as 0")
    {
        FakeStore store(-5);
        CHECK(ScoreService(store).best() == 0);
    }
}

} // namespace flappy
