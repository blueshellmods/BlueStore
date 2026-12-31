#include "VWii.hpp"
#include "AboutScreen.hpp"
#include "FeedbackCenter.hpp"
#include "MainDisplay.hpp"
#include "SettingsScreen.hpp"
#include "ThemeManager.hpp"
#include "main.hpp"

#include "../libs/get/src/Utils.hpp"

#include "../libs/chesto/src/Constraint.hpp"
#include "../libs/chesto/src/EKeyboard.hpp"
#include "../libs/chesto/src/RootDisplay.hpp"

#include "HiddenApps.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib> // std::rand, std::srand
#include <ctime>   // std::time
#include <filesystem>

std::string AppList::sortingDescriptions[TOTAL_SORTS] = {
	"listing.sort.recent",
	"listing.sort.downloads",
	"listing.sort.alpha",
	"listing.sort.size",
	"listing.sort.random"
};

CST_Color AppList::red = { 0xff, 0, 0, 0xff };
CST_Color AppList::lighterRed = { 0xef, 0x48, 0x48, 0xff };

AppList::AppList(Get* get, Sidebar* sidebar)
	: get(get)		   // the main get instance that contains repo info and stuff
	, sidebar(sidebar) // the sidebar, which will store the currently selected category info
{
	auto quitBtn = createNode<Button>(i18n("listing.quit"), SELECT_BUTTON, isDark, 15);
	quitBtn->tag = TAG_QUIT_BTN;
	
	
	auto sortBtn = createNode<Button>(i18n("listing.adjustsort"), Y_BUTTON, isDark, 15);
	sortBtn->tag = TAG_SORT_BTN;
	
	auto keyboardBtn = createNode<Button>(i18n("listing.togglekeyboard"), Y_BUTTON, isDark, 15);
	keyboardBtn->tag = TAG_KEYBOARD_BTN;
	
	auto backspaceBtn = createNode<Button>(i18n("listing.delete"), B_BUTTON, isDark, 15);
	backspaceBtn->tag = TAG_BACKSPACE_BTN;
	
	auto nowPlayingText = createNode<TextElement>(" ", 20, &HBAS::ThemeManager::textPrimary);
	nowPlayingText->tag = TAG_NOW_PLAYING_TEXT;

	auto category = createNode<TextElement>("", 28);
	category->tag = TAG_CATEGORY_TEXT;
	
	auto sortBlurb = createNode<TextElement>("", 15);
	sortBlurb->tag = TAG_SORT_BLURB;

#if defined(MUSIC)
	auto muteBtn = createNode<Button>(" ", X_BUTTON, isDark, 15, 90);
	muteBtn->tag = TAG_MUTE_BTN;
	
	auto muteIcon = createNode<ImageElement>(RAMFS "res/mute.png");
	muteIcon->tag = TAG_MUTE_ICON;
	
	auto unmuteIcon = createNode<ImageElement>(RAMFS "res/unmute.png");
	unmuteIcon->tag = TAG_UNMUTE_ICON;
	
	auto nowPlayingIcon = createNode<ImageElement>(RAMFS "res/nowplaying.png");
	nowPlayingIcon->tag = TAG_NOW_PLAYING_ICON;
#endif

	keyboard = createNode<GlassKeyboard>();

	R = 3;
	this->x = 73;

	// the offset of how far along scroll'd we are
	this->y = 0;

	// initialize random numbers used for sorting
	std::srand(unsigned(std::time(0)));

	// hide all UI elements initially (will be shown in update())
	quitBtn->hide();
	sortBtn->hide();
	keyboardBtn->hide();
	backspaceBtn->hide();
	nowPlayingText->hide();
	category->hide();
	sortBlurb->hide();
	keyboard->hide();
#if defined(MUSIC)
	muteBtn->hide();
	muteIcon->hide();
	unmuteIcon->hide();
	nowPlayingIcon->hide();
#endif

	// quit button
	quitBtn->action = []()
	{
		RootDisplay::mainDisplay->requestQuit();
	};

	// additional buttons
	sortBtn->action = std::bind(&AppList::cycleSort, this);

#if defined(MUSIC)
	muteBtn->action = std::bind(&AppList::toggleAudio, this);
	muteIcon->resize(32, 32);
	unmuteIcon->resize(32, 32);
	nowPlayingIcon->resize(26, 26);
#endif

	// search buttons
	keyboardBtn->action = std::bind(&AppList::toggleKeyboard, this);

	backspaceBtn->action = [this](void)
	{
		this->keyboard->backspace();
	};

	// keyboard input callback
	keyboard->typeAction = std::bind(&AppList::keyboardInputCallback, this);
	keyboard->width = 700;
	keyboard->updateSize();

	useBannerIcons = true;

	rebuildUI(); // other text components and colors
}

