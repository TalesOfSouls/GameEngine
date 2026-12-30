/**
 * Far objects: the objects of a map behind the resident regions of the object store
 *
 * The object store only contains the regions around the camera (editable, complete objects). Behind them only the objects
 * that are large enough to be visible are needed. A job reads them from the region files into a compact set:
 *
 *      visible distance of an object = distance of its type (size of the model * factor, set by the app) * scale
 *
 * The distance of a region decides which objects of its file are kept. It is rounded down to a power of two (level), the
 * file is only read again if the region needs smaller objects than before, otherwise the objects of the last set are copied.
 *
 * Threads:
 *      update thread: decides when a new set is needed, reads the published set
 *      pool job:      builds the other set (reads the published one + the files)
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_OBJECT_FAR_H
#define COMS_OBJECT_FAR_H

#include "../stdlib/Stdlib.h"
#include "../log/Log.h"
#include "../thread/Atomic.h"
#include "../system/FileUtils.cpp"
#include "MapObject.h"
#include "ObjectStore.h"
#include "ObjectVisual.h"
#include <math.h>

// A new set is built once the camera is this far away from the center of the current one [world units]
#define OBJECT_FAR_MOVE_DISTANCE 128.0f

// The set is complete as long as the camera stays within this distance of its center (it moves during the build) [world units]
#define OBJECT_FAR_MARGIN 192.0f

// Regions closer than this contain all objects [world units]
#define OBJECT_FAR_LEVEL_MIN 256.0f

// Max. regions per axis of a set
#define OBJECT_FAR_REGIONS_MAX 35

// ObjectFarInstance::sections of the objects with the colors of their model
#define OBJECT_FAR_SECTIONS_NONE 0xFFFFFFFF

// Look of an object from its custom entity state
typedef void (*ObjectFarVisualFunc)(
    const void* user, uint32 type, const byte* properties, uint32 property_size, ObjectVisual* visual
);

struct ObjectFarInstance {
    // x/z relative to the min. corner of the region
    f32 position[3];
    f32 rotation[4];
    f32 scale[3];

    uint32 type;

    // Same seed as ObjectRenderInstance::flags
    uint32 seed;

    // Visible up to this distance because of its size [world units]
    f32 distance;

    // Index in ObjectFarSet::sections
    uint32 sections;

    ObjectVisual visual;
};

struct ObjectFarRegion {
    // The file was read (or doesn't exist), false = outside of the distance or always resident in the object store
    bool is_loaded;

    // The file changed since it was read
    bool is_stale;

    // Revision of the file + the one of the object store the file was read for
    uint64 revision;
    uint64 store_revision;

    // Objects with a smaller visible distance are missing
    f32 level;

    // Objects in ObjectFarSet::instances
    int32 first;
    int32 count;
};

struct ObjectFarSet {
    // Regions per axis, first region in the whole map
    int32 dim;
    int32 absolute_x;
    int32 absolute_z;
    ObjectFarRegion regions[OBJECT_FAR_REGIONS_MAX * OBJECT_FAR_REGIONS_MAX];

    // Loaded regions, the nearest ones first
    int32 order_count;
    int32 order[OBJECT_FAR_REGIONS_MAX * OBJECT_FAR_REGIONS_MAX];

    int32 count;
    ObjectFarInstance* instances;

    // Colors of the sections of the objects that differ from their model
    int32 section_count;
    uint32 (*sections)[MAP_OBJECT_SECTION_MAX];

    // Position the set was built around: region in the whole map + position in it [world units]
    int32 center_x;
    int32 center_z;
    f32 offset_x;
    f32 offset_z;

    // Distances the set was built for [world units]
    f32 distance;
    f32 near_distance;
};

struct ObjectFar {
    ObjectFarSet sets[2];

    int32 capacity;
    int32 section_capacity;

    // Visible distance per type for the scale 1, 0 = never part of the far objects [world units]
    uint32 type_count;
    f32* type_distances;

    // Current set (update thread), -1 = none
    int32 published;

    // Incremented by every change of the current set
    uint32 version;

    // 1 = the job runs, 2 = it is done
    atomic<uint32> running;

    // A reset during a build discards the build
    uint32 generation;
    uint32 build_generation;
    int32 build_set;

    // The other set belongs to the same map, its regions can be copied
    bool build_old;

    // Job input
    char directory[PATH_MAX_LENGTH];
    uint16 file_version;
    f32 region_size;
    ObjectFarVisualFunc visual;
    const void* visual_user;
};

/**
 * Memory of the far objects
 *
 * @param int32     capacity            Max. objects of a set
 * @param int32     section_capacity    Max. objects of a set with own section colors
 * @param uint32    type_count          Number of object types
 *
 * @return size_t
 */
