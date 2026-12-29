/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_OBJECT_MODEL_H
#define COMS_OBJECT_MODEL_H

#include "../stdlib/Stdlib.h"
#include "../hash/GeneralHash.h"
#include "../animation/AnimationEaseType.h"
#include "../compression/LZ4.h"

// Model file: models + material, animation, hitbox and particle libraries
// Text format: *.modeltxt (parsed by ModelParser.h, documented in Design-Documentation/File Formats/Model Format.md)
// Binary format: *.modelbin / asset archive payload (written by model_to_data, read by model_from_data)
// The same grammar is used for models, material libraries, animation libraries, hitbox libraries and particle libraries.
// A file is parsed in 2 passes. First model_measure() counts all elements so model_memory_size() can tell you how much
// memory to reserve, then model_parse() fills that memory.
// All arrays live in ONE memory block (ModelFile::data) which also makes the binary format trivial (model_to_data mostly copies the block)

#define MODEL_VERSION 1
#define MODEL_INVALID_ID 0xFFFFFFFF
#define MODEL_INVALID_BONE 0xFFFF
#define MODEL_MAX_BONE_INFLUENCES 4
#define MODEL_MEMORY_ALIGNMENT 16

/////////////////////////////////////////////////////////////
// Vertex
/////////////////////////////////////////////////////////////

// The memory order of the attributes is always the order below (= canonical order)
// The text layout line MUST use the same order
enum ModelVertexAttribute : uint32 {
    MODEL_VERTEX_POSITION = 1 << 0, // 3 x f32
    MODEL_VERTEX_NORMAL   = 1 << 1, // 3 x f32
    MODEL_VERTEX_TANGENT  = 1 << 2, // 4 x f32 (w = bitangent sign)
    MODEL_VERTEX_UV0      = 1 << 3, // 2 x f32
    MODEL_VERTEX_UV1      = 1 << 4, // 2 x f32 (e.g. lightmap, detail map)
    MODEL_VERTEX_COLOR    = 1 << 5, // 1 x uint32 (rgba8, r = lowest byte)
    MODEL_VERTEX_SECTION  = 1 << 6, // ModelVertexSection
    MODEL_VERTEX_SKIN     = 1 << 7, // 4 x uint16 bone index + 4 x f32 weight
};

#define MODEL_VERTEX_ATTRIBUTE_COUNT 8

// Byte size of every attribute in canonical order
static const uint32 MODEL_VERTEX_ATTRIBUTE_SIZE[MODEL_VERTEX_ATTRIBUTE_COUNT] = {
    12, 12, 16, 8, 8, 4, 4, 24
};

CONSTEXPR FORCE_INLINE
uint32 model_vertex_stride(uint32 layout) NO_EXCEPT
{
    uint32 stride = 0;
    for (int32 i = 0; i < MODEL_VERTEX_ATTRIBUTE_COUNT; ++i) {
        if (layout & (1 << i)) {
            stride += MODEL_VERTEX_ATTRIBUTE_SIZE[i];
        }
    }

    return stride;
}

// Byte offset of an attribute inside of a vertex, -1 if the layout doesn't contain the attribute
CONSTEXPR FORCE_INLINE
int32 model_vertex_offset(uint32 layout, ModelVertexAttribute attribute) NO_EXCEPT
{
    if (!(layout & attribute)) {
        return -1;
    }

    int32 offset = 0;
    for (int32 i = 0; i < MODEL_VERTEX_ATTRIBUTE_COUNT && (uint32) (1 << i) != (uint32) attribute; ++i) {
        if (layout & (1 << i)) {
            offset += MODEL_VERTEX_ATTRIBUTE_SIZE[i];
        }
    }

    return offset;
}

// ModelVertexSection::shade of a vertex that has the color of its section
#define MODEL_SECTION_SHADE_ONE 8192

