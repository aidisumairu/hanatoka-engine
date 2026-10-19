#include "airstrike/game/World.h"

#include "airstrike/formats/FileSystem.h"
#include "airstrike/script/ScriptBuiltins.h"
#include "airstrike/script/ScriptFile.h"

#include <algorithm>
#include <cmath>
#include <format>


namespace hanatoka::airstrike
{

	namespace
	{
		// The camera (G_UpdateCamera 0x414e90, its reset 0x415290; camera mode 1 of the table at 0x49db28)
		constexpr float MAP_START = 32.0f;
		constexpr float SCROLL_SPEED = 42.0f;			// units per second at speed factor 1
		constexpr float VIEW_NEAR_OFFSET = 64.0f;		// viewNear = g_map_pos - 64
		constexpr float VIEW_FAR_OFFSET = 1000.0f;		// viewFar = g_map_pos + 1000
		constexpr float CAMERA_X = 640.0f;
		constexpr float CAMERA_FOLLOW = 48.0f;			// the helicopter's distance before the camera follows
		constexpr float CAMERA_X_MIN = 578.0f;
		constexpr float CAMERA_X_MAX = 702.0f;
		constexpr std::array<float, 4> CAMERA_MODE = { 60.0f, -45.0f, 270.0f, 0.0f };	// fov, pitch, height, y offset

		// The camera record's cells (0x20df0a8): position, angles, x speed, scroll speed, speed factor, fov, the view edges
		constexpr uint32 CAMERA_CELLS = 24;
		constexpr uint32 CAMERA_X_CELL = 0, CAMERA_Y_CELL = 1, CAMERA_Z_CELL = 2, CAMERA_PITCH_CELL = 3, CAMERA_X_SPEED_CELL = 6,
			CAMERA_SCROLL_CELL = 7, CAMERA_FACTOR_CELL = 9, CAMERA_FOV_CELL = 14, CAMERA_NEAR_CELL = 21, CAMERA_FAR_CELL = 22;

		// The activation zone (G_InActivationZone 0x40c000)
		constexpr float MAP_WIDTH = 1280.0f;
		constexpr float ZONE_NEAR = 80.0f;
		constexpr float ZONE_FAR = 200.0f;

		constexpr uint32 PLAYER_RECORD_BYTES = 0x164;
		constexpr uint32 PLAYER_FREEZE_HEALTH = 0xb8;	// a count (PlayerFreezeHealth)
		constexpr uint32 PLAYER_KILLS = 0x148;

		constexpr float EFFECT_TIMER_MAX = 5.0f;
	}

	World::World(FileSystem& files, const ObjectTable& objects, EngineVersion version)
		: mFiles(files), mObjects(objects), mVersion(version)
	{
		mPool.resize(ENTITY_POOL_SIZE);
		for (std::unique_ptr<Entity>& e : mPool)
		{
			e = std::make_unique<Entity>();
			e->mBlock = mMachine.memory().allocate(ENTITY_BLOCK_CELLS);
		}
		defineVariables();
		defineMathBuiltins(mMachine);
		defineEntityBuiltins(*this);
	}

	World::~World() = default;

