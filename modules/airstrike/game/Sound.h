/*
*	The AirStrike engine's sound (AirStrike 3D II's S_ functions on BASS 2.1; docs/game/sound.md): samples registered by
*	name, played in 2D (Sound3D off, the games' default), once or looped, at an
*	entity through the 32 slots of the original's 3D table; the sample and music volumes; with Sound3D the 3D path (the
*	slots at their entities, heard from the listener). Headless: render() mixes into the frame's samples. The level's
*	music: its module (MO3) looped from the start.
*
*	  Sound sound(files);
*	  sound.setVolumes(0.5f, 0.5f);
*	  const int shot = sound.registerSound("sounds\\shot.wav", false);
*	  sound.playAt(shot, &entity, false);
*	  sound.update(position, front);						// each frame, after the game's frame (0x422790)
*	  sound.render(samples, frames, 48000);
*/

#pragma once

#include "hanatoka/audio/Mixer.h"
#include "hanatoka/audio/ModulePlayer.h"

#include <array>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>


namespace hanatoka::airstrike
{

	class FileSystem;

	class Sound
	{
	public:
		static constexpr int MAX_SAMPLES = 0x1ff;			// the table's records 1 … 511
		static constexpr size_t SLOTS = 32;					// the 3D table (0x2110348)

		explicit Sound(FileSystem& files) : mFiles(files) {}

		// S_RegisterSound (0x422af0): a name already registered gives its index again; else the next index (from 1), the
		// file read from the archives first; a sample that can't be read keeps its index and plays nothing. 2D samples
		// play once at a time, the others 4 times. 0 for an empty name or a full table
		int registerSound(std::string_view name, bool twoD);

		// The level's teardown (0x40e660, 0x4226d0): every voice and the music stopped, the slots and the samples forgotten
		void freeAll();

		// G_StartLevel's music (0x40e1e0): the module read from the archives first, looped, from its start; nothing when it
		// can't be read
		void playMusic(std::string_view path);
		void stopMusic();									// BASS_Stop's share for the music (the intros)

		// S_StartSound (0x422a50): the sample at once; 0 when its voices are all playing (or no sample)
		uint32 play(int sample);

		// 0x422950: a 2D sample, or without an entity, as play(); else into a free slot (none: 0) with the entity,
		// looped or not. A play that fails keeps its slot until the level's teardown (the original's leak, kept)
		uint32 playAt(int sample, const void* entity, bool loop);

		void stop(uint32 voice);							// BASS_ChannelStop
		audio::Mixer& mixer()								{ return mMixer; }	// Hanatoka's own sounds (the splash's jingle)

		// 0x4224f0: each clamped to 1, × 100 truncated (BASS's global volumes, linear curves); the music's × 50 with Sound3D
		void setVolumes(float sfx, float music);

		// Sound3D (S_Init's BASS 3D flag; the original's takes effect at its next start, Hanatoka's at once)
		void set3D(bool on);

		// 0x422790: slots whose voice has ended are freed; with Sound3D the others heard at their entity's (x, 0, y) (the
		// position callback) from the listener at the origin facing (front x, 0, front y)
		using Position = std::function<std::array<float, 2>(const void* entity)>;
		void update(const Position& position = {}, std::array<float, 2> front = { 0.0f, 1.0f });

		// DirectSound 3D's attenuation for the samples' distances (min 400, max 700, rolloff factor 2) and its pan (linear
		// over the direction's share across the listener's right): (gain, pan)
		static std::array<float, 2> hear3D(std::array<float, 2> position, std::array<float, 2> front);

		// Appends `frames` stereo frames at `rate`
		void render(std::vector<int16>& out, size_t frames, int rate);

		size_t slotsInUse() const;

	private:
		struct Sample
		{
			std::string mName;
			bool mTwoD = false;
			std::shared_ptr<const audio::PcmSound> mPcm;	// null: unreadable
		};
		struct Slot
		{
			uint32 mVoice = 0;
			const void* mEntity = nullptr;					// null: free
		};

		uint32 start(int sample, bool loop);

	private:
		FileSystem& mFiles;
		audio::Mixer mMixer;
		audio::ModulePlayer mMusic;
		std::vector<Sample> mSamples;						// index − 1
		std::array<Slot, SLOTS> mSlots = {};
		int32 mSampleVolume = 50;							// 0 … 100
		int32 mMusicVolume = 50;
		float mMusicSetting = 0.5f;
		bool m3D = false;
		std::vector<float> mBuffer;
	};

}
