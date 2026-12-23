/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/ai/ai_panel.h"

#include "base/unique_qptr.h"
#include "data/data_channel.h"
#include "data/data_peer.h"
#include "data/data_user.h"
#include "history/history.h"
#include "history/history_item.h"
#include "main/main_session.h"
#include "realgram/ai/ai_actions.h"
#include "realgram/ai/ai_chat.h"
#include "realgram/ai/ai_config.h"
#include "realgram/ai/ai_guest.h"
#include "realgram/realgram_memory_box.h"
#include "realgram/realgram_person_box.h"
#include "realgram/realgram_replies_box.h"
#include "realgram/realgram_talk.h"
#include "realgram/realgram_text.h"
#include "realgram/realgram_translation_box.h"
#include "ui/controls/send_button.h"
#include "ui/layers/generic_box.h"
#include "ui/painter.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/widgets/labels.h"
#include "ui/widgets/menu/menu_add_action_callback.h"
#include "ui/widgets/popup_menu.h"
#include "ui/widgets/scroll_area.h"
#include "ui/widgets/separate_panel.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_controller.h"
#include "window/window_session_controller.h"

#include "styles/style_chat.h"
#include "styles/style_chat_helpers.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_widgets.h"

namespace RealGram::Ai {
namespace {

constexpr auto kQuotedLimit = 1500;

[[nodiscard]] int Scaled(int value) {
	return style::ConvertScale(value);
}

[[nodiscard]] const style::FlatLabel &BubbleStyle() {
	static const auto result = [] {
		auto copy = st::boxLabel;
		copy.minWidth = 0;
		return copy;
	}();
	return result;
}

class Bubble final : public Ui::RpWidget {
public:
	Bubble(QWidget *parent, const Chat::Entry &entry);

	void update(const Chat::Entry &entry);

protected:
	int resizeGetHeight(int newWidth) override;
	void paintEvent(QPaintEvent *e) override;

private:
	const bool _user = false;
	const not_null<Ui::FlatLabel*> _label;
	QString _text;
	bool _status = false;

};

class Content final : public Ui::RpWidget {
public:
	Content(QWidget *parent, not_null<Chat*> chat);

	void focusField();

protected:
	void resizeEvent(QResizeEvent *e) override;
	void paintEvent(QPaintEvent *e) override;

private:
	void refresh();
	void submit();
	void updateLayout();
	void scrollDown();
	[[nodiscard]] QString aboutText() const;

