#include "engine/events/EventBus.h"

#include <format>

#include "engine/logging/Logger.h"
#include "engine/utility/Assert.h"

namespace engine
{
// --- Subscription -----------------------------------------------------------

Subscription::~Subscription()
{
    reset();
}

Subscription::Subscription(Subscription &&other) noexcept
    : core_(std::move(other.core_)), type_(other.type_), id_(other.id_)
{
    other.core_.reset();
    other.id_ = 0;
}

Subscription &Subscription::operator=(Subscription &&other) noexcept
{
    if (this != &other)
    {
        reset();
        core_ = std::move(other.core_);
        type_ = other.type_;
        id_ = other.id_;
        other.core_.reset();
        other.id_ = 0;
    }
    return *this;
}

void Subscription::reset()
{
    if (auto core = core_.lock())
    {
        auto it = core->channels.find(type_);
        if (it != core->channels.end())
            it->second->unsubscribe(id_);
    }
    core_.reset();
    id_ = 0;
}

bool Subscription::active() const
{
    return id_ != 0 && !core_.expired();
}

// --- EventBus ---------------------------------------------------------------

void EventBus::dispatch(int maxRounds)
{
    detail::Core &core = *core_;
    ENGINE_ASSERT_MSG(!core.dispatching, "EventBus::dispatch is not re-entrant");
    ENGINE_ASSERT_MSG(maxRounds >= 1, "EventBus::dispatch: maxRounds must be at least 1");

    struct DispatchGuard
    {
        bool &flag;
        explicit DispatchGuard(bool &f) : flag(f) { flag = true; }
        ~DispatchGuard() { flag = false; }
    } guard(core.dispatching);

    for (int round = 0; round < maxRounds && !core.order.empty(); ++round)
    {
        std::vector<detail::ChannelBase *> roundOrder;
        roundOrder.swap(core.order);

        // Every channel in this round moves its queue into its batch first, so
        // events published by handlers queue up for the next round.
        for (auto &[type, channel] : core.channels)
            channel->beginRound();

        struct RoundGuard // ends the round even if a handler throws
        {
            detail::Core &core;
            ~RoundGuard()
            {
                for (auto &[type, channel] : core.channels)
                    channel->endRound();
            }
        } roundGuard{core};

        for (detail::ChannelBase *channel : roundOrder)
            channel->deliverNext();
    }

    if (!core.order.empty() && !core.capWarned)
    {
        core.capWarned = true;
        LOG_WARNING(std::format("EventBus: {} event(s) still queued after {} dispatch rounds; "
                                "delivering them next dispatch (handlers keep publishing?)",
                                core.order.size(), maxRounds));
    }
}

} // namespace engine
