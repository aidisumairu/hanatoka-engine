#include "airstrike/game/World.h"

#include "airstrike/formats/FileSystem.h"
#include "airstrike/formats/Texture.h"
#include "airstrike/game/Sound.h"
#include "airstrike/script/ScriptBuiltins.h"
#include "airstrike/script/ScriptFile.h"

#include <algorithm>
#include <cmath>
#include <format>


namespace hanatoka::airstrike
{

	namespace
	{
		// The camera (G_UpdateCamera 0x414e90, its reset 0x415290; the modes' table at 0x49db28, the mode 0x49db68)
		constexpr float MAP_START = 32.0f;
		constexpr float SCROLL_SPEED = 42.0f;			// units per second at speed factor 1
		constexpr float VIEW_NEAR_OFFSET = 64.0f;		// viewNear = g_map_pos - 64
		constexpr float VIEW_FAR_OFFSET = 1000.0f;		// viewFar = g_map_pos + 1000
		constexpr float CAMERA_X = 640.0f;
		constexpr float CAMERA_FOLLOW = 48.0f;			// the helicopter's distance before the camera follows
		constexpr float CAMERA_X_MIN = 578.0f;
		constexpr float CAMERA_X_MAX = 702.0f;
		// Per mode (Low Pitch, Default, High Pitch, Top-Down): fov, pitch, height, y offset
		constexpr std::array<std::array<float, 4>, 4> CAMERA_MODES = { { { 60.0f, -35.0f, 270.0f, 0.0f },
			{ 60.0f, -45.0f, 270.0f, 0.0f }, { 60.0f, -50.0f, 270.0f, 0.0f }, { 70.0f, -15.0f, 370.0f, 100.0f } } };
		constexpr float KEEP_IN_VIEW_MARGIN = 10.0f;	// the helicopters' x inside the view's sides
		constexpr float QUAKE_TIME = 3.0f;

		// The camera record's cells (0x20df0a8): position, angles, x speed, scroll speed, speed factor, fov, the view edges
		constexpr uint32 CAMERA_CELLS = 24;
		constexpr uint32 CAMERA_X_CELL = 0, CAMERA_Y_CELL = 1, CAMERA_Z_CELL = 2, CAMERA_PITCH_CELL = 3, CAMERA_YAW_CELL = 4,
			CAMERA_ROLL_CELL = 5, CAMERA_X_SPEED_CELL = 6,
			CAMERA_SCROLL_CELL = 7, CAMERA_FACTOR_CELL = 9, CAMERA_FOV_CELL = 14, CAMERA_NEAR_CELL = 21, CAMERA_FAR_CELL = 22;
		// The view record (camera + 0x28): the viewport (ints), the field of view, the view's position and angles
		constexpr uint32 VIEW_VIEWPORT_CELL = 10, VIEW_POSITION_CELL = 15, VIEW_ANGLES_CELL = 18;
		constexpr float FAR_PLANE = 2000.0f, FOG_FAR_PLANE_MIN = 1000.0f;

		// The activation zone (G_InActivationZone 0x40c000)
		constexpr float MAP_WIDTH = 1280.0f;
		constexpr float ZONE_NEAR = 80.0f;
		constexpr float ZONE_FAR = 200.0f;

		constexpr float EFFECT_TIMER_MAX = 5.0f;

		// Per difficulty (0x49dee8, the same in the three games): g_health_factor, g_damage_factor, g_score_factor, and
		// 0x49dee4 (not read by anything found yet)
		constexpr std::array<std::array<float, 4>, 5> DIFFICULTY = { {
			{ 0.3f, 0.5f, 0.6f, 0.7f }, { 0.5f, 0.7f, 0.8f, 0.85f }, { 0.75f, 0.8f, 1.0f, 1.07f },
			{ 1.5f, 1.25f, 1.2f, 1.2f }, { 2.0f, 1.4f, 1.4f, 1.3f } } };
		constexpr int MAX_DIFFICULTY = 4;
		constexpr int32 NEW_GAME_LIVES = 2;
		constexpr float SCORE_MAX = 1e9f;
		constexpr float MULTIPLAYER_OFFSET = 100.0f;	// the helicopters' x apart from where their spawn handler put them

		int32& recordInt(ScriptMemory& memory, uint32 address)	{ return reinterpret_cast<int32&>(memory.at(address)); }
	}

