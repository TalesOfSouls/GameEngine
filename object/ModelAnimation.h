/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_OBJECT_MODEL_ANIMATION_H
#define COMS_OBJECT_MODEL_ANIMATION_H

#include "../stdlib/Stdlib.h"
#include "../animation/Animation.h"
#include "../math/matrix/Matrix.h"
#include "../math/matrix/Quaternion.h"
#include "Model.h"

// Animations target bones by name hash. Before an animation can be played on a skeleton it needs to be bound once:
//      uint16 channel_to_bone[anim->channel_count];
//      model_animation_bind(anim_file, anim, model_file, skeleton, channel_to_bone);
// The binding can be cached per (animation, skeleton) pair. Afterwards the animation can be sampled every frame.
//
// Retargeting rule (animation authored on a different skeleton):
//      rotation channels are always applied
//      translation channels are only applied to root bones and scaled by translation_scale (e.g. model height / rig height)
//      all other translations keep the bind pose of the target skeleton (= proportions of the target model are kept)
//      MODEL_ANIMATION_FULL_TRANSLATION disables this rule

struct ModelTransform {
    v3_f32 position;
    v3_f32 scale;
    quaternion rotation;
};

// Per instance animation layer (e.g. layer 0 = walk, layer 1 = wave arm)
struct ModelAnimationLayer {
    uint32 animation;  // animation id, MODEL_INVALID_ID = inactive
    f32 time;
    f32 speed;
    f32 weight;
};

// Returns the number of channels that found a matching bone
CONSTEXPR uint32 model_animation_bind(
    const ModelFile* anim_file,
    const ModelAnimation* anim,
    const ModelFile* skel_file,
    const ModelSkeleton* skeleton,
    uint16* channel_to_bone
) NO_EXCEPT
{
    const ModelChannel* channels = model_animation_channels(anim_file, anim);

    uint32 matched = 0;
    for (uint32 i = 0; i < anim->channel_count; ++i) {
        channel_to_bone[i] = model_skeleton_find_bone(skel_file, skeleton, channels[i].bone);
        matched += channel_to_bone[i] != MODEL_INVALID_BONE;
    }

    return matched;
}

inline
void model_pose_from_bind(const ModelFile* skel_file, const ModelSkeleton* skeleton, ModelTransform* pose) NO_EXCEPT
{
    const ModelBone* bones = model_skeleton_bones(skel_file, skeleton);
    for (uint32 i = 0; i < skeleton->bone_count; ++i) {
        pose[i].position = bones[i].position;
        pose[i].rotation = bones[i].rotation;
        pose[i].scale = bones[i].scale;
    }
}

static inline
void model_quaternion_nlerp(const f32* __restrict a, const f32* __restrict b, f32 t, f32* __restrict out) NO_EXCEPT
{
    // shortest path
    const f32 dot = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
    const f32 sign = dot < 0.0f ? -1.0f : 1.0f;

    f32 length_sq = 0.0f;
    for (int32 i = 0; i < 4; ++i) {
        out[i] = a[i] + (b[i] * sign - a[i]) * t;
        length_sq += out[i] * out[i];
    }

    const f32 inv_length = 1.0f / sqrtf(length_sq);
    for (int32 i = 0; i < 4; ++i) {
        out[i] *= inv_length;
    }
}

// Samples a single channel at time (time is already wrapped/clamped)
static
void model_channel_sample(const ModelFile* file, const ModelChannel* ch, f32 time, f32* out) NO_EXCEPT
{
    const ModelKeyframe* keys = file->keys + ch->key_offset;
    const int32 values = ch->path == MODEL_CHANNEL_ROTATION ? 4 : 3;

    if (time <= keys[0].time || ch->key_count == 1) {
        memcpy(out, keys[0].value, sizeof(f32) * values);

        return;
    }

    if (time >= keys[ch->key_count - 1].time) {
        memcpy(out, keys[ch->key_count - 1].value, sizeof(f32) * values);

        return;
    }

    // Binary search for the key in front of time
    uint32 low = 0;
    uint32 high = ch->key_count - 1;
    while (high - low > 1) {
        const uint32 mid = (low + high) >> div_pow2(2);
        if (keys[mid].time <= time) {
            low = mid;
        } else {
            high = mid;
        }
    }

    const ModelKeyframe* k0 = &keys[low];
    const ModelKeyframe* k1 = &keys[high];

    const f32 t = anim_ease((time - k0->time) / (k1->time - k0->time), k0->ease);

    if (ch->path == MODEL_CHANNEL_ROTATION) {
        model_quaternion_nlerp(k0->value, k1->value, t, out);
    } else {
        for (int32 i = 0; i < 3; ++i) {
            out[i] = k0->value[i] + (k1->value[i] - k0->value[i]) * t;
        }
    }
}

