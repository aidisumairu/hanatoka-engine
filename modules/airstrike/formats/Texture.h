/*
*	Where a texture name (a model's, a particle system's, …) leads: the file each engine branch would load for it
*	(`R_RegisterTexture`; docs/formats/tga.md "Lookup"). The branches differ:
*
*	- AirStrike 3D replaces the extension with `.tga` and opens the result through its file system (loose file or
*	  archive).
*	- The sequels hand the file to D3DX, which only sees loose files: `data\<name>` as given, else with `.tga`, else
*	  with `.jpg`. That is why they ship the textures loose as well as in pak0.
*
*	  std::string path;
*	  TgaImage image;
*	  if (!loadTexture(files, model.mTexture, version, image, path, error))
*	      …
*/

#pragma once

#include "airstrike/EngineVersion.h"
#include "airstrike/formats/TgaImage.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>


namespace hanatoka::airstrike
{

	class FileSystem;

	// The game's extension cut: back to the last '.' that comes after the last '/' or '\' and isn't the first character
	std::string stripExtension(std::string_view path);

	// The path the game would load for `name`, or nothing (an empty name, no file)
	std::optional<std::string> findTexture(const FileSystem& files, std::string_view name, EngineVersion version);

	// findTexture() then parseTga(); `path` is the file found. A `.jpg` (possible in the sequels, none in the data) is an
	// error for now.
	bool loadTexture(FileSystem& files, std::string_view name, EngineVersion version, TgaImage& image, std::string& path,
		std::string& error, std::vector<std::string>* warnings = nullptr);

}