	World::World(FileSystem& files, const ObjectTable& objects, EngineVersion version)
		: mFiles(files), mObjects(objects), mScoreNumber(objects.find("score_num")),
		  mWavegunHit(objects.find("wavegun_hit")), mVersion(version),
		  mCursorSteering(version == EngineVersion::AirStrike3D)
	{
		mPool.resize(ENTITY_POOL_SIZE);
		for (std::unique_ptr<Entity>& e : mPool)
		{
			e = std::make_unique<Entity>();
			e->mBlock = mMachine.memory().allocate(ENTITY_BLOCK_CELLS);
		}
		defineVariables();
		defineMathBuiltins(mMachine);
		definePlayerBuiltins(*this);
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

		mPlayerRecords = memory.allocate(2 * PlayerRecord::BYTES / 4);
		using namespace PlayerRecord;
		static constexpr std::pair<const char*, uint32> PLAYER_VARIABLES[] = { { "p_action", ACTION },
			{ "p_maxHealth", MAX_HEALTH }, { "p_scores", SCORES }, { "p_lives", LIVES }, { "p_stars", STARS },
			{ "p_counter1", COUNTER1 }, { "p_counter2", COUNTER2 }, { "p_counter3", COUNTER3 },
			{ "p_speedfactor", SPEED_FACTOR }, { "p_weapon", WEAPON } };
		for (const auto& [name, offset] : PLAYER_VARIABLES)
			mMachine.defineVariable(name, playerRecord(0) + offset, playerRecord(1) + offset);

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

	Entity& World::scriptEntity(uint32 block) const
	{
		Entity* e = findEntity(block);
		if (nullptr == e)
			throw ScriptFault(std::format("A built-in was given no entity (0x{:x}).", block));
		return *e;
	}

	float World::cameraOffset() const
	{
		return CAMERA_MODES[size_t(mCameraMode)][3];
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

	const WeaponDef* World::findWeapon(std::string_view name)
	{
		const WeaponDef* weapon = (nullptr != mWeapons) ? mWeapons->find(name) : nullptr;
		if (nullptr == weapon)
			warnOnce(std::format("ERROR: Unknown weapon '{}'.", name));
		return weapon;
	}

	Vector3 World::tagPosition(const Entity& e, std::string_view tag)
	{
		// R_ModelTag: "origin" is the zero vector; a tag the model lacks too (logged). Shortcut: without a model the
		// original leaves its variable as the stack holds it; zero here
		Vector3 origin = {};
		if (tag != "origin" && nullptr != e.mModel)
		{
			const auto found = std::find_if(e.mModel->mTags.begin(), e.mModel->mTags.end(),
				[&](const ModelTag& t) { return t.mName == tag; });
			if (found != e.mModel->mTags.end())
				origin = { found->mOrigin[0], found->mOrigin[1], found->mOrigin[2] };
			else
				warnOnce(std::format("Tag '{}' not found in model '{}'", tag, mObjects.get(e.mType).mModel));
		}
		if (const float scale = get(e, Field::SCALE); double(scale) > 0.01)
		{
			for (float& component : origin)
				component = scale * component;
		}
		Vector3 position = getVector(e, Field::WORLD_POSITION);
		for (size_t i = 0; i < 3; ++i)
		{
			for (uint32 k = 0; k < 3; ++k)
				position[i] = position[i] + get(e, Field::AXES + k * 3 + uint32(i)) * origin[k];
		}
		return position;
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
		fill(*part, type, tag, { 0.0f, 0.0f, 0.0f }, false);		// parts are made at the origin (0x221914c), no shadow
		return part;
	}

	std::unique_ptr<Entity> World::createEmitter(int particles, const Vector3& position, bool relative)
	{
		// G_InitObject's holder: a zeroed part (no script, no fields) with the instance (0x419740) at the object's position
		auto holder = std::make_unique<Entity>();
		holder->mPooled = false;
		holder->mBlock = mMachine.memory().allocate(ENTITY_BLOCK_CELLS);
		for (uint32 i = 0; i < ENTITY_BLOCK_CELLS; ++i)
			mMachine.memory().at(holder->mBlock + i * 4) = 0;
		holder->mRelative = relative;
		if (mParticleSystems.size() < MAX_PARTICLE_SYSTEMS)
		{
			mParticleSystems.push_back(startParticleSystem(mParticles->get(size_t(particles)), particles, position, relative,
				[this] { return mMachine.random(); }));
			holder->mEmitter = &mParticleSystems.back();
		}
		return holder;
	}

	void World::stopEmitter(Entity& e)
	{
		if (nullptr == e.mEmitter)
			return;
		e.mEmitter->mStopped = true;
		e.mEmitter->mFreeWhenDead = true;
		e.mEmitter = nullptr;
	}

	void World::runParticleSystems(float seconds)
	{
		// G_Frame (0x410fd0): each instance after the entities (0x419cd0); one done with is freed
		for (auto it = mParticleSystems.begin(); it != mParticleSystems.end();)
		{
			const ParticleDef& def = mParticles->get(size_t(it->mDefinition));
			const auto hurt = [this, &def](const Vector3& position, float amount) { particleDamage(def.mDamageTouch, position, amount); };
			if (runParticleSystem(*it, def, seconds, [this] { return mMachine.random(); }, hurt))
				++it;
			else
				it = mParticleSystems.erase(it);
		}
	}

	void World::lightning(Entity& self, float radius)
	{
		// Each live entity (newest first) not dead, in view, of side 2, within the radius in x and y of the caster's
		// position: a beam between their positions, damage = the caster's `damage` × the frame's time × g_damage_factor
		// (no player credited), and its hit effect (`wavegun_hit` at its position) once its effect timer reaches 0.2 s,
		// which restarts it. (The original leaves one x87 register on the FPU's stack per hit: not reproduced)
		const Vector3 from = getVector(self, Field::POSITION);
		for (Entity* e : mEntities)
		{
			if (get(*e, Field::DEAD) != 0.0f || !(e->mFlags & EntityFlags::IN_VIEW) || get(*e, Field::SIDE) != 2.0f)
				continue;
			const Vector3 to = getVector(*e, Field::POSITION);
			const float dx = to[0] - from[0], dy = to[1] - from[1];
			if (!(float(std::sqrt(double(dx * dx + dy * dy))) <= radius))
				continue;
			mBeams.push_back({ from, to });
			damage(*e, get(self, Field::DAMAGE) * mMachine.frameTime() * damageFactor(), -1);
			if (double(e->mEffectTimer) >= 0.2)
			{
				e->mEffectTimer = 0.0f;
				spawnEntity(mWavegunHit, to);
			}
		}
	}

	void World::placeLight(const Vector3& position, const std::array<float, 3>& color, float radius)
	{
		if (mLights.size() >= 32)
			return;
		DynamicLight& light = mLights.emplace_back();
		light.mPosition = position;
		light.mColor = color;
		light.mRadius = radius;
	}

	void World::terraMorph(const Vector3& position, std::string_view name)
	{
		// The map as R_LoadTGA (0x41c3d0) reads it, the name's extension cut and `.tga` added (0x41a560); 8 bits only
		const std::string key = normalizeApkPath(std::string(name));
		auto found = mMorphMaps.find(key);
		if (found == mMorphMaps.end())
		{
			auto image = std::make_unique<TgaImage>();
			std::string path, error;
			if (!loadTexture(mFiles, name, EngineVersion::AirStrike3D, *image, path, error))
			{
				warnOnce(error);
				image.reset();
			}
			else if (image->mFormat != TextureFormat::Luminance)
				image.reset();
			found = mMorphMaps.emplace(key, std::move(image)).first;
		}
		const TgaImage* map = found->second.get();
		if (nullptr == map || nullptr == mTerrain || nullptr == mLevel)
			return;

		// Centred on the position's cell (truncated), the map's rows as stored; outside the grid skipped
		const float scale = (mLevel->mHeightMax - mLevel->mHeightMin) / 255.0f;
		const int32 x0 = int32(position[0] / 40.0f - float(int32(map->mWidth) / 2));
		const int32 y0 = int32(position[1] / 40.0f - float(int32(map->mHeight) / 2));
		for (int32 i = 0; i < int32(map->mWidth); ++i)
		{
			for (int32 j = 0; j < int32(map->mHeight); ++j)
			{
				const int32 x = x0 + i, y = y0 + j;
				if (x < 0 || x >= int32(mTerrain->mColumns) || y < 0 || y >= int32(mTerrain->mRows))
					continue;
				float& z = mTerrain->mPositions[size_t(y) * mTerrain->mColumns + size_t(x)][2];
				if (mTerrain->mWater && mTerrain->mWaterHeight > z)
					continue;
				z = float(int32(map->mPixels[(size_t(j) * map->mWidth + size_t(i)) * 4]) - 128) * scale + z;
			}
		}
	}

	uint32 World::traceLine(const Vector3& from, const Vector3& to, uint32 flags)
	{
		// AirStrike 3D's (0x41bd40): no early end, TOUCH_ENEMIES only (side 2)
		const bool sequel = mVersion != EngineVersion::AirStrike3D;
		const Vector3 a = projectPoint(mView, from), b = projectPoint(mView, to);
		if (sequel && 0 == flags)
			return 0;
		if (flags & TouchFlags::PLAYER)
		{
			for (const Entity* helicopter : mPlayers)
			{
				if (nullptr != helicopter && get(*helicopter, Field::DEAD) == 0.0f
					&& segmentInRect(a, b, helicopter->mScreenMin, helicopter->mScreenMax))
					return helicopter->mBlock;
			}
		}
		if (sequel ? (flags == TouchFlags::PLAYER) : !(flags & TouchFlags::ENEMIES))
			return 0;
		for (const Entity* e : mEntities)
		{
			if ((e->mFlags & EntityFlags::REMOVED) || !(e->mFlags & EntityFlags::IN_VIEW))
				continue;
			const float side = get(*e, Field::SIDE);
			if (!(((flags & TouchFlags::ENEMIES) && side == 2.0f) || (sequel && (flags & TouchFlags::CIVILIAN) && side == 5.0f)))
				continue;
			if (0.0f < get(*e, Field::HEALTH) && segmentInRect(a, b, e->mScreenMin, e->mScreenMax))
				return e->mBlock;
		}
		return 0;
	}

	void World::traceLineDamage(const Entity& self, const Vector3& from, const Vector3& to, float amount)
	{
		// The caller's touch bits; AirStrike 3D's (0x41bea0): the players only for TOUCH_PLAYER alone, the entities only
		// for TOUCH_ENEMIES alone (side 2). Every hit damaged, newest first; models only (not FL_POINT_COLLISION), alive
		const bool sequel = mVersion != EngineVersion::AirStrike3D;
		const uint32 touch = self.mTouch;
		const Vector3 a = projectPoint(mView, from), b = projectPoint(mView, to);
		if (sequel && 0 == touch)
			return;
		if (sequel ? (touch & TouchFlags::PLAYER) : (touch == TouchFlags::PLAYER))
		{
			for (Entity* helicopter : mPlayers)
			{
				if (nullptr != helicopter && get(*helicopter, Field::DEAD) == 0.0f
					&& segmentInRect(a, b, helicopter->mScreenMin, helicopter->mScreenMax))
					damage(*helicopter, amount, -1);
			}
		}
		if (sequel ? (touch == TouchFlags::PLAYER) : (touch != TouchFlags::ENEMIES))
			return;
		ScriptMemory& memory = mMachine.memory();
		for (Entity* e : mEntities)
		{
			if ((e->mFlags & EntityFlags::REMOVED) || !(e->mFlags & EntityFlags::IN_VIEW))
				continue;
			const float side = get(*e, Field::SIDE);
			if (!(((touch & TouchFlags::ENEMIES) && side == 2.0f) || (sequel && (touch & TouchFlags::CIVILIAN) && side == 5.0f)))
				continue;
			if (memory.at(e->mBlock + Field::TYPE * 4) != 0 || (scriptTruncate(get(*e, Field::FLAGS)) & ObjectFlags::POINT_COLLISION)
				|| get(*e, Field::DEAD) != 0.0f)
				continue;
			if (segmentInRect(a, b, e->mScreenMin, e->mScreenMax))
				damage(*e, amount, -1);
		}
	}

	void World::particleDamage(uint32 touch, const Vector3& position, float amount)
	{
		// The particle's place on the window (through the view the frame before left), strictly inside a screen box:
		// TOUCH_PLAYER every helicopter's; else the first live entity's (newest first) in view, with health, of side 2
		// (TOUCH_ENEMIES) or 5 (TOUCH_CIVILIAN). No player is credited
		const Vector3 point = projectPoint(mView, position);
		const auto inside = [&](const Entity& e)
		{
			return e.mScreenMin[0] < point[0] && e.mScreenMin[1] < point[1] && point[0] < e.mScreenMax[0] && point[1] < e.mScreenMax[1];
		};
		if (touch & TouchFlags::PLAYER)
		{
			for (int player = 0; player < int(mPlayers.size()); ++player)
			{
				if (Entity* helicopter = playerEntity(player); nullptr != helicopter && inside(*helicopter))
					damage(*helicopter, amount, -1);
			}
			return;
		}
		for (Entity* e : mEntities)
		{
			if (!(get(*e, Field::HEALTH) > 0.0f) || !(e->mFlags & EntityFlags::IN_VIEW))
				continue;
			const float side = get(*e, Field::SIDE);
			if (((touch & TouchFlags::ENEMIES) && side == 2.0f) || ((touch & TouchFlags::CIVILIAN) && side == 5.0f))
			{
				if (inside(*e))
				{
					damage(*e, amount, -1);
					return;
				}
			}
		}
	}

	void World::runSkidMarks(float seconds)
	{
		// Marks of freed entities go once their points are gone; the others age, are listed for the draw (64 at most),
		// and follow their entity
		mSkidMarksToDraw.clear();
		for (auto it = mSkidMarks.begin(); it != mSkidMarks.end();)
		{
			SkidMark& mark = *it;
			if (nullptr == mark.mEntity && mark.mCount <= 0)
			{
				it = mSkidMarks.erase(it);
				continue;
			}
			ageSkidMark(mark, seconds);
			if (mSkidMarksToDraw.size() < 64)
				mSkidMarksToDraw.push_back(mark);
			if (nullptr != mark.mEntity)
			{
				Axes axes;
				for (uint32 i = 0; i < 9; ++i)
					axes[i] = get(*mark.mEntity, Field::AXES + i);
				extendSkidMark(mark, getVector(*mark.mEntity, Field::WORLD_POSITION), axes,
					[this](float x, float y) { return terrainHeightAt(x, y); });
			}
			++it;
		}
	}

	void World::free(Entity& e)
	{
		stopEmitter(e);
		for (SkidMark* mark : e.mSkidMarks)
		{
			if (nullptr != mark)
				mark->mEntity = nullptr;
		}
		e.mSkidMarks.clear();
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

	Entity* World::initObject(int type, const Vector3& position, bool withShadow)
	{
		if (type <= 0 || size_t(type) > mObjects.size())
			return nullptr;
		Entity* e = allocate();
		if (nullptr != e)
			fill(*e, type, {}, position, withShadow);
		return e;
	}

	const Shadow* World::registerShadow(ShadowMode mode, const Model* model, const std::string& skin, int angle)
	{
		// R_RegisterShadow (0x41a0f0): none without a mode; the angle kept for the projected modes only; an existing
		// one by model, skin and angle (whatever its mode)
		if (mode == ShadowMode::None)
			return nullptr;
		if (mode != ShadowMode::Projected && mode != ShadowMode::ProjectedLow && mode != ShadowMode::ProjectedHigh)
			angle = 0;
		for (const std::unique_ptr<Shadow>& shadow : mShadows)
		{
			if (shadow->mModel == model && shadow->mSkin == skin && shadow->mAngle == angle)
				return shadow.get();
		}
		auto shadow = std::make_unique<Shadow>();
		shadow->mModel = model;
		shadow->mSkin = skin;
		shadow->mAngle = angle;
		if (nullptr != model && nullptr != mLevel)		// (no model: a record without a map)
			shadow->mShape = shadowShape(*model, int(mode), angle, { mLevel->mSun[3], mLevel->mSun[4], mLevel->mSun[5] });
		mShadows.push_back(std::move(shadow));
		return mShadows.back().get();
	}

	void World::buildShadowMark(Entity& e)
	{
		// 0x432120 for a projected shadow (kind 1): the shadow's box at the position, on the terrain
		e.mShadowMark.clear();
		if (nullptr == e.mShadow || e.mShadow->mShape.mKind != 1 || nullptr == mTerrain)
			return;
		const ShadowShape& s = e.mShadow->mShape;
		const Vector3 p = getVector(e, Field::POSITION);
		e.mShadowMark = buildMark(*mTerrain, s.mMinX + p[0], s.mMinY + p[1], s.mMaxX + p[0], s.mMaxY + p[1]);
	}

	void World::turnShadow(Entity& e)
	{
		if (nullptr == e.mShadow || mMachine.memory().at(e.mBlock + Field::TYPE * 4) != uint32(ObjectType::Model))
			return;
		const ObjectDef& def = mObjects.get(e.mType);
		e.mShadow = registerShadow(def.mShadow, e.mModel, def.mSkin, scriptTruncate(get(e, Field::ANGLES + 2)));
		setVector(e, Field::WORLD_POSITION, getVector(e, Field::POSITION));
		buildShadowMark(e);
	}

	void World::fill(Entity& e, int type, const std::string& tag, const Vector3& position, bool withShadow)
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
		if (withShadow)		// the skin, else the model's own texture (0x418080)
			e.mShadow = registerShadow(def.mShadow, e.mModel, !def.mSkin.empty() ? def.mSkin : (nullptr != e.mModel) ? e.mModel->mTexture : std::string(), 0);
		// `min` / `max` as the parser stores them (x, y, an unparsed 0, u, v) and `frames` (columns, rows): the sprites'
		// rectangle and frame grid (+0x180 … +0x1ac)
		const std::array<float, 5> spriteMin = { def.mMin[0], def.mMin[1], 0.0f, def.mMin[2], def.mMin[3] };
		const std::array<float, 5> spriteMax = { def.mMax[0], def.mMax[1], 0.0f, def.mMax[2], def.mMax[3] };
		for (uint32 i = 0; i < 5; ++i)
		{
			set(e, Field::SPRITE_MIN + i, spriteMin[i]);
			set(e, Field::SPRITE_MAX + i, spriteMax[i]);
		}
		memory.at(e.mBlock + Field::FRAME_COLUMNS * 4) = uint32(def.mFrames[0]);
		memory.at(e.mBlock + Field::FRAME_ROWS * 4) = uint32(def.mFrames[1]);
		if (def.mType == ObjectType::Model)
			e.mRadius = (nullptr != e.mModel) ? e.mModel->mRadius : 0.0f;
		else		// R_ModelRadius on the record's min / max (z 0)
			e.mRadius = computeModelRadius({ def.mMin[0], def.mMin[1], 0.0f }, { def.mMax[0], def.mMax[1], 0.0f });
		mByBlock[e.mBlock] = &e;

		// The skid marks: a record each from the pool, newest first
		for (const SkidMarkDef& skid : def.mSkidMarks)
		{
			SkidMark* mark = nullptr;
			if (mSkidMarks.size() < MAX_SKID_MARKS)
			{
				mark = &mSkidMarks.emplace_front();
				mark->mEntity = &e;
				mark->mTexture = skid.mTexture;
				mark->mX = skid.mValues[0];
				mark->mY = skid.mValues[1];
				mark->mWidth = skid.mValues[2];
			}
			e.mSkidMarks.push_back(mark);
		}

		for (const Attachment& attachment : def.mAttachments)
		{
			if (attachment.mNightOnly && (nullptr == mLevel || !mLevel->mNight))
				continue;
			// A particle system first (0x418be0), else an object
			const ParticleDef* particles = (nullptr != mParticles) ? mParticles->find(attachment.mObject) : nullptr;
			const int partType = (nullptr == particles) ? mObjects.find(attachment.mObject) : 0;
			if (nullptr == particles && partType == 0)
			{
				warnOnce(std::format("ERROR: G_InitObject({}): Unknown attach '{}'.", def.mName, attachment.mObject));
				continue;
			}
			std::unique_ptr<Entity> child = (nullptr != particles)
				? createEmitter(int(particles - &mParticles->get(0)), position, attachment.mAbsolute)
				: createPart(partType, attachment.mTag);
			child->mTag = attachment.mTag;
			child->mFlags |= EntityFlags::ACTIVE;
			child->mParent = &e;
			child->mName = attachment.mId;
			child->mRelative = attachment.mAbsolute;
			e.mChildren.push_back(std::move(child));
		}
	}

	Entity* World::spawnEntity(int type, const Vector3& position, bool withShadow)
	{
		Entity* e = initObject(type, position, withShadow);
		if (nullptr == e)
			return nullptr;
		const uint32 flags = uint32(scriptTruncate(get(*e, Field::FLAGS)));
		if (flags & ObjectFlags::ON_GROUND)
			set(*e, Field::POSITION + 2, terrainHeightAt(get(*e, Field::POSITION), get(*e, Field::POSITION + 1)));
		if (flags & ObjectFlags::ON_WATER)
			set(*e, Field::POSITION + 2, waterHeight());
		// A mark: its box (the record's min / max, x and y) at the position given, on the terrain (0x431ef0)
		if (mMachine.memory().at(e->mBlock + Field::TYPE * 4) == uint32(ObjectType::Mark) && nullptr != mTerrain)
			e->mMark = buildMark(*mTerrain, get(*e, Field::SPRITE_MIN) + position[0], get(*e, Field::SPRITE_MIN + 1) + position[1],
				get(*e, Field::SPRITE_MAX) + position[0], get(*e, Field::SPRITE_MAX + 1) + position[1]);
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
		stopEmitter(e);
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
		if (nullptr != e.mEmitter)		// activate: emits again, its time reset; deactivate: stops, placed afresh next time
		{
			e.mEmitter->mStopped = !active;
			if (active)
				e.mEmitter->mTime = 0.0f;
			else
				e.mEmitter->mPlaced = false;
		}
		for (std::unique_ptr<Entity>& child : e.mChildren)
			setActive(*child, active);
	}

	void World::damage(Entity& e, float amount, int player)
	{
		if (get(e, Field::DEAD) != 0.0f || (e.mFlags & EntityFlags::INVULNERABLE))
			return;
		for (size_t p = 0; p < mPlayers.size(); ++p)
		{
			if (mPlayers[p] == &e && mMachine.memory().at(playerRecord(int(p)) + PlayerRecord::FREEZE_HEALTH) != 0)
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
			uint32& kills = mMachine.memory().at(playerRecord(player) + PlayerRecord::KILLS);
			if (int32(kills) < mLevelEnemies)
				++kills;
		}
		set(e, Field::DEAD, 1.0f);
		if (e.mItem != 0)
		{
			spawnEntity(e.mItem, getVector(e, Field::POSITION));
			e.mItem = 0;
		}
		if (player >= 0)
			scorePopup(getVector(e, Field::POSITION), scriptTruncate(get(e, Field::SCORE)), player);
	}

	void World::scorePopup(const Vector3& position, int32 score, int player)
	{
		if (score == 0)
			return;
		ScriptMemory& memory = mMachine.memory();
		const uint32 scores = playerRecord(player) + PlayerRecord::SCORES;
		memory.setFloat(scores, std::min(float(score) + memory.getFloat(scores), SCORE_MAX));
		// The digits 12 apart, centred on the position, 8 above; each one's spawn handler, then its digit as the frame
		const std::string digits = std::to_string(score);
		Vector3 at = { position[0] - float(double(float(digits.size() * 12)) * 0.5 - 6.0), position[1], float(double(position[2]) + 8.0) };
		for (const char digit : digits)
		{
			if (Entity* e = spawnEntity(mScoreNumber, at))
			{
				runEvent(*e, ScriptEvent::Spawn);
				set(*e, Field::FRAME, float(digit - '0'));
			}
			at[0] = float(double(at[0]) + 12.0);
		}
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

	void World::startLevel(const LevelDef& level, const LevelMap& map, Terrain& terrain,
		const std::vector<std::string>& playerHelicopters)
	{
		// G_RestartLevel (0x410cd0): the difficulty's factors (only clamped above in the original), the players' values
		ScriptMemory& memory = mMachine.memory();
		const std::array<float, 4>& factors = DIFFICULTY[size_t(std::clamp(mDifficulty, 0, MAX_DIFFICULTY))];
		memory.setFloat(mGlobals + 12, factors[0]);
		memory.setFloat(mGlobals + 8, factors[1]);
		mScoreFactor = factors[2];
		mGameOver = false;
		mLevelEnded = false;
		mQuakeTime = 0.0f;				// (the level's teardown, 0x40e6fa)
		if (nullptr != mSound)			// (the teardown: BASS_Stop, the slots, samples and music freed, 0x4226d0)
		{
			mSound->freeAll();
			mSound->playMusic(level.mMusic);	// (G_StartLevel's music, looped from its start)
		}
		mHelicopters.assign(playerHelicopters.begin(), playerHelicopters.begin() + std::min<ptrdiff_t>(ptrdiff_t(playerHelicopters.size()), 2));
		for (int player = 0; player < 2; ++player)
			memory.setFloat(playerRecord(player) + PlayerRecord::ACTION, 0.0f);
		for (int player = 0; player < int(mHelicopters.size()); ++player)
		{
			const uint32 record = playerRecord(player);
			memory.setFloat(record + PlayerRecord::COUNTER3, 1.0f);
			memory.at(record + PlayerRecord::KILLS) = 0;
			memory.setFloat(record + PlayerRecord::LIVES, memory.getFloat(record + PlayerRecord::SAVED_LIVES));
			memory.setFloat(record + PlayerRecord::STARS, 0.0f);
			memory.setFloat(record + PlayerRecord::SCORES, 0.0f);
		}

		// G_StartLevel
		for (Entity* e : mEntities)
			free(*e);
		mEntities.clear();
		mParticleSystems.clear();				// (256 × 0x60 cleared)
		mSkidMarks.clear();						// (the pool rebuilt, 0x40e480)
		mSkidMarksToDraw.clear();
		mFree.clear();
		for (auto it = mPool.rbegin(); it != mPool.rend(); ++it)		// the first entity first, as the original's free list
			mFree.push_back(it->get());
		mByBlock.clear();
		mPlayers.clear();
		mCursor = { -1.0f, -1.0f };			// (centred at the first input, once the window's size is known)
		mLevel = &level;
		mMap = &map;
		mTerrain = &terrain;
		mNextMapObject = 0;
		mLevelEnemies = 0;
		mLevelScore = 0;
		mPaths.assign(map.mObjects.size(), Path());
		for (size_t i = 0; i < map.mObjects.size(); ++i)
		{
			if (map.mObjects[i].mHasPath)
				samplePath(map.mObjects[i].mPath, map.mObjects[i].mPathFlag, mPaths[i]);
		}
		// The shadows (R_FreeShadows, then per map object its type's shadow at the object's direction)
		mShadows.clear();
		mMapShadows.assign(map.mObjects.size(), nullptr);
		for (size_t i = 0; i < map.mObjects.size(); ++i)
		{
			const int type = map.mObjects[i].mType;
			if (type <= 0 || size_t(type) > mObjects.size())
				continue;
			const ObjectDef& def = mObjects.get(type);
			const Model* model = def.mModel.empty() ? nullptr : findModel(def.mModel);
			mMapShadows[i] = registerShadow(def.mShadow, model, def.mSkin, map.mObjects[i].mDirection);
		}

		memory.setFloat(mLevelCells, level.mNight ? 1.0f : 0.0f);
		memory.setFloat(mLevelCells + 4, level.mWaterTexture.empty() ? 0.0f : 1.0f);
		memory.setFloat(mLevelCells + 8, level.mWaterHeight);
		memory.setFloat(mClockCell, 0.0f);
		mLevelTime = 0.0f;
		for (uint32 i = 0; i < CAMERA_CELLS; ++i)
			memory.at(mCamera + i * 4) = 0;
		memory.setFloat(mGlobals + 4, MAP_START);
		memory.setFloat(mCamera + CAMERA_X_CELL * 4, CAMERA_X);
		memory.setFloat(mCamera + CAMERA_Y_CELL * 4, MAP_START + CAMERA_MODES[size_t(mCameraMode)][3]);
		memory.setFloat(mCamera + CAMERA_Z_CELL * 4, CAMERA_MODES[size_t(mCameraMode)][2]);
		memory.setFloat(mCamera + CAMERA_PITCH_CELL * 4, CAMERA_MODES[size_t(mCameraMode)][1]);
		memory.setFloat(mCamera + CAMERA_SCROLL_CELL * 4, SCROLL_SPEED);
		memory.setFloat(mCamera + CAMERA_FACTOR_CELL * 4, 1.0f);
		memory.setFloat(mCamera + CAMERA_FOV_CELL * 4, CAMERA_MODES[size_t(mCameraMode)][0]);
		memory.setFloat(mCamera + CAMERA_NEAR_CELL * 4, MAP_START - VIEW_NEAR_OFFSET);
		memory.setFloat(mCamera + CAMERA_FAR_CELL * 4, MAP_START + VIEW_FAR_OFFSET);
		// shortcut: the original's first think projects through the matrices the frame before (a menu's) left; here the
		// level's own camera
		if (level.mIntermission)
			intermissionCamera();
		updateViewRecord();
		setupView();

		// Player 2 first in multiplayer; none at an intermission
		if (!level.mIntermission)
		{
			mPlayers.assign(mHelicopters.size(), nullptr);
			for (int player = int(mHelicopters.size()) - 1; player >= 0; --player)
				spawnPlayer(player);
		}

		mMachine.setFrameTime(0.0f);
		spawnMapObjects();
		runEntities();
		mLevelEnemies = 0;			// G_RestartLevel clears them after G_StartLevel: the first view's enemies don't count
		mLevelScore = 0;
	}

	void World::newGame(int startLevel, const std::array<int32, PlayerRecord::UPGRADE_KINDS>& upgrades)
	{
		ScriptMemory& memory = mMachine.memory();
		const bool carryOn = startLevel != 0 && mNextLevel == startLevel;
		mStartLevel = startLevel;
		if (!carryOn)
			mNextLevel = -1;
		for (int player = 0; player < 2; ++player)
		{
			const uint32 record = playerRecord(player);
			if (!carryOn)
			{
				recordInt(memory, record + PlayerRecord::END_LIVES) = NEW_GAME_LIVES;
				recordInt(memory, record + PlayerRecord::END_SCORE) = 0;
				memory.setFloat(record + PlayerRecord::END_RATING, 0.0f);
			}
			memory.setFloat(record + PlayerRecord::SAVED_LIVES, float(recordInt(memory, record + PlayerRecord::END_LIVES)));
			memory.at(record + PlayerRecord::SAVED_SCORE) = memory.at(record + PlayerRecord::END_SCORE);
			memory.at(record + PlayerRecord::SAVED_RATING) = memory.at(record + PlayerRecord::END_RATING);
			// 0x4138f0 (AirStrike 3D's 0x408b50: its 20 slots cleared, the first at 1)
			for (int i = 0; i < PlayerRecord::UPGRADE_SLOTS; ++i)
				recordInt(memory, record + PlayerRecord::UPGRADES + uint32(i) * 4) = 0;
			for (int i = 0; i < PlayerRecord::UPGRADE_KINDS; ++i)
			{
				recordInt(memory, record + PlayerRecord::UPGRADES + uint32(i) * 4) = upgrades[size_t(i)];
				if (upgrades[size_t(i)] != 0)
					memory.setFloat(record + PlayerRecord::WEAPON, float(i));
			}
		}
	}

	void World::setPlayerAction(int player, uint32 bits)
	{
		mMachine.memory().setFloat(playerRecord(player) + PlayerRecord::ACTION, float(int32(bits)));
	}

	void World::keyAction(int player, uint32 bit, bool down)
	{
		ScriptMemory& memory = mMachine.memory();
		const uint32 record = playerRecord(player);
		if (memory.at(record + PlayerRecord::ACTIONS_DISABLED) != 0)
			return;
		const uint32 bits = uint32(scriptTruncate(memory.getFloat(record + PlayerRecord::ACTION)));
		setPlayerAction(player, down ? (bits | bit) : (bits & ~bit));
	}

	void World::clearActions()
	{
		for (int player = 0; player < int(mPlayers.size()); ++player)
			setPlayerAction(player, 0);
	}

	Entity* World::createPreview(int type)
	{
		Entity* e = initObject(type, { 0.0f, 0.0f, 0.0f });
		if (nullptr == e)
			return nullptr;
		mEntities.remove(e);
		if (e->mHasThread)
			mMachine.freeThread(e->mThread);			// (0x428f10 frees its thread, +0x5c)
		e->mHasThread = false;
		return e;
	}

	void World::placePreview(Entity& e, const Vector3& position, const Vector3& angles)
	{
		// 0x4079c0 / 0x407850: the position and angles set; with no parent the world position is the position and the axes
		// the angles' (0x416eb0); the attachments placed on it. Each submitted with RF_NOLIGHTING ORed into its render
		// flags (+0x120 |= 1): the preview is unlit, its vertices the record's colour (the skin at full brightness, not
		// the night level's sun). (AirStrike 3D's banner, 0x401b30, builds its own record: not read, left lit)
		ScriptMemory& memory = mMachine.memory();
		const uint32 unlit = (mVersion == EngineVersion::AirStrike3D) ? 0u : RenderFlags::NO_LIGHTING;
		setVector(e, Field::POSITION, position);
		setVector(e, Field::ANGLES, angles);
		setVector(e, Field::WORLD_POSITION, position);
		const Axes axes = anglesToAxis(angles);
		for (uint32 i = 0; i < 9; ++i)
			set(e, Field::AXES + i, axes[i]);
		memory.at(e.mBlock + Field::RENDER_FLAGS * 4) |= unlit;
		const auto attach = [this, &memory, unlit](const auto& self, Entity& parent) -> void
		{
			for (std::unique_ptr<Entity>& child : parent.mChildren)
			{
				attachToParent(*child);
				memory.at(child->mBlock + Field::RENDER_FLAGS * 4) |= unlit;
				self(self, *child);
			}
		};
		attach(attach, e);
	}

	void World::carryOver(int nextStartLevel)
	{
		// 0x414540, for the players in the game: the saved score + this level's (truncated), the saved rating + the stars'
		// share + half the score's share (the original's divisions, by 0 as well), the saved lives the lives
		ScriptMemory& memory = mMachine.memory();
		const float levelScore = float(mLevelScore);
		const float stars = float(mapStars());
		for (int player = 0; player < int(mPlayers.size()); ++player)
		{
			const uint32 record = playerRecord(player);
			const float score = memory.getFloat(record + PlayerRecord::SCORES);
			recordInt(memory, record + PlayerRecord::SAVED_SCORE) = scriptTruncate(float(recordInt(memory, record + PlayerRecord::SAVED_SCORE)) + score);
			const float share = memory.getFloat(record + PlayerRecord::STARS) / stars + score / levelScore * 0.5f;
			memory.setFloat(record + PlayerRecord::SAVED_RATING, share + memory.getFloat(record + PlayerRecord::SAVED_RATING));
			memory.setFloat(record + PlayerRecord::SAVED_LIVES, memory.getFloat(record + PlayerRecord::LIVES));
		}
		// AirStrike 3D's G_NewGame (0x408b50) runs at every level's start, the next too: both players' 20 weapon slots
		// cleared, the first at 1, p_weapon 0 (the upgrades aren't carried, as the sequels' are)
		if (mVersion == EngineVersion::AirStrike3D)
		{
			for (int player = 0; player < 2; ++player)
			{
				const uint32 record = playerRecord(player);
				for (int i = 0; i < PlayerRecord::UPGRADE_SLOTS; ++i)
					recordInt(memory, record + PlayerRecord::UPGRADES + uint32(i) * 4) = (i == 0) ? 1 : 0;
				memory.setFloat(record + PlayerRecord::WEAPON, 0.0f);
			}
		}
		mStartLevel = nextStartLevel;
	}

	float World::playerFloat(int player, uint32 field)
	{
		return mMachine.memory().getFloat(playerRecord(player) + field);
	}

	int32 World::playerInt(int player, uint32 field)
	{
		return int32(mMachine.memory().at(playerRecord(player) + field));
	}

	int World::mapStars() const
	{
		return (nullptr != mMap) ? int(mMap->mStarCount) : 0;
	}

	float World::rankFactor() const
	{
		return DIFFICULTY[size_t(std::clamp(mDifficulty, 0, MAX_DIFFICULTY))][3];
	}

	void World::spawnPlayer(int player)
	{
		ScriptMemory& memory = mMachine.memory();
		if (Entity* old = playerEntity(player))
			remove(*old);
		// Both players' power-ups and missiles go, whichever player it is (as the original)
		for (int p = 0; p < 2; ++p)
		{
			const uint32 record = playerRecord(p);
			for (int i = 0; i < PlayerRecord::POWER_UP_KINDS; ++i)
				memory.at(record + PlayerRecord::POWER_UPS + uint32(i) * 4) = 0;
			for (int i = 0; i < PlayerRecord::MISSILE_KINDS; ++i)
				memory.at(record + PlayerRecord::MISSILES + uint32(i) * 4) = 0;
			recordInt(memory, record + PlayerRecord::POWER_UP) = -1;
			recordInt(memory, record + PlayerRecord::MISSILE) = -1;
		}
		const std::string& name = mHelicopters[size_t(player)];
		Entity* e = initObject(findObject(name), { 0.0f, 0.0f, 0.0f }, true);		// the spawn handler places it
		if (nullptr == e)
		{
			warnOnce(std::format("The player's helicopter '{}' isn't defined", name));
			return;
		}
		e->mPlayer = player;
		mPlayers[size_t(player)] = e;
		memory.at(mPlayerCells + uint32(player) * 4) = e->mBlock;
		const uint32 record = playerRecord(player);
		memory.at(record + PlayerRecord::FREEZE_HEALTH) = 0;
		memory.at(record + PlayerRecord::ACTIONS_DISABLED) = 0;
		activate(*e);
		if (multiplayer())
			set(*e, Field::POSITION, get(*e, Field::POSITION) + ((player == 0) ? -MULTIPLAYER_OFFSET : MULTIPLAYER_OFFSET));
	}

	void World::nextPowerUp(int player)
	{
		ScriptMemory& memory = mMachine.memory();
		const uint32 counts = playerRecord(player) + PlayerRecord::POWER_UPS;
		int32& current = recordInt(memory, playerRecord(player) + PlayerRecord::POWER_UP);
		if (current < 0)
			return;
		for (int i = 1; i < PlayerRecord::POWER_UP_KINDS; ++i)
		{
			const int next = current + i;
			if (next == 6 || next == 7 || next == 9)		// never chosen by cycling (before the wrap only, as the original)
				continue;
			if (memory.at(counts + uint32(next % PlayerRecord::POWER_UP_KINDS) * 4) != 0)
			{
				current = next % PlayerRecord::POWER_UP_KINDS;
				break;
			}
		}
		if (memory.at(counts + uint32(current) * 4) == 0)
			current = -1;
	}

	void World::nextMissile(int player)
	{
		ScriptMemory& memory = mMachine.memory();
		const uint32 counts = playerRecord(player) + PlayerRecord::MISSILES;
		int32& current = recordInt(memory, playerRecord(player) + PlayerRecord::MISSILE);
		if (current < 0)
			return;
		for (int i = 1; i < PlayerRecord::MISSILE_KINDS; ++i)
		{
			if (memory.at(counts + uint32((current + i) % PlayerRecord::MISSILE_KINDS) * 4) != 0)
			{
				current = (current + i) % PlayerRecord::MISSILE_KINDS;
				break;
			}
		}
		if (memory.at(counts + uint32(current) * 4) == 0)
			current = -1;
	}

	void World::nextWeapon(int player)
	{
		ScriptMemory& memory = mMachine.memory();
		const uint32 record = playerRecord(player);
		const int weapon = scriptTruncate(memory.getFloat(record + PlayerRecord::WEAPON));
		for (int i = 1; i < upgradeKinds(); ++i)
		{
			const int next = (weapon + i) % upgradeKinds();
			// shortcut: a negative p_weapon makes the original read before the upgrades; taken as none owned
			if (next >= 0 && memory.at(record + PlayerRecord::UPGRADES + uint32(next) * 4) != 0)
			{
				memory.setFloat(record + PlayerRecord::WEAPON, float(next));
				return;
			}
		}
	}

	bool World::usePowerUp(int player)
	{
		ScriptMemory& memory = mMachine.memory();
		const int32 current = recordInt(memory, playerRecord(player) + PlayerRecord::POWER_UP);
		if (current < 0)
			return false;
		int32& count = recordInt(memory, playerRecord(player) + PlayerRecord::POWER_UPS + uint32(current) * 4);
		if (count <= 0)
			return false;
		if (--count <= 0)
		{
			count = 0;
			nextPowerUp(player);
		}
		return true;
	}

	bool World::useMissile(int player)
	{
		ScriptMemory& memory = mMachine.memory();
		const int32 current = recordInt(memory, playerRecord(player) + PlayerRecord::MISSILE);
		if (current < 0)
			return false;
		int32& count = recordInt(memory, playerRecord(player) + PlayerRecord::MISSILES + uint32(current) * 4);
		if (count <= 0)
			return false;
		if (--count <= 0)
		{
			count = 0;
			nextMissile(player);
		}
		return true;
	}

	void World::playerInput(float seconds)
	{
		ScriptMemory& memory = mMachine.memory();
		const int players = int(mPlayers.size());
		// The scripts' one-shot requests
		static constexpr std::pair<uint32, void (World::*)(int)> REQUESTS[] = { { PlayerAction::NEXT_POWER_UP, &World::nextPowerUp },
			{ PlayerAction::NEXT_MISSILE, &World::nextMissile }, { PlayerAction::NEXT_WEAPON, &World::nextWeapon } };
		for (int player = 0; player < players; ++player)
		{
			const uint32 action = playerRecord(player) + PlayerRecord::ACTION;
			for (const auto& [bit, next] : REQUESTS)
			{
				if (!(scriptTruncate(memory.getFloat(action)) & bit))
					continue;
				(this->*next)(player);
				memory.setFloat(action, float(scriptTruncate(memory.getFloat(action)) & ~int32(bit)));
			}
		}

		// Game over once every player's lives are below 0 (shortcut: the original pauses and opens the game-over menu;
		// here the world stops)
		bool over = players > 0;
		for (int player = 0; player < players; ++player)
			over = over && memory.getFloat(playerRecord(player) + PlayerRecord::LIVES) < 0.0f;
		if (over)
		{
			mGameOver = true;
			return;
		}

		// AirStrike 3D's mouse control (0x40b550, MouseControl on, player 1's actions not disabled; Hanatoka's: the mouse's
		// player): each direction bit set or cleared by where the cursor is against the helicopter's window rectangle's
		// centre, 20 past it (in the 800 × 600 space) right, left, up (ahead) or down (back). Its scripts read the bits,
		// not the movement below. The cursor here is the mouse's over the image (the window holds the mouse). (Mouse
		// Movement's AirStrike 3D in the sequels: the same, their movement below from the bits)
		if (mCursorSteering && mMousePlayer >= 0 && mMousePlayer < players && mCursor[0] >= 0.0f)
		{
			mCursor[0] = std::clamp(mCursor[0], 0.0f, float(mScreenWidth));
			mCursor[1] = std::clamp(mCursor[1], 0.0f, float(mScreenHeight));
			const uint32 record = playerRecord(mMousePlayer);
			const Entity* helicopter = mPlayers[size_t(mMousePlayer)];
			if (nullptr != helicopter && memory.at(record + PlayerRecord::ACTIONS_DISABLED) == 0)
			{
				const float zone = 20.0f * float(mScreenHeight) / 600.0f;
				const float x = (helicopter->mScreenMin[0] + helicopter->mScreenMax[0]) * 0.5f;
				const float y = float(mScreenHeight) - (helicopter->mScreenMin[1] + helicopter->mScreenMax[1]) * 0.5f;
				int32 bits = scriptTruncate(memory.getFloat(record + PlayerRecord::ACTION));
				const auto set = [&bits](uint32 bit, bool on) { bits = on ? (bits | int32(bit)) : (bits & ~int32(bit)); };
				set(PlayerAction::RIGHT, mCursor[0] > x + zone);
				set(PlayerAction::LEFT, mCursor[0] < x - zone);
				set(PlayerAction::AHEAD, mCursor[1] < y - zone);
				set(PlayerAction::BACK, mCursor[1] > y + zone);
				memory.setFloat(record + PlayerRecord::ACTION, float(bits));
			}
		}

		// (Mouse Movement's AirStrike 3D II in AirStrike 3D) the sequels' offset at length 2 as its velocity: a key adds
		// 1000 a second to it, so 2000 a second along the mouse's motion; the script clamps and decays it
		if (mVersion == EngineVersion::AirStrike3D && !mCursorSteering && mMousePlayer >= 0 && mMousePlayer < players
			&& (mCursorOffset[0] != 0.0f || mCursorOffset[1] != 0.0f))
		{
			Entity* helicopter = mPlayers[size_t(mMousePlayer)];
			if (nullptr != helicopter && get(*helicopter, Field::DEAD) == 0.0f
				&& memory.at(playerRecord(mMousePlayer) + PlayerRecord::ACTIONS_DISABLED) == 0)
			{
				const float length = std::sqrt(mCursorOffset[0] * mCursorOffset[0] + mCursorOffset[1] * mCursorOffset[1]);
				for (uint32 axis = 0; axis < 2; ++axis)
					set(*helicopter, Field::VELOCITY + axis, get(*helicopter, Field::VELOCITY + axis) + mCursorOffset[axis] / length * 2000.0f * seconds);
			}
		}

		// (Hanatoka's Analog Movement, an enhancement) AirStrike 3D's player script moves each axis by its bit alone: each
		// held adds 1000 a second to the velocity, which decays by 330 a second toward 0, at most 150. Here a gamepad's
		// stick sets each axis's velocity instead, toward 150 × the stick at the bits' net 670 a second, the script's decay
		// added ahead (its bits stay clear): its angle and depth kept
		if (mVersion == EngineVersion::AirStrike3D && mAnalogMovement)
		{
			for (int player = 0; player < std::min(players, 2); ++player)
			{
				Entity* helicopter = mPlayers[size_t(player)];
				const std::array<float, 2>& move = mPadMove[size_t(player)];
				if (nullptr == helicopter || get(*helicopter, Field::DEAD) != 0.0f
					|| memory.at(playerRecord(player) + PlayerRecord::ACTIONS_DISABLED) != 0 || (move[0] == 0.0f && move[1] == 0.0f))
					continue;
				for (uint32 axis = 0; axis < 2; ++axis)
				{
					const float target = move[axis] * 150.0f;
					float v = get(*helicopter, Field::VELOCITY + axis);
					v = (v < target) ? std::min(v + 670.0f * seconds, target) : std::max(v - 670.0f * seconds, target);
					if (v != 0.0f)
						v += ((v > 0.0f) ? 330.0f : -330.0f) * seconds;
					set(*helicopter, Field::VELOCITY + axis, v);
				}
			}
		}

		// The movement input from the direction bits, a diagonal set to length 1
		for (int player = 0; player < players; ++player)
		{
			const uint32 record = playerRecord(player);
			Vector3 input = {};
			if (memory.at(record + PlayerRecord::ACTIONS_DISABLED) == 0)
			{
				const int32 bits = scriptTruncate(memory.getFloat(record + PlayerRecord::ACTION));
				if (bits & PlayerAction::RIGHT)
					input[0] = input[0] + 1.0f;
				if (bits & PlayerAction::AHEAD)
					input[1] = input[1] + 1.0f;
				if (bits & PlayerAction::LEFT)
					input[0] = input[0] - 1.0f;
				if (bits & PlayerAction::BACK)
					input[1] = input[1] - 1.0f;
				if (input[0] != 0.0f && input[1] != 0.0f)
					setVectorLengthSingle(input, 1.0f);
				// (Hanatoka's: else the gamepad's, as it is)
				if (input[0] == 0.0f && input[1] == 0.0f && player < 2)
					input = { mPadMove[size_t(player)][0], mPadMove[size_t(player)][1], 0.0f };
			}
			// Then the mouse (MouseControl on): player 1 (Hanatoka's: the mouse's player) not disabled and no direction
			// held, the cursor's offset set to length 2
			if (player == mMousePlayer && !mCursorSteering && memory.at(record + PlayerRecord::ACTIONS_DISABLED) == 0 && input[0] == 0.0f
				&& input[1] == 0.0f)
			{
				input = { mCursorOffset[0], mCursorOffset[1], 0.0f };
				setVectorLengthSingle(input, 2.0f);
			}
			for (uint32 i = 0; i < 3; ++i)
				memory.setFloat(record + PlayerRecord::ACCELERATION + i * 4, input[i]);
		}
		mCursorOffset = {};			// (the cursor put back to the centre)
	}

	void World::runFrame(float seconds)
	{
		// (EndLevel and game over pause the original: its updates stop)
		if (mGameOver || mLevelEnded)
			return;
		ScriptMemory& memory = mMachine.memory();
		mMachine.setFrameTime(seconds);
		memory.setFloat(mClockCell, memory.getFloat(mClockCell) + seconds);
		mLevelTime += seconds;

		mLights.clear();			// (R_BeginFrame, 0x430e00)
		mBeams.clear();
		updateCamera(seconds);
		spawnMapObjects();
		playerInput(seconds);
		if (mGameOver)
			return;
		runEntities();
		runSkidMarks(seconds);
		runParticleSystems(seconds);
		setupView();				// R_SetupScene: the next frame's thinks project through it
	}

	void World::holdFrame()
	{
		// (G_Frame paused still runs G_UpdateCamera and R_SetupScene: a level paused from its start, by its radio talk,
		// has its view. Shortcut: the other updates aren't run with the clocks held, the world just stands still)
		if (mGameOver || mLevelEnded)
			return;
		updateCamera(0.0f);
		setupView();
	}

	void World::updateCamera(float seconds)
	{
		ScriptMemory& memory = mMachine.memory();
		if (mLevel->mIntermission)
			intermissionCamera();
		else
			playCamera(seconds);
		const float mapPos = mapPosition();
		memory.setFloat(mCamera + CAMERA_NEAR_CELL * 4, mapPos - VIEW_NEAR_OFFSET);
		memory.setFloat(mCamera + CAMERA_FAR_CELL * 4, mapPos + VIEW_FAR_OFFSET);

		// G_CameraQuake (0x414d80): yaw, roll and field of view shaken, dying away (e^-2t), while the timer runs
		if (0.0f < mQuakeTime)
		{
			const auto wave = [this](float rate) { return float(std::sin(double(mQuakeClock * rate))); };
			const float decay = float(std::exp(double(mQuakeClock * -2.0f)));
			const float amplitude = mQuakeAmplitude * decay;
			memory.setFloat(mCamera + CAMERA_YAW_CELL * 4, (mQuakeAmplitude + mQuakeAmplitude) * decay * wave(24.0f));
			memory.setFloat(mCamera + CAMERA_ROLL_CELL * 4, wave(12.0f) * amplitude);
			memory.setFloat(mCamera + CAMERA_FOV_CELL * 4, wave(18.0f) * amplitude + CAMERA_MODES[size_t(mCameraMode)][0]);
			mQuakeTime -= seconds;
			mQuakeClock += seconds;
		}
		updateViewRecord();
	}

	void World::playCamera(float seconds)
	{
		// The scroll and the camera from its mode
		ScriptMemory& memory = mMachine.memory();
		memory.setFloat(mCamera + CAMERA_PITCH_CELL * 4, CAMERA_MODES[size_t(mCameraMode)][1]);
		memory.setFloat(mCamera + CAMERA_YAW_CELL * 4, 0.0f);
		memory.setFloat(mCamera + CAMERA_ROLL_CELL * 4, 0.0f);
		const float factor = memory.getFloat(mCamera + CAMERA_FACTOR_CELL * 4);
		memory.setFloat(mCamera + CAMERA_SCROLL_CELL * 4, factor * SCROLL_SPEED);
		const float mapPos = seconds * memory.getFloat(mCamera + CAMERA_SCROLL_CELL * 4) + mapPosition();
		memory.setFloat(mGlobals + 4, mapPos);
		float cameraX = seconds * memory.getFloat(mCamera + CAMERA_X_SPEED_CELL * 4) + memory.getFloat(mCamera + CAMERA_X_CELL * 4);
		memory.setFloat(mCamera + CAMERA_Y_CELL * 4, mapPos + CAMERA_MODES[size_t(mCameraMode)][3]);
		memory.setFloat(mCamera + CAMERA_Z_CELL * 4, CAMERA_MODES[size_t(mCameraMode)][2]);

		// G_KeepInView through the last frame's planes: the helicopters inside the view's sides (in multiplayer only the
		// players with lives left)
		const auto livesLeft = [&memory, this](int player)
			{ return !(memory.getFloat(playerRecord(player) + PlayerRecord::LIVES) < 0.0f); };
		for (int player = 0; player < int(mPlayers.size()); ++player)
		{
			Entity* helicopter = playerEntity(player);
			if (nullptr == helicopter || (multiplayer() && !livesLeft(player)))
				continue;
			Vector3 position = getVector(*helicopter, Field::POSITION);
			keepInView(mView, position, KEEP_IN_VIEW_MARGIN);
			set(*helicopter, Field::POSITION, position[0]);
		}

		// x after the helicopter beyond 48 units (in multiplayer: the one with lives left, or the two's middle)
		const Entity* followed = playerEntity(0);
		const Entity* other = nullptr;
		if (multiplayer())
		{
			if (!livesLeft(0))
				followed = playerEntity(1);
			else if (livesLeft(1))
				other = playerEntity(1);
		}
		if (nullptr != followed)
		{
			float target = get(*followed, Field::POSITION);
			if (nullptr != other)
				target = (target + get(*other, Field::POSITION)) * 0.5f;
			const float delta = target - cameraX;
			if (delta > CAMERA_FOLLOW)
				cameraX += delta - CAMERA_FOLLOW;
			if (delta < -CAMERA_FOLLOW)
				cameraX += delta + CAMERA_FOLLOW;
		}
		cameraX = std::clamp(cameraX, CAMERA_X_MIN, CAMERA_X_MAX);
		memory.setFloat(mCamera + CAMERA_X_CELL * 4, cameraX);
		memory.setFloat(mCamera + CAMERA_FOV_CELL * 4, CAMERA_MODES[size_t(mCameraMode)][0]);
	}

	void World::intermissionCamera()
	{
		// G_UpdateCamera's intermission part: the level record's position and angles (pitch, yaw, roll), pitch and roll
		// swaying with the clock, a 60° field of view; no scroll
		ScriptMemory& memory = mMachine.memory();
		const std::array<float, 6>& values = mLevel->mIntermissionValues;
		const double time = double(clock());
		for (uint32 i = 0; i < 3; ++i)
			memory.setFloat(mCamera + (CAMERA_X_CELL + i) * 4, values[i]);
		memory.setFloat(mCamera + CAMERA_PITCH_CELL * 4, float(std::sin(time * 0.5) * 0.5 + double(values[3])));
		memory.setFloat(mCamera + CAMERA_YAW_CELL * 4, values[4]);
		memory.setFloat(mCamera + CAMERA_ROLL_CELL * 4, float(std::sin(time * 0.75) * 1.4 + double(values[5])));
		memory.setFloat(mCamera + CAMERA_FOV_CELL * 4, CAMERA_MODES[size_t(mCameraMode)][0]);
	}

	void World::cameraQuake(float amplitude)
	{
		mQuakeAmplitude = amplitude;
		mQuakeTime = QUAKE_TIME;
		mQuakeClock = 0.0f;
	}

	void World::endLevel()
	{
		mLevelEnded = true;
		mNextLevel = mStartLevel + 1;
		if (mVersion == EngineVersion::AirStrike3D)
			return;					// (AirStrike 3D's 0x407570 only marks levels open in its menus)
		// Both records: the lives, the score added up, the rating: half this level's share of its score plus the share of
		// its stars collected (the original's divisions, by 0 as well)
		ScriptMemory& memory = mMachine.memory();
		const float stars = float((nullptr != mMap) ? mMap->mStarCount : 0);
		for (int player = 0; player < 2; ++player)
		{
			const uint32 record = playerRecord(player);
			const float score = memory.getFloat(record + PlayerRecord::SCORES);
			recordInt(memory, record + PlayerRecord::END_LIVES) = scriptTruncate(memory.getFloat(record + PlayerRecord::LIVES));
			recordInt(memory, record + PlayerRecord::END_SCORE) = scriptTruncate(
				float(recordInt(memory, record + PlayerRecord::SAVED_SCORE)) + score);
			const float rating = score / float(mLevelScore) * 0.5f + memory.getFloat(record + PlayerRecord::SAVED_RATING);
			memory.setFloat(record + PlayerRecord::END_RATING, rating + memory.getFloat(record + PlayerRecord::STARS) / stars);
		}
	}

	void World::updateViewRecord()
	{
		ScriptMemory& memory = mMachine.memory();
		const std::array<int32, 4> viewport = { 0, 0, mScreenWidth, mScreenHeight };
		for (uint32 i = 0; i < 4; ++i)
			memory.at(mCamera + (VIEW_VIEWPORT_CELL + i) * 4) = uint32(viewport[i]);
		for (uint32 i = 0; i < 3; ++i)
		{
			memory.at(mCamera + (VIEW_POSITION_CELL + i) * 4) = memory.at(mCamera + (CAMERA_X_CELL + i) * 4);
			memory.at(mCamera + (VIEW_ANGLES_CELL + i) * 4) = memory.at(mCamera + (CAMERA_PITCH_CELL + i) * 4);
		}
	}

	void World::setupView()
	{
		ScriptMemory& memory = mMachine.memory();
		ViewSettings settings;
		for (uint32 i = 0; i < 4; ++i)
			settings.mViewport[i] = int32(memory.at(mCamera + (VIEW_VIEWPORT_CELL + i) * 4));
		settings.mWindowWidth = mScreenWidth;
		settings.mWindowHeight = mScreenHeight;
		settings.mFieldOfView = memory.getFloat(mCamera + CAMERA_FOV_CELL * 4);
		for (uint32 i = 0; i < 3; ++i)
		{
			settings.mPosition[i] = memory.getFloat(mCamera + (VIEW_POSITION_CELL + i) * 4);
			settings.mAngles[i] = memory.getFloat(mCamera + (VIEW_ANGLES_CELL + i) * 4);
		}
		if (nullptr != mLevel && mLevel->mFog)
			settings.mFar = std::max(mLevel->mFogFar, FOG_FAR_PLANE_MIN);
		mView = airstrike::setupView(settings);
		// The terrain drawn (0x437c60) leaves the box the leaving entities are kept in
		mViewBounds = (nullptr != mMap && nullptr != mLevel)
			? visibleTerrainBounds(mView, float(mMap->mLength) * MAP_CELL_SIZE, mLevel->mHeightMin, mLevel->mHeightMax) : ViewBounds();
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
			// The shadow registered for it at the level start; a projected one's mark here (0x432120)
			e->mShadow = mMapShadows[mNextMapObject];
			setVector(*e, Field::WORLD_POSITION, getVector(*e, Field::POSITION));
			buildShadowMark(*e);
			set(*e, Field::ANGLES + 2, float(object.mDirection * 30));
			if (Path& path = mPaths[mNextMapObject]; !path.mParameters.empty())	// (none: the original would crash on it)
			{
				e->mPath = &path;
				set(*e, Field::ANGLES + 2, path.mYaws[0]);
				set(*e, Field::WAYPOINT_DELAY, object.mPath[0].mLast);
			}
			activate(*e);
			if (object.mItem != 0)
				e->mItem = object.mItem;
			const uint32 flags = uint32(scriptTruncate(get(*e, Field::FLAGS)));
			e->mState = (flags & ObjectFlags::TEMPORARY) ? EntityState::Active : EntityState::Waiting;
			const float healthFactor = memory.getFloat(mGlobals + 12);
			e->mMaxHealth *= healthFactor;
			set(*e, Field::HEALTH, healthFactor * get(*e, Field::HEALTH));
			const float score = float(scriptTruncate(float(double(get(*e, Field::SCORE) * mScoreFactor) / 10.0)) * 10);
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
				if (!sphereInFrustum(mView, getVector(e, Field::POSITION), e.mRadius) || !inViewBounds(e))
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
		// G_TouchAll (0x40c560): every unattached entity; shortcut: multiplayer's push of two overlapping helicopters
		for (Entity* e : mEntities)
		{
			if (nullptr == e->mParent)
				touchEntities(*e);
		}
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
		if (nullptr == e.mParent || (e.mFlags & EntityFlags::OWN_CLIP))
			clip(e);
		if (nullptr != e.mEmitter)		// a holder places its emitter at its place, with its axes when relative
		{
			Axes axes = IDENTITY_AXES;
			if (e.mRelative)
			{
				for (uint32 i = 0; i < 9; ++i)
					axes[i] = get(e, Field::AXES + i);
			}
			placeParticleSystem(*e.mEmitter, getVector(e, Field::WORLD_POSITION), axes);
			return;
		}
		// Drawn this frame (not FL_NODRAW): its light, a point (0x4305f0) or a spot along its direction through its axes
		// (0x430670), while there is room (32)
		const ObjectDef& def = mObjects.get(e.mType);
		if (!(uint32(scriptTruncate(get(e, Field::FLAGS))) & ObjectFlags::NO_DRAW) && def.mLightNumber != 0 && mLights.size() < 32)
		{
			DynamicLight light;
			light.mSpot = def.mLightDirectional;
			light.mPosition = getVector(e, Field::WORLD_POSITION);
			light.mColor = def.mLightValues;
			light.mRadius = float(def.mLightNumber);
			if (light.mSpot)
			{
				Axes a;
				for (uint32 i = 0; i < 9; ++i)
					a[i] = get(e, Field::AXES + i);
				const Vector3& d = def.mLightDirection;
				for (size_t i = 0; i < 3; ++i)
					light.mDirection[i] = (a[3 + i] * d[1] + d[0] * a[i]) + a[6 + i] * d[2];
				light.mCosOuter = float(std::cos(double(def.mLightLast) * 0.5 * 0.017453292519943295));
				light.mCosInner = float(std::cos(double(def.mLightLast) * 0.4 * 0.017453292519943295));
			}
			mLights.push_back(light);
		}
		for (std::unique_ptr<Entity>& child : e.mChildren)
		{
			if (!(child->mFlags & EntityFlags::REMOVED))
				think(*child, run && e.mState != EntityState::Waiting);
		}
	}

	void World::clip(Entity& e)
	{
		if (scriptTruncate(get(e, Field::SIDE)) == 0 && 0 == e.mTouch)		// nothing touches it: always in view
		{
			e.mFlags |= EntityFlags::IN_VIEW;
			return;
		}
		e.mFlags &= ~EntityFlags::IN_VIEW;
		if (!sphereInFrustum(mView, getVector(e, Field::POSITION), e.mRadius))
			return;
		const bool box = mMachine.memory().at(e.mBlock + Field::TYPE * 4) == 0
			&& !(scriptTruncate(get(e, Field::FLAGS)) & ObjectFlags::POINT_COLLISION);
		bool inView = false;
		if (box)
		{
			Axes axes;
			for (uint32 i = 0; i < 9; ++i)
				axes[i] = get(e, Field::AXES + i);
			projectBox(mView, getVector(e, Field::WORLD_POSITION), axes, e.mModel, e.mBoundingBoxScale, e.mScreenMin, e.mScreenMax);
			inView = rectOnScreen(mView, e.mScreenMin, e.mScreenMax);
		}
		else
		{
			// A point: last frame's moves on (the first time: this frame's)
			e.mScreenMax = e.mScreenMin;
			e.mScreenMin = projectPoint(mView, getVector(e, Field::POSITION));
			inView = pointOnScreen(mView, e.mScreenMin);
			if (e.mScreenMax[0] == 0.0f && e.mScreenMax[1] == 0.0f)
				e.mScreenMax = e.mScreenMin;
		}
		if (inView)
			e.mFlags |= EntityFlags::IN_VIEW;
	}

	bool World::inViewBounds(const Entity& e)
	{
		const Vector3 p = getVector(e, Field::POSITION);
		const float r = e.mRadius;
		return !(mViewBounds.mMin[1] > p[1] + r) && !(mViewBounds.mMax[1] < p[1] - r)
			&& !(mViewBounds.mMin[0] > p[0] + r) && !(mViewBounds.mMax[0] < p[0] - r) && !(mViewBounds.mMin[2] > p[2] + r);
	}

	void World::touch(Entity& e, const Entity& other)
	{
		uint32& cell = mMachine.memory().at(mMachine.otherCell());
		const uint32 saved = cell;
		cell = other.mBlock;
		runEvent(e, ScriptEvent::Touch);
		mMachine.memory().at(mMachine.otherCell()) = saved;
	}

	void World::touchEntities(Entity& e)
	{
		if (0 == e.mTouch || !(e.mFlags & EntityFlags::IN_VIEW))
			return;
		ScriptMemory& memory = mMachine.memory();
		auto isBox = [&](const Entity& x)
		{
			return memory.at(x.mBlock + Field::TYPE * 4) == 0 && !(scriptTruncate(get(x, Field::FLAGS)) & ObjectFlags::POINT_COLLISION);
		};

		// The first living player whose rectangle it meets (a model by its rectangle, by the fields as they are even
		// when it collides as a point; anything else by its point)
		if (e.mTouch & TouchFlags::PLAYER)
		{
			const Vector3& near = (memory.at(e.mBlock + Field::TYPE * 4) == 0) ? e.mScreenMax : e.mScreenMin;
			for (size_t p = 0; p < mPlayers.size(); ++p)
			{
				const Entity* helicopter = mPlayers[p];
				if (nullptr == helicopter || !(0.0f < get(*helicopter, Field::HEALTH)))
					continue;
				if (near[0] < helicopter->mScreenMin[0] || near[1] < helicopter->mScreenMin[1]
					|| e.mScreenMin[0] > helicopter->mScreenMax[0] || e.mScreenMin[1] > helicopter->mScreenMax[1])
					continue;
				e.mPlayer = int(p);
				touch(e, *helicopter);
				return;
			}
		}
		if (e.mTouch == TouchFlags::PLAYER)
			return;

		// Every other entity of the sides it touches, alive, in view, neither removed nor invulnerable
		const bool box = isBox(e);
		for (Entity* other : mEntities)
		{
			if (other == &e)
				continue;
			const float side = get(*other, Field::SIDE);
			if (!(((e.mTouch & TouchFlags::ENEMIES) && side == 2.0f) || ((e.mTouch & TouchFlags::CIVILIAN) && side == 5.0f)))
				continue;
			if (get(*other, Field::DEAD) != 0.0f || !(other->mFlags & EntityFlags::IN_VIEW)
				|| (other->mFlags & (EntityFlags::REMOVED | EntityFlags::INVULNERABLE)))
				continue;
			const bool otherBox = isBox(*other);
			bool hit = false;
			if (box)		// against a point: touched without a test (as the original)
				hit = !otherBox || !(e.mScreenMax[0] < other->mScreenMin[0] || e.mScreenMax[1] < other->mScreenMin[1]
					|| e.mScreenMin[0] > other->mScreenMax[0] || e.mScreenMin[1] > other->mScreenMax[1]);
			else if (otherBox)		// a point's way from last frame against the rectangle
				hit = segmentInRect(e.mScreenMin, e.mScreenMax, other->mScreenMin, other->mScreenMax);
			if (!hit)
				continue;
			touch(e, *other);
			if (e.mFlags & EntityFlags::REMOVED)
				return;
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
			// The sequels: the waves (0x41d530) unless FL_ONWATER_FLAT; the axes on the terrain (FL_ONGROUND_NORMAL) or the
			// waves (FL_ONWATER_NORMAL), else from the angles. AirStrike 3D (0x4057c0): the level's water height, the axes
			// on the terrain (0x4165f0, the sequels' formula), no water normal
			const bool sequel = mVersion != EngineVersion::AirStrike3D && nullptr != mTerrain;
			const float x = get(e, Field::POSITION), y = get(e, Field::POSITION + 1), yaw = get(e, Field::ANGLES + 2);
			const auto water = [this](float wx, float wy) { return waterSurfaceHeight(*mTerrain, wx, wy, clock()); };
			if (flags & ObjectFlags::ON_WATER)
				set(e, Field::POSITION + 2, (sequel && !(flags & 0x200)) ? water(x, y) : waterHeight());
			Axes axes;
			if (nullptr != mTerrain && (flags & 0x2))
				axes = surfaceAxes([this](float tx, float ty) { return terrainHeightAt(tx, ty); }, x, y, yaw);
			else if (sequel && (flags & 0x8))
				axes = surfaceAxes(water, x, y, yaw);
			else
				axes = anglesToAxis(getVector(e, Field::ANGLES));
			for (uint32 i = 0; i < 9; ++i)
				set(e, Field::AXES + i, axes[i]);
			setVector(e, Field::WORLD_POSITION, getVector(e, Field::POSITION));
			setVector(e, Field::OLD_POSITION, getVector(e, Field::POSITION));
		}
		set(e, Field::DEFINITION_SCALE, get(e, Field::SCALE));
	}

}
