/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_themes_box.h"

#include "core/application.h"
#include "core/core_settings.h"
#include "core/file_utilities.h"
#include "lang/lang_keys.h"
#include "realgram/realgram_text.h"
#include "realgram/realgram_themes.h"
#include "realgram/realgram_ui.h"
#include "settings/settings_common.h"
#include "ui/abstract_button.h"
#include "ui/image/image_prepare.h"
#include "ui/layers/generic_box.h"
#include "ui/painter.h"
#include "ui/vertical_list.h"
#include "ui/widgets/buttons.h"
#include "ui/wrap/vertical_layout.h"
#include "window/themes/window_theme.h"
#include "window/window_session_controller.h"

#include "styles/style_layers.h"
#include "styles/style_settings.h"
#include "styles/style_widgets.h"

namespace RealGram {
namespace {

constexpr auto kColumns = 4;

// Things in a small picture have to be larger to be seen.
constexpr auto kPreviewUnits = 220.;

struct State {
	rpl::variable<QString> current;
	rpl::variable<bool> dark;
};

// A small chat in the colours of the theme with the theme's name under it.
struct Tile {
	QString name;
	QImage background;
	QColor accent;
	bool dark = false;
	bool own = false;
};

void PaintBubble(
		QPainter &p,
		const QRectF &rect,
		const QColor &bg,
		const QColor &lines,
		bool out) {
	const auto radius = style::ConvertFloatScale(7.);
	const auto tail = style::ConvertFloatScale(2.5);
	auto path = QPainterPath();
	path.setFillRule(Qt::WindingFill);
	path.addRoundedRect(rect, radius, radius);
	path.addRoundedRect(
		out
			? QRectF(
				rect.right() - 2 * radius,
				rect.bottom() - 2 * radius,
				2 * radius,
				2 * radius)
			: QRectF(
				rect.left(),
				rect.bottom() - 2 * radius,
				2 * radius,
				2 * radius),
		tail,
		tail);
	p.setPen(Qt::NoPen);
	p.setBrush(bg);
	p.drawPath(path);

	const auto line = style::ConvertFloatScale(3.);
	const auto left = rect.left() + style::ConvertFloatScale(7.);
	const auto width = rect.width() - style::ConvertFloatScale(14.);
	p.setBrush(lines);
	p.drawRoundedRect(
		QRectF(
			left,
			rect.top() + style::ConvertFloatScale(7.),
			width,
			line),
		line / 2.,
		line / 2.);
	p.drawRoundedRect(
		QRectF(
			left,
			rect.bottom() - style::ConvertFloatScale(7.) - line,
			width * 0.6,
			line),
		line / 2.,
		line / 2.);
}

void PaintTile(
		QPainter &p,
		QSize size,
		const Tile &tile,
		bool chosen,
		float64 over) {
	auto hq = PainterHighQualityEnabler(p);
	const auto ring = style::ConvertFloatScale(2.);
	const auto skip = style::ConvertFloatScale(6.);
	const auto text = st::normalFont->height;
	const auto card = QRectF(
		skip,
		skip,
		size.width() - 2 * skip,
		size.height() - text - style::ConvertFloatScale(8.) - 2 * skip);
	const auto radius = style::ConvertFloatScale(12.);

	if (chosen) {
		const auto away = style::ConvertFloatScale(3.5);
		p.setPen(QPen(st::windowActiveTextFg->c, ring));
		p.setBrush(Qt::NoBrush);
		p.drawRoundedRect(
			card.marginsAdded({ away, away, away, away }),
			radius + away,
			radius + away);
	}

	auto path = QPainterPath();
	path.addRoundedRect(card, radius, radius);
	p.save();
	p.setClipPath(path, Qt::IntersectClip);
	if (!tile.background.isNull()) {
		p.drawImage(card, tile.background);
	} else {
		p.fillRect(card, st::windowBgOver);
	}
	p.restore();

	if (tile.own && tile.background.isNull()) {
		const auto center = card.center();
		const auto half = style::ConvertFloatScale(9.);
		auto pen = QPen(st::windowActiveTextFg->c, style::ConvertFloatScale(2.4));
		pen.setCapStyle(Qt::RoundCap);
		p.setPen(pen);
		p.drawLine(center - QPointF(half, 0), center + QPointF(half, 0));
		p.drawLine(center - QPointF(0, half), center + QPointF(0, half));
	} else {
		const auto margin = style::ConvertFloatScale(8.);
		const auto width = card.width() * 0.56;
		const auto height = style::ConvertFloatScale(25.);
		PaintBubble(
			p,
			QRectF(card.x() + margin, card.y() + margin, width, height),
			tile.dark ? QColor(0x21, 0x2A, 0x3A) : QColor(255, 255, 255),
			tile.dark ? QColor(255, 255, 255, 90) : QColor(0, 0, 0, 60),
			false);
		PaintBubble(
			p,
			QRectF(
				card.right() - margin - width,
				card.bottom() - margin - height,
				width,
				height),
			tile.accent,
			QColor(255, 255, 255, 190),
			true);
	}
	if (over > 0.) {
		p.setPen(Qt::NoPen);
		p.setBrush(QColor(255, 255, 255, int(26 * over)));
		p.drawRoundedRect(card, radius, radius);
	}

	const auto &font = chosen ? st::semiboldFont : st::normalFont;
	p.setFont(font);
	p.setPen(chosen ? st::windowActiveTextFg : st::windowFg);
	p.drawText(
		QRect(0, size.height() - text, size.width(), text),
		font->elided(tile.name, size.width()),
		style::al_top);
}

void SetupTile(
		not_null<Ui::AbstractButton*> button,
		const QString &name,
		Fn<Tile()> make,
		rpl::producer<bool> chosen,
		rpl::producer<> changes) {
	struct Painted {
		std::optional<Tile> tile;
		bool chosen = false;
		bool hovered = false;
		Ui::Animations::Simple over;
	};
	const auto painted = button->lifetime().make_state<Painted>();
	button->setAccessibleName(name);
	std::move(chosen) | rpl::on_next([=](bool value) {
		painted->chosen = value;
		button->update();
	}, button->lifetime());
	std::move(changes) | rpl::on_next([=] {
		painted->tile = std::nullopt;
		button->update();
	}, button->lifetime());
	button->events() | rpl::on_next([=](not_null<QEvent*> e) {
		const auto enter = (e->type() == QEvent::Enter);
		if (enter || e->type() == QEvent::Leave) {
			painted->hovered = enter;
			painted->over.start(
				[=] { button->update(); },
				enter ? 0. : 1.,
				enter ? 1. : 0.,
				st::defaultToggle.duration);
		}
	}, button->lifetime());
	button->paintRequest() | rpl::on_next([=] {
		// Only what is seen is drawn: there are dozens of pictures.
		if (!painted->tile) {
			painted->tile = make();
		}
		auto p = QPainter(button);
		PaintTile(
			p,
			button->size(),
			*painted->tile,
			painted->chosen,
			painted->over.value(painted->hovered ? 1. : 0.));
	}, button->lifetime());
}

[[nodiscard]] TilesDescriptor Tiles(int count) {
	return {
		.count = count,
		.columns = kColumns,
		.height = style::ConvertScale(128),
		.skip = style::ConvertScale(8),
		.side = st::boxRowPadding.left() - style::ConvertScale(6),
	};
}

[[nodiscard]] QString NameOf(const Theme &theme) {
	return Text(theme.russian, theme.english);
}

void ChoosePicture(
		not_null<Ui::GenericBox*> box,
		Fn<void(QImage)> chosen) {
	FileDialog::GetOpenPath(
		box.get(),
		tr::lng_choose_image(tr::now),
		FileDialog::ImagesOrAllFilter(),
		crl::guard(box, [=](const FileDialog::OpenResult &result) {
			if (result.paths.isEmpty() && result.remoteContent.isEmpty()) {
				return;
			}
			auto read = Images::Read({
				.path = (result.paths.isEmpty()
					? QString()
					: result.paths.front()),
				.content = result.remoteContent,
				.forceOpaque = true,
			}).image;
			if (read.isNull()) {
				box->showToast(Text(
					u"Не получилось открыть эту картинку"_q,
					u"This picture could not be opened"_q));
				return;
			}
			chosen(std::move(read));
		}));
}

} // namespace

void ThemesBox(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller) {
	box->setTitle(rpl::single(Text(u"Темы RealGram"_q, u"RealGram Themes"_q)));
	box->setWidth(st::boxWideWidth);

	const auto container = box->verticalLayout();
	const auto state = box->lifetime().make_state<State>();
	const auto refresh = [=] {
		state->dark = Window::Theme::IsNightMode();
		state->current = CurrentThemeId();
	};
	refresh();
	Window::Theme::IsNightModeValue() | rpl::on_next([=] {
		// The program is still being repainted now.
		crl::on_main(box, refresh);
	}, box->lifetime());

	const auto apply = [=](const Theme &theme) {
		ApplyTheme(controller, theme);
		refresh();
	};
	const auto isCurrent = [=](const Theme &theme) {
		const auto picture = theme.day.wallpaper.isEmpty();
		return rpl::combine(
			state->current.value(),
			state->dark.value(),
			[=, id = theme.id, needed = theme.dark](
					const QString &current,
					bool dark) {
				return (current == id) && (!picture || dark == needed);
			}) | rpl::distinct_until_changed();
	};

	AddHeader(container, Text(u"С рисунком"_q, u"With a Picture"_q));
	const auto &pictures = PictureThemes();
	auto tiles = AddTiles(container, Tiles(int(pictures.size()) + 1));
	const auto side = style::ConvertScale(120) * style::DevicePixelRatio();
	SetupTile(
		tiles[0],
		Text(u"Своя картинка"_q, u"Your Picture"_q),
		[=] {
			return Tile{
				.name = Text(u"Своя"_q, u"Your Own"_q),
				.own = true,
			};
		},
		state->current.value() | rpl::map(
			rpl::mappers::_1 == OwnPictureThemeId()),
		rpl::never<>());
	tiles[0]->setClickedCallback([=] {
		ChoosePicture(box, [=](QImage picture) {
			ApplyPictureTheme(controller, picture);
			refresh();
		});
	});
	for (auto i = 0, count = int(pictures.size()); i != count; ++i) {
		const auto &theme = pictures[i];
		const auto button = tiles[i + 1];
		SetupTile(button, NameOf(theme), [=, &theme] {
			return Tile{
				.name = NameOf(theme),
				.background = ThemePicture(
					theme.scene,
					{ side, side * 4 / 5 },
					kPreviewUnits),
				.accent = QColor('#' + theme.day.accent),
				.dark = theme.dark,
			};
		}, isCurrent(theme), rpl::never<>());
		button->setClickedCallback([=, &theme] { apply(theme); });
	}
	AddFooter(container, Text(
		u"К каждой теме подобраны цвета всего приложения. Если выбрать "
		"свою картинку, RealGram возьмёт цвета из неё."_q,
		u"Every theme has its own colors for the whole app. If you choose "
		"your picture, RealGram takes the colors from it."_q));

	AddHeader(container, Text(u"Цветные"_q, u"Colors"_q));
	const auto &colors = ColorThemes();
	const auto switchTo = [=](bool dark) {
		if (Window::Theme::IsNightMode() == dark) {
			return;
		}
		const auto id = state->current.current();
		Core::App().settings().setSystemDarkModeEnabled(false);
		Window::Theme::ToggleNightMode();
		Window::Theme::KeepApplied();
		const auto &list = ColorThemes();
		const auto i = ranges::find(list, id, &Theme::id);
		if (i != end(list)) {
			// Its background is another one for the night.
			ApplyTheme(controller, *i);
		}
		refresh();
	};
	const auto toggle = Settings::AddButtonWithIcon(
		container,
		rpl::single(Text(u"Тёмный вид"_q, u"Dark Look"_q)),
		st::settingsButtonNoIcon);
	toggle->toggleOn(state->dark.value());
	toggle->toggledChanges() | rpl::on_next([=](bool dark) {
		crl::on_main(container, [=] { switchTo(dark); });
	}, toggle->lifetime());
	Ui::AddSkip(container, style::ConvertScale(6));

	tiles = AddTiles(container, Tiles(int(colors.size())));
	for (auto i = 0, count = int(colors.size()); i != count; ++i) {
		const auto &theme = colors[i];
		const auto button = tiles[i];
		SetupTile(button, NameOf(theme), [=, &theme] {
			const auto dark = state->dark.current();
			const auto &variant = dark ? theme.night : theme.day;
			return Tile{
				.name = NameOf(theme),
				.background = Images::GenerateGradient(
					QSize(60, 60),
					ThemeColors(variant)),
				.accent = QColor('#' + variant.accent),
				.dark = dark,
			};
		}, isCurrent(theme), state->dark.changes() | rpl::to_empty);
		button->setClickedCallback([=, &theme] { apply(theme); });
	}
	Ui::AddSkip(container, style::ConvertScale(10));

	box->addButton(tr::lng_box_done(), [=] { box->closeBox(); });
}

} // namespace RealGram
