/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

#include "base/weak_ptr.h"
#include "realgram/ai/ai_messages.h"

class PeerData;

namespace Main {
class Session;
} // namespace Main

namespace RealGram::Ai {

class Request;
struct Answer;
struct Turn;

// WHY: the AI the other person of a private chat may call ("/ии ..."), where
// the user turned it on. It answers openly as an AI and knows only what both
// of them see in that chat: no memory, no other chats, no deleted messages.
namespace GuestAi {

struct Command {
	bool stop = false;
	QString request;
};
// What a text asks of the AI, if it does. A sentence that merely begins
// with the word is not a request.
[[nodiscard]] std::optional<Command> ParseCommand(const QString &text);
[[nodiscard]] bool IsAnswer(const QString &text);
// The same for a message of a chat it is on in: an answer to the AI's
// answer goes on with it.
[[nodiscard]] std::optional<Command> CommandOf(const Message &message);

[[nodiscard]] bool Enabled(not_null<PeerData*> chat);
void SetEnabled(not_null<PeerData*> chat, bool enabled);
[[nodiscard]] std::vector<PeerId> Chats(not_null<Main::Session*> session);
[[nodiscard]] rpl::producer<> Changes();

// Tells the other person how to call it.
void SendHelp(not_null<PeerData*> chat);

} // namespace GuestAi

class Guest final : public base::has_weak_ptr {
public:
	explicit Guest(not_null<Main::Session*> session);
	~Guest();

private:
	struct Asked {
		Message message;
		QString request;
	};
	struct Talked {
		QString request;
		QString answer;
	};
	struct State {
		std::vector<Asked> queue;
		// Asked and answered here lately, for questions that go on from it.
		std::vector<Talked> turns;
		std::vector<crl::time> answeredAt;
		base::flat_set<MsgId> seen;
		std::unique_ptr<Request> request;
		crl::time requestedAt = 0;
		int generation = 0;
		bool toldLimit = false;
		bool running = false;
	};

	void handle(not_null<HistoryItem*> item);
	void next(not_null<PeerData*> chat);
	void prepare(not_null<PeerData*> chat, const Asked &asked);
	void ask(
		not_null<PeerData*> chat,
		const Asked &asked,
		std::vector<Turn> turns,
		int attempt);
	void answered(
		not_null<PeerData*> chat,
		const Asked &asked,
		const QString &answer,
		const QString &problem);
	void stop(not_null<PeerData*> chat);
	void stopDisabled();
	void showTyping(not_null<PeerData*> chat, bool typing);
	void tellUser(not_null<PeerData*> chat, const Asked &asked);
	[[nodiscard]] Fn<bool()> alive(not_null<PeerData*> chat);

	const not_null<Main::Session*> _session;
	std::map<not_null<PeerData*>, State> _states;
	rpl::lifetime _lifetime;

};

} // namespace RealGram::Ai
