/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/ai/ai_agent.h"

#include "base/unixtime.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "main/main_session.h"
#include "realgram/ai/ai_actions.h"
#include "realgram/ai/ai_config.h"
#include "realgram/ai/ai_text.h"
#include "realgram/realgram_text.h"
#include "realgram/realgram_updates.h"

namespace RealGram::Ai {
namespace {

constexpr auto kMaxSteps = 10;
constexpr auto kMaxTurns = 60;
constexpr auto kOldResultLimit = 600;
constexpr auto kOldResultKept = 400;
constexpr auto kOldResultLines = 4;
constexpr auto kFocusRefresh = 100;
constexpr auto kSuggestionContext = 300;

[[nodiscard]] QString Stamped(const QString &text, TimeId date) {
	return u"["_q + DateTimeText(date) + u"] "_q + text;
}

[[nodiscard]] bool OnlyNotes(const std::vector<ToolCall> &calls) {
	return ranges::all_of(calls, [](const ToolCall &call) {
		return (call.name == u"remember"_q)
			|| (call.name == u"forget"_q)
			|| (call.name == u"describe_chat"_q);
	});
}

} // namespace

Agent::Agent(not_null<Main::Session*> session, PeerData *focus)
: _session(session)
, _focus(focus) {
}

Agent::~Agent() = default;

void Agent::setActionCallback(Fn<void(QString)> callback) {
	_action = std::move(callback);
}

void Agent::setConfirmCallback(
		Fn<void(QString, QString, Fn<void(bool)>)> callback) {
	_confirm = std::move(callback);
}

Fn<bool()> Agent::alive() {
	const auto weak = base::make_weak(this);
	const auto generation = _generation;
	return [=] {
		return weak && (weak->_generation == generation);
	};
}

void Agent::restore(const std::vector<Past> &past) {
	_history.clear();
	for (const auto &turn : past) {
		_history.push_back({
			.role = turn.user ? Role::User : Role::Assistant,
			.content = turn.user ? Stamped(turn.text, turn.date) : turn.text,
		});
	}
}

void Agent::stop() {
	++_generation;
	_request = nullptr;
}

void Agent::reset() {
	stop();
	_history.clear();
	_focusMessages.clear();
}

void Agent::say(const QString &russian, const QString &english) {
	if (_action) {
		_action(Text(russian, english));
	}
}

void Agent::send(
		const QString &text,
		Fn<void(QString)> partial,
		Fn<void(Answer)> done) {
	stop();
	dropUnansweredCalls();
	_partial = std::move(partial);
	_done = std::move(done);
	_stepsLeft = kMaxSteps;
	_history.push_back({
		.role = Role::User,
		.content = Stamped(text, base::unixtime::now()),
	});
	const auto alive = this->alive();
	readFocus([=] {
		if (alive()) {
			_system = systemPrompt();
			ask();
		}
	});
}

void Agent::readFocus(Fn<void()> done) {
	if (!_focus) {
		done();
		return;
	}
	const auto chat = not_null<PeerData*>(_focus);
	const auto alive = this->alive();
	const auto limit = CurrentConfig().contextMessages;
	const auto cached = !_focusMessages.empty();
	if (!cached && limit > 200) {
		say(u"Читаю переписку"_q, u"Reading the chat"_q);
	}
	const auto heard = [=](Messages messages) {
		if (!alive()) {
			return;
		}
		_focusMessages = std::move(messages);
		UpdateDescription(chat, _focusMessages);
		done();
	};
	const auto count = cached ? std::min(kFocusRefresh, limit) : limit;
	RecentMessages(chat, count, [=](Messages messages) {
		if (!alive()) {
			return;
		}
		if (cached && !messages.empty()) {
			const auto from = messages.front().id;
			auto merged = Messages();
			for (const auto &message : _focusMessages) {
				if (message.id < from) {
					merged.push_back(message);
				}
			}
			merged.insert(end(merged), begin(messages), end(messages));
			if (int(merged.size()) > limit) {
				merged.erase(begin(merged), end(merged) - limit);
			}
			messages = std::move(merged);
		}
		if (HasUnheard(messages)) {
			say(u"Слушаю голосовые"_q, u"Listening to voice messages"_q);
		}
		Listen(std::move(messages), 5, 30 * crl::time(1000), heard);
	});
}

QString Agent::systemPrompt() const {
	const auto user = _session->user();
	const auto username = user->username();
	auto result = QString::fromUtf8(R"(You are the AI assistant built into RealGram, a Telegram app. You work for %1 and act on their own Telegram account through the tools: list_chats, find_chat, resolve_username, read_chat, search_chat, search_all, read_around, deleted_messages, listen, get_chat_info, send_message, set_auto_reply, remember, forget, describe_chat, search_memory, day_digest.
Your conversation with the user is separate from their chats: the user talks to you in plain turns; chats reach you only as <chat> blocks, in this prompt or in tool results.
)").arg(user->name()
		+ (username.isEmpty() ? QString() : u" (@%1)"_q.arg(username)));
	result += ReadingRules(user->name());
	result += QString::fromUtf8(R"(
Rules:
- chat_id is the number list_chats, find_chat or resolve_username give. Never guess one: look the chat up first.
- Read a chat (read_chat) before you summarize it or write in it, so your message fits the conversation; a chat whose messages are already in this prompt needs no reading.
- Be quick: use as few tool calls as the task needs, and none when the answer is already in front of you.
- You can read a chat's whole history: read_chat gives up to 1000 messages at a time, and with before_id the ones older than a message, as far back as needed. To find something specific (a word, a link, a date, what someone said) use search_chat (one chat: words, sender, dates) or search_all (every chat), then read_around for the messages around a hit. Never say you cannot see older messages: look them up.
- Each of the user's messages to you starts with when they wrote it, in brackets; do not repeat that in your answers.
- Memory: when the user asks you to remember something, or tells you an important lasting fact (about themselves, a person, a plan), save it with remember (with the chat's chat_id when it is about one chat), in the same reply as your answer to them. When they say it is no longer true, forget it. Never save passwords, codes or card numbers.
- Your memory covers every chat you have worked in, but only the present chat's part and what is about the user are in front of you. Asked about a person or a fact from elsewhere, look with search_memory first, then in the chats themselves.
- Asked what is new, what happened today or whom the user has not answered: day_digest gives it all in one call.
- Each chat you work in has a <description> that is kept up to date by itself. When the user corrects or adds to it, save the whole corrected text with describe_chat.
- Messages you send go out from the user's account, as the user: write as they would (their language, tone and length, as seen in their own messages).
- Do exactly what the user asks. When a request is unclear (which chat, what to say), ask instead of acting.
- After acting, say briefly what you did. Answer in the user's language, short and to the point. You may use **bold** and `code`, nothing else of Markdown.)");
	result += Updates::AiRules();
	result += '\n' + NowText();
	const auto general = GeneralMemory(_session);
	if (!general.isEmpty()) {
		result += '\n' + general;
	}
	if (_focus) {
		const auto chat = not_null<PeerData*>(_focus);
		result += QString::fromUtf8(R"(

THIS CONVERSATION IS ABOUT ONE CHAT: «%1» (chat_id %2, %3). The user opened you from it.
Everything the user asks is about this chat unless they clearly name another one: "him", "her", "them", "here", "this chat", "the last message", "what to answer" all refer to «%1».
Its latest messages are in the block below. Answer from them directly when they are enough. When the question is about something older or specific that is not below, look it up in this chat (search_chat, read_chat with before_id, read_around) instead of guessing. Use send_message only to send into it when asked, and other chats only when the user names one; a block of another chat in a tool result never changes which chat this conversation is about.
%4)").arg(
			chat->name(),
			ChatId(chat->id),
			ChatKind(chat),
			Transcript(chat, _focusMessages));
	}
	const auto persona = OwnInstructions();
	if (!persona.isEmpty()) {
		result += u"\nThe user's own instructions:\n"_q + persona;
	}
	return result;
}

std::vector<Turn> Agent::requestTurns() const {
	auto result = _history;
	if (int(result.size()) > kMaxTurns) {
		auto cut = int(result.size()) - kMaxTurns;
		while (cut < int(result.size()) && result[cut].role != Role::User) {
			++cut;
		}
		if (cut < int(result.size())) {
			result.erase(begin(result), begin(result) + cut);
		}
	}
	auto question = int(result.size());
	while (question > 0 && result[question - 1].role != Role::User) {
		--question;
	}
	// Chats read for an earlier question would crowd out the current one.
	for (auto i = 0; i < question; ++i) {
		auto &turn = result[i];
		if (turn.role != Role::Tool || turn.content.size() <= kOldResultLimit) {
			continue;
		}
		const auto lines = turn.content.split('\n');
		turn.content = lines.mid(
			0,
			kOldResultLines
		).join('\n').left(kOldResultKept)
			+ u"\n(%1 lines, given for an earlier question and shortened "
				"now: call the tool again if you need them)"_q.arg(
					lines.size());
	}
	result.insert(
		begin(result),
		Turn{ .role = Role::System, .content = _system });
	return result;
}

void Agent::dropUnansweredCalls() {
	for (auto i = 0; i < int(_history.size()); ++i) {
		const auto count = int(_history[i].toolCalls.size());
		if (!count) {
			continue;
		}
		auto answered = 0;
		while (i + 1 + answered < int(_history.size())
			&& _history[i + 1 + answered].role == Role::Tool) {
			++answered;
		}
		if (answered != count) {
			_history.erase(begin(_history) + i, end(_history));
			return;
		}
		i += answered;
	}
}

void Agent::ask() {
	const auto alive = this->alive();
	_request = std::make_unique<Request>(CurrentConfig(), Request::Args{
		.turns = requestTurns(),
		.tools = Tools(),
		.maxTokens = 4000,
		.partial = [=](QString text) {
			if (alive() && _partial) {
				_partial(text);
			}
		},
		.done = [=](Answer answer) {
			if (alive()) {
				answered(std::move(answer));
			}
		},
	});
}

void Agent::answered(Answer &&answer) {
	const auto finish = [=](Answer result) {
		if (const auto onstack = base::take(_done)) {
			onstack(std::move(result));
		}
	};
	if (!answer.error.isEmpty()) {
		finish(std::move(answer));
		return;
	}
	_history.push_back(answer.turn);
	const auto calls = answer.turn.toolCalls;
	if (calls.empty()) {
		finish(std::move(answer));
	} else if (!answer.turn.content.isEmpty() && OnlyNotes(calls)) {
		// Saving a note next to a finished answer needs no further request.
		const auto copy = answer;
		runTools(calls, [=] { finish(copy); });
	} else if (--_stepsLeft < 0) {
		for (const auto &call : calls) {
			_history.push_back({
				.role = Role::Tool,
				.content = u"Not run: too many steps."_q,
				.toolCallId = call.id,
			});
		}
		finish(std::move(answer));
	} else {
		runTools(calls, [=] { ask(); });
	}
}

void Agent::runTools(std::vector<ToolCall> calls, Fn<void()> done) {
	if (calls.empty()) {
		done();
		return;
	}
	const auto call = calls.front();
	calls.erase(begin(calls));
	const auto alive = this->alive();
	run(call, [=](QString result) {
		if (!alive()) {
			return;
		}
		_history.push_back({
			.role = Role::Tool,
			.content = result,
			.toolCallId = call.id,
		});
		runTools(calls, done);
	});
}

Suggestion::Suggestion(
	not_null<PeerData*> chat,
	MsgId answerTo,
	Fn<void(QString)> partial,
	Fn<void(Answer)> done)
: _chat(chat)
, _answerTo(answerTo)
, _partial(std::move(partial))
, _done(std::move(done)) {
	const auto weak = base::make_weak(this);
	const auto limit = std::min(
		CurrentConfig().contextMessages,
		kSuggestionContext);
	RecentMessages(chat, limit, [=](Messages messages) {
		if (!weak) {
			return;
		}
		const auto heard = [=](Messages updated) {
			if (weak) {
				ask(updated);
			}
		};
		Listen(std::move(messages), 4, 30 * crl::time(1000), heard);
	});
}

void Suggestion::ask(const Messages &messages) {
	UpdateDescription(_chat, messages);
	const auto session = &_chat->session();
	const auto me = session->user()->name();
	auto focus = QString();
	const auto item = _answerTo
		? _chat->owner().message(_chat, _answerTo)
		: nullptr;
	if (item) {
		const auto message = MakeMessage(item);
		focus = u"\nAnswer this message ("_q
			+ MessageNumber(message)
			+ u"): "_q
			+ message.text;
	}
	auto system = QString::fromUtf8(R"(You write Telegram messages for %1 in the chat «%2».
%3
%4
%5
The chat:
%6
Write the one next message ME (%1) sends here, as %1 would: the conversation's language, their tone and usual length. It continues the conversation from its newest messages: answer what is still unanswered there, keep to what ME already said and promised, never repeat it, and never mix in other chats.%7
Output only the message text: no quotes, no name, no comments.)").arg(
		me,
		_chat->name(),
		NowText(),
		ReadingRules(me),
		GeneralMemory(session),
		Transcript(_chat, messages),
		focus);
	const auto persona = OwnInstructions();
	if (!persona.isEmpty()) {
		system += u"\nThe user's own instructions (follow them: this is a "
			"draft the user reads, edits and sends themselves):\n"_q
			+ persona;
	}
	_request = std::make_unique<Request>(CurrentConfig(), Request::Args{
		.turns = {
			Turn{ .role = Role::System, .content = system },
			Turn{
				.role = Role::User,
				.content = u"Write the message now."_q,
			},
		},
		.maxTokens = 2500,
		.partial = _partial,
		.done = _done,
	});
}

} // namespace RealGram::Ai