// Color section of a vertex, a new color of the section replaces the vertex color: color * shade / MODEL_SECTION_SHADE_ONE (sRGB)
struct ModelVertexSection {
    // Index in ModelFile::sections + 1, 0 = the color can't be changed
    uint16 section;
    uint16 shade;
};

struct ModelVertexSkin {
    uint16 bones[MODEL_MAX_BONE_INFLUENCES];
    f32 weights[MODEL_MAX_BONE_INFLUENCES];
};

/////////////////////////////////////////////////////////////
// Assets
/////////////////////////////////////////////////////////////

enum ModelAssetType : byte {
    MODEL_ASSET_MODEL,    // another model file (material lib, animation lib, hitbox lib, ...)
    MODEL_ASSET_TEXTURE,  // texture or texture atlas
    MODEL_ASSET_AUDIO,
    MODEL_ASSET_SHADER,
    MODEL_ASSET_FONT,
    MODEL_ASSET_DATA,     // anything else
};

// Dependency declaration. At runtime only the id matters, the path is for the build tools / hot reloading
struct ModelAsset {
    uint32 id;
    uint32 path_offset; // offset into ModelFile::strings
    ModelAssetType type;
};

/////////////////////////////////////////////////////////////
// Material (PBR metallic/roughness + common extensions)
/////////////////////////////////////////////////////////////

enum ModelAlphaMode : byte {
    MODEL_ALPHA_OPAQUE,
    MODEL_ALPHA_MASK,  // alpha test with alpha_cutoff
    MODEL_ALPHA_BLEND,
    MODEL_ALPHA_ADD,   // additive (fire, magic, ...)
};

enum ModelMaterialFlag : uint16 {
    MODEL_MATERIAL_DOUBLE_SIDED   = 1 << 0,
    MODEL_MATERIAL_UNLIT          = 1 << 1,
    MODEL_MATERIAL_CAST_SHADOW    = 1 << 2,
    MODEL_MATERIAL_RECEIVE_SHADOW = 1 << 3,
    MODEL_MATERIAL_VERTEX_COLOR   = 1 << 4, // multiply base color with vertex color
    MODEL_MATERIAL_THIN_WALLED    = 1 << 5, // transmission without refraction (leaves, paper, ...)
    MODEL_MATERIAL_FLAME          = 1 << 6, // voxels of a flame, not visible if its particles are drawn
    MODEL_MATERIAL_LIQUID         = 1 << 7, // surface of a liquid, moves + shines if the object effects are enabled
};

// How the meshes of a cloth material are held, the values are the ones of ClothAttachment (cOMS/physics/Cloth.h) + 1
enum ModelClothAttachment : byte {
    MODEL_CLOTH_NONE,    // not a cloth
    MODEL_CLOTH_TOP,     // banner, curtain
    MODEL_CLOTH_SIDE,    // flag, the pole is on the -x side
    MODEL_CLOTH_CORNERS, // laundry, held at the two upper corners
};

enum ModelTextureSlot : byte {
    MODEL_TEXTURE_BASE,             // rgba
    MODEL_TEXTURE_NORMAL,           // tangent space, scale = normal strength
    MODEL_TEXTURE_ORM,              // r = occlusion, g = roughness, b = metallic, scale = occlusion strength
    MODEL_TEXTURE_EMISSIVE,
    MODEL_TEXTURE_TRANSMISSION,
    MODEL_TEXTURE_SUBSURFACE,
    MODEL_TEXTURE_CLEARCOAT,
    MODEL_TEXTURE_CLEARCOAT_NORMAL,
    MODEL_TEXTURE_SHEEN,
    MODEL_TEXTURE_ANISOTROPY,
    MODEL_TEXTURE_SPECULAR,
    MODEL_TEXTURE_HEIGHT,           // parallax, scale = height scale
    MODEL_TEXTURE_SLOT_SIZE,
};

struct ModelTextureRef {
    uint32 asset;      // texture/atlas asset id, MODEL_INVALID_ID = unused
    uint32 region;     // texture atlas element, MODEL_INVALID_ID = whole texture
    f32 scale;         // meaning depends on slot (see ModelTextureSlot)
    v2_f32 uv_offset;
    v2_f32 uv_scale;   // tiling
    byte uv_set;       // 0 = uv0, 1 = uv1
};

