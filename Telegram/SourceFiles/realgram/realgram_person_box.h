/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

class PeerData;

namespace Ui {
class GenericBox;
} // namespace Ui

namespace Window {
class SessionController;
} // namespace Window

namespace RealGram {

// Who a person is to the user, in one window: their birthday, what was
// agreed, what they like, when they last talked and what to write next.
void PersonBox(
	not_null<Ui::GenericBox*> box,
	not_null<Window::SessionController*> controller,
	not_null<PeerData*> chat);
[[nodiscard]] bool HasPersonCard(not_null<PeerData*> chat);

} // namespace RealGram
