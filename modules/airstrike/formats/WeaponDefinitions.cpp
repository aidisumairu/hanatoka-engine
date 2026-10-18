/*
*	Weapons (see WeaponDefinitions.h). Every value must be on its key's line; unknown keys are skipped silently.
*/

#include "airstrike/formats/WeaponDefinitions.h"
#include "airstrike/formats/FileSystem.h"

#include <format>


namespace hanatoka::airstrike
{

	namespace
	{
		constexpr bool NEXT_LINE = true;
		constexpr bool SAME_LINE = false;

		// G_FindObjectType: logs an unknown name and gives 0
		int findObject(const ObjectTable& objects, const std::string& name, std::vector<std::string>& warnings)
		{
			const int index = objects.find(name);
			if (index == 0)
				warnings.push_back(std::format("ERROR: Unknown object '{}'.", name));
			return index;
		}
	}


	void WeaponTable::parse(std::string_view fileName, std::string_view text, const ObjectTable& objects,
		std::vector<std::string>& warnings)
	{
		ScriptReader reader(fileName, text);
		while (parseOne(reader, objects, warnings))
		{
		}
	}

	const WeaponDef* WeaponTable::find(std::string_view name) const
	{
		for (const WeaponDef& weapon : mWeapons)
		{
			if (weapon.mName == name)
				return &weapon;
		}
		return nullptr;
	}

	bool WeaponTable::parseOne(ScriptReader& reader, const ObjectTable& objects, std::vector<std::string>& warnings)
	{
		if (!reader.next(NEXT_LINE))
			return false;
		if (mWeapons.size() >= MAX_WEAPONS)
			reader.fail("Too many weapons.");

		WeaponDef& weapon = mWeapons.emplace_back();
		weapon.mName = reader.token();
		if (!reader.next(NEXT_LINE))
			return false;
		if (!reader.is("{"))
			reader.fail("'{' expected");

		while (true)
		{
			if (!reader.next(NEXT_LINE))
				reader.fail("Unexpected end of file");
			if (reader.is("}"))
				return true;

			if (reader.is("flash"))
			{
				weapon.mFlashName = reader.nextString(SAME_LINE);
				weapon.mFlash = findObject(objects, weapon.mFlashName, warnings);
			}
			else if (reader.is("missile"))
			{
				weapon.mMissileName = reader.nextString(SAME_LINE);
				weapon.mMissile = findObject(objects, weapon.mMissileName, warnings);
			}
			else if (reader.is("speed"))
				weapon.mSpeed = reader.nextFloat(SAME_LINE);
		}
	}


	bool loadWeapons(FileSystem& files, const ObjectTable& objects, WeaponTable& weapons, ScriptError& error,
		std::vector<std::string>* warnings)
	{
		weapons.clear();
		std::vector<std::string> localWarnings;
		std::vector<std::string>& messages = (warnings != nullptr) ? *warnings : localWarnings;
		for (const std::string& path : files.list("weapons", "wpn"))
		{
			const std::optional<std::vector<uint8>> data = files.read(path);
			if (!data)
				continue;
			try
			{
				weapons.parse(path, std::string_view(reinterpret_cast<const char*>(data->data()), data->size()), objects,
					messages);
			}
			catch (const ScriptException& exception)
			{
				error = exception.mError;
				return false;
			}
		}
		return true;
	}

}
