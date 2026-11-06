#include "pizzapanic/game/PizzaPanicGame.h"
#include "pizzapanic/game/DevPanels.h"
#include "pizzapanic/game/MapView.h"
#include "pizzapanic/formats/Sound.h"
#include "pizzapanic/formats/WordList.h"
#include "hanatoka/app/Application.h"
#include "hanatoka/gpu/Renderer.h"

#include "hanahanu/core/File.h"
#include "hanahanu/core/Log.h"
#include "hanahanu/platform/Input.h"
#include "hanahanu/platform/Platform.h"
#include "hanahanu/platform/gpu/GpuBackend.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <initializer_list>
#include <utility>


namespace hanatoka::pizzapanic
{

	namespace
	{
		constexpr int VIEW_WIDTH = 640;				// the game's view (g_screenWidth, g_screenHeight)
		constexpr int VIEW_HEIGHT = 480;
		constexpr size_t WORD_PLAYER = 21;
		constexpr int32 SHOP_PICTURE_ORDER = 75;	// _Shop's draw order (the coins and the skater above it)			// "PLAYER": the profiles' default name
	}

	bool PizzaPanicGame::startup(app::Application& application, const std::filesystem::path& gameFolder, const app::GameVersion* version)
	{
		HANAHANU_LOG_INFO("{} {}: the game's files in {}", mTitle.mInfo.mName, (nullptr != version) ? version->mName : "?",
			platform::pathToUtf8(gameFolder));
		mGameFolder = gameFolder;
		mApplication = &application;
		mSheets = [this](const std::string& path) { return loadGfx(path); };
		mSounds = std::make_unique<GameSounds>(mMixer, gameFolder);
		mObjects.setSoundOut(mSounds.get());
		// 0x426500: the random numbers seeded by the clock's milliseconds
		mObjects.seedRandom(double(uint32(SDL_GetTicks())));
		// The music: the one module, looping; its tunes are start orders (Music_Play)
		if (const std::optional<std::vector<uint8>> music = file::readBinary(gameFolder / MUSIC_FILE))
		{
			std::string musicError;
			if (!mMusic.load(*music, true, musicError))
				HANAHANU_LOG_ERROR("Music {}: {}", MUSIC_FILE, musicError);
		}

		// Settings_Read: settings.bin in the user folder, else the defaults (the profiles named after text 21)
		const std::optional<std::vector<uint8>> words = file::readBinary(gameFolder / "wordlist.txt");
		mWords = words ? parseWordList(*words) : std::vector<std::string>();
		mObjects.setWords(&mWords);
		const std::string defaultName = (mWords.size() > WORD_PLAYER) ? mWords[WORD_PLAYER] : "PLAYER";
		SettingsFile settings = makeDefaultSettings(defaultName);
		const std::filesystem::path settingsPath = application.getUserDataPath() / "settings.bin";
		std::string error;
		const std::optional<std::vector<uint8>> data = file::readBinary(settingsPath);
		if (!data || !parseSettingsFile(*data, settings, error))
		{
			HANAHANU_LOG_INFO("No settings.bin ({}): the defaults", error.empty() ? "none" : error);
			settings = makeDefaultSettings(defaultName);
		}
		mSettingsPath = settingsPath;
		mObjects.getSettings() = std::move(settings);
		// The first profile until the profiles screen picks one; without a file the title's Play names it first
		mObjects.setProfile(0);
		mObjects.getMenu().mFirstRun = !data.has_value();
		mFullscreen = mObjects.getSettings().mFullscreen;		// the options' switch followed from here on
#if defined(__ANDROID__)
		constexpr int64 ASPECT = 2;		// a phone's screen filled (its touch controls there too)
#else
		constexpr int64 ASPECT = 0;
#endif
		mObjects.getMenu().mAspect = int32(std::clamp<int64>(application.getSettings().mEnhancements.getInt("AspectRatio", ASPECT), 0, 2));
		mObjects.getMenu().mFrameRate = application.getSettings().mFrameRate;
		mSmoothMotion = application.getSettings().mEnhancements.getBool("SmoothMotion", false);
		mTouchPlay.setArt(mTitle.mTouchArt);

		// Sys_SetDefaults: the first map; -map=<name> starts at another (Level01, Map, …)
		mPendingMap = application.getCommandLine().getString("map", "Loading");
		if (mPendingMap == "Loading")
			mSplash = std::make_unique<splash::Splash>();
		if (dev::DevMode* const devMode = application.getDevMode())
		{
			addDevPanels(*devMode, application.getWindow(), gameFolder, mMixer, mMusic);
			addPlayPanel(*devMode, mObjects, gameFolder, [this](const std::string& name) { mPendingMap = name; });
		}
		return true;
	}

