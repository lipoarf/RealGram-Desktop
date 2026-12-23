/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

#include <QtCore/QUrl>

class PeerData;

namespace Main {
class Session;
} // namespace Main

namespace RealGram::Ai {

// "The whole chat" for Config::contextMessages.
inline constexpr auto kUnlimitedContext = 100'000;

struct Config {
	[[nodiscard]] bool ready() const;
	[[nodiscard]] QUrl completionsUrl() const;

	QString endpoint;
	QString key;
	QString model;
	QString persona;
	double temperature = 0.7;
	int contextMessages = 200;
	int autoReplyDelay = 3;
	bool confirmBeforeSending = true;
	bool autoReplySignature = false;
};

[[nodiscard]] const std::vector<int> &ContextChoices();
[[nodiscard]] QString DefaultEndpoint();
[[nodiscard]] QString DefaultModel();

[[nodiscard]] const Config &CurrentConfig();
void UpdateConfig(Fn<void(Config&)> change);
[[nodiscard]] rpl::producer<> ConfigChanges();

[[nodiscard]] bool AutoReplyEnabled(not_null<PeerData*> peer);
void SetAutoReplyEnabled(not_null<PeerData*> peer, bool enabled);
void DisableAllAutoReplies(not_null<Main::Session*> session);
[[nodiscard]] int AutoReplyCount(not_null<Main::Session*> session);
[[nodiscard]] std::vector<PeerId> AutoReplyChats(
	not_null<Main::Session*> session);
// The one Stop of everything the AI writes by itself, in all accounts. The
// chats it is on for are kept.
[[nodiscard]] bool AutoReplyPaused();
void SetAutoReplyPaused(bool paused);
[[nodiscard]] rpl::producer<> AutoReplyChanges();

// A chat as the model knows it and as it is kept in the storage.
[[nodiscard]] QString ChatId(PeerId id);
[[nodiscard]] QString AccountId(not_null<Main::Session*> session);

} // namespace RealGram::Ai