inline
size_t object_far_memory_size(int32 capacity, int32 section_capacity, uint32 type_count) NO_EXCEPT
{
    return ALIGN_UP(sizeof(f32) * type_count, 64)
        + 2 * ALIGN_UP(sizeof(ObjectFarInstance) * capacity, 64)
        + 2 * ALIGN_UP(sizeof(uint32) * MAP_OBJECT_SECTION_MAX * section_capacity, 64);
}

/**
 * Initializes the far objects (no set)
 *
 * @param ObjectFar*    objects             Far objects
 * @param byte*         memory              object_far_memory_size() bytes (64 byte aligned)
 * @param int32         capacity            Max. objects of a set
 * @param int32         section_capacity    Max. objects of a set with own section colors
 * @param uint32        type_count          Number of object types
 *
 * @return void
 */
inline
void object_far_init(
    ObjectFar* const __restrict objects, byte* __restrict memory,
    int32 capacity, int32 section_capacity, uint32 type_count
) NO_EXCEPT
{
    objects->capacity = capacity;
    objects->section_capacity = section_capacity;
    objects->type_count = type_count;

    objects->type_distances = (f32 *) memory;
    memset(objects->type_distances, 0, sizeof(f32) * type_count);
    memory += ALIGN_UP(sizeof(f32) * type_count, 64);

    for (int32 i = 0; i < 2; ++i) {
        ObjectFarSet* const set = &objects->sets[i];
        set->dim = 0;
        set->order_count = 0;
        set->count = 0;
        set->section_count = 0;

        set->instances = (ObjectFarInstance *) memory;
        memory += ALIGN_UP(sizeof(ObjectFarInstance) * capacity, 64);
        set->sections = (uint32 (*)[MAP_OBJECT_SECTION_MAX]) memory;
        memory += ALIGN_UP(sizeof(uint32) * MAP_OBJECT_SECTION_MAX * section_capacity, 64);
    }

    objects->published = -1;
    objects->version = 0;
    objects->running.store(0);
    objects->generation = 0;
}

/**
 * Removes the current set (map switch, the far objects are disabled), a running build is discarded (update thread)
 *
 * @param ObjectFar* objects Far objects
 *
 * @return void
 */
inline
void object_far_reset(ObjectFar* const objects) NO_EXCEPT
{
    ++objects->generation;
    ++objects->version;
    objects->published = -1;
}

/**
 * Region of a set
 *
 * @param const ObjectFarSet*   set Set
 * @param int32                 ax  Region in the whole map (x)
 * @param int32                 az  Region in the whole map (z)
 *
 * @return const ObjectFarRegion* NULL if the region isn't loaded
 */
inline
const ObjectFarRegion* object_far_region(const ObjectFarSet* const set, int32 ax, int32 az) NO_EXCEPT
{
    const int32 rx = ax - set->absolute_x;
    const int32 rz = az - set->absolute_z;
    if ((uint32) rx >= (uint32) set->dim || (uint32) rz >= (uint32) set->dim) {
        return NULL;
    }

    const ObjectFarRegion* const region = &set->regions[rz * set->dim + rx];

    return region->is_loaded ? region : NULL;
}

