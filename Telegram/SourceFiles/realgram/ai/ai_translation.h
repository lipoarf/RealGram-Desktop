/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

#include "base/weak_ptr.h"
#include "spellcheck/spellcheck_types.h"

class PeerData;

namespace Main {
class Session;
} // namespace Main

namespace Ui {
class TranslateProvider;
} // namespace Ui

namespace RealGram::Ai {

class Request;
struct Message;

// Live translation of a chat by the user's own AI: their messages show in
// the user's language, the user's go out in theirs.
namespace Translation {

struct Settings {
	// "en", "tr": what the other side writes in.
	QString language;
	bool on = false;
	bool incoming = true;
	bool outgoing = true;
};
[[nodiscard]] std::optional<Settings> Of(not_null<PeerData*> chat);
void Set(not_null<PeerData*> chat, const Settings &settings);
[[nodiscard]] std::vector<PeerId> Chats(not_null<Main::Session*> session);
[[nodiscard]] rpl::producer<> Changes();

// The languages offered, most wanted first.
[[nodiscard]] const std::vector<QString> &Languages();
[[nodiscard]] QString Name(const QString &language);
// The language the program translates into.
[[nodiscard]] QString OwnLanguage();
// What most of the messages that are not the user's are written in.
[[nodiscard]] QString Detect(const std::vector<Message> &messages);

// Empty while the chat's messages are not translated for the user.
[[nodiscard]] rpl::producer<LanguageId> IncomingValue(
	not_null<PeerData*> chat);
[[nodiscard]] LanguageId ChatLanguage(not_null<PeerData*> chat);
// Null where Telegram's own translation is to be used.
[[nodiscard]] std::unique_ptr<Ui::TranslateProvider> CreateProvider(
	not_null<PeerData*> chat);

// Empty when the text goes as it is.
[[nodiscard]] QString OutgoingLanguage(
	not_null<PeerData*> chat,
	const QString &text);

} // namespace Translation

// Destroying it cancels it. An empty result: it did not work.
class OutgoingTranslation final : public base::has_weak_ptr {
public:
	OutgoingTranslation(
		not_null<PeerData*> chat,
		const QString &text,
		const QString &language,
		Fn<void(QString)> done);
	~OutgoingTranslation();

	[[nodiscard]] const QString &text() const {
		return _text;
	}
	[[nodiscard]] not_null<PeerData*> chat() const {
		return _chat;
	}

private:
	const not_null<PeerData*> _chat;
	const QString _text;
	Fn<void(QString)> _done;
	std::unique_ptr<Request> _request;

};

} // namespace RealGram::Ai
