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
#include "airstrike/game/LevelRenderer.h"
#include "airstrike/game/Menus.h"
#include "airstrike/game/Sound.h"
#include "airstrike/game/World.h"
#include "airstrike/world/Terrain.h"
#include "hanatoka/app/Game.h"

#include <array>
#include <memory>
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
		// The menus as read from AirStrike 3D II (docs/game/menus.md); off: the first level at once (Gulf Thunder's own
		// interface.tga is laid out differently, AirStrike 3D's menus aren't read)
		bool mMenus = false;
		// The progress' defaults (the executable's tables: the levels and helicopters open, the top scores) and the
		// helicopters' names as Choose Helicopter shows them (0x49cbec), in the progress' helicopter order
		Progress mProgress;
		std::vector<std::string> mHelicopterNames;
	};

	class AirStrikeGame : public app::Game
	{
	public:
		explicit AirStrikeGame(AirStrikeTitle title) : mTitle(std::move(title)) {}

		app::GameInfo getInfo() const override							{ return mTitle.mInfo; }
		std::vector<app::GameVersion> getSupportedVersions() const override	{ return mTitle.mVersions; }

		bool startup(app::Application& application, const std::filesystem::path& gameFolder, const app::GameVersion* version) override;
		void runFrame(app::FrameContext& context) override;

	private:
		// A new game at this level (empty: the first), with the difficulty (0 … 4) and a helicopter object per player
		// (empty: the first helicopter)
		bool loadLevel(const std::string& id, int difficulty = 2, std::vector<std::string> helicopters = {});
		void setMenuContent();
		void drawLogo(Framebuffer& image);
		void readKeys(const platform::Input& input);
		// The menus' input (0x415d20's messages: the mouse in the 800 × 600 space, the presses since the last frame) and
		// what an activated item asks for
		void runMenus(const platform::Input& input);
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
		Menus mMenus{ mSound };
		Progress mProgress;
		std::filesystem::path mProgressPath;
		Layer2D mMenuLayer;
		std::vector<Quad2D> mQuads;					// the HUD's records, then the menus' (one 2D pass)
		app::Application* mApplication = nullptr;
		std::array<bool, 7> mMenuKeysHeld = {};		// the menus' keys and the two buttons, held last frame
		std::array<bool, 10> mKeysHeld = {};		// per binding (the ten actions of the settings)
		SDL_Window* mWindow = nullptr;
		bool mCursorCaptured = false;
	};

}