	const not_null<Chat*> _chat;
	const not_null<Ui::ScrollArea*> _scroll;
	const not_null<Ui::InputField*> _field;
	const not_null<Ui::SendButton*> _send;
	QPointer<Ui::VerticalLayout> _list;
	std::vector<std::pair<int, not_null<Bubble*>>> _bubbles;
	bool _about = false;

};

Bubble::Bubble(QWidget *parent, const Chat::Entry &entry)
: RpWidget(parent)
, _user(entry.user)
, _label(Ui::CreateChild<Ui::FlatLabel>(this, BubbleStyle())) {
	_label->setSelectable(true);
	_label->setTextColorOverride((_user
		? st::historyTextOutFg
		: st::historyTextInFg)->c);
	update(entry);
}

void Bubble::update(const Chat::Entry &entry) {
	if (_text == entry.text && _status == entry.status) {
		return;
	}
	_text = entry.text;
	_status = entry.status;
	if (_status) {
		_label->setMarkedText({
			_text,
			{ EntityInText(EntityType::Italic, 0, int(_text.size())) },
		});
	} else if (_user) {
		_label->setText(_text);
	} else {
		_label->setMarkedText(ParseMarkdown(_text));
	}
	if (width() > 0) {
		resizeToWidth(width());
	}
	RpWidget::update();
}

int Bubble::resizeGetHeight(int newWidth) {
	const auto side = Scaled(12);
	const auto padding = Scaled(10);
	const auto top = Scaled(7);
	const auto skip = Scaled(3);
	const auto available = std::max(
		(newWidth - 2 * side) * 5 / 6 - 2 * padding,
		Scaled(60));
	_label->resizeToWidth(std::min(_label->textMaxWidth() + 1, available));
	const auto left = _user
		? (newWidth - side - padding - _label->width())
		: (side + padding);
	_label->move(left, skip + top);
	return _label->height() + 2 * (top + skip);
}

void Bubble::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	auto hq = PainterHighQualityEnabler(p);
	const auto radius = Scaled(12);
	p.setPen(Qt::NoPen);
	p.setBrush(_user ? st::msgOutBg : st::msgInBg);
	p.drawRoundedRect(
		_label->geometry().marginsAdded({
			Scaled(10),
			Scaled(7),
			Scaled(10),
			Scaled(7),
		}),
		radius,
		radius);
}

Content::Content(QWidget *parent, not_null<Chat*> chat)
: RpWidget(parent)
, _chat(chat)
, _scroll(Ui::CreateChild<Ui::ScrollArea>(this))
, _field(Ui::CreateChild<Ui::InputField>(
	this,
	st::historyComposeField,
	Ui::InputField::Mode::MultiLine,
	rpl::single(Text(u"Сообщение ИИ"_q, u"Message the AI"_q))))
, _send(Ui::CreateChild<Ui::SendButton>(this, st::historySend)) {
	_list = _scroll->setOwnedWidget(
		object_ptr<Ui::VerticalLayout>(_scroll.get()));
	_send->setState({ .type = Ui::SendButton::Type::Send });
	_send->setClickedCallback([=] { submit(); });
	_field->setMaxHeight(st::historyComposeFieldMaxHeight);
	_field->submits() | rpl::on_next([=] {
		submit();
	}, _field->lifetime());
	_field->heightChanges() | rpl::on_next([=] {
		updateLayout();
	}, _field->lifetime());

	_chat->changes() | rpl::on_next([=] {
		refresh();
	}, lifetime());
	refresh();
}

void Content::focusField() {
	_field->setFocusFast();
}

void Content::submit() {
	const auto text = _field->getLastText();
	if (!text.trimmed().isEmpty()) {
		_field->clear();
		_chat->send(text);
		scrollDown();
	}
}

QString Content::aboutText() const {
	auto result = _chat->focus()
		? Text(
			u"Читает этот чат целиком и ищет в нём что угодно: слова, "
				"ссылки, кто что сказал и когда. Спросите, что ответить, "
				"попросите пересказать, найти или написать за вас."_q,
			u"Reads this whole chat and finds anything in it: words, links, "
				"who said what and when. Ask what to answer, or ask to sum "
				"up, find or write for you."_q)
		: Text(
			u"Читает и ищет по всем вашим чатам, пишет людям от вашего "
				"имени, пересказывает переписки и включает автоответ."_q,
			u"Reads and searches all your chats, writes to people for you, "
				"sums up conversations and switches auto-replies on."_q);
	if (!CurrentConfig().ready()) {
		result += u"\n\n"_q + Text(
			u"Сначала добавьте ключ: Настройки > RealGram > ИИ."_q,
			u"First add a key: Settings > RealGram > AI."_q);
	}
	return result + u"\n\n"_q + Text(
		u"/clear очищает этот чат."_q,
		u"/clear clears this chat."_q);
}

void Content::refresh() {
	const auto &entries = _chat->entries();
	const auto atBottom = (_scroll->scrollTop() + Scaled(40)
		>= _scroll->scrollTopMax());
	const auto matches = !_about
		&& !entries.empty()
		&& _bubbles.size() <= entries.size()
		&& ranges::equal(
			_bubbles,
			entries | ranges::views::take(_bubbles.size()),
			ranges::equal_to(),
			&std::pair<int, not_null<Bubble*>>::first,
			&Chat::Entry::id);
	if (!matches) {
		_bubbles.clear();
		_list->clear();
		_about = entries.empty();
		if (_about) {
			const auto label = _list->add(
				object_ptr<Ui::FlatLabel>(
					_list.data(),
					aboutText(),
					BubbleStyle()),
				QMargins(Scaled(24), Scaled(48), Scaled(24), 0));
			label->setTextColorOverride(st::windowSubTextFg->c);
		}
	}
	for (auto i = 0; i != int(entries.size()); ++i) {
		if (i < int(_bubbles.size())) {
			_bubbles[i].second->update(entries[i]);
		} else {
			const auto bubble = _list->add(
				object_ptr<Bubble>(_list.data(), entries[i]));
			_bubbles.emplace_back(entries[i].id, bubble);
		}
	}
	if (atBottom) {
		scrollDown();
	}
}

void Content::scrollDown() {
	crl::on_main(this, [=] {
		_scroll->scrollToY(_scroll->scrollTopMax());
	});
}

void Content::updateLayout() {
	if (!width() || !height()) {
		return;
	}
	const auto padding = st::historySendPadding;
	const auto bottom = std::max(
		_field->height() + 2 * padding,
		_send->height());
	const auto atBottom = (_scroll->scrollTop() >= _scroll->scrollTopMax());
	_scroll->setGeometry(0, 0, width(), height() - bottom);
	_list->resizeToWidth(width());
	_field->resizeToWidth(width() - _send->width() - 2 * padding);
	_field->move(2 * padding, height() - padding - _field->height());
	_send->move(width() - _send->width(), height() - _send->height());
	if (atBottom) {
		scrollDown();
	}
	RpWidget::update();
}

void Content::resizeEvent(QResizeEvent *e) {
	updateLayout();
}

void Content::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	const auto bottom = _scroll->y() + _scroll->height();
	p.fillRect(QRect(0, 0, width(), bottom), st::windowBgOver);
	p.fillRect(
		QRect(0, bottom, width(), height() - bottom),
		st::historyComposeAreaBg);
}

