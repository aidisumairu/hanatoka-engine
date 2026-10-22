#include "airstrike/game/Particles.h"

#include <algorithm>
#include <cmath>
#include <limits>


namespace hanatoka::airstrike
{

	namespace
	{
		constexpr double RAND_SCALE = 1.0 / 32767.0;		// 0x48f178

		// rand() as 0 … 1 (stored as a float)
		float unitRandom(const ParticleRandom& random)		{ return float(double(random()) * RAND_SCALE); }

		// rand() as −1 … 1: (r − 0.5) × 2, each step stored as a float
		float signedRandom(const ParticleRandom& random)
		{
			const float r = float(double(unitRandom(random)) - 0.5);
			return r + r;
		}

		// The emitter (0x419960): a particle at the last emission's place (`coords` 0) or at the offset alone
		void emit(ParticleSystem& system, const ParticleDef& def, Particle& p, const ParticleRandom& random)
		{
			p.mAge = 0.0f;
			for (size_t i = 0; i < 3; ++i)
				p.mPosition[i] = (def.mCoords == 0) ? def.mInitOffset[i] + system.mLastPosition[i] : def.mInitOffset[i];
			for (size_t i = 0; i < 3; ++i)
				p.mPosition[i] = def.mInitOffset[3 + i] * signedRandom(random) + p.mPosition[i];
			for (size_t i = 0; i < 3; ++i)
				p.mVelocity[i] = def.mInitVelocity[3 + i] * signedRandom(random) + def.mInitVelocity[i];
			const Axes& a = system.mAxes;
			if (system.mOriented && def.mCoords == 0)
			{
				const Vector3 v = p.mVelocity;
				for (size_t i = 0; i < 3; ++i)
					p.mVelocity[i] = (a[3 + i] * v[1] + a[i] * v[0]) + a[6 + i] * v[2];
			}
			p.mColor = def.mInitColor;
			if (system.mOriented)		// the angle from the holder's forward axis (vectoangles' yaw − 90)
			{
				const float yaw = vectorToAngles({ a[3], a[4], a[5] })[2];
				p.mAngle = (def.mInitAngle[0] + yaw) + def.mInitAngle[1] * signedRandom(random);
			}
			else
				p.mAngle = def.mInitAngle[1] * signedRandom(random) + def.mInitAngle[0];
			// The size: the spread × rand plus the base truncated; the frame: the base truncated plus rand × the spread
			// truncated, truncated
			p.mSize = def.mInitSize[1] * unitRandom(random) + float(int32(def.mInitSize[0]));
			const int32 spread = int32(def.mInitFrame[1]);
			p.mFrame = int32(def.mInitFrame[0]) + int32(double(random()) * RAND_SCALE * double(spread));
		}

		float sineTable(int degrees)		{ return float(std::sin(double(degrees) * 3.141592653589793 / 180.0)); }

		// The draw's angle index: truncated, negative ones wrapped (0x435240)
		int tableIndex(float degrees)
		{
			const int angle = int(degrees);
			return ((angle % 360) + 360) % 360;
		}
	}

	float tableSin(float degrees)		{ return sineTable(tableIndex(degrees)); }
	float tableCos(float degrees)		{ return sineTable(tableIndex(degrees) + 90); }

	ParticleSystem startParticleSystem(const ParticleDef& def, int index, const Vector3& position, bool oriented,
		const ParticleRandom& random)
	{
		ParticleSystem system;
		system.mDefinition = index;
		system.mOriented = oriented;
		system.mPosition = position;
		system.mLastPosition = position;
		// texture_set: entry trunc(rand × (−1 / 32767) × count), negated (0 … count; count only for rand() = 32767)
		if (def.mTextureSetCount != 0)
			system.mTexture = -int32(double(random()) * -RAND_SCALE * double(def.mTextureSetCount));
		if (def.mEmitMode == 1)		// EMIT_ONCE
		{
			system.mParticles.resize(size_t(std::max(def.mEmitRate, 0)));
			for (Particle& p : system.mParticles)
				emit(system, def, p, random);
		}
		else
		{
			const int32 count = int32(double(float(def.mEmitRate) * def.mLifeTime) + 4.0);
			system.mParticles.resize(size_t(std::max(count, 0)));
			for (Particle& p : system.mParticles)
				p.mAge = def.mLifeTime + 1.0f;
		}
		return system;
	}