	void World::defineVariables()
	{
		ScriptMemory& memory = mMachine.memory();
		mPlayerCells = memory.allocate(2);
		mMachine.defineVariable("player", mPlayerCells, mPlayerCells + 4);
		mMachine.defineVariable("player1", mPlayerCells, mPlayerCells);
		mMachine.defineVariable("player2", mPlayerCells + 4, mPlayerCells);

		mPlayerRecords = memory.allocate(2 * PLAYER_RECORD_BYTES / 4);
		static constexpr std::pair<const char*, uint32> PLAYER_VARIABLES[] = { { "p_action", 0x8c }, { "p_maxHealth", 0x90 },
			{ "p_scores", 0x94 }, { "p_lives", 0x9c }, { "p_stars", 0xa0 }, { "p_counter1", 0xa4 }, { "p_counter2", 0xa8 },
			{ "p_counter3", 0xac }, { "p_speedfactor", 0xb0 }, { "p_weapon", 0xb4 } };
		for (const auto& [name, offset] : PLAYER_VARIABLES)
			mMachine.defineVariable(name, mPlayerRecords + offset, mPlayerRecords + PLAYER_RECORD_BYTES + offset);

		mLevelCells = memory.allocate(3);
		mMachine.defineVariable("l_night", mLevelCells);
		mMachine.defineVariable("l_water", mLevelCells + 4);
		mMachine.defineVariable("l_waterlevel", mLevelCells + 8);
		mClockCell = memory.allocate(1);
		mMachine.defineVariable("time", mClockCell);
		mCamera = memory.allocate(CAMERA_CELLS);
		mCameraCell = memory.allocate(1);
		memory.at(mCameraCell) = mCamera;
		mMachine.defineVariable("camera", mCameraCell);
		mGlobals = memory.allocate(4);
		mMachine.defineVariable("cameramode", mGlobals);
		mMachine.defineVariable("g_map_pos", mGlobals + 4);
		mMachine.defineVariable("g_damage_factor", mGlobals + 8);
		mMachine.defineVariable("g_health_factor", mGlobals + 12);
		memory.setFloat(mGlobals, 1.0f);
		memory.setFloat(mGlobals + 8, 1.0f);
		memory.setFloat(mGlobals + 12, 1.0f);
	}

	float World::mapPosition()
	{
		return mMachine.memory().getFloat(mGlobals + 4);
	}

	Entity* World::findEntity(uint32 block) const
	{
		const auto found = mByBlock.find(block);
		return (found != mByBlock.end()) ? found->second : nullptr;
	}

	Entity* World::playerEntity(int player) const
	{
		return (player >= 0 && size_t(player) < mPlayers.size()) ? mPlayers[size_t(player)] : nullptr;
	}

	void World::warnOnce(std::string text)
	{
		if (std::find(mWarnings.begin(), mWarnings.end(), text) == mWarnings.end())
			mWarnings.push_back(std::move(text));
	}

	int World::findScript(const std::string& path)
	{
		const std::string key = normalizeApkPath(path);
		if (const auto found = mScripts.find(key); found != mScripts.end())
			return found->second;
		ScriptFile file;
		std::string error;
		int handle = -1;
		if (loadScript(mFiles, path, file, error))
			handle = mMachine.loadScript(std::move(file), key);
		else
			warnOnce(error);
		mScripts[key] = handle;
		return handle;
	}

	const Model* World::findModel(const std::string& path)
	{
		const std::string key = normalizeApkPath(path);
		if (const auto found = mModels.find(key); found != mModels.end())
			return found->second.get();
		auto model = std::make_unique<Model>();
		std::string error;
		if (!loadModel(mFiles, path, *model, error))
		{
			warnOnce(error);
			model.reset();
		}
		return (mModels[key] = std::move(model)).get();
	}

	float World::terrainHeightAt(float x, float y) const
	{
		return (nullptr != mTerrain) ? terrainHeight(*mTerrain, x, y) : 0.0f;
	}

	float World::waterHeight() const
	{
		return (nullptr != mLevel) ? mLevel->mWaterHeight : 0.0f;
	}

	Entity* World::allocate()
	{
		if (mFree.empty())
			return nullptr;							// the pool is full: the spawn fails, as the original's
		Entity* e = mFree.back();
		mFree.pop_back();
		const uint32 block = e->mBlock;
		*e = Entity();
		e->mBlock = block;
		mEntities.push_front(e);					// newest first
		return e;
	}

