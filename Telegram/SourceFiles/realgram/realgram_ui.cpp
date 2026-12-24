/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_ui.h"

#include "base/timer.h"
#include "base/unixtime.h"
#include "boxes/peer_list_box.h"
#include "boxes/peer_list_controllers.h"
#include "data/data_peer.h"
#include "data/data_thread.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "realgram/realgram_icons.h"
#include "realgram/realgram_text.h"
#include "settings/settings_common.h"
#include "ui/effects/ripple_animation.h"
#include "ui/boxes/confirm_box.h"
#include "ui/boxes/single_choice_box.h"
#include "ui/layers/generic_box.h"
#include "ui/painter.h"
#include "ui/rp_widget.h"
#include "ui/userpic_view.h"
#include "ui/vertical_list.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"

#include "styles/style_layers.h"
#include "styles/style_settings.h"

namespace RealGram {
namespace {

constexpr auto kHeroSize = 72;
// Longer than a switch takes to turn, so that it is not cut short.
constexpr auto kRefreshDelay = crl::time(180);

[[nodiscard]] int Scaled(int value) {
	return style::ConvertScale(value);
}

class PeerRow final : public Ui::RippleButton {
public:
	PeerRow(
		QWidget *parent,
		not_null<PeerData*> peer,
		const QString &detail,
		const QString &label);

protected:
	int resizeGetHeight(int newWidth) override;
	void paintEvent(QPaintEvent *e) override;

private:
	const not_null<PeerData*> _peer;
	const QString _detail;
	const QString _label;
	Ui::PeerUserpicView _userpic;

};

PeerRow::PeerRow(
	QWidget *parent,
	not_null<PeerData*> peer,
	const QString &detail,
	const QString &label)
: RippleButton(parent, st::defaultRippleAnimation)
, _peer(peer)
, _detail(detail)
, _label(label) {
	setAccessibleName(peer->name() + u". "_q + detail);
	peer->session().downloaderTaskFinished() | rpl::on_next([=] {
		update();
	}, lifetime());
}

int PeerRow::resizeGetHeight(int newWidth) {
	return Scaled(54);
}

void PeerRow::paintEvent(QPaintEvent *e) {
	auto p = Painter(this);
	const auto over = isOver() || isDown();
	if (over) {
		p.fillRect(e->rect(), st::windowBgOver);
	}
	paintRipple(p, 0, 0);

	const auto padding = st::boxRowPadding.left() - Scaled(4);
	const auto size = Scaled(38);
	_peer->paintUserpicLeft(
		p,
		_userpic,
		padding,
		(height() - size) / 2,
		width(),
		size);

	const auto &nameFont = st::semiboldFont;
	const auto &detailFont = st::normalFont;
	const auto left = padding + size + Scaled(12);
	const auto labelWidth = _label.isEmpty()
		? 0
		: std::min(detailFont->width(_label), width() / 3);
	const auto right = width() - padding;
	const auto available = right
		- left
		- (labelWidth ? (labelWidth + Scaled(10)) : 0);
	p.setFont(nameFont);
	p.setPen(over ? st::windowFgOver : st::windowFg);
	const auto nameTop = _detail.isEmpty()
		? ((height() - nameFont->height) / 2)
		: Scaled(9);
	p.drawTextLeft(
		left,
		nameTop,
		width(),
		nameFont->elided(_peer->name(), available));
	p.setFont(detailFont);
	p.setPen(over ? st::windowSubTextFgOver : st::windowSubTextFg);
	if (!_detail.isEmpty()) {
		p.drawTextLeft(
			left,
			height() - Scaled(9) - detailFont->height,
			width(),
			detailFont->elided(_detail, right - left));
	}
	if (labelWidth) {
		p.setPen(st::windowActiveTextFg);
		p.drawTextLeft(
			right - labelWidth,
			nameTop,
			width(),
			detailFont->elided(_label, labelWidth));
	}
}

class TextRow final : public Ui::RippleButton {
public:
	TextRow(QWidget *parent, const TextWithEntities &text);

protected:
	int resizeGetHeight(int newWidth) override;
	void paintEvent(QPaintEvent *e) override;

private:
	const not_null<Ui::FlatLabel*> _label;

};

TextRow::TextRow(QWidget *parent, const TextWithEntities &text)
: RippleButton(parent, st::defaultRippleAnimation)
, _label(Ui::CreateChild<Ui::FlatLabel>(
	this,
	rpl::single(text),
	st::boxLabel)) {
	setAccessibleName(text.text);
	_label->setAttribute(Qt::WA_TransparentForMouseEvents);
}

int TextRow::resizeGetHeight(int newWidth) {
	const auto skip = Scaled(8);
	_label->resizeToWidth(newWidth
		- st::boxRowPadding.left()
		- st::boxRowPadding.right());
	_label->moveToLeft(st::boxRowPadding.left(), skip, newWidth);
	return _label->height() + 2 * skip;
}

void TextRow::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	if (isOver() || isDown()) {
		p.fillRect(e->rect(), st::windowBgOver);
	}
	paintRipple(p, 0, 0);
}

class BarButton final : public Ui::RippleButton {
public:
	BarButton(QWidget *parent, const BarItem &item);

protected:
	void paintEvent(QPaintEvent *e) override;
	QImage prepareRippleMask() const override;

private:
	const not_null<const style::icon*> _icon;
	const QString _title;

};

BarButton::BarButton(QWidget *parent, const BarItem &item)
: RippleButton(parent, st::defaultRippleAnimation)
, _icon(item.icon)
, _title(item.title) {
	setAccessibleName(_title);
	setClickedCallback([=, callback = item.callback] {
		crl::on_main(this, callback);
	});
}

void BarButton::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	{
		auto hq = PainterHighQualityEnabler(p);
		p.setPen(Qt::NoPen);
		p.setBrush(st::windowBgOver);
		p.drawRoundedRect(rect(), Scaled(10), Scaled(10));
	}
	paintRipple(p, 0, 0);
	const auto &font = st::normalFont;
	const auto skip = Scaled(3);
	const auto top = (height() - _icon->height() - skip - font->height) / 2;
	_icon->paint(
		p,
		(width() - _icon->width()) / 2,
		top,
		width(),
		st::windowActiveTextFg->c);
	p.setFont(font);
	p.setPen(st::windowActiveTextFg);
	p.drawText(
		QRect(0, top + _icon->height() + skip, width(), font->height),
		font->elided(_title, width() - Scaled(8)),
		style::al_top);
}

