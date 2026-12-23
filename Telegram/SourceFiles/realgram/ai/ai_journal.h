/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

namespace Main {
class Session;
} // namespace Main

namespace RealGram::Ai::Journal {

enum class Kind {
	Sent,
	// Nothing needed an answer, or the user answered.
	Skipped,
	// Left to the user.
	Handoff,
	Error,
	// Answered the other person, who had called the AI themselves.
	Guest,
};

struct Entry {
	PeerId chat = 0;
	TimeId date = 0;
	Kind kind = Kind::Sent;
	QString text;
};

// What the AI did by itself and why, oldest first, the newest 200.
[[nodiscard]] std::vector<Entry> Entries(not_null<Main::Session*> session);
void Add(
	not_null<Main::Session*> session,
	PeerId chat,
	Kind kind,
	const QString &text);
void Clear(not_null<Main::Session*> session);
[[nodiscard]] rpl::producer<> Changes();

[[nodiscard]] QString EntryText(const Entry &entry);

} // namespace RealGram::Ai::Journal
