/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_replies_box.h"

#include "data/data_peer.h"
#include "data/data_session.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "realgram/ai/ai_actions.h"
#include "realgram/ai/ai_config.h"
#include "realgram/ai/ai_guest.h"
#include "realgram/ai/ai_journal.h"
#include "realgram/ai/ai_manners.h"
#include "realgram/realgram_edit_box.h"
#include "realgram/realgram_icons.h"
#include "realgram/realgram_memory_box.h"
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

using namespace Ai;

constexpr auto kShownEntries = 30;
constexpr auto kMoodLimit = 500;
constexpr auto kNameLimit = 40;
constexpr auto kMannerLimit = 500;

using Container = not_null<Ui::VerticalLayout*>;
using Controller = not_null<Window::SessionController*>;

[[nodiscard]] QString NoKeyText() {
	return CurrentConfig().ready()
		? QString()
		: (u"\n\n"_q + Text(
			u"ИИ не настроен: добавьте ключ в настройках ИИ."_q,
			u"The AI is not set up: add a key in AI Settings."_q));
}

[[nodiscard]] QString PeerName(
		not_null<Main::Session*> session,
		PeerId id) {
	const auto peer = session->data().peerLoaded(id);
	return peer ? peer->name() : u"?"_q;
}

[[nodiscard]] std::vector<not_null<PeerData*>> Loaded(
		not_null<Main::Session*> session,
		const std::vector<PeerId> &ids) {
	auto result = std::vector<not_null<PeerData*>>();
	for (const auto &id : ids) {
		if (const auto peer = session->data().peerLoaded(id)) {
			result.push_back(peer);
		}
	}
	ranges::sort(result, ranges::less(), [](not_null<PeerData*> peer) {
		return peer->name().toLower();
	});
	return result;
}

void AddStop(Container container, const QString &about) {
	AddSwitch(
		container,
		Text(u"Стоп"_q, u"Stop"_q),
		AutoReplyPaused(),
		[](bool value) { SetAutoReplyPaused(value); });
	AddFooter(container, about + NoKeyText());
}

void AddJournal(
		Container container,
		Controller controller,
		const std::vector<Journal::Entry> &entries,
		int limit,
		Fn<void(not_null<PeerData*>)> chosen) {
	const auto session = &controller->session();
	auto shown = 0;
	for (const auto &entry : entries | ranges::views::reverse) {
		if (shown++ == limit) {
			break;
		}
		const auto id = entry.chat;
		AddTextRow(
			container,
			PeerName(session, id),
			Journal::EntryText(entry),
			ShortDate(entry.date),
			[=] {
				if (const auto peer = session->data().peerLoaded(id)) {
					chosen(peer);
				}
			});
	}
}

void ShowChatReply(Controller controller, not_null<PeerData*> chat) {
	controller->show(Box(ChatReplyBox, controller, chat));
}

void ShowReplyActions(Controller controller, not_null<PeerData*> chat) {
	const auto enabled = AutoReplyEnabled(chat);
	ShowActions(controller, chat->name(), {
		{
			.title = Text(u"Открыть чат"_q, u"Open the Chat"_q),
			.callback = [=] { OpenChat(chat); },
		},
		{
			.title = Text(u"Настроение и группа"_q, u"Mood and Group"_q),
			.callback = [=] { ShowChatReply(controller, chat); },
		},
		{
			.title = Text(
				u"Что ИИ знает об этом чате"_q,
				u"What the AI Knows About This Chat"_q),
			.callback = [=] {
				controller->show(Box(ChatMemoryBox, controller, chat));
			},
		},
		{
			.title = enabled
				? Text(u"Выключить автоответ"_q, u"Turn Auto-Reply Off"_q)
				: Text(u"Включить автоответ"_q, u"Turn Auto-Reply On"_q),
			.callback = [=] { SetAutoReplyEnabled(chat, !enabled); },
			.danger = enabled,
		},
	});
}

void ChooseMood(
		Controller controller,
		Mood current,
		Fn<void(Mood)> chosen,
		bool withCustom,
		std::optional<QString> inherited = std::nullopt,
		Fn<void()> inherit = nullptr) {
	auto items = std::vector<ChoiceItem>();
	if (inherited) {
		items.push_back({
			.title = *inherited,
			.chosen = !inherit,
			.callback = inherit ? inherit : [] {},
		});
	}
	for (auto i = 0; i != kMoodsCount; ++i) {
		const auto mood = Mood(i);
		if (mood == Mood::Custom && !withCustom) {
			continue;
		}
		items.push_back({
			.title = MoodTitle(mood),
			.chosen = (!inherited || inherit) && (mood == current),
			.callback = [=] { chosen(mood); },
		});
	}
	ShowChoice(
		controller,
		Text(u"Настроение"_q, u"Mood"_q),
		std::move(items));
}

