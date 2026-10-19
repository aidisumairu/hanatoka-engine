/*
*	A level of the AirStrike engine in play (AirStrike 3D II's G_StartLevel, G_SpawnMapObjects, G_RunEntities and what
*	they call; docs/game/entities.md): the entity pool, the map objects spawned as the camera scrolls, the entities'
*	states, thinks and scripts, damage, attachments. Headless: nothing is drawn or heard here.
*
*	  World world(files, objects, EngineVersion::AirStrike3DII);
*	  world.startLevel(level, map, terrain);
*	  for (;;) world.runFrame(seconds);
*
*	An entity's script-visible part (its "script block": the original's record from +0x84) lives in the script
*	machine's memory, so scripts reach its fields with index(e, n) as in the original; the rest is the C++ struct.
*	Not yet (later steps of the slice): touch (needs the screen projection), the players' helicopters' control, paths,
*	particles, sounds, the renderer's fields.
*/

#pragma once

#include "airstrike/EngineVersion.h"
#include "airstrike/Vector.h"
#include "airstrike/formats/LevelList.h"
#include "airstrike/formats/LevelMap.h"
#include "airstrike/formats/ModelFile.h"
#include "airstrike/formats/ObjectDefinitions.h"
#include "airstrike/script/ScriptMachine.h"
#include "airstrike/world/Terrain.h"

#include <list>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>


namespace hanatoka::airstrike
{

	class FileSystem;

	inline constexpr size_t ENTITY_POOL_SIZE = 1024;
	inline constexpr uint32 ENTITY_BLOCK_CELLS = 92;		// the original's +0x84 … +0x1f4

	// Script field numbers: index(e, n) (docs/game/entities.md)
	namespace Field
	{
		inline constexpr uint32 SELF = 0, AGE = 1, SIDE = 2, FLAGS = 3, DEAD = 4, POSITION = 5, OFFSET = 8, OLD_POSITION = 11,
			ANGLES = 14, VELOCITY = 17, ANGULAR_VELOCITY = 20, SPEED = 23, TURN_SPEED = 24, BANK = 25, COLOR = 28,
			SCALE = 32, FRAME = 33, HEALTH = 34, DAMAGE = 35, SCORE = 36, WAYPOINT_DELAY = 37, TYPE = 38, RENDER_FLAGS = 39,
			SORT = 40, WORLD_POSITION = 41, AXES = 44, DEFINITION_SCALE = 53;
	}

	// The entity's flags (+0x20)
	namespace EntityFlags
	{
		inline constexpr uint32 REMOVED = 0x1, THOUGHT = 0x2, ACTIVE = 0x4, IN_VIEW = 0x8, INVULNERABLE = 0x10,
			OWN_CLIP = 0x20, TARGETED = 0x100;
	}

	enum class EntityState : int32 { Active = 0, Waiting = 1, Leaving = 2 };

	struct Entity
	{
		uint32 mBlock = 0;							// the script block in the machine's memory
		bool mPooled = true;						// false: an `attach` part, owned by its parent
		Entity* mParent = nullptr;					// attached to (attach, AttachEntity)
		std::string mTag;							// the parent model's tag it sits at
		bool mRelative = false;						// +0x10: oriented by the tag (attach's `abs`, AttachEntity's 4th)
		bool mCounted = false;						// +0x11: attached by AttachEntity, counted in the root
		int mAttachedCount = 0;						// +0x14: AttachEntity children below this root
		std::string mName;							// +0x18: the definition's name, an attach part's id
		int mType = 0;								// the definition (1-based)
		EntityState mState = EntityState::Active;
		uint32 mFlags = 0;
		int mItem = 0;								// dropped on death
		int mPlayer = 0;
		bool mHasThread = false;
		ScriptThread mThread;
		uint32 mTouch = 0;
		Vector3 mBoundingBoxScale = {};
		float mMaxHealth = 0.0f;
		float mSinceHit = 0.0f;						// +0x74
		float mEffectTimer = 0.0f;					// +0x78 (the sequels)
		const Model* mModel = nullptr;
		float mRadius = 0.0f;
		std::vector<std::unique_ptr<Entity>> mChildren;		// the definition's attach parts
	};

	class World
	{
	public:
		World(FileSystem& files, const ObjectTable& objects, EngineVersion version);
		~World();

		// G_StartLevel's game part: the pools, the players' helicopters (`playerHelicopters`, by name; empty: none), one
		// spawn and think. The map and terrain are kept by reference
		void startLevel(const LevelDef& level, const LevelMap& map, const Terrain& terrain,
			const std::vector<std::string>& playerHelicopters = {});

