/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_voices_box.h"

#include "lang/lang_keys.h"
#include "realgram/realgram_effects.h"
#include "realgram/realgram_icons.h"
#include "realgram/realgram_text.h"
#include "realgram/realgram_ui.h"
#include "ui/layers/generic_box.h"
#include "ui/widgets/buttons.h"

#include "styles/style_layers.h"

namespace RealGram {

void VoicesBox(not_null<Ui::GenericBox*> box) {
	box->setTitle(TextValue(u"Голоса"_q, u"Voices"_q));
	box->setWidth(st::boxWideWidth);
	const auto container = box->verticalLayout();
	AddHero(container, Colors::Pink(), Shape::Voice, Text(
		u"Меняют ваш голос прямо при записи. Слышат все, даже в обычном "
			"Telegram."_q,
		u"They change your voice as you record. Everybody hears it, even on "
			"ordinary Telegram."_q));
	AddSwitch(
		container,
		Text(u"Голоса"_q, u"Voices"_q),
		Effects::Current().offersVoices,
		[](bool value) {
			Effects::Update([&](Effects::Values &values) {
				values.offersVoices = value;
			});
		});
	AddFooter(container, Text(
		u"Робот, демон, рация и гелий: полоска над записью голосового или "
			"кружочка. Сменить голос можно прямо во время записи. "
			"Расшифровка голосового в текст слышит вас обычным голосом."_q,
		u"Robot, demon, walkie-talkie and helium: a strip over the voice or "
			"video message being recorded. You can change the voice while "
			"recording. When a voice message is written out as text, it is "
			"your own voice that is heard."_q));
	AddSwitch(
		container,
		Text(u"Запоминать выбор"_q, u"Keep the Choice"_q),
		Effects::Current().remembersChoice,
		[](bool value) {
			Effects::Update([&](Effects::Values &values) {
				values.remembersChoice = value;
			});
		});
	AddFooter(container, Text(
		u"Выбранный голос останется и для следующих записей. Если выключить, "
			"каждая запись начнётся с обычного."_q,
		u"The voice you chose stays for the next recordings. Turned off, "
			"every recording starts with your own."_q));
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
}

} // namespace RealGram
