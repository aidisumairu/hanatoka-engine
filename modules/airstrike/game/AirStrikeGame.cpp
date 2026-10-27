#include "airstrike/game/AirStrikeGame.h"

#include "airstrike/formats/Executable.h"
#include "airstrike/formats/GameSettings.h"
#include "airstrike/formats/TgaImage.h"
#include "airstrike/game/DevPanels.h"
#include "hanatoka/app/Application.h"
#include "hanatoka/app/GameFolder.h"
#include "hanatoka/Hanahanu.h"
#include "hanahanu/core/File.h"
#include "hanahanu/core/Log.h"
#include "hanahanu/core/Sha1.h"
#include "hanahanu/platform/Platform.h"
#include "hanahanu/platform/gpu/GpuBackend.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstdio>
#include <iterator>


namespace hanatoka::airstrike
{

	namespace
	{
		// A key's Windows virtual key code (the original's codes: its menus, bindings and key names) from SDL's
		// scancode; 0 for the keys it has none for
		int virtualKey(int scancode)
		{
			if (scancode >= SDL_SCANCODE_A && scancode <= SDL_SCANCODE_Z)
				return 'A' + (scancode - SDL_SCANCODE_A);
			if (scancode >= SDL_SCANCODE_1 && scancode <= SDL_SCANCODE_9)
				return '1' + (scancode - SDL_SCANCODE_1);
			if (scancode >= SDL_SCANCODE_F1 && scancode <= SDL_SCANCODE_F12)
				return 0x70 + (scancode - SDL_SCANCODE_F1);
			if (scancode >= SDL_SCANCODE_F13 && scancode <= SDL_SCANCODE_F24)
				return 0x7c + (scancode - SDL_SCANCODE_F13);
			if (scancode >= SDL_SCANCODE_KP_1 && scancode <= SDL_SCANCODE_KP_9)
				return 0x61 + (scancode - SDL_SCANCODE_KP_1);
			switch (scancode)
			{
			case SDL_SCANCODE_0:				return '0';
			case SDL_SCANCODE_KP_0:				return 0x60;
			case SDL_SCANCODE_BACKSPACE:		return 0x08;
			case SDL_SCANCODE_TAB:				return 0x09;
			case SDL_SCANCODE_RETURN:
			case SDL_SCANCODE_KP_ENTER:			return 0x0d;
			case SDL_SCANCODE_LSHIFT:
			case SDL_SCANCODE_RSHIFT:			return 0x10;
			case SDL_SCANCODE_LCTRL:
			case SDL_SCANCODE_RCTRL:			return 0x11;
			case SDL_SCANCODE_LALT:
			case SDL_SCANCODE_RALT:				return 0x12;
			case SDL_SCANCODE_PAUSE:			return 0x13;
			case SDL_SCANCODE_CAPSLOCK:			return 0x14;
			case SDL_SCANCODE_ESCAPE:			return 0x1b;
			case SDL_SCANCODE_SPACE:			return 0x20;
			case SDL_SCANCODE_PAGEUP:			return 0x21;
			case SDL_SCANCODE_PAGEDOWN:			return 0x22;
			case SDL_SCANCODE_END:				return 0x23;
			case SDL_SCANCODE_HOME:				return 0x24;
			case SDL_SCANCODE_LEFT:				return 0x25;
			case SDL_SCANCODE_UP:				return 0x26;
			case SDL_SCANCODE_RIGHT:			return 0x27;
			case SDL_SCANCODE_DOWN:				return 0x28;
			case SDL_SCANCODE_INSERT:			return 0x2d;
			case SDL_SCANCODE_DELETE:			return 0x2e;
			case SDL_SCANCODE_KP_MULTIPLY:		return 0x6a;
			case SDL_SCANCODE_KP_PLUS:			return 0x6b;
			case SDL_SCANCODE_KP_MINUS:			return 0x6d;
			case SDL_SCANCODE_KP_PERIOD:		return 0x6e;
			case SDL_SCANCODE_KP_DIVIDE:		return 0x6f;
			case SDL_SCANCODE_NUMLOCKCLEAR:		return 0x90;
			case SDL_SCANCODE_SCROLLLOCK:		return 0x91;
			case SDL_SCANCODE_SEMICOLON:		return 0xba;
			case SDL_SCANCODE_EQUALS:			return 0xbb;
			case SDL_SCANCODE_COMMA:			return 0xbc;
			case SDL_SCANCODE_MINUS:			return 0xbd;
			case SDL_SCANCODE_PERIOD:			return 0xbe;
			case SDL_SCANCODE_SLASH:			return 0xbf;
			case SDL_SCANCODE_GRAVE:			return 0xc0;
			case SDL_SCANCODE_LEFTBRACKET:		return 0xdb;
			case SDL_SCANCODE_BACKSLASH:		return 0xdc;
			case SDL_SCANCODE_RIGHTBRACKET:		return 0xdd;
			case SDL_SCANCODE_APOSTROPHE:		return 0xde;
			default:							return 0;
			}
		}

		// The virtual keys held, with the mouse buttons as 200 (left), 201 (right) and 202 (middle)
		std::array<bool, 256> heldKeys(const platform::Input& input)
		{
			std::array<bool, 256> held = {};
			for (int scancode = 0; scancode < platform::KEY_COUNT; ++scancode)
			{
				if (input.isKeyDown(scancode))
				{
					if (const int key = virtualKey(scancode); key > 0)
						held[size_t(key)] = true;
				}
			}
			held[200] = input.isMouseDown(SDL_BUTTON_LEFT - 1);
			held[201] = input.isMouseDown(SDL_BUTTON_RIGHT - 1);
			held[202] = input.isMouseDown(SDL_BUTTON_MIDDLE - 1);
			return held;
		}

		// A gamepad code's depth (Menus::PAD_…), 0 … 1: a button 0 or 1, a trigger its pull, a stick's direction past a dead
		// zone of 0.2, rescaled
		constexpr float STICK_DEAD_ZONE = 0.2f;
		constexpr float PAD_PRESSED = 0.5f;			// a trigger or stick direction counts as pressed from here
		float padValue(const platform::GamepadState& pad, int code)
		{
			if (code >= 0 && code < platform::GAMEPAD_BUTTON_COUNT)
				return pad.mButtons[size_t(code)] ? 1.0f : 0.0f;
			if (code == Menus::PAD_LT || code == Menus::PAD_RT)
				return pad.mAxes[(code == Menus::PAD_LT) ? SDL_GAMEPAD_AXIS_LEFT_TRIGGER : SDL_GAMEPAD_AXIS_RIGHT_TRIGGER];
			if (code < Menus::PAD_LEFT_STICK || code >= Menus::PAD_CODES)
				return 0.0f;
			// left, right, up, down (SDL's y down)
			const int direction = (code - Menus::PAD_LEFT_STICK) % 4;
			const bool left = code < Menus::PAD_RIGHT_STICK;
			const float axis = pad.mAxes[(direction < 2) ? (left ? SDL_GAMEPAD_AXIS_LEFTX : SDL_GAMEPAD_AXIS_RIGHTX)
				: (left ? SDL_GAMEPAD_AXIS_LEFTY : SDL_GAMEPAD_AXIS_RIGHTY)];
			const float along = (direction % 2 == 0) ? -axis : axis;
			return std::clamp((along - STICK_DEAD_ZONE) / (1.0f - STICK_DEAD_ZONE), 0.0f, 1.0f);
		}

		// The frame-rate cap's values (Settings::mFrameRate) and the renderers Options offers, as Windows has them
		constexpr int FRAME_RATES[] = { 60, 120, 144, 180, 240, 0 };
#if defined(_WIN32)
		constexpr platform::gpu::BackendType RENDERERS[] = { platform::gpu::BackendType::Direct3D12,
			platform::gpu::BackendType::Direct3D11, platform::gpu::BackendType::Vulkan, platform::gpu::BackendType::OpenGl };
		constexpr const char* RENDERER_NAMES[] = { "Direct3D 12", "Direct3D 11", "Vulkan", "OpenGL" };
#else
		constexpr platform::gpu::BackendType RENDERERS[] = { platform::gpu::BackendType::Vulkan, platform::gpu::BackendType::OpenGl };
		constexpr const char* RENDERER_NAMES[] = { "Vulkan", "OpenGL" };
#endif

		// Trigger Fire Rate (Hanatoka's option): a trigger bound to Primary / Missile Attack and pulled part way fires slower,
		// its bit held through 40 % of each period of these ÷ the pull (the player's script fires every 0.1 s and more
		// with the guns, 0.3 s and more with the missiles while the bit is held); from 0.95, held
		constexpr float TRIGGER_PERIODS[] = { 0.1f, 0.3f };
		constexpr float TRIGGER_FULL = 0.95f;
	}

