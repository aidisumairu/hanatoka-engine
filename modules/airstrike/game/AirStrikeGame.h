/*
*	The AirStrike games on hanatoka::app: what the three game repos share. A repo describes its title (name, supported
*	versions by their archives' SHA-1, engine branch) and runs AirStrikeGame.
*
*	H2: the first start (the game folder identified and mounted as the game mounts it). H4 so far: one level played
*	(`-level <id>`, else the list's first) with the original's default keys, drawn through the renderer
*	(LevelRenderer) with its HUD (Hud) and sound (Sound: the effects so far); without a renderer (a backend that has none yet) the title's logo at 4:3 on
*	black. The menus and the level's end follow.
*
*	  int main(int argc, char* argv[])
*	  {
*	      hanatoka::airstrike::AirStrikeGame game(makeTitle());
*	      return hanatoka::app::run(argc, argv, game);
*	  }
*/

#pragma once

#include "airstrike/EngineVersion.h"
#include "airstrike/formats/FileSystem.h"
#include "airstrike/formats/LevelList.h"
#include "airstrike/formats/LevelMap.h"
#include "airstrike/formats/ObjectDefinitions.h"
#include "airstrike/formats/ParticleDefinitions.h"
#include "airstrike/formats/WeaponDefinitions.h"
#include "airstrike/game/Hud.h"
#include "airstrike/game/Intro.h"
#include "airstrike/game/LevelRenderer.h"
#include "airstrike/game/Menus.h"
#include "airstrike/game/Sound.h"
#include "airstrike/game/TouchPlay.h"
#include "airstrike/game/World.h"
#include "airstrike/world/Terrain.h"
#include "hanatoka/app/Game.h"

#include <array>
#include <memory>
#include <span>
#include <string>
#include <vector>

struct SDL_Window;


namespace hanatoka::airstrike
{

	struct AirStrikeTitle
	{
		app::GameInfo mInfo;
		std::vector<app::GameVersion> mVersions;	// checked in order: a version with more files before its subset
		EngineVersion mEngine = EngineVersion::AirStrike3DII;
		std::string mLogoImage;						// a TGA in the game's files, e.g. "gfx\\logo.tga"; empty: none
		// The upgrades a new game starts with, a row per start level (later levels the last row), from the game's
		// executable (the sequels' G_StartingUpgrades tables); empty: the first weapon only (AirStrike 3D's new game)
		std::vector<std::array<int32, PlayerRecord::UPGRADE_KINDS>> mStartingUpgrades;
		// The menus (docs/game/menus.md), in II's, Gulf Thunder's or AirStrike 3D's look; off: the first level at once
		bool mMenus = false;
		MenuLook mMenuLook = MenuLook::AirStrike3DII;
		// The progress' defaults (the executable's tables: the levels and helicopters open, the top scores) and the
		// helicopters' names as Choose Helicopter shows them (0x49cbec), in the progress' helicopter order
		Progress mProgress;
		std::vector<std::string> mHelicopterNames;
		// The executable the menus read their text from (the radio talk, the information pages, the game's end: user
		// decision 2026-10-24), with the SHA-1 their addresses are for (the look's); the setup takes the text into
		// dataexe.bin and refuses a missing or other copy (user, 2026-10-25)
		app::GameFile mExecutable;
		// (Hanatoka's) the touch controls' art, the game repo's SVGs (hanatoka_embed_touch_art: TouchArt's order, each
		// normal then pressed); empty: no touch controls
		std::vector<std::span<const uint8>> mTouchArt;
	};

	class AirStrikeGame : public app::Game
	{
	public:
		explicit AirStrikeGame(AirStrikeTitle title) : mTitle(std::move(title)) {}

		app::GameInfo getInfo() const override							{ return mTitle.mInfo; }
		std::vector<app::GameVersion> getSupportedVersions() const override	{ return mTitle.mVersions; }
		app::GameFile getExecutable() const override					{ return mTitle.mExecutable; }
		std::optional<app::ExecutableData> readExecutableData(std::vector<uint8> executable) const override;