	std::unique_ptr<Entity> World::createPart(int type, const std::string& tag)
	{
		auto part = std::make_unique<Entity>();
		part->mPooled = false;
		part->mBlock = mMachine.memory().allocate(ENTITY_BLOCK_CELLS);
		fill(*part, type, tag, { 0.0f, 0.0f, 0.0f });		// parts are made at the origin (0x221914c)
		return part;
	}

	void World::free(Entity& e)
	{
		if (e.mHasThread)
			mMachine.freeThread(e.mThread);
		e.mHasThread = false;
		for (std::unique_ptr<Entity>& child : e.mChildren)
			free(*child);
		e.mChildren.clear();
		mByBlock.erase(e.mBlock);
		if (e.mPooled)
			mFree.push_back(&e);
		else
			mMachine.memory().release(e.mBlock, ENTITY_BLOCK_CELLS);
	}

	Entity* World::initObject(int type, const Vector3& position)
	{
		if (type <= 0 || size_t(type) > mObjects.size())
			return nullptr;
		Entity* e = allocate();
		if (nullptr != e)
			fill(*e, type, {}, position);
		return e;
	}

	void World::fill(Entity& e, int type, const std::string& tag, const Vector3& position)
	{
		const ObjectDef& def = mObjects.get(type);
		ScriptMemory& memory = mMachine.memory();
		for (uint32 i = 0; i < ENTITY_BLOCK_CELLS; ++i)
			memory.at(e.mBlock + i * 4) = 0;
		e.mFlags |= EntityFlags::ACTIVE;
		e.mTag = tag;
		e.mName = def.mName;
		e.mType = type;
		if (!def.mScript.empty())
		{
			const int script = findScript(def.mScript);
			if (script >= 0)
			{
				e.mThread = mMachine.createThread(script);
				e.mHasThread = true;
			}
		}
		e.mTouch = def.mTouch;
		memory.at(e.mBlock + Field::SELF * 4) = e.mBlock;
		set(e, Field::SIDE, float(int32(def.mSide)));
		set(e, Field::FLAGS, float(int32(def.mFlags)));
		e.mMaxHealth = float(def.mHealth);
		set(e, Field::HEALTH, float(def.mHealth));
		set(e, Field::SPEED, def.mSpeed);
		set(e, Field::SCORE, float(def.mScore));
		set(e, Field::DAMAGE, float(def.mDamage));
		for (uint32 i = 0; i < 4; ++i)
			set(e, Field::COLOR + i, 1.0f);
		e.mBoundingBoxScale = def.mBoundingBoxScale;
		setVector(e, Field::POSITION, position);
		memory.at(e.mBlock + Field::TYPE * 4) = uint32(def.mType);
		memory.at(e.mBlock + Field::RENDER_FLAGS * 4) = def.mRenderFlags;
		memory.at(e.mBlock + Field::SORT * 4) = uint32(def.mSort);
		set(e, Field::DEFINITION_SCALE, def.mScale);
		for (uint32 i = 0; i < 9; ++i)
			set(e, Field::AXES + i, IDENTITY_AXES[i]);
		if (!def.mModel.empty())
			e.mModel = findModel(def.mModel);
		if (def.mType == ObjectType::Model)
			e.mRadius = (nullptr != e.mModel) ? e.mModel->mRadius : 0.0f;
		else		// shortcut: the box as the parser stores `min` / `max` (its 3rd number past z): flat; check R_ModelRadius's input
			e.mRadius = computeModelRadius({ def.mMin[0], def.mMin[1], 0.0f }, { def.mMax[0], def.mMax[1], 0.0f });
		mByBlock[e.mBlock] = &e;

		for (const Attachment& attachment : def.mAttachments)
		{
			if (attachment.mNightOnly && (nullptr == mLevel || !mLevel->mNight))
				continue;
			const int partType = mObjects.find(attachment.mObject);
			if (partType == 0)		// shortcut: particle systems (emitter holders) come with the particles
			{
				warnOnce(std::format("G_InitObject({}): attach '{}' not created (a particle system or unknown)", def.mName, attachment.mObject));
				continue;
			}
			std::unique_ptr<Entity> child = createPart(partType, attachment.mTag);
			child->mParent = &e;
			child->mName = attachment.mId;
			child->mRelative = attachment.mAbsolute;
			e.mChildren.push_back(std::move(child));
		}
	}

