/**
 * Objects of a map, stored per region of the map
 *
 * Every region that contains objects has a file:
 *
 *      <directory>/<sx>_<sz>/o_<x>_<z>.omso
 *
 *          ObjectFileHeader    64 bytes (absolute region coordinate, record count, revision)
 *          MapObject[count]    224 bytes per object, x/z relative to the min. corner of the region
 *          actions             lists of all objects in the order of the objects (MapObject::actions), layout defined by the app
 *
 * The region of an object contains its position (bottom center). In memory the regions are a window of the map
 * (ObjectRegionWindow, positions local to the window), the files use absolute region coordinates.
 *
 * Streaming: only the regions around the camera are resident.
 * A region with unsaved changes stays resident until it is saved. Edits/undo of an object in a region that isn't
 * resident load that region first.
 *
 * In memory the resident objects live in a pool of slots:
 *      slot        index into objects[], only valid while the region is resident (not persistent!)
 *      id          persistent unique id, used by undo, references, the ui
 *      regions[]   linked list of the slots of every resident region -> spatial queries only visit nearby regions
 *
 * A region file is always rewritten completely (temporary file + replace): an interrupted save keeps the old file.
 * The records map 1:1 to database rows (id = primary key, revision + modified for conflict detection),
 * a server/database backend can replace the files without changing the app.
 *
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_OBJECT_STORE_H
#define COMS_OBJECT_STORE_H

#include "../stdlib/Stdlib.h"
#include "../log/Log.h"
#include "../memory/ListPool.h"
#include "../system/FileUtils.cpp"
#include "MapObject.h"
#include <math.h>

// Regions per directory + axis
#define OBJECT_REGION_SHARD 32

// The id of objects created by this instance (high 16 bits = creator, 0 = local)
// A multiplayer server would assign creator ids per client so ids never collide
#define MAP_OBJECT_ID_CREATOR_SHIFT 48

// Records per read of a region file
#define OBJECT_STORE_READ_RECORDS 128
static_assert(OMS_IS_POW2(OBJECT_STORE_READ_RECORDS), "Used with MODULO_2");

struct ObjectFileHeader {
    uint16 version;
    uint16 header_size;

    uint32 record_size;

    // Incremented by every save of the file
    uint64 revision;

    // Number of records
    uint32 count;

    // Absolute region coordinate
    int32 region_x;
    int32 region_z;

    // List elements of all objects (e.g. actions), they follow the records
    uint32 action_count;

    byte reserved[32];
};
static_assert(sizeof(ObjectFileHeader) == 64, "Object header size changed");

/**
 * Reads the object file header (offset 0)
 *
 * @return bool false if the header couldn't be read completely
 */
inline
bool object_file_header_read(FileHandle fh, ObjectFileHeader* const header) NO_EXCEPT
{
    return file_read_at(fh, 0, header, sizeof(*header)) == sizeof(*header);
}

struct ObjectRegion {
    // The objects of the region are in memory
    bool resident;

    // Changed since the last save snapshot (a dirty region is never unloaded)
    bool dirty;

    // First slot of the region (linked list: next/prev), -1 = none
    int32 first;
    int32 count;

    // Revision of the region file
    uint64 revision;
};

// Part of the map that can be in memory, a grid of square regions
struct ObjectRegionWindow {
    // Regions per axis + total (index = rz * regions_x + rx)
    int32 regions_x;
    int32 regions_z;
    int32 region_count;

    // First region of the window in the local coordinates of the positions
    int32 origin_x;
    int32 origin_z;

    // First region of the window in the whole map (names of the files)
    int32 absolute_x;
    int32 absolute_z;

    // Size of a region [world units]
    f32 region_size;

    // The region r covers [r * region_size - border, (r + 1) * region_size - border)
    f32 border;
};

// Checks + corrects a loaded list element (MapObject::actions)
typedef void (*ObjectActionClampFunc)(void* action);

struct ObjectStore {
    ObjectRegionWindow window;

    // Directory of the region files
    char directory[PATH_MAX_LENGTH];

    // Version of the files, defined by the app. Files of other versions are not loaded
    uint16 file_version;

    // Valid types are smaller (MapObject::type)
    uint32 type_count;

    // Optional, the app has to set it again if its library was reloaded
    ObjectActionClampFunc action_clamp;

    // Slot pool of the resident objects (id 0 = free slot)
    int32 capacity;
    MapObject* objects;

    // Lists of the objects (MapObject::actions), initialized by the app
    ListPool actions;

    // Region of a slot + linked list of the slots of a region (the free slots are a list as well)
    int16* slot_region;
    int32* next;
    int32* prev;
    int32 free_first;

    // Regions of the window (window.region_count are used) + the previous ones while the window moves
    int32 region_capacity;
    ObjectRegion* regions;
    ObjectRegion* regions_old;

