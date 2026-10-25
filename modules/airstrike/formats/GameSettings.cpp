#include "airstrike/formats/GameSettings.h"


namespace hanatoka::airstrike
{

	namespace
	{
		// The value of `name="..."` within one tag's text; empty if it has none
		std::string attribute(std::string_view tag, std::string_view name)
		{
			for (size_t at = tag.find(name); at != std::string_view::npos; at = tag.find(name, at + 1))
			{
				// (a whole attribute name: after a space, then =")
				if (at == 0 || tag[at - 1] != ' ')
					continue;
				size_t value = at + name.size();
				if (tag.substr(value, 2) != "=\"")
					continue;
				value += 2;
				const size_t end = tag.find('"', value);
				return (end == std::string_view::npos) ? std::string() : std::string(tag.substr(value, end - value));
			}
			return {};
		}
	}

	GameSettings parseGameSettings(std::string_view input)
	{
		// The comments out first (the files' "change tag ImageTemp to Image" notes)
		std::string text;
		for (size_t at = 0; at < input.size();)
		{
			const size_t comment = input.find("<!--", at);
			text.append(input.substr(at, comment - at));
			if (comment == std::string_view::npos)
				break;
			const size_t end = input.find("-->", comment);
			at = (end == std::string_view::npos) ? input.size() : end + 3;
		}

		GameSettings settings;
		const auto tagAt = [&](size_t at) { return std::string_view(text).substr(at, text.find('>', at) - at); };
		if (const size_t info = text.find("<Info "); info != std::string::npos)
		{
			settings.mVersion = attribute(tagAt(info), "version");
			settings.mCopyright = attribute(tagAt(info), "copyright");
		}
		// <Intros>' BuiltIn, Image and Video entries (0x41e130: other tags skipped), by their name attribute
		const size_t intros = text.find("<Intros>");
		const size_t introsEnd = text.find("</Intros>");
		if (intros != std::string::npos && introsEnd != std::string::npos)
		{
			for (size_t at = text.find('<', intros + 1); at < introsEnd; at = text.find('<', at + 1))
			{
				const std::string_view tag = tagAt(at + 1);
				for (std::string_view kind : { "BuiltIn", "Image", "Video" })
				{
					if (tag.starts_with(kind) && tag.size() > kind.size() && tag[kind.size()] == ' ')
						settings.mIntros.push_back(std::string(kind) + ":" + attribute(tag, "name"));
				}
			}
		}
		return settings;
	}

}