	void PizzaPanicGame::shutdown(app::Application& application)
	{
		// Settings_Write at exit (0x4178e0), the whole file
		(void)application;
		const std::vector<uint8> data = writeSettingsFile(mObjects.getSettings());
		if (!mSettingsPath.empty() && !file::writeText(mSettingsPath, std::string_view(reinterpret_cast<const char*>(data.data()), data.size())))
			HANAHANU_LOG_ERROR("Couldn't Write Settings: {}", platform::pathToUtf8(mSettingsPath));
	}

	void PizzaPanicGame::applyPendingMap()
	{
		// Map_ApplyPending: a map change is the game's state switch
		if (mPendingMap.empty())
			return;
		const std::string name = std::exchange(mPendingMap, std::string());
		const std::string path = "Maps/" + name;
		MapFile map;
		// Hanatoka's splash: no map of the game's
		if (name != "Hanatoka")
		{
			const std::optional<std::vector<uint8>> data = file::readBinary(mGameFolder / path);
			std::string error;
			if (!data || !parseMap(path, *data, map, error))
			{
				// The game would end with "File missing or corrupt"; the last map stays
				HANAHANU_LOG_ERROR("Map {}: {}", path, data ? error : "missing");
				return;
			}
		}
		mMap = std::move(map);
		mMapName = name;
		// The game's state by the map's name (any other map a level); only levels make _DrawDecors
		const GameState gameState = gameStateFor(name);
		const bool level = gameState == GameState::Level;
		mObjects.setGameState(gameState);
		mObjects.setMapName(name);
		// The level chosen before it begins (Level_Begin keeps its result in the profile's slot): the world map's marker
		// sets it; the same from the name (a race's thresholds from its marker in Maps/Map) for a `-map=` start
		LevelState& state = mObjects.getLevel();
		state.mRace = level && name.starts_with("Race");
		if (name.starts_with("Level"))
			state.mNumber = std::atoi(name.c_str() + 5);
		if (state.mRace)
		{
			state.mNumber = std::atoi(name.c_str() + 4);
			MapFile worldMap;
			std::string mapError;
			if (const std::optional<std::vector<uint8>> worldData = file::readBinary(mGameFolder / "Maps/Map");
				worldData && parseMap("Maps/Map", *worldData, worldMap, mapError))
				for (const MapObject& marker : worldMap.mObjects)
					if (marker.mType == "Race" && marker.mInts[0] == state.mNumber)
						state.mStarCoins = { marker.mInts[1], marker.mInts[2], marker.mInts[3] };
		}
		mObjects.begin(mMap, level, VIEW_WIDTH, VIEW_HEIGHT, mSheets);
		mHeld = 0;
		HANAHANU_LOG_INFO("Map {}: {} layers, {} objects", name, mMap.mLayers.size(), mMap.mObjects.size());
	}

	const GfxImage* PizzaPanicGame::loadGfx(const std::string& path)
	{
		auto [it, added] = mImages.try_emplace(path);
		if (added && !path.empty())
		{
			const std::optional<std::vector<uint8>> data = file::readBinary(mGameFolder / path);
			auto image = std::make_unique<GfxImage>();
			std::string error;
			if (data && parseGfx(path, *data, *image, error))
				it->second = std::move(image);
			else
				HANAHANU_LOG_ERROR("Image {}: {}", path, data ? error : "missing");
		}
		return it->second.get();
	}

