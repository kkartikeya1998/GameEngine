#include "flappy/content/FlappyTuning.h"

#include <format>
#include <stdexcept>

namespace flappy
{
using engine::Color;
using engine::ValidationContext;

namespace
{
    using json = nlohmann::json;

    void read(const json &entry, const char *key, float &out)
    {
        if (entry.contains(key))
            out = entry.at(key).get<float>();
    }

    void read(const json &entry, const char *key, int &out)
    {
        if (entry.contains(key))
            out = entry.at(key).get<int>();
    }

    void read(const json &entry, const char *key, Color &out)
    {
        if (!entry.contains(key))
            return;
        const json &value = entry.at(key);
        if (!value.is_array() || (value.size() != 3 && value.size() != 4))
            throw std::runtime_error(std::format("'{}' must be [r, g, b] or [r, g, b, a]", key));
        auto channel = [&](std::size_t i)
        {
            const int c = value.at(i).get<int>();
            if (c < 0 || c > 255)
                throw std::runtime_error(std::format("'{}' channel {} is {}, must be 0-255", key, i, c));
            return static_cast<std::uint8_t>(c);
        };
        out = Color{channel(0), channel(1), channel(2), value.size() == 4 ? channel(3) : std::uint8_t{255}};
    }

    void positive(ValidationContext &ctx, const char *name, float value)
    {
        if (!(value > 0.f))
            ctx.error(std::format("{} must be > 0 (is {})", name, value));
    }
}

FlappyTuning FlappyTuning::fromJson(const std::string &, const nlohmann::json &entry)
{
    if (!entry.is_object())
        throw std::runtime_error("entry must be an object");

    FlappyTuning t;
    read(entry, "gravity", t.gravity);
    read(entry, "flapSpeed", t.flapSpeed);
    read(entry, "maxFallSpeed", t.maxFallSpeed);
    read(entry, "birdX", t.birdX);
    read(entry, "birdSize", t.birdSize);
    read(entry, "pipeWidth", t.pipeWidth);
    read(entry, "pipeSpacing", t.pipeSpacing);
    read(entry, "gapMargin", t.gapMargin);
    read(entry, "groundHeight", t.groundHeight);
    read(entry, "gapStart", t.gapStart);
    read(entry, "gapMin", t.gapMin);
    read(entry, "speedStart", t.speedStart);
    read(entry, "speedMax", t.speedMax);
    read(entry, "rampEvery", t.rampEvery);
    read(entry, "gapStep", t.gapStep);
    read(entry, "speedStep", t.speedStep);
    read(entry, "skyColor", t.sky);
    read(entry, "groundColor", t.ground);
    read(entry, "pipeColor", t.pipe);
    read(entry, "birdColor", t.bird);
    read(entry, "textColor", t.text);
    return t;
}

void FlappyTuning::validate(const FlappyTuning &t, ValidationContext &ctx)
{
    positive(ctx, "gravity", t.gravity);
    positive(ctx, "flapSpeed", t.flapSpeed);
    positive(ctx, "maxFallSpeed", t.maxFallSpeed);
    positive(ctx, "birdX", t.birdX);
    positive(ctx, "birdSize", t.birdSize);
    positive(ctx, "pipeWidth", t.pipeWidth);
    positive(ctx, "pipeSpacing", t.pipeSpacing);
    positive(ctx, "groundHeight", t.groundHeight);
    positive(ctx, "gapMin", t.gapMin);
    positive(ctx, "speedStart", t.speedStart);
    if (t.gapMargin < 0.f)
        ctx.error(std::format("gapMargin must be >= 0 (is {})", t.gapMargin));
    if (t.gapStep < 0.f || t.speedStep < 0.f)
        ctx.error("gapStep and speedStep must be >= 0");
    if (t.gapMin > t.gapStart)
        ctx.error(std::format("gapMin ({}) must be <= gapStart ({})", t.gapMin, t.gapStart));
    if (t.speedMax < t.speedStart)
        ctx.error(std::format("speedMax ({}) must be >= speedStart ({})", t.speedMax, t.speedStart));
    if (t.rampEvery < 1)
        ctx.error(std::format("rampEvery must be >= 1 (is {})", t.rampEvery));
    if (t.gapMin <= t.birdSize)
        ctx.error(std::format("gapMin ({}) must be larger than birdSize ({})", t.gapMin, t.birdSize));
}

} // namespace flappy
