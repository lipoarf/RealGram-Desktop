/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

class PeerData;

namespace Main {
class Session;
} // namespace Main

namespace RealGram::Ai {

struct Message;

// Null when the model gave something that is not a chat of the account.
[[nodiscard]] PeerData *FindChat(
	not_null<Main::Session*> session,
	const QString &id);

[[nodiscard]] bool CanAutoReply(not_null<PeerData*> chat);

void SendText(
	not_null<PeerData*> chat,
	const QString &text,
	MsgId replyTo = 0);
void SendMarkedText(
	not_null<PeerData*> chat,
	const TextWithEntities &text,
	MsgId replyTo = 0);
void PinMessage(not_null<PeerData*> chat, MsgId id);
void MarkRead(not_null<PeerData*> chat, MsgId till);

// Updates the AI's description of the chat if it is due, after a while, so
// that it does not slow down the answer.
void UpdateDescription(
	not_null<PeerData*> chat,
	const std::vector<Message> &messages);

} // namespace RealGram::Ai
