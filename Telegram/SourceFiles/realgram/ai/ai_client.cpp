/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/ai/ai_client.h"

#include "realgram/ai/ai_config.h"
#include "realgram/realgram_text.h"

#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>

namespace RealGram::Ai {
namespace {

constexpr auto kTimeout = 180 * crl::time(1000);
constexpr auto kPartialEach = crl::time(100);
constexpr auto kErrorLimit = 300;

[[nodiscard]] not_null<QNetworkAccessManager*> Network() {
	static const auto result = new QNetworkAccessManager();
	return result;
}

[[nodiscard]] QString RoleName(Role role) {
	switch (role) {
	case Role::System: return u"system"_q;
	case Role::User: return u"user"_q;
	case Role::Assistant: return u"assistant"_q;
	case Role::Tool: return u"tool"_q;
	}
	Unexpected("Role in RoleName.");
}

[[nodiscard]] QJsonObject Serialize(const Turn &turn) {
	auto result = QJsonObject{
		{ u"role"_q, RoleName(turn.role) },
		{ u"content"_q, (turn.content.isEmpty() && !turn.toolCalls.empty())
			? QJsonValue()
			: QJsonValue(turn.content) },
	};
	if (!turn.toolCalls.empty()) {
		auto calls = QJsonArray();
		for (const auto &call : turn.toolCalls) {
			calls.append(QJsonObject{
				{ u"id"_q, call.id },
				{ u"type"_q, u"function"_q },
				{ u"function"_q, QJsonObject{
					{ u"name"_q, call.name },
					{ u"arguments"_q, call.arguments },
				} },
			});
		}
		result.insert(u"tool_calls"_q, calls);
	}
	if (!turn.toolCallId.isEmpty()) {
		result.insert(u"tool_call_id"_q, turn.toolCallId);
	}
	return result;
}

[[nodiscard]] QJsonObject Serialize(const Tool &tool) {
	auto properties = QJsonObject();
	for (const auto &parameter : tool.parameters) {
		properties.insert(parameter.name, QJsonObject{
			{ u"type"_q, parameter.type },
			{ u"description"_q, parameter.description },
		});
	}
	return QJsonObject{
		{ u"type"_q, u"function"_q },
		{ u"function"_q, QJsonObject{
			{ u"name"_q, tool.name },
			{ u"description"_q, tool.description },
			{ u"parameters"_q, QJsonObject{
				{ u"type"_q, u"object"_q },
				{ u"properties"_q, properties },
				{ u"required"_q, QJsonArray::fromStringList(tool.required) },
			} },
		} },
	};
}

[[nodiscard]] QString ServerError(int code, const QString &text) {
	return u"AI %1: %2"_q.arg(code).arg(text.trimmed().left(kErrorLimit));
}

[[nodiscard]] Answer Failure(const QString &error) {
	return { .turn = { .role = Role::Assistant }, .error = error };
}

} // namespace

QJsonObject ToolCall::parsed() const {
	return QJsonDocument::fromJson(arguments.toUtf8()).object();
}

QString CleanText(QString text) {
	const auto open = u"<think>"_q;
	const auto close = u"</think>"_q;
	while (true) {
		const auto from = text.indexOf(open);
		if (from < 0) {
			break;
		}
		const auto till = text.indexOf(close, from + open.size());
		text = (till < 0)
			? text.left(from)
			: (text.left(from) + text.mid(till + close.size()));
	}
	return text.trimmed();
}

Request::Request(const Config &config, Args &&args)
: _url(config.completionsUrl())
, _key(config.key.trimmed().toUtf8())
, _model(config.model.trimmed())
, _temperature(config.temperature)
, _args(std::move(args))
, _partialTimer([=] {
	if (const auto onstack = _args.partial) {
		onstack(CleanText(_content));
	}
}) {
	if (config.ready()) {
		send(true);
	} else {
		crl::on_main(this, [=] {
			finish(Failure(Text(
				u"ИИ не настроен: добавьте ключ в настройках ИИ."_q,
				u"The AI is not set up: add a key in AI Settings."_q)));
		});
	}
}

Request::~Request() {
	dropReply();
}

void Request::dropReply() {
	if (const auto reply = base::take(_reply)) {
		reply->disconnect();
		reply->abort();
		reply->deleteLater();
	}
}

void Request::send(bool stream) {
	dropReply();
	_stream = false;
	_buffer.clear();
	_body.clear();
	_content.clear();
	_calls.clear();

	auto turns = QJsonArray();
	for (const auto &turn : _args.turns) {
		turns.append(Serialize(turn));
	}
	auto body = QJsonObject{
		{ u"model"_q, _model },
		{ u"messages"_q, turns },
		{ u"temperature"_q, _temperature },
		{ u"max_tokens"_q, _args.maxTokens },
		{ u"stream"_q, stream },
	};
	if (!_args.tools.empty()) {
		auto tools = QJsonArray();
		for (const auto &tool : _args.tools) {
			tools.append(Serialize(tool));
		}
		body.insert(u"tools"_q, tools);
		body.insert(u"tool_choice"_q, u"auto"_q);
	}

	auto request = QNetworkRequest(_url);
	request.setHeader(
		QNetworkRequest::ContentTypeHeader,
		u"application/json"_q);
	if (stream) {
		request.setRawHeader("Accept", "text/event-stream");
	}
	request.setRawHeader("Authorization", "Bearer " + _key);
	request.setTransferTimeout(int(kTimeout));

	_reply = Network()->post(
		request,
		QJsonDocument(body).toJson(QJsonDocument::Compact));
	const auto reply = _reply.data();
	QObject::connect(reply, &QNetworkReply::readyRead, reply, [=] {
		read();
	});
	QObject::connect(reply, &QNetworkReply::finished, reply, [=] {
		finished();
	});
}

void Request::read() {
	const auto code = _reply->attribute(
		QNetworkRequest::HttpStatusCodeAttribute).toInt();
	const auto type = _reply->header(
		QNetworkRequest::ContentTypeHeader).toString();
	_stream = (code < 400)
		&& type.contains(u"event-stream"_q, Qt::CaseInsensitive);
	if (!_stream) {
		_body.append(_reply->readAll());
		return;
	}
	_buffer.append(_reply->readAll());
	while (true) {
		const auto end = _buffer.indexOf('\n');
		if (end < 0) {
			break;
		}
		const auto line = _buffer.left(end).trimmed();
		_buffer.remove(0, end + 1);
		handleLine(line);
	}
}

void Request::handleLine(const QByteArray &line) {
	if (!line.startsWith("data:")) {
		return;
	}
	const auto choices = QJsonDocument::fromJson(
		line.mid(5).trimmed()
	).object().value(u"choices"_q).toArray();
	const auto delta = choices.isEmpty()
		? QJsonObject()
		: choices.at(0).toObject().value(u"delta"_q).toObject();
	const auto text = delta.value(u"content"_q).toString();
	if (!text.isEmpty()) {
		_content += text;
		if (_args.partial && !_partialTimer.isActive()) {
			_partialTimer.callOnce(kPartialEach);
		}
	}
	for (const auto &value : delta.value(u"tool_calls"_q).toArray()) {
		const auto call = value.toObject();
		auto &current = _calls[call.value(u"index"_q).toInt()];
		const auto id = call.value(u"id"_q).toString();
		if (!id.isEmpty()) {
			current.id = id;
		}
		const auto function = call.value(u"function"_q).toObject();
		current.name += function.value(u"name"_q).toString();
		current.arguments += function.value(u"arguments"_q).toString();
	}
}

void Request::finished() {
	read();
	if (_stream && !_buffer.isEmpty()) {
		handleLine(base::take(_buffer).trimmed());
	}
	const auto code = _reply->attribute(
		QNetworkRequest::HttpStatusCodeAttribute).toInt();
	const auto failed = (_reply->error() != QNetworkReply::NoError);
	const auto streamed = _reply->request().hasRawHeader("Accept");
	if (code >= 400 || (!failed && !_stream)) {
		if (streamed && (code == 400 || code == 404 || code == 422)) {
			send(false);
			return;
		}
		finish(parseWhole(code));
		return;
	} else if (failed) {
		finish(Failure(u"AI: "_q + _reply->errorString()));
		return;
	}

	auto turn = Turn{
		.role = Role::Assistant,
		.content = CleanText(_content),
	};
	for (const auto &[index, call] : _calls) {
		if (!call.name.isEmpty()) {
			turn.toolCalls.push_back({
				.id = (call.id.isEmpty()
					? u"call_%1"_q.arg(index)
					: call.id),
				.name = call.name,
				.arguments = (call.arguments.isEmpty()
					? u"{}"_q
					: call.arguments),
			});
		}
	}
	finish({ .turn = std::move(turn) });
}

Answer Request::parseWhole(int code) const {
	const auto json = QJsonDocument::fromJson(_body).object();
	const auto error = json.value(u"error"_q).toObject();
	if (!error.isEmpty()) {
		return Failure(
			ServerError(code, error.value(u"message"_q).toString()));
	} else if (code >= 400) {
		return Failure(ServerError(code, QString::fromUtf8(_body)));
	}
	const auto choices = json.value(u"choices"_q).toArray();
	if (choices.isEmpty()) {
		return Failure(Text(
			u"ИИ прислал нечитаемый ответ."_q,
			u"The AI's answer was not readable."_q));
	}
	const auto message = choices.at(
		0).toObject().value(u"message"_q).toObject();
	auto turn = Turn{
		.role = Role::Assistant,
		.content = CleanText(message.value(u"content"_q).toString()),
	};
	for (const auto &value : message.value(u"tool_calls"_q).toArray()) {
		const auto call = value.toObject();
		const auto function = call.value(u"function"_q).toObject();
		const auto arguments = function.value(u"arguments"_q);
		turn.toolCalls.push_back({
			.id = call.value(u"id"_q).toString(
				u"call_%1"_q.arg(turn.toolCalls.size())),
			.name = function.value(u"name"_q).toString(),
			.arguments = (arguments.isObject()
				? QString::fromUtf8(QJsonDocument(
					arguments.toObject()).toJson(QJsonDocument::Compact))
				: arguments.toString(u"{}"_q)),
		});
	}
	return { .turn = std::move(turn) };
}

void Request::finish(Answer &&answer) {
	_partialTimer.cancel();
	if (const auto reply = base::take(_reply)) {
		reply->deleteLater();
	}
	if (const auto onstack = base::take(_args.done)) {
		onstack(std::move(answer));
	}
}

} // namespace RealGram::Ai
