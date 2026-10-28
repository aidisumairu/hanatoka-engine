/*
*	Pizza Panic's dev panels (see DevPanels.h).
*/

#include "pizzapanic/game/DevPanels.h"
#include "pizzapanic/formats/GfxImage.h"
#include "pizzapanic/formats/MapFile.h"
#include "pizzapanic/formats/Sound.h"
#include "pizzapanic/formats/WordList.h"
#include "hanahanu/core/File.h"
#include "hanahanu/dev/DevMode.h"
#include "hanahanu/platform/ImageTexture.h"
#include "hanahanu/platform/Platform.h"
#include "hanahanu/platform/Window.h"
#include "hanatoka/audio/Mixer.h"
#include "hanatoka/audio/ModulePlayer.h"

#include <imgui.h>

#include <algorithm>
#include <format>
#include <map>
#include <memory>
#include <string>
#include <system_error>
#include <vector>


namespace hanatoka::pizzapanic
{

	namespace
	{
		constexpr int TILE_SIZE = 32;
		constexpr int MAX_PICTURE = 8192;		// per side, for the dev texture

		enum class ViewKind { Lines, Image, Sound, Music };

		struct FileRow
		{
			std::string mPath;					// relative to the game folder, '/'
			uint64 mSize = 0;
		};

		struct FilesState
		{
			std::vector<FileRow> mRows;			// made when the panel first shows
			char mFilter[96] = {};
			int mSelected = -1;
			ViewKind mKind = ViewKind::Lines;
			std::vector<std::string> mLines;
			Framebuffer mImage;
			platform::ImageTexture mTexture;
			float mImageZoom = 1.0f;
			std::map<std::string, std::unique_ptr<GfxImage>> mTileSets;	// by path, null: doesn't load
			std::shared_ptr<const audio::PcmSound> mPcm;
			audio::Mixer::VoiceId mVoice = 0;
			int mTune = 1;
		};

		void listFiles(FilesState& state, const std::filesystem::path& folder)
		{
			std::error_code error;
			for (const char* name : { "Maps", "Graphics", "TileSets", "Audio" })
			{
				for (const auto& entry : std::filesystem::recursive_directory_iterator(folder / name, error))
				{
					if (entry.is_regular_file(error))
						state.mRows.push_back({ std::filesystem::relative(entry.path(), folder).generic_string(), entry.file_size(error) });
				}
			}
			state.mRows.push_back({ "wordlist.txt", std::filesystem::file_size(folder / "wordlist.txt", error) });
			std::sort(state.mRows.begin(), state.mRows.end(), [](const FileRow& a, const FileRow& b) { return a.mPath < b.mPath; });
		}

		// Keyed pixels over a checkerboard; `out` 0x00RRGGBB
		uint32 overChecker(const uint8* rgba, int x, int y)
		{
			if (rgba[3] != 0)
				return (uint32(rgba[0]) << 16) | (uint32(rgba[1]) << 8) | rgba[2];
			const uint32 back = (((x >> 3) ^ (y >> 3)) & 1) ? 0x99 : 0x66;
			return (back << 16) | (back << 8) | back;
		}

		void toFramebuffer(const GfxImage& image, Framebuffer& out)
		{
			out.resize(int(image.mWidth), int(image.mHeight));
			for (uint32 y = 0; y < image.mHeight; ++y)
			{
				uint32* row = out.getRow(int(y));
				for (uint32 x = 0; x < image.mWidth; ++x)
					row[x] = overChecker(&image.mPixels[(size_t(y) * image.mWidth + x) * 4], int(x), int(y));
			}
		}

		const GfxImage* tileSet(FilesState& state, const std::filesystem::path& folder, const std::string& path)
		{
			auto [it, added] = state.mTileSets.try_emplace(path);
			if (added && !path.empty())
			{
				const std::optional<std::vector<uint8>> data = file::readBinary(folder / path);
				auto image = std::make_unique<GfxImage>();
				std::string error;
				if (data && parseGfx(path, *data, *image, error))
					it->second = std::move(image);
			}
			return it->second.get();
		}

