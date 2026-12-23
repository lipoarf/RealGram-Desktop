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

// Everything the AI remembers, to be read, searched and corrected.
void MemoryBox(
	not_null<Ui::GenericBox*> box,
	not_null<Window::SessionController*> controller);
void ChatMemoryBox(
	not_null<Ui::GenericBox*> box,
	not_null<Window::SessionController*> controller,
	not_null<PeerData*> chat);

} // namespace RealGram