struct ModelMaterial {
    uint32 id;
    uint32 name;

    v4_f32 base_color;
    v3_f32 emissive;
    f32 emissive_strength;

    f32 metallic;
    f32 roughness;
    f32 specular;      // dielectric F0 control, 0.5 = 4%
    f32 ior;

    // Translucency
    f32 transmission;
    f32 thickness;
    v3_f32 attenuation_color;
    f32 attenuation_distance; // 0 = infinite

    // Subsurface scattering (skin, wax, marble)
    f32 subsurface;
    v3_f32 subsurface_color;
    f32 subsurface_radius;

    f32 clearcoat;
    f32 clearcoat_roughness;

    v3_f32 sheen_color; // cloth
    f32 sheen_roughness;

    f32 anisotropy;     // brushed metal, hair
    f32 anisotropy_rotation;

    f32 iridescence;    // soap bubbles, oil
    f32 iridescence_ior;

    f32 alpha_cutoff;

    uint32 shader;      // optional custom shader asset id, MODEL_INVALID_ID = default pbr

    ModelAlphaMode alpha_mode;
    uint16 flags;       // ModelMaterialFlag

    // Cloth: every mesh with this material is a flat sheet in the xy plane that is moved by the wind
    ModelClothAttachment cloth;
    f32 cloth_weight;    // [kg/m^2]
    f32 cloth_stiffness; // 0.0 = silk - 1.0 = canvas
    f32 cloth_flutter;   // strength of the waves in the wind (0.0 - 1.0)
    f32 cloth_wind;      // part of the wind that reaches the cloth, 0.0 = indoors

    ModelTextureRef textures[MODEL_TEXTURE_SLOT_SIZE];
};

/////////////////////////////////////////////////////////////
// Skeleton
/////////////////////////////////////////////////////////////

// Bind pose in local space (relative to the parent)
struct ModelBone {
    uint32 name;      // hash, animations target bones by name -> animations are shareable
    uint16 parent;    // index inside of the skeleton, MODEL_INVALID_BONE = root
    uint16 flags;
    v3_f32 position;
    v3_f32 scale;
    quaternion rotation;
};

struct ModelSkeleton {
    uint32 id;
    uint32 name;
    uint32 bone_offset; // into ModelFile::bones
    uint32 bone_count;
    f32 height;         // reference height (e.g. hip height) used to scale root motion between different models
};

/////////////////////////////////////////////////////////////
// Animation
/////////////////////////////////////////////////////////////

enum ModelChannelPath : byte {
    MODEL_CHANNEL_POSITION,
    MODEL_CHANNEL_ROTATION,
    MODEL_CHANNEL_SCALE,
};

enum ModelAnimationFlag : uint32 {
    MODEL_ANIMATION_LOOP             = 1 << 0,
    MODEL_ANIMATION_ADDITIVE         = 1 << 1, // applied on top of another animation (e.g. breathing, aiming)
    MODEL_ANIMATION_ROOT_MOTION      = 1 << 2, // root translation moves the entity
    MODEL_ANIMATION_FULL_TRANSLATION = 1 << 3, // also apply non-root translations (only correct on the authoring skeleton)
};

// Value from this key to the next key is interpolated with ease
struct ModelKeyframe {
    f32 time;
    f32 value[4]; // position/scale = xyz, rotation = quaternion xyzw
    AnimationEaseType ease;
};

struct ModelChannel {
    uint32 bone;        // bone name hash
    uint32 key_offset;  // into ModelFile::keys
    uint32 key_count;
    ModelChannelPath path;
};

enum ModelEventType : byte {
    MODEL_EVENT_SOUND,    // ref = audio asset id
    MODEL_EVENT_PARTICLE, // ref = emitter name hash (defined on the model -> the animation doesn't need to know the effect)
    MODEL_EVENT_TAG,      // ref = tag name hash (e.g. footstep_l, hit_start, hit_end, combo_window)
};

