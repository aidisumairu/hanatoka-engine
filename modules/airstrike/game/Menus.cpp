#include "airstrike/game/Menus.h"

#include "airstrike/game/Sound.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>


namespace hanatoka::airstrike
{

	namespace
	{
		constexpr uint32 FOCUSED = 0x1, DISABLED = 0x2, HIDDEN = 0x4, RIGHT = 0x2000, CENTRED = 0x4000, WHITE_LABEL = 0x10000, NO_HOVER_SOUND = 0x20000;
		constexpr size_t MENU_STACK = 16;

		// The original's compare (1.0 < f != (f == 1.0)): true once the fade reaches 1
		bool fadedIn(float fade)							{ return fade >= 1.0f; }

		// UI_Init's sounds (0x42b1f0): menu1 for an activation (0x2111a24), menu2 when the mouse focuses an item (0x2111d2c)
		constexpr const char* CLICK_SOUND = "sounds\\menu1.wav";
		constexpr const char* FOCUS_SOUND = "sounds\\menu2.wav";
	}

	Menus::Menus(Sound& sound) : mSound(sound)
	{
		// UI_BuildMenus (0x42b950): the main menu's six text buttons, white, at least 200 wide, centred at x 400, 45 apart
		struct Button { int mId; const char* mLabel; int mY; };
		static constexpr Button BUTTONS[] = { { 1, " Start Game ", 230 }, { 2, " Top Scores ", 275 }, { 3, " Options ", 320 },
			{ 4, " Information ", 365 }, { 7, " Credits ", 410 }, { 5, " Quit ", 455 } };
		mMain.mKind = Kind::Main;
		for (const Button& button : BUTTONS)
		{
			Item& item = mMain.mItems.emplace_back();
			item.mId = button.mId;
			item.mFlags = CENTRED;
			item.mLabel = button.mLabel;
			item.mX = 400;
			item.mY = button.mY;
			item.mMinWidth = 200;
			setUpButton(item);
		}

		// 0x428090: the quit confirmation's two labels, centred, YES (1) at x 300 and NO (2) at x 500, y 330
		mQuitConfirm.mKind = Kind::QuitConfirm;
		struct Label { int mId; const char* mLabel; int mX; };
		static constexpr Label LABELS[] = { { 1, " YES ", 300 }, { 2, " NO ", 500 } };
		for (const Label& label : LABELS)
		{
			Item& item = mQuitConfirm.mItems.emplace_back();
			item.mType = 0;
			item.mId = label.mId;
			item.mFlags = CENTRED;
			item.mLabel = label.mLabel;
			item.mX = label.mX;
			item.mY = 330;
			setUpLabel(item);
		}
	}

	void Menus::setUpButton(Item& item)
	{
		// 0x423e40: the label's width (at least the minimum), the caps 23 each side, 30 high; never a focus sound; then
		// placed by 0x42ad40 (centred: x ± half the width)
		const int label = textWidth(item.mLabel);
		item.mFlags |= NO_HOVER_SOUND;
		item.mWidth = float(label);
		item.mSlide = 0.0f;
		int width = label + 46;
		if (float(item.mMinWidth) > float(label))
		{
			width = item.mMinWidth + 46;
			item.mWidth = float(item.mMinWidth);
		}
		place(item, width, 30);
	}

	void Menus::setUpLabel(Item& item)
	{
		// UI_AddItem (0x42adb0), type 0: 10 a character (the label's length, not its glyphs), 16 high
		place(item, int(item.mLabel.size()) * 10, 16);
	}

	void Menus::place(Item& item, int width, int height)
	{
		// 0x42ad40: centred (0x4000) x ± half the width, right-aligned (0x2000) ending at x, else from x
		item.mTop = item.mY;
		item.mBottom = item.mY + height;
		if (item.mFlags & CENTRED)
		{
			item.mLeft = item.mX - width / 2;
			item.mRight = item.mX + width / 2;
		}
		else if (item.mFlags & RIGHT)
		{
			item.mLeft = item.mX - width;
			item.mRight = item.mX;
		}
		else
		{
			item.mLeft = item.mX;
			item.mRight = item.mX + width;
		}
	}

	void Menus::openMain()
	{
		closeAll();
		push(mMain);
	}

	void Menus::closeAll()
	{
		while (!mStack.empty())
			pop();
	}

	void Menus::push(Menu& menu)
	{
		if (mStack.size() >= MENU_STACK)
			return;				// "UI_PushMenu: Menu stack overflowm"
		mClock = 0.0f;
		if (!mStack.empty())
			mStack.back()->mFade = 0.0f;
		mStack.push_back(&menu);
		if (menu.mFocused >= 0)
		{
			menu.mItems[size_t(menu.mFocused)].mFlags &= ~FOCUSED;
			menu.mFade = 0.0f;
			menu.mFocused = -1;
			menu.mHovered = -1;
			updateFocus();
		}
	}

