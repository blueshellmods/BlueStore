#include <filesystem>
#include "VWii.hpp"
#include <fstream>
#include <sstream>

#if defined(SWITCH)
#include <switch.h>
#endif

#if defined(__WIIU__)
#include "../libs/librpxloader/include/rpxloader/rpxloader.h"
#endif

#include "../libs/get/src/Get.hpp"
#include "../libs/get/src/Utils.hpp"

#include "../libs/chesto/src/RootDisplay.hpp"

#include "AppDetails.hpp"
#include "AppList.hpp"
#include "Feedback.hpp"
#include "ProgressScreen.hpp"
#include "ThemeManager.hpp"
#include "MainDisplay.hpp"
#include "Ui.hpp"
#include "main.hpp"

int AppDetails::lastFrameTime = 99;

AppDetails::AppDetails(Package& package, AppList* appList, AppCard* appCard)
	: package(std::make_shared<Package>(package))
	// vWii apps install and track through their own list
	, get(package.getIconUrl().find("oscwii") != std::string::npos ? vwiiStore().get.get() : appList->get)
	, appList(appList)
	, appCard(appCard)
{
	width = SCREEN_WIDTH;
	height = SCREEN_HEIGHT;
	
	rebuildUI();
}

void AppDetails::rebuildUI()
{
	removeAll();
	start = nullptr;
	errorText = nullptr;
	fadeStart = SDL_GetTicks();

	Ui::pill(this, "‹ Back  (B)", 32, 96, 128, 48, Ui::CHIP, std::bind(&AppDetails::back, this));
	auto backKey = createNode<Button>(" ", B_BUTTON, true, 10);
	backKey->action = std::bind(&AppDetails::back, this);
	backKey->position(-500, -500);

	auto art = Ui::box(this, 32, 160, 262, 202, Ui::NAVY, 18);
	appArt(art, *package, 8, 8, 246, 186);

	auto name = Ui::label(this, package->getTitle(), 44, &Ui::white, 322, 186);
	Ui::fit(name, package->getTitle(), 900);
	bool vwii = package->getIconUrl().find("oscwii") != std::string::npos;
	Ui::label(this, package->getAuthor() + " · " + appKind(*package) + (vwii ? " · vWii" : " · Wii U"), 18, &Ui::muted, 322, 248);

	int status = package->getStatus();
	int bx = 322;
	// a button that also has a controller shortcut
	auto addButton = [this, &bx](const std::string& text, int key, int color, std::function<void()> action) {
		Ui::pill(this, text, bx, 288, 140, 50, color, action);
		auto shortcut = createNode<Button>(" ", key, true, 10);
		shortcut->action = action;
		shortcut->position(-500, -500); // off screen: only the button press is used
		bx += 156;
	};
	if (status != INSTALLED)
		addButton(getAction(package.get()), A_BUTTON, Ui::BLUE, std::bind(&AppDetails::proceed, this));
	if (status != GET && package->getBinary() != "none")
	{
		canLaunch = true;
		addButton("Open", START_BUTTON, status == INSTALLED ? Ui::BLUE : Ui::CHIP, std::bind(&AppDetails::launch, this));
	}
	if (status != GET)
		addButton(i18n("details.remove"), X_BUTTON, Ui::CHIP, std::bind(&AppDetails::removePackage, this));

	std::string about = package->getLongDescription().empty() ? package->getShortDescription() : package->getLongDescription();
	for (size_t at; (at = about.find("\\n")) != std::string::npos;)
		about.replace(at, 2, "\n");
	if (about.size() > 420)
	{
		size_t cut = 420;
		while (cut > 0 && (about[cut] & 0xC0) == 0x80) cut--;
		about = about.substr(0, cut) + "...";
	}
	auto aboutBox = Ui::box(this, 32, 394, 784, 300, Ui::CARD, 24);
	Ui::label(aboutBox, "About", 22, &Ui::white, 24, 22);
	Ui::label(aboutBox, about, 17, &Ui::muted, 24, 64, 736);

	auto info = Ui::box(this, 832, 376, 416, 150, Ui::CARD, 24);
	Ui::label(info, "Version " + package->getVersion(), 18, &Ui::white, 24, 22);
	Ui::label(info, "Size " + package->getHumanDownloadSize(), 18, &Ui::white, 24, 58);
	Ui::label(info, "Updated " + std::string(i18n_date(package->getUpdatedAtTimestamp())), 18, &Ui::white, 24, 94);
}