/**
 * Finds the regions of the current set that were saved since their file was read
 *
 * @param ObjectFar*            objects Far objects
 * @param const ObjectStore*    store   Object store
 *
 * @return bool true if there is at least one
 */
inline
bool object_far_stale_find(ObjectFar* const __restrict objects, const ObjectStore* const __restrict store) NO_EXCEPT
{
    ObjectFarSet* const set = &objects->sets[objects->published];

    bool found = false;
    for (int32 i = 0; i < store->window.region_count; ++i) {
        const ObjectRegion* const resident = &store->regions[i];
        if (!resident->resident || resident->dirty) {
            continue;
        }

        int32 ax, az;
        object_region_absolute(&store->window, i, &ax, &az);
        ObjectFarRegion* const region = (ObjectFarRegion *) object_far_region(set, ax, az);

        // Every revision is only tried once, the file of an empty region doesn't exist
        if (region && resident->revision != region->revision && resident->revision != region->store_revision) {
            region->store_revision = resident->revision;
            region->is_stale = true;
        }
        found |= region && region->is_stale;
    }

    return found;
}

/**
 * Checks if a new set is needed + prepares its build (update thread, not while the regions are saved)
 *
 * @param ObjectFar*            objects         Far objects, the app updates type_distances, visual + visual_user before a build
 * @param const ObjectStore*    store           Object store
 * @param f32                   x               Camera x
 * @param f32                   z               Camera z
 * @param f32                   distance        Max. visible distance [world units]
 * @param f32                   near_distance   All regions within this distance are resident in the object store [world units]
 *
 * @return bool true = the caller has to start a job with object_far_build() + running = 2 afterwards
 */
inline
bool object_far_prepare(
    ObjectFar* const __restrict objects, const ObjectStore* const __restrict store,
    f32 x, f32 z, f32 distance, f32 near_distance
) NO_EXCEPT
{
    if (objects->running.load(memory_order_acquire)) {
        return false;
    }

    const ObjectRegionWindow* const window = &store->window;
    const f32 size = window->region_size;
    const int32 rx = floor_to_int32((x + window->border) / size);
    const int32 rz = floor_to_int32((z + window->border) / size);
    const int32 center_x = rx - window->origin_x + window->absolute_x;
    const int32 center_z = rz - window->origin_z + window->absolute_z;
    const f32 offset_x = x + window->border - (f32) rx * size;
    const f32 offset_z = z + window->border - (f32) rz * size;

    if (objects->published >= 0) {
        const ObjectFarSet* const current = &objects->sets[objects->published];
        const f32 dx = (f32) (center_x - current->center_x) * size + offset_x - current->offset_x;
        const f32 dz = (f32) (center_z - current->center_z) * size + offset_z - current->offset_z;
        const bool is_stale = object_far_stale_find(objects, store);

        if (!is_stale
            && current->distance == distance
            && current->near_distance == near_distance
            && dx * dx + dz * dz < OBJECT_FAR_MOVE_DISTANCE * OBJECT_FAR_MOVE_DISTANCE
        ) {
            return false;
        }
    }

    objects->build_set = objects->published == 0 ? 1 : 0;
    objects->build_old = objects->published >= 0;
    objects->build_generation = objects->generation;
    objects->file_version = store->file_version;
    objects->region_size = size;
    memcpy(objects->directory, store->directory, sizeof(objects->directory));

    ObjectFarSet* const set = &objects->sets[objects->build_set];
    set->center_x = center_x;
    set->center_z = center_z;
    set->offset_x = offset_x;
    set->offset_z = offset_z;
    set->distance = distance;
    set->near_distance = near_distance;

    objects->running.store(1, memory_order_release);

    return true;
}

/**
 * Reads the objects of a region file that are visible from the distance of the region (an empty region if there is no file)
 *
 * @param const ObjectFar*  objects Far objects
 * @param ObjectFarSet*     set     Set, the objects are added
 * @param ObjectFarRegion*  region  Region (level is set)
 * @param int32             ax      Region in the whole map (x)
 * @param int32             az      Region in the whole map (z)
 *
 * @return void
 */
