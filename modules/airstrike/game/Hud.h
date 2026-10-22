/*
*	The AirStrike engine's HUD (AirStrike 3D II's 0x40ac80 and what it calls; docs/game/hud.md): each frame, after the
*	world's update, the 2D records the renderer's 2D layer draws over the scene (R_Draw2D 0x4309b0): the level's name
*	typed out at its start, the lives, the health bar, the weapon, missile and power-up panels, the score (in
*	multiplayer a column per player). Positions are the original's 800 × 600 screen.
*
*	  Hud hud;
*	  world.runFrame(seconds);
*	  hud.update(world);
*	  renderer.draw(gpu, world, hud.quads(), width, height);
*
*	Not yet: the cheats' messages (0x406f80).
*/

#pragma once

#include "airstrike/formats/ObjectDefinitions.h"
#include "hanatoka/Hanahanu.h"

#include <array>
#include <string_view>
#include <vector>


namespace hanatoka::airstrike
{

	class World;

	inline constexpr float SCREEN_2D_WIDTH = 800.0f;		// the 2D layer's projection (R_Setup2D 0x430880)
	inline constexpr float SCREEN_2D_HEIGHT = 600.0f;
	inline constexpr size_t MAX_2D_QUADS = 0x1000;			// the record pool (0x2114420)

	// The 2D layer's textures (loaded by 0x4077b0 and the menus' 0x42b1d0). None: a filled quad (the original's
	// texture handle 0: also the sheet for characters from 0x80, which this build never loads)
	enum class HudTexture : uint8 { None, MainBar, Life, Weapons, Missiles, Items, Font, FontAlpha };

	struct HudTextureFile
	{
		const char* mPath;
		bool mMipmaps;			// R_RegisterTexture (0x4384b0); 0x438550 loads one level
	};
	HudTextureFile hudTextureFile(HudTexture texture);

	// A 2D record (0x54 bytes). Shortcut: the second texture (+0x34), the angle (+0x48) and the line and outline kinds
	// (+0x30 = −1, −2) aren't kept: the HUD uses none of them
	struct Quad2D
	{
		float mX = 0.0f, mY = 0.0f;						// the top left corner
		float mWidth = 0.0f, mHeight = 0.0f;			// negative: mirrored (and turned clockwise on the screen)
		std::array<float, 4> mTexRect = {};				// +0x10: u0, v0, u1, v1 (v up: v1 is the quad's top)
		HudTexture mTexture = HudTexture::None;			// +0x30
		bool mTextureSize = false;						// 0x417c60: the texture's size, its rectangle inset by half a texel (set by the draw)
		std::array<float, 4> mColor = { 1.0f, 1.0f, 1.0f, 1.0f };	// +0x38: r, g, b, a
		BlendMode mBlend = BlendMode::None;				// +0x4c
	};

	// The glyphs' advance in pixels (0x49cc50), by character; 0x80 … 0xff for a Cyrillic sheet
	int glyphAdvance(uint8 character);
	int textWidth(std::string_view text);				// '{' and '}' (colour markup) don't count

	class Hud
	{
	public:
		// 0x40ac80: the records of this frame (none at an intermission, after the level's end or the game over).
		// Clamps the helicopter's health to its maximum, as the original's health bar does
		void update(World& world);
		const std::vector<Quad2D>& quads() const		{ return mQuads; }

	private:
		void addTitle(World& world);					// 0x407ab0
		void addPanels(World& world);					// 0x407d20
		void addPlayerPanels(World& world, int player);	// 0x408b00: multiplayer's, player 1 left, player 2 right
		void addLives(World& world, int player, int x, int step);
		void addHealthBar(World& world, int player, float x, float sign);	// sign −1: mirrored from x
		Quad2D* addQuad(HudTexture texture, float x, float y, float width, float height, const std::array<float, 4>& rect,
			BlendMode blend);							// 0x4179f0 (with the current colour); null once the pool is full
		void addPicture(HudTexture texture, int x, int y, BlendMode blend);		// 0x417c60
		void addText(std::string_view text, int x, int y, uint32 color);		// 0x425d50 (0xAABBGGRR, alpha ignored)
		void addTextShadow(std::string_view text, int x, int y, uint32 color);	// 0x426230
		void addDigits(std::string_view text, int x, int y, float scale);		// 0x4263e0
		void setColor(uint32 color, bool keepAlpha);	// 0x417970 (0xAABBGGRR)
		void setColor(float r, float g, float b, float a)	{ mColor = { r, g, b, a }; }

	private:
		std::vector<Quad2D> mQuads;
		std::array<float, 4> mColor = { 1.0f, 1.0f, 1.0f, 1.0f };		// 0x20e4500
		int mTyped = 0;									// 0x2219424: the title's last character typed
	};

}
