/*
*	Pizza Panic's objects as the game runs them: made from the map's objects at its start (`Map_Begin`) or by other
*	objects (`Obj_Create`), kept in one list in drawing order (`Obj_Insert`: by the type's order, the last made first
*	among equals), each tick run in that order (`Obj_UpdateAll`; the dead removed after their tick), then drawn in that
*	order (`Obj_DrawAll`: the frame when visible, then the type's own drawing). A type's function gets three messages:
*	made (0), a tick (1), drawn (2); here a Behaviour (ObjectBehaviours.cpp) with a function per message, by type name.
*	A level's decors are drawn by its `_DrawDecors` object. After the objects' ticks the camera follows the player
*	(`Game_Tick`) and is kept in the Main layer (`Camera_Set`).
*
*	  ObjectWorld world;
*	  world.begin(map, level, 640, 480, loadSheet);
*	  world.setButtons(held, pressed);			// BUTTON_LEFT …, the frame's
*	  for (uint32 n = 0; n < ticks; ++n)
*	      world.tick();
*	  world.draw(image, loadSheet, int(world.getCameraX()), int(world.getCameraY()));
*	  drawLevelHud(world, image, loadSheet, int(world.getCameraX()), int(world.getCameraY()));		// a level's
*/

#pragma once

#include "pizzapanic/formats/GfxImage.h"
#include "pizzapanic/formats/MapFile.h"
#include "pizzapanic/formats/SettingsFile.h"
#include "pizzapanic/game/MapView.h"
#include "pizzapanic/game/ObjectTypes.h"
#include "hanatoka/Hanahanu.h"
#include "hanahanu/core/Framebuffer.h"

#include <array>
#include <climits>
#include <functional>
#include <list>
#include <span>
#include <string>
#include <string_view>
#include <vector>


namespace hanatoka::pizzapanic
{

	inline constexpr size_t MAX_OBJECTS = 512;		// Obj_Create's pool
	inline constexpr const char* SPRITES_GFX = "Graphics/Sprites.gfx";		// the sheet most types draw from (0x8fc638)
	inline constexpr const char* SYSTEM_GFX = "Graphics/System.gfx";		// the fonts, the HUD, the fade (0x903308)

	// The buttons (Game_ViewDraw's 0x915208 held, 0x9149ec pressed): the keys from the settings, by default the cursor
	// keys, shift, control and space
	inline constexpr uint32 BUTTON_LEFT = 1;
	inline constexpr uint32 BUTTON_RIGHT = 2;
	inline constexpr uint32 BUTTON_UP = 4;
	inline constexpr uint32 BUTTON_DOWN = 8;
	inline constexpr uint32 BUTTON_SHIFT = 16;
	inline constexpr uint32 BUTTON_CONTROL = 32;
	inline constexpr uint32 BUTTON_SPACE = 64;
	// Not buttons but keys the menus and panels read (0x41dc30): Enter, Escape
	inline constexpr uint32 BUTTON_ENTER = 128;
	inline constexpr uint32 BUTTON_ESCAPE = 256;
	inline constexpr char KEY_OTHER = '\x01';			// a key typed that is no character (a cursor key, shift …)

	// A tile's sides (its tile set frame's CTBL value, GfxFrame::mProperty) and an object's (+0x5c, 4 from Obj_Create)
	inline constexpr int32 SIDE_WALLS = 1;
	inline constexpr int32 SIDE_FLOOR = 2;			// landed on from above
	inline constexpr int32 SIDE_CEILING = 4;		// tiles: hit from below; objects: landed on from above

	struct Behaviour;

	// A _WaterSplash's droplet (0x903678 …: 32 splashes of 25, the slots taken round, 0x911e98)
	struct Droplet
	{
		float mX = 0.0f;
		float mY = 0.0f;
		float mSpeedX = 0.0f;
		float mSpeedY = 0.0f;
		float mFrame = 0.0f;
	};
	using Splash = std::array<Droplet, 25>;
	inline constexpr size_t MAX_SPLASHES = 32;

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
		float mLastX = 0.0f;						// +0xa0 … +0xac: the position and speed before this tick (Obj_UpdateAll)
		float mLastY = 0.0f;
		float mLastSpeedX = 0.0f;
		float mLastSpeedY = 0.0f;
		GameObject* mRiding = nullptr;				// +0x6c: the platform landed on this tick (hitFloor)
		GameObject* mRider = nullptr;				// +0x70: a platform's: what landed on it (hitFloor; its function clears it)
		float mPathPosition = 0.0f;					// +0x78: along the map object's path, in segments
		float mSpeedX = 0.0f;						// +0x98, +0x9c
		float mSpeedY = 0.0f;
		std::array<float, 16> mVars {};				// +0xc8 + 4n: the type's own (each behaviour names its own)
		std::array<float, 4> mBox {};				// +0xb4: left, top (from the position), width, height
		uint32 mBoxLists = 0;						// +0xb0: the collision lists the box is in (bits)
		uint32 mJoined = 0;							// when it joined them: the lists keep that order (Obj_SetBox's arrays)
		int32 mSides = SIDE_CEILING;				// +0x5c: in list 16, a platform landed on from above
		int32 mDelay = 0;							// +0x20: ticks before its first (counted down instead; its frame not drawn)
		mutable int32 mFlash = 0;					// +0x2c: drawn flashing while above 0 (Obj_UpdateAll counts it down to 1, Obj_DrawAll clears 1)
		float mPrevX = 0.0f;						// Hanatoka's smooth motion: the place at the last tick's start (made since: none)
		float mPrevY = 0.0f;
		bool mHasPrev = false;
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

