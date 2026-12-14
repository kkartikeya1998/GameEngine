// The shipped items and interactions must hold the same data as the entries of
// items.json and species.json they replace (A06). fixtures/shipped/ has copies
// of the new files and, in old_entries.json, of the old entries.
#include <doctest/doctest.h>

#include <fstream>
#include <map>
#include <memory>
#include <string>

#include "TestAssets.h"
#include "game/content/metadata/InteractionAssetMetadata.h"
#include "game/content/metadata/ItemMetadata.h"

namespace
{
    nlohmann::json oldEntries(const char *section)
    {
        std::ifstream file(TestAssets::fixture("shipped/old_entries.json"));
        return nlohmann::json::parse(file).at("components").at(section);
    }
}

TEST_SUITE("ItemInteractionMigration")
{
    TEST_CASE("each shipped item has the data of its old entry")
    {
        const auto assets = TestAssets::makeAssets({"shipped"});
        const nlohmann::json old = oldEntries("Item");
        const std::map<std::string, ItemCategory> categories{{"medicine", ItemCategory::Medicine},
                                                             {"pokeball", ItemCategory::PokeBall}};
        REQUIRE(old.size() == 2);
        CHECK(assets->repository<ItemMetadata>().size() == old.size());
        for (const auto &[id, entry] : old.items())
        {
            CAPTURE(id);
            const ItemMetadata *item = assets->find<ItemMetadata>(id);
            REQUIRE(item != nullptr);
            CHECK(item->name == entry.at("displayName").get<std::string>());
            CHECK(item->description == entry.at("description").get<std::string>());
            CHECK(item->category == categories.at(entry.at("category").get<std::string>()));
            CHECK(item->icon == entry.at("icon").get<std::string>());
            CHECK(item->maxStack == entry.at("maxStack").get<int>());
            const nlohmann::json effects = entry.value("effects", nlohmann::json::array());
            REQUIRE(item->effects.size() == effects.size());
            for (std::size_t i = 0; i < effects.size(); ++i)
            {
                const auto *heal = dynamic_cast<const HealEffect *>(item->effects[i].get());
                REQUIRE(heal != nullptr); // the only effect used
                CHECK(heal->amount == effects[i].at("amount").get<int>());
            }
        }
    }

    TEST_CASE("each shipped interaction has the steps of its old entry")
    {
        const auto assets = TestAssets::makeAssets({"shipped"});
        const nlohmann::json old = oldEntries("Interaction");
        const std::map<std::string, std::string> newIds{{"route1_wild_gift", "route1/wild_gift"},
                                                        {"oak_intro", "trainers/oak_intro"},
                                                        {"cat_meow", "cat_meow"},
                                                        {"item_pickup", "item_pickup"}};
        REQUIRE(old.size() == newIds.size());
        CHECK(assets->repository<InteractionAssetMetadata>().size() == old.size());
        for (const auto &[id, entry] : old.items())
        {
            CAPTURE(id);
            const auto *script = assets->find<InteractionAssetMetadata>(newIds.at(id));
            REQUIRE(script != nullptr);
            CHECK(script->repeatable == entry.value("repeatable", false));
            const nlohmann::json &steps = entry.at("steps");
            REQUIRE(script->steps.size() == steps.size());
            for (std::size_t i = 0; i < steps.size(); ++i)
            {
                const InteractionStep &step = *script->steps[i];
                CHECK(step.type == steps[i].at("type").get<std::string>());
                if (const auto *dialogue = dynamic_cast<const DialogueStep *>(&step))
                    CHECK(dialogue->text == steps[i].at("text").get<std::string>());
                else if (const auto *battle = dynamic_cast<const BattleStep *>(&step))
                    CHECK(battle->trainerId == steps[i].at("trainerId").get<std::string>());
                else if (const auto *grant = dynamic_cast<const GrantItemStep *>(&step))
                {
                    CHECK(grant->itemId == steps[i].at("itemId").get<std::string>());
                    CHECK(grant->quantity == steps[i].value("quantity", 1));
                }
                else
                    FAIL("a step type no shipped interaction used");
            }
        }
    }
}
