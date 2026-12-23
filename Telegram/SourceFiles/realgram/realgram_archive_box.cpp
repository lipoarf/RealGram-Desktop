/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_archive_box.h"

#include "apiwrap.h"
#include "ayu/ui/message_history/history_section.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "realgram/realgram_icons.h"
#include "realgram/realgram_kept.h"
#include "realgram/realgram_notice.h"
#include "realgram/realgram_text.h"
#include "realgram/realgram_ui.h"
#include "ui/layers/generic_box.h"
#include "ui/text/format_values.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_widgets.h"

namespace RealGram {
namespace {

using Container = not_null<Ui::VerticalLayout*>;
using Controller = not_null<Window::SessionController*>;

constexpr auto kMaxRows = 200;

enum class Filter {
	All,
	Deleted,
	Edited,
};

[[nodiscard]] QString FilterTitle(Filter filter) {
	switch (filter) {
	case Filter::All: return Text(u"Все"_q, u"All"_q);
	case Filter::Deleted: return Text(u"Удалённые"_q, u"Deleted"_q);
	case Filter::Edited: return Text(u"Изменённые"_q, u"Edited"_q);
	}
	Unexpected("Filter in RealGram::FilterTitle.");
}

void ShowDeleted(Controller controller, not_null<PeerData*> peer) {
	controller->hideLayer();
	controller->showSection(
		std::make_shared<MessageHistory::SectionMemento>(
			peer,
			FullMsgId(),
			0));
}

// The history of a message can be shown only while the message is there.
void ShowEdits(Controller controller, not_null<PeerData*> peer, MsgId id) {
	const auto show = [=] {
		if (!controller->session().data().message(peer->id, id)) {
			controller->showToast(Text(
				u"Этого сообщения в чате больше нет."_q,
				u"The message is no longer in the chat."_q));
			return;
		}
		controller->hideLayer();
		controller->showSection(
			std::make_shared<MessageHistory::SectionMemento>(
				peer,
				FullMsgId(peer->id, id),
				0));
	};
	if (controller->session().data().message(peer->id, id)) {
		show();
	} else {
		controller->session().api().requestMessageData(
			peer,
			id,
			crl::guard(controller, show));
	}
}

void ShowItem(Controller controller, const Kept::Item &item) {
	const auto peer = item.peer;
	const auto id = item.id;
	ShowActions(controller, item.text, {
		{
			.title = item.deleted
				? Text(
					u"Все удалённые в этом чате"_q,
					u"All Deleted in This Chat"_q)
				: Text(u"История правок"_q, u"Edit History"_q),
			.callback = [=, deleted = item.deleted] {
				if (deleted) {
					ShowDeleted(controller, peer);
				} else {
					ShowEdits(controller, peer, id);
				}
			},
		},
		{
			.title = Text(u"Открыть чат"_q, u"Open the Chat"_q),
			.callback = [=, deleted = item.deleted] {
				OpenChat(peer, QString(), deleted ? MsgId() : id);
			},
		},
	});
}

[[nodiscard]] QString SizeText(int64 size) {
	return Ui::FormatSizeText(size);
}

[[nodiscard]] QString DaysText(int days) {
	return days
		? Text(u"%1 дней"_q, u"%1 days"_q).arg(days)
		: Text(u"Всегда"_q, u"For ever"_q);
}

} // namespace

void ArchiveBox(not_null<Ui::GenericBox*> box, Controller controller) {
	struct State {
		std::optional<std::vector<Kept::Item>> items;
		rpl::variable<QString> query;
		rpl::variable<Filter> filter = Filter::All;
		rpl::event_stream<> loaded;
	};
	const auto state = box->lifetime().make_state<State>();
	box->setTitle(TextValue(
		u"Удалённые и изменённые"_q,
		u"Deleted and Edited"_q));
	box->setWidth(st::boxWideWidth);
	AddHero(box->verticalLayout(), Colors::Red(), st::menuIconRestore, Text(
		u"Всё, что удалили или исправили в ваших чатах."_q,
		u"Everything deleted or edited in your chats."_q));
	const auto search = box->addRow(object_ptr<Ui::InputField>(
		box,
		st::defaultInputField,
		TextValue(u"Имя или слова"_q, u"Name or words"_q)));
	search->changes() | rpl::on_next([=] {
		state->query = search->getLastText().trimmed().toLower();
	}, search->lifetime());
	Kept::Load(
		&controller->session(),
		crl::guard(box, [=](std::vector<Kept::Item> items) {
			state->items = std::move(items);
			state->loaded.fire({});
		}));

	auto changes = rpl::merge(
		state->loaded.events(),
		state->query.changes() | rpl::to_empty,
		state->filter.changes() | rpl::to_empty);
	AddRefreshed(box, std::move(changes), [=](Container container) {
		const auto filter = state->filter.current();
		AddRow(container, Text(u"Показывать"_q, u"Show"_q), [=] {
			auto choices = std::vector<ChoiceItem>();
			for (const auto value : {
					Filter::All,
					Filter::Deleted,
					Filter::Edited }) {
				choices.push_back({
					.title = FilterTitle(value),
					.chosen = (value == filter),
					.callback = [=] { state->filter = value; },
				});
			}
			ShowChoice(
				controller,
				Text(u"Показывать"_q, u"Show"_q),
				std::move(choices));
		}, FilterTitle(filter));
		AddFooter(container);
		if (!state->items) {
			AddNote(container, Text(u"Собираю…"_q, u"Gathering…"_q));
			return;
		}
		const auto words = state->query.current().split(
			' ',
			Qt::SkipEmptyParts);
		const auto matches = [&](const Kept::Item &item) {
			if ((filter == Filter::Deleted && !item.deleted)
				|| (filter == Filter::Edited && item.deleted)) {
				return false;
			} else if (words.isEmpty()) {
				return true;
			}
			const auto text = (item.peer->name()
				+ ' '
				+ (item.author ? item.author->name() : QString())
				+ ' '
				+ item.text).toLower();
			return ranges::all_of(words, [&](const QString &word) {
				return text.contains(word);
			});
		};
		auto found = 0;
		for (const auto &item : *state->items) {
			if (!matches(item) || ++found > kMaxRows) {
				continue;
			}
			const auto author = (item.author && item.author != item.peer)
				? (item.author->name() + u": "_q)
				: QString();
			AddPeerRow(
				container,
				item.peer,
				((item.deleted
					? Text(u"Удалено: "_q, u"Deleted: "_q)
					: Text(u"Было: "_q, u"Before: "_q))
					+ author
					+ OneLine(item.text)),
				[=] { ShowItem(controller, item); },
				ShortDate(item.date));
		}
		if (state->items->empty()) {
			AddNote(container, Text(
				u"Пока никто ничего не удалял и не менял. Сюда попадает то, "
					"что RealGram сохранил, пока был запущен."_q,
				u"Nobody has deleted or changed anything yet. What RealGram "
					"kept while it was running shows up here."_q));
		} else if (!found) {
			AddNote(container, Text(
				u"Ничего не нашлось."_q,
				u"Nothing found."_q));
		} else if (found > kMaxRows) {
			AddNote(container, Text(
				u"Показаны последние %1 из %2. Остальное найдёт поиск."_q,
				u"The last %1 of %2 are shown. Search finds the rest."_q
			).arg(kMaxRows).arg(found));
		}
	});
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
}

void StorageBox(not_null<Ui::GenericBox*> box, Controller controller) {
	struct State {
		std::optional<Kept::Usage> usage;
		rpl::event_stream<> changes;
	};
	const auto session = &controller->session();
	const auto state = box->lifetime().make_state<State>();
	const auto reload = crl::guard(box, [=] {
		Kept::CountUsage(session, crl::guard(box, [=](Kept::Usage usage) {
			state->usage = std::move(usage);
			state->changes.fire({});
		}));
	});
	reload();

	box->setTitle(TextValue(u"Хранилище"_q, u"Storage"_q));
	box->setWidth(st::boxWideWidth);
	AddHero(box->verticalLayout(), Colors::Gray(), st::menuIconStorage, Text(
		u"Сколько места занимают удалённые и изменённые сообщения."_q,
		u"How much space deleted and edited messages take."_q));
	const auto setDays = [=](int days) {
		const auto was = Kept::KeepDays();
		const auto apply = [=] {
			Kept::SetKeepDays(days);
			state->changes.fire({});
			Kept::ClearOld(session, reload);
		};
		if (days == was) {
			return;
		} else if (!days || (was && days > was)) {
			apply();
		} else {
			ShowConfirm(controller, Text(
				u"Всё, что сохранено больше %1 дней назад, сотрётся сейчас и "
					"будет стираться дальше."_q,
				u"Everything kept more than %1 days ago will be deleted now, "
					"and so on from now."_q).arg(days),
				Text(u"Хранить %1 дней"_q, u"Keep for %1 Days"_q).arg(days),
				apply);
		}
	};
	AddRefreshed(box, state->changes.events(), [=](Container container) {
		AddHeader(container, Text(u"Занято"_q, u"In Use"_q));
		const auto &usage = state->usage;
		if (!usage) {
			AddNote(container, Text(u"Считаю…"_q, u"Counting…"_q));
			return;
		}
		AddRow(
			container,
			Text(u"Удалённые сообщения"_q, u"Deleted messages"_q),
			nullptr,
			QString::number(usage->deleted));
		AddRow(
			container,
			Text(u"Правки"_q, u"Edits"_q),
			nullptr,
			QString::number(usage->edited));
		AddRow(
			container,
			Text(u"Тексты"_q, u"Texts"_q),
			nullptr,
			SizeText(usage->size));
		if (usage->deleted + usage->edited > 0) {
			AddDangerRow(
				container,
				Text(u"Очистить всё"_q, u"Clear Everything"_q),
				[=] {
					ShowConfirm(controller, Text(
						u"Сохранённые удалённые сообщения и история правок "
							"этого аккаунта сотрутся навсегда."_q,
						u"This account's kept deleted messages and edit "
							"history will be gone for good."_q),
						Text(u"Очистить всё"_q, u"Clear Everything"_q),
						[=] { Kept::Clear(session, nullptr, reload); });
				});
		}
		AddFooter(container, Text(
			u"Считается этот аккаунт. Обычный кэш Telegram чистится отдельно: "
				"Настройки ▸ Продвинутые ▸ Управление хранилищем."_q,
			u"This account only. Telegram's own cache is cleared separately: "
				"Settings ▸ Advanced ▸ Manage local storage."_q));

		AddRow(
			container,
			Text(u"Сколько хранить"_q, u"How Long to Keep"_q),
			[=] {
				auto items = std::vector<ChoiceItem>();
				for (const auto days : { 0, 90, 30, 7 }) {
					items.push_back({
						.title = DaysText(days),
						.chosen = (days == Kept::KeepDays()),
						.callback = [=] { setDays(days); },
					});
				}
				ShowChoice(
					controller,
					Text(u"Сколько хранить"_q, u"How Long to Keep"_q),
					std::move(items));
			},
			DaysText(Kept::KeepDays()));
		AddFooter(container, Text(
			u"Более старое стирается само раз в день. Действует для всех "
				"аккаунтов."_q,
			u"Older ones are deleted by themselves once a day. Applies to "
				"all accounts."_q));

		if (usage->chats.empty()) {
			return;
		}
		AddHeader(container, Text(u"По чатам"_q, u"By Chat"_q));
		for (const auto &chat : usage->chats) {
			auto parts = QStringList();
			if (chat.deleted) {
				parts.push_back(Text(
					u"удалённых: %1"_q,
					u"deleted: %1"_q).arg(chat.deleted));
			}
			if (chat.edited) {
				parts.push_back(Text(
					u"правок: %1"_q,
					u"edits: %1"_q).arg(chat.edited));
			}
			const auto peer = chat.peer;
			AddPeerRow(container, peer, parts.join(u", "_q), [=] {
				auto actions = std::vector<ActionItem>();
				if (chat.deleted) {
					actions.push_back({
						.title = Text(
							u"Показать удалённые"_q,
							u"Show Deleted Messages"_q),
						.callback = [=] { ShowDeleted(controller, peer); },
					});
				}
				actions.push_back({
					.title = Text(
						u"Очистить этот чат"_q,
						u"Clear This Chat"_q),
					.callback = [=] {
						ShowConfirm(controller, Text(
							u"Копии удалённых сообщений и история правок "
								"этого чата сотрутся навсегда. Сам чат "
								"останется."_q,
							u"This chat's kept messages and edit history will "
								"be gone for good. The chat itself stays."_q),
							Text(u"Очистить"_q, u"Clear"_q),
							[=] { Kept::Clear(session, peer, reload); });
					},
					.danger = true,
				});
				ShowActions(controller, peer->name(), std::move(actions));
			}, SizeText(chat.size));
		}
	});
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
}

} // namespace RealGram
