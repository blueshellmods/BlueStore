#include "AppCard.hpp"
#include "AppDetails.hpp"
#include "AppList.hpp"
#include "Ui.hpp"

NetImageElement* appArt(Element* parent, const Package& package, int x, int y, int w, int h)
{
	auto art = parent->createNode<NetImageElement>(package.getIconUrl().c_str(),
		[]() { return new ImageElement(RAMFS "res/default.png"); });
	art->resize(w, h);
	art->setScaleMode(SCALE_PROPORTIONAL_WITH_BG);
	art->position(x, y);
	return art;
}

std::string appKind(const Package& package)
{
	std::string cat = package.getCategory();
	std::string kind = cat == "emu" || cat == "emulators" ? "Emulator"
		: cat == "tool" || cat == "utilities" ? "Tool"
		: cat == "game" || cat == "games" || cat == "demos" ? "Game"
		: cat == "media" ? "Media" : cat == "mod" ? "Mod" : "App";
	return kind;
}

static bool isVwii(const Package& p)
{
	return p.getIconUrl().find("oscwii") != std::string::npos;
}

AppCard::AppCard(Package& package, AppList* list, int w, bool getButton)
	: package(std::make_shared<Package>(package))
	, list(list)
{
	width = w;
	height = getButton ? 225 : 228;
	hasBackground = true;
	backgroundColor = fromRGB(0x1c, 0x1d, 0x22);
	backgroundOpacity = 0xff;
	cornerRadius = 20;
	touchable = true;
	action = std::bind(&AppCard::displaySubscreen, this);

	art = appArt(this, package, 12, 12, w - 24, getButton ? 148 : 140);

	int textWidth = getButton ? w - 100 : w - 28;
	int textY = getButton ? 170 : 162;
	auto name = Ui::label(this, package.getTitle(), 18, &Ui::white, 14, textY);
	Ui::fit(name, package.getTitle(), textWidth);
	std::string sub = appKind(package) + (getButton ? "" : isVwii(package) ? " · vWii" : " · Wii U");
	Ui::label(this, sub, 14, &Ui::muted, 14, textY + 27);

	if (getButton)
	{
		int status = package.getStatus();
		std::string text = status == INSTALLED ? "View" : status == UPDATE ? "Update" : "Get";
		button = Ui::pill(this, text, w - 80, 172, 68, 42, Ui::BLUE, [this, status]() {
			if (status == INSTALLED) displaySubscreen();
			else download();
		});
	}
}

bool AppCard::process(InputEvents* event)
{
	// taps on the button belong to the button, not the whole card
	if (button && event->isTouch() && parent)
	{
		recalcPosition(parent);
		button->recalcPosition(this);
		if (event->touchIn(button->xAbs, button->yAbs, button->width, button->height))
			return button->process(event);
	}
	return Element::process(event);
}

void AppCard::render(Element* parent)
{
	// don't spend time drawing cards that are off the screen
	recalcPosition(parent);
	if (yAbs > SCREEN_HEIGHT || yAbs + height < 0)
	{
		if (button) button->recalcPosition(this); // the cursor still needs to know where it is
		return;
	}

	Ui::ease(zoom, (Ui::focused == this || elasticCounter > NO_HIGHLIGHT) ? 8.0f : 0.0f, Ui::frameTime(last));
	int g = (int)zoom;
	int artW = art->width, artH = art->height;
	x -= g; y -= g; width += g * 2; height += g * 2;
	art->resize(artW + g * 2, artH + g);
	for (auto& child : elements)
		if (child.get() != art) child->y += g;
	if (button) button->x += g * 2;

	// the list draws its own focus ring
	int counter = elasticCounter;
	elasticCounter = NO_HIGHLIGHT;
	Element::render(parent);
	elasticCounter = counter;

	if (button) button->x -= g * 2;
	for (auto& child : elements)
		if (child.get() != art) child->y -= g;
	art->resize(artW, artH);
	x += g; y += g; width -= g * 2; height -= g * 2;
}

void AppCard::displaySubscreen()
{
	Ui::sfx("select");
	if (list)
		RootDisplay::pushScreen(std::make_unique<AppDetails>(*package, list, this));
}

void AppCard::download()
{
	if (!list) return;
	auto details = std::make_unique<AppDetails>(*package, list, this);
	auto ptr = details.get();
	RootDisplay::pushScreen(std::move(details));
	ptr->proceed();
}
