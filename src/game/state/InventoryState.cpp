#include "game/state/InventoryState.h"
#include "game/domain/inventory/InventoryService.h"
#include "game/content/metadata/ItemMetadata.h"
#include "game/core/ContentManifest.h"
#include "game/ui/UISystem.h"
#include "game/state/MenuInput.h"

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
        ctx.stateMachine.Pop();
    }
};

InventoryState::InventoryState(GameContext ctx,
                               InventoryService &inventory,
                               EntityID player,
                               bool *openFlag,
                               std::filesystem::path fontPath)
    : ctx_(ctx), inventory_(inventory), player_(player), openFlag_(openFlag)
{
    LOG_INFO("Creating state");

    fontPath_ = fontPath.empty() ? ctx.content.uiFont : std::move(fontPath);
    MenuInput::BindDefaults(navInput_);
    MenuInput::BindBackKey(navInput_, Key::Escape);
    MenuInput::BindBackKey(navInput_, Key::I);

    panel_.type = UIType::NonDiegetic;
    panel_.title = "Inventory";
    panel_.layout = {
        HorizontalAnchor::Center,
        VerticalAnchor::Center,
        {.mode = UISizeMode::Fixed, .value = {400.f, 300.f}},
        {.x = 0.f, .y = 0.f}};
}

void InventoryState::OnEnter()
{
    LOG_INFO("Entering state");
    RefreshOptions();
}

void InventoryState::OnExit()
{
    LOG_INFO("Exiting state");
    if (openFlag_)
        *openFlag_ = false;
}

void InventoryState::RefreshOptions()
{
    LOG_INFO("Refreshing components");
    panel_.options.clear();

    for (const ItemStack &stack : inventory_.stacks(player_))
    {
        const auto *meta = ctx_.engine.assets.find<ItemMetadata>(stack.itemId);
        std::string label = meta ? meta->name : stack.itemId;
        panel_.options.push_back(
            {label + " x" + std::to_string(stack.quantity),
             std::make_shared<UseItemCommand>(stack.itemId)});
    }

    panel_.options.push_back({"Close", std::make_shared<CloseInventoryCommand>()});

    if (panel_.selectedIndex >= static_cast<int>(panel_.options.size()))
        panel_.selectedIndex = 0;
}

void InventoryState::Update(const FrameTime &)
{
    LOG_TRACE("Updating state");

    MenuContext nav = navInput_.poll(ctx_.engine.input);
    if (UISystem::HandleDefaultBack(nav, ctx_.engine.states))
        return; // OnExit() fires here, clearing openFlag_

    InventoryActionContext actionCtx{inventory_, player_, ctx_.engine.states};
    UISystem::HandleNavigation(panel_, nav, actionCtx);

    // Item use is synchronous, so the counts can be shown this frame.
    if (nav.confirm)
        RefreshOptions();
}

void InventoryState::Render(RenderSystem &renderSystem, const FrameTime &)
{
    LOG_TRACE("Rendering state");
    // Fetched at first render: the cache loads the font once and owns it, so
    // the queued text can borrow it until endFrame.
    if (!font_.valid())
        font_ = ctx_.engine.resources.font(fontPath_.generic_string());
    UISystem::Render(panel_, renderSystem, ctx_.engine.resources.get(font_));
}