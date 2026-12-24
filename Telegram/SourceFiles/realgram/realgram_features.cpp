/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_features.h"

#include "main/main_session.h"
#include "realgram/ai/ai_digest.h"
#include "realgram/ai/ai_panel.h"
#include "realgram/profile/profile_box.h"
#include "realgram/realgram_archive_box.h"
#include "realgram/realgram_backup.h"
#include "realgram/realgram_chats_box.h"
#include "realgram/realgram_memory_box.h"
#include "realgram/realgram_recap.h"
#include "realgram/realgram_replies_box.h"
#include "realgram/realgram_talk.h"
#include "realgram/realgram_text.h"
#include "realgram/realgram_translation_box.h"
#include "realgram/realgram_update_box.h"
#include "realgram/realgram_voices_box.h"
#include "realgram/realgram_watchdog_box.h"
#include "settings/settings_builder.h"
#include "ui/layers/generic_box.h"
#include "window/window_session_controller.h"

#include "styles/style_menu_icons.h"

namespace RealGram {

void BuildFeatures(Settings::Builder::SectionBuilder &builder) {
	const auto controller = builder.controller();
	builder.addSkip();
	builder.addDivider();
	builder.addSkip();
	builder.addSubsectionTitle(TextValue(u"Возможности"_q, u"Features"_q));
	const auto add = [&](
			const QString &id,
			const style::icon &icon,
			const QString &title,
			Fn<void()> callback) {
		builder.addButton({
			.id = u"realgram/"_q + id,
			.title = rpl::single(title),
			.icon = { &icon },
			.onClick = std::move(callback),
		});
	};
	add(
		u"design"_q,
		st::menuIconPalette,
		Text(u"Оформление профиля"_q, u"Profile Design"_q),
		[=] { controller->show(Box(Profile::DesignBox, controller)); });
	add(
		u"talk"_q,
		st::menuIconBot,
		TalkTitle(),
		[=] { ShowTalk(controller); });
	add(
		u"replies"_q,
		st::menuIconReply,
		Text(u"Автоответы"_q, u"Auto-Replies"_q),
		[=] { controller->show(Box(RepliesBox, controller)); });
	add(
		u"guest"_q,
		st::menuIconInvite,
		Text(u"ИИ для собеседника"_q, u"AI for the Other Person"_q),
		[=] { controller->show(Box(GuestBox, controller)); });
	add(
		u"translation"_q,
		st::menuIconTranslate,
		Text(u"Живой перевод"_q, u"Live Translation"_q),
		[=] { controller->show(Box(TranslationsBox, controller)); });
	add(
		u"watchdog"_q,
		st::menuIconNotifications,
		Text(u"Сторож"_q, u"Watchdog"_q),
		[=] { controller->show(Box(WatchdogBox, controller)); });
	add(
		u"memory"_q,
		st::menuIconStorage,
		Text(u"Память ИИ"_q, u"The AI's Memory"_q),
		[=] { controller->show(Box(MemoryBox, controller)); });
	add(
		u"digest"_q,
		st::menuIconNews,
		Text(u"Сводка дня"_q, u"Day's Digest"_q),
		[=] {
			Ai::ShowAssistant(
				&controller->session(),
				nullptr,
				Ai::DigestRequest());
		});
	add(
		u"recap"_q,
		st::menuIconStats,
		RecapTitle(),
		[=] { ShowRecap(controller); });
	add(
		u"voices"_q,
		st::menuIconSoundOn,
		Text(u"Голоса"_q, u"Voices"_q),
		[=] { controller->show(Box(VoicesBox)); });
	add(
		u"chats"_q,
		st::menuIconChatBubble,
		Text(u"Чаты"_q, u"Chats"_q),
		[=] { controller->show(Box(ChatsBox)); });
	add(
		u"archive"_q,
		st::menuIconRestore,
		Text(u"Удалённые и изменённые"_q, u"Deleted and Edited"_q),
		[=] { controller->show(Box(ArchiveBox, controller)); });
	add(
		u"storage"_q,
		st::menuIconDelete,
		Text(u"Хранилище"_q, u"Storage"_q),
		[=] { controller->show(Box(StorageBox, controller)); });
	add(
		u"backup"_q,
		st::menuIconExport,
		Text(u"Резервная копия"_q, u"Backup"_q),
		[=] { controller->show(Box(BackupBox, controller)); });
	add(
		u"updates"_q,
		st::menuIconDownload,
		Text(u"Обновления"_q, u"Updates"_q),
		[=] { controller->show(Box(UpdatesBox, controller)); });
}

} // namespace RealGram
