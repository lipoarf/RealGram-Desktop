/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

class PeerData;

namespace Ui {
class AbstractButton;
class FlatLabel;
class GenericBox;
class SettingsButton;
class VerticalLayout;
} // namespace Ui

namespace Window {
class SessionController;
} // namespace Window

namespace RealGram {

enum class Shape;
struct IconColors;

// The rows RealGram's own windows are made of.

// A coloured icon with a few words of what the window is for.
void AddHero(
	not_null<Ui::VerticalLayout*> container,
	const IconColors &colors,
	Shape shape,
	const QString &about);
void AddHero(
	not_null<Ui::VerticalLayout*> container,
	const IconColors &colors,
	const style::icon &icon,
	const QString &about);

// A person's picture, name and a line about them.
void AddPersonHero(
	not_null<Ui::VerticalLayout*> container,
	not_null<PeerData*> peer,
	const QString &status);

struct BarItem {
	not_null<const style::icon*> icon;
	QString title;
	Fn<void()> callback;
};
// Rounded buttons side by side, each an icon over a word.
void AddActionBar(
	not_null<Ui::VerticalLayout*> container,
	std::vector<BarItem> items);

void AddHeader(
	not_null<Ui::VerticalLayout*> container,
	const QString &text);

// Ends a group of rows, with or without words about it.
void AddFooter(
	not_null<Ui::VerticalLayout*> container,
	const QString &text = QString());

not_null<Ui::SettingsButton*> AddSwitch(
	not_null<Ui::VerticalLayout*> container,
	const QString &title,
	bool value,
	Fn<void(bool)> changed);

// The callback runs after the click is over, so it may rebuild the rows.
not_null<Ui::SettingsButton*> AddRow(
	not_null<Ui::VerticalLayout*> container,
	const QString &title,
	Fn<void()> callback,
	const QString &label = QString());
not_null<Ui::SettingsButton*> AddIconRow(
	not_null<Ui::VerticalLayout*> container,
	const style::icon &icon,
	const QString &title,
	Fn<void()> callback,
	const QString &label = QString());
not_null<Ui::SettingsButton*> AddDangerRow(
	not_null<Ui::VerticalLayout*> container,
	const QString &title,
	Fn<void()> callback);

not_null<Ui::FlatLabel*> AddText(
	not_null<Ui::VerticalLayout*> container,
	const TextWithEntities &text);
void AddNote(
	not_null<Ui::VerticalLayout*> container,
	const QString &text);

// A chat with its picture, a line about it and a few words on the right.
void AddPeerRow(
	not_null<Ui::VerticalLayout*> container,
	not_null<PeerData*> peer,
	const QString &detail,
	Fn<void()> callback,
	const QString &label = QString());

// A text of any length that can be clicked: its first line is bold when
// there is a title.
void AddTextRow(
	not_null<Ui::VerticalLayout*> container,
	const QString &title,
	const QString &text,
	const QString &detail,
	Fn<void()> callback);

// Rows of buttons of one size that take the whole width.
struct TilesDescriptor {
	int count = 0;
	int columns = 4;
	int height = 0;
	int skip = 0;
	int side = 0;
};
[[nodiscard]] std::vector<not_null<Ui::AbstractButton*>> AddTiles(
	not_null<Ui::VerticalLayout*> container,
	const TilesDescriptor &descriptor);

// Fills a part of the box and fills it anew after every change, keeping the
// place it is scrolled to.
void AddRefreshed(
	not_null<Ui::GenericBox*> box,
	rpl::producer<> changes,
	Fn<void(not_null<Ui::VerticalLayout*> container)> fill);

struct ActionItem {
	QString title;
	Fn<void()> callback;
	bool danger = false;
};
// A small window with a few things to choose from.
void ShowActions(
	not_null<Window::SessionController*> controller,
	const QString &title,
	std::vector<ActionItem> items);

struct ChoiceItem {
	QString title;
	bool chosen = false;
	Fn<void()> callback;
};
void ShowChoice(
	not_null<Window::SessionController*> controller,
	const QString &title,
	std::vector<ChoiceItem> items);

void ShowConfirm(
	not_null<Window::SessionController*> controller,
	const QString &text,
	const QString &button,
	Fn<void()> confirmed);

void ChooseChat(
	not_null<Window::SessionController*> controller,
	const QString &title,
	Fn<bool(not_null<PeerData*>)> filter,
	Fn<void(not_null<PeerData*>)> chosen);

// "14:05" today, "23 дек, 14:05" before.
[[nodiscard]] QString ShortDate(TimeId date);
[[nodiscard]] QString OneLine(const QString &text, int limit = 160);

} // namespace RealGram
