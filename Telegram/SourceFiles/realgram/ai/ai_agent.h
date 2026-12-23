/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

#include "realgram/ai/ai_client.h"
#include "realgram/ai/ai_messages.h"

class PeerData;

namespace Main {
class Session;
} // namespace Main

namespace RealGram::Ai {

// WHY: a conversation with the model, which acts on the account by tools.
// With a chat in focus, that chat's latest messages go with every question,
// so the model answers about it without looking anything up.
class Agent final : public base::has_weak_ptr {
public:
	Agent(not_null<Main::Session*> session, PeerData *focus);
	~Agent();

	struct Past {
		QString text;
		TimeId date = 0;
		bool user = false;
	};
	void restore(const std::vector<Past> &past);
	void reset();
	void stop();
	void send(
		const QString &text,
		Fn<void(QString)> partial,
		Fn<void(Answer)> done);

	void setActionCallback(Fn<void(QString)> callback);
	void setConfirmCallback(
		Fn<void(QString, QString, Fn<void(bool)>)> callback);

private:
	using Done = Fn<void(QString)>;

	[[nodiscard]] static const std::vector<Tool> &Tools();

	void readFocus(Fn<void()> done);
	void ask();
	void answered(Answer &&answer);
	void runTools(std::vector<ToolCall> calls, Fn<void()> done);
	void run(const ToolCall &call, Done done);

	void listChats(const QJsonObject &arguments, Done done);
	void findChat(const QJsonObject &arguments, Done done);
	void resolveUsername(const QJsonObject &arguments, Done done);
	void readChat(const QJsonObject &arguments, Done done);
	void searchChat(const QJsonObject &arguments, Done done);
	void searchAll(const QJsonObject &arguments, Done done);
	void readAround(const QJsonObject &arguments, Done done);
	void deletedMessages(const QJsonObject &arguments, Done done);
	void listen(const QJsonObject &arguments, Done done);
	void chatInfo(const QJsonObject &arguments, Done done);
	void sendMessage(const QJsonObject &arguments, Done done);
	void remember(const QJsonObject &arguments, Done done);
	void forget(const QJsonObject &arguments, Done done);
	void describeChat(const QJsonObject &arguments, Done done);
	void searchMemory(const QJsonObject &arguments, Done done);
	void dayDigest(const QJsonObject &arguments, Done done);
	void setAutoReply(const QJsonObject &arguments, Done done);

	[[nodiscard]] PeerData *chat(const QJsonObject &arguments) const;
	[[nodiscard]] QString systemPrompt() const;
	[[nodiscard]] std::vector<Turn> requestTurns() const;
	void dropUnansweredCalls();
	void say(const QString &russian, const QString &english);

	// False once the agent is gone or went on to something else.
	[[nodiscard]] Fn<bool()> alive();

	const not_null<Main::Session*> _session;
	PeerData * const _focus = nullptr;

	std::vector<Turn> _history;
	Messages _focusMessages;
	std::unique_ptr<Request> _request;
	QString _system;
	Fn<void(QString)> _partial;
	Fn<void(Answer)> _done;
	Fn<void(QString)> _action;
	Fn<void(QString, QString, Fn<void(bool)>)> _confirm;
	int _generation = 0;
	int _stepsLeft = 0;

};

// A draft of the next message, as the user would write it.
class Suggestion final : public base::has_weak_ptr {
public:
	Suggestion(
		not_null<PeerData*> chat,
		MsgId answerTo,
		Fn<void(QString)> partial,
		Fn<void(Answer)> done);

private:
	void ask(const Messages &messages);

	const not_null<PeerData*> _chat;
	const MsgId _answerTo = 0;
	Fn<void(QString)> _partial;
	Fn<void(Answer)> _done;
	std::unique_ptr<Request> _request;

};

} // namespace RealGram::Ai