    // Resident objects
    int32 count;

    // Highest used slot + 1
    int32 used_end;

    uint64 next_id;

    // Incremented by every change, load and unload (render snapshot, entities)
    uint32 version;

    // Last streaming pass: camera position, distance, version after the pass, allow_unload
    f32 stream_x;
    f32 stream_z;
    f32 stream_distance;
    uint32 stream_version;
    bool stream_unload;
    bool stream_valid;
};

/**
 * Memory of a store (without the pool of the lists)
 *
 * @param int32 capacity        Max. resident objects
 * @param int32 region_capacity Max. regions of the window
 *
 * @return size_t
 */
inline
size_t object_store_memory_size(int32 capacity, int32 region_capacity) NO_EXCEPT
{
    return ALIGN_UP(sizeof(MapObject) * capacity, 64)
        + ALIGN_UP(sizeof(int16) * capacity, 64)
        + 2 * ALIGN_UP(sizeof(int32) * capacity, 64)
        + 2 * ALIGN_UP(sizeof(ObjectRegion) * region_capacity, 64);
}

/**
 * Sets the memory of a store, object_store_open() has to be called before it is used
 *
 * @param ObjectStore*  store           Store
 * @param byte*         memory          object_store_memory_size() bytes (64 byte aligned)
 * @param int32         capacity        Max. resident objects
 * @param int32         region_capacity Max. regions of the window
 * @param uint32        type_count      Number of object types
 * @param uint16        file_version    Version of the files
 *
 * @return void
 */
inline
void object_store_init(
    ObjectStore* const __restrict store, byte* __restrict memory,
    int32 capacity, int32 region_capacity, uint32 type_count, uint16 file_version
) NO_EXCEPT
{
    // The region of a slot is stored with 16 bit
    ASSERT_TRUE(region_capacity <= INT16_MAX);

    ZERO_PTR(store);
    store->capacity = capacity;
    store->region_capacity = region_capacity;
    store->type_count = type_count;
    store->file_version = file_version;

    store->objects = (MapObject *) memory;
    memory += ALIGN_UP(sizeof(MapObject) * capacity, 64);
    store->slot_region = (int16 *) memory;
    memory += ALIGN_UP(sizeof(int16) * capacity, 64);
    store->next = (int32 *) memory;
    memory += ALIGN_UP(sizeof(int32) * capacity, 64);
    store->prev = (int32 *) memory;
    memory += ALIGN_UP(sizeof(int32) * capacity, 64);
    store->regions = (ObjectRegion *) memory;
    memory += ALIGN_UP(sizeof(ObjectRegion) * region_capacity, 64);
    store->regions_old = (ObjectRegion *) memory;
}

/**
 * Region of a world position (positions outside of the window belong to the border regions)
 *
 * @param const ObjectRegionWindow* window      Window
 * @param const f32*                position    World position
 *
 * @return int32 Region index (rz * regions_x + rx)
 */
FORCE_INLINE
int32 object_region_index(
    const ObjectRegionWindow* const __restrict window,
    const f32* const __restrict position
) NO_EXCEPT
{
    const int32 rx = (int32) floorf((position[0] + window->border) / window->region_size) - window->origin_x;
    const int32 rz = (int32) floorf((position[2] + window->border) / window->region_size) - window->origin_z;

    return oms_clamp(rz, 0, window->regions_z - 1) * window->regions_x + oms_clamp(rx, 0, window->regions_x - 1);
}

/**
 * Squared distance of a point (x, z) to a region [world units]
 *
 * @param const ObjectRegionWindow* window  Window
 * @param int32                     region  Region index
 * @param f32                       x       World x
 * @param f32                       z       World z
 *
 * @return f32
 */
FORCE_INLINE
f32 object_region_distance2(const ObjectRegionWindow* const window, int32 region, f32 x, f32 z) NO_EXCEPT
{
    const f32 min_x = (f32) (window->origin_x + region % window->regions_x) * window->region_size - window->border;
    const f32 min_z = (f32) (window->origin_z + region / window->regions_x) * window->region_size - window->border;

    const f32 dx = oms_max(oms_max(min_x - x, x - min_x - window->region_size), 0.0f);
    const f32 dz = oms_max(oms_max(min_z - z, z - min_z - window->region_size), 0.0f);

    return dx * dx + dz * dz;
}

/**
 * Coordinate of a region in the whole map
 *
 * @param const ObjectRegionWindow* window  Window
 * @param int32                     region  Region index
 * @param int32*                    ax      Absolute region x (output)
 * @param int32*                    az      Absolute region z (output)
 *
 * @return void
 */
FORCE_INLINE
void object_region_absolute(
    const ObjectRegionWindow* const window,
    int32 region,
    int32* const ax,
    int32* const az
) NO_EXCEPT
{
    *ax = window->absolute_x + region % window->regions_x;
    *az = window->absolute_z + region / window->regions_x;
}

