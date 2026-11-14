#include "event_collector.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>

using namespace ftools::events;
namespace {
Event event(std::uint64_t sequence, Payload payload, std::uint64_t time = 1000) {
    return {42, sequence, time, payload};
}
void collection() {
    Collector collector;
    assert(collector.submit(event(1, Damage{})) == Result::NoSession);
    assert(!collector.begin({0, 1000, AllCapabilities}));
    assert(!collector.begin({42, 1000, 0}));
    assert(!collector.begin({42, 1000, AllCapabilities | (1u << 12)}));
    assert(!collector.begin({42, 1000, OutgoingMisses}));
    assert(!collector.begin({42, 1000, IncomingCriticals}));
    assert(collector.begin({42, 1000, AllCapabilities}));
    assert(collector.submit(event(1, Damage{Direction::Outgoing, Outcome::Hit, 123})) == Result::Accepted);
    assert(collector.submit(event(2, Damage{Direction::Incoming, Outcome::Hit, 31})) == Result::Accepted);
    assert(collector.submit(event(3, Damage{Direction::Outgoing, Outcome::Critical, 300})) == Result::Accepted);
    assert(collector.submit(event(4, Damage{Direction::Outgoing, Outcome::Miss, 0})) == Result::Accepted);
    assert(collector.submit(event(5, MoneyChange{Flow::Gain, 100000001})) == Result::Accepted);
    assert(collector.submit(event(6, MoneyChange{Flow::Loss, 7})) == Result::Accepted);
    assert(collector.submit(event(7, ExperienceChange{Flow::Gain, 400, 2.5})) == Result::Accepted);
    assert(collector.submit(event(8, ExperienceChange{Flow::Loss, 50, .5})) == Result::Accepted);
    assert(collector.submit(event(9, LevelPosition{61, 990, 1000})) == Result::Accepted);
    // A level crossing never fabricates XP gains from the progress reset.
    assert(collector.submit(event(10, LevelPosition{62, 10, 2000})) == Result::Accepted);
    assert(collector.submit(event(11, LootReceipt{99, 2})) == Result::Accepted);
    assert(collector.submit(event(12, LootReceipt{100, 1})) == Result::Accepted);
    assert(collector.submit(event(13, LootReceipt{99, 3})) == Result::Accepted);
    const auto& t = collector.totals();
    assert(t.outgoing.amount == 423 && t.incoming.amount == 31);
    assert(t.outgoing.attempts == 3 && t.outgoing.hits == 2 && t.outgoing.misses == 1);
    assert(t.outgoing.criticalHits == 1 && t.outgoing.peakHit == 300);
    assert(t.penyaGained == 100000001 && t.penyaSpent == 7);
    assert(t.xpGained == 400 && t.xpLost == 50 && t.xpPercentGained == 2.5 && t.xpPercentLost == .5);
    assert(t.level->level == 62 && t.level->xpForLevel - t.level->xpIntoLevel == 1990);
    assert(t.lootItems == 2 && t.loot[0].quantity == 5 && t.loot[1].quantity == 1);
    assert(collector.submit(event(13, LootReceipt{99, 3})) == Result::Duplicate);
    assert(collector.submit(event(15, LootReceipt{99, 3})) == Result::SequenceGap);
    auto wrong = event(14, LootReceipt{99, 3}); wrong.sessionId = 12;
    assert(collector.submit(wrong) == Result::WrongSession);
    assert(collector.submit(event(14, LootReceipt{99, 3}, 999)) == Result::InvalidTime);
    assert(t.lastSequence == 13 && t.loot[0].quantity == 5);
    assert(collector.submit(event(14, LootReceipt{99, 3}, 1001)) == Result::Accepted);
    assert(collector.submit(event(15, LevelPosition{63, 0, 0}, 1001)) == Result::Accepted);
    assert(t.level->level == 63 && t.level->xpForLevel == 0); // invalidate old ETA at cap/unknown
    assert(t.kills == 0); // damage, XP and loot never imply a kill
    assert(collector.submit(event(16, MobKilled{}, 1001)) == Result::Accepted);
    assert(collector.submit(event(17, MobKilled{}, 1001)) == Result::Accepted);
    assert(collector.submit(event(17, MobKilled{}, 1001)) == Result::Duplicate);
    assert(t.kills == 2);
    assert(!collector.begin({42, 1001, AllCapabilities}));
    assert(t.lastSequence == 17); // same-session begin cannot silently erase totals
    assert(collector.begin({43, 10, Money}));
    assert(t.lastSequence == 0 && !t.level && t.lootItems == 0 && t.outgoing.amount == 0 && t.kills == 0);
    collector.end();
    assert(t.stream.sessionId == 0);
}
void rejectionAndOverflow() {
    Collector collector;
    assert(collector.begin({42, 1000, AllCapabilities}));
    const auto invalid = [&](Payload payload, Result expected = Result::InvalidEvent) {
        assert(collector.submit(event(1, payload)) == expected);
        assert(collector.totals().lastSequence == 0);
    };
    assert(collector.submit(event(0, Damage{})) == Result::InvalidEvent);
    invalid(Damage{Direction::Outgoing, Outcome::Miss, 1});
    invalid(Damage{static_cast<Direction>(99), Outcome::Hit, 1});
    invalid(Damage{Direction::Outgoing, static_cast<Outcome>(99), 1});
    invalid(MoneyChange{Flow::Gain, 0});
    invalid(MoneyChange{static_cast<Flow>(99), 1});
    invalid(ExperienceChange{Flow::Gain, 0, 0});
    invalid(ExperienceChange{Flow::Gain, 1, -1});
    invalid(ExperienceChange{Flow::Gain, 1, std::numeric_limits<double>::infinity()});
    invalid(ExperienceChange{Flow::Gain, 1, std::numeric_limits<double>::quiet_NaN()});
    invalid(LevelPosition{0, 1, 100});
    invalid(LevelPosition{1, 1, 0});
    invalid(LevelPosition{1, 100, 100});
    invalid(LootReceipt{0, 1});
    invalid(LootReceipt{1, 0});
    assert(collector.submit(event(1, Damage{Direction::Outgoing, Outcome::Hit, UINT64_MAX})) == Result::Accepted);
    assert(collector.submit(event(2, Damage{Direction::Outgoing, Outcome::Critical, 1})) == Result::Overflow);
    assert(collector.totals().outgoing.hits == 1 && collector.totals().outgoing.criticalHits == 0);
    assert(collector.totals().lastSequence == 1);
    assert(collector.submit(event(2, MoneyChange{Flow::Gain, UINT64_MAX})) == Result::Accepted);
    assert(collector.submit(event(3, MoneyChange{Flow::Gain, 1})) == Result::Overflow);
    assert(collector.submit(event(3, ExperienceChange{Flow::Gain, UINT64_MAX, 1})) == Result::Accepted);
    assert(collector.submit(event(4, ExperienceChange{Flow::Gain, 1, 2})) == Result::Overflow);
    assert(collector.totals().xpPercentGained == 1); // all fields roll back on overflow
    assert(collector.submit(event(4, LootReceipt{1, UINT64_MAX})) == Result::Accepted);
    assert(collector.submit(event(5, LootReceipt{1, 1})) == Result::Overflow);
    assert(collector.begin({43, 1000, ExperiencePercent}));
    auto xp = Event{43, 1, 1000, ExperienceChange{Flow::Gain, 0, std::numeric_limits<double>::max()}};
    assert(collector.submit(xp) == Result::Accepted);
    xp.sequence = 2;
    assert(collector.submit(xp) == Result::Overflow);
    xp.payload = ExperienceChange{Flow::Gain, 0, .01};
    assert(collector.submit(xp) == Result::Overflow); // no silent floating-point loss
}
void availabilityAndCapacity() {
    Collector collector;
    assert(collector.begin({42, 1000, ExperiencePercent}));
    assert(collector.submit(event(1, MoneyChange{Flow::Gain, 1})) == Result::Unsupported);
    assert(collector.submit(event(1, Damage{})) == Result::Unsupported);
    assert(collector.submit(event(1, LootReceipt{1, 1})) == Result::Unsupported);
    assert(collector.submit(event(1, LevelPosition{1, 0, 100})) == Result::Unsupported);
    assert(collector.submit(event(1, MobKilled{})) == Result::Unsupported);
    assert(collector.submit(event(1, ExperienceChange{Flow::Gain, 1, .5})) == Result::Unsupported);
    assert(collector.submit(event(1, ExperienceChange{Flow::Gain, 0, .5})) == Result::Accepted);
    assert(collector.totals().stream.capabilities == ExperiencePercent && !collector.totals().level);
    collector.end();
    assert(collector.begin({42, 1000, OutgoingDamage}));
    assert(collector.submit(event(1, Damage{Direction::Outgoing, Outcome::Critical, 1})) == Result::Unsupported);
    assert(collector.submit(event(1, Damage{Direction::Outgoing, Outcome::Miss, 0})) == Result::Unsupported);
    assert(collector.submit(event(1, Damage{Direction::Outgoing, Outcome::Hit, 1})) == Result::Accepted);
    assert(collector.totals().stream.capabilities == OutgoingDamage); // accuracy/crits still unknown
    collector.end();
    assert(collector.begin({42, 1000, Loot}));
    for(std::uint64_t id = 1; id <= MaxLootItems; ++id)
        assert(collector.submit(event(id, LootReceipt{id, 1})) == Result::Accepted);
    assert(collector.submit(event(MaxLootItems + 1, LootReceipt{999, 1})) == Result::LootCapacity);
    assert(collector.totals().lootItems == MaxLootItems);
    assert(collector.submit(event(MaxLootItems + 1, LootReceipt{1, 2})) == Result::Accepted);
    assert(collector.totals().loot[0].quantity == 3);
    collector.end();
    assert(collector.begin({42, 1000, Kills}));
    assert(collector.totals().kills == 0 && collector.totals().stream.capabilities == Kills);
    assert(collector.submit(event(2, MobKilled{})) == Result::SequenceGap);
    assert(collector.totals().kills == 0);
    assert(collector.submit(event(1, MobKilled{})) == Result::Accepted);
    assert(collector.submit(event(2, MobKilled{})) == Result::Accepted);
    assert(collector.totals().kills == 2); // kill-only sources need no damage/XP capability
}
}
int main() {
    collection(); rejectionAndOverflow(); availabilityAndCapacity();
    std::cout << "Event collector: damage, gains/losses, level changes, loot, kills, replay, validation and limits passed\n";
}
