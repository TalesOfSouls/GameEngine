/**
 * Search state of a grid cell (jump point search)
 *
 * One node per grid cell (16 bytes). The nodes are not reset between searches: a node only belongs to the current
 * search if its generation matches the generation of the search (JpsSearch::generation).
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PATHFINDING_JPS_NODE_H
#define COMS_PATHFINDING_JPS_NODE_H

#include "../../stdlib/Stdlib.h"

// JpsNode::heap_index of an expanded node (no longer in the open list)
#define JPS_NODE_CLOSED (-1)

struct JpsNode {
    // Cost from the start
    f32 g;

    // Cell index of the node this node was generated from, -1 = start
    int32 parent;

    // Position in the open list, JPS_NODE_CLOSED = expanded
    int32 heap_index;

    // Search that touched this node last, != JpsSearch::generation = not visited by the current search
    uint16 generation;

    // JpsDirection of the last grid move into this node, JPS_DIRECTION_NONE = start / special edge
    // (the direction from the parent isn't enough: pruned intermediate jump points change the direction)
    uint8 direction;
};

#endif