void ChooseChatMood(Controller controller, not_null<PeerData*> chat) {
	const auto session = &controller->session();
	const auto own = Manners::MoodOf(session, chat->id);
	const auto group = Manners::GroupOf(session, chat->id);
	const auto words = own ? own->customText : QString();
	const auto chosen = [=](Mood mood) {
		if (mood != Mood::Custom) {
			// The words of the own mood are kept for the next time.
			Manners::SetMood(session, chat->id, ChatMood{ mood, words });
			return;
		}
		controller->show(Box(EditBox, EditBoxArgs{
			.title = Text(u"Своё настроение"_q, u"My Own Mood"_q),
			.value = words,
			.placeholder = Text(
				u"Устал после работы, отвечаю коротко, но без обид"_q,
				u"Tired after work, short answers, no hard feelings"_q),
			.limit = kMoodLimit,
			.multiline = true,
			.save = [=](const QString &value) {
				if (!value.trimmed().isEmpty()) {
					Manners::SetMood(session, chat->id, ChatMood{
						Mood::Custom,
						value.trimmed(),
					});
				}
			},
		}));
	};
	ChooseMood(
		controller,
		own ? own->mood : Mood::Usual,
		chosen,
		true,
		(group
			? std::make_optional(Text(
				u"Как у группы «%1»: %2"_q,
				u"As the Group «%1»: %2"_q).arg(
					group->name,
					MoodTitle(group->mood)))
			: std::nullopt),
		((group && own)
			? Fn<void()>([=] {
				Manners::SetMood(session, chat->id, std::nullopt);
			})
			: nullptr));
}

void GroupBox(
	not_null<Ui::GenericBox*> box,
	Controller controller,
	int64 id);

void ChooseGroup(Controller controller, not_null<PeerData*> chat) {
	const auto session = &controller->session();
	const auto current = Manners::GroupOf(session, chat->id);
	auto items = std::vector<ChoiceItem>{ {
		.title = Text(u"Без группы"_q, u"No Group"_q),
		.chosen = !current,
		.callback = [=] { Manners::MoveToGroup(session, chat->id, 0); },
	} };
	for (const auto &group : Manners::Groups(session)) {
		const auto id = group.id;
		items.push_back({
			.title = group.name,
			.chosen = current && (current->id == id),
			.callback = [=] {
				Manners::MoveToGroup(session, chat->id, id);
			},
		});
	}
	ShowChoice(
		controller,
		Text(u"Группа"_q, u"Group"_q),
		std::move(items));
}

void AddGroup(Controller controller) {
	const auto session = &controller->session();
	const auto add = [=](const QString &name, const QString &manner) {
		const auto id = Manners::AddGroup(session, name, manner);
		controller->show(Box(GroupBox, controller, id));
	};
	auto items = std::vector<ActionItem>();
	const auto groups = Manners::Groups(session);
	for (const auto &item : GroupTemplates()) {
		if (!ranges::contains(groups, item.name, &PeopleGroup::name)) {
			items.push_back({
				.title = item.name,
				.callback = [=] { add(item.name, item.manner); },
			});
		}
	}
	items.push_back({
		.title = Text(u"Своя группа"_q, u"My Own Group"_q),
		.callback = [=] {
			add(Text(u"Новая группа"_q, u"New Group"_q), QString());
		},
	});
	ShowActions(
		controller,
		Text(u"Новая группа"_q, u"New Group"_q),
		std::move(items));
}

void GroupsBox(not_null<Ui::GenericBox*> box, Controller controller) {
	const auto session = &controller->session();
	box->setTitle(TextValue(u"Группы людей"_q, u"Groups of People"_q));
	box->setWidth(st::boxWideWidth);
	AddHero(box->verticalLayout(), Colors::Ai(), st::menuIconGroups, Text(
		u"У каждой группы своя манера общения."_q,
		u"Each group is written to in its own manner."_q));
	AddRefreshed(box, Manners::Changes(), [=](Container container) {
		for (const auto &group : Manners::Groups(session)) {
			const auto id = group.id;
			AddIconRow(container, st::menuIconGroups, group.name, [=] {
				controller->show(Box(GroupBox, controller, id));
			}, QString::number(group.chats.size()));
		}
		AddIconRow(
			container,
			st::menuIconAdd,
			Text(u"Добавить группу"_q, u"Add a Group"_q),
			[=] { AddGroup(controller); });
		AddFooter(container, Text(
			u"С каждой группой ИИ общается по-своему. Человек может быть "
				"только в одной. Если у чата выбрано своё настроение, оно "
				"важнее настроения группы."_q,
			u"The AI writes to each group in its own way. A person can be in "
				"one only. A chat's own mood goes before its group's."_q));
	});
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
}

