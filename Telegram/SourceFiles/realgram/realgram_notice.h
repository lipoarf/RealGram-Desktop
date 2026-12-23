/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

class PeerData;

namespace RealGram {

// RealGram's own notification, in the corner of the screen: for what is not
// a message, such as the AI leaving an answer to the user. A click opens the
// chat.
void ShowNotice(
	not_null<PeerData*> peer,
	const QString &title,
	const QString &text);

// On the main window, over whatever is open there; brings it to the front.
void OpenChat(
	not_null<PeerData*> peer,
	const QString &draft = QString(),
	MsgId messageId = 0);

} // namespace RealGram
