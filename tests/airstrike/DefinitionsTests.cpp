/*
*	The level list, weapons and particle systems: keys, defaults, line rules, limits, the original's quirks.
*/

#include "framework/Test.h"
#include "airstrike/TestArchive.h"
#include "airstrike/formats/FileSystem.h"
#include "airstrike/formats/LevelList.h"
#include "airstrike/formats/ParticleDefinitions.h"
#include "airstrike/formats/WeaponDefinitions.h"

#include <format>


using namespace hanatoka::airstrike;
using namespace hanatoka::test;


HANATOKA_TEST(Levels_Keys)
{
	const std::vector<LevelDef> levels = parseLevelList("levels.txt", R"(
//////////// Mission 1 ////////////
{
	name		"Mission 1: Tutorial"
	id		"mission1"
	map		"maps\level1_tutor.hsc"
	music		"music\track02.mo3"
	textures	"textures\rock"
	hmin		-200
	hmax		150
	sun		0.8 0.8 0.8   -1.0 -0.4 1.0  0.1 0.1 0.15
	fog 		0.1 0.1 0.1   700 950
	mystery		1 2 3
}
{
	id "mission2"
	water "gfx\water\a.tga" "gfx\water\a_shine.tga" -68 0.5
	intermission 1 2 3 4 5 6
	enableHelic 1
	night
}
)", EngineVersion::AirStrike3DII);
	HANATOKA_CHECK_EQUAL(levels.size(), size_t(2));
	const LevelDef& first = levels[0];
	HANATOKA_CHECK_EQUAL(first.mName, "Mission 1: Tutorial");
	HANATOKA_CHECK_EQUAL(first.mId, "mission1");
	HANATOKA_CHECK_EQUAL(first.mMap, "maps\\level1_tutor.hsc");
	HANATOKA_CHECK_EQUAL(first.mTextures, "textures\\rock");
	HANATOKA_CHECK_EQUAL(first.mHeightMin, -200.0f);
	HANATOKA_CHECK_EQUAL(first.mSun[3], -1.0f);
	HANATOKA_CHECK_EQUAL(first.mSun[8], 0.15f);
	HANATOKA_CHECK(first.mFog && first.mFogColor[2] == 0.1f && first.mFogNear == 700.0f && first.mFogFar == 950.0f);
	HANATOKA_CHECK_EQUAL(first.mEnableHelic, -1);			// the default
	HANATOKA_CHECK(!first.mNight && !first.mIntermission);

	const LevelDef& second = levels[1];
	HANATOKA_CHECK_EQUAL(second.mWaterShine, "gfx\\water\\a_shine.tga");
	HANATOKA_CHECK_EQUAL(second.mWaterHeight, -68.0f);
	HANATOKA_CHECK(second.mIntermission && second.mIntermissionValues[5] == 6.0f);
	HANATOKA_CHECK_EQUAL(second.mEnableHelic, 1);
	HANATOKA_CHECK(second.mNight);
}

HANATOKA_TEST(Levels_WaterPerVersion)
{
	// AirStrike 3D's water has one texture, the sequels' two
	const std::vector<LevelDef> first = parseLevelList("t", "{ water \"a.tga\" -68 0.4 }", EngineVersion::AirStrike3D);
	HANATOKA_CHECK(first[0].mWaterTexture == "a.tga" && first[0].mWaterShine.empty() && first[0].mWaterHeight == -68.0f);
	HANATOKA_CHECK_THROWS(parseLevelList("t", "{ water \"a.tga\" -68 0.4 }", EngineVersion::AirStrike3DII));
	const std::vector<LevelDef> sequel = parseLevelList("t", "{ water \"a.tga\" \"b.tga\" -68 0.4 }", EngineVersion::AirStrike3DII);
	HANATOKA_CHECK(sequel[0].mWaterShine == "b.tga" && sequel[0].mWaterValue == 0.4f);
}

