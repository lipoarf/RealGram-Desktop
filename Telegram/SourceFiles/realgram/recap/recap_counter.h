/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

#include "base/weak_ptr.h"
#include "mtproto/sender.h"
#include "realgram/recap/recap_count.h"

class PeerData;
class UserData;

namespace Main {
class Session;
} // namespace Main

namespace RealGram::Recap {

// Counts a year of the user's private chats: every message of it is read
// from the server, chat by chat, and nothing but the numbers is kept. It
// goes on while RealGram runs, whether its window is open or not, and goes
// on where it stopped after a restart. The AI has no part in it.
class Counter final : public base::has_weak_ptr {
public:
	explicit Counter(not_null<Main::Session*> session);

	[[nodiscard]] static not_null<Counter*> Of(
		not_null<Main::Session*> session);

	enum class Phase {
		Idle,
		// Finding out who the user talked to.
		Looking,
		Reading,
		Done,
	};
	struct State {
		Phase phase = Phase::Idle;
		int ready = 0;
		int total = 0;

		friend inline bool operator==(
			const State &,
			const State &) = default;
	};
	[[nodiscard]] State state() const;
	[[nodiscard]] rpl::producer<State> stateValue() const;
	[[nodiscard]] const Year &year() const;

	// Counts unless it is counted or being counted.
	void start(bool again = false);

private:
	struct Pending {
		not_null<UserData*> user;
		int expected = 0;
	};
	struct Offset {
		TimeId date = 0;
		MsgId id = 0;
		PeerData *peer = nullptr;
	};

	void requestChats(int folder, Offset offset);
	void requestCount(int index);
	void readNext();
	void requestPage(MsgId offset);
	void pageFailed(MsgId offset);
	void chatRead(bool complete);
	void finish();

	[[nodiscard]] QString key() const;
	[[nodiscard]] QString tallyPath() const;

	const not_null<Main::Session*> _session;
	const int _number = 0;
	TimeId _from = 0;
	TimeId _till = 0;
	MTP::Sender _api;
	rpl::variable<State> _state;
	Year _year;
	Tally _tally;
	std::vector<Pending> _pending;
	std::vector<Message> _messages;
	int _readBefore = 0;
	int _total = 0;
	int _retries = 0;

};

} // namespace RealGram::Recap