	void PizzaPanicGame::drawView(Framebuffer& image)
	{
		// Game_ViewDraw: the camera kept in the Main layer (Camera_Set), each layer scrolled to it times its factors.
		// Widescreen (Hanatoka's): the game's 640 × 480 view and camera unchanged, the drawn view as wide as the image round
		// it and kept in Main (a narrower Main centred); the HUD, menus, pause and cursor where the game's view lies
		image.fill(0);
		// Without layers (the menus) only the objects and the HUD: the game's view centred in a wider image
		const MapLayer* main = mMap.mLayers.empty() ? nullptr : &mMap.mLayers[findMainLayer(mMap)];
		const auto [cameraX, cameraY] = (nullptr != main)
			? clampScroll(*main, mObjects.getCameraX(), mObjects.getCameraY(), VIEW_WIDTH, VIEW_HEIGHT)
			: std::pair(mObjects.getCameraX(), mObjects.getCameraY());
		const int width = image.getWidth();
		float drawX = (nullptr != main) ? cameraX : cameraX - float((width - VIEW_WIDTH) / 2);
		if (width > VIEW_WIDTH && nullptr != main)
		{
			const float mainWidth = float(main->mWidth * MAP_TILE_SIZE);
			drawX = (main->mWrapX == 0 && mainWidth <= float(width)) ? std::floor((mainWidth - float(width)) * 0.5f)
				: clampScroll(*main, float(int(cameraX) - (width - VIEW_WIDTH) / 2), cameraY, width, VIEW_HEIGHT).first;
		}
		mViewOffset = int(cameraX) - int(drawX);
		for (const MapLayer& mapLayer : mMap.mLayers)
		{
			// Main from the objects' working copy (the coins taken cleared)
			const MapLayer& layer = (&mapLayer == main) ? *mObjects.getMainLayer() : mapLayer;
			const GfxImage* tiles = loadGfx(layer.mTileSet);
			if (nullptr == tiles)
				continue;
			auto [x, y] = clampScroll(layer, float(int(drawX)) * layer.mValues[2], float(int(cameraY)) * layer.mValues[3],
				width, VIEW_HEIGHT);
			if (drawX < 0.0f)
				x = drawX * layer.mValues[2];
			// The subway's scroll is the train's (Layer_SetScroll skipped)
			if (&mapLayer == mObjects.getSubway())
				std::tie(x, y) = std::pair(mObjects.getSubwayX() - float(mViewOffset), layer.mValues[1]);
			// Widescreen: a layer narrower than the drawn view (Level01's sky, 640 wide) repeated across it
			if (layer.mWrapX == 0 && drawX >= 0.0f && int(layer.mWidth) * MAP_TILE_SIZE < width)
			{
				MapLayer repeated = layer;
				repeated.mWrapX = -1;
				drawLayer(image, repeated, *tiles, int(x), int(y), mObjects.getTileRemap(layer.mTileSet));
			}
			else
				drawLayer(image, layer, *tiles, int(x), int(y), mObjects.getTileRemap(layer.mTileSet));
		}
		// The objects after the last layer (g_objectLayer); a menu's (the shop's) in the game's view below
		if (nullptr != main)
			mObjects.draw(image, mSheets, int(drawX), int(cameraY));
		// What is drawn in the game's view: straight into the image, or (wider) into a copy of its part, put back after
		const auto inView = [&](const auto& draw, int offset)
		{
			if (width == VIEW_WIDTH)
				return draw(image);
			mViewImage.resize(VIEW_WIDTH, VIEW_HEIGHT);
			for (int row = 0; row < VIEW_HEIGHT; ++row)
				std::copy_n(image.getRow(row) + offset, VIEW_WIDTH, mViewImage.getRow(row));
			draw(mViewImage);
			for (int row = 0; row < VIEW_HEIGHT; ++row)
				std::copy_n(mViewImage.getRow(row), VIEW_WIDTH, image.getRow(row) + offset);
		};
		// The pause and a race's end panel centred in the image (not where the game's view lies at a map's ends), the
		// cursor and the mouse with them
		mUiOffset = (mObjects.getMenu().mPauseMenu || (mObjects.isLevel() && mObjects.getLevel().mDone)) ? (width - VIEW_WIDTH) / 2
			: mViewOffset;
		// Game_DrawHud, the fade over all: a level's and the world map's HUD over the whole image (at its edges), the rest in
		// the game's view
		if (mObjects.isLevel())
			drawLevelHud(mObjects, image, mSheets, int(drawX), int(cameraY));
		else if (mObjects.getGameState() == GameState::Map)
			drawMapHud(mObjects, image, mSheets, mViewOffset);
		if (nullptr == main)
		{
			// The shop: its picture (_Shop) in the game's view, the coins and the skater over the whole image after the
			// sides, the shutter and the wipe across it
			const bool shop = mObjects.getGameState() == GameState::Shop;
			inView([&](Framebuffer& view)
			{
				mObjects.draw(view, mSheets, int(cameraX), int(cameraY), INT32_MIN, shop ? SHOP_PICTURE_ORDER : INT32_MAX);
				if (!shop)
					drawMenu(mObjects, view, mSheets);
			}, mViewOffset);
			// Widescreen: the screen's edge columns drawn on across the sides (the menus' backgrounds are plain or shaded
			// top to bottom there)
			for (int row = 0; row < VIEW_HEIGHT && width > VIEW_WIDTH; ++row)
			{
				uint32* const pixels = image.getRow(row);
				std::fill(pixels, pixels + mViewOffset, pixels[mViewOffset]);
				std::fill(pixels + mViewOffset + VIEW_WIDTH, pixels + width, pixels[mViewOffset + VIEW_WIDTH - 1]);
			}
			if (shop)
			{
				mObjects.draw(image, mSheets, int(drawX), int(cameraY), SHOP_PICTURE_ORDER + 1);
				drawShopCover(mObjects, image);
			}
		}
		inView([&](Framebuffer& view)
		{
			if (mObjects.isLevel() || mObjects.getGameState() == GameState::Map)
				drawPause(mObjects, view, mSheets);
			// In full screen the game's own cursor (System.gfx's first frame) while the mouse isn't held, not on Loading
			if (mGameCursor && !mObjects.isMouseCaptured() && mObjects.getGameState() != GameState::Loading)
				if (const GfxImage* system = loadGfx(SYSTEM_GFX))
					blitFrame(view, *system, 0, int(mObjects.getMouseX()), int(mObjects.getMouseY()));
		}, mUiOffset);
		mObjects.drawFade(image, mSheets, mViewOffset);
		if (mObjects.isLevel())
			inView([&](Framebuffer& view) { drawEndPanel(mObjects, view, mSheets); }, mUiOffset);
	}