	bool AirStrikeGame::startup(app::Application& application, const std::filesystem::path& gameFolder, const app::GameVersion* version)
	{
		if (!mFiles.mount(gameFolder))
		{
			for (const std::string& error : mFiles.getErrors())
				HANAHANU_LOG_ERROR("{}", error);
			platform::showErrorMessage(mTitle.mInfo.mName, "The game's archives couldn't be read (see log.txt).");
			return false;
		}
		HANAHANU_LOG_INFO("{} {}: the game's files mounted from {}", mTitle.mInfo.mName, (nullptr != version) ? version->mName : "?",
			platform::pathToUtf8(gameFolder));

		if (!mTitle.mLogoImage.empty())
		{
			TgaImage image;
			std::string error;
			const std::optional<std::vector<uint8>> data = mFiles.read(mTitle.mLogoImage);
			if (!data || !parseTga(mTitle.mLogoImage, *data, image, error))
				HANAHANU_LOG_WARNING("{}: {}", mTitle.mLogoImage, data ? error : std::string("not found"));
			else
			{
				mLogo.resize(int(image.mWidth), int(image.mHeight));
				for (uint32 y = 0; y < image.mHeight; ++y)
				{
					const uint8* in = &image.mPixels[size_t(image.mHeight - 1 - y) * image.mWidth * 4];	// bottom row first
					uint32* out = mLogo.getRow(int(y));
					for (uint32 x = 0; x < image.mWidth; ++x, in += 4)
					{
						const uint32 alpha = in[3];
						out[x] = ((in[0] * alpha / 255) << 16) | ((in[1] * alpha / 255) << 8) | (in[2] * alpha / 255);
					}
				}
			}
		}
		mWindow = application.getWindow().getSdlWindow();
		mApplication = &application;
		if (dev::DevMode* const devMode = application.getDevMode())
			addDevPanels(*devMode, application.getWindow(), [this]() { return mWorld.get(); }, mSound, mFiles, mObjects, mTitle.mEngine);
		// G_Init (0x410eb0): the menus over the background level, intro1 or intro2 by rand() & 1 (AirStrike 3D's 0x408ce0:
		// intro1 … intro4, below); -level starts a level straight away (no menus)
		initOptions(application);
		const std::string level = application.getCommandLine().getString("level", "");
		const bool menus = level.empty() && mTitle.mMenus;
		// (Sys_Init's srand(timeGetTime() & 0xFFFF); -framestep's reproducible checks: a fixed seed)
		std::srand(application.getCommandLine().has("framestep") ? 1u : unsigned(SDL_GetTicks() & 0xffff));
		if (mTitle.mEngine != EngineVersion::AirStrike3D)
			mBackgroundLevel = (std::rand() & 1) ? "intro2" : "intro1";
		else
		{
			// (int)(rand() / 32767 × 4): from 3 intro4, else drawn again (any of the four). Shortcut: the original's 4 for
			// rand() == 32767 reads past its table; here intro4
			const auto draw = []() { return std::min(int(float(std::rand()) * float(1.0 / 32767.0) * 4.0), 3); };
			int index = draw();
			if (index < 3)
				index = draw();
			mBackgroundLevel = "intro" + std::to_string(index + 1);
		}
		if (mTitle.mMenus)
		{
			// G_LoadBin (0x4069e0): the progress over the title's defaults (with -level too: its pause menu leads to them);
			// the executable's text (before the first level: -level's radio talk)
			mProgress = mTitle.mProgress;
			mProgressPath = application.getUserDataPath() / "progress.json";
			mProgress.load(mProgressPath);
			readExecutableText(gameFolder);
		}
		if (!loadLevel(menus ? mBackgroundLevel : level))
			platform::showErrorMessage(mTitle.mInfo.mName, "The level couldn't be started (see log.txt).");
		if (mTitle.mMenus)
		{
			setMenuContent();
			// Settings.xml (0x41e130): the main menu's version and copyright, Hanatoka's lines under them (user decision);
			// its intros before the menus (0x410530; II's comic after them), unless -nointro
			GameSettings settings;
			if (const std::optional<std::vector<uint8>> data = mFiles.read("Settings.xml"))
				settings = parseGameSettings(std::string_view(reinterpret_cast<const char*>(data->data()), data->size()));
			std::vector<std::string> versionLines = { settings.mVersion, "Hanatoka v" HANATOKA_VERSION_STRING,
				"Hanatoka " + mTitle.mInfo.mName + " v" + mTitle.mInfo.mVersion };
			const std::string copyright = (mTitle.mMenuLook == MenuLook::AirStrike3D) ? "Copyright 2003-2007 DivoGames" : settings.mCopyright;
			std::vector<std::string> copyrightLines = { copyright, "2026 aidisumairu" };
			for (std::vector<std::string>* lines : { &versionLines, &copyrightLines })
				std::erase(*lines, std::string());
			mMenus.setInfoText(std::move(versionLines), std::move(copyrightLines));
			if (menus && !application.getCommandLine().has("nointro"))
			{
				// (the menus' music not yet: 0x410530 runs before it; the background level's music started at the end)
				mIntro.start(settings.mIntros, mTitle.mMenuLook == MenuLook::AirStrike3DII);
				if (mIntro.isRunning())
					mSound.stopMusic();
				mSplash = std::make_unique<splash::Splash>();
			}
			if (menus)
				mMenus.openMain();
		}
		return true;
	}

	void AirStrikeGame::setMenuContent()
	{
		// The start menus' content: each progress level's name from the level list (empty: not in it), each helicopter's
		// name and its definition's speed and health
		std::vector<std::string> levelNames;
		for (const Progress::Entry& entry : mProgress.mLevels)
		{
			const auto level = std::find_if(mLevels.begin(), mLevels.end(), [&](const LevelDef& l) { return l.mId == entry.mId; });
			levelNames.push_back((level != mLevels.end()) ? level->mName : std::string());
		}
		std::vector<Menus::Helicopter> helicopters;
		for (size_t i = 0; i < mProgress.mHelicopters.size(); ++i)
		{
			Menus::Helicopter& helicopter = helicopters.emplace_back();
			if (i < mTitle.mHelicopterNames.size())
				helicopter.mName = mTitle.mHelicopterNames[i];
			if (const int object = mObjects.find(mProgress.mHelicopters[i].mId); object > 0)
			{
				helicopter.mSpeed = mObjects.get(object).mSpeed;
				helicopter.mHealth = float(mObjects.get(object).mHealth);
			}
		}
		mMenus.setContent(&mProgress, std::move(levelNames), std::move(helicopters));
	}

