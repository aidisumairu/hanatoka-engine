/*
*	Particle systems (see ParticleDefinitions.h). Values may continue on later lines except for `texture`,
*	`texture_set`'s first three and `damage`; unknown keys are skipped silently.
*/

#include "airstrike/formats/ParticleDefinitions.h"
#include "airstrike/formats/FileSystem.h"

#include <algorithm>
#include <cmath>


namespace hanatoka::airstrike
{

	namespace
	{
		constexpr bool NEXT_LINE = true;
		constexpr bool SAME_LINE = false;

		template<size_t N>
		void readFloats(ScriptReader& reader, std::array<float, N>& values)
		{
			for (float& value : values)
				value = reader.nextFloat(NEXT_LINE);
		}
	}


	void ParticleTable::parse(std::string_view fileName, std::string_view text)
	{
		ScriptReader reader(fileName, text);
		while (parseOne(reader))
		{
		}
	}

	const ParticleDef* ParticleTable::find(std::string_view name) const
	{
		for (const ParticleDef& system : mSystems)
		{
			if (system.mName == name)
				return &system;
		}
		return nullptr;
	}

	bool ParticleTable::parseOne(ScriptReader& reader)
	{
		if (!reader.next(NEXT_LINE))
			return false;
		if (mSystems.size() >= MAX_PARTICLE_SYSTEMS)
			reader.fail("Too many particle system descriptors.");

		ParticleDef& def = mSystems.emplace_back();
		def.mName = reader.token();
		if (!reader.next(NEXT_LINE))
			return false;
		if (!reader.is("{"))
			reader.fail("'{' expected");

		while (true)
		{
			if (!reader.next(NEXT_LINE))
				reader.fail("Unexpected end of file");
			if (reader.is("}"))
				return true;

			if (reader.is("texture"))
			{
				def.mTexture = reader.nextString(SAME_LINE);
				def.mTextureColumns = reader.nextInteger(SAME_LINE);
				def.mTextureRows = reader.nextInteger(SAME_LINE);
			}
			else if (reader.is("texture_set"))
			{
				def.mTextureSetCount = reader.nextInteger(SAME_LINE);
				def.mTextureColumns = reader.nextInteger(SAME_LINE);
				def.mTextureRows = reader.nextInteger(SAME_LINE);
				def.mTextureSet.clear();
				const int32 count = std::min<int32>(def.mTextureSetCount, int32(ParticleDef::MAX_SET_TEXTURES));
				for (int32 i = 0; i < count; ++i)
					def.mTextureSet.push_back(reader.nextString(NEXT_LINE));
			}
			else if (reader.is("blend_mode"))
			{
				reader.next(NEXT_LINE);
				if (reader.is("BLEND_ALPHA"))
					def.mBlend = 1;
				else if (reader.is("BLEND_ADD"))
					def.mBlend = 2;
				else if (reader.is("BLEND_FILTER"))
					def.mBlend = 3;
			}
			else if (reader.is("coords"))
			{
				reader.next(NEXT_LINE);
				if (reader.is("COORD_DECART"))
					def.mCoords = 0;
				else if (reader.is("COORD_SPHERE"))
					def.mCoords = 2;
				else if (reader.is("COORD_CILINDER"))
					def.mCoords = 1;
			}
			else if (reader.is("axis"))
			{
				readFloats(reader, def.mAxis);
				const float length = std::sqrt(def.mAxis[0] * def.mAxis[0] + def.mAxis[1] * def.mAxis[1] + def.mAxis[2] * def.mAxis[2]);
				if (length != 0.0f)
				{
					for (float& component : def.mAxis)
						component *= 1.0f / length;
				}
			}
			else if (reader.is("rflag"))
			{
				reader.next(NEXT_LINE);
				if (reader.is("RF_NOLIGHTING"))
					def.mRenderFlags |= 0x1;
				else if (reader.is("RF_NOCULLING"))
					def.mRenderFlags |= 0x2;
				else if (reader.is("RF_NODEPTHTEST"))
					def.mRenderFlags |= 0x4;
				else if (reader.is("RF_NODEPTHWRITE"))
					def.mRenderFlags |= 0x8;
			}
			else if (reader.is("damage"))
			{
				reader.next(SAME_LINE);
				// (AirStrike 3D's, 0x413133 in its January build, replaces and has no TOUCH_CIVILIAN)
				const bool airStrike3D = mVersion == EngineVersion::AirStrike3D;
				if (reader.is("TOUCH_ENEMIES"))
					def.mDamageTouch = airStrike3D ? 0x1 : def.mDamageTouch | 0x1;
				else if (reader.is("TOUCH_PLAYER"))
					def.mDamageTouch = airStrike3D ? 0x2 : def.mDamageTouch | 0x2;
				else if (reader.is("TOUCH_CIVILIAN") && !airStrike3D)
					def.mDamageTouch |= 0x4;
				reader.next(SAME_LINE);
				def.mDamageAmount = int32(std::trunc(parseDouble(reader.token())));
				def.mDamageValues[0] = reader.nextFloat(SAME_LINE);
				def.mDamageValues[1] = reader.nextFloat(SAME_LINE);
			}
			else if (reader.is("draw_mode"))
			{
				reader.next(NEXT_LINE);
				if (reader.is("DRAW_VERT"))
					def.mDrawMode = 1;
				else if (reader.is("DRAW_HORIZ"))
					def.mDrawMode = 2;
			}
			else if (reader.is("emit_mode"))
			{
				reader.next(NEXT_LINE);
				if (reader.is("EMIT_ONCE"))
					def.mEmitMode = 1;
				else if (reader.is("EMIT_DURATION"))
					def.mEmitMode = 2;
			}
			else if (reader.is("emit_time"))
				def.mEmitTime = float(reader.nextInteger(NEXT_LINE));
			else if (reader.is("emit_rate"))
				def.mEmitRate = reader.nextInteger(NEXT_LINE);
			else if (reader.is("life_time"))
				def.mLifeTime = reader.nextFloat(NEXT_LINE);
			else if (reader.is("init_offset"))
				readFloats(reader, def.mInitOffset);
			else if (reader.is("init_velocity"))
				readFloats(reader, def.mInitVelocity);
			else if (reader.is("init_color"))
			{
				for (float& value : def.mInitColor)
				{
					const float v = reader.nextFloat(NEXT_LINE);
					value = (v >= 0.0f) ? std::min(v, 1.0f) : 0.0f;
				}
			}
			else if (reader.is("init_size"))
				readFloats(reader, def.mInitSize);
			else if (reader.is("init_angle"))
				readFloats(reader, def.mInitAngle);
			else if (reader.is("init_frame"))
			{
				for (float& value : def.mInitFrame)
					value = float(reader.nextInteger(NEXT_LINE));
			}
			else if (reader.is("anim_mode"))
			{
				reader.next(NEXT_LINE);
				if (reader.is("ANIM_LINEAR"))
					def.mAnimMode = 1;
				else if (reader.is("ANIM_NORMAL"))
					def.mAnimMode = 2;
				else if (reader.is("ANIM_LOOP"))
					def.mAnimMode = 3;
			}
			else if (reader.is("anim_speed"))
				def.mAnimSpeed = reader.nextInteger(NEXT_LINE);
			else if (reader.is("accel"))
				readFloats(reader, def.mAccel);
			else if (reader.is("fade_mode"))
			{
				reader.next(NEXT_LINE);
				if (reader.is("FADE_LINEAR"))
					def.mFadeMode = 1;
				else if (reader.is("FADE_EXP"))
					def.mFadeMode = 2;
			}
			else if (reader.is("fade_factor"))
				def.mFadeFactor = reader.nextFloat(NEXT_LINE);
			else if (reader.is("size"))
				def.mSize = reader.nextFloat(NEXT_LINE);
			else if (reader.is("spin"))
				def.mSpin = reader.nextFloat(NEXT_LINE);
			else if (reader.is("color"))
				readFloats(reader, def.mColor);
		}
	}


	bool loadParticles(FileSystem& files, ParticleTable& particles, ScriptError& error)
	{
		particles.clear();
		for (const std::string& path : files.list("particles", "ps"))
		{
			const std::optional<std::vector<uint8>> data = files.read(path);
			if (!data)
				continue;
			try
			{
				particles.parse(path, std::string_view(reinterpret_cast<const char*>(data->data()), data->size()));
			}
			catch (const ScriptException& exception)
			{
				error = exception.mError;
				return false;
			}
		}
		return true;
	}

}
