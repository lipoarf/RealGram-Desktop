/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_themes_box.h"

#include "core/application.h"
#include "core/core_settings.h"
#include "data/data_wall_paper.h"
#include "lang/lang_keys.h"
#include "mainwidget.h"
#include "realgram/realgram_text.h"
#include "storage/localstorage.h"
#include "ui/abstract_button.h"
#include "ui/image/image_prepare.h"
#include "ui/layers/generic_box.h"
#include "ui/painter.h"
#include "ui/style/style_core_color.h"
#include "window/themes/window_theme.h"
#include "window/themes/window_themes_embedded.h"
#include "window/window_session_controller.h"

#include "styles/style_layers.h"
#include "styles/style_widgets.h"

namespace RealGram {
namespace {

constexpr auto kColumns = 4;

struct Variant {
	QString accent;
	QString wallpaper;
};

struct Theme {
	QString russian;
	QString english;
	Variant day;
	Variant night;
};

[[nodiscard]] const std::vector<Theme> &Themes() {
	static const auto result = std::vector<Theme>{
	{
			u"RealGram"_q,
			u"RealGram"_q,
			{ u"7b5cff"_q, u"c9b8ff~ead9ff~b4c6ff~f3d6f5"_q },
			{ u"9d84ff"_q, u"1b1240~2a1658~101a3d~2c0f3f"_q },
		},
		{
			u"Неон"_q,
			u"Neon"_q,
			{ u"0091ea"_q, u"b5f4ff~e2c6ff~c4fff0~d6d0ff"_q },
			{ u"00e5ff"_q, u"0a0016~12002b~00121f~0b0b2a"_q },
		},
		{
			u"Аврора"_q,
			u"Aurora"_q,
			{ u"00a884"_q, u"9be7d8~b8e0ff~d5f5c8~8fd3f4"_q },
			{ u"2ee6b6"_q, u"062b2b~0b2340~0c3324~041b2e"_q },
		},
		{
			u"Океан"_q,
			u"Ocean"_q,
			{ u"1e88e5"_q, u"a8d8ff~bfc8ff~9fe8f0~c7e3ff"_q },
			{ u"4fa8ff"_q, u"07162e~0a2346~061e2a~101538"_q },
		},
		{
			u"Закат"_q,
			u"Sunset"_q,
			{ u"f0603c"_q, u"ffc9a8~ffb3c7~ffe0a3~f7a8b8"_q },
			{ u"ff8a65"_q, u"2e0f12~3a1426~2b1a0a~1f0b1e"_q },
		},
		{
			u"Сакура"_q,
			u"Sakura"_q,
			{ u"e0508f"_q, u"ffc7dd~f0d0ff~ffdde6~e6c9f5"_q },
			{ u"ff7eb6"_q, u"2a0c1c~24102f~300f22~1a0b26"_q },
		},
		{
			u"Лес"_q,
			u"Forest"_q,
			{ u"2e9b4f"_q, u"c5e6b0~a9d9a0~e0eec0~b7dcb4"_q },
			{ u"5fd37f"_q, u"0b1d10~132a16~0d2018~172612"_q },
		},
		{
			u"Графит"_q,
			u"Graphite"_q,
			{ u"4f5d6e"_q, u"d9dee5~c9cfd8~e3e6ea~cdd3db"_q },
			{ u"a0aec0"_q, u"14171c~1c2027~101317~181b21"_q },
		},
	};
	return result;
}

[[nodiscard]] std::vector<QColor> Colors(const Variant &variant) {
	auto result = std::vector<QColor>();
	for (const auto &part : variant.wallpaper.split('~')) {
		result.push_back(QColor('#' + part));
	}
	return result;
}

void Apply(
		not_null<Window::SessionController*> controller,
		const Theme &theme) {
	using namespace Window::Theme;

	auto &settings = Core::App().settings();
	settings.setSystemAccentColorEnabled(false);
	auto &accents = settings.themesAccentColors();
	const auto day = QColor('#' + theme.day.accent);
	const auto night = QColor('#' + theme.night.accent);
	accents.set(EmbeddedType::DayBlue, day);
	accents.set(EmbeddedType::Default, day);
	accents.set(EmbeddedType::Night, night);
	accents.set(EmbeddedType::NightGreen, night);
	Local::writeSettings();

	const auto dark = IsNightMode();
	ApplyDefaultWithPath(dark
		? u":/gui/night.tdesktop-theme"_q
		: u":/gui/day-blue.tdesktop-theme"_q);
	KeepApplied();

	const auto &variant = dark ? theme.night : theme.day;
	if (const auto paper = Data::WallPaper::FromColorsSlug(
			variant.wallpaper)) {
		controller->content()->setChatBackground(*paper);
	}
}

void PaintTheme(
		QPainter &p,
		QSize size,
		const Theme &theme,
		const QImage &background,
		const QColor &accent) {
	auto hq = PainterHighQualityEnabler(p);
	const auto skip = style::ConvertScale(4);
	const auto height = size.height() - st::normalFont->height - 2 * skip;
	const auto card = QRect(skip, 0, size.width() - 2 * skip, height);
	const auto radius = style::ConvertScale(10);

	auto path = QPainterPath();
	path.addRoundedRect(card, radius, radius);
	p.save();
	p.setClipPath(path);
	p.drawImage(card, background);
	p.restore();

	const auto bubble = style::ConvertScale(16);
	const auto margin = style::ConvertScale(10);
	p.setPen(Qt::NoPen);
	p.setBrush(st::msgInBg);
	p.drawRoundedRect(
		card.x() + margin,
		card.y() + margin,
		card.width() / 2,
		bubble,
		bubble / 2.,
		bubble / 2.);
	p.setBrush(accent);
	p.drawRoundedRect(
		card.x() + card.width() - margin - card.width() / 2,
		card.y() + card.height() - margin - bubble,
		card.width() / 2,
		bubble,
		bubble / 2.,
		bubble / 2.);

	p.setFont(st::normalFont);
	p.setPen(st::windowFg);
	p.drawText(
		QRect(0, height + skip, size.width(), st::normalFont->height),
		Text(theme.russian, theme.english),
		style::al_top);
}

} // namespace

void ApplyTheme(not_null<Window::SessionController*> controller, int index) {
	const auto &list = Themes();
	if (index >= 0 && index < int(list.size())) {
		Apply(controller, list[index]);
	}
}

void ThemesBox(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller) {
	box->setTitle(rpl::single(Text(u"Темы RealGram"_q, u"RealGram Themes"_q)));
	box->setWidth(st::boxWideWidth);

	const auto &themes = Themes();
	const auto dark = Window::Theme::IsNightMode();
	const auto grid = box->addRow(object_ptr<Ui::RpWidget>(box));
	const auto width = st::boxWideWidth
		- st::boxRowPadding.left()
		- st::boxRowPadding.right();
	const auto cell = QSize(width / kColumns, style::ConvertScale(124));
	const auto rows = (int(themes.size()) + kColumns - 1) / kColumns;
	grid->resize(width, rows * cell.height());

	for (auto i = 0, count = int(themes.size()); i != count; ++i) {
		const auto &theme = themes[i];
		const auto &variant = dark ? theme.night : theme.day;
		const auto accent = QColor('#' + variant.accent);
		const auto background = Images::GenerateGradient(
			QSize(60, 60),
			Colors(variant));
		const auto button = Ui::CreateChild<Ui::AbstractButton>(grid);
		button->setAccessibleName(Text(theme.russian, theme.english));
		button->resize(cell);
		button->move(
			(i % kColumns) * cell.width(),
			(i / kColumns) * cell.height());
		button->paintRequest() | rpl::on_next([=, &theme] {
			auto p = QPainter(button);
			PaintTheme(
				p,
				button->size(),
				theme,
				background,
				accent);
		}, button->lifetime());
		button->setClickedCallback([=, &theme] {
			Apply(controller, theme);
			box->closeBox();
		});
	}

	box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
}

} // namespace RealGram
