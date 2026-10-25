/*
*	Object definitions: keys and constants, defaults, attachments, the original's quirks, loading through the folder walk.
*/

#include "framework/Test.h"
#include "airstrike/TestArchive.h"
#include "airstrike/formats/FileSystem.h"
#include "airstrike/formats/ObjectDefinitions.h"

#include <cmath>


using namespace hanatoka::airstrike;
using namespace hanatoka::test;

namespace
{
	ObjectTable parseText(std::string_view text, std::vector<std::string>* warningsOut = nullptr)
	{
		ObjectTable table;
		std::vector<std::string> warnings;
		table.parse("test.obj", text, warnings);
		if (warningsOut != nullptr)
			*warningsOut = warnings;
		return table;
	}
}


HANATOKA_TEST(Objects_AirStrike3D_keys)
{
	// ParseObject (AirStrike 3D's January build 0x40a240): no speed, civilian, skid_mark, FL_ONWATER_NORMAL / _FLAT or
	// TOUCH_CIVILIAN; touch replaces (1, 2, ALL 3)
	ObjectTable table;
	table.setVersion(EngineVersion::AirStrike3D);
	std::vector<std::string> warnings;
	table.parse("t", "a {\n speed 5\n civilian\n flag FL_ONWATER_FLAT\n touch TOUCH_ENEMIES\n touch TOUCH_PLAYER\n}\n"
		"b {\n touch TOUCH_ALL\n}\nc {\n touch TOUCH_CIVILIAN\n}\n", warnings);
	const ObjectDef& a = table.get(1);
	HANATOKA_CHECK(a.mSpeed == 0.0f && a.mSide != Side::Civilian && a.mFlags == 0 && a.mTouch == TouchFlags::PLAYER);
	HANATOKA_CHECK_EQUAL(warnings.size(), size_t(3));			// speed, its 5 read as a key, civilian
	HANATOKA_CHECK_EQUAL(table.get(2).mTouch, uint32(3));
	HANATOKA_CHECK_EQUAL(table.get(3).mTouch, uint32(0));
}

HANATOKA_TEST(Objects_Keys)
{
	const ObjectTable table = parseText(R"(
// rotor
vint_a3_red {
	model	"models\helics\vints\vint_a.mdl"
	skin	"models\helics\vints\vint_3_red.tga"
	blend	BLEND_ALPHA
	rflag	RF_NOCULLING
	rflag	RF_NODEPTHWRITE
	sort	SORT_TRANS
	script	"scripts\helics\vint270.scr"
}

helic1 {
	model "m.mdl"
	envmap "gfx\envmap1.tga"
	envmode ENV_CHROME
	shadow SHADOW_PLANAR_LOW
	enemy
	health 120
	damage 15
	speed 37.5
	score 500
	flag FL_ONGROUND_NORMAL
	flag FL_NONTARGET
	touch TOUCH_PLAYER
	scale 1.5
	bbox_scale 0.5 0.6 0.8
	frames 2 8
	min -1 -2 -3 -4
	max 1 2 3 4
	light_dir 3 1 0.5 0.25 0 0 2 9
}
)");
	HANATOKA_CHECK_EQUAL(table.size(), size_t(2));

	const ObjectDef& rotor = table.get(1);
	HANATOKA_CHECK_EQUAL(rotor.mName, "vint_a3_red");
	HANATOKA_CHECK_EQUAL(rotor.mModel, "models\\helics\\vints\\vint_a.mdl");
	HANATOKA_CHECK(rotor.mBlend == BlendMode::Alpha);
	HANATOKA_CHECK_EQUAL(rotor.mRenderFlags, RenderFlags::NO_CULLING | RenderFlags::NO_DEPTH_WRITE);
	HANATOKA_CHECK(rotor.mSort == SortClass::Trans);
	HANATOKA_CHECK_EQUAL(rotor.mScript, "scripts\\helics\\vint270.scr");
	HANATOKA_CHECK(rotor.mBoundingBoxScale[0] == 0.7f && rotor.mBoundingBoxScale[2] == 0.7f);	// the default

	const ObjectDef& helic = table.get(2);
	HANATOKA_CHECK_EQUAL(helic.mRenderFlags, RenderFlags::ENVIRONMENT_MAP);
	HANATOKA_CHECK(helic.mEnvMode == EnvMode::Chrome);
	HANATOKA_CHECK(helic.mShadow == ShadowMode::PlanarProjectedLow);		// SHADOW_PLANAR_LOW is read as projected
	HANATOKA_CHECK(helic.mSide == Side::Enemy);
	HANATOKA_CHECK_EQUAL(helic.mHealth, 120);
	HANATOKA_CHECK_EQUAL(helic.mDamage, 15);
	HANATOKA_CHECK_EQUAL(helic.mSpeed, 37.5f);
	HANATOKA_CHECK_EQUAL(helic.mScore, 500);
	HANATOKA_CHECK_EQUAL(helic.mFlags, ObjectFlags::ON_GROUND_NORMAL | ObjectFlags::NON_TARGET);
	HANATOKA_CHECK_EQUAL(helic.mTouch, TouchFlags::PLAYER);
	HANATOKA_CHECK_EQUAL(helic.mScale, 1.5f);
	HANATOKA_CHECK(helic.mBoundingBoxScale[1] == 0.6f);
	HANATOKA_CHECK(helic.mFrames[0] == 2 && helic.mFrames[1] == 8);
	HANATOKA_CHECK(helic.mMin[3] == -4.0f && helic.mMax[0] == 1.0f);
	HANATOKA_CHECK(helic.mLightDirectional);
	HANATOKA_CHECK_EQUAL(helic.mLightNumber, 3);
	HANATOKA_CHECK(helic.mLightDirection[2] == 1.0f);						// normalised
	HANATOKA_CHECK_EQUAL(helic.mLightLast, 9.0f);
}

