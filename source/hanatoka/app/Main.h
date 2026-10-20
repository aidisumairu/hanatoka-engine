/*
*	Include in the one source file of a game that defines main(). SDL_main supplies the platform's real entry point
*	(WinMain for a GUI executable on Windows, UTF-8 arguments) and calls this main():
*
*		#include "hanatoka/app/Main.h"
*
*		int main(int argc, char* argv[])
*		{
*			MyGame game;
*			return hanatoka::app::run(argc, argv, game);
*		}
*/

#pragma once

#include "hanatoka/app/Application.h"
#include "hanatoka/Hanahanu.h"
#include "hanahanu/platform/HighPerformanceGpu.h"		// the discrete GPU on laptops with two

#include <SDL3/SDL_main.h>
