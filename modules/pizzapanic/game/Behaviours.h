/*
*	What the object types' functions share (ObjectBehaviours.cpp, LevelObjects.cpp): drawing a frame or text, the eased
*	curve, the frame animations, a map pixel's tile centre, an enemy's hit, a splash in view. Each file keeps its own table
*	of types (Behaviour, Objects.h); findBehaviour looks through all of them.
*/

#pragma once

#include "pizzapanic/game/Objects.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <span>
#include <string>
#include <string_view>


namespace hanatoka::pizzapanic::behaviour
{

	inline void drawFrame(const DrawContext& context, int frame, float x, float y, float originX = 0.0f, float originY = 0.0f,
		int clipBottom = INT_MAX, const char* sheetPath = SPRITES_GFX, int clipTop = 0, int clipRight = INT_MAX)
	{
		if (const GfxImage* sheet = context.mSheets(sheetPath))
			drawSprite(context.mImage, *sheet, frame, x, y, originX, originY, false, context.mCameraX, context.mCameraY,
				clipBottom, clipTop, false, clipRight);
	}

	// The eased moves' curve (0x4061b0, 0x406ac0, 0x408820, Game_Tick): 0 … 1 over t 0 … 1, slow at both ends
	inline float easeInOut(float t)
	{
		t = std::clamp(t, 0.0f, 1.0f);
		return 1.0f - (float(std::sin(double(t) * 3.1415927 + 1.5707964)) + 1.0f) * 0.5f;
	}

	inline float sine(float value)		{ return float(std::sin(double(value))); }
	inline float cosine(float value)	{ return float(std::cos(double(value))); }

	// 0x4020e0: a map pixel's tile's centre
	inline float tileCentre(float value)	{ return float(16 - 32 * int(value * -0.03125f)); }

	// 0x421870, 0x4218c0: text in a sheet's frames (System.gfx, 0x903308; its fonts from their first frame: 1, 225 …),
	// a character's frame its code − 32 + first, each frame's rectangle at its offset, the next at its full width on

	inline int textWidth(const GfxImage& font, std::string_view text, int first, int spacing = 0)
	{
		int width = 0;
		for (const char c : text)
			if (const int frame = int(uint8(c)) - 32 + first; frame >= 0 && frame < int(font.mFrames.size()))
				width += font.mFrames[size_t(frame)].mFullWidth + spacing;
		return width;
	}

	inline void drawText(const DrawContext& context, const GfxImage& font, std::string_view text, float x, float y, int first,
		int spacing = 0)
	{
		for (const char c : text)
		{
			const int frame = int(uint8(c)) - 32 + first;
			if (frame < 0 || frame >= int(font.mFrames.size()))
				continue;
			drawSprite(context.mImage, font, frame, x, y, 0.0f, 0.0f, false, context.mCameraX, context.mCameraY);
			x += float(font.mFrames[size_t(frame)].mFullWidth + spacing);
		}
	}

	// 0x4219b0: centred on x (half its width, truncated)
	inline void drawTextCentred(const DrawContext& context, const GfxImage& font, std::string_view text, float x, float y,
		int first, int spacing = 0)
	{
		drawText(context, font, text, x - float(textWidth(font, text, first, spacing) / 2), y, first, spacing);
	}

	// A word list text's "%d" (sprintf's) replaced by a number
	inline std::string formatWord(std::string_view text, int32 value)
	{
		std::string out(text);
		if (const size_t at = out.find("%d"); at != std::string::npos)
			out.replace(at, 2, std::to_string(value));
		return out;
	}

	// 0x425850: the frame moved on by speed from first, held at the last (true when it got there)
	inline bool animateOnce(GameObject& object, float first, float count, float speed)
	{
		const float end = first + count;
		if (object.mFrame < first || object.mFrame >= end)
			object.mFrame = first;
		object.mFrame += speed;
		if (object.mFrame < end)
			return false;
		object.mFrame = end - 0.01f;
		return true;
	}

	// 0x4258c0: the frame moved back by speed through count frames from first, round; true when it went round
	inline bool animateBack(GameObject& object, float first, float count, float speed)
	{
		if (object.mFrame < first || first + count <= object.mFrame)
			object.mFrame = first;
		object.mFrame -= speed;
		bool round = false;
		while (object.mFrame < first)
		{
			object.mFrame += count;
			round = true;
		}
		return round;
	}

	// The enemies (list 4): landed on by the skater (+0x1c set) they lose a hit point (0x411c60: every type has 1),
	// so they're gone in an _EnemySmoke with their points and their stomp sound (with more, they'd flash 16 ticks, safe
	// for 10); true then
	inline bool enemyHit(ObjectWorld& world, GameObject& object, float& safe, int32 points, const char* stomp, float smokeY,
		float smokeX = 0.0f)
	{
		if (safe > 0.0f)
		{
			safe -= 1.0f;
			object.mDead = false;
		}
		if (!object.mDead || safe != 0.0f)
			return false;
		world.setSmokePoints(points);
		world.create(*findObjectType("_EnemySmoke"), object.mX + smokeX, object.mY + smokeY, false);
		world.playSound(stomp);
		return true;
	}

	// An enemy's cry every 250 … 499 ticks (the timer counted down first): the sample at the player's distance, base … base
	// + spread − 2 Hz
	inline void cry(ObjectWorld& world, const GameObject& object, float& timer, const char* sample, int32 base, int32 spread)
	{
		if (timer > 0.0f)
		{
			timer -= 1.0f;
			return;
		}
		timer = float(250 + int32(world.random() * 250.0f));
		world.playSound(sample, world.soundFrequency(base, spread), world.soundVolume(object.mX, object.mY));
	}

	// A looping sound's maker this tick (Snd_KeepNearest): its distance from the player
	inline void keepLoopNear(ObjectWorld& world, const GameObject& object, SoundLoop loop)
	{
		if (const GameObject* player = world.getPlayer())
			world.keepLoopNear(loop, std::hypot(player->mX - object.mX, player->mY - object.mY));
	}

	// The level objects' sounds at their place: the sample at the player's distance, base … base + spread − 2 Hz
	inline void soundAt(ObjectWorld& world, const GameObject& object, const char* sample, int32 base, int32 spread)
	{
		world.playSound(sample, world.soundFrequency(base, spread), world.soundVolume(object.mX, object.mY));
	}

	// 0x40e930: a _WaterSplash when the place is inside the view's columns
	inline void splashInView(ObjectWorld& world, float x, float y)
	{
		if (x <= float(world.getViewWidth()) + world.getCameraX() && world.getCameraX() <= x)
			world.create(*findObjectType("_WaterSplash"), x, y, false);
	}

	// The types of LevelObjects.cpp
	std::span<const Behaviour> levelBehaviours();
	// The types of WorldMap.cpp
	std::span<const Behaviour> worldMapBehaviours();
	std::span<const Behaviour> shopBehaviours();

}