	Entity* World::spawnEntity(int type, const Vector3& position)
	{
		Entity* e = initObject(type, position);
		if (nullptr == e)
			return nullptr;
		const uint32 flags = uint32(scriptTruncate(get(*e, Field::FLAGS)));
		if (flags & ObjectFlags::ON_GROUND)
			set(*e, Field::POSITION + 2, terrainHeightAt(get(*e, Field::POSITION), get(*e, Field::POSITION + 1)));
		if (flags & ObjectFlags::ON_WATER)
			set(*e, Field::POSITION + 2, waterHeight());
		return e;
	}

	void World::runEvent(Entity& e, ScriptEvent event)
	{
		if (e.mHasThread)
			mMachine.run(e.mThread, event, e.mBlock, e.mPlayer);
	}

	void World::activate(Entity& e)
	{
		e.mSinceHit = 2.0f;
		runEvent(e, ScriptEvent::Spawn);
		for (std::unique_ptr<Entity>& child : e.mChildren)
		{
			child->mPlayer = e.mPlayer;
			activate(*child);
		}
	}

	void World::remove(Entity& e)
	{
		e.mFlags |= EntityFlags::REMOVED;
		for (std::unique_ptr<Entity>& child : e.mChildren)
			remove(*child);
		if (e.mCounted)
		{
			Entity* root = e.mParent;
			while (nullptr != root && nullptr != root->mParent)
				root = root->mParent;
			if (nullptr != root)
				--root->mAttachedCount;
			e.mCounted = false;
		}
	}

	void World::setActive(Entity& e, bool active)
	{
		e.mFlags = active ? (e.mFlags | EntityFlags::ACTIVE) : (e.mFlags & ~EntityFlags::ACTIVE);
		for (std::unique_ptr<Entity>& child : e.mChildren)
			setActive(*child, active);
	}

	void World::damage(Entity& e, float amount, int player)
	{
		if (get(e, Field::DEAD) != 0.0f || (e.mFlags & EntityFlags::INVULNERABLE))
			return;
		for (size_t p = 0; p < mPlayers.size(); ++p)
		{
			if (mPlayers[p] == &e && mMachine.memory().at(mPlayerRecords + uint32(p) * PLAYER_RECORD_BYTES + PLAYER_FREEZE_HEALTH) != 0)
				return;
		}
		e.mSinceHit = 0.0f;
		set(e, Field::HEALTH, get(e, Field::HEALTH) - amount);
		runEvent(e, ScriptEvent::Damage);
		if (get(e, Field::HEALTH) > 0.0f)
			return;
		const uint32 flags = uint32(scriptTruncate(get(e, Field::FLAGS)));
		if (get(e, Field::SIDE) == 2.0f && !(flags & ObjectFlags::NON_TARGET) && player >= 0 && player < 2)
		{
			uint32& kills = mMachine.memory().at(mPlayerRecords + uint32(player) * PLAYER_RECORD_BYTES + PLAYER_KILLS);
			if (int32(kills) < mLevelEnemies)
				++kills;
		}
		set(e, Field::DEAD, 1.0f);
		if (e.mItem != 0)
		{
			spawnEntity(e.mItem, getVector(e, Field::POSITION));
			e.mItem = 0;
		}
		// shortcut: G_ScorePopup (0x414350: the player's score and the digit entities) comes with the HUD
	}

	void World::setState(Entity& e, EntityState state)
	{
		e.mState = state;
		for (std::unique_ptr<Entity>& child : e.mChildren)
			setState(*child, state);
	}

