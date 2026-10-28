/*
*	Pizza Panic's object types as the game registers them (`Game_RegisterTypes`, `Obj_RegisterType`): a map object names
*	its type, the type gives the sprite (a `.gfx` sheet and its first frame), the origin in the frame's full box (as a
*	fraction: 0.5, 0.94 is the skater's feet), the draw order and the kind. A name registered again gets a number
*	(`List_Add`): MapObject, MapObject1 … MapObject27.
*
*	  if (const ObjectType* type = findObjectType(object.mType))
*	      draw(type->mGfx, type->mFrame, object.mX, object.mY, type->mOriginX, type->mOriginY);
*/

#pragma once

#include "hanatoka/Hanahanu.h"

#include <string>
#include <string_view>
#include <vector>


namespace hanatoka::pizzapanic
{

	enum class ObjectKind : int32
	{
		Placed = 0,									// on the maps
		Spawned = 1,								// made by the game (particles, coins, popups); `_` names
		Decor = 2,									// Decor0-49: not objects, drawn from the map's cells by _DrawDecors
	};

	struct ObjectType
	{
		std::string mName;
		std::string mGfx;							// empty: nothing drawn (_DrawDecors)
		int32 mFrame = 0;
		float mOriginX = 0.5f;
		float mOriginY = 0.5f;
		int32 mOrder = 0;							// drawn lowest first
		ObjectKind mKind = ObjectKind::Placed;
	};

	// In the order registered, the names made unique
	const std::vector<ObjectType>& getObjectTypes();

	// Null for a name not registered (the game takes the first type, _DrawDecors)
	const ObjectType* findObjectType(std::string_view name);

}
