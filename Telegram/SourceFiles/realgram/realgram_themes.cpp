/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_themes.h"

#include "core/application.h"
#include "core/core_settings.h"
#include "data/data_wall_paper.h"
#include "mainwidget.h"
#include "realgram/profile/profile_scenes.h"
#include "realgram/realgram_storage.h"
#include "storage/localstorage.h"
#include "ui/style/style_core_color.h"
#include "window/themes/window_theme.h"
#include "window/themes/window_themes_embedded.h"
#include "window/window_session_controller.h"

#include <QtCore/QJsonObject>

namespace RealGram {
namespace {

using Profile::Scene;

const auto kStorageKey = u"theme"_q;
const auto kOwnPicture = u"own"_q;

constexpr auto kPictureWidth = 1920;
constexpr auto kPictureHeight = 1200;
constexpr auto kPictureUnits = 460.;

// The fireworks are open and the snow is everywhere at this moment.
constexpr auto kPictureMoment = 5.2;

[[nodiscard]] QColor FromHex(const QString &hex) {
	return QColor('#' + hex);
}

void ApplyColors(bool dark, const QColor &day, const QColor &night) {
	using namespace Window::Theme;

	auto &settings = Core::App().settings();
	settings.setSystemAccentColorEnabled(false);
	if (IsNightMode() != dark) {
		settings.setSystemDarkModeEnabled(false);
		ToggleNightMode();
		KeepApplied();
	}
	auto &accents = settings.themesAccentColors();
	accents.set(EmbeddedType::DayBlue, day);
	accents.set(EmbeddedType::Default, day);
	accents.set(EmbeddedType::Night, night);
	accents.set(EmbeddedType::NightGreen, night);
	Local::writeSettings();

	ApplyDefaultWithPath(dark
		? u":/gui/night.tdesktop-theme"_q
		: u":/gui/day-blue.tdesktop-theme"_q);
	KeepApplied();
}

// What is used now, to see later whether it was changed by hand.
void Remember(const QString &id, const QColor &day, const QColor &night) {
	Storage::Write(kStorageKey, QJsonObject{
		{ u"id"_q, id },
		{ u"day"_q, day.name() },
		{ u"night"_q, night.name() },
	});
}

[[nodiscard]] QColor AccentOf(const QImage &picture, bool dark) {
	const auto main = Profile::PictureColors(picture).front();
	return QColor::fromHslF(
		std::max(main.hslHueF(), 0.f),
		std::max(main.hslSaturationF(), 0.55f),
		dark ? 0.68f : 0.45f);
}

} // namespace

const std::vector<Theme> &ColorThemes() {
	static const auto result = std::vector<Theme>{
		{
			u"realgram"_q,
			u"RealGram"_q,
			u"RealGram"_q,
			{ u"7b5cff"_q, u"c9b8ff~ead9ff~b4c6ff~f3d6f5"_q },
			{ u"9d84ff"_q, u"1b1240~2a1658~101a3d~2c0f3f"_q },
		},
		{
			u"neon"_q,
			u"Неон"_q,
			u"Neon"_q,
			{ u"0091ea"_q, u"b5f4ff~e2c6ff~c4fff0~d6d0ff"_q },
			{ u"00e5ff"_q, u"0a0016~12002b~00121f~0b0b2a"_q },
		},
		{
			u"aurora"_q,
			u"Аврора"_q,
			u"Aurora"_q,
			{ u"00a884"_q, u"9be7d8~b8e0ff~d5f5c8~8fd3f4"_q },
			{ u"2ee6b6"_q, u"062b2b~0b2340~0c3324~041b2e"_q },
		},
		{
			u"ocean"_q,
			u"Океан"_q,
			u"Ocean"_q,
			{ u"1e88e5"_q, u"a8d8ff~bfc8ff~9fe8f0~c7e3ff"_q },
			{ u"4fa8ff"_q, u"07162e~0a2346~061e2a~101538"_q },
		},
		{
			u"sunset"_q,
			u"Закат"_q,
			u"Sunset"_q,
			{ u"f0603c"_q, u"ffc9a8~ffb3c7~ffe0a3~f7a8b8"_q },
			{ u"ff8a65"_q, u"2e0f12~3a1426~2b1a0a~1f0b1e"_q },
		},
		{
			u"sakura"_q,
			u"Сакура"_q,
			u"Sakura"_q,
			{ u"e0508f"_q, u"ffc7dd~f0d0ff~ffdde6~e6c9f5"_q },
			{ u"ff7eb6"_q, u"2a0c1c~24102f~300f22~1a0b26"_q },
		},
		{
			u"forest"_q,
			u"Лес"_q,
			u"Forest"_q,
			{ u"2e9b4f"_q, u"c5e6b0~a9d9a0~e0eec0~b7dcb4"_q },
			{ u"5fd37f"_q, u"0b1d10~132a16~0d2018~172612"_q },
		},
		{
			u"graphite"_q,
			u"Графит"_q,
			u"Graphite"_q,
			{ u"4f5d6e"_q, u"d9dee5~c9cfd8~e3e6ea~cdd3db"_q },
			{ u"a0aec0"_q, u"14171c~1c2027~101317~181b21"_q },
		},
		{
			u"lavender"_q,
			u"Лаванда"_q,
			u"Lavender"_q,
			{ u"8b6fd6"_q, u"e3d9ff~d3dcff~f1e4ff~d9cff7"_q },
			{ u"b8a2ff"_q, u"1a1530~231a40~15172f~26183a"_q },
		},
		{
			u"mint"_q,
			u"Мята"_q,
			u"Mint"_q,
			{ u"12a594"_q, u"c6f7e6~d7fbea~b8efe0~e6fbd9"_q },
			{ u"5ef0d0"_q, u"08231f~0c2f2a~0a2622~103326"_q },
		},
		{
			u"ruby"_q,
			u"Рубин"_q,
			u"Ruby"_q,
			{ u"d1274b"_q, u"ffc2cc~ffd6d0~f9b3c6~ffdfe0"_q },
			{ u"ff5c7c"_q, u"2b070f~3a0a18~24060f~330e12"_q },
		},
		{
			u"emerald"_q,
			u"Изумруд"_q,
			u"Emerald"_q,
			{ u"0a8f5b"_q, u"a6ecc8~c4f3d2~8fe0bd~d3f5dc"_q },
			{ u"32d98c"_q, u"04211a~072e21~051c1a~0a3320"_q },
		},
		{
			u"lemonade"_q,
			u"Лимонад"_q,
			u"Lemonade"_q,
			{ u"c98a00"_q, u"fff0a8~ffe08f~f9f7c0~ffd9a0"_q },
			{ u"ffd54a"_q, u"241c05~2e2406~201a08~332509"_q },
		},
		{
			u"peach"_q,
			u"Персик"_q,
			u"Peach"_q,
			{ u"ee7752"_q, u"ffd9c2~ffe6d0~ffc8b8~fff0dc"_q },
			{ u"ffab8a"_q, u"2a1610~351b14~24130f~3a2114"_q },
		},
		{
			u"grape"_q,
			u"Виноград"_q,
			u"Grape"_q,
			{ u"8e2fb0"_q, u"e6bdf7~d6b8ff~f3c9ee~cdb5f2"_q },
			{ u"cf7bff"_q, u"1f0a2e~2b0e40~190a2a~330f3c"_q },
		},
		{
			u"ice"_q,
			u"Лёд"_q,
			u"Ice"_q,
			{ u"3a9bd9"_q, u"dff3ff~cde9fb~eefaff~d2e4ff"_q },
			{ u"8fd9ff"_q, u"0b1a26~10263a~0c1e2c~152a3d"_q },
		},
		{
			u"coffee"_q,
			u"Кофе"_q,
			u"Coffee"_q,
			{ u"8a5a3b"_q, u"ecd9c4~dcc3a8~f3e6d6~d3b799"_q },
			{ u"d6a67c"_q, u"1c130d~261a12~18110c~2d1f15"_q },
		},
		{
			u"midnight"_q,
			u"Полночь"_q,
			u"Midnight"_q,
			{ u"3450d8"_q, u"c3ccff~b3bdf7~d9deff~aab8f2"_q },
			{ u"7d95ff"_q, u"05071a~0a0e2b~060a1f~0e1238"_q },
		},
		{
			u"watermelon"_q,
			u"Арбуз"_q,
			u"Watermelon"_q,
			{ u"e8425a"_q, u"ffc4c4~d0f0b8~ffd9cf~b8e6a8"_q },
			{ u"ff6f7d"_q, u"2b0b10~0f2413~300e14~142b14"_q },
		},
		{
			u"lagoon"_q,
			u"Лагуна"_q,
			u"Lagoon"_q,
			{ u"0097a7"_q, u"a5eef2~bff5e4~8fe0ea~d0f7f0"_q },
			{ u"3fe0ea"_q, u"04222a~062e36~051d28~083833"_q },
		},
		{
			u"raspberry"_q,
			u"Малина"_q,
			u"Raspberry"_q,
			{ u"c2185b"_q, u"ffb8d2~ffc9c9~f5a6cf~ffd5e2"_q },
			{ u"ff5fa2"_q, u"2c0719~3b0a24~230616~3d0d1c"_q },
		},
		{
			u"honey"_q,
			u"Мёд"_q,
			u"Honey"_q,
			{ u"d67a00"_q, u"ffe0a3~ffd28a~fff0c8~ffc97a"_q },
			{ u"ffb640"_q, u"271804~332006~201405~3a2608"_q },
		},
		{
			u"mist"_q,
			u"Туман"_q,
			u"Mist"_q,
			{ u"5b7c99"_q, u"dbe5ec~c8d6e0~e8eef2~cfdbe6"_q },
			{ u"9dbdd8"_q, u"12191f~1a232b~10161b~1f2a33"_q },
		},
		{
			u"candy"_q,
			u"Леденец"_q,
			u"Candy"_q,
			{ u"f0489a"_q, u"ffc6e8~c6e4ff~ffe0b8~d8c9ff"_q },
			{ u"ff86c8"_q, u"2a0f2b~0f1f38~33142a~1a1438"_q },
		},
		{
			u"indigo"_q,
			u"Индиго"_q,
			u"Indigo"_q,
			{ u"4338ca"_q, u"c7c4ff~b9c8ff~dccfff~aebcff"_q },
			{ u"8f88ff"_q, u"0d0b2e~151243~0b1036~1c1450"_q },
		},
		{
			u"pistachio"_q,
			u"Фисташка"_q,
			u"Pistachio"_q,
			{ u"6b9a2f"_q, u"dff0b5~cfe8a6~eef6cc~c2e0a0"_q },
			{ u"b4e06a"_q, u"161f0a~1f2b0d~131c0c~26330f"_q },
		},
		{
			u"rose"_q,
			u"Роза"_q,
			u"Rose"_q,
			{ u"c8596f"_q, u"f7d3d8~f2c4cc~fbe4e2~edbac8"_q },
			{ u"f29aae"_q, u"261318~311821~201015~3a1d25"_q },
		},
		{
			u"volcano"_q,
			u"Вулкан"_q,
			u"Volcano"_q,
			{ u"d84315"_q, u"ffc4a8~ffb199~ffdcb8~f79f8f"_q },
			{ u"ff7043"_q, u"1c0a07~2e0f08~160a0a~3b150a"_q },
		},
	};
	return result;
}

const std::vector<Theme> &PictureThemes() {
	static const auto result = std::vector<Theme>{
		{
			u"p-fireworks"_q,
			u"Салют"_q,
			u"Fireworks"_q,
			{ u"ff5c86"_q, QString() },
			{ u"ff5c86"_q, QString() },
			Scene::Fireworks,
			true,
		},
		{
			u"p-aurora"_q,
			u"Сияние"_q,
			u"Aurora"_q,
			{ u"35d6a0"_q, QString() },
			{ u"35d6a0"_q, QString() },
			Scene::Aurora,
			true,
		},
		{
			u"p-snow"_q,
			u"Снегопад"_q,
			u"Snowfall"_q,
			{ u"6db3ff"_q, QString() },
			{ u"6db3ff"_q, QString() },
			Scene::Snow,
			true,
		},
		{
			u"p-space"_q,
			u"Космос"_q,
			u"Space"_q,
			{ u"b07bff"_q, QString() },
			{ u"b07bff"_q, QString() },
			Scene::Space,
			true,
		},
		{
			u"p-meteors"_q,
			u"Звездопад"_q,
			u"Meteors"_q,
			{ u"8fa2ff"_q, QString() },
			{ u"8fa2ff"_q, QString() },
			Scene::Meteors,
			true,
		},
		{
			u"p-city"_q,
			u"Мегаполис"_q,
			u"City"_q,
			{ u"ff9a76"_q, QString() },
			{ u"ff9a76"_q, QString() },
			Scene::City,
			true,
		},
		{
			u"p-retro"_q,
			u"Ретровейв"_q,
			u"Retrowave"_q,
			{ u"ff4fa8"_q, QString() },
			{ u"ff4fa8"_q, QString() },
			Scene::Neon,
			true,
		},
		{
			u"p-fireflies"_q,
			u"Светлячки"_q,
			u"Fireflies"_q,
			{ u"a5dc5c"_q, QString() },
			{ u"a5dc5c"_q, QString() },
			Scene::Fireflies,
			true,
		},
		{
			u"p-depth"_q,
			u"Глубина"_q,
			u"Depth"_q,
			{ u"3ccbe6"_q, QString() },
			{ u"3ccbe6"_q, QString() },
			Scene::Depth,
			true,
		},
		{
			u"p-gold"_q,
			u"Золото"_q,
			u"Gold"_q,
			{ u"e0b25a"_q, QString() },
			{ u"e0b25a"_q, QString() },
			Scene::Gold,
			true,
		},
		{
			u"p-contours"_q,
			u"Рельеф"_q,
			u"Contours"_q,
			{ u"3fd0b8"_q, QString() },
			{ u"3fd0b8"_q, QString() },
			Scene::Contours,
			true,
		},
		{
			u"p-cubes"_q,
			u"Кубы"_q,
			u"Cubes"_q,
			{ u"a98aff"_q, QString() },
			{ u"a98aff"_q, QString() },
			Scene::Cubes,
			true,
		},
		{
			u"p-mountains"_q,
			u"Горы"_q,
			u"Mountains"_q,
			{ u"9a4f93"_q, QString() },
			{ u"9a4f93"_q, QString() },
			Scene::Mountains,
			false,
		},
		{
			u"p-blossom"_q,
			u"Цветение"_q,
			u"Blossom"_q,
			{ u"d9447f"_q, QString() },
			{ u"d9447f"_q, QString() },
			Scene::Sakura,
			false,
		},
		{
			u"p-clouds"_q,
			u"Облака"_q,
			u"Clouds"_q,
			{ u"2c7be0"_q, QString() },
			{ u"2c7be0"_q, QString() },
			Scene::Clouds,
			false,
		},
		{
			u"p-hologram"_q,
			u"Перелив"_q,
			u"Iridescence"_q,
			{ u"8b5cf6"_q, QString() },
			{ u"8b5cf6"_q, QString() },
			Scene::Hologram,
			false,
		},
	};
	return result;
}

std::vector<QColor> ThemeColors(const ThemeVariant &variant) {
	auto result = std::vector<QColor>();
	for (const auto &part : variant.wallpaper.split('~')) {
		result.push_back(FromHex(part));
	}
	return result;
}

QImage ThemePicture(Scene scene, QSize size, double units) {
	auto result = QImage(size, QImage::Format_RGB32);
	result.fill(Qt::black);
	auto p = QPainter(&result);
	const auto rect = QRectF(QPointF(), QSizeF(size));
	Profile::PaintScene(p, rect, scene, units);
	Profile::PaintSceneLive(p, rect, scene, kPictureMoment, units);
	p.end();
	return result;
}

void ApplyTheme(
		not_null<Window::SessionController*> controller,
		const Theme &theme) {
	const auto day = FromHex(theme.day.accent);
	const auto night = FromHex(theme.night.accent);
	const auto picture = (theme.scene != Scene::None);
	const auto dark = picture ? theme.dark : Window::Theme::IsNightMode();
	ApplyColors(dark, day, night);

	const auto content = controller->content();
	if (picture) {
		content->setChatBackground(
			Data::CustomWallPaper(),
			ThemePicture(
				theme.scene,
				{ kPictureWidth, kPictureHeight },
				kPictureUnits));
	} else if (const auto paper = Data::WallPaper::FromColorsSlug(
			(dark ? theme.night : theme.day).wallpaper)) {
		content->setChatBackground(*paper);
	}
	Remember(theme.id, day, night);
}

void ApplyPictureTheme(
		not_null<Window::SessionController*> controller,
		const QImage &picture) {
	if (picture.isNull()) {
		return;
	}
	const auto day = AccentOf(picture, false);
	const auto night = AccentOf(picture, true);
	ApplyColors(Window::Theme::IsNightMode(), day, night);

	const auto limit = QSize(2 * kPictureWidth, 2 * kPictureHeight);
	const auto fits = (picture.width() <= limit.width())
		&& (picture.height() <= limit.height());
	controller->content()->setChatBackground(
		Data::CustomWallPaper(),
		(fits
			? picture
			: picture.scaled(
				limit,
				Qt::KeepAspectRatio,
				Qt::SmoothTransformation)
		).convertToFormat(QImage::Format_RGB32));
	Remember(kOwnPicture, day, night);
}

QString CurrentThemeId() {
	using namespace Window::Theme;

	const auto saved = Storage::Read(kStorageKey).toObject();
	const auto dark = IsNightMode();
	const auto &accents = Core::App().settings().themesAccentColors();
	const auto current = accents.get(dark
		? EmbeddedType::Night
		: EmbeddedType::DayBlue);
	const auto expected = saved[dark ? u"night"_q : u"day"_q].toString();
	return (current && !expected.isEmpty() && current->name() == expected)
		? saved[u"id"_q].toString()
		: QString();
}

QString OwnPictureThemeId() {
	return kOwnPicture;
}

} // namespace RealGram
