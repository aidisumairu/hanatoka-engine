/*
*	The AirStrike engine's object definitions (`objects\*.obj`, `G_LoadObjects` / `G_ParseObject`;
*	docs/formats/text-definitions.md): every kind of thing in the game (helicopters, rotors, tanks, buildings, effects,
*	items) as a named block of keys.
*
*	  ObjectTable objects;
*	  ScriptError error;
*	  if (!loadObjects(files, objects, error))
*	      report(error);
*	  int helic = objects.find("helic1");      // 1-based, 0 if unknown (the original's numbering)
*	  const ObjectDef& def = objects.get(helic);
*
*	Values keep the original's numbers (the constants' values, the flag bits) so that the scripts and saved state can
*	use them as the original does.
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

	enum class ObjectType : int32
	{
		Model = 0,		// TYPE_MODEL
		Sprite = 1,		// TYPE_SPRITE
		Mark = 2,		// TYPE_MARK
		HSprite = 3,	// TYPE_HSPRITE
		VSprite = 4		// TYPE_VSPRITE
	};

	enum class BlendMode : int32
	{
		None = 0,
		Alpha = 1,		// BLEND_ALPHA
		Add = 2,		// BLEND_ADD
		Filter = 3		// BLEND_FILTER
	};

	enum class EnvMode : int32
	{
		None = 0,
		Glitter = 1,	// ENV_GLITTER
		Chrome = 2,		// ENV_CHROME
		Quad = 3		// ENV_QUAD
	};

	enum class SortClass : int32
	{
		Opaque = 0,		// SORT_OPAQUE
		Trans = 2,		// SORT_TRANS
		Effect = 3		// SORT_EFFECT
	};

	// SHADOW_PLANAR, _LOW and _HIGH are read as SHADOW_PLANAR_PROJECTED, _LOW and _HIGH
	enum class ShadowMode : int32
	{
		None = 0,
		Projected = 1,
		ProjectedLow = 2,
		ProjectedHigh = 3,
		PlanarProjected = 7,
		PlanarProjectedLow = 8,
		PlanarProjectedHigh = 9
	};

	enum class Side : int32
	{
		None = 0,
		Player = 1,		// player
		Enemy = 2,		// enemy
		Item = 3,		// item
		Civilian = 5	// civilian
	};

	namespace RenderFlags
	{
		inline constexpr uint32 NO_LIGHTING = 0x1;			// RF_NOLIGHTING
		inline constexpr uint32 NO_CULLING = 0x2;			// RF_NOCULLING
		inline constexpr uint32 NO_DEPTH_TEST = 0x4;		// RF_NODEPTHTEST
		inline constexpr uint32 NO_DEPTH_WRITE = 0x8;		// RF_NODEPTHWRITE
		inline constexpr uint32 ENVIRONMENT_MAP = 0x20;		// set by `envmap`
		inline constexpr uint32 NO_DYNAMIC_LIGHT = 0x200;	// RF_NODLIGHT
		inline constexpr uint32 BANNER = 0x10000;			// RF_BANNER
	}

	namespace ObjectFlags
	{
		inline constexpr uint32 ON_GROUND = 0x1;			// FL_ONGROUND
		inline constexpr uint32 ON_GROUND_NORMAL = 0x3;		// FL_ONGROUND_NORMAL (with ON_GROUND)
		inline constexpr uint32 ON_WATER = 0x4;				// FL_ONWATER
		inline constexpr uint32 ON_WATER_NORMAL = 0xC;		// FL_ONWATER_NORMAL (with ON_WATER)
		inline constexpr uint32 NO_DRAW = 0x10;				// FL_NODRAW
		inline constexpr uint32 TEMPORARY = 0x20;			// FL_TEMPORARY
		inline constexpr uint32 NON_TARGET = 0x100;			// FL_NONTARGET
		inline constexpr uint32 ON_WATER_FLAT = 0x204;		// FL_ONWATER_FLAT (with ON_WATER)
		inline constexpr uint32 POINT_COLLISION = 0x1000;	// FL_POINT_COLLISION; also set for every type but TYPE_MODEL
	}

	namespace TouchFlags
	{
		inline constexpr uint32 ENEMIES = 0x1;				// TOUCH_ENEMIES
		inline constexpr uint32 PLAYER = 0x2;				// TOUCH_PLAYER
		inline constexpr uint32 CIVILIAN = 0x4;				// TOUCH_CIVILIAN
		inline constexpr uint32 ALL = 0xF;					// TOUCH_ALL (replaces the others)
	}

	// `attach [abs] [night] [id <name>] <object> <tag>`: another object carried at a tag of this one's model
	struct Attachment
	{
		std::string mObject;
		std::string mTag;
		std::string mId;
		bool mAbsolute = false;
		bool mNightOnly = false;
	};

	// `skid_mark <x> <y> <z> <texture>`
	struct SkidMarkDef
	{
		std::array<float, 3> mValues = {};
		std::string mTexture;
	};

	struct ObjectDef
	{
		static constexpr size_t MAX_ATTACHMENTS = 64;

		std::string mName;
		ObjectType mType = ObjectType::Model;
		std::string mModel;
		std::string mSkin;
		std::string mEnvironmentMap;
		BlendMode mBlend = BlendMode::None;
		EnvMode mEnvMode = EnvMode::None;
		uint32 mRenderFlags = 0;
		ShadowMode mShadow = ShadowMode::None;
		SortClass mSort = SortClass::Opaque;
		Side mSide = Side::None;
		uint32 mFlags = 0;
		uint32 mTouch = 0;
		int32 mHealth = 0;
		int32 mDamage = 0;
		float mSpeed = 0.0f;
		int32 mScore = 0;
		float mScale = 0.0f;
		std::array<float, 3> mBoundingBoxScale = { 0.7f, 0.7f, 0.7f };
		std::array<int32, 2> mFrames = {};
		std::array<float, 4> mMin = {};		// four numbers each; their meaning is to find in the game code
		std::array<float, 4> mMax = {};
		std::string mScript;				// path of the compiled script, empty for none

		// `light <n> <a> <b> <c>` and `light_dir <n> <a> <b> <c> <dx> <dy> <dz> <m>` (the direction normalised);
		// what the numbers mean is to find in the renderer
		bool mLightDirectional = false;
		int32 mLightNumber = 0;
		std::array<float, 3> mLightValues = {};
		std::array<float, 3> mLightDirection = {};
		float mLightLast = 0.0f;

		std::vector<Attachment> mAttachments;
		std::vector<SkidMarkDef> mSkidMarks;
	};


	class ObjectTable
	{
	public:
		static constexpr size_t MAX_OBJECTS = 2048;

	public:
		// Parses one file's definitions and appends them, in order; unknown keys are listed in `warnings`.
		// Throws ScriptException on a syntax error, as the original quits there.
		void parse(std::string_view fileName, std::string_view text, std::vector<std::string>& warnings);
		void clear()										{ mObjects.clear(); }
		// The parser's branch (AirStrike 3D II's by default). AirStrike 3D's (ParseObject 0x40a240 in its January build)
		// has no speed, civilian, skid_mark, FL_ONWATER_NORMAL / _FLAT or TOUCH_CIVILIAN (unknown keys there), and its
		// touch replaces: TOUCH_ENEMIES 1, TOUCH_PLAYER 2, TOUCH_ALL 3
		void setVersion(EngineVersion version)				{ mVersion = version; }

		size_t size() const									{ return mObjects.size(); }
		const ObjectDef& get(int index) const				{ return mObjects[size_t(index - 1)]; }	// 1 … size()

		// The first definition with exactly this name (later ones with the same name are never found); 0 if none
		int find(std::string_view name) const;

	private:
		bool parseOne(ScriptReader& reader, std::vector<std::string>& warnings);

	private:
		std::vector<ObjectDef> mObjects;
		EngineVersion mVersion = EngineVersion::AirStrike3DII;
	};

	// G_LoadObjects: every file `FileSystem::list("objects", "obj")` returns, in that order (an entry in several archives
	// is parsed once per archive); false with `error` on a syntax error or when there are no object files
	bool loadObjects(FileSystem& files, ObjectTable& objects, ScriptError& error, std::vector<std::string>* warnings = nullptr);

}
