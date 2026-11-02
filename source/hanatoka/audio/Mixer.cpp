#include "hanatoka/audio/Mixer.h"

#include <algorithm>
#include <cmath>
#include <cstring>


namespace hanatoka::audio
{

	namespace
	{
		uint32 read32(const uint8* p)	{ return uint32(p[0]) | (uint32(p[1]) << 8) | (uint32(p[2]) << 16) | (uint32(p[3]) << 24); }
		uint16 read16(const uint8* p)	{ return uint16(p[0] | (p[1] << 8)); }
	}

	bool decodeWav(std::span<const uint8> data, PcmSound& sound, std::string& error)
	{
		if (data.size() < 12 || std::memcmp(data.data(), "RIFF", 4) != 0 || std::memcmp(data.data() + 8, "WAVE", 4) != 0)
		{
			error = "not a RIFF WAVE file";
			return false;
		}
		uint16 format = 0, channels = 0, bits = 0;
		uint32 rate = 0;
		std::span<const uint8> samples;
		bool haveFormat = false, haveData = false;
		for (size_t pos = 12; pos + 8 <= data.size();)
		{
			const uint8* chunk = data.data() + pos;
			const size_t size = std::min<size_t>(read32(chunk + 4), data.size() - pos - 8);
			if (std::memcmp(chunk, "fmt ", 4) == 0 && size >= 16)
			{
				format = read16(chunk + 8);
				channels = read16(chunk + 10);
				rate = read32(chunk + 12);
				bits = read16(chunk + 22);
				haveFormat = true;
			}
			else if (std::memcmp(chunk, "data", 4) == 0)
			{
				samples = data.subspan(pos + 8, size);
				haveData = true;
			}
			pos += 8 + size + (size & 1);
		}
		if (!haveFormat || !haveData)
		{
			error = haveFormat ? "no data chunk" : "no fmt chunk";
			return false;
		}
		if (format != 1 || (bits != 8 && bits != 16) || (channels != 1 && channels != 2) || rate == 0)
		{
			error = "unsupported format (tag " + std::to_string(format) + ", " + std::to_string(channels) + " channels, "
				+ std::to_string(bits) + " bits, " + std::to_string(rate) + " Hz)";
			return false;
		}
		const size_t bytesPerFrame = size_t(channels) * (bits / 8);
		const size_t count = samples.size() / bytesPerFrame * channels;
		sound.mRate = int32(rate);
		sound.mChannels = channels;
		sound.mSamples.resize(count);
		for (size_t i = 0; i < count; ++i)
		{
			sound.mSamples[i] = (bits == 8) ? int16((int(samples[i]) - 128) << 8)
				: int16(read16(samples.data() + i * 2));
		}
		return true;
	}

	void appendPcm16(std::vector<int16>& out, std::span<const float> stereo)
	{
		out.reserve(out.size() + stereo.size());
		for (float sample : stereo)
			out.push_back(int16(std::clamp(int(std::lround(double(sample) * 32767.0)), -32768, 32767)));
	}

	Mixer::VoiceId Mixer::play(std::shared_ptr<const PcmSound> sound, float gain, bool loop)
	{
		if (nullptr == sound || sound->frames() == 0 || sound->mRate <= 0)
			return 0;
		Voice& voice = mVoices.emplace_back();
		voice.mId = mNextId++;
		if (mNextId == 0)
			mNextId = 1;
		voice.mSound = std::move(sound);
		voice.mGain = gain;
		voice.mLoop = loop;
		return voice.mId;
	}

	void Mixer::stop(VoiceId voice)
	{
		std::erase_if(mVoices, [&](const Voice& v) { return v.mId == voice; });
	}

	void Mixer::stopAll()
	{
		mVoices.clear();
	}

	bool Mixer::isPlaying(VoiceId voice) const
	{
		return voice != 0 && std::any_of(mVoices.begin(), mVoices.end(), [&](const Voice& v) { return v.mId == voice; });
	}

	void Mixer::setGain(VoiceId voice, float gain)
	{
		for (Voice& v : mVoices)
		{
			if (v.mId == voice)
				v.mGain = gain;
		}
	}

	void Mixer::setRate(VoiceId voice, int32 rate)
	{
		for (Voice& v : mVoices)
		{
			if (v.mId == voice)
				v.mRate = rate;
		}
	}

	void Mixer::setPan(VoiceId voice, float pan)
	{
		for (Voice& v : mVoices)
		{
			if (v.mId == voice)
				v.mPan = std::clamp(pan, -1.0f, 1.0f);
		}
	}

	Mixer::VoiceId Mixer::oldestPlaying(const PcmSound* sound) const
	{
		// (the voices are kept in the order they started)
		const auto it = std::find_if(mVoices.begin(), mVoices.end(), [&](const Voice& v) { return v.mSound.get() == sound; });
		return (it != mVoices.end()) ? it->mId : 0;
	}

	size_t Mixer::countPlaying(const PcmSound* sound) const
	{
		return size_t(std::count_if(mVoices.begin(), mVoices.end(), [&](const Voice& v) { return v.mSound.get() == sound; }));
	}

	void Mixer::mixInto(float* stereo, size_t frames, int rate)
	{
		if (rate <= 0)
			return;
		for (auto it = mVoices.begin(); it != mVoices.end();)
		{
			Voice& v = *it;
			const PcmSound& sound = *v.mSound;
			const size_t length = sound.frames();
			const double step = double((v.mRate > 0) ? v.mRate : sound.mRate) / double(rate);
			const float sides[2] = { v.mGain * std::min(1.0f, 1.0f - v.mPan) / 32768.0f, v.mGain * std::min(1.0f, 1.0f + v.mPan) / 32768.0f };
			bool ended = false;
			for (size_t i = 0; i < frames; ++i)
			{
				if (v.mPosition >= double(length))
				{
					if (!v.mLoop)
					{
						ended = true;
						break;
					}
					v.mPosition = std::fmod(v.mPosition, double(length));
				}
				const size_t index = size_t(v.mPosition);
				const float t = float(v.mPosition - double(index));
				const size_t next = (index + 1 < length) ? index + 1 : (v.mLoop ? 0 : index);
				for (uint32 side = 0; side < 2; ++side)
				{
					const uint32 channel = (sound.mChannels == 2) ? side : 0;
					const float a = sound.mSamples[index * sound.mChannels + channel];
					const float b = sound.mSamples[next * sound.mChannels + channel];
					stereo[i * 2 + side] += (a + (b - a) * t) * sides[side];
				}
				v.mPosition += step;
			}
			if (ended || (!v.mLoop && v.mPosition >= double(length)))
				it = mVoices.erase(it);
			else
				++it;
		}
	}

}
