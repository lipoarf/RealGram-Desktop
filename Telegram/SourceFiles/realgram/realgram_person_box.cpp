/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_person_box.h"

#include "base/unixtime.h"
#include "calls/calls_instance.h"
#include "core/application.h"
#include "data/data_birthday.h"
#include "data/data_changes.h"
#include "data/data_peer_values.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "realgram/ai/ai_client.h"
#include "realgram/ai/ai_config.h"
#include "realgram/ai/ai_messages.h"
#include "realgram/ai/ai_person.h"
#include "realgram/realgram_memory_box.h"
#include "realgram/realgram_notice.h"
#include "realgram/realgram_text.h"
#include "realgram/realgram_ui.h"
#include "ui/layers/generic_box.h"
#include "ui/text/format_values.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"

#include <QtCore/QDate>
#include <QtGui/QClipboard>
#include <QtGui/QGuiApplication>

namespace RealGram {
namespace {

using Container = not_null<Ui::VerticalLayout*>;
using Controller = not_null<Window::SessionController*>;

constexpr auto kMessages = 200;
constexpr auto kNewTalkAfter = TimeId(6 * 60 * 60);
constexpr auto kEnoughTalks = 3;

// "15 мая, через 12 дн. · исполнится 25"
[[nodiscard]] QString BirthdayLine(Data::Birthday birthday) {
	const auto today = QDate::currentDate();
	const auto in = [&](int year) {
		const auto result = QDate(year, birthday.month(), birthday.day());
		// February 29 in a year without one.
		return result.isValid() ? result : QDate(year, 3, 1);
	};
	auto next = in(today.year());
	if (next < today) {
		next = in(today.year() + 1);
	}
	const auto days = int(today.daysTo(next));
	auto result = QLocale(Text(u"ru"_q, u"en"_q)).toString(
		next,
		Text(u"d MMMM"_q, u"MMMM d"_q));
	result += !days
		? Text(u", сегодня!"_q, u", today!"_q)
		: (days == 1)
		? Text(u", завтра"_q, u", tomorrow"_q)
		: Text(u", через %1 дн."_q, u", in %1 days"_q).arg(days);
	if (birthday.year()) {
		result += Text(u" · исполнится %1"_q, u" · turning %1"_q).arg(
			next.year() - birthday.year());
	}
	return result;
}

struct Talks {
	int mine = 0;
	int theirs = 0;
	int count = 0;
	TimeId last = 0;
	bool lastMine = false;
};
// Who begins to talk after a break.
[[nodiscard]] Talks CountTalks(const Ai::Messages &messages) {
	auto result = Talks();
	for (const auto &message : messages) {
		if (message.deletedAt || !IsServerMsgId(message.id)) {
			continue;
		}
		if (result.last && message.date - result.last >= kNewTalkAfter) {
			++(message.out ? result.mine : result.theirs);
		}
		++result.count;
		result.last = message.date;
		result.lastMine = message.out;
	}
	return result;
}

struct State {
	std::optional<Ai::PersonCard> card;
	Ai::Messages recent;
	std::unique_ptr<Ai::Request> request;
	QString problem;
	rpl::event_stream<> changes;
	bool loading = false;
};

void Refresh(
		not_null<Ui::GenericBox*> box,
		not_null<State*> state,
		not_null<PeerData*> chat) {
	if (state->loading) {
		return;
	} else if (!Ai::CurrentConfig().ready()) {
		state->problem = Text(
			u"ИИ не настроен: добавьте ключ в настройках ИИ."_q,
			u"The AI is not set up: add a key in AI Settings."_q);
		state->changes.fire({});
		return;
	}
	state->loading = true;
	state->problem = QString();
	state->changes.fire({});
	const auto done = [=](
			std::optional<Ai::PersonCard> card,
			const QString &problem) {
		state->loading = false;
		state->problem = problem;
		if (card) {
			state->card = std::move(card);
		}
		state->changes.fire({});
	};
	Ai::RecentMessages(chat, kMessages, crl::guard(box, [=](
			Ai::Messages messages) {
		state->recent = std::move(messages);
		state->request = Ai::MakeCard(
			chat,
			state->recent,
			crl::guard(box, done));
	}));
}

void AddFact(
		Container container,
		const QString &title,
		const QString &text,
		Fn<void()> callback = nullptr) {
	AddRow(container, title, std::move(callback), text);
}

void AddList(
		Container container,
		const QString &title,
		const QStringList &items) {
	if (items.isEmpty()) {
		return;
	}
	AddHeader(container, title);
	for (const auto &item : items) {
		AddTextRow(container, QString(), item, QString(), nullptr);
	}
	AddFooter(container);
}

} // namespace

bool HasPersonCard(not_null<PeerData*> chat) {
	const auto user = chat->asUser();
	return user
		&& !user->isSelf()
		&& !user->isBot()
		&& !user->isServiceUser()
		&& !user->isRepliesChat();
}

void PersonBox(
		not_null<Ui::GenericBox*> box,
		Controller controller,
		not_null<PeerData*> chat) {
	const auto user = chat->asUser();
	Expects(user != nullptr);

	const auto state = box->lifetime().make_state<State>();
	state->card = Ai::SavedCard(chat);
	chat->updateFull();
	box->setTitle(TextValue(u"Карточка человека"_q, u"Person Card"_q));
	box->setWidth(st::boxWideWidth);
	const auto refresh = [=] { Refresh(box, state, chat); };
	if (!state->card && Ai::CurrentConfig().ready()) {
		refresh();
	} else {
		Ai::RecentMessages(chat, kMessages, crl::guard(box, [=](
				Ai::Messages messages) {
			state->recent = std::move(messages);
			state->changes.fire({});
		}));
	}

	using Flag = Data::PeerUpdate::Flag;
	auto changes = rpl::merge(
		state->changes.events(),
		chat->session().changes().peerUpdates(
			chat,
			Flag::Birthday | Flag::PhoneNumber | Flag::Username
		) | rpl::to_empty);
	AddRefreshed(box, std::move(changes), [=](Container container) {
		const auto copy = [=](const QString &text) {
			return [=] {
				QGuiApplication::clipboard()->setText(text);
				controller->showToast(Text(u"Скопировано."_q, u"Copied."_q));
			};
		};
		AddPersonHero(
			container,
			chat,
			Data::OnlineText(user, base::unixtime::now()));
		AddActionBar(container, {
			{
				&st::menuIconChatBubble,
				Text(u"Чат"_q, u"Message"_q),
				[=] { OpenChat(chat); },
			},
			{
				&st::menuIconPhone,
				Text(u"Звонок"_q, u"Call"_q),
				[=] { Core::App().calls().startOutgoingCall(user, {}); },
			},
			{
				&st::menuIconStorage,
				Text(u"Память"_q, u"Memory"_q),
				[=] { controller->show(Box(ChatMemoryBox, controller, chat)); },
			},
			{
				&st::menuIconBot,
				(state->loading
					? Text(u"Читаю…"_q, u"Reading…"_q)
					: state->card
					? Text(u"Обновить"_q, u"Refresh"_q)
					: Text(u"Составить"_q, u"Make"_q)),
				refresh,
			},
		});

		const auto &card = state->card;
		if (card && !card->about.isEmpty()) {
			AddHeader(container, Text(u"Кто это"_q, u"Who They Are"_q));
			AddTextRow(container, QString(), card->about, QString(), nullptr);
			AddFooter(container);
		}
		auto facts = false;
		if (!user->phone().isEmpty()) {
			const auto phone = Ui::FormatPhone(user->phone());
			AddFact(
				container,
				Text(u"Телефон"_q, u"Mobile"_q),
				phone,
				copy(phone));
			facts = true;
		}
		if (!user->username().isEmpty()) {
			const auto username = '@' + user->username();
			AddFact(
				container,
				Text(u"Имя пользователя"_q, u"Username"_q),
				username,
				copy(username));
			facts = true;
		}
		if (const auto birthday = user->birthday()) {
			AddFact(
				container,
				Text(u"День рождения"_q, u"Birthday"_q),
				BirthdayLine(birthday));
			facts = true;
		}
		const auto talks = CountTalks(state->recent);
		if (talks.last) {
			AddFact(
				container,
				Text(u"Последнее сообщение"_q, u"Last Message"_q),
				ShortDate(talks.last) + u", "_q + (talks.lastMine
					? Text(u"ваше"_q, u"yours"_q)
					: Text(u"от собеседника"_q, u"theirs"_q)));
			facts = true;
		}
		if (talks.mine + talks.theirs >= kEnoughTalks) {
			AddFact(
				container,
				Text(u"Кто пишет первым"_q, u"Who Writes First"_q),
				Text(
					u"вы: %1, собеседник: %2"_q,
					u"you: %1, they: %2"_q
				).arg(talks.mine).arg(talks.theirs));
			facts = true;
		}
		if (facts) {
			AddFooter(container);
		}

		if (card) {
			AddList(
				container,
				Text(u"Договорились"_q, u"Agreed"_q),
				card->agreements);
			AddList(
				container,
				Text(u"Важные даты"_q, u"Dates"_q),
				card->dates);
			AddList(
				container,
				Text(u"Любит и не любит"_q, u"Likes and Dislikes"_q),
				card->likes);
			AddList(
				container,
				Text(u"О чём говорили"_q, u"Lately"_q),
				card->topics);
			if (!card->ideas.isEmpty()) {
				AddHeader(
					container,
					Text(u"О чём написать"_q, u"What to Write"_q));
				for (const auto &idea : card->ideas) {
					AddTextRow(container, QString(), idea, QString(), [=] {
						OpenChat(chat, idea);
					});
				}
				AddFooter(container, Text(
					u"Нажмите, и текст окажется в поле ввода чата. Отправите "
						"сами."_q,
					u"Click to put the text into the chat's field. You send "
						"it yourself."_q));
			}
		}
		if (state->loading) {
			AddNote(container, Text(
				u"ИИ читает переписку…"_q,
				u"The AI is reading the chat…"_q));
		} else if (!state->problem.isEmpty()) {
			AddNote(container, state->problem);
		}
		AddNote(container, (card
			? Text(u"Обновлено %1. "_q, u"Updated %1. "_q).arg(
				ShortDate(card->createdAt))
			: QString()) + Text(
				u"Составляет ИИ по своей памяти и последним 200 сообщениям "
					"чата. Он может ошибиться."_q,
				u"Made by the AI from its memory and the chat's last 200 "
					"messages. It can be wrong."_q));
	});
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
}

} // namespace RealGram