void AppDetails::removePackage()
{
	if (operating) return;
	get->remove(*package);
	auto* list = appList;
	RootDisplay::popScreen();
	if (list)
		RootDisplay::deferAction([list]() { list->update(); });
}

AppDetails::~AppDetails()
{
}

std::string AppDetails::getPackageDetails(Package* package)
{
	// lots of details that we know about the package
	std::stringstream more_details;
	more_details << i18n("details.title") << " " << package->getTitle() << "\n"
				 << package->getShortDescription() << "\n\n"
				 << i18n("details.author") << " " << package->getAuthor() << "\n"
				 << i18n("details.version") << " " << package->getVersion() << "\n"
				 << i18n("details.license") << " " << package->getLicense() << "\n\n"
				 << i18n("details.package") << " " << package->getPackageName() << "\n";

	auto downloadsCount = package->getDownloadCount();
	if (downloadsCount > 0)
	{
		// only show download count if it's not 0
		more_details << i18n("details.downloads") << " " << i18n_number(package->getDownloadCount()) << "\n";
	}
	more_details << i18n("details.updated") << " " << i18n_date(package->getUpdatedAtTimestamp()) << "\n\n"
				 << i18n("details.size") << " " << package->getHumanDownloadSize() << "\n";

	auto extractedSize = package->getExtractedSize();
	if (extractedSize > 0)
	{
		printf("Extracted size: %d\n", extractedSize);
		more_details << i18n("details.installsize") << " " << package->getHumanExtractedSize() << "\n";
	}
	return more_details.str();
}


std::string AppDetails::getAction(Package* package)
{
	switch (package->getStatus())
	{
	case GET:
		return i18n("details.download");
	case UPDATE:
		return i18n("details.update");
	case INSTALLED:
		return i18n("details.remove");
	case LOCAL:
		return i18n("details.reinstall");
	default:
		break;
	}
	return "?";
}

void AppDetails::proceed()
{
	if (this->operating) return;

	if (package->getStatus() != INSTALLED)
	{
		std::error_code error;
		auto space = std::filesystem::space(".", error);
		// sizes are in KB; the zip and its contents are both on the card for a moment
		auto needed = (static_cast<std::uintmax_t>(package->getDownloadSize()) + package->getExtractedSize()) * 1024;
		if (!error && space.available > 0 && space.available < needed && appList)
		{
			Ui::sfx("error");
			appList->notice = "Not enough SD card space. Free about " + std::to_string((needed - space.available) / 1048576 + 1) + " MB and try again.";
			appList->y = 0;
			appList->needsUpdate = true;
			RootDisplay::popScreen();
			return;
		}
	}

	// check for an existing partial download if installing/updating
	bool isInstalling = package->getStatus() != INSTALLED;
	if (isInstalling) {
		int partialPercent = package->hasPartialDownload(get->mTmp_path);
		// only show resume prompt if we have a meaningful amount downloaded (> 0%)
		if (partialPercent > 0) {
			showResumePrompt(partialPercent);
			return;
		}
	}

	// no partial download, proceed normally
	startInstallOrRemove(false);
}

void AppDetails::showResumePrompt(int percentComplete)
{
	std::vector<std::pair<std::string, std::string>> choices;
	
	std::stringstream resumeText;
	resumeText << i18n("details.resume") << " (" << percentComplete << "%)";
	choices.push_back({"resume", resumeText.str()});
	choices.push_back({"restart", i18n("details.restart")});
	
	auto resumePrompt = std::make_unique<DropDownChoices>(
		choices,
		[this](std::string choice) {			
			printf("DropDown callback invoked: choice=%s, this=%p, appList=%p\n", 
				choice.c_str(), this, this->appList);
			
			bool shouldResume = (choice == "resume");
			this->startInstallOrRemove(shouldResume);
		},
		true, // isDarkMode, TODO: match current theme
		i18n("details.resume.prompt") // Header text
	);
	
	RootDisplay::pushScreen(std::move(resumePrompt));
}

