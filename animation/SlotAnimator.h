/**
 * Plays the animation slots of a model (e.g. "idle", "walk") with a crossfade
 *
 * The caller decides which slot is played, the model maps a slot to its animation (Model.h)
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ANIMATION_SLOT_ANIMATOR_H
#define COMS_ANIMATION_SLOT_ANIMATOR_H

#include "../stdlib/Stdlib.h"

struct SlotAnimator {
    // Slot name hash of the current animation, 0 = none
    uint32 slot;
    f32 time;
    f32 speed;

    // Animation that fades out
    uint32 prev_slot;
    f32 prev_time;
    f32 prev_speed;

    // Weight of the current animation (0 -> 1 during the crossfade)
    f32 blend;
    f32 blend_rate;
};

/**
 * Plays an animation slot (restarts it if it isn't the current slot, the previous one fades out)
 *
 * @param SlotAnimator* animator    Animator
 * @param uint32        slot        Slot name hash
 * @param f32           speed       Playback speed
 * @param f32           fade        Crossfade duration [s], 0 = switch immediately
 *
 * @return void
 */
static inline
void slot_animator_play(SlotAnimator* const animator, uint32 slot, f32 speed, f32 fade) NO_EXCEPT
{
    if (animator->slot == slot) {
        animator->speed = speed;

        return;
    }

    if (animator->slot && fade > 0.0f) {
        animator->prev_slot = animator->slot;
        animator->prev_time = animator->time;
        animator->prev_speed = animator->speed;
        animator->blend = 0.0f;
        animator->blend_rate = 1.0f / fade;
    } else {
        animator->prev_slot = 0;
        animator->blend = 1.0f;
    }

    animator->slot = slot;
    animator->time = 0.0f;
    animator->speed = speed;
}

/**
 * Advances the animations
 *
 * @param SlotAnimator* animator    Animator
 * @param f32           dt          Time step [s]
 *
 * @return void
 */
static inline
void slot_animator_tick(SlotAnimator* const animator, f32 dt) NO_EXCEPT
{
    animator->time += dt * animator->speed;

    if (animator->prev_slot) {
        animator->prev_time += dt * animator->prev_speed;
        animator->blend += dt * animator->blend_rate;

        if (animator->blend >= 1.0f) {
            animator->blend = 1.0f;
            animator->prev_slot = 0;
        }
    }
}

// Animation state of a visible object, input of the renderer
struct SlotAnimationState {
    // Slot name hash (e.g. hash_fnv1a_32_nonzero("walk")), 0 = not driven: the idle slot is played with the frame time
    uint32 slot;

    // Time in the animation [s] (the renderer wraps looping animations)
    f32 time;

    // Crossfade: the previous animation fades out, weight of the current animation = blend
    uint32 prev_slot;
    f32 prev_time;
    f32 blend;
};

#endif
