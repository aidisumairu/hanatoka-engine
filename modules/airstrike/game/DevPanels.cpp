/*
*	The AirStrike games' dev panels (see DevPanels.h).
*/

#include "airstrike/game/DevPanels.h"
#include "airstrike/formats/FileSystem.h"
#include "airstrike/formats/Texture.h"
#include "airstrike/game/Sound.h"
#include "airstrike/game/World.h"
#include "airstrike/script/ScriptDisassembler.h"
#include "airstrike/script/ScriptFile.h"
#include "hanahanu/dev/DevMode.h"
#include "hanahanu/platform/ImageTexture.h"
#include "hanahanu/platform/Platform.h"
#include "hanahanu/platform/Window.h"
#include "hanatoka/audio/Mixer.h"
#include "hanatoka/gpu/Renderer.h"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstring>
#include <format>
#include <memory>
#include <string>
#include <system_error>
#include <utility>
#include <vector>


namespace hanatoka::airstrike
{

	namespace
	{
		constexpr size_t HISTORY = 240;
		constexpr const char* STATE_NAMES[] = { "active", "waiting", "leaving" };

		// What the panels keep between passes
		struct PanelState
		{
			std::array<float, HISTORY> mDraws = {};
			std::array<float, HISTORY> mUploadKb = {};
			size_t mPosition = 0;
			uint64 mLastSteps = 0;
			uint64 mStepsPerFrame = 0;
			char mFilter[64] = {};
			bool mShowState[3] = { true, true, true };
			uint32 mSelected = 0;					// the selected entity's script block; 0: player 1's helicopter
		};

		void drawRendererPanel(PanelState& state, platform::Window& window)
		{
			const gpu::Renderer* const renderer = gpu::getRenderer(window.getBackend());
			ImGui::Text("Backend: %s", platform::gpu::getBackendName(window.getBackendType()));
			if (nullptr == renderer)
			{
				ImGui::TextUnformatted("No 3D renderer on this backend (the logo is shown)");
				return;
			}
			const gpu::RendererStats& stats = renderer->getStats();
			const gpu::RendererStats::Frame& frame = stats.mLastFrame;
			state.mDraws[state.mPosition] = float(frame.mDraws);
			state.mUploadKb[state.mPosition] = float(double(frame.mUploadBytes) / 1024.0);
			state.mPosition = (state.mPosition + 1) % HISTORY;

			ImGui::SeparatorText("Last frame");
			ImGui::Text("Draws %u, vertices %u, indices %u", frame.mDraws, frame.mVertices, frame.mIndices);
			ImGui::Text("Texture uploads %u (%.1f KB)", frame.mTextureUploads, double(frame.mUploadBytes) / 1024.0);
			ImGui::Text("%s made %u", stats.mPipelineKind, frame.mPipelinesMade);
			ImGui::SeparatorText("In all");
			ImGui::Text("Textures alive %u", stats.mTextures);
			ImGui::Text("%s made %u, %u of them mid-frame", stats.mPipelineKind, stats.mPipelines, stats.mMidFramePipelines);

			const float width = ImGui::GetContentRegionAvail().x;
			const float height = ImGui::GetFontSize() * 3.5f;
			const int offset = int(state.mPosition);
			ImGui::PlotLines("##draws", state.mDraws.data(), int(HISTORY), offset, "draws a frame", 0.0f, FLT_MAX, ImVec2(width, height));
			ImGui::PlotHistogram("##uploads", state.mUploadKb.data(), int(HISTORY), offset, "texture uploads, KB a frame", 0.0f, FLT_MAX,
				ImVec2(width, height));
		}