	// A type's function: made, a tick, drawn (after its frame), drawn over the map (message 1024, Level_DrawHud: the
	// current customer's bubble, the pizza delivered, the receipt); any of them null
	struct Behaviour
	{
		const char* mName;
		void (*mCreate)(ObjectWorld& world, GameObject& object);
		void (*mTick)(ObjectWorld& world, GameObject& object);
		void (*mDraw)(const ObjectWorld& world, const GameObject& object, const DrawContext& context);
		void (*mOverlay)(const ObjectWorld& world, const GameObject& object, const DrawContext& context) = nullptr;
	};

	// A level's deliveries (Level_Begin resets them): the customers (DropOffPoint) served one after another by their
	// map object's first int (0, 1, …); each pays tip coins, the exit opens once every one is served
	struct LevelState
	{
		int32 mNumber = 0;							// 0x433b98: the level's slot (Level01: 1): the world map's marker, or from the map's name (-map=)
		bool mRace = false;							// g_race (0x8fc884): a Race* map, no customers
		int32 mDropOffs = 0;						// 0x911dd4: customers left
		int32 mDelivered = 0;						// 0x911dd8
		int32 mTips = 0;							// 0x911de0: the tip coins taken
		int32 mTipsNeeded = 0;						// 0x911ddc: 3 a customer
		int32 mTipsPending = 0;						// 0x911e5c: counted into mTips one every 25 ticks (0x911e60)
		int32 mTipsTimer = 0;
		int32 mTipsBlink = 0;						// 0x911dc4: the HUD's tips blink while above 0
		int32 mCustomer = 0;						// 0x911de8: the current customer's number (−1 between two)
		int32 mLastCustomer = 0;					// 0x911dec
		int32 mBonusCoins = 0;						// 0x8fc6d8: the next receipt's coins
		bool mSlowCoins = false;					// 0x911de4: thrown slower (a customer whose third int is 1)
		int32 mHold = 0;							// 0x8fea10: ticks the skater can't steer nor jump (a delivery)
		int32 mSpeedUp = 0;							// 0x90fd58: ticks the skater leans three times as far (a SpeedUp taken)
		int32 mSafe = 0;							// 0x9032ec: ticks the skater can't be hurt (250 after a hurt, while held)
		bool mDelivering = false;					// 0x911df0: the HUD's last pizza and the arrow hidden
		float mLookX = 0.0f;						// 0x911df4, 0x911df8: the camera looks there (0: at the player)
		float mLookY = 0.0f;
		float mLookTicks = 1000.0f;					// 0x911dfc: the camera eased over 200 ticks
		float mLookCameraY = 0.0f;					// 0x911e00
		int32 mArrowX = 0;							// 0x911e90, 0x911e94: the HUD's arrow points there (0: none)
		int32 mArrowY = 0;
		bool mExitReached = false;					// 0x8fc6fc: the level ends
		const GameObject* mCurrent = nullptr;		// 0x90fd5c: the current customer (its bubble)
		const GameObject* mPizza = nullptr;			// 0x8fc87c: the _DeliveredPizza
		const GameObject* mReceipt = nullptr;		// 0x9032f8: the _Reciept
		int32 mCoinsInLevel = 0;					// g_coinsInLevel (0x8fc888): Main's coin tiles at the start
		// The message at the screen's bottom (Level_ShowMessage 0x4035c0): its text (0x90e3fc), the ticks it stays
		// (0x8fc8ac; −1: none), the ticks before it (0x90359c), its slide 0 … 1 up, 1 … 2 down (0x903598)
		std::string mMessage;
		int32 mMessageTicks = -1;
		int32 mMessageDelay = 0;
		float mMessageSlide = 0.0f;
		bool mAllCoinsShown = false;				// 0x911e44: text 49 shown
		bool mChiliChime = false;					// 0x911e48, 0x911e4c: MapBonus once the message's wait is over
		bool mLastPizzaChime = false;
		std::string mPlayerText;					// 0x90333c: over the skater, blinking, while mPlayerTextTicks (0x911e3c)
		int32 mPlayerTextTicks = 0;
		// Where the skater comes back after falling into the subway (0x908188, 0x908184): the last floor landed on
		float mReturnX = 0.0f;
		float mReturnY = 0.0f;

		// A race: the coins for its stars (0x903670, 0x9032f0, 0x8fc88c: the world map's Race marker's second to fourth
		// ints); hit (the skater's +0x104, +0x10c, +0x108): it falls through the floors, smoking, back to the world map
		// after 450 ticks; its end reached once (the profile's 0x8fc8b4: isRaceDone)
		std::array<int32, 3> mStarCoins {};
		bool mRaceHit = false;
		int32 mRaceHitTicks = 0;
		int32 mRaceSmoke = 25;
		int32 mBestCoins = 0;						// 0x9081d4: the best before this run (the profile's, at the race's end)
		// The race's end panel (Level_SetDone 0x4028f0, Race_EndPanel 0x402980) while mDone (g_levelDone): its ticks
		// (0x8fc824; its first skipped: 0x908180), its parts' places eased in (the title 0x8fc848, the count 0x8fc84c,
		// the coin 0x8fc83c, the lines 0x8fc840, the stars 0x8fc850, the labels 0x8fc854), the coins counted up
		// (0x90358c) and the last whole count (0x8fc6c4)
		bool mDone = false;
		bool mPanelFresh = false;
		int32 mPanelTicks = 0;
		float mPanelTitleX = 0.0f;
		float mPanelCountX = 0.0f;
		float mPanelCoinX = 0.0f;
		float mPanelLinesX = 0.0f;
		float mPanelStarsX = 0.0f;
		float mPanelLabelsX = 0.0f;
		float mPanelCount = 0.0f;
		int32 mPanelShown = 0;
		const GameObject* mStar = nullptr;			// 0x90fd3c: the last _StarParticles (drawn again over the panel)
		// The start panel (Level_StartPanel 0x411580, reset by Level_Begin's 0x411560) once the fade is over, until the
		// level is done: its ticks (0x90e50c) to 750, then over (0x9115b0); its pieces eased in over 75 ticks and out
		// over the last 75: the left one 0 … 320 (0x90fd54), the right one 330 … 0 (0x90fd50), the line 250 … 0 below
		// the middle (0x8fc6b4)
		int32 mStartTicks = 0;
		bool mStartOver = false;
		float mStartLeft = 0.0f;
		float mStartRight = 0.0f;
		float mStartLine = 0.0f;

