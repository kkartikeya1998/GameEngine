// Tests for BattleFadeRenderer's maths (pokemon_rpg/state/BattleFadeRenderer.h,
// trainer_battle T06b). The fade in a drawn frame: BattleHudRendererTests.
#include <doctest/doctest.h>

#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/domain/battle/BattleDirector.h"
#include "pokemon_rpg/state/BattleFadeRenderer.h"

namespace pokemon_rpg
{
TEST_SUITE("BattleFade")
{
    TEST_CASE("Intro and Outro go from clear to black and back, with black around the middle")
    {
        for (BattlePhase phase : {BattlePhase::Intro, BattlePhase::Outro})
        {
            CHECK(BattleFadeRenderer::opacity(phase, 0.f) == 0.f);
            CHECK(BattleFadeRenderer::opacity(phase, 0.1f) == doctest::Approx(0.25f));
            CHECK(BattleFadeRenderer::opacity(phase, 0.2f) == doctest::Approx(0.5f));
            CHECK(BattleFadeRenderer::opacity(phase, 0.4f) == doctest::Approx(1.f));
            CHECK(BattleFadeRenderer::opacity(phase, 0.5f) == 1.f);
            CHECK(BattleFadeRenderer::opacity(phase, 0.6f) == doctest::Approx(1.f));
            CHECK(BattleFadeRenderer::opacity(phase, 0.8f) == doctest::Approx(0.5f));
            CHECK(BattleFadeRenderer::opacity(phase, 1.f) == 0.f);
        }
    }

    TEST_CASE("with the built-in fade it is still black 3 steps after the world changed")
    {
        const float length = 2.f * BattleConfig{}.fade;
        const float late = 0.5f + 3.f / 60.f / length;
        CHECK(BattleFadeRenderer::opacity(BattlePhase::Intro, late) == 1.f);
    }

    TEST_CASE("no other phase has a fade")
    {
        for (BattlePhase phase : {BattlePhase::None, BattlePhase::Fighting, BattlePhase::SendOut, BattlePhase::Ending})
            for (float progress : {0.f, 0.5f, 1.f})
                CHECK(BattleFadeRenderer::opacity(phase, progress) == 0.f);
    }
}

} // namespace pokemon_rpg