void GroupBox(
		not_null<Ui::GenericBox*> box,
		Controller controller,
		int64 id) {
	const auto session = &controller->session();
	box->setTitle(TextValue(u"Группа"_q, u"Group"_q));
	box->setWidth(st::boxWideWidth);
	AddHero(box->verticalLayout(), Colors::Ai(), st::menuIconGroups, Text(
		u"Кто в группе и как ИИ пишет этим людям."_q,
		u"Who is in it and how the AI writes to them."_q));
	const auto change = [=](Fn<void(PeopleGroup&)> callback) {
		Manners::ChangeGroup(session, id, callback);
	};
	const auto switchAll = [=](bool enabled) {
		if (const auto group = Manners::Group(session, id)) {
			for (const auto &chat : Loaded(session, group->chats)) {
				SetAutoReplyEnabled(chat, enabled);
			}
		}
	};
	auto changes = rpl::merge(Manners::Changes(), AutoReplyChanges());
	AddRefreshed(box, std::move(changes), [=](Container container) {
		const auto group = Manners::Group(session, id);
		if (!group) {
			return;
		}
		AddRow(container, Text(u"Название"_q, u"Name"_q), [=] {
			controller->show(Box(EditBox, EditBoxArgs{
				.title = Text(u"Название"_q, u"Name"_q),
				.value = group->name,
				.limit = kNameLimit,
				.save = [=](const QString &value) {
					if (!value.trimmed().isEmpty()) {
						change([&](PeopleGroup &group) {
							group.name = value.trimmed();
						});
					}
				},
			}));
		}, group->name);
		AddRow(container, Text(u"Настроение"_q, u"Mood"_q), [=] {
			ChooseMood(controller, group->mood, [=](Mood mood) {
				change([&](PeopleGroup &group) { group.mood = mood; });
			}, false);
		}, MoodTitle(group->mood));
		AddFooter(container, MoodHint(group->mood));

		AddHeader(container, Text(u"Как общаться"_q, u"How to Write"_q));
		AddTextRow(container, QString(), group->manner.isEmpty()
			? Text(u"Нажмите и опишите"_q, u"Click to describe"_q)
			: group->manner, QString(), [=] {
			controller->show(Box(EditBox, EditBoxArgs{
				.title = Text(u"Как общаться"_q, u"How to Write"_q),
				.value = group->manner,
				.placeholder = Text(
					u"На «вы», коротко и по делу"_q,
					u"Politely, briefly and to the point"_q),
				.limit = kMannerLimit,
				.multiline = true,
				.save = [=](const QString &value) {
					change([&](PeopleGroup &group) {
						group.manner = value.trimmed();
					});
				},
			}));
		});
		AddFooter(container);

		AddHeader(container, Text(u"Кто в группе"_q, u"Who Is in It"_q));
		const auto people = Loaded(session, group->chats);
		for (const auto &chat : people) {
			auto details = QStringList{ AutoReplyEnabled(chat)
				? Text(u"Автоответ включён"_q, u"Auto-reply is on"_q)
				: Text(u"Автоответ выключен"_q, u"Auto-reply is off"_q) };
			if (const auto own = Manners::MoodOf(session, chat->id)) {
				details.push_back(MoodTitle(own->mood));
			}
			AddPeerRow(container, chat, details.join(u" · "_q), [=] {
				ShowActions(controller, chat->name(), {
					{
						.title = Text(
							u"Автоответ и настроение"_q,
							u"Auto-Reply and Mood"_q),
						.callback = [=] { ShowChatReply(controller, chat); },
					},
					{
						.title = Text(
							u"Убрать из группы"_q,
							u"Remove from the Group"_q),
						.callback = [=] {
							Manners::MoveToGroup(session, chat->id, 0);
						},
						.danger = true,
					},
				});
			});
		}
		AddIconRow(
			container,
			st::menuIconInvite,
			Text(u"Добавить человека"_q, u"Add a Person"_q),
			[=] {
				ChooseChat(
					controller,
					Text(u"Кого добавить"_q, u"Whom to Add"_q),
					CanAutoReply,
					[=](not_null<PeerData*> chat) {
						Manners::MoveToGroup(session, chat->id, id);
					});
			});
		AddFooter(container);

		if (!people.empty()) {
			AddRow(container, Text(
				u"Включить автоответ всем"_q,
				u"Turn Auto-Reply On for All"_q), [=] {
				ShowConfirm(controller, Text(
					u"ИИ начнёт сам отвечать всем в группе «%1», человек: "
						"%2."_q,
					u"The AI will start answering everyone in «%1»: %2."_q
				).arg(group->name, QString::number(people.size())), Text(
					u"Включить"_q,
					u"Turn On"_q), [=] { switchAll(true); });
			});
			AddRow(container, Text(
				u"Выключить автоответ всем"_q,
				u"Turn Auto-Reply Off for All"_q), [=] { switchAll(false); });
		}
		AddDangerRow(container, Text(
			u"Удалить группу"_q,
			u"Delete the Group"_q), [=] {
			ShowConfirm(controller, Text(
				u"Группа удалится, чаты и автоответы останутся."_q,
				u"The group goes; its chats and auto-replies stay."_q),
				Text(u"Удалить"_q, u"Delete"_q),
				crl::guard(box, [=] {
					box->closeBox();
					Manners::RemoveGroup(session, id);
				}));
		});
	});
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
}

} // namespace

