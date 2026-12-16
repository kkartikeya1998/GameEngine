#pragma once

namespace engine
{
// ---------------------------------------------------------------------------
// IAssetRepository — type-erased base of ComponentAssetRepository<T>.
//
// Deliberately empty. AssetDatabase keeps one repository per metadata type in
// a map keyed by typeid(T) and casts back to ComponentAssetRepository<T> in
// repository<T>(); this base only lets it hold them behind one pointer type.
// ---------------------------------------------------------------------------
class IAssetRepository {
public:
    virtual ~IAssetRepository() = default;
};

} // namespace engine
