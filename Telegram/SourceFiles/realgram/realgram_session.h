/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

namespace Main {
class Session;
} // namespace Main

namespace RealGram {

// Starts what works by itself in an account: auto-replies and autopilot.
void StartSession(not_null<Main::Session*> session);

} // namespace RealGram
