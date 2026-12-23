/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/islands/islands_chat.h"

#include "mainwidget.h"
#include "realgram/islands/islands.h"
#include "ui/chat/chat_theme.h"
#include "ui/painter.h"
#include "ui/rp_widget.h"
#include "window/section_widget.h"
#include "window/window_session_controller.h"
#include "styles/style_basic.h"

#include <QtGui/QPainter>

namespace RealGram::Islands {

std::unique_ptr<ChatFrames> ChatFrames::Create(
		not_null<QWidget*> chat,
		not_null<Window::SessionController*> controller,
		Fn<Ui::ChatTheme*()> theme) {
	if (!Enabled()) {
		return nullptr;
	}
	return std::make_unique<ChatFrames>(chat, [=](QPainter &p, QRect clip) {
		const auto now = theme();
		if (!now) {
			return;
		}
		// The same as Window::SectionWidget::PaintBackground does for the chat
		// itself, or the pieces would not match what is around them.
		const auto content = controller->content();
		const auto shift = content->backgroundFromY();
		p.translate(0, shift);
		Window::SectionWidget::PaintBackground(
			p,
			now,
			QSize(chat->width(), content->height()),
			clip.translated(0, -shift));
	});
}

ChatFrames::ChatFrames(not_null<QWidget*> chat, Behind wallpaper)
: _chat(chat)
, _wallpaper(std::move(wallpaper)) {
	for (auto &frame : _frames) {
		frame = std::make_unique<Frame>(
			_chat,
			InnerRadius(),
			Frame::Kind::Alive,
			_wallpaper);
	}
	const auto createFade = [&](bool top) {
		auto result = base::make_unique_q<Ui::RpWidget>(_chat);
		const auto raw = result.get();
		raw->setAttribute(Qt::WA_TransparentForMouseEvents);
		raw->setFocusPolicy(Qt::NoFocus);
		raw->setGeometry(0, 0, 0, 0);
		raw->hide();
		raw->paintRequest() | rpl::on_next([=](QRect clip) {
			const auto ratio = style::DevicePixelRatio();
			const auto area = clip.intersected(raw->rect());
			if (area.isEmpty()) {
				return;
			}
			const auto strip = QRect(
				area.x(),
				0,
				area.width(),
				raw->height());
			auto image = QImage(
				strip.size() * ratio,
				QImage::Format_ARGB32_Premultiplied);
			image.setDevicePixelRatio(ratio);
			image.fill(Qt::transparent);
			{
				auto q = QPainter(&image);
				const auto shift = raw->pos() + strip.topLeft();
				q.translate(-shift);
				_wallpaper(q, QRect(shift, strip.size()));
			}
			{
				auto q = QPainter(&image);
				auto gradient = QLinearGradient(0, 0, 0, strip.height());
				gradient.setColorAt(top ? 0. : 1., Qt::black);
				gradient.setColorAt(top ? 1. : 0., Qt::transparent);
				q.setCompositionMode(QPainter::CompositionMode_DestinationIn);
				q.fillRect(QRect(QPoint(), strip.size()), gradient);
			}
			QPainter(raw).drawImage(strip.topLeft(), image);
		}, raw->lifetime());
		return result;
	};
	_fadeTop = createFade(true);
	_fadeBottom = createFade(false);
}

ChatFrames::~ChatFrames() = default;

void ChatFrames::place(Place place, QRect rect) {
	const auto &frame = _frames[int(place)];
	frame->setGeometry(rect);
	frame->setVisible(_visible);
}

void ChatFrames::placeMessages(QRect rect) {
	_messages = rect;
	updateFades();
}

void ChatFrames::updateFades() {
	const auto height = std::min(Inner() + Inner() / 4, _messages.height());
	const auto shown = _visible && (height > 0) && !_messages.isEmpty();
	if (shown) {
		_fadeTop->setGeometry(
			_messages.x(),
			_messages.y(),
			_messages.width(),
			height);
		_fadeBottom->setGeometry(
			_messages.x(),
			_messages.y() + _messages.height() - height,
			_messages.width(),
			height);
	}
	_fadeTop->setVisible(shown);
	_fadeBottom->setVisible(shown);
}

void ChatFrames::setVisible(bool visible) {
	_visible = visible;
	for (const auto &frame : _frames) {
		frame->setVisible(visible);
	}
	updateFades();
}

void ChatFrames::raise() {
	_fadeTop->raise();
	_fadeBottom->raise();
	for (const auto &frame : _frames) {
		frame->raise();
	}
}

} // namespace RealGram::Islands
