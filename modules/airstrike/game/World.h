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
*	The players' records (the p_* variables, items, the movement input) live in the machine's memory too.
*	Touch and the in-view tests are decided on the window's pixels through the original's view (View.h), as the frame
*	before left it (the original draws after the entities run).
*	Particle systems: an `attach` naming one makes a holder (a part without a script) that places it each frame;
*	they run after the entities (Particles.h), after the skid marks of `skid_mark` lines (SkidMarks.h).
*	Sounds go to the Sound given (setSound; none: silent). Not yet: the renderer's fields, multiplayer's push.
*/

#pragma once

#include "airstrike/EngineVersion.h"
#include "airstrike/Vector.h"
#include "airstrike/formats/LevelList.h"
#include "airstrike/formats/LevelMap.h"
#include "airstrike/formats/ModelFile.h"
#include "airstrike/formats/ObjectDefinitions.h"
#include "airstrike/formats/TgaImage.h"
#include "airstrike/formats/WeaponDefinitions.h"
#include "airstrike/game/Particles.h"
#include "airstrike/game/Path.h"
#include "airstrike/game/SkidMarks.h"
#include "airstrike/game/View.h"
#include "airstrike/script/ScriptMachine.h"
#include "airstrike/world/Marks.h"
#include "airstrike/world/ShadowMap.h"
#include "airstrike/world/Terrain.h"

#include <algorithm>
#include <array>
#include <list>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>


namespace hanatoka::airstrike
{

	class FileSystem;
	class Sound;

	inline constexpr size_t ENTITY_POOL_SIZE = 1024;
	inline constexpr uint32 ENTITY_BLOCK_CELLS = 92;		// the original's +0x84 … +0x1f4

	// Script field numbers: index(e, n) (docs/game/entities.md)
	namespace Field
	{
		inline constexpr uint32 SELF = 0, AGE = 1, SIDE = 2, FLAGS = 3, DEAD = 4, POSITION = 5, OFFSET = 8, OLD_POSITION = 11,
			ANGLES = 14, VELOCITY = 17, ANGULAR_VELOCITY = 20, SPEED = 23, TURN_SPEED = 24, BANK = 25, COLOR = 28,
			SCALE = 32, FRAME = 33, HEALTH = 34, DAMAGE = 35, SCORE = 36, WAYPOINT_DELAY = 37, TYPE = 38, RENDER_FLAGS = 39,
			SORT = 40, WORLD_POSITION = 41, AXES = 44, DEFINITION_SCALE = 53,
			SPRITE_MIN = 63, SPRITE_MAX = 68, FRAME_COLUMNS = 73, FRAME_ROWS = 74;		// (+0x180 on: not script fields)
	}

	// The entity's flags (+0x20)
	namespace EntityFlags
	{
		inline constexpr uint32 REMOVED = 0x1, THOUGHT = 0x2, ACTIVE = 0x4, IN_VIEW = 0x8, INVULNERABLE = 0x10,
			OWN_CLIP = 0x20, TARGETED = 0x100;
	}

	// The player record's fields (0x164 bytes; docs/game/entities.md)
	namespace PlayerRecord
	{
		// (Hanatoka's record: the sequels' layout, but the upgrades moved to its end, +0x164, with AirStrike 3D's 20 slots:
		// the sequels' are 9 at +0x11c, AirStrike 3D's 20 at +0x115 of its packed 0x171 bytes)
		inline constexpr uint32 BYTES = 0x1b4;
		inline constexpr uint32 ACTION = 0x8c, MAX_HEALTH = 0x90, SCORES = 0x94, SAVED_LIVES = 0x98, LIVES = 0x9c,
			STARS = 0xa0, COUNTER1 = 0xa4, COUNTER2 = 0xa8, COUNTER3 = 0xac, SPEED_FACTOR = 0xb0, WEAPON = 0xb4,
			FREEZE_HEALTH = 0xb8, ACTIONS_DISABLED = 0xbc, POWER_UPS = 0xc0, POWER_UP = 0x100, MISSILES = 0x104,
			MISSILE = 0x118, SAVED_SCORE = 0x140, SAVED_RATING = 0x144, KILLS = 0x148, ACCELERATION = 0x14c,
			END_LIVES = 0x158, END_SCORE = 0x15c, END_RATING = 0x160,		// EndLevel's; the next G_NewGame continues from them
			UPGRADES = 0x164;
		inline constexpr int POWER_UP_KINDS = 16, MISSILE_KINDS = 5, UPGRADE_KINDS = 9, UPGRADE_SLOTS = 20;
	}