// f64: a loop can run since the start of the application, f32 isn't precise enough for that
FORCE_INLINE
f32 model_animation_wrap_time(const ModelAnimation* anim, f64 time) NO_EXCEPT
{
    if (anim->duration <= 0.0f) {
        return 0.0f;
    }

    const f64 duration = (f64) anim->duration;
    if (anim->flags & MODEL_ANIMATION_LOOP) {
        time = fmod(time, duration);

        return (f32) (time < 0.0 ? time + duration : time);
    }

    return (f32) oms_clamp(time, 0.0, duration);
}

// Writes the sampled animation into pose (pose must contain a valid pose, e.g. model_pose_from_bind())
// Bones without channel keep their current transform
void model_animation_sample(
    const ModelFile* anim_file,
    const ModelAnimation* anim,
    const ModelFile* skel_file,
    const ModelSkeleton* skeleton,
    const uint16* channel_to_bone,
    f64 animation_time,
    f32 translation_scale,
    ModelTransform* pose
) NO_EXCEPT
{
    const f32 time = model_animation_wrap_time(anim, animation_time);

    const ModelChannel* channels = model_animation_channels(anim_file, anim);
    const ModelBone* bones = model_skeleton_bones(skel_file, skeleton);
    const bool full_translation = anim->flags & MODEL_ANIMATION_FULL_TRANSLATION;

    for (uint32 i = 0; i < anim->channel_count; ++i) {
        const uint16 bone = channel_to_bone[i];
        const ModelChannel* ch = &channels[i];
        if (bone == MODEL_INVALID_BONE || ch->key_count == 0) {
            continue;
        }

        f32 value[4];
        model_channel_sample(anim_file, ch, time, value);

        switch (ch->path) {
            case MODEL_CHANNEL_POSITION: {
                    if (bones[bone].parent == MODEL_INVALID_BONE) {
                        pose[bone].position = {
                            value[0] * translation_scale,
                            value[1] * translation_scale,
                            value[2] * translation_scale
                        };
                    } else if (full_translation) {
                        pose[bone].position = { value[0], value[1], value[2] };
                    }
                } break;
            case MODEL_CHANNEL_ROTATION: {
                    memcpy(pose[bone].rotation.vec, value, sizeof(f32) * 4);
                } break;
            case MODEL_CHANNEL_SCALE: {
                    pose[bone].scale = { value[0], value[1], value[2] };
                } break;
            default:
                UNREACHABLE();
        }
    }
}

// out = a * (1 - t) + b * t, e.g. walk -> run transition
void model_pose_blend(
    const ModelTransform* __restrict a,
    const ModelTransform* __restrict b,
    f32 t,
    uint32 count,
    ModelTransform* __restrict out
) NO_EXCEPT
{
    for (uint32 i = 0; i < count; ++i) {
        for (int32 j = 0; j < 3; ++j) {
            out[i].position.vec[j] = a[i].position.vec[j] + (b[i].position.vec[j] - a[i].position.vec[j]) * t;
            out[i].scale.vec[j] = a[i].scale.vec[j] + (b[i].scale.vec[j] - a[i].scale.vec[j]) * t;
        }

        model_quaternion_nlerp(a[i].rotation.vec, b[i].rotation.vec, t, out[i].rotation.vec);
    }
}

// Collects the events in the time range (from, to]. Handles loop wrap around.
// Returns the number of events written to out (max. out_size)
uint32 model_animation_collect_events(
    const ModelFile* __restrict anim_file,
    const ModelAnimation* __restrict anim,
    f32 from,
    f32 to,
    const ModelEvent** __restrict out,
    uint32 out_size
) NO_EXCEPT
{
    const ModelEvent* events = model_animation_events(anim_file, anim);
    uint32 count = 0;

    const f32 wrapped_from = model_animation_wrap_time(anim, from);
    const f32 wrapped_to = model_animation_wrap_time(anim, to);

    // Looped over the end -> (from, duration] + [0, to]
    const bool wrapped = (anim->flags & MODEL_ANIMATION_LOOP) && to - from > 0.0f && wrapped_to < wrapped_from;

    for (uint32 i = 0; i < anim->event_count && count < out_size; ++i) {
        const f32 t = events[i].time;

        const bool hit = wrapped
            ? (t > wrapped_from || t <= wrapped_to)
            : (t > wrapped_from && t <= wrapped_to);

        if (hit) {
            out[count++] = &events[i];
        }
    }

    return count;
}

/////////////////////////////////////////////////////////////
// Matrices (column major 4x4, f32[16])
/////////////////////////////////////////////////////////////

