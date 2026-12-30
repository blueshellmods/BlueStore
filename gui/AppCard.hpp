#ifndef APP_CARD_H
#define APP_CARD_H

#include <memory>
#include "../libs/get/src/Package.hpp"

#include "../libs/chesto/src/RootDisplay.hpp"
#include "../libs/chesto/src/ImageElement.hpp"
#include "../libs/chesto/src/NetImageElement.hpp"
#include "../libs/chesto/src/TextElement.hpp"

using namespace Chesto;

class AppList;

class AppCard : public Element
{
public:
	AppCard(Package& package, AppList* list = nullptr);
	~AppCard();
	void update();
	void render(Element* parent) override;
	void displaySubscreen();

	std::shared_ptr<Package> package;
	AppList* list;

	// the number of which package this is in the list
	int index;

	// app icon
	NetImageElement* icon;

private:
	static CST_Color gray, black;

	// app name
	TextElement* appname;
	// author
	TextElement* author;
	// Get / Update / Installed tag
	Element* pill;

	static void fitText(TextElement* element, std::string text, int maxWidth);
};

#endif