	// p_action's bits, one per key binding (0x410bf0; set while the key is held): the attacks and the direction keys
	// (read by the scripts), and the switches, one-shot requests G_PlayerInput takes (scripts set them too)
	namespace PlayerAction
	{
		inline constexpr uint32 FIRE = 0x1, MISSILE = 0x2, POWER_UP = 0x4, AHEAD = 0x10, BACK = 0x20, LEFT = 0x40,
			RIGHT = 0x80, NEXT_MISSILE = 0x100, NEXT_POWER_UP = 0x200, NEXT_WEAPON = 0x400;
	}

	enum class EntityState : int32 { Active = 0, Waiting = 1, Leaving = 2 };

	// A registered shadow (R_RegisterShadow 0x41a0f0): one per model, skin and angle in a level (the first mode asked
	// for wins); its map is the renderer's (renderShadowMap)
	struct Shadow
	{
		const Model* mModel = nullptr;
		std::string mSkin;							// the definition's skin, else the model's own texture
		int mAngle = 0;
		ShadowShape mShape;
	};

	// A dynamic light this frame (0x2197820, 0x34 bytes; 32 at most): an entity's `light` / `light_dir`, added by its think
	struct DynamicLight
	{
		bool mSpot = false;							// +0x01: `light_dir`
		Vector3 mPosition = {};
		std::array<float, 3> mColor = {};
		float mRadius = 0.0f;
		Vector3 mDirection = {};					// a spot's: its direction through the entity's axes
		float mCosOuter = 0.0f;						// +0x2c: cos(angle × 0.5°)
		float mCosInner = 0.0f;						// +0x30: cos(angle × 0.4°)
	};

