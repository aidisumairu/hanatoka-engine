#include "pizzapanic/game/Objects.h"

#include <algorithm>
#include <cmath>


namespace hanatoka::pizzapanic
{

	ObjectPath buildPath(const MapObject& object)
	{
		ObjectPath path;
		const std::vector<MapPoint>& points = object.mPoints;
		const int count = int(points.size());
		if (count == 0)
			return path;
		const bool loop = object.mValue3 != 0;
		path.mSegments = loop ? count + 1 : count * 2;
		// The control point before the start: the last point round a loop, else the first
		path.mPoints.push_back(loop ? points.back() : points.front());
		path.mPoints.push_back({ object.mX, object.mY });
		path.mPoints.insert(path.mPoints.end(), points.begin(), points.end());
		if (!loop)
			for (int n = count - 2; n >= 0; --n)
				path.mPoints.push_back(points[size_t(n)]);
		path.mPoints.push_back({ object.mX, object.mY });
		path.mPoints.push_back(points.front());
		for (int n = 0; n < path.mSegments; ++n)
		{
			const MapPoint& a = path.mPoints[size_t(n) + 1];
			const MapPoint& b = path.mPoints[size_t(n) + 2];
			path.mLength += std::sqrt((a.mX - b.mX) * (a.mX - b.mX) + (a.mY - b.mY) * (a.mY - b.mY));
		}
		return path;
	}

	float catmullRom(float p0, float p1, float p2, float p3, float t)
	{
		return 0.5f * (2.0f * p1 + ((p2 - p0) + ((2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) + (3.0f * p1 - p0 - 3.0f * p2 + p3) * t) * t) * t);
	}

	void ObjectWorld::begin(const MapFile& map, bool level, int viewWidth, int viewHeight, const SheetLoader& sheets)
	{
		mObjects.clear();
		mMap = &map;
		mLevel = level;
		mViewWidth = viewWidth;
		mViewHeight = viewHeight;
		mMainLayer = map.mLayers.empty() ? nullptr : &map.mLayers[findMainLayer(map)];
		mMainTiles = (nullptr != mMainLayer) ? sheets(mMainLayer->mTileSet) : nullptr;
		mPlayer = nullptr;
		mTickCount = 0;
		mUpdateMin = 0.0f;
		mUpdateMax = 0.0f;
		mPaths.clear();
		for (const MapObject& object : map.mObjects)
			mPaths.push_back(buildPath(object));
		mDecors.clear();
		for (const MapSprite& sprite : listMapSprites(map, level, viewWidth, viewHeight))
			if (sprite.mDecor)
				mDecors.push_back(sprite);

		// Level_Begin, then the map's objects in its order
		if (level)
			create(*findObjectType("_DrawDecors"), 0.0f, 0.0f, false);
		for (const MapObject& object : map.mObjects)
		{
			const ObjectType* type = findObjectType(object.mType);
			if (nullptr == type || type->mKind == ObjectKind::Decor || object.mLinks[1] >= 0)
				continue;
			const GameObject* made = create(*type, object.mX, object.mY, object.mValue != 0, &object);
			if (nullptr != made && nullptr == mPlayer && object.mType == "Skater")
				mPlayer = made;
		}
	}

	GameObject* ObjectWorld::create(const ObjectType& type, float x, float y, bool mirrored, const MapObject* mapObject)
	{
		if (mObjects.size() >= MAX_OBJECTS)
			return nullptr;
		GameObject object;
		object.mType = &type;
		object.mMapObject = mapObject;
		object.mMirrored = mirrored;
		object.mX = x;
		object.mY = y;
		object.mFrame = float(type.mFrame);
		object.mBehaviour = findBehaviour(type.mName);
		// Obj_Insert: before the first of an order not below its own
		auto at = mObjects.begin();
		while (at != mObjects.end() && at->mType->mOrder < type.mOrder)
			++at;
		GameObject& made = *mObjects.insert(at, object);
		if (nullptr != made.mBehaviour && nullptr != made.mBehaviour->mCreate)
			made.mBehaviour->mCreate(*this, made);
		return &made;
	}

