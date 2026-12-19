/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

class HistoryItem;
class PeerData;

namespace Main {
class Session;
} // namespace Main

namespace Ui {
class PopupMenu;
} // namespace Ui

namespace Ui::Menu {
struct MenuCallback;
} // namespace Ui::Menu

namespace RealGram::Ai {

// The assistant in a window of its own, about one chat or about all of them.
void ShowAssistant(
	not_null<Main::Session*> session,
	PeerData *focus = nullptr,
	const QString &request = QString());

void AddMessageActions(not_null<Ui::PopupMenu*> menu, HistoryItem *item);
void AddChatActions(PeerData *chat, const Ui::Menu::MenuCallback &addAction);

struct SuggestRequest {
	not_null<PeerData*> chat;
	MsgId answerTo = 0;
};
// The chat on screen writes the suggested reply into its message field.
[[nodiscard]] rpl::producer<SuggestRequest> SuggestRequests();

[[nodiscard]] bool CanSuggestReply(PeerData *chat);

} // namespace RealGram::Ai
