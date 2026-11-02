/*
*	Sound for the games: PCM sounds (decoded from WAV or Ogg Vorbis) and a mixer of voices playing them, each at its own rate and gain,
*	once or looped, resampled to the output rate. Game-agnostic: a game module keeps its originals' rules (how many
*	voices a sound may have, volumes) on top and adds what the mixer renders to the frame's samples.
*
*	  PcmSound sound;
*	  decodeWav(bytes, sound, error);
*	  auto shared = std::make_shared<const PcmSound>(std::move(sound));
*	  Mixer::VoiceId voice = mixer.play(shared, 0.5f, false);
*	  std::vector<float> stereo(frames * 2);
*	  mixer.mixInto(stereo.data(), frames, 48000);		// added in
*/

#pragma once

#include "hanatoka/Hanahanu.h"

#include <memory>
#include <span>
#include <string>
#include <vector>


namespace hanatoka::audio
{

	struct PcmSound
	{
		int32 mRate = 0;
		uint32 mChannels = 1;						// 1 or 2 (interleaved)
		std::vector<int16> mSamples;

		size_t frames() const						{ return mSamples.size() / mChannels; }
	};

	// A RIFF WAVE file with PCM data (format tag 1; 8-bit unsigned or 16-bit signed, 1 or 2 channels); the data chunk
	// is cut to whole frames. False with a message otherwise
	bool decodeWav(std::span<const uint8> data, PcmSound& sound, std::string& error);

	// An Ogg Vorbis stream (1 or 2 channels), decoded whole to 16 bits. False with a message otherwise
	bool decodeOggVorbis(std::span<const uint8> data, PcmSound& sound, std::string& error);

	// Interleaved float stereo (−1 … 1) to 16-bit, clamped, appended
	void appendPcm16(std::vector<int16>& out, std::span<const float> stereo);

	class Mixer
	{
	public:
		using VoiceId = uint32;						// 0: none

		// From the start, at the sound's rate (linear interpolation), mono to both sides; 0 for an empty sound
		VoiceId play(std::shared_ptr<const PcmSound> sound, float gain, bool loop);
		void stop(VoiceId voice);
		void stopAll();
		bool isPlaying(VoiceId voice) const;
		void setGain(VoiceId voice, float gain);
		// Played at that many frames a second instead of the sound's rate (0: the sound's)
		void setRate(VoiceId voice, int32 rate);
		// −1 (left) … 1 (right), linear: each side at most full, the other down to silence
		void setPan(VoiceId voice, float pan);
		size_t countPlaying(const PcmSound* sound) const;
		VoiceId oldestPlaying(const PcmSound* sound) const;	// 0: none

		// Adds `frames` stereo frames at `rate` into `stereo`; voices that end are dropped
		void mixInto(float* stereo, size_t frames, int rate);

	private:
		struct Voice
		{
			VoiceId mId = 0;
			std::shared_ptr<const PcmSound> mSound;
			float mGain = 1.0f;
			float mPan = 0.0f;
			int32 mRate = 0;						// 0: the sound's
			bool mLoop = false;
			double mPosition = 0.0;					// in the sound's frames
		};

		std::vector<Voice> mVoices;
		VoiceId mNextId = 1;
	};

}
