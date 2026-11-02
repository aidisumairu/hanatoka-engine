/*
*	Sounds and the mixer: WAV decoding (8-bit unsigned, 16-bit, stereo, refusals), voices at their rate, gain, the end
*	of a sound, loops, stopping; the module player.
*/

#include "framework/Test.h"
#include "audio/TestWav.h"
#include "hanatoka/audio/Mixer.h"
#include "hanatoka/audio/ModulePlayer.h"

#include <cmath>


using namespace hanatoka::audio;
using hanatoka::test::makeWav;

HANATOKA_TEST(audio_wav_decodes_8_and_16_bit_pcm)
{
	PcmSound sound;
	std::string error;
	const std::vector<uint8> eight = makeWav(11025, 8, 1, { 0x80, 0xff, 0x00 });
	HANATOKA_CHECK(decodeWav(eight, sound, error));
	HANATOKA_CHECK_EQUAL(sound.mRate, 11025);
	HANATOKA_CHECK_EQUAL(sound.frames(), size_t(3));
	HANATOKA_CHECK_EQUAL(sound.mSamples[0], int16(0));
	HANATOKA_CHECK_EQUAL(sound.mSamples[1], int16(127 << 8));
	HANATOKA_CHECK_EQUAL(sound.mSamples[2], int16(-32768));

	const std::vector<uint8> stereo = makeWav(22050, 16, 2, { 0x34, 0x12, 0xff, 0xff, 0x01, 0x00 });	// a frame and a half
	HANATOKA_CHECK(decodeWav(stereo, sound, error));
	HANATOKA_CHECK_EQUAL(sound.frames(), size_t(1));
	HANATOKA_CHECK_EQUAL(sound.mSamples[0], int16(0x1234));
	HANATOKA_CHECK_EQUAL(sound.mSamples[1], int16(-1));

	std::vector<uint8> adpcm = makeWav(22050, 4, 1, { 0, 0 });
	adpcm[20] = 2;					// the format tag
	HANATOKA_CHECK(!decodeWav(adpcm, sound, error));
	HANATOKA_CHECK(!error.empty());
	const std::vector<uint8> text = { 'n', 'o', 't', ' ', 'a', ' ', 'w', 'a', 'v', 'e', '!', '!' };
	HANATOKA_CHECK(!decodeWav(text, sound, error));
}

HANATOKA_TEST(audio_mixer_plays_voices_at_their_rate)
{
	auto sound = std::make_shared<PcmSound>();
	sound->mRate = 100;
	sound->mSamples = { 0, 16384, -16384, 8192 };
	Mixer mixer;
	const Mixer::VoiceId once = mixer.play(sound, 0.5f, false);
	HANATOKA_CHECK(once != 0);
	HANATOKA_CHECK_EQUAL(mixer.countPlaying(sound.get()), size_t(1));

	// At its own rate the samples as they are, × the gain, on both sides; then it ends
	std::vector<float> out(6 * 2, 0.0f);
	mixer.mixInto(out.data(), 6, 100);
	HANATOKA_CHECK_EQUAL(out[2], 0.25f);
	HANATOKA_CHECK_EQUAL(out[3], 0.25f);
	HANATOKA_CHECK_EQUAL(out[4], -0.25f);
	HANATOKA_CHECK_EQUAL(out[8], 0.0f);
	HANATOKA_CHECK(!mixer.isPlaying(once));

	// At twice the output rate: halfway samples interpolated
	mixer.play(sound, 1.0f, false);
	std::vector<float> slow(2 * 2, 0.0f);
	mixer.mixInto(slow.data(), 2, 200);
	HANATOKA_CHECK_EQUAL(slow[2], 0.25f);
	mixer.stopAll();

	// A loop goes round; stop ends it
	const Mixer::VoiceId loop = mixer.play(sound, 1.0f, true);
	std::vector<float> looped(10 * 2, 0.0f);
	mixer.mixInto(looped.data(), 10, 100);
	HANATOKA_CHECK(mixer.isPlaying(loop));
	HANATOKA_CHECK_EQUAL(looped[2 * 5], 0.5f);			// frame 5 is sample 1 again
	mixer.stop(loop);
	HANATOKA_CHECK(!mixer.isPlaying(loop));

	auto empty = std::make_shared<PcmSound>();
	HANATOKA_CHECK_EQUAL(mixer.play(empty, 1.0f, false), Mixer::VoiceId(0));
}