void AppDetails::startInstallOrRemove(bool resume)
{
	if (this->operating) return;

	this->operating = true;

	get->resetCancellation();

	printf("AppDetails::proceed: Creating and pushing ProgressScreen\n");
	std::string operation = package->getStatus() == INSTALLED ? i18n("details.remove.verb") : i18n("details.install.verb");
	
	// get partial download percentage if resuming
	double partialPercent = 0.0;
	if (resume) {
		int partial = package->hasPartialDownload(get->mTmp_path);
		if (partial > 0) {
			partialPercent = (double)partial;
		}
	}
	
	auto progressScreen = std::make_unique<ProgressScreen>(package, operation, partialPercent);
	
	progressScreen->setCancelCallback([this]() {
		this->operating = false;
		get->cancelCurrentOperation();
		printf("User cancelled operation\n");
	});
	
	RootDisplay::pushScreen(std::move(progressScreen));	
	printf("AppDetails::proceed: ProgressScreen pushed, topScreen = %p\n", RootDisplay::topScreen());

	// setup progress bar callback (signature depends on curl version)
	networking_callback = AppDetails::updateCurrentlyDisplayedPopup;
	networking_callback_data = (void*)get; // uses Get instance to check for cancellation
	libget_status_callback = AppDetails::updatePopupStatus;

	// if we're installing ourselves, we need to quit after on switch
	preInstallHook();

	bool failed = false;

	// install or remove this package based on the package status
	if (this->package->getStatus() == INSTALLED)
		get->remove(*package);
	else
	{
		failed = !get->install(*package, resume);
		// save the icon to the SD card, for offline use
		// TODO: save directly from the texture cache instead of a new network call
		auto iconSavePath = std::string(get->mPkg_path) + "/" + package->getPackageName() + "/icon.png";
		
		std::string iconData;
		if (!failed && downloadFileToMemory(package->getIconUrl().c_str(), &iconData)) {
			std::ofstream iconFile(iconSavePath, std::ios::binary);
			if (iconFile.is_open()) {
				iconFile.write(iconData.c_str(), iconData.size());
				iconFile.close();
			}
		}
	}

	postInstallHook();

		// check if operation was cancelled, if so, user already popped ProgressScreen
	if (get->isCancelled()) {
		printf("Operation was cancelled, not popping screens\n");
		this->operating = false;
		return;
	}

	Ui::sfx(failed ? "error" : "done");
	auto* appListPtr = this->appList;
	if (failed && appListPtr)
	{
		appListPtr->notice = "Couldn't download " + package->getTitle() + ". Check your connection and try again.";
		appListPtr->y = 0;
	}
	
	// pop two screens to dismiss progress + appdetails
	// (these calls are deferred, so appListPtr is still valid)
	RootDisplay::popScreen();
	RootDisplay::popScreen();
	
	// also, force update the main app list (also deferred)
	if (appListPtr) {
		RootDisplay::deferAction([appListPtr]() {
			printf("Updating app list after install/remove completion\n");
			appListPtr->update();
		});
	}
}

