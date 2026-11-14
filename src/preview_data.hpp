#pragma once
#include <ftools/api.h>
#include <cmath>
namespace ftools {
// Synthetic source only for the separate developer host. The renderer consumes
// the same telemetry model as the explicit live source.
inline FToolsTelemetry previewTelemetry(double seconds) {
    const double xp=seconds*2364;
    const double progress=std::fmod(.37+xp/12000000.,1.);
    FToolsSnapshot snapshot{sizeof(FToolsSnapshot),FTOOLS_ABI_VERSION,seconds*2914,xp,seconds,
        progress,static_cast<uint64_t>(seconds*4.1),static_cast<uint64_t>(seconds*.91),
        seconds>0 ? 12746. : 0.,static_cast<uint64_t>(seconds*217000),xp/12000000.*100};
    return {sizeof(FToolsTelemetry),FTOOLS_ABI_VERSION,snapshot,static_cast<uint64_t>(seconds*.32),
            (1-progress)*12000000.,static_cast<uint64_t>(seconds/6),FTOOLS_TELEMETRY_CAPABILITIES};
}
inline FToolsGameplayTelemetry previewGameplay(double seconds) {
    FToolsGameplayTelemetry sample{};
    sample.size=sizeof sample; sample.abiVersion=FTOOLS_ABI_VERSION;
    sample.base=previewTelemetry(seconds); sample.base.capabilities=FTOOLS_DETAIL_CAPABILITIES;
    sample.incomingAttempts=static_cast<uint64_t>(seconds*1.2);
    sample.dodges=sample.incomingAttempts/5;
    sample.incomingHits=sample.incomingAttempts-sample.dodges;
    sample.blocks=sample.incomingHits/8;
    sample.incomingDamage=sample.incomingHits*235;
    sample.lootCount=2;
    sample.loot[0]={42,static_cast<uint64_t>(seconds/12),{}};
    sample.loot[1]={57,static_cast<uint64_t>(seconds/28),{}};
    return sample;
}
}
