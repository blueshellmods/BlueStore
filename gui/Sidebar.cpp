#include "MainDisplay.hpp"
#include "Ui.hpp"
#include <ctime>

static const char* TAB_NAMES[TOTAL_CATS] = { "Home", "Browse", "Mods", "Search", "Library", "Settings" };
#define TAB_X(i) (280 + (i) * 126)

Sidebar::Sidebar()
	: ListElement()
{
	logo = createNode<ImageElement>(RAMFS "res/logo.png");
	int w = 0, h = 0;
	logo->getTextureSize(&w, &h);
	logo->resize(h > 0 ? w * 60 / h : 60, 60); // keeps the logo's shape
	logo->position(32, 8);
	for (int i = 0; i < TOTAL_CATS; i++)
		names[i] = createNode<TextElement>(TAB_NAMES[i], 18, &Ui::muted);
	clock = createNode<TextElement>("00:00", 18, &Ui::white);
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
	bool tapped = false;

	if (event->pressed(L_BUTTON))
		next = (curCategory + TOTAL_CATS - 1) % TOTAL_CATS;
	else if (event->pressed(R_BUTTON))
		next = (curCategory + 1) % TOTAL_CATS;
	else if (event->isTouchDown())
		for (int i = 0; i < TOTAL_CATS; i++)
			if (event->touchIn(TAB_X(i), 10, 122, 56))
			{
				next = i;
				tapped = true;
			}

	if (next == curCategory || !appList)
		return false;

	appList->openTab(next);
	Ui::sfx("tab");
	// tapping Search goes straight to the keyboard
	if (tapped && next == TAB_SEARCH)
		appList->toggleKeyboard();
	return true;
}

void Sidebar::render(Element* parent)
{
	Ui::fill(0, 0, SCREEN_WIDTH, 76, Ui::HEADER);

	if (tabX == 0) tabX = TAB_X(curCategory);
	Ui::ease(tabX, TAB_X(curCategory), Ui::frameTime(lastFrame));
	Ui::glossy((int)tabX + 6, 14, 110, 46, 23, true);

	for (int i = 0; i < TOTAL_CATS; i++)
	{
		bool active = i == curCategory;
		names[i]->setColor(active ? Ui::white : Ui::muted);
		names[i]->update();
		names[i]->position(TAB_X(i) + 61 - names[i]->width / 2, 37 - names[i]->height / 2);
	}

	time_t now = time(0);
	char text[8];
	strftime(text, sizeof(text), "%H:%M", localtime(&now));
	if (clockText != text)
	{
		clockText = text;
		clock->setText(clockText);
		clock->update();
	}
	clock->position(SCREEN_WIDTH - 32 - clock->width, 26);

	super::render(parent);
}

std::string Sidebar::currentCatName()
{
	return TAB_NAMES[curCategory];
}

std::string Sidebar::currentCatValue()
{
	const char* values[TOTAL_CATS] = { "_all", "_browse", "_mods", "_search", "_library", "_settings" };
	return values[curCategory];
}
