#pragma once

// Gliding on skis. crates/sim/src/movement/ski.rs of the Rust game has the same formulas and
// numbers, and both are tested with the steps in tests/fixtures/ski_steps.txt.
//
// Skis run along their heading and hardly to the side. Steering turns the heading, the ground
// pulls them down its slope, and pulling back brakes. The collision sweep and the support probe of
// MpStepOnce stay as they are; this only replaces how the wish of the player becomes speed.

#include <math.h>
#include <stdint.h>

#include "../engine/facing_space.h"

// Bit of STRUCT_REQ_INPUT_MOVE::flags.
static constexpr uint8_t MP_MOVE_FLAG_SKI = 1u << 5;

// All speeds are those of characters and all times are 60 Hz frames.
static constexpr float kMpSkiGravity = 1.0f;
// Pushing gets weaker with speed and does nothing from this on.
static constexpr float kMpSkiPushSpeed = 16.5f;
static constexpr float kMpSkiPush = 1.25f;
static constexpr float kMpSkiBrake = 0.95f;
static constexpr float kMpSkiMaxSpeed = 27.0f;
// What the snow leaves of the speed along the skis and to their side.
static constexpr float kMpSkiGlide = 0.995f;
static constexpr float kMpSkiGrip = 0.84f;
// The share of the speed lost to the side that a turn keeps.
static constexpr float kMpSkiCarve = 0.5f;
static constexpr float kMpSkiFriction = 0.012f;
// Skis at rest stay there if the slope pulls no harder.
static constexpr float kMpSkiHold = 0.08f;
static constexpr float kMpSkiStill = 0.5f;
// Slower than this skis step round.
static constexpr float kMpSkiSlow = 1.5f;
// Degrees per frame.
static constexpr float kMpSkiStepRound = 15.0f;
static constexpr float kMpSkiTurn = 10.0f;
static constexpr float kMpSkiTurnLostPerSpeed = 0.35f;
static constexpr float kMpSkiLeastTurn = 3.0f;
// Cosine from the heading: pulling further back than this brakes, further ahead pushes.
static constexpr float kMpSkiBack = -0.5f;
static constexpr float kMpSkiAhead = 0.5f;
// Steeper ground counts as this steep.
static constexpr float kMpSkiSteepest = 1.5f;
// So far to each side the height of the ground is looked up, in world units.
static constexpr float kMpSkiReach = 1.0f;
// Raw height from the ground up to which skis are on it. On a slope the middle of the body is
// higher above the ground than its lowest point.
static constexpr float kMpSkiHover = 12.0f;
// Raw height per frame, only in the first step from rest. See MpStepSkiGlide.
static constexpr float kMpSkiStartLift = 2.0f;
// HEIGHT_SCALE of engine/terrain.h.
static constexpr float kMpSkiHeightScale = 16.0f;

// What skis are doing.
struct MpSkiRun
{
	float vel[2];   // Along the axes of the world.
	float facing;   // Degrees: 0 = south, 90 = east.
	bool pushing;   // Whether the skier works with legs and poles.
};

// Skis do nothing for those who ride, fly or swim. `in_water` is from 0 to 1.
static inline bool MpSkiInUse(bool ski, bool fly, uint8_t mount, float in_water)
{
	return ski && !fly && mount == 0 && in_water <= 0.1f;
}

// The way that a facing points in the world.
static inline void MpSkiDirection(float facing, float out[2])
{
	const float radians = facing * (float)(M_PI / 180.0);
	out[0] = sinf(radians);
	out[1] = -cosf(radians);
}

// How the slope speeds up skis that point to `facing`.
static inline float MpSkiPull(float facing, const float slope[2])
{
	float ahead[2];
	MpSkiDirection(facing, ahead);
	const float rise = slope[0] * ahead[0] + slope[1] * ahead[1];
	return -kMpSkiGravity * rise / (1.0f + rise * rise);
}

