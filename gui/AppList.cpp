#include "VWii.hpp"
#include "AboutScreen.hpp"
#include "AppList.hpp"
#include "FrontPage.hpp"
#include "MainDisplay.hpp"
#include "SettingsScreen.hpp"
#include "Ui.hpp"
#include "main.hpp"

#include "../libs/get/src/Utils.hpp"

#include "Handheld.hpp"
#include "HiddenApps.hpp"

#include <algorithm>
#include <climits>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>

std::string AppList::sortingDescriptions[TOTAL_SORTS] = {
	"listing.sort.recent",
	"listing.sort.downloads",
	"listing.sort.alpha",
	"listing.sort.size",
	"listing.sort.random"
};

AppList::AppList(Get* get, Sidebar* sidebar)
	: get(get)
	, sidebar(sidebar)
{
	keyboard = createNode<GlassKeyboard>();
	keyboard->typeAction = std::bind(&AppList::keyboardInputCallback, this);
	keyboard->width = 700;
	keyboard->updateSize();
	keyboard->hide();
	std::srand(unsigned(std::time(0)));
}

void AppList::rebuildUI()
{
	update();
}

void AppList::openTab(int tab)
{
	sidebar->curCategory = tab;
	platform = 1;
	fadeStart = SDL_GetTicks();
	gliding = false;
	y = 0;
	highlighted = touchMode ? -1 : 0;
	keyboard->hide();
	needsUpdate = true;
}

bool AppList::moveFocus(int dx, int dy)
{
	if (focusable.empty()) return false;
	if (highlighted < 0 || highlighted >= (int)focusable.size())
	{
		highlighted = 0;
		return true;
	}
	// nearest item in that direction, favouring ones that line up
	auto from = focusable[highlighted];
	int best = -1, bestScore = INT_MAX;
	for (int i = 0; i < (int)focusable.size(); i++)
	{
		auto to = focusable[i];
		int cx = (to->xAbs + to->width / 2) - (from->xAbs + from->width / 2);
		int cy = (to->yAbs + to->height / 2) - (from->yAbs + from->height / 2);
		int along = cx * dx + cy * dy;
		if (i == highlighted || along <= 0 || (dy && std::abs(cy) < from->height / 2)) continue;
		int score = along + 2 * std::abs(dx ? cy : cx);
		if (score < bestScore)
		{
			best = i;
			bestScore = score;
		}
	}
	if (best < 0) return false;
	highlighted = best;
	return true;
}

