/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

namespace Window {
class SessionController;
} // namespace Window

namespace RealGram {

// The user's private chats of the year as pages to watch and share, like a
// story.
void ShowRecap(not_null<Window::SessionController*> controller);

// "2026", and in January the year that has ended.
[[nodiscard]] QString RecapTitle();

} // namespace RealGram
