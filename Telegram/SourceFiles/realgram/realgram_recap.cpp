/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_recap.h"

#include "api/api_common.h"
#include "apiwrap.h"
#include "core/file_utilities.h"
#include "data/data_chat_participant_status.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "history/history.h"
#include "main/main_session.h"
#include "realgram/islands/islands_layer.h"
#include "realgram/realgram_glyphs.h"
#include "realgram/realgram_text.h"
#include "realgram/realgram_ui.h"
#include "realgram/recap/recap_counter.h"
#include "realgram/recap/recap_pages.h"
#include "storage/localimageloader.h"
#include "storage/storage_media_prepare.h"
#include "ui/chat/attach/attach_prepare.h"
#include "ui/effects/animations.h"
#include "ui/emoji_config.h"
#include "ui/layers/layer_widget.h"
#include "ui/painter.h"
#include "ui/userpic_view.h"
#include "ui/widgets/popup_menu.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_chat_helpers.h"
#include "styles/style_menu_icons.h"

#include <QtCore/QBuffer>
#include <QtCore/QDir>
#include <QtGui/QClipboard>
#include <QtGui/QGuiApplication>

namespace RealGram {
namespace {

using namespace Recap;
using Controller = not_null<Window::SessionController*>;

constexpr auto kPageTime = 8.;
constexpr auto kTurning = 0.45;
constexpr auto kHoldAfter = crl::time(250);
constexpr auto kMaxStep = crl::time(100);
constexpr auto kSettled = 1000.;
constexpr auto kUserpicSize = 280;
constexpr auto kEmojiSize = 144;

[[nodiscard]] double Scaled(double value) {
	return style::ConvertFloatScale(value);
}

[[nodiscard]] QColor White(double alpha) {
	auto result = QColor(255, 255, 255);
	result.setAlphaF(alpha);
	return result;
}

[[nodiscard]] QByteArray PictureBytes(const QImage &image) {
	auto result = QByteArray();
	auto buffer = QBuffer(&result);
	image.save(&buffer, "JPG", 93);
	return result;
}

void SendPicture(not_null<PeerData*> peer, QImage image) {
	auto content = PictureBytes(image);
	auto list = ::Storage::PrepareMediaFromImage(
		std::move(image),
		std::move(content),
		st::sendMediaPreviewSize);
	if (list.files.empty()) {
		return;
	}
	auto action = Api::SendAction(peer->owner().history(peer));
	action.clearDraft = false;
	peer->session().api().sendFiles(
		std::move(list),
		SendMediaType::Photo,
		nullptr,
		action);
}

class RecapLayer final : public Ui::LayerWidget {
public:
	explicit RecapLayer(Controller controller);