	void PizzaPanicGame::drawSplash(app::FrameContext& context)
	{
		// Hanatoka's splash at the window's resolution in the image's shape, its clock the map's ticks; the fade's cells
		// (drawFade's) over it as quads of their frames, so it comes and goes as every screen of the game
		gpu::Renderer* const renderer = context.mRenderer;
		SDL_Window* const window = (nullptr != mApplication) ? mApplication->getWindow().getSdlWindow() : nullptr;
		const GfxImage* system = loadGfx(SYSTEM_GFX);
		int pixelsWide = 0, pixelsHigh = 0;
		if (nullptr == renderer || nullptr == mSplash || nullptr == window || nullptr == system
			|| !SDL_GetWindowSizeInPixels(window, &pixelsWide, &pixelsHigh) || pixelsHigh <= 0)
			return;
		const int imageWidth = context.mImage->getWidth();
		const int height = pixelsHigh, width = int(int64(height) * imageWidth / VIEW_HEIGHT);
		if (mFadeRenderer != renderer || mFadeGeneration != platform::gpu::getGeneration())
		{
			// The frames in their full boxes, keyed pixels clear (the textures of a switched backend are gone)
			mFadeRenderer = renderer;
			mFadeGeneration = platform::gpu::getGeneration();
			for (size_t n = 0; n < mFadeTextures.size(); ++n)
			{
				mFadeTextures[n] = gpu::NO_TEXTURE;
				if (459 + n >= system->mFrames.size())
					continue;
				const GfxFrame& frame = system->mFrames[459 + n];
				std::vector<uint32> texels(size_t(frame.mFullWidth) * size_t(std::max(frame.mFullHeight, 0)), 0);
				for (int y = 0; y < frame.mHeight; ++y)
					for (int x = 0; x < frame.mWidth; ++x)
						if (const int tx = frame.mOffsetX + x, ty = frame.mOffsetY + y; tx >= 0 && tx < frame.mFullWidth && ty >= 0 && ty < frame.mFullHeight)
						{
							const uint8* p = &system->mPixels[(size_t(frame.mY + y) * system->mWidth + size_t(frame.mX + x)) * 4];
							texels[size_t(ty) * size_t(frame.mFullWidth) + size_t(tx)] = (p[3] != 0 ? 0xff000000u : 0u)
								| (uint32(p[0]) << 16) | (uint32(p[1]) << 8) | p[2];
						}
				if (!texels.empty())
					mFadeTextures[n] = renderer->createTexture(frame.mFullWidth, frame.mFullHeight, texels.data(), false);
			}
		}
		const float scale = float(height) / float(VIEW_HEIGHT);
		mSplash->draw(*renderer, width, height, float(mObjects.getTickCount()) * 0.004f, splash::Splash::LENGTH, [&]
		{
			gpu::DrawState state;
			state.mDepthTest = state.mDepthWrite = false;
			state.mCull = gpu::Cull::None;
			state.mBlend = true;
			state.mSrcBlend = gpu::Blend::SrcAlpha;
			state.mDestBlend = gpu::Blend::InvSrcAlpha;
			gpu::TextureStage& stage = state.mStages[0];
			stage.mColorOp = stage.mAlphaOp = gpu::TextureOp::Modulate;
			stage.mColorArg2 = stage.mAlphaArg2 = gpu::TextureArg::Diffuse;
			stage.mAddressU = stage.mAddressV = gpu::Address::Clamp;
			const int first = -((mViewOffset + 31) / 32), last = (imageWidth - mViewOffset + 31) / 32;
			for (int row = 0; row < 15; ++row)
				for (int column = first; column < last; ++column)
				{
					const int cell = mObjects.fadeCell(column, row) - 459;
					if (cell < 0 || cell >= int(mFadeTextures.size()) || gpu::NO_TEXTURE == mFadeTextures[size_t(cell)])
						continue;
					stage.mTexture = mFadeTextures[size_t(cell)];
					const float x = float(mViewOffset + column * 32) * scale, y = float(row * 32) * scale, size = 32.0f * scale;
					std::array<gpu::Vertex, 4> v;
					for (int corner = 0; corner < 4; ++corner)
					{
						v[size_t(corner)].mPosition = { x + float(corner & 1) * size, y + float(corner >> 1) * size, 0.0f };
						v[size_t(corner)].mTexCoords0 = { float(corner & 1), float(corner >> 1) };
					}
					renderer->draw(state, gpu::Primitive::TriangleStrip, v.data(), uint32(v.size()));
				}
		});
	}

