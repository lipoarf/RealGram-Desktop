/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

namespace Window {
class SessionController;
} // namespace Window

namespace RealGram {

// A talk with the AI aloud: it listens, answers with a voice and listens
// again. What is said is kept in the chat with the AI.
void ShowTalk(not_null<Window::SessionController*> controller);
[[nodiscard]] QString TalkTitle();

} // namespace RealGram