	void Menus::pop()
	{
		if (mStack.empty())
			return;				// "UI_PopMenu: Menu stack underflow."
		mClock = 0.0f;
		mStack.back()->mFade = 0.0f;
		mStack.pop_back();
		if (mStack.empty())
			return;
		Menu& below = *mStack.back();
		if (below.mFocused >= 0)
		{
			below.mItems[size_t(below.mFocused)].mFlags &= ~FOCUSED;
			below.mFocused = -1;
			updateFocus();
		}
	}

	int Menus::itemAtMouse(const Menu& menu) const
	{
		for (size_t i = 0; i < menu.mItems.size(); ++i)
		{
			const Item& item = menu.mItems[i];
			if (!(item.mFlags & DISABLED) && item.mLeft <= mMouseX && mMouseX <= item.mRight && item.mTop <= mMouseY && mMouseY <= item.mBottom)
				return int(i);
		}
		return -1;
	}

	void Menus::mouseMoved(int x, int y)
	{
		mMouseX = x;
		mMouseY = y;
		updateFocus();
	}

	void Menus::updateFocus()
	{
		if (mStack.empty())
			return;
		Menu& menu = *mStack.back();
		const int under = itemAtMouse(menu);
		if (under < 0)
		{
			menu.mHovered = -1;			// (the focus stays)
			return;
		}
		if (under != menu.mHovered)
		{
			menu.mHovered = under;
			menu.mHoverTime = 0.0f;
		}
		if (under != menu.mFocused && !(menu.mItems[size_t(under)].mFlags & NO_HOVER_SOUND))
			mSound.play(mSound.registerSound(FOCUS_SOUND, true));
		if (menu.mFocused >= 0)
			menu.mItems[size_t(menu.mFocused)].mFlags &= ~FOCUSED;		// (event 3 to its handler: the main menu's ignores it)
		menu.mFocused = under;
		menu.mItems[size_t(under)].mFlags |= FOCUSED;					// (event 2: ignored)
	}

	Menus::Action Menus::keyDown(int key)
	{
		if (mStack.empty())
			return Action::None;
		Menu& menu = *mStack.back();
		// The main menu's key handler (0x42b890) ignores Escape and the right button; the others go to the default
		if (menu.mKind == Kind::Main && (key == KEY_ESCAPE || key == MOUSE_RIGHT))
			return Action::None;
		return defaultKey(menu, key);
	}

	Menus::Action Menus::defaultKey(Menu& menu, int key)
	{
		// 0x42af60 (for the text button: no key of its own)
		if (key == KEY_ESCAPE || key == MOUSE_RIGHT)
		{
			pop();
			return Action::None;
		}
		const bool step = key == KEY_TAB || key == KEY_UP || key == KEY_DOWN;
		const int count = int(menu.mItems.size());
		if (menu.mFocused < 0)
		{
			// 0x42ae90: the first enabled item focused
			if (step)
			{
				for (int i = 0; i < count; ++i)
				{
					if (!(menu.mItems[size_t(i)].mFlags & DISABLED))
					{
						menu.mFocused = i;
						menu.mItems[size_t(i)].mFlags |= FOCUSED;
						break;
					}
				}
			}
			return Action::None;
		}
		Item& focused = menu.mItems[size_t(menu.mFocused)];
		if (step)
		{
			// Up back, the others on, round the ends, past disabled items
			focused.mFlags &= ~FOCUSED;
			do
			{
				menu.mFocused += (key == KEY_UP) ? -1 : 1;
				if (menu.mFocused < 0)
					menu.mFocused += count;
				if (menu.mFocused >= count)
					menu.mFocused -= count;
			} while (menu.mItems[size_t(menu.mFocused)].mFlags & DISABLED);
			menu.mItems[size_t(menu.mFocused)].mFlags |= FOCUSED;
			return Action::None;
		}
		// Return, or the left button with the mouse over any item: the focused item activated, with the click
		if (key == KEY_RETURN || (key == MOUSE_LEFT && itemAtMouse(menu) >= 0))
		{
			mSound.play(mSound.registerSound(CLICK_SOUND, true));
			return activate(menu, focused);
		}
		return Action::None;
	}

