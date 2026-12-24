/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_session.h"

#include "data/data_user.h"
#include "main/main_session.h"
#include "realgram/ai/ai_auto_reply.h"
#include "realgram/ai/ai_autopilot.h"
#include "realgram/ai/ai_guest.h"
#include "realgram/ai/ai_watchdog.h"
#include "realgram/realgram_kept.h"
#include "realgram/realgram_pins.h"
#include "realgram/realgram_update_box.h"
#include "realgram/realgram_updates.h"

namespace RealGram {

void StartSession(not_null<Main::Session*> session) {
	Updates::Start();
	StartOfferingUpdates();
	session->lifetime().make_state<Ai::AutoReply>(session);
	session->lifetime().make_state<Ai::Autopilot>(session);
	session->lifetime().make_state<Ai::Guest>(session);
	session->lifetime().make_state<Ai::Watchdog>(session);
	Kept::StartClearing(session);
	crl::on_main(session, [=] {
		Pins::Load(session);

		// The person's own banner is in the full information.
		session->user()->updateFull();
	});
}

} // namespace RealGram