/**
 * Min. corner of a region in local world units (x/z), origin of the positions in the file
 *
 * @param const ObjectRegionWindow* window  Window
 * @param int32                     region  Region index
 * @param f32*                      x       Output
 * @param f32*                      z       Output
 *
 * @return void
 */
FORCE_INLINE
void object_region_origin(const ObjectRegionWindow* const window, int32 region, f32* const x, f32* const z) NO_EXCEPT
{
    *x = (f32) (window->origin_x + region % window->regions_x) * window->region_size;
    *z = (f32) (window->origin_z + region / window->regions_x) * window->region_size;
}

/**
 * Path of the object file of an absolute region
 *
 * @param const char*   directory   Object directory of the map
 * @param int32         ax          Absolute region x
 * @param int32         az          Absolute region z
 * @param char*         path        Output (PATH_MAX_LENGTH)
 * @param char*         dir         Directory of the file (optional output)
 *
 * @return void
 */
inline
void object_region_path_absolute(
    const char* const __restrict directory, int32 ax, int32 az,
    char* const __restrict path, char* const __restrict dir = NULL
) NO_EXCEPT
{
    char d[PATH_MAX_LENGTH];
    sprintf_fast(
        d,
        (int32) sizeof(d),
        "%s/%d_%d",
        directory,
        floor_div(ax, OBJECT_REGION_SHARD),
        floor_div(az, OBJECT_REGION_SHARD)
    );
    sprintf_fast(path, PATH_MAX_LENGTH, "%s/o_%d_%d.omso", d, ax, az);

    if (dir) {
        memcpy(dir, d, sizeof(d));
    }
}

/**
 * Path of the object file of a window region
 *
 * @param const ObjectStore*    store   Store
 * @param int32                 region  Window region index
 * @param char*                 path    Output (PATH_MAX_LENGTH)
 *
 * @return void
 */
inline
void object_region_path(const ObjectStore* const __restrict store, int32 region, char* const __restrict path) NO_EXCEPT
{
    int32 ax, az;
    object_region_absolute(&store->window, region, &ax, &az);
    object_region_path_absolute(store->directory, ax, az, path);
}

/**
 * Initializes an empty store for a map (no region is resident)
 *
 * @param ObjectStore*              store       Store
 * @param const char*               directory   Directory of the region files
 * @param uint64                    next_id     First id of new objects
 * @param const ObjectRegionWindow* window      Window
 *
 * @return void
 */
inline
void object_store_open(
    ObjectStore* const __restrict store, const char* const __restrict directory, uint64 next_id,
    const ObjectRegionWindow* const __restrict window
) NO_EXCEPT
{
    ASSERT_TRUE(window->region_count <= store->region_capacity);

    sprintf_fast(store->directory, (int32) sizeof(store->directory), "%s", directory);
    store->window = *window;
    store->stream_valid = false;
    memset(store->objects, 0, sizeof(MapObject) * store->capacity);
    list_pool_clear(&store->actions);

    // All slots are free
    for (int32 i = 0; i < store->capacity; ++i) {
        store->next[i] = i + 1 < store->capacity ? i + 1 : -1;
        store->prev[i] = -1;
        store->slot_region[i] = -1;
    }

    store->free_first = 0;

    for (int32 i = 0; i < store->window.region_count; ++i) {
        store->regions[i].resident = false;
        store->regions[i].dirty = false;
        store->regions[i].first = -1;
        store->regions[i].count = 0;
        store->regions[i].revision = 0;
    }

    store->count = 0;
    store->used_end = 0;
    store->next_id = next_id ? next_id : 1;
    ++store->version;
}

/**
 * Takes a free slot + links it into a region (the caller fills the object)
 *
 * @param ObjectStore*  store   Store
 * @param int32         region  Region index
 *
 * @return int32 Slot, -1 if the pool is full
 */
static inline
int32 object_slot_alloc(ObjectStore* const store, int32 region) NO_EXCEPT
{
    const int32 slot = store->free_first;
    if (slot < 0) {
        return -1;
    }

    store->free_first = store->next[slot];

    ObjectRegion* const r = &store->regions[region];
    store->slot_region[slot] = (int16) region;
    store->prev[slot] = -1;
    store->next[slot] = r->first;
    if (r->first >= 0) {
        store->prev[r->first] = slot;
    }

    r->first = slot;
    ++r->count;

    ++store->count;
    store->used_end = oms_max(store->used_end, slot + 1);

    return slot;
}

/**
 * Unlinks a slot from its region + returns it to the free list
 *
 * @param ObjectStore*  store   Store
 * @param int32         slot    Slot
 *
 * @return void
 */
