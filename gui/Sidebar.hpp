#include "../libs/chesto/src/ImageElement.hpp"
#include "../libs/chesto/src/ListElement.hpp"
#include "../libs/chesto/src/TextElement.hpp"

using namespace Chesto;

class AppList;

#if defined(WII) || defined(WII_MOCK)
#define USE_OSC_BRANDING 1
#endif

#if defined(USE_OSC_BRANDING)
#define TOTAL_CATS 6
#else
#define TOTAL_CATS 6
#endif

enum { TAB_HOME, TAB_BROWSE, TAB_MODS, TAB_SEARCH, TAB_LIBRARY, TAB_SETTINGS };
#pragma once

class Sidebar : public ListElement
{
public:
	Sidebar();
	~Sidebar();

	std::string currentCatName();
	std::string currentCatValue();

	void addHints();

	std::string searchQuery = "";

	AppList* appList = NULL;

	void render(Element* parent);
	bool process(InputEvents* event);

	int currentSelection = -1;

	bool showCurrentCategory = false;

	// the currently open tab
	int curCategory = TAB_HOME;

private:
	TextElement* names[TOTAL_CATS];
	ImageElement* logo;
	TextElement* clock;
	std::string clockText;
	float tabX = 0;
	Uint32 lastFrame = 0;
};

