/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

class PeerData;

namespace Main {
class Session;
} // namespace Main

namespace RealGram::Kept {

// A message that was deleted, or what an edited one said before.
struct Item {
	not_null<PeerData*> peer;
	PeerData *author = nullptr;
	MsgId id = 0;
	// When it was deleted or edited.
	TimeId date = 0;
	QString text;
	bool deleted = false;
};
// The latest first.
void Load(
	not_null<Main::Session*> session,
	Fn<void(std::vector<Item>)> done);

struct ChatUsage {
	not_null<PeerData*> peer;
	int deleted = 0;
	int edited = 0;
	int64 size = 0;
};
struct Usage {
	std::vector<ChatUsage> chats;
	int deleted = 0;
	int edited = 0;
	int64 size = 0;
};
void CountUsage(not_null<Main::Session*> session, Fn<void(Usage)> done);

// Without a chat: everything of the account.
void Clear(
	not_null<Main::Session*> session,
	PeerData *chat,
	Fn<void()> done);

// Zero is for ever. The same for all accounts.
[[nodiscard]] int KeepDays();
void SetKeepDays(int days);
void ClearOld(not_null<Main::Session*> session, Fn<void()> done);

// Deletes what is older than KeepDays() once a day.
void StartClearing(not_null<Main::Session*> session);

} // namespace RealGram::Kept