bool AppList::process(InputEvents* event)
{
	bool ret = false;
	int tab = sidebar->curCategory;

	// touches on the tab bar belong to the tabs, not to what is scrolled under it
	if ((event->isTouchDown() || event->isTouchUp()) && event->touchIn(0, 0, SCREEN_WIDTH, 76))
		return false;

	if (!keyboard->hidden)
	{
		if (event->pressed(B_BUTTON))
		{
			keyboard->hide();
			return true;
		}
		ret |= keyboard->process(event);
		if (needsUpdate) update();
		return ret;
	}

	if (event->pressed(B_BUTTON) && tab != TAB_HOME)
	{
		// inside a game's mods, go back to the games; anywhere else, go Home
		if (tab == TAB_MODS && !modGame.empty())
		{
			modGame = "";
			modMessage = "";
			y = 0;
			needsUpdate = true;
			update();
		}
		else
			openTab(TAB_HOME);
		Ui::sfx("tab");
		return true;
	}
	if (event->pressed(Y_BUTTON) && tab == TAB_BROWSE)
	{
		y = 0;
		cycleSort();
		return true;
	}
	// ZL/ZR: switch category in Browse, jump a page elsewhere
	if (event->pressed(ZL_BUTTON) || event->pressed(ZR_BUTTON))
	{
		int step = event->pressed(ZR_BUTTON) ? 1 : -1;
		gliding = false;
		if (tab == TAB_BROWSE)
		{
			const char* values[] = { "_all", "game", "emu", "tool", "media" };
			int i = 0;
			while (i < 4 && browseCategory != values[i]) i++;
			browseCategory = values[(i + step + 5) % 5];
			y = 0;
			needsUpdate = true;
		}
		else
			y = std::max(std::min(0, y - step * 500), std::min(0, SCREEN_HEIGHT - contentBottom));
		highlighted = touchMode ? -1 : 0;
		Ui::sfx("tab");
		return true;
	}
	if (event->pressed(X_BUTTON))
	{
		y = 0;
		gliding = false;
		highlighted = touchMode ? -1 : 0;
		return true;
	}

	if (event->isTouchDown())
	{
		gliding = false;
		touchMode = true;
		highlighted = -1;
		// tapping the search field brings the keyboard back
		if (tab == TAB_SEARCH && event->touchIn(32, 152 + this->y, SCREEN_WIDTH - 64, 56))
		{
			toggleKeyboard();
			return true;
		}
	}

	if (event->isKeyDown() && event->held(A_BUTTON | UP_BUTTON | DOWN_BUTTON | LEFT_BUTTON | RIGHT_BUTTON))
	{
		if (touchMode)
		{
			touchMode = false;
			highlighted = 0;
			this->y = 0;
			return true;
		}
		if (event->held(A_BUTTON))
		{
			if (highlighted >= 0 && highlighted < (int)focusable.size() && focusable[highlighted]->action)
				focusable[highlighted]->action();
			ret = true;
		}
		else if (moveFocus(event->held(RIGHT_BUTTON) ? 1 : event->held(LEFT_BUTTON) ? -1 : 0,
					 event->held(DOWN_BUTTON) ? 1 : event->held(UP_BUTTON) ? -1 : 0))
		{
			// scroll so the selected item stays on screen
			auto item = focusable[highlighted];
			int view = (tab == TAB_HOME && Ui::stackedHome()) ? SCREEN_HEIGHT * 2 : SCREEN_HEIGHT;
			int top = item->yAbs - this->y;
			int target = gliding ? scrollTarget : this->y;
			if (top + item->height + target > view - 30) target = view - 30 - top - item->height;
			if (top + target < 140) target = std::min(0, 140 - top);
			// anything on the first screen shows the page from the top
			if (top + item->height <= view - 30) target = 0;
			if (!gliding) scrollPos = this->y;
			scrollTarget = target;
			gliding = true;
			((MainDisplay*)RootDisplay::mainDisplay)->playSFX();
			ret = true;
		}
		if (needsUpdate) update();
		return ret;
	}

	if (tab == TAB_SEARCH && event->pressed(Y_BUTTON))
	{
		toggleKeyboard();
		return true;
	}

	ret |= ListElement::process(event);

	// don't scroll past the end of the page
	int view = (tab == TAB_HOME && Ui::stackedHome()) ? SCREEN_HEIGHT * 2 : SCREEN_HEIGHT;
	int lowest = std::min(0, view - contentBottom);
	if (this->y < lowest) this->y = lowest;
	if (this->y > 0) this->y = 0;

	if (needsUpdate) update();
	return ret;
}

void AppList::scrollBy(int amount)
{
	int view = (sidebar->curCategory == TAB_HOME && Ui::stackedHome()) ? SCREEN_HEIGHT * 2 : SCREEN_HEIGHT;
	int lowest = std::min(0, view - contentBottom);
	y = std::max(lowest, std::min(0, y + amount));
	gliding = false;
	touchMode = true; // hide the selection while free scrolling
	highlighted = -1;
}

void AppList::render(Element* parent)
{
	if (this->parent == NULL)
		this->parent = parent;

	float dt = Ui::frameTime(lastFrame);
	if (gliding)
	{
		Ui::ease(scrollPos, scrollTarget, dt);
		this->y = (int)scrollPos;
		gliding = scrollPos != scrollTarget;
	}

	bool selecting = !touchMode && keyboard->hidden && highlighted >= 0 && highlighted < (int)focusable.size();
	Ui::focused = selecting ? focusable[highlighted] : nullptr;

	super::render(parent);

	if (selecting)
	{
		// the cursor glides from one item to the next, in page coordinates so scrolling carries it
		auto item = focusable[highlighted];
		int grow = dynamic_cast<AppCard*>(item) ? 8 : 5;
		// cards keep their enlarged screen position after drawing, pills have to be grown here
		bool card = dynamic_cast<AppCard*>(item);
		bool drawnBig = card || dynamic_cast<Ui::Tap*>(item);
		float tx = item->xAbs - (drawnBig ? 0 : grow), ty = item->yAbs - this->y - (drawnBig ? 0 : grow);
		float tw = item->width + grow * 2, th = item->height + grow * 2;
		if (!cursorShown) { cursorX = tx; cursorY = ty; cursorW = tw; cursorH = th; }
		Ui::ease(cursorX, tx, dt);
		Ui::ease(cursorY, ty, dt);
		Ui::ease(cursorW, tw, dt);
		Ui::ease(cursorH, th, dt);
		Ui::ring((int)cursorX, (int)cursorY + this->y, (int)cursorW, (int)cursorH, item->cornerRadius + grow);
	}
	cursorShown = selecting;

	// new pages fade in
	Uint32 age = SDL_GetTicks() - fadeStart;
	if (age < 220)
		Ui::drawBackdrop(255 - (int)(age * 255 / 220), 76);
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
	update();
}

