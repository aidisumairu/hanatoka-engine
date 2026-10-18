/*
*	The AirStrike engine's weapons (`weapons\*.wpn`, `G_LoadWeapons` / `G_ParseWeapon`;
*	docs/formats/text-definitions.md): a projectile object, a muzzle flash object and a speed per weapon. The object
*	names are resolved to object numbers at load time, so the objects load first.
*/

#pragma once

#include "airstrike/formats/ObjectDefinitions.h"

#include <string>
#include <string_view>
#include <vector>


namespace hanatoka::airstrike
{

	struct WeaponDef
	{
		std::string mName;
		std::string mFlashName;
		int mFlash = 0;				// object number, 0 if none or unknown
		std::string mMissileName;
		int mMissile = 0;
		float mSpeed = 0.0f;
	};


	class WeaponTable
	{
	public:
		static constexpr size_t MAX_WEAPONS = 256;

	public:
		// Unknown object names are listed in `warnings` ("ERROR: Unknown object '%s'.", as the original logs them)
		void parse(std::string_view fileName, std::string_view text, const ObjectTable& objects,
			std::vector<std::string>& warnings);
		void clear()										{ mWeapons.clear(); }

		size_t size() const									{ return mWeapons.size(); }
		const WeaponDef& get(size_t index) const			{ return mWeapons[index]; }		// 0 … size() - 1
		const WeaponDef* find(std::string_view name) const;	// the first with this name

	private:
		bool parseOne(ScriptReader& reader, const ObjectTable& objects, std::vector<std::string>& warnings);

	private:
		std::vector<WeaponDef> mWeapons;
	};

	// Every file `FileSystem::list("weapons", "wpn")` returns; no weapon files is not an error
	bool loadWeapons(FileSystem& files, const ObjectTable& objects, WeaponTable& weapons, ScriptError& error,
		std::vector<std::string>* warnings = nullptr);

}
