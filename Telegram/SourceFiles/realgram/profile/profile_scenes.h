/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

#include <QtCore/QRectF>
#include <QtGui/QColor>
#include <QtGui/QImage>

#include <vector>

class QPainter;

// The banners behind a person in their profile and the frames around their
// picture. Only Qt is used here, so all of it can be looked at without the
// program.

namespace RealGram::Profile {

// The numbers are kept in people's profiles: they never change.
enum class Scene : unsigned char {
	None = 0,
	Silk = 1,
	Aurora = 2,
	Mountains = 3,
	Ocean = 4,
	Neon = 5,
	Space = 6,
	Sakura = 7,
	Snow = 8,
	City = 9,
	Rain = 10,
	Fireflies = 11,
	Desert = 12,
	Clouds = 13,
	Embers = 14,
	Depth = 15,
	Gold = 16,
	Contours = 17,
	Hologram = 18,
	Cubes = 19,
	Meteors = 20,
	Hearts = 21,
	Fireworks = 22,
	Lava = 23,
	Code = 24,
};

enum class Frame : unsigned char {
	None = 0,
	Violet = 1,
	Neon = 2,
	Gold = 3,
	Rainbow = 4,
	Fire = 5,
	Ice = 6,
	Sakura = 7,
	Orbit = 8,
	Pulse = 9,
	Garland = 10,
	Laurel = 11,
};

[[nodiscard]] const std::vector<Scene> &Scenes();
[[nodiscard]] const std::vector<Frame> &Frames();
[[nodiscard]] bool Known(Scene scene);
[[nodiscard]] bool Known(Frame frame);

// What stands still, painted once, and what moves over it, painted anew for
// every moment. A scene has no state: the same second is the same picture.
// The more units there are in the height, the smaller everything is.
inline constexpr auto kSceneUnits = 236.;
void PaintScene(
	QPainter &p,
	const QRectF &rect,
	Scene scene,
	double units = kSceneUnits);
void PaintSceneLive(
	QPainter &p,
	const QRectF &rect,
	Scene scene,
	double seconds,
	double units = kSceneUnits);

// Darkens the lower part, or white letters are lost on a light picture: the
// lighter the picture is, the more of it is needed.
[[nodiscard]] double ShadeFor(const QImage &picture);
void PaintShade(QPainter &p, const QRectF &rect, double strength);

// The colour that stands for a picture under white letters.
[[nodiscard]] QColor EdgeColor(const QImage &picture);

// Four colours of a person's picture, dark enough for white letters.
[[nodiscard]] std::vector<QColor> PictureColors(const QImage &picture);
[[nodiscard]] std::vector<QColor> ColorsAround(const QColor &color);
void PaintGlow(
	QPainter &p,
	const QRectF &rect,
	const std::vector<QColor> &colors);

// Around a picture with these corners. A frame takes at most FrameReach()
// of the picture's size on every side.
void PaintFrame(
	QPainter &p,
	const QRectF &picture,
	double radius,
	Frame frame,
	double seconds);
[[nodiscard]] double FrameReach();

} // namespace RealGram::Profile
