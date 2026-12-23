/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_ui.h"

#include "realgram/realgram_icons.h"
#include "settings/settings_common.h"
#include "ui/rp_widget.h"
#include "ui/vertical_list.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"

#include "styles/style_layers.h"
#include "styles/style_settings.h"

namespace RealGram {
namespace {

constexpr auto kHeroSize = 72;

void AddHeroWith(
		not_null<Ui::VerticalLayout*> container,
		const QString &about,
		Fn<void(QPainter &p, const QRect &rect)> paint) {
	const auto size = style::ConvertScale(kHeroSize);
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
	result->toggledChanges() | rpl::on_next(changed, result->lifetime());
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

} // namespace RealGram
