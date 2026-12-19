#include "pokemon_rpg/state/InventoryState.h"
#include "engine/assets/AssetDatabase.h"
#include "engine/input/InputManager.h"
#include "engine/logging/Logger.h"
#include "engine/state/StateMachine.h"
#include "pokemon_rpg/domain/inventory/InventoryService.h"
#include "pokemon_rpg/content/metadata/ItemMetadata.h"
#include "pokemon_rpg/ui/UISystem.h"
#include "pokemon_rpg/state/MenuInput.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::EntityID;
using engine::FrameTime;
using engine::ICommand;
using engine::Key;
using engine::RenderSystem;

class UseItemCommand : public ICommand<InventoryActionContext>
{
public:
    explicit UseItemCommand(std::string itemId) : itemId_(std::move(itemId)) {}
    void execute(InventoryActionContext &ctx) const override
    {
        // Synchronous: the item is spent (or refused) before this returns,
        // and InventoryState refreshes its options right after.
        auto used = ctx.inventory.use(ctx.player, itemId_);
        if (!used)
            LOG_INFO("Inventory: can't use '" + itemId_ + "' — " + used.error().toString());
        else
            LOG_INFO("Inventory: used '" + itemId_ + "', healed " + std::to_string(used.value().healed));
    }

private:
    std::string itemId_;
};

class CloseInventoryCommand : public ICommand<InventoryActionContext>
{
public:
    void execute(InventoryActionContext &ctx) const override
    {
        ctx.stateMachine.pop();
    }
};

InventoryState::InventoryState(UiContext ui,
                               const AssetDatabase &assets,
                               InventoryService &inventory,
                               EntityID player)
    : ui_(ui), assets_(assets), inventory_(inventory), player_(player)
{
    LOG_INFO("Creating state");

    MenuInput::bindDefaults(navInput_);
    MenuInput::bindBackKey(navInput_, Key::Escape);
    MenuInput::bindBackKey(navInput_, Key::I);

    panel_.type = UIType::NonDiegetic;
    panel_.title = "Inventory";
    panel_.layout = {
        HorizontalAnchor::Center,
        VerticalAnchor::Center,
        {.mode = UISizeMode::Fixed, .value = {400.f, 300.f}},
        {.x = 0.f, .y = 0.f}};
}

void InventoryState::onEnter()
{
    LOG_INFO("Entering state");
    refreshOptions();
}

void InventoryState::onExit()
{
    LOG_INFO("Exiting state");
}

void InventoryState::refreshOptions()
{
    LOG_INFO("Refreshing components");
    panel_.options.clear();

    for (const ItemStack &stack : inventory_.stacks(player_))
    {
        const auto *meta = assets_.find<ItemMetadata>(stack.itemId);
        std::string label = meta ? meta->name : stack.itemId;
        panel_.options.push_back(
            {label + " x" + std::to_string(stack.quantity),
             std::make_shared<UseItemCommand>(stack.itemId)});
    }

    panel_.options.push_back({"Close", std::make_shared<CloseInventoryCommand>()});

    if (panel_.selectedIndex >= static_cast<int>(panel_.options.size()))
        panel_.selectedIndex = 0;
}

void InventoryState::update(const FrameTime &)
{
    LOG_TRACE("Updating state");

    MenuContext nav = navInput_.poll(ui_.input);
    if (UISystem::handleDefaultBack(nav, ui_.states))
        return; // popped: onExit runs at the end of the stack's update

    InventoryActionContext actionCtx{inventory_, player_, ui_.states};
    UISystem::handleNavigation(panel_, nav, actionCtx);

    // Item use is synchronous, so the counts can be shown this frame.
    if (nav.confirm)
        refreshOptions();
}

void InventoryState::render(RenderSystem &renderSystem, const FrameTime &)
{
    LOG_TRACE("Rendering state");
    UISystem::render(panel_, renderSystem, ui_.font());
}

} // namespace pokemon_rpg