void AppList::rebuildUI()
{
	// for every text element (and button?) that we own, poke/reload it, then do a normal reload of all cards

	// TODO: this avoids raw pointers, but ideally the buttons would all be rebuilt every time from the Screen's state, not each have their own hide/show states
	auto category = findElementByTag<TextElement>(TAG_CATEGORY_TEXT);
	auto sortBlurb = findElementByTag<TextElement>(TAG_SORT_BLURB);
	auto quitBtn = findElementByTag<Button>(TAG_QUIT_BTN);
	auto creditsBtn = findElementByTag<Button>(TAG_CREDITS_BTN);
	auto sortBtn = findElementByTag<Button>(TAG_SORT_BTN);
	auto keyboardBtn = findElementByTag<Button>(TAG_KEYBOARD_BTN);
	auto backspaceBtn = findElementByTag<Button>(TAG_BACKSPACE_BTN);
	auto nowPlayingText = findElementByTag<TextElement>(TAG_NOW_PLAYING_TEXT);

	// category text
	if (category) {
		category->setText(this->sidebar->currentCatName());
		category->setSize(28);
		category->setColor(HBAS::ThemeManager::textPrimary);
		category->update();
	}

	// sort mode text
	if (sortBlurb) {
		sortBlurb->setText(i18n(sortingDescriptions[this->sortMode]).c_str());
		sortBlurb->setSize(15);
		sortBlurb->setColor(HBAS::ThemeManager::textSecondary);
		sortBlurb->update();
	}

	if (quitBtn) {
		quitBtn->updateText(i18n("listing.quit"));
		quitBtn->dark = isDark;
		quitBtn->needsRedraw = true;
	}
	
	if (creditsBtn) {
		creditsBtn->updateText(i18n("listing.credits"));
		creditsBtn->dark = isDark;
		creditsBtn->needsRedraw = true;
	}
	
	if (sortBtn) {
		sortBtn->updateText(i18n("listing.adjustsort"));
		sortBtn->dark = isDark;
		sortBtn->needsRedraw = true;
	}
	
	if (keyboardBtn) {
		keyboardBtn->updateText(i18n("listing.togglekeyboard"));
		keyboardBtn->dark = isDark;
		keyboardBtn->needsRedraw = true;
	}
	
	if (backspaceBtn) {
		backspaceBtn->updateText(i18n("listing.delete"));
		backspaceBtn->dark = isDark;
		backspaceBtn->needsRedraw = true;
	}

#if defined(MUSIC)
	auto muteBtn = findElementByTag<Button>(TAG_MUTE_BTN);
	if (muteBtn) {
		muteBtn->dark = isDark;
		muteBtn->needsRedraw = true;
		muteBtn->text.setColor(HBAS::ThemeManager::textSecondary);
		muteBtn->text.update();
		muteBtn->updateBounds();
	}
#endif

	auto myRed = isDark ? lighterRed : red;
	auto mainDisplay = (MainDisplay*)RootDisplay::mainDisplay;

	if (mainDisplay->isLowMemoryMode())
	{
		// applet mode, display a warning
		useBannerIcons = false;
		if (nowPlayingText) {
			nowPlayingText->setText(i18n("listing.appletwarning").c_str());
			nowPlayingText->setColor(myRed);
			nowPlayingText->update();
		}
		printf("Low memory mode detected, disabling banner icons\n");
	}

	// update current app listing
	update();
}

