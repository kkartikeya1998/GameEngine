#pragma once

#include <cstddef>
#include <unordered_map>
#include <vector>

#include "engine/ecs/EntityID.h"
#include "engine/math/AABB.h"
#include "engine/utility/Assert.h"

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// SpatialIndex — a uniform grid of entity boxes (S29, D39). A broad phase
// only: query(box) reports every entity whose indexed box shares a cell with
// `box`, a superset of the boxes that intersect it. Callers check the real
// overlap themselves, against the entity's live components.
//
// Boxes outside the grid are clamped to its border cells, so an entity off the
// map is still found by a query that is off the map on the same side. A
// default index is one cell: correct, just not selective.
//
// It knows nothing about components: the session fills it (SessionSpatial)
// from Position + Collision, once per fixed step, and re-indexes an entity
// whenever it moves.
// ---------------------------------------------------------------------------
class SpatialIndex
{
public:
    SpatialIndex() = default;

    // Resizes the grid to cols x rows cells of cellSize pixels and drops every entry.
    void reset(int cols, int rows, float cellSize);
    // Drops every entry and keeps the grid.
    void clear();

    // Indexes id at box, replacing its previous box if it has one.
    void insert(engine::EntityID id, const engine::AABB &box);
    // Drops id. Does nothing if it isn't indexed.
    void remove(engine::EntityID id);

    bool contains(engine::EntityID id) const { return entries_.count(id) != 0; }
    std::size_t size() const { return entries_.size(); }
    int cols() const { return cols_; }
    int rows() const { return rows_; }
    float cellSize() const { return cellSize_; }

    // Calls fn(EntityID) once for every candidate near box, in ascending
    // (index, generation) order; fn returns true to stop early. Returns true if
    // fn stopped it. fn must not insert, remove or query (asserted).
    template <typename Fn>
    bool query(const engine::AABB &box, Fn &&fn) const
    {
        ENGINE_ASSERT_MSG(!querying_, "SpatialIndex: query, insert or remove inside a query");
        gatherCandidates(box);
        querying_ = true;
        bool stopped = false;
        for (engine::EntityID id : scratch_)
        {
            if (fn(id))
            {
                stopped = true;
                break;
            }
        }
        querying_ = false;
        return stopped;
    }

private:
    struct CellRange
    {
        int minCol, minRow, maxCol, maxRow;
    };

    CellRange cellsOf(const engine::AABB &box) const;
    void addToCells(engine::EntityID id, const CellRange &range);
    void removeFromCells(engine::EntityID id, const CellRange &range);
    // Fills scratch_ with the sorted, de-duplicated ids in box's cells.
    void gatherCandidates(const engine::AABB &box) const;

    int cols_ = 1;
    int rows_ = 1;
    float cellSize_ = 64.f;
    std::vector<std::vector<engine::EntityID>> cells_ = std::vector<std::vector<engine::EntityID>>(1); // row-major, cols_ * rows_
    std::unordered_map<engine::EntityID, CellRange, engine::EntityIDHash> entries_;           // each indexed id's cells
    mutable std::vector<engine::EntityID> scratch_;                                    // query results, reused
    mutable bool querying_ = false;
};

} // namespace pokemon_rpg
