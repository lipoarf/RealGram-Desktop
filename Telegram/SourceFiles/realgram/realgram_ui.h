/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

namespace Ui {
class FlatLabel;
class SettingsButton;
class VerticalLayout;
} // namespace Ui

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

} // namespace RealGram
