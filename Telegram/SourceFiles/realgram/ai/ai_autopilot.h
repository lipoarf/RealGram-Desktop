/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

#include "base/timer.h"
#include "base/weak_ptr.h"

class PeerData;

namespace Main {
class Session;
} // namespace Main

namespace RealGram::Ai {

class Request;
struct Message;

struct Post {
	QString id;
	QString title;
	QString text;
	QStringList options;
	TimeId date = 0;
	int release = 0;
	bool sent = false;
};

struct ChannelPlan {
	[[nodiscard]] std::vector<Post> drafts() const;
	[[nodiscard]] int upcoming(TimeId now) const;
	[[nodiscard]] std::vector<TimeId> slots(int count, QDateTime now) const;
	void add(std::vector<Post> added);

	QString topic;
	QString style;
	QString status;
	std::vector<Post> posts;
	int postsPerWeek = 3;
	int hour = 18;
	int lastRelease = 0;
	bool enabled = false;
	bool publishesItself = false;
	bool aboutRealGram = false;
	bool makesCards = true;
	bool makesPolls = true;
};

// WHY: runs the channels the user gave to the AI. It writes posts for the
// week ahead from the user's facts, and they wait for the user's word or go
// straight into the scheduled messages, which Telegram publishes by itself.
class Autopilot final : public base::has_weak_ptr {
public:
	explicit Autopilot(not_null<Main::Session*> session);
	~Autopilot();

	[[nodiscard]] static Autopilot *For(not_null<Main::Session*> session);

	[[nodiscard]] std::vector<not_null<PeerData*>> channels() const;
	[[nodiscard]] const ChannelPlan *plan(not_null<PeerData*> channel) const;
	[[nodiscard]] rpl::producer<> changes() const;
	[[nodiscard]] bool working(not_null<PeerData*> channel) const;

	void add(not_null<PeerData*> channel);
	void remove(not_null<PeerData*> channel);
	void update(
		not_null<PeerData*> channel,
		Fn<void(ChannelPlan&)> change);

	void write(not_null<PeerData*> channel, bool force);
	void rewrite(not_null<PeerData*> channel, const QString &postId);
	void publish(
		not_null<PeerData*> channel,
		const QString &postId,
		bool now);
	void publishAll(not_null<PeerData*> channel);

private:
	struct Task {
		std::vector<TimeId> slots;
		int release = 0;
	};

	void load();
	void save();
	void tick();
	void request(
		not_null<PeerData*> channel,
		const Task &task,
		const std::vector<Message> &messages);
	void written(
		not_null<PeerData*> channel,
		const Task &task,
		const std::vector<Post> &posts);
	void setStatus(
		not_null<PeerData*> channel,
		const QString &russian,
		const QString &english);
	[[nodiscard]] Task nextTask(const ChannelPlan &plan, bool force) const;
	[[nodiscard]] QString prompt(
		const ChannelPlan &plan,
		const QString &title,
		const std::vector<Message> &messages,
		const QString &order) const;

	const not_null<Main::Session*> _session;
	base::flat_map<PeerId, ChannelPlan> _plans;
	std::map<PeerId, std::unique_ptr<Request>> _working;
	rpl::event_stream<> _changes;
	base::Timer _timer;
	rpl::lifetime _lifetime;

};

[[nodiscard]] QString PostDateText(TimeId date);

} // namespace RealGram::Ai
