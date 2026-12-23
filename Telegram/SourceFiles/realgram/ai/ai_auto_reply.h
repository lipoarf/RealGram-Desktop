/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

#include "base/timer.h"
#include "base/weak_ptr.h"
#include "realgram/ai/ai_journal.h"
#include "realgram/ai/ai_messages.h"
#include "realgram/ai/ai_style.h"

class PeerData;

namespace Main {
class Session;
} // namespace Main

namespace RealGram::Ai {

class Request;
struct Answer;

struct ReplyPart {
	QString text;
	MsgId replyTo = 0;
};

// What the model decided: the messages to send or why the user must answer.
struct ReplyPlan {
	std::vector<ReplyPart> parts;
	QString handoff;
	MsgId pin = 0;
	bool readable = false;
};
[[nodiscard]] ReplyPlan ParseReplyPlan(const QString &answer);

// WHY: whether a person asks or says that a bot or an AI writes to them. Such
// messages are never answered automatically, whatever the model thinks.
[[nodiscard]] bool MentionsAi(const QString &text);

// Answers new messages in the private chats the user turned it on for.
class AutoReply final : public base::has_weak_ptr {
public:
	explicit AutoReply(not_null<Main::Session*> session);
	~AutoReply();

	// What it last did: when, in which chat and what.
	[[nodiscard]] static QString LastStatus(
		not_null<Main::Session*> session);

private:
	enum class Phase {
		Idle,
		Waiting,
		Asking,
		Sending,
	};
	struct State {
		Phase phase = Phase::Idle;
		int generation = 0;
		int attempt = 0;
		crl::time startedAt = 0;
		crl::time lastMessageAt = 0;
		crl::time typingAt = 0;
		crl::time pinnedAt = 0;
		crl::time styleRequestedAt = 0;
		MsgId lastSeenId = 0;
		MsgId answeredId = 0;
		QStringList sent;
		bool hasNewer = false;
		std::unique_ptr<Request> request;
		std::optional<Style> style;
	};

	void handle(not_null<HistoryItem*> item);
	void received(not_null<PeerData*> chat);
	void begin(not_null<PeerData*> chat);
	void stop(not_null<PeerData*> chat);
	void stopDisabled();
	void finish(not_null<PeerData*> chat);
	void waitWhileTyping(not_null<PeerData*> chat);
	void answer(not_null<PeerData*> chat);
	void ask(not_null<PeerData*> chat, const Messages &messages);
	void answered(
		not_null<PeerData*> chat,
		const Messages &messages,
		const Messages &unanswered,
		int maxParts,
		const Answer &answer);
	void failed(not_null<PeerData*> chat, const QString &problem);
	void handOff(not_null<PeerData*> chat, const QString &reason);
	void pin(
		not_null<PeerData*> chat,
		MsgId id,
		const Messages &messages);
	void sendParts(not_null<PeerData*> chat, std::vector<ReplyPart> parts);
	void showTyping();

	[[nodiscard]] Messages unanswered(
		not_null<PeerData*> chat,
		const Messages &messages);
	[[nodiscard]] Style style(
		not_null<PeerData*> chat,
		const Messages &messages);
	[[nodiscard]] QString prompt(
		not_null<PeerData*> chat,
		const Messages &messages,
		const Messages &unanswered,
		const Style &style) const;
	[[nodiscard]] State &state(not_null<PeerData*> chat);
	[[nodiscard]] Fn<bool()> alive(not_null<PeerData*> chat);
	[[nodiscard]] bool isOwn(
		not_null<PeerData*> chat,
		const QString &text) const;
	void after(
		crl::time delay,
		not_null<PeerData*> chat,
		Fn<void()> callback);
	void report(
		not_null<PeerData*> chat,
		const QString &russian,
		const QString &english);
	// Also puts it into the journal.
	void record(
		not_null<PeerData*> chat,
		Journal::Kind kind,
		const QString &russian,
		const QString &english);

	const not_null<Main::Session*> _session;
	std::map<not_null<PeerData*>, State> _states;
	base::Timer _typingTimer;
	rpl::lifetime _lifetime;

};

} // namespace RealGram::Ai
