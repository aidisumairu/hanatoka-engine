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

	// The 2D layer's textures (loaded by 0x4077b0 and the menus' UI_Init 0x42b1f0). None: a filled quad (the original's
	// texture handle 0: also the sheet for characters from 0x80, which this build never loads)
	enum class HudTexture : uint8 { None, MainBar, Life, Weapons, Missiles, Items, Font, FontAlpha, Cursor1, Cursor2,
		Logo, Glow, Two3, Clouds, Interface, Snow, Grid, HelicNa, GameOver11, GameOver12, GameOver21, GameOver22, GameOver31,
		GameOver32, GameOverTitle, Portraits, GameDone11, GameDone12, GameDone21, GameDone22, GameDone31, GameDone32,
		InterfaceGulf, LogoGulf, LinesGulf,			// (Gulf Thunder's menus')
		MainMenu1, MainMenu2, Corner, YesNo1, YesNo2,	// (AirStrike 3D's menus')
		StartHeader0, StartHeader1, StartHeader2, Back1, Back2, Start1, Start2, Scroller1, Scroller2, IconBorder, Icons1,
		Icons2, Icons3, MissionComplete1, MissionComplete2, Restart1, Restart2, Quit1, Quit2, Continue1, Continue2, GameOver0,
		GameOver3, TopScores0, TopScores1, TopScores2, OptionsHeader0, OptionsHeader1, OptionsHeader2, ControlsHeader0,
		ControlsHeader1, ControlsHeader2, ApplyOk1, ApplyOk2, Slider, SlideButton1, SlideButton2,
		MainBarAirStrike3D, MouseCursor, Loading,	// (AirStrike 3D's HUD: mainbar.tga, mc_cur.tga; menu\loading.tga)
		// The loading comics' pieces (loadingComic): AirStrike 3D II's 18, Gulf Thunder's 8 after them
		LoadingComics, LoadingComicsEnd = LoadingComics + 26,
		DivoGamesLogo,								// (the intros' built-in page: gfx\logo.tga)
		// AirStrike 3D II's intro comic's pieces (introComic), in IntroPageStory1 … 4's order
		IntroComic, IntroComicEnd = IntroComic + 42,
		// (Hanatoka's) the touch controls' art, the game repo's SVGs (AirStrikeTitle::mTouchArt): touchArt()
		TouchArt, TouchArtEnd = TouchArt + 18 };

	// The intro comic's piece i (0 … 41): gfx\ui\comix\intro\Frame#<name>.tga, Story1's eight (1_<row>_<column>), Story2's
	// eight, Story3's sixteen, Story4's ten (0x40f1e0, 0x40f280, 0x40f310, 0x4100b0)
	inline HudTexture introComic(int i)				{ return HudTexture(uint8(HudTexture::IntroComic) + i); }

	// A loading comic's piece: AirStrike 3D II's comic 0 … 2, column 0 … 2, row 0 (the panel) or 1 (the strip under it),
	// gfx\ui\comix\loading<comic + 1>_<column + 1>_<row + 1> (0x40acc0); Gulf Thunder's (comic −1) row 0 … 1, column
	// 0 … 3, loading1_<row>_<column> (0x40ac20)
	HudTexture loadingComic(int comic, int column, int row);

	// The touch controls' art in AirStrikeTitle::mTouchArt's order (hanatoka_embed_touch_art), each normal then pressed
	enum class TouchArt : uint8 { StickBase, StickKnob, Fire, Missile, Item, SwitchWeapon, SwitchMissile, SwitchItem, Pause, Count };
	inline HudTexture touchArt(TouchArt art, bool pressed)	{ return HudTexture(uint8(HudTexture::TouchArt) + uint8(art) * 2 + (pressed ? 1 : 0)); }
	inline bool isTouchArt(HudTexture texture)		{ return texture >= HudTexture::TouchArt && texture < HudTexture::TouchArtEnd; }

	struct HudTextureFile
	{
		const char* mPath;
		bool mMipmaps;			// R_RegisterTexture (0x4384b0); 0x438550 loads one level
	};
	HudTextureFile hudTextureFile(HudTexture texture);

	// (Hanatoka's, for the Aspect Ratio's wider image) where a record goes when the 4:3 layer is centred in a wider image:
	// with the layer (Centre), to the image's left or right edge, or Across: its left end to the left edge, its right end
	// to the right edge
	enum class Anchor : uint8 { Centre, Left, Right, Across };

	// A 2D record (0x54 bytes). Shortcut: the line and outline kinds (+0x30 = −1, −2) aren't kept: nothing drawn uses them
	struct Quad2D
	{
		float mX = 0.0f, mY = 0.0f;						// the top left corner
		float mWidth = 0.0f, mHeight = 0.0f;			// negative: mirrored (and turned clockwise on the screen)
		std::array<float, 4> mTexRect = {};				// +0x10: u0, v0, u1, v1 (v up: v1 is the quad's top)
		std::array<float, 4> mTexRect2 = {};			// +0x20: the second texture's
		HudTexture mTexture = HudTexture::None;			// +0x30
		HudTexture mTexture2 = HudTexture::None;		// +0x34: a second stage (0x417a90)
		bool mTextureSize = false;						// 0x417c60: the texture's size, its rectangle inset by half a texel (set by the draw)
		bool mTexelRect = false;						// 0x417b60: mTexRect is u, v, width, height in texels (made UVs by the draw)
		std::array<float, 4> mColor = { 1.0f, 1.0f, 1.0f, 1.0f };	// +0x38: r, g, b, a
		float mAngle = 0.0f;							// +0x48: degrees, about the quad's centre
		BlendMode mBlend = BlendMode::None;				// +0x4c
		int mStage2 = 0;								// +0x50: the second stage's op (1 blend by its alpha, 2 add, 3 modulate, else select)
		Anchor mAnchor = Anchor::Centre;				// (Hanatoka's)
	};

	// The glyphs' advance in pixels (0x49cc50), by character; 0x80 … 0xff for a Cyrillic sheet
	int glyphAdvance(uint8 character);
	int textWidth(std::string_view text);				// '{' and '}' (colour markup) don't count

	// The 2D layer's record list and its drawing calls (the HUD's and the menus'), with the current colour (0x20e4500)
	class Layer2D
	{
	public:
		const std::vector<Quad2D>& quads() const		{ return mQuads; }
		void clear()									{ mQuads.clear(); }

		Quad2D* addQuad(HudTexture texture, float x, float y, float width, float height, const std::array<float, 4>& rect,
			BlendMode blend);							// 0x4179f0 (with the current colour); null once the pool is full
		void addTexels(HudTexture texture, float x, float y, float width, float height, float u, float v, BlendMode blend);	// 0x417b60
		void addPicture(HudTexture texture, int x, int y, BlendMode blend);		// 0x417c60
		void addText(std::string_view text, int x, int y, uint32 color, uint32 flags = 0);		// 0x425d50 (0xAABBGGRR, alpha ignored)
		void addTextShadow(std::string_view text, int x, int y, uint32 color);	// 0x426230
		void addDigits(std::string_view text, int x, int y, float scale);		// 0x4263e0
		void addFill(float x, float y, float width, float height, uint32 color, BlendMode blend);	// 0x417d50 (0xAABBGGRR)
		// 0x417dc0: a one-pixel outline round x … x + width, y … y + height (the original's line strip; shortcut: drawn
		// as four one-pixel fills, the corners blended twice)
		void addOutline(float x, float y, float width, float height, uint32 color, BlendMode blend);
		void setColor(uint32 color, bool keepAlpha);	// 0x417970 (0xAABBGGRR)
		void setColor(float r, float g, float b, float a)	{ mColor = { r, g, b, a }; }
		void setAnchor(Anchor anchor)					{ mAnchor = anchor; }	// (Hanatoka's) the records added from now
		void anchorToSides(size_t first);				// (Hanatoka's) the records from `first` on to the edge of their half

		// addText's flags (ECX)
		static constexpr uint32 TEXT_CENTRED = 0x4000;	// x is the text's centre
		static constexpr uint32 TEXT_RIGHT = 0x2000;	// x is its right end
		static constexpr uint32 TEXT_MARKUP = 0x10000;	// '{' white, '}' back to the colour

	protected:
		std::vector<Quad2D> mQuads;
		std::array<float, 4> mColor = { 1.0f, 1.0f, 1.0f, 1.0f };		// 0x20e4500
		Anchor mAnchor = Anchor::Centre;
	};

	class Hud : public Layer2D
	{
	public:
		// 0x40ac80: the records of this frame (none at an intermission, after the level's end or the game over).
		// Clamps the helicopter's health to its maximum, as the original's health bar does
		void update(World& world);
		// (Hanatoka's Mirrored Panels, an enhancement: the records of negative width drawn mirrored, not culled)
		void setMirroredPanels(bool on)					{ mMirroredPanels = on; }
		void setSystemCursor(bool on)					{ mSystemCursor = on; }	// (mc_cur.tga not drawn: the system's shown)

	private:
		void addTitle(World& world);					// 0x407ab0
		void addPanels(World& world);					// 0x407d20
		void addPlayerPanels(World& world, int player);	// 0x408b00: multiplayer's, player 1 left, player 2 right
		// AirStrike 3D's (0x401ed0 single player, 0x402a90 co-op: a player's column; its own sheet and places)
		void addAirStrike3DPanels(World& world, int player, bool coop);
		void addLives(World& world, int player, int x, int step, int most = 10);
		void addHealthBar(World& world, int player, float x, float sign);	// sign −1: mirrored from x
		void addMoveCursor(World& world);				// mc_cur.tga at the cursor − (7, 7) while the cursor steers

	private:
		int mTyped = 0;									// 0x2219424: the title's last character typed
		bool mMirroredPanels = false;
		bool mSystemCursor = false;
	};

}
