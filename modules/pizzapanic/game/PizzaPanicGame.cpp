#include "pizzapanic/game/PizzaPanicGame.h"

#include "hanahanu/core/Log.h"
#include "hanahanu/platform/Platform.h"


namespace hanatoka::pizzapanic
{

	bool PizzaPanicGame::startup(app::Application&, const std::filesystem::path& gameFolder, const app::GameVersion* version)
	{
		HANAHANU_LOG_INFO("{} {}: the game's files in {}", mTitle.mInfo.mName, (nullptr != version) ? version->mName : "?",
			platform::pathToUtf8(gameFolder));
		return true;
	}

	void PizzaPanicGame::runFrame(app::FrameContext& context)
	{
		// The stand-in picture (P0): the game's tomato red
		Framebuffer& image = *context.mImage;
		image.fillRect(0, 0, image.getWidth(), image.getHeight(), 0xC0302Au);
	}

}
