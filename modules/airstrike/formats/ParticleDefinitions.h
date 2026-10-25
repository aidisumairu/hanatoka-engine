/*
*	The AirStrike engine's particle systems (`particles\*.ps`, `G_LoadParticles` / `G_ParseParticleSystem`;
*	docs/formats/text-definitions.md): fire, smoke, sparks, explosions, as named blocks of emitter settings.
*/

#pragma once

#include "airstrike/EngineVersion.h"
#include "airstrike/formats/ScriptReader.h"

#include <array>
#include <string>
#include <string_view>
#include <vector>


namespace hanatoka::airstrike
{

	class FileSystem;

	struct ParticleDef
	{
		static constexpr size_t MAX_SET_TEXTURES = 8;

		std::string mName;

		// `texture <path> <columns> <rows>` or `texture_set <count> <columns> <rows> <path>…` (frames in a grid)
		std::string mTexture;
		int32 mTextureSetCount = 0;							// as written; at most 8 paths are read
		std::vector<std::string> mTextureSet;
		int32 mTextureColumns = 0;
		int32 mTextureRows = 0;

		int32 mBlend = 0;			// BLEND_ALPHA 1, BLEND_ADD 2, BLEND_FILTER 3
		int32 mCoords = 0;			// COORD_DECART 0, COORD_CILINDER 1, COORD_SPHERE 2
		int32 mDrawMode = 0;		// DRAW_VERT 1, DRAW_HORIZ 2
		int32 mEmitMode = 0;		// EMIT_ONCE 1, EMIT_DURATION 2
		int32 mAnimMode = 0;		// ANIM_LINEAR 1, ANIM_NORMAL 2, ANIM_LOOP 3
		int32 mFadeMode = 0;		// FADE_LINEAR 1, FADE_EXP 2
		uint32 mRenderFlags = 0;	// RF_NOLIGHTING 0x1, RF_NOCULLING 0x2, RF_NODEPTHTEST 0x4, RF_NODEPTHWRITE 0x8

		float mEmitTime = 0.0f;		// read as an integer: `emit_time 0.5` is 0
		int32 mEmitRate = 0;
		float mLifeTime = 0.0f;
		int32 mAnimSpeed = 0;
		float mFadeFactor = 1.0f;
		float mSize = 0.0f;
		float mSpin = 0.0f;

		std::array<float, 3> mAxis = { 0.0f, 0.0f, 1.0f };		// normalised on load
		std::array<float, 6> mInitOffset = {};
		std::array<float, 6> mInitVelocity = {};
		std::array<float, 2> mInitSize = {};
		std::array<float, 2> mInitFrame = {};					// read as integers
		std::array<float, 4> mInitColor = { 0.0f, 0.0f, 0.0f, 1.0f };	// each clamped to 0 … 1
		std::array<float, 2> mInitAngle = {};
		std::array<float, 3> mAccel = {};
		std::array<float, 4> mColor = {};						// not clamped

		// `damage <TOUCH_…> <amount> <a> <b>`
		uint32 mDamageTouch = 0;
		int32 mDamageAmount = 0;	// the number truncated to an integer
		std::array<float, 2> mDamageValues = {};
	};


	class ParticleTable
	{
	public:
		static constexpr size_t MAX_PARTICLE_SYSTEMS = 256;

	public:
		void parse(std::string_view fileName, std::string_view text);
		void clear()										{ mSystems.clear(); }
		// The parser's branch (AirStrike 3D II's by default); AirStrike 3D's differs only in damage's touch (ObjectTable's)
		void setVersion(EngineVersion version)				{ mVersion = version; }

		size_t size() const									{ return mSystems.size(); }
		const ParticleDef& get(size_t index) const			{ return mSystems[index]; }	// 0 … size() - 1
		const ParticleDef* find(std::string_view name) const;	// the first with this name

	private:
		bool parseOne(ScriptReader& reader);

	private:
		std::vector<ParticleDef> mSystems;
		EngineVersion mVersion = EngineVersion::AirStrike3DII;
	};

	// Every file `FileSystem::list("particles", "ps")` returns; none is not an error
	bool loadParticles(FileSystem& files, ParticleTable& particles, ScriptError& error);

}
