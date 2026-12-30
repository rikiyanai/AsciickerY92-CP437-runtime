// Compile: clang++ -std=c++20 tests/test_ski_steps.cpp -o /tmp/test_ski_steps
// Steps on skis have to be those of the Rust game, which reads the same file, and the button for
// fingers has to be where it is there.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "../engine/ski_controls.h"
#include "../server/mp_ski.h"

#define CHECK(what) \
	do { if (!(what)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #what); exit(1); } } while (0)

static bool Near(float a, float b, float most) { return fabsf(a - b) < most; }

static void StepsAreThoseOfRust()
{
	FILE* file = fopen("tests/fixtures/ski_steps.txt", "r");
	CHECK(file);
	float v[10];
	int pushes = 0, count = 0;
	while (fscanf(file, "%f %f %f %f %f %f %f %f %f %f %d", v, v + 1, v + 2, v + 3, v + 4, v + 5,
			v + 6, v + 7, v + 8, v + 9, &pushes) == 11)
	{
		const MpSkiRun run = MpSkiGlide({ { v[0], v[1] }, v[2], false }, v + 3, v + 5, 0.9f);
		const bool same = Near(run.vel[0], v[7], 0.002f) && Near(run.vel[1], v[8], 0.002f) &&
			Near(FacingMovementWrapYaw(run.facing - v[9]), 0.0f, 0.005f) && run.pushing == (pushes == 1);
		if (!same)
			fprintf(stderr, "step %d: %f %f %f %d\n", count, run.vel[0], run.vel[1], run.facing, run.pushing);
		CHECK(same);
		count++;
	}
	fclose(file);
	CHECK(count == 480);
}

static void SkisAreForWalkersOnly()
{
	CHECK(MpSkiInUse(true, false, 0, 0.0f));
	CHECK(!MpSkiInUse(false, false, 0, 0.0f));
	CHECK(!MpSkiInUse(true, true, 0, 0.0f));
	CHECK(!MpSkiInUse(true, false, 1, 0.0f));
	CHECK(!MpSkiInUse(true, false, 0, 0.5f));
	// The bits of jump, fly, attack and mount are taken.
	CHECK((MP_MOVE_FLAG_SKI & 0x1F) == 0 && MP_MOVE_FLAG_SKI == 0x20);
}

static void SlopesComeFromHeights()
{
	float slope[2];
	const float rising[4] = { 92.0f, 108.0f, 100.0f, 100.0f };
	MpSkiSlope(rising, slope);
	CHECK(slope[0] == 0.5f && slope[1] == 0.0f);
	const float steep[4] = { 0.0f, 200.0f, 100.0f, 100.0f };
	MpSkiSlope(steep, slope);
	CHECK(Near(slope[0], 1.5f, 1e-5f) && slope[1] == 0.0f);
	CHECK(MpSkiIsSlope(-24.0f) && !MpSkiIsSlope(25.0f));
}

static void TheButtonIsWhereItIsInRust()
{
	const SkiButtonBounds phone = SkiButton(48, 84);
	CHECK(phone.contains(1, 15) && phone.contains(11, 19));
	CHECK(!phone.contains(12, 15) && !phone.contains(1, 14) && !phone.contains(1, 20));
	CHECK(!SkiButton(20, 20).contains(0, 0));
	CHECK(strcmp(SkiButtonText(false), "SKI") == 0 && strcmp(SkiButtonText(true), "WALK") == 0);
}

int main()
{
	StepsAreThoseOfRust();
	SkisAreForWalkersOnly();
	SlopesComeFromHeights();
	TheButtonIsWhereItIsInRust();
	puts("ski steps ok");
}
