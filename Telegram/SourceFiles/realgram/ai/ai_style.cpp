/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/ai/ai_style.h"

namespace RealGram::Ai {
namespace {

constexpr auto kBurstPause = TimeId(90);
constexpr auto kExamples = 20;
constexpr auto kExampleLimit = 300;
constexpr auto kMinSamples = 5;

[[nodiscard]] int Percentile(std::vector<int> values, double share) {
	if (values.empty()) {
		return 0;
	}
	ranges::sort(values);
	const auto index = int(values.size() * share);
	return values[std::min(index, int(values.size()) - 1)];
}

[[nodiscard]] bool StartsLowercase(const QString &text) {
	for (const auto ch : text) {
		if (ch.isLetter()) {
			return ch.isLower();
		}
	}
	return false;
}

[[nodiscard]] bool HasEmoji(const QString &text) {
	for (const auto code : text.toUcs4()) {
		if ((code >= 0x1F300 && code <= 0x1FAFF)
			|| (code >= 0x2600 && code <= 0x27BF)) {
			return true;
		}
	}
	return false;
}

[[nodiscard]] bool HasSwearing(const QString &text) {
	static const auto stems = QStringList{
		u"хуй"_q,
		u"хуе"_q,
		u"хуё"_q,
		u"хуя"_q,
		u"пизд"_q,
		u"еба"_q,
		u"бля"_q,
		u"ебу"_q,
		u"ёб"_q,
		u"сука"_q,
		u"нахер"_q,
		u"fuck"_q,
		u"shit"_q,
	};
	return ranges::any_of(stems, [&](const QString &stem) {
		return text.contains(stem, Qt::CaseInsensitive);
	});
}

[[nodiscard]] QString Describe(
		double share,
		const QString &often,
		const QString &sometimes,
		const QString &rarely,
		const QString &never) {
	return (share >= 0.6)
		? often
		: (share >= 0.25)
		? sometimes
		: (share > 0.03)
		? rarely
		: never;
}

} // namespace

Style::Style(const Messages &chat, const Messages &own) {
	auto texts = QStringList();
	auto lengths = std::vector<int>();
	auto quotes = 0;
	for (const auto &message : own.empty() ? chat : own) {
		const auto text = message.ownText.trimmed();
		if (!message.out
			|| message.deletedAt
			|| message.forward
			|| text.isEmpty()) {
			continue;
		}
		texts.push_back(text);
		lengths.push_back(int(text.size()));
		quotes += message.reply ? 1 : 0;
	}
	_samples = int(texts.size());
	_medianLength = Percentile(lengths, 0.5);
	_longLength = Percentile(lengths, 0.8);

	auto bursts = std::vector<int>();
	auto current = 0;
	auto last = TimeId();
	for (const auto &message : chat) {
		if (message.deletedAt) {
			continue;
		}
		const auto goesOn = message.out
			&& current
			&& (message.date - last <= kBurstPause);
		if (!goesOn && current) {
			bursts.push_back(base::take(current));
		}
		if (message.out) {
			++current;
			last = message.date;
		}
	}
	if (current) {
		bursts.push_back(current);
	}
	_medianBurst = std::max(Percentile(bursts, 0.5), 1);
	_longBurst = std::max(Percentile(bursts, 0.8), 1);

	if (!_samples) {
		return;
	}
	const auto share = [&](auto &&predicate) {
		return ranges::count_if(texts, predicate) / double(_samples);
	};
	_lowercase = share(StartsLowercase);
	_emoji = share(HasEmoji);
	_swearing = share(HasSwearing);
	_punctuation = share([](const QString &text) {
		return u".!?…"_q.contains(text.back());
	});
	_bracketSmile = share([](const QString &text) {
		return text.endsWith(')') && !text.contains('(');
	});
	_quotes = quotes / double(_samples);

	auto seen = base::flat_set<QString>();
	for (auto i = _samples; i != 0 && _examples.size() < kExamples;) {
		auto text = texts[--i];
		if (text.size() <= kExampleLimit
			&& seen.emplace(text.toLower()).second) {
			_examples.push_front(text.replace('\n', u" / "_q));
		}
	}
}

int Style::maxParts() const {
	return std::clamp(_longBurst + 1, 3, 6);
}

QString Style::prompt(const QString &name) const {
	if (_samples < kMinSamples) {
		return u"There are too few of %1's own messages to measure their "
			"style: write short, plain, neutral messages."_q.arg(name);
	}
	auto lines = QStringList{
		u"How %1 really writes (measured on %2 of their messages; follow it "
			"exactly):"_q.arg(name).arg(_samples),
		u"- Length: usually about %1 characters, rarely more than %2. "
			"Longer only when the other person shares something "
			"important."_q.arg(
				_medianLength).arg(std::max(_longLength, _medianLength)),
		u"- Messages in a row: usually %1, now and then up to %2."_q.arg(
			_medianBurst).arg(_longBurst),
		u"- "_q + Describe(
			_lowercase,
			u"Starts messages with a small letter."_q,
			u"Starts messages with a small or a capital letter."_q,
			u"Usually starts messages with a capital letter."_q,
			u"Starts messages with a capital letter."_q),
		u"- "_q + Describe(
			_punctuation,
			u"Ends messages with a full stop, ! or ?."_q,
			u"Ends messages with punctuation only sometimes."_q,
			u"Hardly ever ends a message with a full stop."_q,
			u"Never ends a message with a full stop."_q),
		u"- Emoji: "_q + Describe(
			_emoji,
			u"often."_q,
			u"sometimes."_q,
			u"rarely."_q,
			u"never; do not use any."_q),
		u"- Swearing: "_q + Describe(
			_swearing,
			u"often."_q,
			u"sometimes."_q,
			u"rarely."_q,
			u"never; do not swear."_q),
	};
	if (_bracketSmile > 0.03) {
		lines.push_back(u"- Uses ')' as a smile "_q + Describe(
			_bracketSmile,
			u"often."_q,
			u"sometimes."_q,
			u"now and then."_q,
			QString()));
	}
	if (_quotes >= 0.25) {
		lines.push_back(u"- Often replies with a quote (reply_to)."_q);
	}
	lines.push_back(u"Their own messages, newest last (copy their words, "
		"slang and manner, never their content):"_q);
	for (const auto &example : _examples) {
		lines.push_back(u"  | "_q + example);
	}
	return lines.join('\n');
}

} // namespace RealGram::Ai