		void drawWorldPanel(PanelState& state, World* world, const Sound& sound)
		{
			if (nullptr == world)
			{
				ImGui::TextUnformatted("No level running");
				return;
			}
			ScriptMachine& machine = world->machine();
			ScriptMemory& memory = machine.memory();
			const uint64 steps = machine.stepsRun();
			state.mStepsPerFrame = steps - std::min(steps, state.mLastSteps);
			state.mLastSteps = steps;

			const LevelDef* const level = world->level();
			if (nullptr != level)
				ImGui::Text("Level %s: %s%s", level->mId.c_str(), level->mName.c_str(), level->mIntermission ? " (intermission)" : "");
			ImGui::Text("Level time %.2f s, clock %.2f s, map position %.1f", world->levelTime(), world->clock(), world->mapPosition());
			ImGui::Text("Flags:%s%s%s", world->levelEnded() ? " level ended" : "", world->gameOver() ? " game over" : "",
				(!world->levelEnded() && !world->gameOver()) ? " playing" : "");
			if (world->nextLevel() >= 0)
				ImGui::Text("Next level %d", world->nextLevel());
			// For checking the level's end and its menus without playing it through (as the scripts' EndLevel)
			if (!world->levelEnded() && !world->gameOver() && ImGui::Button("End the level"))
				world->endLevel();

			ImGui::SeparatorText("Entities");
			int states[3] = {};
			size_t parts = 0;
			for (const Entity* e : world->entities())
			{
				++states[std::clamp(int(e->mState), 0, 2)];
				parts += e->mChildren.size();
			}
			ImGui::Text("%zu in the pool (active %d, waiting %d, leaving %d), %zu attach parts", world->entities().size(), states[0],
				states[1], states[2], parts);
			ImGui::Text("Enemies counted %d", world->levelEnemies());
			ImGui::Text("Script steps last pass %llu (%llu in all)", static_cast<unsigned long long>(state.mStepsPerFrame),
				static_cast<unsigned long long>(steps));
			ImGui::Text("Particle systems %zu, skid marks drawn %zu, lights %zu, beams %zu", world->particleSystems().size(),
				world->skidMarksToDraw().size(), world->lights().size(), world->beams().size());
			ImGui::Text("Sound slots %zu of %zu", sound.slotsInUse(), Sound::SLOTS);

			for (int player = 0; player < (world->multiplayer() ? 2 : 1); ++player)
			{
				ImGui::SeparatorText(player == 0 ? "Player 1" : "Player 2");
				const uint32 record = world->playerRecord(player);
				const Entity* const helicopter = world->playerEntity(player);
				ImGui::Text("Lives %g, health %g of %g, score %g, stars %g, kills %u", memory.getFloat(record + PlayerRecord::LIVES),
					(nullptr != helicopter) ? world->get(*helicopter, Field::HEALTH) : 0.0f, (nullptr != helicopter) ? helicopter->mMaxHealth : 0.0f,
					memory.getFloat(record + PlayerRecord::SCORES), memory.getFloat(record + PlayerRecord::STARS),
					memory.at(record + PlayerRecord::KILLS));
				ImGui::Text("Weapon %g, power-up kind %d, missile kind %d (-1: none), speed factor %g", memory.getFloat(record + PlayerRecord::WEAPON),
					int32(memory.at(record + PlayerRecord::POWER_UP)), int32(memory.at(record + PlayerRecord::MISSILE)),
					memory.getFloat(record + PlayerRecord::SPEED_FACTOR));
				ImGui::Text("Actions 0x%x%s%s", uint32(memory.getFloat(record + PlayerRecord::ACTION)),
					memory.getFloat(record + PlayerRecord::ACTIONS_DISABLED) != 0.0f ? ", disabled" : "",
					memory.getFloat(record + PlayerRecord::FREEZE_HEALTH) != 0.0f ? ", health frozen" : "");
			}

			const std::vector<std::string>& warnings = world->warnings();
			if (ImGui::CollapsingHeader(std::format("Warnings ({})###warnings", warnings.size() + machine.warnings().size()).c_str()))
			{
				for (const std::string& warning : warnings)
					ImGui::TextWrapped("%s", warning.c_str());
				for (const std::string& warning : machine.warnings())
					ImGui::TextWrapped("%s", warning.c_str());
			}
		}

