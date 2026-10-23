/*
*	The AirStrike games' dev panels (see DevPanels.h).
*/

#include "airstrike/game/DevPanels.h"
#include "airstrike/game/Sound.h"
#include "airstrike/game/World.h"
#include "hanahanu/dev/DevMode.h"
#include "hanahanu/platform/Window.h"
#include "hanatoka/gpu/Renderer.h"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cfloat>
#include <cstring>
#include <format>
#include <memory>
#include <string>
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
	}

	void addDevPanels(dev::DevMode& devMode, platform::Window& window, std::function<World*()> world, const Sound& sound)
	{
		const auto state = std::make_shared<PanelState>();
		devMode.addPanel("Renderer", [state, &window]() { drawRendererPanel(*state, window); });
		devMode.addPanel("World", [state, world, &sound]() { drawWorldPanel(*state, world(), sound); });
		devMode.addPanel("Entities", [state, world]() { drawEntitiesPanel(*state, world()); });
	}

}