struct ModelEvent {
    f32 time;
    uint32 ref;
    uint32 bone;        // bone name hash, 0 = model origin
    ModelEventType type;
};

struct ModelAnimation {
    uint32 id;
    uint32 name;
    uint32 rig;         // skeleton id the animation was authored for (optional, MODEL_INVALID_ID)
    uint32 flags;       // ModelAnimationFlag
    f32 duration;
    f32 speed;          // default playback speed

    uint32 channel_offset; // into ModelFile::channels
    uint32 channel_count;

    uint32 event_offset;   // into ModelFile::events (sorted by time)
    uint32 event_count;
};

/////////////////////////////////////////////////////////////
// Hitbox
/////////////////////////////////////////////////////////////

enum ModelShapeType : byte {
    MODEL_SHAPE_SPHERE,  // a = center, radius
    MODEL_SHAPE_CAPSULE, // a = start, b = end, radius
    MODEL_SHAPE_BOX,     // a = center, b = half extents, rotation
};

enum ModelHitLayer : byte {
    MODEL_HIT_LAYER_WORLD,  // world collision
    MODEL_HIT_LAYER_BODY,   // receives damage
    MODEL_HIT_LAYER_HEAD,   // receives damage (usually with multiplier)
    MODEL_HIT_LAYER_WEAPON, // deals damage (usually only active during hit_start - hit_end tag events)
    MODEL_HIT_LAYER_TRIGGER,
};

// Shapes are defined in bone space and follow the bone
struct ModelShape {
    uint32 bone;        // bone name hash, 0 = model origin
    v3_f32 a;
    v3_f32 b;
    f32 radius;
    f32 multiplier;     // e.g. damage multiplier
    quaternion rotation;
    ModelShapeType type;
    ModelHitLayer layer;
};

struct ModelHitbox {
    uint32 id;
    uint32 name;
    uint32 shape_offset; // into ModelFile::shapes
    uint32 shape_count;
};

/////////////////////////////////////////////////////////////
// Model
/////////////////////////////////////////////////////////////

// A draw range with one material
struct ModelMesh {
    uint32 name;
    uint32 material;     // material id, MODEL_INVALID_ID = default material
    uint32 part;         // ModelFile::parts index + 1, 0 = doesn't move
    uint32 index_offset; // into ModelFile::indices
    uint32 index_count;
};

// Maps a gameplay animation slot (e.g. "run") to an animation id
// -> different models can use different animations for the same slot
struct ModelAnimationSlot {
    uint32 name;
    uint32 animation;
};

// Attachment point (weapons, hats, ...)
struct ModelSocket {
    uint32 name;
    uint32 bone;
    v3_f32 position;
    quaternion rotation;
};

// Emitter the model needs (particles, light, sound, ...)
// The model only describes it, the app creates one of its own emitters with the settings next to the placed model
struct ModelEmitter {
    uint32 name;

    // Name hash of the kind of emitter (e.g. model_hash("light")), defined by the app
    uint32 type;

    // Bone name hash, 0 = model origin
    uint32 bone;

    // Relative to the bone/origin
    v3_f32 position;
    quaternion rotation;

    // Into ModelFile::emitter_settings
    uint32 setting_offset;
    uint32 setting_count;
};

enum ModelSettingType : uint32 {
    // ModelEmitterSetting::number + value (whole numbers, e.g. a color 0xRRGGBB)
    MODEL_SETTING_NUMBER,

    // ModelEmitterSetting::value = hash of a word (e.g. one of the options of a list)
    MODEL_SETTING_WORD,
};

// Setting that differs from the default settings of the emitter
struct ModelEmitterSetting {
    // Name hash
    uint32 name;

    // @type ModelSettingType
    uint32 type;

    uint32 value;
    f32 number;
};

