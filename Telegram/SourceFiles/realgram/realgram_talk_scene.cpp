/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_talk_scene.h"

#include "realgram/recap/recap_pages.h"

#include <QtGui/QFontMetricsF>
#include <QtGui/QImage>
#include <QtGui/QLinearGradient>
#include <QtGui/QPainter>

#include <cmath>

namespace RealGram {
namespace {

[[nodiscard]] QColor White(double alpha) {
	auto result = QColor(255, 255, 255);
	result.setAlphaF(alpha);
	return result;
}

[[nodiscard]] QFont Font(double size, double scale, bool heavy = false) {
	auto result = Recap::PageFont(12, heavy);
	result.setPixelSize(std::max(int(std::round(size * scale)), 1));
	return result;
}

[[nodiscard]] const Recap::Look &Background() {
	static const auto result = Recap::Look{
		.top = QColor(0x26, 0x10, 0x5e),
		.bottom = QColor(0x07, 0x04, 0x1a),
		.glow = QColor(0x8a, 0x3f, 0xff),
		.secondGlow = QColor(0x2f, 0x6b, 0xff),
		.accent = QColor(0xd8, 0xc2, 0xff),
	};
	return result;
}

// The end of a text that is too long for so many lines: what was said last
// is what matters.
[[nodiscard]] QString Tail(
		const QString &text,
		const QFont &font,
		double width,
		double height) {
	const auto metrics = QFontMetricsF(font);
	const auto fits = [&](const QString &part) {
		return metrics.boundingRect(
			QRectF(0., 0., width, 100000.),
			Qt::AlignHCenter | Qt::TextWordWrap,
			part).height() <= height;
	};
	if (fits(text)) {
		return text;
	}
	auto words = text.split(' ', Qt::SkipEmptyParts);
	auto from = 0;
	auto till = int(words.size()) - 1;
	const auto part = [&](int index) {
		return QChar(0x2026) + words.mid(index).join(' ');
	};
	while (from < till) {
		const auto middle = (from + till) / 2;
		if (fits(part(middle))) {
			till = middle;
		} else {
			from = middle + 1;
		}
	}
	return part(from);
}

} // namespace

void TalkScene::setStatus(const QString &status) {
	_status = status;
}

void TalkScene::setHeard(const QString &heard) {
	_heard = heard;
}

void TalkScene::setAnswer(const QString &answer) {
	if (_answer == answer) {
		return;
	} else if (!answer.startsWith(_answer) || _answer.isEmpty()) {
		_scroll = 0.;
	}
	_answer = answer;
	_layout = nullptr;
}

void TalkScene::setSaid(int said) {
	_said = said;
}

void TalkScene::setHint(const QString &hint) {
	_hint = hint;
}

void TalkScene::setButton(const QString &button, bool over) {
	_button = button;
	_buttonOver = over;
}

QRectF TalkScene::buttonRect() const {
	return _buttonRect;
}

void TalkScene::layoutAnswer(double width, double scale) {
	if (_layout && _layoutWidth == width) {
		return;
	}
	auto text = _answer;
	text.replace('\n', QChar::LineSeparator);
	_layoutWidth = width;
	_layoutHeight = 0.;
	_layout = std::make_unique<QTextLayout>(text, Font(21., scale));
	auto option = QTextOption(Qt::AlignHCenter);
	option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
	_layout->setTextOption(option);
	_layout->setCacheEnabled(true);
	_layout->beginLayout();
	while (true) {
		auto line = _layout->createLine();
		if (!line.isValid()) {
			break;
		}
		line.setLineWidth(width);
		line.setPosition(QPointF(0., _layoutHeight));
		_layoutHeight += line.height() * 1.18;
	}
	_layout->endLayout();
}

void TalkScene::paintAnswer(
		QPainter &p,
		const QRectF &area,
		double passed) {
	if (_answer.isEmpty() || area.height() <= 0.) {
		return;
	}
	const auto most = std::max(_layoutHeight - area.height(), 0.);
	auto wanted = 0.;
	if (_said >= 0) {
		const auto line = _layout->lineForTextPosition(
			std::min(_said, int(_answer.size())));
		if (line.isValid()) {
			wanted = line.y() + line.height() / 2. - area.height() * 0.4;
		}
	}
	wanted = std::clamp(wanted, 0., most);
	_scroll += (wanted - _scroll) * (1. - std::exp(-passed * 5.));

	auto selections = QList<QTextLayout::FormatRange>();
	if (_said >= 0 && _said < _answer.size()) {
		// The word being said is lit as well.
		auto till = _said;
		while (till < _answer.size() && !_answer[till].isSpace()) {
			++till;
		}
		auto rest = QTextLayout::FormatRange();
		rest.start = till;
		rest.length = int(_answer.size()) - till;
		rest.format.setForeground(White(0.5));
		selections.push_back(rest);
	}

	// The text melts away at the edges it goes past.
	const auto fade = std::min(area.height() / 4., area.width() / 12.);
	const auto ratio = p.device()->devicePixelRatioF();
	auto image = QImage(
		(area.size() * ratio).toSize(),
		QImage::Format_ARGB32_Premultiplied);
	if (image.isNull()) {
		return;
	}
	image.setDevicePixelRatio(ratio);
	image.fill(Qt::transparent);
	{
		auto q = QPainter(&image);
		q.setRenderHint(QPainter::TextAntialiasing);
		q.setPen(White(1.));
		_layout->draw(&q, QPointF(0., -_scroll), selections);
		q.setCompositionMode(QPainter::CompositionMode_DestinationIn);
		auto mask = QLinearGradient(0., 0., 0., area.height());
		const auto top = std::clamp(1. - _scroll / fade, 0., 1.);
		const auto bottom = std::clamp(1. - (most - _scroll) / fade, 0., 1.);
		mask.setColorAt(0., White(top));
		mask.setColorAt(fade / area.height(), White(1.));
		mask.setColorAt(1. - fade / area.height(), White(1.));
		mask.setColorAt(1., White(bottom));
		q.fillRect(QRectF(QPointF(), area.size()), mask);
	}
	p.drawImage(area.topLeft(), image);
}

void TalkScene::paint(
		QPainter &p,
		const QSizeF &size,
		double scale,
		const Orb &orb,
		double passed) {
	p.setRenderHints(QPainter::Antialiasing
		| QPainter::TextAntialiasing
		| QPainter::SmoothPixmapTransform);

	// It rests: drawn anew for every frame it would take most of the time.
	const auto ratio = p.device()->devicePixelRatioF();
	const auto pixels = (size * ratio).toSize();
	if (_background.size() != pixels) {
		auto small = QImage(160, 120, QImage::Format_RGB32);
		{
			auto q = QPainter(&small);
			Recap::PaintBackground(q, small.size(), Background(), 3.);
		}
		_background = small.scaled(
			pixels,
			Qt::IgnoreAspectRatio,
			Qt::SmoothTransformation);
		_background.setDevicePixelRatio(ratio);
	}
	p.drawImage(QPointF(), _background);

	const auto width = std::min(size.width() - 48. * scale, 620. * scale);
	const auto left = (size.width() - width) / 2.;
	const auto middle = size.width() / 2.;

	const auto buttonFont = Font(15., scale);
	const auto buttonHeight = 44. * scale;
	const auto buttonWidth = std::max(
		QFontMetricsF(buttonFont).horizontalAdvance(_button) + 56. * scale,
		180. * scale);
	_buttonRect = QRectF(
		middle - buttonWidth / 2.,
		size.height() - 24. * scale - buttonHeight,
		buttonWidth,
		buttonHeight);
	p.setPen(Qt::NoPen);
	p.setBrush(White(_buttonOver ? 0.24 : 0.16));
	p.drawRoundedRect(_buttonRect, buttonHeight / 2., buttonHeight / 2.);
	p.setPen(White(1.));
	p.setFont(buttonFont);
	p.drawText(_buttonRect, Qt::AlignCenter, _button);

	const auto wrap = int(Qt::AlignHCenter | Qt::TextWordWrap);
	const auto hintFont = Font(13., scale);
	const auto hintWidth = std::min(width, 460. * scale);
	const auto hintHeight = QFontMetricsF(hintFont).boundingRect(
		QRectF(0., 0., hintWidth, 10000.),
		wrap,
		_hint).height();
	const auto hint = QRectF(
		middle - hintWidth / 2.,
		_buttonRect.y() - 16. * scale - hintHeight,
		hintWidth,
		hintHeight + 1.);
	p.setPen(White(0.5));
	p.setFont(hintFont);
	p.drawText(hint, wrap, _hint);

	const auto room = hint.y() - 16. * scale;
	const auto radius = std::clamp(room * 0.145, 40. * scale, 92. * scale);
	const auto center = QPointF(middle, radius * 2.05 + room * 0.02);
	PaintOrb(p, center, radius, orb);

	auto top = center.y() + radius * 1.62;
	const auto statusFont = Font(24., scale, true);
	const auto statusHeight = QFontMetricsF(statusFont).height();
	p.setPen(White(1.));
	p.setFont(statusFont);
	p.drawText(
		QRectF(left, top, width, statusHeight),
		Qt::AlignCenter,
		QFontMetricsF(statusFont).elidedText(
			_status,
			Qt::ElideRight,
			width));
	top += statusHeight + 12. * scale;

	if (!_heard.isEmpty()) {
		const auto font = Font(16., scale);
		const auto metrics = QFontMetricsF(font);
		const auto lines = _answer.isEmpty() ? 6 : 2;
		const auto most = std::min(
			metrics.lineSpacing() * (lines + 0.2),
			std::max(room - top, 0.));
		const auto text = Tail(_heard, font, width, most);
		const auto height = metrics.boundingRect(
			QRectF(0., 0., width, 10000.),
			wrap,
			text).height();
		p.setPen(White(0.62));
		p.setFont(font);
		p.drawText(QRectF(left, top, width, height + 1.), wrap, text);
		top += height + 16. * scale;
	}
	if (!_answer.isEmpty()) {
		layoutAnswer(width, scale);
		const auto height = std::min(room - top, _layoutHeight);
		paintAnswer(p, QRectF(left, top, width, height), passed);
	}
}

} // namespace RealGram