		bool startup(app::Application& application, const std::filesystem::path& gameFolder, const app::GameVersion* version) override;
		void runFrame(app::FrameContext& context) override;

	private:
		// A level started (id empty: the first), with the difficulty (0 … 4) and a helicopter object per player (empty:
		// the first helicopter): a new game in a new world; Restart (the pause menu's, Mission Complete's, Game Over's:
		// 0x4138f0 then 0x410cd0) or Next (0x414540 then 0x410cd0) in the same world
		enum class Start : uint8 { NewGame, Restart, Next };
		bool loadLevel(const std::string& id, int difficulty = 2, std::vector<std::string> helicopters = {},
			Start start = Start::NewGame);
		// A level the menus ask for: loaded after a frame showing the loading screen; a failure tells the player
		void requestLevel(const std::string& id, int difficulty = 2, std::vector<std::string> helicopters = {},
			Start start = Start::NewGame);
		void loadPendingLevel();
		// The loading screen (AirStrike 3D's picture 0x404230, II's comic 0x40adf0, Gulf Thunder's 0x40acb0)
		void drawLoading(Layer2D& layer, const std::string& levelId);	// its picture if a game level
		// The level's end (EndLevel): its radio talk, then (0x427f40) the progress (the next level and the level's
		// helicopter open, the last game's level) and Mission Complete
		void levelEnded();
		void missionComplete();
		int progressIndex(const std::string& levelId) const;	// -1: not one of the progress' levels
		void readExecutableText(const std::filesystem::path& gameFolder);
		// The helicopters Choose Helicopter picked, as object names (one per player)
		std::vector<std::string> chosenHelicopters() const;
		void setMenuContent();
		// Options (docs/game/menus.md "Options"): the values from the settings (the game's own in settings.json's
		// "Game"), applied to the sound and the world, kept in the settings
		void initOptions(app::Application& application);
		void applyOptions();
		void saveOptions();
		void applyDisplay();
		void drawLogo(Framebuffer& image);
		void readKeys(const platform::Input& input, float seconds);
		// The menus' input (0x415d20's messages: the mouse in the 800 × 600 space, the presses since the last frame) and
		// what an activated item asks for
		void runMenus(const platform::Input& input, int imageWidth, int imageHeight);	// the image: the presentation's rectangle
		// The mouse over the presentation's rectangle into the image's pixels (x right, y down; outside it past its edges)
		bool mouseInImage(const platform::Input& input, int imageWidth, int imageHeight, float& x, float& y) const;
		// The touch controls' window coordinates into the 2D layer's 800 × 600 (as mouseInImage, then the layer's rectangle)
		TouchPlay::ToLayer touchToLayer(int imageWidth, int imageHeight) const;
		// The devices present to the menus, each player's device in use (mDevicesNow), the mouse's player; true on a
		// touchscreen with the title's touch art
		bool updateDevices(const platform::Input& input);
		// The touch controls' player (user, 2026-10-28): player 1 alone; in 2 Players the one whose device in use is
		// Touchscreen (−1: none)
		int touchPlayer() const
		{
			if (!mWorld->multiplayer())
				return 0;
			return (mDevicesNow[0] == Menus::DEVICE_TOUCH) ? 0 : (mDevicesNow[1] == Menus::DEVICE_TOUCH) ? 1 : -1;
		}
		bool runIntro(app::FrameContext& context);		// false once the intros are over (the frame then the menus')
		void runSound(app::FrameContext& context);		// the sound's frame and this frame's samples
		void menuAction(Menus::Action action);

	private:
		AirStrikeTitle mTitle;
		FileSystem mFiles;
		Sound mSound{ mFiles };
		double mAudioFrames = 0.0;					// the frames owed to the output (the fraction carried over)
		Framebuffer mLogo;							// 0x00RRGGBB, alpha blended over black
		bool mDrawn = false;