void AppDetails::launch()
{
	if (!this->canLaunch) return;

	std::string path = std::string(ROOT_PATH) + (package->getBinary().c_str() + 1);
	printf("Launch path: %s\n", path.c_str());

	FILE* file;
	bool successLaunch = false;

	if (package->getCategory() == "theme")
	{
		auto installer = get->lookup("NXthemes_Installer"); // This should probably be more dynamic in future, e.g. std::vector<Package*> Get::find_functionality("theme_installer")
		if (installer && installer->getStatus() != GET)
		{
			path = std::string(ROOT_PATH) + (installer->getBinary().c_str() + 1);
			successLaunch = this->themeInstall(path.data());
		}
		else
		{
			successLaunch = true;
			this->getSupported();
		}
	}
	else
	{
		// Final check if path actually exists
		if ((file = fopen(path.c_str(), "r")))
		{
			fclose(file);
			printf("Path OK, Launching...\n");
			successLaunch = this->launchFile(path.data(), path.data());
		}
		else
			successLaunch = false;
	}

	if (!successLaunch)
	{
		Ui::sfx("error");
		// printf("Failed to launch.");
		auto errText = std::make_unique<TextElement>(i18n("errors.applaunch"), 24, &red, false, 300);
	errorText = errText.get();
	errorText->position(832, 560);
	super::addNode(std::move(errText));
	this->canLaunch = false;
	}
}

void AppDetails::getSupported()
{
	auto installer = get->lookup("NXthemes_Installer");
	if (installer)
		RootDisplay::pushScreen(std::make_unique<AppDetails>(installer.value(), appList));
}

void AppDetails::back()
{
	if (this->operating) return;

	Ui::sfx("back");
	RootDisplay::popScreen();
}

void AppDetails::moreByAuthor()
{
	const char* author = this->package->getAuthor().c_str();
	appList->sidebar->searchQuery = std::string(author);
	appList->sidebar->curCategory = TAB_SEARCH;
	appList->update();
	appList->y = 0;
	appList->keyboard->hidden = true;
	RootDisplay::popScreen();
}

void AppDetails::leaveFeedback()
{
	RootDisplay::pushScreen(std::make_unique<Feedback>(*(this->package)));
}

bool AppDetails::process(InputEvents* event)
{
	if (event->isTouchDown())
		this->dragging = true;

	if (this->operating) return false;

	return super::process(event);
}

void AppDetails::preInstallHook()
{
// if on wii u and installing ourselves, we need to unmount our WUHB and exit after
#if defined(__WIIU__)
	if (this->package->getPackageName() == APP_SHORTNAME)
	{
		RPXLoaderStatus ret = RPXLoader_InitLibrary();
		if (ret == RPX_LOADER_RESULT_SUCCESS)
		{
			// unmount ourselves
			RPXLoader_UnmountCurrentRunningBundle();
		}
	}
#endif
}

bool AppDetails::themeInstall(char* installerPath)
{
	std::string ManifestPathInternal = "manifest.install";
	std::string ManifestPath = get->mPkg_path + this->package->getPackageName() + "/" + ManifestPathInternal;

	std::vector<std::string> themePaths;

	if (!package->manifest.isValid())
	{
		package->manifest = Manifest(ManifestPath, ROOT_PATH);
	}

	if (package->manifest.isValid())
	{
		auto entries = package->manifest.getEntries();
		for (size_t i = 0; i <= entries.size() - 1; i++)
		{
			if (entries[i].operation == MUPDATE && entries[i].extension == "nxtheme")
			{
				printf("Found nxtheme\n");
				themePaths.push_back(entries[i].path);
			}
		}
	}
	else
	{
		printf("--> ERROR: no manifest found/manifest invalid at %s\n", ManifestPath.c_str());
		return false;
	}

	std::string themeArg = "installtheme=";
	for (int i = 0; i < (int)themePaths.size(); i++)
	{
		if (i == (int)themePaths.size() - 1)
		{
			themeArg += themePaths[i];
		}
		else
		{
			themeArg += themePaths[i];
			themeArg += ",";
		}
	}
	printf("Theme Install: %s\n", themeArg.c_str());
	size_t index = 0;
	while (true)
	{
		index = themeArg.find(" ", index);
		if (index == std::string::npos) break;
		themeArg.replace(index, 1, "(_)");
	}
	std::string args = std::string(installerPath) + " " + (themeArg.c_str() + 1);

	return this->launchFile(installerPath, args.data());
}