HANATOKA_TEST(audio_pcm16_clamps)
{
	std::vector<int16> out;
	const std::vector<float> stereo = { 0.5f, -2.0f, 2.0f, 0.0f };
	appendPcm16(out, stereo);
	HANATOKA_CHECK_EQUAL(out.size(), size_t(4));
	HANATOKA_CHECK_EQUAL(out[0], int16(16384));
	HANATOKA_CHECK_EQUAL(out[1], int16(-32768));
	HANATOKA_CHECK_EQUAL(out[2], int16(32767));
}

HANATOKA_TEST(audio_mixer_pan_and_oldest)
{
	// Panned fully right: the left side silent, the right at full; the oldest voice of a sound found
	auto sound = std::make_shared<PcmSound>();
	sound->mRate = 1000;
	sound->mSamples = { 16384, 16384, 16384, 16384 };
	Mixer mixer;
	const Mixer::VoiceId first = mixer.play(sound, 1.0f, false);
	mixer.play(sound, 1.0f, false);
	HANATOKA_CHECK_EQUAL(mixer.oldestPlaying(sound.get()), first);
	mixer.stopAll();
	const Mixer::VoiceId voice = mixer.play(sound, 1.0f, false);
	mixer.setPan(voice, 1.0f);
	std::vector<float> out(2, 0.0f);
	mixer.mixInto(out.data(), 1, 1000);
	HANATOKA_CHECK_EQUAL(out[0], 0.0f);
	HANATOKA_CHECK_EQUAL(out[1], 0.5f);
}

HANATOKA_TEST(audio_mixer_voice_rate)
{
	// A voice at twice its sound's rate ends in half the frames
	auto sound = std::make_shared<PcmSound>();
	sound->mRate = 1000;
	sound->mSamples = { 16384, 16384, 16384, 16384 };
	Mixer mixer;
	const Mixer::VoiceId voice = mixer.play(sound, 1.0f, false);
	mixer.setRate(voice, 2000);
	std::vector<float> out(4, 0.0f);
	mixer.mixInto(out.data(), 2, 1000);
	HANATOKA_CHECK(!mixer.isPlaying(voice));
}

HANATOKA_TEST(audio_module_player_loads_and_refuses)
{
	// A ProTracker module: title, 31 empty sample headers, one order, "M.K.", one empty pattern of 64 rows × 4 channels
	std::vector<uint8> mod(20 + 31 * 30, 0);
	mod.push_back(1);					// song length
	mod.push_back(127);
	mod.resize(mod.size() + 128, 0);	// the order table: pattern 0
	for (char c : std::string("M.K."))
		mod.push_back(uint8(c));
	mod.resize(mod.size() + 64 * 4 * 4, 0);

	ModulePlayer player;
	std::string error;
	HANATOKA_CHECK(player.load(mod, true, error));
	HANATOKA_CHECK(player.isLoaded());
	HANATOKA_CHECK_EQUAL(player.getOrderCount(), 1);
	player.setOrder(0);
	std::vector<float> out(256 * 2, 0.25f);
	player.mixInto(out.data(), 256, 48000, 1.0f);
	HANATOKA_CHECK_EQUAL(out[0], 0.25f);				// silence added
	HANATOKA_CHECK_EQUAL(out[511], 0.25f);

	const std::vector<uint8> junk(100, 0x55);
	HANATOKA_CHECK(!player.load(junk, true, error));
	HANATOKA_CHECK(!player.isLoaded());
	HANATOKA_CHECK(!error.empty());
}

HANATOKA_TEST(audio_ogg_vorbis_refuses_other_data)
{
	// The decoding itself is stb_vorbis's, checked on the game's 106 effects (hanatoka-pizzapanic sounds)
	PcmSound sound;
	std::string error;
	const std::vector<uint8> junk(100, 0x55);
	HANATOKA_CHECK(!decodeOggVorbis(junk, sound, error));
	HANATOKA_CHECK_EQUAL(error, "not an Ogg Vorbis stream");
	HANATOKA_CHECK(!decodeOggVorbis(std::span<const uint8>(), sound, error));
}