		void showMessage(std::string_view text, int32 ticks, int32 delay)
		{
			mMessage = text;
			mMessageTicks = ticks;
			mMessageDelay = delay;
			mMessageSlide = 0.0f;
		}
	};

	// The world map's state (Level_Begin state 1 resets it): the markers shown (their tiles' centres: the skater's walk
	// stops at them), the skater's tile, where it stopped, the keys' walk (0x911e80 set by a key: the marker under the
	// skater names itself 50 ticks later), the star total
	struct WorldMapState
	{
		std::vector<std::pair<float, float>> mMarkerTiles;	// 0x9115b4, 0x9119b0 (0x8fc6e0 of them)
		float mSkaterTileX = 0.0f;					// 0x911e6c, 0x911e70
		float mSkaterTileY = 0.0f;
		bool mStopped = false;						// 0x911e88: the skater stood still at mStopX, mStopY (0x911e74, 0x911e78)
		int32 mStopX = 0;
		int32 mStopY = 0;
		bool mKeyWalk = false;						// 0x911e80
		int32 mKeyTicks = 0;						// 0x911e7c: −50 at a key's walk, + 1 a tick
		int32 mInputWait = 0;						// 0x911e84: ticks the keys aren't read
		int32 mStars = 0;							// 0x911db4: the profile's stars (Profiles_Draw's the same)
		int32 mMostStars = 0;						// 0x911db0: 4 a slot opened
		int32 mHint = -1;							// 0x433be0: the MapObject whose text stays shown (its number; −1 none)
		float mAnchorX = 0.0f;						// 0x433bd8, 0x433bdc: the mouse at a key's walk; 4 pixels off, the
		float mAnchorY = 0.0f;						// mouse names things again (mKeyWalk cleared)
		bool mClickWalk = false;					// 0x911e8c: a click's walk; the marker it stops on is chosen
		int32 mObstacles = 0;						// 0x9002d8: the MapObjects numbered as made (the profile's mObstacles)
		int32 mCages = 0;							// 0x911dc8: the cats' cages numbered
		int32 mNextCat = 0;							// 0x911dcc: the next MapCat's name (text 52 + it)
		mutable bool mStarBlink = false;			// 0x911e40: a stars obstacle named: the HUD's star blinks
	};

	// The menus' (Game_Tick's states 2-6, 8, 9: Menus.cpp): the name typed (0x90332c, into 0x90e4fc; 0x903328 the
	// length last checked), the profiles screen's clear asked (0x903464), the ticks the mouse stayed put there
	// (0x911ea4, at 0x911ea8, 0x911eac), the options' slider held (0x911eb0: 1 music, 2 effects); kept across maps: no
	// settings.bin read (0x911e18: Play names the first profile), the help screen leads to the shop (0x911e20: a new
	// profile), the shop's first visit (0x911e24)
	// Cheats_Update (0x416720), in a level and on the world map: the keys pressed kept (64), a word typed at their end
	// toggles a cheat (each kept for the rest of the run): SKATE every world map marker and obstacle shown and open (and
	// the world map again), SLIPPERY never hurt, SPEEDUP always sped up, SKIP a level's tips met and to the shop; any
	// of them also opens every obstacle (g_cheated). As the game's, P pauses first (Pause_Update, the input cleared), so
	// the words with a P never get through
	// Sys_Random (0x41e090): the game's random numbers in [0, 1), a lagged Fibonacci generator (17 pairs of dwords, the
	// pairs' words rotated by 13 and 5 and added to another pair's; the result a double's mantissa); seeded by 0x41dfd0
	// (WinMain: 0.7, then the clock's milliseconds)
	class GameRandom
	{
	public:
		explicit GameRandom(double seed = 0.7)			{ setSeed(seed); }
		void setSeed(double seed);
		double next();

	private:
		std::array<uint32, 34> mState {};			// 0x9129b8
		int32 mFirst = 0;							// 0x912a44
		int32 mSecond = 10;							// 0x912a48
	};

	// The shop's (Shop.cpp; _Shop's create resets it)
	struct ShopState
	{
		int32 mPhase = 0;					// 0x8fc6f4: 0 the shutter opening, 1 open, 3 the wipe out
		int32 mServed = 0;					// 0x8fc880: ticks since the skater threw its last tip (past 250 the summary)
		bool mLeft = false;					// 0x903448
		int32 mSkater = 0;					// 0x903440: the skater 0 rolling in, 1 to leave, 2 rolling out
		float mWipe = 0.0f;					// 0x9032e4
		int32 mCover = 640;					// +0x38
		int32 mTicks = 0;					// +0x3c
		std::array<int32, 2> mClicked {};	// +0x108, +0x10c: the tips and pickups counted last clicked
		std::array<int32, 20> mPickupLooks {};	// 0x911560: the pickups' frames, 195-206
		int32 mChefChannel = -1;			// 0x433c00
	};

