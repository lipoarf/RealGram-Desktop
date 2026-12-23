/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

#include "realgram/ai/ai_agent.h"

class PeerData;

namespace Main {
class Session;
} // namespace Main

namespace RealGram::Ai {

// The user's conversation with the assistant, kept between openings, one for
// each chat it is about and one about all of them.
class Chat final : public base::has_weak_ptr {
public:
	struct Entry {
		int id = 0;
		QString text;
		TimeId date = 0;
		bool user = false;
		bool status = false;
	};

	Chat(not_null<Main::Session*> session, PeerData *focus);

	[[nodiscard]] static not_null<Chat*> Get(
		not_null<Main::Session*> session,
		PeerData *focus);

	[[nodiscard]] PeerData *focus() const;
	[[nodiscard]] const std::vector<Entry> &entries() const;
	[[nodiscard]] rpl::producer<> changes() const;
	// An answer is on its way.
	[[nodiscard]] bool busy() const;

	void send(const QString &text);
	void clear();

private:
	void load();
	void save();
	void ask(const QString &text);
	void finished(const Answer &answer);
	void confirm(
		const QString &title,
		const QString &text,
		Fn<void(bool)> done);
	void add(const QString &text, bool user, bool status = false);
	void startThinking();
	void dropStatus();
	[[nodiscard]] Entry *busyEntry();
	[[nodiscard]] QString storageKey() const;

	const not_null<Main::Session*> _session;
	PeerData * const _focus = nullptr;
	Agent _agent;
	std::vector<Entry> _entries;
	rpl::event_stream<> _changes;
	Fn<void(bool)> _pendingConfirmation;
	int _nextId = 1;
	int _busyId = 0;

};

// "**bold**" and "`code`" of an answer as formatted text.
[[nodiscard]] TextWithEntities ParseMarkdown(const QString &text);

} // namespace RealGram::Ai