std::vector<Package> AppList::loadPackages(bool searching)
{
	// Home, Library and Settings always cover both consoles
	bool filtered = sidebar->curCategory == TAB_BROWSE || searching;
	int want = filtered ? platform : 0;

	std::vector<Package> packages;
	if (want != 2)
		packages = searching ? get->search(sidebar->searchQuery) : get->list();
	if (want != 1)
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

	// BlueStore's own apps come first
	std::stable_partition(packages.begin(), packages.end(), [](const Package& p) {
		return p.getIconUrl().find("blueshellmods") != std::string::npos;
	});
	return packages;
}

static std::string shortCategory(const Package& p)
{
	std::string cat = p.getCategory();
	if (cat == "emulators") return "emu";
	if (cat == "utilities") return "tool";
	if (cat == "games" || cat == "demos") return "game";
	return cat;
}

Element* AppList::addPill(Element* parent, const std::string& text, int px, int py, int w, int color, std::function<void()> action)
{
	auto button = Ui::pill(parent, text, px, py, w, 52, color, std::move(action));
	focusable.push_back(button);
	return button;
}

void AppList::addCard(Package& package, int px, int py, int w, bool getButton)
{
	auto card = createNode<AppCard>(package, this, w, getButton);
	card->tag = TAG_APP_CARD;
	card->position(px, py);
	focusable.push_back(card);
	if (card->button) focusable.push_back(card->button);
}

void AppList::buildHome(std::vector<Package>& packages)
{
	bool stacked = Ui::stackedHome();
	int heroHeight = stacked ? 480 : 420;
	int railY = 92 + heroHeight + 14;
	int top = stacked ? SCREEN_HEIGHT + 24 : railY + 100 + 24;

	// front page, in order; the first seven that are in a repo are shown
	auto lower = [](std::string text) {
		for (auto& c : text) c = tolower((unsigned char)c);
		return text;
	};
	std::vector<Package*> picks;
	for (auto name : FRONT_PAGE)
		for (auto& package : packages)
			if (picks.size() < 7 && (lower(package.getPackageName()) == name || lower(package.getTitle()) == name))
			{
				picks.push_back(&package);
				break;
			}

	if (!picks.empty())
	{
		Package* shown = picks[0];
		for (auto pick : picks)
			if (pick->getPackageName() == featured) shown = pick;

		int w = SCREEN_WIDTH - 64;
		auto hero = Ui::box(this, 32, 92, w, heroHeight, 0x000000, 24);
		hero->tag = TAG_APP_CARD;

		// optional artwork in resin/res/hero, named after the package
		std::string art = std::string(RAMFS "res/hero/") + shown->getPackageName();
		std::string backdrop = art + ".png";
		hero->backgroundOpacity = 0; // no card: the artwork sits in the page
		if (!std::ifstream(backdrop).good())
			backdrop = art + "_screen.png"; // no artwork: use the screenshot
		if (std::ifstream(backdrop).good())
			hero->createNode<Ui::Blend>(backdrop, w, heroHeight);

		// logo, description and buttons on the left
		std::string logo = art + "_logo.png";
		if (std::ifstream(logo).good())
		{
			auto image = hero->createNode<ImageElement>(logo.c_str());
			image->resize(450, 200);
			image->position(40, 36);
		}
		else
			appArt(hero, *shown, 40, 36, 450, 200);
		Ui::label(hero, shown->getShortDescription(), 20, &Ui::white, 48, 256, 440);

		// the console on the right
		auto console = hero->createNode<Ui::Handheld>();
		console->position(w - console->width - 8, (heroHeight - console->height) / 2);
		console->clip = art + ".mpg";
		std::string screen = art + "_screen.png";
		if (std::ifstream(screen).good())
			console->still = screen;
		else
			appArt(console, *shown, 137, 69, 334, 186);

		auto card = createNode<AppCard>(*shown, this, w, false);
		card->tag = TAG_APP_CARD;
		card->hide(); // holds the package for the buttons below
		int status = shown->getStatus();
		addPill(hero, status == INSTALLED ? "View" : status == UPDATE ? "Update" : "Get", 48, heroHeight - 72, 150, Ui::BLUE, [card]() {
			if (card->package->getStatus() == INSTALLED) card->displaySubscreen();
			else card->download();
		});
		addPill(hero, "Details", 214, heroHeight - 72, 150, Ui::CHIP, std::bind(&AppCard::displaySubscreen, card));

		for (int i = 0; picks.size() > 1 && i < (int)picks.size(); i++)
		{
			bool active = picks[i] == shown;
			auto thumb = Ui::box<Ui::Tap>(this, 32 + i * 175, railY, 166, 100, active ? Ui::BLUE : Ui::CARD, 16);
			thumb->tag = TAG_APP_CARD;
			appArt(thumb, *picks[i], 6, 6, 154, 88);
			thumb->touchable = true;
			std::string name = picks[i]->getPackageName();
			thumb->action = [this, name]() {
				Ui::sfx("select");
				featured = name;
				needsUpdate = true;
			};
			focusable.push_back(thumb);
		}
	}

	if (!stacked && picks.size() < 2) top = railY + 10;

	auto section = [this](const std::string& title, int sy, std::function<void()> seeAll) {
		auto heading = Ui::label(this, title, 26, &Ui::white, 32, sy + 8);
		heading->tag = TAG_APP_CARD;
		addPill(this, "See all", SCREEN_WIDTH - 152, sy, 120, Ui::CARD, std::move(seeAll))->tag = TAG_APP_CARD;
	};
	auto browse = [this](const std::string& category, int console) {
		browseCategory = category == "mod" ? "_all" : category;
		openTab(TAB_BROWSE);
		platform = console;
	};
	auto row = [this, &packages](const std::string& category, int ry) {
		int count = 0;
		for (auto& package : packages)
			if (shortCategory(package) == category && count < 4)
				addCard(package, 32 + count++ * 308, ry, 292, true);
	};

	section("Emulators to try", top, [browse]() { browse("emu", 1); });
	row("emu", top + 68);

	int categories = top + 68 + 250;
	section("Browse by category", categories, [browse]() { browse("_all", 1); });
	const char* names[] = { "Games", "Emulators", "Tools", "vWii" };
	const char* values[] = { "game", "emu", "tool", "_all" };
	const int colors[] = { 0x1d4ed8, 0x0c3a85, 0x172554, 0x243f8f };
	for (int i = 0; i < 4; i++)
	{
		auto tile = Ui::box<Ui::Tap>(this, 32 + i * 308, categories + 68, 292, 96, colors[i], 20);
		tile->tag = TAG_APP_CARD;
		Ui::label(tile, names[i], 22, &Ui::white, 22, 20);
		tile->touchable = true;
		std::string value = values[i];
		tile->action = [browse, value, i]() { browse(value, i == 3 ? 2 : 1); };
		focusable.push_back(tile);
	}

	int tools = categories + 68 + 122;
	section("Handy tools", tools, [browse]() { browse("tool", 1); });
	row("tool", tools + 68);
	contentBottom = tools + 68 + 250;
}

