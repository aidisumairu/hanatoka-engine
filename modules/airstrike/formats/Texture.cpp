/*
*	Texture lookup (see Texture.h): AirStrike 3D's R_RegisterTexture (0x418cf0, the extension cut 0x41f7d0, the loader
*	0x4187e0); the sequels' (0x4384b0, the loader 0x4380e0 with the cut 0x422c60 and D3DX at 0x450177).
*/

#include "airstrike/formats/Texture.h"
#include "airstrike/formats/FileSystem.h"

#include <format>


namespace hanatoka::airstrike
{

	std::string stripExtension(std::string_view path)
	{
		// From the last character back: a '.' at index 1 or later cuts; a separator before it stops the search
		for (ptrdiff_t i = ptrdiff_t(path.size()) - 1; i >= 1; )
		{
			if (path[size_t(i)] == '.')
				return std::string(path.substr(0, size_t(i)));
			--i;
			if (path[size_t(i)] == '/' || path[size_t(i)] == '\\')
				break;
		}
		return std::string(path);
	}

	std::optional<std::string> findTexture(const FileSystem& files, std::string_view name, EngineVersion version)
	{
		if (name.empty())
			return std::nullopt;

		if (version == EngineVersion::AirStrike3D)
		{
			std::string path = stripExtension(name) + ".tga";
			if (files.locate(path).mSource == FileSystem::Source::None)
				return std::nullopt;
			return path;
		}

		const std::string base = stripExtension(name);
		for (std::string path : { std::string(name), base + ".tga", base + ".jpg" })
		{
			if (files.locate(path).mSource == FileSystem::Source::Loose)
				return path;
		}
		return std::nullopt;
	}

	bool loadTexture(FileSystem& files, std::string_view name, EngineVersion version, TgaImage& image, std::string& path,
		std::string& error, std::vector<std::string>* warnings)
	{
		image = TgaImage {};
		path.clear();
		const std::optional<std::string> found = findTexture(files, name, version);
		if (!found)
		{
			error = std::format("texture '{}' not found", name);
			return false;
		}
		path = *found;
		if (normalizeApkPath(stripExtension(path) + ".tga") != normalizeApkPath(path))
		{
			error = std::format("'{}': only TGA textures are supported so far", path);
			return false;
		}
		const std::optional<std::vector<uint8>> data = files.read(path);
		if (!data)
		{
			error = std::format("'{}' can't be read", path);
			return false;
		}
		return parseTga(path, *data, image, error, warnings);
	}

}
