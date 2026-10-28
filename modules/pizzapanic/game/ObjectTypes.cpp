#include "pizzapanic/game/ObjectTypes.h"

#include <format>
#include <set>


namespace hanatoka::pizzapanic
{

	namespace
	{
		constexpr const char* SPRITES = "Graphics/Sprites.gfx";
		constexpr const char* MAP_SPRITES = "Graphics/MapSprites.gfx";
		constexpr const char* SKATER = "Graphics/Skater.gfx";
		constexpr ObjectKind P = ObjectKind::Placed;
		constexpr ObjectKind S = ObjectKind::Spawned;

		std::vector<ObjectType> registerTypes()
		{
			// Game_RegisterTypes, in its order
			std::vector<ObjectType> types {
				{ "_DrawDecors", "", 0, 0.5f, 0.5f, 50, S },
				{ "Skater", SKATER, 0, 0.5f, 0.94f, 200, P },
				{ "_SkaterShop", SKATER, 0, 0.5f, 0.94f, 200, S },
				{ "SkaterMini", MAP_SPRITES, 0, 0.5f, 0.9f, 200, P },
				{ "Level", MAP_SPRITES, 16, 0.5f, 0.5f, 75, P },
				{ "Home", MAP_SPRITES, 18, 0.5f, 0.5f, 75, P },
				{ "Race", MAP_SPRITES, 19, 0.5f, 0.5f, 75, P },
			};
			for (int32 frame = 41; frame <= 64; ++frame)
				types.push_back({ "MapObject", MAP_SPRITES, frame, 0.5f, 0.5f, 200, P });
			for (int32 frame : { 72, 88, 104, 120 })
				types.push_back({ "MapObject", MAP_SPRITES, frame, 0.5f, 0.5f, 200, P });
			types.insert(types.end(), {
				{ "MapPresentBox", MAP_SPRITES, 34, 0.5f, 0.5f, 200, S },
				{ "MapStarPuff", MAP_SPRITES, 65, 0.5f, 0.5f, 200, S },
				{ "MapCat", MAP_SPRITES, 80, 0.5f, 0.9f, 200, S },
				{ "MapCatBlack", MAP_SPRITES, 96, 0.5f, 0.9f, 200, S },
				{ "MapCatGrey", MAP_SPRITES, 112, 0.5f, 0.9f, 200, S },
				{ "MapCatRed", MAP_SPRITES, 128, 0.5f, 0.9f, 200, S },
				{ "Lift1", SPRITES, 0, 0.5f, 0.0f, 75, P },
				{ "Lift2", SPRITES, 1, 0.5f, 0.0f, 75, P },
				{ "DoubleLift1", SPRITES, 0, 0.0f, 0.0f, 75, P },
				{ "DoubleLift2", SPRITES, 1, 0.0f, 0.0f, 75, P },
				{ "Cone", "Graphics/Cone.gfx", 0, 0.5f, 0.95f, 100, P },
				{ "Rope", SPRITES, 57, 1.0f, 0.0f, 75, P },
				{ "Swing", SPRITES, 63, 0.0f, 0.0f, 75, P },
				{ "Swing2", SPRITES, 63, 0.0f, 0.0f, 75, P },
				{ "SwingMoving", SPRITES, 63, 0.0f, 0.0f, 75, P },
				{ "DoubleSwing", SPRITES, 63, 0.0f, 0.0f, 75, P },
				{ "Fountain", SPRITES, 86, 0.5f, 1.0f, 75, P },
				{ "FirePost", SPRITES, 86, 0.5f, 1.0f, 75, P },
				{ "SpeedUp", SPRITES, 16, 0.5f, 0.5f, 75, P },
				{ "Chili", SPRITES, 109, 0.5f, 0.5f, 75, P },
				{ "LookingEyes", SPRITES, 53, 0.5f, 0.5f, 75, P },
				{ "Exit", SPRITES, 36, 0.0f, 1.0f, 75, P },
				{ "Boat", SPRITES, 150, 0.5f, 0.0f, 75, P },
				{ "Leaves", SPRITES, 126, 0.5f, 0.5f, 201, P },
				{ "Leaves", SPRITES, 127, 0.5f, 0.5f, 201, P },
				{ "Leaves", SPRITES, 128, 0.5f, 0.5f, 201, P },
				{ "Leaves", SPRITES, 129, 0.5f, 0.5f, 201, P },
				{ "BuoyLift", SPRITES, 153, 0.5f, 0.35f, 75, P },
				{ "BuoyWater", SPRITES, 153, 0.5f, 0.35f, 75, P },
				{ "Duck", "Graphics/Duck.gfx", 0, 0.5f, 0.5f, 75, P },
				{ "Duckling", SPRITES, 154, 0.5f, 0.5f, 75, P },
				{ "Bubble", SPRITES, 161, 0.5f, 0.5f, 75, P },
				{ "Biplane", "Graphics/Biplane.gfx", 0, 0.5f, 0.5f, 100, P },
				{ "Cart", "Graphics/Cart.gfx", 0, 0.5f, 0.9f, 100, P },
				{ "Tire", "Graphics/Tire.gfx", 0, 0.5f, 0.9f, 100, P },
				{ "Bumblebee", "Graphics/Bumblebee.gfx", 0, 0.5f, 0.5f, 100, P },
				{ "Ball", "Graphics/Ball.gfx", 0, 0.5f, 0.9f, 100, P },
				{ "Bird", "Graphics/Bird.gfx", 0, 0.5f, 0.5f, 100, P },
				{ "Cat", "Graphics/Cat.gfx", 0, 0.5f, 0.92f, 100, P },
				{ "Dog", "Graphics/Dog.gfx", 0, 0.5f, 0.9f, 100, P },
				{ "Hedgehog", "Graphics/Hedgehog.gfx", 0, 0.5f, 0.85f, 100, P },
				{ "Snake", "Graphics/Snake.gfx", 0, 0.5f, 0.68f, 100, P },
				{ "Scissors", "Graphics/Scissors.gfx", 0, 0.5f, 0.9f, 100, P },
				{ "Saw1", "Graphics/Saw1.gfx", 0, 0.5f, 0.5f, 100, P },
				{ "Saw2", "Graphics/Saw2.gfx", 0, 0.5f, 0.5f, 100, P },
				{ "Car", "Graphics/Car.gfx", 0, 0.5f, 1.0f, 100, P },
				{ "Lawnmower", "Graphics/Lawnmower.gfx", 0, 0.5f, 1.0f, 100, P },
				{ "Suitcase", "Graphics/Suitecase.gfx", 0, 0.5f, 1.0f, 100, P },		// the file's own spelling
				{ "Hand", SPRITES, 151, 0.5f, 1.0f, 100, P },
				{ "Hand", SPRITES, 152, 0.5f, 1.0f, 100, P },
				{ "Umbrella", "Graphics/Umbrella.gfx", 0, 0.5f, 1.0f, 100, P },
				{ "Drill", "Graphics/Drill.gfx", 0, 0.5f, 1.0f, 100, P },
				{ "Tool", "Graphics/Tool.gfx", 0, 0.5f, 0.5f, 100, P },
				{ "Fish", "Graphics/Fish.gfx", 0, 0.5f, 0.5f, 100, P },
				{ "Crab", "Graphics/Crab.gfx", 0, 0.5f, 0.92f, 100, P },
				{ "Smoke", "Graphics/Smoke.gfx", 0, 0.5f, 1.0f, 100, P },
				{ "Swirl", SPRITES, 168, 0.5f, 1.0f, 100, P },
				{ "SwirlNodes", SPRITES, 168, 0.5f, 1.0f, 100, P },
				{ "DropOffPoint", SPRITES, 38, 0.0f, 0.0f, 50, P },
				{ "DropOffPoint", SPRITES, 39, 0.0f, 0.0f, 50, P },
				{ "DropOffPoint", SPRITES, 52, 0.5f, 0.5f, 50, P },
				{ "DropOffPoint", SPRITES, 55, 0.5f, 0.5f, 50, P },
				{ "DropOffPoint", SPRITES, 53, 0.5f, 0.5f, 50, P },
				{ "DropOffPoint", SPRITES, 148, 0.7f, 0.5f, 50, P },
				{ "DropOffPoint", SPRITES, 56, 0.5f, 0.5f, 50, P },
				{ "DropOffPoint", SPRITES, 51, 0.5f, 0.5f, 50, P },
				{ "_ScorePopup", SPRITES, 0, 0.5f, 0.5f, 100, S },
				{ "_Particles", SPRITES, 2, 0.5f, 0.5f, 76, S },
				{ "_StarParticles", SPRITES, 223, 0.5f, 0.5f, 300, S },
				{ "_Particles", SPRITES, 2, 0.5f, 0.5f, 290, S },
				{ "_BonusCoins", SPRITES, 17, 0.5f, 0.5f, 100, S },
				{ "_FlyingCoin", SPRITES, 17, 0.5f, 0.5f, 100, S },
				{ "_LostCoin", SPRITES, 17, 0.5f, 0.5f, 100, S },
				{ "_Reciept", SPRITES, 65, 0.5f, 1.0f, 300, S },
				{ "_WaterDrop", SPRITES, 85, 0.5f, 0.5f, 75, S },
				{ "_Vegetable", SPRITES, 92, 0.5f, 0.5f, 75, S },
				{ "_CartParticle", SPRITES, 101, 0.5f, 0.5f, 75, S },
				{ "_Shop", SPRITES, 0, 0.5f, 0.5f, 75, S },
				{ "_ShopCoin", SPRITES, 207, 0.5f, 0.5f, 76, S },
				{ "_DeliveredPizza", SPRITES, 12, 0.0f, 0.0f, 51, S },
				{ "_EnemySmoke", SPRITES, 130, 0.5f, 0.5f, 75, S },
				{ "_EnemyStars", "Graphics/Star.gfx", 0, 0.5f, 0.5f, 75, S },
				{ "_WaterSplash", SPRITES, 116, 0.5f, 0.5f, 201, S },
				{ "_Grass", SPRITES, 122, 0.5f, 0.5f, 75, S },
				{ "_Bubble", SPRITES, 156, 0.5f, 0.5f, 201, S },
				{ "_Sparkle", SPRITES, 173, 0.5f, 0.5f, 75, S },
				{ "_StoneParticle", SPRITES, 170, 0.5f, 0.5f, 75, S },
				{ "AnimDecor_Parrot", SPRITES, 42, 0.5f, 0.5f, 40, P },
				{ "AnimDecor_Fish", SPRITES, 49, 0.5f, 0.5f, 60, P },
				{ "AnimDecor_Hamster", SPRITES, 44, 0.0f, 0.0f, 40, P },
			});
			for (int32 n = 0; n < 50; ++n)
				types.push_back({ std::format("Decor{}", n), SPRITES, 240 + n, 0.5f, 0.5f, 50, ObjectKind::Decor });

			// List_Add: a name taken gets the first free number appended
			std::set<std::string> taken;
			for (ObjectType& type : types)
			{
				std::string name = type.mName;
				for (int32 n = 1; taken.contains(name); ++n)
					name = std::format("{}{}", type.mName, n);
				taken.insert(name);
				type.mName = std::move(name);
			}
			return types;
		}
	}

	const std::vector<ObjectType>& getObjectTypes()
	{
		static const std::vector<ObjectType> types = registerTypes();
		return types;
	}

	const ObjectType* findObjectType(std::string_view name)
	{
		for (const ObjectType& type : getObjectTypes())
		{
			if (type.mName == name)
				return &type;
		}
		return nullptr;
	}

}
