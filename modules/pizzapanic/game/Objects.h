/*
*	Pizza Panic's objects as the game runs them: made from the map's objects at its start (`Map_Begin`) or by other
*	objects (`Obj_Create`), kept in one list in drawing order (`Obj_Insert`: by the type's order, the last made first
*	among equals), each tick run in that order (`Obj_UpdateAll`; the dead removed after their tick), then drawn in that
*	order (`Obj_DrawAll`: the frame when visible, then the type's own drawing). A type's function gets three messages:
*	made (0), a tick (1), drawn (2); here a Behaviour (ObjectBehaviours.cpp) with a function per message, by type name.
*	A level's decors are drawn by its `_DrawDecors` object.
*
*	  ObjectWorld world;
*	  world.begin(map, level, 640, 480, loadSheet);
*	  for (uint32 n = 0; n < ticks; ++n)
*	      world.tick(cameraX, cameraY);
*	  world.draw(image, loadSheet, int(cameraX), int(cameraY));
*/

#pragma once

#include "pizzapanic/formats/GfxImage.h"
#include "pizzapanic/formats/MapFile.h"
#include "pizzapanic/game/MapView.h"
#include "pizzapanic/game/ObjectTypes.h"
#include "hanatoka/Hanahanu.h"
#include "hanahanu/core/Framebuffer.h"

#include <array>
#include <climits>
#include <functional>
#include <list>
#include <random>
#include <string>
#include <vector>


namespace hanatoka::pizzapanic
{

	inline constexpr size_t MAX_OBJECTS = 512;		// Obj_Create's pool
	inline constexpr const char* SPRITES_GFX = "Graphics/Sprites.gfx";		// the sheet most types draw from (0x8fc638)

	struct Behaviour;

	// One of the 512 0x150-byte records; the record's offsets in the comments
	struct GameObject
	{
		const ObjectType* mType = nullptr;
		const Behaviour* mBehaviour = nullptr;		// +0x54: the type's function (null: none written yet)
		const MapObject* mMapObject = nullptr;		// +0x74: made from the map; null when made by the game
		bool mVisible = true;						// +4: Obj_DrawAll draws the frame
		bool mMirrored = false;						// +8
		bool mDead = false;							// +0x1c: removed after its tick
		float mX = 0.0f;							// +0x7c, +0x80
		float mY = 0.0f;
		float mFrame = 0.0f;						// +0x84: the frame drawn (truncated)
		float mPathPosition = 0.0f;					// +0x78: along the map object's path, in segments
		float mSpeedX = 0.0f;						// +0x98, +0x9c
		float mSpeedY = 0.0f;
		std::array<float, 16> mVars {};				// +0xc8 + 4n: the type's own (each behaviour names its own)
		std::array<float, 4> mBox {};				// +0xb4: left, top (from the position), width, height
		uint32 mBoxLists = 0;						// +0xb0: the collision lists the box is in (bits)
	};

	// A map object's path (`Map_BuildPath`): Catmull-Rom control points through the object's place and its points, and
	// back (or round, a loop), so a segment n runs between points n + 1 and n + 2
	struct ObjectPath
	{
		std::vector<MapPoint> mPoints;
		int mSegments = 0;
		float mLength = 0.0f;						// the straight lines between the segments' ends, summed
	};

	ObjectPath buildPath(const MapObject& object);

	// The Catmull-Rom spline (0x420640) between p1 and p2 at t (0 … 1)
	float catmullRom(float p0, float p1, float p2, float p3, float t);

	class ObjectWorld;

	struct DrawContext
	{
		Framebuffer& mImage;
		const std::function<const GfxImage*(const std::string&)>& mSheets;
		int mCameraX = 0;
		int mCameraY = 0;
		uint32 mTickCount = 0;
	};

	// A type's function: made, a tick, drawn (after its frame); any of them null
	struct Behaviour
	{
		const char* mName;
		void (*mCreate)(ObjectWorld& world, GameObject& object);
		void (*mTick)(ObjectWorld& world, GameObject& object);
		void (*mDraw)(const ObjectWorld& world, const GameObject& object, const DrawContext& context);
	};

	// Null for a type whose function isn't written yet (it stays as made: its first frame)
	const Behaviour* findBehaviour(std::string_view typeName);

	class ObjectWorld
	{
	public:
		using SheetLoader = std::function<const GfxImage*(const std::string&)>;

		// Map_Begin: the objects of the map (those whose second link is −1) made in its order; a level makes
		// `_DrawDecors` first, which draws the decors (kind 2) from the cells round the camera
		void begin(const MapFile& map, bool level, int viewWidth, int viewHeight, const SheetLoader& sheets);

		// Obj_Create: null when the 512 are taken
		GameObject* create(const ObjectType& type, float x, float y, bool mirrored, const MapObject* mapObject = nullptr);

		// One tick: every object's (Obj_UpdateAll), then a level's update range round the camera (Game_Tick)
		void tick(float cameraX, float cameraY);

		// Obj_DrawAll
		void draw(Framebuffer& image, const SheetLoader& sheets, int cameraX, int cameraY) const;

		const std::list<GameObject>& getObjects() const	{ return mObjects; }
		uint32 getTickCount() const						{ return mTickCount; }
		float getCameraY() const						{ return mCameraY; }
		// g_player; shortcut: the map's Skater as placed, until its function runs (P4)
		const GameObject* getPlayer() const				{ return mPlayer; }

		// 0x402360: the object's x inside the level's update range (the camera's x kept in Main, −128 … +768)
		bool isInUpdateRange(const GameObject& object) const	{ return object.mX > mUpdateMin && object.mX < mUpdateMax; }

		// 0x41e090: a random number in [0, 1); shortcut: our own generator, not the game's lagged Fibonacci one
		float random()									{ return std::uniform_real_distribution<float>(0.0f, 1.0f)(mRandom); }

		// 0x423430: Main's tile at a map pixel is solid (its frame's tenth CTBL dword non-zero); outside: not
		bool isTileSolid(float x, float y) const;

		// 0x422e90: along the object's path at speed pixels a tick; turns the object to its motion's side
		void moveAlongPath(GameObject& object, float speed);

		// 0x421d80: the collision box (from the position) and the lists it is in
		static void setBox(GameObject& object, float left, float top, float width, float height, uint32 lists);

		// 0x4257c0: the frame moved on by speed through count frames from first, round; true when it went round
		static bool animate(GameObject& object, float first, float count, float speed);

		void drawDecors(const DrawContext& context) const;

	private:
		std::list<GameObject> mObjects;				// in drawing order
		std::vector<ObjectPath> mPaths;				// by map object
		const MapFile* mMap = nullptr;
		const MapLayer* mMainLayer = nullptr;
		const GfxImage* mMainTiles = nullptr;
		std::vector<MapSprite> mDecors;				// by cell
		int mViewWidth = 640;
		int mViewHeight = 480;
		bool mLevel = false;
		const GameObject* mPlayer = nullptr;
		uint32 mTickCount = 0;						// g_tickCount: ticks since the map began
		float mCameraY = 0.0f;
		float mUpdateMin = 0.0f;					// 0x911e38, 0x8fc6bc
		float mUpdateMax = 0.0f;
		std::minstd_rand mRandom;
	};

}