	void ObjectWorld::tick(float cameraX, float cameraY)
	{
		// Obj_UpdateAll: the next one taken first, so what a tick makes before it waits for the next tick
		for (auto it = mObjects.begin(); it != mObjects.end();)
		{
			auto next = std::next(it);
			if (nullptr != it->mBehaviour && nullptr != it->mBehaviour->mTick)
				it->mBehaviour->mTick(*this, *it);
			if (it->mDead)
			{
				if (mPlayer == &*it)
					mPlayer = nullptr;
				mObjects.erase(it);
			}
			it = next;
		}
		// Game_Tick, a level: the update range from the camera kept in Main
		mCameraY = cameraY;
		if (mLevel && nullptr != mMainLayer)
		{
			float x = std::max(cameraX, 0.0f);
			if (x > float((int(mMainLayer->mWidth) - 20) * MAP_TILE_SIZE))
				x = float(mMainLayer->mWidth) * float(MAP_TILE_SIZE) - 640.0f;
			mUpdateMin = x - 128.0f;
			mUpdateMax = x + 768.0f;
		}
		++mTickCount;
	}

	void ObjectWorld::draw(Framebuffer& image, const SheetLoader& sheets, int cameraX, int cameraY) const
	{
		const DrawContext context { image, sheets, cameraX, cameraY, mTickCount };
		for (const GameObject& object : mObjects)
		{
			if (object.mVisible && !object.mType->mGfx.empty())
				if (const GfxImage* sheet = sheets(object.mType->mGfx))
					drawSprite(image, *sheet, int(object.mFrame), object.mX, object.mY, object.mType->mOriginX,
						object.mType->mOriginY, object.mMirrored, cameraX, cameraY);
			if (nullptr != object.mBehaviour && nullptr != object.mBehaviour->mDraw)
				object.mBehaviour->mDraw(*this, object, context);
		}
	}

	void ObjectWorld::drawDecors(const DrawContext& context) const
	{
		for (const MapSprite& sprite : mDecors)
			if (isSpriteShown(sprite, context.mCameraX, context.mCameraY, mViewWidth, mViewHeight))
				if (const GfxImage* sheet = context.mSheets(sprite.mType->mGfx))
					drawSprite(context.mImage, *sheet, sprite.mType->mFrame, sprite.mX, sprite.mY, sprite.mType->mOriginX,
						sprite.mType->mOriginY, sprite.mMirrored, context.mCameraX, context.mCameraY);
	}

	bool ObjectWorld::isTileSolid(float x, float y) const
	{
		if (nullptr == mMainLayer || nullptr == mMainTiles)
			return false;
		const float tileX = x * (1.0f / float(MAP_TILE_SIZE));
		const float tileY = y * (1.0f / float(MAP_TILE_SIZE));
		if (tileX < 0.0f || tileX >= float(mMainLayer->mWidth) || tileY < 0.0f || tileY >= float(mMainLayer->mHeight))
			return false;
		const size_t tile = mMainLayer->mTiles[size_t(tileY) * mMainLayer->mWidth + size_t(tileX)];
		return tile < mMainTiles->mFrames.size() && mMainTiles->mFrames[tile].mProperty != 0;
	}

	void ObjectWorld::moveAlongPath(GameObject& object, float speed)
	{
		if (nullptr == object.mMapObject || nullptr == mMap)
			return;
		const ObjectPath& path = mPaths[size_t(object.mMapObject - mMap->mObjects.data())];
		if (path.mSegments == 0 || path.mLength <= 0.0f)
			return;
		const int segment = int(object.mPathPosition);
		const float t = object.mPathPosition - float(segment);
		const MapPoint* p = &path.mPoints[size_t(segment)];
		const float lastX = object.mX;
		object.mX = catmullRom(p[0].mX, p[1].mX, p[2].mX, p[3].mX, t);
		object.mY = catmullRom(p[0].mY, p[1].mY, p[2].mY, p[3].mY, t);
		if (object.mX > lastX)
			object.mMirrored = true;
		else if (object.mX < lastX)
			object.mMirrored = false;
		object.mPathPosition += speed / path.mLength * float(path.mSegments);
		while (object.mPathPosition >= float(path.mSegments))
			object.mPathPosition -= float(path.mSegments);
	}

	void ObjectWorld::setBox(GameObject& object, float left, float top, float width, float height, uint32 lists)
	{
		// shortcut: the box kept, the five collision lists not yet (no collisions until the player runs, P4)
		object.mBox = { left, top, width, height };
		object.mBoxLists = lists;
	}

	bool ObjectWorld::animate(GameObject& object, float first, float count, float speed)
	{
		const float end = first + count;
		if (object.mFrame < first || object.mFrame >= end)
			object.mFrame = first;
		object.mFrame += speed;
		if (object.mFrame < end)
			return false;
		while (object.mFrame >= end)
			object.mFrame -= count;
		return true;
	}

}
