/**
 * Undo/redo history of the modifications of a voxel map
 *
 * Every action stores what is needed to restore both states:
 *      voxel:  world position + previous type + resulting type
 *      voxels: a batch of voxels (box fill, extrude, tree) = one action, the voxels are stored in a ring buffer
 *              (batch), a batch whose voxels were overwritten by newer batches can't be undone
 *      object: the complete object record (added or removed), its action list stays in the pool as long as it is needed
 *
 * Every action can also add + remove other objects (extrude, emitters of an object), they are stored in a second ring
 * buffer (batch_objects). They have to be added to the running batch before the action is recorded.
 *
 * The history keeps the newest VOXEL_UNDO_MAX actions, the oldest one is dropped when a new action is added
 * to a full history. A new action clears the redo history.
 *
 * Undo/redo only record the actions, the caller applies them through the normal modification path
 * (-> dirty chunks/objects, mesh updates, persistence by the regular save).
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_UNDO_H
#define COMS_ENTITY_VOXEL_VOXEL_UNDO_H

#include "../../stdlib/Stdlib.h"
#include "../../object/ObjectStore.h"

#define VOXEL_UNDO_MAX 32

// Voxels of all batch actions (ring buffer, 16 bytes per voxel = 4 MB)
#define VOXEL_UNDO_BATCH_CAPACITY (256 * 1024)

// Objects that were added + removed together with the actions (ring buffer)
#define VOXEL_UNDO_BATCH_OBJECTS 1024

enum VoxelUndoKind : byte {
    VOXEL_UNDO_NONE,

    // Voxel inserted or removed (before -> after)
    VOXEL_UNDO_VOXEL,

    // Object placed (undo = remove it)
    VOXEL_UNDO_OBJECT_ADD,

    // Object removed (undo = add it again with the same id)
    VOXEL_UNDO_OBJECT_REMOVE,

    // Custom entity state changed (object = before, object_after = after)
    VOXEL_UNDO_OBJECT_STATE,

    // Object moved, rotated or scaled (object = before, object_after = after)
    VOXEL_UNDO_OBJECT_TRANSFORM,

    // Actions of an NPC changed (object = before, object_after = after)
    VOXEL_UNDO_OBJECT_ACTIONS,

    // Batch of voxels (batch_start + batch_count in VoxelUndoHistory::batch)
    VOXEL_UNDO_VOXELS,

    // Object converted into a voxel (object + voxel, before = previous voxel type, after = baked type)
    VOXEL_UNDO_OBJECT_BAKE,

    // Voxel converted into an object (object + voxel, before = baked type, after = air)
    VOXEL_UNDO_OBJECT_UNBAKE,

    // Visible distance of an object changed (object = before, object_after = after)
    VOXEL_UNDO_OBJECT_VISIBLE,

    // MapObjectFlag of an object changed (object = before, object_after = after)
    VOXEL_UNDO_OBJECT_FLAGS,

    // Drag coefficient of an object changed (object = before, object_after = after)
    VOXEL_UNDO_OBJECT_DRAG,

    // Parent of an object changed (object = before, object_after = after)
    VOXEL_UNDO_OBJECT_PARENT,

    // Section colors of an object changed (object = before, object_after = after)
    VOXEL_UNDO_OBJECT_SECTIONS,
};

struct VoxelUndoVoxel {
    v3_int32 voxel;
    byte before;
    byte after;
};

struct VoxelUndoObject {
    MapObject object;

    // The action added the object, otherwise it removed it
    bool is_added;
};

struct VoxelUndoAction {
    // @type VoxelUndoKind
    byte kind;

    // Voxel
    byte before;
    byte after;
    v3_int32 voxel;

    // Object
    MapObject object;

    // Object state + transform: the object after the change
    MapObject object_after;

    // Voxel batch: first voxel (position in the ring buffer, not wrapped) + count
    uint64 batch_start;
    uint32 batch_count;

    // Objects that were added + removed by the action (position in batch_objects, not wrapped) + count
    uint32 batch_object_count;
    uint64 batch_object_start;
};

struct VoxelUndoHistory {
    // Ring buffer, the newest action is at (start + count - 1) % VOXEL_UNDO_MAX
    VoxelUndoAction actions[VOXEL_UNDO_MAX];
    int32 start;
    int32 count;

    // Undone actions (newest undo on top), cleared by a new action
    VoxelUndoAction redo[VOXEL_UNDO_MAX];
    int32 redo_count;

    // Voxels of the batch actions: VOXEL_UNDO_BATCH_CAPACITY entries (caller memory), entry i = batch[i % capacity]
    // batch_head = total number of written entries (an action is valid while its voxels weren't overwritten)
    VoxelUndoVoxel* batch;
    uint64 batch_head;

    // Added + removed objects of the actions: VOXEL_UNDO_BATCH_OBJECTS entries (caller memory), same rules as batch
    // batch_object_count = objects of the running batch
    VoxelUndoObject* batch_objects;
    uint64 batch_object_head;
    uint32 batch_object_count;
};

/**
 * Clears the history
 *
 * @param VoxelUndoHistory* history History
 *
 * @return void
 */
