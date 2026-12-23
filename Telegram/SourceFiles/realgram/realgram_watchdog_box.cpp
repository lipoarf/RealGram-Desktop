/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_watchdog_box.h"

#include "data/data_peer.h"
#include "data/data_session.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "realgram/ai/ai_config.h"
#include "realgram/ai/ai_watchdog.h"
#include "realgram/realgram_edit_box.h"
#include "realgram/realgram_icons.h"
#include "realgram/realgram_notice.h"
#include "realgram/realgram_text.h"
#include "realgram/realgram_ui.h"
#include "ui/layers/generic_box.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"

namespace RealGram {
namespace {

namespace Watch = Ai::Watch;

constexpr auto kRuleLimit = 300;
constexpr auto kWordsLimit = 1000;
constexpr auto kShownStems = 8;

using Container = not_null<Ui::VerticalLayout*>;
using Controller = not_null<Window::SessionController*>;

[[nodiscard]] QString PeerName(
		not_null<Main::Session*> session,
		PeerId id) {
	const auto peer = session->data().peerLoaded(id);
	return peer ? peer->name() : u"?"_q;
}

void EditRule(Controller controller, std::optional<Watch::Rule> rule) {
	const auto session = &controller->session();
	controller->show(Box(EditBox, EditBoxArgs{
		.title = Text(u"О чём сообщать"_q, u"What to Tell Me"_q),
		.value = rule ? rule->text : QString(),
		.placeholder = Text(
			u"Сообщи, если появятся билеты на концерт"_q,
			u"Tell me when concert tickets appear"_q),
		.limit = kRuleLimit,
		.multiline = true,
		.save = [=](const QString &value) {
			const auto text = value.trimmed();
			if (text.isEmpty() || (rule && rule->text == text)) {
				return;
			}
			auto updated = rule.value_or(Watch::Rule{
				.id = QDateTime::currentMSecsSinceEpoch(),
			});
			updated.text = text;
			Watch::PrepareRule(session, updated);
		},
	}));
}

void EditWords(Controller controller, const Watch::Rule &rule) {
	const auto session = &controller->session();
	controller->show(Box(EditBox, EditBoxArgs{
		.title = Text(
			u"Начала слов через запятую"_q,
			u"Beginnings of Words, by Commas"_q),
		.value = rule.stems.join(u", "_q),
		.placeholder = Text(
			u"билет, концерт, ticket"_q,
			u"ticket, concert"_q),
		.limit = kWordsLimit,
		.multiline = true,
		.save = [=](const QString &value) {
			static const auto separator = QRegularExpression(u"[,\n]"_q);
			for (auto current : Watch::Rules(session)) {
				if (current.id == rule.id) {
					current.stems = Watch::CleanStems(value.split(separator));
					Watch::SaveRule(session, current);
				}
			}
		},
	}));
}

void ShowRuleActions(Controller controller, const Watch::Rule &rule) {
	const auto session = &controller->session();
	const auto save = [=](Fn<void(Watch::Rule&)> change) {
		for (auto current : Watch::Rules(session)) {
			if (current.id == rule.id) {
				change(current);
				Watch::SaveRule(session, current);
			}
		}
	};
	auto items = std::vector<ActionItem>{
		{
			.title = rule.on
				? Text(u"Выключить"_q, u"Turn Off"_q)
				: Text(u"Включить"_q, u"Turn On"_q),
			.callback = [=] {
				save([&](Watch::Rule &current) { current.on = !rule.on; });
			},
		},
		{
			.title = Text(u"Изменить правило"_q, u"Change the Rule"_q),
			.callback = [=] { EditRule(controller, rule); },
		},
		{
			.title = Text(u"Изменить слова"_q, u"Change the Words"_q),
			.callback = [=] { EditWords(controller, rule); },
		},
		{
			.title = Text(u"Следить в одном чате"_q, u"Watch One Chat"_q),
			.callback = [=] {
				ChooseChat(
					controller,
					Text(u"Где следить"_q, u"Where to Watch"_q),
					nullptr,
					[=](not_null<PeerData*> chat) {
						save([&](Watch::Rule &current) {
							current.chat = chat->id;
						});
					});
			},
		},
	};
	if (rule.chat) {
		items.push_back({
			.title = Text(u"Следить везде"_q, u"Watch Everywhere"_q),
			.callback = [=] {
				save([](Watch::Rule &current) { current.chat = 0; });
			},
		});
	}
	items.push_back({
		.title = Text(u"Удалить"_q, u"Delete"_q),
		.callback = [=] { Watch::RemoveRule(session, rule.id); },
		.danger = true,
	});
	ShowActions(controller, rule.text, std::move(items));
}

[[nodiscard]] QString RuleDetails(
		not_null<Main::Session*> session,
		const Watch::Rule &rule) {
	auto result = QStringList();
	if (!rule.on) {
		result.push_back(Text(u"выключено"_q, u"off"_q));
	}
	result.push_back(rule.chat
		? (u"«"_q + PeerName(session, rule.chat) + u"»"_q)
		: Text(u"во всех чатах"_q, u"in all chats"_q));
	if (Watch::Preparing(rule.id)) {
		result.push_back(Text(
			u"ИИ подбирает слова…"_q,
			u"the AI is choosing words…"_q));
	} else if (rule.stems.isEmpty()) {
		result.push_back(Text(
			u"нет слов: добавьте, иначе не работает"_q,
			u"no words: add some, or it does nothing"_q));
	} else {
		result.push_back(Text(u"слова: "_q, u"words: "_q)
			+ rule.stems.mid(0, kShownStems).join(u", "_q)
			+ (rule.stems.size() > kShownStems ? u"…"_q : QString()));
	}
	return result.join(u" · "_q);
}

} // namespace

void WatchdogBox(not_null<Ui::GenericBox*> box, Controller controller) {
	const auto session = &controller->session();
	box->setTitle(TextValue(u"Сторож"_q, u"Watchdog"_q));
	box->setWidth(st::boxWideWidth);
	AddHero(
		box->verticalLayout(),
		Colors::Orange(),
		st::menuIconNotifications,
		Text(
			u"Следит за чатами и каналами и сообщает, когда появится то, что "
				"вы ждёте."_q,
			u"Watches chats and channels and tells you when what you wait "
				"for appears."_q));
	auto changes = rpl::merge(Watch::Changes(), Ai::ConfigChanges());
	AddRefreshed(box, std::move(changes), [=](Container container) {
		AddHeader(container, Text(u"О чём сообщать"_q, u"What to Tell Me"_q));
		for (const auto &rule : Watch::Rules(session)) {
			AddTextRow(
				container,
				rule.text,
				QString(),
				RuleDetails(session, rule),
				[=] { ShowRuleActions(controller, rule); });
		}
		AddIconRow(
			container,
			st::menuIconAdd,
			Text(u"Добавить правило"_q, u"Add a Rule"_q),
			[=] { EditRule(controller, std::nullopt); });
		AddFooter(container, Text(
			u"Напишите обычными словами, что искать. Сторож смотрит все "
				"новые сообщения, даже в чатах без звука, пока RealGram "
				"запущен. Слова ищутся на этом компьютере. ИИ получает "
				"только сообщения, где они нашлись."_q,
			u"Say in plain words what to look for. The watchdog looks "
				"through all new messages, muted chats included, while "
				"RealGram is running. Words are looked for on this computer; "
				"the AI gets only the messages that have them."_q)
			+ (Ai::CurrentConfig().ready()
				? QString()
				: (u"\n\n"_q + Text(
					u"ИИ не настроен: сторож сработает на любое совпадение "
						"слов."_q,
					u"The AI is not set up: any match of words will do."_q))));

		const auto hits = Watch::Hits(session);
		if (hits.empty()) {
			return;
		}
		AddHeader(container, Text(u"Что нашёл"_q, u"What It Found"_q));
		for (const auto &hit : hits | ranges::views::reverse) {
			const auto id = hit.chat;
			const auto messageId = hit.messageId;
			AddTextRow(
				container,
				PeerName(session, id),
				(hit.reason.isEmpty() ? hit.rule : hit.reason)
					+ '\n'
					+ OneLine(hit.text),
				ShortDate(hit.date),
				[=] {
					if (const auto peer = session->data().peerLoaded(id)) {
						OpenChat(peer, QString(), messageId);
					}
				});
		}
		AddDangerRow(
			container,
			Text(u"Очистить список"_q, u"Clear the List"_q),
			[=] { Watch::ClearHits(session); });
	});
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
}

} // namespace RealGram