static inline
void object_slot_free(ObjectStore* const store, int32 slot) NO_EXCEPT
{
    ObjectRegion* const r = &store->regions[store->slot_region[slot]];

    if (store->prev[slot] >= 0) {
        store->next[store->prev[slot]] = store->next[slot];
    } else {
        r->first = store->next[slot];
    }

    if (store->next[slot] >= 0) {
        store->prev[store->next[slot]] = store->prev[slot];
    }

    --r->count;

    memset(&store->objects[slot], 0, sizeof(MapObject));
    store->slot_region[slot] = -1;
    store->prev[slot] = -1;
    store->next[slot] = store->free_first;
    store->free_first = slot;

    --store->count;
    while (store->used_end > 0 && !store->objects[store->used_end - 1].id) {
        --store->used_end;
    }
}

/**
 * Loads the objects of a region from its file (an empty region if the file doesn't exist)
 *
 * @param ObjectStore*  store   Store
 * @param int32         region  Region index
 *
 * @return bool false if the file is corrupted or the pool is full (the region is resident anyway, with the loaded objects)
 */
inline
bool object_store_region_load(ObjectStore* const store, int32 region) NO_EXCEPT
{
    ObjectRegion* const r = &store->regions[region];
    if (r->resident) {
        return true;
    }

    r->resident = true;
    r->dirty = false;
    r->first = -1;
    r->count = 0;
    r->revision = 0;
    ++store->version;

    int32 ax, az;
    object_region_absolute(&store->window, region, &ax, &az);

    char path[PATH_MAX_LENGTH];
    object_region_path_absolute(store->directory, ax, az, path);

    FileHandle fh = file_read_handle_shared(path);
    if (!fh) {
        return true;
    }

    f32 origin_x, origin_z;
    object_region_origin(&store->window, region, &origin_x, &origin_z);

    ObjectFileHeader header;
    if (!object_file_header_read(fh, &header)
        || header.version != store->file_version
        || header.record_size != sizeof(MapObject)
        || header.region_x != ax
        || header.region_z != az
    ) {
        file_close_handle(fh);
        LOG_1("[ERROR] Object store: invalid file %s", path);

        return false;
    }

    r->revision = header.revision;

    bool ok = true;
    uint64 action_offset = sizeof(header) + (uint64) header.count * sizeof(MapObject);
    uint32 actions_left = header.action_count;
    MapObject records[OBJECT_STORE_READ_RECORDS];
    for (uint32 i = 0; i < header.count; ++i) {
        const uint32 index = MODULO_2(i, OBJECT_STORE_READ_RECORDS);
        if (!index) {
            const uint32 size = (uint32) sizeof(MapObject) * oms_min(
                header.count - i,
                (uint32) OBJECT_STORE_READ_RECORDS
            );
            if (file_read_at(fh, sizeof(header) + (uint64) i * sizeof(MapObject), records, size) != size) {
                ok = false;
                break;
            }
        }

        MapObject* const record = &records[index];

        // The actions of invalid objects are skipped
        const uint32 action_count = record->actions;
        const uint64 action_start = action_offset;
        record->actions = 0;
        if (action_count > actions_left) {
            LOG_1("[ERROR] Object store: missing actions in %s", path);
            ok = false;
            break;
        }
        action_offset += (uint64) action_count * store->actions.element_size;
        actions_left -= action_count;

        if (!map_object_is_valid(record, store->type_count)) {
            LOG_1("[ERROR] Object store: invalid object in %s", path);
            continue;
        }

        // Region relative -> window
        record->position[0] += origin_x;
        record->position[2] += origin_z;

        const int32 slot = object_slot_alloc(store, region);
        if (slot < 0) {
            LOG_1("[ERROR] Object store: too many resident objects, objects of %s are missing", path);
            ok = false;
            break;
        }

        store->objects[slot] = *record;

        if (action_count) {
            const uint16 handle = list_pool_create(&store->actions, NULL, (int32) action_count);
            const uint32 size = store->actions.element_size * action_count;
            int32 count;
            byte* const actions = (byte *) list_pool_get(&store->actions, handle, &count);
            if (!actions || file_read_at(fh, action_start, actions, size) != size) {
                LOG_1("[ERROR] Object store: can't load the actions of an object in %s", path);
                ok = false;
            } else {
                for (uint32 j = 0; store->action_clamp && j < action_count; ++j) {
                    store->action_clamp(actions + (size_t) j * store->actions.element_size);
                }

                store->objects[slot].actions = handle;
            }
        }

        if ((record->id >> MAP_OBJECT_ID_CREATOR_SHIFT) == 0 && record->id >= store->next_id) {
            store->next_id = record->id + 1;
        }
    }

    file_close_handle(fh);

    return ok;
}

