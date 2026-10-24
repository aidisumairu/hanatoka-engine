#include "airstrike/game/AirStrikeGame.h"

#include "airstrike/formats/Executable.h"
#include "airstrike/formats/TgaImage.h"
#include "airstrike/game/DevPanels.h"
#include "hanatoka/app/Application.h"
#include "hanatoka/app/GameFolder.h"
#include "hanatoka/Hanahanu.h"
#include "hanahanu/core/File.h"
#include "hanahanu/core/Log.h"
#include "hanahanu/core/Sha1.h"
#include "hanahanu/platform/Platform.h"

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

		// The gamepad's buttons in the joystick's numbering (Menus::PAD_BUTTONS: Windows' XInput order through WinMM, then
		// the triggers and the guide)
		constexpr SDL_GamepadButton PAD_BUTTONS[] = { SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_WEST,
			SDL_GAMEPAD_BUTTON_NORTH, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, SDL_GAMEPAD_BUTTON_BACK,
			SDL_GAMEPAD_BUTTON_START, SDL_GAMEPAD_BUTTON_LEFT_STICK, SDL_GAMEPAD_BUTTON_RIGHT_STICK };
		constexpr float JOYSTICK_THRESHOLD = 0.3f;		// config.ini's [Joystick] ThresholdX / ThresholdY default (0x401b90)

		// The virtual keys held, with the mouse buttons as 200 (left), 201 (right) and 202 (middle) and a gamepad as the
		// joystick (Menus::JOY_BUTTON …): the one at pad (the last connected one when fewer), or every one for pad −1
		std::array<bool, 256> heldKeys(const platform::Input& input, int pad = -1)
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
			const std::vector<platform::GamepadState>& pads = input.getGamepads();
			for (size_t i = 0; i < pads.size(); ++i)
			{
				if (pad >= 0 && i != std::min(size_t(pad), pads.size() - 1))
					continue;
				const platform::GamepadState& state = pads[i];
				for (size_t button = 0; button < std::size(PAD_BUTTONS); ++button)
					held[size_t(Menus::joyButtonKey(int(button)))] |= state.mButtons[size_t(PAD_BUTTONS[button])];
				held[size_t(Menus::joyButtonKey(10))] |= state.mAxes[SDL_GAMEPAD_AXIS_LEFT_TRIGGER] > 0.5f;
				held[size_t(Menus::joyButtonKey(11))] |= state.mAxes[SDL_GAMEPAD_AXIS_RIGHT_TRIGGER] > 0.5f;
				held[size_t(Menus::joyButtonKey(12))] |= state.mButtons[SDL_GAMEPAD_BUTTON_GUIDE];
				held[Menus::JOY_POV + 0] |= state.mButtons[SDL_GAMEPAD_BUTTON_DPAD_UP];
				held[Menus::JOY_POV + 1] |= state.mButtons[SDL_GAMEPAD_BUTTON_DPAD_RIGHT];
				held[Menus::JOY_POV + 2] |= state.mButtons[SDL_GAMEPAD_BUTTON_DPAD_DOWN];
				held[Menus::JOY_POV + 3] |= state.mButtons[SDL_GAMEPAD_BUTTON_DPAD_LEFT];
				const float x = state.mAxes[SDL_GAMEPAD_AXIS_LEFTX], y = state.mAxes[SDL_GAMEPAD_AXIS_LEFTY];
				held[Menus::JOY_AXES + 0] |= x < -JOYSTICK_THRESHOLD;
				held[Menus::JOY_AXES + 1] |= x > JOYSTICK_THRESHOLD;
				held[Menus::JOY_AXES + 2] |= y < -JOYSTICK_THRESHOLD;
				held[Menus::JOY_AXES + 3] |= y > JOYSTICK_THRESHOLD;
			}
			return held;
		}

		// The joystick keys' names by the first gamepad (Xbox's without one)
		Menus::PadStyle padStyle(const platform::Input& input)
		{
			if (input.getGamepads().empty())
				return Menus::PadStyle::Xbox;
			switch (SDL_GetGamepadTypeForID(input.getGamepads().front().mId))
			{
			case SDL_GAMEPAD_TYPE_PS3:
			case SDL_GAMEPAD_TYPE_PS4:
			case SDL_GAMEPAD_TYPE_PS5:
				return Menus::PadStyle::PlayStation;
			case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO:
			case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
			case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
			case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
			case SDL_GAMEPAD_TYPE_GAMECUBE:
				return Menus::PadStyle::Nintendo;
			default:
				return Menus::PadStyle::Xbox;
			}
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

		// The default bindings: the original's config.ini as installed (player 1: arrows, Ctrl / Mouse 1, Z, Shift /
		// Mouse 2, X, Space / Mouse 3, C, the joystick second; player 2: Q, A, W, S, E, D, T, G, F, H. The executable's
		// own fallbacks, for a config.ini without them, differ: 2, 1 and 2 for the switches, player 2 as player 1)
		constexpr std::array<std::array<std::array<int, 2>, Menus::BINDINGS>, 2> DEFAULT_BINDINGS = { {
			{ { { 17, 200 }, { 90, 206 }, { 16, 201 }, { 88, 211 }, { 32, 202 }, { 67, 212 }, { 38, 243 }, { 40, 244 },
				{ 37, 241 }, { 39, 242 } } },
			{ { { 81, -1 }, { 65, -1 }, { 87, -1 }, { 83, -1 }, { 69, -1 }, { 68, -1 }, { 84, -1 }, { 71, -1 }, { 70, -1 },
				{ 72, -1 } } } } };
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
			addDevPanels(*devMode, application.getWindow(), [this]() { return mWorld.get(); }, mSound);
		// G_Init (0x410eb0): the menus over the background level, intro1 or intro2 by rand() & 1; -level starts a level
		// straight away (no menus)
		initOptions(application);
		const std::string level = application.getCommandLine().getString("level", "");
		const bool menus = level.empty() && mTitle.mMenus;
		std::srand(unsigned(SDL_GetTicks() & 0xffff));		// (Sys_Init's srand(timeGetTime() & 0xFFFF))
		mBackgroundLevel = (std::rand() & 1) ? "intro2" : "intro1";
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
		if (nullptr != context.mInput && mMenus.isOpen())
			runMenus(*context.mInput);
		else if (nullptr != context.mInput)
		{
			readKeys(*context.mInput);
			// The original puts the cursor back to the window's centre each frame: here SDL's relative mode, the
			// motion since the last frame as the offset (y up)
			mWorld->setCursorOffset(context.mInput->getMouseDeltaX(), -context.mInput->getMouseDeltaY());
		}
		// The cursor captured while the game has the input and a player to steer (the dev UI keeps it otherwise)
		const bool captured = nullptr != context.mInput && !mMenus.isOpen() && !mWorld->level()->mIntermission && !mWorld->gameOver()
			&& !mWorld->levelEnded();
		if (captured != mCursorCaptured && nullptr != mWindow)
		{
			SDL_SetWindowRelativeMouseMode(mWindow, captured);
			mCursorCaptured = captured;
		}
		// The menus draw their own cursor (the system cursor setting off): the system's hidden over the window meanwhile
		if (mMenus.isOpen() && nullptr != context.mInput)
			SDL_HideCursor();
		else if (!captured)
			SDL_ShowCursor();
		// The original's frame loop caps the step at 100 ms; paused, the world stands still (its clocks wound back)
		if (!mPaused)
			mWorld->runFrame(float(std::min(context.mSeconds, 0.1)));
		else
			mWorld->holdFrame();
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
				mMenus.openGameOver();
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
		mQuads.insert(mQuads.end(), mMenuLayer.quads().begin(), mMenuLayer.quads().end());
		const auto drawStart = std::chrono::steady_clock::now();
		// Choose Helicopter's preview: its entity made for the helicopter shown (again when it changes, 0x428f10), placed
		// at (0, 0, −100) with the menu's angles, drawn among the 2D records after the HUD's
		const Menus::Preview& preview = mMenus.preview();
		const int previewType = (preview.mActive && size_t(preview.mHelicopter) < mProgress.mHelicopters.size())
			? mObjects.find(mProgress.mHelicopters[size_t(preview.mHelicopter)].mId) : 0;
		if (nullptr != mPreview && previewType != mPreviewType)
		{
			mWorld->freePreview(*mPreview);
			mPreview = nullptr;
		}
		if (nullptr == mPreview && previewType > 0)
			mPreview = mWorld->createPreview(previewType);
		mPreviewType = (nullptr != mPreview) ? previewType : 0;
		if (nullptr != mPreview)
			mWorld->placePreview(*mPreview, { 0.0f, 0.0f, -100.0f }, { preview.mAngles[0], preview.mAngles[1], preview.mAngles[2] });
		mRenderer->draw(*context.mRenderer, *mWorld, mQuads, width, height, mPreview, mHud.quads().size() + preview.mSplit);
		const auto audioStart = std::chrono::steady_clock::now();
		context.mRenderMs = std::chrono::duration<double, std::milli>(audioStart - drawStart).count();

		// The sound's frame (0x422790, after G_Frame), then this frame's share of samples
		mSound.update();
		if (nullptr != context.mAudio)
		{
			mAudioFrames += context.mSeconds * double(context.mAudioSampleRate);
			const size_t frames = size_t(mAudioFrames);
			mAudioFrames -= double(frames);
			mSound.render(*context.mAudio, frames, context.mAudioSampleRate);
		}
		context.mAudioMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - audioStart).count();
	}

	void AirStrikeGame::runMenus(const platform::Input& input)
	{
		// The mouse over the window into the 2D layer's 800 × 600 (the original: × 800 / the display's width, both axes;
		// here per axis, as the layer is stretched over the window)
		int windowWidth = 0, windowHeight = 0;
		if (nullptr != mWindow)
			SDL_GetWindowSize(mWindow, &windowWidth, &windowHeight);
		if (windowWidth > 0 && windowHeight > 0)
			menuAction(mMenus.mouseMoved(int(input.getMouseX() * SCREEN_2D_WIDTH / float(windowWidth)),
				int(input.getMouseY() * SCREEN_2D_HEIGHT / float(windowHeight))));
		// Presses as the window's key-down messages, every key as its virtual key, the buttons as 200 … and the gamepads
		// as the joystick (shortcut: no key repeat); the left button's release ends a slider's drag
		mMenus.setPadStyle(padStyle(input));
		const std::array<bool, 256> held = heldKeys(input);
		for (size_t key = 1; key < held.size(); ++key)
		{
			const bool pressed = held[key] && !mMenuKeysHeld[key];
			if (key == size_t(Menus::MOUSE_LEFT) && !held[key] && mMenuKeysHeld[key])
				mMenus.leftReleased();
			mMenuKeysHeld[key] = held[key];
			if (pressed && mMenus.isOpen())
				menuAction(mMenus.keyDown(int(key)));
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
			if (!loadLevel((level < mProgress.mLevels.size()) ? mProgress.mLevels[level].mId : std::string(), choices.mDifficulty,
				chosenHelicopters()))
				platform::showErrorMessage(mTitle.mInfo.mName, "The level couldn't be started (see log.txt).");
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
			if (!loadLevel(mLevelId, mDifficulty, mHelicopters, Start::Restart))
				platform::showErrorMessage(mTitle.mInfo.mName, "The level couldn't be started (see log.txt).");
			break;
		case Menus::Action::NextLevel:
		{
			// Mission Complete's Next (0x427a95): the next of the progress' levels (round), the helicopters chosen
			mPaused = false;
			const auto current = std::find_if(mProgress.mLevels.begin(), mProgress.mLevels.end(),
				[&](const Progress::Entry& e) { return e.mId == mLevelId; });
			const size_t index = (current != mProgress.mLevels.end()) ? size_t(current - mProgress.mLevels.begin()) : 0;
			const std::string next = mProgress.mLevels.empty() ? std::string() : mProgress.mLevels[(index + 1) % mProgress.mLevels.size()].mId;
			if (!loadLevel(next, mDifficulty, chosenHelicopters(), Start::Next))
				platform::showErrorMessage(mTitle.mInfo.mName, "The level couldn't be started (see log.txt).");
			break;
		}
		case Menus::Action::QuitToMenu:
			mPaused = false;
			mPauseMenu = false;
			if (!loadLevel(mBackgroundLevel))
				platform::showErrorMessage(mTitle.mInfo.mName, "The level couldn't be started (see log.txt).");
			mMenus.openMain();
			break;
		case Menus::Action::OptionsChanged:
			mOptions = mMenus.options();
			applyOptions();
			saveOptions();
			break;
		case Menus::Action::ApplyDisplay:
			mOptions = mMenus.options();
			applyDisplay();
			saveOptions();
			if (nullptr != mApplication)
				mApplication->saveSettings();
			break;
		default:
			HANAHANU_LOG_INFO("Menus: that menu isn't built yet");
			break;
		}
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
		// original at quitting only)
		mPaused = true;
		const LevelDef& level = *mWorld->level();
		const auto current = std::find_if(mProgress.mLevels.begin(), mProgress.mLevels.end(),
			[&](const Progress::Entry& e) { return e.mId == level.mId; });
		bool gameDone = false;
		if (current != mProgress.mLevels.end())
		{
			const size_t index = size_t(current - mProgress.mLevels.begin());
			gameDone = index == 17;
			mProgress.mLevels[(index + 1) % mProgress.mLevels.size()].mOpen = true;
			mProgress.mLastLevel = int32(index + 1);
		}
		const bool newHelicopter = level.mEnableHelic >= 0 && level.mEnableHelic < 6;
		if (newHelicopter && size_t(level.mEnableHelic) < mProgress.mHelicopters.size())
			mProgress.mHelicopters[size_t(level.mEnableHelic)].mOpen = true;
		if (!mProgressPath.empty())
			mProgress.save(mProgressPath);
		if (gameDone)
		{
			mMenus.openGameDone();
			return;
		}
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
		mMenus.openMissionComplete(stats);
	}

	bool AirStrikeGame::loadLevel(const std::string& id, int difficulty, std::vector<std::string> helicopters, Start start)
	{
		ScriptError scriptError;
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
		mRenderer->setLevel(*level, mMap, mTerrain);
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

	void AirStrikeGame::readExecutableText(const std::filesystem::path& gameFolder)
	{
		// The text the menus take from the player's executable, if it's the one the addresses are for
		const std::filesystem::path path = app::findGameFile(gameFolder, mTitle.mExecutable.mPath);
		std::optional<std::vector<uint8>> bytes = path.empty() ? std::nullopt : file::readBinary(path);
		Executable executable;
		if (!bytes || sha1Hex(bytes->data(), bytes->size()) != mTitle.mExecutable.mSha1 || !executable.load(std::move(*bytes)))
		{
			HANAHANU_LOG_WARNING("{}: {}; the radio talk and the information pages are left out", mTitle.mExecutable.mPath,
				bytes ? "not the known version" : "not found");
			return;
		}
		mMenus.setExecutableText(Menus::readExecutableText(executable));
	}

	void AirStrikeGame::readKeys(const platform::Input& input)
	{
		// The bindings (Options' Configure Controls; per player, the settings' ten actions in its rows' order), two keys
		// each as virtual keys; the joystick's keys from player 1's gamepad and player 2's (with one gamepad, both from it, as
		// the original's one joystick)
		static constexpr std::array<uint32, Menus::BINDINGS> BITS = { PlayerAction::FIRE, PlayerAction::NEXT_WEAPON,
			PlayerAction::MISSILE, PlayerAction::NEXT_MISSILE, PlayerAction::POWER_UP, PlayerAction::NEXT_POWER_UP,
			PlayerAction::AHEAD, PlayerAction::BACK, PlayerAction::LEFT, PlayerAction::RIGHT };
		const std::array<bool, 256> held = heldKeys(input, 0);
		const size_t players = mWorld->multiplayer() ? 2 : 1;
		for (size_t player = 0; player < players; ++player)
		{
			const std::array<bool, 256> playerHeld = (player == 0) ? held : heldKeys(input, int(player));
			for (size_t row = 0; row < Menus::BINDINGS; ++row)
			{
				const std::array<int, 2>& keys = mOptions.mBindings[player][row];
				const bool down = std::any_of(keys.begin(), keys.end(), [&](int key) { return key > 0 && key < 256 && playerHeld[size_t(key)]; });
				// Down every frame while held (as Windows' key repeat sends it again), up once
				bool& was = mKeysHeld[player * Menus::BINDINGS + row];
				if (down || was)
					mWorld->keyAction(int(player), BITS[row], down);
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
		if (pressedOnce(0x1b) && mTitle.mMenus)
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
		// Refresh rate: the frame-rate cap
		mOptions.mFrameRates.clear();
		for (size_t i = 0; i < std::size(FRAME_RATES); ++i)
		{
			mOptions.mFrameRates.push_back((FRAME_RATES[i] > 0) ? std::to_string(FRAME_RATES[i]) + " Hz" : std::string("Unlocked"));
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
		// The game's own: config.ini's names and defaults (Brightness 0.6, the volumes 0.5, Sound3D off, Camera 1,
		// MouseControl on), the bindings as Controls and Controls2
		const JsonValue& game = settings.mGame;
		mOptions.mBrightness = float(std::clamp(game.getNumber("Brightness", 0.6), 0.0, 1.0));
		mOptions.mSfxVolume = float(std::clamp(game.getNumber("SfxVolume", 0.5), 0.0, 1.0));
		mOptions.mMusicVolume = float(std::clamp(game.getNumber("MusicVolume", 0.5), 0.0, 1.0));
		mOptions.mSound3D = game.getBool("Sound3D", false);
		mOptions.mCamera = int(std::clamp<int64>(game.getInt("Camera", 1), 0, 3));
		mOptions.mMouseControl = game.getBool("MouseControl", true);
		mOptions.mBindings = DEFAULT_BINDINGS;
		static constexpr const char* SECTIONS[] = { "Controls", "Controls2" };
		for (size_t player = 0; player < 2; ++player)
		{
			const JsonValue* rows = game.find(SECTIONS[player]);
			if (nullptr == rows || !rows->isArray() || rows->getArray().size() != Menus::BINDINGS)
				continue;
			for (size_t row = 0; row < Menus::BINDINGS; ++row)
			{
				const JsonValue& keys = rows->getArray()[row];
				if (keys.isArray() && keys.getArray().size() == 2)
					mOptions.mBindings[player][row] = { int(keys.getArray()[0].asInt(-1)), int(keys.getArray()[1].asInt(-1)) };
			}
		}
		mMenus.setOptions(mOptions);
	}

	void AirStrikeGame::applyOptions()
	{
		// The volumes at once (0x4224f0), the camera mode and the mouse steering in the world (Brightness: shortcut, kept
		// only: no gamma in the renderers yet; Sound3D: kept only, the 3D sound isn't built)
		mSound.setVolumes(mOptions.mSfxVolume, mOptions.mMusicVolume);
		if (mWorld)
		{
			mWorld->setCameraMode(mOptions.mCamera);
			mWorld->setMouseControl(mOptions.mMouseControl);
		}
	}

	void AirStrikeGame::saveOptions()
	{
		if (nullptr == mApplication)
			return;
		JsonValue& game = mApplication->getSettings().mGame;
		game["Brightness"] = double(mOptions.mBrightness);
		game["SfxVolume"] = double(mOptions.mSfxVolume);
		game["MusicVolume"] = double(mOptions.mMusicVolume);
		game["Sound3D"] = mOptions.mSound3D;
		game["Camera"] = int64(mOptions.mCamera);
		game["MouseControl"] = mOptions.mMouseControl;
		static constexpr const char* SECTIONS[] = { "Controls", "Controls2" };
		for (size_t player = 0; player < 2; ++player)
		{
			JsonValue rows = JsonValue::makeArray();
			for (const std::array<int, 2>& keys : mOptions.mBindings[player])
			{
				JsonValue pair = JsonValue::makeArray();
				pair.push(int64(keys[0]));
				pair.push(int64(keys[1]));
				rows.push(pair);
			}
			game[SECTIONS[player]] = rows;
		}
	}

	void AirStrikeGame::applyDisplay()
	{
		// Options' Apply with the user's mapping: borderless fullscreen, the window's size (windowed), the frame-rate cap,
		// the renderer for the next start (the one running stays)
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
			mApplication->setNextRenderer(RENDERERS[size_t(mOptions.mRenderer)]);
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
