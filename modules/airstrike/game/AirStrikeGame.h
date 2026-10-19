/*
*	The AirStrike games on hanatoka::app: what the three game repos share. A repo describes its title (name, supported
*	versions by their archives' SHA-1, engine branch) and runs AirStrikeGame.
*
*	H2: the first start (the game folder identified and mounted as the game mounts it) and a stand-in picture (the
*	title's logo image centred at 4:3 on black, or black). The game itself follows from H4.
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
#include "hanatoka/app/Game.h"

#include <string>
#include <vector>


namespace hanatoka::airstrike
{

	struct AirStrikeTitle
	{
		app::GameInfo mInfo;
		std::vector<app::GameVersion> mVersions;	// checked in order: a version with more files before its subset
		EngineVersion mEngine = EngineVersion::AirStrike3DII;
		std::string mLogoImage;						// a TGA in the game's files, e.g. "gfx\\logo.tga"; empty: none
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
		AirStrikeTitle mTitle;
		FileSystem mFiles;
		Framebuffer mLogo;							// 0x00RRGGBB, alpha blended over black
		bool mDrawn = false;
	};

}