QImage BarButton::prepareRippleMask() const {
	return Ui::RippleAnimation::RoundRectMask(size(), Scaled(10));
}

class ActionBar final : public Ui::RpWidget {
public:
	ActionBar(QWidget *parent, const std::vector<BarItem> &items);

protected:
	int resizeGetHeight(int newWidth) override;

private:
	std::vector<not_null<BarButton*>> _buttons;

};

ActionBar::ActionBar(QWidget *parent, const std::vector<BarItem> &items)
: RpWidget(parent) {
	for (const auto &item : items) {
		_buttons.push_back(Ui::CreateChild<BarButton>(this, item));
	}
}

int ActionBar::resizeGetHeight(int newWidth) {
	const auto height = Scaled(60);
	const auto skip = Scaled(8);
	const auto padding = st::boxRowPadding.left();
	const auto count = int(_buttons.size());
	const auto available = newWidth - 2 * padding - (count - 1) * skip;
	for (auto i = 0; i != count; ++i) {
		const auto from = padding + i * skip + (available * i) / count;
		const auto till = padding + i * skip + (available * (i + 1)) / count;
		_buttons[i]->setGeometry(from, 0, till - from, height);
	}
	return height;
}

void AddHeroWith(
		not_null<Ui::VerticalLayout*> container,
		const QString &about,
		Fn<void(QPainter &p, const QRect &rect)> paint) {
	const auto size = Scaled(kHeroSize);
	Ui::AddSkip(container);
	const auto hero = container->add(object_ptr<Ui::RpWidget>(container));
	hero->resize(hero->width(), size);
	hero->paintRequest() | rpl::on_next([=] {
		auto p = QPainter(hero);
		paint(p, QRect((hero->width() - size) / 2, 0, size, size));
	}, hero->lifetime());
	Ui::AddSkip(container);
	const auto label = container->add(
		object_ptr<Ui::FlatLabel>(
			container,
			rpl::single(about),
			st::boxLabel),
		st::boxRowPadding,
		style::al_top);
	label->setTryMakeSimilarLines(true);
	Ui::AddSkip(container);
	Ui::AddDivider(container);
	Ui::AddSkip(container);
}

