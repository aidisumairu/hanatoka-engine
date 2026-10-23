#include "airstrike/game/Menus.h"

#include "airstrike/game/Sound.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>


namespace hanatoka::airstrike
{

	namespace
	{
		constexpr uint32 FOCUSED = 0x1, DISABLED = 0x2, HIDDEN = 0x4, RIGHT = 0x2000, CENTRED = 0x4000, WHITE_LABEL = 0x10000,
			NO_HOVER_SOUND = 0x20000;
		constexpr size_t MENU_STACK = 16;

		// The original's compare (1.0 < f != (f == 1.0)): true once the fade reaches 1
		bool fadedIn(float fade)							{ return fade >= 1.0f; }

		// UI_Init's sounds (0x42b1f0): menu1 for an activation (0x2111a24), menu2 when the mouse focuses an item (0x2111d2c)
		constexpr const char* CLICK_SOUND = "sounds\\menu1.wav";
		constexpr const char* FOCUS_SOUND = "sounds\\menu2.wav";

		// The labels' colours (0xAABBGGRR): grey disabled, orange focused, green
		constexpr uint32 GREY = 0x404040u, ORANGE = 0xff00a0ffu, GREEN = 0xff00b000u;

		uint32 labelColor(uint32 flags)
		{
			return (flags & DISABLED) ? GREY : (flags & FOCUSED) ? ORANGE : GREEN;
		}

		// The executable's tables for the start menus (0x49e6d8, 0x49e6f0, 0x49e678)
		constexpr const char* DIFFICULTIES[] = { "Very Easy", "Easy", "Normal", "Hard", "Nightmare" };
		constexpr const char* GAME_MODES[] = { "Single Player", "Cooperative" };
		constexpr const char* PLAYERS[] = { "Player 1", "Player 2" };

		// The top scores' ranks by the level reached (0x49cba4)
		constexpr const char* RANKS[] = { "Cheater", "Rookie", "Junior Pilot", "Pilot", "Master Pilot", "Berserker", "Elite" };

		// The credits' frame (0x423ca0): the blank lines are a space
		constexpr const char* CREDITS[] = { "PROJECT LEADER", "{Dmitry Zakharov}", " ", "PROGRAMMING", "{Anton Petrov}", " ",
			"3D MODELING & LEVEL DESIGN", "{Evgeny Yakhin}", "{Anton Vakhlachev}", " ", "2D ART & TEXTURING", "{Ilya Borisov}",
			" ", "ADDITIONAL ART", "{Evgeny Khlunev}", " ", "MUSIC", "{Alexander Khomutovskiy}", " ", "SOUND EFFECTS",
			"{Konstantin Elgazin}" };
	}

	Menus::Menus(Sound& sound) : mSound(sound)
	{
		// UI_BuildMenus (0x42b950): the main menu's text buttons, white, at least 200 wide, centred at x 400, 45 apart.
		// " Information " (id 4, y 365: the game's manual, 8 pages of the executable's text) is left out (user decision
		// 2026-10-24); Credits and Quit move up a row into its place (the original's 410 and 455)
		struct Button { int mId; const char* mLabel; int mY; };
		static constexpr Button BUTTONS[] = { { 1, " Start Game ", 230 }, { 2, " Top Scores ", 275 }, { 3, " Options ", 320 },
			{ 7, " Credits ", 365 }, { 5, " Quit ", 410 } };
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
		mStartGame.mKind = Kind::StartGame;
		mChooseHelicopter.mKind = Kind::ChooseHelicopter;
		mCredits.mKind = Kind::Credits;
		mTopScores.mKind = Kind::TopScores;
	}

	void Menus::setContent(const Progress* progress, std::vector<std::string> levelNames, std::vector<Helicopter> helicopters)
	{
		mProgress = progress;
		mLevelNames = std::move(levelNames);
		mHelicopters = std::move(helicopters);
	}