	void placeParticleSystem(ParticleSystem& system, const Vector3& position, const Axes& axes)
	{
		system.mPosition = position;
		system.mAxes = axes;
		if (!system.mStopped && !system.mPlaced)
		{
			system.mLastPosition = position;
			system.mPlaced = true;
		}
	}

	bool runParticleSystem(ParticleSystem& system, const ParticleDef& def, float seconds, const ParticleRandom& random,
		const ParticleHurt& hurt)
	{
		system.mTime += seconds;
		const int32 count = int32(system.mParticles.size());
		// Emission: while more than an interval is due, a particle from the last place, which moves by an even step of
		// the way to the position (the steps: the intervals due when the frame began)
		if (!system.mStopped && def.mEmitMode != 1 && count > 0)
		{
			const float interval = 1.0f / float(def.mEmitRate);
			Vector3 step;
			for (size_t i = 0; i < 3; ++i)
				step[i] = system.mPosition[i] - system.mLastPosition[i];
			const float steps = float(std::floor(double(system.mTime / interval)));
			const float fraction = 1.0f / steps;
			for (float& component : step)
				component = fraction * component;
			while (system.mTime > interval)
			{
				emit(system, def, system.mParticles[size_t(system.mSlot)], random);
				for (size_t i = 0; i < 3; ++i)
					system.mLastPosition[i] = system.mLastPosition[i] + step[i];
				system.mTime = system.mTime - interval;
				system.mSlot = (system.mSlot + 1) % count;
			}
		}

		// `damage`: every k-th slot hurts, k = trunc(100 / amount); an amount of 0 makes k INT32_MIN (the original's
		// conversion of infinity: slot 0 only); above 100 k is 0, a division by zero in the original (none in the data):
		// no damage
		int32 every = 0;
		if (0 != def.mDamageTouch && hurt)
			every = (def.mDamageAmount == 0) ? std::numeric_limits<int32>::min() : int32(100.0 / double(def.mDamageAmount));

		int dead = 0;
		for (int32 slot = 0; slot < count; ++slot)
		{
			Particle& p = system.mParticles[size_t(slot)];
			if (!particleAlive(p, def))
			{
				++dead;
				continue;
			}
			// The amount from the first value to the second over the particle's life
			if (every != 0 && slot % every == 0)
				hurt(p.mPosition, (def.mDamageValues[1] - def.mDamageValues[0]) * (p.mAge / def.mLifeTime) + def.mDamageValues[0]);
			p.mSize = def.mSize * seconds + p.mSize;
			p.mAngle = def.mSpin * seconds + p.mAngle;
			for (size_t i = 0; i < 3; ++i)
				p.mColor[i] = def.mColor[i] * seconds + p.mColor[i];
			for (size_t i = 0; i < 3; ++i)
				p.mVelocity[i] = def.mAccel[i] * seconds + p.mVelocity[i];
			for (size_t i = 0; i < 3; ++i)
				p.mPosition[i] = p.mVelocity[i] * seconds + p.mPosition[i];
			if (def.mFadeMode == 1)		// FADE_LINEAR: by the blend, the alpha (1) or the colour (2; 3 inverted)
			{
				float fade = (1.0f - p.mAge / def.mLifeTime) * def.mFadeFactor;
				if (def.mBlend == 1)
					p.mColor[3] = def.mInitColor[3] * fade;
				else if (def.mBlend == 2 || def.mBlend == 3)
				{
					if (def.mBlend == 3)
						fade = def.mFadeFactor - fade;
					for (size_t i = 0; i < 3; ++i)
						p.mColor[i] = def.mInitColor[i] * fade;
				}
			}
			if (def.mAnimMode == 1)		// ANIM_LINEAR: through the grid's frames over the life
			{
				const float t = p.mAge / def.mLifeTime;
				p.mFrame = int32(double(t) * double(def.mTextureColumns) * double(def.mTextureRows));
			}
			p.mAge = seconds + p.mAge;
		}
		return !(system.mFreeWhenDead && dead == count);
	}

}