not_null<Ui::SettingsButton*> AddRowWith(
		not_null<Ui::VerticalLayout*> container,
		const QString &title,
		const QString &label,
		Fn<void()> callback,
		const style::SettingsButton &st,
		Settings::IconDescriptor &&icon = {}) {
	const auto result = label.isEmpty()
		? Settings::AddButtonWithIcon(
			container,
			rpl::single(title),
			st,
			std::move(icon))
		: Settings::AddButtonWithLabel(
			container,
			rpl::single(title),
			rpl::single(label),
			st,
			std::move(icon));
	if (callback) {
		result->setClickedCallback([=] {
			crl::on_main(container, callback);
		});
	}
	return result;
}

} // namespace

void AddHero(
		not_null<Ui::VerticalLayout*> container,
		const IconColors &colors,
		Shape shape,
		const QString &about) {
	AddHeroWith(container, about, [=](QPainter &p, const QRect &rect) {
		PaintColoredIcon(p, rect, colors, [&](
				QPainter &p,
				const QRectF &inner) {
			PaintShape(p, shape, inner, Qt::white);
		});
	});
}

void AddHero(
		not_null<Ui::VerticalLayout*> container,
		const IconColors &colors,
		const style::icon &icon,
		const QString &about) {
	AddHeroWith(container, about, [=, icon = &icon](
			QPainter &p,
			const QRect &rect) {
		PaintColoredIcon(p, rect, colors, *icon);
	});
}

void AddPersonHero(
		not_null<Ui::VerticalLayout*> container,
		not_null<PeerData*> peer,
		const QString &status) {
	const auto size = Scaled(90);
	const auto &nameFont = st::boxTitleFont;
	const auto &statusFont = st::normalFont;
	const auto skip = Scaled(8);
	Ui::AddSkip(container);
	const auto hero = container->add(object_ptr<Ui::RpWidget>(container));
	hero->resize(
		hero->width(),
		size + skip + nameFont->height + statusFont->height);
	const auto userpic = hero->lifetime().make_state<Ui::PeerUserpicView>();
	hero->paintRequest() | rpl::on_next([=] {
		auto p = Painter(hero);
		const auto width = hero->width();
		const auto padding = st::boxRowPadding.left();
		peer->paintUserpicLeft(
			p,
			*userpic,
			(width - size) / 2,
			0,
			width,
			size);
		const auto line = [&](
				const style::font &font,
				const style::color &color,
				int top,
				const QString &text) {
			p.setFont(font);
			p.setPen(color);
			p.drawText(
				QRect(padding, top, width - 2 * padding, font->height),
				font->elided(text, width - 2 * padding),
				style::al_top);
		};
		line(nameFont, st::windowFg, size + skip, peer->name());
		line(
			statusFont,
			st::windowSubTextFg,
			size + skip + nameFont->height,
			status);
	}, hero->lifetime());
	peer->session().downloaderTaskFinished() | rpl::on_next([=] {
		hero->update();
	}, hero->lifetime());
	Ui::AddSkip(container);
}

void AddActionBar(
		not_null<Ui::VerticalLayout*> container,
		std::vector<BarItem> items) {
	Ui::AddSkip(container);
	container->add(object_ptr<ActionBar>(container, items));
	Ui::AddSkip(container);
	Ui::AddSkip(container);
}

void AddHeader(
		not_null<Ui::VerticalLayout*> container,
		const QString &text) {
	Ui::AddSubsectionTitle(container, rpl::single(text));
}

void AddFooter(
		not_null<Ui::VerticalLayout*> container,
		const QString &text) {
	Ui::AddSkip(container);
	if (text.isEmpty()) {
		Ui::AddDivider(container);
	} else {
		Ui::AddDividerText(container, rpl::single(text));
	}
	Ui::AddSkip(container);
}

not_null<Ui::SettingsButton*> AddSwitch(
		not_null<Ui::VerticalLayout*> container,
		const QString &title,
		bool value,
		Fn<void(bool)> changed) {
	const auto result = Settings::AddButtonWithIcon(
		container,
		rpl::single(title),
		st::settingsButtonNoIcon);
	result->toggleOn(rpl::single(value));
	result->toggledChanges() | rpl::on_next([=](bool toggled) {
		crl::on_main(container, [=] { changed(toggled); });
	}, result->lifetime());
	return result;
}

