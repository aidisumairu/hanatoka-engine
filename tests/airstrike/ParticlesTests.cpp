/*
*	Particle systems: the instance's ring and EMIT_ONCE start, the emission's timing and path, the linear fade, the
*	texture_set pick, stopping and freeing, the damage's slots and amount, the sine table.
*/

#include "framework/Test.h"
#include "airstrike/formats/ObjectDefinitions.h"
#include "airstrike/game/Particles.h"

#include <cmath>
#include <vector>


using namespace hanatoka::airstrike;

namespace
{
	ParticleRandom fixedRandom(int value)		{ return [value] { return value; }; }

	ParticleDef smoke()
	{
		ParticleDef def;
		def.mEmitMode = 2;			// EMIT_DURATION
		def.mEmitRate = 10;
		def.mLifeTime = 1.0f;
		def.mBlend = 1;
		def.mFadeMode = 1;
		def.mFadeFactor = 1.0f;
		def.mInitColor = { 1.0f, 0.5f, 0.25f, 0.8f };
		def.mInitSize = { 3.7f, 2.0f };
		def.mInitFrame = { 1.0f, 4.0f };
		return def;
	}
}

HANATOKA_TEST(particles_ring_of_rate_times_life_plus_4_all_dead)
{
	const ParticleDef def = smoke();
	const ParticleSystem system = startParticleSystem(def, 0, { 1.0f, 2.0f, 3.0f }, false, fixedRandom(0));
	HANATOKA_CHECK_EQUAL(system.mParticles.size(), size_t(14));
	for (const Particle& p : system.mParticles)
		HANATOKA_CHECK(!particleAlive(p, def));
	HANATOKA_CHECK_EQUAL(system.mTexture, -1);
}

HANATOKA_TEST(particles_emit_once_at_the_start_position)
{
	ParticleDef def = smoke();
	def.mEmitMode = 1;
	def.mEmitRate = 3;
	def.mInitOffset = { 0.0f, 0.0f, 5.0f, 2.0f, 0.0f, 0.0f };
	// rand() = 32767: (1 − 0.5) × 2 = 1 for the spreads; the size 2 × 1 + trunc(3.7); the frame 1 + trunc(1 × 4)
	const ParticleSystem system = startParticleSystem(def, 0, { 10.0f, 20.0f, 30.0f }, false, fixedRandom(32767));
	HANATOKA_CHECK_EQUAL(system.mParticles.size(), size_t(3));
	const Particle& p = system.mParticles[0];
	HANATOKA_CHECK_EQUAL(p.mPosition[0], 12.0f);
	HANATOKA_CHECK_EQUAL(p.mPosition[1], 20.0f);
	HANATOKA_CHECK_EQUAL(p.mPosition[2], 35.0f);
	HANATOKA_CHECK_EQUAL(p.mSize, 5.0f);
	HANATOKA_CHECK_EQUAL(p.mFrame, 5);
	HANATOKA_CHECK(particleAlive(p, def));
}

HANATOKA_TEST(particles_emit_every_interval_along_the_way)
{
	const ParticleDef def = smoke();
	ParticleSystem system = startParticleSystem(def, 0, {}, false, fixedRandom(16384));
	placeParticleSystem(system, { 0.0f, 0.0f, 0.0f }, IDENTITY_AXES);
	placeParticleSystem(system, { 0.0f, 100.0f, 0.0f }, IDENTITY_AXES);		// placed once: the start stays
	HANATOKA_CHECK_EQUAL(system.mLastPosition[1], 0.0f);
	// 0.35 s at 10 a second: 3 intervals due, emitted while more than one is left: 3, a third of the way each
	HANATOKA_CHECK(runParticleSystem(system, def, 0.35f, fixedRandom(16384)));
	HANATOKA_CHECK_EQUAL(system.mSlot, 3);
	HANATOKA_CHECK(std::fabs(system.mParticles[0].mPosition[1] - 0.0f) < 1e-3f);
	HANATOKA_CHECK(std::fabs(system.mParticles[1].mPosition[1] - 33.333f) < 1e-2f);
	HANATOKA_CHECK(std::fabs(system.mParticles[2].mPosition[1] - 66.667f) < 1e-2f);
	HANATOKA_CHECK(std::fabs(system.mTime - 0.05f) < 1e-4f);
	// Fading (BLEND_ALPHA, FADE_LINEAR): the alpha × (1 − age / life), the age before this frame's
	HANATOKA_CHECK(std::fabs(system.mParticles[0].mColor[3] - 0.8f) < 1e-6f);
	HANATOKA_CHECK(runParticleSystem(system, def, 0.0f, fixedRandom(16384)));
	HANATOKA_CHECK(std::fabs(system.mParticles[0].mColor[3] - 0.8f * 0.65f) < 1e-5f);
}

