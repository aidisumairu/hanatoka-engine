#include "airstrike/game/Sound.h"

#include "airstrike/formats/FileSystem.h"
#include "hanahanu/core/Log.h"

#include <algorithm>
#include <cmath>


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

	void Sound::stopMusic()
	{
		mMusic.unload();
	}

	uint32 Sound::start(int sample, bool loop)
	{
		// BASS_SampleGetChannel: a voice while fewer than the sample's maximum play (1 for 2D, 4 otherwise), no override
		if (sample <= 0 || sample > int(mSamples.size()))
			return 0;
		const Sample& s = mSamples[size_t(sample - 1)];
		if (nullptr == s.mPcm)
			return 0;
		// (with Sound3D the 3D samples override their oldest playback)
		if (mMixer.countPlaying(s.mPcm.get()) >= (s.mTwoD ? 1u : 4u))
		{
			if (!m3D || s.mTwoD)
				return 0;
			mMixer.stop(mMixer.oldestPlaying(s.mPcm.get()));
		}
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
		mMusicSetting = music;
		mMusicVolume = int32(std::min(music, 1.0f) * (m3D ? 50.0f : 100.0f));
	}

	void Sound::set3D(bool on)
	{
		m3D = on;
		setVolumes(float(mSampleVolume) / 100.0f, mMusicSetting);
	}

	std::array<float, 2> Sound::hear3D(std::array<float, 2> position, std::array<float, 2> front)
	{
		// The listener at the origin (0x20e4534 / 0x20e4538, never written); up (0, 1, 0). Full within 400, then
		// 400 / (400 + 2 (d − 400)), held from 700. Right = up × front, (front y, −front x) in the ground's (x, y)
		constexpr float MIN_DISTANCE = 400.0f, MAX_DISTANCE = 700.0f, ROLLOFF = 2.0f;
		const float distance = std::sqrt(position[0] * position[0] + position[1] * position[1]);
		const float d = std::min(distance, MAX_DISTANCE);
		const float gain = (d <= MIN_DISTANCE) ? 1.0f : MIN_DISTANCE / (MIN_DISTANCE + ROLLOFF * (d - MIN_DISTANCE));
		const float frontLength = std::sqrt(front[0] * front[0] + front[1] * front[1]);
		const float pan = (distance > 0.0f && frontLength > 0.0f)
			? (position[0] * front[1] - position[1] * front[0]) / (distance * frontLength) : 0.0f;
		return { gain, pan };
	}

	void Sound::update(const Position& position, std::array<float, 2> front)
	{
		for (Slot& slot : mSlots)
		{
			if (slot.mVoice == 0)
				continue;
			if (!mMixer.isPlaying(slot.mVoice))
				slot = {};
			else if (m3D && position)
			{
				const std::array<float, 2> heard = hear3D(position(slot.mEntity), front);
				mMixer.setGain(slot.mVoice, heard[0]);
				mMixer.setPan(slot.mVoice, heard[1]);
			}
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