bool AppList::process(InputEvents* event)
{
	bool ret = false;

	// R is the number of cards per row, let's figure it out based on app card size
	// and screen size
	R = 3;

	// touches on the top tab bar belong to the tabs, not to cards scrolled under it
	if ((event->isTouchDown() || event->isTouchUp())
		&& (event->touchIn(0, 0, SCREEN_WIDTH, 84) || event->touchIn(0, SCREEN_HEIGHT - 42, SCREEN_WIDTH, 42)))
		return false;

	// All / Wii U / vWii switch: tap a pill, or cycle with ZL and ZR
	int pick = -1;
	if (event->pressed(ZL_BUTTON)) pick = (platform + 2) % 3;
	if (event->pressed(ZR_BUTTON)) pick = (platform + 1) % 3;
	for (int i = 0; i < 3; i++)
		if (event->isTouchDown() && event->touchIn(this->x + 25 + i * 112, this->y + 94, 104, 36))
			pick = i;
	if (pick >= 0)
	{
		platform = pick;
		this->y = 0;
		this->highlighted = -1;
		update();
		return true;
	}

	if (event->pressed(X_BUTTON) && sidebar->curCategory == 0 && featuredAction)
	{
		featuredAction();
		return true;
	}

	// must be done before keyboard stuff to properly switch modes
	if (event->isTouchDown())
	{
		// remove a highlight if it exists, TODO: handle directly in Grid
		if (this->highlighted >= 0 && this->highlighted < (int)appCards.size() && appCards[this->highlighted])
			appCards[this->highlighted]->elasticCounter = NO_HIGHLIGHT;

		// got a touch, so let's enter touchmode
		this->highlighted = -1;
		this->touchMode = true;
	}

	// if we're showing a keyboard, make sure we're not in its bounds
	// also make sure the children elements exist before trying the keyboard
	// AND we're actually on the search category
	// also if we're not in touchmode, always go in here regardless of any button presses (user can only interact with keyboard)
	bool keyboardIsShowing = sidebar && sidebar->curCategory == TOTAL_CATS - 1 && !keyboard->hidden;
	if (keyboardIsShowing) {
		float effectiveScale = keyboard->getEffectiveScale();
		int scaledWidth = (int)(keyboard->width * effectiveScale);
		int scaledHeight = (int)(keyboard->height * effectiveScale);
		
		if ((event->isTouchDown() && event->touchIn(keyboard->x, keyboard->y, scaledWidth + 305, scaledHeight + 200)) || !touchMode) {
			// wow I'm surprised this still works with the chesto keyboard
			ret |= keyboard->process(event);
			if (event->isKeyDown() && (event->held(Y_BUTTON) || event->held(B_BUTTON)))
				ret |= ListElement::process(event); // continue processing ONLY if they're pressing Y or B
			else if (event->noop)
				ret |= ListElement::process(event); // continue processing if they're not pressing anything

			if (needsUpdate) update();
			return ret;
		}
	}

	int origHighlight = this->highlighted;
	auto mainDisplay = (MainDisplay*)RootDisplay::mainDisplay;

	// process some joycon input events
	if (event->isKeyDown())
	{
		if (keyboardIsShowing && !event->held(B_BUTTON))
		{
			// keyboard is showing, but we'r epressing buttons, and we're down here, so set touch mode and get out
			touchMode = false;
			if (event->held(Y_BUTTON)) // again, only let a Y through to toggle keyboard (TODO: redo this!)
				ret |= ListElement::process(event);
			return true; // short circuit, should be handled by someone else
		}

		if (event->held(A_BUTTON | B_BUTTON | UP_BUTTON | DOWN_BUTTON | LEFT_BUTTON | RIGHT_BUTTON))
		{
			auto currentSelected = this->highlighted;

			// if we were in touch mode, draw the cursor in the applist
			// and reset our position
			if (this->touchMode)
			{
				this->touchMode = false;
				this->highlighted = 0;
				this->y = 0;		 // reset scroll TODO: maintain scroll when switching back from touch mode
				event->keyCode = -1; // we already have the cursor where we want it, no further updates
				ret |= true;
			}

			if (event->held(A_BUTTON) && this->highlighted >= 0 && this->highlighted < (int)appCards.size())
			{
				appCards[this->highlighted]->action();
				ret |= true;
			}

			// touchmode is false, but our highlight value is negative
			// (do nothing, let sidebar update our highlight value)
			if (this->highlighted < 0) return false;

			// look up whatever is currently chosen as the highlighted position
			// and remove its highlight
			if (this->highlighted < (int)appCards.size() && appCards[this->highlighted])
				appCards[this->highlighted]->elasticCounter = NO_HIGHLIGHT;

			// stop at the left edge
			if (this->highlighted % R == 0 && event->held(LEFT_BUTTON))
				return false;

			// similarly, prevent a RIGHT from wrapping to the next line
			if (this->highlighted % R == (R - 1) && event->held(RIGHT_BUTTON)) 
			{
				return false;
			}

			// adjust the cursor by 1 for left or right
			this->highlighted += -1 * (event->held(LEFT_BUTTON)) + (event->held(RIGHT_BUTTON));

			// adjust it by R for up and down
			this->highlighted += -1 * R * (event->held(UP_BUTTON)) + R * (event->held(DOWN_BUTTON));

			// don't let the cursor go out of bounds
			if (this->highlighted >= (int)appCards.size()) 
				this->highlighted = appCards.size() - 1;
			if (this->highlighted < 0) 
				this->highlighted = 0;

			if (currentSelected != this->highlighted)
			{
				// we moved the cursor, so play a sound
				mainDisplay->playSFX();
			}
		}
	}

	// always check the currently highlighted piece and try to give it a thick border or adjust the screen
	if (!touchMode && this->highlighted >= 0 && this->highlighted < (int)appCards.size() && appCards[this->highlighted])
	{
		// if our highlighted position is large enough, force scroll the screen so that our cursor stays on screen
		Element* curTile = appCards[this->highlighted];

		// the y-position of the currently highlighted tile, precisely on them screen (accounting for scroll)
		// this means that if it's < 0 or > SCREEN_HEIGHT then it's not visible
		int normalizedY = curTile->y + this->y;

		// if we're FAR out of range upwards, speed up the scroll wheel (additive) to get back in range quicker
		if (normalizedY < -200)
			event->wheelScroll += 0.3;

		// far out of range, for bottom of screen
		else if (normalizedY > SCREEN_HEIGHT - curTile->height + 200)
			event->wheelScroll -= 0.3;

		// if we're slightly out of range above, recenter at the top row slowly
		else if (normalizedY < -100)
			event->wheelScroll = 1;

		// special case, scroll when we're on the bottom row of the top of the not-yet-scrolled screen
		else if (this->y == 0 && normalizedY > SCREEN_HEIGHT - curTile->height)
			event->wheelScroll -= 0.5;

		// if we're out of range below, recenter at bottom row
		else if (normalizedY > SCREEN_HEIGHT - curTile->height + 100)
			event->wheelScroll = -1;

		// if the card is this close to the top, just set it the list offset to 0 to scroll up to the top
		else if (this->y != 0 && this->highlighted < R)
			event->wheelScroll = 1;

		if (this->highlighted < (int)appCards.size() && appCards[this->highlighted] && appCards[this->highlighted]->elasticCounter == NO_HIGHLIGHT)
		{
			appCards[this->highlighted]->elasticCounter = THICK_HIGHLIGHT;
			ret |= true;
		}
	}

	// highlight was modified, we need to redraw
	if (origHighlight != this->highlighted)
		ret |= true;

	// TODO: replace with Grid processing (for real)
	ret |= ListElement::process(event);

	if (needsUpdate)
		update();

	return ret;
}

