/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

namespace Settings::Builder {
class SectionBuilder;
} // namespace Settings::Builder

namespace RealGram {

// The rows of RealGram's own features on its settings page.
void BuildFeatures(Settings::Builder::SectionBuilder &builder);

} // namespace RealGram