	Menus::Action Menus::activate(Menu& menu, Item& item)
	{
		if (menu.mKind == Kind::QuitConfirm)
		{
			// 0x427fb0: YES quits (the original first ends a running level, 0x40e660 and 0x421ce0, writes game.bin,
			// 0x406c70, then posts WM_CLOSE: here the game is asked), NO pops the confirmation
			if (item.mId == 1)
				return Action::Quit;
			if (item.mId == 2)
				pop();
			return Action::None;
		}
		// M_MainMenuEvent (0x42b7c0): each opens its menu (0x42d8b0, 0x42e0d0, 0x42cd30, 0x42a880, 0x423d90, 0x428090's
		// confirmation); the ones not built yet ask the game instead
		switch (item.mId)
		{
		case 1:		return Action::StartGame;
		case 2:		return Action::TopScores;
		case 3:		return Action::Options;
		case 4:		return Action::Information;
		case 5:		push(mQuitConfirm);		return Action::None;
		case 7:		return Action::Credits;
		default:	return Action::None;
		}
	}

	void Menus::frame(float seconds, Layer2D& layer)
	{
		// UI_Frame (0x42b3c0)
		if (mStack.empty())
			return;
		Menu& menu = *mStack.back();
		mClock += seconds;
		// The fade: up at 4 a second, and again unless closing (8 a second, the original's double step, kept), down at 4
		// when closing
		if (menu.mFade < 1.0f)
			menu.mFade = std::min(menu.mFade + seconds * 4.0f, 1.0f);
		if (menu.mClosing)
		{
			if (menu.mFade > 0.0f)
				menu.mFade = std::max(menu.mFade - seconds * 4.0f, 0.0f);
		}
		else if (menu.mFade < 1.0f)
			menu.mFade = std::min(menu.mFade + seconds * 4.0f, 1.0f);
		// The hover timer: on while the mouse rests; once past a second it holds until it rests again
		if (mMouseX == menu.mHoverX && mMouseY == menu.mHoverY)
			menu.mHoverTime += seconds;
		else if (menu.mHoverTime < 1.0f)
		{
			menu.mHoverTime = 0.0f;
			menu.mHoverX = mMouseX;
			menu.mHoverY = mMouseY;
		}

		// The menu's frame. The main menu's (0x42b8c0): its backdrop, then the items as UI_DrawMenu (0x426570) draws
		// them. The quit confirmation's (0x428000): white, its question once faded in (green, centred at (400, 250)), the
		// items, the "Confirm Exit" panel at (210, 230) 380 × 160, then the main menu's backdrop over it all
		if (menu.mKind == Kind::Main)
			drawMainBackdrop(seconds, layer);
		else
		{
			layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
			if (fadedIn(menu.mFade))
				layer.addText("Are you sure you want to quit?", 400, 250, 0xff00b000u, Layer2D::TEXT_CENTRED);
		}
		for (Item& item : menu.mItems)
		{
			if ((item.mFlags & HIDDEN) && item.mType != 9)
				continue;
			if (item.mType == 9)
				drawButton(item, seconds, layer);
			else if (item.mType == 0)
				drawLabel(menu, item, layer);
		}
		if (menu.mKind == Kind::QuitConfirm)
		{
			drawPanel(210, 230, 380, 160, menu.mFade, "Confirm Exit", layer);
			drawMainBackdrop(seconds, layer);
		}

		// The drawn cursor (the system cursor setting 0x49f904 off): white, menu\cursor_1 blended then cursor_2 added
		layer.setColor(0xffffffu, false);
		layer.addPicture(HudTexture::Cursor1, mMouseX - 4, mMouseY - 2, BlendMode::Alpha);
		layer.addPicture(HudTexture::Cursor2, mMouseX - 4, mMouseY - 2, BlendMode::Add);
	}

