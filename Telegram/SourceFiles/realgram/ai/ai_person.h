/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

#include "realgram/ai/ai_messages.h"

namespace RealGram::Ai {

class Request;

// What the AI made of its memory of a person and their latest messages, kept
// until it is asked again.
struct PersonCard {
	QString about;
	QStringList likes;
	QStringList agreements;
	QStringList dates;
	QStringList topics;
	QStringList ideas;
	TimeId createdAt = 0;
};
[[nodiscard]] std::optional<PersonCard> SavedCard(not_null<PeerData*> chat);

// Saves what it made. A problem comes in words for the user.
[[nodiscard]] std::unique_ptr<Request> MakeCard(
	not_null<PeerData*> chat,
	const Messages &recent,
	Fn<void(std::optional<PersonCard> card, QString problem)> done);

} // namespace RealGram::Ai
