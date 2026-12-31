#ifndef APP_CARD_H
#define APP_CARD_H

#include <memory>
#include "Ui.hpp"
#include "../libs/get/src/Package.hpp"

#include "../libs/chesto/src/RootDisplay.hpp"
#include "../libs/chesto/src/NetImageElement.hpp"

using namespace Chesto;

class AppList;

class AppCard : public Ui::Panel
{
public:
	// home cards have a Get button, the others show name and platform
	AppCard(Package& package, AppList* list, int width, bool getButton);
	bool process(InputEvents* event) override;
	void render(Element* parent) override;
	void displaySubscreen();
	// opens the details page and starts the download straight away
	void download();

	std::shared_ptr<Package> package;
	AppList* list;
	Element* button = nullptr;
	NetImageElement* art = nullptr;
	float zoom = 0;
	Uint32 last = 0;
};

NetImageElement* appArt(Element* parent, const Package& package, int x, int y, int w, int h);
std::string appKind(const Package& package);

#endif