bool AppDetails::launchFile(char* path, char* context)
{
#if defined(SWITCH)
	// If setnexload works without problems, quit to make loader open next nro
	if (R_SUCCEEDED(envSetNextLoad(path, context)))
	{
		RootDisplay::mainDisplay->requestQuit();
		return true;
	}
#elif defined(__WIIU__)
	(void)context; // unused on wii u
	RPXLoaderStatus ret = RPXLoader_InitLibrary();
	if (ret == RPX_LOADER_RESULT_SUCCESS)
	{
		return RPXLoader_LaunchHomebrew(path) == RPX_LOADER_RESULT_SUCCESS;
	}
#else
	(void)context; // unused on other platforms
#endif
	printf("Would have launched %s, but not implemented on this platform\n", path);
	return false;
}

void AppDetails::postInstallHook()
{
	printf("postInstallHook: Clearing networking callbacks\n");
	networking_callback = nullptr;
	networking_callback_data = nullptr;
	libget_status_callback = nullptr;

	if (quitAfterInstall)
	{
		RootDisplay::mainDisplay->requestQuit();
	}
}

void AppDetails::render(Element* parent)
{
	if (this->parent == NULL)
		this->parent = parent;

	Ui::drawBackdrop();
	super::render(parent);
	Uint32 age = SDL_GetTicks() - fadeStart;
	if (age < 220)
		Ui::drawBackdrop(255 - (int)(age * 255 / 220), 76);
	appList->sidebar->render(this);
}

int AppDetails::updatePopupStatus(int status, int num, int num_total)
{
	// get the top screen which should be ProgressScreen during install/remove
	// TODO: verify this?
	ProgressScreen* progressScreen = dynamic_cast<ProgressScreen*>(RootDisplay::topScreen());
	
	if (progressScreen == nullptr)
		return 0;

	if (status < 0 || status >= 6)
		return 0;

	// hide cancel button when we're no longer in the downloading phase
	if (status != 0) {
		progressScreen->hideCancelButton();
	}

	std::string statuses[6] = {
		i18n("details.download.verb") + " ",
		i18n("details.install.verb") + " ",
		i18n("details.remove.verb") + " ",
		i18n("details.reloading"),
		i18n("details.syncing") + " ",
		i18n("details.analyzing") + " "
	};

	std::stringstream statusText;
	statusText << statuses[status] << "...";

	if (num_total != 1)
	{
		statusText << " (" << num << "/" << num_total << ")";
	}

	progressScreen->updateProgress(progressScreen->getProgress(), statusText.str());
	return 0;
}

int AppDetails::updateCurrentlyDisplayedPopup(void* clientp, double progress)
{
	// check if user requested cancellation
	Get* get = (Get*)clientp;
	if (get && get->isCancelled()) {
		printf("Cancellation requested, aborting download\n");
		return 1; // non-zero return cancels the transfer
	}

	int now = CST_GetTicks();
	int diff = now - AppDetails::lastFrameTime;

	// don't update the GUI too frequently here, it slows down downloading
	// (never return early if it's 100% done)
	if (diff < 32 && progress != 1.0)
		return 0;

	// get ProgressScreen from the top of the screen stack
	// TODO: see above TODO again
	ProgressScreen* progressScreen = dynamic_cast<ProgressScreen*>(RootDisplay::topScreen());
	
	if (progressScreen == NULL) {
		printf("updateCurrentlyDisplayedPopup: progressScreen is NULL (topScreen = %p)\n", RootDisplay::topScreen());
		return 0;
	}

	// printf("updateCurrentlyDisplayedPopup: Updating progress to %.2f%%\n", progress * 100);
	progressScreen->updateProgress(progress, "");

	// force a render/event process, as during the sync fetch, our callback is outside of the main loop
	MainDisplay* mainDisplay = (MainDisplay*)RootDisplay::mainDisplay;
	
	auto events = std::make_unique<InputEvents>();
	auto eventsPtr = events.get();
	while (events->update())
		mainDisplay->process(eventsPtr);
	mainDisplay->render(NULL);

	AppDetails::lastFrameTime = CST_GetTicks();

	return 0;
}

