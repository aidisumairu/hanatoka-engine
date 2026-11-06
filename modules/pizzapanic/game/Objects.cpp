#include "pizzapanic/game/Objects.h"

#include <algorithm>
#include <bit>
#include <cctype>
#include <cmath>
#include <tuple>
#include <utility>


namespace hanatoka::pizzapanic
{

	ObjectPath buildPath(const MapObject& object)
	{
		ObjectPath path;
		const std::vector<MapPoint>& points = object.mPoints;
		const int count = int(points.size());
		if (count == 0)
			return path;
		const bool loop = object.mValue3 != 0;
		path.mSegments = loop ? count + 1 : count * 2;
		// The control point before the start: the last point round a loop, else the first
		path.mPoints.push_back(loop ? points.back() : points.front());
		path.mPoints.push_back({ object.mX, object.mY });
		path.mPoints.insert(path.mPoints.end(), points.begin(), points.end());
		if (!loop)
			for (int n = count - 2; n >= 0; --n)
				path.mPoints.push_back(points[size_t(n)]);
		path.mPoints.push_back({ object.mX, object.mY });
		path.mPoints.push_back(points.front());
		for (int n = 0; n < path.mSegments; ++n)
		{
			const MapPoint& a = path.mPoints[size_t(n) + 1];
			const MapPoint& b = path.mPoints[size_t(n) + 2];
			path.mLength += std::sqrt((a.mX - b.mX) * (a.mX - b.mX) + (a.mY - b.mY) * (a.mY - b.mY));
		}
		return path;
	}

	float catmullRom(float p0, float p1, float p2, float p3, float t)
	{
		return 0.5f * (2.0f * p1 + ((p2 - p0) + ((2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) + (3.0f * p1 - p0 - 3.0f * p2 + p3) * t) * t) * t);
	}

	void ObjectWorld::begin(const MapFile& map, bool level, int viewWidth, int viewHeight, const SheetLoader& sheets)
	{
		unblend();
		mObjects.clear();
		mHasPrevCamera = false;
		// Level_Begin: the map's tune; the fade's switch done
		mFadeSwitched = false;
		if (mTuneOnBegin >= 0)
			mTune = std::exchange(mTuneOnBegin, -1);
		// Game_LeaveMap's Snd_MuteLoops, Level_Begin's Snd_ResetLoops
		muteLoops();
		resetLoops();
		mMap = &map;
		mSheets = sheets;
		mLevel = level;
		// The menus' screen state starts over (what is kept across maps stays)
		mMenu.mTyping = false;
		mMenu.mConfirmClear = false;
		mMenu.mStill = 0;
		mMenu.mSlider = 0;
		// Map_Started: not paused; Level_Begin: the pause menu hidden
		mMenu.mPaused = false;
		mMenu.mPauseMenu = false;
		// Level_Begin: the mouse held in a level and the shop, let go elsewhere
		mMouseCaptured = level || mGameState == GameState::Shop;
		mViewWidth = viewWidth;
		mViewHeight = viewHeight;
		mMain = map.mLayers.empty() ? MapLayer() : map.mLayers[findMainLayer(map)];
		mMainLayer = map.mLayers.empty() ? nullptr : &mMain;
		// Map_Begin: the remaps reset; Level_Begin: no subway until Game_Tick's first tick looks it up
		mWaterRemap = { 0, 1 };
		const auto subway = std::find_if(map.mLayers.begin(), map.mLayers.end(), [](const MapLayer& layer) { return layer.mName == "Subway"; });
		mSubway = (level && subway != map.mLayers.end()) ? &*subway : nullptr;
		mSubwayX = (nullptr != mSubway) ? mSubway->mValues[0] : 0.0f;
		// Level_Begin, a level's: its counts reset (the level chosen kept: its slot, a race and its thresholds), Main's
		// coins counted into the profile, its possible tips 0; a race's end not reached. Other maps keep the last level's
		// counts (the shop shows them)
		if (level)
		{
			mCoins = 0;
			mChiliTaken = false;
			LevelState chosen = std::exchange(mLevelState, LevelState());
			mLevelState.mNumber = chosen.mNumber;
			mLevelState.mRace = chosen.mRace;
			mLevelState.mStarCoins = chosen.mStarCoins;
			mLevelState.mCoinsInLevel = int32(std::count_if(mMain.mTiles.begin(), mMain.mTiles.end(),
				[](uint16 tile) { return tile >= 300 && tile < 312; }));
			levelValue(LEVEL_COINS) = mLevelState.mCoinsInLevel;
			levelValue(LEVEL_TIPS_POSSIBLE) = 0;
			if (mLevelState.mRace)
				getProfile().mTable100[0] = 0;
			if (mLevelState.mNumber > 1)
				mMapHint = false;
		}
		// The world map's: the markers' tiles none yet, the profile's stars counted over slots 2-254 (a level done: 1, and
		// one each for all its tips, its chili and all its coins; a race its own)
		if (mGameState == GameState::Map)
		{
			mWorldMap = WorldMapState();
			const auto& t = getProfile().mLevels;
			for (size_t slot = 2; slot < SETTINGS_LEVEL_SLOTS; ++slot)
			{
				if (t[LEVEL_STATE][slot] > 0)
					mWorldMap.mStars += levelStars(getProfile(), slot);
				if (t[LEVEL_STATE][slot] >= 0)
					mWorldMap.mMostStars += 4;
			}
		}
		// End_Begin (0x413580): the end seen (Game_LeaveMap no longer goes to it), tune 10
		else if (mGameState == GameState::End)
		{
			getProfile().mValues[VALUE_END_SEEN] = 1;
			mTune = 10;
		}
		mMainTiles = (nullptr != mMainLayer) ? sheets(mMainLayer->mTileSet) : nullptr;
		mPlayer = nullptr;
		mTickCount = 0;
		mPressed = 0;
		mCameraX = 0.0f;
		mCameraY = 0.0f;
		mCameraFixed = false;
		mUpdateMin = 0.0f;
		mUpdateMax = 0.0f;
		mPaths.clear();
		for (const MapObject& object : map.mObjects)
			mPaths.push_back(buildPath(object));
		mDecors.clear();
		for (const MapSprite& sprite : listMapSprites(map, level, viewWidth, viewHeight))
			if (sprite.mDecor)
				mDecors.push_back(sprite);

		// Level_Begin, then the map's objects in its order
		if (level)
			create(*findObjectType("_DrawDecors"), 0.0f, 0.0f, false);
		else if (mGameState == GameState::Shop)
			create(*findObjectType("_Shop"), 0.0f, 0.0f, false);
		for (const MapObject& object : map.mObjects)
		{
			const ObjectType* type = findObjectType(object.mType);
			if (nullptr == type || type->mKind == ObjectKind::Decor || object.mLinks[1] >= 0)
				continue;
			create(*type, object.mX, object.mY, object.mValue != 0, &object);
		}
	}