/**
 * Removes the objects of a region from memory (only clean regions, the caller checks dirty)
 *
 * @param ObjectStore*  store   Store
 * @param int32         region  Region index
 *
 * @return void
 */
inline
void object_store_region_unload(ObjectStore* const store, int32 region) NO_EXCEPT
{
    ObjectRegion* const r = &store->regions[region];
    if (!r->resident) {
        return;
    }

    while (r->first >= 0) {
        object_slot_free(store, r->first);
    }

    r->resident = false;
    ++store->version;
}

/**
 * Makes the region of a position resident (edits, undo)
 *
 * @param ObjectStore*  store       Store
 * @param const f32*    position    World position
 *
 * @return int32 Region index
 */
inline
int32 object_store_require(ObjectStore* const __restrict store, const f32* const __restrict position) NO_EXCEPT
{
    const int32 region = object_region_index(&store->window, position);
    object_store_region_load(store, region);

    return region;
}

/**
 * Loads the regions around a position + unloads the far regions (update thread)
 *
 * @param ObjectStore*  store           Store
 * @param f32           x               World x (camera)
 * @param f32           z               World z (camera)
 * @param f32           distance        Regions are loaded within this distance [world units]
 * @param f32           hysteresis      Regions are unloaded beyond distance + hysteresis
 * @param f32           move_distance   The pass is skipped while the camera stays within this distance of the last pass
 *                                              and nothing changed the regions, must stay well below the hysteresis
 * @param bool                  allow_unload    false while a save is running (its regions must stay resident if it fails)
 *
 * @return int32 Number of loaded + unloaded regions
 */
inline
int32 object_store_stream(
    ObjectStore* const store, f32 x, f32 z,
    f32 distance, f32 hysteresis, f32 move_distance, bool allow_unload
) NO_EXCEPT
{
    const f32 load2 = distance * distance;
    const f32 unload2 = (distance + hysteresis) * (distance + hysteresis);

    // Nothing to do if the camera barely moved and no region changed since the last pass
    // (load/unload/edit/shift increment the version, the end of a save changes allow_unload)
    const f32 move_x = x - store->stream_x;
    const f32 move_z = z - store->stream_z;
    if (store->stream_valid
        && store->stream_version == store->version
        && store->stream_unload == allow_unload
        && store->stream_distance == distance
        && move_x * move_x + move_z * move_z < move_distance * move_distance
    ) {
        return 0;
    }

    int32 changed = 0;
    for (int32 i = 0; i < store->window.region_count; ++i) {
        ObjectRegion* const r = &store->regions[i];
        const f32 distance2 = object_region_distance2(&store->window, i, x, z);

        if (!r->resident && distance2 <= load2) {
            object_store_region_load(store, i);
            ++changed;
        } else if (r->resident && allow_unload && !r->dirty && distance2 > unload2) {
            object_store_region_unload(store, i);
            ++changed;
        }
    }

    store->stream_x = x;
    store->stream_z = z;
    store->stream_distance = distance;
    store->stream_version = store->version;
    store->stream_unload = allow_unload;
    store->stream_valid = true;

    return changed;
}

/**
 * Resident regions within a distance (spatial queries: picking, rendering)
 *
 * The nearest regions are first -> a caller with a limited number of objects loses the farthest ones
 *
 * @param const ObjectStore*    store       Store
 * @param f32                   x           World x
 * @param f32                   z           World z
 * @param f32                   distance    Max. distance
 * @param int32*                out         Region indices (store->window.region_count)
 *
 * @return int32 Number of regions
 */
inline
int32 object_store_regions_near(
    const ObjectStore* const __restrict store,
    f32 x,
    f32 z,
    f32 distance,
    int32* const __restrict out
) NO_EXCEPT
{
    int32 count = 0;
    for (int32 i = 0; i < store->window.region_count; ++i) {
        if (!store->regions[i].resident || !store->regions[i].count) {
            continue;
        }

        const f32 distance2 = object_region_distance2(&store->window, i, x, z);
        if (distance2 > distance * distance) {
            continue;
        }

        int32 j = count++;
        for (; j > 0 && object_region_distance2(&store->window, out[j - 1], x, z) > distance2; --j) {
            out[j] = out[j - 1];
        }
        out[j] = i;
    }

    return count;
}

/**
 * Marks the region of a slot as changed
 *
 * @param ObjectStore*  store   Store
 * @param int32         region  Region index
 *
 * @return void
 */
FORCE_INLINE
void object_store_mark(ObjectStore* const store, int32 region) NO_EXCEPT
{
    store->regions[region].dirty = true;
    ++store->version;
}

/**
 * Checks if the store has unsaved changes
 *
 * @param const ObjectStore* store Store
 *
 * @return bool
 */
inline
bool object_store_is_dirty(const ObjectStore* const store) NO_EXCEPT
{
    for (int32 i = 0; i < store->window.region_count; ++i) {
        if (store->regions[i].dirty) {
            return true;
        }
    }

    return false;
}