		// shortcut: every layer at its tile position, no parallax or origin (the floats' use is P4), clipped to 8192
		void drawMap(FilesState& state, const std::filesystem::path& folder, const MapFile& map)
		{
			int width = 0;
			int height = 0;
			for (const MapLayer& layer : map.mLayers)
			{
				width = std::max(width, int(layer.mWidth) * TILE_SIZE);
				height = std::max(height, int(layer.mHeight) * TILE_SIZE);
			}
			width = std::clamp(width, 1, MAX_PICTURE);
			height = std::clamp(height, 1, MAX_PICTURE);
			state.mImage.resize(width, height);
			for (int y = 0; y < height; ++y)
			{
				uint32* row = state.mImage.getRow(y);
				for (int x = 0; x < width; ++x)
					row[x] = ((((x >> 3) ^ (y >> 3)) & 1) != 0) ? 0x999999 : 0x666666;
			}
			for (const MapLayer& layer : map.mLayers)
			{
				const GfxImage* tiles = tileSet(state, folder, layer.mTileSet);
				if (nullptr == tiles)
					continue;
				for (uint32 ty = 0; ty < layer.mHeight; ++ty)
				{
					for (uint32 tx = 0; tx < layer.mWidth; ++tx)
					{
						const uint16 tile = layer.mTiles[size_t(ty) * layer.mWidth + tx];
						if (tile == 0 || tile >= tiles->mFrames.size())
							continue;
						const GfxFrame& frame = tiles->mFrames[tile];
						for (int y = 0; y < frame.mHeight; ++y)
						{
							const int outY = int(ty) * TILE_SIZE + y;
							const int inY = frame.mY + y;
							if (outY >= height || inY < 0 || inY >= int(tiles->mHeight))
								continue;
							uint32* row = state.mImage.getRow(outY);
							for (int x = 0; x < frame.mWidth; ++x)
							{
								const int outX = int(tx) * TILE_SIZE + x;
								const int inX = frame.mX + x;
								if (outX >= width || inX < 0 || inX >= int(tiles->mWidth))
									continue;
								const uint8* in = &tiles->mPixels[(size_t(inY) * tiles->mWidth + size_t(inX)) * 4];
								if (in[3] != 0)
									row[outX] = (uint32(in[0]) << 16) | (uint32(in[1]) << 8) | in[2];
							}
						}
					}
				}
			}
		}