void AppList::buildGrid(std::vector<Package>& packages, int top)
{
	int count = 0;
	std::string wanted = sidebar->curCategory == TAB_SEARCH ? "_all" : browseCategory;
	for (auto& package : packages)
	{
		if (wanted == "_all" ? package.getCategory() == "theme" : shortCategory(package) != wanted)
			continue;
		addCard(package, 32 + (count % 4) * 308, top + (count / 4) * 244, 292, false);
		count++;
	}
	totalCount = count;
	contentBottom = top + ((count + 3) / 4) * 244 + 16;
}

void AppList::buildLibrary(std::vector<Package>& packages)
{
	for (int i = 0; i < 2; i++)
		addPill(this, i ? "Updates" : "Installed", 990 + i * 138, 96, i ? 124 : 130, (i == 1) == showUpdates ? Ui::BLUE : Ui::CHIP, [this, i]() {
			showUpdates = i == 1;
			y = 0;
			needsUpdate = true;
		})->tag = TAG_APP_CARD;

	std::error_code spaceError;
	auto space = std::filesystem::space(".", spaceError);
	if (!spaceError && space.available > 0 && space.available != static_cast<std::uintmax_t>(-1))
		Ui::label(this, std::to_string(space.available / 1048576) + " MB free on SD card", 18, &Ui::muted, 240, 112)->tag = TAG_APP_CARD;

	int ry = 164;
	for (auto& package : packages)
	{
		int status = package.getStatus();
		if (showUpdates ? status != UPDATE : status == GET) continue;

		auto rowBox = Ui::box(this, 32, ry, SCREEN_WIDTH - 64, 92, Ui::CARD, 20);
		rowBox->tag = TAG_APP_CARD;
		appArt(rowBox, package, 18, 14, 88, 64);
		auto name = Ui::label(rowBox, package.getTitle(), 20, &Ui::white, 124, 18);
		Ui::fit(name, package.getTitle(), 700);
		Ui::label(rowBox, appKind(package) + " · v" + package.getVersion() + " · " + package.getHumanExtractedSize() + (status == UPDATE ? " · Update available" : ""), 15, &Ui::muted, 124, 52);

		auto card = createNode<AppCard>(package, this, 0, false);
		card->tag = TAG_APP_CARD;
		card->hide();
		bool update = status == UPDATE;
		addPill(rowBox, update ? "Update" : "Open", 950, 20, 110, Ui::BLUE, [this, card, update]() {
			if (update)
			{
				card->download();
				return;
			}
			auto details = std::make_unique<AppDetails>(*card->package, this, card);
			auto ptr = details.get();
			RootDisplay::pushScreen(std::move(details));
			ptr->launch();
		});
		addPill(rowBox, "Remove", 1078, 20, 120, Ui::CHIP, [this, card]() {
			auto details = std::make_unique<AppDetails>(*card->package, this, card);
			auto ptr = details.get();
			RootDisplay::pushScreen(std::move(details));
			ptr->removePackage();
		});
		ry += 106;
	}
	if (!showUpdates)
		for (auto& mod : Mods::listInstalled())
		{
			auto rowBox = Ui::box(this, 32, ry, SCREEN_WIDTH - 64, 92, Ui::CARD, 20);
			rowBox->tag = TAG_APP_CARD;
			auto name = Ui::label(rowBox, mod.title, 20, &Ui::white, 124, 18);
			Ui::fit(name, mod.title, 700);
			Ui::label(rowBox, "SDCafiine mod \u00b7 Installed", 15, &Ui::muted, 124, 52);
			std::string path = mod.path;
			addPill(rowBox, confirmRemove == path ? "Sure?" : "Remove", 1078, 20, 120, Ui::CHIP, [this, path]() {
				if (confirmRemove != path)
				{
					confirmRemove = path;
					needsUpdate = true;
					return;
				}
				confirmRemove = "";
				std::error_code error;
				std::filesystem::remove_all(path, error);
				needsUpdate = true;
			});
			ry += 106;
		}
	if (showUpdates && ry > 164)
		addPill(this, "Update all", 820, 96, 150, Ui::BLUE, [this]() {
			updateAll();
		})->tag = TAG_APP_CARD;
	if (ry == 164)
		Ui::label(this, showUpdates ? "Everything is up to date." : "Nothing installed yet. Find apps in Browse.", 20, &Ui::muted, 32, 180)->tag = TAG_APP_CARD;
	contentBottom = ry + 16;
}