	GameObject* ObjectWorld::create(const ObjectType& type, float x, float y, bool mirrored, const MapObject* mapObject)
	{
		if (mObjects.size() >= MAX_OBJECTS)
			return nullptr;
		GameObject object;
		object.mType = &type;
		object.mMapObject = mapObject;
		object.mMirrored = mirrored;
		object.mX = x;
		object.mY = y;
		object.mFrame = float(type.mFrame);
		object.mBehaviour = findBehaviour(type.mName);
		// Obj_Insert: before the first of an order not below its own
		auto at = mObjects.begin();
		while (at != mObjects.end() && at->mType->mOrder < type.mOrder)
			++at;
		GameObject& made = *mObjects.insert(at, object);
		if (nullptr != made.mBehaviour && nullptr != made.mBehaviour->mCreate)
			made.mBehaviour->mCreate(*this, made);
		return &made;
	}

	void ObjectWorld::blend(float alpha)
	{
		unblend();
		const auto between = [&](float& now, float prev, bool has)
		{
			if (has && std::abs(now - prev) <= 64.0f)
				now = prev + (now - prev) * alpha;
		};
		mUnblended.emplace_back(mCameraX, mCameraY);
		between(mCameraX, mPrevCameraX, mHasPrevCamera);
		between(mCameraY, mPrevCameraY, mHasPrevCamera);
		mUnblended.emplace_back(mSubwayX, 0.0f);
		between(mSubwayX, mPrevSubwayX, mHasPrevCamera);
		for (GameObject& object : mObjects)
		{
			mUnblended.emplace_back(object.mX, object.mY);
			between(object.mX, object.mPrevX, object.mHasPrev);
			between(object.mY, object.mPrevY, object.mHasPrev);
		}
	}

	void ObjectWorld::unblend()
	{
		if (mUnblended.empty())
			return;
		auto place = mUnblended.begin();
		std::tie(mCameraX, mCameraY) = *place++;
		mSubwayX = (place++)->first;
		for (GameObject& object : mObjects)
			std::tie(object.mX, object.mY) = *place++;
		mUnblended.clear();
	}

	void ObjectWorld::tick()
	{
		// Smooth motion's places at the tick's start
		unblend();
		for (GameObject& object : mObjects)
		{
			object.mPrevX = object.mX;
			object.mPrevY = object.mY;
			object.mHasPrev = true;
		}
		mPrevCameraX = mCameraX;
		mPrevCameraY = mCameraY;
		mPrevSubwayX = mSubwayX;
		mHasPrevCamera = true;
		// Game_PausedTick: a level's or the world map's pause, the fade; nothing else moves (the tick count neither)
		if (mMenu.mPaused)
		{
			if (mLevel || mGameState == GameState::Map)
				pauseTick(*this);
			updateFade();
			mPressed = 0;
			mMousePressed = false;
			mMouseDeltaX = 0;
			mTyped.clear();
			return;
		}

		// Obj_UpdateAll: the next one taken first, so what a tick makes before it waits for the next tick
		for (auto it = mObjects.begin(); it != mObjects.end();)
		{
			auto next = std::next(it);
			it->mLastX = it->mX;
			it->mLastY = it->mY;
			it->mLastSpeedX = it->mSpeedX;
			it->mLastSpeedY = it->mSpeedY;
			if (it->mDelay > 0)
				--it->mDelay;
			else
			{
				if (it->mFlash > 1)
					--it->mFlash;
				if (nullptr != it->mBehaviour && nullptr != it->mBehaviour->mTick)
					it->mBehaviour->mTick(*this, *it);
			}
			if (it->mDead)
			{
				for (GameObject& rider : mObjects)
				{
					if (rider.mRiding == &*it)
						rider.mRiding = nullptr;
					if (rider.mRider == &*it)
						rider.mRider = nullptr;
				}
				for (const GameObject** kept : { &mPlayer, &mLevelState.mCurrent, &mLevelState.mPizza, &mLevelState.mReceipt,
					&mLevelState.mStar })
					if (*kept == &*it)
						*kept = nullptr;
				mObjects.erase(it);
			}
			it = next;
		}

		// Game_Tick: the camera on the player (a race's a quarter of the view from its left), a level's y eased over 200
		// ticks to a look elsewhere (a customer served) and back, still while the player falls or jumps; then a level's
		// update range. Only a level and the world map follow it (the shop's skater rolls past a still camera)
		if (nullptr != mPlayer && !mCameraFixed && (mGameState == GameState::Level || mGameState == GameState::Map))
		{
			LevelState& level = mLevelState;
			mCameraX = mPlayer->mX - float(level.mRace ? mViewWidth / 4 : mViewWidth / 2);
			mCameraY = mPlayer->mY - float(mViewHeight / 2);
			const bool away = level.mLookX != 0.0f && level.mLookY != 0.0f;
			if (away)
				level.mLookCameraY = level.mLookY - 240.0f;
			if (mLevel && !level.mRace && (!away || mPlayer->mSpeedY == 0.0f))
			{
				level.mLookTicks += 1.0f;
				const float t = std::clamp(level.mLookTicks * 0.005f, 0.0f, 1.0f);
				const float back = (float(std::sin(double(t) * 3.1415927 + 1.5707964)) + 1.0f) * 0.5f;
				mCameraY += (level.mLookCameraY - mCameraY) * (away ? 1.0f - back : back);
			}
		}
		if (mLevel && nullptr != mMainLayer)
		{
			float x = std::max(mCameraX, 0.0f);
			if (x > float((int(mMainLayer->mWidth) - 20) * MAP_TILE_SIZE))
				x = float(mMainLayer->mWidth) * float(MAP_TILE_SIZE) - 640.0f;
			mUpdateMin = x - 128.0f;
			mUpdateMax = x + 768.0f;
		}
		if (mLevel || mGameState == GameState::Map)
		{
			if (mLevel)
			{
				levelMessages();
				startPanel();
			}
			pauseTick(*this);
			if (!mMenu.mPaused)
				updateCheats();
		}
		if (mLevel)
		{
			// Level_Tips (0x403a60): the coins paid counted in one every 25 ticks
			LevelState& level = mLevelState;
			if (level.mTipsPending > 0 && level.mTipsTimer == 0)
			{
				++level.mTips;
				--level.mTipsPending;
				level.mTipsTimer = 25;
			}
			if (level.mTipsTimer > 0)
				--level.mTipsTimer;
			if (level.mTipsBlink > 0)
				--level.mTipsBlink;
		}
		if (mLevel && !mMenu.mPaused)
			updateLoops();
		if (mLevel && mTickCount >= 1)
			updateSubway();
		updateFade();
		if (mLevel)
			updateEndPanel();
		else if (mGameState != GameState::Map && mGameState != GameState::Shop && !isFading())
			menuTick(*this);
		// Camera_Set: kept in Main
		if (nullptr != mMainLayer)
			std::tie(mCameraX, mCameraY) = clampScroll(*mMainLayer, mCameraX, mCameraY, mViewWidth, mViewHeight);
		mPressed = 0;
		mMousePressed = false;
		mMouseDeltaX = 0;
		mTyped.clear();
		++mTickCount;
	}