// Part of the model with its own color (e.g. pot_rim), every placed object can have different ones (MapObject::section_colors)
struct ModelSection {
    // Name hash
    uint32 name;

    // Into ModelFile::strings
    uint32 name_offset;

    // Color of the model (sRGB 0xRRGGBB)
    uint32 color;
};

// Max. sections of a model
#define MODEL_SECTION_MAX 16

enum ModelPartMotion : uint32 {
    // There and back around the axis, e.g. the pendulum of a clock
    MODEL_PART_SWING,

    // Endless rotation around the axis, e.g. a water wheel
    MODEL_PART_ROTATE,

    // Hangs on the pivot, moved by gravity + wind (physics/Chain.h), e.g. a lantern on a chain
    MODEL_PART_HANG,
};

// Moving part of a model without a skeleton. The meshes contain the part they belong to (ModelMesh::part)
// Emitters can belong to a part (ModelEmitter::bone = name of the part), their position is relative to the model
struct ModelPart {
    uint32 name;

    // @type ModelPartMotion
    uint32 motion;

    v3_f32 pivot;

    // Normalized. Hanging part: hinge, 0 = it can swing into all directions
    v3_f32 axis;

    // Max. angle to the rest position [radians], not used for rotations
    f32 angle;

    // Duration of a full movement [s], negative = other direction
    f32 period;

    // Hanging part: length of the flexible chain/string below the pivot, 0 = rigid
    f32 length;

    // Hanging part: a heavy part is less affected by the wind, drag = area the wind can push, wind = factor of its speed
    f32 weight;
    f32 drag;
    f32 wind;
};

// Max. moving parts of a model
#define MODEL_PART_MAX 8

enum ModelStateType : byte {
    MODEL_STATE_BYTE,
    MODEL_STATE_INT32,
    MODEL_STATE_UINT32,
    MODEL_STATE_F32,
    MODEL_STATE_V2,
    MODEL_STATE_V3,
    MODEL_STATE_V4,
    MODEL_STATE_MAT4,
    MODEL_STATE_TYPE_SIZE,
};

static const uint32 MODEL_STATE_TYPE_BYTES[MODEL_STATE_TYPE_SIZE] = { 1, 4, 4, 4, 8, 12, 16, 64 };
static const uint32 MODEL_STATE_TYPE_ALIGNMENT[MODEL_STATE_TYPE_SIZE] = { 1, 4, 4, 4, 4, 4, 16, 16 };

// Custom per instance memory the model needs (e.g. door open state, health, cooldowns)
struct ModelStateField {
    uint32 name;
    uint32 offset;  // inside of the state block
    uint32 count;
    ModelStateType type;
};

/////////////////////////////////////////////////////////////
// File
/////////////////////////////////////////////////////////////

struct ModelFile {
    byte* data; // memory owner that subdivides into the pointers below
    uint64 data_size;

    uint32 version;
    uint32 name; // model name hash, 0 = file is only a library

    // Libraries (everything in here can be referenced by other files through its id)
    uint32 asset_count;
    ModelAsset* assets;

    uint32 string_size;
    char* strings;

    uint32 material_count;
    ModelMaterial* materials;

    uint32 skeleton_count;
    ModelSkeleton* skeletons;

    uint32 bone_count;
    ModelBone* bones;

    uint32 animation_count;
    ModelAnimation* animations;

    uint32 channel_count;
    ModelChannel* channels;

    uint32 key_count;
    ModelKeyframe* keys;

    uint32 event_count;
    ModelEvent* events;

    uint32 hitbox_count;
    ModelHitbox* hitboxes;

    uint32 shape_count;
    ModelShape* shapes;

    // Model
    uint32 vertex_layout; // ModelVertexAttribute
    uint32 vertex_stride;
    uint32 vertex_count;
    byte* vertices;

    uint32 index_count;
    uint32* indices;

    uint32 mesh_count;
    ModelMesh* meshes;

    uint32 slot_count;
    ModelAnimationSlot* slots;