		void openFile(FilesState& state, const std::filesystem::path& folder, audio::Mixer& mixer)
		{
			const FileRow& row = state.mRows[size_t(state.mSelected)];
			mixer.stop(state.mVoice);
			state.mVoice = 0;
			state.mPcm.reset();
			state.mLines.clear();
			state.mKind = ViewKind::Lines;
			state.mImageZoom = 1.0f;
			if (row.mPath == MUSIC_FILE)
			{
				state.mKind = ViewKind::Music;
				return;
			}
			const std::optional<std::vector<uint8>> data = file::readBinary(folder / row.mPath);
			if (!data)
			{
				state.mLines.push_back("Can't be read");
				return;
			}
			const std::string extension = std::filesystem::path(row.mPath).extension().string();
			std::string error;
			std::vector<std::string> warnings;
			if (extension == ".gfx")
			{
				GfxImage image;
				if (!parseGfx(row.mPath, *data, image, error, &warnings))
					state.mLines.push_back(error);
				else
				{
					state.mKind = ViewKind::Image;
					toFramebuffer(image, state.mImage);
					state.mLines.push_back(std::format("{} x {}, {} bits, {} palettes, flags {}, info {}, key {:#08x}, {} frames",
						image.mWidth, image.mHeight, image.mBits, image.mPaletteCount, image.mFlags, image.mInfoValue,
						image.mColorKey, image.mFrames.size()));
					for (size_t n = 0; n < image.mFrames.size(); ++n)
					{
						const GfxFrame& f = image.mFrames[n];
						state.mLines.push_back(std::format("{:4}: {:3},{:3} {:3}x{:<3} at {:3},{:<3} of {:3}x{:<3} flags {} value {}", n,
							f.mX, f.mY, f.mWidth, f.mHeight, f.mOffsetX, f.mOffsetY, f.mFullWidth, f.mFullHeight, f.mFlags, f.mProperty));
					}
				}
			}
			else if (extension == ".ogg")
			{
				audio::PcmSound pcm;
				if (!audio::decodeOggVorbis(*data, pcm, error))
					state.mLines.push_back(error);
				else
				{
					state.mKind = ViewKind::Sound;
					state.mLines.push_back(std::format("Ogg Vorbis {} Hz, {} channel(s), {:.2f} s", pcm.mRate, pcm.mChannels,
						double(pcm.frames()) / std::max(pcm.mRate, 1)));
					state.mPcm = std::make_shared<const audio::PcmSound>(std::move(pcm));
				}
			}
			else if (row.mPath == "wordlist.txt")
			{
				const std::vector<std::string> words = parseWordList(*data);
				for (size_t n = 0; n < words.size(); ++n)
					state.mLines.push_back(std::format("{:3}  {}", n, words[n]));
			}
			else if (row.mPath.starts_with("Maps/"))
			{
				MapFile map;
				if (!parseMap(row.mPath, *data, map, error))
					state.mLines.push_back(error);
				else
				{
					state.mKind = ViewKind::Image;
					drawMap(state, folder, map);
					state.mLines.push_back(std::format("Version {} ({}), objects version {}, start {} / {}", map.mVersion,
						map.mHeaderValue, map.mObjectVersion, map.mStartObject, map.mStartPoint));
					for (const MapLayer& layer : map.mLayers)
						state.mLines.push_back(std::format("layer {} {}x{} {} ({} {} {} {}) ({} {} {} {})", layer.mName, layer.mWidth,
							layer.mHeight, layer.mTileSet, layer.mValues[0], layer.mValues[1], layer.mValues[2], layer.mValues[3],
							layer.mValueA, layer.mValueB, layer.mValueC, layer.mValueD));
					for (size_t n = 0; n < map.mObjects.size(); ++n)
					{
						const MapObject& o = map.mObjects[n];
						std::string line = std::format("{:3}: {} at {}, {} ({}; {}, {}, {}), {} points, {}, links {} {}", n, o.mType,
							o.mX, o.mY, o.mValue, o.mX2, o.mY2, o.mValue2, o.mPoints.size(), o.mValue3, o.mLinks[0], o.mLinks[1]);
						for (int bit = 0; bit < 4; ++bit)
						{
							if ((o.mOptional & (1u << bit)) != 0)
								line += std::format(" i{}={}", bit, o.mInts[bit]);
						}
						for (int bit = 0; bit < 4; ++bit)
						{
							if ((o.mOptional & (0x10u << bit)) != 0)
								line += std::format(" f{}={}", bit, o.mFloats[bit]);
						}
						state.mLines.push_back(line);
					}
				}
			}
			else
				state.mLines.push_back(std::format("{} bytes (no viewer)", data->size()));
			for (const std::string& warning : warnings)
				state.mLines.push_back("warning: " + warning);
		}

		ImTextureRef textureRef(const platform::ImageTexture& texture)
		{
			return ImTextureRef(static_cast<ImTextureID>(texture.getImGuiTextureId()));
		}

