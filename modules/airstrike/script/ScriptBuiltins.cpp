/*
*	The names a script can bind (see ScriptBuiltins.h), in the order of the executables' tables (AirStrike 3D II 0x49d5d0
*	and 0x49d908; AirStrike 3D 0x455f70 and 0x456228 hold the names marked true, in the same order; Gulf Thunder's are
*	AirStrike 3D II's).
*/

#include "airstrike/script/ScriptBuiltins.h"

#include <algorithm>


namespace hanatoka::airstrike
{

	namespace
	{
		constexpr ScriptName FUNCTIONS[] =
		{
			{ "debug", true },
			{ "RespawnPlayer", true },
			{ "EndLevel", true },
			{ "GameOver", false },
			{ "random", true },
			{ "crandom", true },
			{ "sin", true },
			{ "cos", true },
			{ "tan", true },
			{ "atan", true },
			{ "atan2", false },
			{ "abs", true },
			{ "min", true },
			{ "max", true },
			{ "lerp", true },
			{ "copysign", false },
			{ "floor", false },
			{ "floor2", false },
			{ "fmod", false },
			{ "vec_copy", true },
			{ "vec_add", true },
			{ "vec_sub", true },
			{ "vec_ma", true },
			{ "vec_length", true },
			{ "vec_norm", true },
			{ "vec_scale", true },
			{ "vec_setlen", true },
			{ "vec_toyaw", true },
			{ "vec_toangles", true },
			{ "ClearAxis", true },
			{ "AnglesToAxis", true },
			{ "create", true },
			{ "remove", true },
			{ "activate", true },
			{ "deactivate", true },
			{ "getentity", true },
			{ "setskin", true },
			{ "callback", true },
			{ "AttachEntity", true },
			{ "DetachEntity", false },
			{ "AttachActivate", true },
			{ "AttachDeactivate", true },
			{ "AttachCallback", true },
			{ "ParentCallback", true },
			{ "move", true },
			{ "movex", true },
			{ "movey", true },
			{ "movez", true },
			{ "rotate", true },
			{ "rotatex", true },
			{ "rotatey", true },
			{ "rotatez", true },
			{ "sleep", true },
			{ "Shoot", true },
			{ "Damage", true },
			{ "RadialDamage", true },
			{ "RadialDamagePlayer", false },
			{ "RotateTo", true },
			{ "lRotateTo", true },
			{ "RotateToClamp", true },
			{ "lRotateToClamp", true },
			{ "MoveToNextWP", true },
			{ "lMoveToNextWP", true },
			{ "RotateToNextWP", true },
			{ "lRotateToNextWP", true },
			{ "GetWaypointDelay", true },
			{ "TerrainHeight", true },
			{ "WaterHeight", false },
			{ "PlaceLight", true },
			{ "CameraQuake", true },
			{ "LockTarget", true },
			{ "IsValidTarget", true },
			{ "StartSound", true },
			{ "StartLoopingSound", true },
			{ "StopLoopingSound", true },
			{ "TraceLine", true },
			{ "TraceLineDamage", true },
			{ "Lightning", true },
			{ "PushPlayer", true },
			{ "G_AddPowerUp", true },
			{ "G_UsePowerUp", true },
			{ "G_GetPowerUp", true },
			{ "G_SetPowerUpCount", false },
			{ "G_AddMissiles", true },
			{ "G_UseMissile", true },
			{ "G_GetMissiles", true },
			{ "G_GetUpgrade", true },
			{ "G_SetUpgrade", true },
			{ "ShowTutorialHint", true },
			{ "PlayerFreezeHealth", true },
			{ "PlayerDisableAction", true },
			{ "FreezeHealth", true },
			{ "SetFlag", true },
			{ "ClearFlag", true },
			{ "SetModel", true },
			{ "TerraMorph", false },
			{ "IsMultiplayer", false },
			{ "IsPlayerInGame", false },
			{ "GetMapPosOfs", false },
			{ "GetPlayerAccel", false },
			{ "GetPlayersDistance", false },
		};

		constexpr ScriptName VARIABLES[] =
		{
			{ "self", true },
			{ "other", true },
			{ "cb_msg", true },
			{ "cb_parm1", true },
			{ "cb_parm2", true },
			{ "player", true },
			{ "player1", false },
			{ "player2", false },
			{ "p_action", true },
			{ "p_maxHealth", false },
			{ "p_scores", true },
			{ "p_lives", true },
			{ "p_stars", true },
			{ "p_speedfactor", true },
			{ "p_counter1", true },
			{ "p_counter2", true },
			{ "p_counter3", true },
			{ "p_weapon", true },
			{ "l_night", true },
			{ "l_water", true },
			{ "l_waterlevel", true },
			{ "frametime", true },
			{ "time", true },
			{ "camera", true },
			{ "cameramode", false },
			{ "g_map_pos", true },
			{ "g_damage_factor", true },
			{ "g_health_factor", true },
		};

		bool contains(std::span<const ScriptName> names, std::string_view name, EngineVersion version)
		{
			return std::any_of(names.begin(), names.end(), [&](const ScriptName& entry)
				{ return entry.mName == name && (entry.mInAirStrike3D || version != EngineVersion::AirStrike3D); });
		}
	}


	std::span<const ScriptName> scriptFunctions()					{ return FUNCTIONS; }
	std::span<const ScriptName> scriptVariables()					{ return VARIABLES; }

	bool isScriptFunction(std::string_view name, EngineVersion version)	{ return contains(FUNCTIONS, name, version); }
	bool isScriptVariable(std::string_view name, EngineVersion version)	{ return contains(VARIABLES, name, version); }

}