/**
 * Finds the slot of a resident object
 *
 * @param const ObjectStore*    store   Store
 * @param uint64                id      Object id
 *
 * @return int32 Slot or -1 (not resident or doesn't exist)
 */
inline
int32 object_store_find(const ObjectStore* const store, uint64 id) NO_EXCEPT
{
    if (!id) {
        return -1;
    }

    for (int32 i = 0; i < store->used_end; ++i) {
        if (store->objects[i].id == id) {
            return i;
        }
    }

    return -1;
}

/**
 * Adds an object (a new id is assigned if object->id is 0, otherwise the id is kept, e.g. undo of a removal)
 * The region of the object is loaded if it isn't resident
 *
 * @param ObjectStore*      store   Store
 * @param const MapObject*  object  Object
 *
 * @return MapObject* NULL if the pool is full
 */
inline
MapObject* object_store_add(ObjectStore* const __restrict store, const MapObject* const __restrict object) NO_EXCEPT
{
    const int32 region = object_store_require(store, object->position);

    const int32 slot = object_slot_alloc(store, region);
    if (slot < 0) {
        return NULL;
    }

    MapObject* const dst = &store->objects[slot];
    *dst = *object;

    if (!dst->id) {
        dst->id = store->next_id++;
    } else if (dst->id >= store->next_id && (dst->id >> MAP_OBJECT_ID_CREATOR_SHIFT) == 0) {
        store->next_id = dst->id + 1;
    }

    ++dst->revision;
    dst->modified = system_time();

    object_store_mark(store, region);

    return dst;
}

/**
 * Removes a resident object
 *
 * @param ObjectStore*  store   Store
 * @param uint64        id      Object id
 * @param MapObject*    removed Copy of the removed object (optional)
 *
 * @return bool
 */
inline
bool object_store_remove(ObjectStore* const __restrict store, uint64 id, MapObject* const __restrict removed) NO_EXCEPT
{
    const int32 slot = object_store_find(store, id);
    if (slot < 0) {
        return false;
    }

    if (removed) {
        *removed = store->objects[slot];
    }

    const int32 region = store->slot_region[slot];
    object_slot_free(store, slot);
    object_store_mark(store, region);

    return true;
}

/**
 * Updates a resident object (transform/properties), moves it into another region if its position requires it
 *
 * @param ObjectStore*      store   Store
 * @param const MapObject*  object  New data (the id must exist)
 *
 * @return MapObject* NULL if the object isn't resident
 */
inline
MapObject* object_store_update(ObjectStore* const __restrict store, const MapObject* const __restrict object) NO_EXCEPT
{
    int32 slot = object_store_find(store, object->id);
    if (slot < 0) {
        return NULL;
    }

    const uint32 revision = store->objects[slot].revision;
    const int32 old_region = store->slot_region[slot];
    const int32 new_region = object_region_index(&store->window, object->position);

    if (new_region != old_region) {
        // Moved into another region: removed from the old file, added to the new one
        object_store_region_load(store, new_region);
        object_slot_free(store, slot);
        object_store_mark(store, old_region);

        slot = object_slot_alloc(store, new_region);
        if (slot < 0) {
            return NULL;
        }
    }

    MapObject* const dst = &store->objects[slot];
    *dst = *object;
    dst->revision = revision + 1;
    dst->modified = system_time();
    object_store_mark(store, new_region);

    return dst;
}

/**
 * Snapshot of the changed regions for an asynchronous save
 */
struct ObjectSaveRegion {
    int32 region;

    // Absolute region coordinate
    int32 region_x;
    int32 region_z;

    // Records of the region in ObjectSaveBatch::records
    int32 first;
    int32 count;

    // Actions of the region in ObjectSaveBatch::actions
    int32 action_first;
    int32 action_count;

    uint64 revision;
};

struct ObjectSaveBatch {
    char directory[PATH_MAX_LENGTH];
    uint16 file_version;

    int32 region_count;
    ObjectSaveRegion* regions;

    int32 count;
    MapObject* records;

    // MapObject::actions of the records is the number of actions
    int32 action_count;
    uint32 action_size;
    byte* actions;
};

/**
 * Memory of a save batch that can store all objects of a store
 *
 * @param int32     capacity        Max. resident objects of the store
 * @param int32     region_capacity Max. regions of the window
 * @param uint32    action_size     Bytes per list element
 * @param uint32    action_capacity Max. list elements
 *
 * @return size_t
 */
inline
size_t object_save_batch_memory_size(
    int32 capacity,
    int32 region_capacity,
    uint32 action_size,
    uint32 action_capacity
) NO_EXCEPT
{
    return ALIGN_UP(sizeof(ObjectSaveRegion) * region_capacity, 64)
        + ALIGN_UP(sizeof(MapObject) * capacity, 64)
        + ALIGN_UP((size_t) action_size * action_capacity, 64);
}