		void drawEntityDetails(World& world, const Entity& e)
		{
			ImGui::Text("%s (type %d), block 0x%x%s", e.mName.c_str(), e.mType, e.mBlock, e.mPooled ? "" : ", an attach part");
			ImGui::Text("State %s, player %d, item %d", STATE_NAMES[std::clamp(int(e.mState), 0, 2)], e.mPlayer, e.mItem);
			// The engine's flags (+0x20), then the scripts' own field (a float)
			const uint32 flags = e.mFlags;
			ImGui::Text("Script flags 0x%x", uint32(scriptTruncate(world.get(e, Field::FLAGS))));
			ImGui::Text("Engine flags 0x%x:%s%s%s%s%s%s%s", flags, (flags & EntityFlags::REMOVED) ? " removed" : "",
				(flags & EntityFlags::THOUGHT) ? " thought" : "", (flags & EntityFlags::ACTIVE) ? " active" : "",
				(flags & EntityFlags::IN_VIEW) ? " in-view" : "", (flags & EntityFlags::INVULNERABLE) ? " invulnerable" : "",
				(flags & EntityFlags::OWN_CLIP) ? " own-clip" : "", (flags & EntityFlags::TARGETED) ? " targeted" : "");

			// The script fields (World.h's Field), floats as the scripts read them
			struct Named { const char* mName; uint32 mField; int mCount; };
			static constexpr Named FIELDS[] = { { "age", Field::AGE, 1 }, { "side", Field::SIDE, 1 }, { "dead", Field::DEAD, 1 },
				{ "position", Field::POSITION, 3 }, { "offset", Field::OFFSET, 3 }, { "old position", Field::OLD_POSITION, 3 },
				{ "angles", Field::ANGLES, 3 }, { "velocity", Field::VELOCITY, 3 }, { "angular velocity", Field::ANGULAR_VELOCITY, 3 },
				{ "speed", Field::SPEED, 1 }, { "turn speed", Field::TURN_SPEED, 1 }, { "bank", Field::BANK, 3 },
				{ "colour", Field::COLOR, 4 }, { "scale", Field::SCALE, 1 }, { "frame", Field::FRAME, 1 }, { "health", Field::HEALTH, 1 },
				{ "damage", Field::DAMAGE, 1 }, { "score", Field::SCORE, 1 }, { "waypoint delay", Field::WAYPOINT_DELAY, 1 },
				{ "type", Field::TYPE, 1 }, { "render flags", Field::RENDER_FLAGS, 1 }, { "sort", Field::SORT, 1 },
				{ "world position", Field::WORLD_POSITION, 3 } };
			if (ImGui::BeginTable("##fields", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingStretchProp))
			{
				for (const Named& field : FIELDS)
				{
					ImGui::TableNextRow();
					ImGui::TableNextColumn();
					ImGui::TextUnformatted(field.mName);
					ImGui::TableNextColumn();
					std::string values;
					for (int i = 0; i < field.mCount; ++i)
						values += std::format("{}{:g}", (i > 0) ? ", " : "", world.get(e, field.mField + uint32(i)));
					ImGui::TextUnformatted(values.c_str());
				}
				ImGui::EndTable();
			}
			ImGui::Text("Max health %g, since hit %.2f s, effect timer %.2f", e.mMaxHealth, e.mSinceHit, e.mEffectTimer);
			ImGui::Text("Radius %g, model %s, shadow %s, emitter %s", e.mRadius, (nullptr != e.mModel) ? "yes" : "none",
				(nullptr != e.mShadow) ? "yes" : "none", (nullptr != e.mEmitter) ? "yes" : "none");
			ImGui::Text("Screen rectangle (%.0f, %.0f) to (%.0f, %.0f)", e.mScreenMin[0], e.mScreenMin[1], e.mScreenMax[0], e.mScreenMax[1]);
			if (nullptr != e.mPath)
				ImGui::Text("Path: distance %.1f, waypoint %g", e.mPathDistance, e.mWaypoint);
			if (nullptr != e.mParent)
				ImGui::Text("Attached to %s (block 0x%x) at tag '%s'%s", e.mParent->mName.c_str(), e.mParent->mBlock, e.mTag.c_str(),
					e.mRelative ? ", oriented by it" : "");
			if (!e.mChildren.empty())
			{
				std::string names;
				for (const auto& child : e.mChildren)
					names += (names.empty() ? "" : ", ") + child->mName;
				ImGui::TextWrapped("Parts: %s", names.c_str());
			}
			if (e.mHasThread && e.mThread.mScript >= 0)
				ImGui::Text("Script %s: instruction %d, stack %d, timer %.3f", world.machine().scriptName(e.mThread.mScript).c_str(),
					e.mThread.mIp, e.mThread.mStackCount, e.mThread.mTimer);
			else
				ImGui::TextUnformatted("No script");
		}

