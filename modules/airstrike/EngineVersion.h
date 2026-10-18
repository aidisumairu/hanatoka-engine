/*
*	The two branches of the AirStrike engine (docs/engine.md): AirStrike 3D's (OpenGL), and the sequels' (Direct3D 8;
*	AirStrike 3D II and Gulf Thunder share one build). Readers take it where the data differs between them; each game
*	repo knows its version.
*/

#pragma once


namespace hanatoka::airstrike
{

	enum class EngineVersion
	{
		AirStrike3D,		// AirStrike 3D 1.70
		AirStrike3DII		// AirStrike 3D II 2.51, Gulf Thunder 2.71
	};

}
