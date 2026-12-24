/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

namespace Window {
class SessionController;
} // namespace Window

namespace RealGram::Profile {
enum class Scene : unsigned char;
} // namespace RealGram::Profile

namespace RealGram {

struct ThemeVariant {
	QString accent;

	// Up to four colours, like in links to backgrounds. Empty when the theme
	// has a picture.
	QString wallpaper;
};

struct Theme {
	QString id;
	QString russian;
	QString english;
	ThemeVariant day;
	ThemeVariant night;

	// A theme with a picture is either a light or a dark one.
	Profile::Scene scene = Profile::Scene();
	bool dark = false;
};

// The ones of colours only: they are day or night as the program is.
[[nodiscard]] const std::vector<Theme> &ColorThemes();
[[nodiscard]] const std::vector<Theme> &PictureThemes();

void ApplyTheme(
	not_null<Window::SessionController*> controller,
	const Theme &theme);

// The colours are taken from the picture.
void ApplyPictureTheme(
	not_null<Window::SessionController*> controller,
	const QImage &picture);

// Empty if the colours were changed after a theme was chosen.
[[nodiscard]] QString CurrentThemeId();
[[nodiscard]] QString OwnPictureThemeId();

[[nodiscard]] QImage ThemePicture(
	Profile::Scene scene,
	QSize size,
	double units);
[[nodiscard]] std::vector<QColor> ThemeColors(const ThemeVariant &variant);

} // namespace RealGram