	int32 levelStars(const SettingsProfile& profile, size_t slot)
	{
		const auto& t = profile.mLevels;
		slot %= SETTINGS_LEVEL_SLOTS;
		return (t[LEVEL_RACE][slot] == 1) ? t[LEVEL_RACE_STARS][slot]
			: 1 + int32(t[LEVEL_TIPS][slot] == t[LEVEL_TIPS_POSSIBLE][slot]) + int32(t[LEVEL_CHILI][slot] == 1)
				+ int32(t[LEVEL_BEST_COINS][slot] == t[LEVEL_COINS][slot]);
	}

	GameState gameStateFor(std::string_view mapName)
	{
		static constexpr std::pair<std::string_view, GameState> STATES[] = { { "Map", GameState::Map },
			{ "Loading", GameState::Loading }, { "Trial", GameState::Trial }, { "Title", GameState::Title },
			{ "Options", GameState::Options }, { "Profiles", GameState::Profiles }, { "Help", GameState::Help },
			{ "Shop", GameState::Shop }, { "End", GameState::End }, { "Hanatoka", GameState::Hanatoka } };
		for (const auto& [name, state] : STATES)
			if (mapName == name)
				return state;
		return GameState::Level;
	}

	void ObjectWorld::setProfile(size_t profile)
	{
		mProfile = profile % SETTINGS_PROFILES;
		mSeen = getProfile().mLevels[LEVEL_STATE];
		mMapHint = getProfile().mValues[VALUE_SCORE] == 0;
	}

	void ObjectWorld::leaveMap(std::string_view next)
	{
		mFadeState = 2;
		mFadeOver = false;
		mFade = 24.0f;
		mFadeAcross = 0.6f;
		mFadeDown = 0.5f;
		mMenu.mPauseMenu = false;
		muteLoops();
		mNextMap = next;
		// A level's result: a race's stars (the best kept; its tune stopped), a level with every customer served done
		// when the tips needed were taken, its best coins
		SettingsProfile& profile = getProfile();
		const LevelState& level = mLevelState;
		if (mGameState == GameState::Level && level.mRace)
		{
			int32 stars = 1;
			for (const int32 coins : level.mStarCoins)
				if (coins <= int32(mCoins))
					++stars;
			levelValue(LEVEL_RACE_STARS) = std::max(levelValue(LEVEL_RACE_STARS), stars);
			mTune = 0;
		}
		else if (mGameState == GameState::Level && level.mDropOffs == 0)
		{
			if (level.mTips >= level.mTipsNeeded)
				levelValue(LEVEL_STATE) = 1;
			levelValue(LEVEL_BEST_COINS) = std::max(levelValue(LEVEL_BEST_COINS), int32(mCoins));
		}
		// To the world map with no level open and more than one done (a score, the end not seen): the end instead
		const auto& states = profile.mLevels[LEVEL_STATE];
		if (mNextMap == "Map" && profile.mValues[VALUE_SCORE] != 0 && profile.mValues[VALUE_END_SEEN] == 0
			&& std::find(states.begin(), states.end(), 0) == states.end() && std::count(states.begin(), states.end(), 1) > 1)
		{
			mNextMap = "End";
			mTune = 11;
		}
	}

	namespace
	{
		// 0x4027d0: a cell's frame of System.gfx, 459 (black) … 483 (clear)
		float fadeFrame(float fade, float across, float down, int column, int row)
		{
			const float frame = fade + 459.0f + float(int32(float(column) * across + float(row) * down));
			return (frame >= 483.0f) ? 483.0f : (frame <= 459.0f) ? 459.0f : frame;
		}
	}

	bool ObjectWorld::isFadeDone() const
	{
		const float end = (mFadeState == 1) ? 483.0f : 459.0f;
		for (int row = 0; row < 15; ++row)
			for (int column = 0; column < 20; ++column)
				if (fadeFrame(mFade, mFadeAcross, mFadeDown, column, row) != end)
					return false;
		return true;
	}

	void ObjectWorld::drawFade(Framebuffer& image, const SheetLoader& sheets, int originX) const
	{
		const GfxImage* system = sheets(SYSTEM_GFX);
		if (mFadeState == 0 || nullptr == system)
			return;
		const int first = -((originX + 31) / 32);
		const int last = (image.getWidth() - originX + 31) / 32;
		for (int row = 0; row < 15; ++row)
			for (int column = first; column < last; ++column)
				drawSprite(image, *system, fadeCell(column, row), float(originX + column * 32), float(row * 32), 0.0f, 0.0f, false, 0, 0);
	}

	int ObjectWorld::fadeCell(int column, int row) const
	{
		return (mFadeState == 0) ? -1 : int(fadeFrame(mFade, mFadeAcross, mFadeDown, std::clamp(column, 0, 19), row));
	}

