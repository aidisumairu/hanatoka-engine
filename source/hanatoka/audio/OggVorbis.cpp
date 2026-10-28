/*
*	Ogg Vorbis sounds (Mixer.h's decodeOggVorbis) through the stb_vorbis built into hanatoka::openmpt.
*/

#include "hanatoka/audio/Mixer.h"

#include <cstdlib>
#include <format>

#define STB_VORBIS_HEADER_ONLY
#define STB_VORBIS_NO_STDIO
#include "include/stb_vorbis/stb_vorbis.c"


namespace hanatoka::audio
{

	bool decodeOggVorbis(std::span<const uint8> data, PcmSound& sound, std::string& error)
	{
		int channels = 0;
		int rate = 0;
		short* samples = nullptr;
		const int frames = stb_vorbis_decode_memory(data.data(), int(data.size()), &channels, &rate, &samples);
		if (frames < 0 || samples == nullptr)
		{
			error = "not an Ogg Vorbis stream";
			return false;
		}
		if (channels < 1 || channels > 2)
		{
			std::free(samples);
			error = std::format("{} channels: not supported", channels);
			return false;
		}
		sound.mRate = rate;
		sound.mChannels = uint32(channels);
		sound.mSamples.assign(samples, samples + size_t(frames) * size_t(channels));
		std::free(samples);
		return true;
	}

}
