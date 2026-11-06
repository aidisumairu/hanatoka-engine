/*
*	Pizza Panic on hanatoka::app: the game repo describes its title (name, supported versions by their files' SHA-1) and
*	runs PizzaPanicGame.
*
*	The first start sets up the data (Maps/, Graphics/, TileSets/, Audio/, wordlist.txt; no executable: the user,
*	2026-10-28), later starts play from that copy. The frame as the original's `Game_Frame`: the time step in 4 ms ticks
*	(TimeStep.h), the pending map switched to (from `Loading`, or `-map=<name>`), the map's layers drawn by the
*	camera (MapView.h) and the objects over them, run tick by tick (Objects.h) with the keys as the game's buttons; the
*	camera following the player; the volumes and
*	the profiles from settings.bin (the user folder's, else the defaults), written back at exit. The dev mode's Files panel (DevPanels.h) views the formats and
*	plays the sounds through the game's mixer.
*
*	  int main(int argc, char* argv[])
*	  {
*	      hanatoka::pizzapanic::PizzaPanicGame game(makeTitle());
*	      return hanatoka::app::run(argc, argv, game);
*	  }
*/

#pragma once

#include "pizzapanic/formats/GfxImage.h"
#include "pizzapanic/formats/MapFile.h"
#include "pizzapanic/formats/SettingsFile.h"
#include "pizzapanic/game/GameSounds.h"
#include "pizzapanic/game/MapView.h"
#include "pizzapanic/game/Objects.h"
#include "pizzapanic/game/TimeStep.h"
#include "pizzapanic/game/TouchPlay.h"
#include "hanatoka/app/Game.h"
#include "hanatoka/audio/Mixer.h"
#include "hanatoka/audio/ModulePlayer.h"
#include "hanatoka/splash/Splash.h"
#include "hanahanu/platform/Input.h"
#include "hanahanu/core/Framebuffer.h"

#include <array>
#include <map>
#include <span>
#include <memory>
#include <string>
#include <vector>


namespace hanatoka::pizzapanic
{

	struct PizzaPanicTitle
	{
		app::GameInfo mInfo;
		std::vector<app::GameVersion> mVersions;
		std::vector<std::span<const uint8_t>> mTouchArt;		// the touch controls' art (TouchPlay's order); none: no controls
	};

	class PizzaPanicGame : public app::Game
	{
	public:
		explicit PizzaPanicGame(PizzaPanicTitle title) : mTitle(std::move(title)) {}

		app::GameInfo getInfo() const override							{ return mTitle.mInfo; }
		std::vector<app::GameVersion> getSupportedVersions() const override	{ return mTitle.mVersions; }

		bool startup(app::Application& application, const std::filesystem::path& gameFolder, const app::GameVersion* version) override;
		void runFrame(app::FrameContext& context) override;
		void shutdown(app::Application& application) override;

	private:
		void applyPendingMap();
		void drawView(Framebuffer& image);
		void drawSplash(app::FrameContext& context);			// Hanatoka's, the game's fade's cells over it
		const GfxImage* loadGfx(const std::string& path);		// loaded once; null: doesn't load (or empty)
		// The mouse in the image's pixels (over the rectangle the presentation draws it in); false: no window
		// The mouse in the image's pixels; scale: an image pixel per window point
		bool mouseInImage(const platform::Input& input, int imageWidth, int imageHeight, float& x, float& y, float* scale = nullptr) const;

	private:
		PizzaPanicTitle mTitle;
		app::Application* mApplication = nullptr;
		bool mMouseHeld = false;					// the left button last frame
		bool mMouseCaptured = false;				// the window's relative mouse mode on
		int mViewOffset = 0;						// widescreen: the game's view's left in the image
		int mUiOffset = 0;							// ... the pause's, end panel's, cursor's and mouse's (centred while they show)
		Framebuffer mViewImage { 640, 480 };			// widescreen: the game's view's part, its HUD drawn into it
		void updateTouch(app::FrameContext& context, uint32& held, std::string& typed);	// the touch controls, taps as clicks
		TouchPlay mTouchPlay;
		Framebuffer mTouchOverlay { 1, 1 };			// the controls at the game rectangle's pixels
		bool mTouchOverlayOn = false;
		bool mTouchMouseHeld = false;				// a finger on no control: the mouse's left button
		float mTouchMouseX = -1.0f, mTouchMouseY = -1.0f;
		std::unique_ptr<splash::Splash> mSplash;	// until the splash is over
		audio::Mixer::VoiceId mJingle = 0;
		std::array<uint32, 25> mFadeTextures {};		// gpu::TextureId: System.gfx's fade frames 459 … 483, for the splash
		const void* mFadeRenderer = nullptr;		// ... their renderer and its generation
		uint32 mFadeGeneration = 0;
		bool mGameCursor = false;					// full screen: the game draws its cursor
		int32 mFullscreen = 0;						// the options' switch last frame (settings.bin)
		float mMouseCarry = 0.0f;					// the held mouse's motion below a pixel, kept
		std::filesystem::path mGameFolder;
		std::filesystem::path mSettingsPath;		// written at exit
		TimeStep mTimeStep;
		double mClockMs = 0.0;						// the game's clock: the frames' time summed
		uint32 mTicks = 0;							// this frame's step
		bool mSmoothMotion = false;					// Hanatoka's: drawn between the ticks (settings.json's Enhancements.SmoothMotion)
		std::string mPendingMap;					// empty: none
		std::string mMapName;
		MapFile mMap;
		std::vector<std::string> mWords;			// wordlist.txt's texts
		ObjectWorld mObjects;						// and the camera
		uint32 mHeld = 0;							// the buttons held last frame
		ObjectWorld::SheetLoader mSheets;			// loadGfx
		std::map<std::string, std::unique_ptr<GfxImage>> mImages;		// tile sets and sheets, by path
		float mMusicGain = 1.0f;
		float mEffectsGain = 1.0f;
		audio::Mixer mMixer;
		std::unique_ptr<GameSounds> mSounds;		// the objects', through mMixer
		audio::ModulePlayer mMusic;
		int32 mTune = -1;							// Music_Play's last
		std::vector<float> mAudioBuffer;
		double mAudioFrames = 0.0;					// the frame's share of samples, the fraction carried over
	};

}