	void ObjectWorld::updateFade()
	{
		if (mFadeState == 2)
			mFade -= 0.2f;
		else if (mFadeState == 1)
			mFade += 0.2f;
		// Every cell at its end (Fade_Draw's, here each tick); in the shop over at once until the fade itself switched to it
		if (mFadeState != 0)
			mFadeOver = isFadeDone();
		if (mGameState == GameState::Shop && !mFadeSwitched)
			mFadeOver = true;
		if (!mFadeOver)
			return;
		if (mFadeState == 2)
		{
			// Black: the map switched to, its tune by its name (the shop's kept), then the fade in
			mFadeState = 1;
			mFadeAcross = -mFadeAcross;
			mFadeDown = -mFadeDown;
			mFade = 0.0f;
			mFadeOver = false;
			mPendingMap = mNextMap;
			mFadeSwitched = true;
			const GameState next = gameStateFor(mNextMap);
			if (mNextMap.starts_with("Title"))
				mTuneOnBegin = 5;
			else if (mNextMap.starts_with("Help"))
				mTuneOnBegin = mMenu.mHelpToShop ? 5 : 6;
			else if (next == GameState::Options || next == GameState::Profiles)
				mTuneOnBegin = 7;
			else if (mNextMap.starts_with("End"))
				mTuneOnBegin = 10;
			else if (next == GameState::Hanatoka)
				mTuneOnBegin = 0;			// the splash's jingle instead
			else if (!mNextMap.starts_with("Shop"))
				mTuneOnBegin = 12;
		}
		else if (mFadeState == 1)
		{
			// Faded in: the world map's tune, a level's in turn (a race's its own), the shop's
			mFadeState = 0;
			if (mGameState == GameState::Map)
				mTune = 1;
			else if (mGameState == GameState::Level)
			{
				static constexpr int32 LEVEL_TUNES[] = { 2, 3, 9 };
				if (mLevelState.mRace)
					mTune = 4;
				else
				{
					mTune = LEVEL_TUNES[mLevelTune];
					mLevelTune = (mLevelTune + 1) % 3;
				}
			}
			else if (mGameState == GameState::Shop)
			{
				// The tips needed taken 14, a new profile's first visit 8, else 13
				const LevelState& level = mLevelState;
				mTune = (level.mTipsNeeded != -1 && level.mTipsNeeded <= level.mTips) ? 14 : mMenu.mShopFirst ? 8 : 13;
			}
		}
	}

	bool ObjectWorld::usesTileSet(std::string_view path) const
	{
		return nullptr != mMap && std::any_of(mMap->mLayers.begin(), mMap->mLayers.end(),
			[&](const MapLayer& layer) { return layer.mTileSet == path; });
	}

	void ObjectWorld::setRaceDone()
	{
		// Skater_Func: once (its slot 0 in the profile), the best before kept for the panel, the best coins and the race done
		LevelState& level = mLevelState;
		if (isRaceDone())
			return;
		level.mBestCoins = levelValue(LEVEL_BEST_COINS);
		levelValue(LEVEL_BEST_COINS) = std::max(level.mBestCoins, int32(mCoins));
		levelValue(LEVEL_STATE) = 1;
		getProfile().mTable100[0] = -1;
		level.mDone = true;
		level.mPanelFresh = true;
		level.mPanelTicks = 0;
		level.mPanelTitleX = level.mPanelCountX = level.mPanelLinesX = level.mPanelStarsX = 700.0f;
		level.mPanelCoinX = level.mPanelLabelsX = -700.0f;
		level.mPanelCount = 0.0f;
		level.mPanelShown = 0;
	}

	void ObjectWorld::updateEndPanel()
	{
		LevelState& level = mLevelState;
		if (!level.mPanelFresh && level.mDone)
		{
			// Closed by a button (or Enter, Escape) after 100 ticks: once counted, back to the world map; else the count
			// finished at once
			if ((mPressed & (BUTTON_SHIFT | BUTTON_CONTROL | BUTTON_SPACE | BUTTON_ENTER | BUTTON_ESCAPE)) != 0
				&& level.mPanelTicks > 100)
			{
				level.mDone = false;
				if (GameObject* player = const_cast<GameObject*>(mPlayer))
				{
					player->mBox = { -20.0f, -71.0f, 40.0f, 72.0f };
					player->mVisible = true;
				}
				if (float(mCoins) <= level.mPanelCount)
					leaveMap("Map");
				else
				{
					level.mDone = true;
					level.mPanelCount = float(mCoins);
				}
			}
			// The parts eased in (0.96 of the way left a tick), one after another
			const int32 ticks = ++level.mPanelTicks;
			if (ticks > 120)
				level.mPanelTitleX = level.mPanelTitleX * 0.96f + 8.0f;
			if (ticks > 360)
				level.mPanelCountX = level.mPanelCountX * 0.96f + 13.2f;
			if (ticks > 340)
				level.mPanelCoinX = level.mPanelCoinX * 0.96f + 9.48f;
			if (ticks > 300)
				level.mPanelLinesX = level.mPanelLinesX * 0.96f + 7.0f;
			if (ticks > 360)
				level.mPanelStarsX = level.mPanelStarsX * 0.96f + 9.2f;
			if (ticks > 300)
				level.mPanelLabelsX = level.mPanelLabelsX * 0.96f + 13.2f;
			// The count up once the count is in place, a click every 4 coins, a star at each threshold
			if (level.mPanelCountX - 370.0f < 0.5f && double(level.mPanelCount) < double(mCoins) + 0.7)
				level.mPanelCount += 0.25f;
			if (ticks == 130)
				playSound("Swosch", 32000);
			if (ticks == 310 || ticks == 340 || ticks == 370)
				playSound("Swosch", 44100);
			if (level.mBestCoins < int32(mCoins) && (mTickCount & 63) == 0 && int32(mCoins) == int32(level.mPanelCount))
				playSound("ShopBlink", 44100, 64);
			if (const int32 shown = int32(level.mPanelCount); shown != level.mPanelShown)
			{
				level.mPanelShown = shown;
				if ((shown & 7) == 0 || (shown & 7) == 4)
					playSound("ShopCount", soundFrequency(40000, 4100), 128);
			}
			static constexpr float STAR_X[] = { 81.0f, 111.0f, 141.0f };
			for (size_t n = 0; n < 3; ++n)
				if (float(level.mStarCoins[n]) == level.mPanelCount)
				{
					create(*findObjectType("_StarParticles"), level.mPanelStarsX + STAR_X[n], 268.0f, false);
					playSound("ShopStar");
				}
		}
		level.mPanelFresh = false;
	}

