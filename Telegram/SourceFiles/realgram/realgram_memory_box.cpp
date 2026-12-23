/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_memory_box.h"

#include "base/unixtime.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "realgram/ai/ai_memory.h"
#include "realgram/realgram_edit_box.h"
#include "realgram/realgram_icons.h"
#include "realgram/realgram_text.h"
#include "realgram/realgram_ui.h"
#include "ui/layers/generic_box.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_widgets.h"

namespace RealGram {
namespace {

namespace Memory = Ai::Memory;

constexpr auto kNoteLimit = 1000;
constexpr auto kAboutLimit = 2000;

using Container = not_null<Ui::VerticalLayout*>;
using Controller = not_null<Window::SessionController*>;

// Pinned first, then the newest.
[[nodiscard]] std::vector<Memory::Note> SortedNotes(
		not_null<Main::Session*> session,
		PeerId chat) {
	auto result = Memory::Notes(session, chat);
	ranges::reverse(result);
	ranges::stable_partition(result, &Memory::Note::pinned);
	return result;
}

void EditNote(
		Controller controller,
		PeerId chat,
		std::optional<Memory::Note> note) {
	const auto session = &controller->session();
	controller->show(Box(EditBox, EditBoxArgs{
		.title = note
			? Text(u"Заметка"_q, u"Note"_q)
			: Text(u"Новая заметка"_q, u"New Note"_q),
		.value = note ? note->text : QString(),
		.placeholder = Text(
			u"Например: день рождения 14 мая, любит кофе без сахара"_q,
			u"For example: birthday on May 14, likes coffee without "
				"sugar"_q),
		.limit = kNoteLimit,
		.multiline = true,
		.save = [=](const QString &value) {
			const auto text = value.trimmed();
			if (!note) {
				Memory::AddNote(session, chat, text);
			} else if (text != note->text) {
				// Corrected by the user: theirs from now on.
				auto updated = *note;
				updated.text = text;
				updated.automatic = false;
				updated.date = base::unixtime::now();
				Memory::ReplaceNote(session, chat, *note, updated);
			}
		},
	}));
}

void AddNoteRow(
		Container container,
		Controller controller,
		PeerId chat,
		const Memory::Note &note) {
	const auto session = &controller->session();
	auto marks = QStringList();
	if (note.pinned) {
		marks.push_back(Text(u"закреплено"_q, u"pinned"_q));
	}
	if (note.automatic) {
		marks.push_back(Text(u"ИИ записал сам"_q, u"noted by the AI"_q));
	}
	marks.push_back(ShortDate(note.date));
	AddTextRow(container, QString(), note.text, marks.join(u" · "_q), [=] {
		ShowActions(controller, note.text, {
			{
				.title = Text(u"Изменить"_q, u"Edit"_q),
				.callback = [=] { EditNote(controller, chat, note); },
			},
			{
				.title = note.pinned
					? Text(u"Открепить"_q, u"Unpin"_q)
					: Text(u"Закрепить"_q, u"Pin"_q),
				.callback = [=] {
					auto updated = note;
					updated.pinned = !note.pinned;
					Memory::ReplaceNote(session, chat, note, updated);
				},
			},
			{
				.title = Text(u"Удалить"_q, u"Delete"_q),
				.callback = [=] {
					Memory::ReplaceNote(session, chat, note, std::nullopt);
				},
				.danger = true,
			},
		});
	});
}

struct ChatRow {
	not_null<PeerData*> chat;
	QString detail;
	int facts = 0;
	TimeId updated = 0;
};

[[nodiscard]] std::vector<ChatRow> ChatRows(
		not_null<Main::Session*> session,
		Fn<bool(const QString &)> matches) {
	auto result = std::vector<ChatRow>();
	for (const auto &id : Memory::Chats(session)) {
		const auto chat = session->data().peerLoaded(id);
		if (!chat) {
			continue;
		}
		const auto about = Memory::Description(session, id);
		const auto notes = Memory::Notes(session, id);
		auto text = chat->name() + '\n' + (about ? about->text : QString());
		for (const auto &note : notes) {
			text += '\n' + note.text;
		}
		if (!matches(text)) {
			continue;
		}
		result.push_back({
			.chat = chat,
			.detail = OneLine(about
				? about->text
				: notes.empty()
				? QString()
				: notes.back().text),
			.facts = int(notes.size()),
			.updated = std::max(
				about ? about->date : TimeId(),
				notes.empty() ? TimeId() : notes.back().date),
		});
	}
	ranges::sort(result, ranges::greater(), &ChatRow::updated);
	return result;
}

} // namespace

void MemoryBox(not_null<Ui::GenericBox*> box, Controller controller) {
	const auto session = &controller->session();
	box->setTitle(TextValue(u"Память ИИ"_q, u"AI Memory"_q));
	box->setWidth(st::boxWideWidth);
	AddHero(box->verticalLayout(), Colors::Pink(), st::menuIconFave, Text(
		u"Что ИИ запомнил о вас и ваших чатах. Всё можно изменить или "
			"стереть."_q,
		u"What the AI remembers of you and your chats. All of it can be "
			"changed or erased."_q));
	const auto search = box->addRow(object_ptr<Ui::InputField>(
		box,
		st::defaultInputField,
		TextValue(u"Поиск по памяти"_q, u"Search the memory"_q)));
	const auto query = box->lifetime().make_state<rpl::variable<QString>>();
	search->changes() | rpl::on_next([=] {
		*query = search->getLastText().trimmed().toLower();
	}, search->lifetime());

	auto changes = rpl::merge(
		Memory::Changes(),
		query->changes() | rpl::to_empty);
	AddRefreshed(box, std::move(changes), [=](Container container) {
		const auto words = query->current().split(' ', Qt::SkipEmptyParts);
		const auto matches = [=](const QString &text) {
			const auto lowered = text.toLower();
			return ranges::all_of(words, [&](const QString &word) {
				return lowered.contains(word);
			});
		};
		AddHeader(container, Text(u"О вас"_q, u"About You"_q));
		for (const auto &note : SortedNotes(session, PeerId())) {
			if (matches(note.text)) {
				AddNoteRow(container, controller, PeerId(), note);
			}
		}
		AddIconRow(
			container,
			st::menuIconAdd,
			Text(u"Добавить заметку"_q, u"Add a Note"_q),
			[=] { EditNote(controller, PeerId(), std::nullopt); });
		AddFooter(container, Text(
			u"Эти заметки ИИ видит во всех чатах, в том числе в "
				"автоответах."_q,
			u"The AI sees these notes in every chat, auto-replies "
				"included."_q));

		const auto chats = ChatRows(session, matches);
		if (!chats.empty()) {
			AddHeader(container, Text(u"О чатах"_q, u"About Chats"_q));
			for (const auto &row : chats) {
				const auto chat = row.chat;
				AddPeerRow(container, chat, row.detail, [=] {
					controller->show(Box(ChatMemoryBox, controller, chat));
				}, row.facts ? QString::number(row.facts) : QString());
			}
			AddFooter(container, Text(
				u"Число справа: сколько фактов ИИ запомнил о чате. В чужие "
					"чаты автоответ их не выносит."_q,
				u"The number is how many facts the AI remembers about the "
					"chat. Auto-replies in other chats do not see them."_q));
		} else if (words.isEmpty()) {
			AddFooter(container, Text(
				u"О чатах ИИ пока ничего не запомнил. Он начинает вести "
					"описание, когда вы спрашиваете его о чате или "
					"включаете автоответ."_q,
				u"The AI remembers nothing about chats yet. It starts when "
					"you ask it about a chat or turn auto-reply on."_q));
		}
		if (Memory::Count(session)) {
			AddDangerRow(container, Text(
				u"Очистить всю память"_q,
				u"Clear All Memory"_q), [=] {
				ShowConfirm(controller, Text(
					u"ИИ забудет все заметки и описания чатов этого "
						"аккаунта. Вернуть их нельзя."_q,
					u"The AI will forget all of this account's notes and "
						"chat descriptions. This cannot be undone."_q),
					Text(u"Очистить"_q, u"Clear"_q),
					[=] { Memory::ClearAll(session); });
			});
		}
	});
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
}

void ChatMemoryBox(
		not_null<Ui::GenericBox*> box,
		Controller controller,
		not_null<PeerData*> chat) {
	const auto session = &controller->session();
	const auto id = chat->id;
	box->setTitle(rpl::single(chat->name()));
	box->setWidth(st::boxWideWidth);
	AddHero(box->verticalLayout(), Colors::Pink(), st::menuIconFave, Text(
		u"Что ИИ знает об этом чате и человеке."_q,
		u"What the AI knows of this chat and the person."_q));
	const auto edit = [=] {
		const auto about = Memory::Description(session, id);
		const auto was = about ? about->text : QString();
		controller->show(Box(EditBox, EditBoxArgs{
			.title = Text(u"Описание чата"_q, u"Chat Description"_q),
			.value = was,
			.placeholder = Text(
				u"Кто собеседник, кто вы для него, о чём говорите"_q,
				u"Who they are, who you are to them, what you talk about"_q),
			.limit = kAboutLimit,
			.multiline = true,
			.save = [=](const QString &value) {
				if (value.trimmed() != was) {
					Memory::SetDescription(
						session,
						id,
						value,
						std::nullopt,
						true);
				}
			},
		}));
	};
	AddRefreshed(box, Memory::Changes(), [=](Container container) {
		const auto about = Memory::Description(session, id);
		const auto notes = SortedNotes(session, id);
		AddHeader(container, Text(u"Описание"_q, u"Description"_q));
		if (about) {
			AddTextRow(container, QString(), about->text, QString(), edit);
			AddFooter(container, Text(
				u"Обновлено %1. Нажмите, чтобы исправить. ИИ продолжит "
					"обновлять описание, но то, что написали вы, "
					"сохранит."_q,
				u"Updated %1. Click to correct. The AI goes on updating it "
					"but keeps what you wrote."_q).arg(
						ShortDate(about->date)));
		} else {
			AddIconRow(
				container,
				st::menuIconEdit,
				Text(u"Написать описание"_q, u"Write a Description"_q),
				edit);
			AddFooter(container);
		}
		AddHeader(container, Text(u"Факты"_q, u"Facts"_q));
		for (const auto &note : notes) {
			AddNoteRow(container, controller, id, note);
		}
		AddIconRow(
			container,
			st::menuIconAdd,
			Text(u"Добавить факт"_q, u"Add a Fact"_q),
			[=] { EditNote(controller, id, std::nullopt); });
		AddFooter(container, Text(
			u"Нажмите на факт, чтобы изменить, закрепить или удалить. "
				"Закреплённые ИИ учитывает всегда."_q,
			u"Click a fact to edit, pin or delete it. Pinned ones the AI "
				"always uses."_q));
		if (about || !notes.empty()) {
			AddDangerRow(container, Text(
				u"Забыть этот чат"_q,
				u"Forget This Chat"_q), [=] {
				ShowConfirm(controller, Text(
					u"ИИ забудет описание и факты об этом чате. Вернуть их "
						"нельзя."_q,
					u"The AI will forget this chat's description and facts. "
						"This cannot be undone."_q),
					Text(u"Забыть"_q, u"Forget"_q),
					[=] { Memory::ClearChat(session, id); });
			});
		}
	});
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
}

} // namespace RealGram
