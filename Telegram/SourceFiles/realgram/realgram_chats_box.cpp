/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_chats_box.h"

#include "realgram/realgram_deletion.h"
#include "realgram/realgram_icons.h"
#include "realgram/realgram_pins.h"
#include "realgram/realgram_text.h"
#include "realgram/realgram_timed.h"
#include "realgram/realgram_ui.h"
#include "ui/layers/generic_box.h"
#include "ui/wrap/vertical_layout.h"

#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"

namespace RealGram {

void ChatsBox(not_null<Ui::GenericBox*> box) {
	using Where = DeletionNotice::Where;

	box->setTitle(TextValue(u"Чаты"_q, u"Chats"_q));
	box->setWidth(st::boxWideWidth);
	box->addButton(
		TextValue(u"Готово"_q, u"Done"_q),
		[=] { box->closeBox(); });
	const auto container = box->verticalLayout();
	AddHero(container, Colors::Blue(), st::menuIconChatBubble, Text(
		u"Закрепляйте сколько угодно чатов, открывайте одноразовые фото ещё "
			"раз и сообщайте, что удалённое сохранилось."_q,
		u"Pin as many chats as you like, open view-once photos again, and "
			"let people know that what they deleted was kept."_q));
	AddSwitch(
		container,
		Text(u"Закрепы без лимита"_q, u"Unlimited Pinned Chats"_q),
		Pins::Unlimited(),
		[](bool value) { Pins::SetUnlimited(value); });
	AddFooter(container, Text(
		u"Чаты сверх лимита Telegram закрепляются на этом компьютере."_q,
		u"Chats past Telegram's limit are pinned on this computer."_q));

	AddSwitch(
		container,
		Text(
			u"Одноразовые медиа без таймера"_q,
			u"Self-Destructing Media Stays"_q),
		TimedMedia::Kept(),
		[](bool value) { TimedMedia::SetKept(value); });
	AddFooter(container, Text(
		u"Фото и видео «просмотр один раз» и с таймером открываются сколько "
			"угодно раз, отправитель не узнаёт об открытии. Сообщить ему "
			"можно самому: правая кнопка мыши по сообщению."_q,
		u"View-once and timed photos and videos open as often as you like, "
			"and the sender is not told. You can tell them yourself: "
			"right-click the message."_q));

	AddHeader(container, Text(
		u"Сообщение об удалении"_q,
		u"Notice About Deletion"_q));
	const auto add = [&](const QString &title, Where where) {
		AddSwitch(
			container,
			title,
			DeletionNotice::Enabled(where),
			[=](bool value) { DeletionNotice::SetEnabled(where, value); });
	};
	add(
		Text(
			u"Писать об удалении в личных чатах"_q,
			u"Post Notice in Private Chats"_q),
		Where::PrivateChats);
	add(
		Text(
			u"Писать об удалении в группах"_q,
			u"Post Notice in Groups"_q),
		Where::Groups);
	AddFooter(container, Text(
		u"Когда собеседник удаляет сообщение, в чат от вашего имени "
			"отправляется:\n«%1»\n\nЕсли это уже сделал RealGram на "
			"iPhone, второй раз компьютер не пишет."_q,
		u"When someone deletes a message, this is sent to the chat from "
			"you:\n\"%1\"\n\nIf RealGram on your iPhone has done it "
			"already, the computer does not send it again."_q
	).arg(DeletionNotice::NoticeText()));
}

} // namespace RealGram