		void drawEntitiesPanel(PanelState& state, World* world)
		{
			if (nullptr == world)
			{
				ImGui::TextUnformatted("No level running");
				return;
			}
			ImGui::SetNextItemWidth(ImGui::GetFontSize() * 10.0f);
			ImGui::InputTextWithHint("##filter", "name contains", state.mFilter, sizeof(state.mFilter));
			for (int i = 0; i < 3; ++i)
			{
				ImGui::SameLine();
				ImGui::Checkbox(STATE_NAMES[i], &state.mShowState[i]);
			}

			// The list (newest first, as the world keeps it), then the selected one
			const float listHeight = ImGui::GetContentRegionAvail().y * 0.45f;
			if (ImGui::BeginTable("##entities", 5, ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV
				| ImGuiTableFlags_Resizable, ImVec2(0.0f, listHeight)))
			{
				ImGui::TableSetupScrollFreeze(0, 1);
				ImGui::TableSetupColumn("name");
				ImGui::TableSetupColumn("state");
				ImGui::TableSetupColumn("position");
				ImGui::TableSetupColumn("health");
				ImGui::TableSetupColumn("side");
				ImGui::TableHeadersRow();
				for (const Entity* e : world->entities())
				{
					const int s = std::clamp(int(e->mState), 0, 2);
					if (!state.mShowState[s] || (state.mFilter[0] != 0 && e->mName.find(state.mFilter) == std::string::npos))
						continue;
					ImGui::TableNextRow();
					ImGui::TableNextColumn();
					ImGui::PushID(int(e->mBlock));
					if (ImGui::Selectable(e->mName.c_str(), state.mSelected == e->mBlock, ImGuiSelectableFlags_SpanAllColumns))
						state.mSelected = e->mBlock;
					ImGui::PopID();
					ImGui::TableNextColumn();
					ImGui::TextUnformatted(STATE_NAMES[s]);
					ImGui::TableNextColumn();
					const Vector3 p = world->getVector(*e, Field::POSITION);
					ImGui::Text("%.0f, %.0f, %.0f", p[0], p[1], p[2]);
					ImGui::TableNextColumn();
					ImGui::Text("%g", world->get(*e, Field::HEALTH));
					ImGui::TableNextColumn();
					ImGui::Text("%g", world->get(*e, Field::SIDE));
				}
				ImGui::EndTable();
			}
			ImGui::Separator();
			if (state.mSelected == 0 && nullptr != world->playerEntity(0))
				state.mSelected = world->playerEntity(0)->mBlock;		// (player 1's helicopter until another is picked)
			if (state.mSelected == 0)
				ImGui::TextDisabled("Select an entity");
			else if (const Entity* const e = world->findEntity(state.mSelected))
				drawEntityDetails(*world, *e);
			else
				ImGui::TextDisabled("The selected entity is gone (block 0x%x)", state.mSelected);
		}
		// The Files panel: one row per loose file or archive entry
		struct FileRow
		{
			std::string mPath;
			uint64 mSize = 0;
			ApkArchive* mArchive = nullptr;			// null: the loose file
			const ApkEntry* mEntry = nullptr;
		};

		enum class ViewKind { Lines, Image, Model, Sound, Music };

		struct FilesState
		{
			std::vector<FileRow> mRows;				// made when the panel first shows
			char mFilter[96] = {};
			int mSelected = -1;
			ViewKind mKind = ViewKind::Lines;
			std::vector<std::string> mLines;		// what was found, then the text, disassembly or hex
			Framebuffer mImage;						// the image, the map's heights or the model's texture
			platform::ImageTexture mTexture;
			Model mModel;
			bool mModelTextured = false;
			float mYaw = 0.6f;
			float mPitch = 0.4f;
			float mZoom = 1.0f;
			float mImageZoom = 1.0f;
			std::shared_ptr<const audio::PcmSound> mPcm;
			audio::Mixer::VoiceId mVoice = 0;
		};

		void listFiles(FilesState& state, FileSystem& files)
		{
			for (const auto& [path, loose] : files.getLooseFiles())
			{
				std::error_code error;
				state.mRows.push_back({ path, std::filesystem::file_size(loose, error) });
			}
			for (const auto& archive : files.getArchives())
			{
				for (const ApkEntry& entry : archive->getEntries())
					state.mRows.push_back({ entry.mPath, entry.mSize, archive.get(), &entry });
			}
		}