    uint32 socket_count;
    ModelSocket* sockets;

    uint32 emitter_count;
    ModelEmitter* emitters;

    uint32 emitter_setting_count;
    ModelEmitterSetting* emitter_settings;

    uint32 state_field_count;
    ModelStateField* state_fields;

    uint32 section_count;
    ModelSection* sections;

    uint32 part_count;
    ModelPart* parts;

    // Bytes of the custom per instance state: all state fields, at least the memory requirement of the file
    // (the runtime/entity class interprets the bytes, the file doesn't need to describe them)
    uint32 state_size;
    uint32 anim_layers;    // max. simultaneously blended animations per instance
    uint32 skeleton;       // skeleton id, MODEL_INVALID_ID = static model
    uint32 hitbox;         // hitbox id, MODEL_INVALID_ID = none

    v3_f32 bounds_min;
    v3_f32 bounds_max;
};

/////////////////////////////////////////////////////////////
// Hash
/////////////////////////////////////////////////////////////

// FNV-1a 32 bit, 0 is reserved for "no name" -> mapped to 1
CONSTEXPR FORCE_INLINE
uint32 model_hash(const char* str, int32 length) NO_EXCEPT
{
    const uint32 hash = hash_fnv1a_32(str, length);

    return hash ? hash : 1;
}

CONSTEXPR FORCE_INLINE
uint32 model_hash(const char* str) NO_EXCEPT
{
    const uint32 hash = hash_fnv1a_32(str);

    return hash ? hash : 1;
}

/////////////////////////////////////////////////////////////
// Lookup helpers
/////////////////////////////////////////////////////////////

CONSTEXPR FORCE_INLINE
const ModelBone* model_skeleton_bones(
    const ModelFile* __restrict file,
    const ModelSkeleton* __restrict skeleton
) NO_EXCEPT
{
    return file->bones + skeleton->bone_offset;
}

CONSTEXPR FORCE_INLINE
const ModelChannel* model_animation_channels(
    const ModelFile* __restrict file,
    const ModelAnimation* __restrict anim
) NO_EXCEPT
{
    return file->channels + anim->channel_offset;
}

CONSTEXPR FORCE_INLINE
const ModelEvent* model_animation_events(
    const ModelFile* __restrict file,
    const ModelAnimation* __restrict anim
) NO_EXCEPT
{
    return file->events + anim->event_offset;
}

CONSTEXPR FORCE_INLINE
const ModelShape* model_hitbox_shapes(const ModelFile* __restrict file, const ModelHitbox* __restrict hitbox) NO_EXCEPT
{
    return file->shapes + hitbox->shape_offset;
}

CONSTEXPR FORCE_INLINE
const char* model_asset_path(const ModelFile* __restrict file, const ModelAsset* __restrict asset) NO_EXCEPT
{
    return file->strings + asset->path_offset;
}

CONSTEXPR FORCE_INLINE
const char* model_section_name(const ModelFile* __restrict file, const ModelSection* __restrict section) NO_EXCEPT
{
    return file->strings + section->name_offset;
}

// Bone index inside of the skeleton, MODEL_INVALID_BONE if not found
CONSTEXPR inline
uint16 model_skeleton_find_bone(
    const ModelFile* __restrict file,
    const ModelSkeleton* __restrict skeleton,
    uint32 name
) NO_EXCEPT
{
    const ModelBone* bones = model_skeleton_bones(file, skeleton);
    for (uint32 i = 0; i < skeleton->bone_count; ++i) {
        if (bones[i].name == name) {
            return (uint16) i;
        }
    }

    return MODEL_INVALID_BONE;
}

CONSTEXPR inline
const ModelStateField* model_find_state_field(const ModelFile* file, uint32 name) NO_EXCEPT
{
    for (uint32 i = 0; i < file->state_field_count; ++i) {
        if (file->state_fields[i].name == name) {
            return &file->state_fields[i];
        }
    }

    return NULL;
}

