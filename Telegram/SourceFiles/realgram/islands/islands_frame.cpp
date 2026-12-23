/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/islands/islands_frame.h"

#include "realgram/islands/islands.h"
#include "ui/painter.h"
#include "ui/rp_widget.h"
#include "ui/style/style_core.h"
#include "styles/style_basic.h"

#include <QtGui/QPainter>

namespace RealGram::Islands {
namespace {

// The bend of a corner takes more than the radius, see Rounded().
constexpr auto kCornerPart = 1.53;

} // namespace

Frame::Frame(
	not_null<QWidget*> parent,
	int radius,
	Kind kind,
	Behind behind)
: _parent(parent)
, _radius(radius)
, _kind(kind)
, _behind(std::move(behind)) {
	const auto create = [&](Fn<void(QPainter&, QRect)> paint) {
		auto result = base::make_unique_q<Ui::RpWidget>(_parent);
		const auto raw = result.get();
		raw->setAttribute(Qt::WA_TransparentForMouseEvents);
		raw->setFocusPolicy(Qt::NoFocus);
		raw->setGeometry(0, 0, 0, 0);
		raw->hide();
		raw->paintRequest(
		) | rpl::on_next([=](QRect clip) {
			auto p = QPainter(raw);
			paint(p, clip);
		}, raw->lifetime());
		return result;
	};
	for (auto i = 0; i != 4; ++i) {
		_corners[i] = create([=](QPainter &p, QRect clip) {
			const auto geometry = _corners[i]->geometry();
			if (_kind == Kind::Alive) {
				p.drawImage(0, 0, cornerImage(geometry));
				return;
			}
			if (_cachePalette != style::PaletteVersion()) {
				_cachePalette = style::PaletteVersion();
				_cache = {};
			}
			const auto ratio = style::DevicePixelRatio();
			if (_cache[i].size() != geometry.size() * ratio) {
				_cache[i] = cornerImage(geometry);
			}
			p.drawImage(0, 0, _cache[i]);
		});
		_sides[i] = create([=](QPainter &p, QRect clip) {
			p.fillRect(clip, BorderColor());
		});
	}
}

Frame::~Frame() = default;

void Frame::setGeometry(QRect island) {
	if (_island == island) {
		return;
	}
	_island = island;
	_cache = {};
	refresh();
}

QRect Frame::geometry() const {
	return _island;
}

void Frame::setVisible(bool visible) {
	_visible = visible;
	updatePieces();
}

void Frame::raise() {
	for (const auto &side : _sides) {
		side->raise();
	}
	for (const auto &corner : _corners) {
		corner->raise();
	}
}

void Frame::refresh() {
	if (_island.isEmpty()) {
		// Whoever shows all the children of the parent shows these as well.
		for (const auto &corner : _corners) {
			corner->setGeometry(0, 0, 0, 0);
		}
		for (const auto &side : _sides) {
			side->setGeometry(0, 0, 0, 0);
		}
		updatePieces();
		return;
	}
	const auto half = std::min(_island.width(), _island.height()) / 2;
	const auto size = std::min(int(std::ceil(_radius * kCornerPart)), half);
	const auto line = st::lineWidth;
	const auto left = _island.x();
	const auto top = _island.y();
	const auto right = left + _island.width();
	const auto bottom = top + _island.height();
	_corners[0]->setGeometry(left, top, size, size);
	_corners[1]->setGeometry(right - size, top, size, size);
	_corners[2]->setGeometry(right - size, bottom - size, size, size);
	_corners[3]->setGeometry(left, bottom - size, size, size);
	const auto across = _island.width() - 2 * size;
	const auto along = _island.height() - 2 * size;
	_sides[0]->setGeometry(left + size, top, across, line);
	_sides[1]->setGeometry(right - line, top + size, line, along);
	_sides[2]->setGeometry(left + size, bottom - line, across, line);
	_sides[3]->setGeometry(left, top + size, line, along);
	for (const auto &corner : _corners) {
		corner->update();
	}
	updatePieces();
}

void Frame::updatePieces() {
	// What is around may hide all its children at once, so it is not enough to
	// remember what was set the last time.
	const auto visible = _visible && !_island.isEmpty();
	for (const auto &corner : _corners) {
		corner->setVisible(visible);
	}
	for (const auto &side : _sides) {
		side->setVisible(visible && !side->size().isEmpty());
	}
}

QImage Frame::cornerImage(QRect corner) const {
	const auto ratio = style::DevicePixelRatio();
	auto result = QImage(
		corner.size() * ratio,
		QImage::Format_ARGB32_Premultiplied);
	result.setDevicePixelRatio(ratio);
	result.fill(Qt::transparent);

	auto p = QPainter(&result);
	p.translate(-corner.topLeft());
	p.setClipRect(corner);
	p.save();
	_behind(p, corner);
	p.restore();

	auto hq = PainterHighQualityEnabler(p);
	const auto island = QRectF(_island);
	p.setCompositionMode(QPainter::CompositionMode_DestinationOut);
	p.setPen(Qt::NoPen);
	p.setBrush(Qt::black);
	p.drawPath(Rounded(island, _radius));

	const auto line = double(st::lineWidth);
	const auto inset = line / 2.;
	p.setCompositionMode(QPainter::CompositionMode_SourceOver);
	p.setPen(QPen(BorderColor(), line));
	p.setBrush(Qt::NoBrush);
	p.drawPath(Rounded(
		island.adjusted(inset, inset, -inset, -inset),
		_radius - inset));
	p.end();
	return result;
}

void RoundHighlight(
		not_null<Ui::RpWidget*> button,
		const style::color &around,
		QMargins margins,
		int radius) {
	if (!Enabled()) {
		return;
	}
	const auto over = Ui::CreateChild<Ui::RpWidget>(button.get());
	over->setAttribute(Qt::WA_TransparentForMouseEvents);
	over->setFocusPolicy(Qt::NoFocus);
	over->show();
	button->sizeValue() | rpl::on_next([=](QSize size) {
		over->setGeometry(QRect(QPoint(), size));
	}, over->lifetime());
	over->paintRequest() | rpl::on_next([=] {
		auto p = QPainter(over);
		auto hq = PainterHighQualityEnabler(p);
		auto path = QPainterPath();
		path.setFillRule(Qt::OddEvenFill);
		path.addRect(QRectF(over->rect()));
		path.addPath(Rounded(
			QRectF(over->rect().marginsRemoved(margins)),
			radius));
		p.setPen(Qt::NoPen);
		p.setBrush(around);
		p.drawPath(path);
	}, over->lifetime());
}

} // namespace RealGram::Islands