// BlueStore background: a deep blue gradient with slowly rising bubbles
static void drawBubbles(const CST_Rect& area)
{
	auto renderer = RootDisplay::renderer;

	// gradient, drawn as thin horizontal strips from lighter to darker blue
	for (int y = 0; y < area.h; y += 4)
	{
		int fade = area.h - y;
		CST_SetDrawColorRGBA(renderer, 4 + 10 * fade / area.h, 9 + 39 * fade / area.h, 24 + 74 * fade / area.h, 0xff);
		CST_Rect strip = { area.x, y, area.w, 4 };
		CST_FillRect(renderer, &strip);
	}

	// each bubble: x and y in percent of the area, radius, then rise speed (pixels per second)
	const int bubbles[][4] = { {8, 82, 60, 16}, {19, 30, 22, 30}, {31, 93, 95, 11}, {44, 58, 16, 34}, {57, 18, 44, 20},
		{66, 76, 34, 26}, {78, 40, 70, 13}, {90, 90, 48, 18}, {96, 12, 26, 28}, {50, 98, 30, 23} };

	double seconds = CST_GetTicks() / 1000.0;
	int i = 0;
	for (auto& b : bubbles)
	{
		int radius = b[2];
		// rise, and come back in from the bottom after leaving the top
		int travel = area.h + radius * 2;
		int start = area.h * b[1] / 100 + radius;
		int y = travel - 1 - std::fmod(travel - 1 - start + seconds * b[3], travel) - radius;
		// gentle side to side sway
		int x = area.x + area.w * b[0] / 100 + (int)(std::sin(seconds * 0.6 + i++ * 1.7) * 14);

		// glassy look: a faint fill with a thin bright rim
		CST_filledCircleRGBA(renderer, x, y, radius, 0x8c, 0xc8, 0xff, 0x0c);
		CST_roundedRectangleRGBA(renderer, x - radius, y - radius, x + radius, y + radius, radius, 0xbe, 0xdc, 0xff, 0x30);
	}
}

void AppList::render(Element* parent)
{
	if (this->parent == NULL)
		this->parent = parent;

	// draw a white background, screen dims wide
	CST_Rect dimens = { 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT };
	dimens.x = 0;

	if (parent != NULL)
	{
		if (HBAS::ThemeManager::isDarkMode)
			drawBubbles(dimens);
		else
		{
			CST_SetDrawColor(RootDisplay::renderer, HBAS::ThemeManager::background);
			CST_FillRect(RootDisplay::renderer, &dimens);
		}
	}

	super::render(parent);
}