static inline
void object_far_region_read(
    const ObjectFar* const __restrict objects, ObjectFarSet* const __restrict set, ObjectFarRegion* const __restrict region,
    int32 ax, int32 az
) NO_EXCEPT
{
    char path[PATH_MAX_LENGTH];
    object_region_path_absolute(objects->directory, ax, az, path);

    FileHandle fh = file_read_handle_shared(path);
    if (!fh) {
        return;
    }

    // The object store logs the invalid files + objects
    ObjectFileHeader header;
    if (!object_file_header_read(fh, &header)
        || header.version != objects->file_version
        || header.record_size != sizeof(MapObject)
        || header.region_x != ax
        || header.region_z != az
    ) {
        file_close_handle(fh);

        return;
    }

    region->revision = header.revision;

    MapObject records[OBJECT_STORE_READ_RECORDS];
    for (uint32 i = 0; i < header.count && set->count < objects->capacity; ++i) {
        const uint32 index = MODULO_2(i, OBJECT_STORE_READ_RECORDS);
        if (!index) {
            const uint32 size = (uint32) sizeof(MapObject) * oms_min(
                header.count - i,
                (uint32) OBJECT_STORE_READ_RECORDS
            );
            if (file_read_at(fh, sizeof(header) + (uint64) i * sizeof(MapObject), records, size) != size) {
                break;
            }
        }

        const MapObject* const record = &records[index];
        if (!map_object_is_valid(record, objects->type_count)) {
            continue;
        }

        const f32 scale = oms_max(fabsf(record->scale[0]), oms_max(fabsf(record->scale[1]), fabsf(record->scale[2])));
        f32 distance = objects->type_distances[record->type] * scale;
        if (distance > 0.0f && record->visible_distance > 0.0f) {
            distance = record->visible_distance;
        }
        if (distance <= region->level) {
            continue;
        }

        ObjectFarInstance* const instance = &set->instances[set->count++];
        memcpy(instance->position, record->position, sizeof(instance->position));
        memcpy(instance->rotation, record->rotation, sizeof(instance->rotation));
        memcpy(instance->scale, record->scale, sizeof(instance->scale));
        instance->type = record->type;
        instance->seed = (uint32) (record->id * 2654435761ULL);
        instance->distance = distance;

        if (objects->visual) {
            objects->visual(
                objects->visual_user, record->type, record->properties, record->property_size, &instance->visual
            );
        } else {
            object_visual_default(&instance->visual);
        }

        instance->sections = OBJECT_FAR_SECTIONS_NONE;
        if (set->section_count < objects->section_capacity && map_object_has_section_colors(record->section_colors)) {
            instance->sections = (uint32) set->section_count;
            memcpy(set->sections[set->section_count++], record->section_colors, sizeof(record->section_colors));
        }
    }

    file_close_handle(fh);
}

/**
 * Copies the objects of a region from the last set
 *
 * @param const ObjectFar*          objects     Far objects
 * @param ObjectFarSet*             set         Set, the objects are added
 * @param ObjectFarRegion*          region      Region (level is set)
 * @param const ObjectFarSet*       old         Last set
 * @param const ObjectFarRegion*    old_region  Same region in the last set
 *
 * @return void
 */
static inline
void object_far_region_copy(
    const ObjectFar* const __restrict objects, ObjectFarSet* const __restrict set, ObjectFarRegion* const __restrict region,
    const ObjectFarSet* const __restrict old, const ObjectFarRegion* const __restrict old_region
) NO_EXCEPT
{
    region->revision = old_region->revision;

    for (int32 i = 0; i < old_region->count && set->count < objects->capacity; ++i) {
        const ObjectFarInstance* const source = &old->instances[old_region->first + i];
        if (source->distance <= region->level) {
            continue;
        }

        ObjectFarInstance* const instance = &set->instances[set->count++];
        *instance = *source;

        if (source->sections != OBJECT_FAR_SECTIONS_NONE) {
            instance->sections = OBJECT_FAR_SECTIONS_NONE;
            if (set->section_count < objects->section_capacity) {
                instance->sections = (uint32) set->section_count;
                memcpy(set->sections[set->section_count++], old->sections[source->sections], sizeof(old->sections[0]));
            }
        }
    }
}

