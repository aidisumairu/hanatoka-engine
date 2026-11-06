#include "pizzapanic/game/TimeStep.h"

#include <algorithm>


namespace hanatoka::pizzapanic
{

	uint32 TimeStep::advance(int64 nowMs)
	{
		if (!mStarted)
		{
			// The game's clock starts at its first reading: the first step is 0
			mStarted = true;
			mBaseMs = nowMs;
		}
		const int64 elapsed = nowMs - mBaseMs;
		if (elapsed < 0 || elapsed / TICK_MS > int64(MAX_TICKS))
		{
			mBaseMs = nowMs;
			return mLastTicks;
		}
		const uint32 ticks = uint32(elapsed / TICK_MS);
		mBaseMs += int64(ticks) * TICK_MS;
		mLastTicks = (ticks == 0) ? 1 : ticks;
		return ticks;
	}

	float TimeStep::fraction(double nowMs) const
	{
		return mStarted ? float(std::clamp((nowMs - double(mBaseMs)) / double(TICK_MS), 0.0, 1.0)) : 0.0f;
	}

}