CONSTEXPR static inline
void model_mat4_from_transform(const ModelTransform* __restrict t, f32* __restrict m) NO_EXCEPT
{
    const f32 x = t->rotation.x;
    const f32 y = t->rotation.y;
    const f32 z = t->rotation.z;
    const f32 w = t->rotation.w;

    m[0] = (1.0f - 2.0f * (y * y + z * z)) * t->scale.x;
    m[1] = (2.0f * (x * y + z * w)) * t->scale.x;
    m[2] = (2.0f * (x * z - y * w)) * t->scale.x;
    m[3] = 0.0f;

    m[4] = (2.0f * (x * y - z * w)) * t->scale.y;
    m[5] = (1.0f - 2.0f * (x * x + z * z)) * t->scale.y;
    m[6] = (2.0f * (y * z + x * w)) * t->scale.y;
    m[7] = 0.0f;

    m[8] = (2.0f * (x * z + y * w)) * t->scale.z;
    m[9] = (2.0f * (y * z - x * w)) * t->scale.z;
    m[10] = (1.0f - 2.0f * (x * x + y * y)) * t->scale.z;
    m[11] = 0.0f;

    m[12] = t->position.x;
    m[13] = t->position.y;
    m[14] = t->position.z;
    m[15] = 1.0f;
}

// Local pose -> model space matrices (out = bone_count * 16 floats)
// Works in a single loop since parents are always defined before their children
inline
void model_pose_to_model_space(
    const ModelFile* skel_file,
    const ModelSkeleton* skeleton,
    const ModelTransform* pose,
    f32* out
) NO_EXCEPT
{
    const ModelBone* bones = model_skeleton_bones(skel_file, skeleton);

    f32 local[16];
    for (uint32 i = 0; i < skeleton->bone_count; ++i) {
        if (bones[i].parent == MODEL_INVALID_BONE) {
            model_mat4_from_transform(&pose[i], out + i * 16);
        } else {
            model_mat4_from_transform(&pose[i], local);
            mat4mat4_mult_simd(out + bones[i].parent * 16, local, out + i * 16);
        }
    }
}

// Inverse bind matrices (out = bone_count * 16 floats), only needs to be calculated once per skeleton
CONSTEXPR void model_skeleton_inverse_bind(
    const ModelFile* skel_file,
    const ModelSkeleton* skeleton,
    f32* out,
    f32* temp
) NO_EXCEPT
{
    const ModelBone* bones = model_skeleton_bones(skel_file, skeleton);

    f32 local[16];
    for (uint32 i = 0; i < skeleton->bone_count; ++i) {
        const ModelTransform t = { bones[i].position, bones[i].scale, bones[i].rotation };

        if (bones[i].parent == MODEL_INVALID_BONE) {
            model_mat4_from_transform(&t, temp + i * 16);
        } else {
            model_mat4_from_transform(&t, local);
            mat4mat4_mult(temp + bones[i].parent * 16, local, temp + i * 16);
        }

        mat4_inverse_affine(temp + i * 16, out + i * 16);
    }
}

// Final skinning matrices for the gpu: model_space * inverse_bind
// model_space is overwritten with the result
void model_skin_matrices(
    const ModelSkeleton* __restrict skeleton,
    const f32* __restrict inverse_bind,
    f32* __restrict model_space
) NO_EXCEPT
{
    f32 temp[16];
    for (uint32 i = 0; i < skeleton->bone_count; ++i) {
        mat4mat4_mult_simd(model_space + i * 16, inverse_bind + i * 16, temp);
        memcpy(model_space + i * 16, temp, sizeof(temp));
    }
}

/**
 * Rest position of a bone or moving part relative to its model
 *
 * @param const ModelFile*  model       Model with its own skeleton
 * @param uint32            bone        Name hash
 * @param v3_f32*           position    Output
 * @param quaternion*       rotation    Output
 *
 * @return bool false = the bone doesn't exist
 */
inline
bool model_bone_rest(
    const ModelFile* const __restrict model,
    uint32 bone,
    v3_f32* const __restrict position,
    quaternion* const __restrict rotation
) NO_EXCEPT
{
    *position = {};
    *rotation = { 0.0f, 0.0f, 0.0f, 1.0f };

    // The rest position of a moving part is the model itself
    for (uint32 i = 0; i < model->part_count; ++i) {
        if (model->parts[i].name == bone) {
            return true;
        }
    }

    if (!model->skeleton_count) {
        return false;
    }

    const ModelSkeleton* const skeleton = &model->skeletons[0];
    const uint16 index = model_skeleton_find_bone(model, skeleton, bone);
    if (index == MODEL_INVALID_BONE) {
        return false;
    }

    const ModelBone* const bones = model_skeleton_bones(model, skeleton);
    for (uint16 i = index; i != MODEL_INVALID_BONE; i = bones[i].parent) {
        const v3_f32 scaled = {
            position->x * bones[i].scale.x, position->y * bones[i].scale.y, position->z * bones[i].scale.z
        };
        const v3_f32 rotated = quat_rotate_vec3(bones[i].rotation, scaled);
        *position = {
            rotated.x + bones[i].position.x, rotated.y + bones[i].position.y, rotated.z + bones[i].position.z
        };
        *rotation = quat_mul(bones[i].rotation, *rotation);
    }

    return true;
}

#endif