not_null<Ui::SettingsButton*> AddRow(
		not_null<Ui::VerticalLayout*> container,
		const QString &title,
		Fn<void()> callback,
		const QString &label) {
	return AddRowWith(
		container,
		title,
		label,
		std::move(callback),
		st::settingsButtonNoIcon);
}

not_null<Ui::SettingsButton*> AddIconRow(
		not_null<Ui::VerticalLayout*> container,
		const style::icon &icon,
		const QString &title,
		Fn<void()> callback,
		const QString &label) {
	return AddRowWith(
		container,
		title,
		label,
		std::move(callback),
		st::settingsButton,
		{ &icon });
}

not_null<Ui::SettingsButton*> AddDangerRow(
		not_null<Ui::VerticalLayout*> container,
		const QString &title,
		Fn<void()> callback) {
	return AddRowWith(
		container,
		title,
		QString(),
		std::move(callback),
		st::settingsAttentionButton);
}

not_null<Ui::FlatLabel*> AddText(
		not_null<Ui::VerticalLayout*> container,
		const TextWithEntities &text) {
	const auto result = container->add(
		object_ptr<Ui::FlatLabel>(
			container,
			rpl::single(text),
			st::boxLabel),
		st::boxRowPadding);
	result->setSelectable(true);
	return result;
}

void AddNote(
		not_null<Ui::VerticalLayout*> container,
		const QString &text) {
	Ui::AddSkip(container);
	const auto label = container->add(
		object_ptr<Ui::FlatLabel>(
			container,
			rpl::single(text),
			st::boxLabel),
		st::boxRowPadding);
	label->setTextColorOverride(st::windowSubTextFg->c);
	Ui::AddSkip(container);
}

void AddPeerRow(
		not_null<Ui::VerticalLayout*> container,
		not_null<PeerData*> peer,
		const QString &detail,
		Fn<void()> callback,
		const QString &label) {
	const auto row = container->add(object_ptr<PeerRow>(
		container,
		peer,
		detail,
		label));
	if (callback) {
		row->setClickedCallback([=] { crl::on_main(container, callback); });
	}
}

void AddTextRow(
		not_null<Ui::VerticalLayout*> container,
		const QString &title,
		const QString &text,
		const QString &detail,
		Fn<void()> callback) {
	auto full = TextWithEntities();
	if (!title.isEmpty()) {
		full.append(tr::bold(title));
	}
	if (!text.isEmpty()) {
		full.append(full.empty() ? QString() : u"\n"_q).append(text);
	}
	if (!detail.isEmpty()) {
		full.append(full.empty() ? QString() : u"\n"_q).append(
			tr::italic(detail));
	}
	const auto row = container->add(object_ptr<TextRow>(container, full));
	if (callback) {
		row->setClickedCallback([=] { crl::on_main(container, callback); });
	} else {
		row->setAttribute(Qt::WA_TransparentForMouseEvents);
	}
}

void AddRefreshed(
		not_null<Ui::GenericBox*> box,
		rpl::producer<> changes,
		Fn<void(not_null<Ui::VerticalLayout*> container)> fill) {
	const auto holder = box->verticalLayout()->add(
		object_ptr<Ui::VerticalLayout>(box->verticalLayout()));
	const auto shown = holder->lifetime().make_state<
		QPointer<Ui::VerticalLayout>>();
	const auto refresh = [=] {
		const auto was = shown->data();
		const auto now = holder->add(object_ptr<Ui::VerticalLayout>(holder));
		fill(now);
		if (const auto width = holder->width()) {
			now->resizeToWidth(width);
		}
		now->show();
		*shown = now;
		// The new rows come first, or the box would jump to its top.
		delete was;
	};
	const auto timer = holder->lifetime().make_state<base::Timer>(refresh);
	refresh();
	std::move(changes) | rpl::on_next([=] {
		timer->callOnce(kRefreshDelay);
	}, holder->lifetime());
}