void AppList::updateAll()
{
	notice = "Updating your apps. This can take a while, don't turn off your Wii U.";
	needsUpdate = true;
	RootDisplay::deferAction([this]() {
		update();
		RootDisplay::mainDisplay->render(NULL);

		// collect names first, since installing refreshes the package list
		std::vector<std::string> names;
		for (auto& package : get->getPackages())
			// BlueStore updates itself from its own page, which restarts it safely
			if (package->getStatus() == UPDATE && package->getPackageName() != APP_SHORTNAME)
				names.push_back(package->getPackageName());

		int done = 0, failed = 0;
		for (auto& name : names)
		{
			notice = "Updating " + std::to_string(done + failed + 1) + " of " + std::to_string(names.size()) + ": " + name;
			update();
			RootDisplay::mainDisplay->render(NULL);
			for (auto& package : get->getPackages())
				if (package->getPackageName() == name)
				{
					get->install(*package) ? done++ : failed++;
					break;
				}
		}

		notice = std::to_string(done) + " updated" + (failed ? ", " + std::to_string(failed) + " failed. Try those again." : ".");
		needsUpdate = true;
	});
}

void AppList::loadMods()
{
	modMessage = "Loading from GameBanana...";
	needsUpdate = true;
	RootDisplay::deferAction([this]() {
		// draw the message before the download holds up the screen
		update();
		RootDisplay::mainDisplay->render(NULL);

		const Mods::Game* game = Mods::findGame(modGame);
		if (game && Mods::load(*game, modPage + 1, mods, modsMore))
		{
			modPage++;
			modMessage = "";
		}
		else
			modMessage = "Couldn't reach GameBanana. Try again.";
		needsUpdate = true;
	});
}

