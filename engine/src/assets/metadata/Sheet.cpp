#include "engine/assets/metadata/Sheet.h"
#include <optional>
#include "engine/assets/metadata/ImageScale.h"

namespace engine
{
Sheet Sheet::read(JsonReader &in, const IAssetResolver &resolver, int tileSize)
{
    Sheet sheet;
    const std::string image = in.required<std::string>("image");
    sheet.pixelsPerTile = in.required<int>("pixelsPerTile");
    JsonReader frames = in.child("frames");
    for (const std::string &name : frames.keys())
        sheet.frames.emplace(name, frames.rect<int>(name));
    if (!in.ok())
        return sheet; // some values are placeholders; checking them would report nonsense

    if (const std::optional<std::string> problem = resolver.check(image))
        in.error("image", *problem);
    sheet.imagePath = resolver.resolve(image).generic_string();

    if (sheet.pixelsPerTile <= 0)
        in.error("pixelsPerTile", "must be > 0");
    sheet.scale = imageScale(sheet.pixelsPerTile, tileSize);

    for (const auto &[name, frame] : sheet.frames)
        if (frame.position.x < 0 || frame.position.y < 0 || frame.size.x <= 0 || frame.size.y <= 0)
            frames.error(name, "x and y must be >= 0, w and h > 0");
    return sheet;
}

} // namespace engine
