/*
*	The engine's names a compiled script binds to by name (docs/formats/rcsl.md "Built-ins"): the built-in functions
*	(FUNC; `SL_GetExternFunc`, "Built-in function '%s' not supported." for others) and the engine variables (DEFS: self,
*	other, player, p_lives, time, …). AirStrike 3D has a subset of each.
*/

#pragma once

#include "airstrike/EngineVersion.h"

#include <span>
#include <string_view>


namespace hanatoka::airstrike
{

	class ScriptMachine;

	struct ScriptName
	{
		std::string_view mName;
		bool mInAirStrike3D = true;					// false: the sequels only
	};

	std::span<const ScriptName> scriptFunctions();
	std::span<const ScriptName> scriptVariables();

	bool isScriptFunction(std::string_view name, EngineVersion version);
	bool isScriptVariable(std::string_view name, EngineVersion version);

	// The built-ins that need nothing of the world: maths, vectors, axes, sleep, SetFlag / ClearFlag
	void defineMathBuiltins(ScriptMachine& vm);

}