	bool World::inActivationZone(const Entity& e)
	{
		const Vector3 position = getVector(e, Field::POSITION);
		const float r = e.mRadius;
		const float viewNear = mMachine.memory().getFloat(mCamera + CAMERA_NEAR_CELL * 4);
		const float viewFar = mMachine.memory().getFloat(mCamera + CAMERA_FAR_CELL * 4);
		return position[0] + r >= 0.0f && position[0] - r <= MAP_WIDTH
			&& viewNear + ZONE_NEAR <= position[1] - r && position[1] - r <= viewFar - ZONE_FAR
			&& position[2] + r > ((nullptr != mLevel) ? mLevel->mHeightMin : 0.0f);
	}

	void World::startLevel(const LevelDef& level, const LevelMap& map, const Terrain& terrain,
		const std::vector<std::string>& playerHelicopters)
	{
		for (Entity* e : mEntities)
			free(*e);
		mEntities.clear();
		mFree.clear();
		for (auto it = mPool.rbegin(); it != mPool.rend(); ++it)		// the first entity first, as the original's free list
			mFree.push_back(it->get());
		mByBlock.clear();
		mPlayers.clear();
		mLevel = &level;
		mMap = &map;
		mTerrain = &terrain;
		mNextMapObject = 0;
		mLevelEnemies = 0;
		mLevelScore = 0;

		ScriptMemory& memory = mMachine.memory();
		memory.setFloat(mLevelCells, level.mNight ? 1.0f : 0.0f);
		memory.setFloat(mLevelCells + 4, level.mWaterTexture.empty() ? 0.0f : 1.0f);
		memory.setFloat(mLevelCells + 8, level.mWaterHeight);
		memory.setFloat(mClockCell, 0.0f);
		for (uint32 i = 0; i < CAMERA_CELLS; ++i)
			memory.at(mCamera + i * 4) = 0;
		memory.setFloat(mGlobals + 4, MAP_START);
		memory.setFloat(mCamera + CAMERA_X_CELL * 4, CAMERA_X);
		memory.setFloat(mCamera + CAMERA_Y_CELL * 4, MAP_START + CAMERA_MODE[3]);
		memory.setFloat(mCamera + CAMERA_Z_CELL * 4, CAMERA_MODE[2]);
		memory.setFloat(mCamera + CAMERA_PITCH_CELL * 4, CAMERA_MODE[1]);
		memory.setFloat(mCamera + CAMERA_SCROLL_CELL * 4, SCROLL_SPEED);
		memory.setFloat(mCamera + CAMERA_FACTOR_CELL * 4, 1.0f);
		memory.setFloat(mCamera + CAMERA_FOV_CELL * 4, CAMERA_MODE[0]);
		memory.setFloat(mCamera + CAMERA_NEAR_CELL * 4, MAP_START - VIEW_NEAR_OFFSET);
		memory.setFloat(mCamera + CAMERA_FAR_CELL * 4, MAP_START + VIEW_FAR_OFFSET);

		// G_SpawnPlayer: player 2 first in multiplayer; at the origin, the helicopter's spawn handler places it
		for (int player = int(std::min<size_t>(playerHelicopters.size(), 2)) - 1; player >= 0; --player)
		{
			Entity* e = initObject(findObject(playerHelicopters[size_t(player)]), { 0.0f, 0.0f, 0.0f });
			if (nullptr == e)
			{
				warnOnce(std::format("The player's helicopter '{}' isn't defined", playerHelicopters[size_t(player)]));
				continue;
			}
			e->mPlayer = player;
			if (mPlayers.size() <= size_t(player))
				mPlayers.resize(size_t(player) + 1, nullptr);
			mPlayers[size_t(player)] = e;
			memory.at(mPlayerCells + uint32(player) * 4) = e->mBlock;
			activate(*e);
		}

		mMachine.setFrameTime(0.0f);
		spawnMapObjects();
		runEntities();
	}

