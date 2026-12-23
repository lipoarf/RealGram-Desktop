/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

namespace RealGram::Showcase {

// Takes pictures of the window with a made up account and chats and closes the
// program. It is how the look is checked where nobody is signed in: a build is
// started on a clean Windows without a network.
//
// Runs only when REALGRAM_SHOWCASE names a folder for the pictures and there is
// no account in the program at all.
void StartIfAsked();

} // namespace RealGram::Showcase