	struct CheatState
	{
		std::array<char, 64> mKeys {};				// 0x8fc648, 0x90330c the next
		uint32 mNext = 0;
		bool mCheated = false;						// 0x911e04
		bool mShowAll = false;						// 0x911e08: SKATE
		bool mSlippery = false;						// 0x911e0c
		bool mSpeedUp = false;						// 0x911e10
	};

	struct MenuState
	{
		bool mSplash = false;						// Hanatoka's splash shown after the loading screen (the game draws it)
		int32 mAspect = 0;							// Hanatoka's widescreen (settings.json's Enhancements.AspectRatio): 0 4:3, 1 16:9, 2 Auto (the window's)
		int32 mFrameRate = 60;						// Hanatoka's frame rate cap (settings.json's Window.FrameRate): 60 … 240, 0 none
		bool mTyping = false;
		std::string mTyped;
		size_t mTypedChecked = 0;
		bool mConfirmClear = false;
		int32 mStill = 0;
		float mStillX = 0.0f;
		float mStillY = 0.0f;
		int32 mSlider = 0;
		size_t mProfile = 0;						// the profile the screen acts on (0x911dc0 while it is hovered)
		bool mFirstRun = false;
		bool mHelpToShop = false;
		bool mShopFirst = false;
		bool mQuit = false;							// 0x41e130: the game asked to end
		// The pause (Pause_Update 0x415dd0) in a level or on the world map: g_paused (0x434a70: the ticks run only the
		// pause and the fade; Map_Started clears it), its menu shown (0x903488), the item lit (0x903474), the mouse's
		// last place (0x91244c, 0x912450: a hover lights an item only when it moved); the music × 3 of 7 while shown
		bool mPaused = false;
		bool mPauseMenu = false;
		int32 mPauseItem = 0;
		float mPauseMouseX = -1.0f;
		float mPauseMouseY = -1.0f;
		int32 mMusicScale = 7;
	};

	// 0x433bcc: the delivery's rating, only ever 3 in 1.02 (the pizza's frame 15 − it, the receipt's lines, 5 coins at 3)
	inline constexpr int32 DELIVERY_RATING = 3;

	// The objects' sound calls as the game's (Snd_*): FMOD's frequency (Hz), volume (0 … 255) and pan (0 … 255, 128 the
	// middle), each −1 for the sample's own; a channel back (−1: none). The game plays them (GameSounds.h); without one
	// (the tests, the tool) they're silent
	class SoundOut
	{
	public:
		virtual ~SoundOut() = default;
		// single false (Snd_PlayFree, Snd_PlayEx): on a new channel, the values set; true (Snd_Play, Snd_PlayTuned): a single
		// sample's group's last play stopped first and the values set, other samples played plain
		virtual int32 play(std::string_view sample, bool single, int32 frequency, int32 volume, int32 pan) = 0;
		virtual void stop(int32 channel) = 0;
		virtual void setVolume(int32 channel, int32 volume) = 0;
		virtual void setFrequency(int32 channel, int32 frequency) = 0;
	};

	// The looping sounds a level keeps going (0x9032bc: Snd_ResetLoops' order), each at its nearest maker's distance
	enum class SoundLoop { Saw, Drill, Car, Mower, Bee, Plane, Cart, Suitcase, Fountain, Count };

	// g_gameState (0x9032e0), by the map's name (0x4168b0, from Level_Begin): any map not named here is a level
	enum class GameState { Level, Map, Loading, Trial, Title, Options, Profiles, Shop, Help, End, Hanatoka };	// Hanatoka: the splash (ours)
	GameState gameStateFor(std::string_view mapName);

	// A done level's stars (the world map's): a race its own, else 1 and one each for all its tips, its chili and all
	// its coins
	int32 levelStars(const SettingsProfile& profile, size_t slot);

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

		// The frame's buttons: held, and pressed this frame (seen by the frame's first tick only)
		void setButtons(uint32 held, uint32 pressed)	{ mHeld = held; mPressed = pressed; }
		uint32 getHeld() const							{ return mHeld; }
		uint32 getPressed() const						{ return mPressed; }
		// The mouse in the view (0x912878, 0x91287c) and the left button pressed this frame (View_MousePressed: seen by
		// the frame's first tick only)
		void setMouse(float x, float y, bool pressed, bool held = false)	{ mMouseX = x; mMouseY = y; mMousePressed = pressed; mMouseHeld = held; }
		float getMouseX() const							{ return mMouseX; }
		float getMouseY() const							{ return mMouseY; }
		bool isMousePressed() const						{ return mMousePressed; }
		bool isMouseHeld() const						{ return mMouseHeld; }		// View_MouseHeld
		// Input_MouseDelta (0x41db60): the held mouse's motion this frame (cleared after the first tick); the right button
		void setMouseMotion(int32 deltaX, bool rightHeld)	{ mMouseDeltaX = deltaX; mMouseRightHeld = rightHeld; }
		int32 getMouseDeltaX() const					{ return mMouseDeltaX; }
		bool isMouseRightHeld() const					{ return mMouseRightHeld; }		// View_MouseRightHeld
		// Mouse_Capture (0x41da90): the mouse held (the cursor hidden, its motion read) in a level and the shop
		void setMouseCaptured(bool captured)			{ mMouseCaptured = captured; }
		bool isMouseCaptured() const					{ return mMouseCaptured; }
		// The keys typed this frame as characters, Enter '\r', Escape '\x1b', backspace '\b', any other key KEY_OTHER (the
		// name typing's and the cheats'; seen by the frame's first tick only)
		void setTyped(std::string typed)				{ mTyped = std::move(typed); }
		const std::string& getTyped() const				{ return mTyped; }
		// View_MouseInRect (0x419ba0): the mouse inside the view's rectangle
		bool isMouseIn(float x, float y, float width, float height) const
		{
			return mMouseX >= x && mMouseX < x + width && mMouseY >= y && mMouseY < y + height;
		}