void RepliesBox(not_null<Ui::GenericBox*> box, Controller controller) {
	const auto session = &controller->session();
	box->setTitle(TextValue(u"Автоответы"_q, u"Auto-Replies"_q));
	box->setWidth(st::boxWideWidth);
	AddHero(box->verticalLayout(), Colors::Ai(), st::menuIconReply, Text(
		u"ИИ отвечает людям вместо вас в выбранных чатах, в вашем стиле."_q,
		u"The AI answers people for you in the chats you choose, in your "
			"style."_q));
	const auto limit = box->lifetime().make_state<rpl::variable<int>>(
		kShownEntries);
	auto changes = rpl::merge(
		AutoReplyChanges(),
		ConfigChanges(),
		Manners::Changes(),
		Journal::Changes(),
		limit->changes() | rpl::to_empty);
	AddRefreshed(box, std::move(changes), [=](Container container) {
		AddStop(container, AutoReplyPaused()
			? Text(
				u"Автоответы остановлены во всех аккаунтах. Чаты в списке "
					"сохранены."_q,
				u"Auto-replies are stopped in all accounts. The chats stay "
					"in the list."_q)
			: Text(
				u"Останавливает автоответы сразу во всех чатах и аккаунтах, "
					"даже ответ, который ИИ уже готовит."_q,
				u"Stops auto-replies at once in all chats and accounts, even "
					"an answer the AI is preparing."_q));

		auto entries = Journal::Entries(session);
		entries.erase(ranges::remove(
			entries,
			Journal::Kind::Guest,
			&Journal::Entry::kind), end(entries));

		AddHeader(container, Text(u"Где включён"_q, u"Where It Is On"_q));
		const auto chats = Loaded(session, AutoReplyChats(session));
		auto latest = entries;
		ranges::reverse(latest);
		for (const auto &chat : chats) {
			const auto last = ranges::find(
				latest,
				chat->id,
				&Journal::Entry::chat);
			const auto none = (last == end(latest));
			const auto group = Manners::GroupOf(session, chat->id);
			AddPeerRow(container, chat, none
				? Text(u"Ещё не отвечал"_q, u"No replies yet"_q)
				: OneLine(ShortDate(last->date)
					+ u" · "_q
					+ Journal::EntryText(*last)), [=] {
				ShowReplyActions(controller, chat);
			}, group ? group->name : QString());
		}
		AddIconRow(
			container,
			st::menuIconAdd,
			Text(u"Добавить чат"_q, u"Add a Chat"_q),
			[=] {
				ChooseChat(
					controller,
					Text(u"Где отвечать"_q, u"Where to Answer"_q),
					CanAutoReply,
					[=](not_null<PeerData*> chat) {
						SetAutoReplyEnabled(chat, true);
						ShowChatReply(controller, chat);
					});
			});
		if (chats.size() > 1) {
			AddDangerRow(container, Text(
				u"Выключить во всех чатах"_q,
				u"Turn Off in All Chats"_q), [=] {
				ShowConfirm(controller, Text(
					u"Список чатов очистится. Чтобы остановить автоответы на "
						"время, хватит «Стоп»."_q,
					u"The list of chats will be cleared. To stop for a "
						"while, Stop is enough."_q),
					Text(u"Выключить"_q, u"Turn Off"_q),
					[=] { DisableAllAutoReplies(session); });
			});
		}
		AddFooter(container, Text(
			u"Нажмите на чат, чтобы выбрать настроение и группу, открыть "
				"его, посмотреть память ИИ или выключить автоответ. Если "
				"спрашивают, не бот ли это, ИИ молчит и зовёт вас."_q,
			u"Click a chat to choose its mood and group, open it, see the "
				"AI's memory of it or turn auto-reply off. Asked whether it "
				"is a bot, the AI stays silent and calls you."_q));

		AddIconRow(
			container,
			st::menuIconGroups,
			Text(u"Группы людей"_q, u"Groups of People"_q),
			[=] { controller->show(Box(GroupsBox, controller)); },
			QString::number(Manners::Groups(session).size()));
		AddFooter(container, Text(
			u"С друзьями свободно, по работе на «вы»: у каждой группы своя "
				"манера."_q,
			u"Freely to friends, politely at work: each group in its own "
				"manner."_q));

		if (entries.empty()) {
			return;
		}
		AddHeader(container, Text(u"Что делал"_q, u"What It Did"_q));
		AddJournal(
			container,
			controller,
			entries,
			limit->current(),
			[=](not_null<PeerData*> chat) {
				ShowReplyActions(controller, chat);
			});
		if (int(entries.size()) > limit->current()) {
			AddRow(
				container,
				Text(u"Показать раньше"_q, u"Show Earlier"_q),
				[=] { *limit = limit->current() + kShownEntries; });
		}
		AddDangerRow(
			container,
			Text(u"Очистить журнал"_q, u"Clear the Journal"_q),
			[=] { Journal::Clear(session); });
	});
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
}