struct OpenedPanel {
	base::unique_qptr<Ui::SeparatePanel> panel;
	QPointer<Content> content;
};

[[nodiscard]] std::map<not_null<Chat*>, OpenedPanel> &Panels() {
	static auto result = std::map<not_null<Chat*>, OpenedPanel>();
	return result;
}

[[nodiscard]] rpl::event_stream<SuggestRequest> &SuggestStream() {
	static auto result = rpl::event_stream<SuggestRequest>();
	return result;
}

} // namespace

void ShowAssistant(
		not_null<Main::Session*> session,
		PeerData *focus,
		const QString &request) {
	const auto chat = Chat::Get(session, focus);
	auto &panels = Panels();
	const auto i = panels.find(chat);
	if (i == end(panels)) {
		auto &opened = panels[chat];
		opened.panel = base::make_unique_q<Ui::SeparatePanel>(
			Ui::SeparatePanelArgs{ .onAllSpaces = true });
		const auto raw = opened.panel.get();
		const auto title = Text(u"ИИ RealGram"_q, u"RealGram AI"_q);
		raw->setTitle(rpl::single(focus
			? (title + u": "_q + focus->name())
			: title));
		raw->setInnerSize(QSize(Scaled(400), Scaled(560)), true);
		raw->setMenuAllowed([=](const Ui::Menu::MenuCallback &callback) {
			if (!focus) {
				callback(TalkTitle(), [=] {
					if (const auto window = session->tryResolveWindow()) {
						window->window().activate();
						ShowTalk(window);
					}
				}, &st::menuIconSoundOn);
			}
			callback(
				Text(u"Очистить чат"_q, u"Clear Chat"_q),
				[=] { chat->clear(); },
				&st::menuIconClear);
		});
		auto content = base::make_unique_q<Content>(raw, chat);
		opened.content = content.get();
		raw->showInner(std::move(content));
		raw->closeRequests() | rpl::on_next([=] {
			raw->hideGetDuration();
		}, raw->lifetime());
		raw->closeEvents() | rpl::on_next([=] {
			crl::on_main([=] { Panels().erase(chat); });
		}, raw->lifetime());
		session->lifetime().add([=] { Panels().erase(chat); });
	}
	const auto &opened = panels[chat];
	opened.panel->showAndActivate();
	if (opened.content) {
		opened.content->focusField();
	}
	if (!request.isEmpty()) {
		chat->send(request);
	}
}

bool CanSuggestReply(PeerData *chat) {
	if (!chat) {
		return false;
	} else if (const auto user = chat->asUser()) {
		return CanAutoReply(user);
	}
	return chat->isChat() || chat->isMegagroup();
}