/**
 * Sets the memory of a save batch
 *
 * @param ObjectSaveBatch*      batch   Batch
 * @param byte*                 memory  object_save_batch_memory_size() bytes with the sizes of the store (64 byte aligned)
 * @param const ObjectStore*    store   Store (initialized incl. the pool of its lists)
 *
 * @return void
 */
inline
void object_save_batch_init(
    ObjectSaveBatch* const __restrict batch, byte* __restrict memory, const ObjectStore* const __restrict store
) NO_EXCEPT
{
    ZERO_PTR(batch);
    batch->file_version = store->file_version;
    batch->action_size = store->actions.element_size;

    batch->regions = (ObjectSaveRegion *) memory;
    memory += ALIGN_UP(sizeof(ObjectSaveRegion) * store->region_capacity, 64);
    batch->records = (MapObject *) memory;
    memory += ALIGN_UP(sizeof(MapObject) * store->capacity, 64);
    batch->actions = memory;
}

/**
 * Copies the objects of the changed regions into a save batch and marks the regions clean
 *
 * If the save fails object_store_save_failed() marks them dirty again.
 * The regions of a running save must stay resident.
 *
 * @param ObjectStore*      store Store
 * @param ObjectSaveBatch*  batch Output
 *
 * @return int32 Number of regions
 */
inline
int32 object_store_snapshot(ObjectStore* const __restrict store, ObjectSaveBatch* const __restrict batch) NO_EXCEPT
{
    memcpy(batch->directory, store->directory, sizeof(batch->directory));
    batch->region_count = 0;
    batch->count = 0;
    batch->action_count = 0;

    for (int32 i = 0; i < store->window.region_count; ++i) {
        ObjectRegion* const r = &store->regions[i];
        if (!r->dirty) {
            continue;
        }

        ObjectSaveRegion* const out = &batch->regions[batch->region_count++];
        out->region = i;
        object_region_absolute(&store->window, i, &out->region_x, &out->region_z);
        out->first = batch->count;
        out->action_first = batch->action_count;
        out->revision = ++r->revision;

        // Positions relative to the region
        f32 origin_x, origin_z;
        object_region_origin(&store->window, i, &origin_x, &origin_z);

        for (int32 slot = r->first; slot >= 0 && batch->count < store->capacity; slot = store->next[slot]) {
            MapObject* const record = &batch->records[batch->count++];
            *record = store->objects[slot];
            record->position[0] -= origin_x;
            record->position[2] -= origin_z;

            // The objects don't share their lists -> all lists fit into the batch
            int32 action_count;
            const void* const actions = list_pool_get(&store->actions, record->actions, &action_count);
            ASSERT_TRUE((uint32) (batch->action_count + action_count) <= store->actions.capacity);
            if (actions) {
                memcpy(
                    batch->actions + (size_t) batch->action_count * batch->action_size,
                    actions,
                    (size_t) batch->action_size * action_count
                );
            }
            record->actions = (uint16) action_count;
            batch->action_count += action_count;
        }

        out->count = batch->count - out->first;
        out->action_count = batch->action_count - out->action_first;
        r->dirty = false;
    }

    return batch->region_count;
}

/**
 * Marks the regions of a failed save batch as dirty again
 *
 * @param ObjectStore*              store Store
 * @param const ObjectSaveBatch*    batch Batch
 *
 * @return void
 */
inline
void object_store_save_failed(
    ObjectStore* const __restrict store,
    const ObjectSaveBatch* const __restrict batch
) NO_EXCEPT
{
    for (int32 i = 0; i < batch->region_count; ++i) {
        store->regions[batch->regions[i].region].dirty = true;
    }
}

/**
 * Writes the object file of a region (temporary file + replace), an empty region deletes its file
 *
 * @param const ObjectSaveBatch*    batch   Batch
 * @param const ObjectSaveRegion*   region  Region of the batch
 *
 * @return bool
 */