void ChatReplyBox(
		not_null<Ui::GenericBox*> box,
		Controller controller,
		not_null<PeerData*> chat) {
	const auto session = &controller->session();
	box->setTitle(rpl::single(chat->name()));
	box->setWidth(st::boxWideWidth);
	AddHero(box->verticalLayout(), Colors::Ai(), st::menuIconReply, Text(
		u"Как ИИ общается с этим человеком."_q,
		u"How the AI talks to this person."_q));
	auto changes = rpl::merge(
		AutoReplyChanges(),
		ConfigChanges(),
		Manners::Changes());
	AddRefreshed(box, std::move(changes), [=](Container container) {
		AddSwitch(
			container,
			Text(u"ИИ-автоответ"_q, u"AI Auto-Reply"_q),
			AutoReplyEnabled(chat),
			[=](bool value) { SetAutoReplyEnabled(chat, value); });
		AddFooter(container, Text(
			u"ИИ сам отвечает этому человеку вместо вас. Настроение и группу "
				"можно выбрать заранее."_q,
			u"The AI answers this person for you. The mood and the group can "
				"be chosen beforehand."_q)
			+ NoKeyText()
			+ (AutoReplyPaused()
				? (u"\n\n"_q + Text(
					u"Сейчас нажат общий «Стоп» в «Автоответах»."_q,
					u"Everything is stopped now, in Auto-Replies."_q))
				: QString()));

		const auto own = Manners::MoodOf(session, chat->id);
		const auto group = Manners::GroupOf(session, chat->id);
		const auto mood = Manners::EffectiveMood(session, chat->id);
		AddRow(container, Text(u"Настроение"_q, u"Mood"_q), [=] {
			ChooseChatMood(controller, chat);
		}, MoodTitle(mood));
		AddFooter(container, (own && own->mood == Mood::Custom)
			? own->customText
			: MoodHint(mood));

		AddRow(container, Text(u"Группа"_q, u"Group"_q), [=] {
			ChooseGroup(controller, chat);
		}, group ? group->name : Text(u"Без группы"_q, u"No Group"_q));
		AddRow(container, Text(
			u"Настроить группы"_q,
			u"Set Up Groups"_q), [=] {
			controller->show(Box(GroupsBox, controller));
		});
		AddFooter(container, (group && !group->manner.isEmpty())
			? group->manner
			: Text(
				u"Группа задаёт, как ИИ пишет сразу всем её людям: например, "
					"с друзьями свободно, а по работе на «вы»."_q,
				u"A group sets how the AI writes to all of its people: "
					"freely to friends, politely at work."_q));

		AddIconRow(container, st::menuIconFave, Text(
			u"Что ИИ знает об этом чате"_q,
			u"What the AI Knows About This Chat"_q), [=] {
			controller->show(Box(ChatMemoryBox, controller, chat));
		});
	});
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
}

