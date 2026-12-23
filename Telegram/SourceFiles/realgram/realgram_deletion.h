/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

class HistoryItem;

namespace RealGram::DeletionNotice {

// WHY: off until the user turns it on. RealGram for iPhone sends the same
// notice, and nobody expects a second app to write to people by itself.
enum class Where {
	PrivateChats,
	Groups,
};
[[nodiscard]] bool Enabled(Where where);
void SetEnabled(Where where, bool enabled);

// What the chat gets when somebody deletes a message there.
[[nodiscard]] QString NoticeText();

// Keeps a message that was deleted on the server, and owes the chat a notice
// about it when that is on. False when the message is to go.
[[nodiscard]] bool Keep(not_null<HistoryItem*> item);

} // namespace RealGram::DeletionNotice