	// A lightning beam this frame (`Lightning`'s draw record: render flag 0x1000, sort 3; drawn by 0x433260)
	struct Beam
	{
		Vector3 mFrom = {};							// the caster's position
		Vector3 mTo = {};							// the target's
	};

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
		Path* mPath = nullptr;						// +0x50: the map object's (shared with it)
		float mPathDistance = 0.0f;					// +0x54
		float mWaypoint = 0.0f;						// +0x58: the segment last reached
		int mPlayer = 0;
		bool mHasThread = false;
		ScriptThread mThread;
		uint32 mTouch = 0;
		Vector3 mBoundingBoxScale = {};
		float mMaxHealth = 0.0f;
		float mSinceHit = 0.0f;						// +0x74
		float mEffectTimer = 0.0f;					// +0x78 (the sequels)
		uint32 mLoopSound = 0;						// +0x7c: StartLoopingSound's voice (not stopped when it's freed)
		const Model* mModel = nullptr;
		float mRadius = 0.0f;
		Vector3 mScreenMin = {};					// +0x1cc: a box's window rectangle; a point: this frame's point
		Vector3 mScreenMax = {};					// +0x1d8: … or the last frame's point
		std::vector<std::unique_ptr<Entity>> mChildren;		// the definition's attach parts
		const Shadow* mShadow = nullptr;			// +0x1b8
		std::vector<MarkVertex> mShadowMark;		// +0x1bc: a projected shadow's mark, where a map object spawned
		std::vector<MarkVertex> mMark;				// a TYPE_MARK's mark (the model slot), where it spawned
		ParticleSystem* mEmitter = nullptr;			// +0x1c4: a particle system's holder (World's list)
		std::vector<SkidMark*> mSkidMarks;			// +0x1e4 / +0x1e8: from `skid_mark` (null where the pool ran out)
	};

	class World
	{
	public:
		World(FileSystem& files, const ObjectTable& objects, EngineVersion version);
		~World();

		// G_StartLevel's game part: the pools, the players' helicopters (`playerHelicopters`, by name; empty: none), one
		// spawn and think. The map and terrain are kept by reference (TerraMorph changes the terrain's heights)
		void startLevel(const LevelDef& level, const LevelMap& map, Terrain& terrain,
			const std::vector<std::string>& playerHelicopters = {});

		// G_NewGame (0x410dc0) at a start level (the level list's index): both players' lives 2, score and rating 0, unless
		// the level ended last (EndLevel) leads to this one (then they carry on); the starting upgrades and p_weapon the
		// last one owned. The upgrades are game data: AirStrike 3D II's table (0x48b3a8) by the start level; Gulf
		// Thunder's and AirStrike 3D's differ
		void newGame(int startLevel, const std::array<int32, PlayerRecord::UPGRADE_KINDS>& upgrades);
		// The weapons `Shoot` fires (G_LoadWeapons); kept by reference. None: Shoot finds none
		void setWeapons(const WeaponTable& weapons)			{ mWeapons = &weapons; }
		// The particle systems an `attach` may name (G_LoadParticles); kept by reference. None: such attaches make nothing
		void setParticles(const ParticleTable& particles)	{ mParticles = &particles; }
		// The sound the built-ins play on (kept by reference); none: silent
		void setSound(Sound* sound)							{ mSound = sound; }
		Sound* sound() const								{ return mSound; }
		const ParticleTable* particles() const				{ return mParticles; }
		const std::list<ParticleSystem>& particleSystems() const	{ return mParticleSystems; }	// oldest first, as drawn
		// The skid marks as this frame's update left them before extending them (the original's draw list), at most 64
		const std::vector<SkidMark>& skidMarksToDraw() const	{ return mSkidMarksToDraw; }
		const std::vector<DynamicLight>& lights() const		{ return mLights; }		// this frame's, as the thinks added them
		const std::vector<Beam>& beams() const				{ return mBeams; }		// this frame's, as `Lightning` added them
		// 0 … 4 (the original's default 2): the factors G_RestartLevel sets at each level start (the table at 0x49dee8)
		void setDifficulty(int difficulty)					{ mDifficulty = difficulty; }
		// A player's p_action bits as the input holds them (the original's key handler sets and clears them)
		void setPlayerAction(int player, uint32 bits);
		// The key handler (0x415f70 …): a binding's bit set when its key goes down, cleared when it goes up; neither while
		// the player's actions are disabled
		void keyAction(int player, uint32 bit, bool down);
		// The pause menu's Resume (0x42a909): every player's p_action cleared
		void clearActions();
		// Choose Helicopter's preview (0x428f10, 0x4079c0): an entity of the type outside the world's list (no script, no
		// thought, not drawn with the level; the original spawns it script-less at the origin, out of view), placed by hand
		// (its attachments with it) and freed with freePreview. Invalid after startLevel
		Entity* createPreview(int type);
		void placePreview(Entity& e, const Vector3& position, const Vector3& angles);
		void freePreview(Entity& e)							{ free(e); }
		// Mission Complete's Next (0x414540): each player's score, rating and lives carried into the saved ones, the
		// start level the next
		void carryOver(int nextStartLevel);
		// A player record's field (a float, or an int), the level's score and the map's stars, the difficulty's rank
		// factor (the fourth, 0x49dee4): Mission Complete's numbers
		float playerFloat(int player, uint32 field);
		int32 playerInt(int player, uint32 field);
		int levelScore() const								{ return mLevelScore; }
		int mapStars() const;
		float rankFactor() const;
		// The mouse (G_PlayerInput, with MouseControl on): the cursor's offset from the window's centre since the last
		// frame (x right, y up), player 1's movement when no direction key is held. (AirStrike 3D's: the cursor, in the
		// image's pixels from the top left, steers instead: playerInput)
		void setCursorOffset(float x, float y)				{ mCursorOffset = { x, y }; }
		void setCursor(float x, float y)					{ mCursor = { x, y }; }
		// (Hanatoka's Mouse Movement, an enhancement) the cursor steers as AirStrike 3D's (its default), else the mouse's
		// motion as the sequels' (theirs)
		void setCursorSteering(bool on)						{ mCursorSteering = on; }
		bool cursorSteering() const							{ return mCursorSteering; }
		// A gamepad's movement (Hanatoka's): x right, y ahead, length up to 1 (the stick's depth), a player's movement when
		// no direction key is held (before the mouse); kept until set again
		void setPadMove(int player, float x, float y)		{ mPadMove[size_t(player & 1)] = { x, y }; }
		// The camera mode (0x49db68: 0 Low Pitch, 1 Default, 2 High Pitch, 3 Top-Down; F9 and Options' Camera) and the
		// mouse steering (MouseControl)
		void setCameraMode(int mode)						{ mCameraMode = std::clamp(mode, 0, 3); }
		int cameraMode() const								{ return mCameraMode; }
		void setMousePlayer(int player)						{ mMousePlayer = player; }	// (Hanatoka's: −1 none, else whose device it is)
		EngineVersion version() const						{ return mVersion; }
		// The weapons' upgrade slots used: the sequels' 9, AirStrike 3D's 20 (its G_GetUpgrade 0x41c3d0 takes 0 … 19)
		int upgradeKinds() const							{ return (mVersion == EngineVersion::AirStrike3D) ? PlayerRecord::UPGRADE_SLOTS : PlayerRecord::UPGRADE_KINDS; }
		// (Hanatoka's Analog Movement, AirStrike 3D's: a gamepad's movement at any angle, its speed by the stick's depth)
		void setAnalogMovement(bool on)						{ mAnalogMovement = on; }
		// AirStrike 3D's mouse control's cursor in the 800 × 600 space (x right, y down); false without a mouse player, the
		// cursor not steering or before its first input
		bool cursor2D(float& x, float& y) const
		{
			const Rect2D area = layer2DRect(mScreenWidth, mScreenHeight);
			x = (mCursor[0] - float(area.mX)) * 800.0f / float(area.mWidth);
			y = (mCursor[1] - float(area.mY)) * 600.0f / float(area.mHeight);
			return mCursorSteering && mMousePlayer >= 0 && mCursor[0] >= 0.0f;
		}
		bool gameOver() const								{ return mGameOver; }
		void endGame()										{ mGameOver = true; }	// GameOver (0x410e70): the game-over menu
		// EndLevel (0x40e730): the world stops; the sequels keep each player's lives, score and rating for the next level
		void endLevel();
		bool levelEnded() const								{ return mLevelEnded; }
		// ShowTutorialHint (0x4218b0 / 0x42dd20; the "?" pickups' scripts): its text ('^' between lines) for the game's
		// "Tutorial Tip" dialog, the game paused meanwhile; taken once
		void showHint(std::string_view text)				{ mHint = text; }
		std::string takeHint()								{ return std::exchange(mHint, {}); }
		int nextLevel() const								{ return mNextLevel; }	// after EndLevel the start level + 1, else -1
		void cameraQuake(float amplitude);					// CameraQuake (0x420e20): a shake for 3 seconds
		// The window's client area the view projects to (the original's display mode; 4:3 keeps its collisions)
		void setScreenSize(int32 width, int32 height)		{ mScreenWidth = width; mScreenHeight = height; }
		const View& view() const							{ return mView; }

		// G_Frame's part: the camera's scroll, map objects spawned, the players' input, every entity's think
		void runFrame(float seconds);
		void holdFrame();									// a paused frame: the camera and the view only

		float clock()										{ return mMachine.memory().getFloat(mClockCell); }	// `time` (0x49f924)
		float levelTime() const								{ return mLevelTime; }		// 0x49f90c: since the level started
		ScriptMachine& machine()							{ return mMachine; }
		const std::list<Entity*>& entities() const			{ return mEntities; }	// newest first, as the original
		Entity* findEntity(uint32 block) const;				// by its script block (what scripts hold); null if none
		Entity& scriptEntity(uint32 block) const;			// for the built-ins: a ScriptFault if none (the original crashes)
		float mapPosition();
		float cameraOffset() const;							// the camera mode's y offset (GetMapPosOfs)
		Entity* playerEntity(int player) const;				// the player's helicopter; null if none
		const std::vector<std::string>& warnings() const	{ return mWarnings; }
		void warnOnce(std::string text);

		// The record's fields in the machine's memory
		float get(const Entity& e, uint32 field)			{ return mMachine.memory().getFloat(e.mBlock + field * 4); }
		void set(const Entity& e, uint32 field, float value)	{ mMachine.memory().setFloat(e.mBlock + field * 4, value); }
		Vector3 getVector(const Entity& e, uint32 field)	{ return { get(e, field), get(e, field + 1), get(e, field + 2) }; }
		void setVector(const Entity& e, uint32 field, const Vector3& v)	{ for (uint32 i = 0; i < 3; ++i) set(e, field + i, v[i]); }

		// The engine's entity functions (the built-ins call them)
		// G_InitObject (a pool entity; with its shadow when asked); null if none
		Entity* initObject(int type, const Vector3& position, bool withShadow = false);
		// G_SpawnEntity: ground / water height; a mark's mark
		Entity* spawnEntity(int type, const Vector3& position, bool withShadow = false);
		// The `create` built-in's shadow (0x41f8f0): a model's shadow registered again at its yaw (truncated, read as
		// 30° steps by the shadow maps: the original's slip, kept); a projected one's mark where it is
		void turnShadow(Entity& e);
		const std::vector<std::unique_ptr<Shadow>>& shadows() const	{ return mShadows; }	// the level's registered so far
		const Terrain* terrain() const								{ return mTerrain; }
		const LevelDef* level() const								{ return mLevel; }
		void activate(Entity& e);									// G_ActivateEntity: the spawn handler, down the tree
		void remove(Entity& e);										// G_RemoveEntity
		void setActive(Entity& e, bool active);						// activate / deactivate built-ins
		void damage(Entity& e, float amount, int player);			// G_Damage
		// Lightning (0x421310): a beam to, and damage × the frame's time to, each enemy in view within the radius in x, y
		void lightning(Entity& self, float radius);
		// PlaceLight (0x420db0, R_AddLight 0x4305f0): a point light this frame; none past 32
		void placeLight(const Vector3& position, const std::array<float, 3>& color, float radius);
		// TerraMorph (the sequels' 0x421a90, 0x41a670): an 8-bit morph map (`<name>` with `.tga`) centred on the position,
		// each pixel's (value − 128) × (hmax − hmin) / 255 added to the terrain vertex under it (with water: only those not
		// below the water height)
		void terraMorph(const Vector3& position, std::string_view name);
		// TraceLine (0x420fd0): the screen segment between two points against the screen rectangles: TOUCH_PLAYER the
		// living helicopters', then TOUCH_ENEMIES / TOUCH_CIVILIAN the in-view living entities of side 2 / 5 (newest
		// first); the first hit's script block, else 0
		uint32 traceLine(const Vector3& from, const Vector3& to, uint32 flags);
		// TraceLineDamage (0x421180): as TraceLine by the caller's touch bits, damage to every model hit (no player credited)
		void traceLineDamage(const Entity& self, const Vector3& from, const Vector3& to, float amount);
		// G_ScorePopup (0x414350): the player's score (at most 10^9) and the score's digits as `score_num` entities
		void scorePopup(const Vector3& position, int32 score, int player);
		void runEvent(Entity& e, ScriptEvent event);				// SL_RunEntity
		int findScript(const std::string& path);					// SL_Load: loaded once; -1 if it can't be
		const Model* findModel(const std::string& path);			// loaded once; null if it can't be
		const WeaponDef* findWeapon(std::string_view name);			// G_FindWeapon (0x415630); null and a warning if none
		Vector3 tagPosition(const Entity& e, std::string_view tag);	// G_TagPosition (0x40b580): a model tag in the world
		int findObject(std::string_view name) const					{ return mObjects.find(name); }
		const ObjectTable& objects() const							{ return mObjects; }
		float terrainHeightAt(float x, float y) const;
		float waterHeight() const;
		float damageFactor()										{ return mMachine.memory().getFloat(mGlobals + 8); }
		int levelEnemies() const									{ return mLevelEnemies; }
		void countEnemy()											{ ++mLevelEnemies; }
		void think(Entity& e, bool run);							// G_RunEntity

		// The players: their records, G_SpawnPlayer (0x413b20), the items (0x413680 … 0x413870)
		uint32 playerRecord(int player) const						{ return mPlayerRecords + uint32(player) * PlayerRecord::BYTES; }
		bool multiplayer() const									{ return mPlayers.size() > 1; }
		void spawnPlayer(int player);
		void nextPowerUp(int player);
		void nextMissile(int player);
		void nextWeapon(int player);
		bool usePowerUp(int player);								// one of the current kind; false if none
		bool useMissile(int player);

	private:
		void defineVariables();
		void fill(Entity& e, int type, const std::string& tag, const Vector3& position, bool withShadow);	// G_InitObject's body
		const Shadow* registerShadow(ShadowMode mode, const Model* model, const std::string& skin, int angle);
		void buildShadowMark(Entity& e);					// 0x432120: the shadow's box on the terrain at the position
		std::unique_ptr<Entity> createPart(int type, const std::string& tag);			// an `attach` part
		std::unique_ptr<Entity> createEmitter(int particles, const Vector3& position, bool relative);	// a holder
		void stopEmitter(Entity& e);						// the holder removed or freed: emission stops
		void runParticleSystems(float seconds);
		void runSkidMarks(float seconds);					// 0x414850
		void particleDamage(uint32 touch, const Vector3& position, float amount);	// 0x40bbc0
		Entity* allocate();
		void free(Entity& e);
		void spawnMapObjects();
		void playerInput(float seconds);
		void runEntities();
		void updateCamera(float seconds);					// G_UpdateCamera (0x414e90)
		void playCamera(float seconds);						// ... in play: the scroll, the mode, x after the helicopter
		void intermissionCamera();							// ... at an intermission: the level record's six values
		void updateViewRecord();							// G_UpdateCamera's end: the camera to its view record
		void setupView();									// R_SetupScene's part: the view record to the view
		void clip(Entity& e);								// G_ClipEntity
		bool inViewBounds(const Entity& e);			// R_InViewBounds
		void touchEntities(Entity& e);						// G_TouchEntities
		void touch(Entity& e, const Entity& other);
		void attachToParent(Entity& e);
		void physics(Entity& e);
		bool inActivationZone(const Entity& e);
		void setState(Entity& e, EntityState state);

	private:
		FileSystem& mFiles;
		const ObjectTable& mObjects;
		int mScoreNumber = -1;							// the `score_num` type (G_Init); -1: none
		int mWavegunHit = -1;							// the `wavegun_hit` type (G_Init, 0x2106334): Lightning's hit
		const WeaponTable* mWeapons = nullptr;
		const ParticleTable* mParticles = nullptr;
		Sound* mSound = nullptr;
		std::list<ParticleSystem> mParticleSystems;		// at most MAX_PARTICLE_SYSTEMS
		std::list<SkidMark> mSkidMarks;					// newest first; at most MAX_SKID_MARKS
		std::vector<SkidMark> mSkidMarksToDraw;
		std::vector<DynamicLight> mLights;
		std::vector<Beam> mBeams;
		EngineVersion mVersion;
		ScriptMachine mMachine;

		const LevelDef* mLevel = nullptr;
		const LevelMap* mMap = nullptr;
		Terrain* mTerrain = nullptr;
		// TerraMorph's maps (0x2103cd8), loaded once; null: none or not 8-bit. (The original keeps 64 at most: the data has 5)
		std::unordered_map<std::string, std::unique_ptr<TgaImage>> mMorphMaps;

		std::vector<std::unique_ptr<Entity>> mPool;
		std::vector<Entity*> mFree;
		std::list<Entity*> mEntities;
		std::unordered_map<uint32, Entity*> mByBlock;
		size_t mNextMapObject = 0;
		int mLevelEnemies = 0;
		int mLevelScore = 0;
		std::vector<Path> mPaths;						// per map object (G_InitPath at the level start)
		std::vector<std::unique_ptr<Shadow>> mShadows;	// the level's (freed at each level start)
		std::vector<const Shadow*> mMapShadows;			// per map object, registered at the level start
		std::vector<Entity*> mPlayers;
		std::vector<std::string> mHelicopters;			// per player: the helicopter's object name
		int mDifficulty = 2;
		int mCameraMode = 1;
		int mMousePlayer = 0;
		float mScoreFactor = 1.0f;						// g_score_factor (0x49dee0)
		bool mGameOver = false;
		bool mLevelEnded = false;
		std::string mHint;
		int mStartLevel = 0;							// 0x2219140
		int mNextLevel = -1;							// 0x49ddf4
		float mQuakeTime = 0.0f;						// CameraQuake: its timer (0x2219148), amplitude, clock (camera + 0x60)
		float mQuakeAmplitude = 0.0f;
		float mQuakeClock = 0.0f;
		float mLevelTime = 0.0f;
		int32 mScreenWidth = 640;
		int32 mScreenHeight = 480;
		std::array<float, 2> mCursorOffset = {};
		std::array<float, 2> mCursor = {};			// (AirStrike 3D's mouse control: the cursor, window pixels from the top left)
		bool mCursorSteering = false;
		bool mAnalogMovement = false;
		std::array<std::array<float, 2>, 2> mPadMove = {};
		View mView;
		ViewBounds mViewBounds;

		std::map<std::string, int> mScripts;			// path -> handle (-1: failed)
		std::map<std::string, std::unique_ptr<Model>> mModels;
		std::vector<std::string> mWarnings;

		// The engine variables' cells
		uint32 mPlayerCells = 0;						// player 1's helicopter block, player 2's
		uint32 mPlayerRecords = 0;						// 2 × PlayerRecord::BYTES as the original (cell 0 unused)
		uint32 mLevelCells = 0;							// l_night, l_water, l_waterlevel
		uint32 mClockCell = 0;							// time
		uint32 mCamera = 0;								// the camera record (0x20df0a8): 24 cells
		uint32 mCameraCell = 0;							// `camera`: the record's address
		uint32 mGlobals = 0;							// cameramode, g_map_pos, g_damage_factor, g_health_factor
	};

	// The built-ins that act on the players (their items, input, health, respawn)
	void definePlayerBuiltins(World& world);

	// The built-ins that act on the world's entities (create, remove, attach, callbacks, move, rotate, paths, targets,
	// damage, traces, the terrain, lights); a built-in left undefined (none now) is a stub (done at once, returning 0;
	// listed once in the world's warnings). Defined last
	void defineEntityBuiltins(World& world);

}
