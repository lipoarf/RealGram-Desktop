/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

#include "base/timer.h"
#include "base/weak_ptr.h"
#include "realgram/ai/ai_messages.h"

namespace Main {
class Session;
} // namespace Main

namespace RealGram::Ai {

class Request;
struct Answer;

namespace Watch {

// "Tell me when concert tickets appear."
struct Rule {
	int64 id = 0;
	// The user's words.
	QString text;
	// Beginnings of words, any of which makes a message worth showing to
	// the AI.
	QStringList stems;
	// One chat only or, zero, all of them.
	PeerId chat = 0;
	bool on = true;
};

struct Hit {
	int64 id = 0;
	QString rule;
	PeerId chat = 0;
	MsgId messageId = 0;
	TimeId date = 0;
	QString text;
	QString reason;
};

[[nodiscard]] std::vector<Rule> Rules(not_null<Main::Session*> session);
// Adds the rule or replaces the one with its id.
void SaveRule(not_null<Main::Session*> session, const Rule &rule);
void RemoveRule(not_null<Main::Session*> session, int64 id);
// Saves the rule and has the AI choose its words.
void PrepareRule(not_null<Main::Session*> session, const Rule &rule);
[[nodiscard]] bool Preparing(int64 ruleId);

// Oldest first.
[[nodiscard]] std::vector<Hit> Hits(not_null<Main::Session*> session);
void AddHit(not_null<Main::Session*> session, const Hit &hit);
void ClearHits(not_null<Main::Session*> session);
[[nodiscard]] rpl::producer<> Changes();

[[nodiscard]] bool Matches(const QString &text, const QStringList &stems);
[[nodiscard]] QStringList CleanStems(const QStringList &values);
// The rule's own longer words without their endings, for when the AI can't
// be asked.
[[nodiscard]] QStringList FallbackStems(const QString &text);

} // namespace Watch

// Looks through every incoming message, muted chats included, for what the
// user asked to be told of. Words are looked for here; only the messages
// that have them go to the AI, a few at a time.
class Watchdog final : public base::has_weak_ptr {
public:
	explicit Watchdog(not_null<Main::Session*> session);
	~Watchdog();

private:
	struct Candidate {
		Message message;
		Watch::Rule rule;
	};

	void handle(not_null<HistoryItem*> item);
	void schedule();
	void check();
	void checked(const std::vector<Candidate> &list, const Answer &answer);
	void reportUnchecked(const std::vector<Candidate> &list);
	void report(const Candidate &candidate, const QString &reason);

	const not_null<Main::Session*> _session;
	std::vector<Candidate> _pending;
	base::flat_set<QString> _seen;
	std::unique_ptr<Request> _request;
	base::Timer _timer;
	crl::time _checkedAt = 0;
	rpl::lifetime _lifetime;

};

} // namespace RealGram::Ai