/**
 * Builds the prepared set (pool job)
 *
 * @param ObjectFar* objects Far objects
 *
 * @return void
 */
inline
void object_far_build(ObjectFar* const objects) NO_EXCEPT
{
    ObjectFarSet* const set = &objects->sets[objects->build_set];

    const ObjectFarSet* const old = objects->build_old ? &objects->sets[1 - objects->build_set] : NULL;

    const f32 size = objects->region_size;
    const f32 range = set->distance + OBJECT_FAR_MARGIN;
    const int32 radius = oms_min((int32) ceilf(range / size), (OBJECT_FAR_REGIONS_MAX - 1) / 2);

    set->dim = 2 * radius + 1;
    set->absolute_x = set->center_x - radius;
    set->absolute_z = set->center_z - radius;
    set->order_count = 0;
    set->count = 0;
    set->section_count = 0;
    memset(set->regions, 0, sizeof(set->regions));

    // Regions within the distance, the nearest ones first -> only the farthest objects are missing if there are too many
    f32 distances[OBJECT_FAR_REGIONS_MAX * OBJECT_FAR_REGIONS_MAX];
    for (int32 i = 0; i < set->dim * set->dim; ++i) {
        const f32 min_x = (f32) (i % set->dim - radius) * size - set->offset_x;
        const f32 min_z = (f32) (i / set->dim - radius) * size - set->offset_z;
        const f32 dx = oms_max(oms_max(min_x, -min_x - size), 0.0f);
        const f32 dz = oms_max(oms_max(min_z, -min_z - size), 0.0f);
        const f32 distance = sqrtf(dx * dx + dz * dz);

        // The near regions are always resident
        if (distance > range || distance + OBJECT_FAR_MARGIN <= set->near_distance) {
            continue;
        }

        int32 j = set->order_count++;
        for (; j > 0 && distances[j - 1] > distance; --j) {
            distances[j] = distances[j - 1];
            set->order[j] = set->order[j - 1];
        }
        distances[j] = distance;
        set->order[j] = i;
    }

    for (int32 i = 0; i < set->order_count; ++i) {
        const int32 index = set->order[i];
        const int32 ax = set->absolute_x + index % set->dim;
        const int32 az = set->absolute_z + index / set->dim;

        // Smallest visible distance that is needed while the camera is close to the center
        const f32 needed = distances[i] - OBJECT_FAR_MARGIN;
        f32 level = 0.0f;
        if (needed >= OBJECT_FAR_LEVEL_MIN) {
            level = OBJECT_FAR_LEVEL_MIN;
            while (level * 2.0f <= needed) {
                level *= 2.0f;
            }
        }

        ObjectFarRegion* const region = &set->regions[index];
        region->is_loaded = true;
        region->level = level;
        region->first = set->count;

        const ObjectFarRegion* const old_region = old ? object_far_region(old, ax, az) : NULL;
        region->store_revision = old_region ? old_region->store_revision : 0;
        if (old_region && !old_region->is_stale && old_region->level <= level) {
            object_far_region_copy(objects, set, region, old, old_region);
        } else {
            object_far_region_read(objects, set, region, ax, az);
        }

        region->count = set->count - region->first;
    }

    if (set->count >= objects->capacity) {
        LOG_1("[WARNING] Far objects: more than %d objects, the farthest ones are missing", objects->capacity);
    }
}

/**
 * Publishes the built set (update thread, running = 2)
 *
 * @param ObjectFar* objects Far objects
 *
 * @return void
 */
inline
void object_far_publish(ObjectFar* const objects) NO_EXCEPT
{
    if (objects->build_generation == objects->generation) {
        objects->published = objects->build_set;
        ++objects->version;
    }

    objects->running.store(0, memory_order_release);
}

#endif
