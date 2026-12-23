/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_features.h"

#include "realgram/realgram_text.h"
#include "realgram/realgram_voices_box.h"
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
		u"voices"_q,
		st::menuIconSoundOn,
		Text(u"Голоса"_q, u"Voices"_q),
		[=] { controller->show(Box(VoicesBox)); });
}

} // namespace RealGram