		// One tick: every object's (Obj_UpdateAll), then the camera following the player and a level's update range
		// round it (Game_Tick), the camera kept in Main (Camera_Set)
		void tick();

		// The camera (g_cameraX, 0x913990: the view's top left in the map); fixed: it doesn't follow the player (the
		// tool's render)
		void setCamera(float x, float y, bool fixed = false);
		// Hanatoka's smooth motion: the camera and every object moved to their places between the last tick's start and
		// now by alpha (0 … 1: the time step's leftover, so drawn up to a tick late); a jump past 64 pixels (a teleport, a
		// new map) not blended. unblend puts the tick's places back; a tick unblends first
		void blend(float alpha);
		void unblend();
		float getCameraX() const						{ return mCameraX; }
		float getCameraY() const						{ return mCameraY; }
		int getViewWidth() const						{ return mViewWidth; }
		int getViewHeight() const						{ return mViewHeight; }

		// The word list's texts (Words_Get 0x4020b0: past its end, or none, empty)
		void setWords(const std::vector<std::string>* words)	{ mWords = words; }
		std::string_view getWord(size_t n) const		{ return (nullptr != mWords && n < mWords->size()) ? std::string_view((*mWords)[n]) : std::string_view(); }

		// The sounds (none: silent); the samples by name (Sound.h's SOUND_SAMPLES)
		void setSoundOut(SoundOut* out)					{ mSoundOut = out; }
		// Snd_PlayFree, Snd_PlayEx
		int32 playSound(std::string_view sample, int32 frequency = -1, int32 volume = -1, int32 pan = -1);
		// Snd_Play, Snd_PlayTuned
		int32 playSingle(std::string_view sample, int32 frequency = -1, int32 volume = -1, int32 pan = -1);
		void stopSound(int32 channel)					{ if (nullptr != mSoundOut && channel >= 0) mSoundOut->stop(channel); }
		void setSoundVolume(int32 channel, int32 volume)	{ if (nullptr != mSoundOut && channel >= 0) mSoundOut->setVolume(channel, volume); }
		void setSoundFrequency(int32 channel, int32 frequency)	{ if (nullptr != mSoundOut && channel >= 0) mSoundOut->setFrequency(channel, frequency); }
		// 0x4022e0: an effect's volume at a map place: 255 less half its distance from a point 0.3 of the way from the
		// player to it across, at the player's height; 0 from 510
		int32 soundVolume(float x, float y) const;
		// 0x402340: base − 1 + a random 0 … spread
		int32 soundFrequency(int32 base, int32 spread)	{ return int32(random() * float(spread)) - 1 + base; }
		// Snd_KeepNearest (0x4022b0): a looping sound's maker this far away this tick (the nearest kept)
		void keepLoopNear(SoundLoop loop, float distance);
		// Snd_ResetLoops (0x402160): the loops stopped, none near; Snd_MuteLoops (0x402100): their volumes 0, the train's
		// and the skater's roll stopped
		void resetLoops();
		void muteLoops();
		// The skater's rolling sound's channel (0x433b90), the train's (0x433b94)
		int32& rollChannel()							{ return mRollChannel; }

		// The map's state (gameStateFor; Level when not set)
		void setGameState(GameState state)				{ mGameState = state; }
		GameState getGameState() const					{ return mGameState; }
		// The map's name (the maps list's current entry, 0x9141a0: the pause's restart goes to it again)
		void setMapName(std::string name)				{ mMapName = std::move(name); }
		const std::string& getMapName() const			{ return mMapName; }

		// Game_LeaveMap (0x402390): the loops muted, the screen faded out (a 20 × 15 grid of System.gfx's frames 483 …
		// 459, each cell later by its place); then Fade_Update (0x402550) has the map switched to (takePendingMap: the
		// game calls begin, which the fade outlasts) and fades in. A level's result kept in the profile first; to the world
		// map with every level done (and the score not 0, the end not seen yet) to `End` instead
		void leaveMap(std::string_view next);
		std::string takePendingMap()					{ return std::exchange(mPendingMap, std::string()); }
		bool isFading() const							{ return mFadeState != 0; }
		// 0x8fc6b8: the last fade over (every cell at its end); cleared by a fade's start and its switch
		bool isFadeOver() const							{ return mFadeOver; }
		// 0x4027d0, over everything: its 20 × 15 cells from originX (a wider image's sides the edge columns' cells)
		void drawFade(Framebuffer& image, const SheetLoader& sheets, int originX = 0) const;
		int fadeCell(int column, int row) const;		// a cell's System.gfx frame (459 … 483; columns past the 20 as the edges'), −1 no fade
		// Music_Play's tune (0-14) asked for since the last call (−1: none): a map's on its begin (by its name, set when
		// the fade out ends: 0x433bd0), then the state's when the fade in ends
		int32 takeTune()								{ return std::exchange(mTune, -1); }
		void playTune(int32 tune)						{ mTune = tune; }		// Music_Play

		// Obj_DrawAll
		// The objects whose type's draw order is in from … to (all by default)
		void draw(Framebuffer& image, const SheetLoader& sheets, int cameraX, int cameraY, int32 fromOrder = INT32_MIN,
			int32 toOrder = INT32_MAX) const;

		const std::list<GameObject>& getObjects() const	{ return mObjects; }
		uint32 getTickCount() const						{ return mTickCount; }
		// g_player: the Skater (its function sets it when made)
		const GameObject* getPlayer() const				{ return mPlayer; }
		void setPlayer(const GameObject* player)		{ mPlayer = player; }

