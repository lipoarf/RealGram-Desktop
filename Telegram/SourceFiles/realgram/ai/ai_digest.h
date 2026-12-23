/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

namespace Main {
class Session;
} // namespace Main

namespace RealGram::Ai {

// What came to the account's chats in the last hours, chat by chat, for the
// AI to sum up: one read instead of a tool call per chat.
void CollectDigest(
	not_null<Main::Session*> session,
	int hours,
	Fn<void(QString)> done);

// What the "Day's Digest" row asks the assistant.
[[nodiscard]] QString DigestRequest();

} // namespace RealGram::Ai