		void drawFilesPanel(FilesState& state, platform::Window& window, const std::filesystem::path& folder, audio::Mixer& mixer,
			audio::ModulePlayer& music)
		{
			if (state.mRows.empty())
				listFiles(state, folder);
			ImGui::TextWrapped("%s, %zu files", platform::pathToUtf8(folder).c_str(), state.mRows.size());
			ImGui::SetNextItemWidth(ImGui::GetFontSize() * 16.0f);
			ImGui::InputTextWithHint("##filter", "path contains", state.mFilter, sizeof(state.mFilter));

			std::vector<int> shown;
			for (size_t i = 0; i < state.mRows.size(); ++i)
			{
				if (state.mFilter[0] == 0 || state.mRows[i].mPath.find(state.mFilter) != std::string::npos)
					shown.push_back(int(i));
			}
			int open = -1;
			if (ImGui::BeginTable("##files", 2, ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV
				| ImGuiTableFlags_Resizable, ImVec2(0.0f, ImGui::GetContentRegionAvail().y * 0.35f)))
			{
				ImGui::TableSetupScrollFreeze(0, 1);
				ImGui::TableSetupColumn("path", ImGuiTableColumnFlags_WidthStretch);
				ImGui::TableSetupColumn("size");
				ImGui::TableHeadersRow();
				ImGuiListClipper clipper;
				clipper.Begin(int(shown.size()));
				while (clipper.Step())
				{
					for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i)
					{
						const int index = shown[size_t(i)];
						const FileRow& row = state.mRows[size_t(index)];
						ImGui::TableNextRow();
						ImGui::TableNextColumn();
						ImGui::PushID(index);
						if (ImGui::Selectable(row.mPath.c_str(), state.mSelected == index, ImGuiSelectableFlags_SpanAllColumns))
							open = index;
						ImGui::PopID();
						ImGui::TableNextColumn();
						ImGui::Text("%llu", static_cast<unsigned long long>(row.mSize));
					}
				}
				ImGui::EndTable();
			}
			if (open >= 0)
			{
				state.mSelected = open;
				openFile(state, folder, mixer);
			}
			ImGui::Separator();
			if (state.mSelected < 0)
			{
				ImGui::TextDisabled("Select a file");
				return;
			}
			ImGui::TextUnformatted(state.mRows[size_t(state.mSelected)].mPath.c_str());
			if (state.mKind == ViewKind::Sound)
			{
				if (ImGui::Button("Play"))
				{
					mixer.stop(state.mVoice);
					state.mVoice = mixer.play(state.mPcm, 1.0f, false);
				}
				ImGui::SameLine();
				if (ImGui::Button("Stop"))
					mixer.stop(state.mVoice);
			}
			if (state.mKind == ViewKind::Music)
			{
				ImGui::SliderInt("tune", &state.mTune, 0, int(MUSIC_TUNE_ORDERS.size()) - 1);
				ImGui::SameLine();
				if (ImGui::Button("Play"))
				{
					std::string error;
					const std::optional<std::vector<uint8>> data = file::readBinary(folder / MUSIC_FILE);
					if (!music.isLoaded() && !(data && music.load(*data, true, error)))
						state.mLines = { "Can't be loaded: " + error };
					music.setOrder(MUSIC_TUNE_ORDERS[size_t(state.mTune)]);
				}
				ImGui::SameLine();
				if (ImGui::Button("Stop"))
					music.unload();
				ImGui::Text("Tune %d starts at order %d of %d", state.mTune, MUSIC_TUNE_ORDERS[size_t(state.mTune)], music.getOrderCount());
			}
			if (state.mKind == ViewKind::Image)
			{
				ImGui::SliderFloat("zoom", &state.mImageZoom, 0.1f, 8.0f, "%.2f", ImGuiSliderFlags_Logarithmic);
				if (ImGui::BeginChild("##image", ImVec2(0.0f, ImGui::GetContentRegionAvail().y * 0.6f), ImGuiChildFlags_Borders,
					ImGuiWindowFlags_HorizontalScrollbar))
				{
					if (state.mTexture.update(window, state.mImage))
						ImGui::Image(textureRef(state.mTexture), ImVec2(state.mImage.getWidth() * state.mImageZoom,
							state.mImage.getHeight() * state.mImageZoom));
					else
						ImGui::TextDisabled("No dev texture on this backend");
				}
				ImGui::EndChild();
			}
			if (ImGui::BeginChild("##lines", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar))
			{
				ImGuiListClipper clipper;
				clipper.Begin(int(state.mLines.size()));
				while (clipper.Step())
				{
					for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i)
						ImGui::TextUnformatted(state.mLines[size_t(i)].c_str());
				}
			}
			ImGui::EndChild();
		}
	}

	void addDevPanels(dev::DevMode& devMode, platform::Window& window, const std::filesystem::path& gameFolder,
		audio::Mixer& mixer, audio::ModulePlayer& music)
	{
		const auto state = std::make_shared<FilesState>();
		devMode.addPanel("Files", [state, &window, gameFolder, &mixer, &music]()
			{ drawFilesPanel(*state, window, gameFolder, mixer, music); });
	}

}
