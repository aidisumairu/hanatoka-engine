#include "pizzapanic/game/GameSounds.h"
#include "pizzapanic/formats/Sound.h"

#include "hanahanu/core/File.h"
#include "hanahanu/core/Log.h"

#include <algorithm>


namespace hanatoka::pizzapanic
{

	int32 GameSounds::play(std::string_view name, bool single, int32 frequency, int32 volume, int32 pan)
	{
		const SoundSample* sample = findSoundSample(name);
		if (nullptr == sample)
		{
			HANAHANU_LOG_ERROR("Sound {}: not one of the game's", name);
			return -1;
		}
		auto it = mSounds.find(name);
		if (it == mSounds.end())
		{
			const std::string path = std::string("Audio/PP-") + sample->mName + ".ogg";
			std::shared_ptr<audio::PcmSound> sound;
			std::string error;
			if (const std::optional<std::vector<uint8>> data = file::readBinary(mGameFolder / path))
			{
				sound = std::make_shared<audio::PcmSound>();
				if (!audio::decodeOggVorbis(*data, *sound, error))
					sound.reset();
			}
			if (!sound)
				HANAHANU_LOG_ERROR("Sound {}: {}", path, error.empty() ? "missing" : error);
			it = mSounds.emplace(std::string(name), std::move(sound)).first;
		}
		if (!it->second)
			return -1;

		// Snd_Play, Snd_PlayTuned: the values only for a single sample, after its group's last play is stopped
		const bool grouped = single && sample->mGroup >= 0;
		if (single && !grouped)
			frequency = volume = pan = -1;
		if (grouped)
			mMixer.stop(audio::Mixer::VoiceId(mGroupChannels[size_t(sample->mGroup)]));
		const audio::Mixer::VoiceId voice = mMixer.play(it->second, (volume >= 0) ? float(volume) / 255.0f : 1.0f, sample->mLoop);
		if (frequency >= 0)
			mMixer.setRate(voice, frequency);
		if (pan >= 0)
			mMixer.setPan(voice, std::clamp(float(pan - 128) / 127.0f, -1.0f, 1.0f));
		if (grouped)
			mGroupChannels[size_t(sample->mGroup)] = int32(voice);
		return (voice != 0) ? int32(voice) : -1;
	}

}
