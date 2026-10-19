/*
*	hanatoka-test-game: an empty game on the engine (no game folder): a moving colour gradient, the arrow keys move a
*	square, a mouse button lights it. For checking the window, the backends, input, the dev mode and the main loop;
*	`-frames=<n>` quits by itself (the smoke test).
*/

#include "hanatoka/app/Main.h"

#include <SDL3/SDL_scancode.h>

#include <algorithm>
#include <cmath>


namespace
{
	class TestGame : public hanatoka::app::Game
	{
	public:
		hanatoka::app::GameInfo getInfo() const override
		{
			hanatoka::app::GameInfo info;
			info.mName = "Hanatoka Test Game";
			info.mOrganization = "Hanatoka";
			info.mFolderName = "test-game";
			info.mVersion = HANATOKA_VERSION_STRING;
			info.mImageWidth = 640;
			info.mImageHeight = 480;
			return info;
		}

		bool startup(hanatoka::app::Application&, const std::filesystem::path&, const hanatoka::app::GameVersion*) override
		{
			return true;
		}

		void runFrame(hanatoka::app::FrameContext& context) override
		{
			mTime += context.mSeconds;
			const hanatoka::platform::Input* input = context.mInput;
			const double speed = 200.0 * context.mSeconds;
			if (nullptr != input)
			{
				mX += (input->isKeyDown(SDL_SCANCODE_RIGHT) - input->isKeyDown(SDL_SCANCODE_LEFT)) * speed;
				mY += (input->isKeyDown(SDL_SCANCODE_DOWN) - input->isKeyDown(SDL_SCANCODE_UP)) * speed;
			}
			hanatoka::Framebuffer& image = *context.mImage;
			mX = std::clamp(mX, 0.0, double(image.getWidth() - 32));
			mY = std::clamp(mY, 0.0, double(image.getHeight() - 32));
			const int shift = int(mTime * 60.0);
			for (int y = 0; y < image.getHeight(); ++y)
			{
				uint32* row = image.getRow(y);
				for (int x = 0; x < image.getWidth(); ++x)
					row[x] = (uint32((x + shift) & 0xFF) << 16) | (uint32(y & 0xFF) << 8) | 0x40;
			}
			const bool lit = (nullptr != input) && input->isMouseDown(0);
			image.fillRect(int(mX), int(mY), 32, 32, lit ? 0xFFFFFFu : 0x202020u);
		}

	private:
		double mTime = 0.0;
		double mX = 304.0;
		double mY = 224.0;
	};
}


int main(int argc, char* argv[])
{
	TestGame game;
	return hanatoka::app::run(argc, argv, game);
}
