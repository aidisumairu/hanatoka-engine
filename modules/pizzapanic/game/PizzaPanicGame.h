/*
*	Pizza Panic on hanatoka::app: the game repo describes its title (name, supported versions by their files' SHA-1) and
*	runs PizzaPanicGame.
*
*	P0: the first start sets up the data (Maps/, Graphics/, TileSets/, Audio/, wordlist.txt; no executable: the user,
*	2026-10-28), later starts play from that copy; a stand-in picture until the game (P3-P5). The dev mode's Files panel
*	(DevPanels.h) views the formats and plays the sounds through the game's mixer.
*
*	  int main(int argc, char* argv[])
*	  {
*	      hanatoka::pizzapanic::PizzaPanicGame game(makeTitle());
*	      return hanatoka::app::run(argc, argv, game);
*	  }
*/

#pragma once

#include "hanatoka/app/Game.h"
#include "hanatoka/audio/Mixer.h"
#include "hanatoka/audio/ModulePlayer.h"

#include <vector>


namespace hanatoka::pizzapanic
{

	struct PizzaPanicTitle
	{
		app::GameInfo mInfo;
		std::vector<app::GameVersion> mVersions;
	};

	class PizzaPanicGame : public app::Game
	{
	public:
		explicit PizzaPanicGame(PizzaPanicTitle title) : mTitle(std::move(title)) {}

		app::GameInfo getInfo() const override							{ return mTitle.mInfo; }
		std::vector<app::GameVersion> getSupportedVersions() const override	{ return mTitle.mVersions; }

		bool startup(app::Application& application, const std::filesystem::path& gameFolder, const app::GameVersion* version) override;
		void runFrame(app::FrameContext& context) override;

	private:
		PizzaPanicTitle mTitle;
		audio::Mixer mMixer;
		audio::ModulePlayer mMusic;
		std::vector<float> mAudioBuffer;
		double mAudioFrames = 0.0;					// the frame's share of samples, the fraction carried over
	};

}
