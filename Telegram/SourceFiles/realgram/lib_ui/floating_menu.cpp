/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "floating_menu.h"

namespace RealGram::Islands {
namespace {

auto Floats = false;

} // namespace

void SetMenuFloats(bool floats) {
	Floats = floats;
}

bool MenuFloats() {
	return Floats;
}

} // namespace RealGram::Islands