		// TGA rows are bottom first; the dev texture is 0x00RRGGBB from the top, alpha shown over a checkerboard
		void toFramebuffer(const TgaImage& image, Framebuffer& out, bool checker)
		{
			out.resize(int(image.mWidth), int(image.mHeight));
			for (uint32 y = 0; y < image.mHeight; ++y)
			{
				const uint8* in = &image.mPixels[size_t(image.mHeight - 1 - y) * image.mWidth * 4];
				uint32* row = out.getRow(int(y));
				for (uint32 x = 0; x < image.mWidth; ++x, in += 4)
				{
					const uint32 back = (((x >> 3) ^ (y >> 3)) & 1) ? 0x99 : 0x66;
					const uint32 a = checker ? in[3] : 255;
					const auto mix = [&](uint32 c) { return (c * a + back * (255 - a)) / 255; };
					row[x] = (mix(in[0]) << 16) | (mix(in[1]) << 8) | mix(in[2]);
				}
			}
		}

		std::string objectName(const ObjectTable& objects, int type)
		{
			return (type >= 1 && type <= int(objects.size())) ? objects.get(type).mName : std::format("#{}", type);
		}

		void openFile(FilesState& state, FileSystem& files, Sound& sound, const ObjectTable& objects, EngineVersion version)
		{
			const FileRow& row = state.mRows[size_t(state.mSelected)];
			sound.mixer().stop(state.mVoice);
			state.mVoice = 0;
			state.mPcm.reset();
			state.mModel = Model {};
			state.mModelTextured = false;
			state.mImageZoom = 1.0f;
			state.mLines.clear();
			state.mKind = ViewKind::Lines;
			const std::optional<std::vector<uint8>> data = (nullptr != row.mArchive) ? row.mArchive->read(*row.mEntry) : files.read(row.mPath);
			if (!data)
			{
				state.mLines.push_back("Can't be read");
				return;
			}
			const std::vector<uint8>& bytes = *data;
			const uint32 magic = (bytes.size() >= 4) ? (uint32(bytes[0]) | (uint32(bytes[1]) << 8) | (uint32(bytes[2]) << 16) | (uint32(bytes[3]) << 24)) : 0;
			const size_t dot = row.mPath.rfind('.');
			const std::string extension = (dot != std::string::npos) ? row.mPath.substr(dot + 1) : "";
			state.mLines.push_back(std::format("{} bytes, {}", bytes.size(), (nullptr != row.mArchive)
				? std::format("{} at 0x{:x}{}", platform::pathToUtf8(row.mArchive->getPath().filename()), row.mEntry->mOffset,
					row.mEntry->mEncrypted ? ", encrypted" : "")
				: std::string("loose")));
			std::string error;
			std::vector<std::string> warnings;

			if (magic == MDL_MAGIC)
			{
				if (!parseModel(row.mPath, bytes, state.mModel, error, &warnings))
					state.mLines.push_back(error);
				else
				{
					const Model& m = state.mModel;
					state.mKind = ViewKind::Model;
					state.mLines.push_back(std::format("Model version {}, {} vertices, {} faces, {} normals, radius {:g}", m.mVersion,
						m.mVertices.size(), m.mFaces.size(), m.mSmoothNormals ? "smooth" : "flat", m.mRadius));
					std::string tags;
					for (const ModelTag& tag : m.mTags)
						tags += (tags.empty() ? "" : ", ") + tag.mName;
					state.mLines.push_back("Tags: " + (tags.empty() ? std::string("none") : tags));
					// As the renderer: the skin of an object with this model (the first one using it), else the model's own name
					std::string skin = m.mTexture;
					for (int i = 1; i <= int(objects.size()); ++i)
					{
						const ObjectDef& def = objects.get(i);
						if (!def.mSkin.empty() && normalizeApkPath(def.mModel) == row.mPath)
						{
							skin = def.mSkin;
							state.mLines.push_back("Skin from the object " + def.mName);
							break;
						}
					}
					TgaImage texture;
					std::string path;
					std::string textureError;
					state.mModelTextured = loadTexture(files, skin, version, texture, path, textureError);
					state.mLines.push_back("Texture " + skin + ": " + (state.mModelTextured ? path : textureError));
					if (state.mModelTextured)
						toFramebuffer(texture, state.mImage, false);
				}
			}
			else if (magic == HMAP_MAGIC)
			{
				LevelMap map;
				if (!parseLevelMap(row.mPath, bytes, objects, map, error, &warnings))
					state.mLines.push_back(error);
				else
				{
					// The heights, the level's start at the bottom
					state.mKind = ViewKind::Image;
					state.mImage.resize(int(map.mWidth), int(map.mLength));
					for (uint32 y = 0; y < map.mLength; ++y)
					{
						for (uint32 x = 0; x < map.mWidth; ++x)
						{
							const uint32 h = map.mHeights[size_t(y) * map.mWidth + x];
							state.mImage.getRow(int(map.mLength - 1 - y))[x] = (h << 16) | (h << 8) | h;
						}
					}
					state.mImageZoom = 3.0f;
					state.mLines.push_back(std::format("Map {} x {} cells (heights shown), {} objects, {} stars", map.mWidth, map.mLength,
						map.mObjects.size(), map.mStarCount));
					for (const MapObject& o : map.mObjects)
						state.mLines.push_back(std::format("  ({}, {}) {}, direction {}{}{}{}", o.mX, o.mY, objectName(objects, o.mType),
							o.mDirection, (o.mItem > 0) ? ", item " + objectName(objects, o.mItem) : "",
							o.mScript.empty() ? "" : ", script " + o.mScript, o.mHasPath ? std::format(", a path of {}", o.mPath.size()) : ""));
				}
			}
			else if (magic == RCSL_MAGIC)
			{
				ScriptFile script;
				if (!parseScript(row.mPath, bytes, script, error, &warnings))
					state.mLines.push_back(error);
				else
				{
					const std::vector<std::string> lines = disassembleScript(script);
					state.mLines.insert(state.mLines.end(), lines.begin(), lines.end());
				}
			}
			else if (extension == "tga")
			{
				TgaImage image;
				if (!parseTga(row.mPath, bytes, image, error, &warnings))
					state.mLines.push_back(error);
				else
				{
					state.mKind = ViewKind::Image;
					toFramebuffer(image, state.mImage, true);
					state.mLines.push_back(std::format("TGA type {}, {} x {}, {} bits, {} alpha bits", image.mType, image.mWidth, image.mHeight,
						image.mBits, image.mAlphaBits));
				}
			}
			else if (extension == "wav")
			{
				audio::PcmSound pcm;
				if (!audio::decodeWav(bytes, pcm, error))
					state.mLines.push_back(error);
				else
				{
					state.mKind = ViewKind::Sound;
					state.mLines.push_back(std::format("WAVE {} Hz, {} channel(s), {:.2f} s", pcm.mRate, pcm.mChannels,
						double(pcm.frames()) / std::max(pcm.mRate, 1)));
					state.mPcm = std::make_shared<const audio::PcmSound>(std::move(pcm));
				}
			}
			else if (extension == "mo3")
				state.mKind = ViewKind::Music;
			else if (std::all_of(bytes.begin(), bytes.end(), [](uint8 c) { return c >= 0x20 || c == '\t' || c == '\r' || c == '\n'; }))
			{
				std::string line;
				for (const uint8 c : bytes)
				{
					if (c == '\n')
						state.mLines.push_back(std::exchange(line, {}));
					else if (c != '\r')
						line += char(c);
				}
				state.mLines.push_back(line);
			}
			else
			{
				// shortcut: a hex dump of the first 64 KB for what isn't read here (the sequels' JPEGs), a viewer when one is needed
				for (size_t offset = 0; offset < std::min<size_t>(bytes.size(), 0x10000); offset += 16)
				{
					std::string hex;
					std::string text;
					for (size_t i = offset; i < std::min(offset + 16, bytes.size()); ++i)
					{
						hex += std::format(" {:02x}", bytes[i]);
						text += (bytes[i] >= 0x20 && bytes[i] < 0x7f) ? char(bytes[i]) : '.';
					}
					state.mLines.push_back(std::format("{:08x} {:<48}  {}", offset, hex, text));
				}
			}
			for (const std::string& warning : warnings)
				state.mLines.push_back("warning: " + warning);
		}