bool AppList::sortCompare(const Package& left, const Package& right)
{
	// handle the supported sorting modes
	switch (sortMode)
	{
	case ALPHABETICAL:
		return left.getTitle().compare(right.getTitle()) < 0;
	case POPULARITY:
		return left.getDownloadCount() > right.getDownloadCount();
	case SIZE:
		return left.getDownloadSize() > right.getDownloadSize();
	case RECENT:
		break;
	default:
		break;
	}

	// RECENT sort order is the default view, so it puts updates and installed apps first
	auto statusPriority = [](int status) -> int
	{
		switch (status)
		{
		case UPDATE:
			return 0;
		case INSTALLED:
			return 1;
		case LOCAL:
			return 2;
		case GET:
			return 3;
		}
		return 4;
	};
	int priorityLeft = statusPriority(left.getStatus());
	int priorityRight = statusPriority(right.getStatus());

	if (priorityLeft == priorityRight)
		return left.getUpdatedAtTimestamp() > right.getUpdatedAtTimestamp();

	return priorityLeft < priorityRight;
}

void AppList::finishInitialLoad()
{
	for (auto& card : appCards)
	{
		card->unhide();
	}
}

void AppList::update()
{
	if (!get)
		return;

	auto mainDisplay = (MainDisplay*)RootDisplay::mainDisplay;
	auto isInitialLoad = (mainDisplay->spinner != nullptr);

	auto effectiveScale = getEffectiveScale();

	auto quitBtn = findElementByTag<Button>(TAG_QUIT_BTN);
	auto creditsBtn = findElementByTag<Button>(TAG_CREDITS_BTN);
	auto sortBtn = findElementByTag<Button>(TAG_SORT_BTN);
	auto keyboardBtn = findElementByTag<Button>(TAG_KEYBOARD_BTN);
	auto backspaceBtn = findElementByTag<Button>(TAG_BACKSPACE_BTN);
	auto category = findElementByTag<TextElement>(TAG_CATEGORY_TEXT);
	auto sortBlurb = findElementByTag<TextElement>(TAG_SORT_BLURB);
	auto nowPlayingText = findElementByTag<TextElement>(TAG_NOW_PLAYING_TEXT);
#if defined(MUSIC)
	auto muteBtn = findElementByTag<Button>(TAG_MUTE_BTN);
	auto muteIcon = findElementByTag<ImageElement>(TAG_MUTE_ICON);
	auto unmuteIcon = findElementByTag<ImageElement>(TAG_UNMUTE_ICON);
	auto nowPlayingIcon = findElementByTag<ImageElement>(TAG_NOW_PLAYING_ICON);
#endif

#if defined(_3DS) || defined(_3DS_MOCK)
	R = 3;		  // force 3 app cards at time
	this->x = 45; // no sidebar
#endif

	// remove all AppCards using tags
	elements.erase(
		std::remove_if(elements.begin(), elements.end(),
			[](const std::unique_ptr<Element, std::function<void(Element*)>>& elem) {
				return elem && elem->tag == TAG_APP_CARD;
			}),
		elements.end()
	);

	appCards.clear();
	featuredAction = nullptr;
	
	// the current category value from the sidebar
	std::string curCategoryValue = sidebar->currentCatValue();

	// all packages TODO: move some of this filtering logic into main get library
	// if it's a search, do a search query through get rather than using all packages
	bool searching = curCategoryValue == "_search";
	std::vector<Package> packages;
	if (platform != 2)
		packages = searching ? get->search(sidebar->searchQuery) : get->list();
	if (platform != 1)
	{
		vwiiStore().load();
		for (auto& p : searching ? vwiiStore().get->search(sidebar->searchQuery) : vwiiStore().get->list())
			if (vwiiStore().allowed.count(p.getPackageName()))
				packages.push_back(p);
	}

	auto& localePackages = ((MainDisplay*)MainDisplay::mainDisplay)->localePackages;
	// merge in locale package data if we have any
	if (localePackages.size() > 0)
	{
		for (auto& package : packages)
		{
			auto it = localePackages.find(package.getPackageName());
			if (it != localePackages.end())
			{
				// found an override, so copy over potential fields from the locale package
				auto& localePkg = *(it->second);
				if (localePkg.getTitle() != "")
				{
					package.title = localePkg.getTitle();
				}
				if (localePkg.getShortDescription() != "")
				{
					package.short_desc = localePkg.getShortDescription();
				}
				if (localePkg.getLongDescription() != "")
				{
					package.long_desc = localePkg.getLongDescription();
				}
			}
		}
	}

	// leave out the apps listed in HiddenApps.hpp (anything already installed stays, so it can be removed)
	packages.erase(std::remove_if(packages.begin(), packages.end(),
		[](const Package& p) { return p.getStatus() == GET && isHiddenApp(p.getTitle(), p.getCategory()); }),
		packages.end());

	// sort the packages
	if (sortMode == RANDOM)
		std::shuffle(packages.begin(), packages.end(), randDevice);
	else
		std::sort(packages.begin(), packages.end(), std::bind(&AppList::sortCompare, this, std::placeholders::_1, std::placeholders::_2));

	// BlueStore's own apps come first on the All tab, ahead of the 4TU list
	auto isOurs = [](const Package& p) {
		return p.getIconUrl().find("blueshellmods") != std::string::npos;
	};
	if (curCategoryValue == "_all")
		std::stable_partition(packages.begin(), packages.end(), isOurs);

	std::vector<std::pair<Element*, std::string>> featuredTiles;

	// platform pills under the tab bar
	static const char* PLATFORMS[] = { "All", "Wii U", "vWii" };
	for (int i = 0; i < 3; i++)
	{
		static CST_Color lit = { 0x0a, 0x0d, 0x16, 0xff };
		static CST_Color dim = { 0x8d, 0x96, 0xad, 0xff };
		auto pill = createNode<Element>();
		pill->tag = TAG_APP_CARD;
		pill->position(25 + i * 112, 94);
		pill->width = 104;
		pill->height = 36;
		pill->hasBackground = true;
		pill->backgroundColor = i == platform ? fromRGB(0xff, 0xff, 0xff) : fromRGB(0x16, 0x1b, 0x29);
		pill->backgroundOpacity = 0xff;
		pill->cornerRadius = 18;
		auto text = pill->createNode<TextElement>(PLATFORMS[i], 17, i == platform ? &lit : &dim);
		text->position((pill->width - text->width) / 2, (pill->height - text->height) / 2);
	}

	// the Featured apps are all Wii U, so the vWii view goes straight to the list
	bool showFeatured = curCategoryValue == "_all" && platform != 2;
	if (showFeatured)
	{
		static CST_Color white = { 0xff, 0xff, 0xff, 0xff };
		static CST_Color soft = { 0xb9, 0xd2, 0xf7, 0xff };
		int slot = 0;
		for (auto wanted : { "pacmanduels", "our64", "pro2vwii" })
		{
			for (auto& package : packages)
			{
				if (package.getPackageName() != wanted) continue;

				auto tile = createNode<Element>();
				tile->tag = TAG_APP_CARD;
				tile->position(25 + slot * 368, 142);
				tile->width = 348;
				tile->height = 250;
				tile->hasBackground = true;
				tile->backgroundColor = fromRGB(0x1b, 0x24, 0x3d);
				tile->backgroundOpacity = 0xff;
				tile->cornerRadius = 24;
				tile->touchable = true;
				featuredTiles.push_back({ tile, wanted });

				auto art = tile->createNode<NetImageElement>(package.getIconUrl().c_str(),
					[]() { return new ImageElement(RAMFS "res/default.png"); });
				art->resize(332, 160);
				art->setScaleMode(SCALE_PROPORTIONAL_WITH_BG);
				art->position(8, 8);

				tile->createNode<TextElement>("Featured", 13, &soft)->position(20, 174);
				tile->createNode<TextElement>(package.getTitle().c_str(), 26, &white)->position(20, 196);
				slot++;
				break;
			}
		}
		if (std::none_of(packages.begin(), packages.end(), isOurs))
		{
			auto warn = createNode<TextElement>("BlueStore list did not load", 22, &white);
			warn->tag = TAG_APP_CARD;
			warn->position(380, 100);
		}
	}

	// add AppCards for the packages belonging to the current category
	for (auto& package : packages)
	{
		std::string cat = package.getCategory();
		if (cat == "emulators") cat = "emu";
		else if (cat == "utilities") cat = "tool";
		else if (cat == "games" || cat == "demos") cat = "game";

		if (curCategoryValue == "_misc")
		{
			// if we're on misc, filter out packages belonging to some category
			if (std::find(std::begin(sidebar->cat_value), std::end(sidebar->cat_value), package.getCategory()) != std::end(sidebar->cat_value))
				continue;
		}
		else if (curCategoryValue != "_all" && curCategoryValue != "_search")
		{
			// if we're in a specific category, filter out package of different categories
			if (curCategoryValue != cat)
				continue;
		}

		if (curCategoryValue == "_all")
		{
			// hide themes from all
			if (package.getCategory() == "theme")
				continue;
		}

		// create the AppCard for the package and manually position
		// TODO: replace with Chesto's Grid
		auto cardPtr = createNode<AppCard>(package, this);
		cardPtr->tag = TAG_APP_CARD;
		cardPtr->index = appCards.size();
		cardPtr->position(25 + (cardPtr->index % R) * (cardPtr->width + 20), (showFeatured ? 452 : 213) + (cardPtr->height + 20) * (cardPtr->index / R));
		cardPtr->hidden = isInitialLoad; // if first, load, hide until we finish loading
		cardPtr->update();

		appCards.push_back(cardPtr);

		//  progress callback every 10 apps to prevent the first load spinner from locking up
		// (first building of each AppCard is uncached, and has to slowly render textures)
		if (isInitialLoad && cardPtr->index % 10 == 0) {
			MainDisplay::updateLoader(NULL, 0.5);
		}
	}
	
	// each Featured tile opens the same page as its card in the list below
	for (auto& [tile, name] : featuredTiles)
		for (auto card : appCards)
			if (card->package->getPackageName() == name)
			{
				tile->action = card->action;
				if (!featuredAction) featuredAction = card->action;
			}

	totalCount = appCards.size();

	// add quit button
	if (quitBtn) {
		quitBtn->position(SCREEN_HEIGHT * effectiveScale + 260 * hideSidebar, 100);

#if defined(_3DS) || defined(_3DS_MOCK)
		quitBtn->position(SCREEN_WIDTH - quitBtn->width - 5, 20);
#else
		// the footer shows these controls, so the old boxy buttons stay out of sight
		// (their controller shortcuts still work while hidden)
		quitBtn->hide();
#endif
	}

	// update the view for the current category
	// TODO: don't manage their individual visibility, instead have the Screen manage it during rebuildUI
	if (curCategoryValue == "_search")
	{
		// add the keyboard
		if (keyboardBtn && quitBtn) {
			keyboardBtn->position(quitBtn->x - 20 - keyboardBtn->width, quitBtn->y);
			keyboardBtn->unhide();
		}
#if defined(__WIIU__)
		keyboard->hide(); // Y opens the console's own keyboard instead
#else
		keyboard->position(240, 417);
		keyboard->unhide();
		keyboard->moveToFront();
#endif

		// category text
		if (category) {
			category->position(20, 150);
			category->setText(std::string(i18n("listing.search") + " \"") + sidebar->searchQuery + "\"");
			category->update();
			category->unhide();
		}

		if (backspaceBtn && keyboardBtn && quitBtn) {
			backspaceBtn->position(keyboardBtn->x - 20 - backspaceBtn->width, quitBtn->y);
			backspaceBtn->unhide();
		}

		if (creditsBtn) creditsBtn->hide();
		if (sortBtn) sortBtn->hide();
		if (sortBlurb) sortBlurb->hide();
#if defined(MUSIC)
		if (muteBtn) muteBtn->hide();
		if (muteIcon) muteIcon->hide();
		if (unmuteIcon) unmuteIcon->hide();
#endif
	}
	else
	{
		if (keyboardBtn) keyboardBtn->hide();
		keyboard->hide();
		if (backspaceBtn) backspaceBtn->hide();

		// add additional buttons
		if (creditsBtn && quitBtn) {
			creditsBtn->position(quitBtn->x - 20 - creditsBtn->width, quitBtn->y);
			creditsBtn->unhide();
		}
		if (sortBtn && quitBtn) {
			sortBtn->hide();
		}

#if defined(MUSIC)
		auto rootDisplay = RootDisplay::mainDisplay;

		if (rootDisplay->music)
		{
			if (muteBtn && sortBtn && quitBtn) {
				muteBtn->position(sortBtn->x - 20 - muteBtn->width, quitBtn->y);
				muteBtn->unhide();
			}
			// reposition quit now that mute button is there
			if (muteIcon && sortBtn && quitBtn) {
				muteIcon->position(sortBtn->x - 35 - muteIcon->width, quitBtn->y + 5);
			}
			if (unmuteIcon && sortBtn && quitBtn && muteIcon) {
				unmuteIcon->position(sortBtn->x - 35 - muteIcon->width, quitBtn->y + 5);
			}
			if (muteIcon && unmuteIcon) {
				if (Mix_PausedMusic())
				{
					muteIcon->unhide();
					unmuteIcon->hide();
				}
				else
				{
					muteIcon->hide();
					unmuteIcon->unhide();
				}
			}
		}
		else
		{
			if (muteBtn) muteBtn->hide();
			if (muteIcon) muteIcon->hide();
			if (unmuteIcon) unmuteIcon->hide();
		}
#endif

		// category text
		if (category) {
						category->position(25, showFeatured ? 402 : 150);
			category->setText(sidebar->currentCatName());
			category->setSize(24);
			category->update();
			category->unhide();
		}

		// add the search type next to the category in a gray font
		if (sortBlurb && category) {
			sortBlurb->position(category->x + category->width + 15, category->y + 9);
			sortBlurb->setText(i18n(sortingDescriptions[sortMode]).c_str());
			sortBlurb->update();
			sortBlurb->unhide();
		}
	}

	if (nowPlayingText && quitBtn) {
		nowPlayingText->position((quitBtn->width + quitBtn->x) - nowPlayingText->width, 20);
	}

	auto rootDisplay = RootDisplay::mainDisplay;

#if defined(MUSIC)
	if (rootDisplay->music)
	{
		if (!Mix_PausedMusic())
		{
			// music is playing, get the title and artist
			if (this->musicInfo.size() == 0)
				this->musicInfo = CST_GetMusicInfo(rootDisplay->music);
			// musicInfo[0] = title, [1] = artist, [2] = album 

// now playing icon, and position
#if !defined(DEBUG_BUILD)
			if (nowPlayingText) {
				nowPlayingText->setText(
					std::string("") + title + ((artist != std::string("")) ? (std::string(" " + i18n("listing.by") + " ") + artist) : "") + ((album != std::string("")) ? (std::string(" - ") + album) : ""));
			}
#endif
			if (nowPlayingIcon) nowPlayingIcon->unhide();
		}
		else
		{
// no music playing, stop showing music name
#if !defined(DEBUG_BUILD)
			if (nowPlayingText) nowPlayingText->setText(" ");
#endif
			if (nowPlayingIcon) nowPlayingIcon->hide();
		}
	}
	else
	{
		if (nowPlayingIcon) nowPlayingIcon->hide();
	}

	if (nowPlayingText) {
		nowPlayingText->setColor(HBAS::ThemeManager::textPrimary);
		nowPlayingText->update();
		if (quitBtn) {
			nowPlayingText->position((quitBtn->width + quitBtn->x) - nowPlayingText->width, 20); // TODO: copypasta position
		}
	}
	if (nowPlayingIcon && nowPlayingText) {
		nowPlayingIcon->position(nowPlayingText->x - 30, 20);
	}

	// now playing text (or applet warning)
	if (nowPlayingText) nowPlayingText->unhide();
#endif

	needsUpdate = false;
}

