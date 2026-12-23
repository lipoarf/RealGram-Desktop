/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

namespace Ui {
class GenericBox;
} // namespace Ui

namespace Window {
class SessionController;
} // namespace Window

namespace RealGram {

namespace Updates {
struct Release;
} // namespace Updates

// What is new in these versions, the newest first.
void WhatsNewBox(
	not_null<Ui::GenericBox*> box,
	const std::vector<Updates::Release> &releases);

// A newer version: what is new in it and one button that downloads it, shows
// how far the download has come and restarts into it.
void UpdateBox(not_null<Ui::GenericBox*> box);

// Settings > RealGram > Updates.
void UpdatesBox(
	not_null<Ui::GenericBox*> box,
	not_null<Window::SessionController*> controller);

// Shows what is new after an update, and a newer version when there is one.
void StartOfferingUpdates();

} // namespace RealGram
