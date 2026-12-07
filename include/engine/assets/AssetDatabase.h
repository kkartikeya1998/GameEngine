#pragma once
#include <memory>
#include <vector>
#include "engine/core/EngineConfig.h"
#include "engine/assets/source/IMetadataSource.h"
#include "engine/assets/repositories/ComponentAssetRepository.h"
#include "engine/assets/metadata/RenderAssetMetadata.h"
#include "engine/assets/metadata/CollisionAssetMetadata.h"
#include "engine/assets/metadata/AnimationAssetMetadata.h"
#include "engine/assets/metadata/PmdAnimationSetMetadata.h"
#include "engine/assets/metadata/ArchetypeDefinition.h"
#include "engine/assets/metadata/InteractionAssetMetadata.h"
#include "engine/assets/metadata/ItemMetadata.h"

class AssetDatabase
{
public:
    explicit AssetDatabase(const EngineConfig &config);
    void loadFile(const std::filesystem::path &path, const IMetadataSource &source);

    // Call once after all loadFile() calls.
    void finalize();

    const ComponentAssetRepository<RenderAssetMetadata> &renderRepository() const { return *renderRepo_; }
    const RenderAssetMetadata *findRender(const std::string &id) const { return renderRepo_->find(id); }
    const CollisionAssetMetadata *findCollision(const std::string &id) const { return collisionRepo_->find(id); }
    const AnimationAssetMetadata *findAnimation(const std::string &id) const { return animationRepo_->find(id); }
    const ArchetypeDefinition *findArchetype(const std::string &id) const { return archetypeRepo_->find(id); }
    const PmdAnimationSetMetadata *findPmdAnimationSet(const std::string &id) const { return pmdAnimationRepo_->find(id); }
    const InteractionAssetMetadata *findInteraction(const std::string &id) const { return interactionRepo_->find(id); }
    const ItemMetadata *findItem(const std::string &id) const { return itemRepo_->find(id); }

private:
    int worldTileSize_;

    nlohmann::json archetypeSection_ = nlohmann::json::object();
    nlohmann::json renderSection_ = nlohmann::json::object();
    nlohmann::json collisionSection_ = nlohmann::json::object();
    nlohmann::json animationSection_ = nlohmann::json::object();
    nlohmann::json pmdAnimationSection_ = nlohmann::json::object();
    nlohmann::json interactionSection_ = nlohmann::json::object();
    nlohmann::json itemSection_ = nlohmann::json::object();

    std::unique_ptr<ComponentAssetRepository<ArchetypeDefinition>> archetypeRepo_;
    std::unique_ptr<ComponentAssetRepository<RenderAssetMetadata>> renderRepo_;
    std::unique_ptr<ComponentAssetRepository<CollisionAssetMetadata>> collisionRepo_;
    std::unique_ptr<ComponentAssetRepository<AnimationAssetMetadata>> animationRepo_;
    std::unique_ptr<ComponentAssetRepository<PmdAnimationSetMetadata>> pmdAnimationRepo_;
    std::unique_ptr<ComponentAssetRepository<InteractionAssetMetadata>> interactionRepo_;
    std::unique_ptr<ComponentAssetRepository<ItemMetadata>> itemRepo_;
};