void AppList::reorient()
{
	// remove a highilight if it exists (TODO: extract method, we use this everywehre)
	if (this->highlighted >= 0 && (size_t)this->highlighted < appCards.size() && appCards[this->highlighted])
		appCards[this->highlighted]->elasticCounter = NO_HIGHLIGHT;
}

void AppList::keyboardInputCallback()
{
	sidebar->searchQuery = keyboard->getTextInput();
	this->y = 0;
	needsUpdate = true;
}

void AppList::cycleSort()
{
	reorient();
	sortMode = (sortMode + 1) % TOTAL_SORTS;
	update();
}

void AppList::toggleAudio()
{
#if defined(MUSIC)

	if (Mix_PausedMusic())
	{
		Mix_ResumeMusic();
	}
	else
	{
		Mix_PauseMusic();
	}

	auto isMusicAllowedByDefault = ((MainDisplay*)RootDisplay::mainDisplay)->getDefaultAudioStateForPlatform();
	auto isMusicPlayingCurrently = !Mix_PausedMusic();
	bool isSoundSettingDefaultBehavior = isMusicAllowedByDefault == isMusicPlayingCurrently; // music allowed + paused == inverted

	if (isSoundSettingDefaultBehavior)
	{
		// the default sound behavior is desired, so delete the toggle file
		if (std::filesystem::exists(SOUND_PATH))
		{
			std::filesystem::remove(SOUND_PATH);
		}
	}
	else
	{
		// the sound behavior is toggled, create the toggle file
		std::ofstream soundFile(SOUND_PATH);
		soundFile.flush();
	}

	// redraw everything
	update();
#endif
}

void AppList::toggleKeyboard()
{
	// Y also means Sort, so only open the keyboard on the Search tab
	if (sidebar->currentCatValue() != "_search")
		return;

#if defined(__WIIU__)
	sidebar->searchQuery = "";
	y = 0;
	update();
	wiiuTyping = SDL_GetTicks();
	SDL_StartTextInput();
	return;
#endif

	reorient();
	keyboard->hidden = !keyboard->hidden;

	// if it's hidden now, make sure we release our highlight
	if (keyboard->hidden)
	{
		sidebar->highlighted = -1;
		highlighted = 0;
	} else {
		// not hidden, so bring it to the front
		keyboard->moveToFront();
	}

	needsRedraw = true;
}

void AppList::launchSettings()
{
	RootDisplay::pushScreen(std::make_unique<SettingsScreen>());
}
