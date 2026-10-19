#include "airstrike/game/AirStrikeGame.h"

#include "airstrike/formats/TgaImage.h"
#include "hanatoka/core/Log.h"
#include "hanatoka/platform/Platform.h"

#include <algorithm>


namespace hanatoka::airstrike
{

	bool AirStrikeGame::startup(app::Application& application, const std::filesystem::path& gameFolder, const app::GameVersion* version)
	{
		(void)application;
		if (!mFiles.mount(gameFolder))
		{
			for (const std::string& error : mFiles.getErrors())
				HANATOKA_LOG_ERROR("{}", error);
			platform::showErrorMessage(mTitle.mInfo.mName, "The game's archives couldn't be read (see log.txt).");
			return false;
		}
		HANATOKA_LOG_INFO("{} {}: the game's files mounted from {}", mTitle.mInfo.mName, (nullptr != version) ? version->mName : "?",
			platform::pathToUtf8(gameFolder));

		if (!mTitle.mLogoImage.empty())
		{
			TgaImage image;
			std::string error;
			const std::optional<std::vector<uint8>> data = mFiles.read(mTitle.mLogoImage);
			if (!data || !parseTga(mTitle.mLogoImage, *data, image, error))
				HANATOKA_LOG_WARNING("{}: {}", mTitle.mLogoImage, data ? error : std::string("not found"));
			else
			{
				mLogo.resize(int(image.mWidth), int(image.mHeight));
				for (uint32 y = 0; y < image.mHeight; ++y)
				{
					const uint8* in = &image.mPixels[size_t(image.mHeight - 1 - y) * image.mWidth * 4];	// bottom row first
					uint32* out = mLogo.getRow(int(y));
					for (uint32 x = 0; x < image.mWidth; ++x, in += 4)
					{
						const uint32 alpha = in[3];
						out[x] = ((in[0] * alpha / 255) << 16) | ((in[1] * alpha / 255) << 8) | (in[2] * alpha / 255);
					}
				}
			}
		}
		return true;
	}

	void AirStrikeGame::runFrame(app::FrameContext& context)
	{
		Framebuffer& image = *context.mImage;
		if (mDrawn)
			return;
		image.fill(0);
		// The 4:3 area in the middle, the logo centred in it, scaled down only if it doesn't fit
		const int areaHeight = image.getHeight();
		const int areaWidth = std::min(image.getWidth(), areaHeight * 4 / 3);
		if (mLogo.getWidth() > 0)
		{
			const int left = (image.getWidth() - areaWidth) / 2;
			const float scale = std::min({ 1.0f, float(areaWidth) / mLogo.getWidth(), float(areaHeight) / mLogo.getHeight() });
			const int width = int(mLogo.getWidth() * scale);
			const int height = int(mLogo.getHeight() * scale);
			const int x0 = left + (areaWidth - width) / 2;
			const int y0 = (areaHeight - height) / 2;
			for (int y = 0; y < height; ++y)
			{
				const uint32* in = mLogo.getRow(std::min(int(y / scale), mLogo.getHeight() - 1));
				uint32* out = image.getRow(y0 + y) + x0;
				for (int x = 0; x < width; ++x)
					out[x] = in[std::min(int(x / scale), mLogo.getWidth() - 1)];
			}
		}
		mDrawn = true;
	}

}
