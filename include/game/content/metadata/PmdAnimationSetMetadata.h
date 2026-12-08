#pragma once
#include <string>
#include <stdexcept>
#include <vector>
#include <unordered_map>
#include <SFML/Graphics.hpp>
#include "engine/assets/metadata/AssetMetadataName.h"
#include "engine/assets/ValidationContext.h"
#include "external/json.hpp"

// One clip (Walk, Attack, Idle...) within a PMD-style sprite set.
// Row = direction (fixed order, see PmdDirectionOrder.h), column = frame.
struct PmdClipMetadata
{
    std::string entity;
    std::string texturePath;
    int frameWidth = 0;
    int frameHeight = 0;
    int frameCount = 0;                // columns; same across all direction rows
    std::vector<float> frameDurations; // seconds, size == frameCount
    bool loop = true;

    sf::IntRect frameRect(int directionRow, int frameIndex) const
    {
        return sf::IntRect{
            {frameIndex * frameWidth, directionRow * frameHeight},
            {frameWidth, frameHeight}};
    }

    static PmdClipMetadata fromJson(const nlohmann::json &j)
    {
        PmdClipMetadata clip;
        clip.texturePath = j.at("texturePath").get<std::string>();
        clip.frameWidth = j.at("frameWidth").get<int>();
        clip.frameHeight = j.at("frameHeight").get<int>();
        clip.frameCount = j.at("frameCount").get<int>();
        clip.loop = j.value("loop", true);
        for (const auto &d : j.at("frameDurations"))
            clip.frameDurations.push_back(d.get<float>() / 60.f);
        return clip;
    }
};

// One per creature/character: id -> its available named clips.
struct PmdAnimationSetMetadata : public AssetMetadataName
{
    std::unordered_map<std::string, PmdClipMetadata> clips;

    static PmdAnimationSetMetadata fromJson(const std::string &id, const nlohmann::json &entry)
    {
        PmdAnimationSetMetadata set;
        set.name = id;
        for (auto it = entry.begin(); it != entry.end(); ++it)
        {
            try
            {
                set.clips.emplace(it.key(), PmdClipMetadata::fromJson(it.value()));
            }
            catch (const nlohmann::json::exception &e)
            {
                // Name the clip; AssetDatabase::finalize adds the file and id.
                throw std::runtime_error(it.key() + ": " + e.what());
            }
        }
        return set;
    }

    // Per clip: frameWidth, frameHeight and frameCount > 0, one duration per
    // frame (frameDurations.size() == frameCount), every duration > 0.
    static void validate(const PmdAnimationSetMetadata &meta, ValidationContext &ctx);
};

#include <ostream>
#include <sstream>

inline std::ostream &operator<<(std::ostream &os, const PmdClipMetadata &clip)
{
    os << "{ entity=" << clip.entity
       << ", texturePath=" << clip.texturePath
       << ", frameWidth=" << clip.frameWidth
       << ", frameHeight=" << clip.frameHeight
       << ", frameCount=" << clip.frameCount
       << ", frameDurations=[";
    for (std::size_t i = 0; i < clip.frameDurations.size(); ++i)
    {
        if (i != 0)
            os << ", ";
        os << clip.frameDurations[i];
    }
    os << "]"
       << ", loop=" << (clip.loop ? "true" : "false")
       << " }";
    return os;
}

inline std::ostream &operator<<(std::ostream &os, const PmdAnimationSetMetadata &set)
{
    os << "{ name=" << set.name << ", clips={";
    bool first = true;
    for (const auto &[clipName, clip] : set.clips)
    {
        if (!first)
            os << ", ";
        first = false;
        os << clipName << ": " << clip;
    }
    os << "} }";
    return os;
}