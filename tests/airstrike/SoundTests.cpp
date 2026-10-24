/*
*	The AirStrike sound layer: registration by name (the archives first), a 2D sample's single voice, the others' four,
*	the 32 slots and the failed plays that keep theirs, loops, the volumes.
*/

#include "framework/Test.h"
#include "airstrike/TestArchive.h"
#include "audio/TestWav.h"
#include "airstrike/formats/FileSystem.h"
#include "airstrike/game/Sound.h"


using namespace hanatoka::airstrike;
using namespace hanatoka::test;

namespace
{
	std::string wavText(uint8 level, size_t frames)
	{
		const std::vector<uint8> bytes = makeWav(1000, 8, 1, std::vector<uint8>(frames, level));
		return std::string(bytes.begin(), bytes.end());
	}

	// Renders `frames` at the sounds' own rate and returns the first frame's left sample
	int16 render(Sound& sound, size_t frames)
	{
		std::vector<int16> out;
		sound.render(out, frames, 1000);
		return out.empty() ? int16(0) : out[0];
	}
}

HANATOKA_TEST(sound_registers_by_name_and_limits_voices)
{
	TempFolder game;
	const std::filesystem::path data = game.getPath() / "data";
	const std::vector<uint8> apk = buildApk({ { "sounds\\shot.wav", wavText(0xc0, 10), false } }, makeTestKey(1));
	writeFile(data / "pak0.apk", apk.data(), apk.size());
	writeFile(data / "sounds" / "shot.wav", wavText(0x40, 10));		// the archive's copy wins for sounds
	writeFile(data / "sounds" / "type.wav", wavText(0xc0, 10));
	FileSystem files;
	HANATOKA_CHECK(files.mount(game.getPath()));
	Sound sound(files);
	sound.setVolumes(1.0f, 1.0f);

	const int shot = sound.registerSound("sounds\\shot.wav", false);
	HANATOKA_CHECK_EQUAL(shot, 1);
	HANATOKA_CHECK_EQUAL(sound.registerSound("sounds\\shot.wav", false), 1);
	const int type = sound.registerSound("sounds\\type.wav", true);
	HANATOKA_CHECK_EQUAL(type, 2);
	HANATOKA_CHECK_EQUAL(sound.registerSound("", false), 0);
	const int missing = sound.registerSound("sounds\\missing.wav", false);	// keeps its index, plays nothing
	HANATOKA_CHECK_EQUAL(missing, 3);
	HANATOKA_CHECK_EQUAL(sound.play(missing), uint32(0));

	// A 2D sample: one voice at a time
	HANATOKA_CHECK(sound.play(type) != 0);
	HANATOKA_CHECK_EQUAL(sound.play(type), uint32(0));
	HANATOKA_CHECK(render(sound, 1) > 0);		// 0xc0: above the middle
	render(sound, 20);
	HANATOKA_CHECK(sound.play(type) != 0);		// ended: free again
	render(sound, 20);

	// The others four at a time; at an entity each takes a slot, and a failed play keeps its slot
	const int entity = 0;
	for (int i = 0; i < 4; ++i)
		HANATOKA_CHECK(sound.playAt(shot, &entity, false) != 0);
	HANATOKA_CHECK_EQUAL(sound.playAt(shot, &entity, false), uint32(0));
	HANATOKA_CHECK_EQUAL(sound.slotsInUse(), size_t(5));
	HANATOKA_CHECK(render(sound, 1) > 0);		// pak0's copy (0xc0), not the loose one (0x40)
	render(sound, 20);
	sound.update();
	HANATOKA_CHECK_EQUAL(sound.slotsInUse(), size_t(1));

	// A loop plays on until stopped; without an entity no slot is taken
	const uint32 loop = sound.playAt(shot, &entity, true);
	render(sound, 50);
	sound.update();
	HANATOKA_CHECK_EQUAL(sound.slotsInUse(), size_t(2));
	sound.stop(loop);
	sound.update();
	HANATOKA_CHECK_EQUAL(sound.slotsInUse(), size_t(1));
	HANATOKA_CHECK(sound.playAt(shot, nullptr, true) != 0);
	HANATOKA_CHECK_EQUAL(sound.slotsInUse(), size_t(1));

	// The volume (× 100 truncated) scales the samples; the teardown forgets everything
	sound.freeAll();
	HANATOKA_CHECK_EQUAL(sound.slotsInUse(), size_t(0));
	HANATOKA_CHECK_EQUAL(sound.registerSound("sounds\\type.wav", true), 1);
	sound.play(1);
	sound.setVolumes(1.0f, 1.0f);
	std::vector<int16> full;
	sound.render(full, 1, 1000);
	sound.freeAll();
	sound.registerSound("sounds\\type.wav", true);
	sound.play(1);
	sound.setVolumes(0.5f, 1.0f);
	std::vector<int16> half;
	sound.render(half, 1, 1000);
	HANATOKA_CHECK(std::abs(int(full[0]) - 2 * int(half[0])) <= 1);
}

HANATOKA_TEST(sound_3d_hearing)
{
	// The listener at the origin facing +y: full within 400, 400 / (400 + 2 × 200) = 0.5 at 600, held from 700
	// (400 / 1000); a sound at +x fully right, ahead centred
	using A = std::array<float, 2>;
	HANATOKA_CHECK_EQUAL(Sound::hear3D(A{ 0.0f, 300.0f }, A{ 0.0f, 1.0f })[0], 1.0f);
	HANATOKA_CHECK(std::abs(Sound::hear3D(A{ 0.0f, 600.0f }, A{ 0.0f, 1.0f })[0] - 0.5f) < 1e-6f);
	HANATOKA_CHECK(std::abs(Sound::hear3D(A{ 0.0f, 5000.0f }, A{ 0.0f, 1.0f })[0] - 0.4f) < 1e-6f);
	HANATOKA_CHECK(std::abs(Sound::hear3D(A{ 100.0f, 0.0f }, A{ 0.0f, 1.0f })[1] - 1.0f) < 1e-6f);
	HANATOKA_CHECK_EQUAL(Sound::hear3D(A{ 0.0f, 100.0f }, A{ 0.0f, 1.0f })[1], 0.0f);
}
