/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_notice.h"

#include "base/timer.h"
#include "core/application.h"
#include "core/core_settings.h"
#include "data/data_drafts.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "main/main_account.h"
#include "main/main_session.h"
#include "mainwindow.h"
#include "realgram/realgram_icons.h"
#include "realgram/realgram_text.h"
#include "ui/effects/animations.h"
#include "ui/painter.h"
#include "ui/platform/ui_platform_utility.h"
#include "ui/rp_widget.h"
#include "ui/text/text.h"
#include "ui/ui_utility.h"
#include "ui/userpic_view.h"
#include "window/notifications_manager.h"
#include "window/window_controller.h"
#include "window/window_session_controller.h"
#include "styles/style_basic.h"
#include "styles/style_menu_icons.h"
#include "styles/style_widgets.h"

#include <QtGui/QMouseEvent>

namespace RealGram {
namespace {

constexpr auto kShownFor = 9 * crl::time(1000);
constexpr auto kAppearing = crl::time(180);
constexpr auto kMaxShown = 4;
constexpr auto kTextLines = 4;

[[nodiscard]] int Scaled(int value) {
	return style::ConvertScale(value);
}

class Notice final : public Ui::RpWidget {
public:
	Notice(
		not_null<PeerData*> peer,
		const QString &title,
		const QString &text);