	void ObjectWorld::startPanel()
	{
		LevelState& level = mLevelState;
		if (level.mDone || !isFadeOver() || level.mStartOver)
			return;
		if (++level.mStartTicks >= 750)
			level.mStartOver = true;
		// In over its first 75 ticks, out over its last 75 (the ticks counted back past the middle)
		const int32 ticks = (level.mStartTicks > 375) ? 750 - level.mStartTicks : level.mStartTicks;
		const float away = (float(std::sin(double(std::clamp(float(ticks) * 0.013333334f, 0.0f, 1.0f)) * 3.1415927 + 1.5707964))
			+ 1.0f) * 0.5f;
		level.mStartLeft = (1.0f - away) * 320.0f;
		level.mStartRight = away * 330.0f;
		level.mStartLine = away * 250.0f;
	}

	void ObjectWorld::levelMessages()
	{
		// The level's name (95 + its number) at tick 150 from level 2; on levels 2 and 3 not done yet a hint at 1450;
		// every coin taken: text 49 and a chime
		LevelState& level = mLevelState;
		if (mTickCount == 150 && level.mNumber > 1 && level.mNumber < 255)
			level.showMessage(getWord(size_t(95 + level.mNumber)), 1000, 0);
		else if (level.mNumber > 1 && level.mNumber < 4 && levelValue(LEVEL_STATE) == 0 && mTickCount == 1450)
			level.showMessage(getWord(48), 1750, 0);
		if (int32(mCoins) == level.mCoinsInLevel && !level.mAllCoinsShown)
		{
			level.showMessage(getWord(49), 1000, 0);
			playSound("MapBonus");
			level.mAllCoinsShown = true;
		}
		// Waiting, then a chime for the chili's or the last pizza's; then up (0.01 a tick), held, and down again
		if (level.mMessageDelay > 0)
		{
			--level.mMessageDelay;
			return;
		}
		for (bool* chime : { &level.mChiliChime, &level.mLastPizzaChime })
			if (std::exchange(*chime, false))
				playSound("MapBonus");
		if (level.mMessageTicks > 0)
		{
			if (level.mMessageSlide >= 1.0f)
				--level.mMessageTicks;
			else
				level.mMessageSlide += 0.01f;
		}
		else if (level.mMessageTicks == 0)
		{
			if (level.mMessageSlide < 2.0f)
				level.mMessageSlide += 0.01f;
			else
				level.mMessageTicks = -1;
		}
	}

	int32 ObjectWorld::playSound(std::string_view sample, int32 frequency, int32 volume, int32 pan)
	{
		return (nullptr != mSoundOut) ? mSoundOut->play(sample, false, frequency, volume, pan) : -1;
	}

	int32 ObjectWorld::playSingle(std::string_view sample, int32 frequency, int32 volume, int32 pan)
	{
		return (nullptr != mSoundOut) ? mSoundOut->play(sample, true, frequency, volume, pan) : -1;
	}

	int32 ObjectWorld::soundVolume(float x, float y) const
	{
		if (nullptr == mPlayer)
			return 0;
		const float dx = x - (x * 0.3f + mPlayer->mX * 0.7f);
		const float dy = y - mPlayer->mY;
		const int32 half = int32(std::sqrt(dx * dx + dy * dy)) / 2;
		return (half > 255) ? 0 : 255 - half;
	}

	void ObjectWorld::keepLoopNear(SoundLoop loop, float distance)
	{
		int32& nearest = mLoopNearest[size_t(loop)];
		if (distance < float(nearest))
			nearest = int32(distance);
	}

	void ObjectWorld::resetLoops()
	{
		mNextLoop = 0;
		for (size_t n = 0; n < mLoopChannels.size(); ++n)
		{
			stopSound(mLoopChannels[n]);
			mLoopChannels[n] = -1;
			mLoopNearest[n] = 999;
		}
	}

	void ObjectWorld::muteLoops()
	{
		for (const int32 channel : mLoopChannels)
			if (channel > 0)
				setSoundVolume(channel, 0);
		stopSound(std::exchange(mTrainChannel, -1));
		stopSound(std::exchange(mRollChannel, -1));
	}

	void GameRandom::setSeed(double seed)
	{
		// Folded into [0, 1), then each dword the low half of the next x = frac((sqrt(x) + c) × k) (the game stores the
		// doubles a dword apart, each over the last one's high half)
		double x = seed;
		if (x < 0.0)
			x = 0x1.2dbac9bb132e4p-3 - x;
		while (x >= 1.0)
			x *= 0x1.4efc3b1a24bc8p-4;
		for (uint32& word : mState)
		{
			const double y = (std::sqrt(x) + 0x1.2dbac9bb132e4p-3) * 0x1.70d9bb2823797p+5;
			x = y - std::floor(y);
			word = uint32(std::bit_cast<uint64>(x));
		}
		mFirst = 0;
		mSecond = 10;
	}

	double GameRandom::next()
	{
		uint32& low = mState[size_t(mFirst) * 2];
		uint32& high = mState[size_t(mFirst) * 2 + 1];
		const uint32 newHigh = std::rotr(low, 13) + mState[size_t(mSecond) * 2];
		const uint32 newLow = std::rotr(high, 5) + mState[size_t(mSecond) * 2 + 1];
		low = newLow;
		high = newHigh;
		mFirst = (mFirst > 0) ? mFirst - 1 : 16;
		mSecond = (mSecond > 0) ? mSecond - 1 : 16;
		const uint64 bits = ((uint64(newHigh) << 32 | newLow) & 0xfffffffffffffull) | 0x3ff0000000000000ull;
		return std::bit_cast<double>(bits) - 1.0;
	}