HANATOKA_TEST(Objects_TypeAndTouch)
{
	const ObjectTable table = parseText(R"(
spark { type TYPE_SPRITE touch TOUCH_ENEMIES }
mark { type TYPE_MARK }
model { type TYPE_MODEL }
all {
	touch TOUCH_ENEMIES
	touch TOUCH_ALL
}
)");
	HANATOKA_CHECK(table.get(1).mType == ObjectType::Sprite);
	HANATOKA_CHECK_EQUAL(table.get(1).mFlags, ObjectFlags::POINT_COLLISION);	// every type but TYPE_MODEL
	HANATOKA_CHECK_EQUAL(table.get(1).mTouch, TouchFlags::ENEMIES);
	HANATOKA_CHECK(table.get(2).mType == ObjectType::Mark);
	HANATOKA_CHECK_EQUAL(table.get(3).mFlags, 0u);
	HANATOKA_CHECK_EQUAL(table.get(4).mTouch, TouchFlags::ALL);
}

HANATOKA_TEST(Objects_Attachments)
{
	const ObjectTable table = parseText(R"(
helic {
	attach vint_a3_red tag_vint
	attach abs night id lamp lamp_obj tag_lamp
}
)");
	const ObjectDef& def = table.get(1);
	HANATOKA_CHECK_EQUAL(def.mAttachments.size(), size_t(2));
	HANATOKA_CHECK_EQUAL(def.mAttachments[0].mObject, "vint_a3_red");
	HANATOKA_CHECK_EQUAL(def.mAttachments[0].mTag, "tag_vint");
	HANATOKA_CHECK(!def.mAttachments[0].mAbsolute && !def.mAttachments[0].mNightOnly);
	HANATOKA_CHECK(def.mAttachments[1].mAbsolute && def.mAttachments[1].mNightOnly);
	HANATOKA_CHECK_EQUAL(def.mAttachments[1].mId, "lamp");
	HANATOKA_CHECK_EQUAL(def.mAttachments[1].mObject, "lamp_obj");
	HANATOKA_CHECK_EQUAL(def.mAttachments[1].mTag, "tag_lamp");

	// The 65th attach keyword is ignored alone: its two words are then read as (unknown) keys
	std::string text = "many {\n";
	for (int i = 0; i < 65; ++i)
		text += std::format("attach o{} t{}\n", i, i);
	text += "}\n";
	std::vector<std::string> warnings;
	const ObjectTable many = parseText(text, &warnings);
	HANATOKA_CHECK_EQUAL(many.get(1).mAttachments.size(), ObjectDef::MAX_ATTACHMENTS);
	HANATOKA_CHECK_EQUAL(warnings.size(), size_t(2));
}

HANATOKA_TEST(Objects_FindAndDuplicates)
{
	std::vector<std::string> warnings;
	const ObjectTable table = parseText("a { health 1 }\nb { }\na { health 2 }\nlast\n", &warnings);
	HANATOKA_CHECK_EQUAL(table.size(), size_t(4));		// duplicates count, and a bare name at the end is an object
	HANATOKA_CHECK_EQUAL(table.find("a"), 1);
	HANATOKA_CHECK_EQUAL(table.get(table.find("a")).mHealth, 1);	// the first definition wins
	HANATOKA_CHECK_EQUAL(table.find("b"), 2);
	HANATOKA_CHECK_EQUAL(table.find("last"), 4);
	HANATOKA_CHECK_EQUAL(table.find("A"), 0);			// names are case-sensitive
	HANATOKA_CHECK(warnings.empty());
}