	void World::runFrame(float seconds)
	{
		ScriptMemory& memory = mMachine.memory();
		mMachine.setFrameTime(seconds);
		memory.setFloat(mClockCell, memory.getFloat(mClockCell) + seconds);

		// G_UpdateCamera (in play): the scroll, the view edges, x after the helicopter
		const float factor = memory.getFloat(mCamera + CAMERA_FACTOR_CELL * 4);
		memory.setFloat(mCamera + CAMERA_SCROLL_CELL * 4, factor * SCROLL_SPEED);
		const float mapPos = seconds * memory.getFloat(mCamera + CAMERA_SCROLL_CELL * 4) + mapPosition();
		memory.setFloat(mGlobals + 4, mapPos);
		float cameraX = seconds * memory.getFloat(mCamera + CAMERA_X_SPEED_CELL * 4) + memory.getFloat(mCamera + CAMERA_X_CELL * 4);
		if (Entity* player = playerEntity(0))
		{
			const float delta = get(*player, Field::POSITION) - cameraX;
			if (delta > CAMERA_FOLLOW)
				cameraX += delta - CAMERA_FOLLOW;
			if (delta < -CAMERA_FOLLOW)
				cameraX += delta + CAMERA_FOLLOW;
		}
		cameraX = std::clamp(cameraX, CAMERA_X_MIN, CAMERA_X_MAX);
		memory.setFloat(mCamera + CAMERA_X_CELL * 4, cameraX);
		memory.setFloat(mCamera + CAMERA_Y_CELL * 4, mapPos + CAMERA_MODE[3]);
		memory.setFloat(mCamera + CAMERA_NEAR_CELL * 4, mapPos - VIEW_NEAR_OFFSET);
		memory.setFloat(mCamera + CAMERA_FAR_CELL * 4, mapPos + VIEW_FAR_OFFSET);

		spawnMapObjects();
		runEntities();
	}

	void World::spawnMapObjects()
	{
		if (nullptr == mMap)
			return;
		ScriptMemory& memory = mMachine.memory();
		const float viewNear = memory.getFloat(mCamera + CAMERA_NEAR_CELL * 4);
		const float viewFar = memory.getFloat(mCamera + CAMERA_FAR_CELL * 4);
		for (; mNextMapObject < mMap->mObjects.size(); ++mNextMapObject)
		{
			const MapObject& object = mMap->mObjects[mNextMapObject];
			if (!mLevel->mIntermission)
			{
				if (viewFar / MAP_CELL_SIZE < float(object.mY))
					break;
				if (float(object.mY) < viewNear / MAP_CELL_SIZE)
					continue;				// already behind the view
			}
			const Vector3 position = { float(object.mX) * MAP_CELL_SIZE + 20.0f, float(object.mY) * MAP_CELL_SIZE + 20.0f - MAP_CELL_SIZE, 0.0f };
			Entity* e = spawnEntity(object.mType, position);
			if (nullptr == e)
				continue;
			if (!object.mScript.empty())		// the map object's script replaces the definition's
			{
				if (e->mHasThread)
					mMachine.freeThread(e->mThread);
				e->mHasThread = false;
				const int script = findScript(object.mScript);
				if (script >= 0)
				{
					e->mThread = mMachine.createThread(script);
					e->mHasThread = true;
				}
			}
			e->mPlayer = 0;			// shortcut: multiplayer gives the object to a random player still in the game
			set(*e, Field::ANGLES + 2, float(object.mDirection * 30));
			// shortcut: a path (its first sample's yaw, the first point's delay) comes with the waypoint built-ins
			activate(*e);
			e->mItem = object.mItem;
			const uint32 flags = uint32(scriptTruncate(get(*e, Field::FLAGS)));
			e->mState = (flags & ObjectFlags::TEMPORARY) ? EntityState::Active : EntityState::Waiting;
			const float healthFactor = memory.getFloat(mGlobals + 12);
			e->mMaxHealth *= healthFactor;
			set(*e, Field::HEALTH, healthFactor * get(*e, Field::HEALTH));
			const float score = float(scriptTruncate(float(double(get(*e, Field::SCORE)) * 1.0 / 10.0)) * 10);	// × g_score_factor (1)
			set(*e, Field::SCORE, score);
			if (get(*e, Field::SIDE) == 2.0f && !(flags & ObjectFlags::NON_TARGET))
				++mLevelEnemies;
			mLevelScore = scriptTruncate(score + float(mLevelScore));
		}
	}

