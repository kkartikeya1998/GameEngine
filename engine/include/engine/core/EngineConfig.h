#pragma once

#include <filesystem>
#include <string>

// ---------------------------------------------------------------------------
// EngineConfig — startup parameters the game hands to the engine.
//
// Replaces engine-side reads of game constants: the engine never decides
// window size, title, frame cap, or world tile size on its own. Built once
// by the game before any engine subsystem is constructed and passed by
// value/reference into the subsystems that need it.
// ---------------------------------------------------------------------------
struct EngineConfig
{
    std::string windowTitle = "Engine";
    unsigned int windowWidth = 1280;
    unsigned int windowHeight = 720;
    unsigned int frameRateLimit = 60; // 0 = uncapped

    // Fixed simulation step rate, and the most fixed steps one frame may run.
    // Steps beyond the cap are dropped (D4).
    double fixedHz = 60.0;
    int maxFixedSteps = 5;

    // World-space pixels per tile. Used to place grid tiles and as the
    // default source tile size / auto render scale for render metadata.
    int tileSize = 32;

    // Spritesheet that grid tiles (RenderSystem::submitTile) are cut from.
    // Empty: the game draws no grid tiles (no atlas is built).
    std::filesystem::path tileSheetPath;
    // Folder that asset references ("assets://x") resolve under. Empty: they
    // stay relative (tests). See FileSystemAssetResolver.
    std::filesystem::path assetRoot;
};