HANATOKA_TEST(Levels_Rules)
{
	// Blocks have no name; values must be on the key's line; an unknown key's values are read as keys (silently)
	HANATOKA_CHECK_THROWS(parseLevelList("t", "mission { }", EngineVersion::AirStrike3DII));
	HANATOKA_CHECK_THROWS(parseLevelList("t", "{ hmin\n5 }", EngineVersion::AirStrike3DII));
	HANATOKA_CHECK_THROWS(parseLevelList("t", "{ id \"a\"", EngineVersion::AirStrike3DII));

	std::string text;
	for (int i = 0; i < 31; ++i)
		text += std::format("{{ id m{} }}\n", i);
	HANATOKA_CHECK_EQUAL(parseLevelList("t", text, EngineVersion::AirStrike3DII).size(), size_t(31));
	text += "{ id m31 }\n";									// 32 levels: the original's empty last record doesn't fit
	HANATOKA_CHECK_THROWS(parseLevelList("t", text, EngineVersion::AirStrike3DII));
}

HANATOKA_TEST(Weapons_Parse)
{
	ObjectTable objects;
	std::vector<std::string> warnings;
	objects.parse("o", "mgun_proj { }\nmgun_flash { }\n", warnings);

	WeaponTable weapons;
	weapons.parse("player.wpn", R"(
////// Player Weapons //////
p_wpn_machinegun {
	missile	"mgun_proj"
	flash	"mgun_flash"
	speed	1600
}
p_wpn_broken {
	missile "nothing_like_it"
	unknown_key
}
p_wpn_machinegun { speed 1 }
)", objects, warnings);
	HANATOKA_CHECK_EQUAL(weapons.size(), size_t(3));
	const WeaponDef* gun = weapons.find("p_wpn_machinegun");
	HANATOKA_CHECK(gun != nullptr);
	HANATOKA_CHECK_EQUAL(gun->mMissile, 1);
	HANATOKA_CHECK_EQUAL(gun->mFlash, 2);
	HANATOKA_CHECK_EQUAL(gun->mSpeed, 1600.0f);				// the first definition wins
	HANATOKA_CHECK_EQUAL(weapons.get(1).mMissile, 0);
	HANATOKA_CHECK_EQUAL(weapons.get(1).mMissileName, "nothing_like_it");
	HANATOKA_CHECK_EQUAL(warnings.size(), size_t(1));
	HANATOKA_CHECK_EQUAL(warnings[0], "ERROR: Unknown object 'nothing_like_it'.");
	HANATOKA_CHECK_THROWS(weapons.parse("t", "w { speed\n5 }", objects, warnings));
}

