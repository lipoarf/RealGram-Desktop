/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

#include "base/timer.h"
#include "base/weak_ptr.h"

class HistoryItem;
class PeerData;

namespace Main {
class Session;
} // namespace Main

namespace Speech {
class Transcriber;
} // namespace Speech

namespace RealGram::Ai {

struct ReplyInfo {
	MsgId id = 0;
	QString text;
	QString quote;
	QString externalAuthor;
	PeerData *author = nullptr;
	bool known = false;
	bool external = false;
	bool out = false;
	bool deleted = false;
};

struct ForwardInfo {
	QString from;
	TimeId date = 0;
};

// A copy of a message as the AI reads it, since the original may go away.
struct Message {
	PeerData *chat = nullptr;
	PeerData *author = nullptr;
	MsgId id = 0;
	TimeId date = 0;
	TimeId editedAt = 0;
	TimeId deletedAt = 0;
	QString text;
	QString ownText;
	std::vector<QString> earlierTexts;
	std::optional<ReplyInfo> reply;
	std::optional<ForwardInfo> forward;
	int views = 0;
	int reactions = 0;
	bool out = false;
	bool edited = false;
	bool pinned = false;
	bool unheard = false;
};
using Messages = std::vector<Message>;

[[nodiscard]] Message MakeMessage(not_null<HistoryItem*> item);

// All of these give messages oldest first, also when a request failed, and
// may call back after the caller is gone: guard the callbacks.
void RecentMessages(
	not_null<PeerData*> chat,
	int limit,
	Fn<void(Messages)> done);
void MessagesBefore(
	not_null<PeerData*> chat,
	MsgId before,
	int limit,
	Fn<void(Messages)> done);
void MessagesAround(
	not_null<PeerData*> chat,
	MsgId id,
	int count,
	Fn<void(Messages)> done);

struct SearchQuery {
	QString words;
	PeerData *from = nullptr;
	TimeId since = 0;
	TimeId till = 0;
	int limit = 50;
};
void SearchChat(
	not_null<PeerData*> chat,
	const SearchQuery &query,
	Fn<void(Messages)> done);
void SearchEverywhere(
	not_null<Main::Session*> session,
	const SearchQuery &query,
	Fn<void(Messages)> done);

[[nodiscard]] Messages DeletedMessages(not_null<PeerData*> chat, int limit);

// Transcribes voice and round video messages one after another.
class Listener final : public base::has_weak_ptr {
public:
	Listener(
		not_null<PeerData*> chat,
		std::vector<MsgId> ids,
		crl::time wait,
		Fn<void()> done);
	~Listener();

private:
	void next();
	void listenLocally(not_null<HistoryItem*> item);
	void listenOnServer(not_null<HistoryItem*> item);
	void checkServer();
	void finishCurrent(const QString &text);
	void finish();

	const not_null<PeerData*> _chat;
	std::vector<MsgId> _ids;
	Fn<void()> _done;
	MsgId _current = 0;
	QString _text;
	std::unique_ptr<Speech::Transcriber> _transcriber;
	base::Timer _serverTimer;
	base::Timer _waitTimer;

};

[[nodiscard]] bool HasUnheard(const Messages &messages);

// WHY: the same messages with the newest unheard ones listened to. What is
// not ready when the time is up stays unheard in them.
void Listen(
	Messages messages,
	int limit,
	crl::time wait,
	Fn<void(Messages)> done);

// "2026-12-18" or "18.12.2026": the start of the day or its end.
[[nodiscard]] TimeId ParseDate(const QString &text, bool endOfDay);

} // namespace RealGram::Ai