// One step of `frames` frames on the ground. `wish` is where to, in the world, with a length up to
// 1. `slope` is how much the ground rises along x and y, in world units for each.
static inline MpSkiRun MpSkiGlide(const MpSkiRun& run, const float wish[2], const float slope[2],
	float frames)
{
	const float length = sqrtf(wish[0] * wish[0] + wish[1] * wish[1]);
	const float strength = fminf(length, 1.0f);
	const bool has_wish = strength >= 0.01f;

	MpSkiRun next = run;
	next.pushing = false;
	float ahead[2];
	MpSkiDirection(next.facing, ahead);
	float along = run.vel[0] * ahead[0] + run.vel[1] * ahead[1];
	const float aligned = has_wish ? (wish[0] * ahead[0] + wish[1] * ahead[1]) / length : 0.0f;
	const bool slow = along < kMpSkiSlow;
	const bool braking = has_wish && aligned < kMpSkiBack && !slow;
	if (has_wish && !braking)
	{
		const float turn = FacingMovementWrapYaw(
			FacingWorldDirFromWorldVector(wish[0], wish[1]) - next.facing);
		const float most = frames * (slow ? kMpSkiStepRound
			: fmaxf(kMpSkiTurn - kMpSkiTurnLostPerSpeed * along, kMpSkiLeastTurn));
		next.facing = FacingMovementWrapYaw(next.facing + fmaxf(-most, fminf(most, turn)));
	}

	MpSkiDirection(next.facing, ahead);
	const float side[2] = { -ahead[1], ahead[0] };
	along = run.vel[0] * ahead[0] + run.vel[1] * ahead[1];
	const float across = run.vel[0] * side[0] + run.vel[1] * side[1];
	const float kept = across * powf(kMpSkiGrip, frames);
	if (along > 0.0f && !braking)
		along += (fabsf(across) - fabsf(kept)) * kMpSkiCarve;

	const float pull = MpSkiPull(next.facing, slope);
	along += pull * frames;
	const float push_speed = kMpSkiPushSpeed * strength;
	next.pushing = has_wish && !braking && aligned > kMpSkiAhead && along < push_speed;
	if (next.pushing)
		along += kMpSkiPush * strength * fminf(1.0f - along / push_speed, 1.0f) * frames;
	if (braking)
		along = fmaxf(along - kMpSkiBrake * strength * frames, 0.0f);

	along *= powf(kMpSkiGlide, frames);
	const float friction = kMpSkiFriction * frames;
	if (along > friction)
		along -= friction;
	else if (along < -friction)
		along += friction;
	else
		along = 0.0f;
	if (!has_wish && fabsf(along) < kMpSkiStill && fabsf(kept) < kMpSkiStill &&
		fabsf(pull) <= kMpSkiHold)
	{
		next.vel[0] = 0.0f;
		next.vel[1] = 0.0f;
		return next;
	}
	along = fmaxf(-kMpSkiMaxSpeed, fminf(kMpSkiMaxSpeed, along));
	next.vel[0] = along * ahead[0] + kept * side[0];
	next.vel[1] = along * ahead[1] + kept * side[1];
	return next;
}

// Whether ground that is so much higher kMpSkiReach away belongs to the same slope. Walls and
// drops do not.
static inline bool MpSkiIsSlope(float rise)
{
	return fabsf(rise) <= kMpSkiSteepest * kMpSkiReach * kMpSkiHeightScale;
}

// The slope at the feet, from the raw heights of the ground kMpSkiReach west, east, south and
// north of them. Where there is none, pass the height at the feet.
static inline void MpSkiSlope(const float around[4], float out[2])
{
	const float scale = 1.0f / (2.0f * kMpSkiReach * kMpSkiHeightScale);
	out[0] = (around[1] - around[0]) * scale;
	out[1] = (around[3] - around[2]) * scale;
	const float steepness = sqrtf(out[0] * out[0] + out[1] * out[1]);
	if (steepness > kMpSkiSteepest)
	{
		out[0] *= kMpSkiSteepest / steepness;
		out[1] *= kMpSkiSteepest / steepness;
	}
}
