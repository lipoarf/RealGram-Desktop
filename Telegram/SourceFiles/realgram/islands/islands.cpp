/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/islands/islands.h"

#include "realgram/lib_ui/floating_menu.h"
#include "realgram/lib_ui/sections_gap.h"
#include "realgram/realgram_storage.h"
#include "ui/effects/ripple_animation.h"
#include "ui/painter.h"
#include "ui/style/style_core.h"
#include "ui/style/style_core_icon.h"
#include "ui/style/style_core_palette.h"
#include "styles/palette.h"
#include "styles/style_basic.h"
#include "styles/style_boxes.h"
#include "styles/style_chat.h"
#include "styles/style_chat_helpers.h"
#include "styles/style_dialogs.h"
#include "styles/style_info.h"
#include "styles/style_layers.h"
#include "styles/style_media_view.h"
#include "styles/style_widgets.h"
#include "styles/style_window.h"

#include <QtGui/QPainter>

namespace RealGram::Islands {
namespace {

constexpr auto kKey = "islands";

constexpr auto kGap = 8;
constexpr auto kTopGap = 4;
constexpr auto kRadius = 18;
constexpr auto kInner = 8;
constexpr auto kInnerRadius = 22;
constexpr auto kRowSkipX = 5;
constexpr auto kRowSkipY = 1;
constexpr auto kRowRadius = 14;
constexpr auto kShadowSteps = 4;
constexpr auto kSectionRadius = 12;
constexpr auto kSectionReach = 9;
constexpr auto kSectionsGap = 26;

// How far from the corner the bend starts, in radiuses.
constexpr auto kBend = 1.52866483;

auto Started = false;

[[nodiscard]] rpl::lifetime &Lifetime() {
	static auto Result = rpl::lifetime();
	return Result;
}

[[nodiscard]] int Scaled(int value) {
	return Started ? style::ConvertScale(value) : 0;
}

[[nodiscard]] QColor Mixed(const QColor &a, const QColor &b, double part) {
	const auto mix = [&](double from, double to) {
		return from + (to - from) * part;
	};
	return QColor::fromRgbF(
		mix(a.redF(), b.redF()),
		mix(a.greenF(), b.greenF()),
		mix(a.blueF(), b.blueF()));
}

[[nodiscard]] bool Dark() {
	return st::windowBg->c.lightnessF() < 0.5;
}

// Panels have the theme's own colour, so what is behind them has to differ from
// it in any theme: darker than a dark panel, lighter than a black one, greyer
// than a white one, with a drop of the theme's accent.
[[nodiscard]] QColor ComputeBase() {
	const auto panel = st::windowBg->c;
	const auto accent = st::windowBgActive->c;
	const auto lightness = panel.lightnessF();
	if (lightness < 0.055) {
		return Mixed(Mixed(panel, Qt::white, 0.085), accent, 0.03);
	} else if (lightness < 0.5) {
		return Mixed(Mixed(panel, Qt::black, 0.45), accent, 0.03);
	}
	return Mixed(Mixed(panel, QColor(28, 43, 58), 0.085), accent, 0.045);
}

void ApplyBase() {
	const auto set = [](const char *name, const QColor &color) {
		style::main_palette::setColor(
			QLatin1String(name),
			uchar(color.red()),
			uchar(color.green()),
			uchar(color.blue()),
			uchar(color.alpha()));
	};
	const auto base = ComputeBase();
	const auto quiet = Mixed(base, st::windowSubTextFg->c, 0.8);
	const auto text = Mixed(base, st::windowFg->c, 0.85);
	const auto over = Mixed(base, st::windowFg->c, 0.1);
	for (const auto name : {
		"titleBg",
		"titleBgActive",
		"titleButtonBg",
		"titleButtonBgActive",
		"titleButtonCloseBg",
		"titleButtonCloseBgActive",
	}) {
		set(name, base);
	}
	for (const auto name : {
		"titleFg",
		"titleButtonFg",
		"titleButtonFgActive",
		"titleButtonCloseFg",
		"titleButtonCloseFgActive",
	}) {
		set(name, quiet);
	}
	for (const auto name : {
		"titleFgActive",
		"titleButtonFgOver",
		"titleButtonFgActiveOver",
	}) {
		set(name, text);
	}
	for (const auto name : { "titleButtonBgOver", "titleButtonBgActiveOver" }) {
		set(name, over);
	}
	set("titleShadow", QColor(0, 0, 0, 0));

	// The folders are one more panel here, not a part of the window's frame.
	const auto panel = st::windowBg->c;
	const auto accent = st::windowBgActive->c;
	set("sideBarBg", panel);
	set("sideBarBgActive", Mixed(panel, accent, 0.16));
	set("sideBarBgRipple", Mixed(panel, accent, 0.24));
	set("sideBarTextFg", st::windowSubTextFg->c);
	set("sideBarTextFgActive", st::windowActiveTextFg->c);
	set("sideBarIconFg", st::windowSubTextFg->c);
	set("sideBarIconFgActive", st::windowActiveTextFg->c);
	for (const auto name : {
		"sideBarBadgeBg",
		"sideBarBadgeBgActive",
		"sideBarBadgeBgMutedActive",
	}) {
		set(name, accent);
	}
	set("sideBarBadgeBgMuted", st::dialogsUnreadBgMuted->c);
	set("sideBarBadgeFg", st::windowFgActive->c);
	style::internal::ResetIcons();
}

template <typename Type>
void Set(const Type &value, Type now) {
	// The styles are plain variables behind references to constants.
	const_cast<Type&>(value) = now;
}

void TuneStyles() {
	const auto box = Scaled(16);
	const auto menu = Scaled(12);
	const auto button = Scaled(10);

	Set(st::boxRadius, box);
	Set(st::buttonRadius, button);
	Set(st::innerDropdownRadius, menu);
	Set(st::emojiPanRadius, menu);
	Set(st::infoLayerTopBar.radius, box);
	Set(st::shortInfoCover.radius, box);
	Set(st::previewMenu.radius, box);
	// Every style that is made from another one has its own copy of all.
	for (const auto style : {
		&st::defaultPopupMenu,
		&st::popupMenuWithIcons,
		&st::popupMenuExpandedSeparator,
		&st::whoReadMenu,
		&st::reactionMenu,
		&st::historySponsorInfoMenu,
		&st::foldersMenu,
		&st::ownedStickerSetsMenu,
		&st::dialogsSearchInMenu,
		&st::windowTitlePopup,
		&st::mediaviewPopupMenu,
		&st::storiesPopupMenu,
		&st::storiesPopupMenuWithIcons,
		&st::storiesViewsMenu,
	}) {
		Set(style->radius, menu);
	}
	Set(st::defaultToast.radius, menu);
	Set(st::defaultMultilineToast.radius, menu);
	Set(st::defaultImportantTooltip.radius, Scaled(8));

	Set(st::boxDividerHeight, Scaled(kSectionsGap));
	Set(st::defaultBoxDividerLabelPadding, style::margins(
		Scaled(22),
		Scaled(kSectionReach + 7),
		Scaled(22),
		Scaled(kSectionReach + 11)));
	SetSectionsRounding(Scaled(kSectionRadius), Scaled(kSectionReach));
	SetMenuFloats(true);
}

} // namespace

bool Enabled() {
	return Started;
}

bool EnabledAfterRestart() {
	return Storage::Read(QString::fromLatin1(kKey)).toBool(true);
}

void SetEnabledAfterRestart(bool enabled) {
	Storage::Write(QString::fromLatin1(kKey), enabled);
}

void Start() {
	if (Started || !EnabledAfterRestart()) {
		return;
	}
	Started = true;
	TuneStyles();
	ApplyBase();
	style::PaletteChanged() | rpl::on_next(ApplyBase, Lifetime());
}

int Gap() {
	return Scaled(kGap);
}

int TopGap() {
	return Scaled(kTopGap);
}

int Radius() {
	return Scaled(kRadius);
}

int Inner() {
	return Scaled(kInner);
}

int InnerRadius() {
	return Scaled(kInnerRadius);
}

QPainterPath Rounded(const QRectF &rect, double radius) {
	const auto half = std::min(rect.width(), rect.height()) / 2.;
	const auto r = radius;
	auto result = QPainterPath();
	if (r <= 0. || half <= 0.) {
		result.addRect(rect);
		return result;
	} else if (r * kBend > half) {
		// No place for the long bend, so this is almost a capsule.
		const auto circle = std::min(r, half);
		result.addRoundedRect(rect, circle, circle);
		return result;
	}
	// Every corner is the same three curves, turned.
	const auto corner = [&](QPointF at, QPointF along, QPointF down) {
		const auto point = [&](double x, double y) {
			return at + along * (x * r) + down * (y * r);
		};
		result.lineTo(point(kBend, 0.));
		result.cubicTo(
			point(1.08849296, 0.),
			point(0.86840694, 0.),
			point(0.63149379, 0.07491139));
		result.cubicTo(
			point(0.37282383, 0.16905956),
			point(0.16905956, 0.37282383),
			point(0.07491139, 0.63149379));
		result.cubicTo(
			point(0., 0.86840694),
			point(0., 1.08849296),
			point(0., kBend));
	};
	const auto left = QPointF(-1., 0.);
	const auto right = QPointF(1., 0.);
	const auto up = QPointF(0., -1.);
	const auto down = QPointF(0., 1.);
	result.moveTo(rect.left() + kBend * r, rect.top());
	corner(rect.topRight(), left, down);
	corner(rect.bottomRight(), up, left);
	corner(rect.bottomLeft(), right, up);
	corner(rect.topLeft(), down, right);
	result.closeSubpath();
	return result;
}

void FillBase(QPainter &p, const QRect &rect) {
	p.fillRect(rect, st::titleBg);
}

void PaintShadow(QPainter &p, const QRect &panel) {
	if (!Started) {
		return;
	}
	auto hq = PainterHighQualityEnabler(p);
	// It ends where the window's title begins and in the middle between two
	// panels, so it never meets anything.
	const auto step = TopGap() / double(kShadowSteps);
	auto color = QColor(0, 0, 0, Dark() ? 13 : 5);
	p.setPen(Qt::NoPen);
	p.setBrush(color);
	for (auto i = 1; i <= kShadowSteps; ++i) {
		const auto grow = i * step;
		p.drawPath(Rounded(
			QRectF(panel).adjusted(-grow, -grow, grow, grow),
			Radius() + grow));
	}
}

void PaintSectionTop(
		QPainter &p,
		const QRect &above,
		const QBrush &section) {
	if (!Started) {
		return;
	}
	const auto radius = Scaled(kSectionRadius);
	const auto reach = Scaled(kSectionReach);
	p.save();
	{
		auto hq = PainterHighQualityEnabler(p);
		p.setClipRect(above, Qt::IntersectClip);
		p.setPen(Qt::NoPen);
		p.setBrush(section);
		p.drawRoundedRect(
			QRectF(
				above.x(),
				above.y() + above.height() - reach,
				above.width(),
				4. * radius),
			radius,
			radius);
	}
	p.restore();
}

QColor BorderColor() {
	return Dark() ? QColor(255, 255, 255, 20) : QColor(0, 0, 0, 16);
}

void FillPanel(QPainter &p, const QRect &panel, const QBrush &brush) {
	auto hq = PainterHighQualityEnabler(p);
	const auto inset = st::lineWidth / 2.;
	p.setPen(QPen(BorderColor(), st::lineWidth));
	p.setBrush(brush);
	p.drawPath(Rounded(
		QRectF(panel).adjusted(inset, inset, -inset, -inset),
		Radius()));
}

void FillRow(
		QPainter &p,
		const QRect &row,
		const QBrush &list,
		const QBrush *highlight) {
	if (!Started) {
		p.fillRect(row, highlight ? *highlight : list);
		return;
	}
	p.fillRect(row, list);
	if (!highlight) {
		return;
	}
	const auto x = Scaled(kRowSkipX);
	const auto y = Scaled(kRowSkipY);
	auto hq = PainterHighQualityEnabler(p);
	p.setPen(Qt::NoPen);
	p.setBrush(*highlight);
	p.drawPath(Rounded(
		QRectF(row).adjusted(x, y, -x, -y),
		Scaled(kRowRadius)));
}

QImage RowRippleMask(QSize size) {
	if (!Started) {
		return Ui::RippleAnimation::RectMask(size);
	}
	return Ui::RippleAnimation::MaskByDrawer(size, false, [&](QPainter &p) {
		const auto x = Scaled(kRowSkipX);
		const auto y = Scaled(kRowSkipY);
		p.drawPath(Rounded(
			QRectF(QPointF(), QSizeF(size)).adjusted(x, y, -x, -y),
			Scaled(kRowRadius)));
	});
}

} // namespace RealGram::Islands