	void Menus::drawButton(Item& item, float seconds, Layer2D& layer)
	{
		// 0x423f00: rises from the screen's bottom at 4 a second while shown (sinks while hidden)
		if (!(item.mFlags & HIDDEN))
		{
			if (item.mSlide < 1.0f)
				item.mSlide = std::min(item.mSlide + seconds * 4.0f, 1.0f);
		}
		else if (item.mSlide > 0.0f)
			item.mSlide = std::max(item.mSlide - seconds * 4.0f, 0.0f);
		const float y = 600.0f - float(600 - item.mY) * item.mSlide;

		// The frame from gfx\ui\interface.tga: a cap, middles at most 40 wide across the width, a cap
		layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
		float x = float(item.mLeft);
		layer.addTexels(HudTexture::Interface, x, y, 23.0f, 30.0f, 18.0f, 79.0f, BlendMode::Alpha);
		x += 23.0f;
		for (float left = item.mWidth; left > 0.0f; )
		{
			const float piece = (left > 40.0f) ? 40.0f : left;
			layer.addTexels(HudTexture::Interface, x, y, piece, 30.0f, 41.0f, 79.0f, BlendMode::Alpha);
			x += piece;
			left -= piece;
		}
		layer.addTexels(HudTexture::Interface, x, y, 23.0f, 30.0f, 80.0f, 79.0f, BlendMode::Alpha);

		// The label centred, 7 down: grey when disabled, orange when focused, else green (white with 0x10000)
		const uint32 color = (item.mFlags & DISABLED) ? 0x404040u : (item.mFlags & FOCUSED) ? 0xff00a0ffu
			: (item.mFlags & WHITE_LABEL) ? 0xffffffffu : 0xff00b000u;
		layer.addText(item.mLabel, int(float(item.mLeft + item.mRight) * 0.5f), int(y + 7.0f), color, Layer2D::TEXT_CENTRED);

		// Four 26 × 15 pieces at the ends, below and above
		layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
		const float right = float(item.mLeft) + item.mWidth - 6.0f;
		layer.addTexels(HudTexture::Interface, float(item.mLeft + 25), y + 21.0f, 26.0f, 15.0f, 0.0f, 230.0f, BlendMode::Alpha);
		layer.addTexels(HudTexture::Interface, right, y + 21.0f, 26.0f, 15.0f, 0.0f, 230.0f, BlendMode::Alpha);
		layer.addTexels(HudTexture::Interface, float(item.mLeft + 25), y - 5.0f, 26.0f, 15.0f, 0.0f, 215.0f, BlendMode::Alpha);
		layer.addTexels(HudTexture::Interface, right, y - 5.0f, 26.0f, 15.0f, 0.0f, 215.0f, BlendMode::Alpha);
	}

	void Menus::drawLabel(const Menu& menu, const Item& item, Layer2D& layer)
	{
		// 0x423e00, once the menu has faded in: the label at its x, y with the item's flags (centred, right, markup), grey
		// when disabled, orange when focused, else green
		if (!fadedIn(menu.mFade))
			return;
		const uint32 color = (item.mFlags & DISABLED) ? 0x404040u : (item.mFlags & FOCUSED) ? 0xff00a0ffu : 0xff00b000u;
		layer.addText(item.mLabel, item.mX, item.mY, color, item.mFlags);
	}