		// 0x402360: the object's x inside the level's update range (the camera's x kept in Main, −128 … +768)
		bool isInUpdateRange(const GameObject& object) const	{ return object.mX > mUpdateMin && object.mX < mUpdateMax; }

		// 0x41e090: a random number in [0, 1)
		float random()									{ return float(mRandom.next()); }
		void seedRandom(double seed)					{ mRandom.setSeed(seed); }

		// Main's working copy (Map_Begin copies the layer; the coins taken are cleared from it): drawn instead of the map's
		const MapLayer* getMainLayer() const			{ return mMainLayer; }
		// 0x423390 Map_TileAt, 0x4232f0 Map_SetTile: Main's working tile at a map pixel (outside the layer: 0, not set)
		uint16 getTileAt(float x, float y) const;
		void setTileAt(float x, float y, uint16 tile);
		// A level's `Subway` layer (0x90fd64): scrolled by the train (its +0x1c set, not by the camera), its x scroll
		const MapLayer* getSubway() const				{ return mSubway; }
		float getSubwayX() const						{ return mSubwayX; }
		// A tile set's frame remap (0x4c): Tiles2's tile 1 (the water) cycles through frames 1-16 in a level
		std::span<const uint16> getTileRemap(std::string_view tileSet) const
		{
			return (mLevel && tileSet == "TileSets/Tiles2.gfx") ? std::span<const uint16>(mWaterRemap) : std::span<const uint16>();
		}

		// g_coins (0x9081b0): the coins taken in the level; the score (the profile's, 0x8fc890); the next _ScorePopup's
		// value (0x9081b4), added to the score when it is made
		uint32 getCoins() const							{ return mCoins; }
		void addCoin()									{ ++mCoins; }
		int32 getScore() const							{ return getProfile().mValues[VALUE_SCORE]; }
		void addScore(int32 points)						{ getProfile().mValues[VALUE_SCORE] += points; }
		int32 getPopupValue() const						{ return mPopupValue; }
		void setPopupValue(int32 points)				{ mPopupValue = points; }
		// 0x908194: the next _ScorePopup hidden and not scored (set by a tip coin taken, cleared by a coin and a popup)
		bool isPopupHidden() const						{ return mPopupHidden; }
		void setPopupHidden(bool hidden)				{ mPopupHidden = hidden; }
		// The next _EnemySmoke's points (0x90b1b8; −1: none shown nor scored)
		int32 getSmokePoints() const					{ return mSmokePoints; }
		void setSmokePoints(int32 points)				{ mSmokePoints = points; }
		// 0x90817c: the level's chili taken (the end panel counts it)
		bool isChiliTaken() const						{ return mChiliTaken; }
		void setChiliTaken()							{ mChiliTaken = true; }
		// The settings and saves (settings.bin), the profile in use (0x911dc0, not saved); a level's result kept in it
		// (Level_Begin, Game_LeaveMap, a race's end), the game writes them at exit
		SettingsFile& getSettings()						{ return mSettings; }
		const SettingsFile& getSettings() const		{ return mSettings; }
		// Picking it (the profiles screen, 0x4126c0): its states seen as they are; a new one (no score) with the hint
		void setProfile(size_t profile);
		SettingsProfile& getProfile()					{ return mSettings.mProfiles[mProfile]; }
		const SettingsProfile& getProfile() const		{ return mSettings.mProfiles[mProfile]; }
		// The level's value in a profile table (the level's slot, mNumber, kept inside the table)
		int32& levelValue(SettingsLevelTable table)		{ return getProfile().mLevels[table][size_t(mLevelState.mNumber) % SETTINGS_LEVEL_SLOTS]; }
		// 0x9081e8: the levels' states as last seen on the world map (copied when a profile is picked, not saved): a
		// marker linked to a level done since appears blinking, then is seen
		int32& seenState(int32 slot)					{ return mSeen[size_t(slot) % SETTINGS_LEVEL_SLOTS]; }
		// 0x911e28: the first level's marker blinks text 20 (a new profile's, until a level past the first begins)
		bool isMapHint() const							{ return mMapHint; }
		ShopState& getShop()							{ return mShop; }
		const ShopState& getShop() const				{ return mShop; }
		WorldMapState& getWorldMap()					{ return mWorldMap; }
		const WorldMapState& getWorldMap() const		{ return mWorldMap; }
		MenuState& getMenu()							{ return mMenu; }
		const CheatState& getCheats() const				{ return mCheats; }
		// Widescreen: where the HUD's left and right edges are from the game's view's (−its left in the image, the image's
		// extra width less that), for what flies to the HUD
		void setHudShift(int left, int right)			{ mHudLeft = left; mHudRight = right; }
		int getHudLeft() const							{ return mHudLeft; }
		int getHudRight() const							{ return mHudRight; }
		CheatState& getCheats()							{ return mCheats; }
		const MenuState& getMenu() const				{ return mMenu; }
		// The sheets by path (begin's loader; null before)
		const GfxImage* getSheet(const std::string& path) const	{ return mSheets ? mSheets(path) : nullptr; }
		LevelState& getLevel()							{ return mLevelState; }
		const LevelState& getLevel() const				{ return mLevelState; }
		bool isLevel() const							{ return mLevel; }

		// 0x425790: the object made from the map object of that index (null: none, or not made)
		const GameObject* findMadeFrom(int32 mapObject) const;

		// The splashes' droplets; the next slot taken round (a 33rd splash takes the first's)
		Splash& takeSplash(uint32& slot)				{ slot = mNextSplash; mNextSplash = (mNextSplash + 1) % MAX_SPLASHES; return mSplashes[slot]; }
		Splash& getSplash(uint32 slot)					{ return mSplashes[slot]; }
		const Splash& getSplash(uint32 slot) const		{ return mSplashes[slot]; }

