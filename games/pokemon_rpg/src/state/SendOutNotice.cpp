#include "pokemon_rpg/state/SendOutNotice.h"

#include <utility>

#include "engine/assets/AssetDatabase.h"
#include "engine/events/EventBus.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/events/BattleEvents.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::EventBus;

SendOutNotice::SendOutNotice(EventBus &events, const AssetDatabase &assets) : assets_(assets)
{
    subs_.add(events.subscribe<OpponentSentOut>([this](const OpponentSentOut &sent)
    {
        if (sent.species.valid())
            show(SendOutNoticeRenderer::text(assets_.get(sent.species).name));
    }));
    subs_.add(events.subscribe<PlayerSentOut>([this](const PlayerSentOut &sent)
    {
        if (sent.species.valid())
            show(SendOutNoticeRenderer::ownText(assets_.get(sent.species).name));
    }));
}

void SendOutNotice::show(std::string line)
{
    if (elapsed_ > 0.f) // else it came in with the ones already there
        lines_.clear();
    lines_.push_back(std::move(line));
    elapsed_ = 0.f;
}

void SendOutNotice::update(float dt)
{
    if (elapsed_ < kSeconds)
        elapsed_ += dt;
}

std::optional<SendOutNoticeRenderer::Notice> SendOutNotice::shown() const
{
    if (elapsed_ >= kSeconds)
        return std::nullopt;
    return SendOutNoticeRenderer::Notice{lines_, elapsed_ / kSeconds};
}

} // namespace pokemon_rpg