	void World::runEntities()
	{
		// Removed entities without AttachEntity children left are freed
		for (auto it = mEntities.begin(); it != mEntities.end();)
		{
			Entity* e = *it;
			e->mFlags &= ~EntityFlags::THOUGHT;
			if ((e->mFlags & EntityFlags::REMOVED) && e->mAttachedCount <= 0)
			{
				it = mEntities.erase(it);
				free(*e);
			}
			else
				++it;
		}

		// The states, then each think (a parent's first); entities made meanwhile wait for the next frame (at the front)
		for (auto it = mEntities.begin(); it != mEntities.end(); ++it)
		{
			Entity& e = **it;
			const uint32 flags = uint32(scriptTruncate(get(e, Field::FLAGS)));
			switch (e.mState)
			{
			case EntityState::Active:
				if (!(flags & ObjectFlags::TEMPORARY) && !inActivationZone(e))
					setState(e, EntityState::Leaving);
				break;
			case EntityState::Waiting:
				if (inActivationZone(e))
					setState(e, EntityState::Active);
				break;
			case EntityState::Leaving:
			{
				// shortcut: the original removes it once out of the rendered view (R_InViewBounds needs the projection);
				// here once its sphere is behind the view's near edge or off the map
				const Vector3 position = getVector(e, Field::POSITION);
				const float viewNear = mMachine.memory().getFloat(mCamera + CAMERA_NEAR_CELL * 4);
				if (position[1] + e.mRadius < viewNear || position[0] + e.mRadius < 0.0f || position[0] - e.mRadius > MAP_WIDTH)
				{
					remove(e);
					continue;
				}
				break;
			}
			}
			if (e.mFlags & EntityFlags::THOUGHT)
				continue;
			if (nullptr != e.mParent && !(e.mParent->mFlags & EntityFlags::THOUGHT))
				think(*e.mParent, true);
			think(e, true);
		}
		// shortcut: G_TouchAll (touch decided in screen space) comes with the camera's projection
	}

	void World::think(Entity& e, bool run)
	{
		if (e.mFlags & EntityFlags::REMOVED)
			return;
		e.mFlags |= EntityFlags::THOUGHT;
		const float seconds = mMachine.frameTime();
		set(e, Field::AGE, seconds + get(e, Field::AGE));
		e.mSinceHit += seconds;
		if (mVersion != EngineVersion::AirStrike3D && e.mEffectTimer < EFFECT_TIMER_MAX)
			e.mEffectTimer += seconds;
		if ((e.mFlags & EntityFlags::ACTIVE) && run && e.mState != EntityState::Waiting)
			runEvent(e, ScriptEvent::Main);
		if (e.mFlags & EntityFlags::REMOVED)
			return;
		if (nullptr != e.mParent)
		{
			e.mFlags |= e.mParent->mFlags & EntityFlags::IN_VIEW;
			attachToParent(e);
			setVector(e, Field::POSITION, getVector(e, Field::WORLD_POSITION));
		}
		physics(e);
		if (nullptr == e.mParent || (e.mFlags & EntityFlags::OWN_CLIP))		// shortcut: "in view" without the projection
			e.mFlags = inActivationZone(e) ? (e.mFlags | EntityFlags::IN_VIEW) : (e.mFlags & ~EntityFlags::IN_VIEW);
		for (std::unique_ptr<Entity>& child : e.mChildren)
		{
			if (!(child->mFlags & EntityFlags::REMOVED))
				think(*child, run && e.mState != EntityState::Waiting);
		}
	}