		// G_Frame's part: the camera's scroll, map objects spawned, every entity's think
		void runFrame(float seconds);

		ScriptMachine& machine()							{ return mMachine; }
		const std::list<Entity*>& entities() const			{ return mEntities; }	// newest first, as the original
		Entity* findEntity(uint32 block) const;				// by its script block (what scripts hold); null if none
		float mapPosition();
		Entity* playerEntity(int player) const;				// the player's helicopter; null if none
		const std::vector<std::string>& warnings() const	{ return mWarnings; }
		void warnOnce(std::string text);

		// The record's fields in the machine's memory
		float get(const Entity& e, uint32 field)			{ return mMachine.memory().getFloat(e.mBlock + field * 4); }
		void set(const Entity& e, uint32 field, float value)	{ mMachine.memory().setFloat(e.mBlock + field * 4, value); }
		Vector3 getVector(const Entity& e, uint32 field)	{ return { get(e, field), get(e, field + 1), get(e, field + 2) }; }
		void setVector(const Entity& e, uint32 field, const Vector3& v)	{ for (uint32 i = 0; i < 3; ++i) set(e, field + i, v[i]); }

		// The engine's entity functions (the built-ins call them)
		Entity* initObject(int type, const Vector3& position);	// G_InitObject (a pool entity); null if none
		Entity* spawnEntity(int type, const Vector3& position);		// G_SpawnEntity: ground / water height
		void activate(Entity& e);									// G_ActivateEntity: the spawn handler, down the tree
		void remove(Entity& e);										// G_RemoveEntity
		void setActive(Entity& e, bool active);						// activate / deactivate built-ins
		void damage(Entity& e, float amount, int player);			// G_Damage
		void runEvent(Entity& e, ScriptEvent event);				// SL_RunEntity
		int findScript(const std::string& path);					// SL_Load: loaded once; -1 if it can't be
		int findObject(std::string_view name) const					{ return mObjects.find(name); }
		const ObjectTable& objects() const							{ return mObjects; }
		float terrainHeightAt(float x, float y) const;
		float waterHeight() const;
		float damageFactor()										{ return mMachine.memory().getFloat(mGlobals + 8); }
		int levelEnemies() const									{ return mLevelEnemies; }
		void countEnemy()											{ ++mLevelEnemies; }
		void think(Entity& e, bool run);							// G_RunEntity

	private:
		void defineVariables();
		void fill(Entity& e, int type, const std::string& tag, const Vector3& position);	// G_InitObject's body
		std::unique_ptr<Entity> createPart(int type, const std::string& tag);			// an `attach` part
		Entity* allocate();
		void free(Entity& e);
		void spawnMapObjects();
		void runEntities();
		void attachToParent(Entity& e);
		void physics(Entity& e);
		bool inActivationZone(const Entity& e);
		void setState(Entity& e, EntityState state);
		const Model* findModel(const std::string& path);

	private:
		FileSystem& mFiles;
		const ObjectTable& mObjects;
		EngineVersion mVersion;
		ScriptMachine mMachine;

		const LevelDef* mLevel = nullptr;
		const LevelMap* mMap = nullptr;
		const Terrain* mTerrain = nullptr;

		std::vector<std::unique_ptr<Entity>> mPool;
		std::vector<Entity*> mFree;
		std::list<Entity*> mEntities;
		std::unordered_map<uint32, Entity*> mByBlock;
		size_t mNextMapObject = 0;
		int mLevelEnemies = 0;
		int mLevelScore = 0;
		std::vector<Entity*> mPlayers;

		std::map<std::string, int> mScripts;			// path -> handle (-1: failed)
		std::map<std::string, std::unique_ptr<Model>> mModels;
		std::vector<std::string> mWarnings;

		// The engine variables' cells
		uint32 mPlayerCells = 0;						// player 1's helicopter block, player 2's
		uint32 mPlayerRecords = 0;						// the p_* variables, 2 × 0x164 bytes as the original
		uint32 mLevelCells = 0;							// l_night, l_water, l_waterlevel
		uint32 mClockCell = 0;							// time
		uint32 mCamera = 0;								// the camera record (0x20df0a8): 24 cells
		uint32 mCameraCell = 0;							// `camera`: the record's address
		uint32 mGlobals = 0;							// cameramode, g_map_pos, g_damage_factor, g_health_factor
	};

	// The built-ins that act on the world's entities (create, remove, attach, callbacks, move, rotate, damage, the terrain);
	// every other built-in the engine knows is a stub until its step (done at once, returning 0; listed once in the
	// world's warnings)
	void defineEntityBuiltins(World& world);

}