	void parentResized() override;

protected:
	void paintEvent(QPaintEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;
	void mouseMoveEvent(QMouseEvent *e) override;
	void mouseReleaseEvent(QMouseEvent *e) override;
	void leaveEventHook(QEvent *e) override;
	void keyPressEvent(QKeyEvent *e) override;

private:
	enum class Zone {
		None,
		Close,
		More,
		Share,
		Previous,
		Next,
		Back,
		Forward,
	};

	void applyState();
	void loadPictures();
	void refreshUserpics();
	void rebuild();
	void turn(int index);
	void tick();
	[[nodiscard]] bool showsPages() const;
	[[nodiscard]] double pageTime() const;

	void paintCard(QPainter &p);
	void paintPage(QPainter &p);
	void paintSegments(QPainter &p);
	void paintButtons(QPainter &p);
	void paintProgress(QPainter &p);
	void paintGlyphButton(
		QPainter &p,
		const QRectF &rect,
		const QString &glyph,
		Zone zone);

	[[nodiscard]] Zone zoneAt(QPoint position) const;
	void setOver(Zone zone);
	void activate(Zone zone);
	void showMore();
	void showShare();
	[[nodiscard]] QImage picture(int index) const;
	void send();
	void save();
	void saveAll();
	void popup(const QRectF &over);

	const Controller _controller;
	const not_null<Counter*> _counter;

	std::vector<Page> _pages;
	Pictures _pictures;
	std::vector<std::pair<not_null<UserData*>, Ui::PeerUserpicView>> _people;
	bool _peopleLoaded = false;
	bool _picturesRequested = false;
	bool _hideNames = false;

	int _index = 0;
	double _elapsed = 0.;
	double _drift = 0.;
	Look _previousLook;
	crl::time _last = 0;
	crl::time _pressed = 0;
	Zone _pressedZone = Zone::None;
	Zone _over = Zone::None;
	bool _paused = false;
	Ui::Animations::Basic _animation;
	QImage _settled;
	int _settledIndex = -1;

	QRectF _card;
	QRectF _pageRect;
	QRectF _closeRect;
	QRectF _moreRect;
	QRectF _shareRect;
	QRectF _previousRect;
	QRectF _nextRect;
	base::unique_qptr<Ui::PopupMenu> _menu;

};

RecapLayer::RecapLayer(Controller controller)
: _controller(controller)
, _counter(Counter::Of(&controller->session()))
, _previousLook(CoverLook())
, _animation([=](crl::time) { tick(); return true; }) {
	Islands::MarkSeeThrough(this);
	setMouseTracking(true);
	setFocusPolicy(Qt::StrongFocus);
	setAccessibleName(RecapTitle());

	_counter->start();
	_counter->stateValue(
	) | rpl::on_next([=] {
		applyState();
	}, lifetime());
	_controller->session().downloaderTaskFinished(
	) | rpl::on_next([=] {
		refreshUserpics();
	}, lifetime());
	_last = crl::now();
	_animation.start();
}

void RecapLayer::parentResized() {
	const auto size = parentWidget()->size();
	setGeometry(QRect(QPoint(), size));

	const auto margin = Scaled(24.);
	const auto ratio = Page::kWidth / double(Page::kHeight);
	auto height = std::min(size.height() - 2 * margin, Scaled(900.));
	auto width = height * ratio;
	if (width > size.width() - 2 * margin) {
		width = size.width() - 2 * margin;
	}
	_card = QRectF(
		(size.width() - width) / 2.,
		(size.height() - height) / 2.,
		width,
		height);

	const auto padding = Scaled(14.);
	const auto button = Scaled(32.);
	const auto top = _card.y() + padding + Scaled(12.);
	_closeRect = QRectF(
		_card.right() - padding - button,
		top,
		button,
		button);
	_moreRect = _closeRect.translated(-button - Scaled(8.), 0.);
	const auto shareHeight = Scaled(44.);
	const auto shareWidth = std::min(width - 2 * padding, Scaled(300.));
	_shareRect = QRectF(
		_card.center().x() - shareWidth / 2.,
		_card.bottom() - padding - shareHeight,
		shareWidth,
		shareHeight);
	const auto area = QRectF(
		_card.x(),
		_closeRect.bottom() + Scaled(4.),
		width,
		_shareRect.y() - Scaled(8.) - _closeRect.bottom() - Scaled(4.));
	const auto scale = std::max(std::min(
		area.width() / Page::kWidth,
		area.height() / Page::kHeight), 0.1);
	_pageRect = QRectF(
		area.center().x() - scale * Page::kWidth / 2.,
		area.center().y() - scale * Page::kHeight / 2.,
		scale * Page::kWidth,
		scale * Page::kHeight);

	// Beside the card when there is room.
	const auto arrow = Scaled(44.);
	const auto skip = Scaled(20.);
	const auto fits = (_card.x() >= arrow + 2 * skip);
	const auto y = _card.center().y() - arrow / 2.;
	_previousRect = fits
		? QRectF(_card.x() - skip - arrow, y, arrow, arrow)
		: QRectF();
	_nextRect = fits
		? QRectF(_card.right() + skip, y, arrow, arrow)
		: QRectF();
	_settledIndex = -1;
	update();
}

bool RecapLayer::showsPages() const {
	return !_pages.empty();
}

double RecapLayer::pageTime() const {
	return anim::Disabled() ? kSettled : _elapsed;
}

void RecapLayer::applyState() {
	const auto state = _counter->state();
	if (state.phase == Counter::Phase::Done && _counter->year().total()) {
		if (_pages.empty()) {
			loadPictures();
			rebuild();
			turn(0);
		}
	} else if (!_pages.empty()) {
		_pages.clear();
		_people.clear();
		_pictures = {};
		_peopleLoaded = _picturesRequested = false;
	}
	update();
}

// The pages come at once, the pictures of people and the emoji a moment
// later.
void RecapLayer::loadPictures() {
	if (std::exchange(_picturesRequested, true)) {
		return;
	}
	const auto &year = _counter->year();
	auto peers = std::vector<uint64>();
	const auto add = [&](uint64 peer) {
		if (peer && !ranges::contains(peers, peer)) {
			peers.push_back(peer);
		}
	};
	for (const auto &chat : year.chats | ranges::views::take(5)) {
		add(chat.peer);
	}
	add(year.longest.peer);
	add(year.streak.peer);
	for (const auto peer : peers) {
		const auto user = _controller->session().data().userLoaded(
			peerToUser(PeerId(PeerIdHelper(peer))));
		if (user) {
			_people.emplace_back(user, user->createUserpicView());
			user->loadUserpic();
		}
	}
	refreshUserpics();

	auto emoji = std::vector<std::pair<QString, EmojiPtr>>();
	for (const auto &item : year.emoji) {
		if (const auto found = Ui::Emoji::Find(item.text)) {
			emoji.emplace_back(item.text, found);
		}
	}
	if (emoji.empty()) {
		return;
	}
	// WHY: the app's own small pictures would be blurred in a shared one.
	// The large ones take a lot of memory, so they go right away.
	crl::async([=, weak = base::make_weak(this)] {
		auto result = std::map<QString, QImage>();
		auto images = Ui::Emoji::UniversalImages(
			Ui::Emoji::CurrentSetId());
		if (images.ensureLoaded()) {
			for (const auto &[text, one] : emoji) {
				auto image = QImage(
					kEmojiSize,
					kEmojiSize,
					QImage::Format_ARGB32_Premultiplied);
				image.fill(Qt::transparent);
				{
					auto p = QPainter(&image);
					images.draw(p, one, kEmojiSize, 0, 0);
				}
				result.emplace(text, std::move(image));
			}
		}
		crl::on_main(weak, [=] {
			_pictures.emoji = result;
			rebuild();
		});
	});
}

void RecapLayer::refreshUserpics() {
	if (_peopleLoaded || _people.empty()) {
		return;
	}
	auto loaded = true;
	for (auto &[user, view] : _people) {
		if (user->hasUserpic() && user->useEmptyUserpic(view)) {
			loaded = false;
		}
		_pictures.people[user->id.value] = PeerData::GenerateUserpicImage(
			user,
			view,
			kUserpicSize,
			0);
	}
	_peopleLoaded = loaded;
	if (!_pages.empty()) {
		rebuild();
	}
}

void RecapLayer::rebuild() {
	if (_counter->state().phase != Counter::Phase::Done) {
		return;
	}
	_pages = MakePages(_counter->year(), _pictures, _hideNames);
	_index = std::min(_index, int(_pages.size()) - 1);
	_settledIndex = -1;
	update();
}

void RecapLayer::turn(int index) {
	if (index < 0 || index >= int(_pages.size())) {
		return;
	}
	_previousLook = _pages[_index].look();
	_index = index;
	_elapsed = 0.;
	_settledIndex = -1;
	update();
}

void RecapLayer::tick() {
	const auto now = crl::now();
	const auto step = std::min(now - _last, kMaxStep) / 1000.;
	_last = now;
	if (isHidden()) {
		return;
	}
	_drift += step;
	const auto waits = _paused
		|| (_pressed && now - _pressed >= kHoldAfter)
		|| _menu
		|| !window()->isActiveWindow();
	// What is coming in comes in whatever is held.
	if (showsPages()
		&& (!waits || _elapsed < _pages[_index].settled())
		&& _elapsed < kPageTime) {
		_elapsed += step;
		if (_elapsed >= kPageTime && _index + 1 < int(_pages.size())) {
			turn(_index + 1);
		}
	}
	update(_card.toAlignedRect());
}

void RecapLayer::paintEvent(QPaintEvent *e) {
	auto p = Painter(this);
	auto hq = PainterHighQualityEnabler(p);
	p.setRenderHint(QPainter::SmoothPixmapTransform);
	paintCard(p);
	if (showsPages()) {
		paintPage(p);
		paintSegments(p);
	} else {
		paintProgress(p);
	}
	paintButtons(p);
}

void RecapLayer::paintCard(QPainter &p) {
	// Nothing on it is sharp, so a small picture is painted and stretched.
	const auto size = QSize(98, std::max(
		int(98 * _card.height() / std::max(_card.width(), 1.)),
		1));
	auto image = QImage(size, QImage::Format_RGB32);
	{
		auto q = QPainter(&image);
		const auto turned = std::min(_elapsed / kTurning, 1.);
		const auto &look = showsPages()
			? _pages[_index].look()
			: CoverLook();
		if (showsPages() && turned < 1.) {
			PaintBackground(q, size, _previousLook, _drift);
			q.setOpacity(turned);
		}
		PaintBackground(q, size, look, _drift);
	}
	auto brush = QBrush(image);
	brush.setTransform(QTransform(
		_card.width() / size.width(),
		0.,
		0.,
		_card.height() / size.height(),
		_card.x(),
		_card.y()));
	const auto radius = Scaled(18.);
	p.setPen(Qt::NoPen);
	p.setBrush(brush);
	p.drawRoundedRect(_card, radius, radius);

	if (showsPages() && _pages[_index].festive() && !anim::Disabled()) {
		p.save();
		p.setClipRect(_card);
		p.translate(_card.topLeft());
		PaintConfetti(p, _card.size(), _elapsed);
		p.restore();
	}
}

void RecapLayer::paintPage(QPainter &p) {
	const auto &page = _pages[_index];
	const auto time = pageTime();
	const auto scale = _pageRect.width() / Page::kWidth;
	if (time < page.settled()) {
		p.save();
		p.translate(_pageRect.topLeft());
		p.scale(scale, scale);
		page.paint(p, time);
		p.restore();
		return;
	} else if (_settledIndex != _index) {
		const auto ratio = devicePixelRatioF();
		_settled = QImage(
			(_pageRect.size() * ratio).toSize(),
			QImage::Format_ARGB32_Premultiplied);
		_settled.fill(Qt::transparent);
		auto q = QPainter(&_settled);
		q.setRenderHints(QPainter::Antialiasing
			| QPainter::TextAntialiasing
			| QPainter::SmoothPixmapTransform);
		q.scale(scale * ratio, scale * ratio);
		page.paint(q, kSettled);
		q.end();
		_settled.setDevicePixelRatio(ratio);
		_settledIndex = _index;
	}
	p.drawImage(_pageRect.topLeft(), _settled);
}

void RecapLayer::paintSegments(QPainter &p) {
	const auto count = int(_pages.size());
	const auto padding = Scaled(14.);
	const auto skip = Scaled(4.);
	const auto height = Scaled(3.);
	const auto width = (_card.width() - 2 * padding - (count - 1) * skip)
		/ count;
	p.setPen(Qt::NoPen);
	for (auto i = 0; i != count; ++i) {
		const auto rect = QRectF(
			_card.x() + padding + i * (width + skip),
			_card.y() + padding - Scaled(3.),
			width,
			height);
		p.setBrush(White(0.28));
		p.drawRoundedRect(rect, height / 2., height / 2.);
		const auto share = (i < _index)
			? 1.
			: (i > _index)
			? 0.
			: std::min(_elapsed / kPageTime, 1.);
		if (share > 0.) {
			p.setBrush(White(1.));
			p.drawRoundedRect(
				QRectF(
					rect.topLeft(),
					QSizeF(std::max(width * share, height), height)),
				height / 2.,
				height / 2.);
		}
	}
}

void RecapLayer::paintGlyphButton(
		QPainter &p,
		const QRectF &rect,
		const QString &glyph,
		Zone zone) {
	if (rect.isEmpty()) {
		return;
	}
	p.setPen(Qt::NoPen);
	p.setBrush(White((_over == zone) ? 0.28 : 0.16));
	p.drawEllipse(rect);
	const auto size = rect.width() * 0.56;
	PaintGlyph(p, glyph, QRectF(
		rect.center() - QPointF(size / 2., size / 2.),
		QSizeF(size, size)), White(1.));
}

void RecapLayer::paintButtons(QPainter &p) {
	paintGlyphButton(p, _closeRect, u"close"_q, Zone::Close);
	auto font = PageFont(int(Scaled(15.)), false);
	const auto left = _card.x() + Scaled(18.);
	p.setFont(font);
	p.setPen(White(1.));
	p.drawText(
		QRectF(
			left,
			_closeRect.y(),
			_moreRect.x() - left,
			_closeRect.height()),
		Qt::AlignLeft | Qt::AlignVCenter,
		RecapTitle());
	if (!showsPages()) {
		return;
	}
	paintGlyphButton(p, _moreRect, u"more"_q, Zone::More);
	if (_index > 0) {
		paintGlyphButton(p, _previousRect, u"left"_q, Zone::Previous);
	}
	if (_index + 1 < int(_pages.size())) {
		paintGlyphButton(p, _nextRect, u"right"_q, Zone::Next);
	}

	const auto radius = _shareRect.height() / 2.;
	p.setPen(Qt::NoPen);
	p.setBrush(White((_over == Zone::Share) ? 0.88 : 1.));
	p.drawRoundedRect(_shareRect, radius, radius);
	const auto text = Text(u"Поделиться"_q, u"Share"_q);
	const auto icon = Scaled(20.);
	const auto skip = Scaled(8.);
	font = PageFont(int(Scaled(16.)), false);
	const auto width = QFontMetricsF(font).horizontalAdvance(text);
	const auto x = _shareRect.center().x() - (icon + skip + width) / 2.;
	const auto dark = QColor(0x14, 0x10, 0x1e);
	PaintGlyph(
		p,
		u"share"_q,
		QRectF(x, _shareRect.center().y() - icon / 2., icon, icon),
		dark);
	p.setFont(font);
	p.setPen(dark);
	p.drawText(
		QRectF(
			x + icon + skip,
			_shareRect.y(),
			width + skip,
			_shareRect.height()),
		Qt::AlignLeft | Qt::AlignVCenter,
		text);
}

void RecapLayer::paintProgress(QPainter &p) {
	const auto state = _counter->state();
	const auto done = (state.phase == Counter::Phase::Done);
	const auto looking = (state.phase != Counter::Phase::Reading);
	const auto share = state.total
		? std::clamp(state.ready / double(state.total), 0., 1.)
		: 0.;
	// Most of the work is ahead: a tenth of the ring is enough for finding
	// the people.
	const auto progress = looking ? (share * 0.1) : (0.1 + 0.9 * share);
	const auto title = done
		? Text(u"Сообщений не нашлось"_q, u"No Messages Found"_q)
		: looking
		? Text(
			u"Смотрю, с кем вы общались"_q,
			u"Finding Who You Talked To"_q)
		: Text(u"Считаю весь ваш год"_q, u"Counting Your Whole Year"_q);
	const auto about = done
		? Text(
			u"В личных чатах нет сообщений за этот год."_q,
			u"There are no messages in private chats this year."_q)
		: looking
		? Text(
			u"Дальше прочитаю каждое сообщение года."_q,
			u"Next every message of the year is read."_q)
		: Text(
			u"Прочитано сообщений: %1 из %2.\n\nЕсли переписок много, это "
				"займёт несколько минут. Окно можно закрыть: счёт "
				"продолжится, пока открыт RealGram."_q,
			u"Messages read: %1 of %2.\n\nWith many chats it takes a few "
				"minutes. You can close this window: the count goes on "
				"while RealGram is open."_q
		).arg(state.ready).arg(state.total);

	const auto center = QPointF(
		_card.center().x(),
		_card.y() + _card.height() * 0.36);
	const auto radius = std::min(Scaled(88.), _card.width() * 0.3);
	if (!done) {
		const auto ring = QRectF(
			center - QPointF(radius, radius),
			QSizeF(2 * radius, 2 * radius));
		const auto line = Scaled(14.);
		p.setBrush(Qt::NoBrush);
		p.setPen(QPen(White(0.15), line));
		p.drawEllipse(ring);
		if (progress > 0.) {
			p.setPen(QPen(
				CoverLook().accent,
				line,
				Qt::SolidLine,
				Qt::RoundCap));
			p.drawArc(ring, 90 * 16, -int(360 * 16 * progress));
		}
		p.setFont(PageFont(int(Scaled(40.)), true));
		p.setPen(White(1.));
		p.drawText(
			ring,
			Qt::AlignCenter,
			QString::number(int(progress * 100.)) + '%');
	}
	const auto padding = Scaled(30.);
	const auto width = _card.width() - 2 * padding;
	auto y = center.y() + radius + Scaled(36.);
	const auto paint = [&](const QString &text, int size, bool heavy) {
		const auto rect = QRectF(_card.x() + padding, y, width, 1000.);
		const auto flags = int(Qt::AlignHCenter) | Qt::TextWordWrap;
		auto used = QRectF();
		p.setFont(PageFont(int(Scaled(size)), heavy));
		p.setPen(White(heavy ? 1. : 0.75));
		p.drawText(rect, flags, text, &used);
		y = used.bottom() + Scaled(12.);
	};
	paint(title, 24, true);
	paint(about, 15, false);
}

RecapLayer::Zone RecapLayer::zoneAt(QPoint position) const {
	const auto point = QPointF(position);
	if (_closeRect.contains(point)) {
		return Zone::Close;
	} else if (!showsPages()) {
		return _card.contains(point) ? Zone::None : Zone::Close;
	} else if (_moreRect.contains(point)) {
		return Zone::More;
	} else if (_shareRect.contains(point)) {
		return Zone::Share;
	} else if (_previousRect.contains(point)) {
		return Zone::Previous;
	} else if (_nextRect.contains(point)) {
		return Zone::Next;
	} else if (!_card.contains(point)) {
		return Zone::Close;
	}
	return (point.x() < _card.x() + _card.width() * 0.3)
		? Zone::Back
		: Zone::Forward;
}

void RecapLayer::setOver(Zone zone) {
	if (_over != zone) {
		_over = zone;
		setCursor((zone == Zone::None)
			? style::cur_default
			: style::cur_pointer);
		update();
	}
}

void RecapLayer::mousePressEvent(QMouseEvent *e) {
	e->accept();
	if (e->button() == Qt::LeftButton) {
		_pressed = crl::now();
		_pressedZone = zoneAt(e->pos());
	}
}

void RecapLayer::mouseMoveEvent(QMouseEvent *e) {
	setOver(zoneAt(e->pos()));
}

void RecapLayer::mouseReleaseEvent(QMouseEvent *e) {
	const auto pressed = base::take(_pressed);
	const auto zone = base::take(_pressedZone);
	if (!pressed || zone != zoneAt(e->pos())) {
		return;
	}
	const auto turns = (zone == Zone::Back || zone == Zone::Forward);
	if (!turns || crl::now() - pressed < kHoldAfter) {
		activate(zone);
	}
}

void RecapLayer::leaveEventHook(QEvent *e) {
	setOver(Zone::None);
	LayerWidget::leaveEventHook(e);
}

void RecapLayer::keyPressEvent(QKeyEvent *e) {
	switch (e->key()) {
	case Qt::Key_Left: turn(_index - 1); break;
	case Qt::Key_Right: turn(_index + 1); break;
	case Qt::Key_Space: _paused = !_paused; break;
	default: e->ignore(); break;
	}
}

void RecapLayer::activate(Zone zone) {
	switch (zone) {
	case Zone::None: break;
	case Zone::Close: closeLayer(); break;
	case Zone::More: showMore(); break;
	case Zone::Share: showShare(); break;
	case Zone::Previous:
	case Zone::Back: turn(std::max(_index - 1, 0)); break;
	case Zone::Next:
	case Zone::Forward: turn(_index + 1); break;
	}
}

void RecapLayer::popup(const QRectF &over) {
	_menu->popup(mapToGlobal(over.bottomLeft().toPoint()));
}

void RecapLayer::showMore() {
	_menu = base::make_unique_q<Ui::PopupMenu>(
		this,
		st::popupMenuWithIcons);
	_menu->addAction(
		(_hideNames
			? Text(u"Показать имена"_q, u"Show Names"_q)
			: Text(u"Скрыть имена"_q, u"Hide Names"_q)),
		[=] { _hideNames = !_hideNames; rebuild(); },
		_hideNames ? &st::menuIconProfile : &st::menuIconStealth);
	_menu->addAction(
		Text(u"Пересчитать"_q, u"Count Again"_q),
		[=] { _counter->start(true); },
		&st::menuIconRestore);
	popup(_moreRect);
}

void RecapLayer::showShare() {
	_menu = base::make_unique_q<Ui::PopupMenu>(
		this,
		st::popupMenuWithIcons);
	_menu->addAction(
		Text(u"Отправить в чат"_q, u"Send to a Chat"_q),
		[=] { send(); },
		&st::menuIconForward);
	_menu->addAction(
		Text(u"Скопировать картинку"_q, u"Copy the Picture"_q),
		[=] {
			QGuiApplication::clipboard()->setImage(picture(_index));
			_controller->showToast(Text(
				u"Картинка скопирована."_q,
				u"The picture is copied."_q));
		},
		&st::menuIconCopy);
	_menu->addAction(
		Text(u"Сохранить картинку"_q, u"Save the Picture"_q),
		[=] { save(); },
		&st::menuIconDownload);
	_menu->addAction(
		Text(u"Сохранить все страницы"_q, u"Save All Pages"_q),
		[=] { saveAll(); },
		&st::menuIconSavedMessages);
	popup(_shareRect);
}

QImage RecapLayer::picture(int index) const {
	return MakePicture(_pages[index]);
}

void RecapLayer::send() {
	const auto controller = _controller;
	ChooseChat(
		controller,
		Text(u"Кому показать"_q, u"Whom to Show"_q),
		[](not_null<PeerData*> peer) {
			return Data::CanSend(peer, ChatRestriction::SendPhotos);
		},
		[=, image = picture(_index)](not_null<PeerData*> peer) {
			ShowConfirm(
				controller,
				Text(
					u"Отправить эту страницу в чат «%1»?"_q,
					u"Send this page to %1?"_q).arg(peer->name()),
				Text(u"Отправить"_q, u"Send"_q),
				[=] {
					SendPicture(peer, image);
					controller->showToast(Text(
						u"Отправлено."_q,
						u"Sent."_q));
				});
		});
}

void RecapLayer::save() {
	const auto controller = _controller;
	FileDialog::GetWritePath(
		QPointer<QWidget>(this),
		Text(u"Сохранить картинку"_q, u"Save the Picture"_q),
		u"PNG (*.png)"_q,
		u"RealGram-%1-%2.png"_q.arg(_counter->year().year).arg(_index + 1),
		crl::guard(controller, [=, image = picture(_index)](
				QString &&path) {
			if (!path.isEmpty()) {
				controller->showToast(image.save(path, "PNG")
					? Text(u"Сохранено."_q, u"Saved."_q)
					: Text(
						u"Не получилось записать файл."_q,
						u"Could not write the file."_q));
			}
		}));
}

void RecapLayer::saveAll() {
	const auto controller = _controller;
	const auto year = _counter->year().year;
	FileDialog::GetFolder(
		QPointer<QWidget>(this),
		Text(u"Куда сохранить"_q, u"Where to Save"_q),
		QString(),
		crl::guard(controller, [=, pages = _pages](QString &&path) {
			if (path.isEmpty()) {
				return;
			}
			auto saved = 0;
			for (auto i = 0; i != int(pages.size()); ++i) {
				const auto name = u"RealGram-%1-%2.png"_q.arg(year).arg(
					i + 1);
				if (MakePicture(pages[i]).save(
						QDir(path).filePath(name),
						"PNG")) {
					++saved;
				}
			}
			controller->showToast(Text(
				u"Сохранено страниц: %1."_q,
				u"Pages saved: %1."_q).arg(saved));
		}));
}

} // namespace

void ShowRecap(Controller controller) {
	controller->showLayer(
		std::make_unique<RecapLayer>(controller),
		Ui::LayerOption::KeepOther);
}

QString RecapTitle() {
	return Text(u"Итоги года"_q, u"Year in Review"_q);
}

} // namespace RealGram
