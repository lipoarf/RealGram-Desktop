/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_voice_strip.h"

#include "realgram/realgram_effects.h"
#include "realgram/realgram_icons.h"
#include "ui/effects/animation_value.h"
#include "ui/painter.h"

#include "styles/style_basic.h"
#include "styles/style_chat_helpers.h"
#include "styles/style_widgets.h"

namespace RealGram {
namespace {

constexpr auto kMoveDuration = crl::time(260);
constexpr auto kShowDuration = crl::time(180);
constexpr auto kOverOpacity = 0.08;
constexpr auto kPlainOpacity = 0.14;

[[nodiscard]] int Scaled(int value) {
	return style::ConvertScale(value);
}

[[nodiscard]] float64 Between(float64 from, float64 to, float64 progress) {
	return from + (to - from) * progress;
}

[[nodiscard]] int Height() {
	return Scaled(40);
}

[[nodiscard]] int Inset() {
	return Scaled(3);
}

[[nodiscard]] int IconPart() {
	return Scaled(37);
}

[[nodiscard]] int TitleSkip() {
	return Scaled(11);
}

[[nodiscard]] const style::font &TitleFont() {
	return st::semiboldFont;
}

} // namespace

VoiceStrip::VoiceStrip(QWidget *parent)
: RpWidget(parent)
, _items([] {
	auto result = std::vector<Item>();
	for (auto i = 0; i != kVoicesCount; ++i) {
		const auto title = VoiceTitle(Voice(i));
		result.push_back({
			.voice = Voice(i),
			.title = title,
			.titleWidth = TitleFont()->width(title),
		});
	}
	return result;
}())
, _shadow(st::defaultBoxShadow)
, _extend(_shadow.extend())
, _chosen(int(Effects::Current().voice)) {
	_previous = _chosen;
	setMouseTracking(true);
	setAccessibleName(VoiceTitle(Voice(_chosen)));
	Effects::Changes() | rpl::on_next([=] {
		const auto chosen = int(Effects::Current().voice);
		if (_chosen != chosen) {
			_previous = std::exchange(_chosen, chosen);
			setAccessibleName(VoiceTitle(Voice(_chosen)));
			moveTo(countPlaces(), true);
		}
	}, lifetime());
	hide();
}

std::vector<VoiceStrip::Place> VoiceStrip::countPlaces() const {
	const auto count = int(_items.size());
	const auto available = _available - 2 * Inset();
	auto all = 0;
	auto longest = 0;
	for (const auto &item : _items) {
		all += item.titleWidth + TitleSkip();
		longest = std::max(longest, item.titleWidth + TitleSkip());
	}
	const auto icons = count * IconPart();
	const auto named = (icons + all <= available);
	const auto chosenNamed = named || (icons + longest <= available);
	const auto icon = std::min(IconPart(), available / count);

	auto result = std::vector<Place>();
	auto left = float64(Inset());
	for (auto i = 0; i != count; ++i) {
		const auto title = named || (chosenNamed && i == _chosen);
		const auto width = icon
			+ (title ? (_items[i].titleWidth + TitleSkip()) : 0);
		result.push_back({
			.left = left,
			.width = float64(width),
			.title = title ? 1. : 0.,
		});
		left += width;
	}
	return result;
}

std::vector<VoiceStrip::Place> VoiceStrip::shownPlaces() const {
	const auto progress = _moveAnimation.value(1.);
	if (progress == 1. || _from.size() != _to.size()) {
		return _to;
	}
	auto result = _to;
	for (auto i = 0; i != int(result.size()); ++i) {
		const auto &from = _from[i];
		auto &to = result[i];
		to.left = Between(from.left, to.left, progress);
		to.width = Between(from.width, to.width, progress);
		to.title = Between(from.title, to.title, progress);
	}
	return result;
}

int VoiceStrip::capsuleWidth() const {
	const auto places = shownPlaces();
	return places.empty()
		? 0
		: (int(std::ceil(places.back().left + places.back().width)) + Inset());
}

void VoiceStrip::moveTo(std::vector<Place> places, bool animated) {
	if (animated && !_to.empty()) {
		_from = shownPlaces();
		_to = std::move(places);
		_moveAnimation.stop();
		_moveAnimation.start([=] {
			refreshGeometry();
			update();
		}, 0., 1., kMoveDuration, anim::easeOutCirc);
	} else {
		_moveAnimation.stop();
		_to = std::move(places);
	}
	refreshGeometry();
	update();
}

void VoiceStrip::place(QPoint bottomLeft, int available) {
	const auto changed = (_available != available);
	_bottomLeft = bottomLeft;
	_available = available;
	if (changed) {
		moveTo(countPlaces(), false);
	} else {
		refreshGeometry();
	}
}

void VoiceStrip::refreshGeometry() {
	const auto width = capsuleWidth();
	setGeometry(
		_bottomLeft.x() - _extend.left(),
		_bottomLeft.y() - Height() - _extend.top(),
		_extend.left() + width + _extend.right(),
		_extend.top() + Height() + _extend.bottom());
}

void VoiceStrip::toggle(bool shown) {
	if (_shown == shown) {
		return;
	}
	_shown = shown;
	setAttribute(Qt::WA_TransparentForMouseEvents, !shown);
	if (shown) {
		show();
	} else {
		setOver(-1);
		_pressed = -1;
	}
	_showAnimation.start([=] {
		update();
		if (!_shown && !_showAnimation.animating()) {
			hide();
		}
	}, shown ? 0. : 1., shown ? 1. : 0., kShowDuration, anim::easeOutCubic);
}

int VoiceStrip::itemAt(QPoint point) const {
	const auto inner = point - QPoint(_extend.left(), _extend.top());
	if (inner.y() < 0 || inner.y() >= Height()) {
		return -1;
	}
	for (auto i = 0; i != int(_to.size()); ++i) {
		const auto &place = _to[i];
		if (inner.x() >= place.left && inner.x() < place.left + place.width) {
			return i;
		}
	}
	return -1;
}

void VoiceStrip::setOver(int index) {
	if (_over != index) {
		_over = index;
		setCursor((index >= 0) ? style::cur_pointer : style::cur_default);
		update();
	}
}

void VoiceStrip::mouseMoveEvent(QMouseEvent *e) {
	setOver(itemAt(e->pos()));
}

void VoiceStrip::mousePressEvent(QMouseEvent *e) {
	_pressed = (e->button() == Qt::LeftButton) ? itemAt(e->pos()) : -1;
	update();
}

void VoiceStrip::mouseReleaseEvent(QMouseEvent *e) {
	const auto pressed = std::exchange(_pressed, -1);
	update();
	if (pressed < 0 || pressed != itemAt(e->pos())) {
		return;
	}
	const auto voice = (pressed == _chosen)
		? Voice::None
		: _items[pressed].voice;
	Effects::Update([&](Effects::Values &values) { values.voice = voice; });
}

void VoiceStrip::leaveEventHook(QEvent *e) {
	setOver(-1);
	RpWidget::leaveEventHook(e);
}

void VoiceStrip::paintEvent(QPaintEvent *e) {
	const auto places = shownPlaces();
	if (places.empty()) {
		return;
	}
	auto p = QPainter(this);
	auto hq = PainterHighQualityEnabler(p);

	const auto shown = _showAnimation.value(_shown ? 1. : 0.);
	const auto capsule = QRect(
		_extend.left(),
		_extend.top(),
		capsuleWidth(),
		Height());
	p.setOpacity(shown);
	if (shown < 1.) {
		const auto scale = 0.86 + 0.14 * shown;
		p.translate(capsule.left(), capsule.bottom());
		p.scale(scale, scale);
		p.translate(-capsule.left(), -capsule.bottom());
	}
	const auto radius = Height() / 2;
	_shadow.paint(p, capsule, radius, _shadow.opacity() * shown);
	p.setPen(Qt::NoPen);
	p.setBrush(st::historyComposeAreaBg);
	p.drawRoundedRect(capsule, radius, radius);

	const auto fg = st::historyComposeAreaFg->c;
	const auto side = Height() - 2 * Inset();
	const auto background = [&](int index) {
		if (const auto color = VoiceColor(_items[index].voice)) {
			return *color;
		}
		return anim::with_alpha(fg, kPlainOpacity);
	};
	const auto itemRect = [&](int index) {
		const auto &place = places[index];
		return QRectF(
			capsule.left() + place.left,
			capsule.top() + Inset(),
			place.width,
			side);
	};

	const auto progress = _moveAnimation.value(1.);
	const auto from = itemRect(_previous);
	const auto to = itemRect(_chosen);
	const auto highlight = QRectF(
		Between(from.x(), to.x(), progress),
		from.y(),
		Between(from.width(), to.width(), progress),
		side);
	p.setBrush(anim::color(
		background(_previous),
		background(_chosen),
		progress));
	p.drawRoundedRect(highlight, side / 2., side / 2.);
	if (_over >= 0 && _over != _chosen) {
		p.setBrush(anim::with_alpha(
			fg,
			(_pressed == _over) ? (2 * kOverOpacity) : kOverOpacity));
		p.drawRoundedRect(itemRect(_over), side / 2., side / 2.);
	}

	p.setFont(TitleFont());
	for (auto i = 0; i != int(_items.size()); ++i) {
		const auto &item = _items[i];
		const auto &place = places[i];
		const auto rect = itemRect(i);
		const auto lit = !VoiceColor(item.voice)
			? 0.
			: (i == _chosen)
			? progress
			: (i == _previous)
			? (1. - progress)
			: 0.;
		const auto color = anim::color(fg, QColor(255, 255, 255), lit);
		const auto titled = (item.titleWidth + TitleSkip()) * place.title;
		const auto iconPart = rect.width() - titled;
		const auto icon = Scaled(21) * ((_pressed == i) ? 0.88 : 1.);
		PaintShape(p, VoiceShape(item.voice), QRectF(
			rect.x() + (iconPart - icon) / 2. + Scaled(1) * place.title,
			rect.y() + (rect.height() - icon) / 2.,
			icon,
			icon), color);
		if (place.title > 0.) {
			p.setOpacity(shown * place.title);
			p.setPen(color);
			p.drawText(
				QPointF(
					rect.x() + iconPart - Scaled(2),
					rect.y()
						+ (rect.height() - TitleFont()->height) / 2.
						+ TitleFont()->ascent),
				item.title);
			p.setOpacity(shown);
		}
	}
}

} // namespace RealGram