	void World::attachToParent(Entity& e)
	{
		Entity& parent = *e.mParent;
		Vector3 origin = {};
		Axes tagAxes = IDENTITY_AXES;
		if (mObjects.get(parent.mType).mType == ObjectType::Model)
		{
			bool found = (e.mTag == "origin");
			if (!found && nullptr != parent.mModel)
			{
				for (const ModelTag& tag : parent.mModel->mTags)
				{
					if (tag.mName == e.mTag)
					{
						origin = { tag.mOrigin[0], tag.mOrigin[1], tag.mOrigin[2] };
						tagAxes = tag.mAxes;
						found = true;
						break;
					}
				}
			}
			if (!found)			// "Tag '%s' not found in model '%s'": the entity is detached
			{
				warnOnce(std::format("Tag '{}' not found in model '{}'", e.mTag, mObjects.get(parent.mType).mModel));
				if (e.mCounted)
				{
					Entity* root = e.mParent;
					while (nullptr != root->mParent)
						root = root->mParent;
					--root->mAttachedCount;
					e.mCounted = false;
				}
				e.mParent = nullptr;
				e.mTag.clear();
				return;
			}
		}
		else
			origin = getVector(parent, Field::WORLD_POSITION);		// (as the original: the parent's world position)

		const Vector3 offset = getVector(e, Field::OFFSET);
		const Vector3 v = e.mRelative ? Vector3 { offset[0] + origin[0], offset[1] + origin[1], offset[2] + origin[2] } : origin;
		Axes parentAxes;
		for (uint32 i = 0; i < 9; ++i)
			parentAxes[i] = get(parent, Field::AXES + i);
		Vector3 world = getVector(parent, Field::WORLD_POSITION);
		for (int k = 0; k < 3; ++k)
		{
			for (int i = 0; i < 3; ++i)
				world[size_t(i)] = parentAxes[size_t(k * 3 + i)] * v[size_t(k)] + world[size_t(i)];
		}
		const Axes own = anglesToAxis(getVector(e, Field::ANGLES));
		Axes axes = own;
		if (!e.mRelative)
		{
			for (int i = 0; i < 3; ++i)
				world[size_t(i)] = offset[size_t(i)] + world[size_t(i)];
		}
		else
			axes = multiplyAxes(multiplyAxes(own, tagAxes), parentAxes);
		setVector(e, Field::WORLD_POSITION, world);
		for (uint32 i = 0; i < 9; ++i)
			set(e, Field::AXES + i, axes[i]);
	}

	void World::physics(Entity& e)
	{
		if (nullptr == e.mParent)
		{
			const uint32 flags = uint32(scriptTruncate(get(e, Field::FLAGS)));
			if (flags & ObjectFlags::ON_GROUND)
				set(e, Field::POSITION + 2, terrainHeightAt(get(e, Field::POSITION), get(e, Field::POSITION + 1)));
			if (flags & ObjectFlags::ON_WATER)		// shortcut: the waves (0x41d530) when not FL_ONWATER_FLAT
				set(e, Field::POSITION + 2, waterHeight());
			// shortcut: the terrain's and the water's normals (FL_ONGROUND_NORMAL, FL_ONWATER_NORMAL) as the angles
			const Axes axes = anglesToAxis(getVector(e, Field::ANGLES));
			for (uint32 i = 0; i < 9; ++i)
				set(e, Field::AXES + i, axes[i]);
			setVector(e, Field::WORLD_POSITION, getVector(e, Field::POSITION));
			setVector(e, Field::OLD_POSITION, getVector(e, Field::POSITION));
		}
		set(e, Field::DEFINITION_SCALE, get(e, Field::SCALE));
	}

}
