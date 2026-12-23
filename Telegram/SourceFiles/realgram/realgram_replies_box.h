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

// The Stop, the chats it answers in, the groups of people and the journal.
void RepliesBox(
	not_null<Ui::GenericBox*> box,
	not_null<Window::SessionController*> controller);

// How it writes to one person: on or off, the mood, the group.
void ChatReplyBox(
	not_null<Ui::GenericBox*> box,
	not_null<Window::SessionController*> controller,
	not_null<PeerData*> chat);

// The chats where the other person may call the AI, and what it did there.
void GuestBox(
	not_null<Ui::GenericBox*> box,
	not_null<Window::SessionController*> controller);

} // namespace RealGram
