#include "pokemon_rpg/world/SpatialIndex.h"

#include <algorithm>
#include <cmath>

namespace pokemon_rpg
{
using engine::AABB;
using engine::EntityID;

namespace
{
    // The cell holding coordinate v, clamped to [0, count - 1]. Clamped as a
    // float first, so a huge coordinate never overflows the int.
    int cellCoord(float v, float cellSize, int count)
    {
        const float c = std::floor(v / cellSize);
        return static_cast<int>(std::clamp(c, 0.f, static_cast<float>(count - 1)));
    }

    bool idLess(EntityID a, EntityID b)
    {
        return a.index != b.index ? a.index < b.index : a.generation < b.generation;
    }
}

void SpatialIndex::reset(int cols, int rows, float cellSize)
{
    ENGINE_ASSERT_MSG(!querying_, "SpatialIndex: query, insert or remove inside a query");
    ENGINE_ASSERT(cols > 0 && rows > 0 && cellSize > 0.f);
    cols_ = cols;
    rows_ = rows;
    cellSize_ = cellSize;
    cells_.assign(static_cast<std::size_t>(cols) * static_cast<std::size_t>(rows), {});
    entries_.clear();
}

void SpatialIndex::clear()
{
    ENGINE_ASSERT_MSG(!querying_, "SpatialIndex: query, insert or remove inside a query");
    for (auto &cell : cells_)
        cell.clear(); // keeps each cell's capacity: a per-step rebuild doesn't allocate
    entries_.clear();
}

void SpatialIndex::insert(EntityID id, const AABB &box)
{
    ENGINE_ASSERT_MSG(!querying_, "SpatialIndex: query, insert or remove inside a query");
    const CellRange range = cellsOf(box);
    auto [it, inserted] = entries_.try_emplace(id, range);
    if (!inserted)
    {
        removeFromCells(id, it->second);
        it->second = range;
    }
    addToCells(id, range);
}

void SpatialIndex::remove(EntityID id)
{
    ENGINE_ASSERT_MSG(!querying_, "SpatialIndex: query, insert or remove inside a query");
    auto it = entries_.find(id);
    if (it == entries_.end())
        return;
    removeFromCells(id, it->second);
    entries_.erase(it);
}

SpatialIndex::CellRange SpatialIndex::cellsOf(const AABB &box) const
{
    return CellRange{cellCoord(box.x, cellSize_, cols_), cellCoord(box.y, cellSize_, rows_),
                     cellCoord(box.x + box.width, cellSize_, cols_), cellCoord(box.y + box.height, cellSize_, rows_)};
}

void SpatialIndex::addToCells(EntityID id, const CellRange &range)
{
    for (int row = range.minRow; row <= range.maxRow; ++row)
        for (int col = range.minCol; col <= range.maxCol; ++col)
            cells_[static_cast<std::size_t>(row * cols_ + col)].push_back(id);
}

void SpatialIndex::removeFromCells(EntityID id, const CellRange &range)
{
    for (int row = range.minRow; row <= range.maxRow; ++row)
    {
        for (int col = range.minCol; col <= range.maxCol; ++col)
        {
            auto &cell = cells_[static_cast<std::size_t>(row * cols_ + col)];
            auto it = std::find(cell.begin(), cell.end(), id);
            if (it != cell.end())
            {
                *it = cell.back(); // order inside a cell doesn't matter: queries sort
                cell.pop_back();
            }
        }
    }
}

void SpatialIndex::gatherCandidates(const AABB &box) const
{
    scratch_.clear();
    const CellRange range = cellsOf(box);
    for (int row = range.minRow; row <= range.maxRow; ++row)
    {
        for (int col = range.minCol; col <= range.maxCol; ++col)
        {
            const auto &cell = cells_[static_cast<std::size_t>(row * cols_ + col)];
            scratch_.insert(scratch_.end(), cell.begin(), cell.end());
        }
    }
    std::sort(scratch_.begin(), scratch_.end(), idLess);
    scratch_.erase(std::unique(scratch_.begin(), scratch_.end()), scratch_.end());
}

} // namespace pokemon_rpg
