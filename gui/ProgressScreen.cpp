#include "ProgressScreen.hpp"
#include "AppCard.hpp"
#include "Ui.hpp"
#include "../libs/chesto/src/Constraint.hpp"

using namespace Chesto;

ProgressScreen::ProgressScreen(std::shared_ptr<Package> pkg, std::string op, double partialDownloadPercent)
	: package(pkg), operation(std::move(op)), partialOffset(partialDownloadPercent / 100.0)
{
	rebuildUI();
}

void ProgressScreen::rebuildUI()
{
	removeAll();

	auto art = Ui::box(this, 540, 196, 200, 200, Ui::NAVY, 20);
	appArt(art, *package, 10, 10, 180, 180);

	auto title = Ui::label(this, operation + " " + package->getTitle(), 32, &Ui::white, 0, 418);
	title->position((SCREEN_WIDTH - title->width) / 2, 418);

	progressBar = createNode<ProgressBar>();
	progressBar->width = 560;
	progressBar->height = 14;
	progressBar->position(360, 478);
	progressBar->percent = progress;

	statusLabel = Ui::label(this, "0% · Keep your console on", 18, &Ui::muted, 0, 512);
	statusLabel->position((SCREEN_WIDTH - statusLabel->width) / 2, 512);

	auto cancel = [this]() {
		if (!cancelButton || cancelButton->hidden) return;
		if (cancelCallback) cancelCallback();
		// only pops ProgressScreen, not AppDetails
		RootDisplay::popScreen();
	};
	auto shortcut = createNode<Button>(" ", B_BUTTON, true, 10);
	shortcut->position(-500, -500);
	shortcut->action = cancel;
	cancelButton = shortcut;
	cancelPill = Ui::pill(this, "Cancel", 590, 552, 100, 50, Ui::CHIP, cancel);
}

void ProgressScreen::render(Element* parent)
{
	if (this->parent == NULL)
		this->parent = parent;
	Ui::drawBackdrop();
	super::render(parent);
}

void ProgressScreen::hideCancelButton()
{
	if (cancelButton) {
		cancelButton->hidden = true;
		cancelPill->hidden = true;
	}
}

void ProgressScreen::updateProgress(double percent, std::string status)
{
	// augment progress with partial download offset
	// if we resumed at 45%, and new download reports 50% progress,
	// we want to show: 45% + (50% * 55%) = 72.5%
	double augmentedPercent = partialOffset + (percent * (1.0 - partialOffset));

	progress = augmentedPercent;
	
	if (!status.empty()) {
		statusText = status;
	}
	
	if (progressBar) {
		progressBar->percent = progress;
	}
	if (statusLabel) {
		std::string text = std::to_string((int)(progress * 100)) + "% · " + (statusText.empty() ? "Keep your console on" : statusText);
		statusLabel->setText(text);
		statusLabel->update();
		statusLabel->position((SCREEN_WIDTH - statusLabel->width) / 2, 512);
	}
}