void AppList::buildMods()
{
	auto button = [this](const std::string& name, int x, int top, int w, decltype(Ui::BLUE) color, std::function<void()> action) {
		addPill(this, name, x, top, w, color, action)->tag = TAG_APP_CARD;
	};
	Mods::loadGames();

	// first screen: a card for each game, like the app cards
	if (modGame.empty())
	{
		int i = 0;
		for (auto& g : Mods::GAMES)
		{
			auto card = Ui::box(this, 32 + (i % 4) * 308, 160 + (i / 4) * 246, 292, 230, Ui::CARD, 20);
			card->tag = TAG_APP_CARD;
			auto art = card->createNode<NetImageElement>(g.icon.c_str(),
				[]() { return new ImageElement(RAMFS "res/default.png"); });
			art->resize(268, 125);
			art->setScaleMode(SCALE_PROPORTIONAL_WITH_BG);
			art->position(12, 12);
			auto name = Ui::label(card, g.name, 18, &Ui::white, 14, 148);
			Ui::fit(name, g.name, 264);
			std::string key = g.key;
			addPill(card, "Browse mods", 12, 178, 268, Ui::BLUE, [this, key]() {
				modGame = key;
				mods.clear();
				modPage = 0;
				modsMore = false;
				y = 0;
				loadMods();
			});
			i++;
		}
		contentBottom = 160 + ((i + 3) / 4) * 246 + 16;
		return;
	}

	button("All games", 32, 152, 170, Ui::CHIP, [this]() {
		modGame = "";
		modMessage = "";
		y = 0;
		needsUpdate = true;
	});
	std::string note = !modMessage.empty() ? modMessage : std::string(Mods::findGame(modGame)->name) + " mods from GameBanana. Needs SDCafiine.";
	Ui::label(this, note, 18, &Ui::muted, 226, 162)->tag = TAG_APP_CARD;
	const int firstRow = 220;

	int count = 0;
	const int region = Mods::detectRegion(*Mods::findGame(modGame));
	for (auto& mod : mods)
	{
		bool have = Mods::installed(mod);

		auto card = Ui::box(this, 32 + (count % 4) * 308, firstRow + (count / 4) * 306, 292, 290, Ui::CARD, 20);
		card->tag = TAG_APP_CARD;
		auto art = card->createNode<NetImageElement>(mod.icon.c_str(),
			[]() { return new ImageElement(RAMFS "res/default.png"); });
		art->resize(268, 150);
		art->setScaleMode(SCALE_PROPORTIONAL_WITH_BG);
		art->position(12, 12);
		auto name = Ui::label(card, mod.title, 18, &Ui::white, 14, 170);
		Ui::fit(name, mod.title, 264);
		std::string sub = mod.author + (region < 0 ? "" : std::string(" \u00b7 ") + Mods::REGIONS[region]);
		auto info = Ui::label(card, sub, 14, &Ui::muted, 14, 196);
		Ui::fit(info, sub, 264);

		std::string action = have ? (confirmRemove == mod.id ? "Press again" : "Remove") : region < 0 ? "Game not found" : "Install";
		Mods::Mod copy = mod;
		addPill(card, action, 12, 226, 268, have ? Ui::CHIP : Ui::BLUE, [this, copy, have, region]() {
			if (have && confirmRemove != copy.id)
				confirmRemove = copy.id;
			else if (have)
				modMessage = Mods::remove(copy);
			else if (region < 0)
				modMessage = "Install " + std::string(Mods::findGame(copy.game)->name) + " (or insert its disc) first.";
			else
			{
				modMessage = "Downloading " + copy.title + "... please wait.";
				needsUpdate = true;
				RootDisplay::deferAction([this, copy, region]() {
					RootDisplay::mainDisplay->render(NULL);
					modMessage = Mods::install(copy, region);
					needsUpdate = true;
				});
				return;
			}
			needsUpdate = true;
		});
		count++;
	}
	int end = firstRow + ((count + 3) / 4) * 306;
	if (modsMore || modPage == 0)
		button(modPage ? "Load more" : "Try again", 490, end, 300, Ui::BLUE, [this]() {
			loadMods();
		});
	contentBottom = end + 80;
}

