#include "AppCard.hpp"
#include "AppList.hpp"
#include "MainDisplay.hpp"
#include "ThemeManager.hpp"

AppCard::AppCard(Package& package, AppList* list)
	: package(std::make_shared<Package>(package))
	, list(list)
{
	icon = createNode<NetImageElement>(package.getIconUrl().c_str(), [list, package]
		{
		// if the icon fails to load, and we're offline, try to use one from the cache
		auto iconSavePath = std::string(package.getIconUrl().find("oscwii") != std::string::npos ? "./.get-vwii/packages/" : list->get->mPkg_path) + "/" + package.getPackageName() + "/icon.png";

		// check if the package is installed, and if the icon file exists using stat
		struct stat buffer;
		if (package.getStatus() != GET && stat(iconSavePath.c_str(), &buffer) == 0) {
			// file exists, return the path to the icon
			auto img = new ImageElement(iconSavePath.c_str());
			img->setScaleMode(SCALE_PROPORTIONAL_WITH_BG);
			return img;
		}

		return new ImageElement(RAMFS "res/default.png"); }, !list);

	static CST_Color white = { 0xff, 0xff, 0xff, 0xff };
	static CST_Color soft = { 0x9f, 0xbc, 0xea, 0xff };
	static CST_Color navy = { 0x08, 0x18, 0x3a, 0xff };

	appname = createNode<TextElement>(package.getTitle().c_str(), 17, &white);
	fitText(appname, package.getTitle(), 320);
	author = createNode<TextElement>(package.getAuthor().c_str(), 13, &soft);
	fitText(author, package.getAuthor(), 230);

	// small rounded tag showing whether it can be downloaded, updated or is installed
	std::string state = package.statusString();
	std::string label = state == "GET" ? "Get" : state == "UPDATE" ? "Update" : state == "INSTALLED" ? "Installed" : "Local";
	pill = createNode<Element>();
	pill->width = 78;
	pill->height = 24;
	pill->hasBackground = true;
	pill->backgroundColor = state == "UPDATE" ? fromRGB(0xff, 0xd1, 0x5c)
		: state == "INSTALLED" ? fromRGB(0x7d, 0xe3, 0xa8) : fromRGB(0xff, 0xff, 0xff);
	pill->cornerRadius = 11;
	auto pillText = pill->createNode<TextElement>(label.c_str(), 13, &navy);
	pillText->position((pill->width - pillText->width) / 2, (pill->height - pillText->height) / 2);

	// fixed width+height of one app card
	this->width = 348;
	this->height = 238;

	this->touchable = true;

	// connect the action to the callback for this element, to be invoked when the touch event fires
	this->action = std::bind(&AppCard::displaySubscreen, this);

	icon->setScaleMode(SCALE_PROPORTIONAL_WITH_BG);
	icon->backgroundColor = fromRGB(0xFF, 0xFF, 0xFF);

#if defined(WII) || defined(WII_MOCK)
	icon->resize(128, 48);
	width = 170;
	height = 110;
	// on wii we'll use differently sized icons
	icon->cornerRadius = cornerRadius = 25;
	icon->setScaleMode(SCALE_PROPORTIONAL_NO_BG);
	icon->backgroundColor = fromRGB(0x67, 0x67, 0x67); // dark gray on wii, where missing background colors is common

	// set the bg color based on the category color
#if defined(USE_OSC_BRANDING)
	auto color = getOSCCategoryColor(package.getCategory());
	backgroundColor = color;
	hasBackground = true;
#endif
#elif defined(_3DS) || defined(_3DS_MOCK)
	icon->resize(ICON_SIZE, ICON_SIZE);
	this->width = 85;
#else
	icon->resize(332, 170);

	// see-through rounded tile behind each app
	hasBackground = true;
	backgroundColor = fromRGB(0x16, 0x1b, 0x29);
	backgroundOpacity = 0xff;
	cornerRadius = 18;
#endif
}

void AppCard::update()
{
	icon->position(8, 8);
	appname->position(12, icon->height + 16);
	author->position(12, icon->height + 40);
	pill->position(this->width - pill->width - 10, icon->height + 38);
}

// shortens long names so they never spill out of the card
void AppCard::fitText(TextElement* element, std::string text, int maxWidth)
{
	if (element->width <= maxWidth)
		return;

	while (!text.empty() && element->width > maxWidth)
	{
		// remove one whole character, including multi-byte ones
		while (!text.empty() && (text.back() & 0xC0) == 0x80)
			text.pop_back();
		if (!text.empty())
			text.pop_back();

		element->setText(text + "...");
		element->update();
	}
}

void AppCard::render(Element* parent)
{
	// don't spend time drawing cards that are off the screen (keeps the moving background smooth)
	recalcPosition(parent);
	if (yAbs > SCREEN_HEIGHT || yAbs + height < 0)
		return;

	// white ring around the selected card
	int counter = elasticCounter;
	if (counter > NO_HIGHLIGHT)
		elasticCounter = NO_HIGHLIGHT;
	Element::render(parent);
	elasticCounter = counter;

	if (counter > NO_HIGHLIGHT)
		for (int i = 4; i <= 6; i++) // ring sits just off the tile
			CST_roundedRectangleRGBA(getRenderer(), xAbs - i, yAbs - i, xAbs + width + i, yAbs + height + i, cornerRadius + i, 0xff, 0xff, 0xff, 0xff);
}

void AppCard::displaySubscreen()
{
	if (!list)
		return;

	// received a click on this app, push it onto the screen stack
	auto appDetails = std::make_unique<AppDetails>(*package, list, this);

	if (!list->touchMode)
		appDetails->highlighted = 0; // show cursor if we're not in touch mode

	RootDisplay::pushScreen(std::move(appDetails));
}

AppCard::~AppCard()
{
}