void GuestBox(not_null<Ui::GenericBox*> box, Controller controller) {
	const auto session = &controller->session();
	box->setTitle(TextValue(u"ИИ для собеседника"_q, u"AI for Others"_q));
	box->setWidth(st::boxWideWidth);
	AddHero(box->verticalLayout(), Colors::Ai(), st::menuIconBot, Text(
		u"Собеседник может позвать ИИ прямо в чате, а вы в любой момент его "
			"остановить."_q,
		u"The other person can call the AI right in the chat, and you can "
			"stop it at any time."_q));
	const auto actions = [=](not_null<PeerData*> chat) {
		auto items = std::vector<ActionItem>{ {
			.title = Text(u"Открыть чат"_q, u"Open the Chat"_q),
			.callback = [=] { OpenChat(chat); },
		} };
		if (GuestAi::Enabled(chat)) {
			items.push_back({
				.title = Text(
					u"Рассказать собеседнику, как звать ИИ"_q,
					u"Tell Them How to Call the AI"_q),
				.callback = [=] { GuestAi::SendHelp(chat); },
			});
			items.push_back({
				.title = Text(
					u"Остановить в этом чате"_q,
					u"Stop in This Chat"_q),
				.callback = [=] { GuestAi::SetEnabled(chat, false); },
				.danger = true,
			});
		}
		ShowActions(controller, chat->name(), std::move(items));
	};
	auto changes = rpl::merge(
		AutoReplyChanges(),
		ConfigChanges(),
		GuestAi::Changes(),
		Journal::Changes());
	AddRefreshed(box, std::move(changes), [=](Container container) {
		AddStop(container, Text(
			u"Один «Стоп» на всё: и на ИИ для собеседников, и на автоответы. "
				"В одном чате ИИ останавливает ваше сообщение /стоп."_q,
			u"One Stop for everything: this AI and the auto-replies. In one "
				"chat, your message /stop stops it."_q));

		auto entries = Journal::Entries(session);
		entries.erase(ranges::remove_if(entries, [](
				const Journal::Entry &entry) {
			return entry.kind != Journal::Kind::Guest;
		}), end(entries));

		AddHeader(container, Text(
			u"Кто может звать ИИ"_q,
			u"Who Can Call the AI"_q));
		auto latest = entries;
		ranges::reverse(latest);
		for (const auto &chat : Loaded(session, GuestAi::Chats(session))) {
			const auto last = ranges::find(
				latest,
				chat->id,
				&Journal::Entry::chat);
			AddPeerRow(container, chat, (last == end(latest))
				? Text(u"Ещё не звали"_q, u"Not called yet"_q)
				: OneLine(Journal::EntryText(*last)), [=] { actions(chat); });
		}
		AddIconRow(
			container,
			st::menuIconAdd,
			Text(u"Добавить чат"_q, u"Add a Chat"_q),
			[=] {
				ChooseChat(
					controller,
					Text(u"Кому разрешить"_q, u"Whom to Allow"_q),
					CanAutoReply,
					[](not_null<PeerData*> chat) {
						GuestAi::SetEnabled(chat, true);
					});
			});
		AddFooter(container, Text(
			u"Собеседник пишет «/ии» и вопрос, ИИ отвечает прямо в чате с "
				"подписью «ИИ-помощник». Звать его можете и вы. Он видит "
				"только последние сообщения этого чата: ни память ИИ, ни "
				"другие чаты, ни удалённые сообщения ему не передаются. Не "
				"больше 20 ответов в час на чат."_q,
			u"The other person writes /ai and a question; the AI answers in "
				"the chat, signed “AI helper”. You can call it too. It sees "
				"only this chat's latest messages: not the AI's memory, "
				"other chats or deleted messages. At most 20 answers an hour "
				"in a chat."_q));

		if (!entries.empty()) {
			AddHeader(container, Text(u"Что делал"_q, u"What It Did"_q));
			AddJournal(container, controller, entries, kShownEntries, actions);
		}
	});
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
}

} // namespace RealGram
