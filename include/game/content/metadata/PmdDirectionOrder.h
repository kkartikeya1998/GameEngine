#pragma once
#include "engine/ecs/components/DirectionComponent.h"

// Maps engine Direction (8-way) onto PMD's 8-row sheet layout: one row per
// direction, clockwise from Down.
namespace PmdDirectionOrder {
    inline int rowFor(Direction d) {
        switch (d) {
            case Direction::DOWN:       return 0;
            case Direction::DOWN_RIGHT: return 1;
            case Direction::RIGHT:      return 2;
            case Direction::UP_RIGHT:   return 3;
            case Direction::UP:         return 4;
            case Direction::UP_LEFT:    return 5;
            case Direction::LEFT:       return 6;
            case Direction::DOWN_LEFT:  return 7;
            default:                    return 0; // NONE falls back to Down-facing
        }
    }
}