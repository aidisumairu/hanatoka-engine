/*
*	A tracker module (MOD, S3M, XM, IT, MO3 …) played through libopenmpt, rendered as float stereo at any rate. Linear
*	interpolation and the default volume ramping, as BASS 2.1 played modules by default.
*
*	  ModulePlayer music;
*	  music.load(bytes, true);					// looped
*	  music.mixInto(stereo, frames, 48000, 0.5f);	// added in
*/

#pragma once

#include "hanatoka/Hanahanu.h"

#include <memory>
#include <span>
#include <string>
#include <vector>


namespace openmpt { class module; }

namespace hanatoka::audio
{

	class ModulePlayer
	{
	public:
		ModulePlayer();
		~ModulePlayer();

		// From the start; false (and nothing playing) when libopenmpt can't read it, with its message
		bool load(std::span<const uint8> data, bool loop, std::string& error);
		void unload();
		bool isLoaded() const								{ return nullptr != mModule; }
		// Jumps to an order's first row (FMOD's FMUSIC_SetOrder: one module holding several tunes)
		void setOrder(int order);
		int getOrderCount() const;

		// Adds `frames` stereo frames at `rate` × gain into `stereo`; an unlooped module ends in silence
		void mixInto(float* stereo, size_t frames, int rate, float gain);

	private:
		std::unique_ptr<openmpt::module> mModule;
		std::vector<float> mBuffer;
	};

}
