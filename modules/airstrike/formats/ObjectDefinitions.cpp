/*
*	Object definitions (see ObjectDefinitions.h). Which values may continue on the next line follows the original key
*	by key (docs/formats/text-definitions.md).
*/

#include "airstrike/formats/ObjectDefinitions.h"
#include "airstrike/formats/FileSystem.h"

#include <cmath>
#include <format>


namespace hanatoka::airstrike
{

	namespace
	{
		constexpr bool NEXT_LINE = true;		// the value may be on a later line
		constexpr bool SAME_LINE = false;		// the value must follow on the same line

		void normalize(std::array<float, 3>& v)
		{
			const float length = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
			if (length != 0.0f)
			{
				const float inverse = 1.0f / length;
				for (float& component : v)
					component *= inverse;
			}
		}
	}


	void ObjectTable::parse(std::string_view fileName, std::string_view text, std::vector<std::string>& warnings)
	{
		ScriptReader reader(fileName, text);
		while (parseOne(reader, warnings))
		{
		}
	}

	int ObjectTable::find(std::string_view name) const
	{
		for (size_t i = 0; i < mObjects.size(); ++i)
		{
			if (mObjects[i].mName == name)
				return int(i + 1);
		}
		return 0;
	}

	bool ObjectTable::parseOne(ScriptReader& reader, std::vector<std::string>& warnings)
	{
		if (!reader.next(NEXT_LINE))
			return false;
		if (mObjects.size() >= MAX_OBJECTS)
			reader.fail("ParseObject: Too many objects in object files.");

		ObjectDef& def = mObjects.emplace_back();
		def.mName = reader.token();
		const bool airStrike3D = mVersion == EngineVersion::AirStrike3D;		// (setVersion: its keys)

		// A name at the very end of the text makes an object with the defaults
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

			if (reader.is("type"))
			{
				reader.next(SAME_LINE);
				if (reader.is("TYPE_MODEL"))
					def.mType = ObjectType::Model;
				else if (reader.is("TYPE_SPRITE"))
					def.mType = ObjectType::Sprite;
				else if (reader.is("TYPE_VSPRITE"))
					def.mType = ObjectType::VSprite;
				else if (reader.is("TYPE_HSPRITE"))
					def.mType = ObjectType::HSprite;
				else if (reader.is("TYPE_MARK"))
					def.mType = ObjectType::Mark;
				if (def.mType != ObjectType::Model)
					def.mFlags |= ObjectFlags::POINT_COLLISION;
			}
			else if (reader.is("model"))
			{
				reader.next(NEXT_LINE);
				def.mModel = reader.token();
			}
			else if (reader.is("skin"))
			{
				reader.next(NEXT_LINE);
				def.mSkin = reader.token();
			}
			else if (reader.is("envmap"))
			{
				reader.next(NEXT_LINE);
				def.mEnvironmentMap = reader.token();
				def.mRenderFlags |= RenderFlags::ENVIRONMENT_MAP;
			}
			else if (reader.is("blend"))
			{
				reader.next(NEXT_LINE);
				if (reader.is("BLEND_ALPHA"))
					def.mBlend = BlendMode::Alpha;
				else if (reader.is("BLEND_ADD"))
					def.mBlend = BlendMode::Add;
				else if (reader.is("BLEND_FILTER"))
					def.mBlend = BlendMode::Filter;
			}
			else if (reader.is("envmode"))
			{
				reader.next(NEXT_LINE);
				if (reader.is("ENV_GLITTER"))
					def.mEnvMode = EnvMode::Glitter;
				else if (reader.is("ENV_CHROME"))
					def.mEnvMode = EnvMode::Chrome;
				else if (reader.is("ENV_QUAD"))
					def.mEnvMode = EnvMode::Quad;
			}
			else if (reader.is("rflag"))
			{
				reader.next(NEXT_LINE);
				if (reader.is("RF_NOLIGHTING"))
					def.mRenderFlags |= RenderFlags::NO_LIGHTING;
				else if (reader.is("RF_NODLIGHT"))
					def.mRenderFlags |= RenderFlags::NO_DYNAMIC_LIGHT;
				else if (reader.is("RF_NOCULLING"))
					def.mRenderFlags |= RenderFlags::NO_CULLING;
				else if (reader.is("RF_NODEPTHTEST"))
					def.mRenderFlags |= RenderFlags::NO_DEPTH_TEST;
				else if (reader.is("RF_NODEPTHWRITE"))
					def.mRenderFlags |= RenderFlags::NO_DEPTH_WRITE;
				else if (reader.is("RF_BANNER"))
					def.mRenderFlags |= RenderFlags::BANNER;
			}
			else if (reader.is("shadow"))
			{
				reader.next(NEXT_LINE);
				if (reader.is("SHADOW_PROJECTED"))
					def.mShadow = ShadowMode::Projected;
				else if (reader.is("SHADOW_PROJECTED_LOW"))
					def.mShadow = ShadowMode::ProjectedLow;
				else if (reader.is("SHADOW_PROJECTED_HIGH"))
					def.mShadow = ShadowMode::ProjectedHigh;
				else if (reader.is("SHADOW_PLANAR") || reader.is("SHADOW_PLANAR_PROJECTED"))
					def.mShadow = ShadowMode::PlanarProjected;
				else if (reader.is("SHADOW_PLANAR_LOW") || reader.is("SHADOW_PLANAR_PROJECTED_LOW"))
					def.mShadow = ShadowMode::PlanarProjectedLow;
				else if (reader.is("SHADOW_PLANAR_HIGH") || reader.is("SHADOW_PLANAR_PROJECTED_HIGH"))
					def.mShadow = ShadowMode::PlanarProjectedHigh;
			}
			else if (reader.is("light"))
			{
				def.mLightNumber = reader.nextInteger(SAME_LINE);
				for (float& value : def.mLightValues)
					value = reader.nextFloat(SAME_LINE);
			}
			else if (reader.is("light_dir"))
			{
				def.mLightDirectional = true;
				def.mLightNumber = reader.nextInteger(SAME_LINE);
				for (float& value : def.mLightValues)
					value = reader.nextFloat(SAME_LINE);
				for (float& value : def.mLightDirection)
					value = reader.nextFloat(SAME_LINE);
				normalize(def.mLightDirection);
				def.mLightLast = float(reader.nextInteger(SAME_LINE));
			}
			else if (reader.is("sort"))
			{
				reader.next(NEXT_LINE);
				if (reader.is("SORT_OPAQUE"))
					def.mSort = SortClass::Opaque;
				else if (reader.is("SORT_TRANS"))
					def.mSort = SortClass::Trans;
				else if (reader.is("SORT_EFFECT"))
					def.mSort = SortClass::Effect;
			}
			else if (reader.is("player"))
				def.mSide = Side::Player;
			else if (reader.is("enemy"))
				def.mSide = Side::Enemy;
			else if (reader.is("civilian") && !airStrike3D)
				def.mSide = Side::Civilian;
			else if (reader.is("item"))
				def.mSide = Side::Item;
			else if (reader.is("health"))
				def.mHealth = reader.nextInteger(SAME_LINE);
			else if (reader.is("damage"))
				def.mDamage = reader.nextInteger(SAME_LINE);
			else if (reader.is("speed") && !airStrike3D)
				def.mSpeed = reader.nextFloat(SAME_LINE);
			else if (reader.is("score"))
				def.mScore = reader.nextInteger(SAME_LINE);
			else if (reader.is("flag"))
			{
				reader.next(NEXT_LINE);
				if (reader.is("FL_ONGROUND"))
					def.mFlags |= ObjectFlags::ON_GROUND;
				else if (reader.is("FL_ONGROUND_NORMAL"))
					def.mFlags |= ObjectFlags::ON_GROUND_NORMAL;
				else if (reader.is("FL_ONWATER"))
					def.mFlags |= ObjectFlags::ON_WATER;
				else if (reader.is("FL_ONWATER_NORMAL") && !airStrike3D)
					def.mFlags |= ObjectFlags::ON_WATER_NORMAL;
				else if (reader.is("FL_ONWATER_FLAT") && !airStrike3D)
					def.mFlags |= ObjectFlags::ON_WATER_FLAT;
				else if (reader.is("FL_NODRAW"))
					def.mFlags |= ObjectFlags::NO_DRAW;
				else if (reader.is("FL_TEMPORARY"))
					def.mFlags |= ObjectFlags::TEMPORARY;
				else if (reader.is("FL_NONTARGET"))
					def.mFlags |= ObjectFlags::NON_TARGET;
				else if (reader.is("FL_POINT_COLLISION"))
					def.mFlags |= ObjectFlags::POINT_COLLISION;
			}
			else if (reader.is("touch"))
			{
				reader.next(SAME_LINE);
				// (AirStrike 3D's replaces: 1, 2, 3)
				if (airStrike3D)
				{
					if (reader.is("TOUCH_ENEMIES"))
						def.mTouch = TouchFlags::ENEMIES;
					else if (reader.is("TOUCH_PLAYER"))
						def.mTouch = TouchFlags::PLAYER;
					else if (reader.is("TOUCH_ALL"))
						def.mTouch = TouchFlags::ENEMIES | TouchFlags::PLAYER;
				}
				else
				{
					if (reader.is("TOUCH_ENEMIES"))
						def.mTouch |= TouchFlags::ENEMIES;
					if (reader.is("TOUCH_PLAYER"))
						def.mTouch |= TouchFlags::PLAYER;
					if (reader.is("TOUCH_CIVILIAN"))
						def.mTouch |= TouchFlags::CIVILIAN;
					if (reader.is("TOUCH_ALL"))
						def.mTouch = TouchFlags::ALL;
				}
			}
			else if (reader.is("attach"))
			{
				// With 64 attachments the original ignores the keyword alone: the rest of the line is read as keys
				if (def.mAttachments.size() < ObjectDef::MAX_ATTACHMENTS)
				{
					Attachment attachment;
					while (true)
					{
						reader.next(SAME_LINE);
						if (reader.is("abs"))
							attachment.mAbsolute = true;
						else if (reader.is("night"))
							attachment.mNightOnly = true;
						else if (reader.is("id"))
						{
							reader.next(SAME_LINE);
							attachment.mId = reader.token();
						}
						else
							break;
					}
					attachment.mObject = reader.token();
					reader.next(SAME_LINE);
					attachment.mTag = reader.token();
					def.mAttachments.push_back(std::move(attachment));
				}
			}
			else if (reader.is("skid_mark") && !airStrike3D)
			{
				SkidMarkDef mark;
				for (float& value : mark.mValues)
					value = reader.nextFloat(SAME_LINE);
				reader.next(SAME_LINE);
				mark.mTexture = reader.token();
				def.mSkidMarks.push_back(std::move(mark));
			}
			else if (reader.is("scale"))
				def.mScale = reader.nextFloat(SAME_LINE);
			else if (reader.is("bbox_scale"))
			{
				for (float& value : def.mBoundingBoxScale)
					value = reader.nextFloat(SAME_LINE);
			}
			else if (reader.is("frames"))
			{
				for (int32& value : def.mFrames)
					value = reader.nextInteger(SAME_LINE);
			}
			else if (reader.is("min"))
			{
				for (float& value : def.mMin)
					value = reader.nextFloat(SAME_LINE);
			}
			else if (reader.is("max"))
			{
				for (float& value : def.mMax)
					value = reader.nextFloat(SAME_LINE);
			}
			else if (reader.is("script"))
			{
				reader.next(SAME_LINE);
				def.mScript = reader.token();
			}
			else
				warnings.push_back(std::format("'{}': Unknown object parameter '{}'.", def.mName, reader.token()));
		}
	}


	bool loadObjects(FileSystem& files, ObjectTable& objects, ScriptError& error, std::vector<std::string>* warnings)
	{
		objects.clear();
		std::vector<std::string> localWarnings;
		std::vector<std::string>& messages = (warnings != nullptr) ? *warnings : localWarnings;

		const std::vector<std::string> paths = files.list("objects", "obj");
		if (paths.empty())
		{
			error = ScriptError { "", 0, "G_LoadObjects: Couldn't find object files." };
			return false;
		}
		for (const std::string& path : paths)
		{
			const std::optional<std::vector<uint8>> data = files.read(path);
			if (!data)
				continue;			// the original skips a file it can't open
			try
			{
				objects.parse(path, std::string_view(reinterpret_cast<const char*>(data->data()), data->size()), messages);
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
