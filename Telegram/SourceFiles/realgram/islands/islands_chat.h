/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

#include "realgram/islands/islands_frame.h"

namespace Ui {
class ChatTheme;
} // namespace Ui

namespace Window {
class SessionController;
} // namespace Window

namespace RealGram::Islands {

// The bars of one chat floating over its wallpaper. The chat places its widgets
// itself, with Inner() around them, and tells here where they are.
class ChatFrames final {
public:
	enum class Place {
		Header,
		Bars, // Below the header: pinned messages, translation and so on.
		Tabs,
		Composer,
		kCount,
	};

	// Null without the islands.
	[[nodiscard]] static std::unique_ptr<ChatFrames> Create(
		not_null<QWidget*> chat,
		not_null<Window::SessionController*> controller,
		Fn<Ui::ChatTheme*()> theme);

	ChatFrames(not_null<QWidget*> chat, Behind wallpaper);
	~ChatFrames();

	// An empty rectangle: there is nothing in that place now.
	void place(Place place, QRect rect);
	// Messages fade away at the edges instead of being cut.
	void placeMessages(QRect rect);
	void setVisible(bool visible);
	void raise();

private:
	void updateFades();

	const not_null<QWidget*> _chat;
	const Behind _wallpaper;

	std::array<std::unique_ptr<Frame>, int(Place::kCount)> _frames;
	base::unique_qptr<Ui::RpWidget> _fadeTop;
	base::unique_qptr<Ui::RpWidget> _fadeBottom;
	QRect _messages;
	bool _visible = true;

};

} // namespace RealGram::Islands
