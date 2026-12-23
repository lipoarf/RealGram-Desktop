/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_translation_box.h"

#include "data/data_peer.h"
#include "data/data_session.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "realgram/ai/ai_config.h"
#include "realgram/ai/ai_messages.h"
#include "realgram/ai/ai_translation.h"
#include "realgram/realgram_icons.h"
#include "realgram/realgram_text.h"
#include "realgram/realgram_ui.h"
#include "ui/layers/generic_box.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"

namespace RealGram {
namespace {

namespace Translation = Ai::Translation;

constexpr auto kDetectMessages = 60;

using Container = not_null<Ui::VerticalLayout*>;
using Controller = not_null<Window::SessionController*>;

[[nodiscard]] QString DefaultLanguage() {
	return (Translation::OwnLanguage() == u"en"_q) ? u"es"_q : u"en"_q;
}

[[nodiscard]] Translation::Settings Current(not_null<PeerData*> chat) {
	return Translation::Of(chat).value_or(Translation::Settings{
		.language = DefaultLanguage(),
	});
}

// Which language they write in is seen from their messages.
void DetectLanguage(not_null<PeerData*> chat) {
	const auto session = &chat->session();
	const auto done = [=](Ai::Messages messages) {
		const auto language = Translation::Detect(messages);
		auto settings = Current(chat);
		if (!language.isEmpty()
			&& language != Translation::OwnLanguage()
			&& settings.language == DefaultLanguage()
			&& ranges::contains(Translation::Languages(), language)) {
			settings.language = language;
			Translation::Set(chat, settings);
		}
	};
	Ai::RecentMessages(chat, kDetectMessages, crl::guard(session, done));
}

void ChooseLanguage(Controller controller, not_null<PeerData*> chat) {
	auto items = std::vector<ChoiceItem>();
	const auto current = Current(chat).language;
	for (const auto &language : Translation::Languages()) {
		if (language == Translation::OwnLanguage()) {
			continue;
		}
		items.push_back({
			.title = Translation::Name(language),
			.chosen = (language == current),
			.callback = [=] {
				auto settings = Current(chat);
				settings.language = language;
				Translation::Set(chat, settings);
			},
		});
	}
	ShowChoice(
		controller,
		Text(u"Язык собеседника"_q, u"Their Language"_q),
		std::move(items));
}

[[nodiscard]] QString About() {
	return Text(
		u"Вы пишете на своём языке, собеседник читает на своём."_q,
		u"You write in your language, they read in theirs."_q);
}

} // namespace

void TranslationsBox(not_null<Ui::GenericBox*> box, Controller controller) {
	const auto session = &controller->session();
	box->setTitle(TextValue(u"Живой перевод"_q, u"Live Translation"_q));
	box->setWidth(st::boxWideWidth);
	AddHero(
		box->verticalLayout(),
		Colors::Blue(),
		st::menuIconTranslate,
		About());
	AddRefreshed(box, Translation::Changes(), [=](Container container) {
		AddHeader(container, Text(
			u"Чаты с переводом"_q,
			u"Translated Chats"_q));
		for (const auto &id : Translation::Chats(session)) {
			const auto chat = session->data().peerLoaded(id);
			if (!chat) {
				continue;
			}
			const auto settings = Current(chat);
			AddPeerRow(
				container,
				chat,
				Translation::Name(settings.language),
				[=] {
					controller->show(
						Box(ChatTranslationBox, controller, chat));
				},
				(settings.on ? QString() : Text(u"Выкл."_q, u"Off"_q)));
		}
		AddIconRow(
			container,
			st::menuIconAdd,
			Text(u"Добавить чат"_q, u"Add a Chat"_q),
			[=] {
				ChooseChat(
					controller,
					Text(
						u"Какой чат переводить"_q,
						u"Which Chat to Translate"_q),
					[](not_null<PeerData*> chat) { return !chat->isSelf(); },
					[=](not_null<PeerData*> chat) {
						controller->show(
							Box(ChatTranslationBox, controller, chat));
					});
			});
		AddFooter(container, Text(
			u"Вы пишете на своём языке, собеседник получает на своём, и "
				"наоборот. Включить можно и в меню чата: «ИИ» ▸ «Живой "
				"перевод»."_q,
			u"You write in your language, they read in theirs, and the other "
				"way round. Also in a chat's menu: AI ▸ Live "
				"Translation."_q));
	});
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
}

void ChatTranslationBox(
		not_null<Ui::GenericBox*> box,
		Controller controller,
		not_null<PeerData*> chat) {
	box->setTitle(rpl::single(chat->name()));
	box->setWidth(st::boxWideWidth);
	AddHero(
		box->verticalLayout(),
		Colors::Blue(),
		st::menuIconTranslate,
		About());
	auto changes = rpl::merge(Translation::Changes(), Ai::ConfigChanges());
	AddRefreshed(box, std::move(changes), [=](Container container) {
		const auto settings = Current(chat);
		const auto change = [=](Fn<void(Translation::Settings&)> callback) {
			const auto first = !Translation::Of(chat);
			auto updated = Current(chat);
			callback(updated);
			Translation::Set(chat, updated);
			if (first) {
				DetectLanguage(chat);
			}
		};
		AddSwitch(
			container,
			Text(u"Переводить этот чат"_q, u"Translate This Chat"_q),
			settings.on,
			[=](bool value) {
				change([&](Translation::Settings &data) { data.on = value; });
			});
		AddFooter(container, Text(
			u"Их сообщения показываются на вашем языке (%1), ваши уходят на "
				"их языке (%2). Переводит ИИ: текст этого чата отправляется "
				"ему."_q,
			u"Their messages show in your language (%1), yours go out in "
				"theirs (%2). The AI translates: this chat's text is sent to "
				"it."_q).arg(
					Translation::Name(Translation::OwnLanguage()).toLower(),
					Translation::Name(settings.language).toLower())
			+ (Ai::CurrentConfig().ready()
				? QString()
				: (u"\n\n"_q + Text(
					u"ИИ не настроен: добавьте ключ в настройках ИИ."_q,
					u"The AI is not set up: add a key in AI Settings."_q))));
		if (!settings.on) {
			return;
		}
		AddRow(
			container,
			Text(u"Язык собеседника"_q, u"Their Language"_q),
			[=] { ChooseLanguage(controller, chat); },
			Translation::Name(settings.language));
		AddSwitch(
			container,
			Text(u"Их сообщения"_q, u"Their Messages"_q),
			settings.incoming,
			[=](bool value) {
				change([&](Translation::Settings &data) {
					data.incoming = value;
				});
			});
		AddSwitch(
			container,
			Text(u"Мои сообщения"_q, u"My Messages"_q),
			settings.outgoing,
			[=](bool value) {
				change([&](Translation::Settings &data) {
					data.outgoing = value;
				});
			});
		AddFooter(container, Text(
			u"Ваш текст переводится после нажатия «Отправить», это занимает "
				"несколько секунд. Подписи к фото и голосовые уходят без "
				"перевода."_q,
			u"Your text is translated when you press Send, which takes a few "
				"seconds. Photo captions and voice messages go as they "
				"are."_q));
	});
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
}

} // namespace RealGram