	void AirStrikeGame::runFrame(app::FrameContext& context)
	{
		if (nullptr == mWorld || nullptr == context.mRenderer)
		{
			drawLogo(*context.mImage);
			return;
		}
		// (a renderer switch can make a new SDL window: the relative mode set again on it)
		if (nullptr != mApplication && mWindow != mApplication->getWindow().getSdlWindow())
		{
			mWindow = mApplication->getWindow().getSdlWindow();
			mCursorCaptured = false;
		}
		// The touch controls (on a touchscreen, the title having their art): laid out in the window's safe area, shown in
		// play only (no menu, dialog, pause, loading or intro; not at the level's end or the game over) and for a player
		// (touchPlayer); Configure Controls' edit view shows them too, not pressed. The player's size, opacity and places
		mTouch = context.mTouch;
		const bool touchscreen = nullptr != context.mInput && updateDevices(*context.mInput);
		if (nullptr != mTouch && nullptr != mApplication && nullptr != mWindow)
		{
			int windowWidth = 0, windowHeight = 0, safeX = 0, safeY = 0, safeWidth = 0, safeHeight = 0;
			SDL_GetWindowSize(mWindow, &windowWidth, &windowHeight);
			mApplication->getWindow().getSafeArea(safeX, safeY, safeWidth, safeHeight);
			static_assert(Menus::TOUCH_CONTROLS == TouchPlay::COUNT);
			mTouchPlay.layout(*mTouch, float(windowWidth), float(windowHeight),
				{ float(safeX), float(safeY), float(safeWidth), float(safeHeight) }, mApplication->getWindow().getContentScale(),
				{ float(mOptions.mTouchSize) / 100.0f, float(mOptions.mTouchOpacity) / 100.0f, mOptions.mTouchOffsets });
			const bool inPlay = touchscreen && touchPlayer() >= 0 && !mMenus.isOpen() && !mPaused && !mPauseMenu && !mLevelPending
				&& !mIntro.isRunning() && !mWorld->level()->mIntermission && !mWorld->gameOver() && !mWorld->levelEnded();
			const bool editing = touchscreen && mMenus.editingTouch();
			mTouchPlay.update(*mTouch, inPlay || editing, float(std::min(context.mSeconds, 0.1)), !editing);
		}
		// The image at the window's resolution (user, 2026-10-26: the 3D drawn at the chosen Resolution, as the originals
		// drew at their video mode; fullscreen the display's): the largest 4:3 in the window's pixels (the originals' and
		// the 2D layer's shape: a wider window pillarboxed), the renderer's target and depth remade at its next beginFrame
		// (the same states: nothing compiled); the shadow map and water keep theirs. Aspect Ratio (Hanatoka's Widescreen,
		// user 2026-10-26) widens it to 16:9 or the window's (Auto), the 2D layer staying 4:3 in its middle (layer2DRect).
		// Render Scale (Hanatoka's, 50 … 100 %) shrinks it, the presentation scaling it up to the same area
		int pixelsWide = 0, pixelsHigh = 0;
		if (nullptr != mWindow && SDL_GetWindowSizeInPixels(mWindow, &pixelsWide, &pixelsHigh) && pixelsWide > 0 && pixelsHigh > 0)
		{
			const int64 across = (mOptions.mAspectRatio == 2) ? pixelsWide : (mOptions.mAspectRatio == 1) ? 16 : 4;
			const int64 down = (mOptions.mAspectRatio == 2) ? pixelsHigh : (mOptions.mAspectRatio == 1) ? 9 : 3;
			const int fullWidth = int(std::min<int64>(pixelsWide, pixelsHigh * across / down));
			const int imageWidth = std::max(fullWidth * mOptions.mRenderScale / 100, 4);
			const int imageHeight = std::max(int(std::min<int64>(pixelsHigh, fullWidth * down / across)) * mOptions.mRenderScale / 100, 3);
			if (imageWidth != context.mImage->getWidth() || imageHeight != context.mImage->getHeight())
				context.mImage->resize(imageWidth, imageHeight);
		}
		// A level asked for: its loading screen this frame, the level the next
		if (mLevelPending && mLoadingShown)
			loadPendingLevel();
		else if (mLevelPending)
		{
			Layer2D loading;
			drawLoading(loading, mPendingLevel.mId);
			mRenderer->drawLoading(*context.mRenderer, loading.quads(), context.mImage->getWidth(), context.mImage->getHeight());
			mLoadingShown = true;
			return;
		}
		// A renderer not prepared yet (the first frame, a switch): the loading screen (the level's picture in a game, the
		// menus' without), then the next frame makes every pipeline the menus and levels draw with and this level's
		// textures before drawing
		if (!mRenderer->isPrepared(*context.mRenderer) && !mPrepareShown)
		{
			Layer2D loading;
			drawLoading(loading, mLevelId);
			mRenderer->drawLoading(*context.mRenderer, loading.quads(), context.mImage->getWidth(), context.mImage->getHeight());
			mPrepareShown = true;
			return;
		}
		mPrepareShown = false;
		if (mIntro.isRunning() && runIntro(context))
			return;
		if (!mMenus.isOpen())
		{
			// (a finger down as the menus closed: theirs no more)
			mMenuFinger.reset();
			mFingerDrags = false;
			mMenus.touchCancel();
		}
		if (nullptr != context.mInput && mMenus.isOpen())
			runMenus(*context.mInput, context.mImage->getWidth(), context.mImage->getHeight());
		else if (nullptr != context.mInput)
		{
			readKeys(*context.mInput, float(std::min(context.mSeconds, 0.1)));
			// The original puts the cursor back to the window's centre each frame: here SDL's relative mode, the
			// motion since the last frame as the offset (y up). Steering with the cursor (AirStrike 3D's): the mouse over
			// the image, the window holding it (not relative, so the System Cursor setting can show the system's)
			mWorld->setCursorOffset(context.mInput->getMouseDeltaX(), -context.mInput->getMouseDeltaY());
			// (the touch controls shown: the cursor doesn't steer)
			if (float x = 0.0f, y = 0.0f; mTouchPlay.isShown())
				mWorld->setCursor(-1.0f, -1.0f);
			else if (mWorld->cursorSteering() && mouseInImage(*context.mInput, context.mImage->getWidth(), context.mImage->getHeight(), x, y))
				mWorld->setCursor(x, y);
		}
		// The cursor captured while the game has the input and a player to steer (the dev UI keeps it otherwise)
		const bool captured = nullptr != context.mInput && !mMenus.isOpen() && !mWorld->level()->mIntermission && !mWorld->gameOver()
			&& !mWorld->levelEnded();
		if (captured != mCursorCaptured && nullptr != mWindow)
		{
			SDL_SetWindowRelativeMouseMode(mWindow, captured && !mWorld->cursorSteering());
			SDL_SetWindowMouseGrab(mWindow, captured && mWorld->cursorSteering());
			mCursorCaptured = captured;
		}
		// The menus draw their own cursor, the game mc_cur.tga while it steers (the system cursor setting off): the
		// system's hidden over the window meanwhile
		if (nullptr != context.mInput && !mOptions.mSystemCursor && (mMenus.isOpen() || (captured && mWorld->cursorSteering())))
			SDL_HideCursor();
		else if (!captured || mWorld->cursorSteering())
			SDL_ShowCursor();
		// The original's frame loop caps the step at 100 ms; paused, the world stands still (its clocks wound back)
		if (!mPaused)
			mWorld->runFrame(float(std::min(context.mSeconds, 0.1)));
		else
			mWorld->holdFrame();
		// A script's ShowTutorialHint (0x42dd20): the game paused (0x543298), "Tutorial Tip" pushed
		if (std::string hint = mWorld->takeHint(); !hint.empty() && mTitle.mMenus)
		{
			mPaused = true;
			mMenus.openHint(hint);
		}
		// The level's end and the game over open their menus (the titles with the menus)
		if (mTitle.mMenus && !mWorld->level()->mIntermission)
		{
			if (mWorld->levelEnded() && !mLevelEndSeen)
				levelEnded();
			if (mWorld->gameOver() && !mGameOverSeen)
			{
				// 0x410e70: the game paused, the game-over comic (shortcut: the sounds aren't stopped first, 0x422880)
				mGameOverSeen = true;
				mPaused = true;
				mMenus.openGameOver();			// (AirStrike 3D's 0x40b440: 0x424f50)
			}
		}
		const int width = context.mImage->getWidth();
		const int height = context.mImage->getHeight();
		mWorld->setScreenSize(width, height);
		if (mPauseMenu)
			mHud.clear();
		else
			mHud.update(*mWorld);
		// UI_Frame after the HUD (0x42b3c0): the menus' records follow the HUD's in the one 2D pass
		mMenuLayer.clear();
		menuAction(mMenus.frame(float(std::min(context.mSeconds, 0.1)), mMenuLayer));
		mQuads = mHud.quads();
		if (nullptr != mTouch && mTouchPlay.isShown())
		{
			Layer2D touch;
			mTouchPlay.addQuads(touch, *mTouch, touchToLayer(width, height));
			mQuads.insert(mQuads.end(), touch.quads().begin(), touch.quads().end());
		}
		// Show FPS (config.ini's [Debug] ShowFPS), white at (20, 200): II's HUD_DrawStats (0x40aa40, in G_Frame after the
		// HUD and the fade) "FPS: %3i"; AirStrike 3D's (0x40e0d0, the scene's, not a preview's) "FPS:" and the count at
		// (150, 200). Counted only while shown: per frame, the rate set every half second of frame time to twice the frames
		if (mOptions.mShowFps)
		{
			if (mFpsClock >= 0.5f)
			{
				mFpsClock -= 0.5f;
				mFps = mFpsFrames * 2;
				mFpsFrames = 0;
			}
			++mFpsFrames;
			mFpsClock += float(std::min(context.mSeconds, 0.1));
			Layer2D stats;
			stats.setAnchor(Anchor::Left);					// (Hanatoka's: with the HUD, at a wider image's left edge)
			if (mTitle.mEngine == EngineVersion::AirStrike3D)
			{
				stats.addText("FPS:", 20, 200, 0xffffffu);
				stats.addText(std::to_string(mFps), 150, 200, 0xffffffu);
			}
			else
			{
				char text[32];
				std::snprintf(text, sizeof(text), "FPS: %3i", mFps);
				stats.addText(text, 20, 200, 0xffffffu);
			}
			mQuads.insert(mQuads.end(), stats.quads().begin(), stats.quads().end());
		}
		const size_t layersBeforeMenus = mQuads.size();
		mQuads.insert(mQuads.end(), mMenuLayer.quads().begin(), mMenuLayer.quads().end());
		const auto drawStart = std::chrono::steady_clock::now();
		// Choose Helicopter's preview: its entity made for the helicopter shown (again when it changes, 0x428f10), placed
		// at (0, 0, −100) with the menu's angles, drawn among the 2D records after the HUD's (AirStrike 3D's main menu
		// banner the same way: an object by name at its own place)
		const Menus::Preview& preview = mMenus.preview();
		const int previewType = !preview.mActive ? 0 : !preview.mObject.empty() ? mObjects.find(preview.mObject)
			: (size_t(preview.mHelicopter) < mProgress.mHelicopters.size()) ? mObjects.find(mProgress.mHelicopters[size_t(preview.mHelicopter)].mId)
			: 0;
		if (nullptr != mPreview && previewType != mPreviewType)
		{
			mWorld->freePreview(*mPreview);
			mPreview = nullptr;
		}
		if (nullptr == mPreview && previewType > 0)
			mPreview = mWorld->createPreview(previewType);
		mPreviewType = (nullptr != mPreview) ? previewType : 0;
		if (nullptr != mPreview)
			mWorld->placePreview(*mPreview, { preview.mPosition[0], preview.mPosition[1], preview.mPosition[2] },
				{ preview.mAngles[0], preview.mAngles[1], preview.mAngles[2] });
		context.mRenderer->setTextureFilter(gpu::TextureFilter(mOptions.mTextureFilter));
		mRenderer->draw(*context.mRenderer, *mWorld, mQuads, width, height, mPreview, layersBeforeMenus + preview.mSplit,
			preview.mViewport);
		context.mRenderMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - drawStart).count();
		runSound(context);
	}

	void AirStrikeGame::runSound(app::FrameContext& context)
	{
		const auto audioStart = std::chrono::steady_clock::now();
		// The sound's frame (0x422790, after G_Frame), then this frame's share of samples
		// 0x422790: the slots at their entities' (x, y) (+0x98, +0x9c), the listener facing the view's second column (x, y)
		const View& view = mWorld->view();
		mSound.update([this](const void* entity) -> std::array<float, 2>
			{
				const Entity& e = *static_cast<const Entity*>(entity);
				return { mWorld->get(e, Field::POSITION), mWorld->get(e, Field::POSITION + 1) };
			}, { view.mView[1], view.mView[5] });
		if (nullptr != context.mAudio)
		{
			mAudioFrames += context.mSeconds * double(context.mAudioSampleRate);
			const size_t frames = size_t(mAudioFrames);
			mAudioFrames -= double(frames);
			mSound.render(*context.mAudio, frames, context.mAudioSampleRate);
		}
		context.mAudioMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - audioStart).count();
	}

	bool AirStrikeGame::runIntro(app::FrameContext& context)
	{
		// 0x410850's frame: a key, a click (0x4110f0, 0x416041) or here a gamepad press speeds the page up; the pages on
		// the 2D layer alone, at the brightness 0.5 (0x410530: the image as it is)
		if (nullptr != context.mInput)
		{
			const std::array<bool, 256> held = heldKeys(*context.mInput);
			bool pressed = false;
			for (size_t key = 1; key < held.size(); ++key)
				pressed = pressed || (held[key] && !mIntroKeysHeld[key]);
			mIntroKeysHeld = held;
			for (int code = 0; code < Menus::PAD_CODES; ++code)
			{
				bool down = false;
				for (const platform::GamepadState& pad : context.mInput->getGamepads())
					down = down || padValue(pad, code) >= PAD_PRESSED;
				pressed = pressed || (down && !mIntroPadsHeld[size_t(code)]);
				mIntroPadsHeld[size_t(code)] = down;
			}
			// (a finger too)
			if (nullptr != context.mTouch)
			{
				const std::vector<platform::TouchEvent>& fingers = context.mTouch->getFreeEvents();
				pressed = pressed || std::any_of(fingers.begin(), fingers.end(),
					[](const platform::TouchEvent& event) { return event.mKind == platform::TouchEventKind::Down; });
			}
			if (pressed)
				mIntro.speedUp();
		}
		Layer2D layer;
		if (mIntro.frame(float(std::min(context.mSeconds, 0.1)), layer))
		{
			if (mIntro.page() == Intro::Page::Hanatoka && nullptr != mSplash && nullptr != mSplash->jingle())
				mJingle = mSound.mixer().play(mSplash->jingle(), 1.0f, false);
			else if (mIntro.page() == Intro::Page::Story1)
				mSound.playMusic(Intro::STORY_MUSIC);
		}
		const bool inSplash = mIntro.isRunning() && mIntro.page() == Intro::Page::Hanatoka;
		if (!inSplash && 0 != mJingle)
		{
			mSound.mixer().stop(mJingle);
			mJingle = 0;
		}
		if ((!mIntro.isRunning() || mIntro.page() > Intro::Page::Hanatoka) && nullptr != mSplash && nullptr != context.mRenderer)
		{
			mSplash->release(*context.mRenderer);
			mSplash.reset();
		}
		if (inSplash && nullptr != mSplash && nullptr != context.mRenderer)
		{
			// Hanatoka's splash, its whole frame; the jingle fading out with the picture
			mSound.mixer().setGain(mJingle, splash::Splash::fadeOut(mIntro.clock(), mIntro.splashEnd()));
			const auto drawStart = std::chrono::steady_clock::now();
			mSplash->draw(*context.mRenderer, context.mImage->getWidth(), context.mImage->getHeight(), mIntro.clock(), mIntro.splashEnd());
			context.mRenderMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - drawStart).count();
			runSound(context);
			return true;
		}
		if (!mIntro.isRunning())
		{
			// 0x410850's end: the music stopped, the brightness back, the menus with the background level's music
			if (nullptr != mWorld && nullptr != mWorld->level())
				mSound.playMusic(mWorld->level()->mMusic);
			mRenderer->setBrightness(mOptions.mBrightness);
			return false;
		}
		mRenderer->setBrightness(0.5f);
		const auto drawStart = std::chrono::steady_clock::now();
		mRenderer->drawLoading(*context.mRenderer, layer.quads(), context.mImage->getWidth(), context.mImage->getHeight(), mWorld.get());
		context.mRenderMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - drawStart).count();
		runSound(context);
		return true;
	}

	bool AirStrikeGame::mouseInImage(const platform::Input& input, int imageWidth, int imageHeight, float& x, float& y) const
	{
		// Over the rectangle the presentation draws the image in (Fit / Integer / Stretch: a wider window's pillarbox bars
		// and Integer's borders outside it, user 2026-10-26), in the window's pixels
		int pixelsWide = 0, pixelsHigh = 0;
		if (nullptr == mWindow || nullptr == mApplication || imageWidth <= 0 || imageHeight <= 0
			|| !SDL_GetWindowSizeInPixels(mWindow, &pixelsWide, &pixelsHigh) || pixelsWide <= 0 || pixelsHigh <= 0)
			return false;
		const platform::gpu::Rect rect = platform::gpu::computeGameRect(pixelsWide, pixelsHigh, imageWidth, imageHeight,
			mApplication->getWindow().getPresentation());
		const float density = std::max(SDL_GetWindowPixelDensity(mWindow), 0.01f);
		if (rect.mWidth <= 0.0f || rect.mHeight <= 0.0f)
			return false;
		x = (input.getMouseX() * density - rect.mX) * float(imageWidth) / rect.mWidth;
		y = (input.getMouseY() * density - rect.mY) * float(imageHeight) / rect.mHeight;
		return true;
	}

	TouchPlay::ToLayer AirStrikeGame::touchToLayer(int imageWidth, int imageHeight) const
	{
		int pixelsWide = 0, pixelsHigh = 0;
		if (nullptr == mWindow || nullptr == mApplication || imageWidth <= 0 || imageHeight <= 0
			|| !SDL_GetWindowSizeInPixels(mWindow, &pixelsWide, &pixelsHigh) || pixelsWide <= 0 || pixelsHigh <= 0)
			return {};
		const platform::gpu::Rect rect = platform::gpu::computeGameRect(pixelsWide, pixelsHigh, imageWidth, imageHeight,
			mApplication->getWindow().getPresentation());
		const Rect2D area = layer2DRect(imageWidth, imageHeight);
		if (rect.mWidth <= 0.0f || rect.mHeight <= 0.0f || area.mWidth <= 0 || area.mHeight <= 0)
			return {};
		// window → the window's pixels → the image's → the layer's
		const float density = std::max(SDL_GetWindowPixelDensity(mWindow), 0.01f);
		const float toImageX = float(imageWidth) / rect.mWidth, toImageY = float(imageHeight) / rect.mHeight;
		const float toLayerX = SCREEN_2D_WIDTH / float(area.mWidth), toLayerY = SCREEN_2D_HEIGHT / float(area.mHeight);
		return { density * toImageX * toLayerX, (-rect.mX * toImageX - float(area.mX)) * toLayerX,
			density * toImageY * toLayerY, (-rect.mY * toImageY - float(area.mY)) * toLayerY };
	}

	void AirStrikeGame::runMenus(const platform::Input& input, int imageWidth, int imageHeight)
	{
		// The mouse over the window into the 2D layer's 800 × 600 (the original: × 800 / the display's width, both axes;
		// here over the layer's 4:3 in the image)
		// (Hanatoka's: with a mouse, and not while a finger is down; else a phone's still mouse would keep its item lit)
		if (float x = 0.0f, y = 0.0f; input.hasMouse() && !mMenus.isTouching() && mouseInImage(input, imageWidth, imageHeight, x, y))
		{
			const Rect2D area = layer2DRect(imageWidth, imageHeight);
			menuAction(mMenus.mouseMoved(int((x - float(area.mX)) * SCREEN_2D_WIDTH / float(area.mWidth)),
				int((y - float(area.mY)) * SCREEN_2D_HEIGHT / float(area.mHeight))));
		}
		// The wheel (Hanatoka's: SDL's wheel events, whole notches; a precise wheel's parts carried over)
		mWheelRest += input.getWheel();
		if (const int notches = int(mWheelRest); notches != 0)
		{
			mWheelRest -= float(notches);
			mMenus.wheel(notches);
		}
		// Presses as the window's key-down messages, every key as its virtual key and the buttons as 200 … (shortcut: no
		// key repeat); the left button's release ends a slider's drag
		const std::array<bool, 256> held = heldKeys(input);
		// (Hanatoka's) Configure Controls' edit view: the left button or a finger on a touch control drags it (window
		// units), kept once let go; elsewhere it's the menu's
		const auto drag = [this](float x, float y, bool letGo)
		{
			const int control = mTouchPlay.grabbed();
			const std::array<float, 2> offset = mTouchPlay.dragOffset(x, y);
			mOptions.mTouchOffsets[size_t(control)] = offset;
			mMenus.setTouchOffset(size_t(control), offset);
			if (letGo)
			{
				mTouchPlay.release();
				menuAction(Menus::Action::OptionsChanged);
			}
		};
		if (const bool left = held[size_t(Menus::MOUSE_LEFT)]; nullptr != mTouch && mMenus.editingTouch() && !mFingerDrags)
		{
			if (left && !mMenuKeysHeld[size_t(Menus::MOUSE_LEFT)])
				mTouchPlay.grab(*mTouch, input.getMouseX(), input.getMouseY());
			if (mTouchPlay.grabbed() >= 0)
			{
				drag(input.getMouseX(), input.getMouseY(), !left);
				mMenuKeysHeld[size_t(Menus::MOUSE_LEFT)] = left;
			}
		}
		// (Hanatoka's, user 2026-10-27: menus by touch) the fingers on no touch control, one at a time, to the menus in the
		// 2D layer's space; in the edit view a finger landing on a control drags it instead
		if (nullptr != mTouch)
		{
			const TouchPlay::ToLayer toLayer = touchToLayer(imageWidth, imageHeight);
			for (const platform::TouchEvent& event : mTouch->getFreeEvents())
			{
				const int x = int(event.mX * toLayer.mScaleX + toLayer.mOffsetX), y = int(event.mY * toLayer.mScaleY + toLayer.mOffsetY);
				const bool mine = mMenuFinger == event.mFinger;
				switch (event.mKind)
				{
				case platform::TouchEventKind::Down:
					if (mMenuFinger)
						break;
					mMenuFinger = event.mFinger;
					mFingerDrags = mMenus.editingTouch() && mTouchPlay.grab(*mTouch, event.mX, event.mY);
					if (!mFingerDrags)
						menuAction(mMenus.touchDown(x, y));
					break;
				case platform::TouchEventKind::Move:
					if (mine && mFingerDrags)
						drag(event.mX, event.mY, false);
					else if (mine)
						menuAction(mMenus.touchMoved(x, y));
					break;
				case platform::TouchEventKind::Up:
					if (mine && mFingerDrags)
						drag(event.mX, event.mY, true);
					else if (mine)
						menuAction(mMenus.touchUp(x, y));
					if (mine)
						mMenuFinger.reset();
					mFingerDrags = mFingerDrags && !mine;
					break;
				case platform::TouchEventKind::Cancel:
					if (mFingerDrags && mTouchPlay.grabbed() >= 0)
					{
						mTouchPlay.release();
						menuAction(Menus::Action::OptionsChanged);
					}
					mMenus.touchCancel();
					mMenuFinger.reset();
					mFingerDrags = false;
					break;
				}
			}
		}
		for (size_t key = 1; key < held.size(); ++key)
		{
			const bool pressed = held[key] && !mMenuKeysHeld[key];
			if (key == size_t(Menus::MOUSE_LEFT) && !held[key] && mMenuKeysHeld[key])
				mMenus.leftReleased();
			mMenuKeysHeld[key] = held[key];
			if (pressed && mMenus.isOpen())
			{
				menuAction(mMenus.keyDown(int(key)));
				// WM_CHAR (0x4110a0) for the text field (shortcut: letters, digits and space from the virtual keys, Shift for
				// capitals, as a US layout; SDL's text input would give every layout's characters)
				if (key >= 'A' && key <= 'Z')
					mMenus.charTyped(char(held[0x10] ? key : key - 'A' + 'a'));
				else if ((key >= '0' && key <= '9') || key == ' ')
					mMenus.charTyped(char(key));
			}
		}
		// The gamepads' names for Configure Controls' Device, then every gamepad's presses (Hanatoka's: Menus::padDown)
		std::vector<std::string> padNames;
		for (const platform::GamepadState& pad : input.getGamepads())
			padNames.push_back(pad.mName);
		if (padNames != mPadNames)
		{
			mPadNames = padNames;
			mMenus.setPadNames(std::move(padNames));
		}
		// (each pad's presses on their own, with its name: AirStrike 3D's start menu tells player 2's pad apart)
		const std::vector<platform::GamepadState>& pads = input.getGamepads();
		mMenuPadsHeld.resize(pads.size());
		for (int code = 0; code < Menus::PAD_CODES; ++code)
		{
			bool down = false;
			for (size_t i = 0; i < pads.size(); ++i)
			{
				const bool padHeld = padValue(pads[i], code) >= PAD_PRESSED;
				const bool pressed = padHeld && !mMenuPadsHeld[i][size_t(code)];
				mMenuPadsHeld[i][size_t(code)] = padHeld;
				down = down || padHeld;
				if (pressed && mMenus.isOpen())
					menuAction(mMenus.padDown(code, pads[i].mName));
			}
			mPadsHeld[size_t(code)] = down;
		}
	}

	void AirStrikeGame::menuAction(Menus::Action action)
	{
		switch (action)
		{
		case Menus::Action::None:
			break;
		case Menus::Action::StartGame:
		{
			// Choose Helicopter's Start (0x428fb0): the background level ended, every menu closed, a new game at the start
			// level with the difficulty and each player's helicopter (0x410dc0)
			const Menus::GameChoices& choices = mMenus.choices();
			mMenus.closeAll();
			const size_t level = size_t(choices.mLevel);
			requestLevel((level < mProgress.mLevels.size()) ? mProgress.mLevels[level].mId : std::string(), choices.mDifficulty,
				chosenHelicopters());
			break;
		}
		case Menus::Action::Quit:
			// The quit confirmation's YES (0x427fb0): the progress written (G_SaveBin 0x406c70), then the quit
			mProgress.save(mProgressPath);
			if (nullptr != mApplication)
				mApplication->requestQuit();
			break;
		case Menus::Action::DebriefingClosed:
			missionComplete();
			break;
		case Menus::Action::HintClosed:
			// 0x42db54: the pause over, both players' p_action cleared
		case Menus::Action::BriefingClosed:
			// 0x423223: the pause over, both players' p_action cleared (as Resume)
		case Menus::Action::Resume:
			// 0x42a909 / 0x42a9a0: the pause and its menu over, the players' actions cleared
			mPaused = false;
			mPauseMenu = false;
			mWorld->clearActions();
			mKeysHeld = {};
			break;
		case Menus::Action::Restart:
			mPaused = false;
			mPauseMenu = false;
			mMenus.closeAll();
			requestLevel(mLevelId, mDifficulty, mHelicopters, Start::Restart);
			break;
		case Menus::Action::NextLevel:
		{
			// Mission Complete's Next (0x427a95): the next of the progress' levels (round), the helicopters chosen
			mPaused = false;
			const auto current = std::find_if(mProgress.mLevels.begin(), mProgress.mLevels.end(),
				[&](const Progress::Entry& e) { return e.mId == mLevelId; });
			const size_t index = (current != mProgress.mLevels.end()) ? size_t(current - mProgress.mLevels.begin()) : 0;
			const std::string next = mProgress.mLevels.empty() ? std::string() : mProgress.mLevels[(index + 1) % mProgress.mLevels.size()].mId;
			requestLevel(next, mDifficulty, chosenHelicopters(), Start::Next);
			break;
		}
		case Menus::Action::GameEnded:
			// Game Over's Quit (0x428ac0) and the game's end's Continue (0x428140): the scores carried over (0x414540), then
			// as QuitToMenu; then the top scores' check (0x414610): single player, player 1's saved score with a place among
			// the 15, the name entry (the rank, 0x4146c0's: the saved rating × the difficulty's rank factor; no cheats here)
			mWorld->carryOver(0);
			mEndScore = { "", mWorld->playerInt(0, PlayerRecord::SAVED_SCORE),
				Menus::rank(mWorld->playerFloat(0, PlayerRecord::SAVED_RATING) * mWorld->rankFactor()) };
			mPaused = false;
			mPauseMenu = false;
			{
				const bool single = !mWorld->multiplayer();
				requestLevel(mBackgroundLevel);
				mMenus.openMain();
				// (AirStrike 3D's 0x40bde0 the same, its name entry 0x427c00)
				if (single && mProgress.scorePlace(mEndScore.mScore) < Progress::TOP_SCORES)
					mMenus.openNameEntry();
			}
			break;
		case Menus::Action::NameEntered:
			// 0x4146c0: the score inserted under the name, Top Scores opened (the progress written as G_SaveBin would on
			// quitting: here at once)
			mEndScore.mName = mMenus.enteredName();
			mProgress.insertScore(mEndScore);
			if (!mProgressPath.empty())
				mProgress.save(mProgressPath);
			mMenus.openTopScores();
			break;
		case Menus::Action::QuitToMenu:
			mPaused = false;
			mPauseMenu = false;
			requestLevel(mBackgroundLevel);
			mMenus.openMain();
			break;
		case Menus::Action::OptionsChanged:
			mOptions = mMenus.options();
			applyOptions();
			saveOptions();
			// (written now: a phone's app is killed in the background rather than quit, and never reaches the exit's save)
			if (nullptr != mApplication)
				mApplication->saveSettings();
			break;
		case Menus::Action::ApplyDisplay:
			mOptions = mMenus.options();
			applyDisplay();
			applyOptions();
			saveOptions();
			if (nullptr != mApplication)
				mApplication->saveSettings();
			break;
		}
	}

	void AirStrikeGame::requestLevel(const std::string& id, int difficulty, std::vector<std::string> helicopters, Start start)
	{
		// G_StartLevel first shows the loading screen: the level waits for the frame that draws it (runFrame)
		mPendingLevel = { id, difficulty, std::move(helicopters), start };
		mLevelPending = true;
	}

	void AirStrikeGame::drawLoading(Layer2D& layer, const std::string& levelId)
	{
		// The original redraws it as the loading goes on, its bar filling; here the load is one step: drawn once, empty.
		// A black screen; a game level's picture (not the menus' background level: the flags 0x54329a, 0x4d4375)
		const int level = progressIndex(levelId);
		const bool picture = level >= 0;
		layer.addFill(0.0f, 0.0f, 800.0f, 600.0f, 0xff000000u, BlendMode::None);
		layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
		switch (mTitle.mMenuLook)
		{
		case MenuLook::AirStrike3D:
			// 0x404230: loading.tga 256 square at (272, 172); the progress line (10, 595) 780 × the progress, 1 high
			if (picture)
				layer.addQuad(HudTexture::Loading, 272.0f, 172.0f, 256.0f, 256.0f, { 0.0f, 0.0f, 1.0f, 1.0f }, BlendMode::Alpha);
			break;
		case MenuLook::AirStrike3DII:
			// 0x40adf0 (the comic by the start level, 0x40acc0: from level 13 the third, from 7 the second): three
			// columns 267 wide, a panel 264 high at y 135 over a strip 66 high, opaque; the bar's outline (340, 500)
			// 200 × 10 and "Loading" at (260, 496), orange
			if (picture)
			{
				const int comic = (level > 12) ? 2 : (level > 6) ? 1 : 0;
				for (int column = 0; column < 3; ++column)
				{
					const float x = float(column * 267);
					layer.addQuad(loadingComic(comic, column, 0), x, 135.0f, 267.0f, 264.0f, { 0.001953125f, 0.001953125f, 0.998046875f, 0.998046875f },
						BlendMode::None);
					layer.addQuad(loadingComic(comic, column, 1), x, 399.0f, 267.0f, 66.0f, { 0.001953125f, 0.0078125f, 0.998046875f, 0.9921875f },
						BlendMode::None);
				}
			}
			layer.addOutline(340.0f, 500.0f, 200.0f, 10.0f, 0xff00a0ffu, BlendMode::None);
			layer.addText("Loading", 260, 496, 0xff00a0ffu);
			break;
		case MenuLook::GulfThunder:
			// 0x40acb0: two rows of four at y 65 and 321, 256 square (the last 64 wide), white at alpha 207, blended; its
			// menus' backdrop in white over it; the bar's outline (340, 575) 200 × 10 light grey; the level's name centred
			// at (400, 550) orange, "Loading" at (260, 571) light grey
			if (picture)
			{
				layer.setColor(1.0f, 1.0f, 1.0f, 207.0f / 255.0f);
				for (int row = 0; row < 2; ++row)
				{
					for (int column = 0; column < 4; ++column)
						layer.addQuad(loadingComic(-1, column, row), float(column * 256), float(65 + row * 256), (column < 3) ? 256.0f : 64.0f,
							256.0f, (column < 3) ? std::array<float, 4>{ 0.001953125f, 0.001953125f, 0.998046875f, 0.998046875f }
							: std::array<float, 4>{ 0.0078125f, 0.001953125f, 0.9921875f, 0.998046875f }, BlendMode::Alpha);
				}
				mMenus.drawLoadingBackdrop(layer);
			}
			layer.addOutline(340.0f, 575.0f, 200.0f, 10.0f, 0xffbfbfbfu, BlendMode::None);
			if (const auto found = std::find_if(mLevels.begin(), mLevels.end(), [&](const LevelDef& l) { return l.mId == levelId; });
				picture && found != mLevels.end())
				layer.addText(found->mName, 400, 550, 0xff00a0ffu, Layer2D::TEXT_CENTRED);
			layer.addText("Loading", 260, 571, 0xffbfbfbfu);
			break;
		}
	}

	void AirStrikeGame::loadPendingLevel()
	{
		mLevelPending = false;
		mLoadingShown = false;
		if (!loadLevel(mPendingLevel.mId, mPendingLevel.mDifficulty, mPendingLevel.mHelicopters, mPendingLevel.mStart))
			platform::showErrorMessage(mTitle.mInfo.mName, "The level couldn't be started (see log.txt).");
	}

	std::vector<std::string> AirStrikeGame::chosenHelicopters() const
	{
		const Menus::GameChoices& choices = mMenus.choices();
		std::vector<std::string> helicopters;
		for (int player = 0; player < (choices.mCoop ? 2 : 1); ++player)
		{
			const size_t helicopter = size_t(choices.mHelicopters[size_t(player)]);
			if (helicopter < mProgress.mHelicopters.size())
				helicopters.push_back(mProgress.mHelicopters[helicopter].mId);
		}
		return helicopters;
	}

	void AirStrikeGame::levelEnded()
	{
		// EndLevel (0x40e7c6): the game paused, the level's closing radio talk (0x4234b0), else Mission Complete at once
		mLevelEndSeen = true;
		mPaused = true;
		if (!mMenus.openTalk(progressIndex(mWorld->level()->mId), true))
			missionComplete();
	}

	void AirStrikeGame::missionComplete()
	{
		// 0x427f40: the level's helicopter (enable_helic 0 … 5) and the next of the progress' levels (round) open; the
		// last game's level (0x49ddf4, the world's next) kept; the game paused (0x543298); after the last level (17) the
		// game's end (0x4289c0), else Mission Complete with player 1's numbers. The progress is written now too (the
		// original at quitting only). AirStrike 3D's 0x424060: enable_helic 0 … 9, after mission20 (19) its game's end
		mPaused = true;
		const bool as3 = mTitle.mMenuLook == MenuLook::AirStrike3D;
		const LevelDef& level = *mWorld->level();
		const auto current = std::find_if(mProgress.mLevels.begin(), mProgress.mLevels.end(),
			[&](const Progress::Entry& e) { return e.mId == level.mId; });
		bool gameDone = false;
		if (current != mProgress.mLevels.end())
		{
			const size_t index = size_t(current - mProgress.mLevels.begin());
			gameDone = index == (as3 ? 19 : 17);		// (AirStrike 3D's 0x424060: mission20)
			mProgress.mLevels[(index + 1) % mProgress.mLevels.size()].mOpen = true;
			mProgress.mLastLevel = int32(index + 1);
		}
		const bool newHelicopter = level.mEnableHelic >= 0 && level.mEnableHelic < (as3 ? 10 : 6);
		if (newHelicopter && size_t(level.mEnableHelic) < mProgress.mHelicopters.size())
			mProgress.mHelicopters[size_t(level.mEnableHelic)].mOpen = true;
		if (!mProgressPath.empty())
			mProgress.save(mProgressPath);
		// 0x427b60's numbers: the kills of the level's enemies, the stars of the map's, the rating (half the score's
		// share plus the saved rating plus the stars' share, × the difficulty's rank factor)
		Menus::MissionStats stats;
		stats.mCoop = mWorld->multiplayer();
		stats.mKills = mWorld->playerInt(0, PlayerRecord::KILLS);
		stats.mEnemies = mWorld->levelEnemies();
		stats.mStars = scriptTruncate(mWorld->playerFloat(0, PlayerRecord::STARS));
		stats.mStarsTotal = mWorld->mapStars();
		stats.mRating = (mWorld->playerFloat(0, PlayerRecord::SCORES) / float(mWorld->levelScore()) * 0.5f
			+ mWorld->playerFloat(0, PlayerRecord::SAVED_RATING) + mWorld->playerFloat(0, PlayerRecord::STARS) / float(stats.mStarsTotal))
			* mWorld->rankFactor();
		stats.mNewHelicopter = newHelicopter;
		// (AirStrike 3D's game's end, 0x424ba0, shows the numbers too)
		if (gameDone)
			mMenus.openGameDone(stats);
		else
			mMenus.openMissionComplete(stats);
	}

	bool AirStrikeGame::loadLevel(const std::string& id, int difficulty, std::vector<std::string> helicopters, Start start)
	{
		ScriptError scriptError;
		mObjects.setVersion(mTitle.mEngine);
		mParticles.setVersion(mTitle.mEngine);
		if (!loadLevelList(mFiles, mTitle.mEngine, mLevels, scriptError) || !loadObjects(mFiles, mObjects, scriptError)
			|| !loadWeapons(mFiles, mObjects, mWeapons, scriptError) || !loadParticles(mFiles, mParticles, scriptError))
		{
			HANAHANU_LOG_ERROR("{}({}): {}", scriptError.mFile, scriptError.mLine, scriptError.mMessage);
			return false;
		}
		const auto level = id.empty() ? mLevels.begin()
			: std::find_if(mLevels.begin(), mLevels.end(), [&](const LevelDef& l) { return l.mId == id; });
		if (level == mLevels.end())
		{
			HANAHANU_LOG_ERROR("No level '{}' in the level list", id);
			return false;
		}
		std::string error;
		if (!loadLevelMap(mFiles, level->mMap, mObjects, mMap, error))
		{
			HANAHANU_LOG_ERROR("{}: {}", level->mMap, error);
			return false;
		}
		mLevelId = level->mId;
		mDifficulty = difficulty;
		mHelicopters = helicopters;
		mTerrain = buildTerrain(mMap, *level, mTitle.mEngine);
		mPreview = nullptr;						// (the world's start frees every entity: made again when needed)
		mPreviewType = 0;
		mLevelEndSeen = false;
		mGameOverSeen = false;
		if (start == Start::NewGame || !mWorld)
		{
			mWorld = std::make_unique<World>(mFiles, mObjects, mTitle.mEngine);
			mWorld->setWeapons(mWeapons);
			mWorld->setParticles(mParticles);
			mWorld->setSound(&mSound);
			start = Start::NewGame;
		}
		applyOptions();
		const int startLevel = int(level - mLevels.begin());
		if (start == Start::Next)
			mWorld->carryOver(startLevel);					// (0x414540: the upgrades kept)
		else
		{
			// A new game at this level, with the title's starting upgrades for it (the row clamped as 0x4138f0 does;
			// a Restart continues from the last level's end when it was this level's start, as there)
			const std::array<int32, PlayerRecord::UPGRADE_KINDS> upgrades = mTitle.mStartingUpgrades.empty()
				? std::array<int32, PlayerRecord::UPGRADE_KINDS> { 1 }
				: mTitle.mStartingUpgrades[size_t(std::min<int>(startLevel, int(mTitle.mStartingUpgrades.size()) - 1))];
			mWorld->newGame(startLevel, upgrades);
		}
		// The helicopters chosen, else the first (AirStrike 3D 0x456661, the sequels 0x49ddf9)
		if (helicopters.empty())
			helicopters.push_back((mTitle.mEngine == EngineVersion::AirStrike3D) ? "p_apache" : "player_1");
		mWorld->setDifficulty(difficulty);
		mWorld->startLevel(*level, mMap, mTerrain, helicopters);
		mRenderer = std::make_unique<LevelRenderer>(mFiles, mTitle.mEngine);
		mRenderer->setTouchArt(mTitle.mTouchArt);
		mRenderer->setLevel(*level, mMap, mTerrain);
		mRenderer->setBrightness(mOptions.mBrightness);
		mRenderer->setNearest2D(mOptions.mScreenFilter == int(platform::FilterMode::Nearest));
		HANAHANU_LOG_INFO("Level '{}' ({}) started", level->mId, level->mName);
		// G_StartLevel's end (0x40e639): the level's radio talk, the game paused meanwhile (not the menus' background)
		if (mTitle.mMenus && !level->mIntermission && mMenus.openTalk(progressIndex(level->mId), false))
			mPaused = true;
		return true;
	}

	int AirStrikeGame::progressIndex(const std::string& levelId) const
	{
		const auto found = std::find_if(mProgress.mLevels.begin(), mProgress.mLevels.end(),
			[&](const Progress::Entry& e) { return e.mId == levelId; });
		return (found != mProgress.mLevels.end()) ? int(found - mProgress.mLevels.begin()) : -1;
	}

	std::optional<app::ExecutableData> AirStrikeGame::readExecutableData(std::vector<uint8> bytes) const
	{
		// At the setup (the application checked the SHA-1): the text the menus take from the player's executable
		Executable executable;
		if (!executable.load(std::move(bytes)))
			return std::nullopt;
		return Menus::readExecutableText(executable, mTitle.mMenuLook).toEntries();
	}

	void AirStrikeGame::readExecutableText(const std::filesystem::path& gameFolder)
	{
		// The setup's copy of it (dataexe.bin)
		if (mTitle.mExecutable.mPath.empty())
			return;
		if (const std::optional<app::ExecutableData> data = app::readExecutableData(gameFolder / "dataexe.bin"))
			mMenus.setExecutableText(Menus::ExecutableText::fromEntries(*data));
		else
			HANAHANU_LOG_WARNING("dataexe.bin couldn't be read; the radio talk and the information pages are left out");
	}

	void AirStrikeGame::readKeys(const platform::Input& input, float seconds)
	{
		// The bindings (Options' Configure Controls; per player, the settings' ten actions in its rows' order), two keys
		// each as virtual keys; and Hanatoka's: each player's device (the keyboard; the keyboard and the mouse's buttons; or
		// a gamepad by name, its own rows: the movement rows as its movement, by the sticks' depth; Trigger Fire Rate's
		// pulses). Shortcut: of two gamepads with one name, the first
		static constexpr std::array<uint32, Menus::BINDINGS> BITS = { PlayerAction::FIRE, PlayerAction::NEXT_WEAPON,
			PlayerAction::MISSILE, PlayerAction::NEXT_MISSILE, PlayerAction::POWER_UP, PlayerAction::NEXT_POWER_UP,
			PlayerAction::AHEAD, PlayerAction::BACK, PlayerAction::LEFT, PlayerAction::RIGHT };
		constexpr size_t MOVE_ROWS = 6;
		static_assert(TouchPlay::ROWS == Menus::BINDINGS);
		const std::array<bool, 256> held = heldKeys(input);
		const std::vector<platform::GamepadState>& pads = input.getGamepads();
		const size_t players = mWorld->multiplayer() ? 2 : 1;
		for (size_t player = 0; player < players; ++player)
		{
			const std::string& device = mDevicesNow[player];
			const platform::GamepadState* pad = nullptr;
			if (Menus::isPadDevice(device))
			{
				const auto found = std::find_if(pads.begin(), pads.end(), [&](const platform::GamepadState& p) { return p.mName == device; });
				pad = (found != pads.end()) ? &*found : nullptr;
			}
			const bool keys = !Menus::isPadDevice(device);
			const bool mouse = device == Menus::DEVICE_MOUSE;
			std::array<float, Menus::BINDINGS> depth = {};
			std::array<bool, Menus::BINDINGS> trigger = {};
			// (Hanatoka's touch controls: their player's rows, as a gamepad's)
			if (int(player) == touchPlayer() && nullptr != mTouch)
				depth = mTouchPlay.depths(*mTouch);
			if (nullptr != pad)
			{
				for (size_t row = 0; row < Menus::BINDINGS; ++row)
				{
					for (int code : mOptions.mPadBindings[player][row])
					{
						const float value = padValue(*pad, code);
						if (value > depth[row])
						{
							depth[row] = value;
							trigger[row] = code == Menus::PAD_LT || code == Menus::PAD_RT;
						}
					}
				}
			}
			// The movement: right − left, ahead − back, at most 1
			float x = depth[9] - depth[8], y = depth[6] - depth[7];
			if (const float length = std::sqrt(x * x + y * y); length > 1.0f)
			{
				x /= length;
				y /= length;
			}
			mWorld->setPadMove(int(player), x, y);
			for (size_t row = 0; row < Menus::BINDINGS; ++row)
			{
				const std::array<int, 2>& bound = mOptions.mBindings[player][row];
				// (Mouse & Keyboard: the mouse steers, the movement keys do nothing)
				bool down = keys && !(mouse && row >= MOVE_ROWS) && std::any_of(bound.begin(), bound.end(), [&](int key)
					{ return key > 0 && key < 256 && held[size_t(key)] && (mouse || key < Menus::MOUSE_LEFT || key > Menus::MOUSE_LEFT + 2); });
				if (row < MOVE_ROWS)
				{
					const size_t attack = (row == 0) ? 0 : (row == 2) ? 1 : 2;
					float& phase = mTriggerPhase[player * 2 + std::min<size_t>(attack, 1)];
					if (attack < 2 && trigger[row] && (mOptions.mTriggerFire & (1 << attack)) && depth[row] < TRIGGER_FULL)
					{
						// From the pull's start the bit on, then on through 40 % of each period
						if (depth[row] >= 0.05f)
						{
							down = down || phase < 0.4f;
							phase = std::fmod(phase + seconds * depth[row] / TRIGGER_PERIODS[attack], 1.0f);
						}
						else
							phase = 0.0f;
					}
					else
					{
						down = down || depth[row] >= PAD_PRESSED;
						if (attack < 2)
							phase = 0.0f;
					}
				}
				// (AirStrike 3D's scripts move by the direction bits alone: a gamepad's movement rows set them too, the
				// stick from half its depth, 8 directions; with Analog Movement the world steers it instead)
				else if (mTitle.mEngine == EngineVersion::AirStrike3D && !mOptions.mAnalogMovement)
					down = down || depth[row] >= PAD_PRESSED;
				// Down every frame while held (as Windows' key repeat sends it again: a held switch scrolls), up once.
				// (Weapon Switching's Press to Switch, Hanatoka's: the switch weapon, missiles and item rows down at
				// their press alone; Hold to Scroll steps them at 60 a second, the originals' frame, at any frame rate)
				bool& was = mKeysHeld[player * Menus::BINDINGS + row];
				bool send = down;
				if (row < MOVE_ROWS && row % 2 == 1)
				{
					float& heldFor = mSwitchHeld[player * Menus::BINDINGS + row];
					heldFor = (down && was) ? heldFor + seconds : 0.0f;
					send = down && (!was || (!mOptions.mWeaponSwitchPress && heldFor >= 0.5f / 60.0f));
					if (send && was)
						heldFor = std::min(heldFor - 1.0f / 60.0f, 1.0f / 60.0f);
				}
				if (send || was)
					mWorld->keyAction(int(player), BITS[row], send);
				was = down;
			}
		}
		// The game's own keys (0x4110f0): Escape pauses with the pause menu (menus on: the title's); P and Pause toggle
		// the pause (0x410cb0); F5 / F6 the effects volume down / up 0.1, F7 / F8 the music's, F9 the next camera mode
		const auto pressedOnce = [&](int key)
		{
			const bool pressed = held[size_t(key)] && !mGameKeysHeld[size_t(key)];
			mGameKeysHeld[size_t(key)] = held[size_t(key)];
			return pressed;
		};
		// (Hanatoka's: a gamepad's Start as Escape)
		bool start = false;
		for (const platform::GamepadState& pad : pads)
			start = start || pad.mButtons[SDL_GAMEPAD_BUTTON_START];
		const bool startPressed = (start && !mPadsHeld[size_t(Menus::PAD_START)]) || (nullptr != mTouch && mTouchPlay.pausePressed(*mTouch));
		mPadsHeld[size_t(Menus::PAD_START)] = start;
		if ((pressedOnce(0x1b) || startPressed) && mTitle.mMenus)
		{
			mPaused = true;
			mPauseMenu = true;
			mMenuKeysHeld[0x1b] = true;			// (the same press doesn't reach the pause menu)
			mMenus.openPause();
			return;
		}
		const bool pauseKey = pressedOnce('P');
		if (pressedOnce(0x13) || pauseKey)
			mPaused = !mPaused;
		bool changed = false;
		for (int key = 0x74; key <= 0x78; ++key)
		{
			const bool pressed = held[size_t(key)] && !mGameKeysHeld[size_t(key)];
			mGameKeysHeld[size_t(key)] = held[size_t(key)];
			if (!pressed)
				continue;
			changed = true;
			if (key == 0x74 || key == 0x75)
				mOptions.mSfxVolume = std::clamp(mOptions.mSfxVolume + ((key == 0x74) ? -0.1f : 0.1f), 0.0f, 1.0f);
			else if (key == 0x76 || key == 0x77)
				mOptions.mMusicVolume = std::clamp(mOptions.mMusicVolume + ((key == 0x76) ? -0.1f : 0.1f), 0.0f, 1.0f);
			else
				mOptions.mCamera = (mOptions.mCamera + 1) % 4;
		}
		if (changed)
		{
			mMenus.setOptions(mOptions);
			applyOptions();
			saveOptions();
		}
	}

	void AirStrikeGame::initOptions(app::Application& application)
	{
		const app::Settings& settings = application.getSettings();
		platform::Window& window = application.getWindow();
		// Resolution: the window sizes the display has modes for, and the window's own
		int width = 0, height = 0;
		window.getWindowedSize(width, height);
		std::vector<std::pair<int, int>> sizes = { { width, height } };
		if (nullptr != mWindow)
		{
			int count = 0;
			if (SDL_DisplayMode** modes = SDL_GetFullscreenDisplayModes(SDL_GetDisplayForWindow(mWindow), &count))
			{
				for (int i = 0; i < count; ++i)
					sizes.push_back({ modes[i]->w, modes[i]->h });
				SDL_free(modes);
			}
		}
		std::sort(sizes.begin(), sizes.end());
		sizes.erase(std::unique(sizes.begin(), sizes.end()), sizes.end());
		mOptions.mResolutions.clear();
		for (const auto& [w, h] : sizes)
		{
			char text[32];
			std::snprintf(text, sizeof(text), "%dx%d", w, h);
			mOptions.mResolutions.push_back(text);
			if (w == width && h == height)
				mOptions.mResolution = int(mOptions.mResolutions.size()) - 1;
		}
		// Refresh rate: the frame-rate cap ("FPS Limit")
		mOptions.mFrameRates.clear();
		for (size_t i = 0; i < std::size(FRAME_RATES); ++i)
		{
			mOptions.mFrameRates.push_back((FRAME_RATES[i] > 0) ? std::to_string(FRAME_RATES[i]) + " fps" : std::string("Unlocked"));
			if (FRAME_RATES[i] == application.getFrameRate())
				mOptions.mFrameRate = int(i);
		}
		mOptions.mRenderers.assign(std::begin(RENDERER_NAMES), std::end(RENDERER_NAMES));
		for (size_t i = 0; i < std::size(RENDERERS); ++i)
		{
			if (RENDERERS[i] == settings.mRenderer)
				mOptions.mRenderer = int(i);
		}
		mOptions.mFullscreen = window.isFullscreen();
		// The Video Setup dialog's rows: VSync and the screen filter and shader as the window has them (settings.json's
		// Window.VSync / Filter / Shader), the game's own TextureFilter (0 Bilinear, the originals' default), SystemCursor
		// and ShowFPS (both off, as config.ini's UseSystemMouse and ShowFPS)
		mOptions.mVSync = window.getVSync();
		mOptions.mScreenFilter = int(window.getPresentation().mFilter);
		mOptions.mScreenShader = int(window.getPresentation().mShader);
		Menus::readOptions(settings.mGame, mOptions);
		mMenus.setOptions(mOptions);
	}

	void AirStrikeGame::applyOptions()
	{
		// The volumes at once (0x4224f0), the brightness (the frame's last quad), the camera mode and the mouse steering in
		// the world; Sound3D (the original's at its next start)
		mSound.set3D(mOptions.mSound3D);
		mSound.setVolumes(mOptions.mSfxVolume, mOptions.mMusicVolume);
		if (mRenderer)
		{
			mRenderer->setBrightness(mOptions.mBrightness);
			mRenderer->setNearest2D(mOptions.mScreenFilter == int(platform::FilterMode::Nearest));
		}
		mHud.setMirroredPanels(mOptions.mMirroredPanels);
		mHud.setSystemCursor(mOptions.mSystemCursor);
		// VSync (the backend's swap interval or present mode), the presentation's filter and shader (the texture filter:
		// the renderer's each frame)
		if (nullptr != mApplication)
		{
			platform::Window& window = mApplication->getWindow();
			if (window.getVSync() != mOptions.mVSync)
				window.setVSync(mOptions.mVSync);
			platform::Presentation presentation = window.getPresentation();
			presentation.mFilter = platform::FilterMode(std::clamp(mOptions.mScreenFilter, 0, 2));
			presentation.mShader = platform::ScreenShader(std::clamp(mOptions.mScreenShader, 0, 3));
			window.setPresentation(presentation);
		}
		if (mWorld)
		{
			mWorld->setCameraMode(mOptions.mCamera);
			mWorld->setAnalogMovement(mOptions.mAnalogMovement);
			// (Mouse Movement: changed in the menus, so the window's mouse mode follows at the next capture)
			mWorld->setCursorSteering((mTitle.mEngine == EngineVersion::AirStrike3D) == (mOptions.mMouseMovement == 0));
		}
	}

	bool AirStrikeGame::updateDevices(const platform::Input& input)
	{
		// (Hanatoka's, user 2026-10-27: only what is connected) the devices present to the menus; each player's device in
		// use (Menus::devicesInUse; the settings keep the chosen one); the mouse's player
		const bool touchscreen = !mTitle.mTouchArt.empty() && input.hasTouchscreen();
		mMenus.setDevicesPresent(input.hasMouse(), input.hasKeyboard(), touchscreen);
		std::vector<std::string> padNames;
		for (const platform::GamepadState& pad : input.getGamepads())
			padNames.push_back(pad.mName);
		mDevicesNow = Menus::devicesInUse(mOptions.mDevices, input.hasMouse(), input.hasKeyboard(), touchscreen, padNames);
		if (mWorld)
			mWorld->setMousePlayer((mDevicesNow[0] == Menus::DEVICE_MOUSE) ? 0 : (mDevicesNow[1] == Menus::DEVICE_MOUSE) ? 1 : -1);
		return touchscreen;
	}

	void AirStrikeGame::saveOptions()
	{
		if (nullptr == mApplication)
			return;
		Menus::writeOptions(mOptions, mApplication->getSettings().mGame);
	}

	void AirStrikeGame::applyDisplay()
	{
		// Options' Apply with the user's mapping: borderless fullscreen, the window's size (windowed), the frame-rate cap,
		// the renderer switched after this frame (runFrame then prepares the new one behind a loading screen)
		if (nullptr == mApplication)
			return;
		platform::Window& window = mApplication->getWindow();
		if (window.isFullscreen() != mOptions.mFullscreen)
			window.setFullscreen(mOptions.mFullscreen);
		int width = 0, height = 0;
		if (size_t(mOptions.mResolution) < mOptions.mResolutions.size()
			&& std::sscanf(mOptions.mResolutions[size_t(mOptions.mResolution)].c_str(), "%dx%d", &width, &height) == 2
			&& !mOptions.mFullscreen && nullptr != mWindow)
			SDL_SetWindowSize(mWindow, width, height);
		if (size_t(mOptions.mFrameRate) < std::size(FRAME_RATES))
		{
			const int rate = FRAME_RATES[size_t(mOptions.mFrameRate)];
			mApplication->setFrameRate(rate);
			mApplication->getSettings().mFrameRate = rate;
		}
		if (size_t(mOptions.mRenderer) < std::size(RENDERERS))
			mApplication->requestRenderer(RENDERERS[size_t(mOptions.mRenderer)]);
	}

	void AirStrikeGame::drawLogo(Framebuffer& image)
	{
		if (mDrawn)
			return;
		image.fill(0);
		// The 4:3 area in the middle, the logo centred in it, scaled down only if it doesn't fit
		const int areaHeight = image.getHeight();
		const int areaWidth = std::min(image.getWidth(), areaHeight * 4 / 3);
		if (mLogo.getWidth() > 0)
		{
			const int left = (image.getWidth() - areaWidth) / 2;
			const float scale = std::min({ 1.0f, float(areaWidth) / mLogo.getWidth(), float(areaHeight) / mLogo.getHeight() });
			const int width = int(mLogo.getWidth() * scale);
			const int height = int(mLogo.getHeight() * scale);
			const int x0 = left + (areaWidth - width) / 2;
			const int y0 = (areaHeight - height) / 2;
			for (int y = 0; y < height; ++y)
			{
				const uint32* in = mLogo.getRow(std::min(int(y / scale), mLogo.getHeight() - 1));
				uint32* out = image.getRow(y0 + y) + x0;
				for (int x = 0; x < width; ++x)
					out[x] = in[std::min(int(x / scale), mLogo.getWidth() - 1)];
			}
		}
		mDrawn = true;
	}

}