	void ObjectWorld::updateCheats()
	{
		// The keys as their virtual codes (a letter's capital, whichever case was typed; every other key too, so a cursor
		// key or shift between letters breaks a word, as the game's)
		if (mMenu.mTyping)
			return;
		for (const char typed : mTyped)
		{
			mCheats.mKeys[mCheats.mNext] = char(std::toupper(uint8(typed)));
			mCheats.mNext = (mCheats.mNext + 1) % uint32(mCheats.mKeys.size());
		}
		if (mTyped.empty())
			return;
		const auto typedWord = [&](std::string_view word)
		{
			uint32 at = mCheats.mNext;
			for (size_t n = word.size(); n-- > 0;)
			{
				at = (at + uint32(mCheats.mKeys.size()) - 1) % uint32(mCheats.mKeys.size());
				if (mCheats.mKeys[at] != word[n])
					return false;
			}
			return true;
		};
		if (typedWord("SKATE"))
		{
			mCheats.mCheated = true;
			mCheats.mShowAll = !mCheats.mShowAll;
			if (mFadeState == 0 && mGameState == GameState::Map)
				leaveMap("Map");
			else
				playSound("PickUpA");
		}
		if (typedWord("SLIPPERY"))
		{
			mCheats.mCheated = true;
			playSound("PickUpA");
			mCheats.mSlippery = !mCheats.mSlippery;
		}
		if (typedWord("SKIP") && mLevel && !mLevelState.mRace)
		{
			mCheats.mCheated = true;
			if (mFadeState == 0)
			{
				mLevelState.mTips = mLevelState.mTipsNeeded;
				leaveMap("Shop");
			}
		}
		if (typedWord("SPEEDUP"))
		{
			mCheats.mCheated = true;
			playSound("PickUpA");
			mCheats.mSpeedUp = !mCheats.mSpeedUp;
		}
	}

	void ObjectWorld::updateSubway()
	{
		// Tiles2's tile 1 one frame on every 16 ticks (0x423270: 1 … 16, then 1 again)
		if (usesTileSet("TileSets/Tiles2.gfx") && (mTickCount & 15) == 0)
			mWaterRemap[1] = (mWaterRemap[1] >= 1 && mWaterRemap[1] < 16) ? uint16(mWaterRemap[1] + 1) : uint16(1);
		if (nullptr == mSubway)
		{
			stopSound(std::exchange(mTrainChannel, -1));
			return;
		}
		// The train: still to tick 2500 (slowing 0.0025 a tick to 0), speeding up to 4 until 5000, round again at 6000;
		// the layer moved with the camera plus its speed (only its speed while the camera is at 0)
		++mTrainTicks;
		if (mTrainTicks <= 2500)
			mTrainSpeed = std::max(mTrainSpeed - 0.0025f, 0.0f);
		else if (mTrainTicks <= 5000)
			mTrainSpeed = std::min(mTrainSpeed + 0.0025f, 4.0f);
		else if (mTrainTicks >= 6000)
			mTrainTicks = 0;
		mSubwayX += (mCameraX <= 0.0f) ? mTrainSpeed : mCameraX - mTrainCameraX + mTrainSpeed;
		mTrainCameraX = mCameraX;
		// A wagon's clatter every 200 pixels, higher and quieter as it speeds up; the loop's louder and higher
		mTrainWagon += mTrainSpeed;
		if (mTrainWagon > 200.0f)
		{
			playSingle("TrainWagon1", 21000 - int32(mTrainSpeed * -1000.0f), 200 - int32(mTrainSpeed * 30.0f), -1);
			mTrainWagon = 0.0f;
		}
		if (mTrainChannel < 0)
			mTrainChannel = playSound("TrainLoop");
		else
		{
			setSoundVolume(mTrainChannel, 64 - int32(mTrainSpeed * -30.0f));
			setSoundFrequency(mTrainChannel, 21000 - int32(mTrainSpeed * -1000.0f));
		}
	}

	void ObjectWorld::updateLoops()
	{
		static constexpr const char* LOOPS[] = { "EnemySawLoop", "EnemyDrillLoop", "EnemyCarLoop", "EnemyMowerLoop",
			"EnemyBeeLoop", "EnemyPlaneLoop", "EnemyCartLoop", "EnemySuitcaseLoop", "FountainLoop" };
		mNextLoop = (mNextLoop + 1) % uint32(SoundLoop::Count);
		int32& channel = mLoopChannels[mNextLoop];
		int32& nearest = mLoopNearest[mNextLoop];
		if (nearest < 512)
		{
			if (channel == -1)
				channel = playSound(LOOPS[mNextLoop]);
			setSoundVolume(channel, 255 - nearest / 2);
			nearest = 999;
		}
		else if (channel >= 0)
		{
			stopSound(channel);
			channel = -1;
			nearest = 999;
		}
	}

	void ObjectWorld::setCamera(float x, float y, bool fixed)
	{
		if (mCameraFixed && !fixed)
			return;
		mCameraX = x;
		mCameraY = y;
		mCameraFixed = fixed;
	}

	void ObjectWorld::draw(Framebuffer& image, const SheetLoader& sheets, int cameraX, int cameraY, int32 fromOrder, int32 toOrder) const
	{
		const DrawContext context { image, sheets, cameraX, cameraY, mTickCount };
		for (const GameObject& object : mObjects)
		{
			if (object.mType->mOrder < fromOrder || object.mType->mOrder > toOrder)
				continue;
			if (object.mVisible && object.mDelay == 0 && !object.mType->mGfx.empty())
				if (const GfxImage* sheet = sheets(object.mType->mGfx))
				{
					drawSprite(image, *sheet, int(object.mFrame), object.mX, object.mY, object.mType->mOriginX,
						object.mType->mOriginY, object.mMirrored, cameraX, cameraY, INT_MAX, 0, object.mFlash > 0);
					if (object.mFlash == 1)
						object.mFlash = 0;
				}
			if (nullptr != object.mBehaviour && nullptr != object.mBehaviour->mDraw)
				object.mBehaviour->mDraw(*this, object, context);
		}
	}

	void ObjectWorld::drawDecors(const DrawContext& context) const
	{
		for (const MapSprite& sprite : mDecors)
			// (a wider image: the cells round its right end too)
			if (isSpriteShown(sprite, context.mCameraX, context.mCameraY, mViewWidth, mViewHeight)
				|| isSpriteShown(sprite, context.mCameraX + std::max(context.mImage.getWidth() - mViewWidth, 0), context.mCameraY, mViewWidth, mViewHeight))
				if (const GfxImage* sheet = context.mSheets(sprite.mType->mGfx))
					drawSprite(context.mImage, *sheet, sprite.mType->mFrame, sprite.mX, sprite.mY, sprite.mType->mOriginX,
						sprite.mType->mOriginY, sprite.mMirrored, context.mCameraX, context.mCameraY);
	}

