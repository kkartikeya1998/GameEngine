#include "pokemon_rpg/state/SendOutNotice.h"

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
        if (!sent.species.valid())
            return;
        if (elapsed_ > 0.f) // else it came in with the ones already there
            names_.clear();
        names_.push_back(assets_.get(sent.species).name);
        elapsed_ = 0.f;
    }));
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
    return SendOutNoticeRenderer::Notice{names_, elapsed_ / kSeconds};
}

} // namespace pokemon_rpg
