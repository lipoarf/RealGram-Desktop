/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_speaker.h"

#include "base/platform/win/base_windows_winrt.h"

#include <mmsystem.h>
#include <sapi.h>

namespace RealGram {
namespace {

// The better voices of Windows 10 and 11 are kept apart from the older ones.
constexpr auto kNewVoices = L"HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\"
	L"Speech_OneCore\\Voices";

using Token = winrt::com_ptr<ISpObjectToken>;

[[nodiscard]] Token FindVoice(const wchar_t *category, const wchar_t *wanted) {
	const auto list = base::WinRT::TryCreateInstance<ISpObjectTokenCategory>(
		__uuidof(SpObjectTokenCategory));
	if (!list || FAILED(list->SetId(category, FALSE))) {
		return nullptr;
	}
	auto tokens = winrt::com_ptr<IEnumSpObjectTokens>();
	if (FAILED(list->EnumTokens(wanted, nullptr, tokens.put())) || !tokens) {
		return nullptr;
	}
	auto result = Token();
	return (tokens->Next(1, result.put(), nullptr) == S_OK)
		? result
		: nullptr;
}

[[nodiscard]] Token FindVoice(bool russian) {
	const auto wanted = russian ? L"Language=419" : L"Language=409";
	auto result = FindVoice(kNewVoices, wanted);
	return result ? result : FindVoice(SPCAT_VOICES, wanted);
}

} // namespace

struct Speaker::Private {
	winrt::com_ptr<ISpVoice> voice;
	Token russian;
	Token english;
	bool speaking = false;
	int position = 0;
	double level = 0.;
};

Speaker::Speaker() : _private(std::make_unique<Private>()) {
	_private->voice = base::WinRT::TryCreateInstance<ISpVoice>(
		__uuidof(SpVoice));
	if (!_private->voice) {
		return;
	}
	const auto interest = SPFEI(SPEI_TTS_AUDIO_LEVEL);
	_private->voice->SetInterest(interest, interest);
	_private->russian = FindVoice(true);
	_private->english = FindVoice(false);
}

Speaker::~Speaker() {
	stop();
}

bool Speaker::canSpeak(const QString &text) const {
	return _private->voice
		&& (IsRussianText(text) ? _private->russian : _private->english);
}

void Speaker::speak(const QString &text) {
	stop();
	if (!canSpeak(text)) {
		return;
	}
	const auto &voice = _private->voice;
	const auto &token = IsRussianText(text)
		? _private->russian
		: _private->english;
	voice->SetVoice(token.get());
	_private->speaking = SUCCEEDED(voice->Speak(
		reinterpret_cast<const wchar_t*>(text.utf16()),
		SPF_ASYNC | SPF_PURGEBEFORESPEAK | SPF_IS_NOT_XML,
		nullptr));
}

void Speaker::stop() {
	_private->position = 0;
	_private->level = 0.;
	if (_private->speaking) {
		_private->speaking = false;
		_private->voice->Speak(
			nullptr,
			SPF_ASYNC | SPF_PURGEBEFORESPEAK,
			nullptr);
	}
}

bool Speaker::speaking() {
	if (!_private->speaking) {
		return false;
	}
	auto event = SPEVENT();
	auto fetched = ULONG();
	while (_private->voice->GetEvents(1, &event, &fetched) == S_OK
		&& fetched == 1) {
		if (event.eEventId == SPEI_TTS_AUDIO_LEVEL) {
			_private->level = std::clamp(event.wParam / 100., 0., 1.);
		}
	}
	auto status = SPVOICESTATUS();
	if (FAILED(_private->voice->GetStatus(&status, nullptr))
		|| status.dwRunningState == SPRS_DONE) {
		_private->speaking = false;
		_private->level = 0.;
	} else {
		_private->position = int(status.ulInputWordPos);
	}
	return _private->speaking;
}

int Speaker::position() const {
	return _private->position;
}

double Speaker::level() const {
	return _private->level;
}

bool IsRussianText(const QString &text) {
	auto russian = 0;
	auto letters = 0;
	for (const auto ch : text) {
		if (ch.isLetter()) {
			++letters;
			if (ch.script() == QChar::Script_Cyrillic) {
				++russian;
			}
		}
	}
	return russian * 5 > letters;
}

} // namespace RealGram