	void Menus::drawPanel(int x, int y, int width, int height, float fade, const char* title, Layer2D& layer)
	{
		// 0x426ae0. Two random offsets into the snow (rand() / 32767, taken first); the fade clamped to 0 … 1; the
		// frame's top rises from 0 and its bottom from the screen's bottom (600) as the fade does
		constexpr float TEXEL = 1.0f / 256.0f;		// the UVs of interface.tga and snow.tga, as the original's (÷ 256)
		const float r1 = float(std::rand()) * float(1.0 / 32767.0);
		const float r2 = float(std::rand()) * float(1.0 / 32767.0);
		const float f = std::clamp(fade, 0.0f, 1.0f);
		const float bottom = float(y + height);
		const float centre = (bottom + float(y)) * 0.5f;
		const int top = int(float(y) * f);
		const int frameHeight = int(bottom + (1.0f - f) * (600.0f - bottom) - float(top));
		const auto piece = [&layer](float px, float py, float pw, float ph, float u0, float v0, float u1, float v1)
		{
			layer.addQuad(HudTexture::Interface, px, py, pw, ph, { u0 * TEXEL, v0 * TEXEL, u1 * TEXEL, v1 * TEXEL },
				BlendMode::Alpha);
		};

		// The snow multiplied in, f × the frame's height about the centre, a repeat per 256 pixels
		layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
		const float snow = f * float(frameHeight);
		layer.addQuad(HudTexture::Snow, float(x), centre - snow * 0.5f, float(width), snow,
			{ r1, r2, r1 + float(width) * TEXEL, r2 + snow * TEXEL }, BlendMode::Filter);

		// The frame's top: a corner (wider under a title's tab), middles at most 111 wide, a corner
		const float left = float(x - 4);
		const float upper = float(top - 15);
		piece(left, upper, title ? 67.0f : 20.0f, 28.0f, 9.0f, 219.0f, title ? 76.0f : 29.0f, 247.0f);
		float px = left + (title ? 67.0f : 20.0f);
		for (float rest = float(width - 120) + (title ? 0.0f : 88.0f); rest > 0.0f; )
		{
			const float pw = std::min(rest, 111.0f);
			piece(px, upper, pw, 28.0f, 76.0f, 219.0f, 76.0f + pw, 247.0f);
			px += pw;
			rest -= pw;
		}
		piece(px, upper, title ? 61.0f : 20.0f, 28.0f, title ? 187.0f : 228.0f, 219.0f, 248.0f, 247.0f);

		// Its bottom: corners 67 and 61 wide, middles at most 111 wide between
		const float lower = float(top - 13 + frameHeight);
		piece(left, lower, 67.0f, 31.0f, 9.0f, 183.0f, 76.0f, 214.0f);
		piece(float(x - 57 + width), lower, 61.0f, 31.0f, 187.0f, 183.0f, 248.0f, 214.0f);
		const float middles = float(width - 120);
		for (float rest = middles; rest > 0.0f; )
		{
			const float pw = std::min(rest, 111.0f);
			piece(middles - rest + float(x + 63), lower, pw, 31.0f, 76.0f, 183.0f, 76.0f + pw, 214.0f);
			rest -= pw;
		}

		// The cables, 9 wide, in pieces at most 90 long (their texels end at v 174): up from the frame to the screen's
		// top with a title only (the left one from the tab's top), and down from it to the bottom
		const auto cable = [&piece](float cx, float cy, float length)
		{
			piece(cx, cy, 9.0f, length, 0.0f, 174.0f - length, 9.0f, 174.0f);
		};
		const float leftCable = float(x + 46), rightCable = float(x + width - 50);
		if (title)
		{
			for (float rest = float(top); rest > 0.0f; rest -= std::min(rest, 90.0f))
			{
				cable(leftCable, float(top - 40) - rest, std::min(rest, 90.0f));
				cable(rightCable, upper - rest, std::min(rest, 90.0f));
			}
		}
		for (float rest = float(582 - top - frameHeight); rest > 0.0f; rest -= std::min(rest, 90.0f))
		{
			cable(leftCable, 600.0f - rest, std::min(rest, 90.0f));
			cable(rightCable, 600.0f - rest, std::min(rest, 90.0f));
		}

		// The title's tab: a start 65 wide, middles at most 64 wide across the title, an end 15 wide; the title centred
		// on it in orange; then the colour back to white
		if (!title)
			return;
		const float tab = float(top - 47);
		piece(left, tab, 65.0f, 39.0f, 105.0f, 37.0f, 170.0f, 76.0f);
		const int titleWidth = textWidth(title);
		px = float(x + 61);
		for (float rest = float(titleWidth); rest > 0.0f; )
		{
			const float pw = std::min(rest, 64.0f);
			piece(px, tab, pw, 39.0f, 170.0f, 37.0f, 170.0f + pw, 76.0f);
			px += pw;
			rest -= pw;
		}
		piece(px, tab, 15.0f, 39.0f, 234.0f, 37.0f, 249.0f, 76.0f);
		const int titleX = int((float(titleWidth) + 65.0f) * 0.5f + float(x + 1));
		layer.addText(title, titleX, top - 35, 0xff00a0ffu, Layer2D::TEXT_CENTRED);
		layer.setColor(0xffffffu, false);
	}

	void Menus::drawMainBackdrop(float seconds, Layer2D& layer)
	{
		// 0x42b610, its clock at half speed: the glow added at (124, 0); two3 pulsing (s = 15 + 15 sin(c + 0.2), 2s + 128
		// square, centred on (580 + 64, 64)) and swinging (sin 2c × 15 + 20 degrees); the logo with the clouds added and
		// drifting (0.1 a second of the clock, twice across)
		layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
		layer.addPicture(HudTexture::Glow, 124, 0, BlendMode::Add);
		layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
		const float c = mBackdropClock;
		const float s = float(15.0 + double(std::sin(double(c + 0.2f))) * 15.0);
		const float size = float(double(s) * 2.0 + 128.0);
		const float angle = float(double(std::sin(double(c * 2.0f))) * 15.0 + 20.0);
		if (Quad2D* quad = layer.addQuad(HudTexture::Two3, float(580.0 - double(s)), float(0.0 - double(s)), size, size,
			{ 0.0f, 0.0f, 1.0f, 1.0f }, BlendMode::Alpha))
			quad->mAngle = angle;
		mBackdropClock += float(double(seconds) * 0.5);
		const float drift = float(double(mBackdropClock) * 0.1);
		if (Quad2D* quad = layer.addQuad(HudTexture::Logo, 124.0f, 0.0f, 512.0f, 128.0f, { 0.0f, 0.0f, 1.0f, 1.0f }, BlendMode::Alpha))
		{
			quad->mTexture2 = HudTexture::Clouds;
			quad->mTexRect2 = { float(double(drift) + 0.0), 0.0f, float(double(drift) + 2.0), 1.0f };
			quad->mStage2 = 2;
		}
	}

}
