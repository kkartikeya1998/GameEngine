#include "pokemon_rpg/content/metadata/TypeInfo.h"

#include <algorithm>
#include <format>
#include <unordered_set>

namespace pokemon_rpg
{
using engine::JsonReader;
using engine::ValidationContext;

namespace
{
    bool lists(const std::vector<std::string> &types, const std::string &type)
    {
        return std::find(types.begin(), types.end(), type) != types.end();
    }
}

float TypeInfo::multiplierAgainst(const std::string &defendingType) const
{
    if (lists(immune, defendingType))
        return 0.f;
    if (lists(strong, defendingType))
        return 2.f;
    if (lists(weak, defendingType))
        return 0.5f;
    return 1.f;
}

TypeInfo TypeInfo::read(JsonReader &in, const std::string &id)
{
    TypeInfo type;
    type.name = in.optional("name", id);
    type.strong = in.optional("strong", type.strong);
    type.weak = in.optional("weak", type.weak);
    type.immune = in.optional("immune", type.immune);
    return type;
}

void TypeInfo::validate(const TypeInfo &type, ValidationContext &ctx)
{
    std::unordered_set<std::string> seen;
    for (const auto &[key, list] : {std::pair{"strong", &type.strong}, std::pair{"weak", &type.weak},
                                    std::pair{"immune", &type.immune}})
    {
        for (std::size_t i = 0; i < list->size(); ++i)
        {
            const std::string field = std::format("{}[{}]", key, i);
            const std::string &other = (*list)[i];
            (void)ctx.require<TypeInfo>(other, field); // only that it exists; the chart compares ids
            if (!seen.insert(other).second)
                ctx.errorAt(field, std::format("'{}' is listed more than once", other));
        }
    }
}

} // namespace pokemon_rpg
