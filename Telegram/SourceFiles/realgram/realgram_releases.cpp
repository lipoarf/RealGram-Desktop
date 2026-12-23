/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_releases.h"

namespace RealGram::Updates {

QByteArray OwnReleasesJson() {
	// An icon is a name of realgram_glyphs.cpp.
	return QByteArray(R"json([
	{
		"number": 10,
		"version": "1.8",
		"date": "23.12.2026",
		"title": "Всё, что умеет iPhone",
		"items": [
			{
				"icon": "sparkles",
				"title": "Итоги года",
				"text": "RealGram читает каждое сообщение года в личных чатах и показывает итоги как историю. Любой страницей можно поделиться."
			},
			{
				"icon": "mic",
				"title": "Разговор с ИИ голосом",
				"text": "Говорите вслух, ИИ отвечает голосом и показывает, что читает. Настройки RealGram ▸ Говорить с ИИ."
			},
			{
				"icon": "wand",
				"title": "Голоса",
				"text": "Робот, демон, рация и гелий в голосовых сообщениях. Эффект слышат все, даже в обычном Telegram."
			},
			{
				"icon": "bubbles",
				"title": "Внимательные автоответы",
				"text": "ИИ помнит, о чём вы договорились, видит настроение разговора, отвечает в группах и сам зовёт вас, когда нужны вы."
			},
			{
				"icon": "person",
				"title": "Карточка человека",
				"text": "Кто это, о чём вы говорите, что обещали друг другу и о чём ещё написать. Меню чата ▸ «ИИ»."
			},
			{
				"icon": "translate",
				"title": "Живой перевод",
				"text": "Чат на чужом языке читается на вашем, а ваши сообщения уходят на языке собеседника."
			},
			{
				"icon": "bell",
				"title": "Сторож",
				"text": "Следит за чатами и каналами и зовёт, когда появляется то, что вы ищете."
			},
			{
				"icon": "memory",
				"title": "Память, сводка и гости",
				"text": "Память ИИ можно читать и править, день собирается в сводку, а собеседник может спросить вашего ИИ прямо в чате."
			},
			{
				"icon": "pin",
				"title": "Закрепы и одноразовые медиа",
				"text": "Закрепляйте сколько угодно чатов. Фото и видео с таймером открываются сколько угодно раз."
			},
			{
				"icon": "trash",
				"title": "Удалённое, место и копия",
				"text": "Архив удалённых и изменённых сообщений, порядок в хранилище и резервная копия настроек RealGram."
			}
		]
	}
])json");
}

} // namespace RealGram::Updates