		// 0x421e50 Obj_FindOverlap (from the first): an object in the lists (bits) whose box overlaps the object's,
		// strictly, in the order they joined the list; null if none; the next one after `after` (0x421e50 with its kept
		// place)
		GameObject* findOverlap(const GameObject& object, uint32 lists, const GameObject* after = nullptr);

		// The map draws a layer from this tile set (Img_Find of a map's image)
		bool usesTileSet(std::string_view path) const;

		// Level_SetDone (0x4028f0): a race's end reached: the end panel shown (once)
		void setRaceDone();
		bool isRaceDone() const							{ return getProfile().mTable100[0] == -1; }

		// 0x423430: Main's tile at a map pixel is solid (its frame's tenth CTBL dword non-zero); outside: not
		bool isTileSolid(float x, float y) const		{ return getTileSides(x, y) != 0; }
		int32 getTileSides(float x, float y) const;		// the same tile's sides (SIDE_WALLS …)

		// The box's moves stopped by Main's tiles (by their sides) and by the platforms (list 16), the box put back
		// against what it hit: moving left (0x422120) and right (0x422440) by walls, up by ceilings (0x422750), down by
		// floors and platforms (0x422a60: riding, the platform kept in mRiding)
		bool hitLeft(GameObject& object) const;
		bool hitRight(GameObject& object) const;
		bool hitCeiling(GameObject& object) const;
		bool hitFloor(GameObject& object, bool ride);

		// 0x422e90: along the object's path at speed pixels a tick; turns the object to its motion's side
		void moveAlongPath(GameObject& object, float speed);

		// 0x423000: across (x only) towards the path's control point at the object's place on it (+0x78, round its
		// segments), speed pixels a tick, facing the way it goes; the next point once there
		void walkPath(GameObject& object, float speed);

		// 0x4256a0: the object's box inside the view
		bool isBoxInView(const GameObject& object) const;

		// The object's map object's path (null: made by the game)
		const ObjectPath* findPath(const GameObject& object) const;

		// 0x9032e8: the drill's motion, given to the next _StoneParticle
		float getStoneDrift() const						{ return mStoneDrift; }
		void setStoneDrift(float drift)					{ mStoneDrift = drift; }

		// 0x421d80: the collision box (from the position) and the lists it is in
		static void setBox(GameObject& object, float left, float top, float width, float height, uint32 lists);

		// 0x4257c0: the frame moved on by speed through count frames from first, round; true when it went round
		static bool animate(GameObject& object, float first, float count, float speed);

		void drawDecors(const DrawContext& context) const;

	private:
		int32 tileSides(int column, int row) const;		// Main's tile's; outside the layer 0
		void updateLoops();								// Snd_UpdateLoops (0x402210): one loop a tick
		void updateSubway();							// Game_Tick's: Tiles2's animation, the train's scroll and sounds
		void updateCheats();							// Cheats_Update (0x416720)
		std::vector<GameObject*> listed(uint32 lists);	// the objects in the lists, in the order they joined
		void levelMessages();							// Level_Messages (0x403600)
		void startPanel();								// Level_StartPanel (0x411580)
		void updateFade();								// Fade_Update (0x402550)
		void updateEndPanel();							// Race_EndPanel (0x402980)
		bool isFadeDone() const;						// 0x4027d0's 0x8fc6b8: every cell at the fade's end