HANATOKA_TEST(particles_ring_wraps_and_stopped_systems_end)
{
	const ParticleDef def = smoke();
	ParticleSystem system = startParticleSystem(def, 0, {}, false, fixedRandom(0));
	placeParticleSystem(system, {}, IDENTITY_AXES);
	for (int i = 0; i < 16; ++i)
		HANATOKA_CHECK(runParticleSystem(system, def, 0.1001f, fixedRandom(0)));
	HANATOKA_CHECK(system.mSlot < 14);
	system.mStopped = true;
	system.mFreeWhenDead = true;
	HANATOKA_CHECK(runParticleSystem(system, def, 0.5f, fixedRandom(0)));
	HANATOKA_CHECK(runParticleSystem(system, def, 2.0f, fixedRandom(0)));		// the dead counted before this frame's ageing
	HANATOKA_CHECK(!runParticleSystem(system, def, 0.0f, fixedRandom(0)));
}

HANATOKA_TEST(particles_texture_set_pick_and_sine_table)
{
	ParticleDef def = smoke();
	def.mTextureSetCount = 3;
	HANATOKA_CHECK_EQUAL(startParticleSystem(def, 0, {}, false, fixedRandom(0)).mTexture, 0);
	HANATOKA_CHECK_EQUAL(startParticleSystem(def, 0, {}, false, fixedRandom(20000)).mTexture, 1);
	HANATOKA_CHECK_EQUAL(startParticleSystem(def, 0, {}, false, fixedRandom(32767)).mTexture, 3);
	HANATOKA_CHECK(std::fabs(tableSin(90.9f) - 1.0f) < 1e-6f);
	HANATOKA_CHECK(std::fabs(tableCos(-90.0f)) < 1e-6f);
	HANATOKA_CHECK(std::fabs(tableSin(-30.0f) + 0.5f) < 1e-6f);
}

HANATOKA_TEST(particles_damage_every_kth_slot_ramping_over_the_life)
{
	ParticleDef def = smoke();
	def.mEmitMode = 1;			// EMIT_ONCE: 12 living particles
	def.mEmitRate = 12;
	def.mDamageTouch = TouchFlags::ENEMIES;
	def.mDamageAmount = 25;		// every 100 / 25 = 4th slot
	def.mDamageValues = { 10.0f, 0.0f };
	ParticleSystem system = startParticleSystem(def, 0, {}, false, fixedRandom(0));
	std::vector<float> amounts;
	const ParticleHurt hurt = [&](const Vector3&, float amount) { amounts.push_back(amount); };
	HANATOKA_CHECK(runParticleSystem(system, def, 0.5f, fixedRandom(0), hurt));
	HANATOKA_CHECK_EQUAL(amounts.size(), size_t(3));			// slots 0, 4, 8
	HANATOKA_CHECK_EQUAL(amounts[0], 10.0f);					// age 0: the first value
	amounts.clear();
	runParticleSystem(system, def, 0.1f, fixedRandom(0), hurt);
	HANATOKA_CHECK_EQUAL(amounts.size(), size_t(3));
	HANATOKA_CHECK_EQUAL(amounts[0], 5.0f);						// half its life: halfway to the second

	// An amount of 0: only slot 0 (the original's k is INT32_MIN)
	def.mDamageAmount = 0;
	system = startParticleSystem(def, 0, {}, false, fixedRandom(0));
	amounts.clear();
	runParticleSystem(system, def, 0.1f, fixedRandom(0), hurt);
	HANATOKA_CHECK_EQUAL(amounts.size(), size_t(1));
}
