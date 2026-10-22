/*
*	The AirStrike engine's particle systems in play (AirStrike 3D II: the instances 0x4196f0 / 0x419740, the emitter
*	0x419960, the update 0x419cd0, the placement 0x4198f0; docs/game/particles.md): an instance of a `particles\*.ps`
*	definition (ParticleDefinitions.h), made by an `attach` naming it and placed by its holder each frame, with a ring of
*	particles it emits into.
*
*	  ParticleSystem system = startParticleSystem(def, index, position, oriented, random);
*	  placeParticleSystem(system, holderPosition, holderAxes);	// each frame, from the holder's think
*	  if (!runParticleSystem(system, def, seconds, random)) …		// done: stopped and every particle dead
*
*	`random` is the C runtime's rand() the scripts share (ScriptMachine::random): the emitter's draws come from the same
*	sequence, as in the original.
*/

#pragma once

#include "airstrike/Vector.h"
#include "airstrike/formats/ParticleDefinitions.h"

#include <functional>
#include <vector>


namespace hanatoka::airstrike
{

	inline constexpr size_t MAX_PARTICLE_SYSTEMS = 256;		// the instance pool (0x20e454c's free list)

	// One particle (0x38 bytes)
	struct Particle
	{
		float mAge = 0.0f;
		int32 mFrame = 0;
		Vector3 mPosition = {};			// the world's; for `coords` 1 / 2: angle, radius, height / angle, angle, radius
		Vector3 mVelocity = {};
		float mSize = 0.0f;				// half the quad's side
		float mAngle = 0.0f;			// degrees (the vertical and horizontal quads)
		std::array<float, 4> mColor = {};	// RGBA
	};

	// An instance (0x60 bytes)
	struct ParticleSystem
	{
		int mDefinition = 0;			// +0x08: the definition's index
		bool mStopped = false;			// +0x0c: no more emission (its holder removed or freed)
		bool mPlaced = false;			// +0x0d: placed once (the emission's start set)
		bool mFreeWhenDead = false;		// +0x0e: freed once every particle is dead
		bool mOriented = false;			// +0x0f: velocities through the holder's axes, angles by its forward axis
		float mTime = 0.0f;				// +0x10: time not yet emitted
		int mTexture = -1;				// +0x14: -1 the definition's texture, else its texture_set index
		Vector3 mPosition = {};			// +0x18
		Vector3 mLastPosition = {};		// +0x24: where the emission continues from
		Axes mAxes = {};				// +0x30: zero until placed
		int mSlot = 0;					// +0x54: the ring's next particle
		std::vector<Particle> mParticles;	// +0x58 / +0x5c
	};

	using ParticleRandom = std::function<int()>;		// 0 … 32767
	using ParticleHurt = std::function<void(const Vector3& position, float amount)>;

	// 0x419740: EMIT_ONCE emits `emit_rate` particles at once (from `position`, with the axes still zero); otherwise
	// a ring of trunc(emit_rate × life_time + 4) particles, all dead. The texture: with a texture_set a random one of it
	ParticleSystem startParticleSystem(const ParticleDef& def, int index, const Vector3& position, bool oriented,
		const ParticleRandom& random);

	// 0x4198f0: the holder's position and axes; the first time (not stopped) also the emission's start
	void placeParticleSystem(ParticleSystem& system, const Vector3& position, const Axes& axes);

	// 0x419cd0: emission (unless stopped or EMIT_ONCE) every 1 / emit_rate seconds of time, from the last emission's
	// place towards the position; then every living particle (with `damage` every k-th slot first `hurt`s at its place,
	// 0x40bbc0) moves, grows, turns, fades and ages. False once it is to be freed
	bool runParticleSystem(ParticleSystem& system, const ParticleDef& def, float seconds, const ParticleRandom& random,
		const ParticleHurt& hurt = {});

	inline bool particleAlive(const Particle& particle, const ParticleDef& def)	{ return particle.mAge <= def.mLifeTime; }

	// The original's sine table (0x417330: 450 entries of sin(i°), cos at +90): an angle truncated to whole degrees,
	// into 0 … 359
	float tableSin(float degrees);
	float tableCos(float degrees);

}