FORCE_INLINE
void voxel_undo_clear(VoxelUndoHistory* const history) NO_EXCEPT
{
    history->start = 0;
    history->count = 0;
    history->redo_count = 0;
    history->batch_head = 0;
    history->batch_object_head = 0;
    history->batch_object_count = 0;
}

/**
 * Pushes an action to the undo history (internal, doesn't touch the redo history)
 *
 * @param VoxelUndoHistory*         history History
 * @param const VoxelUndoAction*    action  Action
 *
 * @return VoxelUndoAction* Action in the history
 */
static inline
VoxelUndoAction* voxel_undo_push_internal(
    VoxelUndoHistory* const __restrict history,
    const VoxelUndoAction* const __restrict action
) NO_EXCEPT
{
    if (history->count == VOXEL_UNDO_MAX) {
        // Drop the oldest action
        history->start = (history->start + 1) % VOXEL_UNDO_MAX;
        --history->count;
    }

    VoxelUndoAction* const entry = &history->actions[(history->start + history->count) % VOXEL_UNDO_MAX];
    *entry = *action;
    ++history->count;

    return entry;
}

/**
 * Records a new action incl. the objects of the running batch (clears the redo history)
 *
 * An action with too many objects can't be undone, the older ones can't be trusted either.
 *
 * @param VoxelUndoHistory*         history History
 * @param const VoxelUndoAction*    action  Action
 *
 * @return void
 */
inline
void voxel_undo_record(
    VoxelUndoHistory* const __restrict history,
    const VoxelUndoAction* const __restrict action
) NO_EXCEPT
{
    VoxelUndoAction* const entry = voxel_undo_push_internal(history, action);
    history->redo_count = 0;

    entry->batch_object_count = history->batch_object_count;
    entry->batch_object_start = history->batch_object_head - history->batch_object_count;
    history->batch_object_count = 0;
    if (entry->batch_object_count > VOXEL_UNDO_BATCH_OBJECTS) {
        history->count = 0;
    }
}

/**
 * Records a voxel modification
 *
 * @param VoxelUndoHistory* history History
 * @param v3_int32          voxel   World voxel position
 * @param int32             before  Previous type
 * @param int32             after   New type
 *
 * @return void
 */
inline
void voxel_undo_record_voxel(VoxelUndoHistory* const history, v3_int32 voxel, int32 before, int32 after) NO_EXCEPT
{
    VoxelUndoAction action = {};
    action.kind = VOXEL_UNDO_VOXEL;
    action.voxel = voxel;
    action.before = (byte) before;
    action.after = (byte) after;

    voxel_undo_record(history, &action);
}

/**
 * Starts a voxel batch that ends with voxel_undo_batch_end()
 *
 * @param const VoxelUndoHistory* history History
 *
 * @return uint64 Start of the batch
 */
FORCE_INLINE
uint64 voxel_undo_batch_begin(const VoxelUndoHistory* const history) NO_EXCEPT
{
    return history->batch_head;
}

/**
 * Adds a voxel to the running batch
 *
 * @param VoxelUndoHistory* history History
 * @param v3_int32          voxel   World voxel position
 * @param int32             before  Previous type
 * @param int32             after   New type
 *
 * @return void
 */
FORCE_INLINE
void voxel_undo_batch_add(VoxelUndoHistory* const history, v3_int32 voxel, int32 before, int32 after) NO_EXCEPT
{
    if (!history->batch) {
        return;
    }

    VoxelUndoVoxel* const entry = &history->batch[history->batch_head % VOXEL_UNDO_BATCH_CAPACITY];
    entry->voxel = voxel;
    entry->before = (byte) before;
    entry->after = (byte) after;
    ++history->batch_head;
}

/**
 * Adds an object that is added or removed by the running batch
 *
 * @param VoxelUndoHistory* history     History
 * @param const MapObject*  object      Object
 * @param bool              is_added    Added or removed
 *
 * @return void
 */