	void close();

protected:
	void paintEvent(QPaintEvent *e) override;
	void enterEventHook(QEnterEvent *e) override;
	void leaveEventHook(QEvent *e) override;
	void mouseMoveEvent(QMouseEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;

private:
	[[nodiscard]] QRect card() const;
	[[nodiscard]] QRect closeRect() const;

	const not_null<PeerData*> _peer;
	const QString _title;
	const bool _hidden = false;
	Ui::Text::String _text;
	Ui::PeerUserpicView _userpic;
	Ui::Animations::Simple _shown;
	base::Timer _timer;
	bool _closing = false;
	bool _overClose = false;

};

[[nodiscard]] std::vector<QPointer<Notice>> &Shown() {
	static auto result = std::vector<QPointer<Notice>>();
	return result;
}

// The newest is at the top, the others go down under it.
void Arrange() {
	auto &list = Shown();
	list.erase(ranges::remove_if(list, [](const QPointer<Notice> &notice) {
		return !notice;
	}), end(list));
	const auto area = Window::Notifications::NotificationDisplayRect(
		Core::App().activePrimaryWindow());
	auto top = area.y() + Scaled(4);
	for (const auto &notice : list | ranges::views::reverse) {
		notice->move(
			area.x() + area.width() - notice->width() - Scaled(4),
			top);
		top += notice->height() - Scaled(6);
	}
}

Notice::Notice(
	not_null<PeerData*> peer,
	const QString &title,
	const QString &text)
: _peer(peer)
, _title(title)
, _hidden(Core::App().passcodeLocked())
, _timer([=] { close(); }) {
	setWindowFlags(Qt::WindowFlags(Qt::FramelessWindowHint)
		| Qt::WindowStaysOnTopHint
		| Qt::BypassWindowManagerHint
		| Qt::NoDropShadowWindowHint
		| Qt::Tool);
	setAttribute(Qt::WA_TranslucentBackground);
	setAttribute(Qt::WA_ShowWithoutActivating);
	setMouseTracking(true);
	setCursor(style::cur_pointer);
	setAccessibleName(title);

	_text.setText(
		st::defaultTextStyle,
		_hidden
			? Text(
				u"RealGram заблокирован. Нажмите, чтобы открыть."_q,
				u"RealGram is locked. Click to open."_q)
			: text);
	const auto width = Scaled(364);
	const auto margin = Scaled(10);
	const auto textWidth = width
		- 2 * margin
		- Scaled(72)
		- Scaled(16);
	const auto lines = std::min(
		_text.countHeight(textWidth),
		kTextLines * st::normalFont->height);
	const auto inner = Scaled(12)
		+ st::semiboldFont->height
		+ Scaled(4)
		+ lines
		+ Scaled(14);
	resize(width, std::max(inner, Scaled(68)) + 2 * margin);

	peer->session().downloaderTaskFinished() | rpl::on_next([=] {
		update();
	}, lifetime());
	peer->session().account().sessionChanges() | rpl::on_next([=] {
		hide();
		deleteLater();
	}, lifetime());

	Ui::Platform::InitOnTopPanel(this);
	_shown.start([=] { update(); }, 0., 1., kAppearing);
	_timer.callOnce(kShownFor);
}

QRect Notice::card() const {
	const auto margin = Scaled(10);
	return rect().marginsRemoved({ margin, margin, margin, margin });
}

QRect Notice::closeRect() const {
	const auto size = Scaled(28);
	const auto inner = card();
	return QRect(
		inner.x() + inner.width() - size,
		inner.y(),
		size,
		size);
}

void Notice::close() {
	if (_closing) {
		return;
	}
	_closing = true;
	_shown.start([=] {
		update();
		if (!_shown.animating()) {
			hide();
			deleteLater();
			crl::on_main([] { Arrange(); });
		}
	}, 1., 0., kAppearing);
}

void Notice::paintEvent(QPaintEvent *e) {
	auto p = Painter(this);
	auto hq = PainterHighQualityEnabler(p);

	p.setCompositionMode(QPainter::CompositionMode_Source);
	p.fillRect(e->rect(), Qt::transparent);
	p.setCompositionMode(QPainter::CompositionMode_SourceOver);
	p.setOpacity(_shown.value(_closing ? 0. : 1.));

	const auto inner = card();
	const auto radius = float64(Scaled(12));
	const auto spread = Scaled(8);
	p.setPen(Qt::NoPen);
	for (auto i = spread; i > 0; --i) {
		auto shadow = QColor(0, 0, 0);
		shadow.setAlphaF(0.05 * (1. - (i - 1.) / spread));
		p.setBrush(shadow);
		p.drawRoundedRect(
			QRectF(inner).adjusted(-i, -i + 2., i, i + 1.),
			radius + i,
			radius + i);
	}
	p.setBrush(st::windowBg);
	p.drawRoundedRect(inner, radius, radius);

	const auto size = Scaled(44);
	const auto left = inner.x() + Scaled(12);
	const auto top = inner.y() + Scaled(12);
	const auto badge = Scaled(22);
	if (_hidden) {
		PaintColoredIcon(
			p,
			QRect(left, top, size, size),
			Colors::Ai(),
			st::menuIconBot);
	} else {
		_peer->paintUserpicLeft(p, _userpic, left, top, width(), size);
		const auto place = QRect(
			left + size - badge + Scaled(5),
			top + size - badge + Scaled(5),
			badge,
			badge);
		p.setPen(Qt::NoPen);
		p.setBrush(st::windowBg);
		p.drawEllipse(place.marginsAdded({ 2, 2, 2, 2 }));
		PaintColoredIcon(p, place, Colors::Ai(), st::menuIconBot);
	}

	const auto textLeft = left + size + Scaled(16);
	const auto textWidth = inner.x() + inner.width() - textLeft - Scaled(16);
	p.setPen(st::windowFg);
	p.setFont(st::semiboldFont);
	p.drawTextLeft(
		textLeft,
		inner.y() + Scaled(12),
		width(),
		st::semiboldFont->elided(
			_hidden ? u"RealGram"_q : _title,
			textWidth - Scaled(14)));
	p.setPen(st::windowSubTextFg);
	_text.draw(p, {
		.position = {
			textLeft,
			inner.y() + Scaled(12) + st::semiboldFont->height + Scaled(4),
		},
		.outerWidth = width(),
		.availableWidth = textWidth,
		.elisionLines = kTextLines,
	});

	const auto cross = QRectF(closeRect()).center();
	const auto arm = Scaled(4);
	auto pen = QPen(_overClose ? st::windowFg->c : st::windowSubTextFg->c);
	pen.setWidthF(style::ConvertScaleExact(1.5));
	pen.setCapStyle(Qt::RoundCap);
	p.setPen(pen);
	p.drawLine(cross + QPointF(-arm, -arm), cross + QPointF(arm, arm));
	p.drawLine(cross + QPointF(arm, -arm), cross + QPointF(-arm, arm));
}

void Notice::enterEventHook(QEnterEvent *e) {
	_timer.cancel();
}

void Notice::leaveEventHook(QEvent *e) {
	_overClose = false;
	_timer.callOnce(kShownFor / 2);
	update();
}

void Notice::mouseMoveEvent(QMouseEvent *e) {
	const auto over = closeRect().contains(e->pos());
	if (_overClose != over) {
		_overClose = over;
		update();
	}
}

void Notice::mousePressEvent(QMouseEvent *e) {
	if (_closing) {
		return;
	}
	const auto peer = _peer;
	const auto open = (e->button() == Qt::LeftButton)
		&& !closeRect().contains(e->pos());
	close();
	if (open) {
		OpenChat(peer);
	}
}

} // namespace

void ShowNotice(
		not_null<PeerData*> peer,
		const QString &title,
		const QString &text) {
	auto &list = Shown();
	const auto notice = new Notice(peer, title, text);
	list.push_back(notice);
	Arrange();
	notice->show();
	while (int(list.size()) > kMaxShown) {
		if (const auto oldest = list.front().data()) {
			oldest->close();
		}
		list.erase(begin(list));
	}
	if (Core::App().settings().soundNotify()) {
		Core::App().notifications().playSound(&peer->session(), 0);
	}
}

void OpenChat(
		not_null<PeerData*> peer,
		const QString &draft,
		MsgId messageId) {
	const auto window = peer->session().tryResolveWindow(peer);
	if (!window) {
		return;
	}
	window->widget()->showFromTray();
	if (Core::App().passcodeLocked()) {
		window->widget()->setInnerFocus();
		return;
	}
	window->hideLayer();
	if (!draft.isEmpty()) {
		Data::SetChatLinkDraft(peer, TextWithEntities{ draft });
	}
	window->showPeerHistory(
		peer,
		Window::SectionShow::Way::ClearStack,
		messageId ? messageId : ShowAtUnreadMsgId);
}

} // namespace RealGram