	void Menus::setUpButton(Item& item)
	{
		// 0x423e40: the label's width (at least the minimum), the caps 23 each side, 30 high; never a focus sound; then
		// placed by 0x42ad40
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

	void Menus::setUpImage(Item& item)
	{
		// UI_AddItem, type 2: its own size
		place(item, item.mImageWidth, item.mImageHeight);
	}

	void Menus::setUpList(Item& item)
	{
		// 0x424800: never a focus sound; the rows that fit 20 high in the box less 4; the selection and the first row
		// shown at 0; the mouse finds the whole box
		item.mFlags |= NO_HOVER_SOUND;
		item.mRows = (item.mBoxHeight - 4) / 20;
		item.mValue = 0;
		item.mFirst = 0;
		item.mTop = item.mY;
		item.mBottom = item.mY + item.mBoxHeight;
		item.mLeft = item.mX;
		item.mRight = item.mX + item.mBoxWidth;
	}

	void Menus::setUpCycler(Item& item)
	{
		// 0x425020: never a focus sound; the value at 0; the box from 16 before the label to 16 past the widest value,
		// 16 high
		item.mFlags |= NO_HOVER_SOUND;
		item.mValue = 0;
		int widest = 0;
		for (const std::string& value : item.mValues)
			widest = std::max(widest, textWidth(value));
		item.mLeft = item.mX - textWidth(item.mLabel) - 16;
		item.mTop = item.mY;
		item.mRight = item.mX + 16 + widest;
		item.mBottom = item.mY + 16;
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

	void Menus::buildStartGame()
	{
		// 0x42d8b0: the levels found in the level list (0x40d410 on each id; the others left out), enabled when open; the
		// last game's level selected when it's 1 … 17; Difficulty at Normal, Game mode from the last choice; Back, Next
		Menu& menu = mStartGame;
		menu.mItems.clear();
		Item list;
		list.mType = 5;
		list.mX = 190;
		list.mY = 200;
		list.mBoxWidth = 420;
		list.mBoxHeight = 144;
		if (nullptr != mProgress)
		{
			for (size_t i = 0; i < mProgress->mLevels.size(); ++i)
			{
				if (i < mLevelNames.size() && !mLevelNames[i].empty())
				{
					list.mValues.push_back(mLevelNames[i]);
					list.mEnabled.push_back(mProgress->mLevels[i].mOpen);
				}
			}
		}
		setUpList(list);
		if (nullptr != mProgress && mProgress->mLastLevel >= 1 && mProgress->mLastLevel <= 17)
			list.mValue = mProgress->mLastLevel;
		menu.mItems.push_back(list);

		struct Cycler { int mId; const char* mLabel; int mY; const char* const* mValues; size_t mCount; };
		const Cycler cyclers[] = { { 3, "Difficulty:", 375, DIFFICULTIES, std::size(DIFFICULTIES) },
			{ 4, "Game mode:", 405, GAME_MODES, std::size(GAME_MODES) } };
		for (const Cycler& cycler : cyclers)
		{
			Item& item = menu.mItems.emplace_back();
			item.mType = 6;
			item.mId = cycler.mId;
			item.mFlags = 0x2100;
			item.mLabel = cycler.mLabel;
			item.mX = 400;
			item.mY = cycler.mY;
			item.mValues.assign(cycler.mValues, cycler.mValues + cycler.mCount);
			setUpCycler(item);
		}
		menu.mItems[1].mValue = 2;
		menu.mItems[2].mValue = mChoices.mCoop ? 1 : 0;

		struct Button { int mId; const char* mLabel; int mX; };
		static constexpr Button BUTTONS[] = { { 1, " Back ", 40 }, { 2, " Next ", 645 } };
		for (const Button& button : BUTTONS)
		{
			Item& item = menu.mItems.emplace_back();
			item.mId = button.mId;
			item.mLabel = button.mLabel;
			item.mX = button.mX;
			item.mY = 520;
			setUpButton(item);
		}
		menu.mFocused = -1;
		menu.mHovered = -1;
	}

	void Menus::buildChooseHelicopter()
	{
		// 0x429530 (not in a game): the arrows, Start or Continue, Back, the player cycler in co-op. The shown player is
		// the cycler's last value, and the cycler itself starts again at Player 1 (its setup; a quirk, kept)
		Menu& menu = mChooseHelicopter;
		menu.mItems.clear();
		struct Arrow { int mId; int mX, mWidth, mHeight; std::array<float, 4> mUv; };
		const Arrow arrows[] = { { 6, 600, 16, 40, { 0.5078125f, 0.40234375f, 0.5703125f, 0.55859375f } },
			{ 7, 180, 20, 44, { 0.4296875f, 0.40234375f, 0.4921875f, 0.55859375f } } };
		for (const Arrow& arrow : arrows)
		{
			Item& item = menu.mItems.emplace_back();
			item.mType = 2;
			item.mId = arrow.mId;
			item.mX = arrow.mX;
			item.mY = 278;
			item.mTexture = HudTexture::Interface;
			item.mImageWidth = arrow.mWidth;
			item.mImageHeight = arrow.mHeight;
			item.mUv = arrow.mUv;
			setUpImage(item);
		}
		const bool resume = nullptr != mProgress && mChoices.mLevel >= 1 && mChoices.mLevel == mProgress->mLastLevel;
		Item& start = menu.mItems.emplace_back();
		start.mId = 1;
		start.mFlags = RIGHT;
		start.mLabel = resume ? " Continue " : " Start ";
		start.mX = 760;
		start.mY = 520;
		setUpButton(start);
		Item& back = menu.mItems.emplace_back();
		back.mId = 2;
		back.mLabel = " Back ";
		back.mX = 40;
		back.mY = 520;
		setUpButton(back);
		if (mChoices.mCoop)
		{
			Item& player = menu.mItems.emplace_back();
			player.mType = 6;
			player.mId = 5;
			player.mFlags = 0x2100;
			player.mLabel = "Player:";
			player.mX = 400;
			player.mY = 435;
			player.mValues.assign(std::begin(PLAYERS), std::end(PLAYERS));
			setUpCycler(player);
		}
		updateLocks();
		menu.mFocused = -1;
		menu.mHovered = -1;
	}

	void Menus::buildCredits()
	{
		// 0x423d90: " Back " (label "  Back  ") at (50, 520)
		Menu& menu = mCredits;
		menu.mItems.clear();
		Item& back = menu.mItems.emplace_back();
		back.mId = 1;
		back.mLabel = "  Back  ";
		back.mX = 50;
		back.mY = 520;
		setUpButton(back);
		menu.mFocused = -1;
		menu.mHovered = -1;
	}

	void Menus::buildTopScores()
	{
		// 0x42e0d0: " Back " at (30, 520). (" Post Scores " (id 2, centred at (400, 520), sent to DivoGames' server by
		// 0x414080) is added only with the online flag 0x2219248, which nothing sets: left out)
		Menu& menu = mTopScores;
		menu.mItems.clear();
		Item& back = menu.mItems.emplace_back();
		back.mId = 1;
		back.mLabel = " Back ";
		back.mX = 30;
		back.mY = 520;
		setUpButton(back);
		menu.mFocused = -1;
		menu.mHovered = -1;
	}

	void Menus::updateLocks()
	{
		for (size_t player = 0; player < mLocked.size(); ++player)
		{
			const size_t helicopter = size_t(mChoices.mHelicopters[player]);
			mLocked[player] = nullptr == mProgress || helicopter >= mProgress->mHelicopters.size()
				|| !mProgress->mHelicopters[helicopter].mOpen;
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
			menu.mItems[size_t(menu.mFocused)].mFlags &= ~FOCUSED;		// (event 3 to its handler: none built uses it)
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
		// 0x42af60
		if (key == KEY_ESCAPE || key == MOUSE_RIGHT)
		{
			pop();
			return Action::None;
		}
		const int count = int(menu.mItems.size());
		const auto focusFirst = [&menu, count]()
		{
			// 0x42ae90: the first enabled item focused
			if (menu.mFocused >= 0)
				menu.mItems[size_t(menu.mFocused)].mFlags &= ~FOCUSED;
			for (int i = 0; i < count; ++i)
			{
				if (!(menu.mItems[size_t(i)].mFlags & DISABLED))
				{
					menu.mFocused = i;
					menu.mItems[size_t(i)].mFlags |= FOCUSED;
					break;
				}
			}
		};
		const bool step = key == KEY_TAB || key == KEY_UP || key == KEY_DOWN || key == 0xf3 || key == 0xf4;
		if (menu.mFocused < 0)
		{
			if (step)
				focusFirst();
			return Action::None;
		}
		Item& focused = menu.mItems[size_t(menu.mFocused)];
		// The focused item's own keys, unless disabled: a list's (nothing activates it), a cycler's (every key, then its
		// handler: a focused cycler keeps Tab / Up / Down, a quirk, kept)
		if (!(focused.mFlags & DISABLED))
		{
			if (focused.mType == 5)
			{
				if (key == KEY_TAB)
					focusFirst();
				else
					listKey(focused, key);
				return Action::None;
			}
			if (focused.mType == 6)
			{
				cyclerKey(focused, key);
				return activate(menu, focused);
			}
		}
		if (step)
		{
			// Up (0xf3) back, the others on, round the ends, past disabled items
			focused.mFlags &= ~FOCUSED;
			do
			{
				menu.mFocused += (key == KEY_UP || key == 0xf3) ? -1 : 1;
				if (menu.mFocused < 0)
					menu.mFocused += count;
				if (menu.mFocused >= count)
					menu.mFocused -= count;
			} while (menu.mItems[size_t(menu.mFocused)].mFlags & DISABLED);
			menu.mItems[size_t(menu.mFocused)].mFlags |= FOCUSED;
			return Action::None;
		}
		// Return, or the left button (200 / 0xcb) with the mouse over any item: the focused item activated, with the click
		if (key == KEY_RETURN || ((key == MOUSE_LEFT || key == 0xcb) && itemAtMouse(menu) >= 0))
		{
			mSound.play(mSound.registerSound(CLICK_SOUND, true));
			return activate(menu, focused);
		}
		return Action::None;
	}

	void Menus::listKey(Item& item, int key)
	{
		// 0x4248a0 (Tab handled by the caller)
		const int count = int(item.mValues.size());
		if (count == 0)
			return;
		const int right = item.mRight;
		switch (key)
		{
		case KEY_PAGE_UP:
			item.mValue = std::max(item.mValue - item.mRows + 1, 0);
			break;
		case KEY_PAGE_DOWN:
			item.mValue = std::min(item.mRows - 1 + item.mValue, count - 1);
			break;
		case KEY_END:
			item.mValue = count - 1;
			break;
		case KEY_HOME:
			item.mValue = 0;
			break;
		case KEY_UP:
		case 0xf3:
			if (item.mValue != 0)
				--item.mValue;
			break;
		case KEY_DOWN:
		case 0xf4:
			if (item.mValue != count - 1)
				++item.mValue;
			break;
		case MOUSE_LEFT:
			if (mMouseX < right - 18 || right - 3 < mMouseX)
			{
				// A row: the entry under the mouse, if enabled
				for (int row = 0; row < item.mRows; ++row)
				{
					const int top = item.mY + 4 + row * 20;
					if (item.mX + 4 <= mMouseX && mMouseX <= right - 23 && top <= mMouseY && mMouseY <= top + 18)
					{
						const int entry = std::min(item.mFirst + row, count - 1);
						if (item.mEnabled[size_t(entry)])
							item.mValue = entry;
						break;
					}
				}
			}
			else if (item.mTop + 3 <= mMouseY && mMouseY <= item.mTop + 18)
			{
				if (item.mValue != 0)
					--item.mValue;
			}
			else if (item.mBottom - 18 <= mMouseY && mMouseY <= item.mBottom - 3)
			{
				if (item.mValue != count - 1)
					++item.mValue;
			}
			else
			{
				// The track (0x424870): the first row from the mouse, no further than the last page; the selection stays
				if (mMouseY < item.mTop + 21 || item.mBottom - 21 < mMouseY)
					return;
				const int last = count - item.mRows;
				const int first = int(float(mMouseY - item.mY - 21) / float(item.mBoxHeight - 48) * float(last));
				item.mFirst = std::min(first, last);
				return;
			}
			break;
		default:
			break;
		}
		// Back past disabled entries (shortcut: stops at the first, where the original would read before the list); the
		// first row shown follows the selection
		while (item.mValue > 0 && !item.mEnabled[size_t(item.mValue)])
			--item.mValue;
		if (item.mValue < item.mFirst)
			item.mFirst = item.mValue;
		else if (item.mValue >= item.mFirst + item.mRows)
			item.mFirst = item.mValue - item.mRows + 1;
	}

	void Menus::cyclerKey(Item& item, int key)
	{
		// 0x425100: Return, Right, the left button and 0xf0 on; Left, 0xef and 0xf1 back; round the ends
		const int count = int(item.mValues.size());
		if (key == KEY_RETURN || key == KEY_RIGHT || key == MOUSE_LEFT || key == 0xcb || key == 0xf0)
		{
			if (++item.mValue >= count)
				item.mValue -= count;
		}
		else if (key == KEY_LEFT || key == 0xef || key == 0xf1)
		{
			if (--item.mValue < 0)
				item.mValue += count;
		}
	}

	Menus::Action Menus::activate(Menu& menu, Item& item)
	{
		switch (menu.mKind)
		{
		case Kind::Main:
			// M_MainMenuEvent (0x42b7c0): each opens its menu; the ones not built yet ask the game instead
			switch (item.mId)
			{
			case 1:		buildStartGame();	push(mStartGame);	return Action::None;
			case 2:		buildTopScores();	push(mTopScores);	return Action::None;
			case 3:		return Action::Options;
			case 5:		push(mQuitConfirm);	return Action::None;
			case 7:		buildCredits();		push(mCredits);		return Action::None;
			default:	return Action::None;
			}
		case Kind::QuitConfirm:
			// 0x427fb0: YES quits (the original first ends a running level, 0x40e660 and 0x421ce0, writes game.bin,
			// 0x406c70, then posts WM_CLOSE: here the game is asked), NO pops the confirmation
			if (item.mId == 1)
				return Action::Quit;
			if (item.mId == 2)
				pop();
			return Action::None;
		case Kind::StartGame:
			// 0x42d7b0: Back pops; Game mode sets co-op; Next keeps the difficulty, the level and co-op, then opens Choose
			// Helicopter (0x4297d0). Difficulty and the list have no handler
			if (item.mId == 1)
				pop();
			else if (item.mId == 4)
				mChoices.mCoop = item.mValue != 0;
			else if (item.mId == 2)
			{
				mChoices.mDifficulty = menu.mItems[1].mValue;
				mChoices.mLevel = menu.mItems[0].mValue;
				mChoices.mCoop = menu.mItems[2].mValue != 0;
				buildChooseHelicopter();
				push(mChooseHelicopter);
			}
			return Action::None;
		case Kind::ChooseHelicopter:
			// 0x428fb0: Start; Back; the shown player; the shown player's helicopter on or back, of 6
			switch (item.mId)
			{
			case 1:
				return Action::StartGame;
			case 2:
				pop();
				break;
			case 5:
				mShownPlayer = item.mValue;
				break;
			case 6:
			case 7:
			{
				int& helicopter = mChoices.mHelicopters[size_t(mShownPlayer)];
				helicopter = (helicopter + ((item.mId == 6) ? 1 : 5)) % 6;
				updateLocks();
				break;
			}
			default:
				break;
			}
			return Action::None;
		case Kind::Credits:
		case Kind::TopScores:
			// 0x429800 and 0x42de60: Back (id 1) pops
			if (item.mId == 1)
				pop();
			return Action::None;
		}
		return Action::None;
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

		// The menu's frame handler
		switch (menu.mKind)
		{
		case Kind::Main:
			// 0x42b8c0: its backdrop, then the items
			drawMainBackdrop(seconds, layer);
			drawItems(menu, seconds, layer);
			break;
		case Kind::QuitConfirm:
			// 0x428000: white, the question once faded in (green, centred at (400, 250)), the items, the "Confirm Exit"
			// panel at (210, 230) 380 × 160, then the main menu's backdrop over it all
			layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
			if (fadedIn(menu.mFade))
				layer.addText("Are you sure you want to quit?", 400, 250, GREEN, Layer2D::TEXT_CENTRED);
			drawItems(menu, seconds, layer);
			drawPanel(210, 230, 380, 160, menu.mFade, "Confirm Exit", layer);
			drawMainBackdrop(seconds, layer);
			break;
		case Kind::StartGame:
			// 0x42d840: white, the items, the "Start Game" panel at (150, 180) 500 × 270, the backdrop
			layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
			drawItems(menu, seconds, layer);
			drawPanel(150, 180, 500, 270, menu.mFade, "Start Game", layer);
			drawMainBackdrop(seconds, layer);
			break;
		case Kind::ChooseHelicopter:
			drawChooseHelicopter(menu, seconds, layer);
			break;
		case Kind::Credits:
			// 0x423ca0: the lines, orange with the markup, centred at x 400 from y 120, 18 apart; the items; the backdrop
			for (size_t i = 0; i < std::size(CREDITS); ++i)
				layer.addText(CREDITS[i], 400, 120 + int(i) * 18, ORANGE, Layer2D::TEXT_CENTRED | Layer2D::TEXT_MARKUP);
			drawItems(menu, seconds, layer);
			drawMainBackdrop(seconds, layer);
			break;
		case Kind::TopScores:
			// 0x42deb0: white; the table once faded in; the items; the "Top Scores" panel at (120, 170) 560 × 318; the
			// backdrop
			layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
			if (fadedIn(menu.mFade))
				drawTopScores(menu, layer);
			drawItems(menu, seconds, layer);
			drawPanel(120, 170, 560, 318, menu.mFade, "Top Scores", layer);
			drawMainBackdrop(seconds, layer);
			break;
		}

		// The drawn cursor (the system cursor setting 0x49f904 off): white, menu\cursor_1 blended then cursor_2 added
		layer.setColor(0xffffffu, false);
		layer.addPicture(HudTexture::Cursor1, mMouseX - 4, mMouseY - 2, BlendMode::Alpha);
		layer.addPicture(HudTexture::Cursor2, mMouseX - 4, mMouseY - 2, BlendMode::Add);
	}

	void Menus::drawItems(Menu& menu, float seconds, Layer2D& layer)
	{
		// UI_DrawMenu (0x426570): each item not hidden (a button also while hidden, to sink), by type; the labels, lists
		// and cyclers once the menu has faded in
		for (Item& item : menu.mItems)
		{
			if ((item.mFlags & HIDDEN) && item.mType != 9)
				continue;
			switch (item.mType)
			{
			case 0:		drawLabel(menu, item, layer);	break;
			case 2:		drawImage(item, layer);			break;
			case 5:		if (fadedIn(menu.mFade)) drawList(item, layer);		break;
			case 6:		if (fadedIn(menu.mFade)) drawCycler(item, layer);	break;
			case 9:		drawButton(item, seconds, layer);	break;
			default:	break;
			}
		}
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
		const uint32 color = (item.mFlags & DISABLED) ? GREY : (item.mFlags & FOCUSED) ? ORANGE
			: (item.mFlags & WHITE_LABEL) ? 0xffffffffu : GREEN;
		layer.addText(item.mLabel, int(float(item.mLeft + item.mRight) * 0.5f), int(y + 7.0f), color, Layer2D::TEXT_CENTRED);

		// Four 26 × 15 pieces at the ends, below and above
		layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
		const float right = float(item.mLeft) + item.mWidth - 6.0f;
		layer.addTexels(HudTexture::Interface, float(item.mLeft + 25), y + 21.0f, 26.0f, 15.0f, 0.0f, 230.0f, BlendMode::Alpha);
		layer.addTexels(HudTexture::Interface, right, y + 21.0f, 26.0f, 15.0f, 0.0f, 230.0f, BlendMode::Alpha);
		layer.addTexels(HudTexture::Interface, float(item.mLeft + 25), y - 5.0f, 26.0f, 15.0f, 0.0f, 215.0f, BlendMode::Alpha);
		layer.addTexels(HudTexture::Interface, right, y - 5.0f, 26.0f, 15.0f, 0.0f, 215.0f, BlendMode::Alpha);
	}

	void Menus::drawList(const Item& item, Layer2D& layer) const
	{
		// 0x424bb0: the outline; the scrollbar (green, a hovered arrow orange) from interface.tga at the box's right
		const float barX = float(item.mRight - 18);
		const auto green = [&layer]() { layer.setColor(0.0f, float(176.0 / 255.0), 0.0f, 1.0f); };
		const auto hovered = [this, &item](int top) {
			return item.mRight - 18 <= mMouseX && mMouseX <= item.mRight - 3 && top <= mMouseY && mMouseY <= top + 15; };
		layer.addOutline(float(item.mX), float(item.mY), float(item.mBoxWidth), float(item.mBoxHeight), 0x5000ff00u, BlendMode::Alpha);
		green();
		if (hovered(item.mTop + 3))
			layer.setColor(ORANGE, false);
		layer.addTexels(HudTexture::Interface, barX, float(item.mY + 3), 15.0f, 15.0f, 153.0f, 113.0f, BlendMode::Alpha);
		green();
		int pieceY = item.mTop + 21;
		for (float rest = float(item.mBoxHeight - 42); rest > 0.0f; )
		{
			const float piece = std::min(rest, 15.0f);
			layer.addTexels(HudTexture::Interface, barX, float(pieceY), 15.0f, piece, 153.0f, 138.0f, BlendMode::Alpha);
			rest -= piece;
			pieceY = int(piece + float(pieceY));
		}
		// The thumb at the first row's share of the track (shortcut: not drawn when the entries fit, where the original
		// divides by zero and draws it off the screen)
		green();
		const int pages = int(item.mValues.size()) - item.mRows;
		if (pages > 0)
		{
			const int thumb = int(float(item.mBoxHeight - 48) * float(item.mFirst) / float(pages));
			layer.addTexels(HudTexture::Interface, barX, float(thumb + item.mY + 21), 15.0f, 6.0f, 153.0f, 130.0f, BlendMode::Alpha);
		}
		green();
		if (hovered(item.mBottom - 18))
			layer.setColor(ORANGE, false);
		layer.addTexels(HudTexture::Interface, barX, float(item.mBottom - 19), 15.0f, 15.0f, 153.0f, 154.0f, BlendMode::Alpha);

		// The rows shown: the selected one orange on a dark green fill, a disabled one grey, the others green
		const int end = std::min(item.mFirst + item.mRows, int(item.mValues.size()));
		for (int entry = item.mFirst, row = 0; entry < end; ++entry, ++row)
		{
			const int y = item.mY + 4 + row * 20;
			uint32 color = item.mEnabled[size_t(entry)] ? GREEN : 0x808080u;
			if (entry == item.mValue)
			{
				layer.setColor(0.0f, float(96.0 / 255.0), 0.0f, float(128.0 / 255.0));
				layer.addQuad(HudTexture::None, float(item.mX + 4), float(y - 1), float(item.mBoxWidth - 25), 18.0f, {}, BlendMode::Alpha);
				color = ORANGE;
			}
			layer.addText(item.mValues[size_t(entry)], item.mX + 10, y, color);
		}
	}

	void Menus::drawTopScores(const Menu& /*menu*/, Layer2D& layer) const
	{
		// The header on a dark green bar (130, 180, 540 × 20; 0x80006000), orange: #, Name, Score, Rank at y 182; then the
		// 15 scores from y 204, 18 apart: the place orange, the name green, the score in digits (0x4263e0), the rank by
		// the level reached green
		layer.addFill(130.0f, 180.0f, 540.0f, 20.0f, 0x80006000u, BlendMode::Alpha);
		layer.addText("#", 138, 182, ORANGE);
		layer.addText("Name", 168, 182, ORANGE);
		layer.addText("Score", 393, 182, ORANGE);
		layer.addText("Rank", 533, 182, ORANGE);
		if (nullptr == mProgress)
			return;
		const size_t count = std::min<size_t>(mProgress->mScores.size(), 15);
		for (size_t i = 0; i < count; ++i)
		{
			const Progress::Score& score = mProgress->mScores[i];
			const int y = 204 + int(i) * 18;
			layer.addText(std::to_string(i + 1), 138, y, ORANGE);
			layer.addText(score.mName, 168, y, GREEN);
			layer.addDigits(std::to_string(score.mScore), 393, y, 1.0f);
			const size_t rank = size_t(std::clamp<int32>(score.mLevel, 0, int32(std::size(RANKS)) - 1));
			layer.addText(RANKS[rank], 533, y, GREEN);
		}
	}

	void Menus::drawCycler(Item& item, Layer2D& layer)
	{
		// 0x425250: the value clamped; the label before x (its flags: right-aligned), the value after it (flags 0x100)
		item.mValue = std::clamp(item.mValue, 0, std::max(int(item.mValues.size()) - 1, 0));
		const uint32 color = labelColor(item.mFlags);
		layer.addText(item.mLabel, item.mX - 10, item.mY, color, item.mFlags);
		if (!item.mValues.empty())
			layer.addText(item.mValues[size_t(item.mValue)], item.mX + 10, item.mY, color, 0x100);
	}

	void Menus::drawImage(const Item& item, Layer2D& layer)
	{
		// UI_DrawMenu, type 2: tinted as a label (disabled 0x808080), alpha 1, its texture's rectangle
		layer.setColor((item.mFlags & DISABLED) ? 0x808080u : (item.mFlags & FOCUSED) ? ORANGE : GREEN, false);
		layer.addQuad(item.mTexture, float(item.mX), float(item.mY), float(item.mImageWidth), float(item.mImageHeight), item.mUv,
			BlendMode::Alpha);
	}

	void Menus::drawChooseHelicopter(Menu& menu, float seconds, Layer2D& layer)
	{
		// 0x4291f0, once faded in: the grid; the helicopter (locked: helicna.tga and NOT AVAILABLE; shortcut: open, its 3D
		// preview 0x4079c0 isn't built, nothing is drawn); its name, the speed and armour bars; Start disabled while a
		// shown helicopter is locked; the items. Always the panel and the backdrop
		if (fadedIn(menu.mFade))
		{
			// 0x4290c0: grid.tga added in 120 × 120 tiles over x 210 … 591, y 190 … 421, tinted dark green
			layer.setColor(0.0f, float(96.0 / 255.0), 0.0f, 1.0f);
			for (float restY = 231.0f; restY > 0.0f; )
			{
				const float tileHeight = std::min(restY, 120.0f);
				for (float restX = 381.0f; restX > 0.0f; )
				{
					const float tileWidth = std::min(restX, 120.0f);
					layer.addTexels(HudTexture::Grid, 591.0f - restX, 421.0f - restY, tileWidth, tileHeight, 0.0f, 0.0f, BlendMode::Add);
					restX -= tileWidth;
				}
				restY -= tileHeight;
			}
			// (the original flushes the 2D records here so that the 3D preview draws over them)
			const size_t shown = size_t(mChoices.mHelicopters[size_t(mShownPlayer)]);
			if (mLocked[size_t(mShownPlayer)])
			{
				// In the grid's colour still
				layer.addPicture(HudTexture::HelicNa, 272, 241, BlendMode::Alpha);
				layer.addText("NOT AVAILABLE", 400, 300, 0x000000ffu, Layer2D::TEXT_CENTRED);
			}
			const Helicopter helicopter = (shown < mHelicopters.size()) ? mHelicopters[shown] : Helicopter {};
			layer.addText(helicopter.mName, 220, 200, GREEN);
			layer.addText("Speed:", 220, 378, GREEN);
			layer.addText("Armor:", 220, 398, GREEN);
			layer.addOutline(300.0f, 381.0f, 280.0f, 10.0f, 0x6000ff00u, BlendMode::Alpha);
			layer.addOutline(300.0f, 401.0f, 280.0f, 10.0f, 0x6000ff00u, BlendMode::Alpha);
			layer.addFill(300.0f, 381.0f, float(double(helicopter.mSpeed) * 280.0 / 1.5), 10.0f, 0x6000ff00u, BlendMode::Alpha);
			layer.addFill(300.0f, 401.0f, float(double(helicopter.mHealth) * 280.0 / 800.0), 10.0f, 0x6000ff00u, BlendMode::Alpha);
			Item& start = menu.mItems[2];
			start.mFlags &= ~DISABLED;
			if (mLocked[0] || (mChoices.mCoop && mLocked[1]))
				start.mFlags |= DISABLED;
			layer.setColor(0xffffffu, false);
			drawItems(menu, seconds, layer);
		}
		drawPanel(160, 160, 480, mChoices.mCoop ? 310 : 290, menu.mFade, "Choose Helicopter", layer);
		drawMainBackdrop(seconds, layer);
	}

	void Menus::drawLabel(const Menu& menu, const Item& item, Layer2D& layer)
	{
		// 0x423e00, once the menu has faded in: the label at its x, y with the item's flags (centred, right, markup), grey
		// when disabled, orange when focused, else green
		if (!fadedIn(menu.mFade))
			return;
		layer.addText(item.mLabel, item.mX, item.mY, labelColor(item.mFlags), item.mFlags);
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
		layer.addText(title, titleX, top - 35, ORANGE, Layer2D::TEXT_CENTRED);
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