		std::vector<LevelDef> mLevels;
		ObjectTable mObjects;
		WeaponTable mWeapons;
		ParticleTable mParticles;
		LevelMap mMap;
		Terrain mTerrain;
		std::unique_ptr<World> mWorld;
		std::unique_ptr<LevelRenderer> mRenderer;
		Hud mHud;
		Menus mMenus{ mSound, mTitle.mMenuLook };
		Progress mProgress;
		std::filesystem::path mProgressPath;
		Layer2D mMenuLayer;
		std::vector<Quad2D> mQuads;					// the HUD's records, then the menus' (one 2D pass)
		app::Application* mApplication = nullptr;
		std::array<bool, 256> mMenuKeysHeld = {};	// per virtual key (200 … the mouse buttons), held last frame
		std::array<bool, 256> mGameKeysHeld = {};	// the same for the game's own keys (F5 … F9)
		std::array<bool, 2 * Menus::BINDINGS> mKeysHeld = {};	// per player and binding (the ten actions of the settings)
		std::array<bool, Menus::PAD_CODES> mPadsHeld = {};	// per gamepad code, held last frame on any gamepad
		std::vector<std::array<bool, Menus::PAD_CODES>> mMenuPadsHeld;	// the same per gamepad, for the menus
		std::array<float, 4> mTriggerPhase = {};
		std::array<float, 2 * Menus::BINDINGS> mSwitchHeld = {};	// per player and binding: Hold to Scroll's time to its next step
		std::vector<std::string> mPadNames;			// the gamepads connected, as the menus have them
		std::optional<uint64> mMenuFinger;			// the finger the menus follow (the touch router's free events)
		bool mFingerDrags = false;					// ... dragging a touch control in the edit view
		std::array<std::string, 2> mDevicesNow = { "Mouse", "Keyboard" };	// each player's device in use (updateDevices)
		Progress::Score mEndScore;					// the ended game's player 1 score and rank, for the name entry		// per player, Primary and Missile Attack: Trigger Fire Rate's pulse
		Menus::Options mOptions;
		// The pause (0x543298) and its menu (0x54329b: no HUD meanwhile); the level running and how it started, for the
		// pause menu's Restart, and the menus' background level, for its Quit
		bool mPaused = false;
		bool mPauseMenu = false;
		std::string mLevelId;
		int mDifficulty = 2;
		std::vector<std::string> mHelicopters;
		std::string mBackgroundLevel;
		Entity* mPreview = nullptr;					// Choose Helicopter's preview entity and its type
		int mPreviewType = 0;
		bool mLevelEndSeen = false;					// the world's level end / game over already answered
		bool mGameOverSeen = false;
		SDL_Window* mWindow = nullptr;
		bool mCursorCaptured = false;
		struct PendingLevel
		{
			std::string mId;
			int mDifficulty = 2;
			std::vector<std::string> mHelicopters;
			Start mStart = Start::NewGame;
		};
		PendingLevel mPendingLevel;					// (requestLevel's, until loaded)
		bool mLevelPending = false;
		bool mLoadingShown = false;					// its loading picture drawn: the level loads the next frame
		bool mPrepareShown = false;					// the loading screen of a renderer not yet prepared drawn: prepared the next frame
		Intro mIntro;								// before the main menu (Settings.xml's intros, II's comic)
		std::unique_ptr<splash::Splash> mSplash;	// while the intros run
		uint32 mJingle = 0;							// the splash's jingle's voice
		std::array<bool, 256> mIntroKeysHeld = {};
		std::array<bool, Menus::PAD_CODES> mIntroPadsHeld = {};
		TouchPlay mTouchPlay;
		platform::TouchControls* mTouch = nullptr;	// this frame's (FrameContext::mTouch)
		float mWheelRest = 0.0f;					// the wheel's part of a notch carried over (precise wheels, touchpads)
		// Show FPS's counter (II's 0x40a9e0, AirStrike 3D's in 0x40e0d0): the frames counted over half a second of frame
		// time, twice that shown
		float mFpsClock = 0.0f;
		int mFpsFrames = 0;
		int mFps = 0;
	};

}