inline
void voxel_undo_batch_object_add(
    VoxelUndoHistory* const __restrict history,
    const MapObject* const __restrict object,
    bool is_added = false
) NO_EXCEPT
{
    if (!history->batch_objects) {
        return;
    }

    VoxelUndoObject* const entry = &history->batch_objects[history->batch_object_head % VOXEL_UNDO_BATCH_OBJECTS];
    entry->object = *object;
    entry->is_added = is_added;
    ++history->batch_object_head;
    ++history->batch_object_count;
}

/**
 * Are the voxels + objects of an action still in the ring buffers (not overwritten by newer batches)
 *
 * @param const VoxelUndoHistory*   history History
 * @param const VoxelUndoAction*    action  Action
 *
 * @return bool
 */
FORCE_INLINE
bool voxel_undo_batch_is_valid(const VoxelUndoHistory* const history, const VoxelUndoAction* const action) NO_EXCEPT
{
    return (action->kind != VOXEL_UNDO_VOXELS
            || (history->batch && history->batch_head - action->batch_start <= VOXEL_UNDO_BATCH_CAPACITY)
        )
        && (!action->batch_object_count
            || history->batch_object_head - action->batch_object_start <= VOXEL_UNDO_BATCH_OBJECTS
        );
}

/**
 * Records the running batch as one action (nothing if it is empty)
 *
 * @param VoxelUndoHistory* history History
 * @param uint64            start   Start of the batch
 *
 * @return bool false if the batch is too large to be undone
 */
inline
bool voxel_undo_batch_end(VoxelUndoHistory* const history, uint64 start) NO_EXCEPT
{
    const uint64 count = history->batch_head - start;
    const uint32 object_count = history->batch_object_count;
    if (!count && !object_count) {
        return true;
    }

    VoxelUndoAction action = {};
    action.kind = VOXEL_UNDO_VOXELS;
    action.batch_start = start;
    action.batch_count = (uint32) oms_min(count, (uint64) VOXEL_UNDO_BATCH_CAPACITY);

    // Too large: the beginning of the batch is already overwritten, the older actions can't be trusted either
    if (count > VOXEL_UNDO_BATCH_CAPACITY || object_count > VOXEL_UNDO_BATCH_OBJECTS) {
        history->count = 0;
        history->redo_count = 0;
        history->batch_object_count = 0;

        return false;
    }

    voxel_undo_record(history, &action);

    return true;
}

/**
 * Records an object action
 *
 * @param VoxelUndoHistory* history History
 * @param VoxelUndoKind     kind    VOXEL_UNDO_OBJECT_ADD or VOXEL_UNDO_OBJECT_REMOVE
 * @param const MapObject*  object  Object
 *
 * @return void
 */
inline
void voxel_undo_record_object(
    VoxelUndoHistory* const __restrict history,
    VoxelUndoKind kind,
    const MapObject* const __restrict object
) NO_EXCEPT
{
    VoxelUndoAction action = {};
    action.kind = kind;
    action.object = *object;

    voxel_undo_record(history, &action);
}

/**
 * Records the conversion of an object into a voxel or the other way around
 *
 * @param VoxelUndoHistory* history History
 * @param VoxelUndoKind     kind    VOXEL_UNDO_OBJECT_BAKE or VOXEL_UNDO_OBJECT_UNBAKE
 * @param const MapObject*  object  Object
 * @param v3_int32          voxel   World voxel position
 * @param int32             before  Previous voxel type
 * @param int32             after   New voxel type
 *
 * @return void
 */
inline
void voxel_undo_record_bake(
    VoxelUndoHistory* const __restrict history,
    VoxelUndoKind kind,
    const MapObject* const __restrict object,
    v3_int32 voxel, int32 before, int32 after
) NO_EXCEPT
{
    VoxelUndoAction action = {};
    action.kind = kind;
    action.object = *object;
    action.voxel = voxel;
    action.before = (byte) before;
    action.after = (byte) after;

    voxel_undo_record(history, &action);
}

/**
 * Records a change of the custom entity state or the transform
 *
 * Continuous changes of the same value (e.g. dragging a slider) are merged into one action:
 * merge = true + the newest action changed the same object -> only its "after" state is replaced
 *
 * @param VoxelUndoHistory* history History
 * @param VoxelUndoKind     kind    VOXEL_UNDO_OBJECT_STATE, _ACTIONS, _TRANSFORM, _VISIBLE, _FLAGS, _DRAG or _PARENT
 * @param const MapObject*  before  Object before the change
 * @param const MapObject*  after   Object after the change
 * @param bool              merge   Merge with the newest action if possible
 *
 * @return void
 */