HANATOKA_TEST(Objects_Errors)
{
	std::vector<std::string> warnings;
	ObjectTable table;
	HANATOKA_CHECK_THROWS(table.parse("t", "a model \"x\" }", warnings));		// '{' expected
	HANATOKA_CHECK_THROWS(table.parse("t", "a { health 5", warnings));			// unexpected end of file
	HANATOKA_CHECK_THROWS(table.parse("t", "a { health\n5 }", warnings));		// health's value on the next line
	table.clear();
	table.parse("t", "a { model\n\"m.mdl\" mystery }", warnings);			// model's value may be on the next line
	HANATOKA_CHECK_EQUAL(table.get(1).mModel, "m.mdl");
	HANATOKA_CHECK_EQUAL(warnings.size(), size_t(1));
	HANATOKA_CHECK_EQUAL(warnings[0], "'a': Unknown object parameter 'mystery'.");

	try
	{
		ObjectTable fresh;
		fresh.parse("objects\\x.obj", "a {\n\n health 5", warnings);
		HANATOKA_CHECK(false);
	}
	catch (const ScriptException& exception)
	{
		HANATOKA_CHECK_EQUAL(exception.mError.mFile, "objects\\x.obj");
		HANATOKA_CHECK_EQUAL(exception.mError.mLine, 3);
		HANATOKA_CHECK_EQUAL(exception.mError.mMessage, "Unexpected end of file");
	}
}

HANATOKA_TEST(Objects_TooMany)
{
	std::string text;
	for (size_t i = 0; i <= ObjectTable::MAX_OBJECTS; ++i)
		text += std::format("o{} {{ }}\n", i);
	std::vector<std::string> warnings;
	ObjectTable table;
	HANATOKA_CHECK_THROWS(table.parse("t", text, warnings));
	HANATOKA_CHECK_EQUAL(table.size(), ObjectTable::MAX_OBJECTS);
}

HANATOKA_TEST(Objects_LoadThroughFolderWalk)
{
	// pak1 is searched before pak0; an entry in both is parsed twice, and pak1's definition wins
	TempFolder game;
	const std::filesystem::path data = game.getPath() / "data";
	const auto writeApk = [](const std::filesystem::path& path, const std::vector<TestFile>& files, uint8 seed)
	{
		const std::vector<uint8> bytes = buildApk(files, makeTestKey(seed));
		writeFile(path, bytes.data(), bytes.size());
	};
	writeApk(data / "pak0.apk", { { "objects\\tanks.obj", "tank { health 10 }", true },
		{ "objects\\items.obj", "star { score 5 }", true }, { "scripts\\x.scr", "RCSL", false } }, 1);
	writeApk(data / "pak1.apk", { { "objects\\tanks.obj", "tank { health 99 }", true } }, 2);

	FileSystem files;
	HANATOKA_CHECK(files.mount(game.getPath()));
	const std::vector<std::string> expectedPaths = { "objects\\tanks.obj", "objects\\tanks.obj", "objects\\items.obj" };
	HANATOKA_CHECK(files.list("objects", "obj") == expectedPaths);

	ObjectTable objects;
	ScriptError error;
	HANATOKA_CHECK(loadObjects(files, objects, error));
	HANATOKA_CHECK_EQUAL(objects.size(), size_t(3));
	HANATOKA_CHECK_EQUAL(objects.get(objects.find("tank")).mHealth, 99);

	// A loose copy is what gets read, for every listed entry
	writeFile(data / "objects" / "tanks.obj", "tank { health 7 }");
	HANATOKA_CHECK(files.mount(game.getPath()));
	HANATOKA_CHECK(loadObjects(files, objects, error));
	HANATOKA_CHECK_EQUAL(objects.get(objects.find("tank")).mHealth, 7);
}

HANATOKA_TEST(Objects_LooseOnlyListing)
{
	// Without archive matches, the loose files of the folder itself (not subfolders) with the extension, in name order
	TempFolder game;
	const std::filesystem::path data = game.getPath() / "data";
	writeFile(data / "objects" / "b.obj", "b { }");
	writeFile(data / "objects" / "A.OBJ", "a { }");
	writeFile(data / "objects" / "notes.txt", "x");
	writeFile(data / "objects" / "sub" / "c.obj", "c { }");

	FileSystem files;
	HANATOKA_CHECK(files.mount(game.getPath()));
	const std::vector<std::string> expected = { "objects\\a.obj", "objects\\b.obj" };
	HANATOKA_CHECK(files.list("objects", "obj") == expected);

	ObjectTable objects;
	ScriptError error;
	HANATOKA_CHECK(loadObjects(files, objects, error));
	HANATOKA_CHECK_EQUAL(objects.find("a"), 1);

	TempFolder empty;
	writeFile(empty.getPath() / "data" / "readme.txt", "x");
	HANATOKA_CHECK(files.mount(empty.getPath()));
	HANATOKA_CHECK(!loadObjects(files, objects, error));
	HANATOKA_CHECK_EQUAL(error.mMessage, "G_LoadObjects: Couldn't find object files.");
}
