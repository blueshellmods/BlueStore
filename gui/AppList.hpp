#pragma once

#include "../libs/get/src/Get.hpp"

#include "../libs/chesto/src/Button.hpp"
#include "GlassKeyboard.hpp"
#include "../libs/chesto/src/ImageElement.hpp"
#include "../libs/chesto/src/ListElement.hpp"
#include "../libs/chesto/src/TextElement.hpp"

#include "AppCard.hpp"
#include "AppDetails.hpp"
#include "Sidebar.hpp"

using namespace Chesto;

#include <list>
#include <random>

#define TOTAL_SORTS 5 // alphabetical (with updates at top), downloads, last updated, size, shuffled
#define RECENT 0
#define POPULARITY 1
#define ALPHABETICAL 2
#define SIZE 3
#define RANDOM 4

#define PANE_WIDTH SCREEN_HEIGHT

#include "Mods.hpp"

class AppList : public ListElement
{
public:
	// when the system keyboard was opened, 0 while it is closed
	unsigned int wiiuTyping = 0;
	bool wiiuSeen = false; // whether the system keyboard actually appeared
	void showBackupKeyboard();
	std::string keyboardProblem; // shown on Search when the system keyboard fails
	void scrollBy(int amount);

	// 0 = All, 1 = Wii U, 2 = vWii
	int platform = 1;

	AppList(Get* get, Sidebar* sidebar);

	bool process(InputEvents* event);
	void render(Element* parent);
	void update();
	void finishInitialLoad();

	Get* get = NULL;
	Sidebar* sidebar = NULL;

	void toggleKeyboard();
	void cycleSort();
	void reorient();
	void toggleAudio();

	bool touchMode = true;
	bool needsUpdate = false;

	// the total number of apps displayed in this list
	int totalCount = 0;

	// default number of items per row TODO: save this value as config
	int R = 3;

	int sortMode = POPULARITY;
	bool useBannerIcons = true;

	void launchSettings();
	bool hideSidebar = true;
	GlassKeyboard* keyboard;

	void openTab(int tab);
	void rebuildUI();

	std::string browseCategory = "_all";
	void buildMods();
	void buildTab();
	void loadMods();
	void updateAll();
	void rememberView();
	std::string confirmRemove;
	std::string notice;
	std::vector<Mods::Mod> mods;
	bool modsMore = false;
	int modPage = 0;
	std::string modGame = "", modMessage = "";
	std::string featured = "pacmanduels"; // app in the Home showcase
	bool showUpdates = false; // which half of the Library is open

private:
	bool sortCompare(const Package& left, const Package& right);
	std::random_device randDevice;

	void keyboardInputCallback();

	enum { TAG_APP_CARD = 1 }; // everything rebuilt on each update

	std::vector<Package> loadPackages(bool searching);
	void buildHome(std::vector<Package>& packages);
	void buildGrid(std::vector<Package>& packages, int top);
	void buildLibrary(std::vector<Package>& packages);
	void buildSettings();
	Element* addPill(Element* parent, const std::string& text, int x, int y, int w, int color, std::function<void()> action);
	void addCard(Package& package, int x, int y, int w, bool getButton);
	bool moveFocus(int dx, int dy);

	// everything the controller can select on the current tab
	std::vector<Element*> focusable;
	int contentBottom = 0;

	float cursorX = 0, cursorY = 0, cursorW = 0, cursorH = 0, scrollPos = 0;
	int scrollTarget = 0;
	bool gliding = false, cursorShown = false;
	Uint32 lastFrame = 0, fadeStart = 0;

	static std::string sortingDescriptions[TOTAL_SORTS];
};