HANATOKA_TEST(Particles_Parse)
{
	ParticleTable particles;
	particles.parse("boss2.ps", R"(
PS_BOSS2_FIRE {
	blend_mode	BLEND_ADD
	texture		"gfx\weapons\combust_flamefrower.tga" 4 2
	rflag		RF_NODEPTHTEST
	damage		TOUCH_PLAYER 6.9 2 0
	emit_rate	80
	emit_time	0.5
	life_time	0.6
	init_offset	0 0 0 0 0 0
	init_size	3 1
	init_frame	0 8
	init_color	1 1.5 -0.5 0.25
	init_velocity   0 250 0 20 20 20
	size 		14
	fade_mode	FADE_LINEAR
	accel		3 3
		-20
	axis 0 0 4
}
PS_SET {
	texture_set 2 4 4 "a.tga"
		"b.tga"
	coords COORD_SPHERE
	anim_mode ANIM_LOOP
}
)");
	HANATOKA_CHECK_EQUAL(particles.size(), size_t(2));
	const ParticleDef& fire = particles.get(0);
	HANATOKA_CHECK_EQUAL(fire.mBlend, 2);
	HANATOKA_CHECK_EQUAL(fire.mTexture, "gfx\\weapons\\combust_flamefrower.tga");
	HANATOKA_CHECK(fire.mTextureColumns == 4 && fire.mTextureRows == 2);
	HANATOKA_CHECK_EQUAL(fire.mRenderFlags, 0x4u);
	HANATOKA_CHECK_EQUAL(fire.mDamageTouch, 0x2u);
	HANATOKA_CHECK_EQUAL(fire.mDamageAmount, 6);			// truncated
	HANATOKA_CHECK_EQUAL(fire.mDamageValues[0], 2.0f);
	HANATOKA_CHECK_EQUAL(fire.mEmitRate, 80);
	HANATOKA_CHECK_EQUAL(fire.mEmitTime, 0.0f);				// read as an integer
	HANATOKA_CHECK_EQUAL(fire.mLifeTime, 0.6f);
	HANATOKA_CHECK(fire.mInitFrame[1] == 8.0f);
	HANATOKA_CHECK(fire.mInitColor[0] == 1.0f && fire.mInitColor[1] == 1.0f && fire.mInitColor[2] == 0.0f &&
		fire.mInitColor[3] == 0.25f);						// clamped
	HANATOKA_CHECK_EQUAL(fire.mInitVelocity[1], 250.0f);
	HANATOKA_CHECK_EQUAL(fire.mSize, 14.0f);
	HANATOKA_CHECK_EQUAL(fire.mFadeMode, 1);
	HANATOKA_CHECK_EQUAL(fire.mAccel[2], -20.0f);			// accel's values may continue on the next line
	HANATOKA_CHECK(fire.mAxis[2] == 1.0f);					// normalised
	HANATOKA_CHECK_EQUAL(fire.mFadeFactor, 1.0f);			// the default

	const ParticleDef& set = particles.get(1);
	HANATOKA_CHECK_EQUAL(set.mTextureSetCount, 2);
	HANATOKA_CHECK_EQUAL(set.mTextureSet.size(), size_t(2));
	HANATOKA_CHECK_EQUAL(set.mTextureSet[1], "b.tga");
	HANATOKA_CHECK_EQUAL(set.mCoords, 2);
	HANATOKA_CHECK_EQUAL(set.mAnimMode, 3);
	HANATOKA_CHECK(set.mAxis[2] == 1.0f && set.mInitColor[3] == 1.0f);	// defaults
	HANATOKA_CHECK(particles.find("PS_SET") == &set);

	HANATOKA_CHECK_THROWS(particles.parse("t", "p { texture \"a.tga\"\n4 2 }"));	// texture's numbers on its line
	HANATOKA_CHECK_THROWS(particles.parse("t", "p { damage TOUCH_PLAYER\n1 2 3 }"));
}

HANATOKA_TEST(Definitions_LoadFromGame)
{
	TempFolder game;
	const std::filesystem::path data = game.getPath() / "data";
	const std::vector<uint8> bytes = buildApk({
		{ "maps\\levels.txt", "{ id m1 name \"One\" map \"maps\\l1.hsc\" }", true },
		{ "objects\\a.obj", "proj { }", true },
		{ "weapons\\w.wpn", "gun { missile proj speed 3 }", true },
		{ "particles\\p.ps", "PS_A { size 2 }", true } }, makeTestKey(9));
	writeFile(data / "pak0.apk", bytes.data(), bytes.size());

	FileSystem files;
	HANATOKA_CHECK(files.mount(game.getPath()));
	ScriptError error;
	std::vector<LevelDef> levels;
	HANATOKA_CHECK(loadLevelList(files, EngineVersion::AirStrike3DII, levels, error));
	HANATOKA_CHECK(levels.size() == 1 && levels[0].mName == "One");
	ObjectTable objects;
	HANATOKA_CHECK(loadObjects(files, objects, error));
	WeaponTable weapons;
	HANATOKA_CHECK(loadWeapons(files, objects, weapons, error));
	HANATOKA_CHECK(weapons.size() == 1 && weapons.get(0).mMissile == 1);
	ParticleTable particles;
	HANATOKA_CHECK(loadParticles(files, particles, error));
	HANATOKA_CHECK(particles.size() == 1 && particles.get(0).mSize == 2.0f);

	TempFolder empty;
	writeFile(empty.getPath() / "data" / "x.txt", "x");
	HANATOKA_CHECK(files.mount(empty.getPath()));
	HANATOKA_CHECK(!loadLevelList(files, EngineVersion::AirStrike3DII, levels, error));
	HANATOKA_CHECK_EQUAL(error.mMessage, "G_LoadLevelList: Couldn't open '\\maps\\levels.txt'");
	HANATOKA_CHECK(loadWeapons(files, objects, weapons, error) && weapons.size() == 0);	// none is fine
}