	private:
		std::list<GameObject> mObjects;				// in drawing order
		std::vector<ObjectPath> mPaths;				// by map object
		const MapFile* mMap = nullptr;
		MapLayer mMain;								// the working copy
		const MapLayer* mMainLayer = nullptr;		// &mMain, or null without layers
		const GfxImage* mMainTiles = nullptr;
		std::vector<MapSprite> mDecors;				// by cell
		int mViewWidth = 640;
		int mViewHeight = 480;
		bool mLevel = false;
		const GameObject* mPlayer = nullptr;
		uint32 mTickCount = 0;						// g_tickCount: ticks since the map began
		uint32 mHeld = 0;
		uint32 mPressed = 0;
		float mMouseX = -1.0f;
		float mMouseY = -1.0f;
		bool mMousePressed = false;
		bool mMouseHeld = false;
		bool mMouseRightHeld = false;
		bool mMouseCaptured = false;
		int32 mMouseDeltaX = 0;
		std::string mTyped;
		MenuState mMenu;
		SheetLoader mSheets;
		float mCameraX = 0.0f;
		float mCameraY = 0.0f;
		bool mCameraFixed = false;
		float mPrevCameraX = 0.0f;					// blend's: the camera at the last tick's start (begin: none)
		float mPrevCameraY = 0.0f;
		float mPrevSubwayX = 0.0f;
		bool mHasPrevCamera = false;
		std::vector<std::pair<float, float>> mUnblended;		// blend's: the tick's places (the camera's, the subway's first); empty: not blended
		float mUpdateMin = 0.0f;					// 0x911e38, 0x8fc6bc
		float mUpdateMax = 0.0f;
		GameRandom mRandom;
		uint32 mCoins = 0;
		int32 mPopupValue = 0;
		bool mPopupHidden = false;
		int32 mSmokePoints = -1;
		bool mChiliTaken = false;
		LevelState mLevelState;
		WorldMapState mWorldMap;
		ShopState mShop;
		CheatState mCheats;
		int mHudLeft = 0;
		int mHudRight = 0;
		std::array<int32, SETTINGS_LEVEL_SLOTS> mSeen {};
		bool mMapHint = false;
		SettingsFile mSettings;
		size_t mProfile = 0;
		float mStoneDrift = 0.0f;
		std::array<Splash, MAX_SPLASHES> mSplashes {};
		uint32 mNextSplash = 0;
		SoundOut* mSoundOut = nullptr;
		const std::vector<std::string>* mWords = nullptr;
		GameState mGameState = GameState::Level;
		std::string mMapName;
		int32 mFadeState = 0;						// g_fadeState (0x911e50): 2 out, 1 in, 0 none
		float mFade = 0.0f;							// 0x911e54
		float mFadeAcross = 0.0f;					// 0x9035a0, 0x9035a8: each cell's lag by its column and row
		float mFadeDown = 0.0f;
		// g_fadeOver (0x8fc6b8); the game's starts cleared, but reaches every map through a fade, ours -map= without one
		bool mFadeOver = true;
		bool mFadeSwitched = false;					// 0x911e58: the map switched by the fade (cleared by begin)
		std::string mNextMap;						// g_nextMap
		std::string mPendingMap;
		int32 mTune = -1;
		int32 mTuneOnBegin = -1;					// 0x433bd0
		int32 mLevelTune = 0;						// 0x911dbc: the levels' tunes in turn
		std::array<int32, size_t(SoundLoop::Count)> mLoopChannels { -1, -1, -1, -1, -1, -1, -1, -1, -1 };		// 0x90b1dc (−1: not playing)
		std::array<int32, size_t(SoundLoop::Count)> mLoopNearest { 999, 999, 999, 999, 999, 999, 999, 999, 999 };		// 0x8fc690 (999: none)
		uint32 mNextLoop = 0;						// 0x8fc6f0
		int32 mRollChannel = -1;
		int32 mTrainChannel = -1;					// 0x433b94
		const MapLayer* mSubway = nullptr;
		float mSubwayX = 0.0f;
		std::array<uint16, 2> mWaterRemap { 0, 1 };
		// The train (never reset, as the game's): its ticks round 6000 (0x911e30), speed (0x90cc10), the camera's last x
		// (0x911e34), the way since the last wagon's sound (0x911db8)
		int32 mTrainTicks = 0;
		float mTrainSpeed = 0.0f;
		float mTrainCameraX = 0.0f;
		float mTrainWagon = 0.0f;
	};

	// Level_DrawHud (0x4116f0), over the map in a level: the overlays (the current customer's, the pizza's, the
	// receipt's), the score, the tips taken and needed, a pizza for each customer left, the arrow to the next one or the
	// exit, the start panel (Sprites.gfx 97, 98 and the tips needed between 209, 210; a race's 99, 100 and 208); before
	// them (Game_DrawHud) the text over the skater and the message at the bottom. The camera the drawn one; an image wider
	// than the game's view (widescreen) has the score and tips at its left edge, the pizzas at its right, the arrow, the
	// message and the start panel in its middle
	void drawLevelHud(const ObjectWorld& world, Framebuffer& image, const ObjectWorld::SheetLoader& sheets, int cameraX, int cameraY);

	// Race_DrawEndPanel (0x402d90), after the fade (Game_DrawHud): a race's end panel opening from the middle (System.gfx's
	// box 450-458 at 150, 100, 340 × 240): the title (text 11), the pickups counted up of the level's (12, 13), the best
	// (14) or a new record blinking (15), the rank (16): a star for each threshold the count reached, the thresholds below;
	// then the last _StarParticles over it
	// Game_DrawHud on the world map: once the first level (slot 2) is done, the star (MapSprites 29) and the profile's
	// stars at the top left (the image's: widescreen); the markers' names where the game's view lies (viewLeft in the image)
	void drawMapHud(const ObjectWorld& world, Framebuffer& image, const ObjectWorld::SheetLoader& sheets, int viewLeft = 0);

	void drawEndPanel(const ObjectWorld& world, Framebuffer& image, const ObjectWorld::SheetLoader& sheets);

	// The shop's shutter opening and its wipe out (Shop.cpp; the game's clip rectangle over the objects drawn after
	// `_Shop`): black over the rest, after the objects
	void drawShopCover(const ObjectWorld& world, Framebuffer& image);

	// The menus (Menus.cpp): a tick of the loading screen (to the title after 1250 ticks), the title, the options, the
	// profiles, the help and the end screen (Game_Tick, once the fade is over); their drawing (Game_DrawHud). The options'
	// full screen switch switches the window at once (Options_SwitchScreen; at the start the window keeps the engine's
	// own setting); in full screen the game's own cursor. Not drawn: the loading screen's version frame (0x911e9c, never set in 1.02)
	void menuTick(ObjectWorld& world);
	void drawMenu(const ObjectWorld& world, Framebuffer& image, const ObjectWorld::SheetLoader& sheets);

	// Pause_Update (0x415dd0, a level's or the world map's tick, paused or not; none once a race's end is reached): Escape,
	// space or P shows the pause menu (the ticks stopped, the loops muted, the music quieter) or hides it, as does a click
	// outside it; its items (texts 7-10: continue, restart, the world map, the main menu; the world map's 7, 10) by the
	// mouse or the up and down keys, chosen by a click, Enter or a button. Pause_Draw (0x416040): its box (System.gfx
	// 450-458, text 92 wide at 192) with "PAUSED" (6) and the items (the lit one in the font from 225, frame 449 before
	// it)
	void pauseTick(ObjectWorld& world);
	void drawPause(const ObjectWorld& world, Framebuffer& image, const ObjectWorld::SheetLoader& sheets);

	// Profile_Clear (0x4160f0): the profile's defaults, named after text 21 and its number
	void clearProfile(ObjectWorld& world, size_t profile);

}
