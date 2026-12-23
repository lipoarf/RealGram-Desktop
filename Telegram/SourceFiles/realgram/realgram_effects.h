/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

struct RGVoiceFX;

namespace RealGram {

enum class Shape;

// What a voice is turned into while it is recorded. Everybody hears it, on
// any Telegram: the message itself carries it.
enum class Voice {
	None,
	Robot,
	Demon,
	Radio,
	Helium,
};
inline constexpr auto kVoicesCount = 5;

[[nodiscard]] QString VoiceTitle(Voice voice);
[[nodiscard]] Shape VoiceShape(Voice voice);
// Nobody must send a demon to their boss by accident, so a chosen voice
// shows in its own colour. The plain one has none.
[[nodiscard]] std::optional<QColor> VoiceColor(Voice voice);

namespace Effects {

struct Values {
	bool offersVoices = true;
	bool remembersChoice = true;
	Voice voice = Voice::None;

	friend inline bool operator==(const Values &, const Values &) = default;
};

[[nodiscard]] const Values &Current();
void Update(Fn<void(Values&)> change);
[[nodiscard]] rpl::producer<> Changes();

// A new recording starts without a voice, unless the choice is to stay.
void RecordingBegins();

} // namespace Effects

// Changes the chosen voice of a recording, 16-bit mono, one thread at a time.
//
// Without a voice chosen the sound only passes through the same short delay,
// unchanged: choosing one in the middle of a recording then fades over
// instead of cutting in.
class VoiceChanger final {
public:
	explicit VoiceChanger(int frequency);
	VoiceChanger(const VoiceChanger &other) = delete;
	VoiceChanger &operator=(const VoiceChanger &other) = delete;
	~VoiceChanger();

	void process(gsl::span<int16> samples);

	// What is still to be heard once the microphone is off: the last words,
	// held back by the delay, and an echo dying away.
	[[nodiscard]] std::vector<int16> finish();

	[[nodiscard]] bool changesVoice() const;
	[[nodiscard]] crl::time delay() const;

private:
	RGVoiceFX * const _fx = nullptr;
	const int _frequency = 0;
	bool _hasInput = false;

};

} // namespace RealGram
