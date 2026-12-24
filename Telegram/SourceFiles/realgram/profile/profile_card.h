/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

#include "realgram/profile/profile_code.h"

class PeerData;
class UserData;

namespace Main {
class Session;
} // namespace Main

namespace RealGram::Profile {

// The "Bio" without the code. What was in the code is remembered.
[[nodiscard]] QString TakeAbout(
	not_null<PeerData*> peer,
	const QString &about);

[[nodiscard]] Card CardOf(not_null<PeerData*> peer);
void SetCard(not_null<PeerData*> peer, const Card &card);
[[nodiscard]] rpl::producer<> CardChanges(not_null<PeerData*> peer);

// The "Bio" as it is sent to Telegram, and how much of it is taken.
[[nodiscard]] QString WithCode(
	not_null<Main::Session*> session,
	const QString &about);
[[nodiscard]] int TakenLength(not_null<Main::Session*> session);

enum class SaveError {
	// There is no place for the code, this many characters are extra.
	TooLong,
	// Telegram has not kept it: it cuts what has no letters.
	Lost,
	Failed,
};
struct SaveResult {
	std::optional<SaveError> error;
	int extra = 0;
	QString type;
};

// How many characters there are too many of, if any.
[[nodiscard]] int ExtraLength(
	not_null<Main::Session*> session,
	const QString &about,
	const Card &card);

void Save(
	not_null<Main::Session*> session,
	const Card &card,
	Fn<void(SaveResult)> done);

// What to show of others.
[[nodiscard]] bool ShowBanners();
void SetShowBanners(bool show);
[[nodiscard]] bool ShowGlow();
void SetShowGlow(bool show);
[[nodiscard]] bool IsHidden(not_null<PeerData*> peer);
void SetHidden(not_null<PeerData*> peer, bool hidden);
[[nodiscard]] rpl::producer<> OptionsChanges();

} // namespace RealGram::Profile
