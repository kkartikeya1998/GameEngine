// Tests for EvolutionAnimation (pokemon_rpg/state/EvolutionAnimation.h, E09): what
// the evolution screen asks of the service over time, through a fake driver
// that records every call.
#include <doctest/doctest.h>

#include <string>
#include <vector>

#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/domain/progression/EvolutionTimeline.h"
#include "pokemon_rpg/state/EvolutionAnimation.h"

namespace pokemon_rpg
{
namespace
{
    struct FakeDriver final : EvolutionAnimation::Driver
    {
        std::vector<std::string> forms; // "old" / "new", in order
        std::vector<float> whites;
        int commits = 0;
        int cancels = 0;
        bool commitResult = true;

        void setWhite(float white) override { whites.push_back(white); }
        void showForm(bool evolved) override { forms.push_back(evolved ? "new" : "old"); }
        bool commit() override
        {
            ++commits;
            return commitResult;
        }
        void cancel() override { ++cancels; }
    };

    constexpr float kFrame = 1.f / 60.f;

    // Updates in frames until the animation ends or `seconds` pass.
    void run(EvolutionAnimation &animation, float seconds)
    {
        for (float t = 0.f; t < seconds && !animation.finished(); t += kFrame)
            animation.update(kFrame);
    }
}

TEST_SUITE("EvolutionAnimation")
{
    TEST_CASE("it fades in on the old form, swaps 5 times ending on the new one, fades out and commits once")
    {
        const EvolutionConfig config; // 5 swaps
        FakeDriver driver;
        EvolutionAnimation animation(config, driver);
        animation.start();
        CHECK(driver.forms == std::vector<std::string>{"old"}); // the first frame, facing down
        REQUIRE(driver.whites.size() == 1);
        CHECK(driver.whites[0] == 0.f);

        run(animation, config.fadeIn * 0.5f);
        CHECK(driver.whites.back() > 0.f);
        CHECK(driver.whites.back() < 1.f);
        CHECK(driver.forms.size() == 1);

        run(animation, EvolutionTimeline::duration(config) + 1.f);
        REQUIRE(animation.finished());
        CHECK(animation.evolved());
        CHECK(driver.forms == std::vector<std::string>{"old", "new", "old", "new", "old", "new"});
        CHECK(driver.commits == 1);
        CHECK(driver.cancels == 0);
        CHECK(driver.whites.back() == 0.f);
        float peak = 0.f;
        for (float white : driver.whites)
            peak = white > peak ? white : peak;
        CHECK(peak == 1.f);
    }

    TEST_CASE("an update after the end does nothing")
    {
        const EvolutionConfig config;
        FakeDriver driver;
        EvolutionAnimation animation(config, driver);
        animation.start();
        run(animation, EvolutionTimeline::duration(config) + 1.f);
        REQUIRE(animation.finished());
        const std::size_t calls = driver.whites.size() + driver.forms.size();
        animation.update(kFrame);
        animation.update(1.f);
        CHECK(driver.whites.size() + driver.forms.size() == calls);
        CHECK(driver.commits == 1);
    }

    TEST_CASE("a cancel mid-swap shows the old form, fades the white to 0 over fadeOut and never commits")
    {
        const EvolutionConfig config;
        FakeDriver driver;
        EvolutionAnimation animation(config, driver);
        animation.start();
        run(animation, config.fadeIn + config.firstInterval * 0.5f); // in the first swap: the new form shows
        REQUIRE(driver.forms.back() == "new");
        REQUIRE(driver.whites.back() == 1.f);

        animation.requestCancel();
        CHECK(animation.cancelling());
        CHECK(driver.forms.back() == "old");
        animation.requestCancel(); // a second press changes nothing
        const std::size_t forms = driver.forms.size();

        animation.update(config.fadeOut * 0.5f);
        CHECK(driver.whites.back() == doctest::Approx(0.5f));
        CHECK_FALSE(animation.finished());
        animation.update(config.fadeOut * 0.5f);
        REQUIRE(animation.finished());
        CHECK_FALSE(animation.evolved());
        CHECK(driver.whites.back() == 0.f);
        CHECK(driver.forms.size() == forms); // no swap after the cancel
        CHECK(driver.cancels == 1);
        CHECK(driver.commits == 0);

        animation.update(10.f);
        CHECK(driver.commits == 0);
        CHECK(driver.cancels == 1);
    }

    TEST_CASE("a cancel during the fade in keeps the old form and fades from where the white is")
    {
        const EvolutionConfig config;
        FakeDriver driver;
        EvolutionAnimation animation(config, driver);
        animation.start();
        animation.update(config.fadeIn * 0.5f); // white 0.5
        animation.requestCancel();
        CHECK(driver.forms == std::vector<std::string>{"old"});
        animation.update(config.fadeOut * 0.5f);
        CHECK(driver.whites.back() == doctest::Approx(0.25f));
        run(animation, config.fadeOut);
        CHECK(animation.finished());
        CHECK(driver.cancels == 1);
    }

    TEST_CASE("a cancel press after the commit is ignored")
    {
        const EvolutionConfig config;
        FakeDriver driver;
        EvolutionAnimation animation(config, driver);
        animation.start();
        run(animation, EvolutionTimeline::duration(config) + 1.f);
        REQUIRE(animation.finished());
        animation.requestCancel();
        CHECK_FALSE(animation.cancelling());
        animation.update(kFrame);
        CHECK(driver.cancels == 0);
        CHECK(animation.evolved());
    }
}

} // namespace pokemon_rpg
