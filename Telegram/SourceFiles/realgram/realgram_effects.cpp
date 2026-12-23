/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_effects.h"

#include "realgram/fx/voice_fx.h"
#include "realgram/realgram_icons.h"
#include "realgram/realgram_storage.h"
#include "realgram/realgram_text.h"

#include <QtCore/QJsonObject>

#include <atomic>

namespace RealGram {
namespace {

const auto kStorageKey = u"effects"_q;

// The recorder reads it on a thread of its own.
std::atomic<int> ActiveKind = 0;

[[nodiscard]] QString VoiceKey(Voice voice) {
	switch (voice) {
	case Voice::None: return u"none"_q;
	case Voice::Robot: return u"robot"_q;
	case Voice::Demon: return u"demon"_q;
	case Voice::Radio: return u"radio"_q;
	case Voice::Helium: return u"helium"_q;
	}
	Unexpected("Voice in RealGram::VoiceKey.");
}

[[nodiscard]] RGVoiceKind VoiceKind(Voice voice) {
	switch (voice) {
	case Voice::None: return RGVoiceKindNone;
	case Voice::Robot: return RGVoiceKindRobot;
	case Voice::Demon: return RGVoiceKindDemon;
	case Voice::Radio: return RGVoiceKindRadio;
	case Voice::Helium: return RGVoiceKindHelium;
	}
	Unexpected("Voice in RealGram::VoiceKind.");
}

// None where voices are not offered, or there would be no way to take one
// off.
void Activate(const Effects::Values &values) {
	ActiveKind = int(VoiceKind(
		values.offersVoices ? values.voice : Voice::None));
}

[[nodiscard]] RGVoiceKind CurrentKind() {
	return RGVoiceKind(ActiveKind.load());
}

[[nodiscard]] Effects::Values Load() {
	const auto data = Storage::Read(kStorageKey).toObject();
	auto result = Effects::Values{
		.offersVoices = data.value(u"offersVoices"_q).toBool(true),
		.remembersChoice = data.value(u"remembersChoice"_q).toBool(true),
	};
	const auto key = data.value(u"voice"_q).toString();
	for (auto i = 0; i != kVoicesCount; ++i) {
		if (VoiceKey(Voice(i)) == key) {
			result.voice = Voice(i);
		}
	}
	Activate(result);
	return result;
}

[[nodiscard]] Effects::Values &Stored() {
	static auto result = Load();
	return result;
}

[[nodiscard]] rpl::event_stream<> &ChangesStream() {
	static auto result = rpl::event_stream<>();
	return result;
}

} // namespace

QString VoiceTitle(Voice voice) {
	switch (voice) {
	case Voice::None: return Text(u"Обычный"_q, u"Normal"_q);
	case Voice::Robot: return Text(u"Робот"_q, u"Robot"_q);
	case Voice::Demon: return Text(u"Демон"_q, u"Demon"_q);
	case Voice::Radio: return Text(u"Рация"_q, u"Radio"_q);
	case Voice::Helium: return Text(u"Гелий"_q, u"Helium"_q);
	}
	Unexpected("Voice in RealGram::VoiceTitle.");
}

Shape VoiceShape(Voice voice) {
	switch (voice) {
	case Voice::None: return Shape::Voice;
	case Voice::Robot: return Shape::Robot;
	case Voice::Demon: return Shape::Demon;
	case Voice::Radio: return Shape::Radio;
	case Voice::Helium: return Shape::Helium;
	}
	Unexpected("Voice in RealGram::VoiceShape.");
}

std::optional<QColor> VoiceColor(Voice voice) {
	switch (voice) {
	case Voice::None: return std::nullopt;
	case Voice::Robot: return QColor(18, 158, 245);
	case Voice::Demon: return QColor(237, 46, 59);
	case Voice::Radio: return QColor(41, 168, 87);
	case Voice::Helium: return QColor(250, 89, 158);
	}
	Unexpected("Voice in RealGram::VoiceColor.");
}

namespace Effects {

const Values &Current() {
	return Stored();
}

void Update(Fn<void(Values&)> change) {
	auto copy = Stored();
	change(copy);
	if (copy == Stored()) {
		return;
	}
	Stored() = copy;
	Activate(copy);
	Storage::Write(kStorageKey, QJsonObject{
		{ u"offersVoices"_q, copy.offersVoices },
		{ u"remembersChoice"_q, copy.remembersChoice },
		{ u"voice"_q, VoiceKey(copy.voice) },
	});
	ChangesStream().fire({});
}

rpl::producer<> Changes() {
	return ChangesStream().events();
}

void RecordingBegins() {
	Update([](Values &values) {
		if (!values.remembersChoice) {
			values.voice = Voice::None;
		}
	});
}

} // namespace Effects

VoiceChanger::VoiceChanger(int frequency)
: _fx(RGVoiceFXCreate(CurrentKind(), frequency))
, _frequency(frequency) {
}

VoiceChanger::~VoiceChanger() {
	RGVoiceFXDestroy(_fx);
}

void VoiceChanger::process(gsl::span<int16> samples) {
	RGVoiceFXSetKind(_fx, CurrentKind());
	RGVoiceFXProcessInt16(_fx, samples.data(), int(samples.size()));
	_hasInput = true;
}

std::vector<int16> VoiceChanger::finish() {
	if (!base::take(_hasInput)) {
		return {};
	}
	auto result = std::vector<int16>(RGVoiceFXMaxTail(_fx));
	result.resize(RGVoiceFXFinishInt16(
		_fx,
		result.data(),
		int(result.size())));
	return result;
}

bool VoiceChanger::changesVoice() const {
	return RGVoiceFXGetKind(_fx) != RGVoiceKindNone;
}

crl::time VoiceChanger::delay() const {
	return RGVoiceFXLatency(_fx) * crl::time(1000) / _frequency;
}

} // namespace RealGram
