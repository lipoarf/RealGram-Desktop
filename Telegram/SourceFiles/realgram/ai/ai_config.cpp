/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/ai/ai_config.h"

#include "data/data_peer.h"
#include "main/main_session.h"
#include "realgram/realgram_storage.h"

#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>

namespace RealGram::Ai {
namespace {

const auto kConfigKey = u"ai.config"_q;
const auto kPausedKey = u"ai.autoReplyPaused"_q;

[[nodiscard]] Config Load() {
	const auto data = Storage::Read(kConfigKey).toObject();
	const auto defaults = Config();
	auto result = Config{
		.endpoint = data.value(u"endpoint"_q).toString(DefaultEndpoint()),
		.key = data.value(u"key"_q).toString(),
		.model = data.value(u"model"_q).toString(DefaultModel()),
		.persona = data.value(u"persona"_q).toString(),
		.temperature = data.value(
			u"temperature"_q).toDouble(defaults.temperature),
		.contextMessages = data.value(
			u"contextMessages"_q).toInt(defaults.contextMessages),
		.autoReplyDelay = data.value(
			u"autoReplyDelay"_q).toInt(defaults.autoReplyDelay),
		.confirmBeforeSending = data.value(
			u"confirmBeforeSending"_q).toBool(defaults.confirmBeforeSending),
		.autoReplySignature = data.value(
			u"autoReplySignature"_q).toBool(defaults.autoReplySignature),
	};
	if (!ranges::contains(ContextChoices(), result.contextMessages)) {
		result.contextMessages = defaults.contextMessages;
	}
	return result;
}

[[nodiscard]] Config &Current() {
	static auto result = Load();
	return result;
}

[[nodiscard]] rpl::event_stream<> &Changes() {
	static auto result = rpl::event_stream<>();
	return result;
}

[[nodiscard]] rpl::event_stream<> &AutoReplyStream() {
	static auto result = rpl::event_stream<>();
	return result;
}

[[nodiscard]] QString AutoReplyKey(not_null<Main::Session*> session) {
	return u"ai.autoReply."_q + AccountId(session);
}

} // namespace

bool Config::ready() const {
	return !key.trimmed().isEmpty()
		&& !model.trimmed().isEmpty()
		&& completionsUrl().isValid();
}

QUrl Config::completionsUrl() const {
	auto base = endpoint.trimmed();
	while (base.endsWith('/')) {
		base.chop(1);
	}
	if (base.isEmpty()) {
		return QUrl();
	} else if (!base.endsWith(u"/chat/completions"_q)) {
		base += u"/chat/completions"_q;
	}
	return QUrl(base);
}

const std::vector<int> &ContextChoices() {
	static const auto result = std::vector<int>{
		50,
		200,
		500,
		2000,
		kUnlimitedContext,
	};
	return result;
}

QString DefaultEndpoint() {
	return u"https://aethel-store.com/v1"_q;
}

QString DefaultModel() {
	return u"deepseek-v4.1-flash-1214-uncensored"_q;
}

const Config &CurrentConfig() {
	return Current();
}

void UpdateConfig(Fn<void(Config&)> change) {
	auto &config = Current();
	change(config);
	Storage::Write(kConfigKey, QJsonObject{
		{ u"endpoint"_q, config.endpoint },
		{ u"key"_q, config.key },
		{ u"model"_q, config.model },
		{ u"persona"_q, config.persona },
		{ u"temperature"_q, config.temperature },
		{ u"contextMessages"_q, config.contextMessages },
		{ u"autoReplyDelay"_q, config.autoReplyDelay },
		{ u"confirmBeforeSending"_q, config.confirmBeforeSending },
		{ u"autoReplySignature"_q, config.autoReplySignature },
	});
	Changes().fire({});
}

rpl::producer<> ConfigChanges() {
	return Changes().events();
}

bool AutoReplyEnabled(not_null<PeerData*> peer) {
	return Storage::Read(
		AutoReplyKey(&peer->session())
	).toArray().contains(ChatId(peer->id));
}

void SetAutoReplyEnabled(not_null<PeerData*> peer, bool enabled) {
	if (AutoReplyEnabled(peer) == enabled) {
		return;
	}
	const auto key = AutoReplyKey(&peer->session());
	const auto id = ChatId(peer->id);
	auto updated = QJsonArray();
	for (const auto &value : Storage::Read(key).toArray()) {
		if (value.toString() != id) {
			updated.append(value);
		}
	}
	if (enabled) {
		updated.append(id);
	}
	Storage::Write(key, updated);
	AutoReplyStream().fire({});
}

void DisableAllAutoReplies(not_null<Main::Session*> session) {
	Storage::Remove(AutoReplyKey(session));
	AutoReplyStream().fire({});
}

int AutoReplyCount(not_null<Main::Session*> session) {
	return Storage::Read(AutoReplyKey(session)).toArray().size();
}

std::vector<PeerId> AutoReplyChats(not_null<Main::Session*> session) {
	auto result = std::vector<PeerId>();
	for (const auto &value : Storage::Read(
			AutoReplyKey(session)).toArray()) {
		result.push_back(
			PeerId(PeerIdHelper(value.toString().toULongLong())));
	}
	return result;
}

bool AutoReplyPaused() {
	return Storage::Read(kPausedKey).toBool();
}

void SetAutoReplyPaused(bool paused) {
	if (AutoReplyPaused() != paused) {
		Storage::Write(kPausedKey, paused);
		AutoReplyStream().fire({});
	}
}

rpl::producer<> AutoReplyChanges() {
	return AutoReplyStream().events();
}

QString ChatId(PeerId id) {
	return QString::number(id.value);
}

QString AccountId(not_null<Main::Session*> session) {
	return QString::number(session->userId().bare);
}

} // namespace RealGram::Ai
