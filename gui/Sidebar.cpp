#include "../libs/chesto/src/Constraint.hpp"
#include "MainDisplay.hpp"

#ifndef APP_VERSION
#define APP_VERSION "0.0.0"
#endif

// BlueStore: the categories are now a tab bar across the top of the screen
static CST_Color tabWhite = { 0xff, 0xff, 0xff, 0xff };

Sidebar::Sidebar()
	: ListElement()
{
	title = createNode<TextElement>("BlueStore", 28, &tabWhite);
	title->position(32, 24);

	for (int i = 0; i < TOTAL_CATS; i++)
	{
		std::string label = i == 0 ? "Home" : i18n(cat_names[i]);
		category[i].name = createNode<TextElement>(label.c_str(), 17, &tabWhite);
		category[i].activeName = createNode<TextElement>(label.c_str(), 19, &tabWhite);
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
	// thin, mostly see-through bars with a hairline edge
	CST_roundedBoxRGBA(renderer, 0, 0, SCREEN_WIDTH, 84, 1, 0x06, 0x12, 0x2e, 0xff);
	CST_roundedBoxRGBA(renderer, 0, 83, SCREEN_WIDTH, 85, 1, 0x6e, 0xa8, 0xff, 0x40);
	CST_roundedBoxRGBA(renderer, 0, SCREEN_HEIGHT - 42, SCREEN_WIDTH, SCREEN_HEIGHT, 1, 0x06, 0x12, 0x2e, 0xff);

	for (int i = 0; i < TOTAL_CATS; i++)
	{
		int tx = 220 + i * 130;
		bool active = i == curCategory;

		auto label = active ? category[i].activeName : category[i].name;
		category[i].name->hidden = active;
		category[i].activeName->hidden = !active;

		int w, h;
		label->getTextureSize(&w, &h);
		label->position(tx + (122 - w) / 2, 42 - h / 2);

		// short underline marks the open tab
		if (active)
			CST_roundedBoxRGBA(renderer, tx + 41, 66, tx + 81, 71, 2, 0x5a, 0xb4, 0xff, 0xff);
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