	void PizzaPanicGame::runFrame(app::FrameContext& context)
	{
		// Game_Frame: the time step in 4 ms ticks, the map switch, the views drawn
		mClockMs += context.mSeconds * 1000.0;
		// Widescreen (Hanatoka's, the options' second switch: settings.json's Enhancements.AspectRatio): the image 480 high,
		// 4:3, 16:9 or the window's shape
		if (nullptr != context.mImage && nullptr != mApplication)
		{
			int pixelsWide = (mObjects.getMenu().mAspect == 1) ? 16 : 4, pixelsHigh = (mObjects.getMenu().mAspect == 1) ? 9 : 3;
			if (SDL_Window* window = mApplication->getWindow().getSdlWindow(); mObjects.getMenu().mAspect == 2 && nullptr != window)
				SDL_GetWindowSizeInPixels(window, &pixelsWide, &pixelsHigh);
			const int width = (pixelsHigh > 0) ? std::clamp(int(int64(VIEW_HEIGHT) * pixelsWide / pixelsHigh) & ~1, VIEW_WIDTH, VIEW_WIDTH * 4)
				: VIEW_WIDTH;
			if (width != context.mImage->getWidth() || context.mImage->getHeight() != VIEW_HEIGHT)
				context.mImage->resize(width, VIEW_HEIGHT);
		}
		// Widescreen: the HUD's edges from the game's view's (last frame's place), for what flies to it
		if (nullptr != context.mImage)
			mObjects.setHudShift(-mViewOffset, context.mImage->getWidth() - VIEW_WIDTH - mViewOffset);
		mTicks = mTimeStep.advance(int64(mClockMs));
		applyPendingMap();
		// Hanatoka's splash after the loading screen where it can draw (a renderer); its jingle while it shows
		mObjects.getMenu().mSplash = nullptr != mSplash && mSplash->hasLogo() && nullptr != context.mRenderer;
		const bool inSplash = mObjects.getGameState() == GameState::Hanatoka;
		if (inSplash && 0 == mJingle && nullptr != mSplash && nullptr != mSplash->jingle())
			mJingle = mMixer.play(mSplash->jingle(), 1.0f, false);
		else if (!inSplash && nullptr != mSplash && mObjects.getGameState() != GameState::Loading)
		{
			// Over: the jingle, the logo's and the fade's textures gone
			if (0 != mJingle)
				mMixer.stop(std::exchange(mJingle, 0));
			if (gpu::Renderer* const renderer = context.mRenderer)
			{
				renderer->presentImage();
				mSplash->release(*renderer);
				if (mFadeRenderer == renderer && mFadeGeneration == platform::gpu::getGeneration())
					for (const uint32 texture : mFadeTextures)
						if (gpu::NO_TEXTURE != texture)
							renderer->destroyTexture(texture);
			}
			mSplash.reset();
		}

		// Game_ViewDraw: the buttons (the keys Sys_SetDefaults sets, and every gamepad: user, 2026-11-03, always on through
		// SDL, plugged in or out any time) and the mouse, then the objects' ticks
		uint32 held = 0;
		if (const platform::Input* input = context.mInput)
		{
			float x = -1.0f, y = -1.0f, scale = 0.0f;
			const bool down = input->isMouseDown(SDL_BUTTON_LEFT - 1);
			if (nullptr != context.mImage && mouseInImage(*input, context.mImage->getWidth(), context.mImage->getHeight(), x, y, &scale))
				x -= float(mUiOffset);
			mObjects.setMouse(x, y, down && !mMouseHeld, down);
			mMouseHeld = down;
			// The held mouse's motion in the image's pixels (Input_MouseDelta: whole pixels, the rest kept)
			const float motion = mMouseCaptured ? input->getMouseDeltaX() * scale + mMouseCarry : 0.0f;
			mMouseCarry = motion - std::trunc(motion);
			mObjects.setMouseMotion(int32(motion), input->isMouseDown(SDL_BUTTON_RIGHT - 1));
			// The gamepads (0x41df40's joystick: the stick past 14000 / 50000 of 0 … 65535; here also the d-pad): A, B, X the
			// buttons 1-3 (shift, control, space), Start Escape (the pause)
			for (const platform::GamepadState& pad : input->getGamepads())
			{
				const float stickX = pad.mAxes[SDL_GAMEPAD_AXIS_LEFTX], stickY = pad.mAxes[SDL_GAMEPAD_AXIS_LEFTY];
				const auto button = [&](SDL_GamepadButton b) { return pad.mButtons[size_t(b)]; };
				held |= ((stickX < -0.5727f || button(SDL_GAMEPAD_BUTTON_DPAD_LEFT)) ? BUTTON_LEFT : 0)
					| ((stickX > 0.5259f || button(SDL_GAMEPAD_BUTTON_DPAD_RIGHT)) ? BUTTON_RIGHT : 0)
					| ((stickY < -0.5727f || button(SDL_GAMEPAD_BUTTON_DPAD_UP)) ? BUTTON_UP : 0)
					| ((stickY > 0.5259f || button(SDL_GAMEPAD_BUTTON_DPAD_DOWN)) ? BUTTON_DOWN : 0)
					| (button(SDL_GAMEPAD_BUTTON_SOUTH) ? BUTTON_SHIFT : 0) | (button(SDL_GAMEPAD_BUTTON_EAST) ? BUTTON_CONTROL : 0)
					| (button(SDL_GAMEPAD_BUTTON_WEST) ? BUTTON_SPACE : 0) | (button(SDL_GAMEPAD_BUTTON_START) ? BUTTON_ESCAPE : 0);
			}
			// The keys typed (a name's): the characters as the keyboard's layout gives them, Enter, Escape, backspace; any other
			// key KEY_OTHER (the cheats keep every key)
			std::string typed;
			const SDL_Keymod shift = (input->isKeyDown(SDL_SCANCODE_LSHIFT) || input->isKeyDown(SDL_SCANCODE_RSHIFT)) ? SDL_KMOD_SHIFT : SDL_KMOD_NONE;
			for (int scancode = 0; scancode < platform::KEY_COUNT; ++scancode)
			{
				if (!input->wasKeyPressed(scancode))
					continue;
				if (scancode == SDL_SCANCODE_RETURN || scancode == SDL_SCANCODE_KP_ENTER)
					typed += '\r';
				else if (scancode == SDL_SCANCODE_ESCAPE)
					typed += '\x1b';
				else if (scancode == SDL_SCANCODE_BACKSPACE)
					typed += '\b';
				else if (const SDL_Keycode key = SDL_GetKeyFromScancode(SDL_Scancode(scancode), shift, false); key >= 32 && key < 256)
					typed += char(key);
				else
					typed += KEY_OTHER;
			}
			if ((held & BUTTON_ESCAPE) != 0 && (mHeld & BUTTON_ESCAPE) == 0)
				typed += '';
			updateTouch(context, held, typed);
			mObjects.setTyped(std::move(typed));
			const std::pair<uint32, std::initializer_list<int>> keys[] = {
				{ BUTTON_LEFT, { SDL_SCANCODE_LEFT } }, { BUTTON_RIGHT, { SDL_SCANCODE_RIGHT } },
				{ BUTTON_UP, { SDL_SCANCODE_UP } }, { BUTTON_DOWN, { SDL_SCANCODE_DOWN } },
				{ BUTTON_SHIFT, { SDL_SCANCODE_LSHIFT, SDL_SCANCODE_RSHIFT } },
				{ BUTTON_CONTROL, { SDL_SCANCODE_LCTRL, SDL_SCANCODE_RCTRL } }, { BUTTON_SPACE, { SDL_SCANCODE_SPACE } },
				{ BUTTON_ENTER, { SDL_SCANCODE_RETURN, SDL_SCANCODE_KP_ENTER } }, { BUTTON_ESCAPE, { SDL_SCANCODE_ESCAPE } } };
			for (const auto& [button, scancodes] : keys)
				for (const int scancode : scancodes)
					if (input->isKeyDown(scancode))
						held |= button;
		}
		mObjects.setButtons(held, held & ~mHeld);
		mHeld = held;
		for (uint32 n = 0; n < mTicks; ++n)
			mObjects.tick();
		// The widescreen switch kept in settings.json; switched in a window (not maximized), the window made 16:9 or 4:3 at
		// its height, so the change shows (Auto keeps the window as it is)
		if (const int32 aspect = mObjects.getMenu().mAspect;
			nullptr != mApplication && aspect != mApplication->getSettings().mEnhancements.getInt("AspectRatio", -1))
		{
			mApplication->getSettings().mEnhancements["AspectRatio"] = int64(aspect);
			mApplication->getSettings().mEnhancements.remove("Widescreen");		// the earlier switch's key
			SDL_Window* const window = mApplication->getWindow().getSdlWindow();
			int width = 0, height = 0;
			if (nullptr != window && !mApplication->getWindow().isFullscreen() && (SDL_GetWindowFlags(window) & SDL_WINDOW_MAXIMIZED) == 0
				&& SDL_GetWindowSize(window, &width, &height) && height > 0)
				if (aspect != 2)
					SDL_SetWindowSize(window, (aspect == 1) ? height * 16 / 9 : std::min(width, height * 4 / 3), height);
		}
		// The options' frame rate cap (kept in settings.json)
		if (const int32 rate = mObjects.getMenu().mFrameRate; nullptr != mApplication && rate != mApplication->getSettings().mFrameRate)
		{
			mApplication->setFrameRate(rate);
			mApplication->getSettings().mFrameRate = rate;
		}
		// Options_SwitchScreen: the options' switch changed, the window switched
		if (const int32 fullscreen = mObjects.getSettings().mFullscreen; fullscreen != mFullscreen)
		{
			if (nullptr != mApplication)
				mApplication->getWindow().setFullscreen(fullscreen != 0);
			mFullscreen = fullscreen;
		}
		// Full screen: the system's cursor hidden for the game's own
		const bool gameCursor = nullptr != mApplication && mApplication->getWindow().isFullscreen() && nullptr != context.mInput;
		if (gameCursor != mGameCursor)
		{
			mGameCursor = gameCursor;
			if (gameCursor)
				SDL_HideCursor();
			else
				SDL_ShowCursor();
		}
		// Mouse_Capture: the cursor hidden and the motion relative while the game holds the mouse (not while the dev UI
		// has the input)
		const bool capture = mObjects.isMouseCaptured() && nullptr != context.mInput && context.mInput->hasMouse();
		SDL_Window* const window = (nullptr != mApplication) ? mApplication->getWindow().getSdlWindow() : nullptr;
		if (capture != mMouseCaptured && nullptr != window && SDL_SetWindowRelativeMouseMode(window, capture))
		{
			mMouseCaptured = capture;
			mMouseCarry = 0.0f;
		}
		if (mObjects.getMenu().mQuit && nullptr != mApplication)
			mApplication->requestQuit();
		// FMOD's volumes (the options change them): the song's this × 7 of 256 (× 3 while the pause menu shows), the
		// effects' this × 12 of 255
		const SettingsFile& settings = mObjects.getSettings();
		mMusicGain = std::min(float(settings.mMusicVolume * mObjects.getMenu().mMusicScale) / 256.0f, 1.0f);
		mEffectsGain = std::min(float(settings.mEffectsVolume * 12) / 255.0f, 1.0f);
		// The fade's map switch (applied next frame, as Map_ApplyPending), the tune asked for (Music_Play: the same again
		// does nothing)
		if (std::string next = mObjects.takePendingMap(); !next.empty())
			mPendingMap = std::move(next);
		if (const int32 tune = mObjects.takeTune(); tune >= 0 && tune < int32(MUSIC_TUNE_ORDERS.size()) && tune != mTune)
		{
			mTune = tune;
			mMusic.setOrder(MUSIC_TUNE_ORDERS[size_t(tune)]);
		}

		// Hanatoka's smooth motion (settings.json's Enhancements.SmoothMotion): drawn between the ticks
		if (mSmoothMotion)
			mObjects.blend(mTimeStep.fraction(mClockMs));
		drawView(*context.mImage);
		mObjects.unblend();
		if (mObjects.getGameState() == GameState::Hanatoka)
			drawSplash(context);

		if (nullptr != context.mAudio)
		{
			mAudioFrames += context.mSeconds * double(context.mAudioSampleRate);
			const size_t frames = size_t(mAudioFrames);
			mAudioFrames -= double(frames);
			mAudioBuffer.assign(frames * 2, 0.0f);
			mMixer.mixInto(mAudioBuffer.data(), frames, context.mAudioSampleRate);
			for (float& sample : mAudioBuffer)
				sample *= mEffectsGain;
			mMusic.mixInto(mAudioBuffer.data(), frames, context.mAudioSampleRate, mMusicGain);
			audio::appendPcm16(*context.mAudio, mAudioBuffer);
		}
	}