void AddMessageActions(not_null<Ui::PopupMenu*> menu, HistoryItem *item) {
	if (!item || item->isService() || !item->isRegular()) {
		return;
	}
	const auto chat = item->history()->peer;
	const auto session = &chat->session();
	const auto quoted = item->originalText().text.left(kQuotedLimit);
	const auto answerTo = item->out() ? MsgId() : item->id;

	auto submenu = std::make_unique<Ui::PopupMenu>(
		menu.get(),
		st::popupMenuWithIcons);
	const auto add = [&](
			const QString &title,
			const QString &request,
			const style::icon &icon) {
		submenu->addAction(title, [=] {
			ShowAssistant(session, chat, request);
		}, &icon);
	};
	if (CanSuggestReply(chat)) {
		submenu->addAction(
			Text(u"Предложить ответ"_q, u"Suggest a Reply"_q),
			[=] { SuggestStream().fire({ chat, answerTo }); },
			&st::menuIconReply);
	}
	if (!quoted.isEmpty()) {
		add(Text(u"Объяснить"_q, u"Explain"_q),
			Text(
				u"Объясни это сообщение: «%1»"_q,
				u"Explain this message: «%1»"_q).arg(quoted),
			st::menuIconInfo);
		add(Text(u"Перевести"_q, u"Translate"_q),
			Text(
				u"Переведи на русский: «%1»"_q,
				u"Translate into English: «%1»"_q).arg(quoted),
			st::menuIconTranslate);
	}
	add(Text(u"Кратко о чате"_q, u"Sum Up the Chat"_q),
		Text(
			u"Перескажи кратко, о чём этот чат и что мне нужно ответить."_q,
			u"Sum up what this chat is about and what I need to answer."_q),
		st::menuIconChatBubble);
	add(Text(u"Спросить ИИ об этом чате"_q, u"Ask the AI About This Chat"_q),
		QString(),
		st::menuIconBot);
	menu->addAction(
		Text(u"ИИ"_q, u"AI"_q),
		std::move(submenu),
		&st::menuIconBot,
		&st::menuIconBot);
}

namespace {

void FillChatMenu(not_null<Ui::PopupMenu*> menu, not_null<PeerData*> chat) {
	const auto session = &chat->session();
	const auto show = [=](auto box) {
		return [=] {
			if (const auto window = session->tryResolveWindow(chat)) {
				window->show(Box(box, window, chat));
			}
		};
	};
	menu->addAction(
		Text(u"Спросить о чате"_q, u"Ask About the Chat"_q),
		[=] { ShowAssistant(session, chat); },
		&st::menuIconBot);
	if (HasPersonCard(chat)) {
		menu->addAction(
			Text(u"Карточка человека"_q, u"Person Card"_q),
			show(PersonBox),
			&st::menuIconProfile);
	}
	if (CanAutoReply(chat)) {
		menu->addAction(
			(AutoReplyEnabled(chat)
				? Text(u"Автоответ: включён"_q, u"Auto-Reply: On"_q)
				: Text(u"Автоответ"_q, u"Auto-Reply"_q)),
			show(ChatReplyBox),
			&st::menuIconReply);
		const auto guest = GuestAi::Enabled(chat);
		menu->addAction(
			(guest
				? Text(
					u"Убрать ИИ у собеседника"_q,
					u"Take the AI from the Other Person"_q)
				: Text(
					u"Дать ИИ собеседнику"_q,
					u"Give the AI to the Other Person"_q)),
			[=] { GuestAi::SetEnabled(chat, !guest); },
			&st::menuIconInvite);
	}
	if (!chat->isSelf()) {
		menu->addAction(
			Text(u"Живой перевод"_q, u"Live Translation"_q),
			show(ChatTranslationBox),
			&st::menuIconTranslate);
	}
	menu->addAction(
		Text(u"Что ИИ помнит"_q, u"What the AI Remembers"_q),
		show(ChatMemoryBox),
		&st::menuIconStorage);
}

} // namespace

void AddChatActions(
		PeerData *chat,
		const Ui::Menu::MenuCallback &addAction) {
	if (!chat) {
		return;
	}
	addAction(Ui::Menu::MenuCallback::Args{
		.text = Text(u"ИИ"_q, u"AI"_q),
		.handler = nullptr,
		.icon = &st::menuIconBot,
		.fillSubmenu = [=](not_null<Ui::PopupMenu*> menu) {
			FillChatMenu(menu, chat);
		},
	});
}

rpl::producer<SuggestRequest> SuggestRequests() {
	return SuggestStream().events();
}

} // namespace RealGram::Ai
