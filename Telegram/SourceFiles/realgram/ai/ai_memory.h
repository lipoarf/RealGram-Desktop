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
};

// Who is who in a chat and what is going on there, kept by the AI itself.
struct About {
	QString text;
	TimeId date = 0;
	MsgId lastMessageId = 0;

	friend inline bool operator==(const About &, const About &) = default;
};

// Without a chat the notes are about the user in general.
[[nodiscard]] std::vector<Note> Notes(
	not_null<Main::Session*> session,
	PeerId chat = 0);
void AddNote(
	not_null<Main::Session*> session,
	PeerId chat,
	const QString &text);
bool RemoveNote(not_null<Main::Session*> session, PeerId chat, int number);

[[nodiscard]] std::optional<About> Description(
	not_null<Main::Session*> session,
	PeerId chat);
void SetDescription(
	not_null<Main::Session*> session,
	PeerId chat,
	const QString &text,
	std::optional<MsgId> lastMessageId = std::nullopt);

[[nodiscard]] int Count(not_null<Main::Session*> session);
void ClearAll(not_null<Main::Session*> session);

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
