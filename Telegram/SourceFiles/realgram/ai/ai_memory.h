/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

namespace Main {
class Session;
} // namespace Main

namespace RealGram::Ai::Memory {

struct Note {
	QString text;
	TimeId date = 0;
	// Written down by the AI itself, not at the user's word.
	bool automatic = false;
	// Always in the prompts and the last to go when there are too many.
	bool pinned = false;

	friend inline bool operator==(const Note &, const Note &) = default;
};

// Who is who in a chat and what is going on there, kept by the AI itself.
struct About {
	QString text;
	TimeId date = 0;
	MsgId lastMessageId = 0;
	// The user put a hand to it: the AI keeps what it says.
	bool edited = false;

	friend inline bool operator==(const About &, const About &) = default;
};

// Without a chat the notes are about the user in general.
[[nodiscard]] std::vector<Note> Notes(
	not_null<Main::Session*> session,
	PeerId chat = 0);
void AddNote(
	not_null<Main::Session*> session,
	PeerId chat,
	const QString &text,
	bool automatic = false);
bool RemoveNote(not_null<Main::Session*> session, PeerId chat, int number);
// Found by what it is, since the AI may have changed the list meanwhile.
// Without another one in its place the note is removed.
void ReplaceNote(
	not_null<Main::Session*> session,
	PeerId chat,
	const Note &note,
	std::optional<Note> replacement);

// The lines of a prompt, numbered as in the whole list: the pinned notes,
// then the user's, then the AI's own, newest first, while they fit.
[[nodiscard]] QStringList NoteLines(
	not_null<Main::Session*> session,
	PeerId chat = 0);

[[nodiscard]] std::optional<About> Description(
	not_null<Main::Session*> session,
	PeerId chat);
void SetDescription(
	not_null<Main::Session*> session,
	PeerId chat,
	const QString &text,
	std::optional<MsgId> lastMessageId = std::nullopt,
	bool edited = false);

// The chats there is anything about.
[[nodiscard]] std::vector<PeerId> Chats(not_null<Main::Session*> session);
// What has the query's words in it, in every chat and about the user.
[[nodiscard]] QString Search(
	not_null<Main::Session*> session,
	const QString &query);

[[nodiscard]] int Count(not_null<Main::Session*> session);
void ClearChat(not_null<Main::Session*> session, PeerId chat);
void ClearAll(not_null<Main::Session*> session);
[[nodiscard]] rpl::producer<> Changes();

// WHY: what the auto-reply wrote must not pass for the user's own words
// when their style is measured or when they answer by hand.
void RecordAutoReply(
	not_null<Main::Session*> session,
	PeerId chat,
	const QString &text);
[[nodiscard]] bool IsAutoReply(
	not_null<Main::Session*> session,
	PeerId chat,
	const QString &text);

} // namespace RealGram::Ai::Memory