	void PizzaPanicGame::updateTouch(app::FrameContext& context, uint32& held, std::string& typed)
	{
		// On a touchscreen with the title's art: the controls laid out over the game's rectangle, shown in a level or on
		// the world map while not paused (nor at a race's end); a finger on no control is the mouse (the menus, the
		// receipt, the pause's items)
		platform::TouchControls* const touch = context.mTouch;
		SDL_Window* const window = (nullptr != mApplication) ? mApplication->getWindow().getSdlWindow() : nullptr;
		const bool active = nullptr != touch && nullptr != window && nullptr != context.mImage && nullptr != context.mInput
			&& context.mInput->hasTouchscreen() && mTouchPlay.hasArt();
		if (!active)
		{
			if (mTouchOverlayOn && nullptr != mApplication)
				mApplication->getWindow().uploadOverlay(nullptr);
			mTouchOverlayOn = false;
			return;
		}
		TouchPlay::Frame frame;
		int width = 0, height = 0, pixelsWide = 0, pixelsHigh = 0, safeX = 0, safeY = 0, safeWidth = 0, safeHeight = 0;
		SDL_GetWindowSize(window, &width, &height);
		SDL_GetWindowSizeInPixels(window, &pixelsWide, &pixelsHigh);
		mApplication->getWindow().getSafeArea(safeX, safeY, safeWidth, safeHeight);
		const Framebuffer& image = *context.mImage;
		const platform::gpu::Rect rect = platform::gpu::computeGameRect(pixelsWide, pixelsHigh, image.getWidth(), image.getHeight(),
			mApplication->getWindow().getPresentation());
		frame.mWidth = float(width);
		frame.mHeight = float(height);
		frame.mSafeX = float(safeX);
		frame.mSafeY = float(safeY);
		frame.mSafeWidth = float(safeWidth);
		frame.mSafeHeight = float(safeHeight);
		frame.mContentScale = mApplication->getWindow().getContentScale();
		frame.mDensity = std::max(SDL_GetWindowPixelDensity(window), 0.01f);
		frame.mRectX = rect.mX;
		frame.mRectY = rect.mY;
		frame.mRectWidth = rect.mWidth;
		frame.mRectHeight = rect.mHeight;
		frame.mImageWidth = image.getWidth();
		frame.mImageHeight = image.getHeight();
		// Under the HUD's pizzas (Sprites.gfx 12 at the image's right less 40, 10 down)
		const GfxImage* sprites = loadGfx(SPRITES_GFX);
		const GfxFrame* pizza = (nullptr != sprites && sprites->mFrames.size() > 12) ? &sprites->mFrames[12] : nullptr;
		frame.mPauseX = float(image.getWidth() - 40 + ((nullptr != pizza) ? pizza->mFullWidth : 32));
		frame.mPauseY = 10.0f + float((nullptr != pizza) ? pizza->mFullHeight : 28);
		mTouchPlay.layout(*touch, frame);
		const MenuState& menu = mObjects.getMenu();
		const bool inPlay = !menu.mPaused && (mObjects.getGameState() == GameState::Map
			|| (mObjects.isLevel() && !mObjects.getLevel().mDone));
		mTouchPlay.update(*touch, inPlay);
		held |= mTouchPlay.buttons(*touch);
		if (mTouchPlay.pausePressed(*touch))
			typed += '';

		// The free fingers as the mouse: its place in the game's view, the left button while one is down
		bool pressed = false;
		for (const platform::TouchEvent& event : touch->getFreeEvents())
		{
			if (rect.mWidth > 0.0f && rect.mHeight > 0.0f)
			{
				mTouchMouseX = (event.mX * frame.mDensity - rect.mX) * float(image.getWidth()) / rect.mWidth - float(mUiOffset);
				mTouchMouseY = (event.mY * frame.mDensity - rect.mY) * float(image.getHeight()) / rect.mHeight;
			}
			if (event.mKind == platform::TouchEventKind::Down)
			{
				pressed = pressed || !mTouchMouseHeld;
				mTouchMouseHeld = true;
			}
			else if (event.mKind == platform::TouchEventKind::Up || event.mKind == platform::TouchEventKind::Cancel)
				mTouchMouseHeld = false;
		}
		if (pressed || mTouchMouseHeld || !touch->getFreeEvents().empty())
			mObjects.setMouse(mTouchMouseX, mTouchMouseY, pressed, mTouchMouseHeld);

		// Drawn into the window's overlay at the game rectangle's pixels
		const int overlayWidth = std::max(int(std::lround(rect.mWidth)), 1), overlayHeight = std::max(int(std::lround(rect.mHeight)), 1);
		if (overlayWidth != mTouchOverlay.getWidth() || overlayHeight != mTouchOverlay.getHeight())
			mTouchOverlay.resize(overlayWidth, overlayHeight);
		if (mTouchPlay.isShown() || mTouchOverlayOn)
		{
			mTouchPlay.draw(*touch, mTouchOverlay);
			mApplication->getWindow().uploadOverlay(mTouchPlay.isShown() ? &mTouchOverlay : nullptr);
			mTouchOverlayOn = mTouchPlay.isShown();
		}
	}