void AppList::buildSettings()
{
	int ry = 164;
	auto setting = [this, &ry](const std::string& title, const std::string& info, const std::string& action, std::function<void()> run) {
		auto rowBox = Ui::box(this, 32, ry, SCREEN_WIDTH - 64, 92, Ui::CARD, 20);
		rowBox->tag = TAG_APP_CARD;
		Ui::label(rowBox, title, 20, &Ui::white, 22, 18);
		Ui::label(rowBox, info, 15, &Ui::muted, 22, 52);
		if (run) addPill(rowBox, action, 1078, 20, 120, Ui::CHIP, std::move(run));
		ry += 106;
	};

	std::string lists;
	for (auto& repo : get->getRepos())
		if (repo->isEnabled())
			lists += (lists.empty() ? "" : ", ") + repo->getName();
	setting("App lists", lists, "", nullptr);

	setting("Home screen layout", "Stacked: featured apps on the TV, the rest on the GamePad", Ui::stackedHome() ? "Stacked" : "Single", [this]() {
		Ui::toggleStackedHome();
		needsUpdate = true;
	});
#if defined(MUSIC)
	setting("Sound effects", "Clicks and chimes", std::filesystem::exists(SFX_OFF_PATH) ? "Off" : "On", [this]() {
		if (std::filesystem::exists(SFX_OFF_PATH))
			std::filesystem::remove(SFX_OFF_PATH);
		else
			std::ofstream(SFX_OFF_PATH).flush();
		Ui::sfxState = -1;
		needsUpdate = true;
	});
	setting("Music", "Background music in the store", Mix_PausedMusic() ? "Off" : "On", [this]() {
		RootDisplay::deferAction([this]() { toggleAudio(); });
	});
#endif
	setting("Language and display", "Language, resolution and accent colour", "Change", []() {
		RootDisplay::pushScreen(std::make_unique<SettingsScreen>());
	});
	setting("About BlueStore", "Credits and version", "View", [this]() {
		RootDisplay::pushScreen(std::make_unique<AboutScreen>(get));
	});
	contentBottom = ry + 16;
}

void AppList::update()
{
	buildTab();

	// an error message stays on screen until it's dismissed
	if (!notice.empty())
		addPill(this, notice + "   (OK)", 140, SCREEN_HEIGHT - 80, SCREEN_WIDTH - 280, Ui::BLUE, [this]() {
			notice = "";
			needsUpdate = true;
		})->tag = TAG_APP_CARD;
}

void AppList::rememberView()
{
	static bool loaded = false;
	static std::string saved;
	const char* path = "./.get/view.txt";
	if (!loaded)
	{
		loaded = true;
		std::ifstream file(path);
		int console;
		std::string category;
		int order = -1;
		if (file >> console >> category && console >= 0 && console < 3)
		{
			if (file >> order && order >= 0 && order < TOTAL_SORTS) sortMode = order;
			platform = console;
			browseCategory = category;
		}
		saved = std::to_string(platform) + " " + browseCategory + " " + std::to_string(sortMode);
	}
	std::string now = std::to_string(platform) + " " + browseCategory + " " + std::to_string(sortMode);
	if (now != saved)
	{
		std::ofstream(path) << now;
		saved = now;
	}
}

