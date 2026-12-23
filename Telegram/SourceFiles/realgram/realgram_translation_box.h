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

// The chats translated live by the AI.
void TranslationsBox(
	not_null<Ui::GenericBox*> box,
	not_null<Window::SessionController*> controller);
void ChatTranslationBox(
	not_null<Ui::GenericBox*> box,
	not_null<Window::SessionController*> controller,
	not_null<PeerData*> chat);

} // namespace RealGram
