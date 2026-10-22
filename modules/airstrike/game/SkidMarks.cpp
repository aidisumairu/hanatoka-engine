#include "airstrike/game/SkidMarks.h"

#include <algorithm>
#include <cmath>


namespace hanatoka::airstrike
{

	namespace
	{
		// An axis flattened onto the ground and normalised (left as it is when of no length)
		std::array<float, 2> flatAxis(float x, float y)
		{
			const float length = float(std::sqrt(double(x * x + y * y)));
			if (length == 0.0f)
				return { x, y };
			const float scale = 1.0f / length;
			return { scale * x, scale * y };
		}

		void shiftPoints(SkidMark& mark)
		{
			std::copy(mark.mPoints.begin() + 1, mark.mPoints.end(), mark.mPoints.begin());
		}
	}

	void ageSkidMark(SkidMark& mark, float seconds)
	{
		mark.mTimer = seconds + mark.mTimer;
		for (int32 i = 0; i < mark.mCount; ++i)
			mark.mPoints[size_t(i)].mAge = seconds + mark.mPoints[size_t(i)].mAge;
		while (mark.mCount != 0 && mark.mPoints[0].mAge >= 10.0f)
		{
			--mark.mCount;
			shiftPoints(mark);
		}
	}

	void extendSkidMark(SkidMark& mark, const Vector3& position, const Axes& axes,
		const std::function<float(float, float)>& terrainHeight)
	{
		const std::array<float, 2> across = flatAxis(axes[0], axes[1]);
		const std::array<float, 2> along = flatAxis(axes[3], axes[4]);
		SkidPoint* point = nullptr;
		if (mark.mTimer >= SKID_MARK_STEP)
		{
			mark.mTimer = mark.mTimer - SKID_MARK_STEP;
			if (mark.mCount < SKID_MARK_POINTS)
				point = &mark.mPoints[size_t(mark.mCount++)];
			else
			{
				shiftPoints(mark);
				point = &mark.mPoints[size_t(SKID_MARK_POINTS)];
				point->mAge = 0.0f;
			}
		}
		else if (mark.mCount < 1)
		{
			mark.mCount = 1;
			point = &mark.mPoints[0];
		}
		else
			point = &mark.mPoints[size_t(mark.mCount - 1)];

		point->mX = position[0];
		point->mY = position[1];
		const float dx = position[0] - mark.mLast[0], dy = position[1] - mark.mLast[1], dz = position[2] - mark.mLast[2];
		mark.mDistance = float(std::sqrt(double((dx * dx + dy * dy) + dz * dz))) + mark.mDistance;
		mark.mLast = position;
		point->mDistance = mark.mDistance;
		const auto edge = [&](float side)
		{
			const float x = (along[0] * mark.mY + point->mX) + side * across[0];
			const float y = (along[1] * mark.mY + point->mY) + side * across[1];
			return Vector3 { x, y, float(double(terrainHeight(x, y)) + 2.0) };
		};
		const float half = mark.mWidth * 0.5f;
		point->mLeft = edge(mark.mX - half);
		point->mRight = edge(mark.mX + half);
	}

	float skidPointAlpha(float age)
	{
		if (age > 10.0f)
			return 0.0f;
		return std::clamp(1.0f - (age - 5.0f) / 5.0f, 0.0f, 1.0f);
	}

}