		ImTextureRef textureRef(const platform::ImageTexture& texture)
		{
			return ImTextureRef(static_cast<ImTextureID>(texture.getImGuiTextureId()));
		}

		// shortcut: the faces sorted far to near, no depth buffer (crossing faces can draw wrong); a depth buffer if that gets in the way
		void drawModel(FilesState& state, platform::Window& window)
		{
			const Model& m = state.mModel;
			const bool textured = state.mModelTextured && state.mTexture.update(window, state.mImage);
			ImGui::SliderFloat("zoom", &state.mZoom, 0.25f, 8.0f, "%.2f", ImGuiSliderFlags_Logarithmic);
			ImGui::SameLine();
			ImGui::TextDisabled("(drag to turn)");
			const ImVec2 avail = ImGui::GetContentRegionAvail();
			const ImVec2 size(std::max(avail.x, 120.0f), std::max(avail.y, 120.0f));
			ImGui::InvisibleButton("##model", size);
			if (ImGui::IsItemActive())
			{
				state.mYaw += ImGui::GetIO().MouseDelta.x * 0.01f;
				state.mPitch = std::clamp(state.mPitch + ImGui::GetIO().MouseDelta.y * 0.01f, -1.57f, 1.57f);
			}
			const ImVec2 min = ImGui::GetItemRectMin();
			const ImVec2 max = ImGui::GetItemRectMax();
			const ImVec2 centre((min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f);
			const float scale = 0.45f * std::min(size.x, size.y) * state.mZoom / std::max(m.mRadius, 1e-3f);

			// Turned about z (up), then tilted about x: the screen's x and z, the depth along y (away from the viewer)
			const float cy = std::cos(state.mYaw), sy = std::sin(state.mYaw), cp = std::cos(state.mPitch), sp = std::sin(state.mPitch);
			std::vector<Vector3> view(m.mVertices.size());
			for (size_t i = 0; i < view.size(); ++i)
			{
				const Vector3& v = m.mVertices[i];
				const float x = v[0] * cy - v[1] * sy;
				const float y = v[0] * sy + v[1] * cy;
				view[i] = { x, y * cp - v[2] * sp, y * sp + v[2] * cp };
			}
			std::vector<std::pair<float, size_t>> order;
			for (size_t f = 0; f < m.mFaces.size(); ++f)
			{
				const auto& vi = m.mFaces[f].mVertices;
				if (vi[0] < view.size() && vi[1] < view.size() && vi[2] < view.size())
					order.emplace_back(view[vi[0]][1] + view[vi[1]][1] + view[vi[2]][1], f);
			}
			std::sort(order.begin(), order.end(), [](const auto& a, const auto& b) { return a.first > b.first; });

			ImDrawList* const list = ImGui::GetWindowDrawList();
			list->AddRectFilled(min, max, IM_COL32(40, 40, 48, 255));
			list->PushClipRect(min, max, true);
			if (textured)
				list->PushTexture(textureRef(state.mTexture));
			const ImVec2 white = ImGui::GetFontTexUvWhitePixel();
			for (const auto& [depth, f] : order)
			{
				const ModelFace& face = m.mFaces[f];
				const Vector3& a = view[face.mVertices[0]];
				const Vector3& b = view[face.mVertices[1]];
				const Vector3& c = view[face.mVertices[2]];
				// Lit from the viewer: the face normal's share along the view axis
				const float nx = (b[1] - a[1]) * (c[2] - a[2]) - (b[2] - a[2]) * (c[1] - a[1]);
				const float ny = (b[2] - a[2]) * (c[0] - a[0]) - (b[0] - a[0]) * (c[2] - a[2]);
				const float nz = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
				const float length = std::sqrt(nx * nx + ny * ny + nz * nz);
				const int shade = int(255.0f * (0.35f + 0.65f * ((length > 0.0f) ? std::abs(ny) / length : 1.0f)));
				const ImU32 colour = IM_COL32(shade, shade, shade, 255);
				list->PrimReserve(3, 3);
				for (int k = 0; k < 3; ++k)
				{
					const Vector3& p = view[face.mVertices[k]];
					const uint16 t = face.mTexCoords[k];
					const ImVec2 uv = (textured && t < m.mTexCoords.size()) ? ImVec2(m.mTexCoords[t][0], 1.0f - m.mTexCoords[t][1]) : white;
					list->PrimVtx(ImVec2(centre.x + p[0] * scale, centre.y - p[2] * scale), uv, colour);
				}
			}
			if (textured)
				list->PopTexture();
			list->PopClipRect();
		}

		void drawFilesPanel(FilesState& state, platform::Window& window, Sound& sound, FileSystem& files, const ObjectTable& objects,
			EngineVersion version)
		{
			if (state.mRows.empty())
				listFiles(state, files);
			if (ImGui::CollapsingHeader(std::format("Archives ({})###archives", files.getArchives().size()).c_str()))
			{
				ImGui::TextWrapped("Data folder %s, %zu loose files", platform::pathToUtf8(files.getDataFolder()).c_str(), files.getLooseFiles().size());
				for (const auto& archive : files.getArchives())
					ImGui::Text("%s: %zu entries", platform::pathToUtf8(archive->getPath().filename()).c_str(), archive->getEntries().size());
				for (const std::string& error : files.getErrors())
					ImGui::TextWrapped("%s", error.c_str());
			}
			ImGui::SetNextItemWidth(ImGui::GetFontSize() * 16.0f);
			ImGui::InputTextWithHint("##filter", "path contains", state.mFilter, sizeof(state.mFilter));

			std::vector<int> shown;
			const std::string filter = normalizeApkPath(state.mFilter);
			for (size_t i = 0; i < state.mRows.size(); ++i)
			{
				if (filter.empty() || state.mRows[i].mPath.find(filter) != std::string::npos)
					shown.push_back(int(i));
			}
			int open = -1;
			if (ImGui::BeginTable("##files", 3, ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV
				| ImGuiTableFlags_Resizable, ImVec2(0.0f, ImGui::GetContentRegionAvail().y * 0.35f)))
			{
				ImGui::TableSetupScrollFreeze(0, 1);
				ImGui::TableSetupColumn("path", ImGuiTableColumnFlags_WidthStretch);
				ImGui::TableSetupColumn("in");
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
						ImGui::TextUnformatted((nullptr != row.mArchive) ? platform::pathToUtf8(row.mArchive->getPath().filename()).c_str() : "loose");
						ImGui::TableNextColumn();
						ImGui::Text("%llu", static_cast<unsigned long long>(row.mSize));
					}
				}
				ImGui::EndTable();
			}
			if (open >= 0)
			{
				state.mSelected = open;
				openFile(state, files, sound, objects, version);
			}
			ImGui::Separator();
			if (state.mSelected < 0)
			{
				ImGui::TextDisabled("Select a file");
				return;
			}
			const std::string& path = state.mRows[size_t(state.mSelected)].mPath;
			ImGui::TextUnformatted(path.c_str());
			if (state.mKind == ViewKind::Sound || state.mKind == ViewKind::Music)
			{
				// The music through the game's player: the level's music stops (the next level starts its own)
				if (ImGui::Button("Play"))
				{
					sound.mixer().stop(state.mVoice);
					if (state.mKind == ViewKind::Sound)
						state.mVoice = sound.mixer().play(state.mPcm, 1.0f, false);
					else
						sound.playMusic(path);
				}
				ImGui::SameLine();
				if (ImGui::Button("Stop"))
				{
					if (state.mKind == ViewKind::Sound)
						sound.mixer().stop(state.mVoice);
					else
						sound.stopMusic();
				}
			}
			if (state.mKind == ViewKind::Model)
			{
				for (const std::string& line : state.mLines)
					ImGui::TextWrapped("%s", line.c_str());
				drawModel(state, window);
				return;
			}
			if (state.mKind == ViewKind::Image)
			{
				ImGui::SliderFloat("zoom", &state.mImageZoom, 0.25f, 8.0f, "%.2f", ImGuiSliderFlags_Logarithmic);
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

	void addDevPanels(dev::DevMode& devMode, platform::Window& window, std::function<World*()> world, Sound& sound, FileSystem& files,
		const ObjectTable& objects, EngineVersion version)
	{
		const auto state = std::make_shared<PanelState>();
		devMode.addPanel("Renderer", [state, &window]() { drawRendererPanel(*state, window); });
		devMode.addPanel("World", [state, world, &sound]() { drawWorldPanel(*state, world(), sound); });
		devMode.addPanel("Entities", [state, world]() { drawEntitiesPanel(*state, world()); });
		const auto filesState = std::make_shared<FilesState>();
		devMode.addPanel("Files", [filesState, &window, &sound, &files, &objects, version]()
			{ drawFilesPanel(*filesState, window, sound, files, objects, version); });
	}

}
