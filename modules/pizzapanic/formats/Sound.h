/*
*	Pizza Panic's sound files (docs/formats/sound.md): the effects are `Audio/PP-*.ogg` (Ogg Vorbis, decoded with
*	hanatoka::audio::decodeOggVorbis), the music is one XM module with Ogg-compressed samples, `PP-RetroBlast.oxm`
*	(hanatoka::audio::ModulePlayer), whose 15 tunes are start orders (re: `Music_Play`).
*
*	  music.load(bytes, true, error);
*	  music.setOrder(MUSIC_TUNE_ORDERS[tune]);
*	  const SoundSample* sample = findSoundSample("EnemyCat");		// Audio/PP-EnemyCat.ogg
*/

#pragma once

#include "hanatoka/Hanahanu.h"

#include <array>
#include <string_view>


namespace hanatoka::pizzapanic
{

	inline constexpr const char* MUSIC_FILE = "Audio/PP-RetroBlast.oxm";
	inline constexpr std::array<int, 15> MUSIC_TUNE_ORDERS = { 0, 80, 16, 100, 48, 64, 9, 12, 36, 88, 72, 1, 3, 5, 7 };

	// Snd_LoadAll's effects (re: "Sound samples"), `Audio/PP-<name>.ogg`: looping, or single: one channel a group, the
	// group's last play stopped by the next (Snd_Play, Snd_PlayTuned)
	struct SoundSample
	{
		const char* mName;
		bool mLoop;
		int mGroup;									// −1: not single
	};

	inline constexpr SoundSample SOUND_SAMPLES[] = {
		{ "BubbleInflate", false, -1 },
		{ "BubblePop", false, -1 },
		{ "ChefBabble1", false, -1 },
		{ "ChefBabble2", false, -1 },
		{ "ChefExcellent1", false, -1 },
		{ "ChefExcellent2", false, -1 },
		{ "ChefTryAgain1", false, -1 },
		{ "ChefTryAgain2", false, -1 },
		{ "Chili", false, -1 },
		{ "CoinBounce", false, -1 },
		{ "CoinCollect", false, 1 },
		{ "CoinGet", false, 2 },
		{ "CoinLose", false, -1 },
		{ "ConeBounce", false, 3 },
		{ "Confirm", false, -1 },
		{ "CustomerCloseDoor", false, 0 },
		{ "CustomerGet01", false, 0 },
		{ "CustomerGet02", false, 0 },
		{ "CustomerGet03", false, 0 },
		{ "CustomerGet04", false, 0 },
		{ "CustomerGet05", false, 0 },
		{ "CustomerGet06", false, 0 },
		{ "CustomerGet07", false, 0 },
		{ "CustomerGet08", false, 0 },
		{ "CustomerGet09", false, 0 },
		{ "EnemyBallFloor", false, -1 },
		{ "EnemyBallJump", false, -1 },
		{ "EnemyBeeLoop", true, -1 },
		{ "EnemyCarLoop", true, -1 },
		{ "EnemyCarWall", false, -1 },
		{ "EnemyCartItems", false, 10 },
		{ "EnemyCartLoop", true, -1 },
		{ "EnemyCat", false, -1 },
		{ "EnemyCrab", false, -1 },
		{ "EnemyDog1", false, -1 },
		{ "EnemyDog2", false, -1 },
		{ "EnemyDrillLoop", true, -1 },
		{ "EnemyDuck", false, -1 },
		{ "EnemyDuckling1", false, -1 },
		{ "EnemyDuckling2", false, -1 },
		{ "EnemyFish", false, -1 },
		{ "EnemyGull", false, -1 },
		{ "EnemyMowerLoop", true, -1 },
		{ "EnemyPlaneLoop", true, -1 },
		{ "EnemySawLoop", true, -1 },
		{ "EnemyScissorCut", false, -1 },
		{ "EnemyScissorTap", false, -1 },
		{ "EnemySnake", false, -1 },
		{ "EnemySniff1", false, 9 },
		{ "EnemySniff2", false, 9 },
		{ "EnemySniff3", false, 9 },
		{ "EnemySteam", false, -1 },
		{ "EnemySuitcaseLoop", true, -1 },
		{ "EnemyTire", false, -1 },
		{ "EnemyUmbrella", false, -1 },
		{ "FountainLoop", true, -1 },
		{ "ItemFloor1", false, 0 },
		{ "ItemFloor2", false, 0 },
		{ "MapBonus", false, -1 },
		{ "MapBoxOpen", false, -1 },
		{ "MapCone", false, -1 },
		{ "MapPoof", false, -1 },
		{ "MapRock", false, -1 },
		{ "Mark", false, 0 },
		{ "Menu", false, -1 },
		{ "PickUp", false, 5 },
		{ "PickUpA", false, 6 },
		{ "PickUpB", false, 7 },
		{ "PickUpC", false, 8 },
		{ "PickUpD", false, 8 },
		{ "PizzaBlink", false, -1 },
		{ "PizzaFly", false, -1 },
		{ "PlayerHit", false, -1 },
		{ "PlayerLastPizza", false, -1 },
		{ "ReceiptKaching", false, -1 },
		{ "ReceiptRollout", false, -1 },
		{ "ReceiptStamp", false, -1 },
		{ "ReceiptWrite", false, -1 },
		{ "ShopBlink", false, -1 },
		{ "ShopCount", false, -1 },
		{ "ShopLine", false, -1 },
		{ "ShopNoStar", false, -1 },
		{ "ShopStar", false, -1 },
		{ "SkaterJump", false, -1 },
		{ "SkaterLand", false, -1 },
		{ "SkaterRoll", true, -1 },
		{ "StompBee", false, -1 },
		{ "StompCar", false, -1 },
		{ "StompCart", false, -1 },
		{ "StompCat", false, -1 },
		{ "StompCrab", false, -1 },
		{ "StompDog", false, -1 },
		{ "StompDrill", false, -1 },
		{ "StompFish", false, -1 },
		{ "StompGeneral", false, -1 },
		{ "StompMower", false, -1 },
		{ "StompPlane", false, -1 },
		{ "StompSaw", false, -1 },
		{ "StompScissor", false, -1 },
		{ "StompSnake", false, -1 },
		{ "StompTire", false, -1 },
		{ "Swosch", false, 0 },
		{ "TrainLoop", true, -1 },
		{ "TrainWagon1", false, 0 },
		{ "Type", false, 4 },
		{ "Water", false, -1 },
	};

	inline const SoundSample* findSoundSample(std::string_view name)
	{
		for (const SoundSample& sample : SOUND_SAMPLES)
		{
			if (name == sample.mName)
				return &sample;
		}
		return nullptr;
	}

}