	const GameObject* ObjectWorld::findMadeFrom(int32 mapObject) const
	{
		if (nullptr == mMap || mapObject < 0 || size_t(mapObject) >= mMap->mObjects.size())
			return nullptr;
		for (const GameObject& object : mObjects)
			if (object.mMapObject == &mMap->mObjects[size_t(mapObject)])
				return &object;
		return nullptr;
	}

	uint16 ObjectWorld::getTileAt(float x, float y) const
	{
		const int column = int(x) / MAP_TILE_SIZE;
		const int row = int(y) / MAP_TILE_SIZE;
		if (nullptr == mMainLayer || x < 0.0f || y < 0.0f || column >= int(mMain.mWidth) || row >= int(mMain.mHeight))
			return 0;
		return mMain.mTiles[size_t(row) * mMain.mWidth + size_t(column)];
	}

	void ObjectWorld::setTileAt(float x, float y, uint16 tile)
	{
		const int column = int(x) / MAP_TILE_SIZE;
		const int row = int(y) / MAP_TILE_SIZE;
		if (nullptr != mMainLayer && x >= 0.0f && y >= 0.0f && column < int(mMain.mWidth) && row < int(mMain.mHeight))
			mMain.mTiles[size_t(row) * mMain.mWidth + size_t(column)] = tile;
	}

	int32 ObjectWorld::tileSides(int column, int row) const
	{
		if (nullptr == mMainLayer || nullptr == mMainTiles || column < 0 || row < 0 || column >= int(mMainLayer->mWidth)
			|| row >= int(mMainLayer->mHeight))
			return 0;
		const size_t tile = mMainLayer->mTiles[size_t(row) * mMainLayer->mWidth + size_t(column)];
		return (tile < mMainTiles->mFrames.size()) ? mMainTiles->mFrames[tile].mProperty : 0;
	}

	// The four sweeps, as the game's: the tiles along the box's side every 32 pixels from its start, then its last
	// pixel's; only when the box was clear of that tile column (row) before the tick and moved towards it. Tile indices
	// by C's division (towards zero). The platforms (list 16) only stop a box from above: every object is made with
	// sides 4 (Obj_Create) and no type changes them, so the game's checks of them for walls and ceilings never hit
	// (left out)

	bool ObjectWorld::hitLeft(GameObject& object) const
	{
		const auto& box = object.mBox;
		const int column = int(object.mX + box[0]) / MAP_TILE_SIZE;
		if (float(column * MAP_TILE_SIZE + 31) > object.mLastX + box[0] || object.mX >= object.mLastX)
			return false;
		const int top = int(object.mY + box[1]);
		const int rows = int(box[3] + 32.0f - 1.0f) / MAP_TILE_SIZE;
		const int last = int(object.mY + box[1] + box[3] - 1.0f) / MAP_TILE_SIZE;
		for (int n = 0; n <= rows; ++n)
		{
			const int row = (n < rows) ? (top + n * MAP_TILE_SIZE) / MAP_TILE_SIZE : last;
			if (tileSides(column, row) & SIDE_WALLS)
			{
				object.mX = float((column + 1) * MAP_TILE_SIZE - int(box[0]));
				return true;
			}
		}
		return false;
	}

	bool ObjectWorld::hitRight(GameObject& object) const
	{
		const auto& box = object.mBox;
		const float right = box[2] + box[0];
		const int column = int(object.mX + right) / MAP_TILE_SIZE;
		if (object.mLastX + right > float(column * MAP_TILE_SIZE + 1) || object.mLastX >= object.mX)
			return false;
		const int top = int(object.mY + box[1]);
		const int rows = int(box[3] + 32.0f - 1.0f) / MAP_TILE_SIZE;
		const int last = int(object.mY + box[1] + box[3] - 1.0f) / MAP_TILE_SIZE;
		for (int n = 0; n <= rows; ++n)
		{
			const int row = (n < rows) ? (top + n * MAP_TILE_SIZE) / MAP_TILE_SIZE : last;
			if (tileSides(column, row) & SIDE_WALLS)
			{
				object.mX = float(column * MAP_TILE_SIZE - int(right));
				return true;
			}
		}
		return false;
	}

	bool ObjectWorld::hitCeiling(GameObject& object) const
	{
		const auto& box = object.mBox;
		const int row = int(object.mY + box[1]) / MAP_TILE_SIZE;
		if (float(row * MAP_TILE_SIZE + 31) > object.mLastY + box[1] || object.mY >= object.mLastY)
			return false;
		const int left = int(object.mX + box[0]);
		const int columns = int(box[2] + 32.0f - 1.0f) / MAP_TILE_SIZE;
		const int last = int(object.mX + box[0] + box[2] - 1.0f) / MAP_TILE_SIZE;
		for (int n = 0; n <= columns; ++n)
		{
			const int column = (n < columns) ? (left + n * MAP_TILE_SIZE) / MAP_TILE_SIZE : last;
			if (tileSides(column, row) & SIDE_CEILING)
			{
				object.mY = float((row + 1) * MAP_TILE_SIZE - int(box[1]));
				return true;
			}
		}
		return false;
	}