	bool PizzaPanicGame::mouseInImage(const platform::Input& input, int imageWidth, int imageHeight, float& x, float& y, float* scale) const
	{
		int pixelsWide = 0, pixelsHigh = 0;
		SDL_Window* const window = (nullptr != mApplication) ? mApplication->getWindow().getSdlWindow() : nullptr;
		if (nullptr == window || imageWidth <= 0 || imageHeight <= 0 || !SDL_GetWindowSizeInPixels(window, &pixelsWide, &pixelsHigh)
			|| pixelsWide <= 0 || pixelsHigh <= 0)
			return false;
		const platform::gpu::Rect rect = platform::gpu::computeGameRect(pixelsWide, pixelsHigh, imageWidth, imageHeight,
			mApplication->getWindow().getPresentation());
		if (rect.mWidth <= 0.0f || rect.mHeight <= 0.0f)
			return false;
		const float density = std::max(SDL_GetWindowPixelDensity(window), 0.01f);
		x = (input.getMouseX() * density - rect.mX) * float(imageWidth) / rect.mWidth;
		y = (input.getMouseY() * density - rect.mY) * float(imageHeight) / rect.mHeight;
		if (nullptr != scale)
			*scale = density * float(imageWidth) / rect.mWidth;
		return true;
	}

}
