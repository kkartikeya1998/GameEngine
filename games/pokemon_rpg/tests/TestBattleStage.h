#pragma once
// An IBattleStage for tests: records the director's calls in order and changes
// nothing in the world, so a test sees what the director does by itself.
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "pokemon_rpg/domain/battle/BattleDirector.h"
#include "pokemon_rpg/domain/battle/IBattleStage.h"

namespace pokemon_rpg
{
class TestBattleStage : public IBattleStage
{
public:
    std::vector<engine::EntityID> makeParty(engine::EntityID) override
    {
        record("makeParty");
        return party;
    }
    void enter(const BattleSetup &setup) override
    {
        entered = setup;
        record("enter");
    }
    void bringIn(engine::EntityID opponent, engine::Vec2f place) override
    {
        broughtIn.emplace_back(opponent, place);
        record("bringIn");
    }
    void takeOut(engine::EntityID opponent) override
    {
        takenOut.push_back(opponent);
        record("takeOut");
    }
    void leave() override { record("leave"); }
    void forget() override { record("forget"); }

    std::vector<std::string> calls;                                    // every call, in order
    std::vector<engine::EntityID> party;                               // what makeParty gives
    std::optional<BattleSetup> entered;                                // the last enter's
    std::vector<std::pair<engine::EntityID, engine::Vec2f>> broughtIn; // every bringIn's
    std::vector<engine::EntityID> takenOut;                            // every takeOut's
    std::function<void()> onCall;                                      // after each call was recorded, if set

private:
    void record(const char *call)
    {
        calls.emplace_back(call);
        if (onCall)
            onCall();
    }
};

} // namespace pokemon_rpg