/////////////////////////////////////////////////////////////
// Binary format
/////////////////////////////////////////////////////////////
// [ModelBinaryHeader][ModelFile with the pointers replaced by offsets][padding][data block]
// All data is already in one block (ModelFile::data) -> the binary data is just a copy of it.
// Loading = copy (or use in place) + fix up the pointers, no parsing
// @todo Big endian platforms (all values are little endian)

#define MODEL_BINARY_MAGIC 0x314C444D // "MDL1"

#define MODEL_POINTER_LIST(X) \
    X(assets)               \
    X(strings)              \
    X(materials)            \
    X(skeletons)            \
    X(bones)                \
    X(animations)           \
    X(channels)             \
    X(keys)                 \
    X(events)               \
    X(hitboxes)             \
    X(shapes)               \
    X(vertices)             \
    X(indices)              \
    X(meshes)               \
    X(slots)                \
    X(sockets)              \
    X(emitters)             \
    X(emitter_settings)     \
    X(state_fields)         \
    X(sections)             \
    X(parts)

struct ModelBinaryHeader {
    uint32 magic;
    uint32 header_size; // = sizeof(ModelBinaryHeader) + sizeof(ModelFile), used as compatibility check
    uint64 data_size;
};

// The data block starts aligned behind the header -> the binary data can be used in place
#define MODEL_BINARY_DATA_OFFSET ((sizeof(ModelBinaryHeader) + sizeof(ModelFile) + (MODEL_MEMORY_ALIGNMENT - 1)) & ~((uint64) MODEL_MEMORY_ALIGNMENT - 1))

/**
 * Size of the binary representation
 *
 * @param const ModelFile* file Model
 *
 * @return uint64
 */
CONSTEXPR FORCE_INLINE
uint64 model_data_size(const ModelFile* file) NO_EXCEPT
{
    return MODEL_BINARY_DATA_OFFSET + file->data_size;
}

/**
 * Writes the binary representation (out must be at least model_data_size() bytes)
 *
 * @param const ModelFile*  file    Model
 * @param byte*             out     Output
 *
 * @return uint64 Written bytes
 */
inline
uint64 model_to_data(const ModelFile* file, byte* out) NO_EXCEPT
{
    const ModelBinaryHeader header = {
        MODEL_BINARY_MAGIC,
        (uint32) (sizeof(ModelBinaryHeader) + sizeof(ModelFile)),
        file->data_size
    };
    memcpy(out, &header, sizeof(header));

    // Pointers -> offsets (+1 so that NULL stays NULL)
    ModelFile copy = *file;
    copy.data = NULL;

    #define MODEL_TO_OFFSET(name) \
        *((uintptr_t *) &copy.name) = file->name ? (uintptr_t) ((const byte *) file->name - file->data) + 1 : 0;

    MODEL_POINTER_LIST(MODEL_TO_OFFSET)
    #undef MODEL_TO_OFFSET

    memcpy(out + sizeof(header), &copy, sizeof(copy));
    memset(out + sizeof(header) + sizeof(copy), 0, MODEL_BINARY_DATA_OFFSET - sizeof(header) - sizeof(copy));
    memcpy(out + MODEL_BINARY_DATA_OFFSET, file->data, file->data_size);

    return model_data_size(file);
}

/**
 * Reads the header + the ModelFile of binary data and validates them (internal)
 */
static inline
bool model_binary_header_read(const byte* data, uint64 size, ModelFile* file, uint64* data_size) NO_EXCEPT
{
    if (size < MODEL_BINARY_DATA_OFFSET) {
        return false;
    }

    ModelBinaryHeader header;
    memcpy(&header, data, sizeof(header));

    if (header.magic != MODEL_BINARY_MAGIC
        || header.header_size != sizeof(ModelBinaryHeader) + sizeof(ModelFile)
        || MODEL_BINARY_DATA_OFFSET + header.data_size > size
    ) {
        return false;
    }

    memcpy(file, data + sizeof(header), sizeof(ModelFile));
    *data_size = header.data_size;

    return true;
}