inline
void voxel_undo_record_object_change(
    VoxelUndoHistory* const __restrict history,
    VoxelUndoKind kind,
    const MapObject* const __restrict before,
    const MapObject* const __restrict after,
    bool merge
) NO_EXCEPT
{
    if (merge && history->count && !history->redo_count) {
        VoxelUndoAction* const last = &history->actions[(history->start + history->count - 1) % VOXEL_UNDO_MAX];
        if (last->kind == kind && last->object.id == after->id) {
            last->object_after = *after;
            history->batch_object_count = 0;

            return;
        }
    }

    VoxelUndoAction action = {};
    action.kind = kind;
    action.object = *before;
    action.object_after = *after;

    voxel_undo_record(history, &action);
}

/**
 * Returns the action an undo would revert (without removing it)
 *
 * @param VoxelUndoHistory* history History
 *
 * @return VoxelUndoAction* NULL if the history is empty
 */
FORCE_INLINE
VoxelUndoAction* voxel_undo_peek(VoxelUndoHistory* const history) NO_EXCEPT
{
    return history->count
        ? &history->actions[(history->start + history->count - 1) % VOXEL_UNDO_MAX]
        : NULL;
}

/**
 * Moves the newest action to the redo history (call after the action was reverted successfully)
 *
 * @param VoxelUndoHistory* history History
 *
 * @return void
 */
inline
void voxel_undo_pop(VoxelUndoHistory* const history) NO_EXCEPT
{
    if (!history->count) {
        return;
    }

    const VoxelUndoAction* const action = voxel_undo_peek(history);
    if (history->redo_count == VOXEL_UNDO_MAX) {
        memmove(&history->redo[0], &history->redo[1], sizeof(VoxelUndoAction) * (VOXEL_UNDO_MAX - 1));
        --history->redo_count;
    }

    history->redo[history->redo_count++] = *action;
    --history->count;
}

/**
 * Returns the action a redo would apply again (without removing it)
 *
 * @param VoxelUndoHistory* history History
 *
 * @return VoxelUndoAction* NULL if there is nothing to redo
 */
FORCE_INLINE
VoxelUndoAction* voxel_redo_peek(VoxelUndoHistory* const history) NO_EXCEPT
{
    return history->redo_count ? &history->redo[history->redo_count - 1] : NULL;
}

/**
 * Moves the newest redo action back to the undo history (call after it was applied successfully)
 *
 * @param VoxelUndoHistory* history History
 *
 * @return void
 */
inline
void voxel_redo_pop(VoxelUndoHistory* const history) NO_EXCEPT
{
    if (!history->redo_count) {
        return;
    }

    const VoxelUndoAction action = history->redo[--history->redo_count];
    voxel_undo_push_internal(history, &action);
}

/**
 * Moves the coordinates of all actions with the map window
 *
 * @param VoxelUndoHistory* history History
 * @param int32             vx      Window movement [voxels] (x)
 * @param int32             vz      Window movement [voxels] (z)
 * @param f32               dx      Window movement [world units] (x)
 * @param f32               dz      Window movement [world units] (z)
 *
 * @return void
 */
inline
void voxel_undo_shift(VoxelUndoHistory* const history, int32 vx, int32 vz, f32 dx, f32 dz) NO_EXCEPT
{
    VoxelUndoAction* const lists[2] = { history->actions, history->redo };

    for (int32 l = 0; l < 2; ++l) {
        for (int32 i = 0; i < VOXEL_UNDO_MAX; ++i) {
            VoxelUndoAction* const action = &lists[l][i];
            action->voxel.x -= vx;
            action->voxel.z -= vz;
            action->object.position[0] -= dx;
            action->object.position[2] -= dz;
            action->object_after.position[0] -= dx;
            action->object_after.position[2] -= dz;
        }
    }

    if (history->batch) {
        for (int32 i = 0; i < VOXEL_UNDO_BATCH_CAPACITY; ++i) {
            history->batch[i].voxel.x -= vx;
            history->batch[i].voxel.z -= vz;
        }
    }

    if (history->batch_objects) {
        for (int32 i = 0; i < VOXEL_UNDO_BATCH_OBJECTS; ++i) {
            history->batch_objects[i].object.position[0] -= dx;
            history->batch_objects[i].object.position[2] -= dz;
        }
    }
}

#endif
