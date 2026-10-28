#include "hanatoka/audio/ModulePlayer.h"

#include <libopenmpt/libopenmpt.hpp>

#include <exception>


namespace hanatoka::audio
{

	ModulePlayer::ModulePlayer() = default;
	ModulePlayer::~ModulePlayer() = default;

	bool ModulePlayer::load(std::span<const uint8> data, bool loop, std::string& error)
	{
		mModule.reset();
		try
		{
			mModule = std::make_unique<openmpt::module>(reinterpret_cast<const std::byte*>(data.data()),
				reinterpret_cast<const std::byte*>(data.data() + data.size()));
			mModule->set_repeat_count(loop ? -1 : 0);
			mModule->set_render_param(openmpt::module::RENDER_INTERPOLATIONFILTER_LENGTH, 2);		// linear
			return true;
		}
		catch (const std::exception& e)
		{
			mModule.reset();
			error = e.what();
			return false;
		}
	}

	void ModulePlayer::unload()
	{
		mModule.reset();
	}

	void ModulePlayer::setOrder(int order)
	{
		if (nullptr != mModule)
			mModule->set_position_order_row(order, 0);
	}

	int ModulePlayer::getOrderCount() const
	{
		return (nullptr != mModule) ? mModule->get_num_orders() : 0;
	}

	void ModulePlayer::mixInto(float* stereo, size_t frames, int rate, float gain)
	{
		if (nullptr == mModule || rate <= 0 || frames == 0)
			return;
		mBuffer.assign(frames * 2, 0.0f);
		size_t done = 0;
		while (done < frames)
		{
			const size_t got = mModule->read_interleaved_stereo(rate, frames - done, mBuffer.data() + done * 2);
			if (got == 0)
				break;
			done += got;
		}
		for (size_t i = 0; i < done * 2; ++i)
			stereo[i] += mBuffer[i] * gain;
	}

}