/**
 * Offsets -> pointers into file->data (internal)
 */
static inline
bool model_binary_pointers_fix(ModelFile* file) NO_EXCEPT
{
    #define MODEL_TO_POINTER(name)                                       \
        {                                                                \
            const uintptr_t offset = *((uintptr_t *) &file->name);       \
            if (offset > file->data_size + 1) {                          \
                return false;                                            \
            }                                                            \
                                                                         \
            *((byte **) &file->name) = offset ? file->data + offset - 1 : NULL; \
        }

    MODEL_POINTER_LIST(MODEL_TO_POINTER)
    #undef MODEL_TO_POINTER

    return true;
}

/**
 * Size of the data block of binary data (= memory model_from_data() needs for file->data)
 *
 * @param const byte*   data    Binary data
 * @param uint64        size    Size of the binary data
 *
 * @return uint64 0 if the data is invalid
 */
inline
uint64 model_data_block_size(const byte* data, uint64 size) NO_EXCEPT
{
    ModelFile file;
    uint64 data_size;

    return model_binary_header_read(data, size, &file, &data_size) ? data_size : 0;
}

/**
 * Loads binary data into memory owned by the caller
 *
 * file->data MUST point to at least model_data_block_size() bytes (MODEL_MEMORY_ALIGNMENT aligned)
 *
 * @param const byte*   data    Binary data
 * @param uint64        size    Size of the binary data
 * @param ModelFile*    file    Model (output)
 *
 * @return bool false if the data is invalid
 */
inline
bool model_from_data(const byte* data, uint64 size, ModelFile* file) NO_EXCEPT
{
    byte* const memory = file->data;

    uint64 data_size;
    if (!memory || !model_binary_header_read(data, size, file, &data_size)) {
        file->data = memory;

        return false;
    }

    file->data = memory;
    file->data_size = data_size;
    memcpy(file->data, data + MODEL_BINARY_DATA_OFFSET, data_size);

    return model_binary_pointers_fix(file);
}

/**
 * Loads the data of an archive, it is lz4 compressed if it is smaller than the uncompressed size
 *
 * file->data MUST point to at least uncompressed bytes (MODEL_MEMORY_ALIGNMENT aligned), they are also used for decompressing
 *
 * @param const byte*   data            Binary data
 * @param uint64        size            Size of the binary data
 * @param uint64        uncompressed    Uncompressed size of the binary data
 * @param ModelFile*    file            Model (output)
 *
 * @return bool false if the data is invalid
 */
inline
bool model_from_archive_data(const byte* data, uint64 size, uint64 uncompressed, ModelFile* file) NO_EXCEPT
{
    if (size >= uncompressed) {
        return model_from_data(data, size, file);
    }

    byte* const memory = file->data;
    if (!memory || lz4_decode(data, size, memory) != uncompressed) {
        return false;
    }

    uint64 data_size;
    if (!model_binary_header_read(memory, uncompressed, file, &data_size)) {
        file->data = memory;

        return false;
    }

    file->data = memory;
    file->data_size = data_size;
    memmove(memory, memory + MODEL_BINARY_DATA_OFFSET, data_size);

    return model_binary_pointers_fix(file);
}

/**
 * Uses binary data in place (no copy)
 *
 * The ModelFile points into data afterwards -> data must stay alive and must be MODEL_MEMORY_ALIGNMENT aligned
 *
 * @param byte*         data    Binary data
 * @param uint64        size    Size of the binary data
 * @param ModelFile*    file    Model (output)
 *
 * @return bool false if the data is invalid
 */
inline
bool model_from_data_in_place(byte* data, uint64 size, ModelFile* file) NO_EXCEPT
{
    uint64 data_size;
    if (!model_binary_header_read(data, size, file, &data_size)) {
        return false;
    }

    file->data = data + MODEL_BINARY_DATA_OFFSET;
    file->data_size = data_size;

    return model_binary_pointers_fix(file);
}

#endif
