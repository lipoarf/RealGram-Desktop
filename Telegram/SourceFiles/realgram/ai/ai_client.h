/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

#include "base/timer.h"
#include "base/weak_ptr.h"

#include <QtCore/QJsonObject>

class QNetworkReply;

namespace RealGram::Ai {

struct Config;

enum class Role {
	System,
	User,
	Assistant,
	Tool,
};

struct ToolCall {
	[[nodiscard]] QJsonObject parsed() const;

	QString id;
	QString name;
	QString arguments;
};

struct Turn {
	Role role = Role::User;
	QString content;
	std::vector<ToolCall> toolCalls;
	QString toolCallId;
};

struct ToolParameter {
	QString name;
	QString type;
	QString description;
};

struct Tool {
	QString name;
	QString description;
	std::vector<ToolParameter> parameters;
	QStringList required;
};

struct Answer {
	Turn turn;
	QString error;
};

// WHY: a model's reasoning block is never a part of the answer, also one
// that is still open: a stream in progress or an answer that was cut off.
[[nodiscard]] QString CleanText(QString text);

// One streamed chat completions request. Destroying it cancels it.
class Request final : public base::has_weak_ptr {
public:
	struct Args {
		std::vector<Turn> turns;
		std::vector<Tool> tools;
		int maxTokens = 2000;
		Fn<void(QString)> partial;
		Fn<void(Answer)> done;
	};
	Request(const Config &config, Args &&args);
	~Request();

private:
	struct PartialCall {
		QString id;
		QString name;
		QString arguments;
	};

	void send(bool stream);
	void read();
	void handleLine(const QByteArray &line);
	void finished();
	void finish(Answer &&answer);
	void dropReply();
	[[nodiscard]] Answer parseWhole(int code) const;

	const QUrl _url;
	const QByteArray _key;
	const QString _model;
	const double _temperature = 0.;
	Args _args;

	QPointer<QNetworkReply> _reply;
	bool _stream = false;
	QByteArray _buffer;
	QByteArray _body;
	QString _content;
	std::map<int, PartialCall> _calls;
	base::Timer _partialTimer;

};

} // namespace RealGram::Ai
