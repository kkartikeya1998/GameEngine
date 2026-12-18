#pragma once

#include <cstddef>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <utility>

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// InteractionFlags — what the session remembers about the targets of
// interactions: which one-shots have completed for them (D6, D31), and which
// the player has beaten in a battle (the leaders of teams, D154). A target is
// its placement key (InteractableComponent::targetKey, e.g. "start/leader"),
// which stays the same when the map is loaded again, unlike its EntityID. Owned by GameSession: it lasts the session, across map
// changes. A future save system persists it.
// ---------------------------------------------------------------------------
class InteractionFlags
{
public:
    bool completed(std::string_view target, std::string_view interactionId) const
    {
        const auto it = done_.find(target);
        return it != done_.end() && it->second.contains(interactionId);
    }

    void markCompleted(std::string target, std::string interactionId)
    {
        if (done_[std::move(target)].insert(std::move(interactionId)).second)
            ++size_;
    }

    bool beaten(std::string_view target) const { return beaten_.contains(target); }

    void markBeaten(std::string target) { beaten_.insert(std::move(target)); }

    // The number of completed (target, interactionId) pairs; who was beaten doesn't count.
    std::size_t size() const { return size_; }

private:
    // target -> its completed interaction ids. std::less<> looks up string_views without copies.
    std::map<std::string, std::set<std::string, std::less<>>, std::less<>> done_;
    std::size_t size_ = 0;
    std::set<std::string, std::less<>> beaten_; // the targets beaten
};

} // namespace pokemon_rpg