void ShowActions(
		not_null<Window::SessionController*> controller,
		const QString &title,
		std::vector<ActionItem> items) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		if (!title.isEmpty()) {
			box->setTitle(rpl::single(OneLine(title, 60)));
		}
		box->setWidth(st::boxWideWidth);
		const auto container = box->verticalLayout();
		if (title.isEmpty()) {
			Ui::AddSkip(container);
		}
		for (const auto &item : items) {
			const auto callback = [=, action = item.callback] {
				box->closeBox();
				action();
			};
			if (item.danger) {
				AddDangerRow(container, item.title, callback);
			} else {
				AddRow(container, item.title, callback);
			}
		}
		box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
	}));
}

void ShowChoice(
		not_null<Window::SessionController*> controller,
		const QString &title,
		std::vector<ChoiceItem> items) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		auto options = std::vector<QString>();
		auto chosen = -1;
		for (const auto &item : items) {
			if (item.chosen) {
				chosen = int(options.size());
			}
			options.push_back(item.title);
		}
		SingleChoiceBox(box, {
			.title = rpl::single(title),
			.options = options,
			.initialSelection = chosen,
			.callback = [=](int index) { items[index].callback(); },
		});
	}));
}

std::vector<not_null<Ui::AbstractButton*>> AddTiles(
		not_null<Ui::VerticalLayout*> container,
		const TilesDescriptor &descriptor) {
	const auto [count, columns, height, skip, side] = descriptor;
	const auto grid = container->add(
		object_ptr<Ui::RpWidget>(container),
		QMargins(side, 0, side, 0));
	auto result = std::vector<not_null<Ui::AbstractButton*>>();
	for (auto i = 0; i != count; ++i) {
		result.push_back(Ui::CreateChild<Ui::AbstractButton>(grid));
	}
	const auto rows = (count + columns - 1) / columns;
	grid->resize(grid->width(), rows * (height + skip) - skip);
	grid->widthValue() | rpl::on_next([=, descriptor = descriptor](
			int width) {
		const auto all = descriptor.columns;
		for (auto i = 0; i != descriptor.count; ++i) {
			const auto left = (i % all) * width / all;
			const auto right = (i % all + 1) * width / all;
			result[i]->setGeometry(
				left,
				(i / all) * (descriptor.height + descriptor.skip),
				right - left,
				descriptor.height);
		}
	}, grid->lifetime());
	return result;
}

void ShowConfirm(
		not_null<Window::SessionController*> controller,
		const QString &text,
		const QString &button,
		Fn<void()> confirmed) {
	controller->show(Ui::MakeConfirmBox({
		.text = text,
		.confirmed = [=](Fn<void()> close) {
			confirmed();
			close();
		},
		.confirmText = button,
		.confirmStyle = &st::attentionBoxButton,
	}));
}

void ChooseChat(
		not_null<Window::SessionController*> controller,
		const QString &title,
		Fn<bool(not_null<PeerData*>)> filter,
		Fn<void(not_null<PeerData*>)> chosen) {
	const auto weak = std::make_shared<base::weak_qptr<PeerListBox>>();
	auto callback = [=](not_null<Data::Thread*> thread) {
		const auto peer = thread->peer();
		if (const auto strong = weak->get()) {
			strong->closeBox();
		}
		chosen(peer);
	};
	auto list = std::make_unique<ChooseRecipientBoxController>(
		&controller->session(),
		std::move(callback),
		[=](not_null<Data::Thread*> thread) {
			return !filter || filter(thread->peer());
		});
	auto box = Box<PeerListBox>(std::move(list), [=](
			not_null<PeerListBox*> box) {
		box->setTitle(rpl::single(title));
		box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
	});
	*weak = box.data();
	controller->show(std::move(box));
}

QString ShortDate(TimeId date) {
	const auto parsed = base::unixtime::parse(date);
	const auto now = QDateTime::currentDateTime();
	const auto locale = QLocale(Text(u"ru"_q, u"en"_q));
	return (parsed.date() == now.date())
		? parsed.toString(u"HH:mm"_q)
		: locale.toString(
			parsed,
			(parsed.date().year() == now.date().year())
				? u"d MMM, HH:mm"_q
				: u"d MMM yyyy"_q);
}

QString OneLine(const QString &text, int limit) {
	const auto result = text.simplified();
	return (result.size() > limit)
		? (result.left(limit).trimmed() + QChar(0x2026))
		: result;
}

} // namespace RealGram
