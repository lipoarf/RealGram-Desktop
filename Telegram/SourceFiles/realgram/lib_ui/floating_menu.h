/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

namespace RealGram::Islands {

// The main menu that comes from the left side is a panel with something around
// it, so the window has to be dark there as well and it has no shadow of its
// own: that one is a straight line from the top to the bottom.
void SetMenuFloats(bool floats);
[[nodiscard]] bool MenuFloats();

} // namespace RealGram::Islands
