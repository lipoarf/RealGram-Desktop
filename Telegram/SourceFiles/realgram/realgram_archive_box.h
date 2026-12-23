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

// What people deleted or changed in every chat, with a search.
void ArchiveBox(
	not_null<Ui::GenericBox*> box,
	not_null<Window::SessionController*> controller);

// What the kept messages take, how long they stay, and clearing them.
void StorageBox(
	not_null<Ui::GenericBox*> box,
	not_null<Window::SessionController*> controller);

} // namespace RealGram