	bool ObjectWorld::hitFloor(GameObject& object, bool ride)
	{
		const auto& box = object.mBox;
		const float bottom = box[3] + box[1];
		const int row = int(object.mY + bottom) / MAP_TILE_SIZE;
		const float rowTop = float(row * MAP_TILE_SIZE + 1);

		// A platform whose top the box's bottom came down through: those at or above the tile row's top first, after
		// the tiles those below it, in the order they joined list 16
		const std::vector<GameObject*> platforms = listed(16);
		const auto platform = [&](bool above) -> bool
		{
			for (GameObject* listedOther : platforms)
			{
				GameObject& other = *listedOther;
				if (&other == &object || !(other.mSides & SIDE_CEILING))
					continue;
				const float top = other.mBox[1] + other.mY;
				if ((top <= rowTop) != above)
					continue;
				if (other.mX + other.mBox[0] < object.mX + box[2] + box[0] && object.mX + box[0] < other.mBox[2] + other.mX + other.mBox[0]
					&& top < object.mY + bottom && object.mY + box[1] < other.mBox[3] + other.mBox[1] + other.mY
					&& bottom + object.mLastY <= other.mLastY + other.mBox[1] + 0.01f)
				{
					object.mY = top - bottom;
					if (ride)
					{
						object.mRiding = &other;
						other.mRider = &object;
					}
					return true;
				}
			}
			return false;
		};
		if (platform(true))
			return true;
		if (bottom + object.mLastY <= rowTop && object.mLastY < object.mY)
		{
			if (nullptr == mMainLayer || row < 0 || row >= int(mMainLayer->mHeight))
				return false;
			const int left = int(object.mX + box[0]);
			const int columns = int(box[2] + 32.0f - 1.0f) / MAP_TILE_SIZE;
			const int last = int(object.mX + box[0] + box[2] - 1.0f) / MAP_TILE_SIZE;
			for (int n = 0; n <= columns; ++n)
			{
				const int column = (n < columns) ? (left + n * MAP_TILE_SIZE) / MAP_TILE_SIZE : last;
				if (tileSides(column, row) & SIDE_FLOOR)
				{
					object.mY = float(row * MAP_TILE_SIZE - int(bottom));
					return true;
				}
			}
		}
		return platform(false);
	}

	int32 ObjectWorld::getTileSides(float x, float y) const
	{
		if (nullptr == mMainLayer || nullptr == mMainTiles)
			return 0;
		const float tileX = x * (1.0f / float(MAP_TILE_SIZE));
		const float tileY = y * (1.0f / float(MAP_TILE_SIZE));
		if (tileX < 0.0f || tileX >= float(mMainLayer->mWidth) || tileY < 0.0f || tileY >= float(mMainLayer->mHeight))
			return 0;
		const size_t tile = mMainLayer->mTiles[size_t(tileY) * mMainLayer->mWidth + size_t(tileX)];
		return (tile < mMainTiles->mFrames.size()) ? mMainTiles->mFrames[tile].mProperty : 0;
	}

	void ObjectWorld::walkPath(GameObject& object, float speed)
	{
		if (nullptr == object.mMapObject || nullptr == mMap)
			return;
		const ObjectPath& path = mPaths[size_t(object.mMapObject - mMap->mObjects.data())];
		if (path.mSegments == 0)
			return;
		const float target = path.mPoints[size_t(object.mPathPosition)].mX;
		const bool left = target <= object.mX;
		object.mX += left ? -speed : speed;
		object.mMirrored = !left;
		if (left ? object.mX <= target : object.mX >= target)
		{
			object.mPathPosition += 1.0f;
			if (object.mPathPosition >= float(path.mSegments))
				object.mPathPosition = 0.0f;
		}
	}

	const ObjectPath* ObjectWorld::findPath(const GameObject& object) const
	{
		if (nullptr == object.mMapObject || nullptr == mMap)
			return nullptr;
		return &mPaths[size_t(object.mMapObject - mMap->mObjects.data())];
	}

	bool ObjectWorld::isBoxInView(const GameObject& object) const
	{
		const auto& box = object.mBox;
		const float left = object.mX + box[0];
		const float top = object.mY + box[1];
		return mCameraX <= left + box[2] && left <= float(mViewWidth) + mCameraX && mCameraY <= top + box[3]
			&& top <= float(mViewHeight) + mCameraY;
	}

	void ObjectWorld::moveAlongPath(GameObject& object, float speed)
	{
		if (nullptr == object.mMapObject || nullptr == mMap)
			return;
		const ObjectPath& path = mPaths[size_t(object.mMapObject - mMap->mObjects.data())];
		if (path.mSegments == 0 || path.mLength <= 0.0f)
			return;
		const int segment = int(object.mPathPosition);
		const float t = object.mPathPosition - float(segment);
		const MapPoint* p = &path.mPoints[size_t(segment)];
		const float lastX = object.mX;
		object.mX = catmullRom(p[0].mX, p[1].mX, p[2].mX, p[3].mX, t);
		object.mY = catmullRom(p[0].mY, p[1].mY, p[2].mY, p[3].mY, t);
		if (object.mX > lastX)
			object.mMirrored = true;
		else if (object.mX < lastX)
			object.mMirrored = false;
		object.mPathPosition += speed / path.mLength * float(path.mSegments);
		while (object.mPathPosition >= float(path.mSegments))
			object.mPathPosition -= float(path.mSegments);
	}

	GameObject* ObjectWorld::findOverlap(const GameObject& object, uint32 lists, const GameObject* after)
	{
		const auto& box = object.mBox;
		bool past = nullptr == after;
		for (GameObject* listedOther : listed(lists))
		{
			GameObject& other = *listedOther;
			if (!past)
			{
				past = &other == after;
				continue;
			}
			if (&other == &object)
				continue;
			const auto& o = other.mBox;
			if (other.mX + o[0] < object.mX + box[0] + box[2] && object.mX + box[0] < other.mX + o[0] + o[2]
				&& other.mY + o[1] < object.mY + box[1] + box[3] && object.mY + box[1] < other.mY + o[1] + o[3])
				return &other;
		}
		return nullptr;
	}

	void ObjectWorld::setBox(GameObject& object, float left, float top, float width, float height, uint32 lists)
	{
		// Other lists: it leaves the old ones (0x421bd0, which also clears the box just set, as the game) and joins these
		// last
		static uint32 joined = 0;
		object.mBox = { left, top, width, height };
		if (object.mBoxLists != 0)
		{
			if (object.mBoxLists == lists)
				return;
			object.mBox = {};
		}
		object.mBoxLists = lists;
		object.mJoined = ++joined;
	}

	std::vector<GameObject*> ObjectWorld::listed(uint32 lists)
	{
		std::vector<GameObject*> objects;
		for (GameObject& object : mObjects)
			if (object.mBoxLists & lists)
				objects.push_back(&object);
		std::sort(objects.begin(), objects.end(), [](const GameObject* a, const GameObject* b) { return a->mJoined < b->mJoined; });
		return objects;
	}

	bool ObjectWorld::animate(GameObject& object, float first, float count, float speed)
	{
		const float end = first + count;
		if (object.mFrame < first || object.mFrame >= end)
			object.mFrame = first;
		object.mFrame += speed;
		if (object.mFrame < end)
			return false;
		while (object.mFrame >= end)
			object.mFrame -= count;
		return true;
	}

}
