#include "airstrike/game/Sound.h"

#include "airstrike/formats/FileSystem.h"
#include "hanahanu/core/Log.h"

#include <algorithm>


namespace hanatoka::airstrike
{

	int Sound::registerSound(std::string_view name, bool twoD)
	{
		if (name.empty())
			return 0;
		for (size_t i = 0; i < mSamples.size(); ++i)
		{
			if (mSamples[i].mName == name)
				return int(i) + 1;
		}
		if (int(mSamples.size()) >= MAX_SAMPLES)
		{
			HANAHANU_LOG_WARNING("S_RegisterSound: too many sounds ('{}')", name);
			return 0;
		}
		Sample& sample = mSamples.emplace_back();
		sample.mName = std::string(name);
		sample.mTwoD = twoD;
		std::string error;
		audio::PcmSound pcm;
		const std::optional<std::vector<uint8>> data = mFiles.read(name, FileSystem::Lookup::ArchivesFirst);
		if (data && audio::decodeWav(*data, pcm, error))
			sample.mPcm = std::make_shared<const audio::PcmSound>(std::move(pcm));
		else
			HANAHANU_LOG_WARNING("sound '{}': {}", name, data ? error : std::string("not found"));
		return int(mSamples.size());
	}

	void Sound::freeAll()
	{
		mMixer.stopAll();
		mMusic.unload();
		mSlots = {};
		mSamples.clear();
	}

	void Sound::playMusic(std::string_view path)
	{
		mMusic.unload();
		std::string error;
		const std::optional<std::vector<uint8>> data = mFiles.read(path, FileSystem::Lookup::ArchivesFirst);
		if (!data)
			HANAHANU_LOG_WARNING("music '{}': not found", path);
		else if (!mMusic.load(*data, true, error))
			HANAHANU_LOG_WARNING("music '{}': {}", path, error);
	}

	uint32 Sound::start(int sample, bool loop)
	{
		// BASS_SampleGetChannel: a voice while fewer than the sample's maximum play (1 for 2D, 4 otherwise), no override
		if (sample <= 0 || sample > int(mSamples.size()))
			return 0;
		const Sample& s = mSamples[size_t(sample - 1)];
		if (nullptr == s.mPcm || mMixer.countPlaying(s.mPcm.get()) >= (s.mTwoD ? 1u : 4u))
			return 0;
		return mMixer.play(s.mPcm, 1.0f, loop);
	}

	uint32 Sound::play(int sample)
	{
		return start(sample, false);
	}

	uint32 Sound::playAt(int sample, const void* entity, bool loop)
	{
		if (sample <= 0 || sample > int(mSamples.size()))
			return 0;
		// (a 2D sample or no entity: as it is, unlooped whatever was asked)
		if (mSamples[size_t(sample - 1)].mTwoD || nullptr == entity)
			return start(sample, false);
		const auto slot = std::find_if(mSlots.begin(), mSlots.end(), [](const Slot& s) { return nullptr == s.mEntity; });
		if (slot == mSlots.end())
			return 0;
		slot->mEntity = entity;
		slot->mVoice = start(sample, loop);
		return slot->mVoice;
	}

	void Sound::stop(uint32 voice)
	{
		mMixer.stop(voice);
	}

	void Sound::setVolumes(float sfx, float music)
	{
		mSampleVolume = int32(std::min(sfx, 1.0f) * 100.0f);
		mMusicVolume = int32(std::min(music, 1.0f) * 100.0f);
	}

	void Sound::update()
	{
		for (Slot& slot : mSlots)
		{
			if (slot.mVoice != 0 && !mMixer.isPlaying(slot.mVoice))
				slot = {};
		}
	}

	void Sound::render(std::vector<int16>& out, size_t frames, int rate)
	{
		mBuffer.assign(frames * 2, 0.0f);
		mMixer.mixInto(mBuffer.data(), frames, rate);
		const float gain = float(std::max(mSampleVolume, 0)) / 100.0f;
		for (float& sample : mBuffer)
			sample *= gain;
		mMusic.mixInto(mBuffer.data(), frames, rate, float(std::max(mMusicVolume, 0)) / 100.0f);
		audio::appendPcm16(out, mBuffer);
	}

	size_t Sound::slotsInUse() const
	{
		return size_t(std::count_if(mSlots.begin(), mSlots.end(), [](const Slot& s) { return nullptr != s.mEntity; }));
	}

}