inline
bool object_region_write(
    const ObjectSaveBatch* const __restrict batch, const ObjectSaveRegion* const __restrict region
) NO_EXCEPT
{
    char path[PATH_MAX_LENGTH];
    char dir[PATH_MAX_LENGTH];
    object_region_path_absolute(batch->directory, region->region_x, region->region_z, path, dir);

    if (!region->count) {
        return !file_exists(path) || file_delete(path);
    }

    if (!directory_exists(dir) && !directory_tree_create(dir)) {
        LOG_1("[ERROR] Object store: can't create %s", dir);

        return false;
    }

    char temp[PATH_MAX_LENGTH + 8];
    sprintf_fast(temp, (int32) sizeof(temp), "%s.tmp", path);

    FileHandle fh = file_read_write_handle(temp, FILE_OPEN_MODE_TRUNCATE);
    if (!fh) {
        LOG_1("[ERROR] Object store: can't open %s", temp);

        return false;
    }

    ObjectFileHeader header = {};
    header.version = batch->file_version;
    header.header_size = (uint16) sizeof(ObjectFileHeader);
    header.record_size = (uint32) sizeof(MapObject);
    header.count = (uint32) region->count;
    header.revision = region->revision;
    header.region_x = region->region_x;
    header.region_z = region->region_z;
    header.action_count = (uint32) region->action_count;

    bool ok = file_write_at(fh, 0, &header, sizeof(header))
        && file_write_at(
            fh,
            sizeof(header),
            batch->records + region->first,
            (uint32) (sizeof(MapObject) * region->count)
        )
        && (!region->action_count || file_write_at(
            fh,
            sizeof(header) + sizeof(MapObject) * (uint64) region->count,
            batch->actions + (size_t) region->action_first * batch->action_size,
            batch->action_size * (uint32) region->action_count
        ));

    file_flush(fh);
    file_close_handle(fh);

    if (!ok) {
        file_delete(temp);

        return false;
    }

    return file_replace(temp, path);
}

/**
 * Writes a save batch (one file per changed region)
 *
 * @param const ObjectSaveBatch* batch Batch
 *
 * @return bool
 */
inline
bool object_save_batch_write(const ObjectSaveBatch* const batch) NO_EXCEPT
{
    bool ok = true;
    for (int32 i = 0; i < batch->region_count; ++i) {
        ok &= object_region_write(batch, &batch->regions[i]);
    }

    return ok;
}

/**
 * Moves the store with the map window (positions are local to the window)
 *
 * The regions that leave the window are unloaded (they must be clean),
 * the resident objects of the other regions keep their slots (entities refer to them).
 *
 * @param ObjectStore*  store   Store
 * @param int32         drx     Window movement in regions (x)
 * @param int32         drz     Window movement in regions (z)
 *
 * @return void
 */
inline
void object_store_shift(ObjectStore* const store, int32 drx, int32 drz) NO_EXCEPT
{
    // Regions that leave the window
    for (int32 region = 0; region < store->window.region_count; ++region) {
        const int32 rx = region % store->window.regions_x - drx;
        const int32 rz = region / store->window.regions_x - drz;
        if ((uint32) rx >= (uint32) store->window.regions_x || (uint32) rz >= (uint32) store->window.regions_z) {
            object_store_region_unload(store, region);
        }
    }

    // New region (rx, rz) = old region (rx + drx, rz + drz)
    ObjectRegion* const old_regions = store->regions;
    store->regions = store->regions_old;
    store->regions_old = old_regions;

    for (int32 region = 0; region < store->window.region_count; ++region) {
        const int32 rx = region % store->window.regions_x;
        const int32 rz = region / store->window.regions_x;
        const int32 sx = rx + drx;
        const int32 sz = rz + drz;

        ObjectRegion* const r = &store->regions[region];
        if ((uint32) sx < (uint32) store->window.regions_x && (uint32) sz < (uint32) store->window.regions_z) {
            *r = old_regions[sz * store->window.regions_x + sx];
        } else {
            r->resident = false;
            r->dirty = false;
            r->first = -1;
            r->count = 0;
            r->revision = 0;
        }
    }

    const f32 dx = (f32) drx * store->window.region_size;
    const f32 dz = (f32) drz * store->window.region_size;

    for (int32 slot = 0; slot < store->used_end; ++slot) {
        if (!store->objects[slot].id) {
            continue;
        }

        // The regions of the remaining objects are still part of the window
        store->slot_region[slot] = (int16) (store->slot_region[slot] - drz * store->window.regions_x - drx);
        store->objects[slot].position[0] -= dx;
        store->objects[slot].position[2] -= dz;
    }

    store->window.absolute_x += drx;
    store->window.absolute_z += drz;
    ++store->version;
}

/**
 * Checks if the regions that would leave the window are saved
 *
 * @param const ObjectStore*    store   Store
 * @param int32                 drx     Window movement in regions (x)
 * @param int32                 drz     Window movement in regions (z)
 *
 * @return bool
 */
inline
bool object_store_shift_clean(const ObjectStore* const store, int32 drx, int32 drz) NO_EXCEPT
{
    for (int32 region = 0; region < store->window.region_count; ++region) {
        const int32 rx = region % store->window.regions_x - drx;
        const int32 rz = region / store->window.regions_x - drz;
        if (((uint32) rx >= (uint32) store->window.regions_x || (uint32) rz >= (uint32) store->window.regions_z)
            && store->regions[region].dirty
        ) {
            return false;
        }
    }

    return true;
}

#endif
