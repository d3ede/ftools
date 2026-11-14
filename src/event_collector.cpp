#include "event_collector.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace ftools::events {
namespace {
bool add(std::uint64_t& target, std::uint64_t amount) noexcept {
    if(amount > std::numeric_limits<std::uint64_t>::max() - target) return false;
    target += amount;
    return true;
}
bool validFlow(Flow flow) noexcept { return flow == Flow::Gain || flow == Flow::Loss; }
bool supports(const Totals& totals, Capability cap) noexcept { return (totals.stream.capabilities & cap) != 0; }
Result apply(Totals& totals, const Damage& event) noexcept {
    if(event.direction != Direction::Outgoing && event.direction != Direction::Incoming) return Result::InvalidEvent;
    if(event.outcome != Outcome::Hit && event.outcome != Outcome::Critical && event.outcome != Outcome::Miss) return Result::InvalidEvent;
    if(event.outcome == Outcome::Miss && event.amount != 0) return Result::InvalidEvent;
    const bool outgoing = event.direction == Direction::Outgoing;
    if(!supports(totals, outgoing ? OutgoingDamage : IncomingDamage)) return Result::Unsupported;
    if(event.outcome == Outcome::Miss && !supports(totals, outgoing ? OutgoingMisses : IncomingMisses)) return Result::Unsupported;
    if(event.outcome == Outcome::Critical && !supports(totals, outgoing ? OutgoingCriticals : IncomingCriticals)) return Result::Unsupported;
    auto& damage = outgoing ? totals.outgoing : totals.incoming;
    if(!add(damage.attempts, 1) || !add(damage.amount, event.amount)) return Result::Overflow;
    if(event.outcome == Outcome::Miss) {
        if(!add(damage.misses, 1)) return Result::Overflow;
    } else {
        if(!add(damage.hits, 1)) return Result::Overflow;
        if(event.outcome == Outcome::Critical && !add(damage.criticalHits, 1)) return Result::Overflow;
        damage.peakHit = std::max(damage.peakHit, event.amount);
    }
    return Result::Accepted;
}
Result apply(Totals& totals, const MoneyChange& event) noexcept {
    if(!validFlow(event.flow) || event.penya == 0) return Result::InvalidEvent;
    if(!supports(totals, Money)) return Result::Unsupported;
    return add(event.flow == Flow::Gain ? totals.penyaGained : totals.penyaSpent, event.penya)
        ? Result::Accepted : Result::Overflow;
}
Result apply(Totals& totals, const ExperienceChange& event) noexcept {
    if(!validFlow(event.flow) || !std::isfinite(event.percentagePoints) || event.percentagePoints < 0 ||
       (event.amount == 0 && event.percentagePoints == 0)) return Result::InvalidEvent;
    if((!supports(totals, Experience) && event.amount != 0) ||
       (!supports(totals, ExperiencePercent) && event.percentagePoints != 0)) return Result::Unsupported;
    auto& xp = event.flow == Flow::Gain ? totals.xpGained : totals.xpLost;
    auto& percent = event.flow == Flow::Gain ? totals.xpPercentGained : totals.xpPercentLost;
    const double next = percent + event.percentagePoints;
    if(!std::isfinite(next) || (event.percentagePoints > 0 && next == percent) || !add(xp, event.amount)) return Result::Overflow;
    percent = next;
    return Result::Accepted;
}
Result apply(Totals& totals, const LevelPosition& event) noexcept {
    if(event.level == 0 || (event.xpForLevel == 0 ? event.xpIntoLevel != 0 : event.xpIntoLevel >= event.xpForLevel))
        return Result::InvalidEvent;
    if(!supports(totals, Level)) return Result::Unsupported;
    totals.level = event;
    return Result::Accepted;
}
Result apply(Totals& totals, const LootReceipt& event) noexcept {
    if(event.itemId == 0 || event.quantity == 0) return Result::InvalidEvent;
    if(!supports(totals, Loot)) return Result::Unsupported;
    for(std::size_t i = 0; i < totals.lootItems; ++i) {
        if(totals.loot[i].itemId == event.itemId)
            return add(totals.loot[i].quantity, event.quantity) ? Result::Accepted : Result::Overflow;
    }
    if(totals.lootItems == MaxLootItems) return Result::LootCapacity;
    totals.loot[totals.lootItems++] = {event.itemId, event.quantity};
    return Result::Accepted;
}
Result apply(Totals& totals, const MobKilled&) noexcept {
    if(!supports(totals, Kills)) return Result::Unsupported;
    return add(totals.kills, 1) ? Result::Accepted : Result::Overflow;
}
}
bool Collector::begin(Stream stream) noexcept {
    if(stream.sessionId == 0 || stream.sessionId == totals_.stream.sessionId || stream.capabilities == 0 ||
       (stream.capabilities & ~AllCapabilities) != 0) return false;
    if(((stream.capabilities & (OutgoingMisses | OutgoingCriticals)) && !(stream.capabilities & OutgoingDamage)) ||
       ((stream.capabilities & (IncomingMisses | IncomingCriticals)) && !(stream.capabilities & IncomingDamage))) return false;
    totals_ = {};
    totals_.stream = stream;
    totals_.lastEventAtMs = stream.startedAtMs;
    return true;
}
Result Collector::submit(const Event& event) noexcept {
    if(totals_.stream.sessionId == 0) return Result::NoSession;
    if(event.sessionId != totals_.stream.sessionId) return Result::WrongSession;
    if(event.sequence == 0 || event.payload.valueless_by_exception()) return Result::InvalidEvent;
    if(event.sequence <= totals_.lastSequence) return Result::Duplicate;
    // Since sequence > lastSequence, lastSequence cannot be UINT64_MAX here.
    if(event.sequence != totals_.lastSequence + 1) return Result::SequenceGap;
    if(event.atMs < totals_.lastEventAtMs) return Result::InvalidTime;
    // Bounded transaction: rejection never changes counters or consumes a sequence.
    auto candidate = totals_;
    const auto result = std::visit([&](const auto& payload) { return apply(candidate, payload); }, event.payload);
    if(result != Result::Accepted) return result;
    candidate.lastSequence = event.sequence;
    candidate.lastEventAtMs = event.atMs;
    totals_ = candidate;
    return Result::Accepted;
}
}