void AppList::buildTab()
{
	needsUpdate = false;
	if (!get)
		return;

	// remove everything the last tab built
	elements.erase(
		std::remove_if(elements.begin(), elements.end(),
			[](const std::unique_ptr<Element, std::function<void(Element*)>>& elem) {
				return elem && elem->tag == TAG_APP_CARD;
			}),
		elements.end());
	focusable.clear();
	contentBottom = SCREEN_HEIGHT;

	rememberView();

	// still on the splash screen
	if (((MainDisplay*)RootDisplay::mainDisplay)->spinner)
		return;

	int tab = sidebar->curCategory;
	if (tab != TAB_HOME)
	{
		auto title = Ui::label(this, sidebar->currentCatName(), 34, &Ui::white, 32, 98);
		title->tag = TAG_APP_CARD;
	}
	if (tab == TAB_SETTINGS)
	{
		buildSettings();
		return;
	}

	if (tab == TAB_MODS)
	{
		buildMods();
		return;
	}

	auto packages = loadPackages(tab == TAB_SEARCH);
	if (tab == TAB_HOME)
		buildHome(packages);
	else if (tab == TAB_LIBRARY)
		buildLibrary(packages);
	else
	{
		int platformY = tab == TAB_SEARCH ? 220 : 96;
		int platformX = tab == TAB_SEARCH ? 32 : 950;
		const char* consoles[] = { "All", "Wii U", "vWii" };
		for (int i = 0; i < 3; i++)
			addPill(this, consoles[i], platformX + i * 100, platformY, 90, i == platform ? Ui::BLUE : Ui::CHIP, [this, i]() {
				platform = i;
				y = 0;
				needsUpdate = true;
			})->tag = TAG_APP_CARD;

		if (tab == TAB_BROWSE)
		{
			const char* names[] = { "Everything", "Games", "Emulators", "Tools", "Media" };
			const char* values[] = { "_all", "game", "emu", "tool", "media" };
			for (int i = 0; i < 5; i++)
			{
				std::string value = values[i];
				addPill(this, names[i], 32 + i * 142, 162, 130, value == browseCategory ? Ui::BLUE : Ui::CHIP, [this, value]() {
					browseCategory = value;
					y = 0;
					needsUpdate = true;
				})->tag = TAG_APP_CARD;
			}
			buildGrid(packages, 232);

			static const char* sorts[] = { "Default", "Popular", "A to Z", "Largest", "Shuffled" };
			addPill(this, std::string("Sort: ") + sorts[sortMode % TOTAL_SORTS], 900, 162, 220, Ui::CHIP, [this]() {
				y = 0;
				sortMode = (sortMode + 1) % TOTAL_SORTS;
				needsUpdate = true;
			})->tag = TAG_APP_CARD;
			Ui::label(this, std::to_string(totalCount) + (totalCount == 1 ? " app" : " apps"), 18, &Ui::muted, 240, 112)->tag = TAG_APP_CARD;

			std::vector<std::string> shown;
			for (auto& package : packages)
				if (browseCategory == "_all" ? package.getCategory() != "theme" : shortCategory(package) == browseCategory)
					shown.push_back(package.getPackageName());
			if (!shown.empty())
				addPill(this, "Random", 1132, 162, 116, Ui::CHIP, [this, shown]() {
					std::string pick = shown[randDevice() % shown.size()];
					RootDisplay::deferAction([this, pick]() {
					for (auto& package : loadPackages(false))
						if (package.getPackageName() == pick)
						{
							auto card = createNode<AppCard>(package, this, 0, false);
							card->tag = TAG_APP_CARD;
							card->hide();
							auto details = std::make_unique<AppDetails>(*card->package, this, card);
							auto ptr = details.get();
							RootDisplay::pushScreen(std::move(details));
							ptr->launch();
							break;
						}
					});
				})->tag = TAG_APP_CARD;
			else
				addPill(this, "Nothing here. Show everything", 440, 260, 400, Ui::BLUE, [this]() {
					browseCategory = "_all";
					platform = 0;
					needsUpdate = true;
				})->tag = TAG_APP_CARD;
		}
		else
		{
			auto field = Ui::box<Ui::Tap>(this, 32, 152, SCREEN_WIDTH - 64, 56, Ui::CARD, 28);
			field->tag = TAG_APP_CARD;
			field->touchable = true;
			field->action = std::bind(&AppList::toggleKeyboard, this);
			focusable.insert(focusable.begin(), field);
			bool empty = sidebar->searchQuery.empty();
			Ui::label(field, empty ? "Tap or press A to type" : sidebar->searchQuery, 20, empty ? &Ui::muted : &Ui::white, 24, 15);
			if (!keyboardProblem.empty())
				Ui::label(this, keyboardProblem, 15, &Ui::muted, 340, 236)->tag = TAG_APP_CARD;
			buildGrid(packages, 290);
			if (!empty)
			{
				Ui::label(this, std::to_string(totalCount) + (totalCount == 1 ? " result" : " results"), 18, &Ui::muted, 200, 112)->tag = TAG_APP_CARD;
				addPill(this, "Clear search", 1068, 96, 180, Ui::CHIP, [this]() {
					sidebar->searchQuery = "";
					y = 0;
					needsUpdate = true;
				})->tag = TAG_APP_CARD;
			}
		}
	}

	if (!keyboard->hidden)
		keyboard->moveToFront();
}

void AppList::reorient()
{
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
	if (sidebar->curCategory != TAB_SEARCH)
		return;

#if defined(__WIIU__)
	// the console's own keyboard
	sidebar->searchQuery = "";
	y = 0;
	needsUpdate = true;
	wiiuTyping = SDL_GetTicks();
	wiiuSeen = false;
	SDL_SetHint(SDL_HINT_ENABLE_SCREEN_KEYBOARD, "1");
	auto window = RootDisplay::mainDisplay->window;
	SDL_RaiseWindow(window);
	SDL_SetWindowInputFocus(window);
	SDL_StopTextInput();
	SDL_StartTextInput();
#else
	keyboard->hidden ? showBackupKeyboard() : keyboard->hide();
	needsRedraw = true;
#endif
}

void AppList::showBackupKeyboard()
{
	y = 0;
	keyboard->position(240, 417);
	keyboard->unhide();
	keyboard->moveToFront();
}

void AppList::launchSettings()
{
	RootDisplay::pushScreen(std::make_unique<SettingsScreen>());
}
