#include "pizzapanic/game/PizzaPanicGame.h"
#include "pizzapanic/game/DevPanels.h"
#include "hanatoka/app/Application.h"

#include "hanahanu/core/Log.h"
#include "hanahanu/platform/Platform.h"


namespace hanatoka::pizzapanic
{

	bool PizzaPanicGame::startup(app::Application& application, const std::filesystem::path& gameFolder, const app::GameVersion* version)
	{
		HANAHANU_LOG_INFO("{} {}: the game's files in {}", mTitle.mInfo.mName, (nullptr != version) ? version->mName : "?",
			platform::pathToUtf8(gameFolder));
		if (dev::DevMode* const devMode = application.getDevMode())
			addDevPanels(*devMode, application.getWindow(), gameFolder, mMixer, mMusic);
		return true;
	}

	void PizzaPanicGame::runFrame(app::FrameContext& context)
	{
		// The stand-in picture (P0): the game's tomato red
		Framebuffer& image = *context.mImage;
		image.fillRect(0, 0, image.getWidth(), image.getHeight(), 0xC0302Au);

		if (nullptr != context.mAudio)
		{
			mAudioFrames += context.mSeconds * double(context.mAudioSampleRate);
			const size_t frames = size_t(mAudioFrames);
			mAudioFrames -= double(frames);
			mAudioBuffer.assign(frames * 2, 0.0f);
			mMixer.mixInto(mAudioBuffer.data(), frames, context.mAudioSampleRate);
			mMusic.mixInto(mAudioBuffer.data(), frames, context.mAudioSampleRate, 1.0f);
			audio::appendPcm16(*context.mAudio, mAudioBuffer);
		}
	}

}
