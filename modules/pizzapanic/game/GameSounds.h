/*
*	The objects' sounds (Objects.h's SoundOut) played through the game's mixer as FMOD 3 played them: each sample
*	(Sound.h) decoded from the player's copy the first time it plays, looping ones looped; a single sample's group keeps
*	one channel (the last play stopped by the next); FMOD's frequency the voice's rate, volume 0 … 255 its gain, pan
*	0 … 255 (128 the middle) its side.
*
*	  GameSounds sounds(mixer, gameFolder);
*	  world.setSoundOut(&sounds);
*/

#pragma once

#include "pizzapanic/game/Objects.h"
#include "hanatoka/audio/Mixer.h"

#include <array>
#include <filesystem>
#include <map>
#include <memory>
#include <string>


namespace hanatoka::pizzapanic
{

	class GameSounds : public SoundOut
	{
	public:
		GameSounds(audio::Mixer& mixer, std::filesystem::path gameFolder) : mMixer(mixer), mGameFolder(std::move(gameFolder)) {}

		int32 play(std::string_view sample, bool single, int32 frequency, int32 volume, int32 pan) override;
		void stop(int32 channel) override							{ mMixer.stop(audio::Mixer::VoiceId(channel)); }
		void setVolume(int32 channel, int32 volume) override		{ mMixer.setGain(audio::Mixer::VoiceId(channel), float(volume) / 255.0f); }
		void setFrequency(int32 channel, int32 frequency) override	{ mMixer.setRate(audio::Mixer::VoiceId(channel), frequency); }

	private:
		audio::Mixer& mMixer;
		std::filesystem::path mGameFolder;
		std::map<std::string, std::shared_ptr<const audio::PcmSound>, std::less<>> mSounds;		// null: doesn't load
		std::array<int32, 32> mGroupChannels {};	// 0x8fc58c: a group's last play (0: none)
	};

}
