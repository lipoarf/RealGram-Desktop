/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/profile/profile_cover.h"

#include "data/data_changes.h"
#include "data/data_peer.h"
#include "main/main_session.h"
#include "realgram/profile/profile_card.h"
#include "realgram/profile/profile_picture.h"
#include "ui/effects/animation_value.h"
#include "ui/painter.h"
#include "ui/power_saving.h"
#include "ui/rp_widget.h"
#include "window/main_window.h"

namespace RealGram::Profile {
namespace {

constexpr auto kFrameTime = crl::time(40);
constexpr auto kLongestFrame = crl::time(200);

// Snow is already everywhere when a profile is opened.
constexpr auto kStartSeconds = 5.2;

constexpr auto kPreviewWidth = 200;
constexpr auto kPreviewHeight = 120;
constexpr auto kUserpicSample = 64;

[[nodiscard]] QRectF Covering(QSizeF picture, QSizeF place) {
	const auto scale = std::max(
		place.width() / picture.width(),
		place.height() / picture.height());
	const auto size = QSizeF(place.width() / scale, place.height() / scale);
	return QRectF(
		QPointF(
			(picture.width() - size.width()) / 2.,
			(picture.height() - size.height()) / 2.),
		size);
}

} // namespace

void Banner::set(Scene scene) {
	if (_scene == scene && _picture.isNull()) {
		return;
	}
	_scene = scene;
	_picture = QImage();
	refresh();
}

void Banner::set(const QImage &picture) {
	_scene = Scene::None;
	_picture = picture;
	refresh();
}

void Banner::refresh() {
	_still = QImage();
	_edge = std::nullopt;
}

bool Banner::empty() const {
	return (_scene == Scene::None) && _picture.isNull();
}

bool Banner::live() const {
	return (_scene != Scene::None);
}

QColor Banner::edge() {
	if (!_edge) {
		auto small = QImage(
			QSize(kPreviewWidth, kPreviewHeight),
			QImage::Format_RGB32);
		small.fill(Qt::black);
		auto p = QPainter(&small);
		const auto rect = QRectF(small.rect());
		if (_picture.isNull()) {
			PaintScene(p, rect, _scene);
			PaintSceneLive(p, rect, _scene, kStartSeconds);
		} else {
			p.setRenderHint(QPainter::SmoothPixmapTransform);
			p.drawImage(
				rect,
				_picture,
				Covering(_picture.size(), rect.size()));
		}
		p.end();
		_shade = ShadeFor(small);
		auto q = QPainter(&small);
		PaintShade(q, rect, _shade);
		q.end();
		_edge = EdgeColor(small);
	}
	return *_edge;
}

void Banner::prepare(QSize size) {
	const auto ratio = style::DevicePixelRatio();
	if (_size == size
		&& !_still.isNull()
		&& _still.devicePixelRatio() == ratio) {
		return;
	}
	_size = size;
	_still = QImage(size * ratio, QImage::Format_ARGB32_Premultiplied);
	_still.setDevicePixelRatio(ratio);
	_still.fill(Qt::black);
	auto p = QPainter(&_still);
	const auto rect = QRectF(QPointF(), QSizeF(size));
	if (_picture.isNull()) {
		PaintScene(p, rect, _scene);
		return;
	}
	// Scaled down at once a large picture gets rough.
	const auto part = Covering(_picture.size(), size).toAlignedRect();
	auto scaled = _picture.copy(part).scaled(
		size * ratio,
		Qt::IgnoreAspectRatio,
		Qt::SmoothTransformation);
	scaled.setDevicePixelRatio(ratio);
	p.drawImage(0, 0, scaled);
}

void Banner::paint(QPainter &p, QSize size, double seconds) {
	if (empty() || size.isEmpty()) {
		return;
	}
	[[maybe_unused]] const auto color = edge();
	prepare(size);
	p.drawImage(0, 0, _still);
	const auto rect = QRectF(QPointF(), QSizeF(size));
	if (live()) {
		PaintSceneLive(p, rect, _scene, seconds);
	}
	PaintShade(p, rect, _shade);
}

Cover::Cover(Descriptor &&descriptor)
: _parent(descriptor.parent)
, _peer(descriptor.peer)
, _paused(std::move(descriptor.paused))
, _frameArea(std::move(descriptor.frameArea))
, _hasGlow(descriptor.glow)
, _timer([=] { tick(); })
, _seconds(kStartSeconds) {
	refresh();
	refreshGlow();

	rpl::merge(
		CardChanges(_peer),
		OptionsChanges()
	) | rpl::on_next([=] {
		refresh();
		refreshGlow();
		_changes.fire({});
	}, _lifetime);

	rpl::merge(
		_peer->session().changes().peerUpdates(
			_peer,
			Data::PeerUpdate::Flag::Photo) | rpl::to_empty,
		_peer->session().downloaderTaskFinished()
	) | rpl::on_next([=] {
		const auto was = _glowColors;
		refreshGlow();
		if (was != _glowColors && !banner()) {
			_changes.fire({});
		}
	}, _lifetime);

	PowerSaving::Changes() | rpl::on_next([=] {
		refreshTimer();
	}, _lifetime);
}

bool Cover::allowed() const {
	return _peer->isSelf() || (ShowBanners() && !IsHidden(_peer));
}

void Cover::refresh() {
	_pictureLifetime.destroy();
	_card = allowed() ? CardOf(_peer) : Card();
	if (!_card.picture) {
		_banner.set(_card.scene);
	} else {
		const auto number = _card.picture;
		const auto show = [=] {
			const auto picture = LookupPicture(_peer, number);
			if (picture.isNull()) {
				_banner.set(_card.scene);
				return false;
			}
			_banner.set(picture);
			return true;
		};
		if (!show()) {
			PictureLoads(_peer, number) | rpl::on_next([=] {
				if (show()) {
					_changes.fire({});
				}
			}, _pictureLifetime);
		}
	}
	refreshTimer();
}

void Cover::refreshGlow() {
	if (!_hasGlow || !ShowGlow()) {
		_glowColors.clear();
		_glowCache = QImage();
		return;
	}
	auto colors = PictureColors(PeerData::GenerateUserpicImage(
		_peer,
		_userpicView,
		kUserpicSample,
		0));
	if (_glowColors != colors) {
		_glowColors = std::move(colors);
		_glowCache = QImage();
	}
}

void Cover::refreshTimer() {
	const auto live = (_banner.live() || hasFrame())
		&& !anim::Disabled()
		&& !PowerSaving::On(PowerSaving::kAnimations);
	if (!live) {
		_timer.cancel();
	} else if (!_timer.isActive()) {
		_last = crl::now();
		_timer.callEach(kFrameTime);
	}
}

void Cover::tick() {
	const auto now = crl::now();
	const auto passed = std::min(now - _last, kLongestFrame);
	_last = now;
	if (!_parent->isVisible() || _paused()) {
		return;
	}
	_seconds += passed / 1000.;
	if (_banner.live() && !_hasGlow) {
		_parent->update(_frameArea());
	} else if (_banner.live()) {
		_parent->update();
	} else {
		_parent->update(_frameArea());
	}
}

bool Cover::banner() const {
	return !_banner.empty();
}

bool Cover::glow() const {
	return !_glowColors.empty();
}

bool Cover::hasFrame() const {
	return (_card.frame != Frame::None);
}

QColor Cover::edge() {
	return banner()
		? _banner.edge()
		: glow()
		? anim::color(_glowColors[0], _glowColors[3], 0.55)
		: QColor();
}

rpl::producer<> Cover::changes() const {
	return _changes.events();
}

void Cover::paint(QPainter &p, QSize size) {
	if (banner()) {
		_banner.paint(p, size, _seconds);
		return;
	} else if (!glow() || size.isEmpty()) {
		return;
	}
	const auto ratio = style::DevicePixelRatio();
	if (_glowCache.size() != size * ratio) {
		_glowCache = QImage(
			size * ratio,
			QImage::Format_ARGB32_Premultiplied);
		_glowCache.setDevicePixelRatio(ratio);
		_glowCache.fill(Qt::black);
		auto q = QPainter(&_glowCache);
		PaintGlow(q, QRectF(QPointF(), QSizeF(size)), _glowColors);
	}
	p.drawImage(0, 0, _glowCache);
}

int Cover::FrameExtent(int userpic) {
	// With the line of the stories between the picture and the frame.
	return int(std::ceil(userpic * FrameReach()))
		+ style::ConvertScale(8);
}

void Cover::paintFrame(
		QPainter &p,
		const QRectF &userpic,
		double radius,
		bool stories) {
	if (!hasFrame()) {
		return;
	}
	const auto away = stories ? style::ConvertFloatScale(5.) : 0.;
	PaintFrame(
		p,
		userpic.marginsAdded({ away, away, away, away }),
		radius + away,
		_card.frame,
		_seconds);
}

void Cover::paintMark(QPainter &p, const QRectF &userpic) {
	if (_card.empty()) {
		return;
	}
	const auto radius = userpic.width() * 0.145;
	const auto away = userpic.width() / 2. * 0.76;
	const auto center = userpic.center() + QPointF(away, away);
	const auto ratio = style::DevicePixelRatio();
	const auto full = int(std::ceil(radius * 2. * ratio));
	if (_mark.width() != full) {
		_mark = Window::LogoNoMargin().scaled(
			QSize(full, full),
			Qt::KeepAspectRatio,
			Qt::SmoothTransformation);
	}
	auto hq = PainterHighQualityEnabler(p);
	p.setPen(Qt::NoPen);
	p.setBrush(edge().isValid() ? edge() : QColor(0x1B, 0x12, 0x40));
	const auto border = radius * 1.22;
	p.drawEllipse(center, border, border);
	p.drawImage(
		QRectF(
			center.x() - radius,
			center.y() - radius,
			2. * radius,
			2. * radius),
		_mark);
}

} // namespace RealGram::Profile
