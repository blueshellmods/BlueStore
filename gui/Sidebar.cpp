#include "../libs/chesto/src/Constraint.hpp"
#include "MainDisplay.hpp"

#ifndef APP_VERSION
#define APP_VERSION "0.0.0"
#endif

// BlueStore: the categories are now a tab bar across the top of the screen
static CST_Color tabWhite = { 0xff, 0xff, 0xff, 0xff };
static CST_Color tabMuted = { 0x8d, 0x96, 0xad, 0xff };
static CST_Color tabInk = { 0x0a, 0x0d, 0x16, 0xff };

Sidebar::Sidebar()
	: ListElement()
{
	title = createNode<TextElement>("BlueStore", 28, &tabWhite);
	title->position(32, 24);

	for (int i = 0; i < TOTAL_CATS; i++)
	{
		std::string label = i == 0 ? "Home" : std::string(cat_value[i]) == "mod" ? "Mods" : i18n(cat_names[i]);
		category[i].name = createNode<TextElement>(label.c_str(), 17, &tabMuted);
		category[i].activeName = createNode<TextElement>(label.c_str(), 17, &tabInk);
	}

	hint = createNode<TextElement>("A  Open       X  Featured       Y  Sort       L / R  Tabs       -  Quit", 16, &tabWhite);
	hint->position(32, SCREEN_HEIGHT - 32);
}

Sidebar::~Sidebar()
{
	super::removeAll();
}

void Sidebar::addHints()
{
}

bool Sidebar::process(InputEvents* event)
{
	int next = curCategory;

	if (event->pressed(L_BUTTON))
		next = (curCategory + TOTAL_CATS - 1) % TOTAL_CATS;
	else if (event->pressed(R_BUTTON))
		next = (curCategory + 1) % TOTAL_CATS;
	else if (event->isTouchDown())
	{
		for (int i = 0; i < TOTAL_CATS; i++)
			if (event->touchIn(220 + i * 130, 16, 122, 52))
				next = i;
	}

	// the footer's Sort and Quit can be tapped too
	if (event->isTouchDown() && appList)
	{
		if (event->touchIn(270, SCREEN_HEIGHT - 42, 100, 42) && curCategory != TOTAL_CATS - 1)
		{
			appList->cycleSort();
			return true;
		}
		if (event->touchIn(500, SCREEN_HEIGHT - 42, 90, 42))
			RootDisplay::mainDisplay->requestQuit();
	}

	if (next == curCategory || !appList)
		return false;

	curCategory = next;
	appList->y = 0;
	appList->highlighted = appList->touchMode ? -1 : 0;
	appList->update();
	((MainDisplay*)RootDisplay::mainDisplay)->playSFX();
	return true;
}

void Sidebar::render(Element* parent)
{
	auto renderer = RootDisplay::renderer;
	// solid backing so scrolled tiles pass cleanly underneath
	CST_roundedBoxRGBA(renderer, 0, 0, SCREEN_WIDTH, 84, 1, 0x0a, 0x0d, 0x16, 0xf8);
	CST_roundedBoxRGBA(renderer, 0, SCREEN_HEIGHT - 42, SCREEN_WIDTH, SCREEN_HEIGHT, 1, 0x0a, 0x0d, 0x16, 0xf8);

	for (int i = 0; i < TOTAL_CATS; i++)
	{
		int tx = 220 + i * 130;
		bool active = i == curCategory;

		auto label = active ? category[i].activeName : category[i].name;
		category[i].name->hidden = active;
		category[i].activeName->hidden = !active;

		// white pill behind the open tab (drawn before its label)
		if (active)
			CST_roundedBoxRGBA(renderer, tx + 6, 22, tx + 116, 62, 20, 0xff, 0xff, 0xff, 0xff);

		int w, h;
		label->getTextureSize(&w, &h);
		label->position(tx + (122 - w) / 2, 42 - h / 2);
	}

	super::render(parent);
}

std::string Sidebar::currentCatName()
{
	if (this->curCategory >= 0 && this->curCategory < TOTAL_CATS)
		return i18n(this->cat_names[this->curCategory]);

	return std::string("?");
}

std::string Sidebar::currentCatValue()
{
	if (this->curCategory >= 0 && this->curCategory < TOTAL_CATS)
		return std::string(this->cat_value[this->curCategory]);

	return std::string("?");
}

#if defined(USE_OSC_BRANDING)
rgb getOSCCategoryColor(std::string category)
{
	if (category == "emulators")
	{
		return fromRGB(0x34, 0xED, 0x90);
	}
	else if (category == "games")
	{
		return fromRGB(0xED, 0x34, 0x9F);
	}
	else if (category == "utilities")
	{
		return fromRGB(0x34, 0xBE, 0xED);
	}
	else if (category == "media")
	{
		return fromRGB(0xff, 0xd3, 0x24);
	}
	else
	{
		return fromRGB(0xFF, 0xFF, 0xFF);
	}
}
#endif
