/*
*	Pizza Panic's time step (`Sys_TimeStep`, docs/re/pizza-panic.md): each frame advances the game by whole ticks of
*	4 ms, the leftover milliseconds carried to the next frame. A step over 32 ticks (128 ms: a stall) or a clock going
*	back repeats the last step instead and restarts the count; a frame shorter than a tick steps 0.
*
*	  TimeStep step;
*	  const uint32 ticks = step.advance(clockMs);	// once per frame, the clock in milliseconds
*/

#pragma once

#include "hanatoka/Hanahanu.h"


namespace hanatoka::pizzapanic
{

	inline constexpr int64 TICK_MS = 4;
	inline constexpr uint32 MAX_TICKS = 32;

	class TimeStep
	{
	public:
		uint32 advance(int64 nowMs);
		// The time since the last whole tick, in ticks (0 … 1)
		float fraction(double nowMs) const;

	private:
		int64 mBaseMs = 0;
		uint32 mLastTicks = 1;
		bool mStarted = false;
	};

}
